/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcWireless Class
 * @details   Collect and report information from /proc/net/wireless
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class SysProcWireless final : public MessageSource<tkm::msg::monitor::SysProcWireless>
{
public:
  explicit SysProcWireless(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/net/wireless"};
};

} // namespace tkm::monitor
