/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEntry Class
 * @details   Represent per process statistics
 *-
 */

#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <taskmonitor/taskmonitor.h>

#include "Options.h"
#include "ProcStat.h"

namespace tkm::monitor
{

class ProcEntry
{
public:
  explicit ProcEntry(int pid, const ProcStat &stat, const std::shared_ptr<Options> &options);
  ProcEntry(ProcEntry const &) = delete;
  auto operator=(ProcEntry const &) -> ProcEntry & = delete;
  ProcEntry(ProcEntry &&) = delete;
  auto operator=(ProcEntry &&) -> ProcEntry & = delete;
  ~ProcEntry() = default;

public:
  // Update process info. Returns false if the process doesn't exist anymore.
  auto update() -> bool;

  auto isStopped() -> bool;
  auto isSameProcess(const ProcStat &stat) -> bool { return stat.startTime == m_startTime; }

  auto getPid() -> int { return m_pid; }
  auto getName() -> const std::string & { return m_info.comm(); }
  void setName(const std::string &name) { m_info.set_comm(name); }
  auto getData() -> const tkm::msg::monitor::ProcInfoEntry & { return m_info; }

#ifdef WITH_PROC_ACCT
  auto getAcct() -> tkm::msg::monitor::ProcAcct & { return m_acct; }
#endif

private:
  void updateCPUInfo(const ProcStat &stat);
  void updateMemInfo(const ProcStat &stat);
  void updateFDCount();
  void updateContext();

private:
  std::shared_ptr<Options> m_options = nullptr;
  std::chrono::time_point<std::chrono::steady_clock> m_lastUpdateTime{};
  tkm::msg::monitor::ProcInfoEntry m_info;
#ifdef WITH_PROC_ACCT
  tkm::msg::monitor::ProcAcct m_acct;
#endif
  uint64_t m_startTime = 0;
  int m_pid = 0;
  unsigned m_contextRetryCount = 0;
  bool m_countFDs = false;
};

} // namespace tkm::monitor
