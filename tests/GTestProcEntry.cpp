/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcEntry Class Unit Tets
 * @details   GTests for ProcEntry class
 *-
 */

#include <csignal>
#include <ctime>
#include <fstream>
#include <gtest/gtest.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ProcEntry.h"

using namespace tkm::monitor;

class GTestProcEntry : public ::testing::Test
{
protected:
  auto createEntry(int pid) -> std::unique_ptr<ProcEntry>
  {
    const auto stat = ProcStat::read(pid);
    EXPECT_TRUE(stat.has_value());
    return std::make_unique<ProcEntry>(pid, stat.value_or(ProcStat()), m_options);
  }

protected:
  std::shared_ptr<Options> m_options = std::make_shared<Options>("assets/taskmonitor_var0.conf");
};

TEST_F(GTestProcEntry, Update)
{
  auto entry = createEntry(getpid());

  EXPECT_EQ(entry->getPid(), getpid());
  // Our process name as seen by kernel, different when running with valgrind
  std::string name;
  std::getline(std::ifstream("/proc/self/comm"), name);
  EXPECT_EQ(entry->getName(), name);
  EXPECT_EQ(entry->getData().pid(), getpid());
  EXPECT_EQ(entry->getData().ppid(), getppid());
  EXPECT_EQ(entry->getNStgid(), entry->getData().nstgid());
  EXPECT_GT(entry->getNStgid(), 0);
  if (getuid() != 0) {
    EXPECT_EQ(entry->getData().ctx_name(), "generic");
  }

  EXPECT_TRUE(entry->update());
  EXPECT_EQ(entry->getData().cpu_percent(), 0); // no reference yet
  EXPECT_GT(entry->getData().mem_rss(), 0);
  EXPECT_GT(entry->getData().mem_pss(), 0);
  EXPECT_TRUE(entry->update()); // no time passed

  // Use the CPU for 200 ms
  const auto start = clock();
  while ((clock() - start) < CLOCKS_PER_SEC / 5) {
  }
  EXPECT_TRUE(entry->update());
  EXPECT_GT(entry->getData().cpu_percent(), 10);
}

TEST_F(GTestProcEntry, ParseNStgid)
{
  // Only the outermost namespace, same as the PID
  EXPECT_EQ(ProcEntry::parseNStgid("Name:\tbash\nTgid:\t1234\nNStgid:\t1234\nPid:\t1234\n"), 1234);
  // Nested namespaces, the right most value is the TGID in the process namespace
  EXPECT_EQ(ProcEntry::parseNStgid("Tgid:\t1234\nNStgid:\t1234\t56\t7\nNSpid:\t1234\t56\t7\n"), 7);
  EXPECT_EQ(ProcEntry::parseNStgid("NStgid:\t1234\t1"), 1);
  // Missing or invalid field
  EXPECT_FALSE(ProcEntry::parseNStgid("Name:\tbash\nTgid:\t1234\n").has_value());
  EXPECT_FALSE(ProcEntry::parseNStgid("NStgid:\n").has_value());
  EXPECT_FALSE(ProcEntry::parseNStgid("NStgid:\tabc\n").has_value());
  EXPECT_FALSE(ProcEntry::parseNStgid("").has_value());
}

TEST_F(GTestProcEntry, FileDescriptorsCount)
{
  auto entry = createEntry(getpid());
  EXPECT_TRUE(entry->update());
  EXPECT_EQ(entry->getData().fd_count(), 0); // not enabled

  const std::string config = "assets/test_fd_count.conf";
  std::ofstream(config) << "[monitor]\nEnableProcFDCount=true\n";
  m_options = std::make_shared<Options>(config);
  ::unlink(config.c_str());

  entry = createEntry(getpid());
  EXPECT_TRUE(entry->update());
  EXPECT_GE(entry->getData().fd_count(), 3);
}

TEST_F(GTestProcEntry, ProcessStates)
{
  const auto pid = fork();
  if (pid == 0) {
    while (true) {
      pause();
    }
  }
  ASSERT_GT(pid, 0);

  auto entry = createEntry(pid);
  EXPECT_TRUE(entry->update());
  EXPECT_GT(entry->getData().mem_rss(), 0);
  EXPECT_FALSE(entry->isStopped());

  int status = 0;
  kill(pid, SIGSTOP);
  waitpid(pid, &status, WUNTRACED);
  EXPECT_TRUE(entry->isStopped());

  // A zombie process is valid but has no memory
  kill(pid, SIGKILL);
  siginfo_t info;
  waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | WNOWAIT);
  EXPECT_TRUE(entry->update());
  EXPECT_EQ(entry->getData().mem_rss(), 0);

  waitpid(pid, &status, 0);
  EXPECT_FALSE(entry->update());
  EXPECT_FALSE(entry->isStopped());
}

TEST_F(GTestProcEntry, ReusedPid)
{
  auto stat = ProcStat::read(getpid());
  ASSERT_TRUE(stat.has_value());
  stat->startTime--;

  ProcEntry entry(getpid(), *stat, m_options);
  EXPECT_FALSE(entry.update());
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
