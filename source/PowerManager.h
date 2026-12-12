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

#include <memory>

#include "Options.h"

namespace tkm::monitor
{

class PowerManager
{
public:
  enum class State { WakeLockEnable, WakeLockDisable };

public:
  explicit PowerManager(const std::shared_ptr<Options> &options);
  PowerManager(PowerManager const &) = delete;
  auto operator=(PowerManager const &) -> PowerManager & = delete;
  PowerManager(PowerManager &&) = delete;
  auto operator=(PowerManager &&) -> PowerManager & = delete;
  ~PowerManager() = default;

public:
  auto setWakeLock(State state) -> bool;

private:
  std::shared_ptr<Options> m_options = nullptr;
};

} // namespace tkm::monitor
