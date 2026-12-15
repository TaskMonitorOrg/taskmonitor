/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SystemLogger Class
 * @details   Receive log entries from applications and send them to collectors
 *-
 */

#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <utility>
#include <taskmonitor/taskmonitor.h>

#include "DataSource.h"
#include "Options.h"
#include "Pollable.h"
#include "ProcRegistry.h"

namespace tkm::monitor
{

// The logger clients (see tkm::Logger in libtaskmonitor) connect to a datagram socket and send one
// LogEntry in each datagram. There is no connection to accept for datagram sockets, the entries
// from all clients are received on the server socket.
class SystemLogger final : public bswi::event::Pollable,
                           public DataSource,
                           public std::enable_shared_from_this<SystemLogger>
{
public:
  // Throws if the socket cannot be created
  explicit SystemLogger(const std::shared_ptr<Options> &options,
                        const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                        const std::shared_ptr<ProcRegistry> &procRegistry);
  ~SystemLogger() final;

  void setEventSource(bool enabled = true) final;

private:
  auto updateStats() -> bool final;
  auto collectAndSend(const std::shared_ptr<ICollector> &collector) -> bool final;
  auto readEntries() -> bool;
  void addEntry(std::string_view data, int pid);
  auto resolvePid(int senderPid, uint32_t cpid) -> int;
  auto getPidNamespace(int pid) -> std::optional<std::pair<dev_t, ino_t>>;
  auto getContextId(int pid) -> uint64_t;

private:
  std::shared_ptr<ProcRegistry> m_procRegistry = nullptr;
  std::string m_socketPath;
  std::unique_ptr<char[]> m_datagram;
  tkm::msg::logger::LogPackage m_buffer;   // received since the last update
  tkm::msg::monitor::LogPackage m_package; // sent to collectors
  std::map<int, uint64_t> m_contextIds;    // resolved since the last update
  std::map<std::pair<int, uint32_t>, int> m_resolvedPids;              // (sender, cpid) -> pid
  std::map<int, std::optional<std::pair<dev_t, ino_t>>> m_namespaces; // pid -> PID namespace
  size_t m_bufferSize = 0;
  size_t m_droppedCount = 0;
};

} // namespace tkm::monitor
