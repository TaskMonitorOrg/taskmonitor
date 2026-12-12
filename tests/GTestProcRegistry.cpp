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

#include <csignal>
#include <fstream>
#include <map>
#include <sys/prctl.h>
#include <sys/wait.h>

#include "../tests/dummy/ModuleTest.h"
#include "ProcRegistry.h"

using namespace tkm::monitor;

class GTestProcRegistry : public ModuleTest
{
protected:
  GTestProcRegistry()
  : ModuleTest("assets/taskmonitor_var0.conf")
  {
  }

  void SetUp() override
  {
    ModuleTest::SetUp();
    m_registry = createModule<ProcRegistry>(m_app->getOptions(), m_app->getEventLoop());
  }

  // Create a child process with the specified name
  static auto createProcess(const std::string &name) -> int
  {
    const auto pid = fork();
    if (pid == 0) {
      prctl(PR_SET_NAME, name.c_str());
      while (true) {
        pause();
      }
    }
    wait(20);
    return pid;
  }
  static void stopProcess(int pid)
  {
    kill(pid, SIGKILL);
    waitpid(pid, nullptr, 0);
  }

protected:
  std::shared_ptr<ProcRegistry> m_registry = nullptr;
};

TEST_F(GTestProcRegistry, AddRemove)
{
  EXPECT_EQ(m_registry->getProcEntry(getpid()), nullptr);

  m_registry->addProcEntry(getpid());
  const auto entry = m_registry->getProcEntry(getpid());
  ASSERT_NE(entry, nullptr);
  // Our process name as seen by kernel, different when running with valgrind
  std::string name;
  std::getline(std::ifstream("/proc/self/comm"), name);
  EXPECT_EQ(entry->getName(), name);

  m_registry->addProcEntry(getpid()); // same process, keep the entry
  EXPECT_EQ(m_registry->getProcEntry(getpid()), entry);

  m_registry->remProcEntry(getpid());
  EXPECT_EQ(m_registry->getProcEntry(getpid()), nullptr);
}

TEST_F(GTestProcRegistry, ScanProcesses)
{
  const auto pid = createProcess("test");
  const auto blacklisted = createProcess("kworker-test");

  m_registry->update(IDataSource::UpdateLane::Fast);
  EXPECT_NE(m_registry->getProcEntry(getpid()), nullptr);
  EXPECT_NE(m_registry->getProcEntry(pid), nullptr);
  EXPECT_EQ(m_registry->getProcEntry(blacklisted), nullptr);

  stopProcess(pid);
  stopProcess(blacklisted);
  m_registry->update(IDataSource::UpdateLane::Fast);
  EXPECT_NE(m_registry->getProcEntry(getpid()), nullptr);
  EXPECT_EQ(m_registry->getProcEntry(pid), nullptr);
}

TEST_F(GTestProcRegistry, ProcessEvents)
{
  m_registry->setEventDriven(true);
  m_registry->update(IDataSource::UpdateLane::Pace);
  EXPECT_TRUE(m_registry->getProcList().empty()); // no scan

  const auto pid = createProcess("test");
  m_registry->processForked(pid);
  auto entry = m_registry->getProcEntry(pid);
  ASSERT_NE(entry, nullptr);
  EXPECT_EQ(entry->getName(), "test");

  // Same process, new name
  entry->setName("old");
  m_registry->processExecuted(pid);
  EXPECT_EQ(m_registry->getProcEntry(pid), entry);
  EXPECT_EQ(entry->getName(), "test");

  // Terminated before the data was needed
  m_registry->processExited(pid);
  EXPECT_EQ(m_registry->getProcEntry(pid), nullptr);
  m_registry->processForked(pid);
  m_registry->processExited(pid);
  EXPECT_TRUE(m_registry->getProcList().empty());

  // Forked by a process with a blacklisted name then changes the name
  m_registry->processExecuted(pid);
  EXPECT_NE(m_registry->getProcEntry(pid), nullptr);

  // The exit event is lost
  stopProcess(pid);
  m_registry->update(IDataSource::UpdateLane::Pace);
  EXPECT_TRUE(m_registry->getProcList().empty());
}

TEST_F(GTestProcRegistry, RequestData)
{
  m_registry->updateProcessList();
  m_registry->update(IDataSource::UpdateLane::Pace);

  const auto procInfo =
      requestData<tkm::msg::monitor::ProcInfo>(*m_registry,
                                               tkm::msg::monitor::Data_What_ProcInfo,
                                               tkm::strings::CollectAndSendProcInfo);
  const auto contextInfo =
      requestData<tkm::msg::monitor::ContextInfo>(*m_registry,
                                                  tkm::msg::monitor::Data_What_ContextInfo,
                                                  tkm::strings::CollectAndSendContextInfo);

  EXPECT_EQ(procInfo.entry_size(), m_registry->getProcList().size());

  // The context contains the sum of its processes
  ASSERT_FALSE(contextInfo.entry().empty());
  std::map<uint64_t, uint64_t> contextMemory;
  for (const auto &entry : procInfo.entry()) {
    contextMemory[entry.ctx_id()] += entry.mem_rss();
  }
  EXPECT_EQ(contextInfo.entry_size(), contextMemory.size());
  for (const auto &entry : contextInfo.entry()) {
    EXPECT_FALSE(entry.ctx_name().empty());
    EXPECT_EQ(entry.total_mem_rss(), contextMemory.at(entry.ctx_id()));
  }
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
