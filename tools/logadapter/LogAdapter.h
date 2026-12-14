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

#pragma once

#include <atomic>
#include <string>
#include <string_view>

#include "IApplication.h"
#include "LogSender.h"

namespace tkm::logadapter
{

class LogAdapter final : public bswi::app::IApplication
{
public:
  explicit LogAdapter(const std::string &appName,
                      LogSender::Priority priority,
                      const std::string &socketPath);

  // Returns at the end of input or when stopped
  void run() final;
  // Can be called from a signal handler
  void stop() final;

  // Number of lines not sent
  auto getLostCount() const -> size_t { return m_lostCount; }

private:
  auto readInput() -> bool;
  void processData(std::string_view data);
  void sendLine();

private:
  LogSender m_sender;
  std::string m_line; // not complete
  size_t m_lostCount = 0;
  std::atomic<bool> m_stopRequested = false;
};

} // namespace tkm::logadapter
