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

#include "SysProcBuddyInfo.h"

namespace tkm::monitor
{

SysProcBuddyInfo::SysProcBuddyInfo(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: MessageSource("SysProcBuddyInfo",
                eventLoop,
                UpdateLane::Slow,
                tkm::msg::collector::Request_Type_GetSysProcBuddyInfo,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcBuddyInfo,
                tkm::msg::monitor::Data_What_SysProcBuddyInfo)
{
}

auto SysProcBuddyInfo::updateStats() -> bool
{
  auto content = m_file.read();
  tkm::msg::monitor::SysProcBuddyInfo info;

  // Line format: "Node 0, zone   Normal   4590   3214 ..."
  while (!content.empty()) {
    auto line = nextLine(content);
    std::string name;
    std::string data;

    auto token = nextToken(line);
    for (; !token.empty() && (token != "zone"); token = nextToken(line)) {
      name.append(token);
    }
    if (token.empty()) {
      continue;
    }
    if (!name.empty()) {
      name.pop_back(); // remove comma after name
    }

    const auto zone = nextToken(line);
    for (token = nextToken(line); !token.empty(); token = nextToken(line)) {
      data.append(token).append(" ");
    }

    auto *node = info.add_node();
    node->set_name(name);
    node->set_zone(std::string(zone));
    node->set_data(data);
  }
  m_data.Swap(&info);

  return true;
}

} // namespace tkm::monitor
