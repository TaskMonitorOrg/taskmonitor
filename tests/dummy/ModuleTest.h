/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Fixtures for modules tests
 * @details   Fixtures for modules tests
 *-
 */

#pragma once

#include <algorithm>
#include <chrono>
#include <functional>
#include <gtest/gtest.h>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include "../tests/dummy/Application.h"
#include "../tests/dummy/Client.h"
#include "../tests/dummy/Collector.h"
#include "DataSource.h"
#include "Helpers.h"

namespace tkm::monitor
{

// Application with the event loop running on its own thread
class ApplicationTest : public ::testing::Test
{
protected:
  explicit ApplicationTest(const std::string &config = "assets/taskmonitor.conf")
  : m_app(std::make_unique<Application>("TKM", "TaskMonitor Application", config))
  , m_thread([this]() { m_app->run(); })
  {
  }
  ~ApplicationTest() override { stopApp(); }

  // The modules are not protected for access from multiple threads during removal. In application
  // they are added and removed only on event loop thread.
  void TearDown() override
  {
    stopApp();
    std::for_each(m_cleanup.rbegin(), m_cleanup.rend(), [](const auto &cleanup) { cleanup(); });
    m_cleanup.clear();
  }

  void stopApp()
  {
    if (m_thread.joinable()) {
      m_app->stop();
      m_thread.join();
    }
  }

  // The module is available until the event loop is stopped
  template <class Module>
  void addModule(const std::shared_ptr<Module> &module)
  {
    module->setEventSource(true);
    m_cleanup.push_back([module]() { module->setEventSource(false); });
  }

  template <class Module, class... Args>
  auto createModule(Args &&...args) -> std::shared_ptr<Module>
  {
    auto module = std::make_shared<Module>(std::forward<Args>(args)...);
    addModule(module);
    return module;
  }

  static void wait(int ms = 50) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

  // Wait until the condition is true. Returns false on timeout.
  template <class Condition>
  static auto waitFor(Condition condition, int timeoutMs = 5000) -> bool
  {
    for (int i = 0; i < timeoutMs / 5; i++) {
      if (condition()) {
        return true;
      }
      wait(5);
    }
    return condition();
  }

protected:
  std::unique_ptr<Application> m_app;

private:
  std::vector<std::function<void()>> m_cleanup;
  std::thread m_thread;
};

// Application with a collector connected to a client
class ModuleTest : public ApplicationTest
{
protected:
  using ApplicationTest::ApplicationTest;

  void SetUp() override
  {
    int sockets[2]{};
    ASSERT_NE(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets), -1);
    m_collector = createModule<Collector>(sockets[0]);
    m_client = createModule<Client>(sockets[1]);
  }

  // Returns the last data received by the client
  auto getLastData() -> tkm::msg::monitor::Data
  {
    tkm::msg::monitor::Message msg;
    tkm::msg::monitor::Data data;

    EXPECT_TRUE(m_client->getLastEnvelope().mesg().UnpackTo(&msg));
    EXPECT_EQ(msg.type(), tkm::msg::monitor::Message_Type_Data);
    EXPECT_TRUE(msg.payload().UnpackTo(&data));

    return data;
  }

  // Request the data and unpack the payload
  template <class Payload>
  auto requestData(DataSource &source,
                   tkm::msg::types::DataSourceType what,
                   std::string_view action = tkm::strings::CollectAndSend) -> Payload
  {
    Payload payload;
    const auto count = m_client->getEnvelopeCount();

    EXPECT_TRUE(source.pushRequest({.action = action, .collector = m_collector}));
    EXPECT_TRUE(waitFor([&]() { return m_client->getEnvelopeCount() > count; }));

    const auto data = getLastData();
    EXPECT_EQ(data.what(), what);
    EXPECT_GT(data.system_time_sec(), 0);
    EXPECT_GT(data.monotonic_time_sec(), 0);
    EXPECT_TRUE(data.payload().UnpackTo(&payload));

    return payload;
  }

protected:
  std::shared_ptr<Collector> m_collector = nullptr;
  std::shared_ptr<Client> m_client = nullptr;
};

} // namespace tkm::monitor
