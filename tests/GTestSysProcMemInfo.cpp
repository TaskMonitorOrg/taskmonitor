/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcMemInfo Class Unit Tets
 * @details   GTests for SysProcMemInfo class
 *-
 */

#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "SysProcMemInfo.h"

using namespace tkm::monitor;

class GTestSysProcMemInfo : public ModuleTest
{
};

TEST_F(GTestSysProcMemInfo, RequestData)
{
  auto module = createModule<SysProcMemInfo>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcMemInfo>(
      *module, tkm::msg::monitor::Data_What_SysProcMemInfo);
  EXPECT_EQ(payload.mem_total(),
            static_cast<uint64_t>(sysconf(_SC_PHYS_PAGES)) *
                static_cast<uint64_t>(getpagesize()) / 1024);
  EXPECT_GT(payload.mem_available(), 0);
  EXPECT_GT(payload.mem_cached(), 0);
  EXPECT_LE(payload.mem_percent(), 100);
  EXPECT_LE(payload.swap_percent(), 100);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
