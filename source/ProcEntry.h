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
#include <optional>
#include <string>
#include <string_view>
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
  auto getNStgid() -> uint32_t { return m_info.nstgid(); }
  auto getCtxId() -> uint32_t { return m_info.ctx_id(); }
  auto getCtxName() -> const std::string & { return m_info.ctx_name(); }
  auto getName() -> const std::string & { return m_info.comm(); }
  void setName(const std::string &name) { m_info.set_comm(name); }
  auto getData() -> const tkm::msg::types::ProcInfoEntry & { return m_info; }

  // The right most NStgid value from /proc/<pid>/status content (the TGID in the process namespace)
  static auto parseNStgid(std::string_view status) -> std::optional<uint32_t>;

#ifdef WITH_PROC_ACCT
  auto getAcct() -> tkm::msg::types::ProcAcct & { return m_acct; }
#endif

private:
  void updateCPUInfo(const ProcStat &stat);
  void updateMemInfo(const ProcStat &stat);
  void updateFDCount();
  void updateContext();
  void updateNStgid();

private:
  std::shared_ptr<Options> m_options = nullptr;
  std::chrono::time_point<std::chrono::steady_clock> m_lastUpdateTime{};
  tkm::msg::types::ProcInfoEntry m_info;
#ifdef WITH_PROC_ACCT
  tkm::msg::types::ProcAcct m_acct;
#endif
  uint64_t m_startTime = 0;
  int m_pid = 0;
  unsigned m_contextRetryCount = 0;
  bool m_countFDs = false;
};

} // namespace tkm::monitor
