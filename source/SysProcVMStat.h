/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcVMStat Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class SysProcVMStat final : public MessageSource<tkm::msg::monitor::SysProcVMStat>
{
public:
  explicit SysProcVMStat(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/vmstat"};
};

} // namespace tkm::monitor
