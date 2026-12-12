/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Helper methods
 * @details   Verious helper methods
 *-
 */

#include "Helpers.h"
#include "Logger.h"
#include "ProcFile.h"

#include <taskmonitor/Helpers.h>
#include <taskmonitor/taskmonitor.h>
#ifdef WITH_LXC
#include <lxc/lxccontainer.h>
#endif

namespace tkm
{

static uint64_t pidOneCtxId = 0;

auto getContainerNameFromCgroup(std::string_view groupPath, std::string_view line) -> std::string
{
  // Line format: hierarchy-ID:controller-list:cgroup-path
  for (int i = 0; i < 2; i++) {
    const auto pos = line.find(':');
    if (pos == std::string_view::npos) {
      return "unknown";
    }
    line.remove_prefix(pos + 1);
  }

  // The name starts after the group path. The path can end with '/' or with a part of the name.
  if (line.substr(0, groupPath.size()) != groupPath) {
    return "unknown";
  }
  line.remove_prefix(groupPath.size());
  if (!line.empty() && (line.front() == '/')) {
    line.remove_prefix(1);
  }

  const auto name = line.substr(0, line.find('/'));
  return name.empty() ? "unknown" : std::string(name);
}

#ifdef WITH_LXC
static auto getContainerNameForContext(const std::string &contPath, uint64_t ctxId) -> std::string
{
  struct lxc_container **activeContainers = NULL;
  std::string contName{"unknown"};
  char **names = NULL;
  bool found = false;

  auto count = list_active_containers(contPath.c_str(), &names, &activeContainers);
  for (int i = 0; i < count && !found; i++) {
    struct lxc_container *container = activeContainers[i];
    const char *name = names[i];

    if (name == NULL || container == NULL) {
      continue;
    }

    if (container->is_running(container)) {
      auto pid = container->init_pid(container);
      if (getContextId(pid) == ctxId) {
        contName = std::string(name);
        found = true;
      }
    }
  }

  for (int i = 0; i < count; i++) {
    free(names[i]);
    lxc_container_put(activeContainers[i]);
  }
  free(names);
  free(activeContainers);

  return contName;
}
#endif

#ifdef WITH_CGROUPS_CONTEXT
static auto getContainerNameForProcess(std::string_view groupPath, uint64_t pId) -> std::string
{
  std::string buffer;
  auto content = monitor::readFile("/proc/" + std::to_string(pId) + "/cgroup", buffer);
  if (!content.has_value()) {
    logDebug() << "Cannot read cgroup file for PID " << pId; // process terminated
    return "unknown";
  }

  return getContainerNameFromCgroup(groupPath, monitor::nextLine(*content));
}
#endif

auto getLXCContextName(const std::string &contPath, uint64_t ctxId) -> std::string
{
  if (pidOneCtxId == 0) {
    pidOneCtxId = tkm::getContextId(1);
  }
  if (ctxId == pidOneCtxId) {
    return {"root"};
  }
#ifdef WITH_LXC
  return getContainerNameForContext(contPath, ctxId);
#else
  static_cast<void>(contPath); // UNUSED
  return {"unknown"};
#endif
}

auto getGRPContextName(const std::string &groupPath, uint64_t ctxId, uint64_t pId) -> std::string
{
  if (pidOneCtxId == 0) {
    pidOneCtxId = tkm::getContextId(1);
  }
  if (ctxId == pidOneCtxId) {
    return {"root"};
  }
#ifdef WITH_CGROUPS_CONTEXT
  return getContainerNameForProcess(groupPath, pId);
#else
  static_cast<void>(groupPath); // UNUSED
  static_cast<void>(pId);       // UNUSED
  return {"unknown"};
#endif
}

} // namespace tkm
