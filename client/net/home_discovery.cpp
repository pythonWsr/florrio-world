#include "net/home_discovery.hpp"

#include <algorithm>
#include <utility>

namespace florr::client::net {

void HomeDiscovery::complete(std::optional<ServerDescriptor> selected) {
  selected_ = std::move(selected);
  phase_ = DiscoveryPhase::complete;
}

void HomeDiscovery::endpoint_response(
    std::optional<std::vector<ServerDescriptor>> servers) {
  if (phase_ != DiscoveryPhase::endpoint) return;
  if (!servers) {
    complete(std::nullopt);
    return;
  }
  rows_ = std::move(*servers);
  if (rows_.empty()) {
    complete(std::nullopt);
  } else if (rows_.size() == 1) {
    complete(rows_.front());
  } else {
    phase_ = DiscoveryPhase::latency_catalog;
  }
}

void HomeDiscovery::server_response(
    std::optional<ServerDescriptor> server) {
  if (phase_ != DiscoveryPhase::endpoint) return;
  complete(std::move(server));
}

void HomeDiscovery::latency_response(
    std::optional<std::vector<ServerDescriptor>> servers) {
  if (phase_ != DiscoveryPhase::latency_catalog) return;
  if (servers) {
    for (const auto& row : rows_) {
      for (const auto& server : *servers) {
        if (server.region == row.region) probes_.push_back(server);
      }
    }
  }
  if (probes_.empty()) {
    complete(std::nullopt);
    return;
  }
  progress_.resize(probes_.size());
  phase_ = DiscoveryPhase::probing;
}

bool HomeDiscovery::probe_active(std::size_t index) const noexcept {
  return phase_ == DiscoveryPhase::probing && index < progress_.size() &&
         progress_[index].active;
}

std::uint32_t HomeDiscovery::probe_received(std::size_t index) const noexcept {
  return index < progress_.size() ? progress_[index].received : 0;
}

bool HomeDiscovery::probe_opened(std::size_t index) const noexcept {
  return probe_active(index);
}

bool HomeDiscovery::probe_message(
    std::size_t index, std::span<const std::uint8_t> payload) {
  if (!probe_active(index) || payload.empty() || payload.front() != 0)
    return false;
  if (++progress_[index].received < 10) return true;

  // The first tenth response uniquely leads the descending-count ordering.
  const auto& region = probes_[index].region;
  const auto row = std::find_if(rows_.begin(), rows_.end(),
                                [&](const auto& value) {
                                  return value.region == region;
                                });
  if (row == rows_.end())
    complete(std::nullopt);
  else
    complete(*row);
  return false;
}

void HomeDiscovery::probe_closed(std::size_t index) noexcept {
  if (!probe_active(index)) return;
  progress_[index].active = false;
  if (std::none_of(progress_.begin(), progress_.end(),
                   [](const auto& probe) { return probe.active; })) {
    phase_ = DiscoveryPhase::complete;
  }
}

}  // namespace florr::client::net
