/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcStat Class Unit Tets
 * @details   GTests for SysProcStat class
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "SysProcStat.h"

using namespace tkm::monitor;

class GTestSysProcStat : public ModuleTest
{
};

TEST_F(GTestSysProcStat, RequestData)
{
  auto module = createModule<SysProcStat>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcStat>(
      *module, tkm::msg::monitor::Data_What_SysProcStat);
  EXPECT_EQ(payload.cpu().name(), "cpu");
  ASSERT_EQ(payload.core_size(), sysconf(_SC_NPROCESSORS_ONLN));
  EXPECT_EQ(payload.core(0).name(), "cpu0");
}

TEST(GTestCPUStat, ComputeLoad)
{
  CPUStat stat;
  CPUTimes times;

  // First update is the reference
  times.ticks = {100, 0, 100, 800, 0, 0, 0, 0};
  stat.updateStats(times);
  EXPECT_EQ(stat.getData().all(), 0);

  times.ticks = {120, 0, 130, 840, 10, 0, 0, 0};
  stat.updateStats(times);
  EXPECT_EQ(stat.getData().usr(), 20);
  EXPECT_EQ(stat.getData().sys(), 30);
  EXPECT_EQ(stat.getData().iow(), 10);
  EXPECT_EQ(stat.getData().all(), 60);

  // No time passed, keep the previous values
  stat.updateStats(times);
  EXPECT_EQ(stat.getData().all(), 60);

  // The iowait counter can decrease
  times.ticks = {130, 0, 130, 930, 0, 0, 0, 0};
  stat.updateStats(times);
  EXPECT_EQ(stat.getData().usr(), 10);
  EXPECT_EQ(stat.getData().iow(), 0);
  EXPECT_EQ(stat.getData().all(), 10);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
