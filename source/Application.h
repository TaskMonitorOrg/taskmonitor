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

#include "DataSourceRegistry.h"
#include "Options.h"
#include "ProcRegistry.h"
#include "StateManager.h"
#ifdef WITH_PROC_ACCT
#include "ProcAcct.h"
#endif
#ifdef WITH_JOB_CONTROL
#include "JobControl.h"
#endif
#ifdef WITH_TCP_SERVER
#include "TCPServer.h"
#endif
#ifdef WITH_UDS_SERVER
#include "UDSServer.h"
#endif

#include "IApplication.h"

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

  ~Application() override { appInstance = nullptr; }

  static auto getInstance() -> Application *
  {
    return appInstance == nullptr
               ? appInstance = new Application("TKM",
                                               "TaskMonitor Application",
                                               tkmDefaults.getFor(Defaults::Default::ConfPath))
               : appInstance;
  }

  // Can be called from any thread or from a signal handler
  void stop() final { m_mainEventLoop->stop(); }

  auto getOptions() -> const std::shared_ptr<Options> & { return m_options; }

private:
  void setLogLevel();
  void createProcessModules();
  void createSystemModules();
  void createServers();
  void enableUpdateLane(const std::string &name, IDataSource::UpdateLane lane, uint64_t interval);
  void startWatchdog();

  auto isEnabled(Options::Key key) -> bool
  {
    return m_options->getFor(key) == tkmDefaults.valFor(Defaults::Val::True);
  }

private:
  std::shared_ptr<Options> m_options = nullptr;
  std::shared_ptr<DataSourceRegistry> m_dataSources = nullptr;
  std::shared_ptr<StateManager> m_stateManager = nullptr;
  std::shared_ptr<ProcRegistry> m_procRegistry = nullptr;
#ifdef WITH_JOB_CONTROL
  std::shared_ptr<JobControl> m_jobControl = nullptr;
#endif
  bool m_profMode = false;

private:
  static Application *appInstance;
};

} // namespace tkm::monitor

#define App() tkm::monitor::Application::getInstance()
