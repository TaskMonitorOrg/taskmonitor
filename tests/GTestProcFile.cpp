/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcFile and ProcStat tests
 * @details   ProcFile and ProcStat tests
 *-
 */

#include <fstream>
#include <gtest/gtest.h>
#include <taskmonitor/taskmonitor.h>
#include <unistd.h>

#include "ProcFile.h"
#include "ProcStat.h"

using namespace tkm::monitor;

TEST(GTestProcFile, Tokenize)
{
  std::string_view text = "  first\tsecond  3\n\nlast";

  auto line = nextLine(text);
  EXPECT_EQ(nextToken(line), "first");
  EXPECT_EQ(nextToken(line), "second");
  EXPECT_EQ(nextNumber<int>(line), 3);
  EXPECT_TRUE(nextToken(line).empty());
  EXPECT_THROW(nextNumber<int>(line), std::runtime_error);

  EXPECT_TRUE(nextLine(text).empty());
  EXPECT_EQ(nextLine(text), "last");
  EXPECT_TRUE(text.empty());
}

TEST(GTestProcFile, Numbers)
{
  EXPECT_EQ(toNumber<uint64_t>("18446744073709551615"), UINT64_MAX);
  EXPECT_EQ(toNumber<int32_t>("-256"), -256);
  EXPECT_EQ(toNumber<int32_t>("70."), 70);
  EXPECT_THROW(toNumber<int32_t>("-"), std::runtime_error);
  EXPECT_THROW(toNumber<int32_t>("abc"), std::runtime_error);
}

TEST(GTestProcFile, ParseFields)
{
  using Message = tkm::msg::monitor::SysProcMemInfo;
  const FieldSetters<Message> setters = {
      {"MemTotal", &Message::set_mem_total},
      {"MemFree", &Message::set_mem_free},
  };
  Message message;

  parseFields("Other: 1 kB\nMemTotalX: 2 kB\nMemTotal:   3 kB\nMemFree 4\n", setters, message);
  EXPECT_EQ(message.mem_total(), 3);
  EXPECT_EQ(message.mem_free(), 4);
}

TEST(GTestProcFile, ReadFile)
{
  const std::string path = "assets/test_proc_file";
  std::string expected(10000, 'x'); // larger than the initial buffer
  std::ofstream(path) << expected;

  ProcFile file(path);
  EXPECT_EQ(file.read(), expected);

  // We get the new content on each read
  std::ofstream(path) << "short";
  EXPECT_EQ(file.read(), "short");
  ::unlink(path.c_str());

  ProcFile missing("assets/test_missing_file");
  EXPECT_THROW(missing.read(), std::runtime_error);

  std::string buffer;
  EXPECT_FALSE(readFile("assets/test_missing_file", buffer).has_value());
}

TEST(GTestProcStat, Parse)
{
  const std::string fields =
      " S 1 10 10 0 -1 4194304 100 0 0 0 70 30 0 0 20 0 1 0 12345 1000 200 184467 1 1 0";

  auto stat = ProcStat::parse("42 (test)" + fields);
  ASSERT_TRUE(stat.has_value());
  EXPECT_EQ(stat->name, "test");
  EXPECT_EQ(stat->state, 'S');
  EXPECT_EQ(stat->ppid, 1);
  EXPECT_EQ(stat->cpuTime, 100);
  EXPECT_EQ(stat->startTime, 12345);
  EXPECT_FALSE(stat->kernelThread);

  // The name can contain any character
  stat = ProcStat::parse("42 (a) R (b  c)" + fields);
  ASSERT_TRUE(stat.has_value());
  EXPECT_EQ(stat->name, "a) R (b c");
  EXPECT_EQ(stat->startTime, 12345);

  stat = ProcStat::parse("2 (kthreadd) S 0 0 0 0 -1 2129984 0 0 0 0 0 5 0 0 20 0 1 0 9 0 0");
  ASSERT_TRUE(stat.has_value());
  EXPECT_TRUE(stat->kernelThread);

  EXPECT_FALSE(ProcStat::parse("").has_value());
  EXPECT_FALSE(ProcStat::parse("42 test S 1").has_value());
  EXPECT_FALSE(ProcStat::parse("42 (test) S 1 10").has_value());
}

TEST(GTestProcStat, Read)
{
  const auto stat = ProcStat::read(getpid());
  ASSERT_TRUE(stat.has_value());
  // Our process name as seen by kernel, different when running with valgrind
  std::string name;
  std::getline(std::ifstream("/proc/self/comm"), name);
  EXPECT_EQ(stat->name, name);
  EXPECT_EQ(stat->ppid, getppid());
  EXPECT_GT(stat->startTime, 0);

  EXPECT_FALSE(ProcStat::read(INT32_MAX).has_value());
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
