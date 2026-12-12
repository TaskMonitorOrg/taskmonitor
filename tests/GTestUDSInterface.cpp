/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     TCPServer and TCPCollector Unit Tets
 * @details   GTestTCPInterface for TCPServer and TCPCollector class
 *-
 */

#include "UDSServer.h"
#include "../tests/dummy/InterfaceTest.h"

using namespace tkm::monitor;

class GTestUDSInterface : public InterfaceTest<UDSServer, Reader::Type::UNIX>
{
};

TEST_F(GTestUDSInterface, StartStop)
{
  checkStartStop();
}

TEST_F(GTestUDSInterface, Session)
{
  checkSession();
}

TEST_F(GTestUDSInterface, Requests)
{
  checkRequests();
}

TEST_F(GTestUDSInterface, InvalidData)
{
  checkInvalidData();
}

TEST_F(GTestUDSInterface, StartupDataNotSupported)
{
  connect();
  EXPECT_TRUE(m_reader->requestData(tkm::msg::collector::Request_Type_GetStartupData));
  EXPECT_TRUE(waitDisconnected());
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
