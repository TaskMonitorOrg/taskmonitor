/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcDiskStats Class
 * @details   Collect and report information from /proc/diskstats
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class SysProcDiskStats final : public MessageSource<tkm::msg::monitor::SysProcDiskStats>
{
public:
  explicit SysProcDiskStats(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/diskstats"};
};

} // namespace tkm::monitor
