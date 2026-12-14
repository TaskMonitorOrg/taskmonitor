/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogSender Class
 * @details   Send log entries to the taskmonitor logger socket
 *-
 */

#pragma once

#include <string>
#include <string_view>
#include <taskmonitor/taskmonitor.h>

namespace tkm::logadapter
{

// The tkm::Logger client drops the messages when the logger queue is full because an application
// should not wait for its logs. Here we can receive many lines at once, so we have to wait for
// taskmonitor to read them and to report the lines which are lost.
class LogSender
{
public:
  using Priority = tkm::msg::logger::LogEntry_Priority;

  // Throws if the socket path is not valid
  explicit LogSender(const std::string &appName, Priority priority, const std::string &socketPath);
  LogSender(LogSender const &) = delete;
  auto operator=(LogSender const &) -> LogSender & = delete;
  LogSender(LogSender &&) = delete;
  auto operator=(LogSender &&) -> LogSender & = delete;
  ~LogSender();

  // Returns false if the message is lost
  auto send(std::string_view message) -> bool;

private:
  auto connect() -> bool;
  void disconnect();
  auto sendDatagram(const std::string &data) -> bool;
  auto waitWritable() -> bool;

private:
  std::string m_socketPath;
  tkm::msg::logger::LogEntry m_entry;
  int m_fd = -1;
  bool m_blocked = false; // taskmonitor is not reading, don't wait for each message
};

// The protobuf strings are valid only with UTF-8 text. Replace the invalid bytes with '?'.
auto toValidUtf8(std::string_view text) -> std::string;

} // namespace tkm::logadapter
