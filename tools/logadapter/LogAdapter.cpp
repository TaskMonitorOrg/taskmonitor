/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogAdapter Class
 * @details   Read logs from standard input, systemd journal or syslogd and send them to taskmonitor
 *-
 */

#include "LogAdapter.h"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

#include "Pollable.h"
#include "SyslogServer.h"
#include "Utf8.h"

#ifdef WITH_SYSTEMD
#include "JournalReader.h"
#endif

namespace tkm::logadapter
{

// Must fit in the taskmonitor receive buffer. A longer line from standard input is sent as multiple
// entries, a longer message from journal is truncated. A syslog datagram is always smaller.
constexpr size_t MaxLineSize = 65536;
// Maximum time to wait for taskmonitor to read the entries from a full queue
constexpr auto SendTimeout = std::chrono::milliseconds(1000);

LogAdapter::LogAdapter(const LogAdapterConfig &config)
: bswi::app::IApplication("tkmLogAdapter", "TaskMonitor log adapter")
, m_config(config)
{
  const auto &socketPath = m_config.socketPath;

  // The logger doesn't report an invalid path to the caller
  if (socketPath.empty() || (socketPath.size() >= sizeof(sockaddr_un::sun_path))) {
    throw std::runtime_error("Invalid logger socket path '" + socketPath + "'");
  }
  tkm::Logger::connectLogger(toValidUtf8(m_config.appName), socketPath);
}

void LogAdapter::run()
{
  switch (m_config.input) {
  case Input::Journald:
    runJournald();
    break;
  case Input::Syslogd:
    runSyslogd();
    break;
  default:
    runStandardInput();
    break;
  }
}

void LogAdapter::runStandardInput()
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

void LogAdapter::runJournald()
{
#ifdef WITH_SYSTEMD
  JournalReader reader(MaxLineSize);

  runSource("Journald", reader.getFd(), [this, &reader]() {
    tkm::Logger::Entry entry;
    reader.process();
    while (!m_stopRequested && reader.readNext(entry)) {
      entry.appName = toValidUtf8(entry.appName);
      entry.message = toValidUtf8(entry.message);
      sendEntry(entry);
    }
  });
#else
  throw std::runtime_error("Built without systemd support");
#endif
}

void LogAdapter::runSyslogd()
{
  SyslogServer server(m_config.syslogAddress);
  std::vector<tkm::Logger::Entry> entries;

  runSource("Syslogd", server.getFd(), [this, &server, &entries]() {
    while (!m_stopRequested && server.receive(entries)) {
      for (auto &entry : entries) {
        entry.appName = toValidUtf8(entry.appName);
        entry.message = toValidUtf8(entry.message);
        sendEntry(entry);
      }
      entries.clear();
    }
  });
}

// Read the entries when the file descriptor is readable until stopped
void LogAdapter::runSource(const std::string &name,
                           int fd,
                           const std::function<void()> &readEntries)
{
  std::exception_ptr error = nullptr;

  const auto source = std::make_shared<bswi::event::Pollable>(
      name,
      [this, &readEntries, &error]() {
        try {
          readEntries();
        } catch (...) {
          error = std::current_exception();
          m_mainEventLoop->stop();
          return false;
        }
        return true;
      },
      fd,
      bswi::event::IPollable::Events::Level);

  if (m_mainEventLoop->addSource(source, bswi::event::IEventSource::Priority::Normal) != 0) {
    throw std::runtime_error("Fail to monitor " + name + " input");
  }

  // The input can already have new entries
  readEntries();
  if (!m_stopRequested) {
    IApplication::run();
  }
  m_mainEventLoop->removeSource(source);

  if (error) {
    std::rethrow_exception(error);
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
  tkm::Logger::Entry entry;
  entry.type = m_config.type;
  entry.message = toValidUtf8(m_line);
  sendEntry(entry);
  m_line.clear();
}

void LogAdapter::sendEntry(const tkm::Logger::Entry &entry)
{
  const auto timeout = m_blocked ? std::chrono::milliseconds(0) : SendTimeout;

  // Continue to read if the entry is lost, otherwise the application writing to us is blocked or
  // terminated by SIGPIPE
  m_blocked = !tkm::Logger::sendEntry(entry, timeout);
  if (m_blocked && (m_lostCount++ == 0)) {
    std::cerr << "Cannot send to taskmonitor logger socket, the log lines are lost\n";
  }
}

} // namespace tkm::logadapter
