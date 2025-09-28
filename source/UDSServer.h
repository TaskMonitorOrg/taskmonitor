/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     UDSServer Class
 * @details   Unix domain server server
 *-
 */

#pragma once

#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "Options.h"

#include "../bswinfra/source/Pollable.h"

using namespace bswi::event;

namespace tkm::monitor
{

class UDSServer : public Pollable, public std::enable_shared_from_this<UDSServer>
{
public:
  explicit UDSServer(const std::shared_ptr<Options> &options);
  UDSServer(UDSServer const &) = delete;
  auto operator=(UDSServer const &) -> UDSServer & = delete;
  UDSServer(UDSServer &&) = delete;
  auto operator=(UDSServer &&) -> UDSServer & = delete;
  ~UDSServer() override;

  auto getShared() -> std::shared_ptr<UDSServer> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
  void start();
  void stop();

private:
  std::shared_ptr<Options> m_options = nullptr;
  struct sockaddr_un m_addr{};
  int m_sockFd = -1;
};

} // namespace tkm::monitor
