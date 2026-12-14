/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     JournalReader Class
 * @details   Read new entries from the systemd journal
 *-
 */

#include "JournalReader.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <ctime>
#include <stdexcept>
#include <string>

namespace tkm::logadapter
{

constexpr uint64_t UsecPerSec = 1000000;

// The sd-journal functions return a negative errno value on error
static auto check(int result, const char *action) -> int
{
  if (result < 0) {
    throw std::runtime_error(std::string("Fail to ") + action +
                             " systemd journal: " + ::strerror(-result));
  }
  return result;
}

static auto toNumber(std::string_view text, int defaultValue) -> int
{
  int value = defaultValue;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

// The PRIORITY field has the syslog levels
static auto toType(int priority) -> tkm::Logger::Message::Type
{
  using Type = tkm::Logger::Message::Type;

  switch (priority) {
  case 0: // emerg
  case 1: // alert
  case 2: // crit
    return Type::Fatal;
  case 3:
    return Type::Error;
  case 4:
    return Type::Warn;
  case 5:
    return Type::Notice;
  case 7:
    return Type::Debug;
  default:
    return Type::Info;
  }
}

JournalReader::JournalReader(size_t maxMessageSize)
: m_journal(nullptr, sd_journal_close)
, m_maxMessageSize(maxMessageSize)
{
  // Opening a large journal can take seconds, the entries added in the meantime have to be read.
  // Use the monotonic time because the system time can be changed, e.g. after boot without a RTC.
  struct timespec startTime{};
  ::clock_gettime(CLOCK_MONOTONIC, &startTime);
  const auto startUsec = (static_cast<uint64_t>(startTime.tv_sec) * UsecPerSec) +
                         (static_cast<uint64_t>(startTime.tv_nsec) / 1000);
  sd_id128_t bootId;
  check(sd_id128_get_boot(&bootId), "identify boot for");

  sd_journal *journal = nullptr;
  check(sd_journal_open(&journal, SD_JOURNAL_LOCAL_ONLY), "open");
  m_journal.reset(journal);

  // Don't uncompress more than we can send
  check(sd_journal_set_data_threshold(journal, maxMessageSize + ::strlen("MESSAGE=")), "configure");

  // Start to monitor before the first read to not miss the entries added in between
  m_fd = check(sd_journal_get_fd(journal), "monitor");
  check(sd_journal_seek_monotonic_usec(journal, bootId, startUsec), "seek");
}

void JournalReader::process()
{
  check(sd_journal_process(m_journal.get()), "process");
}

auto JournalReader::readNext(tkm::Logger::Entry &entry) -> bool
{
  if (check(sd_journal_next(m_journal.get()), "read") == 0) {
    return false;
  }

  uint64_t usec = 0;
  sd_id128_t bootId;
  check(sd_journal_get_realtime_usec(m_journal.get(), &usec), "read time from");
  entry.systemTimeSec = usec / UsecPerSec;
  check(sd_journal_get_monotonic_usec(m_journal.get(), &usec, &bootId), "read time from");
  entry.monotonicTimeSec = usec / UsecPerSec;

  entry.appName = getField("SYSLOG_IDENTIFIER");
  if (entry.appName.empty()) {
    entry.appName = getField("_COMM");
  }
  if (entry.appName.empty()) {
    entry.appName = "unknown";
  }

  // The kernel messages have no PID. Prefer the trusted field set by journald.
  entry.cpid = toNumber(getField("_PID"), 0);
  if (entry.cpid == 0) {
    entry.cpid = toNumber(getField("SYSLOG_PID"), 0);
  }

  entry.type = toType(toNumber(getField("PRIORITY"), -1));
  entry.message = getField("MESSAGE").substr(0, m_maxMessageSize);

  return true;
}

auto JournalReader::getField(const char *name) -> std::string_view
{
  const void *data = nullptr;
  size_t size = 0;

  // An entry can have missing or corrupted fields, the other fields are still useful
  if (sd_journal_get_data(m_journal.get(), name, &data, &size) < 0) {
    return {};
  }

  // The data has the format NAME=value
  std::string_view field(static_cast<const char *>(data), size);
  field.remove_prefix(std::min(size, ::strlen(name) + 1));
  return field;
}

} // namespace tkm::logadapter
