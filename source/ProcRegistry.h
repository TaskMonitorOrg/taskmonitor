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

#include <cstdint>
#include <string>

#include "ContextEntry.h"
#include "ICollector.h"
#include "Options.h"
#include "ProcEntry.h"

#include "../bswinfra/source/AsyncQueue.h"
#include "../bswinfra/source/SafeList.h"

using namespace bswi::event;

namespace tkm::monitor
{

class ProcRegistry : public IDataSource, public std::enable_shared_from_this<ProcRegistry>
{
public:
  enum class Action {
    CommitProcList,
    CommitContextList,
    CollectAndSendProcAcct,
    CollectAndSendProcInfo,
    CollectAndSendContextInfo
  };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit ProcRegistry(const std::shared_ptr<Options> &options);
  ProcRegistry(ProcRegistry const &) = delete;
  auto operator=(ProcRegistry const &) -> ProcRegistry & = delete;
  ProcRegistry(ProcRegistry &&) = delete;
  auto operator=(ProcRegistry &&) -> ProcRegistry & = delete;
  virtual ~ProcRegistry() = default;

public:
  auto getShared() -> std::shared_ptr<ProcRegistry> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
  void initFromProc();

  void addProcEntry(int pid);
  void updProcEntry(int pid);
  void remProcEntry(int pid, bool sync = false);
  void remProcEntry(const std::string &name, bool sync = false);
  auto getProcEntry(int pid) -> const std::shared_ptr<ProcEntry>;
  auto getProcEntry(const std::string &name) -> const std::shared_ptr<ProcEntry>;
  auto getProcList() -> bswi::util::SafeList<std::shared_ptr<ProcEntry>> & { return m_procList; }
  auto getContextList() -> bswi::util::SafeList<std::shared_ptr<ContextEntry>> &
  {
    return m_contextList;
  }
  void updContextEntryName(uint64_t ctxId, const std::string &name);

  auto pushRequest(ProcRegistry::Request &request) -> int;
  void updateProcessList();
  auto update(UpdateLane lane) -> bool final;
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;
  auto getProcNameForPID(int pid) -> std::string;
  auto isBlacklisted(const std::string &name) -> bool;
  void createProcessEntry(int pid, const std::string &name);

private:
  bswi::util::SafeList<std::shared_ptr<ContextEntry>> m_contextList{"ProcRegistryContextList"};
  bswi::util::SafeList<std::shared_ptr<ProcEntry>> m_procList{"ProcRegistryProcList"};
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
};

} // namespace tkm::monitor
