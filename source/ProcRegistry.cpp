/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcRegistry Class
 * @details   ProcEntry registry
 *-
 */

#include "ProcRegistry.h"
#include "Helpers.h"
#include "Logger.h"
#ifdef WITH_PROC_ACCT
#include "ProcAcct.h"
#endif

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <iterator>
#include <utility>

namespace tkm::monitor
{

static auto getExportList(bool withProcAcct) -> std::vector<IDataSource::Export>
{
  std::vector<IDataSource::Export> exports = {
      {tkm::msg::collector::Request_Type_GetProcInfo,
       tkm::strings::CollectAndSendProcInfo,
       IDataSource::UpdateLane::Pace,
       tkm::msg::monitor::SessionInfo_DataSource_ProcInfo},
      {tkm::msg::collector::Request_Type_GetContextInfo,
       tkm::strings::CollectAndSendContextInfo,
       IDataSource::UpdateLane::Pace,
       tkm::msg::monitor::SessionInfo_DataSource_ContextInfo},
  };
  if (withProcAcct) {
    exports.push_back({tkm::msg::collector::Request_Type_GetProcAcct,
                       tkm::strings::CollectAndSendProcAcct,
                       IDataSource::UpdateLane::Slow,
                       tkm::msg::monitor::SessionInfo_DataSource_ProcAcct});
  }
  return exports;
}

ProcRegistry::ProcRegistry(const std::shared_ptr<Options> &options,
                           const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                           const std::shared_ptr<ProcAcct> &procAcct)
: DataSource("ProcRegistry", eventLoop, UpdateLane::Any, getExportList(procAcct != nullptr))
, m_options(options)
, m_procAcct(procAcct)
{
  if (m_options->hasConfigFile()) {
    for (const auto &prop : m_options->getConfigFile()->getProperties("blacklist", -1)) {
      m_blacklist.push_back(prop.key);
    }
  }
}

auto ProcRegistry::requestHandler(const Request &request) -> bool
{
  if (request.action == tkm::strings::UpdateProcessList) {
    updateProcessList();
  } else if (request.action == tkm::strings::CollectAndSendProcInfo) {
    sendProcInfo(request.collector);
  } else if (request.action == tkm::strings::CollectAndSendProcAcct) {
    sendProcAcct(request.collector);
  } else if (request.action == tkm::strings::CollectAndSendContextInfo) {
    sendContextInfo(request.collector);
  } else {
    logError() << "ProcRegistry: Unknown action request: " << request.action;
    return false;
  }
  return true;
}

void ProcRegistry::updateProcessList()
{
  auto *dir = ::opendir("/proc");
  if (dir == nullptr) {
    logError() << "Fail to read /proc directory: " << ::strerror(errno);
    return;
  }

  std::set<int> pids;
  while (const auto *entry = ::readdir(dir)) {
    if ((entry->d_name[0] >= '1') && (entry->d_name[0] <= '9')) {
      pids.insert(std::atoi(entry->d_name));
    }
  }
  ::closedir(dir);

  // Remove the entries for the processes which don't exist anymore
  for (auto it = m_procList.begin(); it != m_procList.end();) {
    it = (pids.count(it->first) == 0) ? m_procList.erase(it) : std::next(it);
  }

  m_pendingPids.clear();
  for (const auto pid : pids) {
    if (m_procList.count(pid) == 0) {
      addProcEntry(pid);
    }
  }
}

void ProcRegistry::refreshProcessList()
{
  if (!m_eventDriven) {
    updateProcessList();
  }
}

void ProcRegistry::processForked(int pid)
{
  m_procList.erase(pid); // the kernel can reuse the PID
  m_pendingPids.insert(pid);
}

void ProcRegistry::processExecuted(int pid)
{
  m_pendingPids.insert(pid); // the process name is changed
}

void ProcRegistry::processExited(int pid)
{
  m_pendingPids.erase(pid);
  m_procList.erase(pid);
}

void ProcRegistry::resolvePending()
{
  for (const auto pid : std::exchange(m_pendingPids, {})) {
    addProcEntry(pid);
  }
}

void ProcRegistry::addProcEntry(int pid)
{
  const auto stat = ProcStat::read(pid);

  if (!stat.has_value() || stat->name.empty() || isBlacklisted(stat->name)) {
    m_procList.erase(pid);
    return;
  }

  auto &entry = m_procList[pid];
  if ((entry != nullptr) && entry->isSameProcess(*stat)) {
    entry->setName(stat->name);
    return;
  }

  entry = std::make_shared<ProcEntry>(pid, *stat, m_options);
  logDebug() << "Add process monitoring for pid=" << pid << " name=" << entry->getName()
             << " context=" << entry->getData().ctx_name();
}

void ProcRegistry::remProcEntry(int pid)
{
  processExited(pid);
}

auto ProcRegistry::getProcList() -> const ProcessList &
{
  resolvePending();
  return m_procList;
}

auto ProcRegistry::getProcEntry(int pid) -> std::shared_ptr<ProcEntry>
{
  const auto &procList = getProcList();
  const auto it = procList.find(pid);
  return (it != procList.end()) ? it->second : nullptr;
}

auto ProcRegistry::isBlacklisted(const std::string &name) -> bool
{
  return std::any_of(m_blacklist.begin(), m_blacklist.end(), [&name](const std::string &prefix) {
    return name.rfind(prefix, 0) == 0;
  });
}

auto ProcRegistry::update(UpdateLane lane) -> bool
{
  refreshProcessList();

  // We update ProcInfo data on Pace interval and ProcAcct on Slow interval
  if (lane == UpdateLane::Pace) {
    updateProcInfo();
  } else if (lane == UpdateLane::Slow) {
    updateProcAcct();
  }

  return true;
}

auto ProcRegistry::update() -> bool
{
  update(UpdateLane::Pace);
  updateProcAcct();
  return true;
}

void ProcRegistry::updateProcInfo()
{
  resolvePending();

  for (auto it = m_procList.begin(); it != m_procList.end();) {
    const auto name = it->second->getName();
    const auto keep = it->second->update() &&
                      ((it->second->getName() == name) || !isBlacklisted(it->second->getName()));
    it = keep ? std::next(it) : m_procList.erase(it);
  }
}

void ProcRegistry::updateProcAcct()
{
#ifdef WITH_PROC_ACCT
  if ((m_procAcct == nullptr) || (getCollectorCount() == 0)) {
    return;
  }

  for (const auto &[pid, entry] : getProcList()) {
    if (!m_procAcct->requestTaskAcct(entry)) {
      return; // accounting not available, try again on next update
    }
  }
#endif
}

void ProcRegistry::sendProcInfo(const std::shared_ptr<ICollector> &collector)
{
  m_procInfo.Clear();
  for (const auto &[pid, entry] : getProcList()) {
    m_procInfo.add_entry()->CopyFrom(entry->getData());
  }
  collector->sendData(makeData(tkm::msg::monitor::Data_What_ProcInfo, m_procInfo));
}

void ProcRegistry::sendProcAcct(const std::shared_ptr<ICollector> &collector)
{
#ifdef WITH_PROC_ACCT
  for (const auto &[pid, entry] : getProcList()) {
    if (entry->getAcct().ac_pid() != 0) { // skip if we have no data yet
      collector->queueData(makeData(tkm::msg::monitor::Data_What_ProcAcct, entry->getAcct()));
    }
  }
  collector->flush();
#else
  static_cast<void>(collector);
#endif
}

void ProcRegistry::sendContextInfo(const std::shared_ptr<ICollector> &collector)
{
  std::map<uint64_t, tkm::msg::monitor::ContextInfoEntry> contexts;

  for (const auto &[pid, entry] : getProcList()) {
    const auto &info = entry->getData();
    auto &context = contexts[info.ctx_id()];

    // Prefer a resolved name
    if (context.ctx_name().empty() || (context.ctx_name() == "unknown")) {
      context.set_ctx_name(info.ctx_name());
    }
    context.set_ctx_id(info.ctx_id());
    context.set_total_cpu_time(context.total_cpu_time() + info.cpu_time());
    context.set_total_cpu_percent(context.total_cpu_percent() + info.cpu_percent());
    context.set_total_mem_rss(context.total_mem_rss() + info.mem_rss());
    context.set_total_mem_pss(context.total_mem_pss() + info.mem_pss());
    context.set_total_fd_count(context.total_fd_count() + info.fd_count());
  }

  tkm::msg::monitor::ContextInfo contextInfo;
  for (const auto &[id, context] : contexts) {
    contextInfo.add_entry()->CopyFrom(context);
  }
  collector->sendData(makeData(tkm::msg::monitor::Data_What_ContextInfo, contextInfo));
}

} // namespace tkm::monitor
