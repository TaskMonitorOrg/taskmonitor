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

#include <string>
#include <unistd.h>

#include "SysProcPressure.h"
#ifdef WITH_STARTUP_DATA
#include "StartupData.h"
#endif

namespace tkm::monitor
{

static auto toFloat(std::string_view value) -> float
{
  return std::stof(std::string(value));
}

SysProcPressure::SysProcPressure(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                                 const std::shared_ptr<StartupData> &startupData)
: MessageSource("SysProcPressure",
                eventLoop,
                UpdateLane::Pace,
                tkm::msg::collector::Request_Type_GetSysProcPressure,
                tkm::msg::monitor::SessionInfo_DataSource_SysProcPressure,
                tkm::msg::monitor::Data_What_SysProcPressure)
, m_startupData(startupData)
{
  // Both entries are always sent, even if the kernel provides only one
  addResource("cpu", m_data.mutable_cpu_some(), m_data.mutable_cpu_full());
  addResource("memory", m_data.mutable_mem_some(), m_data.mutable_mem_full());
  addResource("io", m_data.mutable_io_some(), m_data.mutable_io_full());
}

void SysProcPressure::addResource(const std::string &name, PSIData *some, PSIData *full)
{
  const std::string path = "/proc/pressure/" + name;

  if (::access(path.c_str(), F_OK) == 0) {
    m_resources.emplace_back(path, some, full);
  }
}

auto SysProcPressure::updateStats() -> bool
{
  for (auto &resource : m_resources) {
    auto content = resource.file.read();

    while (!content.empty()) {
      auto line = nextLine(content);
      auto *data = (nextToken(line) == "some") ? resource.some : resource.full;

      for (auto token = nextToken(line); !token.empty(); token = nextToken(line)) {
        const auto separator = token.find('=');
        if (separator == std::string_view::npos) {
          continue;
        }

        const auto key = token.substr(0, separator);
        const auto value = token.substr(separator + 1);

        if (key == "total") {
          data->set_total(toNumber<uint64_t>(value));
        } else if (key == "avg10") {
          data->set_avg10(toFloat(value));
        } else if (key == "avg60") {
          data->set_avg60(toFloat(value));
        } else if (key == "avg300") {
          data->set_avg300(toFloat(value));
        }
      }
    }
  }

#ifdef WITH_STARTUP_DATA
  if (m_startupData != nullptr) {
    m_startupData->addPsiData(m_data);
  }
#endif

  return true;
}

} // namespace tkm::monitor
