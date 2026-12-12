/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcMemInfo Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#include "SysProcMemInfo.h"
#ifdef WITH_STARTUP_DATA
#include "StartupData.h"
#endif

namespace tkm::monitor
{

static const FieldSetters<tkm::msg::monitor::SysProcMemInfo> Setters = {
    {"MemTotal", &tkm::msg::monitor::SysProcMemInfo::set_mem_total},
    {"MemFree", &tkm::msg::monitor::SysProcMemInfo::set_mem_free},
    {"MemAvailable", &tkm::msg::monitor::SysProcMemInfo::set_mem_available},
    {"Cached", &tkm::msg::monitor::SysProcMemInfo::set_mem_cached},
    {"Active", &tkm::msg::monitor::SysProcMemInfo::set_active},
    {"Inactive", &tkm::msg::monitor::SysProcMemInfo::set_inactive},
    {"Slab", &tkm::msg::monitor::SysProcMemInfo::set_slab},
    {"KReclaimable", &tkm::msg::monitor::SysProcMemInfo::set_kreclaimable},
    {"SReclaimable", &tkm::msg::monitor::SysProcMemInfo::set_sreclaimable},
    {"SUnreclaim", &tkm::msg::monitor::SysProcMemInfo::set_sunreclaim},
    {"KernelStack", &tkm::msg::monitor::SysProcMemInfo::set_kernel_stack},
    {"SwapTotal", &tkm::msg::monitor::SysProcMemInfo::set_swap_total},
    {"SwapFree", &tkm::msg::monitor::SysProcMemInfo::set_swap_free},
    {"SwapCached", &tkm::msg::monitor::SysProcMemInfo::set_swap_cached},
    {"CmaTotal", &tkm::msg::monitor::SysProcMemInfo::set_cma_total},
    {"CmaFree", &tkm::msg::monitor::SysProcMemInfo::set_cma_free},
};

static auto getPercent(uint64_t value, uint64_t total) -> uint32_t
{
  return (total > 0) ? static_cast<uint32_t>(value * 100 / total) : 0;
}

SysProcMemInfo::SysProcMemInfo(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                               const std::shared_ptr<StartupData> &startupData)
: MessageSource("SysProcMemInfo",
                eventLoop,
                UpdateLane::Fast,
                tkm::msg::collector::Request_Type_GetSysProcMemInfo,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcMemInfo,
                tkm::msg::monitor::Data_What_SysProcMemInfo)
, m_startupData(startupData)
{
}

auto SysProcMemInfo::updateStats() -> bool
{
  parseFields(m_file.read(), Setters, m_data);
  m_data.set_mem_percent(getPercent(m_data.mem_available(), m_data.mem_total()));
  m_data.set_swap_percent(getPercent(m_data.swap_free(), m_data.swap_total()));

#ifdef WITH_STARTUP_DATA
  if (m_startupData != nullptr) {
    m_startupData->addMemData(m_data);
  }
#endif

  return true;
}

} // namespace tkm::monitor
