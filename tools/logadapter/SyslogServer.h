/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SyslogServer Class
 * @details   Receive the messages forwarded by syslogd over UDP
 *-
 */

#pragma once

#include <ctime>
#include <string>
#include <string_view>
#include <taskmonitor/taskmonitor.h>
#include <vector>

namespace tkm::logadapter
{

// Receive the messages forwarded by a remote logging syslogd (e.g. busybox syslogd -R). Each
// datagram has the message as sent by the application to /dev/log, in the BSD syslog format:
// <PRI>Mmm dd hh:mm:ss TAG[PID]: MESSAGE
class SyslogServer
{
public:
  // The address has the format host:port, [IPv6]:port or host. Throws if it cannot be used.
  explicit SyslogServer(const std::string &address);
  SyslogServer(SyslogServer const &) = delete;
  auto operator=(SyslogServer const &) -> SyslogServer & = delete;
  SyslogServer(SyslogServer &&) = delete;
  auto operator=(SyslogServer &&) -> SyslogServer & = delete;
  ~SyslogServer();

  [[nodiscard]] auto getFd() const -> int { return m_fd; }
  // Add the entries from one datagram. Returns false if there is no datagram to read.
  // Throws on socket errors.
  auto receive(std::vector<tkm::Logger::Entry> &entries) -> bool;

private:
  int m_fd = -1;
  std::vector<char> m_buffer;
};

// Parse one message received at the given time
auto parseSyslogMessage(std::string_view text, time_t now) -> tkm::Logger::Entry;

} // namespace tkm::logadapter
