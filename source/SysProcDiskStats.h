/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcDiskStats Class
 * @details   Collect and report information from /proc/diskstats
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
struct DiskStat : public std::enable_shared_from_this<DiskStat> {
public:
  explicit DiskStat(const std::string &name, uint32_t major, uint32_t minor)
  {
    m_data.set_node_major(major);
    m_data.set_node_minor(minor);
    m_data.set_name(name);
  };
  DiskStat(DiskStat const &) = delete;
  auto operator=(DiskStat const &) -> DiskStat & = delete;
  DiskStat(DiskStat &&) = delete;
  auto operator=(DiskStat &&) -> DiskStat & = delete;
  ~DiskStat() = default;

public:
  auto getData() -> tkm::msg::monitor::DiskStatEntry & { return m_data; }

private:
  tkm::msg::monitor::DiskStatEntry m_data;
};

class SysProcDiskStats : public IDataSource, public std::enable_shared_from_this<SysProcDiskStats>
{
public:
  enum class Action { UpdateStats, CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit SysProcDiskStats(const std::shared_ptr<Options> &options);
  SysProcDiskStats(SysProcDiskStats const &) = delete;
  auto operator=(SysProcDiskStats const &) -> SysProcDiskStats & = delete;
  SysProcDiskStats(SysProcDiskStats &&) = delete;
  auto operator=(SysProcDiskStats &&) -> SysProcDiskStats & = delete;
  virtual ~SysProcDiskStats() = default;

public:
  auto getShared() -> std::shared_ptr<SysProcDiskStats> { return shared_from_this(); }
  auto getDiskStatList() -> bswi::util::SafeList<std::shared_ptr<DiskStat>> & { return m_disks; }
  auto pushRequest(SysProcDiskStats::Request &request) -> int;
  void setEventSource(bool enabled = true);
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  bswi::util::SafeList<std::shared_ptr<DiskStat>> m_disks{"DiskStatList"};
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  tkm::msg::monitor::SysProcDiskStats m_diskStats;
};

} // namespace tkm::monitor
