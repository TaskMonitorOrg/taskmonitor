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
protected:
  // Not connected, used only with the test sources
  static auto createCollector() -> std::shared_ptr<Collector>
  {
    return std::make_shared<Collector>(-1);
  }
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
      std::vector<IDataSource::Export>{{action,
                                        Lane::Fast,
                                        tkm::msg::types::SysProcStatSource}});
  auto slow = createModule<TestSource>(
      m_app->getEventLoop(),
      Lane::Slow,
      std::vector<IDataSource::Export>{
          {action,
           Lane::Slow,
           tkm::msg::types::SysProcBuddyInfoSource},
          {action, Lane::Slow, std::nullopt}});

  const auto other = createCollector();
  const DataSourceRegistry::SourceTypes all = {tkm::msg::types::SysProcStatSource,
                                               tkm::msg::types::SysProcBuddyInfoSource};

  registry.startCollecting(m_collector, all);
  registry.add(fast);
  registry.add(slow);
  EXPECT_EQ(slow->getCollectorCount(), 1);
  registry.startCollecting(other, all);
  registry.startCollecting(other, all); // already started
  EXPECT_EQ(fast->getCollectorCount(), 2);
  EXPECT_EQ(registry.getAvailableSources(), all);

  // The sources are not duplicated if we set the session twice
  SessionInfo info;
  for (int i = 0; i < 2; i++) {
    registry.setSessionSources(info);
    EXPECT_EQ(info.fast_lane_interval(), 1);
    EXPECT_EQ(info.pace_lane_interval(), 2);
    EXPECT_EQ(info.slow_lane_interval(), 3);
    ASSERT_EQ(info.fast_lane_sources_size(), 1);
    EXPECT_EQ(info.fast_lane_sources(0), tkm::msg::types::SysProcStatSource);
    EXPECT_EQ(info.pace_lane_sources_size(), 0);
    ASSERT_EQ(info.slow_lane_sources_size(), 1);
    EXPECT_EQ(info.slow_lane_sources(0),
              tkm::msg::types::SysProcBuddyInfoSource);
  }

  // The data is sent to all started collectors after the lane update
  registry.update(Lane::Fast);
  EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == 2; }));
  EXPECT_EQ(fast->m_updateCount, 1);
  EXPECT_EQ(slow->m_updateCount, 0);
  EXPECT_EQ(slow->m_collectCount, 0);

  registry.stopCollecting(other);
  registry.stopCollecting(other); // already stopped
  EXPECT_EQ(fast->getCollectorCount(), 1);
  registry.update(Lane::Fast);
  EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == 3; }));

  // The startup data is sent only on request
  registry.update(Lane::Slow);
  EXPECT_TRUE(waitFor([&]() { return slow->m_collectCount == 1; }));
  EXPECT_TRUE(registry.requestStartupData(other));
  EXPECT_TRUE(waitFor([&]() { return slow->m_collectCount == 2; }));
  wait();
  EXPECT_EQ(fast->m_collectCount, 3);
  EXPECT_EQ(slow->m_collectCount, 2);

  // Ignored if not available
  DataSourceRegistry empty(1, 2, 3);
  EXPECT_TRUE(empty.requestStartupData(m_collector));
}

TEST_F(GTestDataSource, RequestedSources)
{
  using Lane = IDataSource::UpdateLane;
  using tkm::msg::types::ContextInfoSource;
  using tkm::msg::types::ProcInfoSource;
  using tkm::msg::types::SysProcMemInfoSource;
  using tkm::msg::types::SysProcStatSource;
  DataSourceRegistry registry(1, 2, 3);
  const auto action = tkm::strings::CollectAndSend;

  // One source with two exports on the same lane
  auto multi = createModule<TestSource>(
      m_app->getEventLoop(),
      Lane::Pace,
      std::vector<IDataSource::Export>{{action, Lane::Pace, ProcInfoSource},
                                       {action, Lane::Pace, ContextInfoSource}});
  auto fast = createModule<TestSource>(
      m_app->getEventLoop(),
      Lane::Fast,
      std::vector<IDataSource::Export>{{action, Lane::Fast, SysProcStatSource}});
  registry.add(multi);
  registry.add(fast);

  const auto other = createCollector();
  registry.startCollecting(m_collector, {ProcInfoSource, ContextInfoSource});
  registry.startCollecting(other, {ContextInfoSource, SysProcMemInfoSource}); // one not available

  EXPECT_EQ(multi->getCollectorCount(), 2);
  EXPECT_EQ(multi->getCollectorCount(ProcInfoSource), 1);
  EXPECT_EQ(multi->getCollectorCount(ContextInfoSource), 2);
  EXPECT_EQ(multi->getCollectorCount(SysProcStatSource), 0); // not exported
  EXPECT_EQ(fast->getCollectorCount(), 0);
  EXPECT_EQ(fast->getCollectorCount(SysProcStatSource), 0);

  // Each collector receives only the requested exports
  registry.update(Lane::Pace);
  EXPECT_TRUE(waitFor([&]() { return multi->m_collectCount == 3; }));
  registry.update(Lane::Fast);
  wait();
  EXPECT_EQ(multi->m_collectCount, 3);
  EXPECT_EQ(fast->m_updateCount, 1); // updated also if no collector requested its data
  EXPECT_EQ(fast->m_collectCount, 0);

  // A new start request replaces the requested sources
  registry.startCollecting(other, {SysProcStatSource});
  EXPECT_EQ(multi->getCollectorCount(), 1);
  EXPECT_EQ(multi->getCollectorCount(ContextInfoSource), 1);
  EXPECT_EQ(fast->getCollectorCount(), 1);
  EXPECT_EQ(fast->getCollectorCount(SysProcStatSource), 1);
  registry.update(Lane::Fast);
  EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == 1; }));
  registry.update(Lane::Pace);
  EXPECT_TRUE(waitFor([&]() { return multi->m_collectCount == 5; }));

  // The counts are reset when the sessions are stopped
  registry.stopCollecting(m_collector);
  registry.stopCollecting(other);
  EXPECT_EQ(multi->getCollectorCount(), 0);
  EXPECT_EQ(multi->getCollectorCount(ContextInfoSource), 0);
  EXPECT_EQ(fast->getCollectorCount(SysProcStatSource), 0);
}

TEST_F(GTestDataSource, SuspendIfIdle)
{
  using Lane = IDataSource::UpdateLane;
  const std::vector<IDataSource::Export> exports = {{tkm::strings::CollectAndSend,
                                                     Lane::Fast,
                                                     tkm::msg::types::SysProcStatSource}};
  auto fast = createModule<TestSource>(m_app->getEventLoop(), Lane::Fast, exports);
  auto slow = createModule<TestSource>(
      m_app->getEventLoop(), Lane::Slow, std::vector<IDataSource::Export>{});
  // Check the number of updates after all requests are handled
  const auto checkUpdates = [&](int fastCount, int slowCount) {
    const auto collectCount = fast->m_collectCount.load();
    EXPECT_TRUE(
        fast->pushRequest({.action = tkm::strings::CollectAndSend, .collector = m_collector}));
    EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount > collectCount; }));
    wait(10); // the lane update can also send the data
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

  // All lanes are updated when the first session is started and the data is sent
  const auto other = createCollector();
  const auto collectCount = fast->m_collectCount.load();
  registry.startCollecting(m_collector, {tkm::msg::types::SysProcStatSource});
  EXPECT_TRUE(waitFor([&]() { return fast->m_collectCount == collectCount + 1; }));
  checkUpdates(1, 1);
  registry.startCollecting(other, {tkm::msg::types::SysProcStatSource});
  checkUpdates(1, 1);

  // Too early for the next update
  registry.update(Lane::Slow);
  checkUpdates(1, 1);
  wait(60);
  registry.update(Lane::Fast);
  checkUpdates(2, 1);

  // Suspended after the last session is stopped
  wait(60);
  registry.stopCollecting(other);
  registry.update(Lane::Fast);
  checkUpdates(3, 1);
  wait(60);
  registry.stopCollecting(m_collector);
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
