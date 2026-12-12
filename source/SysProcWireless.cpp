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

#include "SysProcWireless.h"

namespace tkm::monitor
{

SysProcWireless::SysProcWireless(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: MessageSource("SysProcWireless",
                eventLoop,
                UpdateLane::Slow,
                tkm::msg::collector::Request_Type_GetSysProcWireless,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcWireless,
                tkm::msg::monitor::Data_What_SysProcWireless)
{
}

auto SysProcWireless::updateStats() -> bool
{
  auto content = m_file.read();
  tkm::msg::monitor::SysProcWireless wireless;

  // Skip header lines
  nextLine(content);
  nextLine(content);

  while (!content.empty()) {
    auto line = nextLine(content);
    auto *interface = wireless.add_ifw();

    auto name = nextToken(line);
    if (!name.empty()) {
      name.remove_suffix(1); // remove the colon after name
    }

    interface->set_name(std::string(name));
    interface->set_status(std::string(nextToken(line)));
    interface->set_quality_link(nextNumber<int32_t>(line));
    interface->set_quality_level(nextNumber<int32_t>(line));
    interface->set_quality_noise(nextNumber<int32_t>(line));
    interface->set_discarded_nwid(nextNumber<uint32_t>(line));
    interface->set_discarded_crypt(nextNumber<uint32_t>(line));
    interface->set_discarded_frag(nextNumber<uint32_t>(line));
    interface->set_discarded_retry(nextNumber<uint32_t>(line));
    interface->set_discarded_misc(nextNumber<uint32_t>(line));
    interface->set_missed_beacon(nextNumber<uint32_t>(line));
  }
  m_data.Swap(&wireless);

  return true;
}

} // namespace tkm::monitor
