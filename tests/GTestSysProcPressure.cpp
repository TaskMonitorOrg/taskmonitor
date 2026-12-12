/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcPressure Class Unit Tets
 * @details   GTests for SysProcPressure class
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "SysProcPressure.h"

using namespace tkm::monitor;

class GTestSysProcPressure : public ModuleTest
{
};

TEST_F(GTestSysProcPressure, RequestData)
{
  auto module = createModule<SysProcPressure>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcPressure>(
      *module, tkm::msg::monitor::Data_What_SysProcPressure);
  // All entries are set even if not provided by kernel
  EXPECT_TRUE(payload.has_cpu_some());
  EXPECT_TRUE(payload.has_cpu_full());
  EXPECT_TRUE(payload.has_mem_some());
  EXPECT_TRUE(payload.has_mem_full());
  EXPECT_TRUE(payload.has_io_some());
  EXPECT_TRUE(payload.has_io_full());
  EXPECT_GT(payload.cpu_some().total(), 0);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  if (::access("/proc/pressure/cpu", R_OK) != 0) {
    printf("Skipping tests, /proc/pressure/cpu not found.\n");
    return 0;
  }
  return RUN_ALL_TESTS();
}
