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

#if __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif

#include "Application.h"
#include "Helpers.h"
#include "SysProcPressure.h"

namespace tkm::monitor
{

static auto doUpdateStats(const std::shared_ptr<SysProcPressure> &mgr) -> bool;
static auto doCollectAndSend(const std::shared_ptr<SysProcPressure> &mgr,
                             const IDataSource::Request &request) -> bool;

static auto tokenize(const std::string &str, const char &ch) -> std::vector<std::string>
{
  std::string next;
  std::vector<std::string> result;

  for (char it : str) {
    if (it == ch) {
      if (!next.empty()) {
        result.push_back(next);
        next.clear();
      }
    } else {
      next += it;
    }
  }

  if (!next.empty()) {
    result.push_back(next);
  }

  return result;
}

void PressureStat::updateStats()
{
  std::ifstream file("/proc/pressure/" + m_name);

  if (file.is_open()) {
    std::string line;
    while (std::getline(file, line)) {
      std::vector<std::string> tokens;
      std::stringstream ss(line);
      std::string buf;

      while (ss >> buf) {
        tokens.push_back(buf);
      }

      tkm::msg::monitor::PSIData data;
      for (size_t i = 1; i < tokens.size(); i++) {
        std::vector<std::string> keyVal = tokenize(tokens[i], '=');

        if (keyVal.size() == 2) {
          if (keyVal[0] == "avg10") {
            data.set_avg10(std::stof(keyVal[1]));
          } else if (keyVal[0] == "avg60") {
            data.set_avg60(std::stof(keyVal[1]));
          } else if (keyVal[0] == "avg300") {
            data.set_avg300(std::stof(keyVal[1]));
          } else if (keyVal[0] == "total") {
            data.set_total(std::stoull(keyVal[1]));
          }
        }
      }

      if (tokens[0] == "some") {
        m_dataSome = data;
      } else {
        m_dataFull = data;
      }
    }
  } else {
    logError() << "Cannot open pressure file: " << "/proc/pressure/" + m_name;
  }
}

SysProcPressure::SysProcPressure(const std::shared_ptr<Options> &options)
: m_options(options)
{
  if (fs::exists("/proc/pressure/cpu")) {
    std::shared_ptr<PressureStat> entry = std::make_shared<PressureStat>("cpu");
    m_entries.append(entry);
  }
  if (fs::exists("/proc/pressure/memory")) {
    std::shared_ptr<PressureStat> entry = std::make_shared<PressureStat>("memory");
    m_entries.append(entry);
  }
  if (fs::exists("/proc/pressure/io")) {
    std::shared_ptr<PressureStat> entry = std::make_shared<PressureStat>("io");
    m_entries.append(entry);
  }
  m_entries.commit();

  m_queue = std::make_shared<AsyncQueue<Request>>(
      "SysProcPressureQueue",
      [this](const Request &request) -> bool { return requestHandler(request); });
}

auto SysProcPressure::pushRequest(Request &request) -> int
{
  return m_queue->push(request);
}

void SysProcPressure::setEventSource(bool enabled)
{
  if (enabled) {
    App()->addEventSource(m_queue);
  } else {
    App()->remEventSource(m_queue);
  }
}

auto SysProcPressure::update() -> bool
{
  if (getUpdatePending()) {
    return true;
  }

  IDataSource::Request request = {.action = tkm::strings::UpdateStats, .collector = nullptr};
  bool status = pushRequest(request);

  if (status) {
    setUpdatePending(true);
  }

  return status;
}

auto SysProcPressure::requestHandler(const Request &request) -> bool
{
  if (request.action == tkm::strings::UpdateStats) {
    const auto &result = doUpdateStats(getShared());
    setUpdatePending(false);
    return result;
  }
  if (request.action == tkm::strings::CollectAndSend) {
    return doCollectAndSend(getShared(), request);
  }

  logError() << "SysProcPressure: Unknown action request " << request.action;

  return false;
}

static auto doUpdateStats(const std::shared_ptr<SysProcPressure> &mgr) -> bool
{
  mgr->getProcEntries().foreach ([&mgr](const std::shared_ptr<PressureStat> &entry) -> void {
    entry->updateStats();
    if (entry->getName() == "cpu") {
      mgr->getProcPressure().mutable_cpu_some()->CopyFrom(entry->getDataSome());
      mgr->getProcPressure().mutable_cpu_full()->CopyFrom(entry->getDataFull());
    } else if (entry->getName() == "memory") {
      mgr->getProcPressure().mutable_mem_some()->CopyFrom(entry->getDataSome());
      mgr->getProcPressure().mutable_mem_full()->CopyFrom(entry->getDataFull());
    } else if (entry->getName() == "io") {
      mgr->getProcPressure().mutable_io_some()->CopyFrom(entry->getDataSome());
      mgr->getProcPressure().mutable_io_full()->CopyFrom(entry->getDataFull());
    }
  });

#ifdef WITH_STARTUP_DATA
  if (App()->getStartupData() != nullptr) {
    if (!App()->getStartupData()->expired()) {
      App()->getStartupData()->addPsiData(mgr->getProcPressure());
    }
  }
#endif

  return true;
}

static auto doCollectAndSend(const std::shared_ptr<SysProcPressure> &mgr,
                             const IDataSource::Request &request) -> bool
{
  tkm::msg::monitor::Data data;

  data.set_what(tkm::msg::monitor::Data_What_SysProcPressure);

  struct timespec currentTime{};
  clock_gettime(CLOCK_REALTIME, &currentTime);
  data.set_system_time_sec(static_cast<uint64_t>(currentTime.tv_sec));
  clock_gettime(CLOCK_MONOTONIC, &currentTime);
  data.set_monotonic_time_sec(static_cast<uint64_t>(currentTime.tv_sec));

  data.mutable_payload()->PackFrom(mgr->getProcPressure());
  request.collector->sendData(data);

  return true;
}

} // namespace tkm::monitor
