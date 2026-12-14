/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     UTF-8 helpers
 * @details   Text validation for protobuf strings
 *-
 */

#pragma once

#include <string>
#include <string_view>

namespace tkm::logadapter
{

// The protobuf strings are valid only with UTF-8 text. Replace the invalid bytes with '?'.
auto toValidUtf8(std::string_view text) -> std::string;

} // namespace tkm::logadapter
