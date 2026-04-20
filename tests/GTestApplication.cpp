/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Application Class Unit Tets
 * @details   GTests for Application class
 *-
 */

#include <fstream>
#include <gtest/gtest.h>
#include <thread>

#include "../source/Application.h"

using namespace tkm::monitor;

static void appStop()
{
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  App()->stop();
}

class GTestApplication : public ::testing::Test
{
protected:
  GTestApplication() = default;
  ~GTestApplication() override;

protected:
  std::unique_ptr<Application> m_app = nullptr;
  std::unique_ptr<std::thread> m_stopThread = nullptr;

public:
  GTestApplication(const GTestApplication &) = delete;
  GTestApplication(GTestApplication &&) = delete;
  auto operator=(const GTestApplication &) -> GTestApplication & = delete;
  auto operator=(GTestApplication &&) -> GTestApplication & = delete;
};

GTestApplication::~GTestApplication() = default;

TEST_F(GTestApplication, CreateAndStopApplication_NoConfig)
{
  EXPECT_NO_THROW(m_app =
                      std::make_unique<Application>("TaskMonitor", "TaskMonitor", std::string()));
  EXPECT_EQ(m_app->getOptions()->hasConfigFile(), false);

  m_stopThread = std::make_unique<std::thread>(appStop);
  EXPECT_NO_THROW(App()->run());
  m_stopThread->join();
  m_app.reset();
}

TEST_F(GTestApplication, CreateAndStopApplication)
{
  EXPECT_NO_THROW(m_app = std::make_unique<Application>(
                      "TaskMonitor", "TaskMonitor", "assets/taskmonitor.conf"));
  EXPECT_EQ(m_app->getOptions()->hasConfigFile(), true);

  m_stopThread = std::make_unique<std::thread>(appStop);
  EXPECT_NO_THROW(App()->run());
  m_stopThread->join();
  m_app.reset();
}

TEST_F(GTestApplication, CheckLogLevel)
{
  std::ofstream configFile;
  configFile.open("assets/test_log_level.conf");
  configFile << "[monitor]" << '\n';
  configFile << "LogLevel=debug" << '\n';
  configFile.close();

  EXPECT_NO_THROW(m_app = std::make_unique<Application>(
                      "TaskMonitor", "TaskMonitor", "assets/test_log_level.conf"));
  EXPECT_EQ(m_app->getOptions()->hasConfigFile(), true);
  EXPECT_EQ(m_app->getOptions()->getFor(Options::Key::LogLevel), "debug");

  m_stopThread = std::make_unique<std::thread>(appStop);
  EXPECT_NO_THROW(App()->run());
  m_stopThread->join();
  m_app.reset();

  remove("assets/test_log_level.conf");
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
