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

#include <memory>
#include <optional>
#include <vector>

#include "ICollector.h"
#include "Options.h"
#include "QueueModule.h"
#include "Timer.h"

namespace tkm::monitor
{

enum class StateAction {
  MonitorCollector,
  RemoveCollector,
  UpdateWakeLock,
  SuspendLaneUpdate,
  ResumeLaneUpdate
};

struct StateRequest {
  StateAction action;
  std::shared_ptr<ICollector> collector;
};

class PowerManager;

class StateManager final : public QueueModule<StateRequest>
{
public:
  using Action = StateAction;
  using Request = StateRequest;

  explicit StateManager(const std::shared_ptr<Options> &options,
                        const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                        const std::shared_ptr<PowerManager> &powerManager = nullptr);
  ~StateManager() final;

public:
  void setEventSource(bool enabled = true) final;
  auto getLaneUpdateSuspended() -> bool { return m_laneUpdateSuspended; }

private:
  auto requestHandler(const Request &request) -> bool final;
  void removeInactiveCollectors();
  auto updateWakeLock() -> bool;

private:
  std::shared_ptr<PowerManager> m_powerManager = nullptr;
  std::shared_ptr<bswi::event::Timer> m_collectorsTimer = nullptr;
  std::vector<std::shared_ptr<ICollector>> m_activeCollectors;
  std::optional<bool> m_wakeLockState;
  uint64_t m_collectorTimeout;
  bool m_laneUpdateSuspended = false;
};

} // namespace tkm::monitor
