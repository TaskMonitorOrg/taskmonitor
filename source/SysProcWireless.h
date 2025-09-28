/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcWireless Class
 * @details   Collect and report information from /proc/net/wireless
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include "ICollector.h"
#include "IDataSource.h"
#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"
#include "../bswinfra/source/SafeList.h"

using namespace bswi::event;

namespace tkm::monitor
{

struct WlanInterface : public std::enable_shared_from_this<WlanInterface> {
public:
  explicit WlanInterface(const std::string &name) { m_data.set_name(name); };
  WlanInterface(WlanInterface const &) = delete;
  auto operator=(WlanInterface const &) -> WlanInterface & = delete;
  WlanInterface(WlanInterface &&) = delete;
  auto operator=(WlanInterface &&) -> WlanInterface & = delete;
  ~WlanInterface() = default;

public:
  auto getData() -> tkm::msg::monitor::WlanInterface & { return m_data; }

private:
  tkm::msg::monitor::WlanInterface m_data;
};

class SysProcWireless : public IDataSource, public std::enable_shared_from_this<SysProcWireless>
{
public:
  enum class Action { UpdateStats, CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit SysProcWireless(const std::shared_ptr<Options> &options);
  SysProcWireless(SysProcWireless const &) = delete;
  auto operator=(SysProcWireless const &) -> SysProcWireless & = delete;
  SysProcWireless(SysProcWireless &&) = delete;
  auto operator=(SysProcWireless &&) -> SysProcWireless & = delete;
  virtual ~SysProcWireless() = default;

public:
  auto getShared() -> std::shared_ptr<SysProcWireless> { return shared_from_this(); }
  auto getWlanInterfaceList() -> bswi::util::SafeList<std::shared_ptr<WlanInterface>> &
  {
    return m_nodes;
  }
  auto pushRequest(SysProcWireless::Request &request) -> int;
  void setEventSource(bool enabled = true);
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  bswi::util::SafeList<std::shared_ptr<WlanInterface>> m_nodes{"WlanInterfaceList"};
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
};

} // namespace tkm::monitor
