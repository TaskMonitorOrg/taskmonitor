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

#include "Utf8.h"

namespace tkm::logadapter
{

// Returns the size of the first character or 0 if is not valid
static auto getCharSize(std::string_view text) -> size_t
{
  const auto byteAt = [text](size_t i) { return static_cast<unsigned char>(text[i]); };
  const unsigned first = byteAt(0);
  size_t size = 0;
  unsigned minSecond = 0x80;
  unsigned maxSecond = 0xBF;

  if (first < 0x80) {
    return 1;
  }
  if ((first >= 0xC2) && (first <= 0xDF)) {
    size = 2;
  } else if ((first & 0xF0U) == 0xE0) {
    size = 3;
    minSecond = (first == 0xE0) ? 0xA0 : minSecond; // overlong encoding
    maxSecond = (first == 0xED) ? 0x9F : maxSecond; // surrogates
  } else if ((first >= 0xF0) && (first <= 0xF4)) {
    size = 4;
    minSecond = (first == 0xF0) ? 0x90 : minSecond; // overlong encoding
    maxSecond = (first == 0xF4) ? 0x8F : maxSecond; // larger than U+10FFFF
  }

  if ((size == 0) || (text.size() < size) || (byteAt(1) < minSecond) || (byteAt(1) > maxSecond)) {
    return 0;
  }
  for (size_t i = 2; i < size; i++) {
    if ((byteAt(i) & 0xC0U) != 0x80) {
      return 0;
    }
  }
  return size;
}

auto toValidUtf8(std::string_view text) -> std::string
{
  std::string result;
  result.reserve(text.size());

  while (!text.empty()) {
    const auto size = getCharSize(text);
    if (size == 0) {
      result += '?';
      text.remove_prefix(1);
    } else {
      result += text.substr(0, size);
      text.remove_prefix(size);
    }
  }
  return result;
}

} // namespace tkm::logadapter
