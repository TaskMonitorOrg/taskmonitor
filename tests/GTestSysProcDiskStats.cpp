/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcDiskStats Class Unit Tets
 * @details   GTests for SysProcDiskStats class
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "SysProcDiskStats.h"

using namespace tkm::monitor;

class GTestSysProcDiskStats : public ModuleTest
{
};

TEST_F(GTestSysProcDiskStats, RequestData)
{
  auto module = createModule<SysProcDiskStats>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcDiskStats>(
      *module, tkm::msg::monitor::Data_What_SysProcDiskStats);
  EXPECT_FALSE(payload.disk().empty());
  for (const auto &disk : payload.disk()) {
    EXPECT_FALSE(disk.name().empty());
  }

  // The second update doesn't duplicate the entries
  module->update();
  EXPECT_EQ(requestData<tkm::msg::monitor::SysProcDiskStats>(
                *module, tkm::msg::monitor::Data_What_SysProcDiskStats)
                .disk_size(),
            payload.disk_size());
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
