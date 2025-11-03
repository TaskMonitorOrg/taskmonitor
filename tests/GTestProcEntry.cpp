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

#include <cmath>
#include <fstream>
#include <gtest/gtest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <taskmonitor/taskmonitor.h>
#include <thread>
#include <utility>

#include "../source/ProcEntry.h"
#include "../tests/dummy/Application.h"

using namespace tkm::monitor;

static std::unique_ptr<Application> app = nullptr;

class MockProcEntry : public ProcEntry
{
public:
  MockProcEntry(int pid, const std::string &name) : ProcEntry(pid, name) {}

  void initInfoData() override { initInfoData_called = true; }
  auto updateInfoData() -> bool override
  {
    updateInfoData_called = true;
    return updateInfoData_return;
  }
  auto readProcStat() -> bool override
  {
    readProcStat_called = true;
    return readProcStat_return;
  }
  auto readProcSmapsRollup() -> bool override
  {
    readProcSmapsRollup_called = true;
    return readProcSmapsRollup_return;
  }
  auto countFileDescriptors() -> bool override
  {
    countFileDescriptors_called = true;
    return countFileDescriptors_return;
  }
  auto getState() -> ProcEntry::State override
  {
    getState_called = true;
    return getState_return;
  }

  bool initInfoData_called = false;
  bool updateInfoData_called = false;
  bool readProcStat_called = false;
  bool readProcSmapsRollup_called = false;
  bool countFileDescriptors_called = false;
  bool getState_called = false;

  bool updateInfoData_return = true;
  bool readProcStat_return = true;
  bool readProcSmapsRollup_return = true;
  bool countFileDescriptors_return = true;
  ProcEntry::State getState_return = ProcEntry::State::Running;
};

static void appRun()
{
  App()->run();
}

class GTestProcEntry : public ::testing::Test
{
protected:
  GTestProcEntry();
  virtual ~GTestProcEntry();

  virtual void SetUp();
  virtual void TearDown();

protected:
  std::unique_ptr<std::thread> m_ownThread = nullptr;
};

GTestProcEntry::GTestProcEntry()
{
  app = std::make_unique<Application>(
      "TKM", "TaskMonitor Application", "assets/taskmonitor_var0.conf");
  if (getuid() == 0) {
    m_ownThread = std::make_unique<std::thread>(appRun);
  }
}

GTestProcEntry::~GTestProcEntry()
{
  if (getuid() == 0) {
    App()->stop();
    m_ownThread->join();
  }
  app.reset();
}

void GTestProcEntry::SetUp()
{
  // Create ProcRegistry
  App()->m_procRegistry = std::make_shared<ProcRegistry>(App()->getOptions());
  App()->getProcRegistry()->setEventSource();

#ifdef WITH_PROC_ACCT
  App()->m_procAcct = std::make_shared<ProcAcct>(App()->getOptions());
  App()->getProcAcct()->setEventSource();
#endif
}

void GTestProcEntry::TearDown()
{
  App()->getProcRegistry()->setEventSource(false);
#ifdef WITH_PROC_ACCT
  App()->getProcAcct()->setEventSource(false);
#endif
}

TEST_F(GTestProcEntry, Constructor)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");
  entry->initInfoData();
  EXPECT_TRUE(entry->initInfoData_called);
}

TEST_F(GTestProcEntry, GetSet)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");

  EXPECT_EQ(entry->getPid(), 1);
  EXPECT_EQ(entry->getName(), "test");

  entry->setName("newtest");
  EXPECT_EQ(entry->getName(), "newtest");

  tkm::msg::monitor::ProcInfoEntry data;
  data.set_pid(2);
  entry->setData(data);
  EXPECT_EQ(entry->getData().pid(), 2);

#ifdef WITH_PROC_ACCT
  tkm::msg::monitor::ProcAcct acctData;
  acctData.set_ac_pid(3);
  entry->setAcct(acctData);
  EXPECT_EQ(entry->getAcct().ac_pid(), 3);
#endif
}

TEST_F(GTestProcEntry, Update)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");

  entry->updateInfoData_return = true;
  EXPECT_TRUE(entry->update());
  EXPECT_TRUE(entry->updateInfoData_called);

  entry->updateInfoData_called = false;
  entry->updateInfoData_return = false;
  EXPECT_FALSE(entry->update());
  EXPECT_TRUE(entry->updateInfoData_called);
}

TEST_F(GTestProcEntry, UpdateWithSourceName)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");

  entry->updateInfoData_return = true;
  EXPECT_TRUE(entry->update("any"));
  EXPECT_TRUE(entry->updateInfoData_called);

  /*
#ifdef WITH_PROC_ACCT
  App()->m_procAcctCollectorCounter = 1;
  entry->updateInfoData_called = false;
  EXPECT_TRUE(entry->update(tkmDefaults.valFor(Defaults::Val::ProcAcct)));
  EXPECT_FALSE(entry->updateInfoData_called);
#endif
  */
}

TEST_F(GTestProcEntry, PushRequest)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");
  IDataSource::Request req;
  EXPECT_EQ(entry->pushRequest(req), -1);
}

TEST_F(GTestProcEntry, GetState)
{
  auto entry = std::make_shared<MockProcEntry>(1, "test");
  entry->getState_return = ProcEntry::State::Zombie;
  EXPECT_EQ(entry->getState(), ProcEntry::State::Zombie);
  EXPECT_TRUE(entry->getState_called);
}

TEST_F(GTestProcEntry, GetShared)
{
    auto entry = std::make_shared<MockProcEntry>(1, "test");
    auto shared = entry->getShared();
    EXPECT_EQ(entry.get(), shared.get());
}

TEST_F(GTestProcEntry, UpdateReal)
{
  App()->m_procAcctCollectorCounter = 1;

  App()->getProcRegistry()->addProcEntry(getpid()); // Add self to proc list
  EXPECT_NE(App()->getProcRegistry()->getProcEntry(getpid()), nullptr);

  const std::shared_ptr<ProcEntry> testEntry = App()->getProcRegistry()->getProcEntry(getpid());
  EXPECT_NE(testEntry, nullptr);

  testEntry->update();
  sleep(1);

  const auto infCpuTime = testEntry->getData().cpu_time();
  EXPECT_STRCASEEQ(testEntry->getName().c_str(), "GTestProcEntry");
  EXPECT_STRCASEEQ(testEntry->getData().comm().c_str(), "GTestProcEntry");
  EXPECT_EQ(testEntry->getData().pid(), getpid());

  if (getuid() == 0) {
#ifdef WITH_PROC_ACCT
    const auto accCpuTime = testEntry->getAcct().cpu().cpu_count();
    EXPECT_EQ(testEntry->getAcct().ac_pid(), getpid());
    EXPECT_STRCASEEQ(testEntry->getAcct().ac_comm().c_str(), "GTestProcEntry");
#endif
    testEntry->update(tkmDefaults.valFor(Defaults::Val::ProcAcct));
#ifdef WITH_PROC_ACCT
    EXPECT_GT(testEntry->getAcct().cpu().cpu_count(), accCpuTime);
#endif
    EXPECT_EQ(testEntry->getData().cpu_time(), infCpuTime);
  }
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
