/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     UDSServer Class
 * @details   Unix domain server
 *-
 */

#include <sys/socket.h>

#include "Helpers.h"
#include "Logger.h"
#include "UDSServer.h"

namespace tkm::monitor
{

UDSServer::UDSServer(const std::shared_ptr<Options> &options,
                     const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                     const std::shared_ptr<StateManager> &stateManager,
                     const std::shared_ptr<DataSourceRegistry> &dataSources)
: SocketServer("UDSServer", ICollector::Type::UDS, options, eventLoop, stateManager, dataSources)
{
}

auto UDSServer::monitorCollectors() -> bool
{
  return m_options->getFor(Options::Key::UDSMonitorCollectorInactivity) ==
         tkmDefaults.valFor(Defaults::Val::True);
}

auto UDSServer::createSocket() -> int
{
  const auto sockPath = m_options->getFor(Options::Key::UDSServerSocketPath);
  const int fd = tkm::createUnixSocket(sockPath, SOCK_STREAM);

  logInfo() << "UDSServer listening on " << sockPath;
  return fd;
}

} // namespace tkm::monitor
