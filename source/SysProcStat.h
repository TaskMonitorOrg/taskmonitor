/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcStats Class
 * @details   Collect and report information from /proc/stats
 *-
 */

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "ProcFile.h"

namespace tkm::monitor
{

class StartupData;

// Time spent by a CPU in each state, as provided by /proc/stat
struct CPUTimes {
  enum Field { User, Nice, System, Idle, IOWait, IRQ, SoftIRQ, Steal, Count };
  std::array<uint64_t, Field::Count> ticks{};
};

class CPUStat
{
public:
  // Compute the load since the previous update. The first update only provides the reference.
  void updateStats(const CPUTimes &times);
  auto getData() -> tkm::msg::monitor::CPUStat & { return m_data; }

private:
  tkm::msg::monitor::CPUStat m_data;
  CPUTimes m_last;
  bool m_initialized = false;
};

class SysProcStat final : public MessageSource<tkm::msg::monitor::SysProcStat>
{
public:
  explicit SysProcStat(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                       const std::shared_ptr<StartupData> &startupData = nullptr);

private:
  auto updateStats() -> bool final;

private:
  ProcFile m_file{"/proc/stat"};
  std::map<std::string, CPUStat, std::less<>> m_cpus;
  std::shared_ptr<StartupData> m_startupData = nullptr;
};

} // namespace tkm::monitor
