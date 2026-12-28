#include "net/player_byte_decode.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using florr::client::net::PacketReader;
using florr::client::net::PlayerByteField;
using florr::client::net::PlayerByteObserver;
using florr::client::net::PlayerByteState;
using florr::client::net::decode_player_byte_prefix;
using florr::client::net::decode_player_byte_sparse;
using florr::client::net::reset_player_byte_fields;

using Bytes = std::vector<std::byte>;

void variable(Bytes& bytes, std::uint32_t value) {
  do {
    const auto part = value & 127u;
    value >>= 7;
    bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
  } while (value);
}

struct Updates {
  std::array<PlayerByteField, 5> fields{};
  std::array<PlayerByteState, 5> states{};
  std::array<std::uint32_t, 5> cursors{};
  PacketReader& reader;
  std::size_t count{};

  static void changed(void* context, PlayerByteField field,
                      const PlayerByteState& state) noexcept {
    auto& updates = *static_cast<Updates*>(context);
    assert(updates.count < updates.fields.size());
    updates.fields[updates.count] = field;
    updates.states[updates.count] = state;
    updates.cursors[updates.count] = updates.reader.cursor();
    ++updates.count;
  }

  PlayerByteObserver observer() noexcept { return {this, changed}; }
};

void prefix_bytes() {
  for (std::uint32_t value = 0; value < 256; ++value) {
    Bytes bytes;
    variable(bytes, 0x12345678u);
    variable(bytes, 0x1ffu);
    bytes.push_back(static_cast<std::byte>(value));
    bytes.push_back(static_cast<std::byte>(255u - value));
    variable(bytes, 0xfedcba98u);
    PacketReader reader(bytes);
    PlayerByteState state;
    decode_player_byte_prefix(reader, state);
    assert(state == (PlayerByteState{.type = 0x5678,
                                    .rarity = 255,
                                    .gaze = static_cast<std::uint8_t>(value),
                                    .byte = static_cast<std::uint8_t>(255u - value),
                                    .flags = 0xfedcba98u}));
    assert(reader.cursor() == bytes.size());
    assert(reader.bit_cursor() == 0);
    assert(!reader.failed());
  }
}

void prefix_incremental() {
  const std::array bytes{std::byte{0xa5}, std::byte{0x81}, std::byte{1},
                         std::byte{2},    std::byte{3},    std::byte{4},
                         std::byte{5}};
  PacketReader reader(bytes, 0, 4);
  const PlayerByteState initial{
      .type = 50, .rarity = 51, .gaze = 52, .byte = 53, .flags = 54};
  auto state = initial;
  Updates updates{.reader = reader};
  decode_player_byte_prefix(reader, state, updates.observer());
  assert(updates.count == 5);
  assert(updates.fields ==
         (std::array{PlayerByteField::type, PlayerByteField::rarity,
                     PlayerByteField::gaze, PlayerByteField::byte,
                     PlayerByteField::flags}));
  assert(updates.cursors == (std::array<std::uint32_t, 5>{3, 4, 5, 6, 7}));
  auto expected = initial;
  expected.type = 129;
  assert(updates.states[0] == expected);
  expected.rarity = 2;
  assert(updates.states[1] == expected);
  expected.gaze = 3;
  assert(updates.states[2] == expected);
  expected.byte = 4;
  assert(updates.states[3] == expected);
  expected.flags = 5;
  assert(updates.states[4] == expected);
  assert(state == expected);
  assert(reader.bit_cursor() == 0 && !reader.failed());
}

void truncated_prefix() {
  const std::array bytes{std::byte{1},    std::byte{2},    std::byte{3},
                         std::byte{4},    std::byte{0x81}, std::byte{0x82},
                         std::byte{0x83}, std::byte{0x84}, std::byte{0xff}};
  constexpr std::array<std::uint32_t, 6> partial{
      0, 1, 257, 49409, 8438017, 4034969857u};
  for (std::size_t count = 0; count <= 5; ++count) {
    PacketReader reader(std::span(bytes).first(4 + count));
    PlayerByteState state{.flags = 99};
    decode_player_byte_prefix(reader, state);
    assert(state.type == 1 && state.rarity == 2);
    assert(state.gaze == 3 && state.byte == 4);
    assert(state.flags == partial[count]);
    assert(reader.cursor() == 4 + count);
    assert(reader.failed());
  }

  const std::array type_only{std::byte{0x81}};
  PacketReader reader(type_only);
  PlayerByteState state{.type = 50, .rarity = 51, .gaze = 52, .byte = 53, .flags = 54};
  decode_player_byte_prefix(reader, state);
  assert(state == (PlayerByteState{.type = 1}));
  assert(reader.cursor() == 1 && reader.failed());

  PacketReader empty({});
  decode_player_byte_prefix(empty, state);
  assert(state == (PlayerByteState{.type = 0}));
  assert(empty.cursor() == 0 && empty.failed());
}

void sparse_fields() {
  for (std::uint32_t value = 0; value < 256; ++value) {
    Bytes bytes{std::byte{7}, static_cast<std::byte>(value), std::byte{0},
                static_cast<std::byte>(255u - value), std::byte{0}};
    variable(bytes, 0x81234567u);
    bytes.push_back(std::byte{1});
    PacketReader reader(bytes);
    PlayerByteState state{.type = 513, .rarity = 9};
    Updates updates{.reader = reader};
    assert(decode_player_byte_sparse(reader, state, updates.observer()) == 0);
    assert(state == (PlayerByteState{.type = 513,
                                    .rarity = 9,
                                    .gaze = static_cast<std::uint8_t>(value),
                                    .byte = static_cast<std::uint8_t>(255u - value),
                                    .flags = 0x81234567u}));
    assert(updates.count == 3);
    assert(updates.fields[0] == PlayerByteField::gaze);
    assert(updates.fields[1] == PlayerByteField::byte);
    assert(updates.fields[2] == PlayerByteField::flags);
    assert(reader.cursor() == bytes.size() && !reader.failed());
  }
}

void sparse_partial_state() {
  const PlayerByteState initial{
      .type = 1000, .rarity = 13, .gaze = 20, .byte = 30, .flags = 40};
  const std::array unknown{std::byte{7}, std::byte{91}, std::byte{2},
                           std::byte{0xfe}, std::byte{1}};
  PacketReader reader(unknown);
  auto state = initial;
  assert(decode_player_byte_sparse(reader, state) == 9);
  auto expected = initial;
  expected.gaze = 91;
  assert(state == expected);
  assert(reader.cursor() == 3 && !reader.failed());
  assert(reader.read_byte() == 0xfe);

  const std::array terminator{std::byte{1}, std::byte{99}};
  PacketReader terminated(terminator);
  assert(decode_player_byte_sparse(terminated, state) == 0);
  assert(state == expected);
  assert(terminated.cursor() == 1 && !terminated.failed());

  const std::array truncated{std::byte{9}, std::byte{0x81}};
  PacketReader partial(truncated);
  state = initial;
  assert(decode_player_byte_sparse(partial, state) == 0);
  expected = initial;
  expected.flags = 1;
  assert(state == expected);
  assert(partial.cursor() == 2 && partial.failed());

  const std::array gaze_only{std::byte{7}};
  PacketReader missing(gaze_only);
  state = initial;
  assert(decode_player_byte_sparse(missing, state) == 0);
  expected = initial;
  expected.gaze = 0;
  assert(state == expected);
  assert(missing.cursor() == 1 && missing.failed());

  PacketReader empty({});
  state = initial;
  assert(decode_player_byte_sparse(empty, state) == 0);
  assert(state == initial);
  assert(empty.cursor() == 0 && empty.failed());
}

void sparse_delta_boundaries() {
  const std::array terminator{std::byte{1}, std::byte{99}};
  PacketReader terminated(terminator);
  assert(terminated.read_sparse_delta() == 0);
  assert(terminated.cursor() == 1 && !terminated.failed());
  assert(terminated.read_byte() == 99);

  const std::array partial{std::byte{0x80}};
  PacketReader truncated(partial);
  assert(truncated.read_sparse_delta() == 1);
  assert(truncated.cursor() == 1 && truncated.failed());
  assert(truncated.read_sparse_delta() == 0);
  assert(truncated.cursor() == 1);

  const std::array partial_terminator{std::byte{0x81}};
  PacketReader truncated_terminator(partial_terminator);
  assert(truncated_terminator.read_sparse_delta() == 0);
  assert(truncated_terminator.failed());

  const std::array overflow{std::byte{0x80}, std::byte{0x80}, std::byte{0x80},
                            std::byte{0x80}, std::byte{0x10}, std::byte{1},
                            std::byte{99}};
  PacketReader overflowing(overflow);
  assert(overflowing.read_sparse_delta() == 1);
  assert(overflowing.cursor() == 5 && overflowing.failed());
  assert(overflowing.read_sparse_delta() == 0);
  assert(overflowing.cursor() == 6 && overflowing.read_byte() == 99);

  const std::array aligned{std::byte{0xa5}, std::byte{7}, std::byte{99}};
  PacketReader bit_aligned(aligned, 0, 4);
  assert(bit_aligned.read_sparse_delta() == 6);
  assert(bit_aligned.cursor() == 2 && bit_aligned.bit_cursor() == 0);
  assert(bit_aligned.read_byte() == 99 && !bit_aligned.failed());

  PacketReader empty({});
  assert(empty.read_sparse_delta() == 0);
  assert(empty.cursor() == 0 && empty.failed());
}

void reset_state() {
  PlayerByteState state{
      .type = 65535, .rarity = 255, .gaze = 255, .byte = 255, .flags = 0xffffffffu};
  reset_player_byte_fields(state);
  assert(state == (PlayerByteState{.type = 1}));
  reset_player_byte_fields(state);
  assert(state == (PlayerByteState{.type = 1}));
}

}  // namespace

int main() {
  prefix_bytes();
  prefix_incremental();
  truncated_prefix();
  sparse_fields();
  sparse_partial_state();
  sparse_delta_boundaries();
  reset_state();
}
