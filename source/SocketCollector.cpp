/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SocketCollector Class
 * @details   Collector connected via TCP or UNIX domain socket
 *-
 */

#include "SocketCollector.h"
#include "Logger.h"

#include <cstdio>
#include <random>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

namespace tkm::monitor
{

// Number of consecutive wake-ups accepted without receiving a complete message while we have data
constexpr unsigned MaxIncompleteReads = 16;

SocketCollector::SocketCollector(int fd,
                                 ICollector::Type type,
                                 const std::shared_ptr<Options> &options,
                                 const std::shared_ptr<StateManager> &stateManager,
                                 const std::shared_ptr<DataSourceRegistry> &dataSources)
: ICollector(type == ICollector::Type::TCP ? "TCPCollector" : "UDSCollector", type, fd)
, m_options(options)
, m_stateManager(stateManager)
, m_dataSources(dataSources)
{
  lateSetup([this]() -> bool { return readRequests(); },
            fd,
            bswi::event::IPollable::Events::Level,
            bswi::event::IEventSource::Priority::Normal);

  setFinalize([this]() -> void {
    logInfo() << "Ended connection with collector: " << getFD();
    if (const auto registry = m_dataSources.lock()) {
      registry->stopCollecting(shared_from_this());
    }
    if (const auto manager = m_stateManager.lock()) {
      manager->pushRequest(
          {.action = StateManager::Action::RemoveCollector, .collector = shared_from_this()});
    }
  });
}

SocketCollector::~SocketCollector()
{
  logDebug() << getName() << " " << getFD() << " destructed";
}

auto SocketCollector::readRequests() -> bool
{
  bool received = false;

  while (true) {
    tkm::msg::Envelope envelope;
    tkm::msg::collector::Request request;

    switch (readEnvelope(envelope)) {
    case IAsyncEnvelope::Status::Ok:
      break;
    case IAsyncEnvelope::Status::Again:
      return received || checkConnection();
    case IAsyncEnvelope::Status::EndOfFile:
      logDebug() << "Collector read end of file";
      return false;
    default:
      logDebug() << "Collector read error";
      return false;
    }

    received = true;
    m_incompleteReads = 0;

    if ((envelope.origin() != msg::Envelope_Recipient_Collector) ||
        !envelope.mesg().UnpackTo(&request)) {
      logWarn() << "Invalid message from collector " << getFD();
      return false;
    }
    if (!handleRequest(request) || !flushPending()) {
      return false;
    }
  }
}

// We are notified but the reader cannot provide a message. If the peer closed the connection after
// a partial message or the message cannot be accepted we will be notified forever.
auto SocketCollector::checkConnection() -> bool
{
  char byte;
  const auto count = ::recv(getFD(), &byte, sizeof(byte), MSG_PEEK | MSG_DONTWAIT);

  if (count == 0) {
    logDebug() << "Collector closed connection with incomplete message";
    return false;
  }
  if (count > 0) {
    if (++m_incompleteReads >= MaxIncompleteReads) {
      logWarn() << "Cannot read message from collector " << getFD();
      return false;
    }
  } else {
    m_incompleteReads = 0;
  }

  return true;
}

auto SocketCollector::handleRequest(const tkm::msg::collector::Request &request) -> bool
{
  const auto type = request.type();
  const auto dataSources = m_dataSources.lock();
  if (dataSources == nullptr) {
    return false;
  }

  switch (type) {
  case tkm::msg::collector::Request_Type_CreateSession:
    // The collector has to start the new session
    dataSources->stopCollecting(shared_from_this());
    return createSession();
  case tkm::msg::collector::Request_Type_StartCollecting:
    return startCollecting(request);
  case tkm::msg::collector::Request_Type_StopCollecting:
    logInfo() << "Stop sending data to collector: " << getFD();
    dataSources->stopCollecting(shared_from_this());
    return true;
  case tkm::msg::collector::Request_Type_KeepAlive:
    setLastUpdateTime(std::chrono::steady_clock::now());
    return true;
  case tkm::msg::collector::Request_Type_GetStartupData:
    if (getType() == ICollector::Type::UDS) {
      logDebug() << "Startup data not supported for UDS collectors";
      return false;
    }
    return dataSources->requestStartupData(shared_from_this());
  default:
    logWarn() << "Unknown request type " << type << " from collector " << getFD();
    return false;
  }
}

// The collector selects the source types it receives with the DataSources message in the request
// data. The source types are taken from the session info.
auto SocketCollector::startCollecting(const tkm::msg::collector::Request &request) -> bool
{
  if (getSessionInfo().hash().empty()) {
    logWarn() << "Collector " << getFD() << " requested to start without a session";
    return false;
  }

  tkm::msg::collector::DataSources requested;
  if (!request.data().UnpackTo(&requested)) {
    logWarn() << "Collector " << getFD() << " requested to start without the data sources";
    return false;
  }

  DataSourceRegistry::SourceTypes sources;
  std::string names;
  for (const auto value : requested.sources()) {
    if (!tkm::msg::types::DataSourceType_IsValid(value)) {
      logWarn() << "Collector " << getFD() << " requested unknown data source " << value;
      continue;
    }
    const auto type = static_cast<tkm::msg::types::DataSourceType>(value);
    if (sources.insert(type).second) {
      names += (names.empty() ? "" : ", ") + tkm::msg::types::DataSourceType_Name(type);
    }
  }
  if (sources.empty()) {
    logWarn() << "Collector " << getFD() << " requested to start with no data source";
    return false;
  }

  logInfo() << "Start sending data to collector: " << getFD() << " sources: " << names;
  if (const auto dataSources = m_dataSources.lock()) {
    dataSources->startCollecting(shared_from_this(), sources);
  }
  return true;
}

auto SocketCollector::createSession() -> bool
{
  tkm::msg::Envelope envelope;
  tkm::msg::monitor::Message message;
  auto &session = getSessionInfo();

  // The session hash is created from the collector id and a random number
  char randData[16] = {0};
  snprintf(randData, sizeof(randData), "%0X", std::random_device{}());
  const auto idContent = getDescriptor().id() + randData;

  getDescriptor().set_id(std::to_string(tkm::jnkHsh(idContent.c_str())));
  logInfo() << "Session hash content: " << idContent << " jenkinsHash: " << getDescriptor().id();

  session.set_libtkm_version(TKMLIB_VERSION);
  session.set_hash(getDescriptor().id());
  session.set_core_count(static_cast<uint32_t>(sysconf(_SC_NPROCESSORS_ONLN)));
  session.set_keep_alive_interval(
      std::stoul(m_options->getFor(Options::Key::CollectorInactiveTimeout)));
  if (const auto dataSources = m_dataSources.lock()) {
    dataSources->setSessionSources(session);
  }
  setLastUpdateTime(std::chrono::steady_clock::now()); // the keep alive interval starts now

  message.set_type(tkm::msg::monitor::Message::Type::Message_Type_SetSession);
  message.mutable_payload()->PackFrom(session);

  envelope.mutable_mesg()->PackFrom(message);
  envelope.set_target(tkm::msg::Envelope_Recipient_Collector);
  envelope.set_origin(tkm::msg::Envelope_Recipient_Monitor);

  logInfo() << "Send session id: " << session.hash() << " to collector: " << getFD();
  return writeEnvelope(envelope);
}

} // namespace tkm::monitor
