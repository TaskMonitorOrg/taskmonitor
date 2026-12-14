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

#include "StateManager.h"
#include "Logger.h"
#ifdef WITH_POWER_MANAGER
#include "PowerManager.h"
#endif

#include <algorithm>
#include <chrono>

namespace tkm::monitor
{

StateManager::StateManager(const std::shared_ptr<Options> &options,
                           const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                           const std::shared_ptr<PowerManager> &powerManager)
: QueueModule("StateManager", eventLoop)
, m_powerManager(powerManager)
, m_collectorTimeout(std::stoul(options->getFor(Options::Key::CollectorInactiveTimeout)))
{
  m_collectorsTimer = std::make_shared<bswi::event::Timer>("CollectorsStateTimer", [this]() {
    removeInactiveCollectors();
    return true;
  });
  // Check more often than the timeout, otherwise a collector can be inactive for twice the timeout
  m_collectorsTimer->start(m_collectorTimeout / 4, true);

  // Request to update the wake lock state on startup
  pushRequest({.action = Action::UpdateWakeLock, .collector = nullptr});
}

StateManager::~StateManager()
{
  m_eventLoop->removeSource(m_collectorsTimer);
}

void StateManager::setEventSource(bool enabled)
{
  QueueModule::setEventSource(enabled);
  if (enabled) {
    m_eventLoop->addSource(m_collectorsTimer, bswi::event::IEventSource::Priority::Normal);
  } else {
    m_eventLoop->removeSource(m_collectorsTimer);
  }
}

auto StateManager::requestHandler(const Request &request) -> bool
{
  switch (request.action) {
  case Action::MonitorCollector:
    m_activeCollectors.push_back(request.collector);
    return updateWakeLock();
  case Action::RemoveCollector:
    // No effect if the event source is already removed
    m_eventLoop->removeSource(request.collector);
    m_activeCollectors.erase(
        std::remove(m_activeCollectors.begin(), m_activeCollectors.end(), request.collector),
        m_activeCollectors.end());
    return updateWakeLock();
  case Action::UpdateWakeLock:
    return updateWakeLock();
  case Action::SuspendLaneUpdate:
    m_laneUpdateSuspended = true;
    return true;
  case Action::ResumeLaneUpdate:
    m_laneUpdateSuspended = false;
    return true;
  default:
    break;
  }

  logError() << "Unknown action request";
  return false;
}

void StateManager::removeInactiveCollectors()
{
  const auto timeNow = std::chrono::steady_clock::now();

  for (const auto &collector : m_activeCollectors) {
    if ((timeNow - collector->getLastUpdateTime()) >
        std::chrono::microseconds(m_collectorTimeout)) {
      logWarn() << "Collector " << collector->getName()
                << " is inactive. Remove collector connection";
      pushRequest({.action = Action::RemoveCollector, .collector = collector});
    }
  }
}

auto StateManager::updateWakeLock() -> bool
{
#ifdef WITH_POWER_MANAGER
  const bool enable =
      std::any_of(m_activeCollectors.begin(), m_activeCollectors.end(), [](const auto &collector) {
        return collector->getType() == ICollector::Type::TCP;
      });

  if ((m_powerManager == nullptr) || (m_wakeLockState == enable)) {
    return true;
  }
  if (!m_powerManager->setWakeLock(enable ? PowerManager::State::WakeLockEnable
                                          : PowerManager::State::WakeLockDisable)) {
    return false;
  }
  m_wakeLockState = enable;
#endif
  return true;
}

} // namespace tkm::monitor
