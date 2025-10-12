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

namespace tkm
{

using strings = struct StringList {
  constexpr static std::string_view UpdateStats = "UpdateStats";
  constexpr static std::string_view CollectAndSend = "CollectAndSend";
  constexpr static std::string_view CommitProcList = "CommitProcList";
  constexpr static std::string_view CommitContextList = "CommitContextList";
  constexpr static std::string_view CollectAndSendProcAcct = "CollectAndSendProcAcct";
  constexpr static std::string_view CollectAndSendProcInfo = "CollectAndSendProcInfo";
  constexpr static std::string_view CollectAndSendContextInfo = "CollectAndSendContextInfo";
  constexpr static std::string_view FastLane = "FastLane";
  constexpr static std::string_view PaceLane = "PaceLane";
  constexpr static std::string_view SlowLane = "SlowLane";
  constexpr static std::string_view AnyLane = "AnyLane";
};

auto getLXCContextName(const std::string &contPath, uint64_t ctxId) -> std::string;
auto getGRPContextName(const std::string &groupPath, uint64_t ctxId, uint64_t pId) -> std::string;

} // namespace tkm
