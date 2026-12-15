/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     GTestSystemLogger Class
 * @details   Unit tests for SystemLogger
 *-
 */

#include <csignal>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "ProcRegistry.h"
#include "SystemLogger.h"

using namespace tkm::monitor;
using tkm::msg::logger::LogEntry;
using tkm::msg::monitor::LogPackage;

class GTestSystemLogger : public ModuleTest
{
protected:
  static auto createConfig() -> std::string
  {
    const std::string path = "assets/test_system_logger.conf";
    std::ofstream(path) << "[monitor]\nRuntimeDirectory=assets\n";
    return path;
  }
  GTestSystemLogger()
  : ModuleTest(createConfig())
  {
  }
  ~GTestSystemLogger() override { ::unlink("assets/test_system_logger.conf"); }

  void SetUp() override
  {
    ModuleTest::SetUp();
    m_registry = createModule<ProcRegistry>(m_app->getOptions(), m_app->getEventLoop());
    m_logger =
        createModule<SystemLogger>(m_app->getOptions(), m_app->getEventLoop(), m_registry);
    m_logger->setCollectorCount(1);
    tkm::Logger::connectLogger("TestApp", SocketPath);
  }

  static void sendDatagram(const std::string &data)
  {
    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SocketPath, sizeof(addr.sun_path) - 1);
    const int fd = ::socket(AF_UNIX, SOCK_DGRAM, 0);
    EXPECT_EQ(::sendto(fd,
                       data.data(),
                       data.size(),
                       0,
                       reinterpret_cast<struct sockaddr *>(&addr),
                       sizeof(addr)),
              static_cast<ssize_t>(data.size()));
    ::close(fd);
  }

  auto requestLogs() -> LogPackage
  {
    wait(); // until the entries are received
    m_logger->update();
    return requestData<LogPackage>(*m_logger, tkm::msg::monitor::Data_What_LogPackage);
  }

  void expectNoLogs()
  {
    const auto count = m_client->getEnvelopeCount();
    wait();
    m_logger->update();
    EXPECT_TRUE(m_logger->pushRequest(
        {.action = tkm::strings::CollectAndSend, .collector = m_collector}));
    wait();
    EXPECT_EQ(m_client->getEnvelopeCount(), count);
  }

protected:
  static constexpr auto SocketPath = "assets/logger.sock";
  std::shared_ptr<ProcRegistry> m_registry = nullptr;
  std::shared_ptr<SystemLogger> m_logger = nullptr;
};

TEST_F(GTestSystemLogger, ReceiveLogs)
{
  tkm::Logger::sendLogWarn() << "First";
  tkm::Logger::sendLogError() << "Second";

  const auto package = requestLogs();
  ASSERT_EQ(package.pkg().entry_size(), 2);
  const auto &entry = package.pkg().entry(0);
  EXPECT_EQ(entry.app_name(), "TestApp");
  EXPECT_EQ(entry.message(), "First");
  EXPECT_EQ(entry.prio(), LogEntry::warn);
  EXPECT_EQ(entry.pid(), getpid());
  EXPECT_EQ(entry.cid(), (getuid() == 0) ? tkm::getContextId(getpid()) : 0);
  EXPECT_GT(entry.system_time_sec(), 0);
  EXPECT_EQ(package.pkg().entry(1).message(), "Second");
  EXPECT_EQ(package.pkg().entry(1).prio(), LogEntry::error);

  // The entries are sent only once
  expectNoLogs();
}

TEST_F(GTestSystemLogger, NoSession)
{
  m_logger->setCollectorCount(0);
  tkm::Logger::sendLogWarn() << "Dropped";
  wait();
  m_logger->setCollectorCount(1);
  expectNoLogs();

  tkm::Logger::sendLogWarn() << "Received";
  const auto package = requestLogs();
  ASSERT_EQ(package.pkg().entry_size(), 1);
  EXPECT_EQ(package.pkg().entry(0).message(), "Received");
}

TEST_F(GTestSystemLogger, InvalidData)
{
  LogEntry entry;
  entry.set_message("Valid");
  entry.set_pid(1);

  sendDatagram("\xFF\xFF\xFF");
  sendDatagram(entry.SerializeAsString());

  const auto package = requestLogs();
  ASSERT_EQ(package.pkg().entry_size(), 1);
  EXPECT_EQ(package.pkg().entry(0).message(), "Valid");
  EXPECT_EQ(package.pkg().entry(0).pid(), getpid()); // the PID provided by the kernel
}

// An adapter forwards entries with the CPID of the original process from the same PID namespace
TEST_F(GTestSystemLogger, ForwardedEntries)
{
  const auto child = fork();
  if (child == 0) {
    while (true) {
      pause();
    }
  }
  ASSERT_GT(child, 0);
  m_registry->addProcEntry(child);
  const auto procEntry = m_registry->getProcEntry(child);
  ASSERT_NE(procEntry, nullptr);
  EXPECT_EQ(procEntry->getNStgid(), static_cast<uint32_t>(child));

  LogEntry entry;
  entry.set_message("Forwarded");
  entry.set_cpid(static_cast<uint32_t>(child));
  sendDatagram(entry.SerializeAsString());

  // A process unknown to the registry, the sender PID is used
  entry.set_message("Unknown");
  entry.set_cpid(UINT32_MAX);
  sendDatagram(entry.SerializeAsString());

  const auto package = requestLogs();
  ASSERT_EQ(package.pkg().entry_size(), 2);
  EXPECT_EQ(package.pkg().entry(0).pid(), child);
  EXPECT_EQ(package.pkg().entry(0).cpid(), child);
  EXPECT_EQ(package.pkg().entry(1).pid(), getpid());

  kill(child, SIGKILL);
  waitpid(child, nullptr, 0);
}

// The buffer is limited to what we can send in one message
TEST_F(GTestSystemLogger, BufferFull)
{
  LogEntry entry;
  entry.set_message(std::string(100000, 'x'));
  for (int i = 0; i < 8; i++) {
    sendDatagram(entry.SerializeAsString());
  }
  wait();

  // The collector socket buffer can be smaller than the package
  const int size = 2 * tkm::GAsyncBufferSize;
  setsockopt(m_collector->getFD(), SOL_SOCKET, SO_SNDBUF, &size, sizeof(size));
  m_logger->update();
  EXPECT_TRUE(
      m_logger->pushRequest({.action = tkm::strings::CollectAndSend, .collector = m_collector}));
  EXPECT_TRUE(waitFor([this]() {
    m_collector->flushPending();
    return m_client->getEnvelopeCount() == 1;
  }));

  LogPackage package;
  EXPECT_TRUE(getLastData().payload().UnpackTo(&package));
  EXPECT_EQ(package.pkg().entry_size(), 5);

  tkm::Logger::sendLogWarn() << "Next";
  EXPECT_EQ(requestLogs().pkg().entry_size(), 1);
}

TEST_F(GTestSystemLogger, Socket)
{
  // An existing socket is replaced and the socket is removed when the module is destroyed
  const auto options = m_app->getOptions();
  {
    SystemLogger logger(options, m_app->getEventLoop(), m_registry);
    EXPECT_TRUE(std::filesystem::is_socket(SocketPath));
  }
  EXPECT_FALSE(std::filesystem::exists(SocketPath));

  EXPECT_THROW(tkm::createUnixSocket("assets/missing/logger.sock", SOCK_DGRAM),
               std::runtime_error);
  EXPECT_THROW(tkm::createUnixSocket(std::string(200, 'x'), SOCK_DGRAM), std::runtime_error);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
