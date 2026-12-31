#include "browser/session_world.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace florr::client;

struct Clock {
  double time{};
  static double read(void* context) noexcept {
    return static_cast<const Clock*>(context)->time;
  }
};

void number(double value) {
  std::cout << std::hex << std::setfill('0') << std::setw(16)
            << std::bit_cast<std::uint64_t>(value) << ' ';
}

void pose(const world::TransformPose& value) {
  number(value.position.x);
  number(value.position.y);
  number(value.angle);
}

void project(const net::HomeWorld& registry,
             const browser::SessionWorldOwner& owner,
             const std::vector<std::uint32_t>& identities) {
  std::cout << std::dec << owner.last_snapshot().complete() << ' '
            << owner.last_snapshot().applied_entity_block << ' '
            << owner.transform_parent_rejected() << ' ';
  for (const auto identity : identities) {
    const world::EntityHandle handle{identity};
    const auto* entity = registry.resolve(identity);
    const auto* transform = owner.transforms().state(handle);
    std::cout << std::dec << (entity != nullptr) << ' '
              << (transform != nullptr) << ' ';
    if (!transform) continue;
    const auto* snapshot = owner.transforms().snapshot(handle);
    for (const auto* scalar : {&transform->animation.x, &transform->animation.y,
                               &transform->animation.angle}) {
      number(scalar->previous);
      number(scalar->target);
      number(scalar->timestamp);
      std::cout << std::dec << scalar->active << ' ';
    }
    pose(snapshot->before);
    pose(snapshot->after);
    std::cout << std::dec << snapshot->cached_parent.has_value() << ' ';
    pose(snapshot->cached_parent_pose);
    for (const auto* pending : {&transform->animation.pending_x,
                                &transform->animation.pending_y,
                                &transform->animation.pending_angle})
      std::cout << std::dec << pending->has_value() << ' ';
    const auto parent = owner.transforms().parent(handle);
    std::cout << std::dec << (parent ? parent->value() : 0) << ' ';
  }
  std::cout << '\n';
}

std::vector<std::byte> packet(const std::string& hex) {
  std::vector<std::byte> result{std::byte{1}, std::byte{7}};
  for (std::size_t at = 0; at < hex.size(); at += 2)
    result.push_back(static_cast<std::byte>(
        std::stoul(hex.substr(at, 2), nullptr, 16)));
  return result;
}

}  // namespace

int main() {
  Clock clock;
  net::HomeWorld registry;
  std::unique_ptr<browser::SessionWorldOwner> owner;
  unsigned reset{}, count{};
  double time{};
  std::string hex;
  while (std::cin >> std::dec >> reset >> time >> count) {
    std::vector<std::uint32_t> identities(count);
    for (auto& identity : identities) std::cin >> identity;
    std::cin >> hex;
    clock.time = time;
    if (reset) {
      owner = std::make_unique<browser::SessionWorldOwner>(
          registry, core::ScalarClock{&clock, &Clock::read});
      owner->reset(1, 7);
    }
    owner->queue_snapshot(packet(hex));
    owner->consume_snapshots();
    project(registry, *owner, identities);
  }
}
