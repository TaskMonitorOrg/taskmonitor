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
#include <string>
#include <taskmonitor/taskmonitor.h>

#include "IDataSource.h"
#include "Logger.h"

namespace tkm::monitor
{

class ProcEntry : public IDataSource, public std::enable_shared_from_this<ProcEntry>
{
public:
  explicit ProcEntry(int pid, const std::string &name);
  ProcEntry(ProcEntry const &) = delete;
  auto operator=(ProcEntry const &) -> ProcEntry & = delete;
  ProcEntry(ProcEntry &&) = delete;
  auto operator=(ProcEntry &&) -> ProcEntry & = delete;
  virtual ~ProcEntry() = default;

public:
  enum class State {
    Running,
    Sleeping,
    Waiting,
    Zombie,
    Stopped,
    TracingStop,
    Paging,
    Dead,
    Wakekill,
    Waking,
    Parked,
    Idle,
    Unknown
  };

  auto getShared() -> std::shared_ptr<ProcEntry> { return shared_from_this(); }
  auto update(const std::string &sourceName) -> bool override;
  auto update() -> bool final;

  auto pushRequest(IDataSource::Request &request) -> int final 
  { 
    logError() << "Push request not supported in ProcEntry. Request data from ProcRegistry";
    return -1; 
  };

#ifdef WITH_PROC_ACCT
  auto getAcct() -> tkm::msg::monitor::ProcAcct & { return m_acct; }
  void setAcct(tkm::msg::monitor::ProcAcct &acct) { m_acct.CopyFrom(acct); }
  auto getUpdateProcAcctPending() -> bool { return m_updateProcAcctPending; }
  void setUpdateProcAcctPending(bool state) { m_updateProcAcctPending = state; }
#endif

  virtual auto getState() -> ProcEntry::State;

  auto getData() -> tkm::msg::monitor::ProcInfoEntry & { return m_info; }
  void setData(tkm::msg::monitor::ProcInfoEntry &proc) { m_info.CopyFrom(proc); }

  auto getName() -> const std::string & { return m_info.comm(); }
  void setName(const std::string &name) { m_info.set_comm(name); }
  auto getPid() -> int { return m_pid; }
  auto getContextId() -> uint64_t { return m_info.ctx_id(); }
  auto getContextName() -> std::string { return m_info.ctx_name(); }

protected:
  virtual void initInfoData();
  virtual auto updateInfoData() -> bool;
  virtual auto readProcStat() -> bool;
  virtual auto readProcSmapsRollup() -> bool;
  virtual auto countFileDescriptors() -> bool;
#ifdef WITH_PROC_ACCT
  auto updateProcAcct() -> bool;
#endif
  auto updateProcInfo() -> bool;

private:
  std::chrono::time_point<std::chrono::steady_clock> m_lastUpdateTime{};
  tkm::msg::monitor::ProcInfoEntry m_info;
#ifdef WITH_PROC_ACCT
  tkm::msg::monitor::ProcAcct m_acct;
  bool m_updateProcAcctPending = false;
#endif
#if defined(WITH_LXC) || defined(WITH_CGROUPS_CONTEXT)
  size_t m_contextNameResolveCount = 0;
#endif
  int m_pid = 0;
};

} // namespace tkm::monitor
