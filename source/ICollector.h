/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ICollector Class
 * @details   Collector Interface
 *-
 */

#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <sys/socket.h>
#include <taskmonitor/taskmonitor.h>
#include <unistd.h>

#include "Logger.h"
#include "Pollable.h"

namespace tkm::monitor
{

class ICollector : public bswi::event::Pollable
{
public:
  enum class Type { TCP, UDS };

  explicit ICollector(const std::string &name, ICollector::Type type, int fd)
  : Pollable(name, fd)
  , m_type(type)
  , m_reader(std::make_unique<tkm::EnvelopeReader>(fd))
  , m_writer(std::make_unique<tkm::EnvelopeWriter>(fd))
  {
    setLastUpdateTime(std::chrono::steady_clock::now());
  }
  ICollector(ICollector const &) = delete;
  auto operator=(ICollector const &) -> ICollector & = delete;
  ICollector(ICollector &&) = delete;
  auto operator=(ICollector &&) -> ICollector & = delete;

  ~ICollector() override { disconnect(); }

  void disconnect()
  {
    if (m_fd > 0) {
      ::close(m_fd);
      m_fd = -1;
    }
  }

  virtual auto readEnvelope(tkm::msg::Envelope &envelope) -> IAsyncEnvelope::Status
  {
    return m_reader->next(envelope);
  }

  virtual auto writeEnvelope(const tkm::msg::Envelope &envelope) -> bool
  {
    return (m_writer->send(envelope) == IAsyncEnvelope::Status::Ok) && m_writer->flush();
  }

  // Add data to the write buffer. The buffer is sent on flush or when is full.
  void queueData(const tkm::msg::monitor::Data &data)
  {
    tkm::msg::Envelope envelope;
    tkm::msg::monitor::Message message;

    message.set_type(tkm::msg::monitor::Message_Type_Data);
    message.mutable_payload()->PackFrom(data);
    envelope.mutable_mesg()->PackFrom(message);
    envelope.set_target(tkm::msg::Envelope_Recipient_Collector);
    envelope.set_origin(tkm::msg::Envelope_Recipient_Monitor);

    if (envelope.ByteSizeLong() > tkm::GAsyncBufferSize - sizeof(uint64_t)) {
      logError() << "Data too large for collector " << getFD() << " what=" << data.what();
      return;
    }
    if (m_writer->send(envelope) != IAsyncEnvelope::Status::Ok) {
      abortConnection();
    }
  }

  void flush()
  {
    if (!m_writer->flush()) {
      abortConnection();
    }
  }

  void sendData(const tkm::msg::monitor::Data &data)
  {
    queueData(data);
    flush();
  }

  auto getDescriptor() -> tkm::msg::collector::Descriptor & { return m_descriptor; }
  auto getSessionInfo() -> tkm::msg::monitor::SessionInfo & { return m_sessionInfo; }
  auto getFD() -> int { return m_fd; }
  auto getType() -> ICollector::Type { return m_type; }

  void setLastUpdateTime(std::chrono::time_point<std::chrono::steady_clock> newTime)
  {
    m_lastUpdateTime = newTime;
  }
  auto getLastUpdateTime() -> std::chrono::time_point<std::chrono::steady_clock>
  {
    return m_lastUpdateTime;
  }

private:
  // After a failed write the stream can contain a partial message so we cannot continue to use it.
  // The event loop will see the end of file and will remove the collector.
  void abortConnection()
  {
    logWarn() << "Fail to write to collector " << getFD() << ". Abort connection";
    ::shutdown(m_fd, SHUT_RDWR);
  }

private:
  std::chrono::time_point<std::chrono::steady_clock> m_lastUpdateTime{};
  ICollector::Type m_type;

protected:
  std::unique_ptr<tkm::EnvelopeReader> m_reader = nullptr;
  std::unique_ptr<tkm::EnvelopeWriter> m_writer = nullptr;
  tkm::msg::collector::Descriptor m_descriptor{};
  tkm::msg::monitor::SessionInfo m_sessionInfo{};
};

} // namespace tkm::monitor
