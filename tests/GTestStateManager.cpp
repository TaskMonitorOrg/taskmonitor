/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     StateManager tests
 * @details   StateManager tests
 *-
 */

#include <fstream>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "StateManager.h"
#ifdef WITH_POWER_MANAGER
#include "PowerManager.h"
#endif

using namespace tkm::monitor;

class GTestStateManager : public ModuleTest
{
protected:
  static auto createConfig() -> std::string
  {
    const std::string path = "assets/test_state_manager.conf";
    std::ofstream(path) << "[monitor]\nCollectorInactiveTimeout=3000000\n"
                        << "[powermanager]\nTCPActiveWakeLock=true\nWakeLockType=cmdhook\n"
                        << "WakeLockEnableCommand=echo enable >> assets/test_wakelock\n"
                        << "WakeLockDisableCommand=echo disable >> assets/test_wakelock\n";
    return path;
  }
  GTestStateManager()
  : ModuleTest(createConfig())
  {
  }
  ~GTestStateManager() override
  {
    ::unlink("assets/test_state_manager.conf");
    ::unlink("assets/test_wakelock");
  }
  static auto readWakeLock() -> std::string
  {
    std::ifstream file("assets/test_wakelock");
    return {std::istreambuf_iterator<char>(file), {}};
  }
};

TEST_F(GTestStateManager, SuspendLanes)
{
  auto manager = createModule<StateManager>(m_app->getOptions(), m_app->getEventLoop());

  EXPECT_FALSE(manager->getLaneUpdateSuspended());
  manager->pushRequest({.action = StateManager::Action::SuspendLaneUpdate, .collector = nullptr});
  wait();
  EXPECT_TRUE(manager->getLaneUpdateSuspended());
  manager->pushRequest({.action = StateManager::Action::ResumeLaneUpdate, .collector = nullptr});
  wait();
  EXPECT_FALSE(manager->getLaneUpdateSuspended());
}

TEST_F(GTestStateManager, RemoveInactiveCollector)
{
  std::shared_ptr<PowerManager> powerManager = nullptr;
#ifdef WITH_POWER_MANAGER
  powerManager = std::make_shared<PowerManager>(m_app->getOptions());
#endif
  auto manager =
      createModule<StateManager>(m_app->getOptions(), m_app->getEventLoop(), powerManager);
  wait();

  manager->pushRequest(
      {.action = StateManager::Action::MonitorCollector, .collector = m_collector});
  EXPECT_TRUE(m_collector->isConnected());
  wait();
#ifdef WITH_POWER_MANAGER
  EXPECT_EQ(readWakeLock(), "disable\nenable\n");
#endif

  // Not removed while is active
  wait(2000);
  m_collector->setLastUpdateTime(std::chrono::steady_clock::now());
  wait(2500);
  EXPECT_TRUE(m_collector->isConnected());

  wait(2000);
  EXPECT_FALSE(m_collector->isConnected());
#ifdef WITH_POWER_MANAGER
  EXPECT_EQ(readWakeLock(), "disable\nenable\ndisable\n");
#endif
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
