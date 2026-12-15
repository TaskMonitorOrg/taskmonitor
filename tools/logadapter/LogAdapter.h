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

#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <taskmonitor/taskmonitor.h>

#include "IApplication.h"

namespace tkm::logadapter
{

enum class Input { StandardInput, Journald, Syslogd };

struct LogAdapterConfig {
  Input input = Input::StandardInput;
  // The application name and the type are used only for standard input, the other inputs provide
  // them for each entry
  std::string appName;
  tkm::Logger::Message::Type type = tkm::Logger::Message::Type::Info;
  std::string socketPath;
  std::string syslogAddress; // used only for syslogd
};

class LogAdapter final : public bswi::app::IApplication
{
public:
  // Throws if the socket path is not valid
  explicit LogAdapter(const LogAdapterConfig &config);

  // Returns at the end of input or when stopped. Throws if the input cannot be read.
  void run() final;
  // Can be called from a signal handler
  void stop() final;

  // Number of entries not sent
  auto getLostCount() const -> size_t { return m_lostCount; }

private:
  void runStandardInput();
  void runJournald();
  void runSyslogd();
  void runSource(const std::string &name, int fd, const std::function<void()> &readEntries);
  auto readInput() -> bool;
  void processData(std::string_view data);
  void sendLine();
  void sendEntry(const tkm::Logger::Entry &entry);

private:
  LogAdapterConfig m_config;
  std::string m_line; // not complete
  size_t m_lostCount = 0;
  bool m_blocked = false; // taskmonitor is not reading, don't wait for each entry
  std::atomic<bool> m_stopRequested = false;
};

} // namespace tkm::logadapter
