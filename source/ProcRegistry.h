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

#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "DataSource.h"
#include "Options.h"
#include "ProcEntry.h"

namespace tkm::monitor
{

class ProcAcct;

class ProcRegistry final : public DataSource
{
public:
  using ProcessList = std::map<int, std::shared_ptr<ProcEntry>>;

  explicit ProcRegistry(const std::shared_ptr<Options> &options,
                        const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                        const std::shared_ptr<ProcAcct> &procAcct = nullptr);

public:
  // Synchronize the list with the existing processes from procfs
  void updateProcessList();

  // Scan procfs for the existing processes if we don't receive process events
  void refreshProcessList();

  // If enabled the process list is updated from process events and not by scanning procfs
  void setEventDriven(bool enabled) { m_eventDriven = enabled; }
  void processForked(int pid);
  void processExecuted(int pid);
  void processExited(int pid);

  void addProcEntry(int pid);
  void remProcEntry(int pid);
  auto getProcEntry(int pid) -> std::shared_ptr<ProcEntry>;
  auto getProcList() -> const ProcessList &;

  auto update(UpdateLane lane) -> bool final;
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool final;
  void resolvePending();
  void updateProcInfo();
  void updateProcAcct();
  void sendProcInfo(const std::shared_ptr<ICollector> &collector);
  void sendProcAcct(const std::shared_ptr<ICollector> &collector);
  void sendContextInfo(const std::shared_ptr<ICollector> &collector);
  auto isBlacklisted(const std::string &name) -> bool;

private:
  std::shared_ptr<Options> m_options = nullptr;
  std::shared_ptr<ProcAcct> m_procAcct = nullptr;
  std::vector<std::string> m_blacklist; // process name prefixes
  ProcessList m_procList;
  // Processes reported by events and not yet read from procfs. We delay the read until the data is
  // needed because most of the new processes will exec or exit shortly.
  std::set<int> m_pendingPids;
  tkm::msg::monitor::ProcInfo m_procInfo; // reused to avoid allocations for each request
  bool m_eventDriven = false;
};

} // namespace tkm::monitor
