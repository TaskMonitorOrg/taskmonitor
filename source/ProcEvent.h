/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEvent Class
 * @details   Monitor system process events using netlink interfaces
 *-
 */

#pragma once

#include <memory>
#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "Options.h"
#include "Pollable.h"
#include "ProcRegistry.h"

struct proc_event;

namespace tkm::monitor
{

class ProcEvent final : public bswi::event::Pollable,
                        public MessageSource<tkm::msg::monitor::ProcEvent>,
                        public std::enable_shared_from_this<ProcEvent>
{
public:
  explicit ProcEvent(const std::shared_ptr<Options> &options,
                     const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                     const std::shared_ptr<ProcRegistry> &procRegistry);
  ~ProcEvent() final;

public:
  void setEventSource(bool enabled = true) final;
  auto update() -> bool final { return true; } // updated on events

private:
  void setupSocket(const std::shared_ptr<Options> &options);
  void startMonitoring();
  auto readEvents() -> bool;
  void processEvent(const struct proc_event &event);

private:
  std::shared_ptr<ProcRegistry> m_procRegistry = nullptr;
  bool m_updateRegistry = false; // use the events to update the process list
};

} // namespace tkm::monitor
