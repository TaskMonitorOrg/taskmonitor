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

#include <cerrno>
#include <cstring>
#if __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif
#include <stdexcept>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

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
  const fs::path sockPath(m_options->getFor(Options::Key::UDSServerSocketPath));
  struct sockaddr_un addr{};

  if (sockPath.string().size() >= sizeof(addr.sun_path)) {
    throw std::runtime_error("UDSServer socket path too long: " + sockPath.string());
  }
  addr.sun_family = AF_UNIX;
  memcpy(addr.sun_path, sockPath.c_str(), sockPath.string().size());

  if (fs::exists(sockPath)) {
    logWarn() << "Runtime directory not clean, removing " << sockPath.string();
    if (!fs::remove(sockPath)) {
      throw std::runtime_error("Fail to remove existing UDSServer socket");
    }
  }

  const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (fd < 0) {
    throw std::runtime_error("Fail to create UDSServer socket");
  }

  if (::bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == -1) {
    const std::string reason = ::strerror(errno);
    ::close(fd);
    throw std::runtime_error("UDSServer bind failed on " + sockPath.string() +
                             ". Error: " + reason);
  }

  // Allow non root processes to connect
  ::chmod(sockPath.c_str(), 0666);
  logInfo() << "UDSServer listening on " << sockPath.string();

  return fd;
}

} // namespace tkm::monitor
