/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     DataSource Class
 * @details   Base class for modules providing data to collectors
 *-
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Helpers.h"
#include "IDataSource.h"
#include "QueueModule.h"

namespace tkm::monitor
{

// Create a data message with the current timestamps
auto makeData(tkm::msg::monitor::Data_What what, const google::protobuf::Message &payload)
    -> tkm::msg::monitor::Data;

class DataSource : public IDataSource, public QueueModule<IDataSource::Request>
{
public:
  using Request = IDataSource::Request;

  auto pushRequest(const Request &request) -> int final
  {
    return QueueModule::pushRequest(request);
  }
  auto getExports() -> const std::vector<Export> & override { return m_exports; }

  // Request a data update on the event loop
  auto update() -> bool override
  {
    return pushRequest({.action = tkm::strings::UpdateStats, .collector = nullptr});
  }

protected:
  explicit DataSource(const std::string &name,
                      const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                      UpdateLane lane,
                      std::vector<Export> exports);

  auto requestHandler(const Request &request) -> bool override;
  virtual auto updateStats() -> bool { return true; }
  virtual auto collectAndSend(const std::shared_ptr<ICollector> & /*unused*/) -> bool
  {
    return false;
  }

private:
  std::vector<Export> m_exports;
};

// Data source with a single message as state
template <class Message>
class MessageSource : public DataSource
{
public:
  auto getData() -> const Message & { return m_data; }

protected:
  explicit MessageSource(const std::string &name,
                         const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                         UpdateLane lane,
                         tkm::msg::collector::Request_Type requestType,
                         tkm::msg::monitor::SessionInfo_DataSource sessionSource,
                         tkm::msg::monitor::Data_What what)
  : DataSource(name,
               eventLoop,
               lane,
               {{requestType, tkm::strings::CollectAndSend, lane, sessionSource}})
  , m_what(what)
  {
  }

  auto collectAndSend(const std::shared_ptr<ICollector> &collector) -> bool final
  {
    collector->sendData(makeData(m_what, m_data));
    return true;
  }

protected:
  Message m_data;

private:
  tkm::msg::monitor::Data_What m_what;
};

} // namespace tkm::monitor
