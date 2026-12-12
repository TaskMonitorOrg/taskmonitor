/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Client Class
 * @details   Dummy client
 *-
 */

#pragma once

#include "Options.h"
#include <atomic>
#include <mutex>
#include <string>
#include <taskmonitor/taskmonitor.h>

#include "../../bswinfra/source/Pollable.h"

using namespace bswi::event;

namespace tkm::monitor
{

class Client : public Pollable, public std::enable_shared_from_this<Client>
{
public:
  explicit Client(int fd);
  ~Client();

  auto readEnvelope(tkm::msg::Envelope &envelope) -> IAsyncEnvelope::Status
  {
    return m_reader->next(envelope);
  }

  bool writeEnvelope(const tkm::msg::Envelope &envelope)
  {
    if (m_writer->send(envelope) == IAsyncEnvelope::Status::Ok) {
      return m_writer->flush();
    }
    return true;
  }

  auto getShared() -> std::shared_ptr<Client> { return shared_from_this(); }
  // The envelopes are received on the event loop thread
  auto getLastEnvelope() -> tkm::msg::Envelope
  {
    std::scoped_lock lk(m_mutex);
    return m_envelope;
  }
  auto getEnvelopeCount() -> size_t { return m_envelopeCount; }
  void setEventSource(bool enabled = true);
  auto getFD(void) -> int { return m_fd; }

public:
  Client(Client const &) = delete;
  void operator=(Client const &) = delete;

private:
  std::unique_ptr<tkm::EnvelopeReader> m_reader = nullptr;
  std::unique_ptr<tkm::EnvelopeWriter> m_writer = nullptr;
  std::mutex m_mutex;
  tkm::msg::Envelope m_envelope{};
  std::atomic<size_t> m_envelopeCount = 0;
};

} // namespace tkm::monitor
