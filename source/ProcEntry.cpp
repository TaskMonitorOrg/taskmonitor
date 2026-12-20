/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEntry Class
 * @details   Represent per process statistics
 *-
 */

#include "ProcEntry.h"
#include "Helpers.h"
#include "Logger.h"
#include "ProcFile.h"

#include <dirent.h>
#include <unistd.h>

namespace tkm::monitor
{

constexpr unsigned ContextNameMaxRetry = 10;

static const FieldSetters<tkm::msg::types::ProcInfoEntry> MemSetters = {
    {"Rss", &tkm::msg::types::ProcInfoEntry::set_mem_rss},
    {"Pss", &tkm::msg::types::ProcInfoEntry::set_mem_pss},
};

ProcEntry::ProcEntry(int pid, const ProcStat &stat, const std::shared_ptr<Options> &options)
: m_options(options)
, m_startTime(stat.startTime)
, m_pid(pid)
, m_countFDs(options->getFor(Options::Key::EnableProcFDCount) ==
             tkmDefaults.valFor(Defaults::Val::True))
{
  m_info.set_comm(stat.name);
  m_info.set_pid(static_cast<uint32_t>(pid));
  m_info.set_ppid(stat.ppid);
  m_info.set_cpu_time(stat.cpuTime);
  updateNStgid();

  // We need to run as root for context identification
  if (getuid() == 0) {
    updateContext();
  } else {
    m_info.set_ctx_id(0);
    m_info.set_ctx_name("generic");
  }
}

void ProcEntry::updateContext()
{
  try {
    m_info.set_ctx_id(tkm::getContextId(m_pid));
  } catch (...) {
    logError() << "Fail to read contextId for pid: " << m_pid;
    return;
  }
#if defined(WITH_LXC)
  m_info.set_ctx_name(
      tkm::getLXCContextName(m_options->getFor(Options::Key::ContainersPath), m_info.ctx_id()));
#elif defined(WITH_CGROUPS_CONTEXT)
  m_info.set_ctx_name(tkm::getGRPContextName(
      m_options->getFor(Options::Key::CGroupsContextPath), m_info.ctx_id(), m_info.pid()));
#endif
}

auto ProcEntry::parseNStgid(std::string_view status) -> std::optional<uint32_t>
{
  while (!status.empty()) {
    auto line = nextLine(status);
    if (nextToken(line) != "NStgid:") {
      continue;
    }

    // One value per nested PID namespace, from the outermost to the process own namespace
    std::string_view last;
    for (auto token = nextToken(line); !token.empty(); token = nextToken(line)) {
      last = token;
    }

    try {
      return toNumber<uint32_t>(last);
    } catch (const std::runtime_error &e) {
      logError() << "Proc status NStgid parse error. " << e.what();
      return std::nullopt;
    }
  }

  return std::nullopt;
}

void ProcEntry::updateNStgid()
{
  thread_local std::string buffer;
  std::optional<uint32_t> nstgid;

  // The TGID namespace does not change during the process lifetime so we read it once
  if (const auto content = readFile("/proc/" + std::to_string(m_pid) + "/status", buffer)) {
    nstgid = parseNStgid(*content);
  }

  // Without the field (old kernels or process gone) the PID is the best guess
  m_info.set_nstgid(nstgid.value_or(static_cast<uint32_t>(m_pid)));
}

auto ProcEntry::update() -> bool
{
  const auto stat = ProcStat::read(m_pid);

  if (!stat.has_value() || !isSameProcess(*stat)) {
    return false;
  }

  // The process can be moved to its context after we create the entry
  if ((m_info.ctx_name() == "unknown") && (m_contextRetryCount < ContextNameMaxRetry)) {
    m_contextRetryCount++;
    updateContext();
  }

  m_info.set_comm(stat->name);
  m_info.set_ppid(stat->ppid);
  updateCPUInfo(*stat);
  updateMemInfo(*stat);
  if (m_countFDs) {
    updateFDCount();
  }

  return true;
}

void ProcEntry::updateCPUInfo(const ProcStat &stat)
{
  using USec = std::chrono::microseconds;
  const auto timeNow = std::chrono::steady_clock::now();
  const auto durationUs = std::chrono::duration_cast<USec>(timeNow - m_lastUpdateTime).count();
  uint64_t percent = 0;

  // First update has no reference. The CPU time can also go backwards.
  if ((m_lastUpdateTime.time_since_epoch().count() != 0) && (durationUs > 0) &&
      (stat.cpuTime > m_info.cpu_time())) {
    percent = ((stat.cpuTime - m_info.cpu_time()) * 1000000) / static_cast<uint64_t>(durationUs);
  }

  m_lastUpdateTime = timeNow;
  m_info.set_cpu_time(stat.cpuTime);
  m_info.set_cpu_percent(static_cast<uint32_t>(percent));
}

void ProcEntry::updateMemInfo(const ProcStat &stat)
{
  thread_local std::string buffer;

  m_info.set_mem_rss(0);
  m_info.set_mem_pss(0);

  // The kernel threads and the zombie processes have no memory mapped
  if (stat.kernelThread || (stat.state == 'Z')) {
    return;
  }

  if (const auto content = readFile("/proc/" + std::to_string(m_pid) + "/smaps_rollup", buffer)) {
    parseFields(*content, MemSetters, m_info);
  }
}

void ProcEntry::updateFDCount()
{
  uint32_t count = 0;

  if (auto *dir = ::opendir(("/proc/" + std::to_string(m_pid) + "/fd").c_str())) {
    while (const auto *entry = ::readdir(dir)) {
      if (entry->d_name[0] != '.') {
        count++;
      }
    }
    ::closedir(dir);
  }
  m_info.set_fd_count(count);
}

auto ProcEntry::isStopped() -> bool
{
  const auto stat = ProcStat::read(m_pid);
  return stat.has_value() && (stat->state == 'T');
}

} // namespace tkm::monitor
