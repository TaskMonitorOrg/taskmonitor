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

#include "TCPServer.h"
#include "../tests/dummy/InterfaceTest.h"

using namespace tkm::monitor;

class GTestTCPInterface : public InterfaceTest<TCPServer, Reader::Type::INET>
{
};

TEST_F(GTestTCPInterface, StartStop)
{
  checkStartStop();
}

TEST_F(GTestTCPInterface, Session)
{
  checkSession();
}

TEST_F(GTestTCPInterface, Requests)
{
  checkRequests();
}

TEST_F(GTestTCPInterface, InvalidData)
{
  checkInvalidData();
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
