#include "net/packet_reader.hpp"
#include "net/world_transform_decode.hpp"
#include "world/transform.hpp"
#include "world/world_state.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace {

using Bytes = std::vector<std::byte>;
using florr::client::core::ScalarClock;
using florr::client::net::PacketReader;
using florr::client::net::WorldTransformField;
using florr::client::net::WorldTransformObserver;
using florr::client::net::WorldTransformState;
using florr::client::world::EntityHandle;
using florr::client::world::TransformMapId;
using florr::client::world::TransformView;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;
namespace net = florr::client::net;
namespace world = florr::client::world;

constexpr double angle_unit = 0x1.922147658a371p-14;

void variable(Bytes& bytes, std::uint32_t value) {
  do {
    const auto part = value & 127u;
    value >>= 7;
    bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
  } while (value);
}

void fixed32(Bytes& bytes, std::uint32_t value) {
  for (std::uint32_t shift = 0; shift < 32; shift += 8) {
    bytes.push_back(static_cast<std::byte>((value >> shift) & 255u));
  }
}

Bytes coordinates(float x, float y, std::uint16_t angle) {
  Bytes bytes;
  variable(bytes, 29u ^ 1u);
  fixed32(bytes, std::bit_cast<std::uint32_t>(x));
  variable(bytes, 1u ^ 1u);
  fixed32(bytes, std::bit_cast<std::uint32_t>(y));
  variable(bytes, 0x2u ^ 1u);
  bytes.push_back(static_cast<std::byte>(angle & 255u));
  bytes.push_back(static_cast<std::byte>(angle >> 8));
  variable(bytes, 1);
  return bytes;
}

void fixed_u16_alignment_and_truncation() {
  const std::array bytes{std::byte{0x80}, std::byte{0x34}, std::byte{0x12}};
  PacketReader aligned(bytes, 0, 1);
  assert(aligned.read_fixed_u16() == 0x1234);
  assert(aligned.cursor() == 3 && aligned.bit_cursor() == 0);
  assert(!aligned.failed());

  PacketReader short_reader(std::span(bytes).first(2), 0, 1);
  assert(short_reader.read_fixed_u16() == 0);
  assert(short_reader.failed());
  assert(short_reader.cursor() == 1 && short_reader.bit_cursor() == 0);
}

void decoder_retains_absent_values_and_converts_angle() {
  WorldTransformState state{11.0f, 22.0f, 33.0};
  const auto packet = coordinates(10.5f, -3.25f, 65535);
  PacketReader reader(packet);
  assert(net::decode_transform_sparse(reader, state) == 0);
  assert(!reader.failed() && reader.cursor() == packet.size());
  assert(state.x == 10.5f && state.y == -3.25f);
  assert(state.angle == 65535.0 * angle_unit);
  assert(state.angle == 0x1.921fb54442d18p+2);

  const std::array angle{std::byte{0x00}, std::byte{0x80}};
  PacketReader angle_reader(angle);
  assert(net::decode_transform_field(angle_reader, state, 32));
  assert(state.angle == 32768.0 * angle_unit);
  assert(state.x == 10.5f && state.y == -3.25f);
  const std::array zero_angle{std::byte{0}, std::byte{0}};
  PacketReader zero_reader(zero_angle);
  assert(net::decode_transform_field(zero_reader, state, 32));
  assert(state.angle == 0.0);
}

void decoder_sanitizes_float32_and_notifies_only_changes() {
  struct Changes {
    std::array<unsigned, 3> counts{};
  } changes;
  const WorldTransformObserver observer{
      .context = &changes,
      .on_change = [](void* context, WorldTransformField field,
                      const WorldTransformState&) noexcept {
        ++static_cast<Changes*>(context)->counts[static_cast<unsigned>(field)];
      }};
  WorldTransformState state{};
  const auto packet = coordinates(2.0f, -4.0f, 1);
  PacketReader first(packet);
  assert(net::decode_transform_sparse(first, state, observer) == 0);
  assert((changes.counts == std::array<unsigned, 3>{1, 1, 1}));
  PacketReader repeated(packet);
  assert(net::decode_transform_sparse(repeated, state, observer) == 0);
  assert((changes.counts == std::array<unsigned, 3>{1, 1, 1}));

  const auto invalid = coordinates(std::numeric_limits<float>::infinity(),
                                   std::numeric_limits<float>::denorm_min(), 1);
  PacketReader invalid_reader(invalid);
  assert(net::decode_transform_sparse(invalid_reader, state, observer) == 0);
  assert(state.x == 0.0f && state.y == 0.0f);
  assert(!std::signbit(state.x) && !std::signbit(state.y));
  assert((changes.counts == std::array<unsigned, 3>{2, 2, 1}));
  net::reset_world_transform(state);
  assert(state == WorldTransformState{});
}

void decoder_stops_before_unknown_payload_and_reports_truncation() {
  const std::array unknown{std::byte{30}, std::byte{0x99}, std::byte{1}};
  WorldTransformState state{};
  PacketReader reader(unknown);
  assert(net::decode_transform_sparse(reader, state) == 31);
  assert(!reader.failed() && reader.cursor() == 1);
  assert(state == WorldTransformState{});

  const std::array short_angle{std::byte{0xff}};
  PacketReader short_reader(short_angle);
  state.angle = 12.0;
  assert(net::decode_transform_field(short_reader, state, 32));
  assert(short_reader.failed() && short_reader.cursor() == 0);
  assert(state.angle == 0.0);
}

void sparse_truncation_keeps_reading_available_tags() {
  const WorldTransformState initial{11.0f, 22.0f, 33.0};
  auto state = initial;
  PacketReader empty({});
  assert(net::decode_transform_sparse(empty, state) == 0);
  assert(state == initial && empty.cursor() == 0 && empty.failed());

  const std::array missing_x{std::byte{28}};
  PacketReader missing(missing_x);
  assert(net::decode_transform_sparse(missing, state) == 0);
  assert((state == WorldTransformState{0.0f, 22.0f, 33.0}));
  assert(missing.cursor() == 1 && missing.failed());

  const std::array partial_x_then_y{std::byte{28}, std::byte{0}};
  PacketReader partial(partial_x_then_y);
  state = initial;
  assert(net::decode_transform_sparse(partial, state) == 0);
  assert((state == WorldTransformState{0.0f, 0.0f, 33.0}));
  assert(partial.cursor() == 2 && partial.failed());
}

double read_clock(void* context) noexcept {
  return *static_cast<double*>(context);
}

void world_state_queues_existing_animation_and_respects_generation() {
  WorldState state;
  const EntityHandle first{32769};
  const EntityHandle replacement{65537};
  assert(state.install(first) == WorldMutation::installed);
  const auto packet = coordinates(10.5f, -3.25f, 32768);
  const auto update = state.apply_transform_sparse(first, packet);
  assert(update.mutation == WorldMutation::updated);
  assert(update.unknown_field == 0 && !update.packet_failed);
  auto& component = *state.resolve(first)->transform;
  auto& animation = component.transform.animation;
  assert(animation.pending_x == 10.5);
  assert(animation.pending_y == -3.25);
  assert(animation.pending_angle == 32768.0 * angle_unit);
  assert(!component.transform.resolved);

  double now = 50.0;
  const ScalarClock clock{&now, read_clock};
  const TransformView view{.active_map = TransformMapId{7}};
  const auto pose = world::resolve_world(component.transform, view, clock);
  assert(pose.position.x == 10.5 && pose.position.y == -3.25);
  assert(pose.angle == static_cast<double>(
                           static_cast<float>(component.state.angle -
                                              0x1.921fb54442d18p+2)));
  assert(!animation.pending_x && !animation.pending_y && !animation.pending_angle);
  assert(component.transform.resolved);
  assert(state.apply_transform_sparse(first, packet).mutation == WorldMutation::updated);
  assert(!animation.pending_x && !animation.pending_y && !animation.pending_angle);
  assert(component.transform.resolved);

  const auto next = coordinates(20.0f, -3.25f, 32768);
  assert(state.apply_transform_sparse(first, next).mutation == WorldMutation::updated);
  assert(animation.pending_x == 20.0);
  assert(!animation.pending_y && !animation.pending_angle);
  assert(!component.transform.resolved);
  const auto ignored = state.apply_transform_sparse(replacement, packet);
  assert(ignored.mutation == WorldMutation::ignored);
  assert(state.install(replacement) == WorldMutation::installed);
  assert(!state.resolve(first));
  assert(state.resolve(replacement) && !state.resolve(replacement)->transform);
}

}  // namespace

int main() {
  fixed_u16_alignment_and_truncation();
  decoder_retains_absent_values_and_converts_angle();
  decoder_sanitizes_float32_and_notifies_only_changes();
  decoder_stops_before_unknown_payload_and_reports_truncation();
  sparse_truncation_keeps_reading_available_tags();
  world_state_queues_existing_animation_and_respects_generation();
}
