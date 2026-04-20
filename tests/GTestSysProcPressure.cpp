/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcPressure Class Unit Tets
 * @details   GTests for SysProcPressure class
 *-
 */

#include <gtest/gtest.h>
#include <taskmonitor/taskmonitor.h>
#include <thread>

#include "../tests/dummy/Application.h"
#include "../tests/dummy/Client.h"
#include "../tests/dummy/Collector.h"
#include "Helpers.h"

using namespace tkm::monitor;

static std::unique_ptr<Application> app = nullptr;

static void appRun()
{
  App()->run();
}

class GTestSysProcPressure : public ::testing::Test
{
protected:
  GTestSysProcPressure();
  ~GTestSysProcPressure() override;

  void SetUp() override;
  void TearDown() override;

protected:
  std::unique_ptr<std::thread> m_ownThread = nullptr;
  std::shared_ptr<Collector> m_collector = nullptr;
  std::shared_ptr<Client> m_client = nullptr;
  int m_sockets[2]{};
};

GTestSysProcPressure::GTestSysProcPressure()
{
  app = std::make_unique<Application>(
      "TKM", "TaskMonitor Application", "assets/taskmonitor.conf");
  m_ownThread = std::make_unique<std::thread>(appRun);
}

GTestSysProcPressure::~GTestSysProcPressure()
{
  App()->stop();
  m_ownThread->join();
  app.reset();
}

void GTestSysProcPressure::SetUp()
{
  EXPECT_NE(socketpair(AF_UNIX, SOCK_STREAM, 0, m_sockets), -1);
  m_collector = std::make_shared<Collector>(m_sockets[0]);
  m_collector->setEventSource(true);
  m_client = std::make_shared<Client>(m_sockets[1]);
  m_client->setEventSource(true);

  App()->m_sysProcPressure = std::make_shared<SysProcPressure>(App()->getOptions());
  App()->getSysProcPressure()->setEventSource(true);
}

void GTestSysProcPressure::TearDown()
{
  App()->getSysProcPressure()->setEventSource(false);
  m_collector->setEventSource(false);
  m_client->setEventSource(false);
}

TEST_F(GTestSysProcPressure, UpdatePressure)
{
  App()->getSysProcPressure()->update();
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
}

TEST_F(GTestSysProcPressure, RequestData)
{
  App()->getSysProcPressure()->update();
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  SysProcPressure::Request rq = {.action = tkm::strings::CollectAndSend, .collector = m_collector};
  App()->getSysProcPressure()->pushRequest(rq);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  // Unpack message from envelope
  tkm::msg::monitor::Message msg;
  m_client->getLastEnvelope().mesg().UnpackTo(&msg);
  EXPECT_EQ(msg.type(), tkm::msg::monitor::Message_Type_Data);

  // Unpack data from message
  tkm::msg::monitor::Data data;
  msg.payload().UnpackTo(&data);
  EXPECT_EQ(data.what(), tkm::msg::monitor::Data_What_SysProcPressure);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
