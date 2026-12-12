/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2024
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     JobControl Class
 * @details   Manage external processes STOP/CONTINUE signals
 *-
 */

#pragma once

#include <atomic>
#include <memory>
#include <sdbus-c++/IConnection.h> // NOLINT
#include <sdbus-c++/sdbus-c++.h>   // NOLINT
#include <set>
#include <string>

#include "Options.h"
#include "ProcRegistry.h"
#include "QueueModule.h"

namespace tkm::monitor
{

enum class JobAction { Connect, RegisterSignal, Trigger, Cleanup };

struct JobRequest {
  JobAction action;
  std::string arg;
};

class JobControl final : public QueueModule<JobRequest>,
                         public std::enable_shared_from_this<JobControl>
{
public:
  using Action = JobAction;
  using Request = JobRequest;

  explicit JobControl(const std::shared_ptr<Options> &options,
                      const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                      const std::shared_ptr<ProcRegistry> &procRegistry);

private:
  using ProcessNames = std::set<std::string>;

  auto requestHandler(const Request &request) -> bool final;

  auto resetConnection() -> bool;
  auto registerForGroupSignal() -> bool;
  auto requestTrigger(const std::string &groupName) -> bool; // called from DBus threads
  auto triggerGroup(const std::string &groupName) -> bool;
  auto triggerCleanup() -> bool;
  void sendSignal(const ProcessNames &names, int signum, bool stoppedOnly = false);

private:
  std::shared_ptr<Options> m_options = nullptr;
  std::shared_ptr<ProcRegistry> m_procRegistry = nullptr;
  std::atomic<bool> m_inProgress = false;
  // The object and proxy must be destroyed before the connection
  std::unique_ptr<sdbus::IConnection> m_sdbusConnection = nullptr;
  std::unique_ptr<sdbus::IObject> m_sdbusObject = nullptr;
  std::unique_ptr<sdbus::IProxy> m_sdbusSignalProxy = nullptr;
};

} // namespace tkm::monitor
