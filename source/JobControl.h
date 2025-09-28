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

#include <sdbus-c++/IConnection.h>
#include <sdbus-c++/sdbus-c++.h>
#include <string>

#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"

using namespace bswi::event;

namespace tkm::monitor
{

class JobControl : public std::enable_shared_from_this<JobControl>
{
public:
  enum class Action { Connect, RegisterSignal, Trigger, Cleanup };

  using Request = struct Request {
    Action action;
    std::string arg;
  };

public:
  explicit JobControl(const std::shared_ptr<Options> &options);
  JobControl(JobControl const &) = delete;
  auto operator=(JobControl const &) -> JobControl & = delete;
  JobControl(JobControl &&) = delete;
  auto operator=(JobControl &&) -> JobControl & = delete;
  virtual ~JobControl() = default;

public:
  JobControl(JobControl const &) = delete;
  void operator=(JobControl const &) = delete;

public:
  auto getShared() -> std::shared_ptr<JobControl> { return shared_from_this(); }
  void setEventSource(bool enabled = true);

  auto resetConnection() -> bool;
  auto triggerCleanup() -> bool;
  auto registerForGroupSignal() -> bool;
  auto triggerGroup(const std::string &groupName) -> bool;

  void setInProgress(const bool state) { m_inProgress = state; }
  auto getInProgress() -> bool { return m_inProgress; }

  auto getRegistered() -> bool { return m_registered; }
  auto getSDBusObject() -> std::unique_ptr<sdbus::IObject> & { return m_sdbusObject; }

  auto pushRequest(JobControl::Request &request) -> int;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  std::unique_ptr<sdbus::IConnection> m_sdbusConnection = nullptr;
  std::unique_ptr<sdbus::IObject> m_sdbusObject = nullptr;
  std::unique_ptr<sdbus::IProxy> m_sdbusSignalProxy = nullptr;
  std::atomic<bool> m_inProgress = false;
  bool m_registered = false;
};

} // namespace tkm::monitor
