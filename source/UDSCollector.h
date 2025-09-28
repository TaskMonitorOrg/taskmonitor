/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     UDSCollector Class
 * @details   Network UDS client implementation
 *-
 */

#pragma once

#include <string>

#include "ICollector.h"
#include "Options.h"

namespace tkm::monitor
{

class UDSCollector : public ICollector, public std::enable_shared_from_this<UDSCollector>
{
public:
  explicit UDSCollector(int fd);
  UDSCollector(UDSCollector const &) = delete;
  auto operator=(UDSCollector const &) -> UDSCollector & = delete;
  UDSCollector(UDSCollector &&) = delete;
  auto operator=(UDSCollector &&) -> UDSCollector & = delete;
  ~UDSCollector() override;

  auto getShared() -> std::shared_ptr<UDSCollector> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
};

} // namespace tkm::monitor
