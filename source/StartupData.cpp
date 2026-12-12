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

#include "StartupData.h"
#include "Logger.h"

namespace tkm::monitor
{

StartupData::StartupData(const std::shared_ptr<Options> &options,
                         const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
: DataSource("StartupData",
             eventLoop,
             UpdateLane::Slow,
             {{tkm::msg::collector::Request_Type_GetStartupData,
               tkm::strings::CollectAndSend,
               UpdateLane::Slow,
               std::nullopt}})
, m_timeout(std::stoul(options->getFor(Options::Key::StartupDataCleanupTime)))
{
}

void StartupData::setEventSource(bool enabled)
{
  DataSource::setEventSource(enabled);

  if (!enabled) {
    if (m_expireTimer != nullptr) {
      m_eventLoop->removeSource(m_expireTimer);
      m_expireTimer.reset();
    }
    return;
  }

  if ((m_expireTimer == nullptr) && !m_expired) {
    logDebug() << "Startup data will expire in " << m_timeout << " usec";
    m_expireTimer = std::make_shared<bswi::event::Timer>(
        "StartupDataTimer", [self = weak_from_this()]() {
          if (const auto startupData = self.lock()) {
            startupData->dropData();
          }
          return false;
        });
    m_expireTimer->start(m_timeout, false);
    m_eventLoop->addSource(m_expireTimer, bswi::event::IEventSource::Priority::Normal);
  }
}

void StartupData::dropData()
{
  if (!m_expired) {
    logDebug() << "Startup data cache dropped";
    DataList().swap(m_cpuList);
    DataList().swap(m_memList);
    DataList().swap(m_psiList);
    m_expired = true;
  }
}

void StartupData::addCpuData(const tkm::msg::monitor::SysProcStat &data)
{
  if (!m_expired) {
    m_cpuList.push_back(makeData(tkm::msg::monitor::Data_What_SysProcStat, data));
  }
}

void StartupData::addMemData(const tkm::msg::monitor::SysProcMemInfo &data)
{
  if (!m_expired) {
    m_memList.push_back(makeData(tkm::msg::monitor::Data_What_SysProcMemInfo, data));
  }
}

void StartupData::addPsiData(const tkm::msg::monitor::SysProcPressure &data)
{
  if (!m_expired) {
    m_psiList.push_back(makeData(tkm::msg::monitor::Data_What_SysProcPressure, data));
  }
}

auto StartupData::collectAndSend(const std::shared_ptr<ICollector> &collector) -> bool
{
  if (m_expired) {
    return true;
  }

  for (const auto *list : {&m_cpuList, &m_memList, &m_psiList}) {
    for (const auto &data : *list) {
      collector->queueData(data);
    }
  }
  collector->flush();

  return true;
}

} // namespace tkm::monitor
