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

#include <taskmonitor/taskmonitor.h>

#include "ICollector.h"
#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"

using namespace bswi::event;

namespace tkm::monitor
{

class StartupData : public std::enable_shared_from_this<StartupData>
{

  struct CPUStartupData {
  public:
    explicit CPUStartupData(const tkm::msg::monitor::SysProcStat &data)
    {
      struct timespec currentTime{};

      clock_gettime(CLOCK_REALTIME, &currentTime);
      m_systemTime = currentTime.tv_sec;
      clock_gettime(CLOCK_MONOTONIC, &currentTime);
      m_monotonicTime = currentTime.tv_sec;

      m_data.CopyFrom(data);
    };
    CPUStartupData(CPUStartupData const &) = delete;
    auto operator=(CPUStartupData const &) -> CPUStartupData & = delete;
    CPUStartupData(CPUStartupData &&) = delete;
    auto operator=(CPUStartupData &&) -> CPUStartupData & = delete;
    ~CPUStartupData() = default;

    auto getData() -> const tkm::msg::monitor::SysProcStat & { return m_data; }
    auto getMonotonicTime() -> long { return m_monotonicTime; };
    auto getSystemTime() -> long { return m_systemTime; };

  private:
    tkm::msg::monitor::SysProcStat m_data;
    long m_monotonicTime;
    long m_systemTime;
  };

  struct MEMStartupData {
  public:
    explicit MEMStartupData(const tkm::msg::monitor::SysProcMemInfo &data)
    {
      struct timespec currentTime{};

      clock_gettime(CLOCK_REALTIME, &currentTime);
      m_systemTime = currentTime.tv_sec;
      clock_gettime(CLOCK_MONOTONIC, &currentTime);
      m_monotonicTime = currentTime.tv_sec;

      m_data.CopyFrom(data);
    };
    MEMStartupData(MEMStartupData const &) = delete;
    auto operator=(MEMStartupData const &) -> MEMStartupData & = delete;
    MEMStartupData(MEMStartupData &&) = delete;
    auto operator=(MEMStartupData &&) -> MEMStartupData & = delete;
    ~MEMStartupData() = default;

    auto getData() -> const tkm::msg::monitor::SysProcMemInfo & { return m_data; }
    auto getMonotonicTime() -> long { return m_monotonicTime; };
    auto getSystemTime() -> long { return m_systemTime; };

  private:
    tkm::msg::monitor::SysProcMemInfo m_data;
    long m_monotonicTime;
    long m_systemTime;
  };

  struct PSIStartupData {
  public:
    explicit PSIStartupData(const tkm::msg::monitor::SysProcPressure &data)
    {
      struct timespec currentTime{};

      clock_gettime(CLOCK_REALTIME, &currentTime);
      m_systemTime = currentTime.tv_sec;
      clock_gettime(CLOCK_MONOTONIC, &currentTime);
      m_monotonicTime = currentTime.tv_sec;

      m_data.CopyFrom(data);
    };
    PSIStartupData(PSIStartupData const &) = delete;
    auto operator=(PSIStartupData const &) -> PSIStartupData & = delete;
    PSIStartupData(PSIStartupData &&) = delete;
    auto operator=(PSIStartupData &&) -> PSIStartupData & = delete;
    ~PSIStartupData() = default;

    auto getData() -> const tkm::msg::monitor::SysProcPressure & { return m_data; }
    auto getMonotonicTime() -> long { return m_monotonicTime; };
    auto getSystemTime() -> long { return m_systemTime; };

  private:
    tkm::msg::monitor::SysProcPressure m_data;
    long m_monotonicTime;
    long m_systemTime;
  };

public:
  enum class Action { CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

public:
  explicit StartupData(const std::shared_ptr<Options> &options);
  StartupData(StartupData const &) = delete;
  auto operator=(StartupData const &) -> StartupData & = delete;
  StartupData(StartupData &&) = delete;
  auto operator=(StartupData &&) -> StartupData & = delete;
  virtual ~StartupData() = default;

public:
  auto getShared() -> std::shared_ptr<StartupData> { return shared_from_this(); }

  auto expired() -> bool { return m_expired; }
  void dropData();

  auto getCpuList() -> const std::vector<std::shared_ptr<CPUStartupData>> & { return m_cpuList; }
  auto getMemList() -> const std::vector<std::shared_ptr<MEMStartupData>> & { return m_memList; }
  auto getPsiList() -> const std::vector<std::shared_ptr<PSIStartupData>> & { return m_psiList; }
  void addCpuData(const tkm::msg::monitor::SysProcStat &data);
  void addMemData(const tkm::msg::monitor::SysProcMemInfo &data);
  void addPsiData(const tkm::msg::monitor::SysProcPressure &data);

  auto pushRequest(StartupData::Request &request) -> int;
  void setEventSource(bool enabled = true);

private:
  auto requestHandler(const Request &request) -> bool;

private:
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::vector<std::shared_ptr<CPUStartupData>> m_cpuList;
  std::vector<std::shared_ptr<MEMStartupData>> m_memList;
  std::vector<std::shared_ptr<PSIStartupData>> m_psiList;
  bool m_expired = false;
};

} // namespace tkm::monitor
