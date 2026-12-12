/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcMemInfo Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class StartupData;

class SysProcMemInfo final : public MessageSource<tkm::msg::monitor::SysProcMemInfo>
{
public:
  explicit SysProcMemInfo(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                          const std::shared_ptr<StartupData> &startupData = nullptr);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/meminfo"};
  std::shared_ptr<StartupData> m_startupData = nullptr;
};

} // namespace tkm::monitor
