#include "browser/session_frame.hpp"
#include "net/packet_writer.hpp"
#include "world/camera.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace florr::client;
using Bytes = std::vector<std::byte>;

class FixtureWriter {
 public:
  FixtureWriter& byte(std::uint8_t value) {
    assert(writer_.write_byte(value));
    return *this;
  }
  FixtureWriter& varuint(std::uint32_t value) {
    assert(writer_.write_varuint32(value));
    return *this;
  }
  FixtureWriter& handle(std::uint32_t value) {
    const auto encoded = std::rotr(value, 15);
    for (unsigned shift = 0; shift < 32; shift += 8)
      byte(static_cast<std::uint8_t>(encoded >> shift));
    return *this;
  }
  FixtureWriter& append(std::span<const std::byte> value) {
    assert(writer_.write_bytes(value));
    return *this;
  }
  Bytes finish() const {
    return {writer_.bytes().begin(), writer_.bytes().end()};
  }

 private:
  std::array<std::byte, 4096> storage_{};
  net::PacketWriter writer_{storage_};
};

Bytes snapshot(std::span<const Bytes> records, std::uint32_t tick,
               std::span<const std::uint32_t> deleted = {}) {
  FixtureWriter block;
  block.varuint(static_cast<std::uint32_t>(deleted.size())).byte(0);
  for (const auto handle : deleted) block.handle(handle);
  block.byte(0);
  for (const auto& record : records) block.append(record);
  const auto entity_block = block.handle(0).finish();
  return FixtureWriter{}.byte(1).varuint(7).varuint(tick).varuint(0)
      .varuint(static_cast<std::uint32_t>(entity_block.size()))
      .append(entity_block).byte(0).byte(0).varuint(0)
      .byte(0).byte(0).varuint(0).finish();
}

Bytes scene(std::uint32_t handle, std::uint8_t first) {
  return FixtureWriter{}.handle(handle).byte(203).varuint(1)
      .varuint(1 ^ 1).byte(first).varuint(1).finish();
}

Bytes view(std::uint32_t handle, std::uint32_t follow) {
  return FixtureWriter{}.handle(handle).byte(203).varuint(1)
      .varuint(44 ^ 1).handle(follow).varuint(1).finish();
}

void owned_references_and_session_replacement() {
  net::HomeWorld world;
  world.reset(7);
  browser::SessionFrameOwner owner;
  const auto apply = [&](std::vector<Bytes> records, std::uint32_t tick,
                         std::vector<std::uint32_t> deleted = {}) {
    const auto packet = snapshot(records, tick, deleted);
    assert(world.apply_snapshot(packet).complete());
  };
  const auto observe = [&](net::HomeConnectionPhase phase, double delta = 0) {
    owner.observe(3, world, phase, {}, delta);
  };
  observe(net::HomeConnectionPhase::open, 100);
  assert(!owner.state().transition_target);
  assert(!owner.state().first_view_present);
  assert(owner.state().render_to_offscreen);
  apply({scene(32769, 5), scene(32770, 0),
         view(32774, 32769), view(32775, 32770)}, 1);
  observe(net::HomeConnectionPhase::open, 500);
  assert(owner.state().first_view_handle == 32774);
  assert(owner.state().followed_entity == 32769);
  assert(owner.state().scene_gate.current_scene_flag);
  assert(owner.state().transition_target);
  assert(owner.state().scene_progress == 0.5f);
  assert(!owner.state().render_to_offscreen);

  // Physical reconnects retain the logical transition and references.
  observe(net::HomeConnectionPhase::connecting, 125);
  assert(owner.state().scene_progress == 0.375f);
  assert(owner.state().followed_entity == 32769);
  observe(net::HomeConnectionPhase::open, 125);
  assert(owner.state().scene_progress == 0.5f);
  apply({}, 2, {32769});
  observe(net::HomeConnectionPhase::open);
  assert(!owner.state().followed_entity);
  assert(!owner.state().scene_gate.current_scene_flag);
  apply({scene(65537, 1)}, 3);
  observe(net::HomeConnectionPhase::open);
  assert(!owner.state().followed_entity);
  apply({}, 4, {32774});
  observe(net::HomeConnectionPhase::open);
  assert(owner.state().first_view_handle == 32775);
  assert(owner.state().followed_entity == 32770);
  assert(!owner.state().scene_gate.current_scene_flag);
  owner.observe(4, world, net::HomeConnectionPhase::open, {}, 125);
  assert(owner.state().generation == 4);
  assert(owner.state().scene_progress == 0.125f);
  owner.reset(9);
  assert(owner.state().generation == 9);
  assert(owner.state().scene_progress == 0);
  assert(owner.state().render_to_offscreen);
  assert(!owner.state().first_view_handle && !owner.state().followed_entity);
}

void normalized_latches() {
  net::HomeWorld world;
  world.reset(7);
  browser::SessionFrameOwner owner;
  for (unsigned mask = 0; mask < 32; ++mask) {
    const auto bit = [&](unsigned index) { return (mask & (1u << index)) != 0; };
    const browser::SessionSceneLatches latches{
        bit(0), bit(1), bit(2), bit(3), bit(4)};
    owner.observe(1, world, net::HomeConnectionPhase::open, latches, 0);
    const auto& input = owner.state().scene_gate;
    assert(input.transition_latch == bit(0) && input.warp_active == bit(1));
    assert(input.owner_flag == bit(2) && input.primary_latch == bit(3));
    assert(input.fallback_latch == bit(4));
    assert(!input.current_entry_available && !input.current_scene_available &&
           !input.current_scene_flag);
    assert(owner.state().transition_target == !ui::home_scene_gate(input));
  }
}

void precise_numeric_boundary() {
  using browser::advance_session_scene_progress;
  using browser::session_scene_uses_offscreen;
  assert(advance_session_scene_progress(0.5f, -125, true) == 0.375f);
  assert(advance_session_scene_progress(0.5f, -125, false) == 0.625f);
  assert(advance_session_scene_progress(0, 2000, true) == 1);
  assert(advance_session_scene_progress(1, 2000, false) == 0);
  const auto negative_zero = std::bit_cast<float>(std::uint32_t{0x80000000});
  const auto result = advance_session_scene_progress(negative_zero, -0.0, true);
  assert(std::bit_cast<std::uint32_t>(result) == 0x80000000);
  assert(std::isnan(advance_session_scene_progress(
      std::numeric_limits<float>::quiet_NaN(), 16, true)));
  assert(session_scene_uses_offscreen(std::bit_cast<float>(0x38d1b717u)));
  assert(!session_scene_uses_offscreen(std::bit_cast<float>(0x38d1b718u)));
  assert(!session_scene_uses_offscreen(
      std::numeric_limits<float>::quiet_NaN()));
  assert(browser::advance_session_socket_progress(0.5f, -125, true) == 0.5f);
  assert(browser::advance_session_socket_progress(0.5f, 16, true) > 0.5f);
  assert(browser::advance_session_socket_progress(0.5f, 16, false) < 0.5f);
}

void latch_producer_and_camera() {
  browser::SessionSceneLatches latches{true, false, false, false, false};
  browser::advance_session_scene_latches(
      latches, {true, true, false, false, false});
  assert(!latches.transition_latch && !latches.primary_latch &&
         latches.fallback_latch);
  browser::advance_session_scene_latches(
      latches, {true, true, true, false, false});
  assert(latches.primary_latch && latches.fallback_latch);
  latches = {false, true, false, false, false};
  browser::advance_session_scene_latches(
      latches, {true, true, true, true, true});
  assert(latches.primary_latch && !latches.fallback_latch);
  const world::CameraPose camera{100, -40, 2};
  const world::CameraViewport viewport{1920, 1080};
  const auto visible = world::camera_visible_rectangle(camera, viewport);
  assert(visible.left == -380 && visible.top == -310);
  assert(visible.width == 960 && visible.height == 540);
  const auto matrix = world::camera_to_canvas(
      {1, 0, 0, 1, 0, 0}, camera, viewport);
  assert((matrix == input::Affine{2, 0, 0, 2, 760, 620}));
}

double camera_clock_value = 0.0;
double read_camera_clock(void*) noexcept { return camera_clock_value; }

void camera_animation_and_follow() {
  world::CameraWireAnimation animation(
      {.context = nullptr, .read = &read_camera_clock});
  net::WorldViewState view{};
  view.camera_x = 10.0f;
  view.camera_y = -4.0f;
  animation.observer().notify(net::WorldViewField::camera_x, view,
                              net::WorldViewUpdateMode::full);
  animation.observer().notify(net::WorldViewField::camera_y, view,
                              net::WorldViewUpdateMode::full);
  assert(animation.x() == 10.0f && animation.y() == -4.0f);
  camera_clock_value = 60;
  view.camera_x = 30.0f;
  animation.observer().notify(net::WorldViewField::camera_x, view,
                              net::WorldViewUpdateMode::sparse);
  assert(animation.x() == 10.0f);
  camera_clock_value = 120;
  assert(animation.x() == 20.0f);
  camera_clock_value = 180;
  assert(animation.x() == 30.0f);
  world::CameraFollowState follow{false, 0.0f, 0.0f, 1.0f};
  world::advance_camera_follow(follow, {true, 100.0f, -40.0f}, 16);
  assert(follow.following && follow.blend == 1.0f);
  assert(follow.x == 100.0f && follow.y == -40.0f);
  world::advance_camera_follow(follow, {false, 200.0f, 80.0f}, 16);
  assert(!follow.following && follow.blend == 0.2f);
  assert(follow.x != 200.0f && follow.y != 80.0f);
}

void original_frame_order() {
  struct Effects final : browser::SessionFrameEffects {
    std::string order;
    void consume_world() override { order += 'C'; }
    void flush_transport() override { order += 'F'; }
    void world_frame() override { order += 'W'; }
    void root_ui() override { order += 'U'; }
  } effects;
  browser::dispatch_session_frame(effects);
  assert(effects.order == "CFWFU");
}

void observe() {
  char kind;
  while (std::cin >> kind) {
    if (kind == 'L') {
      unsigned mask;
      std::cin >> std::dec >> mask;
      const auto bit = [&](unsigned index) {
        return (mask & (1u << index)) != 0;
      };
      browser::SessionSceneLatches latches{
          bit(0), bit(1), bit(2), bit(3), bit(4)};
      browser::advance_session_scene_latches(
          latches, {bit(5), bit(6), bit(7), bit(8), bit(9)});
      std::cout << latches.transition_latch << ' ' << latches.primary_latch
                << ' ' << latches.fallback_latch << '\n';
      continue;
    }
    if (kind == 'C' || kind == 'V') {
      world::CameraViewport viewport;
      std::array<std::uint32_t, 9> bits;
      std::cin >> std::dec >> viewport.width >> viewport.height;
      for (auto& value : bits) std::cin >> std::hex >> value;
      const world::CameraPose camera{
          std::bit_cast<float>(bits[0]), std::bit_cast<float>(bits[1]),
          std::bit_cast<float>(bits[2])};
      const auto write = [](float value) {
        std::cout << std::hex << std::setfill('0') << std::setw(8)
                  << std::bit_cast<std::uint32_t>(value);
      };
      if (kind == 'V') {
        const auto visible = world::camera_visible_rectangle(camera, viewport);
        for (const auto value : {visible.left, visible.top, visible.width,
                                 visible.height}) {
          write(value);
          std::cout << ' ';
        }
        write(world::camera_canvas_scale(camera, viewport));
      } else {
        input::Affine parent;
        for (unsigned index = 0; index < parent.size(); ++index)
          parent[index] = std::bit_cast<float>(bits[index + 3]);
        const auto matrix = world::camera_to_canvas(parent, camera, viewport);
        for (const auto value : matrix) {
          write(value);
          std::cout << ' ';
        }
        std::cout << '1';
      }
      std::cout << '\n';
      continue;
    }
    if (kind == 'G') {
      unsigned mask, socket;
      std::cin >> std::dec >> mask >> socket;
      const auto bit = [&](unsigned index) {
        return (mask & (1u << index)) != 0;
      };
      const ui::HomeSceneGateInput input{
          bit(0), bit(1), bit(2), bit(3), bit(4), bit(5), bit(6), bit(7)};
      std::cout << ui::home_scene_gate(input) << ' '
                << browser::session_scene_transition_target(socket != 0, input)
                << '\n';
      continue;
    }
    std::uint32_t progress_bits;
    std::cin >> std::hex >> progress_bits;
    const auto progress = std::bit_cast<float>(progress_bits);
    if (kind == 'T') {
      std::cout << browser::session_scene_uses_offscreen(progress) << '\n';
      continue;
    }
    assert(kind == 'N' || kind == 'S');
    std::uint64_t delta_bits;
    unsigned target;
    std::cin >> std::hex >> delta_bits >> std::dec >> target;
    const auto next = kind == 'S'
        ? browser::advance_session_socket_progress(
              progress, std::bit_cast<double>(delta_bits), target != 0)
        : browser::advance_session_scene_progress(
              progress, std::bit_cast<double>(delta_bits), target != 0);
    std::cout << std::hex << std::setfill('0') << std::setw(8)
              << std::bit_cast<std::uint32_t>(next);
    if (kind == 'N')
      std::cout << ' ' << std::dec << browser::session_scene_uses_offscreen(next);
    std::cout << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
    return 0;
  }
  owned_references_and_session_replacement();
  normalized_latches();
  precise_numeric_boundary();
  latch_producer_and_camera();
  camera_animation_and_follow();
  original_frame_order();
}
