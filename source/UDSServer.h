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

#pragma once

#include "SocketServer.h"

namespace tkm::monitor
{

class UDSServer final : public SocketServer
{
public:
  explicit UDSServer(const std::shared_ptr<Options> &options,
                     const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                     const std::shared_ptr<StateManager> &stateManager,
                     const std::shared_ptr<DataSourceRegistry> &dataSources);

private:
  auto createSocket() -> int final;
  auto monitorCollectors() -> bool final;
};

} // namespace tkm::monitor
