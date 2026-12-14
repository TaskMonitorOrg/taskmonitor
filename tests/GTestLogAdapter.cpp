/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     GTestLogAdapter Class
 * @details   Run the tkmLogAdapter tool and check the received log entries
 *-
 */

#include <cstdlib>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <taskmonitor/taskmonitor.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "Helpers.h"

using tkm::msg::logger::LogEntry;

class GTestLogAdapter : public ::testing::Test
{
protected:
  void SetUp() override { openSocket(); }
  void TearDown() override
  {
    ::close(m_fd);
    ::unlink(SocketPath);
  }

  void openSocket()
  {
    struct timeval timeout{};
    timeout.tv_sec = 3;
    m_fd = tkm::createUnixSocket(SocketPath, SOCK_DGRAM);
    ASSERT_EQ(::fcntl(m_fd, F_SETFL, 0), 0);
    setsockopt(m_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  }

  // Returns the exit code. The output is not used.
  static auto runCommand(const std::string &input,
                         const std::string &args,
                         const std::string &end = "") -> int
  {
    const auto status =
        std::system((input + " " + LOG_ADAPTER_PATH + " " + args + " 2>/dev/null " + end).c_str());
    return WEXITSTATUS(status);
  }

  static auto socketArg() -> std::string { return std::string(" --socket ") + SocketPath; }

  auto receive() -> LogEntry
  {
    LogEntry entry;
    std::vector<char> buffer(262144);
    const auto count = ::recv(m_fd, buffer.data(), buffer.size(), 0);
    EXPECT_GE(count, 0);
    EXPECT_TRUE(entry.ParseFromArray(buffer.data(), static_cast<int>(std::max<ssize_t>(count, 0))));
    return entry;
  }

  auto isEmpty() -> bool
  {
    char byte;
    return ::recv(m_fd, &byte, 1, MSG_DONTWAIT) == -1;
  }

protected:
  static constexpr auto SocketPath = "assets/log_adapter.sock";
  int m_fd = -1;
};

TEST_F(GTestLogAdapter, Lines)
{
  EXPECT_EQ(runCommand("printf 'First line\\n\\nLast' |", "--app test" + socketArg()), 0);

  const auto entry = receive();
  EXPECT_EQ(entry.app_name(), "test");
  EXPECT_EQ(entry.prio(), LogEntry::info);
  EXPECT_EQ(entry.message(), "First line");
  EXPECT_GT(entry.pid(), 0);
  EXPECT_GT(entry.system_time_sec(), 0);
  EXPECT_GT(entry.monotonic_time_sec(), 0);
  EXPECT_EQ(receive().message(), "");
  EXPECT_EQ(receive().message(), "Last"); // without end of line
  EXPECT_TRUE(isEmpty());
}

TEST_F(GTestLogAdapter, Arguments)
{
  EXPECT_EQ(runCommand("echo 1 |", "-a test -p Error -s " + std::string(SocketPath)), 0);
  EXPECT_EQ(receive().prio(), LogEntry::error);
  EXPECT_EQ(runCommand("echo 1 |", "--app test --prio verbose" + socketArg()), 0);
  EXPECT_EQ(receive().prio(), LogEntry::verbose);

  EXPECT_EQ(runCommand("", "--help", ">/dev/null"), 0);
  EXPECT_NE(runCommand("echo 1 |", socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--app test --prio unknown" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--app test other" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--app test --socket " + std::string(200, 'x')), 0);
  EXPECT_TRUE(isEmpty());
}

// More lines than the logger socket can queue
TEST_F(GTestLogAdapter, ManyLines)
{
  int status = -1;
  std::thread command([&]() { status = runCommand("seq 1 20000 |", "--app test" + socketArg()); });
  int valid = 0;
  for (int i = 1; i <= 20000; i++) {
    const auto message = receive().message();
    valid += (message == std::to_string(i)) ? 1 : 0;
    if (message.empty()) {
      break;
    }
  }
  command.join();
  EXPECT_EQ(valid, 20000);
  EXPECT_EQ(status, 0);
}

TEST_F(GTestLogAdapter, RegularFileAndInvalidText)
{
  const auto path = "assets/log_adapter_input";
  std::ofstream(path) << "ok \xC3\xA9\n"
                      << "bad \xFF\xC3\n"
                      << std::string(70000, 'x') << "\n";
  EXPECT_EQ(runCommand("", "--app test" + socketArg(), std::string("< ") + path), 0);
  ::unlink(path);

  EXPECT_EQ(receive().message(), "ok \xC3\xA9");
  EXPECT_EQ(receive().message(), "bad ??");
  EXPECT_EQ(receive().message().size(), 65536);
  EXPECT_EQ(receive().message().size(), 70000 - 65536);
  EXPECT_TRUE(isEmpty());
}

// The lines are sent again after taskmonitor is restarted
TEST_F(GTestLogAdapter, Restart)
{
  int status = -1;
  std::thread command([&]() {
    status = runCommand("(echo 1; sleep 0.5; echo 2; sleep 1; echo 3) |",
                        "--app test" + socketArg());
  });
  EXPECT_EQ(receive().message(), "1");
  ::close(m_fd);
  ::unlink(SocketPath);
  std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  openSocket();
  EXPECT_EQ(receive().message(), "3");
  command.join();
  EXPECT_NE(status, 0); // reports the lost line
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
