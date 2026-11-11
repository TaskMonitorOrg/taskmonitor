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

#pragma once

#include "IDataSource.h"
#include "Options.h"

#include "ProcRegistry.h"
#include "StateManager.h"
#include "SysProcBuddyInfo.h"
#include "SysProcDiskStats.h"
#include "SysProcMemInfo.h"
#include "SysProcPressure.h"
#include "SysProcStat.h"
#include "SysProcWireless.h"
#ifdef WITH_POWER_MANAGER
#include "PowerManager.h"
#endif
#ifdef WITH_PROC_ACCT
#include "ProcAcct.h"
#endif
#ifdef WITH_PROC_EVENT
#include "ProcEvent.h"
#endif
#ifdef WITH_STARTUP_DATA
#include "StartupData.h"
#endif
#ifdef WITH_JOB_CONTROL
#include "JobControl.h"
#endif
#ifdef WITH_VM_STAT
#include "SysProcVMStat.h"
#endif
#ifdef WITH_TCP_SERVER
#include "TCPServer.h"
#endif
#ifdef WITH_UDS_SERVER
#include "UDSServer.h"
#endif
#ifdef WITH_UDP_SENDER
#include "UDPSender.h"
#endif

#include "IApplication.h"
#include "SafeList.h"
#include "Timer.h"

namespace tkm::monitor
{

class Application final : public bswi::app::IApplication
{
public:
  explicit Application(const std::string &name,
                       const std::string &description,
                       const std::string &configFile);
  Application(Application const &) = delete;
  auto operator=(Application const &) -> Application & = delete;
  Application(Application &&) = delete;
  auto operator=(Application &&) -> Application & = delete;

  ~Application() override
  {
    this->stop();
    appInstance = nullptr;
  }

  static auto getInstance() -> Application *
  {
    return appInstance == nullptr
               ? appInstance = new Application("TKM",
                                               "TaskMonitor Application",
                                               tkmDefaults.getFor(Defaults::Default::ConfPath))
               : appInstance;
  }

  void stop() final
  {
    if (m_running) {
      m_mainEventLoop->stop();
    }
  }
#ifdef WITH_TCP_SERVER
  auto getTCPServer() -> const std::shared_ptr<TCPServer> { return m_netServer; }
#endif
#ifdef WITH_UDS_SERVER
  auto getUDSServer() -> const std::shared_ptr<UDSServer> { return m_udsServer; }
#endif
#ifdef WITH_UDP_SENDER
  auto getUDPSender() -> const std::shared_ptr<UDPSender> { return m_udpSender; }
#endif
  auto getProcRegistry() -> const std::shared_ptr<ProcRegistry> { return m_procRegistry; }
  auto getStateManager() -> const std::shared_ptr<StateManager> { return m_stateManager; }
#ifdef WITH_POWER_MANAGER
  auto getPowerManager() -> const std::shared_ptr<PowerManager> { return m_powerManager; }
#endif
#ifdef WITH_PROC_ACCT
  auto getProcAcct() -> const std::shared_ptr<ProcAcct> { return m_procAcct; }
#endif
#ifdef WITH_PROC_EVENT
  auto getProcEvent() -> const std::shared_ptr<ProcEvent> { return m_procEvent; }
#endif
#ifdef WITH_STARTUP_DATA
  auto getStartupData() -> const std::shared_ptr<StartupData> { return m_startupData; }
#endif
#ifdef WITH_VM_STAT
  auto getSysProcVMStat() -> const std::shared_ptr<SysProcVMStat> { return m_sysProcVMStat; }
#endif
#ifdef WITH_JOB_CONTROL
  auto getJobControl(void) -> const std::shared_ptr<JobControl> { return m_jobControl; }
#endif
  auto getOptions() -> const std::shared_ptr<Options> { return m_options; }
  auto getSysProcStat() -> const std::shared_ptr<SysProcStat> { return m_sysProcStat; }
  auto getSysProcMemInfo() -> const std::shared_ptr<SysProcMemInfo> { return m_sysProcMemInfo; }
  auto getSysProcWireless() -> const std::shared_ptr<SysProcWireless> { return m_sysProcWireless; }
  auto getSysProcDiskStats() -> const std::shared_ptr<SysProcDiskStats>
  {
    return m_sysProcDiskStats;
  }
  auto getSysProcPressure() -> const std::shared_ptr<SysProcPressure> { return m_sysProcPressure; }
  auto getSysProcBuddyInfo() -> const std::shared_ptr<SysProcBuddyInfo>
  {
    return m_sysProcBuddyInfo;
  }
  auto hasConfigFile() -> bool { return m_options->hasConfigFile(); }
  auto getConfigFile() -> const std::shared_ptr<bswi::kf::KeyFile>
  {
    return m_options->getConfigFile();
  }

  void incProcAcctCollectorCounter() { m_procAcctCollectorCounter++; }
  void decProcAcctCollectorCounter() { m_procAcctCollectorCounter--; }
  auto getProcAcctCollectorCounter() -> unsigned short { return m_procAcctCollectorCounter; }

  auto getFastLaneInterval() -> uint64_t { return m_fastLaneInterval; }
  auto getPaceLaneInterval() -> uint64_t { return m_paceLaneInterval; }
  auto getSlowLaneInterval() -> uint64_t { return m_slowLaneInterval; }

private:
  void startWatchdog();
  void enableUpdateLanes();
  void collectAndSendRequest(IDataSource &dataSource, IDataSource::UpdateLane lane);

private:
#ifdef WITH_TCP_SERVER
  std::shared_ptr<TCPServer> m_netServer = nullptr;
#endif
#ifdef WITH_UDS_SERVER
  std::shared_ptr<UDSServer> m_udsServer = nullptr;
#endif
#ifdef WITH_UDP_SENDER
  std::shared_ptr<UDPSender> m_udpSender = nullptr;
#endif
  std::shared_ptr<StateManager> m_stateManager = nullptr;
#ifdef WITH_POWER_MANAGER
  std::shared_ptr<PowerManager> m_powerManager = nullptr;
#endif
#ifdef WITH_PROC_ACCT
  std::shared_ptr<ProcAcct> m_procAcct = nullptr;
#endif
#ifdef WITH_PROC_EVENT
  std::shared_ptr<ProcEvent> m_procEvent = nullptr;
#endif
#ifdef WITH_STARTUP_DATA
  std::shared_ptr<StartupData> m_startupData = nullptr;
#endif
#ifdef WITH_VM_STAT
  std::shared_ptr<SysProcVMStat> m_sysProcVMStat = nullptr;
#endif
#ifdef WITH_JOB_CONTROL
  std::shared_ptr<JobControl> m_jobControl = nullptr;
#endif
  std::shared_ptr<Options> m_options = nullptr;
  std::shared_ptr<ProcRegistry> m_procRegistry = nullptr;
  std::shared_ptr<SysProcStat> m_sysProcStat = nullptr;
  std::shared_ptr<SysProcMemInfo> m_sysProcMemInfo = nullptr;
  std::shared_ptr<SysProcDiskStats> m_sysProcDiskStats = nullptr;
  std::shared_ptr<SysProcPressure> m_sysProcPressure = nullptr;
  std::shared_ptr<SysProcBuddyInfo> m_sysProcBuddyInfo = nullptr;
  std::shared_ptr<SysProcWireless> m_sysProcWireless = nullptr;
  std::atomic<unsigned short> m_procAcctCollectorCounter = 0;

private:
  bswi::util::SafeList<std::shared_ptr<IDataSource>> m_dataSources{"DataSourceList"};
  std::shared_ptr<Timer> m_fastLaneTimer = nullptr;
  std::shared_ptr<Timer> m_paceLaneTimer = nullptr;
  std::shared_ptr<Timer> m_slowLaneTimer = nullptr;
  uint64_t m_fastLaneInterval = 10000000;
  uint64_t m_paceLaneInterval = 30000000;
  uint64_t m_slowLaneInterval = 60000000;

private:
  static Application *appInstance;
};

} // namespace tkm::monitor

#define App() tkm::monitor::Application::getInstance()
