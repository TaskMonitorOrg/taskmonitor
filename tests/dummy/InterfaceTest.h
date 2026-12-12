/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Common tests for the servers
 * @details   Common tests for the servers
 *-
 */

#pragma once

#include <fstream>
#include <taskmonitor/taskmonitor.h>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "../tests/dummy/Reader.h"
#include "DataSourceRegistry.h"
#include "ProcRegistry.h"
#include "StateManager.h"
#include "SysProcBuddyInfo.h"
#include "SysProcDiskStats.h"
#include "SysProcMemInfo.h"
#include "SysProcPressure.h"
#include "SysProcStat.h"

namespace tkm::monitor
{

template <class Server, Reader::Type ReaderType>
class InterfaceTest : public ApplicationTest
{
protected:
  InterfaceTest()
  : ApplicationTest("assets/taskmonitor_var0.conf")
  {
  }

  void SetUp() override
  {
    const auto &loop = m_app->getEventLoop();

    m_stateManager = createModule<StateManager>(m_app->getOptions(), loop);
    m_registry = std::make_shared<DataSourceRegistry>(1000000, 2000000, 3000000);
    m_source = std::make_shared<SysProcStat>(loop); // used to check the number of collectors
    m_registry->add(m_source);
    m_server =
        std::make_shared<Server>(m_app->getOptions(), loop, m_stateManager, m_registry);
  }
  void TearDown() override
  {
    stopApp();
    m_server->stop();
    ApplicationTest::TearDown();
  }

  void addSource(const std::shared_ptr<DataSource> &source)
  {
    addModule(source);
    m_registry->add(source);
    source->update();
  }

  void connect()
  {
    EXPECT_NO_THROW(m_server->start());
    m_reader = std::make_shared<Reader>(m_app->getOptions(), ReaderType);
    EXPECT_EQ(m_reader->connect(), 0);
    addModule(m_reader);
    EXPECT_TRUE(waitFor([this]() { return !m_reader->getSessionInfo().hash().empty(); }));
    EXPECT_EQ(m_source->getCollectorCount(), 1);
  }

  auto waitDisconnected() -> bool
  {
    return waitFor([this]() { return m_source->getCollectorCount() == 0; });
  }

  // Returns true if we receive one data message for the request
  template <class Counter>
  auto isProvided(tkm::msg::collector::Request_Type type, Counter counter) -> bool
  {
    const auto count = ((*m_reader).*counter)();
    EXPECT_TRUE(m_reader->requestData(type));
    const auto received = waitFor([&]() { return ((*m_reader).*counter)() > count; }, 500);
    EXPECT_LE(((*m_reader).*counter)(), count + 1);
    return received;
  }

  void checkStartStop()
  {
    EXPECT_NO_THROW(m_server->start());
    EXPECT_NO_THROW(m_server->start()); // already started
    EXPECT_NO_THROW(m_server->stop());
    EXPECT_NO_THROW(m_server->stop());
    EXPECT_NO_THROW(m_server->start());
  }

  void checkSession()
  {
    connect();
    const auto session = m_reader->getSessionInfo();
    EXPECT_FALSE(session.hash().empty());
    EXPECT_EQ(session.fast_lane_interval(), 1000000);
    EXPECT_EQ(session.pace_lane_interval(), 2000000);
    EXPECT_EQ(session.slow_lane_interval(), 3000000);
    EXPECT_EQ(session.keep_alive_interval(), 10000000);
    EXPECT_EQ(session.core_count(), sysconf(_SC_NPROCESSORS_ONLN));
    EXPECT_EQ(session.fast_lane_sources_size(), 1);

    // A new session on same connection
    EXPECT_TRUE(m_reader->requestData(tkm::msg::collector::Request_Type_CreateSession));
    EXPECT_TRUE(waitFor([&]() { return m_reader->getSessionInfo().hash() != session.hash(); }));
    EXPECT_EQ(m_reader->getSessionInfo().fast_lane_sources_size(), 1);

    // Collector disconnected
    ::shutdown(m_reader->getFD(), SHUT_RDWR);
    EXPECT_TRUE(waitDisconnected());
  }

  void checkRequests()
  {
    namespace collector = tkm::msg::collector;
    const auto &loop = m_app->getEventLoop();

    addSource(std::make_shared<ProcRegistry>(m_app->getOptions(), loop));
    addSource(std::make_shared<SysProcMemInfo>(loop));
    addSource(std::make_shared<SysProcDiskStats>(loop));
    addSource(std::make_shared<SysProcPressure>(loop));
    addSource(std::make_shared<SysProcBuddyInfo>(loop));
    addModule(m_source);
    m_source->update();
    connect();

    EXPECT_TRUE(isProvided(collector::Request_Type_GetProcInfo, &Reader::getProcInfoCount));
    EXPECT_GT(m_reader->getLastProcInfo().entry_size(), 0);
    EXPECT_TRUE(isProvided(collector::Request_Type_GetContextInfo, &Reader::getCtxInfoCount));
    EXPECT_TRUE(isProvided(collector::Request_Type_GetSysProcStat, &Reader::getSysProcStatCount));
    EXPECT_TRUE(
        isProvided(collector::Request_Type_GetSysProcMemInfo, &Reader::getSysProcMemInfoCount));
    EXPECT_TRUE(
        isProvided(collector::Request_Type_GetSysProcDiskStats, &Reader::getSysProcDiskStatsCount));
    EXPECT_TRUE(
        isProvided(collector::Request_Type_GetSysProcPressure, &Reader::getSysProcPressureCount));
    EXPECT_TRUE(
        isProvided(collector::Request_Type_GetSysProcBuddyInfo, &Reader::getSysProcBuddyInfoCount));

    // Modules not available, the request is ignored
    EXPECT_FALSE(isProvided(collector::Request_Type_GetProcAcct, &Reader::getProcAcctCount));
    EXPECT_FALSE(isProvided(collector::Request_Type_GetProcEventStats, &Reader::getProcEventCount));
    EXPECT_FALSE(
        isProvided(collector::Request_Type_GetSysProcWireless, &Reader::getSysProcWirelessCount));
    EXPECT_EQ(m_source->getCollectorCount(), 1);
  }

  // The collector is removed if it sends invalid data
  void checkInvalidData()
  {
    // Incomplete message and closed connection
    connect();
    const unsigned char incomplete[] = {100, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3};
    EXPECT_EQ(::write(m_reader->getFD(), incomplete, sizeof(incomplete)), sizeof(incomplete));
    wait(100);
    EXPECT_EQ(m_source->getCollectorCount(), 1);
    ::shutdown(m_reader->getFD(), SHUT_WR);
    EXPECT_TRUE(waitDisconnected());
    m_server->stop();

    // Message larger than the maximum size
    connect();
    std::string large(2 * tkm::GAsyncBufferSize, '\xFF');
    large.replace(0, 5, "\xFF\xFF\xFF\xFF\x07");
    size_t sent = 0;
    EXPECT_TRUE(waitFor([&]() {
      const auto count =
          ::send(m_reader->getFD(), large.data() + sent, large.size() - sent, MSG_NOSIGNAL);
      sent += (count > 0) ? static_cast<size_t>(count) : 0;
      return m_source->getCollectorCount() == 0;
    }));
  }

protected:
  std::shared_ptr<StateManager> m_stateManager = nullptr;
  std::shared_ptr<DataSourceRegistry> m_registry = nullptr;
  std::shared_ptr<SysProcStat> m_source = nullptr;
  std::shared_ptr<Server> m_server = nullptr;
  std::shared_ptr<Reader> m_reader = nullptr;
};

} // namespace tkm::monitor
