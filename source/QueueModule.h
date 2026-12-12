/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     QueueModule Class
 * @details   Base class for modules handling requests on the event loop
 *-
 */

#pragma once

#include <exception>
#include <memory>
#include <string>

#include "AsyncQueue.h"
#include "IEventLoop.h"
#include "Logger.h"

namespace tkm::monitor
{

template <class T>
class QueueModule
{
public:
  QueueModule(QueueModule const &) = delete;
  auto operator=(QueueModule const &) -> QueueModule & = delete;
  QueueModule(QueueModule &&) = delete;
  auto operator=(QueueModule &&) -> QueueModule & = delete;

  virtual void setEventSource(bool enabled = true)
  {
    if (enabled) {
      m_eventLoop->addSource(m_queue, bswi::event::IEventSource::Priority::Normal);
    } else {
      m_eventLoop->removeSource(m_queue);
    }
  }

  auto pushRequest(const T &request) -> int { return m_queue->push(request); }

protected:
  explicit QueueModule(const std::string &name,
                       const std::shared_ptr<bswi::event::IEventLoop> &eventLoop)
  : m_eventLoop(eventLoop)
  , m_queue(std::make_shared<bswi::event::AsyncQueue<T>>(name, [this, name](const T &request) {
    // If we return false the event loop will remove the queue and the module will be lost. A failed
    // request should not affect the next requests.
    try {
      if (!requestHandler(request)) {
        logWarn() << name << ": Request failed";
      }
    } catch (const std::exception &e) {
      logError() << name << ": Request failed. Exception: " << e.what();
    }
    return true;
  }))
  {
  }
  virtual ~QueueModule() { m_eventLoop->removeSource(m_queue); }

  virtual auto requestHandler(const T &request) -> bool = 0;

protected:
  std::shared_ptr<bswi::event::IEventLoop> m_eventLoop = nullptr;

private:
  std::shared_ptr<bswi::event::AsyncQueue<T>> m_queue = nullptr;
};

} // namespace tkm::monitor
