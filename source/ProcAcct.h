/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcAcct Class
 * @details   Collect process statistics for each ProcEntry
 *-
 */

#pragma once

#include <linux/taskstats.h>
#include <map>
#include <memory>
#include <netlink/netlink.h>
#include <optional>

#include "IEventLoop.h"
#include "Options.h"
#include "Pollable.h"
#include "ProcEntry.h"

namespace tkm::monitor
{

class ProcAcct final : public bswi::event::Pollable, public std::enable_shared_from_this<ProcAcct>
{
public:
  explicit ProcAcct(const std::shared_ptr<Options> &options,
                    const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);
  ProcAcct(ProcAcct const &) = delete;
  auto operator=(ProcAcct const &) -> ProcAcct & = delete;
  ProcAcct(ProcAcct &&) = delete;
  auto operator=(ProcAcct &&) -> ProcAcct & = delete;
  ~ProcAcct() final = default;

public:
  void setEventSource(bool enabled = true);

  // Request accounting data for a process. The entry is updated when we receive the response.
  // Returns false if the accounting service is not available.
  auto requestTaskAcct(const std::shared_ptr<ProcEntry> &entry) -> bool;

  // Extract the statistics from a TASKSTATS message
  static auto parseMessage(struct nl_msg *msg) -> std::optional<struct taskstats>;
  static void updateAcct(const struct taskstats &stats, tkm::msg::monitor::ProcAcct &acct);

private:
  static auto onMessage(struct nl_msg *msg, void *arg) -> int;

private:
  std::shared_ptr<bswi::event::IEventLoop> m_eventLoop = nullptr;
  std::unique_ptr<struct nl_sock, decltype(&nl_socket_free)> m_nlSock;
  std::map<int, std::weak_ptr<ProcEntry>> m_pending; // entries waiting for response
  int m_nlFamily = 0;
};

} // namespace tkm::monitor
