/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogAdapter Class
 * @details   Read lines from standard input and send them as log entries
 *-
 */

#include "LogAdapter.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <memory>
#include <unistd.h>

#include "Pollable.h"

namespace tkm::logadapter
{

// A longer line is sent as multiple entries. Must fit in the taskmonitor receive buffer.
constexpr size_t MaxLineSize = 65536;

LogAdapter::LogAdapter(const std::string &appName,
                       LogSender::Priority priority,
                       const std::string &socketPath)
: bswi::app::IApplication("tkmLogAdapter", "TaskMonitor log adapter")
, m_sender(appName, priority, socketPath)
{
}

void LogAdapter::run()
{
  const auto input = std::make_shared<bswi::event::Pollable>(
      "StandardInput",
      [this]() {
        if (!readInput()) {
          m_mainEventLoop->stop();
          return false;
        }
        return true;
      },
      STDIN_FILENO,
      bswi::event::IPollable::Events::Level);

  if (m_mainEventLoop->addSource(input, bswi::event::IEventSource::Priority::Normal) == 0) {
    IApplication::run();
  } else {
    // A regular file cannot be polled, the data is always available
    while (!m_stopRequested && readInput()) {
    }
  }

  // The last line can be without the end of line
  if (!m_line.empty()) {
    sendLine();
  }
}

void LogAdapter::stop()
{
  m_stopRequested = true;
  m_mainEventLoop->stop();
}

// The standard input can be shared with other processes, so we don't set it as non-blocking. We
// read only once for each event.
auto LogAdapter::readInput() -> bool
{
  std::array<char, 16384> buffer; // NOLINT(cppcoreguidelines-pro-type-member-init)
  const auto count = ::read(STDIN_FILENO, buffer.data(), buffer.size());

  if (count == -1) {
    if ((errno == EINTR) || (errno == EAGAIN)) {
      return true;
    }
    std::cerr << "Fail to read standard input: " << ::strerror(errno) << '\n';
    return false;
  }
  processData({buffer.data(), static_cast<size_t>(count)});

  return count > 0;
}

void LogAdapter::processData(std::string_view data)
{
  while (!data.empty()) {
    const auto chunk = data.substr(0, MaxLineSize - m_line.size());
    const auto end = chunk.find('\n');

    if (end != std::string_view::npos) {
      m_line += chunk.substr(0, end);
      data.remove_prefix(end + 1);
      sendLine();
      continue;
    }

    m_line += chunk;
    data.remove_prefix(chunk.size());
    if (m_line.size() == MaxLineSize) {
      sendLine();
    }
  }
}

void LogAdapter::sendLine()
{
  // Continue to read if the line is lost, otherwise the application writing to us is blocked or
  // terminated by SIGPIPE
  if (!m_sender.send(m_line) && (m_lostCount++ == 0)) {
    std::cerr << "Cannot send to taskmonitor logger socket, the log lines are lost\n";
  }
  m_line.clear();
}

} // namespace tkm::logadapter
