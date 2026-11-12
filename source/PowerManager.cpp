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

#if __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif
#include <fstream>

#include <cstdlib>

namespace tkm::monitor
{

PowerManager::PowerManager(const std::shared_ptr<Options> &options)
: m_options(options)
{
}

static auto setSysWakeLock(const std::string &wakeLockName) -> bool
{
  auto status = false;
  if (fs::exists("/sys/power/wake_lock")) {
    std::ofstream fLock("/sys/power/wake_lock");
    fLock << wakeLockName;
    logDebug() << "TCP collectors wake lock enabled";
    status = true;
  } else {
    logWarn() << "Wake lock sysfs interface not available";
  }
  return status;
}

static auto unsetSysWakeLock(const std::string &wakeLockName) -> bool
{
  auto status = false;
  if (fs::exists("/sys/power/wake_unlock")) {
    std::ofstream fLock("/sys/power/wake_unlock");
    fLock << wakeLockName;
    logDebug() << "TCP collectors wake lock disabled";
    status = true;
  } else {
    logWarn() << "Wake unlock sysfs interface not available";
  }
  return status;
}

static auto execExternalCommand(const std::string &cmd) -> bool
{
  auto status = false;
  if (::system(cmd.c_str()) == 0) {
    logDebug() << "TCP collectors wake lock enabled via hook";
    status = true;
  } else {
    logWarn() << "Failed to execute wake lock enable command: " << cmd;
  }
  return status;
}

auto PowerManager::setWakeLock(State state) -> bool
{
  if (m_options->getFor(Options::Key::TCPActiveWakeLock) ==
      tkmDefaults.valFor(Defaults::Val::True)) {
    if (state == State::WakeLockEnable) {
      if (m_options->getFor(Options::Key::WakeLockType) ==
          tkmDefaults.valFor(Defaults::Val::Wakelock)) {
        return setSysWakeLock(m_wakeLockName);
      }
      if (m_options->getFor(Options::Key::WakeLockType) ==
          tkmDefaults.valFor(Defaults::Val::CmdHook)) {
        return execExternalCommand(m_options->getFor(Options::Key::WakeLockEnableCommand));
      }
      return false;
    }

    if (state == State::WakeLockDisable) {
      if (m_options->getFor(Options::Key::WakeLockType) ==
          tkmDefaults.valFor(Defaults::Val::Wakelock)) {
        return unsetSysWakeLock(m_wakeLockName);
      }
      if (m_options->getFor(Options::Key::WakeLockType) ==
          tkmDefaults.valFor(Defaults::Val::CmdHook)) {
        return execExternalCommand(m_options->getFor(Options::Key::WakeLockDisableCommand));
      }
      return false;
    }
  }
  return true;
}

} // namespace tkm::monitor