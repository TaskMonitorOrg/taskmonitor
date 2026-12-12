/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcBuddyInfo Class Unit Tets
 * @details   GTests for SysProcBuddyInfo class
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "SysProcBuddyInfo.h"

using namespace tkm::monitor;

class GTestSysProcBuddyInfo : public ModuleTest
{
};

TEST_F(GTestSysProcBuddyInfo, RequestData)
{
  auto module = createModule<SysProcBuddyInfo>(m_app->getEventLoop());

  module->update();

  const auto payload = requestData<tkm::msg::monitor::SysProcBuddyInfo>(
      *module, tkm::msg::monitor::Data_What_SysProcBuddyInfo);
  ASSERT_FALSE(payload.node().empty());
  EXPECT_EQ(payload.node(0).name(), "Node0");
  EXPECT_FALSE(payload.node(0).zone().empty());
  EXPECT_EQ(payload.node(0).data().back(), ' ');
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
