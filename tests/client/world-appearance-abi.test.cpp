#include "host/world_state_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using florr::client::core::LinearMemory;
namespace host = florr::client::host;

struct SparsePacket {
  std::vector<std::byte> bytes;
  std::uint32_t previous{};

  void variable(std::uint32_t value) {
    do {
      const auto part = value & 127u;
      value >>= 7;
      bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
    } while (value);
  }

  void field(std::uint32_t value) {
    assert(value > previous);
    variable((value - previous) ^ 1u);
    previous = value;
  }

  void byte(std::uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); }

  void finish() { variable(1); }
};

void lifecycle() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);

  SparsePacket radius;
  radius.field(19);
  radius.byte(12);
  radius.field(20);
  radius.bytes.push_back(std::byte{0});
  radius.bytes.push_back(std::byte{0});
  radius.bytes.push_back(std::byte{0x48});
  radius.bytes.push_back(std::byte{0x41});
  radius.finish();
  for (std::size_t index = 0; index < radius.bytes.size(); ++index) {
    bytes[64 + index] = radius.bytes[index];
  }
  assert(host::world_radius_sparse(memory, 32769, 64, radius.bytes.size()) == 2);
  assert(host::world_radius_present(32769) == 1);
  assert(host::world_radius_flags(32769) == 12);
  assert(host::world_radius_value(32769) == 12.5);
  assert(host::world_radius_target(32769) == 12.5);
  assert(host::world_radius_pending(32769) == 1);
  assert(host::world_radius_update_serial(32769) == 1);
  assert(host::world_radius_last_unknown_field() == 0);
  assert(host::world_radius_last_packet_failed() == 0);

  SparsePacket style;
  style.field(27);
  style.byte(4);
  style.field(28);
  style.byte(8);
  style.finish();
  for (std::size_t index = 0; index < style.bytes.size(); ++index) {
    bytes[96 + index] = style.bytes[index];
  }
  assert(host::world_style_sparse(memory, 32769, 96, style.bytes.size()) == 2);
  assert(host::world_style_present(32769) == 1);
  assert(host::world_style_layer(32769) == 4);
  assert(host::world_style_flags(32769) == 8);
  assert(host::world_style_visible(32769) == 1);
  assert(host::world_style_last_unknown_field() == 0);
  assert(host::world_style_last_packet_failed() == 0);

  SparsePacket unknown;
  unknown.field(1);
  unknown.byte(0xa5);
  for (std::size_t index = 0; index < unknown.bytes.size(); ++index) {
    bytes[128 + index] = unknown.bytes[index];
  }
  assert(host::world_radius_sparse(memory, 32769, 128, unknown.bytes.size()) == 2);
  assert(host::world_radius_last_unknown_field() == 1);
  assert(host::world_radius_last_packet_failed() == 0);

  SparsePacket truncated;
  truncated.field(20);
  for (std::size_t index = 0; index < truncated.bytes.size(); ++index) {
    bytes[160 + index] = truncated.bytes[index];
  }
  assert(host::world_radius_sparse(memory, 32769, 160, truncated.bytes.size()) == 2);
  assert(host::world_radius_last_packet_failed() == 1);
  assert(host::world_radius_last_unknown_field() == 0);

  host::reset_world_state_runtime();
  assert(host::world_radius_present(32769) == 0);
  assert(host::world_style_present(32769) == 0);
  assert(host::world_radius_last_unknown_field() == 0);
  assert(host::world_style_last_packet_failed() == 0);
}

}  // namespace

int main() {
  lifecycle();
}
