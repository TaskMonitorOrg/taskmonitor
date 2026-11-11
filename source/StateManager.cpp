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
#include "Application.h"
#include "ICollector.h"

namespace tkm::monitor
{

static auto doMonitorCollector(const std::shared_ptr<StateManager> &mgr,
                               const StateManager::Request &rq) -> bool;
static auto doRemoveCollector(const std::shared_ptr<StateManager> &mgr,
                              const StateManager::Request &rq) -> bool;
static auto doUpdateWakeLock(const std::shared_ptr<StateManager> &mgr) -> bool;
static auto doSuspendLaneUpdate(const std::shared_ptr<StateManager> &mgr) -> bool;
static auto doResumeLaneUpdate(const std::shared_ptr<StateManager> &mgr) -> bool;
static auto doUpdateProcessList() -> bool;

StateManager::StateManager(const std::shared_ptr<Options> &options)
: m_options(options)
{
  const auto collectorTimeout =
      std::stoul(m_options->getFor(Options::Key::CollectorInactiveTimeout));

  m_queue = std::make_shared<AsyncQueue<Request>>(
      "StateManagerEventQueue",
      [this](const Request &request) -> bool { return requestHandler(request); });

  m_collectorsTimer =
      std::make_shared<Timer>("CollectorsStateTimer", [this, collectorTimeout]() -> bool {
        const auto timeNow = std::chrono::steady_clock::now();
        using USec = std::chrono::microseconds;

        m_activeCollectorList.foreach (
            [this, &timeNow, collectorTimeout](const std::shared_ptr<ICollector> &entry) -> void {
              auto durationUs =
                  std::chrono::duration_cast<USec>(timeNow - entry->getLastUpdateTime()).count();

              if (static_cast<unsigned long>(durationUs) > collectorTimeout) {
                const std::map<Defaults::Arg, std::string> reqArgs{
                    std::make_pair<Defaults::Arg, std::string>(
                        Defaults::Arg::WithEventSource,
                        std::string(tkmDefaults.argFor(Defaults::Arg::WithEventSource)))};

                logWarn() << "Collector " << entry->getName()
                          << " is inactive. Remove collector connection";
                StateManager::Request rq = {.action = StateManager::Action::RemoveCollector,
                                            .collector = entry,
                                            .args = reqArgs};
                pushRequest(rq);
              }
            });

        return true;
      });

  m_collectorsTimer->start(collectorTimeout, true);

  // Request to update the wake lock state on startup
  StateManager::Request rq = {.action = StateManager::Action::UpdateWakeLock,
                              .collector = nullptr,
                              .args = std::map<Defaults::Arg, std::string>()};
  pushRequest(rq);
}

auto StateManager::pushRequest(Request &request) -> int
{
  return m_queue->push(request);
}

void StateManager::setEventSource(bool enabled)
{
  if (enabled) {
    App()->addEventSource(m_queue);
    App()->addEventSource(m_collectorsTimer);
  } else {
    App()->remEventSource(m_queue);
    App()->remEventSource(m_collectorsTimer);
  }
}

auto StateManager::requestHandler(const StateManager::Request &request) -> bool
{
  switch (request.action) {
  case StateManager::Action::MonitorCollector:
    return doMonitorCollector(getShared(), request);
  case StateManager::Action::RemoveCollector:
    return doRemoveCollector(getShared(), request);
  case StateManager::Action::UpdateWakeLock:
    return doUpdateWakeLock(getShared());
  case StateManager::Action::SuspendLaneUpdate:
    return doSuspendLaneUpdate(getShared());
  case StateManager::Action::ResumeLaneUpdate:
    return doResumeLaneUpdate(getShared());
  case StateManager::Action::UpdateProcessList:
    return doUpdateProcessList();
  default:
    break;
  }

  logError() << "Unknown action request";
  return false;
}

static auto doMonitorCollector(const std::shared_ptr<StateManager> &mgr,
                               const StateManager::Request &rq) -> bool
{
  mgr->getActiveCollectorList().append(rq.collector, true);

  // Update wake lock
  if (rq.collector->getType() == ICollector::Type::TCP) {
    StateManager::Request wrq = {.action = StateManager::Action::UpdateWakeLock,
                                 .collector = rq.collector,
                                 .args = std::map<Defaults::Arg, std::string>()};
    mgr->pushRequest(wrq);
  }
  return true;
}

static auto doRemoveCollector(const std::shared_ptr<StateManager> &mgr,
                              const StateManager::Request &rq) -> bool
{
  // Remove the event source if requested
  if (rq.args.count(Defaults::Arg::WithEventSource)) {
    App()->remEventSource(rq.collector);
  }

  // Remove our reference
  mgr->getActiveCollectorList().remove(rq.collector, true);

  // Update wake lock
  if (rq.collector->getType() == ICollector::Type::TCP) {
    StateManager::Request wrq = {.action = StateManager::Action::UpdateWakeLock,
                                 .collector = rq.collector,
                                 .args = std::map<Defaults::Arg, std::string>()};
    mgr->pushRequest(wrq);
  }

  return true;
}

static auto doUpdateWakeLock(const std::shared_ptr<StateManager> &mgr) -> bool
{
#ifdef WITH_POWER_MANAGER
  if (App()->getOptions()->getFor(Options::Key::TCPActiveWakeLock) ==
      tkmDefaults.valFor(Defaults::Val::True)) {
    bool haveTcpCollector = false;

    mgr->getActiveCollectorList().foreach (
        [&haveTcpCollector](const std::shared_ptr<ICollector> &entry) {
          if (entry->getType() == ICollector::Type::TCP) {
            haveTcpCollector = true;
          }
        });

    return App()->getPowerManager()->setWakeLock(haveTcpCollector
                                                     ? PowerManager::State::WakeLockEnable
                                                     : PowerManager::State::WakeLockDisable);
  }
#else
  static_cast<void>(mgr);
#endif
  return true;
}

static auto doUpdateProcessList() -> bool
{
  if (App()->getProcRegistry() != nullptr) {
    App()->getProcRegistry()->updateProcessList();
  }
  return true;
}

static auto doSuspendLaneUpdate(const std::shared_ptr<StateManager> &mgr) -> bool
{
  mgr->setLaneUpdateSuspended(true);
  return true;
}

static auto doResumeLaneUpdate(const std::shared_ptr<StateManager> &mgr) -> bool
{
  mgr->setLaneUpdateSuspended(false);
  return true;
}

} // namespace tkm::monitor
