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

#include <arpa/inet.h>
#include <array>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <gtest/gtest.h>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <taskmonitor/taskmonitor.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "Helpers.h"
#include "SyslogServer.h"

#ifdef WITH_SYSTEMD
#include <systemd/sd-journal.h>
#endif

using tkm::logadapter::parseSyslogMessage;
using tkm::msg::logger::LogEntry;
using LogType = tkm::Logger::Message::Type;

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
  static auto
  runCommand(const std::string &input, const std::string &args, const std::string &end = "") -> int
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
    return ::recv(m_fd, &byte, 1, MSG_DONTWAIT | MSG_PEEK) == -1;
  }

protected:
  static constexpr auto SocketPath = "assets/log_adapter.sock";
  int m_fd = -1;
};

TEST_F(GTestLogAdapter, Lines)
{
  EXPECT_EQ(runCommand("printf 'First line\\n\\nLast' |", "--input STDIN --app test" + socketArg()),
            0);

  const auto entry = receive();
  EXPECT_EQ(entry.app_name(), "test");
  EXPECT_EQ(entry.prio(), LogEntry::info);
  EXPECT_EQ(entry.message(), "First line");
  EXPECT_GT(entry.cpid(), 0);
  EXPECT_EQ(entry.pid(), 0); // set by taskmonitor
  EXPECT_GT(entry.system_time_sec(), 0);
  EXPECT_GT(entry.monotonic_time_sec(), 0);
  EXPECT_EQ(receive().message(), "");
  EXPECT_EQ(receive().message(), "Last"); // without end of line
  EXPECT_TRUE(isEmpty());
}

TEST_F(GTestLogAdapter, Arguments)
{
  EXPECT_EQ(runCommand("echo 1 |", "-i stdin -a test -p Error -s " + std::string(SocketPath)), 0);
  EXPECT_EQ(receive().prio(), LogEntry::error);
  EXPECT_EQ(runCommand("echo 1 |", "--input STDIN --app test --prio verbose" + socketArg()), 0);
  EXPECT_EQ(receive().prio(), LogEntry::verbose);

  EXPECT_EQ(runCommand("", "--help", ">/dev/null"), 0);
  EXPECT_NE(runCommand("echo 1 |", "--app test" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--input unknown --app test" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--input STDIN" + socketArg()), 0);
  EXPECT_NE(runCommand("", "--input JOURNALD --app test" + socketArg()), 0);
  EXPECT_NE(runCommand("", "--input SYSLOGD --prio info" + socketArg()), 0);
  EXPECT_NE(
      runCommand("echo 1 |", "--input STDIN --app test --address 127.0.0.1:5514" + socketArg()), 0);
  EXPECT_NE(runCommand("", "--input SYSLOGD --address 127.0.0.1:x" + socketArg()), 0);
  EXPECT_NE(runCommand("", "--input SYSLOGD --address [::1" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--input STDIN --app test --prio unknown" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--input STDIN --app test other" + socketArg()), 0);
  EXPECT_NE(runCommand("echo 1 |", "--input STDIN --app test --socket " + std::string(200, 'x')),
            0);
  EXPECT_TRUE(isEmpty());
}

// More lines than the logger socket can queue
TEST_F(GTestLogAdapter, ManyLines)
{
  int status = -1;
  std::thread command(
      [&]() { status = runCommand("seq 1 20000 |", "--input STDIN --app test" + socketArg()); });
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
  EXPECT_EQ(runCommand("", "--input STDIN --app test" + socketArg(), std::string("< ") + path), 0);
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
                        "--input STDIN --app test" + socketArg());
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

// Format the local time as the syslog clients
static auto syslogTime(time_t time) -> std::string
{
  struct tm local{};
  std::array<char, 32> buffer{};
  ::localtime_r(&time, &local);
  ::strftime(buffer.data(), buffer.size(), "%b %e %H:%M:%S", &local);
  return buffer.data();
}

TEST(GTestSyslogParser, Formats)
{
  const auto now = ::time(nullptr);

  auto entry = parseSyslogMessage("<11>" + syslogTime(now - 10) + " app[123]: text: more", now);
  EXPECT_EQ(entry.type, LogType::Error);
  EXPECT_EQ(entry.appName, "app");
  EXPECT_EQ(entry.cpid, 123);
  EXPECT_EQ(entry.systemTimeSec, now - 10);
  EXPECT_EQ(entry.message, "text: more");

  // The facility is ignored, the level is used
  entry = parseSyslogMessage("<8>kernel: no time", now);
  EXPECT_EQ(entry.type, LogType::Fatal);
  EXPECT_EQ(entry.appName, "kernel");
  EXPECT_EQ(entry.cpid, 0);
  EXPECT_EQ(entry.systemTimeSec, now);
  EXPECT_EQ(entry.message, "no time");

  entry = parseSyslogMessage("<191>" + syslogTime(now) + " app:multi\nline", now);
  EXPECT_EQ(entry.type, LogType::Debug);
  EXPECT_EQ(entry.appName, "app");
  EXPECT_EQ(entry.message, "multi\nline");

  // Default priority user.notice and unknown application
  entry = parseSyslogMessage("no header [1]: text", now);
  EXPECT_EQ(entry.type, LogType::Notice);
  EXPECT_EQ(entry.appName, "unknown");
  EXPECT_EQ(entry.cpid, 0);
  EXPECT_EQ(entry.message, "no header [1]: text");

  // Like syslogd, the priority out of range is removed
  entry = parseSyslogMessage("<1024>app: text", now);
  EXPECT_EQ(entry.type, LogType::Notice);
  EXPECT_EQ(entry.appName, "app");
  EXPECT_EQ(entry.message, "text");


  entry = parseSyslogMessage("<14>Abc 15 10:20:30 app[x]: text", now);
  EXPECT_EQ(entry.type, LogType::Info);
  EXPECT_EQ(entry.appName, "unknown");
  EXPECT_EQ(entry.systemTimeSec, now);
  EXPECT_EQ(entry.message, "Abc 15 10:20:30 app[x]: text");
}

// The timestamp has no year
TEST(GTestSyslogParser, YearChange)
{
  struct tm newYear{};
  newYear.tm_year = 126; // 2026
  newYear.tm_mon = 0;
  newYear.tm_mday = 1;
  newYear.tm_hour = 0;
  newYear.tm_min = 0;
  newYear.tm_sec = 5;
  newYear.tm_isdst = -1;
  const auto now = ::mktime(&newYear);

  const auto entry = parseSyslogMessage("<14>Dec 31 23:59:58 app: text", now);
  EXPECT_EQ(entry.systemTimeSec, now - 7);
}

// Messages forwarded as by busybox syslogd -R
TEST_F(GTestLogAdapter, Syslogd)
{
  // Find a free port
  struct sockaddr_in addr{};
  socklen_t addrSize = sizeof(addr);
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  ASSERT_EQ(::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);
  ASSERT_EQ(::getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &addrSize), 0);
  const auto address = "127.0.0.1:" + std::to_string(ntohs(addr.sin_port));
  ::close(fd);

  EXPECT_NE(runCommand("", "--input SYSLOGD --address 127.0.0.1:" + socketArg()), 0);

  int status = -1;
  std::thread command([&]() {
    status = runCommand("timeout --preserve-status 2",
                        "--input SYSLOGD --address " + address + socketArg());
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  const auto now = ::time(nullptr);
  const std::vector<std::string> datagrams = {
      "<27>" + syslogTime(now) + " daemon[42]: first\n",
      std::string("<13>user: second\n\0", 17),
      "<15>" + syslogTime(now) + " bad: \xFF\n",
  };
  const int sender = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  for (const auto &datagram : datagrams) {
    EXPECT_EQ(::sendto(sender,
                       datagram.data(),
                       datagram.size(),
                       0,
                       reinterpret_cast<sockaddr *>(&addr),
                       sizeof(addr)),
              static_cast<ssize_t>(datagram.size()));
  }
  ::close(sender);
  command.join();
  EXPECT_EQ(status, 0);

  auto entry = receive();
  EXPECT_EQ(entry.app_name(), "daemon");
  EXPECT_EQ(entry.cpid(), 42);
  EXPECT_EQ(entry.prio(), LogEntry::error);
  EXPECT_EQ(entry.message(), "first");
  EXPECT_EQ(entry.system_time_sec(), now);
  EXPECT_GT(entry.monotonic_time_sec(), 0);
  entry = receive();
  EXPECT_EQ(entry.app_name(), "user");
  EXPECT_EQ(entry.cpid(), 0);
  EXPECT_EQ(entry.prio(), LogEntry::notice);
  EXPECT_EQ(entry.message(), "second");
  entry = receive();
  EXPECT_EQ(entry.prio(), LogEntry::debug);
  EXPECT_EQ(entry.message(), "?");
  EXPECT_TRUE(isEmpty());
}

#ifdef WITH_SYSTEMD
TEST_F(GTestLogAdapter, Journald)
{
  const auto appName = "tkmtest" + std::to_string(::getpid());
  const auto identifier = "SYSLOG_IDENTIFIER=" + appName;
  const auto sendEntry = [&identifier](const char *message, const char *priority) {
    return sd_journal_send(message, priority, identifier.c_str(), nullptr);
  };

  // The test needs a running journald and the permission to read our own entries
  ASSERT_EQ(sendEntry("MESSAGE=old", "PRIORITY=6"), 0);
  sd_journal *journal = nullptr;
  ASSERT_EQ(sd_journal_open(&journal, SD_JOURNAL_LOCAL_ONLY), 0);
  sd_journal_add_match(journal, identifier.c_str(), 0);
  bool available = false;
  for (int i = 0; (i < 20) && !available; i++) {
    available = sd_journal_next(journal) > 0;
    if (!available) {
      sd_journal_wait(journal, 100000);
    }
  }
  sd_journal_close(journal);
  if (!available) {
    GTEST_SKIP() << "The systemd journal is not available";
  }

  // Opening a large journal can take seconds
  int status = -1;
  std::thread command([&]() {
    status = runCommand("timeout --preserve-status 10", "--input JOURNALD" + socketArg());
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
  const auto now = ::time(nullptr);
  sendEntry("MESSAGE=first\nline", "PRIORITY=3");
  sendEntry("MESSAGE=second", "PRIORITY=0");
  sendEntry("MESSAGE=bad \xFF", "PRIORITY=7");

  // Other applications can also write to the journal, so read until the command is terminated
  std::vector<LogEntry> entries;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(11);
  while (std::chrono::steady_clock::now() < deadline) {
    if (isEmpty()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }
    auto entry = receive();
    if (entry.app_name() == appName) {
      entries.push_back(std::move(entry));
    }
  }
  command.join();
  EXPECT_EQ(status, 0);
  ASSERT_EQ(entries.size(), 3);
  EXPECT_EQ(entries[0].message(), "first\nline");
  EXPECT_EQ(entries[0].prio(), LogEntry::error);
  EXPECT_EQ(entries[0].cpid(), ::getpid());
  EXPECT_NEAR(static_cast<double>(entries[0].system_time_sec()), static_cast<double>(now), 1);
  EXPECT_GT(entries[0].monotonic_time_sec(), 0);
  EXPECT_EQ(entries[1].message(), "second");
  EXPECT_EQ(entries[1].prio(), LogEntry::fatal);
  EXPECT_EQ(entries[2].message(), "bad ?");
  EXPECT_EQ(entries[2].prio(), LogEntry::debug);
}
#endif

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
