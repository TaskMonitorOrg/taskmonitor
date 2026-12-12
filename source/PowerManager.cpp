/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     PowerManager Class
 * @details   Manage and update power management states of the service
 *-
 */

#include "PowerManager.h"
#include "Logger.h"

#include <cstdlib>
#include <fstream>

namespace tkm::monitor
{

constexpr auto WakeLockName = "taskmonitor";

PowerManager::PowerManager(const std::shared_ptr<Options> &options)
: m_options(options)
{
}

static auto writeWakeLockName(const std::string &path) -> bool
{
  std::ofstream file(path);
  return file.is_open() && (file << WakeLockName << std::flush);
}

auto PowerManager::setWakeLock(State state) -> bool
{
  if (m_options->getFor(Options::Key::TCPActiveWakeLock) !=
      tkmDefaults.valFor(Defaults::Val::True)) {
    return true;
  }

  const bool enable = (state == State::WakeLockEnable);
  const auto type = m_options->getFor(Options::Key::WakeLockType);
  auto status = false;

  if (type == tkmDefaults.valFor(Defaults::Val::Wakelock)) {
    status = writeWakeLockName(enable ? "/sys/power/wake_lock" : "/sys/power/wake_unlock");
  } else if (type == tkmDefaults.valFor(Defaults::Val::CmdHook)) {
    const auto command = m_options->getFor(enable ? Options::Key::WakeLockEnableCommand
                                                  : Options::Key::WakeLockDisableCommand);
    status = (::system(command.c_str()) == 0);
  } else {
    logError() << "Unknown wake lock type: " << type;
    return false;
  }

  if (status) {
    logDebug() << "TCP collectors wake lock " << (enable ? "enabled" : "disabled") << " via "
               << type;
  } else {
    logWarn() << "Fail to " << (enable ? "enable" : "disable") << " wake lock via " << type;
  }

  return status;
}

} // namespace tkm::monitor
