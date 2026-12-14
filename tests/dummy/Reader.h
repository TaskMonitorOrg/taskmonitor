/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Reader Class
 * @details   Dummy reader
 *-
 */

#pragma once

#include "Options.h"
#include <netinet/in.h>
#include <atomic>
#include <mutex>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <taskmonitor/taskmonitor.h>

#include "../../bswinfra/source/Pollable.h"

using namespace bswi::event;

namespace tkm::monitor
{

class Reader : public Pollable, public std::enable_shared_from_this<Reader>
{
public:
  enum class Type { INET, UNIX };

  explicit Reader(const std::shared_ptr<Options> options, Reader::Type type);
  ~Reader();

  auto getShared() -> std::shared_ptr<Reader> { return shared_from_this(); }
  void setEventSource(bool enabled = true);
  auto getFD(void) -> int { return m_fd; }

  auto connect(bool requestSession = true) -> int;
  bool requestData(tkm::msg::collector::Request_Type type);

  auto getSessionInfo() -> tkm::msg::monitor::SessionInfo { return getCopy(m_sessionInfo); }
  auto getLastProcAcct() -> tkm::msg::monitor::ProcAcct { return getCopy(m_procAcct); }
  auto getLastProcInfo() -> tkm::msg::monitor::ProcInfo { return getCopy(m_procInfo); }
  auto getLastProcEvent() -> tkm::msg::monitor::ProcEvent { return getCopy(m_procEvent); }
  auto getLastCtxInfo() -> tkm::msg::monitor::ContextInfo { return getCopy(m_ctxInfo); }
  auto getLastSysProcStat() -> tkm::msg::monitor::SysProcStat { return getCopy(m_sysProcStat); }
  auto getLastSysProcMemInfo() -> tkm::msg::monitor::SysProcMemInfo
  {
    return getCopy(m_sysProcMemInfo);
  }
  auto getLastSysProcDiskStats() -> tkm::msg::monitor::SysProcDiskStats
  {
    return getCopy(m_sysProcDiskStats);
  }
  auto getLastSysProcPressure() -> tkm::msg::monitor::SysProcPressure
  {
    return getCopy(m_sysProcPressure);
  }
  auto getLastSysProcBuddyInfo() -> tkm::msg::monitor::SysProcBuddyInfo
  {
    return getCopy(m_sysProcBuddyInfo);
  }
  auto getLastSysProcWireless() -> tkm::msg::monitor::SysProcWireless
  {
    return getCopy(m_sysProcWireless);
  }

  auto getLastLogPackage() -> tkm::msg::monitor::LogPackage { return getCopy(m_logPackage); }

  auto getProcAcctCount() -> size_t { return m_procAcctCount; }
  auto getProcInfoCount() -> size_t { return m_procInfoCount; }
  auto getProcEventCount() -> size_t { return m_procEventCount; }
  auto getCtxInfoCount() -> size_t { return m_ctxInfoCount; }
  auto getSysProcStatCount() -> size_t { return m_sysProcStatCount; }
  auto getSysProcMemInfoCount() -> size_t { return m_sysProcMemInfoCount; }
  auto getSysProcDiskStatsCount() -> size_t { return m_sysProcDiskStatsCount; }
  auto getSysProcPressureCount() -> size_t { return m_sysProcPressureCount; }
  auto getSysProcBuddyInfoCount() -> size_t { return m_sysProcBuddyInfoCount; }
  auto getSysProcWirelessCount() -> size_t { return m_sysProcWirelessCount; }
  auto getLogPackageCount() -> size_t { return m_logPackageCount; }
  auto getDataCount() -> size_t { return m_dataCount; } // all data types

public:
  Reader(Reader const &) = delete;
  void operator=(Reader const &) = delete;

private:
  // The messages are updated on the event loop thread
  template <class M>
  auto getCopy(const M &message) -> M
  {
    std::scoped_lock lk(m_mutex);
    return message;
  }

  auto readEnvelope(tkm::msg::Envelope &envelope) -> IAsyncEnvelope::Status
  {
    return m_reader->next(envelope);
  }

  bool writeEnvelope(const tkm::msg::Envelope &envelope)
  {
    if (m_writer->send(envelope) == IAsyncEnvelope::Status::Ok) {
      return m_writer->flush();
    }
    return true;
  }

  auto connectINET() -> int;
  auto connectUNIX() -> int;

private:
  std::mutex m_mutex;
  tkm::msg::monitor::SessionInfo m_sessionInfo{};
  tkm::msg::monitor::ProcAcct m_procAcct{};
  tkm::msg::monitor::ProcInfo m_procInfo{};
  tkm::msg::monitor::ProcEvent m_procEvent{};
  tkm::msg::monitor::ContextInfo m_ctxInfo{};
  tkm::msg::monitor::SysProcStat m_sysProcStat{};
  tkm::msg::monitor::SysProcMemInfo m_sysProcMemInfo{};
  tkm::msg::monitor::SysProcDiskStats m_sysProcDiskStats{};
  tkm::msg::monitor::SysProcPressure m_sysProcPressure{};
  tkm::msg::monitor::SysProcBuddyInfo m_sysProcBuddyInfo{};
  tkm::msg::monitor::SysProcWireless m_sysProcWireless{};
  tkm::msg::monitor::LogPackage m_logPackage{};

  std::atomic<size_t> m_procAcctCount = 0;
  std::atomic<size_t> m_procInfoCount = 0;
  std::atomic<size_t> m_procEventCount = 0;
  std::atomic<size_t> m_ctxInfoCount = 0;
  std::atomic<size_t> m_sysProcStatCount = 0;
  std::atomic<size_t> m_sysProcMemInfoCount = 0;
  std::atomic<size_t> m_sysProcDiskStatsCount = 0;
  std::atomic<size_t> m_sysProcPressureCount = 0;
  std::atomic<size_t> m_sysProcBuddyInfoCount = 0;
  std::atomic<size_t> m_sysProcWirelessCount = 0;
  std::atomic<size_t> m_logPackageCount = 0;
  std::atomic<size_t> m_dataCount = 0;

private:
  std::unique_ptr<tkm::EnvelopeReader> m_reader = nullptr;
  std::unique_ptr<tkm::EnvelopeWriter> m_writer = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  Reader::Type m_type;
  struct sockaddr_in m_INETAddr {
  };
  struct sockaddr_un m_UNIXAddr {
  };
  int m_sockFd = -1;
};

} // namespace tkm::monitor
