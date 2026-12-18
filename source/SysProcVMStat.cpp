/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcVMStat Class
 * @details   Collect and report information from /proc/meminfo
 *-
 */

#include "SysProcVMStat.h"

namespace tkm::monitor
{

static const FieldSetters<tkm::msg::types::SysProcVMStat> Setters = {
    {"pgpgin", &tkm::msg::types::SysProcVMStat::set_pgpgin},
    {"pgpgout", &tkm::msg::types::SysProcVMStat::set_pgpgout},
    {"pswpin", &tkm::msg::types::SysProcVMStat::set_pswpin},
    {"pswpout", &tkm::msg::types::SysProcVMStat::set_pswpout},
    {"pgmajfault", &tkm::msg::types::SysProcVMStat::set_pgmajfault},
    {"pgreuse", &tkm::msg::types::SysProcVMStat::set_pgreuse},
    {"pgsteal_kswapd", &tkm::msg::types::SysProcVMStat::set_pgsteal_kswapd},
    {"pgsteal_direct", &tkm::msg::types::SysProcVMStat::set_pgsteal_direct},
    {"pgsteal_khugepaged", &tkm::msg::types::SysProcVMStat::set_pgsteal_khugepaged},
    {"pgsteal_anon", &tkm::msg::types::SysProcVMStat::set_pgsteal_anon},
    {"pgsteal_file", &tkm::msg::types::SysProcVMStat::set_pgsteal_file},
    {"pgscan_kswapd", &tkm::msg::types::SysProcVMStat::set_pgscan_kswapd},
    {"pgscan_direct", &tkm::msg::types::SysProcVMStat::set_pgscan_direct},
    {"pgscan_khugepaged", &tkm::msg::types::SysProcVMStat::set_pgscan_khugepaged},
    {"pgscan_direct_throttle", &tkm::msg::types::SysProcVMStat::set_pgscan_direct_throttle},
    {"pgscan_anon", &tkm::msg::types::SysProcVMStat::set_pgscan_anon},
    {"pgscan_file", &tkm::msg::types::SysProcVMStat::set_pgscan_file},
    {"oom_kill", &tkm::msg::types::SysProcVMStat::set_oom_kill},
    {"compact_stall", &tkm::msg::types::SysProcVMStat::set_compact_stall},
    {"compact_fail", &tkm::msg::types::SysProcVMStat::set_compact_fail},
    {"compact_success", &tkm::msg::types::SysProcVMStat::set_compact_success},
    {"thp_fault_alloc", &tkm::msg::types::SysProcVMStat::set_thp_fault_alloc},
    {"thp_collapse_alloc", &tkm::msg::types::SysProcVMStat::set_thp_collapse_alloc},
    {"thp_collapse_alloc_failed", &tkm::msg::types::SysProcVMStat::set_thp_collapse_alloc_failed},
    {"thp_file_alloc", &tkm::msg::types::SysProcVMStat::set_thp_file_alloc},
    {"thp_file_mapped", &tkm::msg::types::SysProcVMStat::set_thp_file_mapped},
    {"thp_split_page", &tkm::msg::types::SysProcVMStat::set_thp_split_page},
    {"thp_split_page_failed", &tkm::msg::types::SysProcVMStat::set_thp_split_page_failed},
    {"thp_zero_page_alloc", &tkm::msg::types::SysProcVMStat::set_thp_zero_page_alloc},
    {"thp_zero_page_alloc_failed",
     &tkm::msg::types::SysProcVMStat::set_thp_zero_page_alloc_failed},
    {"thp_swpout", &tkm::msg::types::SysProcVMStat::set_thp_swpout},
    {"thp_swpout_fallback", &tkm::msg::types::SysProcVMStat::set_thp_swpout_fallback},
};

SysProcVMStat::SysProcVMStat(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: MessageSource("SysProcVMStat",
                eventLoop,
                UpdateLane::Slow,
                tkm::msg::types::SysProcVMStatSource)
{
}

auto SysProcVMStat::updateStats() -> bool
{
  parseFields(m_file.read(), Setters, m_data);
  return true;
}

} // namespace tkm::monitor
