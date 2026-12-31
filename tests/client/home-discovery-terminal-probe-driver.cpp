#include "net/home_discovery.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

using namespace florr::client::net;

int main() {
  char mode;
  unsigned count;
  while (std::cin >> mode >> count) {
    unsigned winner;
    std::cin >> winner;
    std::vector<ServerDescriptor> endpoints;
    std::vector<ServerDescriptor> probes;
    for (unsigned index = 0; index < count; ++index) {
      const auto region = "r" + std::to_string(index);
      endpoints.push_back({"map" + std::to_string(index), "", "", region});
      probes.push_back({"probe" + std::to_string(index), "", "", region});
    }
    // A one-probe pool is reached when only one of multiple endpoint regions matches.
    if (count == 1) endpoints.push_back({"unmatched", "", "", "unmatched"});
    HomeDiscovery discovery;
    discovery.endpoint_response(endpoints);
    discovery.latency_response(probes);
    constexpr std::array<std::uint8_t, 1> zero{0};
    std::vector<unsigned> counts(count);
    for (unsigned index = 0; index < count; ++index) {
      unsigned received;
      std::cin >> received;
      counts[index] = received;
      for (unsigned message = 0; message < received; ++message)
        assert(discovery.probe_message(index, zero));
    }
    std::cout << "{\"events\":[";
    if (mode == 'W') {
      assert(!discovery.probe_message(winner, zero));
      assert(discovery.selected());
      ++counts[winner];
      // Library-selection experiment only. This order is not used by the client.
      std::vector<unsigned> cleanup_order(count);
      std::iota(cleanup_order.begin(), cleanup_order.end(), 0);
      std::sort(cleanup_order.begin(), cleanup_order.end(),
                [&](unsigned left, unsigned right) {
                  return counts[left] > counts[right];
                });
      std::cout << "[\"complete\",\"" << discovery.selected()->region << "\"]";
      for (const auto index : cleanup_order)
        std::cout << ",[\"close\"," << index << "]";
      std::cout << "],\"states\":[],\"ordered\":[";
      bool first = true;
      for (const auto index : cleanup_order) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << "\"r" << index << "\"";
      }
      std::cout << "],\"selected\":\"" << discovery.selected()->region << "\"}\n";
    } else {
      std::vector<std::vector<unsigned>> states;
      for (unsigned step = 0; step < count; ++step) {
        unsigned index;
        std::cin >> index;
        discovery.probe_closed(index);
        if (step) std::cout << ',';
        std::cout << "[\"close\"," << index << "]";
        std::vector<unsigned> live;
        for (unsigned probe = 0; probe < count; ++probe) {
          if (discovery.probe_active(probe)) live.push_back(probe);
        }
        states.push_back(std::move(live));
      }
      assert(discovery.phase() == DiscoveryPhase::complete);
      assert(!discovery.selected());
      std::cout << ",[\"complete\",null]],\"selected\":null,\"ordered\":null,\"states\":[";
      for (unsigned step = 0; step < count; ++step) {
        if (step) std::cout << ',';
        std::cout << "{\"complete\":" << (step + 1 == count ? "true" : "false")
                  << ",\"live\":[";
        bool first = true;
        for (const auto index : states[step]) {
          if (!first) std::cout << ',';
          first = false;
          std::cout << index;
        }
        std::cout << "]}";
      }
      std::cout << "]}\n";
    }
  }
}
