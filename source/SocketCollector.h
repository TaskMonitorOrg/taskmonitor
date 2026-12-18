/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SocketCollector Class
 * @details   Collector connected via TCP or UNIX domain socket
 *-
 */

#pragma once

#include <memory>

#include "DataSourceRegistry.h"
#include "ICollector.h"
#include "Options.h"
#include "StateManager.h"

namespace tkm::monitor
{

class SocketCollector final : public ICollector,
                              public std::enable_shared_from_this<SocketCollector>
{
public:
  explicit SocketCollector(int fd,
                           ICollector::Type type,
                           const std::shared_ptr<Options> &options,
                           const std::shared_ptr<StateManager> &stateManager,
                           const std::shared_ptr<DataSourceRegistry> &dataSources);
  ~SocketCollector() final;

private:
  auto readRequests() -> bool;
  auto handleRequest(const tkm::msg::collector::Request &request) -> bool;
  auto createSession() -> bool;
  auto startCollecting(const tkm::msg::collector::Request &request) -> bool;
  auto checkConnection() -> bool;

private:
  std::shared_ptr<Options> m_options = nullptr;
  // These modules own the active collectors
  std::weak_ptr<StateManager> m_stateManager;
  std::weak_ptr<DataSourceRegistry> m_dataSources;
  unsigned m_incompleteReads = 0;
};

} // namespace tkm::monitor
