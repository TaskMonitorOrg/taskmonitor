/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     UDPSender Class
 * @details   UDP server
 *-
 */

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "Application.h"
#include "Logger.h"
#include "UDPSender.h"

namespace tkm::monitor
{

UDPSender::UDPSender(const std::shared_ptr<Options> &options)
: ICollector("UDPSender", ICollector::Type::UDP)
, m_options(options)
{
  if ((m_fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, IPPROTO_UDP)) < 0) {
    throw std::runtime_error("Fail to create UDPSender socket");
  }

  try {
    m_multicast = (m_options->getFor(Options::Key::UDPSenderEnableMulticast) ==
                   tkmDefaults.valFor(Defaults::Val::True));
  } catch (const std::exception &e) {
    logWarn() << "Cannot read multicast option: " << e.what();
  }

  if (m_multicast) {
    int loop = 1;
    if (setsockopt(m_fd, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof(loop)) < 0) {
      throw std::runtime_error("Fail to set multicast loop");
    }
    int ttl = 1;
    if (setsockopt(m_fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) < 0) {
      throw std::runtime_error("Fail to set multicast ttl");
    }
  }

  ICollector::m_writer = std::make_unique<EnvelopeWriter>(m_fd);

  m_addr.sin_family = AF_INET;
  m_addr.sin_addr.s_addr = INADDR_ANY;

  if (m_options->getFor(Options::Key::UDPSenderAddress) != "any") {
    std::string serverAddress = m_options->getFor(Options::Key::UDPSenderAddress);
    struct hostent *server = gethostbyname(serverAddress.c_str());
    memcpy(&m_addr.sin_addr.s_addr, server->h_addr, (size_t) server->h_length);
  }

  int port = -1;
  try {
    port = std::stoi(m_options->getFor(Options::Key::UDPSenderPort));
  } catch (const std::exception &e) {
    port = std::stoi(tkmDefaults.getFor(Defaults::Default::UDPSenderPort));
    logWarn() << "Cannot convert port number from config: " << e.what();
  }
  m_addr.sin_port = htons(static_cast<uint16_t>(port));

  int enable = 1;
  setsockopt(
      m_fd, SOL_SOCKET, (SO_REUSEPORT | SO_REUSEADDR | SO_DEBUG), (char *) &enable, sizeof(enable));

  lateSetup([]() -> bool { return true; },
            m_fd,
            bswi::event::IPollable::Events::Level,
            bswi::event::IEventSource::Priority::Normal);

  setPrepare([]() -> bool { return true; });
}

void UDPSender::setEventSource(bool enabled)
{
  if (enabled) {
    App()->addEventSource(getShared());
  } else {
    App()->remEventSource(getShared());
  }
}

auto UDPSender::writeEnvelope(const tkm::msg::Envelope &envelope) -> bool
{
  if (m_writer->send(envelope, (struct sockaddr *) &m_addr, sizeof(m_addr)) ==
      IAsyncEnvelope::Status::Ok) {
    const auto status = m_writer->flush((struct sockaddr *) &m_addr, sizeof(m_addr));
    if (!status) {
      logDebug() << "Send envelope to " << inet_ntoa(m_addr.sin_addr) << ":"
                 << ntohs(m_addr.sin_port) << " status: " << (status ? "ok" : "error");
    }
  }
  return true;
}

} // namespace tkm::monitor
