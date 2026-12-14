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

#pragma once

#include <memory>
#include <string_view>
#include <systemd/sd-journal.h>
#include <taskmonitor/taskmonitor.h>

namespace tkm::logadapter
{

// All methods throw if the journal cannot be read
class JournalReader
{
public:
  // Only the entries added after this point are read
  explicit JournalReader(size_t maxMessageSize);

  // Readable when the journal is changed
  [[nodiscard]] auto getFd() const -> int { return m_fd; }
  // Has to be called when the file descriptor is readable, before reading the entries
  void process();
  // Returns false if there are no more entries
  auto readNext(tkm::Logger::Entry &entry) -> bool;

private:
  // Returns an empty value if the field is missing. Valid until the next call.
  auto getField(const char *name) -> std::string_view;

private:
  std::unique_ptr<sd_journal, decltype(&sd_journal_close)> m_journal;
  size_t m_maxMessageSize;
  int m_fd = -1;
};

} // namespace tkm::logadapter
