/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     PackageWriter Class
 * @details   Send envelopes to a collector without waiting
 *-
 */

#include "PackageWriter.h"

#include <algorithm>
#include <cerrno>
#include <google/protobuf/io/coded_stream.h>
#include <sys/socket.h>

namespace tkm::monitor
{

// Limit for the messages which cannot be skipped if the collector is not reading
constexpr size_t MaxPendingSize = 2 * tkm::GAsyncBufferSize;

auto PackageWriter::add(const tkm::msg::Envelope &envelope) -> bool
{
  const auto envelopeSize = envelope.ByteSizeLong();
  if (envelopeSize > tkm::GAsyncMaxEnvelopeSize) {
    return false;
  }

  // See the wire format in IAsyncEnvelope.h. The padding is set by resize.
  const auto begin = m_package.size();
  m_package.resize(begin + envelopeSize + tkm::GAsyncHeaderSize, '\0');
  auto *pos = google::protobuf::io::CodedOutputStream::WriteVarint32ToArray(
      static_cast<uint32_t>(envelopeSize), reinterpret_cast<uint8_t *>(&m_package[begin]));
  envelope.SerializeWithCachedSizesToArray(pos);
  m_messageEnds.push_back(m_package.size());

  return true;
}

auto PackageWriter::send(Mode mode) -> Status
{
  const auto status = sendPackage(mode);
  m_package.clear();
  m_messageEnds.clear();
  return status;
}

auto PackageWriter::sendPackage(Mode mode) -> Status
{
  if (!sendPending()) {
    return Status::Error;
  }
  if (!m_pending.empty()) {
    if (mode == Mode::Skip) {
      return Status::Skipped;
    }
    if (m_pending.size() + m_package.size() > MaxPendingSize) {
      return Status::Error;
    }
    m_pending += m_package;
    return Status::Ok;
  }

  size_t sent = 0;
  if (!transmit(m_package, sent)) {
    return Status::Error;
  }

  // A partially sent message has to be completed later, otherwise the stream is not valid
  auto end = m_package.size();
  if (mode == Mode::Skip) {
    const auto it = std::lower_bound(m_messageEnds.begin(), m_messageEnds.end(), sent);
    end = ((sent == 0) || (it == m_messageEnds.end())) ? sent : *it;
  }
  m_pending.assign(m_package, sent, end - sent);

  return (end == m_package.size()) ? Status::Ok : Status::Skipped;
}

auto PackageWriter::sendPending() -> bool
{
  size_t sent = 0;
  const auto status = transmit(m_pending, sent);
  m_pending.erase(0, sent);
  return status;
}

auto PackageWriter::transmit(std::string_view data, size_t &sent) -> bool
{
  while (sent < data.size()) {
    const auto count =
        ::send(m_fd, data.data() + sent, data.size() - sent, MSG_DONTWAIT | MSG_NOSIGNAL);
    if (count >= 0) {
      sent += static_cast<size_t>(count);
    } else if (errno == EAGAIN) {
      return true;
    } else if (errno != EINTR) {
      return false;
    }
  }
  return true;
}

} // namespace tkm::monitor
