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

#include "LogSender.h"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <ctime>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace tkm::logadapter
{

// Maximum time to wait for taskmonitor to read the messages from a full queue
constexpr auto SendTimeout = std::chrono::milliseconds(1000);

static auto getTimeSec(clockid_t clock) -> uint64_t
{
  struct timespec currentTime{};
  clock_gettime(clock, &currentTime);
  return static_cast<uint64_t>(currentTime.tv_sec);
}

LogSender::LogSender(const std::string &appName, Priority priority, const std::string &socketPath)
: m_socketPath(socketPath)
{
  if (socketPath.empty() || (socketPath.size() >= sizeof(sockaddr_un::sun_path))) {
    throw std::runtime_error("Invalid logger socket path '" + socketPath + "'");
  }
  m_entry.set_app_name(toValidUtf8(appName));
  m_entry.set_pid(static_cast<uint32_t>(::getpid()));
  m_entry.set_prio(priority);
}

LogSender::~LogSender()
{
  disconnect();
}

auto LogSender::send(std::string_view message) -> bool
{
  std::string data;

  m_entry.set_message(toValidUtf8(message));
  m_entry.set_system_time_sec(getTimeSec(CLOCK_REALTIME));
  m_entry.set_monotonic_time_sec(getTimeSec(CLOCK_MONOTONIC));
  if (!m_entry.SerializeToString(&data)) {
    return false;
  }

  // If taskmonitor was restarted the first send fails, so we connect again and retry once
  for (int i = 0; i < 2; i++) {
    if (!connect()) {
      return false;
    }
    if (sendDatagram(data)) {
      m_blocked = false;
      return true;
    }
    if (m_blocked) {
      return false;
    }
    disconnect();
  }

  return false;
}

auto LogSender::connect() -> bool
{
  if (m_fd != -1) {
    return true;
  }

  struct sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  memcpy(addr.sun_path, m_socketPath.c_str(), m_socketPath.size());

  m_fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (m_fd == -1) {
    return false;
  }
  if (::connect(m_fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == -1) {
    disconnect();
    return false;
  }
  m_blocked = false;

  return true;
}

void LogSender::disconnect()
{
  if (m_fd != -1) {
    ::close(m_fd);
    m_fd = -1;
  }
}

auto LogSender::sendDatagram(const std::string &data) -> bool
{
  while (::send(m_fd, data.data(), data.size(), MSG_NOSIGNAL) == -1) {
    if (errno == EINTR) {
      continue;
    }
    if (errno != EAGAIN) {
      return false;
    }
    if (m_blocked || !waitWritable()) {
      m_blocked = true;
      return false;
    }
  }
  return true;
}

auto LogSender::waitWritable() -> bool
{
  using std::chrono::milliseconds;
  using std::chrono::steady_clock;
  const auto deadline = steady_clock::now() + SendTimeout;

  while (true) {
    const auto timeLeft = std::chrono::ceil<milliseconds>(deadline - steady_clock::now()).count();
    if (timeLeft <= 0) {
      return false;
    }

    struct pollfd pfd{};
    pfd.fd = m_fd;
    pfd.events = POLLOUT;
    const auto count = ::poll(&pfd, 1, static_cast<int>(timeLeft));
    if (count > 0) {
      return true; // a connection error is reported by the next send
    }
    if ((count == -1) && (errno != EINTR)) {
      return false;
    }
  }
}

// Returns the size of the first character or 0 if is not valid
static auto getCharSize(std::string_view text) -> size_t
{
  const auto byteAt = [text](size_t i) { return static_cast<unsigned char>(text[i]); };
  const unsigned first = byteAt(0);
  size_t size = 0;
  unsigned minSecond = 0x80;
  unsigned maxSecond = 0xBF;

  if (first < 0x80) {
    return 1;
  }
  if ((first >= 0xC2) && (first <= 0xDF)) {
    size = 2;
  } else if ((first & 0xF0U) == 0xE0) {
    size = 3;
    minSecond = (first == 0xE0) ? 0xA0 : minSecond; // overlong encoding
    maxSecond = (first == 0xED) ? 0x9F : maxSecond; // surrogates
  } else if ((first >= 0xF0) && (first <= 0xF4)) {
    size = 4;
    minSecond = (first == 0xF0) ? 0x90 : minSecond; // overlong encoding
    maxSecond = (first == 0xF4) ? 0x8F : maxSecond; // larger than U+10FFFF
  }

  if ((size == 0) || (text.size() < size) || (byteAt(1) < minSecond) || (byteAt(1) > maxSecond)) {
    return 0;
  }
  for (size_t i = 2; i < size; i++) {
    if ((byteAt(i) & 0xC0U) != 0x80) {
      return 0;
    }
  }
  return size;
}

auto toValidUtf8(std::string_view text) -> std::string
{
  std::string result;
  result.reserve(text.size());

  while (!text.empty()) {
    const auto size = getCharSize(text);
    if (size == 0) {
      result += '?';
      text.remove_prefix(1);
    } else {
      result += text.substr(0, size);
      text.remove_prefix(size);
    }
  }
  return result;
}

} // namespace tkm::logadapter
