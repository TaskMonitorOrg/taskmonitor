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

#pragma once

#include <netinet/in.h>
#include <sys/socket.h>
#include "ICollector.h"
#include "Options.h"

using namespace bswi::event;

namespace tkm::monitor
{

class UDPSender : public ICollector, public std::enable_shared_from_this<UDPSender>
{
public:
  explicit UDPSender(const std::shared_ptr<Options> &options);
  UDPSender(UDPSender const &) = delete;
  auto operator=(UDPSender const &) -> UDPSender & = delete;
  UDPSender(UDPSender &&) = delete;
  auto operator=(UDPSender &&) -> UDPSender & = delete;
  ~UDPSender() override = default;

  auto getShared() -> std::shared_ptr<UDPSender> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
  auto writeEnvelope(const tkm::msg::Envelope &envelope) -> bool final;

private:
  bool m_multicast = false;
  std::shared_ptr<Options> m_options = nullptr;
  struct sockaddr_in m_addr{};
};

} // namespace tkm::monitor
