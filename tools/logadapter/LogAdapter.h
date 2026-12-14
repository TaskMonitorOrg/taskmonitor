/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogAdapter Class
 * @details   Read logs from standard input or systemd journal and send them to taskmonitor
 *-
 */

#pragma once

#include <atomic>
#include <string>
#include <string_view>
#include <taskmonitor/taskmonitor.h>

#include "IApplication.h"

namespace tkm::logadapter
{

enum class Input { StandardInput, Journald };

class LogAdapter final : public bswi::app::IApplication
{
public:
  // The application name and the type are used only for standard input, a journal entry has its
  // own. Throws if the socket path is not valid.
  explicit LogAdapter(Input input,
                      const std::string &appName,
                      tkm::Logger::Message::Type type,
                      const std::string &socketPath);

  // Returns at the end of input or when stopped. Throws if the journal cannot be read.
  void run() final;
  // Can be called from a signal handler
  void stop() final;

  // Number of entries not sent
  auto getLostCount() const -> size_t { return m_lostCount; }

private:
  void runStandardInput();
  void runJournald();
  auto readInput() -> bool;
  void processData(std::string_view data);
  void sendLine();
  void sendEntry(const tkm::Logger::Entry &entry);

private:
  Input m_input;
  tkm::Logger::Message::Type m_type;
  std::string m_line; // not complete
  size_t m_lostCount = 0;
  bool m_blocked = false; // taskmonitor is not reading, don't wait for each entry
  std::atomic<bool> m_stopRequested = false;
};

} // namespace tkm::logadapter
