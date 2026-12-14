/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     GTestPackageWriter Class
 * @details   Unit tests for PackageWriter
 *-
 */

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <sys/socket.h>
#include <taskmonitor/taskmonitor.h>
#include <unistd.h>

#include "PackageWriter.h"

using namespace tkm::monitor;
using Mode = PackageWriter::Mode;
using Status = PackageWriter::Status;

class GTestPackageWriter : public ::testing::Test
{
protected:
  void SetUp() override
  {
    const int size = 16384;
    ASSERT_NE(socketpair(AF_UNIX, SOCK_STREAM, 0, m_sockets), -1);
    setsockopt(m_sockets[0], SOL_SOCKET, SO_SNDBUF, &size, sizeof(size));
    m_writer = std::make_unique<PackageWriter>(m_sockets[0]);
    m_reader = std::make_unique<tkm::EnvelopeReader>(m_sockets[1]);
  }
  void TearDown() override
  {
    ::close(m_sockets[0]);
    ::close(m_sockets[1]);
  }

  auto add(int id, size_t size) -> bool
  {
    tkm::msg::monitor::Status message;
    tkm::msg::Envelope envelope;
    message.set_request_id(std::to_string(id));
    message.set_reason(std::string(size, 'x'));
    envelope.mutable_mesg()->PackFrom(message);
    return m_writer->add(envelope);
  }

  // Returns the message id or -1 if there is no complete message
  auto read() -> int
  {
    tkm::msg::monitor::Status message;
    tkm::msg::Envelope envelope;
    const auto status = m_reader->next(envelope);
    EXPECT_NE(status, tkm::IAsyncEnvelope::Status::Error);
    if (status != tkm::IAsyncEnvelope::Status::Ok) {
      return -1;
    }
    EXPECT_TRUE(envelope.mesg().UnpackTo(&message));
    return std::stoi(message.request_id());
  }

protected:
  int m_sockets[2]{};
  std::unique_ptr<PackageWriter> m_writer = nullptr;
  std::unique_ptr<tkm::EnvelopeReader> m_reader = nullptr;
};

TEST_F(GTestPackageWriter, Send)
{
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok); // empty package
  EXPECT_TRUE(add(1, 0));
  EXPECT_TRUE(add(2, 1000));
  EXPECT_EQ(read(), -1);
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok);
  EXPECT_EQ(read(), 1);
  EXPECT_EQ(read(), 2);
  EXPECT_EQ(read(), -1);

  EXPECT_FALSE(add(3, tkm::GAsyncBufferSize));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok);
  EXPECT_EQ(read(), -1);
}

// One package with many messages. The stream is valid after the messages are skipped.
TEST_F(GTestPackageWriter, SkipMessages)
{
  for (int i = 0; i < 200; i++) {
    EXPECT_TRUE(add(i, 1000));
  }
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Skipped);

  // Nothing can be sent until the collector reads the data
  EXPECT_TRUE(add(1000, 0));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Skipped);

  int count = 0;
  for (int id = read(); id != -1; id = read()) {
    EXPECT_EQ(id, count++);
  }
  EXPECT_GT(count, 0);
  EXPECT_LT(count, 200);

  EXPECT_TRUE(add(2000, 0));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok);
  auto id = read();
  if (id == count) { // the last message was partially sent
    id = read();
  }
  EXPECT_EQ(id, 2000);
  EXPECT_EQ(read(), -1);
}

// A message larger than the socket buffer is completed later
TEST_F(GTestPackageWriter, PartialMessage)
{
  EXPECT_TRUE(add(1, 200000));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok);
  EXPECT_TRUE(add(2, 0));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Skipped);

  int id = -1;
  for (int i = 0; (i < 100) && (id == -1); i++) {
    id = read();
    EXPECT_TRUE(m_writer->sendPending());
  }
  EXPECT_EQ(id, 1);
  EXPECT_EQ(read(), -1);
}

TEST_F(GTestPackageWriter, KeepMessages)
{
  EXPECT_TRUE(add(1, 200000));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Ok);
  EXPECT_TRUE(add(2, 100));
  EXPECT_EQ(m_writer->send(Mode::Keep), Status::Ok);

  int expected = 1;
  for (int i = 0; (i < 100) && (expected < 3); i++) {
    if (read() == expected) {
      expected++;
    }
    EXPECT_TRUE(m_writer->sendPending());
  }
  EXPECT_EQ(expected, 3);

  // The pending data is limited
  auto status = Status::Ok;
  for (int i = 0; (i < 100) && (status == Status::Ok); i++) {
    EXPECT_TRUE(add(i, 100000));
    status = m_writer->send(Mode::Keep);
  }
  EXPECT_EQ(status, Status::Error);
}

TEST_F(GTestPackageWriter, ConnectionClosed)
{
  ::shutdown(m_sockets[1], SHUT_RDWR);
  EXPECT_TRUE(add(1, 0));
  EXPECT_EQ(m_writer->send(Mode::Skip), Status::Error);
}

auto main(int argc, char **argv) -> int
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
