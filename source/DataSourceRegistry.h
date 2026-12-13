/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     DataSourceRegistry Class
 * @details   Keep the available data sources and route the collector requests
 *-
 */

#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <taskmonitor/taskmonitor.h>
#include <vector>

#include "IDataSource.h"

namespace tkm::monitor
{

class DataSourceRegistry
{
public:
  // If suspendIfIdle is set the sources are not updated while no collector is connected
  explicit DataSourceRegistry(uint64_t fastInterval,
                              uint64_t paceInterval,
                              uint64_t slowInterval,
                              bool suspendIfIdle = false);
  DataSourceRegistry(DataSourceRegistry const &) = delete;
  auto operator=(DataSourceRegistry const &) -> DataSourceRegistry & = delete;
  DataSourceRegistry(DataSourceRegistry &&) = delete;
  auto operator=(DataSourceRegistry &&) -> DataSourceRegistry & = delete;
  ~DataSourceRegistry() = default;

  void add(const std::shared_ptr<IDataSource> &source);

  // Update all sources assigned to the lane
  void update(IDataSource::UpdateLane lane);

  // Set the lanes intervals and the available sources
  void setSessionSources(tkm::msg::monitor::SessionInfo &info);

  // Forward the request to the source providing the data. If the source is not available the
  // request is ignored. Returns false if the request failed or is not a data request.
  auto request(tkm::msg::collector::Request_Type type, const std::shared_ptr<ICollector> &collector)
      -> bool;

  void collectorConnected();
  void collectorDisconnected() { setCollectorCount(m_collectorCount - 1); }

private:
  void setCollectorCount(unsigned count);
  void updateSources(IDataSource::UpdateLane lane);
  auto isIdle() -> bool;
  auto isRecentlyUpdated(IDataSource::UpdateLane lane) -> bool;

private:
  std::vector<std::shared_ptr<IDataSource>> m_sources;
  uint64_t m_fastInterval;
  uint64_t m_paceInterval;
  uint64_t m_slowInterval;
  std::map<IDataSource::UpdateLane, std::chrono::steady_clock::time_point> m_lastUpdateTime;
  unsigned m_collectorCount = 0;
  bool m_suspendIfIdle;
};

} // namespace tkm::monitor
