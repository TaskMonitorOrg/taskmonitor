/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     ContextEntry Class
 * @details   Represent per container statistics
 *-
 */

#pragma once

#include "IDataSource.h"
#include <taskmonitor/taskmonitor.h>

namespace tkm::monitor
{

class ContextEntry : public std::enable_shared_from_this<ContextEntry>
{
public:
  explicit ContextEntry(uint64_t id, const std::string &name);
  ContextEntry(ContextEntry const &) = delete;
  auto operator=(ContextEntry const &) -> ContextEntry & = delete;
  ContextEntry(ContextEntry &&) = delete;
  auto operator=(ContextEntry &&) -> ContextEntry & = delete;
  ~ContextEntry() = default;

public:
  auto getShared() -> std::shared_ptr<ContextEntry> { return shared_from_this(); }
  auto getData() -> tkm::msg::monitor::ContextInfoEntry & { return m_data; }
  void setData(tkm::msg::monitor::ContextInfoEntry &data) { m_data.CopyFrom(data); }
  auto getContextId() -> uint64_t { return m_data.ctx_id(); }
  auto getContextName() -> std::string { return m_data.ctx_name(); }
  void setContextName(const std::string &name) { m_data.set_ctx_name(name); }
  void resetData();

private:
  tkm::msg::monitor::ContextInfoEntry m_data;
};

} // namespace tkm::monitor
