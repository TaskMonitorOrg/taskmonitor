/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Application Class
 * @details   Main application class
 *-
 */

#ifdef WITH_SYSTEMD
#include <systemd/sd-daemon.h>
#endif
#if __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif
#include <cerrno>
#include <cstring>
#include <unistd.h>

#include "Application.h"
#include "SysProcBuddyInfo.h"
#include "SysProcDiskStats.h"
#include "SysProcMemInfo.h"
#include "SysProcPressure.h"
#include "SysProcStat.h"
#include "SysProcWireless.h"
#include "Timer.h"
#ifdef WITH_POWER_MANAGER
#include "PowerManager.h"
#endif
#ifdef WITH_PROC_EVENT
#include "ProcEvent.h"
#endif
#ifdef WITH_STARTUP_DATA
#include "StartupData.h"
#endif
#ifdef WITH_VM_STAT
#include "SysProcVMStat.h"
#endif
#ifdef WITH_LOGGER
#include "SystemLogger.h"
#endif

#define USEC2SEC(x) (x / 1000000)

namespace tkm::monitor
{

Application *Application::appInstance = nullptr;

static auto isProfMode(const std::shared_ptr<tkm::monitor::Options> &opts) -> bool;

Application::Application(const std::string &name,
                         const std::string &description,
                         const std::string &configFile)
: bswi::app::IApplication(name, description)
{
  if (Application::appInstance != nullptr) {
    throw bswi::except::SingleInstance();
  }

  m_options = std::make_shared<Options>(configFile);
  m_profMode = isProfMode(m_options);
  setLogLevel();

  // Set update lanes intervals based on runtime mode
  if (m_profMode) {
    logInfo() << "Profiling mode enabled";
  }
  const auto fastInterval = std::stoul(m_options->getFor(
      m_profMode ? Options::Key::ProfModeFastLaneInt : Options::Key::ProdModeFastLaneInt));
  const auto paceInterval = std::stoul(m_options->getFor(
      m_profMode ? Options::Key::ProfModePaceLaneInt : Options::Key::ProdModePaceLaneInt));
  const auto slowInterval = std::stoul(m_options->getFor(
      m_profMode ? Options::Key::ProfModeSlowLaneInt : Options::Key::ProdModeSlowLaneInt));
  logDebug() << "Update lanes interval fast=" << fastInterval << " pace=" << paceInterval
             << " slow=" << slowInterval;

  m_dataSources = std::make_shared<DataSourceRegistry>(
      fastInterval, paceInterval, slowInterval, isEnabled(Options::Key::SuspendIfIdle));

  // Create state manager
  std::shared_ptr<PowerManager> powerManager = nullptr;
#ifdef WITH_POWER_MANAGER
  powerManager = std::make_shared<PowerManager>(m_options);
#endif
  m_stateManager = std::make_shared<StateManager>(m_options, getEventLoop(), powerManager);
  m_stateManager->setEventSource();

  // The order of the data sources is the order announced in the session info
  createProcessModules();
  createSystemModules();
  createServers();

  enableUpdateLane("FastLaneTimer", IDataSource::UpdateLane::Fast, fastInterval);
  enableUpdateLane("PaceLaneTimer", IDataSource::UpdateLane::Pace, paceInterval);
  enableUpdateLane("SlowLaneTimer", IDataSource::UpdateLane::Slow, slowInterval);

  // Enable watchdog timer
  startWatchdog();

  // After init we can lower or priority if configured in production mode
  if (!m_profMode && isEnabled(Options::Key::SelfLowerPriority)) {
    errno = 0;
    if ((nice(19) == -1) && (errno != 0)) {
      logWarn() << "Failed to set nice value. Error: " << strerror(errno);
    }
  }

  appInstance = this;
}

void Application::setLogLevel()
{
  // Our own logger, not the tkm::Logger client from libtaskmonitor
  using bswi::log::Logger;

  static const std::pair<const char *, Logger::Message::Type> levels[] = {
      {"debug", Logger::Message::Type::Debug},
      {"info", Logger::Message::Type::Info},
      {"notice", Logger::Message::Type::Notice},
      {"warn", Logger::Message::Type::Warn},
      {"error", Logger::Message::Type::Error},
      {"fatal", Logger::Message::Type::Fatal},
  };
  const auto option = m_options->getFor(Options::Key::LogLevel);
  auto logLevel = Logger::Message::Type::Verbose;

  for (const auto &[levelName, level] : levels) {
    if (option.rfind(levelName, 0) == 0) {
      logLevel = level;
    }
  }
  Logger::setLogLevel(logLevel);
}

void Application::createProcessModules()
{
  std::shared_ptr<ProcAcct> procAcct = nullptr;

#ifdef WITH_PROC_ACCT
  if (m_profMode && isEnabled(Options::Key::EnableProcAcct)) {
    try {
      procAcct = std::make_shared<ProcAcct>(m_options, getEventLoop());
      procAcct->setEventSource();
    } catch (const std::exception &e) {
      logError() << "ProcAcct not available. Exception: " << e.what();
    }
  }
#endif

  m_procRegistry = std::make_shared<ProcRegistry>(m_options, getEventLoop(), procAcct);
  m_procRegistry->setEventSource();
  m_dataSources->add(m_procRegistry);

#ifdef WITH_PROC_EVENT
  // Start to receive events before reading the existing processes to not miss any process
  if (isEnabled(Options::Key::EnableProcEvent)) {
    try {
      auto procEvent = std::make_shared<ProcEvent>(m_options, getEventLoop(), m_procRegistry);
      procEvent->setEventSource();
      m_dataSources->add(procEvent);
    } catch (const std::exception &e) {
      logError() << "ProcEvent not available, scan procfs for processes. Exception: " << e.what();
    }
  }
#endif

  if (isEnabled(Options::Key::ReadProcAtInit)) {
    logDebug() << "Read existing proc entries";
    m_procRegistry->updateProcessList();
  }

#ifdef WITH_JOB_CONTROL
  if (isEnabled(Options::Key::EnableJobControl)) {
    m_jobControl = std::make_shared<JobControl>(m_options, getEventLoop(), m_procRegistry);
    m_jobControl->setEventSource();
    m_jobControl->pushRequest({.action = JobControl::Action::Connect, .arg = ""});
    m_jobControl->pushRequest({.action = JobControl::Action::Cleanup, .arg = ""});
  }
#endif
}

void Application::createSystemModules()
{
  const auto enable = [this](const std::shared_ptr<DataSource> &source) {
    source->setEventSource();
    m_dataSources->add(source);
  };

  std::shared_ptr<StartupData> startupData = nullptr;
#ifdef WITH_STARTUP_DATA
  if (m_profMode && isEnabled(Options::Key::EnableStartupData)) {
    startupData = std::make_shared<StartupData>(m_options, getEventLoop());
    enable(startupData);
  }
#endif

  if (fs::exists("/proc/stat")) {
    enable(std::make_shared<SysProcStat>(getEventLoop(), startupData));
  }
  if (fs::exists("/proc/meminfo")) {
    enable(std::make_shared<SysProcMemInfo>(getEventLoop(), startupData));
  }
  if (fs::exists("/proc/pressure")) {
    enable(std::make_shared<SysProcPressure>(getEventLoop(), startupData));
  }
  if (fs::exists("/proc/diskstats")) {
    enable(std::make_shared<SysProcDiskStats>(getEventLoop()));
  }
  if (fs::exists("/proc/buddyinfo")) {
    enable(std::make_shared<SysProcBuddyInfo>(getEventLoop()));
  }
  if (fs::exists("/proc/net/wireless")) {
    enable(std::make_shared<SysProcWireless>(getEventLoop()));
  }
#ifdef WITH_VM_STAT
  if (isEnabled(Options::Key::EnableSysProcVMStat) && fs::exists("/proc/vmstat")) {
    enable(std::make_shared<SysProcVMStat>(getEventLoop()));
  }
#endif
#ifdef WITH_LOGGER
  try {
    enable(std::make_shared<SystemLogger>(m_options, getEventLoop(), m_procRegistry));
  } catch (const std::exception &e) {
    logError() << "SystemLogger not available. Exception: " << e.what();
  }
#endif
}

void Application::createServers()
{
  const auto start = [](const std::shared_ptr<SocketServer> &server) {
    try {
      server->start();
    } catch (const std::exception &e) {
      logError() << "Fail to start " << server->getName() << ". Exception: " << e.what();
    }
  };

#ifdef WITH_TCP_SERVER
  if (m_profMode && isEnabled(Options::Key::EnableTCPServer)) {
    start(std::make_shared<TCPServer>(m_options, getEventLoop(), m_stateManager, m_dataSources));
  }
#endif
#ifdef WITH_UDS_SERVER
  if (isEnabled(Options::Key::EnableUDSServer)) {
    start(std::make_shared<UDSServer>(m_options, getEventLoop(), m_stateManager, m_dataSources));
  }
#endif
}

void Application::enableUpdateLane(const std::string &name,
                                   IDataSource::UpdateLane lane,
                                   uint64_t interval)
{
  auto timer = std::make_shared<Timer>(name, [this, lane]() -> bool {
    if (!m_stateManager->getLaneUpdateSuspended()) {
      m_dataSources->update(lane);
    }
    return true;
  });
  timer->start(interval, true);
  addEventSource(timer);
}

void Application::startWatchdog()
{
#ifdef WITH_SYSTEMD
  uint64_t usec = 0;
  int status;

  status = sd_watchdog_enabled(0, &usec);
  if (status > 0) {
    logDebug() << "Systemd watchdog enabled with timeout seconds: " << USEC2SEC(usec);

    auto timer = std::make_shared<Timer>("Watchdog", []() -> bool {
      if (sd_notify(0, "WATCHDOG=1") < 0) {
        logWarn() << "Fail to send the heartbeet to systemd";
      } else {
        logDebug() << "Watchdog heartbeat sent";
      }

      return true;
    });

    timer->start((usec / 2), true);
    addEventSource(timer);
  } else {
    if (status == 0) {
      logInfo() << "Systemd watchdog disabled";
    } else {
      logWarn() << "Fail to get the systemd watchdog status";
    }
  }
#else
  logDebug() << "Watchdog build time disabled";
#endif
}

static auto isProfMode(const std::shared_ptr<tkm::monitor::Options> &opts) -> bool
{
  auto profCond = opts->getFor(Options::Key::ProfModeIfPath);
  if (profCond != tkmDefaults.valFor(Defaults::Val::None)) {
    if (fs::exists(profCond)) {
      return true;
    }
  }
  return false;
}

} // namespace tkm::monitor
