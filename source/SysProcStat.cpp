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

#include "SysProcStat.h"
#ifdef WITH_STARTUP_DATA
#include "StartupData.h"
#endif

namespace tkm::monitor
{

void CPUStat::updateStats(const CPUTimes &times)
{
  std::array<uint64_t, CPUTimes::Field::Count> diff{};
  uint64_t total = 0;

  if (m_initialized) {
    for (size_t i = 0; i < diff.size(); i++) {
      // The counters can go backwards (iowait, CPU hotplug or resume from suspend)
      if (times.ticks[i] > m_last.ticks[i]) {
        diff[i] = times.ticks[i] - m_last.ticks[i];
        total += diff[i];
      }
    }
  }

  m_last = times;
  m_initialized = true;

  if (total == 0) {
    return;
  }

  const auto percent = [&diff, total](CPUTimes::Field field) {
    return static_cast<uint32_t>(diff[field] * 100 / total);
  };
  m_data.set_usr(percent(CPUTimes::Field::User));
  m_data.set_sys(percent(CPUTimes::Field::System));
  m_data.set_iow(percent(CPUTimes::Field::IOWait));
  m_data.set_all(m_data.usr() + m_data.sys() + m_data.iow());
}

SysProcStat::SysProcStat(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                         const std::shared_ptr<StartupData> &startupData)
: MessageSource("SysProcStat",
                eventLoop,
                UpdateLane::Fast,
                tkm::msg::collector::Request_Type_GetSysProcStat,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcStat,
                tkm::msg::monitor::Data_What_SysProcStat)
, m_startupData(startupData)
{
}

auto SysProcStat::updateStats() -> bool
{
  auto content = m_file.read();
  tkm::msg::monitor::SysProcStat stat;

  // The cpu lines are at the start of the file
  while (content.rfind("cpu", 0) == 0) {
    auto line = nextLine(content);
    const auto name = nextToken(line);

    // The guest time is already included by kernel in user and nice time
    CPUTimes times;
    for (auto &ticks : times.ticks) {
      ticks = nextNumber<uint64_t>(line);
    }

    auto it = m_cpus.find(name);
    if (it == m_cpus.end()) {
      it = m_cpus.emplace(name, CPUStat()).first;
      it->second.getData().set_name(it->first);
    }
    it->second.updateStats(times);

    if (name == "cpu") {
      stat.mutable_cpu()->CopyFrom(it->second.getData());
    } else {
      stat.add_core()->CopyFrom(it->second.getData());
    }
  }
  m_data.Swap(&stat); // the offline cores are not reported

#ifdef WITH_STARTUP_DATA
  if (m_startupData != nullptr) {
    m_startupData->addCpuData(m_data);
  }
#endif

  return true;
}

} // namespace tkm::monitor
