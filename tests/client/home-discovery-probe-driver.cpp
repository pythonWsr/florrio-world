#include "net/home_discovery.hpp"

#include <array>
#include <cassert>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
std::vector<std::uint8_t> decode(std::string_view token) {
  assert(token.starts_with('+') && token.size() % 2 == 1);
  token.remove_prefix(1);
  std::vector<std::uint8_t> bytes;
  for (std::size_t at = 0; at < token.size(); at += 2) {
    unsigned byte{};
    const auto parsed = std::from_chars(
        token.data() + at, token.data() + at + 2, byte, 16);
    assert(parsed.ec == std::errc{});
    bytes.push_back(static_cast<std::uint8_t>(byte));
  }
  return bytes;
}

std::string hex(std::span<const std::uint8_t> bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (const auto byte : bytes) {
    result.push_back(digits[byte >> 4]);
    result.push_back(digits[byte & 15]);
  }
  return result;
}
}  // namespace

int main() {
  unsigned previous, ready_state, throws;
  std::string token;
  while (std::cin >> previous >> ready_state >> throws >> token) {
    using namespace florr::client::net;
    HomeDiscovery discovery;
    discovery.endpoint_response(std::vector<ServerDescriptor>{
        {"map-east", "", "", "east"}, {"map-west", "", "", "west"}});
    discovery.latency_response(std::vector<ServerDescriptor>{
        {"latency-east", "", "", "east"}});
    constexpr std::array<std::uint8_t, 1> zero{0};
    for (unsigned index = 0; index < previous; ++index)
      assert(discovery.probe_message(0, zero));
    const auto payload = decode(token);
    std::vector<std::array<std::string, 2>> events;
    const auto send = [&](std::span<const std::uint8_t> bytes) {
      events.push_back({"attempt", hex(bytes)});
      if (ready_state == 1) events.push_back({"send", hex(bytes)});
      events.push_back(
          {"result", ready_state == 1 && !throws ? "1" : "0"});
    };
    if (discovery.probe_opened(0)) send(zero);
    if (discovery.probe_message(0, payload)) send(payload);
    std::cout << "{\"received\":" << discovery.probe_received(0)
              << ",\"events\":[";
    bool separator = false;
    for (const auto& event : events) {
      if (separator) std::cout << ',';
      separator = true;
      std::cout << "[\"" << event[0] << "\",\"" << event[1] << "\"]";
    }
    std::cout << "]}\n";
  }
}
