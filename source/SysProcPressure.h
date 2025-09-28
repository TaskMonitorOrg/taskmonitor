/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcPresure Class
 * @details   Collect and report PSI information
 *-
 */

#pragma once

#include <taskmonitor/taskmonitor.h>

#include <utility>

#include "ICollector.h"
#include "IDataSource.h"
#include "Options.h"

#include "../bswinfra/source/AsyncQueue.h"
#include "../bswinfra/source/SafeList.h"

using namespace bswi::event;

namespace tkm::monitor
{

struct PressureStat : public std::enable_shared_from_this<PressureStat> {
public:
  explicit PressureStat(std::string name)
  : m_name(std::move(name)) {};
  PressureStat(PressureStat const &) = delete;
  auto operator=(PressureStat const &) -> PressureStat & = delete;
  PressureStat(PressureStat &&) = delete;
  auto operator=(PressureStat &&) -> PressureStat & = delete;
  ~PressureStat() = default;

  void updateStats();
  auto getName() -> const std::string & { return m_name; }
  auto getDataSome() -> tkm::msg::monitor::PSIData & { return m_dataSome; }
  auto getDataFull() -> tkm::msg::monitor::PSIData & { return m_dataFull; }

private:
  tkm::msg::monitor::PSIData m_dataSome;
  tkm::msg::monitor::PSIData m_dataFull;
  std::string m_name;
};

class SysProcPressure : public IDataSource, public std::enable_shared_from_this<SysProcPressure>
{
public:
  enum class Action { UpdateStats, CollectAndSend };
  using Request = struct Request {
    Action action;
    std::shared_ptr<ICollector> collector;
  };

  explicit SysProcPressure(const std::shared_ptr<Options> &options);
  SysProcPressure(SysProcPressure const &) = delete;
  auto operator=(SysProcPressure const &) -> SysProcPressure & = delete;
  SysProcPressure(SysProcPressure &&) = delete;
  auto operator=(SysProcPressure &&) -> SysProcPressure & = delete;
  virtual ~SysProcPressure() = default;

public:
  auto getShared() -> std::shared_ptr<SysProcPressure> { return shared_from_this(); }
  auto pushRequest(SysProcPressure::Request &request) -> int;
  auto getProcPressure() -> tkm::msg::monitor::SysProcPressure & { return m_psiData; }
  auto getProcEntries() -> bswi::util::SafeList<std::shared_ptr<PressureStat>> &
  {
    return m_entries;
  }
  void setEventSource(bool enabled = true);
  auto update() -> bool final;

private:
  auto requestHandler(const Request &request) -> bool;

private:
  bswi::util::SafeList<std::shared_ptr<PressureStat>> m_entries{"StatPressureList"};
  std::shared_ptr<AsyncQueue<Request>> m_queue = nullptr;
  std::shared_ptr<Options> m_options = nullptr;
  tkm::msg::monitor::SysProcPressure m_psiData;
};

} // namespace tkm::monitor
