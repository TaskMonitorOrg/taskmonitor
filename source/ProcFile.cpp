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

#include "ProcFile.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <utility>

namespace tkm::monitor
{

constexpr size_t MinBufferSize = 4096;
constexpr std::string_view Blanks = " \t\n\v\f\r";

static auto readAll(int fd, std::string &buffer) -> std::optional<std::string_view>
{
  size_t length = 0;

  if (buffer.size() < MinBufferSize) {
    buffer.resize(MinBufferSize);
  }

  while (true) {
    const auto count =
        ::pread(fd, buffer.data() + length, buffer.size() - length, static_cast<off_t>(length));

    if (count == 0) {
      return std::string_view(buffer.data(), length);
    }
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      return std::nullopt;
    }

    length += static_cast<size_t>(count);
    if (length == buffer.size()) {
      buffer.resize(buffer.size() * 2);
    }
  }
}

auto readFile(const std::string &path, std::string &buffer) -> std::optional<std::string_view>
{
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    return std::nullopt;
  }

  const auto content = readAll(fd, buffer);
  const auto savedErrno = errno;
  ::close(fd);
  errno = savedErrno;

  return content;
}

ProcFile::ProcFile(std::string path)
: m_path(std::move(path))
{
}

ProcFile::~ProcFile()
{
  close();
}

void ProcFile::close()
{
  if (m_fd >= 0) {
    ::close(m_fd);
    m_fd = -1;
  }
}

auto ProcFile::read() -> std::string_view
{
  if (m_fd < 0) {
    m_fd = ::open(m_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (m_fd < 0) {
      throw std::runtime_error("Fail to open " + m_path + " file: " + ::strerror(errno));
    }
  }

  const auto content = readAll(m_fd, m_buffer);
  if (!content.has_value()) {
    const std::string reason = ::strerror(errno);
    close(); // open again on next read
    throw std::runtime_error("Fail to read " + m_path + " file: " + reason);
  }

  return *content;
}

auto nextLine(std::string_view &text) -> std::string_view
{
  const auto end = text.find('\n');
  const auto line = text.substr(0, end);

  text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

  return line;
}

auto nextToken(std::string_view &text) -> std::string_view
{
  text.remove_prefix(std::min(text.find_first_not_of(Blanks), text.size()));

  const auto token = text.substr(0, text.find_first_of(Blanks));
  text.remove_prefix(token.size());

  return token;
}

} // namespace tkm::monitor
