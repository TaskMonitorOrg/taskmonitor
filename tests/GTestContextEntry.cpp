/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ContextEntry Class Unit Tets
 * @details   GTests for ContextEntry class
 *-
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <gtest/gtest.h>
#include <utility>

#include "../source/ContextEntry.h"

using namespace tkm::monitor;

class GTestContextEntry : public ::testing::Test
{
protected:
  GTestContextEntry() = default;
  ~GTestContextEntry() override;
};

GTestContextEntry::~GTestContextEntry() = default;

TEST_F(GTestContextEntry, CreateEntry)
{
  std::shared_ptr<ContextEntry> entry = nullptr;
  entry = std::make_shared<ContextEntry>(0xABABABAB, "TestEntry");

  EXPECT_EQ(entry->getContextId(), 0xABABABAB);
  EXPECT_STRCASEEQ(entry->getData().ctx_name().c_str(), "TestEntry");

  entry->resetData();
}

TEST_F(GTestContextEntry, ResetData)
{
  std::shared_ptr<ContextEntry> entry = nullptr;
  entry = std::make_shared<ContextEntry>(0xABABABAB, "TestEntry");

  tkm::msg::monitor::ContextInfoEntry data;

  data.set_total_cpu_time(10);
  data.set_total_cpu_percent(10);
  data.set_total_mem_rss(10);
  data.set_total_mem_pss(10);
  entry->setData(data);

  EXPECT_EQ(entry->getData().total_cpu_time(), 10);
  EXPECT_EQ(entry->getData().total_cpu_percent(), 10);
  EXPECT_EQ(entry->getData().total_mem_rss(), 10);
  EXPECT_EQ(entry->getData().total_mem_pss(), 10);
  entry->resetData();
  EXPECT_EQ(entry->getData().total_cpu_time(), 0);
  EXPECT_EQ(entry->getData().total_cpu_percent(), 0);
  EXPECT_EQ(entry->getData().total_mem_rss(), 0);
  EXPECT_EQ(entry->getData().total_mem_pss(), 0);
}

TEST_F(GTestContextEntry, GetShared)
{
  std::shared_ptr<ContextEntry> entry = nullptr;
  entry = std::make_shared<ContextEntry>(0xABABABAB, "TestEntry");

  std::shared_ptr<ContextEntry> shared = entry->getShared();
  EXPECT_EQ(entry.get(), shared.get());
}

TEST_F(GTestContextEntry, GetSetContextName)
{
  std::shared_ptr<ContextEntry> entry = nullptr;
  entry = std::make_shared<ContextEntry>(0xABABABAB, "TestEntry");

  EXPECT_STRCASEEQ(entry->getContextName().c_str(), "TestEntry");
  entry->setContextName("NewTestEntry");
  EXPECT_STRCASEEQ(entry->getContextName().c_str(), "NewTestEntry");
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
