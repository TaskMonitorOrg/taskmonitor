/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcStat Class
 * @details   Process data from /proc/<pid>/stat
 *-
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tkm::monitor
{

struct ProcStat {
  std::string name;
  char state = '?';
  uint32_t ppid = 0;
  uint64_t cpuTime = 0;   // user and system time in clock ticks
  uint64_t startTime = 0; // together with the PID identifies the process
  bool kernelThread = false;

  // Returns nullopt if the process does not exist or the content cannot be parsed
  static auto read(int pid) -> std::optional<ProcStat>;
  static auto parse(std::string_view content) -> std::optional<ProcStat>;
};

} // namespace tkm::monitor
