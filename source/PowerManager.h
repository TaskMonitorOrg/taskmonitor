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

#pragma once

#include "Options.h"

namespace tkm::monitor
{

class PowerManager : public std::enable_shared_from_this<PowerManager>
{
public:
  enum class State {
    WakeLockEnable,
    WakeLockDisable
  };

public:
  explicit PowerManager(const std::shared_ptr<Options> &options);
  PowerManager(PowerManager const &) = delete;
  auto operator=(PowerManager const &) -> PowerManager & = delete;
  PowerManager(PowerManager &&) = delete;
  auto operator=(PowerManager &&) -> PowerManager & = delete;
  virtual ~PowerManager() = default;

public:
  auto getShared() -> std::shared_ptr<PowerManager> { return shared_from_this(); }
  auto setWakeLock(State state) -> bool;

private:
  const std::string m_wakeLockName{"taskmonitor"};
  std::shared_ptr<Options> m_options = nullptr;
};

} // namespace tkm::monitor
