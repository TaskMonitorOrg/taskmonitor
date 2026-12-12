/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2024
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     JobControl Class
 * @details   Manage external processes STOP/CONTINUE signals
 *-
 */

#include <csignal>
#include <sstream>
#include <string>
#include <vector>

#include "JobControl.h"
#include "Logger.h"
#include "Timer.h"

namespace tkm::monitor
{

static const std::string InterfaceName{"org.tkm.taskmonitor.jobcontrol"};

// Add the process names from a space separated list
static void addNames(const std::string &entries, std::set<std::string> &names)
{
  std::stringstream stream(entries);
  std::string name;

  while (stream >> name) {
    names.insert(name);
  }
}

JobControl::JobControl(const std::shared_ptr<Options> &options,
                       const std::shared_ptr<bswi::event::IEventLoop> &eventLoop,
                       const std::shared_ptr<ProcRegistry> &procRegistry)
: QueueModule("JobControl", eventLoop)
, m_options(options)
, m_procRegistry(procRegistry)
{
}

auto JobControl::requestHandler(const Request &request) -> bool
{
  switch (request.action) {
  case Action::Connect:
    return resetConnection();
  case Action::Cleanup:
    return triggerCleanup();
  case Action::RegisterSignal:
    return registerForGroupSignal();
  case Action::Trigger: {
    bool status = false;
    try {
      status = triggerGroup(request.arg);
    } catch (...) {
      m_inProgress = false;
      throw;
    }
    if (!status) {
      m_inProgress = false;
    } else if (m_sdbusObject != nullptr) {
      m_sdbusObject->emitSignal("triggered").onInterface(InterfaceName).withArguments(request.arg);
    }
    return status;
  }
  default:
    break;
  }

  logError() << "Unknown action request";
  return false;
}

auto JobControl::requestTrigger(const std::string &groupName) -> bool
{
  if (m_inProgress.exchange(true)) {
    logWarn() << "Trigger jobcontrol for group: " << groupName << " while in progress";
    return false;
  }
  pushRequest({.action = Action::Trigger, .arg = groupName});
  return true;
}

auto JobControl::resetConnection() -> bool
{
  // Reset any existing connection
  m_sdbusObject.reset();
  m_sdbusConnection.reset();

  m_sdbusConnection = sdbus::createSessionBusConnection();
  m_sdbusConnection->requestName(sdbus::ServiceName{"org.tkm.taskmonitor"});

  m_sdbusObject = sdbus::createObject(*m_sdbusConnection,
                                      sdbus::ObjectPath{"/org/tkm/taskmonitor/jobcontrol"});
  m_sdbusObject
      ->addVTable(sdbus::registerMethod("trigger").implementedAs(
                      [this](const std::string &groupName) { return requestTrigger(groupName); }),
                  sdbus::registerSignal("triggered").withParameters<std::string>())
      .forInterface(InterfaceName);

  m_sdbusConnection->enterEventLoopAsync();
  logInfo() << "JobControl server registered";

  const auto signalGroupName = m_options->getFor(Options::Key::JCTriggerGroupOnSignal);
  if (!signalGroupName.empty() && (signalGroupName != "none")) {
    logDebug() << "JobControl group on signal configured. Request registration";
    pushRequest({.action = Action::RegisterSignal, .arg = ""});
  }

  return true;
}

void JobControl::sendSignal(const ProcessNames &names, int signum, bool stoppedOnly)
{
  for (const auto &[pid, entry] : m_procRegistry->getProcList()) {
    if ((names.count(entry->getName()) > 0) && (!stoppedOnly || entry->isStopped())) {
      logDebug() << "JobControl send signal " << signum << " to process: " << entry->getName()
                 << " with PID:" << pid;
      ::kill(pid, signum);
    }
  }
}

auto JobControl::triggerGroup(const std::string &groupName) -> bool
{
  if (!m_options->hasConfigFile()) {
    return false;
  }

  ProcessNames names;
  std::string groupTimeout;
  for (const auto &prop : m_options->getConfigFile()->getProperties("jobcontrol", -1)) {
    if (prop.key == groupName + ".Entries") {
      addNames(prop.value, names);
    } else if (prop.key == groupName + ".Timeout") {
      groupTimeout = prop.value;
    }
  }

  if (names.empty()) {
    logWarn() << "Jobcontrol group entries empty for group: " << groupName;
    return false;
  }

  uint64_t timeoutUs = std::stoul(m_options->getFor(Options::Key::JCDefaultSuspendTimeout));
  if (!groupTimeout.empty()) {
    try {
      const auto interval = std::stoul(groupTimeout);
      if (interval >= 100000) {
        timeoutUs = interval;
      }
    } catch (...) {
      logError() << "Invalid timeout for jobcontrol group: " << groupName << ". Using default";
    }
  }
  logDebug() << "Jobcontrol triggered for group: " << groupName << " timeout:" << timeoutUs;

  // Create and start the resume timer
  const auto resumeTimer =
      std::make_shared<bswi::event::Timer>("JobControl", [self = weak_from_this(), names]() {
        if (const auto jobControl = self.lock()) {
          jobControl->sendSignal(names, SIGCONT);
          jobControl->m_inProgress = false;
        }
        return false;
      });
  resumeTimer->start(timeoutUs, false);
  m_eventLoop->addSource(resumeTimer, bswi::event::IEventSource::Priority::Normal);

  // The last update can be old if the data sources update is suspended
  m_procRegistry->refreshProcessList();
  sendSignal(names, SIGSTOP);

  return true;
}

auto JobControl::triggerCleanup() -> bool
{
  if (!m_options->hasConfigFile()) {
    return true;
  }
  logDebug() << "JobControl cleanup action";

  // Resume the processes left stopped by a previous instance
  const std::string suffix = ".Entries";
  ProcessNames names;
  for (const auto &prop : m_options->getConfigFile()->getProperties("jobcontrol", -1)) {
    if ((prop.key.size() > suffix.size()) &&
        (prop.key.compare(prop.key.size() - suffix.size(), suffix.size(), suffix) == 0)) {
      addNames(prop.value, names);
    }
  }
  sendSignal(names, SIGCONT, true);

  return true;
}

auto JobControl::registerForGroupSignal() -> bool
{
  const auto signalDestination =
      sdbus::ServiceName{m_options->getFor(Options::Key::JCSignalDestination)};
  const auto signalPath = sdbus::ObjectPath{m_options->getFor(Options::Key::JCSignalPath)};
  const auto signalInterface =
      sdbus::InterfaceName{m_options->getFor(Options::Key::JCSignalInterface)};
  const auto signalName = sdbus::SignalName{m_options->getFor(Options::Key::JCSignalEventName)};
  const auto groupName = m_options->getFor(Options::Key::JCTriggerGroupOnSignal);

  for (const std::string &value : std::vector<std::string>{
           groupName, signalDestination, signalPath, signalInterface, signalName}) {
    if (value.empty() || (value == "none")) {
      logWarn() << "Invalid JobControl signal configuration";
      return true;
    }
  }

  logDebug() << "JobControl register on dest: " << signalDestination << " path: " << signalPath
             << " interface: " << signalInterface << " name: " << signalName;

  m_sdbusSignalProxy = sdbus::createProxy(signalDestination, signalPath);
  m_sdbusSignalProxy->registerSignalHandler(
      signalInterface, signalName, [this, groupName](const sdbus::Signal & /*unused*/) {
        requestTrigger(groupName);
      });

  return true;
}

} // namespace tkm::monitor
