/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     StartupData Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#pragma once

#include <memory>
#include <taskmonitor/taskmonitor.h>
#include <vector>

#include "DataSource.h"
#include "Options.h"
#include "Timer.h"

namespace tkm::monitor
{

class StartupData final : public DataSource, public std::enable_shared_from_this<StartupData>
{
public:
  using DataList = std::vector<tkm::msg::monitor::Data>;

  explicit StartupData(const std::shared_ptr<Options> &options,
                       const std::shared_ptr<bswi::event::IEventLoop> &eventLoop);

  void setEventSource(bool enabled = true) final;
  auto update() -> bool final { return true; } // the data is added by the other modules

  auto isUpdateRequired() -> bool final { return !m_expired; }

  auto expired() -> bool { return m_expired; }
  void dropData();

  auto getCpuList() -> const DataList & { return m_cpuList; }
  auto getMemList() -> const DataList & { return m_memList; }
  auto getPsiList() -> const DataList & { return m_psiList; }
  void addCpuData(const tkm::msg::monitor::SysProcStat &data);
  void addMemData(const tkm::msg::monitor::SysProcMemInfo &data);
  void addPsiData(const tkm::msg::monitor::SysProcPressure &data);

private:
  auto collectAndSend(const std::shared_ptr<ICollector> &collector) -> bool final;

private:
  std::shared_ptr<bswi::event::Timer> m_expireTimer = nullptr;
  uint64_t m_timeout;
  DataList m_cpuList;
  DataList m_memList;
  DataList m_psiList;
  bool m_expired = false;
};

} // namespace tkm::monitor
