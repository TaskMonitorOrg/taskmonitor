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

#include "SysProcDiskStats.h"

namespace tkm::monitor
{

SysProcDiskStats::SysProcDiskStats(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: MessageSource("SysProcDiskStats",
                eventLoop,
                UpdateLane::Pace,
                tkm::msg::collector::Request_Type_GetSysProcDiskStats,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcDiskStats,
                tkm::msg::monitor::Data_What_SysProcDiskStats)
{
}

auto SysProcDiskStats::updateStats() -> bool
{
  auto content = m_file.read();
  tkm::msg::monitor::SysProcDiskStats stats;

  while (!content.empty()) {
    auto line = nextLine(content);
    auto *disk = stats.add_disk();

    disk->set_node_major(nextNumber<uint32_t>(line));
    disk->set_node_minor(nextNumber<uint32_t>(line));
    disk->set_name(std::string(nextToken(line)));
    disk->set_reads_completed(nextNumber<uint64_t>(line));
    disk->set_reads_merged(nextNumber<uint64_t>(line));
    nextToken(line); // sectors read
    disk->set_reads_spent_ms(nextNumber<uint64_t>(line));
    disk->set_writes_completed(nextNumber<uint64_t>(line));
    disk->set_writes_merged(nextNumber<uint64_t>(line));
    nextToken(line); // sectors written
    disk->set_writes_spent_ms(nextNumber<uint64_t>(line));
    disk->set_io_in_progress(nextNumber<uint64_t>(line));
    disk->set_io_spent_ms(nextNumber<uint64_t>(line));
    disk->set_io_weighted_ms(nextNumber<uint64_t>(line));
  }
  m_data.Swap(&stats);

  return true;
}

} // namespace tkm::monitor
