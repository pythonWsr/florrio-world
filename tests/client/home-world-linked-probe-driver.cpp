#include "net/home_world.hpp"

#include <bit>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace net = florr::client::net;

namespace {

std::vector<std::byte> unhex(std::string_view text) {
  assert(text.size() % 2 == 0);
  std::vector<std::byte> result;
  result.reserve(text.size() / 2);
  for (std::size_t at = 0; at < text.size(); at += 2) {
    unsigned value{};
    const auto parsed = std::from_chars(
        text.data() + at, text.data() + at + 2, value, 16);
    assert(parsed.ec == std::errc{});
    result.push_back(static_cast<std::byte>(value));
  }
  return result;
}

void project(const net::HomeWorld& world,
             const net::HomeWorldSnapshotResult& result,
             std::span<const std::uint32_t> identities) {
  std::cout << "{\"complete\":" << (result.complete() ? "true" : "false")
            << ",\"status\":" << static_cast<unsigned>(result.status)
            << ",\"cursor\":" << result.cursor
            << ",\"projection\":{\"entities\":[";
  bool separator = false;
  for (const auto handle : identities) {
    if (separator) std::cout << ',';
    separator = true;
    const auto* entity = world.resolve(handle);
    std::cout << "{\"handle\":" << handle << ",\"live\":"
              << (entity ? "true" : "false") << ",\"transform\":";
    if (entity && entity->transform) {
      const auto& transform = *entity->transform;
      std::cout << "{\"xBits\":"
                << std::bit_cast<std::uint32_t>(transform.position.x)
                << ",\"yBits\":"
                << std::bit_cast<std::uint32_t>(transform.position.y)
                << ",\"map\":" << transform.map_handle
                << ",\"angleBits\":\""
                << std::bit_cast<std::uint64_t>(transform.position.angle)
                << "\"}";
    } else {
      std::cout << "null";
    }
    std::cout << ",\"links\":";
    if (entity && entity->linked_references) {
      const auto& links = *entity->linked_references;
      std::cout << "{\"parent\":" << links.parent_handle
                << ",\"second\":" << links.second_handle << '}';
    } else {
      std::cout << "null";
    }
    std::cout << '}';
  }
  std::cout << "],\"views\":[";
  separator = false;
  for (const auto handle : world.view_handles()) {
    if (separator) std::cout << ',';
    separator = true;
    const auto& view = *world.resolve(handle)->view;
    std::cout << "{\"handle\":" << handle
              << ",\"follow\":" << view.follow_handle
              << ",\"references\":[";
    for (std::size_t index = 0; index < view.referenced_entities.size(); ++index) {
      if (index) std::cout << ',';
      std::cout << view.referenced_entities[index];
    }
    std::cout << "],\"flags\":" << static_cast<unsigned>(view.flags) << '}';
  }
  std::cout << "]}}\n";
}

}  // namespace

int main() {
  net::HomeWorld world;
  unsigned reset{}, count{};
  std::string packet;
  while (std::cin >> reset >> count) {
    std::vector<std::uint32_t> identities(count);
    for (auto& identity : identities) std::cin >> identity;
    std::cin >> packet;
    if (reset) world.reset(1);
    const auto frame = unhex("0101" + packet);
    const auto result = world.apply_snapshot(frame);
    project(world, result, identities);
  }
}
