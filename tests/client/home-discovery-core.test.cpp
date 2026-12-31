#include "net/home_discovery.hpp"

#include <array>
#include <cassert>
#include <optional>
#include <vector>

using namespace florr::client::net;

namespace {
const ServerDescriptor east{"map-east", "127.0.0.1", "::1", "east"};
const ServerDescriptor west{"map-west", "127.0.0.2", "::2", "west"};
const ServerDescriptor latency_east{"latency-east", "", "", "east"};
const ServerDescriptor latency_west{"latency-west", "", "", "west"};
constexpr std::array<std::uint8_t, 1> zero{0};

HomeDiscovery racing() {
  HomeDiscovery value;
  value.endpoint_response(std::vector{east, west});
  assert(value.phase() == DiscoveryPhase::latency_catalog);
  value.latency_response(std::vector{latency_west, latency_east});
  assert(value.phase() == DiscoveryPhase::probing);
  assert(value.probes() == std::vector({latency_east, latency_west}));
  return value;
}
}  // namespace

int main() {
  {
    HomeDiscovery value;
    value.endpoint_response(std::nullopt);
    assert(value.phase() == DiscoveryPhase::complete);
    assert(!value.selected());
    value.endpoint_response(std::vector{east});
    assert(!value.selected());
  }
  {
    HomeDiscovery value;
    value.endpoint_response(std::vector<ServerDescriptor>{});
    assert(value.phase() == DiscoveryPhase::complete);
    assert(value.rows().empty());
    assert(!value.selected());
  }
  {
    HomeDiscovery value;
    value.endpoint_response(std::vector{east});
    assert(value.phase() == DiscoveryPhase::complete);
    assert(value.selected() == east);
    assert(value.rows() == std::vector{east});
    assert(value.probes().empty());
  }
  {
    HomeDiscovery value;
    value.server_response(east);
    assert(value.phase() == DiscoveryPhase::complete);
    assert(value.selected() == east);
    assert(value.rows().empty());
  }
  for (const bool present : {false, true}) {
    HomeDiscovery value;
    value.endpoint_response(std::vector{east, west});
    value.latency_response(present
        ? std::optional(std::vector<ServerDescriptor>{})
        : std::nullopt);
    assert(value.phase() == DiscoveryPhase::complete);
    assert(!value.selected());
    assert(value.rows() == std::vector({east, west}));
  }
  {
    HomeDiscovery value;
    value.endpoint_response(std::vector{east, west});
    value.latency_response(std::vector{
        ServerDescriptor{"unrelated", "", "", "elsewhere"}});
    assert(value.phase() == DiscoveryPhase::complete);
    assert(value.probes().empty());
  }
  {
    auto value = racing();
    assert(value.probe_opened(0));
    assert(value.probe_opened(1));
    assert(!value.probe_opened(2));
    const std::array<std::uint8_t, 2> wrong{1, 0};
    assert(!value.probe_message(0, {}));
    assert(!value.probe_message(0, wrong));
    assert(value.probe_received(0) == 0);
    const std::array<std::uint8_t, 3> longer{0, 19, 255};
    for (unsigned count = 1; count < 10; ++count) {
      assert(value.probe_message(1, longer));
      assert(value.probe_received(1) == count);
      assert(value.phase() == DiscoveryPhase::probing);
      assert(!value.selected());
    }
    assert(!value.probe_message(1, zero));
    assert(value.probe_received(1) == 10);
    assert(value.phase() == DiscoveryPhase::complete);
    assert(value.selected() == west);
    assert(!value.probe_active(0));
    assert(!value.probe_message(0, zero));
    value.probe_closed(1);
    assert(value.selected() == west);
  }
  {
    auto value = racing();
    for (unsigned count = 0; count < 9; ++count)
      assert(value.probe_message(0, zero));
    value.probe_closed(0);
    assert(value.phase() == DiscoveryPhase::probing);
    assert(!value.probe_opened(0));
    assert(!value.probe_message(0, zero));
    for (unsigned count = 0; count < 9; ++count)
      assert(value.probe_message(1, zero));
    assert(!value.probe_message(1, zero));
    assert(value.selected() == west);
  }
  {
    auto value = racing();
    value.probe_closed(99);
    value.probe_closed(1);
    assert(value.phase() == DiscoveryPhase::probing);
    value.probe_closed(1);
    assert(value.phase() == DiscoveryPhase::probing);
    value.probe_closed(0);
    assert(value.phase() == DiscoveryPhase::complete);
    assert(!value.selected());
  }
  {
    HomeDiscovery value;
    auto other_east = east;
    other_east.id = "another-map-east";
    value.endpoint_response(std::vector{east, west, other_east});
    value.latency_response(std::vector{latency_east, latency_west});
    assert(value.probes() ==
           std::vector({latency_east, latency_west, latency_east}));
    for (unsigned count = 0; count < 9; ++count)
      assert(value.probe_message(2, zero));
    assert(!value.probe_message(2, zero));
    assert(value.selected() == east);
  }
  {
    HomeDiscovery value;
    value.latency_response(std::vector{latency_east});
    assert(value.phase() == DiscoveryPhase::endpoint);
    assert(value.probes().empty());
    value.endpoint_response(std::vector{east, west});
    value.endpoint_response(std::vector{east});
    assert(value.phase() == DiscoveryPhase::latency_catalog);
    value.server_response(west);
    assert(!value.selected());
    value.latency_response(std::vector{latency_east});
    value.latency_response(std::vector{latency_west});
    assert(value.probes() == std::vector{latency_east});
  }
}
