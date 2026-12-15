/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Syslog levels
 * @details   Map the syslog levels to logger message types
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

namespace tkm::logadapter
{

// Used for the journal PRIORITY field and for the syslog messages severity
inline auto syslogLevelToType(int level) -> tkm::Logger::Message::Type
{
  using Type = tkm::Logger::Message::Type;

  switch (level) {
  case 0: // emerg
  case 1: // alert
  case 2: // crit
    return Type::Fatal;
  case 3:
    return Type::Error;
  case 4:
    return Type::Warn;
  case 5:
    return Type::Notice;
  case 7:
    return Type::Debug;
  default:
    return Type::Info;
  }
}

} // namespace tkm::logadapter
