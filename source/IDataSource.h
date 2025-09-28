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

#include <cstdint>
#include <string>

#include "ICollector.h"

namespace tkm::monitor
{

class IDataSource
{
public:
  using UpdateLane = enum _UpdateLane { Fast, Pace, Slow, Any };
  using Request = struct Request {
    const std::string_view action;
    std::string_view argument;
    std::shared_ptr<ICollector> collector;
  };

public:
  IDataSource() = default;
  IDataSource(IDataSource const &) = delete;
  auto operator=(IDataSource const &) -> IDataSource & = delete;
  IDataSource(IDataSource &&) = delete;
  auto operator=(IDataSource &&) -> IDataSource & = delete;
  ~IDataSource() = default;

public:
  auto getUpdateInterval() -> uint64_t { return m_updateInterval; };
  void setUpdateInterval(uint64_t interval)
  {
    if (interval >= 1000000) {
      m_updateInterval = interval;
    }
  }
  auto getUpdateLane() -> UpdateLane { return m_updateLane; }
  void setUpdateLane(UpdateLane lane) { m_updateLane = lane; }

  virtual auto pushRequest(IDataSource::Request &request) -> int = 0;
  virtual auto update(const std::string & /*unused*/) -> bool { return update(); };
  virtual auto update(UpdateLane /*unused*/) -> bool { return update(); };
  virtual auto update() -> bool = 0;
  
protected:
  auto getUpdatePending() -> bool { return m_updatePending; }
  void setUpdatePending(bool state) { m_updatePending = state; }

protected:
  uint64_t m_updateInterval = 1000000;
  bool m_updatePending = false;
  UpdateLane m_updateLane = UpdateLane::Fast;
  int m_fd = -1;
};

} // namespace tkm::monitor
