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

#include <netinet/in.h>
#include <netlink/netlink.h>
#include <sys/socket.h>

#include "Options.h"
#include "ProcEntry.h"

#include "../bswinfra/source/Pollable.h"

using namespace bswi::event;

namespace tkm::monitor
{

class ProcAcct : public Pollable, public std::enable_shared_from_this<ProcAcct>
{
public:
  explicit ProcAcct(const std::shared_ptr<Options> &options);
  ProcAcct(ProcAcct const &) = delete;
  auto operator=(ProcAcct const &) -> ProcAcct & = delete;
  ProcAcct(ProcAcct &&) = delete;
  auto operator=(ProcAcct &&) -> ProcAcct & = delete;
  ~ProcAcct() override;

public:
  auto getShared() -> std::shared_ptr<ProcAcct> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
  auto requestTaskAcct(int pid) -> bool;

private:
  std::shared_ptr<Options> m_options = nullptr;
  struct nl_sock *m_nlSock = nullptr;
  int m_nlFamily = 0;
  int m_sockFd = -1;
};

} // namespace tkm::monitor
