/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     StartupData Class Unit Tets
 * @details   GTests for StartupData class
 *-
 */

#include "../tests/dummy/ModuleTest.h"
#include "StartupData.h"
#include "SysProcStat.h"

using namespace tkm::monitor;

class GTestStartupData : public ModuleTest
{
protected:
  void SetUp() override
  {
    ModuleTest::SetUp();
    m_startupData = createModule<StartupData>(m_app->getOptions(), m_app->getEventLoop());
  }

  void checkListSize(size_t size)
  {
    EXPECT_EQ(m_startupData->getCpuList().size(), size);
    EXPECT_EQ(m_startupData->getMemList().size(), size);
    EXPECT_EQ(m_startupData->getPsiList().size(), size);
  }

protected:
  std::shared_ptr<StartupData> m_startupData = nullptr;
};

TEST_F(GTestStartupData, DropData)
{
  checkListSize(0);

  m_startupData->addCpuData({});
  m_startupData->addMemData({});
  m_startupData->addPsiData({});
  checkListSize(1);

  EXPECT_FALSE(m_startupData->expired());
  EXPECT_TRUE(m_startupData->isUpdateRequired());
  m_startupData->dropData();
  EXPECT_TRUE(m_startupData->expired());
  EXPECT_FALSE(m_startupData->isUpdateRequired());
  checkListSize(0);

  // No data is added after expired
  m_startupData->addCpuData({});
  checkListSize(0);
}

TEST_F(GTestStartupData, RequestData)
{
  m_startupData->addCpuData({});
  requestData<tkm::msg::monitor::SysProcStat>(*m_startupData,
                                              tkm::msg::monitor::Data_What_SysProcStat);

  // The PSI data is sent last so last message should be psiData
  m_startupData->addMemData({});
  m_startupData->addPsiData({});
  EXPECT_TRUE(m_startupData->pushRequest(
      {.action = tkm::strings::CollectAndSend, .collector = m_collector}));
  EXPECT_TRUE(waitFor([this]() { return m_client->getEnvelopeCount() == 4; }));
  EXPECT_EQ(getLastData().what(), tkm::msg::monitor::Data_What_SysProcPressure);
}

TEST_F(GTestStartupData, AddFromModule)
{
  auto stat = createModule<SysProcStat>(m_app->getEventLoop(), m_startupData);

  stat->update();
  stat->update();
  requestData<tkm::msg::monitor::SysProcStat>(*stat, tkm::msg::monitor::Data_What_SysProcStat);
  EXPECT_EQ(m_startupData->getCpuList().size(), 2);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
