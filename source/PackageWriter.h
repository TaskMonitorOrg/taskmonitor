/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     PackageWriter Class
 * @details   Send envelopes to a collector without waiting
 *-
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <taskmonitor/taskmonitor.h>
#include <vector>


namespace tkm::monitor
{

// The tkm::EnvelopeWriter waits for the peer if the socket buffer is full and can leave a partial
// message in the stream. This writer never waits and keeps the stream valid when data is skipped.
class PackageWriter
{
public:
  enum class Status { Ok, Skipped, Error };
  enum class Mode {
    Skip, // if the socket buffer is full skip the messages not sent
    Keep, // if the socket buffer is full keep the messages to be sent later
  };

  explicit PackageWriter(int fd)
  : m_fd(fd)
  {
  }

  // Add a message to the current package. Returns false if the message is too large.
  auto add(const tkm::msg::Envelope &envelope) -> bool;

  // Send the current package. The status is Skipped if at least one message was skipped.
  auto send(Mode mode) -> Status;

  // Send the data left from previous packages. Returns false if the connection is lost.
  auto sendPending() -> bool;

private:
  auto sendPackage(Mode mode) -> Status;
  auto transmit(std::string_view data, size_t &sent) -> bool;

private:
  int m_fd;
  std::string m_package;
  std::vector<size_t> m_messageEnds; // end offset in package for each message
  std::string m_pending;             // must be sent before any other data
};

} // namespace tkm::monitor
