/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcMemInfo Class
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
class SysProcMemInfo : public IDataSource, public std::enable_shared_from_this<SysProcMemInfo>
{
public:
  enum class Action { UpdateStats, CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit SysProcMemInfo(const std::shared_ptr<Options> &options);
  SysProcMemInfo(SysProcMemInfo const &) = delete;
  auto operator=(SysProcMemInfo const &) -> SysProcMemInfo & = delete;
  SysProcMemInfo(SysProcMemInfo &&) = delete;
  auto operator=(SysProcMemInfo &&) -> SysProcMemInfo & = delete;
  virtual ~SysProcMemInfo() = default;

public:
  auto getShared() -> std::shared_ptr<SysProcMemInfo> { return shared_from_this(); }
  auto getProcMemInfo() -> tkm::msg::monitor::SysProcMemInfo & { return m_memInfo; }
  auto pushRequest(SysProcMemInfo::Request &request) -> int;
  void setEventSource(bool enabled = true);
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  tkm::msg::monitor::SysProcMemInfo m_memInfo;
};

} // namespace tkm::monitor
