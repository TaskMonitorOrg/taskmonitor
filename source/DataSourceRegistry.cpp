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

#include "DataSourceRegistry.h"
#include "Logger.h"

#include <algorithm>

namespace tkm::monitor
{

DataSourceRegistry::DataSourceRegistry(uint64_t fastInterval,
                                       uint64_t paceInterval,
                                       uint64_t slowInterval,
                                       bool suspendIfIdle)
: m_fastInterval(fastInterval)
, m_paceInterval(paceInterval)
, m_slowInterval(slowInterval)
, m_suspendIfIdle(suspendIfIdle)
{
}

void DataSourceRegistry::add(const std::shared_ptr<IDataSource> &source)
{
  source->setCollectorCount(static_cast<unsigned>(m_collectors.size()));
  m_sources.push_back(source);
}

void DataSourceRegistry::update(IDataSource::UpdateLane lane)
{
  if (m_suspendIfIdle && (isIdle() || isRecentlyUpdated(lane))) {
    return;
  }
  updateSources(lane);
}

auto DataSourceRegistry::isIdle() -> bool
{
  return m_collectors.empty() &&
         std::none_of(m_sources.begin(), m_sources.end(), [](const auto &source) {
           return source->isUpdateRequired();
         });
}

// A session can be started shortly before the next lane update. The CPU usage is not accurate if
// calculated for a very short interval.
auto DataSourceRegistry::isRecentlyUpdated(IDataSource::UpdateLane lane) -> bool
{
  const auto it = m_lastUpdateTime.find(lane);
  if (it == m_lastUpdateTime.end()) {
    return false;
  }

  const auto interval = (lane == IDataSource::UpdateLane::Fast)   ? m_fastInterval
                        : (lane == IDataSource::UpdateLane::Pace) ? m_paceInterval
                                                                  : m_slowInterval;
  return (std::chrono::steady_clock::now() - it->second) < std::chrono::microseconds(interval / 2);
}

void DataSourceRegistry::updateSources(IDataSource::UpdateLane lane)
{
  m_lastUpdateTime[lane] = std::chrono::steady_clock::now();
  for (const auto &source : m_sources) {
    if (source->getUpdateLane() == lane) {
      source->update();
    } else if (source->getUpdateLane() == IDataSource::UpdateLane::Any) {
      source->update(lane);
    } else {
      continue;
    }

    // The source handles the requests in order, so the data is sent after the update
    for (const auto &entry : source->getExports()) {
      if ((entry.lane == lane) && entry.sessionSource.has_value()) {
        for (const auto &collector : m_collectors) {
          source->pushRequest({.action = entry.action, .collector = collector});
        }
      }
    }
  }
}

void DataSourceRegistry::setSessionSources(tkm::msg::monitor::SessionInfo &info)
{
  info.set_fast_lane_interval(m_fastInterval);
  info.set_pace_lane_interval(m_paceInterval);
  info.set_slow_lane_interval(m_slowInterval);

  info.clear_fast_lane_sources();
  info.clear_pace_lane_sources();
  info.clear_slow_lane_sources();

  for (const auto &source : m_sources) {
    for (const auto &entry : source->getExports()) {
      if (!entry.sessionSource.has_value()) {
        continue;
      }
      switch (entry.lane) {
      case IDataSource::UpdateLane::Fast:
        info.add_fast_lane_sources(*entry.sessionSource);
        break;
      case IDataSource::UpdateLane::Pace:
        info.add_pace_lane_sources(*entry.sessionSource);
        break;
      case IDataSource::UpdateLane::Slow:
        info.add_slow_lane_sources(*entry.sessionSource);
        break;
      default:
        break;
      }
    }
  }
}

auto DataSourceRegistry::requestStartupData(const std::shared_ptr<ICollector> &collector) -> bool
{
  for (const auto &source : m_sources) {
    for (const auto &entry : source->getExports()) {
      if (!entry.sessionSource.has_value()) {
        return source->pushRequest({.action = entry.action, .collector = collector});
      }
    }
  }
  return true; // the source is not enabled
}

void DataSourceRegistry::startCollecting(const std::shared_ptr<ICollector> &collector)
{
  if (std::find(m_collectors.begin(), m_collectors.end(), collector) != m_collectors.end()) {
    return;
  }

  const bool resume = m_suspendIfIdle && isIdle();

  m_collectors.push_back(collector);
  updateCollectorCount();

  // The collector receives the data from this update, it doesn't have to wait for the next one
  if (resume) {
    logDebug() << "First session started. Resume data sources update";
    for (const auto lane : {IDataSource::UpdateLane::Fast,
                            IDataSource::UpdateLane::Pace,
                            IDataSource::UpdateLane::Slow}) {
      update(lane);
    }
  }
}

void DataSourceRegistry::stopCollecting(const std::shared_ptr<ICollector> &collector)
{
  m_collectors.erase(std::remove(m_collectors.begin(), m_collectors.end(), collector),
                     m_collectors.end());
  updateCollectorCount();
}

void DataSourceRegistry::updateCollectorCount()
{
  for (const auto &source : m_sources) {
    source->setCollectorCount(static_cast<unsigned>(m_collectors.size()));
  }
}

} // namespace tkm::monitor
