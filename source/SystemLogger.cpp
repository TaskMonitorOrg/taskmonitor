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

#include "SystemLogger.h"
#include "Helpers.h"
#include "Logger.h"

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

namespace tkm::monitor
{

// Limit the entries processed at once to allow other sources to run
constexpr size_t MaxEntriesBatch = 256;
// Larger than the default maximum size for a datagram (see net.core.wmem_max)
constexpr size_t MaxDatagramSize = 262144;
// The entries from one lane interval have to fit in one message. Reserve space for the headers.
constexpr size_t MaxPackageSize = tkm::GAsyncMaxEnvelopeSize - 1024;
// Tag and length of an entry in package
constexpr size_t EntryHeaderSize = 8;

SystemLogger::SystemLogger(const std::shared_ptr<Options> &options,
                           const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                           const std::shared_ptr<ProcRegistry> &procRegistry)
: Pollable("SystemLogger", -1)
, DataSource("SystemLogger",
             eventLoop,
             UpdateLane::Fast,
             {{tkm::strings::CollectAndSend,
               UpdateLane::Fast,
               tkm::msg::monitor::SessionInfo_DataSource_LogPackage}})
, m_procRegistry(procRegistry)
, m_socketPath(options->getFor(Options::Key::RuntimeDirectory) + "/logger.sock")
, m_datagram(new char[MaxDatagramSize]) // not initialized, the memory is committed when used
{
  const int fd = tkm::createUnixSocket(m_socketPath, SOCK_DGRAM);

  // Receive the PID of the sender as seen from our PID namespace
  const int enable = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_PASSCRED, &enable, sizeof(enable)) == -1) {
    logWarn() << "Fail to enable credentials on logger socket. Error: " << ::strerror(errno);
  }

  lateSetup([this]() -> bool { return readEntries(); },
            fd,
            bswi::event::IPollable::Events::Level,
            bswi::event::IEventSource::Priority::Normal);
  setFinalize([]() -> void { logInfo() << "SystemLogger event source removed"; });

  logInfo() << "SystemLogger listening on " << m_socketPath;
}

SystemLogger::~SystemLogger()
{
  ::close(m_fd);
  ::unlink(m_socketPath.c_str());
}

void SystemLogger::setEventSource(bool enabled)
{
  if (enabled) {
    m_eventLoop->addSource(shared_from_this(), bswi::event::IEventSource::Priority::Normal);
  } else {
    m_eventLoop->removeSource(shared_from_this());
  }
  DataSource::setEventSource(enabled);
}

auto SystemLogger::readEntries() -> bool
{
  // There is space only for credentials, so the kernel drops any file descriptor sent by clients
  alignas(struct cmsghdr) char control[CMSG_SPACE(sizeof(struct ucred))];

  for (size_t i = 0; i < MaxEntriesBatch; i++) {
    struct iovec iov{};
    iov.iov_base = m_datagram.get();
    iov.iov_len = MaxDatagramSize;

    struct msghdr msg{};
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control;
    msg.msg_controllen = sizeof(control);

    const auto count = ::recvmsg(m_fd, &msg, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      if (errno == EAGAIN) {
        return true;
      }
      logError() << "Logger socket receive error: " << ::strerror(errno);
      return false;
    }

    // No collector to receive the entries
    if (getCollectorCount() == 0) {
      continue;
    }

    if ((msg.msg_flags & MSG_TRUNC) != 0) {
      m_droppedCount++;
      continue;
    }

    int pid = 0;
    const auto *cmsg = CMSG_FIRSTHDR(&msg);
    if ((cmsg != nullptr) && (cmsg->cmsg_level == SOL_SOCKET) &&
        (cmsg->cmsg_type == SCM_CREDENTIALS)) {
      struct ucred credentials{};
      memcpy(&credentials, CMSG_DATA(cmsg), sizeof(credentials));
      pid = credentials.pid;
    }
    addEntry({m_datagram.get(), static_cast<size_t>(count)}, pid);
  }

  return true;
}

void SystemLogger::addEntry(std::string_view data, int pid)
{
  tkm::msg::logger::LogEntry entry;

  if (!entry.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
    m_droppedCount++;
    return;
  }

  // The clients set the entry CPID with the PID from their own namespace. Map it to our namespace
  // to use the same PID and context as in ProcInfo data. When the entry is forwarded by an adapter
  // (e.g. journald or syslog) this identifies the original process instead of the adapter.
  // If the process is not found we use the PID of the sender as seen from our namespace.
  if ((pid > 0) && (entry.cpid() > 0)) {
    pid = resolvePid(pid, entry.cpid());
  }
  if (pid > 0) {
    entry.set_pid(static_cast<uint32_t>(pid));
    entry.set_cid(getContextId(pid));
  }

  const auto entrySize = entry.ByteSizeLong() + EntryHeaderSize;
  if (m_bufferSize + entrySize > MaxPackageSize) {
    m_droppedCount++;
    return;
  }
  m_bufferSize += entrySize;
  *m_buffer.add_entry() = std::move(entry);
}

auto SystemLogger::resolvePid(int senderPid, uint32_t cpid) -> int
{
  const auto key = std::make_pair(senderPid, cpid);
  const auto it = m_resolvedPids.find(key);
  if (it != m_resolvedPids.end()) {
    return it->second;
  }

  // The NStgid values are unique only inside a PID namespace (e.g. each container has its own PID
  // 1), so the process has to be in the same PID namespace as the sender.
  int pid = senderPid;
  if (const auto senderNamespace = getPidNamespace(senderPid)) {
    for (const auto &[entryPid, entry] : m_procRegistry->getProcList()) {
      if ((entry->getNStgid() == cpid) && (getPidNamespace(entryPid) == senderNamespace)) {
        pid = entryPid;
        break;
      }
    }
  }
  m_resolvedPids[key] = pid;

  return pid;
}

auto SystemLogger::getPidNamespace(int pid) -> std::optional<std::pair<dev_t, ino_t>>
{
  const auto it = m_namespaces.find(pid);
  if (it != m_namespaces.end()) {
    return it->second;
  }

  // Requires the same permissions as ptrace to read, available when running as root
  std::optional<std::pair<dev_t, ino_t>> pidNamespace;
  struct stat info{};
  if (::stat(("/proc/" + std::to_string(pid) + "/ns/pid").c_str(), &info) == 0) {
    pidNamespace = std::make_pair(info.st_dev, info.st_ino);
  }
  m_namespaces[pid] = pidNamespace;

  return pidNamespace;
}

auto SystemLogger::getContextId(int pid) -> uint64_t
{
  const auto it = m_contextIds.find(pid);
  if (it != m_contextIds.end()) {
    return it->second;
  }

  uint64_t contextId = 0;
  if (const auto entry = m_procRegistry->getProcEntry(pid)) {
    contextId = entry->getData().ctx_id();
  } else if (::getuid() == 0) { // required for context identification, see ProcEntry
    contextId = tkm::getContextId(pid);
  }
  m_contextIds[pid] = contextId;

  return contextId;
}

auto SystemLogger::updateStats() -> bool
{
  m_package.Clear();
  m_package.mutable_pkg()->Swap(&m_buffer);
  m_bufferSize = 0;
  // The kernel can reuse the PIDs
  m_contextIds.clear();
  m_resolvedPids.clear();
  m_namespaces.clear();

  if (m_droppedCount > 0) {
    logWarn() << "Dropped " << m_droppedCount << " log entries. Invalid data or buffer full";
    m_droppedCount = 0;
  }

  return true;
}

auto SystemLogger::collectAndSend(const std::shared_ptr<ICollector> &collector) -> bool
{
  if (m_package.pkg().entry_size() > 0) {
    collector->sendData(makeData(tkm::msg::monitor::Data_What_LogPackage, m_package));
  }
  return true;
}

} // namespace tkm::monitor
