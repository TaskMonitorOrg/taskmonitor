/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcAcct Class Unit Tets
 * @details   GTests for ProcAcct class
 *-
 */

#include <cstring>
#include <netlink/attr.h>
#include <netlink/genl/genl.h>
#include <netlink/msg.h>
#include <unistd.h>

#include "../tests/dummy/ModuleTest.h"
#include "ProcAcct.h"
#include "ProcRegistry.h"

using namespace tkm::monitor;

using Message = std::unique_ptr<struct nl_msg, decltype(&nlmsg_free)>;

// Create a message with the format used by kernel
static auto createMessage(int aggrType, const void *stats, int size, bool withPadding) -> Message
{
  Message msg(nlmsg_alloc_size(8192), &nlmsg_free);

  genlmsg_put(msg.get(), 0, 0, 20, 0, 0, TASKSTATS_CMD_NEW, TASKSTATS_GENL_VERSION);
  auto *aggr = nla_nest_start(msg.get(), aggrType);
  nla_put_u32(msg.get(), TASKSTATS_TYPE_PID, 42);
  if (withPadding) {
    nla_put(msg.get(), TASKSTATS_TYPE_NULL, 0, nullptr);
  }
  if (stats != nullptr) {
    nla_put(msg.get(), TASKSTATS_TYPE_STATS, size, stats);
  }
  nla_nest_end(msg.get(), aggr);

  return msg;
}

TEST(GTestProcAcctMessage, Parse)
{
  struct taskstats stats{};
  stats.ac_pid = 42;
  stats.cpu_count = 2;
  stats.cpu_run_virtual_total = 1;
  stats.cpu_delay_total = 6000000;
  stats.write_syscalls = 7;
  strcpy(stats.ac_comm, "test");

  for (const bool withPadding : {false, true}) {
    const auto msg =
        createMessage(TASKSTATS_TYPE_AGGR_PID, &stats, sizeof(stats), withPadding);
    const auto parsed = ProcAcct::parseMessage(msg.get());
    ASSERT_TRUE(parsed.has_value());

    tkm::msg::monitor::ProcAcct acct;
    ProcAcct::updateAcct(*parsed, acct);
    EXPECT_EQ(acct.ac_pid(), 42);
    EXPECT_EQ(acct.ac_comm(), "test");
    EXPECT_EQ(acct.cpu().cpu_delay_total(), 6000000);
    EXPECT_EQ(acct.cpu().cpu_delay_average(), 3);
    EXPECT_EQ(acct.cpu().cpu_run_virtual_total(), 1);
    EXPECT_EQ(acct.io().write_syscalls(), 7);
    EXPECT_EQ(acct.io().blkio_delay_average(), 0);
  }
}

TEST(GTestProcAcctMessage, ParseInvalid)
{
  struct taskstats stats{};
  stats.ac_pid = 42;
  stats.version = 8;

  // An older kernel sends a shorter structure
  auto parsed = ProcAcct::parseMessage(
      createMessage(TASKSTATS_TYPE_AGGR_TGID, &stats, sizeof(stats) / 2, false).get());
  ASSERT_TRUE(parsed.has_value());
  EXPECT_EQ(parsed->ac_pid, 42);
  EXPECT_EQ(parsed->version, 8);

  EXPECT_FALSE(
      ProcAcct::parseMessage(createMessage(TASKSTATS_TYPE_AGGR_PID, nullptr, 0, false).get())
          .has_value());
  EXPECT_FALSE(ProcAcct::parseMessage(
                   createMessage(TASKSTATS_TYPE_STATS, &stats, sizeof(stats), false).get())
                   .has_value());
}

class GTestProcAcct : public ModuleTest
{
protected:
  GTestProcAcct()
  : ModuleTest("assets/taskmonitor_var0.conf")
  {
  }
};

TEST_F(GTestProcAcct, RequestAccounting)
{
  if (getuid() != 0) {
    GTEST_SKIP() << "Need to be root to request accounting data";
  }

  auto procAcct = createModule<ProcAcct>(m_app->getOptions(), m_app->getEventLoop());
  auto registry = createModule<ProcRegistry>(m_app->getOptions(), m_app->getEventLoop(), procAcct);

  registry->addProcEntry(getpid());
  registry->setEventDriven(true); // only our process
  const auto entry = registry->getProcEntry(getpid());
  ASSERT_NE(entry, nullptr);

  // No request without collectors
  registry->update(IDataSource::UpdateLane::Slow);
  wait();
  EXPECT_EQ(entry->getAcct().ac_pid(), 0);

  if (!procAcct->requestTaskAcct(entry)) {
    GTEST_SKIP() << "Accounting data not available, root in a user namespace";
  }

  registry->setCollectorCount(1);
  registry->update(IDataSource::UpdateLane::Slow);
  EXPECT_TRUE(waitFor([&]() { return entry->getAcct().ac_pid() != 0; }));
  EXPECT_EQ(entry->getAcct().ac_pid(), getpid());
  EXPECT_EQ(entry->getAcct().ac_comm(), "GTestProcAcct");

  const auto acct =
      requestData<tkm::msg::monitor::ProcAcct>(*registry,
                                               tkm::msg::monitor::Data_What_ProcAcct,
                                               tkm::strings::CollectAndSendProcAcct);
  EXPECT_EQ(acct.ac_pid(), getpid());

}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
