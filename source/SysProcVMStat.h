/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcVMStat Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "ICollector.h"
#include "IDataSource.h"
#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"

using namespace bswi::event;

namespace tkm::monitor
{
class SysProcVMStat : public IDataSource, public std::enable_shared_from_this<SysProcVMStat>
{
public:
  enum class Action { UpdateStats, CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit SysProcVMStat(const std::shared_ptr<Options> &options);
  SysProcVMStat(SysProcVMStat const &) = delete;
  auto operator=(SysProcVMStat const &) -> SysProcVMStat & = delete;
  SysProcVMStat(SysProcVMStat &&) = delete;
  auto operator=(SysProcVMStat &&) -> SysProcVMStat & = delete;
  virtual ~SysProcVMStat() = default;

public:
  auto getShared() -> std::shared_ptr<SysProcVMStat> { return shared_from_this(); }
  auto getProcVMStat() -> tkm::msg::monitor::SysProcVMStat & { return m_data; }
  auto pushRequest(SysProcVMStat::Request &request) -> int;
  void setEventSource(bool enabled = true);
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  tkm::msg::monitor::SysProcVMStat m_data;
};

} // namespace tkm::monitor
