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

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace tkm
{

using strings = struct StringList {
  constexpr static std::string_view UpdateStats = "UpdateStats";
  constexpr static std::string_view CollectAndSend = "CollectAndSend";
  constexpr static std::string_view UpdateProcessList = "UpdateProcessList";
  constexpr static std::string_view CollectAndSendProcAcct = "CollectAndSendProcAcct";
  constexpr static std::string_view CollectAndSendProcInfo = "CollectAndSendProcInfo";
  constexpr static std::string_view CollectAndSendContextInfo = "CollectAndSendContextInfo";
};

auto getLXCContextName(const std::string &contPath, uint64_t ctxId) -> std::string;
auto getGRPContextName(const std::string &groupPath, uint64_t ctxId, uint64_t pId) -> std::string;

// Create a non-blocking Unix socket bound to path. An existing socket is replaced and all users are
// allowed to connect. Throws if the socket cannot be created.
auto createUnixSocket(const std::string &path, int type) -> int;

// Extract the container name from a /proc/<pid>/cgroup line. Returns "unknown" if the cgroup is not
// under the group path.
auto getContainerNameFromCgroup(std::string_view groupPath, std::string_view line) -> std::string;

} // namespace tkm
