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

#include "SocketServer.h"
#include "Logger.h"
#include "SocketCollector.h"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace tkm::monitor
{

SocketServer::SocketServer(const std::string &name,
                           ICollector::Type type,
                           const std::shared_ptr<Options> &options,
                           const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                           const std::shared_ptr<StateManager> &stateManager,
                           const std::shared_ptr<DataSourceRegistry> &dataSources)
: Pollable(name, -1)
, m_options(options)
, m_eventLoop(eventLoop)
, m_stateManager(stateManager)
, m_dataSources(dataSources)
, m_type(type)
{
}

SocketServer::~SocketServer()
{
  if (m_fd != -1) {
    ::close(m_fd);
  }
}

void SocketServer::start()
{
  if (m_fd != -1) {
    logWarn() << getName() << " already listening";
    return;
  }

  const int fd = createSocket();
  if (::listen(fd, 10) == -1) {
    const std::string reason = ::strerror(errno);
    ::close(fd);
    throw std::runtime_error(getName() + " listen failed. Error: " + reason);
  }

  lateSetup([this]() -> bool { return acceptCollector(); },
            fd,
            bswi::event::IPollable::Events::Level,
            bswi::event::IEventSource::Priority::Normal);
  m_eventLoop->addSource(shared_from_this(), bswi::event::IEventSource::Priority::Normal);
}

void SocketServer::stop()
{
  if (m_fd != -1) {
    m_eventLoop->removeSource(shared_from_this());
    ::close(m_fd);
    m_fd = -1;
  }
}

auto SocketServer::acceptCollector() -> bool
{
  const int collectorFd = ::accept4(m_fd, nullptr, nullptr, SOCK_CLOEXEC);

  if (collectorFd < 0) {
    switch (errno) {
    case EAGAIN:
    case EINTR:
    case ECONNABORTED:
    case EPROTO:
      return true; // the collector is gone, wait for the next one
    default:
      logError() << "Fail to accept on " << getName() << " socket. Error: " << ::strerror(errno);
      return false;
    }
  }

  // The collector has 3 seconds to send the descriptor or will be disconnected
  struct timeval tv{};
  tv.tv_sec = 3;
  setsockopt(collectorFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setSendBufferSize(collectorFd);

  tkm::msg::collector::Descriptor descriptor{};
  if (!readCollectorDescriptor(collectorFd, descriptor)) {
    logWarn() << "Collector " << collectorFd << " read descriptor failed";
    ::close(collectorFd);
    return true; // this is a collector issue, process next collector
  }

  logInfo() << "New collector on " << getName() << " with FD: " << collectorFd
            << " ID: " << descriptor.id();
  const auto collector = std::make_shared<SocketCollector>(
      collectorFd, m_type, m_options, m_stateManager, m_dataSources);
  collector->getDescriptor().CopyFrom(descriptor);
  m_eventLoop->addSource(collector, bswi::event::IEventSource::Priority::Normal);

  // Request StateManager to monitor collector for inactivity
  if (monitorCollectors()) {
    m_stateManager->pushRequest(
        {.action = StateManager::Action::MonitorCollector, .collector = collector});
  }

  return true;
}

// The data which doesn't fit in the socket buffer is skipped. The buffer should have space for all
// data sent on a lane update.
void SocketServer::setSendBufferSize(int fd)
{
  int size = 0;

  try {
    size = std::stoi(m_options->getFor(Options::Key::TxBufferSize));
  } catch (const std::exception &e) {
    size = std::stoi(tkmDefaults.getFor(Defaults::Default::TxBufferSize));
    logWarn() << "Cannot convert tx buffer size from config: " << e.what();
  }

  // Without the required capability the size is limited by net.core.wmem_max
  if ((::setsockopt(fd, SOL_SOCKET, SO_SNDBUFFORCE, &size, sizeof(size)) == -1) &&
      (::setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof(size)) == -1)) {
    logWarn() << "Fail to set collector tx buffer size. Error: " << ::strerror(errno);
  }
}

} // namespace tkm::monitor
