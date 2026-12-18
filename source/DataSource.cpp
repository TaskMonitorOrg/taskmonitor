/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     DataSource Class
 * @details   Base class for modules providing data to collectors
 *-
 */

#include "DataSource.h"
#include "Logger.h"

#include <ctime>
#include <utility>

namespace tkm::monitor
{

static auto getTimeSec(clockid_t clock) -> uint64_t
{
  struct timespec currentTime{};
  clock_gettime(clock, &currentTime);
  return static_cast<uint64_t>(currentTime.tv_sec);
}

auto makeData(tkm::msg::types::DataSourceType what, const google::protobuf::Message &payload)
    -> tkm::msg::monitor::Data
{
  tkm::msg::monitor::Data data;

  data.set_what(what);
  data.set_system_time_sec(getTimeSec(CLOCK_REALTIME));
  data.set_monotonic_time_sec(getTimeSec(CLOCK_MONOTONIC));
  data.mutable_payload()->PackFrom(payload);

  return data;
}

DataSource::DataSource(const std::string &name,
                       const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                       UpdateLane lane,
                       std::vector<Export> exports)
: QueueModule(name, eventLoop)
, m_exports(std::move(exports))
{
  setUpdateLane(lane);
}

auto DataSource::requestHandler(const Request &request) -> bool
{
  if (request.action == tkm::strings::UpdateStats) {
    return updateStats();
  }
  if (request.action == tkm::strings::CollectAndSend) {
    return collectAndSend(request.collector);
  }

  logError() << "Unknown action request " << request.action;
  return false;
}

} // namespace tkm::monitor
