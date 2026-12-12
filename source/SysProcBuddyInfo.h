/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcBuddyInfo Class
 * @details   Collect and report information from /proc/buddyinfo
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class SysProcBuddyInfo final : public MessageSource<tkm::msg::monitor::SysProcBuddyInfo>
{
public:
  explicit SysProcBuddyInfo(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/buddyinfo"};
};

} // namespace tkm::monitor
