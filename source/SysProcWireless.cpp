/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     SysProcWireless Class
 * @details   Collect and report information from /proc/net/wireless
 *-
 */

#include "SysProcWireless.h"
#include "Application.h"
#include "IDataSource.h"

#include "Helpers.h"

namespace tkm::monitor
{

static auto doUpdateStats(const std::shared_ptr<SysProcWireless> &mgr) -> bool;
static auto doCollectAndSend(const std::shared_ptr<SysProcWireless> &mgr,
                             const IDataSource::Request &request) -> bool;

SysProcWireless::SysProcWireless(const std::shared_ptr<Options> &options)
: m_options(options)
{
  m_queue = std::make_shared<AsyncQueue<Request>>(
      "SysProcWireless",
      [this](const Request &request) -> bool { return requestHandler(request); });
}

auto SysProcWireless::pushRequest(Request &request) -> int
{
  return m_queue->push(request);
}

void SysProcWireless::setEventSource(bool enabled)
{
  if (enabled) {
    App()->addEventSource(m_queue);
  } else {
    App()->remEventSource(m_queue);
  }
}

auto SysProcWireless::update() -> bool
{
  if (getUpdatePending()) {
    return true;
  }

  IDataSource::Request request = {.action = tkm::strings::UpdateStats, .collector = nullptr};
  bool status = pushRequest(request);

  if (status) {
    setUpdatePending(true);
  }

  return status;
}

auto SysProcWireless::requestHandler(const Request &request) -> bool
{
  if (request.action == tkm::strings::UpdateStats) {
    const auto &result = doUpdateStats(getShared());
    setUpdatePending(false);
    return result;
  }
  if (request.action == tkm::strings::CollectAndSend) {
    return doCollectAndSend(getShared(), request);
  }

  logError() << "SysProcWireless: Unknown action request " << request.action;

  return false;
}

static auto doUpdateStats(const std::shared_ptr<SysProcWireless> &mgr) -> bool
{
  std::ifstream statStream{"/proc/net/wireless"};

  if (!statStream.is_open()) {
    throw std::runtime_error("Fail to open /proc/net/wireless file");
  }

  std::string line;
  auto lines = 0;
  while (std::getline(statStream, line)) {
    std::vector<std::string> tokens;
    std::stringstream ss(line);
    std::string buf;

    // skip header lines
    if (lines++ < 2) {
      continue;
    }

    while (ss >> buf) {
      tokens.push_back(buf);
    }

    if (tokens.size() < 11) {
      logError() << "Proc wireless file parse error";
      return false;
    }

    auto &name = tokens[0];
    if (!name.empty()) {
      name.pop_back();
    }

    auto updateWlanInterfaceEntry = [&tokens](const std::shared_ptr<WlanInterface> &entry) -> void {
      entry->getData().set_status(tokens[1]);

      if (tokens[2].back() == '.') {
        tokens[2].pop_back();
      }
      entry->getData().set_quality_link(std::stoi(tokens[2]));

      if (tokens[3].back() == '.') {
        tokens[3].pop_back();
      }
      entry->getData().set_quality_level(std::stoi(tokens[3]));

      if (tokens[4].back() == '.') {
        tokens[4].pop_back();
      }
      entry->getData().set_quality_noise(std::stoi(tokens[4]));

      entry->getData().set_discarded_nwid(static_cast<uint32_t>(std::stoul(tokens[5])));
      entry->getData().set_discarded_crypt(static_cast<uint32_t>(std::stoul(tokens[6])));
      entry->getData().set_discarded_frag(static_cast<uint32_t>(std::stoul(tokens[7])));
      entry->getData().set_discarded_retry(static_cast<uint32_t>(std::stoul(tokens[8])));
      entry->getData().set_discarded_misc(static_cast<uint32_t>(std::stoul(tokens[9])));
      entry->getData().set_missed_beacon(static_cast<uint32_t>(std::stoul(tokens[10])));
    };

    auto found = false;
    mgr->getWlanInterfaceList().foreach ([&name, &found, updateWlanInterfaceEntry](
                                             const std::shared_ptr<WlanInterface> &entry) -> void {
      if (entry->getData().name() == name) {
        updateWlanInterfaceEntry(entry);
        found = true;
      }
    });

    if (!found) {
      std::shared_ptr<WlanInterface> entry = std::make_shared<WlanInterface>(name);
      logDebug() << "Adding new wlan inteface with name=" << name;
      mgr->getWlanInterfaceList().append(entry);
      mgr->getWlanInterfaceList().commit();
      updateWlanInterfaceEntry(entry);
    }
  }

  return true;
}

static auto doCollectAndSend(const std::shared_ptr<SysProcWireless> &mgr,
                             const IDataSource::Request &request) -> bool
{
  tkm::msg::monitor::SysProcWireless sysProcWireless;
  tkm::msg::monitor::Data data;

  data.set_what(tkm::msg::monitor::Data_What_SysProcWireless);

  struct timespec currentTime{};
  clock_gettime(CLOCK_REALTIME, &currentTime);
  data.set_system_time_sec(static_cast<uint64_t>(currentTime.tv_sec));
  clock_gettime(CLOCK_MONOTONIC, &currentTime);
  data.set_monotonic_time_sec(static_cast<uint64_t>(currentTime.tv_sec));

  mgr->getWlanInterfaceList().foreach (
      [&sysProcWireless](const std::shared_ptr<WlanInterface> &entry) -> void {
        sysProcWireless.add_ifw()->CopyFrom(entry->getData());
      });

  data.mutable_payload()->PackFrom(sysProcWireless);
  request.collector->sendData(data);

  return true;
}

} // namespace tkm::monitor
