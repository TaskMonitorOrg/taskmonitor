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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <utility>

#include "../source/Application.h"

using namespace tkm::monitor;

static void appStop()
{
  sleep(3);
  App()->stop();
}

class GTestApplication : public ::testing::Test
{
protected:
  GTestApplication() = default;
  virtual ~GTestApplication();

protected:
  std::unique_ptr<Application> m_app = nullptr;
  std::unique_ptr<std::thread> m_stopThread = nullptr;
};

GTestApplication::~GTestApplication() {}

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
                      "TaskMonitor", "TaskMonitor", "tests/assets/taskmonitor.conf"));
  EXPECT_EQ(m_app->getOptions()->hasConfigFile(), true);

  m_stopThread = std::make_unique<std::thread>(appStop);
  EXPECT_NO_THROW(App()->run());
  m_stopThread->join();
  m_app.reset();
}

TEST_F(GTestApplication, CheckLogLevel)
{
  std::ofstream configFile;
  configFile.open("tests/test_log_level.conf");
  configFile << "[monitor]" << std::endl;
  configFile << "LogLevel=debug" << std::endl;
  configFile.close();

  EXPECT_NO_THROW(m_app = std::make_unique<Application>(
                      "TaskMonitor", "TaskMonitor", "tests/test_log_level.conf"));
  EXPECT_EQ(m_app->getOptions()->hasConfigFile(), true);
  EXPECT_EQ(m_app->getOptions()->getFor(Options::Key::LogLevel), "debug");

  m_stopThread = std::make_unique<std::thread>(appStop);
  EXPECT_NO_THROW(App()->run());
  m_stopThread->join();
  m_app.reset();

  remove("tests/test_log_level.conf");
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

