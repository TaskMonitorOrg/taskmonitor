/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcRegistry Class Unit Tets
 * @details   GTests for ProcRegistry class
 *-
 */

#include <gtest/gtest.h>
#include <taskmonitor/taskmonitor.h>
#include <thread>

#include "../tests/dummy/Application.h"

using namespace tkm::monitor;

static std::unique_ptr<Application> app = nullptr;

static void appRun()
{
  App()->run();
}

class GTestProcRegistry : public ::testing::Test
{
protected:
  GTestProcRegistry();
  ~GTestProcRegistry() override;

  void SetUp() override;
  void TearDown() override;

protected:
  std::unique_ptr<std::thread> m_ownThread = nullptr;

public:
  GTestProcRegistry(const GTestProcRegistry &) = delete;
  GTestProcRegistry(GTestProcRegistry &&) = delete;
  auto operator=(const GTestProcRegistry &) -> GTestProcRegistry & = delete;
  auto operator=(GTestProcRegistry &&) -> GTestProcRegistry & = delete;
};

GTestProcRegistry::GTestProcRegistry()
{
  app = std::make_unique<Application>(
      "TKM", "TaskMonitor Application", "assets/taskmonitor_var0.conf");
  m_ownThread = std::make_unique<std::thread>(appRun);
}

GTestProcRegistry::~GTestProcRegistry()
{
  App()->stop();
  m_ownThread->join();
  app.reset();
}

void GTestProcRegistry::SetUp()
{
  App()->m_procRegistry = std::make_shared<ProcRegistry>(App()->getOptions());
  App()->getProcRegistry()->setEventSource();

#ifdef WITH_PROC_ACCT
  if (getuid() == 0) {
    App()->m_procAcct = std::make_shared<ProcAcct>(App()->getOptions());
    App()->getProcAcct()->setEventSource();
  }
#endif
}

void GTestProcRegistry::TearDown()
{
  App()->getProcRegistry()->setEventSource(false);
#ifdef WITH_PROC_ACCT
  if (getuid() == 0) {
    App()->getProcAcct()->setEventSource(false);
  }
#endif
}

TEST_F(GTestProcRegistry, UpdateProcessList)
{
  App()->m_procAcctCollectorCounter = 1;

  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  App()->getProcRegistry()->addProcEntry(getpid());
  EXPECT_NE(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  const std::shared_ptr<ProcEntry> testEntry = App()->getProcRegistry()->getProcEntry(getpid());
  EXPECT_NE(testEntry, nullptr);
  EXPECT_STRCASEEQ(testEntry->getName().c_str(), "GTestProcRegist");

  App()->getProcRegistry()->updProcEntry(getpid());
  EXPECT_NE(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  App()->getProcRegistry()->remProcEntry(getpid());
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  App()->getProcRegistry()->addProcEntry(getpid());
  EXPECT_NE(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);
  App()->getProcRegistry()->update(ProcRegistry::UpdateLane::Fast);
  App()->getProcRegistry()->update(ProcRegistry::UpdateLane::Slow);

  App()->getProcRegistry()->remProcEntry("GTestProcRegist", true);
  EXPECT_EQ(App()->getProcRegistry()->getProcEntry("GTestProcRegist"), nullptr);
  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);
}

TEST_F(GTestProcRegistry, Request_CommitProcList)
{
  App()->m_procAcctCollectorCounter = 1;

  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);
  App()->getProcRegistry()->addProcEntry(getpid());
  EXPECT_NE(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  const std::shared_ptr<ProcEntry> testEntry = App()->getProcRegistry()->getProcEntry(getpid());
  EXPECT_NE(testEntry, nullptr);
  EXPECT_STRCASEEQ(testEntry->getName().c_str(), "GTestProcRegist");

#ifdef WITH_PROC_EVENT
  // This will not work if we scan the procfs since entry will be readded
  App()->getProcRegistry()->remProcEntry(getpid());
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);
#endif
}

TEST_F(GTestProcRegistry, Request_InitFromProc)
{
  App()->m_procAcctCollectorCounter = 1;

  EXPECT_EQ(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  App()->getProcRegistry()->initFromProc();

  const std::shared_ptr<ProcEntry> testEntry = App()->getProcRegistry()->getProcEntry(getpid());
  EXPECT_NE(testEntry, nullptr);
  EXPECT_STRCASEEQ(testEntry->getName().c_str(), "GTestProcRegist");
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
