/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     TCPCollector Class
 * @details   Network TCP client implementation
 *-
 */

#pragma once

#include <string>

#include "ICollector.h"
#include "Options.h"

namespace tkm::monitor
{

class TCPCollector : public ICollector, public std::enable_shared_from_this<TCPCollector>
{
public:
  explicit TCPCollector(int fd);
  TCPCollector(TCPCollector const &) = delete;
  auto operator=(TCPCollector const &) -> TCPCollector & = delete;
  TCPCollector(TCPCollector &&) = delete;
  auto operator=(TCPCollector &&) -> TCPCollector & = delete;
  ~TCPCollector() override;

  auto getShared() -> std::shared_ptr<TCPCollector> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
};

} // namespace tkm::monitor
