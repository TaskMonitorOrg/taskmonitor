/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     DataSource and DataSourceRegistry tests
 * @details   DataSource and DataSourceRegistry tests
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "DataSourceRegistry.h"

using namespace tkm::monitor;
using tkm::msg::collector::Request_Type;
using tkm::msg::monitor::SessionInfo;

class TestSource final : public DataSource
{
public:
  TestSource(const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
             UpdateLane lane,
             std::vector<Export> exports)
  : DataSource("TestSource", eventLoop, lane, std::move(exports))
  {
  }

  auto isUpdateRequired() -> bool final { return m_updateRequired; }

  std::atomic<bool> m_updateRequired = false;
  std::atomic<int> m_updateCount = 0;
  std::atomic<int> m_collectCount = 0;

private:
  auto updateStats() -> bool final
  {
    switch (++m_updateCount) {
    case 1:
      return false;
    case 2:
      throw std::runtime_error("Test error");
    default:
      return true;
    }
  }
  auto collectAndSend(const std::shared_ptr<ICollector> & /*unused*/) -> bool final
  {
    m_collectCount++;
    return true;
  }
};

class GTestDataSource : public ModuleTest
{
};

TEST_F(GTestDataSource, FailedRequests)
{
  auto source = createModule<TestSource>(
      m_app->getEventLoop(), IDataSource::UpdateLane::Fast, std::vector<IDataSource::Export>{});

  // The source is available after a failed request
  for (int i = 0; i < 3; i++) {
    EXPECT_TRUE(source->update());
    EXPECT_TRUE(waitFor([&]() { return source->m_updateCount == i + 1; }));
  }
  EXPECT_TRUE(source->pushRequest({.action = "Unknown", .collector = nullptr}));
  EXPECT_TRUE(source->update());
  EXPECT_TRUE(waitFor([&]() { return source->m_updateCount == 4; }));
}

TEST_F(GTestDataSource, Registry)
{
  using Lane = IDataSource::UpdateLane;
  DataSourceRegistry registry(1, 2, 3);
  const auto action = tkm::strings::CollectAndSend;

  auto fast = createModule<TestSource>(
      m_app->getEventLoop(),
      Lane::Fast,
      std::vector<IDataSource::Export>{{Request_Type::Request_Type_GetSysProcStat,
                                        action,
                                        Lane::Fast,
                                        tkm::msg::monitor::SessionInfo_DataSource_SysProcStat}});
  auto slow = createModule<TestSource>(
      m_app->getEventLoop(),
      Lane::Slow,
      std::vector<IDataSource::Export>{
          {Request_Type::Request_Type_GetSysProcBuddyInfo,
           action,
           Lane::Slow,
           tkm::msg::monitor::SessionInfo_DataSource_SysProcBuddyInfo},
          {Request_Type::Request_Type_GetStartupData, action, Lane::Slow, std::nullopt}});

  registry.collectorConnected();
  registry.add(fast);
  registry.add(slow);
  EXPECT_EQ(slow->getCollectorCount(), 1);
  registry.collectorConnected();
  EXPECT_EQ(fast->getCollectorCount(), 2);
  registry.collectorDisconnected();
  EXPECT_EQ(fast->getCollectorCount(), 1);

  // The sources are not duplicated if we set the session twice
  SessionInfo info;
  for (int i = 0; i < 2; i++) {
    registry.setSessionSources(info);
    EXPECT_EQ(info.fast_lane_interval(), 1);
    EXPECT_EQ(info.pace_lane_interval(), 2);
    EXPECT_EQ(info.slow_lane_interval(), 3);
    ASSERT_EQ(info.fast_lane_sources_size(), 1);
    EXPECT_EQ(info.fast_lane_sources(0), tkm::msg::monitor::SessionInfo_DataSource_SysProcStat);
    EXPECT_EQ(info.pace_lane_sources_size(), 0);
    ASSERT_EQ(info.slow_lane_sources_size(), 1);
    EXPECT_EQ(info.slow_lane_sources(0),
              tkm::msg::monitor::SessionInfo_DataSource_SysProcBuddyInfo);
  }

  registry.update(Lane::Fast);
  EXPECT_TRUE(waitFor([&]() { return fast->m_updateCount == 1; }));
  EXPECT_EQ(slow->m_updateCount, 0);

  EXPECT_TRUE(registry.request(Request_Type::Request_Type_GetStartupData, m_collector));
  EXPECT_TRUE(registry.request(Request_Type::Request_Type_GetSysProcBuddyInfo, m_collector));
  EXPECT_TRUE(registry.request(Request_Type::Request_Type_GetProcAcct, m_collector)); // ignored
  EXPECT_FALSE(registry.request(Request_Type::Request_Type_KeepAlive, m_collector));
  EXPECT_FALSE(registry.request(static_cast<Request_Type>(1000), m_collector));
  EXPECT_TRUE(waitFor([&]() { return slow->m_collectCount == 2; }));
  EXPECT_EQ(fast->m_collectCount, 0);
}

TEST_F(GTestDataSource, SuspendIfIdle)
{
  using Lane = IDataSource::UpdateLane;
  const std::vector<IDataSource::Export> exports = {{Request_Type::Request_Type_GetSysProcStat,
                                                     tkm::strings::CollectAndSend,
                                                     Lane::Fast,
                                                     std::nullopt}};
  auto fast = createModule<TestSource>(m_app->getEventLoop(), Lane::Fast, exports);
  auto slow = createModule<TestSource>(
      m_app->getEventLoop(), Lane::Slow, std::vector<IDataSource::Export>{});
  // Check the number of updates after all requests are handled
  const auto checkUpdates = [&](int fastCount, int slowCount) {
    const auto collectCount = fast->m_collectCount.load();
    EXPECT_TRUE(
        fast->pushRequest({.action = tkm::strings::CollectAndSend, .collector = m_collector}));
    EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == collectCount + 1; }));
    EXPECT_TRUE(waitFor([&]() { return slow->m_updateCount == slowCount; }));
    EXPECT_EQ(fast->m_updateCount, fastCount);
  };

  // 100 ms fast lane, the other lanes are not updated again during test
  DataSourceRegistry registry(100000, 600000000, 600000000, true);
  registry.add(fast);
  registry.add(slow);

  // No collector
  registry.update(Lane::Fast);
  registry.update(Lane::Slow);
  checkUpdates(0, 0);

  // All lanes are updated when the first collector is connected, before its requests
  registry.collectorConnected();
  EXPECT_TRUE(registry.request(Request_Type::Request_Type_GetSysProcStat, m_collector));
  EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == 2; }));
  checkUpdates(1, 1);
  registry.collectorConnected();
  checkUpdates(1, 1);

  // Too early for the next update
  registry.update(Lane::Slow);
  checkUpdates(1, 1);
  wait(60);
  registry.update(Lane::Fast);
  checkUpdates(2, 1);

  // Suspended after the last collector is disconnected
  wait(60);
  registry.collectorDisconnected();
  registry.update(Lane::Fast);
  checkUpdates(3, 1);
  wait(60);
  registry.collectorDisconnected();
  registry.update(Lane::Fast);
  checkUpdates(3, 1);

  // A source needs the updates
  slow->m_updateRequired = true;
  registry.update(Lane::Fast);
  checkUpdates(4, 1);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
