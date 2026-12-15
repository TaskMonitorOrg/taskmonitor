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

#include "SyslogServer.h"
#include "SyslogLevel.h"

#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <netdb.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace tkm::logadapter
{

constexpr auto DefaultPort = "514";
// Maximum UDP payload
constexpr size_t MaxDatagramSize = 65535;
// The syslog priority has the facility in the upper bits and the level in the lower 3 bits
constexpr unsigned MaxPriority = 1023;
constexpr unsigned LevelMask = 7;
// Default priority used by syslogd for messages without priority: user.notice
constexpr unsigned DefaultLevel = 5;
constexpr time_t SecondsPerDay = 86400;

static auto splitAddress(const std::string &address) -> std::pair<std::string, std::string>
{
  if (!address.empty() && (address.front() == '[')) {
    const auto end = address.find(']');
    if (end == std::string::npos) {
      throw std::runtime_error("Invalid syslog address '" + address + "'");
    }
    const auto rest = address.substr(end + 1);
    if (!rest.empty() && (rest.front() != ':')) {
      throw std::runtime_error("Invalid syslog address '" + address + "'");
    }
    return {address.substr(1, end - 1), rest.empty() ? DefaultPort : rest.substr(1)};
  }

  const auto separator = address.rfind(':');
  if (separator == std::string::npos) {
    return {address, DefaultPort};
  }
  return {address.substr(0, separator), address.substr(separator + 1)};
}

SyslogServer::SyslogServer(const std::string &address)
: m_buffer(MaxDatagramSize + 1)
{
  const auto [host, port] = splitAddress(address);
  if (host.empty() || port.empty()) {
    throw std::runtime_error("Invalid syslog address '" + address + "'");
  }

  struct addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_DGRAM;
  hints.ai_flags = AI_PASSIVE | AI_NUMERICSERV;
  struct addrinfo *result = nullptr;
  const auto status = ::getaddrinfo(host.c_str(), port.c_str(), &hints, &result);
  if (status != 0) {
    throw std::runtime_error("Invalid syslog address '" + address + "': " + ::gai_strerror(status));
  }

  int error = 0;
  for (auto *info = result; (info != nullptr) && (m_fd == -1); info = info->ai_next) {
    m_fd = ::socket(info->ai_family, info->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (m_fd == -1) {
      error = errno;
      continue;
    }
    if (::bind(m_fd, info->ai_addr, info->ai_addrlen) == -1) {
      error = errno;
      ::close(m_fd);
      m_fd = -1;
    }
  }
  ::freeaddrinfo(result);

  if (m_fd == -1) {
    throw std::runtime_error("Fail to listen on syslog address '" + address +
                             "': " + ::strerror(error));
  }
}

SyslogServer::~SyslogServer()
{
  ::close(m_fd);
}

auto SyslogServer::receive(std::vector<tkm::Logger::Entry> &entries) -> bool
{
  ssize_t count = -1;
  do {
    count = ::recv(m_fd, m_buffer.data(), MaxDatagramSize, 0);
  } while ((count == -1) && (errno == EINTR));

  if (count == -1) {
    if (errno == EAGAIN) {
      return false;
    }
    throw std::runtime_error(std::string("Fail to receive syslog messages: ") + ::strerror(errno));
  }

  // Like syslogd, drop the trailing new lines and NULs and split the messages at NUL
  std::string_view data(m_buffer.data(), static_cast<size_t>(count));
  const auto now = ::time(nullptr);
  while (!data.empty()) {
    const auto end = data.find('\0');
    auto text = data.substr(0, end);
    data.remove_prefix((end == std::string_view::npos) ? data.size() : end + 1);

    while (!text.empty() && (text.back() == '\n')) {
      text.remove_suffix(1);
    }
    if (!text.empty()) {
      entries.push_back(parseSyslogMessage(text, now));
    }
  }

  return true;
}

// Returns the number or -1 if the text is not a number
static auto toNumber(std::string_view text) -> int
{
  int value = -1;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return ((error == std::errc()) && (end == text.data() + text.size())) ? value : -1;
}

// Parse "<PRI>" and remove it from text. Returns -1 if missing or not valid. Like syslogd, a number
// out of range is removed and the default priority is used.
static auto parsePriority(std::string_view &text) -> int
{
  const auto end = text.find('>');
  if ((text.size() < 3) || (text.front() != '<') || (end == std::string_view::npos)) {
    return -1;
  }
  const auto value = toNumber(text.substr(1, end - 1));
  if (value < 0) {
    return -1;
  }
  text.remove_prefix(end + 1);
  return (value > static_cast<int>(MaxPriority)) ? -1 : value;
}

// Parse the local time "Mmm dd hh:mm:ss " and remove it from text. The year is not provided, so the
// message is from the last year if the time is in the future. Returns -1 if missing or not valid.
static auto parseTimestamp(std::string_view &text, time_t now) -> time_t
{
  static constexpr std::array<const char *, 12> months = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  constexpr size_t TimestampSize = 16;

  if ((text.size() < TimestampSize) || (text[3] != ' ') || (text[6] != ' ') || (text[9] != ':') ||
      (text[12] != ':') || (text[15] != ' ')) {
    return -1;
  }

  struct tm time{};
  time.tm_mon = -1;
  for (size_t i = 0; i < months.size(); i++) {
    if (text.substr(0, 3) == months.at(i)) {
      time.tm_mon = static_cast<int>(i);
    }
  }
  // The day is padded with space
  const auto day = text.substr(text[4] == ' ' ? 5 : 4, text[4] == ' ' ? 1 : 2);
  time.tm_mday = toNumber(day);
  time.tm_hour = toNumber(text.substr(7, 2));
  time.tm_min = toNumber(text.substr(10, 2));
  time.tm_sec = toNumber(text.substr(13, 2));
  if ((time.tm_mon < 0) || (time.tm_mday < 1) || (time.tm_mday > 31) || (time.tm_hour < 0) ||
      (time.tm_hour > 23) || (time.tm_min < 0) || (time.tm_min > 59) || (time.tm_sec < 0) ||
      (time.tm_sec > 60)) {
    return -1;
  }

  struct tm current{};
  ::localtime_r(&now, &current);
  time.tm_year = current.tm_year;
  time.tm_isdst = -1;
  auto result = ::mktime(&time);
  if (result > now + SecondsPerDay) {
    time.tm_year--;
    time.tm_isdst = -1;
    result = ::mktime(&time);
  }

  text.remove_prefix(TimestampSize);
  return result;
}

// Parse "TAG[PID]: " or "TAG: " and remove it from text. Returns false if missing.
static auto parseTag(std::string_view &text, tkm::Logger::Entry &entry) -> bool
{
  const auto end = text.find_first_of(" [:");
  if ((end == 0) || (end == std::string_view::npos)) {
    return false;
  }

  auto rest = text.substr(end);
  int pid = 0;
  if (rest.front() == '[') {
    const auto pidEnd = rest.find(']');
    if (pidEnd == std::string_view::npos) {
      return false;
    }
    pid = toNumber(rest.substr(1, pidEnd - 1));
    if (pid < 0) {
      return false;
    }
    rest.remove_prefix(pidEnd + 1);
  }
  if (rest.empty() || (rest.front() != ':')) {
    return false;
  }
  rest.remove_prefix(1);
  if (!rest.empty() && (rest.front() == ' ')) {
    rest.remove_prefix(1);
  }

  entry.appName = text.substr(0, end);
  entry.cpid = pid;
  text = rest;
  return true;
}

auto parseSyslogMessage(std::string_view text, time_t now) -> tkm::Logger::Entry
{
  tkm::Logger::Entry entry;

  const auto priority = parsePriority(text);
  entry.type = syslogLevelToType(static_cast<int>(
      (priority < 0) ? DefaultLevel : (static_cast<unsigned>(priority) & LevelMask)));

  const auto time = parseTimestamp(text, now);
  entry.systemTimeSec = static_cast<uint64_t>((time < 0) ? now : time);

  // The PID is not known for messages without tag
  entry.cpid = 0;
  if (!parseTag(text, entry)) {
    entry.appName = "unknown";
  }
  entry.message = text;

  return entry;
}

} // namespace tkm::logadapter
