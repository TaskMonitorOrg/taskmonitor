/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     IDataSource Class
 * @details   Data source Interface
 *-
 */

#pragma once

#include <atomic>
#include <memory>
#include <optional>
#include <string_view>
#include <taskmonitor/taskmonitor.h>
#include <vector>

#include "ICollector.h"

namespace tkm::monitor
{

class IDataSource
{
public:
  using UpdateLane = enum _UpdateLane { Fast, Pace, Slow, Any };
  using Request = struct Request {
    std::string_view action;
    std::shared_ptr<ICollector> collector;
  };

  // Describe the data this source can send to a collector
  using Export = struct Export {
    std::string_view action;
    UpdateLane lane;
    // If set the data is announced in SessionInfo and is sent after each lane update. If not set
    // the data is sent only when the collector requests the startup data.
    std::optional<tkm::msg::monitor::SessionInfo_DataSource> sessionSource;
  };

public:
  IDataSource() = default;
  IDataSource(IDataSource const &) = delete;
  auto operator=(IDataSource const &) -> IDataSource & = delete;
  IDataSource(IDataSource &&) = delete;
  auto operator=(IDataSource &&) -> IDataSource & = delete;
  virtual ~IDataSource() = default;

public:
  auto getUpdateLane() -> UpdateLane { return m_updateLane; }
  void setUpdateLane(UpdateLane lane) { m_updateLane = lane; }

  // Number of collectors with a started session
  auto getCollectorCount() -> unsigned { return m_collectorCount; }
  void setCollectorCount(unsigned count) { m_collectorCount = count; }

  // Returns true if the source needs the updates also when no session is started
  virtual auto isUpdateRequired() -> bool { return false; }

  virtual auto getExports() -> const std::vector<Export> & = 0;
  virtual auto pushRequest(const IDataSource::Request &request) -> int = 0;
  virtual auto update(UpdateLane /*unused*/) -> bool { return update(); };
  virtual auto update() -> bool = 0;

protected:
  UpdateLane m_updateLane = UpdateLane::Fast;
  std::atomic<unsigned> m_collectorCount = 0;
};

} // namespace tkm::monitor
