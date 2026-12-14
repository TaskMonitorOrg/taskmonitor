/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SocketServer Class
 * @details   Base class for servers accepting collector connections
 *-
 */

#pragma once

#include <memory>
#include <string>

#include "DataSourceRegistry.h"
#include "ICollector.h"
#include "IEventLoop.h"
#include "Options.h"
#include "Pollable.h"
#include "StateManager.h"

namespace tkm::monitor
{

class SocketServer : public bswi::event::Pollable, public std::enable_shared_from_this<SocketServer>
{
public:
  SocketServer(SocketServer const &) = delete;
  auto operator=(SocketServer const &) -> SocketServer & = delete;
  SocketServer(SocketServer &&) = delete;
  auto operator=(SocketServer &&) -> SocketServer & = delete;

  // Start to listen for collectors. Throws if the server cannot be started.
  void start();
  void stop();

protected:
  explicit SocketServer(const std::string &name,
                        ICollector::Type type,
                        const std::shared_ptr<Options> &options,
                        const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                        const std::shared_ptr<StateManager> &stateManager,
                        const std::shared_ptr<DataSourceRegistry> &dataSources);
  ~SocketServer() override;

  // Create the socket and bind to the server address
  virtual auto createSocket() -> int = 0;
  // If enabled the collectors are disconnected when inactive
  virtual auto monitorCollectors() -> bool { return true; }

private:
  auto acceptCollector() -> bool;
  void setSendBufferSize(int fd);

protected:
  std::shared_ptr<Options> m_options = nullptr;

private:
  std::shared_ptr<bswi::event::IEventLoop> m_eventLoop = nullptr;
  std::shared_ptr<StateManager> m_stateManager = nullptr;
  std::shared_ptr<DataSourceRegistry> m_dataSources = nullptr;
  ICollector::Type m_type;
};

} // namespace tkm::monitor
