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

#include "ProcStat.h"
#include "Logger.h"
#include "ProcFile.h"

#include <stdexcept>

namespace tkm::monitor
{

constexpr uint64_t KernelThreadFlag = 0x00200000; // PF_KTHREAD

// The process name as printed in /proc/<pid>/status with the blanks collapsed
static auto normalizeName(std::string_view comm) -> std::string
{
  std::string name;

  for (const char ch : comm) {
    if (ch == '\n') {
      name += "\\n";
    } else if (ch == '\\') {
      name += "\\\\";
    } else if ((ch == ' ') || ((ch >= '\t') && (ch <= '\r'))) {
      if (!name.empty() && (name.back() != ' ')) {
        name += ' ';
      }
    } else {
      name += ch;
    }
  }
  if (!name.empty() && (name.back() == ' ')) {
    name.pop_back();
  }

  return name;
}

auto ProcStat::parse(std::string_view content) -> std::optional<ProcStat>
{
  // Format: pid (name) state ppid ... The name can contain blanks and parentheses.
  const auto nameStart = content.find('(');
  const auto nameEnd = content.rfind(')');
  if ((nameStart == std::string_view::npos) || (nameEnd == std::string_view::npos) ||
      (nameEnd < nameStart)) {
    return std::nullopt;
  }

  const auto skipTokens = [&content](size_t count) {
    while (count-- > 0) {
      nextToken(content);
    }
  };

  ProcStat stat;
  stat.name = normalizeName(content.substr(nameStart + 1, nameEnd - nameStart - 1));
  content.remove_prefix(nameEnd + 1);

  try {
    const auto state = nextToken(content); // field 3
    if (!state.empty()) {
      stat.state = state.front();
    }
    stat.ppid = nextNumber<uint32_t>(content); // field 4
    skipTokens(4);
    stat.kernelThread = (nextNumber<uint64_t>(content) & KernelThreadFlag) != 0; // field 9
    skipTokens(4);
    stat.cpuTime = nextNumber<uint64_t>(content);  // field 14
    stat.cpuTime += nextNumber<uint64_t>(content); // field 15
    skipTokens(6);
    stat.startTime = nextNumber<uint64_t>(content); // field 22
  } catch (const std::runtime_error &e) {
    logError() << "Proc stat file parse error. " << e.what();
    return std::nullopt;
  }

  return stat;
}

auto ProcStat::read(int pid) -> std::optional<ProcStat>
{
  thread_local std::string buffer;
  const auto content = readFile("/proc/" + std::to_string(pid) + "/stat", buffer);

  return content.has_value() ? parse(*content) : std::nullopt;
}

} // namespace tkm::monitor
