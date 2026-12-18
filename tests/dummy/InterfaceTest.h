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
    m_source = std::make_shared<SysProcStat>(loop); // used to check the number of started sessions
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

  // Connect, create and optionally start the session
  void connect(bool startSession = true)
  {
    EXPECT_NO_THROW(m_server->start());
    m_reader = std::make_shared<Reader>(m_app->getOptions(), ReaderType);
    EXPECT_EQ(m_reader->connect(), 0);
    addModule(m_reader);
    EXPECT_TRUE(waitFor([this]() { return !m_reader->getSessionInfo().hash().empty(); }));
    EXPECT_EQ(m_source->getCollectorCount(), 0);
    if (startSession) {
      start();
    }
  }

  // Start the session with all available sources
  void start()
  {
    EXPECT_TRUE(m_reader->startCollecting());
    EXPECT_TRUE(waitFor([this]() { return m_source->getCollectorCount() == 1; }));
  }

  auto waitConnectionClosed() -> bool
  {
    char byte;
    return waitFor([&]() { return ::recv(m_reader->getFD(), &byte, 1, MSG_DONTWAIT) == 0; });
  }

  auto waitDisconnected() -> bool
  {
    return waitFor([this]() { return m_source->getCollectorCount() == 0; });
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

    // The new session has to be started
    EXPECT_EQ(m_source->getCollectorCount(), 0);
    start();

    // Collector disconnected
    ::shutdown(m_reader->getFD(), SHUT_RDWR);
    EXPECT_TRUE(waitDisconnected());
  }

  // Update the lanes and check the number of received messages
  void updateLanes(size_t fastCount, size_t paceCount, size_t slowCount)
  {
    const auto update = [this](IDataSource::UpdateLane lane, size_t expected) {
      const auto count = m_reader->getDataCount();
      m_registry->update(lane);
      EXPECT_TRUE(waitFor([&]() { return m_reader->getDataCount() >= count + expected; }));
      wait();
      EXPECT_EQ(m_reader->getDataCount(), count + expected);
    };
    update(IDataSource::UpdateLane::Fast, fastCount);
    update(IDataSource::UpdateLane::Pace, paceCount);
    update(IDataSource::UpdateLane::Slow, slowCount);
  }

  void checkCollecting()
  {
    const auto &loop = m_app->getEventLoop();

    addSource(std::make_shared<ProcRegistry>(m_app->getOptions(), loop));
    addSource(std::make_shared<SysProcMemInfo>(loop));
    addSource(std::make_shared<SysProcDiskStats>(loop));
    addSource(std::make_shared<SysProcPressure>(loop));
    addSource(std::make_shared<SysProcBuddyInfo>(loop));
    addModule(m_source);

    // SysProcStat and SysProcMemInfo, ProcInfo, ContextInfo, SysProcDiskStats and SysProcPressure,
    // SysProcBuddyInfo
    connect();
    updateLanes(2, 4, 1);
    EXPECT_EQ(m_reader->getSysProcStatCount(), 1);
    EXPECT_EQ(m_reader->getSysProcMemInfoCount(), 1);
    EXPECT_EQ(m_reader->getProcInfoCount(), 1);
    EXPECT_GT(m_reader->getLastProcInfo().entry_size(), 0);
    EXPECT_EQ(m_reader->getCtxInfoCount(), 1);
    EXPECT_EQ(m_reader->getSysProcDiskStatsCount(), 1);
    EXPECT_EQ(m_reader->getSysProcPressureCount(), 1);
    EXPECT_EQ(m_reader->getSysProcBuddyInfoCount(), 1);

    // The data is not duplicated if started twice
    start();
    updateLanes(2, 4, 1);

    // No data while stopped
    EXPECT_TRUE(m_reader->requestData(tkm::msg::collector::Request_Type_StopCollecting));
    EXPECT_TRUE(waitFor([this]() { return m_source->getCollectorCount() == 0; }));
    updateLanes(0, 0, 0);
    start();
    updateLanes(2, 4, 1);
  }

  void checkStartWithoutSession()
  {
    EXPECT_NO_THROW(m_server->start());
    m_reader = std::make_shared<Reader>(m_app->getOptions(), ReaderType);
    EXPECT_EQ(m_reader->connect(false), 0);
    EXPECT_TRUE(m_reader->startCollecting({tkm::msg::types::SysProcStatSource}));

    // Connection closed by the server
    EXPECT_TRUE(waitConnectionClosed());
    EXPECT_EQ(m_source->getCollectorCount(), 0);
  }

  // The collector has to request at least one data source
  void checkStartWithoutDataSources()
  {
    // No DataSources message in the request
    connect(false);
    EXPECT_TRUE(m_reader->requestData(tkm::msg::collector::Request_Type_StartCollecting));
    EXPECT_TRUE(waitConnectionClosed());
    EXPECT_EQ(m_source->getCollectorCount(), 0);
    m_server->stop();

    // Empty or unknown data sources
    connect(false);
    EXPECT_TRUE(m_reader->startCollecting({static_cast<tkm::msg::types::DataSourceType>(1000)}));
    EXPECT_TRUE(waitConnectionClosed());
    EXPECT_EQ(m_source->getCollectorCount(), 0);
  }

  // Only the requested data sources are sent
  void checkSelectedSources()
  {
    const auto &loop = m_app->getEventLoop();
    const auto procRegistry = std::make_shared<ProcRegistry>(m_app->getOptions(), loop);
    const auto memInfo = std::make_shared<SysProcMemInfo>(loop);

    addSource(procRegistry);
    addSource(memInfo);
    addSource(std::make_shared<SysProcBuddyInfo>(loop));
    addModule(m_source);

    // SysProcMemInfo, ContextInfo, SysProcBuddyInfo. The source not available and the unknown
    // source are ignored.
    connect(false);
    EXPECT_TRUE(m_reader->startCollecting({tkm::msg::types::SysProcMemInfoSource,
                                           tkm::msg::types::ContextInfoSource,
                                           tkm::msg::types::SysProcBuddyInfoSource,
                                           tkm::msg::types::SysProcBuddyInfoSource,
                                           tkm::msg::types::SysProcWirelessSource,
                                           static_cast<tkm::msg::types::DataSourceType>(1000)}));
    EXPECT_TRUE(waitFor([&]() { return memInfo->getCollectorCount() == 1; }));
    EXPECT_EQ(m_source->getCollectorCount(), 0);
    EXPECT_EQ(procRegistry->getCollectorCount(), 1);
    EXPECT_EQ(procRegistry->getCollectorCount(tkm::msg::types::ContextInfoSource), 1);
    EXPECT_EQ(procRegistry->getCollectorCount(tkm::msg::types::ProcInfoSource), 0);
    updateLanes(1, 1, 1);
    EXPECT_EQ(m_reader->getSysProcStatCount(), 0);
    EXPECT_EQ(m_reader->getSysProcMemInfoCount(), 1);
    EXPECT_EQ(m_reader->getProcInfoCount(), 0);
    EXPECT_EQ(m_reader->getCtxInfoCount(), 1);
    EXPECT_EQ(m_reader->getSysProcBuddyInfoCount(), 1);

    // A new request replaces the selected sources
    EXPECT_TRUE(m_reader->startCollecting({tkm::msg::types::SysProcStatSource}));
    EXPECT_TRUE(waitFor([&]() { return m_source->getCollectorCount() == 1; }));
    EXPECT_EQ(memInfo->getCollectorCount(), 0);
    EXPECT_EQ(procRegistry->getCollectorCount(), 0);
    updateLanes(1, 0, 0);
    EXPECT_EQ(m_reader->getSysProcStatCount(), 1);
    EXPECT_EQ(m_reader->getSysProcMemInfoCount(), 1);
    EXPECT_EQ(m_reader->getCtxInfoCount(), 1);
    EXPECT_EQ(m_reader->getSysProcBuddyInfoCount(), 1);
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
