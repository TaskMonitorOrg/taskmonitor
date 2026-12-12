/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcAcct Class
 * @details   Collect process statistics for each ProcEntry
 *-
 */

#include <algorithm>
#include <cstring>
#include <netlink/attr.h>
#include <netlink/errno.h>
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>
#include <netlink/msg.h>
#include <netlink/socket.h>
#include <stdexcept>

#include "Logger.h"
#include "ProcAcct.h"

namespace tkm::monitor
{

static auto averageMs(uint64_t total, uint64_t count) -> uint64_t
{
  return total / 1000000ULL / (count != 0 ? count : 1);
}

static void checkStatus(int status, const std::string &message)
{
  if (status < 0) {
    throw std::runtime_error(message + ": " + nl_geterror(status));
  }
}

ProcAcct::ProcAcct(const std::shared_ptr<Options> &options,
                   const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: Pollable("ProcAcct")
, m_eventLoop(eventLoop)
, m_nlSock(nl_socket_alloc(), &nl_socket_free)
{
  int msgBufferSize, txBufferSize, rxBufferSize;

  try {
    msgBufferSize = std::stoi(options->getFor(Options::Key::MsgBufferSize));
    txBufferSize = std::stoi(options->getFor(Options::Key::TxBufferSize));
    rxBufferSize = std::stoi(options->getFor(Options::Key::RxBufferSize));
  } catch (std::exception &e) {
    throw std::runtime_error("Invalid TX/RX/MSG buffer size in configuration");
  }
  logDebug() << "Netlink buffers msgBufferSize=" << msgBufferSize
             << " txBufferSize=" << txBufferSize << " rxBufferSize=" << rxBufferSize;

  if (m_nlSock == nullptr) {
    throw std::runtime_error("Fail to allocate netlink socket");
  }

  auto *sock = m_nlSock.get();
  checkStatus(nl_connect(sock, NETLINK_GENERIC), "Fail to connect netlink socket");
  checkStatus(nl_socket_set_nonblocking(sock), "Fail to set nonblocking netlink socket");

  // Disable sequence number check since processes might die during updated
  nl_socket_disable_seq_check(sock);

  // We need larger buffers to handle data for all entries
  checkStatus(nl_socket_set_buffer_size(sock, rxBufferSize, txBufferSize),
              "Fail to set socket buffer size");
  checkStatus(nl_socket_set_msg_buf_size(sock, static_cast<size_t>(msgBufferSize)),
              "Fail to set socket msg buffer size");

  m_nlFamily = genl_ctrl_resolve(sock, TASKSTATS_GENL_NAME);
  checkStatus(m_nlFamily, "Fail to retrieve family id");

  checkStatus(nl_socket_modify_cb(sock, NL_CB_VALID, NL_CB_CUSTOM, &ProcAcct::onMessage, this),
              "Fail to set message callback");

  lateSetup(
      [this]() -> bool {
        const auto status = nl_recvmsgs_default(m_nlSock.get());
        if ((status < 0) && (status != -NLE_AGAIN) && (status != -NLE_BUSY) &&
            (status != -NLE_OBJ_NOTFOUND)) {
          logError() << "Error receiving procacct message: " << nl_geterror(status);
        }
        return status != -NLE_BAD_SOCK;
      },
      nl_socket_get_fd(sock),
      bswi::event::IPollable::Events::Level,
      bswi::event::IEventSource::Priority::Normal);

  setFinalize([]() -> void { logInfo() << "ProcAcct event source removed"; });
}

void ProcAcct::setEventSource(bool enabled)
{
  if (enabled) {
    m_eventLoop->addSource(shared_from_this(), bswi::event::IEventSource::Priority::Normal);
  } else {
    m_eventLoop->removeSource(shared_from_this());
  }
}

auto ProcAcct::requestTaskAcct(const std::shared_ptr<ProcEntry> &entry) -> bool
{
  const auto pid = entry->getPid();
  auto *msg = nlmsg_alloc();

  if (msg == nullptr) {
    logError() << "Failed to alloc accounting message";
    return false;
  }

  if ((genlmsg_put(msg,
                   NL_AUTO_PID,
                   NL_AUTO_SEQ,
                   m_nlFamily,
                   0,
                   NLM_F_REQUEST,
                   TASKSTATS_CMD_GET,
                   TASKSTATS_GENL_VERSION) == nullptr) ||
      (nla_put_u32(msg, TASKSTATS_CMD_ATTR_PID, static_cast<uint32_t>(pid)) < 0)) {
    logError() << "Error building accounting message";
    nlmsg_free(msg);
    return false;
  }

  // The response is usually received while waiting for ack
  m_pending[pid] = entry;
  const auto status = nl_send_sync(m_nlSock.get(), msg); // this also frees the message

  if ((status < 0) && (status != -NLE_AGAIN)) {
    m_pending.erase(pid);
    if (status != -NLE_OBJ_NOTFOUND) { // not an error if the process terminated
      logWarn() << "Cannot send accounting request message for pid=" << pid
                << ". Reason: " << nl_geterror(status);
      return false;
    }
  }

  return true;
}

auto ProcAcct::parseMessage(struct nl_msg *msg) -> std::optional<struct taskstats>
{
  struct nlattr *attrs[TASKSTATS_TYPE_MAX + 1] = {};

  const auto status = genlmsg_parse(nlmsg_hdr(msg), 0, attrs, TASKSTATS_TYPE_MAX, nullptr);
  if (status < 0) {
    logError() << "Error parsing msg: " << nl_geterror(status);
    return std::nullopt;
  }

  auto *aggr = attrs[TASKSTATS_TYPE_AGGR_PID];
  if (aggr == nullptr) {
    aggr = attrs[TASKSTATS_TYPE_AGGR_TGID];
  }
  if (aggr == nullptr) {
    logError() << "Unknown attribute format received";
    return std::nullopt;
  }

  auto *attr =
      nla_find(static_cast<struct nlattr *>(nla_data(aggr)), nla_len(aggr), TASKSTATS_TYPE_STATS);
  if (attr == nullptr) {
    logError() << "No statistics in accounting message";
    return std::nullopt;
  }

  // The structure size depends on kernel version
  struct taskstats stats{};
  memcpy(&stats, nla_data(attr), std::min(static_cast<size_t>(nla_len(attr)), sizeof(stats)));

  return stats;
}

auto ProcAcct::onMessage(struct nl_msg *msg, void *arg) -> int
{
  auto &pending = static_cast<ProcAcct *>(arg)->m_pending;

  if (const auto stats = parseMessage(msg)) {
    const auto it = pending.find(static_cast<int>(stats->ac_pid));
    if (it != pending.end()) {
      if (const auto entry = it->second.lock()) {
        updateAcct(*stats, entry->getAcct());
      }
      pending.erase(it);
    }
  }

  return NL_OK;
}

void ProcAcct::updateAcct(const struct taskstats &stats, tkm::msg::monitor::ProcAcct &acct)
{
  acct.set_ac_comm(std::string(stats.ac_comm, strnlen(stats.ac_comm, sizeof(stats.ac_comm))));
  acct.set_ac_uid(stats.ac_uid);
  acct.set_ac_gid(stats.ac_gid);
  acct.set_ac_pid(stats.ac_pid);
  acct.set_ac_ppid(stats.ac_ppid);
  acct.set_ac_utime(stats.ac_utime);
  acct.set_ac_stime(stats.ac_stime);

  auto &cpu = *acct.mutable_cpu();
  cpu.set_cpu_count(stats.cpu_count);
  cpu.set_cpu_run_real_total(stats.cpu_run_real_total);
  cpu.set_cpu_run_virtual_total(stats.cpu_run_virtual_total);
  cpu.set_cpu_delay_total(stats.cpu_delay_total);
  cpu.set_cpu_delay_average(averageMs(stats.cpu_delay_total, stats.cpu_count));

  auto &mem = *acct.mutable_mem();
  mem.set_coremem(stats.coremem);
  mem.set_virtmem(stats.virtmem);
  mem.set_hiwater_rss(stats.hiwater_rss);
  mem.set_hiwater_vm(stats.hiwater_vm);

  auto &ctx = *acct.mutable_ctx();
  ctx.set_nvcsw(stats.nvcsw);
  ctx.set_nivcsw(stats.nivcsw);

  auto &io = *acct.mutable_io();
  io.set_blkio_count(stats.blkio_count);
  io.set_blkio_delay_total(stats.blkio_delay_total);
  io.set_blkio_delay_average(averageMs(stats.blkio_delay_total, stats.blkio_count));
  io.set_read_bytes(stats.read_bytes);
  io.set_write_bytes(stats.write_bytes);
  io.set_read_char(stats.read_char);
  io.set_write_char(stats.write_char);
  io.set_read_syscalls(stats.read_syscalls);
  io.set_write_syscalls(stats.write_syscalls);

  auto &swp = *acct.mutable_swp();
  swp.set_swapin_count(stats.swapin_count);
  swp.set_swapin_delay_total(stats.swapin_delay_total);
  swp.set_swapin_delay_average(averageMs(stats.swapin_delay_total, stats.swapin_count));

  auto &reclaim = *acct.mutable_reclaim();
  reclaim.set_freepages_count(stats.freepages_count);
  reclaim.set_freepages_delay_total(stats.freepages_delay_total);
  reclaim.set_freepages_delay_average(
      averageMs(stats.freepages_delay_total, stats.freepages_count));
#if TASKSTATS_VERSION >= 9
  auto &thrashing = *acct.mutable_thrashing();
  thrashing.set_thrashing_count(stats.thrashing_count);
  thrashing.set_thrashing_delay_total(stats.thrashing_delay_total);
  thrashing.set_thrashing_delay_average(
      averageMs(stats.thrashing_delay_total, stats.thrashing_count));
#endif
}

} // namespace tkm::monitor
