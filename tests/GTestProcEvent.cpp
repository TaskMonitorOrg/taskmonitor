/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEvent Class Unit Tets
 * @details   GTests for ProcEvent class
 *-
 */

#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "ProcEvent.h"

using namespace tkm::monitor;

class GTestProcEvent : public ModuleTest
{
protected:
  void SetUp() override
  {
    ModuleTest::SetUp();
    m_registry = createModule<ProcRegistry>(m_app->getOptions(), m_app->getEventLoop());
    try {
      m_procEvent =
          createModule<ProcEvent>(m_app->getOptions(), m_app->getEventLoop(), m_registry);
    } catch (const std::exception &e) {
      GTEST_SKIP() << "Process events not available: " << e.what();
    }

    // The request is accepted without permissions but we don't receive events
    static_cast<void>(!system("true"));
    if (!waitFor([this]() { return m_procEvent->getData().exit_count() > 0; }, 1000)) {
      GTEST_SKIP() << "Process events not received";
    }
  }

protected:
  std::shared_ptr<ProcRegistry> m_registry = nullptr;
  std::shared_ptr<ProcEvent> m_procEvent = nullptr;
};

TEST_F(GTestProcEvent, Counters)
{
  const auto before = requestData<tkm::msg::monitor::ProcEvent>(
      *m_procEvent, tkm::msg::monitor::Data_What_ProcEvent);

  EXPECT_EQ(system("uname -a"), 0);
  wait(); // for the exit event

  const auto after = requestData<tkm::msg::monitor::ProcEvent>(
      *m_procEvent, tkm::msg::monitor::Data_What_ProcEvent);
  EXPECT_GT(after.fork_count(), before.fork_count());
  EXPECT_GT(after.exec_count(), before.exec_count());
  EXPECT_GT(after.exit_count(), before.exit_count());
}

TEST_F(GTestProcEvent, UpdateRegistry)
{
  if (m_app->getOptions()->getFor(Options::Key::UpdateOnProcEvent) != "true") {
    GTEST_SKIP() << "UpdateOnProcEvent not enabled";
  }

  const auto pid = fork();
  if (pid == 0) {
    execlp("sleep", "sleep", "100", nullptr);
    _exit(1);
  }
  wait(200);

  const auto entry = m_registry->getProcEntry(pid);
  ASSERT_NE(entry, nullptr);
  EXPECT_EQ(entry->getName(), "sleep");

  kill(pid, SIGKILL);
  waitpid(pid, nullptr, 0);
  EXPECT_TRUE(waitFor([&]() { return m_registry->getProcEntry(pid) == nullptr; }));
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
