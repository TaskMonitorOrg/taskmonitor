/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcWireless Class Unit Tets
 * @details   GTests for SysProcWireless class
 *-
 */

#include <cstdio>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "SysProcWireless.h"

using namespace tkm::monitor;

class GTestSysProcWireless : public ModuleTest
{
};

TEST_F(GTestSysProcWireless, RequestData)
{
  auto module = createModule<SysProcWireless>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcWireless>(
      *module, tkm::msg::monitor::Data_What_SysProcWireless);
  for (const auto &interface : payload.ifw()) {
    EXPECT_FALSE(interface.name().empty());
  }
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  if (::access("/proc/net/wireless", R_OK) != 0) {
    printf("Skipping tests, /proc/net/wireless not found.\n");
    return 0;
  }
  return RUN_ALL_TESTS();
}
