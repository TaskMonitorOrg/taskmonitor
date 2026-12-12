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

#include <memory>
#include <string>

#include "IApplication.h"
#include "Options.h"

namespace tkm::monitor
{

// Provides only the options and the event loop. The tests create the modules.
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

  static auto getInstance() -> Application * { return appInstance; }

  void stop() final { m_mainEventLoop->stop(); }
  auto getOptions() -> const std::shared_ptr<Options> & { return m_options; }

private:
  std::shared_ptr<Options> m_options = nullptr;

private:
  static Application *appInstance;
};

} // namespace tkm::monitor

#define App() tkm::monitor::Application::getInstance()
