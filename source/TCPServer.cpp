/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     TCPServer Class
 * @details   Server listening to TCPCollector connections
 *-
 */

#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

#include "Logger.h"
#include "TCPServer.h"

namespace tkm::monitor
{

TCPServer::TCPServer(const std::shared_ptr<Options> &options,
                     const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                     const std::shared_ptr<StateManager> &stateManager,
                     const std::shared_ptr<DataSourceRegistry> &dataSources)
: SocketServer("TCPServer", ICollector::Type::TCP, options, eventLoop, stateManager, dataSources)
{
}

static auto resolveAddress(const std::string &address) -> struct in_addr
{
  struct addrinfo hints{};
  struct addrinfo *result = nullptr;

  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;

  const auto status = ::getaddrinfo(address.c_str(), nullptr, &hints, &result);
  if (status != 0) {
    throw std::runtime_error("TCPServer cannot resolve address '" + address +
                             "'. Error: " + ::gai_strerror(status));
  }

  struct sockaddr_in resolved{};
  memcpy(&resolved, result->ai_addr, sizeof(resolved));
  ::freeaddrinfo(result);

  return resolved.sin_addr;
}

auto TCPServer::createSocket() -> int
{
  const auto address = m_options->getFor(Options::Key::TCPServerAddress);
  struct sockaddr_in addr{};
  int port = -1;

  try {
    port = std::stoi(m_options->getFor(Options::Key::TCPServerPort));
  } catch (const std::exception &e) {
    port = std::stoi(tkmDefaults.getFor(Defaults::Default::TCPServerPort));
    logWarn() << "Cannot convert port number from config: " << e.what();
  }

  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = INADDR_ANY;
  if (address != "any") {
    addr.sin_addr = resolveAddress(address);
  }

  const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (fd < 0) {
    throw std::runtime_error("Fail to create TCPServer socket");
  }

  const int enable = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
  setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &enable, sizeof(enable));

  if (::bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == -1) {
    const std::string reason = ::strerror(errno);
    ::close(fd);
    throw std::runtime_error("TCPServer bind failed on port: " + std::to_string(port) +
                             ". Error: " + reason);
  }
  logInfo() << "TCPServer listening on port: " << port;

  return fd;
}

} // namespace tkm::monitor
