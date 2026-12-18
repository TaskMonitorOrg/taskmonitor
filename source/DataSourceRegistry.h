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
#include <set>
#include <taskmonitor/taskmonitor.h>
#include <vector>

#include "IDataSource.h"

namespace tkm::monitor
{

class DataSourceRegistry
{
public:
  using SourceTypes = std::set<tkm::msg::types::DataSourceType>;

  // If suspendIfIdle is set the sources are not updated while no session is started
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

  // Update all sources assigned to the lane and send the new data to the collectors with a started
  // session which requested it
  void update(IDataSource::UpdateLane lane);

  // Set the lanes intervals and the available sources
  void setSessionSources(tkm::msg::monitor::SessionInfo &info);

  // The source types announced in the session info
  auto getAvailableSources() -> SourceTypes;

  // Send the startup data to the collector. If the source is not available the request is ignored.
  // Returns false if the request failed.
  auto requestStartupData(const std::shared_ptr<ICollector> &collector) -> bool;

  // Start to send the requested source types to the collector after each lane update. If already
  // started the requested source types replace the previous ones. The types not available are
  // ignored.
  void startCollecting(const std::shared_ptr<ICollector> &collector, const SourceTypes &sources);
  // Stop to send data to the collector. No effect if not started.
  void stopCollecting(const std::shared_ptr<ICollector> &collector);

private:
  // A collector with a started session and the source types it requested
  struct Session {
    std::shared_ptr<ICollector> collector;
    SourceTypes sources;
  };

  void updateCollectorCount();
  void updateCollectorCount(const std::shared_ptr<IDataSource> &source);
  void updateSources(IDataSource::UpdateLane lane);
  auto isIdle() -> bool;
  auto isRecentlyUpdated(IDataSource::UpdateLane lane) -> bool;

private:
  std::vector<std::shared_ptr<IDataSource>> m_sources;
  uint64_t m_fastInterval;
  uint64_t m_paceInterval;
  uint64_t m_slowInterval;
  std::map<IDataSource::UpdateLane, std::chrono::steady_clock::time_point> m_lastUpdateTime;
  std::vector<Session> m_sessions;
  bool m_suspendIfIdle;
};

} // namespace tkm::monitor
