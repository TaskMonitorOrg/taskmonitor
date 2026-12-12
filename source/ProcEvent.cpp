/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEvent Class
 * @details   Monitor system process events using netlink interfaces
 *-
 */

#include <cerrno>
#include <cstring>
#include <linux/cn_proc.h>
#include <linux/connector.h>
#include <linux/netlink.h>
#include <linux/version.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

#include "Helpers.h"
#include "Logger.h"
#include "ProcEvent.h"

#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 6, 0)
#define GET_EVENT_TYPE(type) (proc_event::what::type)
#else
#define GET_EVENT_TYPE(type) (proc_cn_event::type)
#endif

namespace tkm::monitor
{

// Limit the events processed at once to allow other sources to run
constexpr size_t MaxEventsBatch = 256;

ProcEvent::ProcEvent(const std::shared_ptr<Options> &options,
                     const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                     const std::shared_ptr<ProcRegistry> &procRegistry)
: Pollable("ProcEvent", -1)
, MessageSource("ProcEvent",
                eventLoop,
                UpdateLane::Pace,
                tkm::msg::collector::Request_Type_GetProcEventStats,
                tkm::msg::monitor::SessionInfo_DataSource_ProcEvent,
                tkm::msg::monitor::Data_What_ProcEvent)
, m_procRegistry(procRegistry)
, m_updateRegistry(options->getFor(Options::Key::UpdateOnProcEvent) ==
                   tkmDefaults.valFor(Defaults::Val::True))
{
  try {
    setupSocket(options);
  } catch (...) {
    if (m_fd != -1) {
      ::close(m_fd);
    }
    throw;
  }

  lateSetup([this]() -> bool { return readEvents(); },
            m_fd,
            bswi::event::IPollable::Events::Level,
            bswi::event::IEventSource::Priority::Normal);

  // Without events the process list is not valid so we stop the main application
  setFinalize([this]() -> void {
    logWarn() << "ProcEvent kernel closed connection";
    if (m_updateRegistry) {
      logError() << "ProcEvent source lost. Terminate taskmonitor";
      m_eventLoop->stop();
    }
  });
}

ProcEvent::~ProcEvent()
{
  ::close(m_fd);
}

void ProcEvent::setupSocket(const std::shared_ptr<Options> &options)
{
  int txBufferSize, rxBufferSize;

  try {
    txBufferSize = std::stoi(options->getFor(Options::Key::TxBufferSize));
    rxBufferSize = std::stoi(options->getFor(Options::Key::RxBufferSize));
  } catch (std::exception &e) {
    throw std::runtime_error("Invalid TX/RX buffer size in configuration");
  }

  if ((m_fd = ::socket(PF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_CONNECTOR)) == -1) {
    throw std::runtime_error("Fail to create netlink socket");
  }

  if (setsockopt(m_fd, SOL_SOCKET, SO_RCVBUF, &rxBufferSize, sizeof(rxBufferSize)) == -1) {
    throw std::runtime_error("Fail to set netlink rx socket buffer size");
  }

  if (setsockopt(m_fd, SOL_SOCKET, SO_SNDBUF, &txBufferSize, sizeof(txBufferSize)) == -1) {
    throw std::runtime_error("Fail to set netlink tx socket buffer size");
  }

  struct sockaddr_nl addr = {};
  addr.nl_family = AF_NETLINK;
  addr.nl_groups = CN_IDX_PROC;
  addr.nl_pid = static_cast<unsigned int>(getpid());

  if (::bind(m_fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == -1) {
    throw std::runtime_error("Fail to bind netlink socket");
  }
}

void ProcEvent::setEventSource(bool enabled)
{
  if (enabled) {
    startMonitoring();
    m_eventLoop->addSource(shared_from_this(), bswi::event::IEventSource::Priority::Normal);
  } else {
    m_eventLoop->removeSource(shared_from_this());
  }
  m_procRegistry->setEventDriven(enabled && m_updateRegistry);
  MessageSource::setEventSource(enabled);
}

auto ProcEvent::readEvents() -> bool
{
  __attribute__((aligned(NLMSG_ALIGNTO))) char
      buffer[sizeof(struct nlmsghdr) + sizeof(struct cn_msg) + sizeof(struct proc_event)];
  constexpr auto headerSize = sizeof(struct nlmsghdr) + sizeof(struct cn_msg);

  for (size_t i = 0; i < MaxEventsBatch; i++) {
    const auto count = ::recv(m_fd, buffer, sizeof(buffer), MSG_DONTWAIT);

    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      if (errno == EAGAIN) {
        return true;
      }
      if (errno == ENOBUFS) {
        logWarn() << "ProcEvent NetLink buffer space error";
        // We lost events so we need to synchronize the process list
        m_procRegistry->pushRequest(
            {.action = tkm::strings::UpdateProcessList, .collector = nullptr});
        return true;
      }
      logError() << "NetLink process receive error: " << ::strerror(errno);
      return false;
    }

    if (static_cast<size_t>(count) > headerSize) {
      // The payload is not aligned for the 64bit fields and old kernels can send a shorter event
      struct proc_event event{};
      memcpy(&event, buffer + headerSize, static_cast<size_t>(count) - headerSize);
      processEvent(event);
    }
  }

  return true;
}

void ProcEvent::processEvent(const struct proc_event &event)
{
  const auto &data = event.event_data;

  switch (event.what) {
  case GET_EVENT_TYPE(PROC_EVENT_NONE):
    logDebug() << "ProcEvent Set mcast listen OK";
    break;
  case GET_EVENT_TYPE(PROC_EVENT_FORK):
    logDebug() << "proc.event[fork]: parent_pid=" << data.fork.parent_pid
               << " parent_tgid=" << data.fork.parent_tgid << " child_pid=" << data.fork.child_pid
               << " child_tgid=" << data.fork.child_tgid;
    m_data.set_fork_count(m_data.fork_count() + 1);
    // We only add a process entry in registry for processes
    if (m_updateRegistry && (data.fork.child_pid == data.fork.child_tgid)) {
      m_procRegistry->processForked(data.fork.child_tgid);
    }
    break;
  case GET_EVENT_TYPE(PROC_EVENT_EXEC):
    logDebug() << "proc.event[exec]: process_pid=" << data.exec.process_pid
               << " process_tgid=" << data.exec.process_tgid;
    m_data.set_exec_count(m_data.exec_count() + 1);
    if (m_updateRegistry) {
      m_procRegistry->processExecuted(data.exec.process_tgid);
    }
    break;
  case GET_EVENT_TYPE(PROC_EVENT_UID):
    logDebug() << "proc.event[uid]: process_pid=" << data.id.process_pid
               << " process_tgid=" << data.id.process_tgid << " ruid=" << data.id.r.ruid
               << " euid=" << data.id.e.euid;
    m_data.set_uid_count(m_data.uid_count() + 1);
    break;
  case GET_EVENT_TYPE(PROC_EVENT_GID):
    logDebug() << "proc.event[gid]: process_pid=" << data.id.process_pid
               << " process_tgid=" << data.id.process_tgid << " rgid=" << data.id.r.rgid
               << " egid=" << data.id.e.egid;
    m_data.set_gid_count(m_data.gid_count() + 1);
    break;
  case GET_EVENT_TYPE(PROC_EVENT_EXIT):
    logDebug() << "proc.event[exit]: process_pid=" << data.exit.process_pid
               << " process_tgid=" << data.exit.process_tgid
               << " exit_code=" << data.exit.exit_code;
    m_data.set_exit_count(m_data.exit_count() + 1);
    if (m_updateRegistry && (data.exit.process_pid == data.exit.process_tgid)) {
      m_procRegistry->processExited(data.exit.process_pid);
    }
    break;
  default:
    break;
  }
}

void ProcEvent::startMonitoring()
{
  __attribute__((aligned(NLMSG_ALIGNTO))) char
      msg_buf[sizeof(struct nlmsghdr) + sizeof(struct cn_msg) + sizeof(enum proc_cn_mcast_op)]{};
  auto *nl_hdr = reinterpret_cast<struct nlmsghdr *>(msg_buf);
  auto *cn_msg = reinterpret_cast<struct cn_msg *>(NLMSG_DATA(nl_hdr));
  auto *cn_mcast = reinterpret_cast<enum proc_cn_mcast_op *>(&cn_msg->data[0]);

  nl_hdr->nlmsg_len = sizeof(msg_buf);
  nl_hdr->nlmsg_pid = static_cast<uint32_t>(getpid());
  nl_hdr->nlmsg_type = NLMSG_DONE;

  cn_msg->id.idx = CN_IDX_PROC;
  cn_msg->id.val = CN_VAL_PROC;
  cn_msg->len = sizeof(enum proc_cn_mcast_op);

  *cn_mcast = PROC_CN_MCAST_LISTEN;

  if (::send(m_fd, &msg_buf, sizeof(msg_buf), 0) == -1) {
    throw std::runtime_error("Fail to request process events: " + std::string(strerror(errno)));
  }
}

} // namespace tkm::monitor
