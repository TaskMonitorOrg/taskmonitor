/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Helpers Class Unit Tets
 * @details   GTests for Helpers class
 *-
 */

#include <fstream>
#include <gtest/gtest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <taskmonitor/taskmonitor.h>
#include <unistd.h>
#include <utility>

#include "../source/Helpers.h"

class GTestHelpers : public ::testing::Test
{
protected:
  GTestHelpers() = default;
  virtual ~GTestHelpers() = default;
};

TEST_F(GTestHelpers, GetLXCContextName_Unknown)
{
  // Need to be root to access PID 1 cgroup NS
  if (getuid() == 0) {
    std::string ctxName = tkm::getLXCContextName(std::string(), 0x01);
    EXPECT_STRCASEEQ(ctxName.c_str(), "unknown");
  }
}

TEST_F(GTestHelpers, GetLXCContextName_Root)
{
  // Need to be root to access PID 1 cgroup NS
  if (getuid() == 0) {
    uint64_t rooId = tkm::getContextId(1);
    std::string ctxName = tkm::getLXCContextName(std::string(), rooId);
    EXPECT_STRCASEEQ(ctxName.c_str(), "root");
  }
}

TEST_F(GTestHelpers, GetGRPContextName_Root)
{
  // Need to be root to access PID 1 cgroup NS
  if (getuid() == 0) {
    uint64_t rooId = tkm::getContextId(1);
    std::string ctxName = tkm::getGRPContextName(std::string(), rooId, 1);
    EXPECT_STRCASEEQ(ctxName.c_str(), "root");
  }
}

TEST_F(GTestHelpers, GetGRPContextName_Unknown)
{
  // Need to be root to access PID 1 cgroup NS
  if (getuid() == 0) {
    // Using a non-existent PID should result in "unknown"
    std::string ctxName = tkm::getGRPContextName(std::string(), 0x01, 999999);
    EXPECT_STRCASEEQ(ctxName.c_str(), "unknown");
  }
}

TEST_F(GTestHelpers, GetGRPContextName_FromSelf)
{
  // Need to be root to access PID 1 cgroup NS
  if (getuid() == 0) {
    std::ifstream cgroupStream{"/proc/self/cgroup"};
    ASSERT_TRUE(cgroupStream.is_open());

    std::string line;
    ASSERT_TRUE(std::getline(cgroupStream, line));

    std::vector<std::string> tokens;
    std::stringstream ss(line);
    std::string buf;
    while (std::getline(ss, buf, ':')) {
      tokens.push_back(buf);
    }
    ASSERT_EQ(tokens.size(), 3);

    const auto cgPath = tokens[2];
    const auto pos = cgPath.rfind('/');
    ASSERT_NE(pos, std::string::npos);

    const auto groupPath = cgPath.substr(0, pos + 1);
    const auto expectedName = cgPath.substr(pos + 1);

    // A dummy context id, not root's
    uint64_t dummyCtxId = tkm::getContextId(getpid());

    std::string ctxName = tkm::getGRPContextName(groupPath, dummyCtxId, getpid());
    EXPECT_STRCASEEQ(ctxName.c_str(), expectedName.c_str());
  }
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
