/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2023
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     StateManager Class
 * @details   Manage and update internal states of the service
 *-
 */

#pragma once

#include <string>

#include "ICollector.h"
#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"
#include "../bswinfra/source/SafeList.h"
#include "../bswinfra/source/Timer.h"

using namespace bswi::event;

namespace tkm::monitor
{

class StateManager : public std::enable_shared_from_this<StateManager>
{
public:
  enum class Action {
    MonitorCollector,
    RemoveCollector,
    UpdateWakeLock,
    UpdateProcessList,
    SuspendLaneUpdate,
    ResumeLaneUpdate
  };

  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
    std::map<Defaults::Arg, std::string> args;
  };

public:
  explicit StateManager(const std::shared_ptr<Options> &options);
  StateManager(StateManager const &) = delete;
  auto operator=(StateManager const &) -> StateManager & = delete;
  StateManager(StateManager &&) = delete;
  auto operator=(StateManager &&) -> StateManager & = delete;
  virtual ~StateManager() = default;

public:
  auto getShared() -> std::shared_ptr<StateManager> { return shared_from_this(); }
  void setEventSource(bool enabled = true);

  auto getActiveCollectorList() -> bswi::util::SafeList<std::shared_ptr<ICollector>> &
  {
    return m_activeCollectorList;
  }
  auto getLaneUpdateSuspended() -> bool { return m_laneUpdateSuspended; }
  void setLaneUpdateSuspended(const bool state) { m_laneUpdateSuspended = state; }
  auto pushRequest(StateManager::Request &request) -> int;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  bswi::util::SafeList<std::shared_ptr<ICollector>> m_activeCollectorList{"ActiveCollectorList"};
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Timer> m_collectorsTimer = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  bool m_laneUpdateSuspended = false;
};

} // namespace tkm::monitor
