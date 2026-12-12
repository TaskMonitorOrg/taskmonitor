/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcPresure Class
 * @details   Collect and report PSI information
 *-
 */

#pragma once

#include <deque>
#include <string>
#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class StartupData;

class SysProcPressure final : public MessageSource<tkm::msg::monitor::SysProcPressure>
{
public:
  explicit SysProcPressure(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                           const std::shared_ptr<StartupData> &startupData = nullptr);

private:
  auto updateStats() -> bool final;

private:
  using PSIData = tkm::msg::monitor::PSIData;

  struct Resource {
    Resource(const std::string &path, PSIData *someData, PSIData *fullData)
    : file(path)
    , some(someData)
    , full(fullData)
    {
    }
    ProcFile file;
    PSIData *some;
    PSIData *full;
  };

  void addResource(const std::string &name, PSIData *some, PSIData *full);

private:
  std::deque<Resource> m_resources;
  std::shared_ptr<StartupData> m_startupData = nullptr;
};

} // namespace tkm::monitor
