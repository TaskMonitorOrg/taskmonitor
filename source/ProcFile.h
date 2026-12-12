/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ProcFile Class
 * @details   Read and tokenize procfs files
 *-
 */

#pragma once

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>

namespace tkm::monitor
{

// Read the content of a file using the provided buffer as storage. The returned view is valid until
// the buffer is modified. On error returns nullopt and errno is set.
auto readFile(const std::string &path, std::string &buffer) -> std::optional<std::string_view>;

// A file we read periodically. The descriptor is kept open between reads.
class ProcFile
{
public:
  explicit ProcFile(std::string path);
  ProcFile(ProcFile const &) = delete;
  auto operator=(ProcFile const &) -> ProcFile & = delete;
  ProcFile(ProcFile &&) = delete;
  auto operator=(ProcFile &&) -> ProcFile & = delete;
  ~ProcFile();

  // Returns the current content, valid until next read. Throws if the file cannot be read.
  auto read() -> std::string_view;

private:
  void close();

private:
  std::string m_path;
  std::string m_buffer;
  int m_fd = -1;
};

// Extract the next line or the next blank separated token. Returns an empty view if none available.
auto nextLine(std::string_view &text) -> std::string_view;
auto nextToken(std::string_view &text) -> std::string_view;

// Convert the leading digits of the token. Throws if the token does not start with a number.
template <class T>
auto toNumber(std::string_view token) -> T
{
  static_assert(std::is_integral_v<T>);
  const bool negative = !token.empty() && (token.front() == '-');
  const auto digits = token.substr(negative ? 1 : 0);
  uint64_t value = 0;
  size_t count = 0;

  while ((count < digits.size()) && (digits[count] >= '0') && (digits[count] <= '9')) {
    value = value * 10 + static_cast<uint64_t>(digits[count] - '0');
    count++;
  }
  if (count == 0) {
    throw std::runtime_error("Invalid number: '" + std::string(token) + "'");
  }

  return static_cast<T>(negative ? 0 - value : value);
}

template <class T>
auto nextNumber(std::string_view &text) -> T
{
  return toNumber<T>(nextToken(text));
}

// Set the message fields from lines with "key value" or "key: value" format
template <class Message>
using FieldSetters = std::unordered_map<std::string_view, void (Message::*)(uint64_t)>;

template <class Message>
void parseFields(std::string_view text, const FieldSetters<Message> &setters, Message &message)
{
  size_t remaining = setters.size();

  while (!text.empty() && (remaining > 0)) {
    auto line = nextLine(text);
    auto key = nextToken(line);

    if (!key.empty() && (key.back() == ':')) {
      key.remove_suffix(1);
    }

    const auto it = setters.find(key);
    if (it != setters.end()) {
      (message.*(it->second))(nextNumber<uint64_t>(line));
      remaining--;
    }
  }
}

} // namespace tkm::monitor
