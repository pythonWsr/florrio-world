#include "host/world_state_abi.hpp"
#include "render/web_render.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

using florr::client::core::LinearMemory;
namespace host = florr::client::host;

void full_and_sparse() {
  std::array<std::byte, 512> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  assert(host::world_entity_install(32769) == 0);
  assert(host::world_entity_count() == 1);

  const std::array full{std::byte{1}, std::byte{2}, std::byte{3},
                        std::byte{4}, std::byte{5}};
  for (std::size_t index = 0; index < full.size(); ++index) {
    bytes[64 + index] = full[index];
  }
  assert(host::world_player_full(memory, 32769, 64, full.size()) == 2);
  assert(host::world_player_byte(32769) == 4);
  assert(host::world_player_owner(32769) == 32769);

  const std::array sparse{std::byte{7},  std::byte{91}, std::byte{0},
                          std::byte{173}, std::byte{0}, std::byte{0x81},
                          std::byte{0x24}, std::byte{1}};
  for (std::size_t index = 0; index < sparse.size(); ++index) {
    bytes[96 + index] = sparse[index];
  }
  assert(host::world_player_sparse(memory, 32769, 96, sparse.size()) == 2);
  assert(host::world_player_last_unknown_field() == 0);
  assert(host::world_player_last_packet_failed() == 0);
  assert(host::world_player_byte(32769) == 173);

  assert(host::world_entity_install(32770) == 1);
  assert(host::world_player_set_owner(32769, 32770) == 1);
  assert(host::world_player_owner(32769) == 32770);
  assert(host::world_player_set_owner(32769, 32771) == 0);
}

void references_and_reset() {
  std::array<std::byte, 512> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  assert(host::world_entity_install(32770) == 1);
  assert(host::world_entity_install(32771) == 1);
  memory.store<std::uint32_t>(128, 0, 32769);
  memory.store<std::uint32_t>(128, 4, 32770);
  memory.store<std::uint32_t>(128, 8, 32770);
  assert(host::world_set_selection(memory, 32769, 128, 3) == 1);
  assert(host::world_selection_count() == 2);
  assert(host::world_primary_handle() == 32769);
  assert(host::world_set_collection(memory, 128, 3) == 1);
  assert(host::world_collection_count() == 2);
  assert(host::world_set_group(0, 32771, 1) == 1);
  assert(host::world_group_active(0) == 1);
  assert(host::world_set_current_map(32769, 1) == 1);
  assert(host::world_current_map_ready() == 1);
  assert(host::world_frame_count() == 3);
  assert(host::world_frame_handle(0) == 32769);

  assert(host::world_entity_remove(32769) == 3);
  assert(host::world_entity_contains(32769) == 0);
  assert(host::world_primary_handle() == 0);
  assert(host::world_selection_count() == 1);
  assert(host::world_collection_count() == 1);
  assert(host::world_current_map_ready() == 0);
  assert(host::world_frame_handle(0) == 32770);
  assert(host::world_entity_remove(65537) == 0);

  host::reset_world_state_runtime();
  assert(host::world_entity_count() == 0);
  assert(host::world_frame_count() == 0);
}

void vitals_lifecycle() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  const std::array packet{
      std::byte{0}, std::byte{200},
      std::byte{0}, std::byte{17},
      std::byte{0}, std::byte{2},
      std::byte{9}, std::byte{255},
      std::byte{1},
  };
  for (std::size_t index = 0; index < packet.size(); ++index) {
    bytes[64 + index] = packet[index];
  }
  assert(host::world_vitals_sparse(memory, 32769, 64, packet.size()) == 2);
  assert(host::world_vitals_present(32769) == 1);
  assert(host::world_vitals_health(32769) == 200);
  assert(host::world_vitals_shield(32769) == 17);
  assert(host::world_vitals_flags(32769) == 2);
  assert(host::world_vitals_health_flags(32769) == 2);
  assert(host::world_vitals_mana(32769) == 255);
  assert(host::world_vitals_last_unknown_field() == 0);
  assert(host::world_vitals_last_packet_failed() == 0);

  const std::array unknown{std::byte{4}, std::byte{0x99}, std::byte{1}};
  for (std::size_t index = 0; index < unknown.size(); ++index) {
    bytes[96 + index] = unknown[index];
  }
  assert(host::world_vitals_sparse(memory, 32769, 96, unknown.size()) == 2);
  assert(host::world_vitals_last_unknown_field() == 5);
  assert(host::world_vitals_health(32769) == 200);

  assert(host::world_entity_install(65537) == 1);
  assert(host::world_vitals_present(65537) == 0);
  assert(host::world_vitals_sparse(memory, 65537, 64, packet.size()) == 2);
  assert(host::world_vitals_health(65537) == 200);
  host::reset_world_state_runtime();
  assert(host::world_vitals_present(32769) == 0);
}

void transform_lifecycle() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  const std::array packet{
      std::byte{28}, std::byte{0}, std::byte{0}, std::byte{0x28}, std::byte{0x41},
      std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0x50}, std::byte{0xc0},
      std::byte{3}, std::byte{0xff}, std::byte{0xff}, std::byte{1},
  };
  for (std::size_t index = 0; index < packet.size(); ++index) {
    bytes[64 + index] = packet[index];
  }
  assert(host::world_transform_sparse(memory, 32769, 64, packet.size()) == 2);
  assert(host::world_transform_present(32769) == 1);
  assert(host::world_transform_x(32769) == 10.5);
  assert(host::world_transform_y(32769) == -3.25);
  assert(host::world_transform_angle(32769) == 0x1.921fb54442d18p+2);
  assert(host::world_transform_last_unknown_field() == 0);
  assert(host::world_transform_last_packet_failed() == 0);
  const std::array unknown{std::byte{30}, std::byte{0x99}, std::byte{1}};
  for (std::size_t index = 0; index < unknown.size(); ++index) {
    bytes[96 + index] = unknown[index];
  }
  assert(host::world_transform_sparse(memory, 32769, 96, unknown.size()) == 2);
  assert(host::world_transform_last_unknown_field() == 31);
  assert(host::world_transform_x(32769) == 10.5);
  assert(host::world_transform_sparse(memory, 32769, 64, 2) == 2);
  assert(host::world_transform_last_packet_failed() == 1);

  assert(host::world_entity_install(65537) == 1);
  assert(host::world_transform_present(65537) == 0);
  assert(host::world_transform_present(32769) == 0);
  assert(host::world_transform_x(32769) == 0.0);
  host::reset_world_state_runtime();
  assert(host::world_transform_last_unknown_field() == 0);
  assert(host::world_transform_last_packet_failed() == 0);
}

void recharge_lifecycle() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  assert(host::world_recharge_present(32769) == 0);
  const std::array packet{
      std::byte{20}, std::byte{0xac}, std::byte{2},
      std::byte{3}, std::byte{109},
      std::byte{0}, std::byte{7}, std::byte{1},
  };
  for (std::size_t index = 0; index < packet.size(); ++index) {
    bytes[64 + index] = packet[index];
  }
  assert(host::world_recharge_sparse(memory, 32769, 64, packet.size()) == 2);
  assert(host::world_recharge_present(32769) == 1);
  assert(host::world_recharge_counter(32769) == 300);
  assert(host::world_recharge_health(32769) == 109);
  assert(host::world_recharge_index(32769) == 7);
  assert(host::world_recharge_last_unknown_field() == 0);
  assert(host::world_recharge_last_packet_failed() == 0);

  const std::array unknown{std::byte{23}, std::byte{0x99}, std::byte{1}};
  for (std::size_t index = 0; index < unknown.size(); ++index) {
    bytes[96 + index] = unknown[index];
  }
  assert(host::world_recharge_sparse(memory, 32769, 96, unknown.size()) == 2);
  assert(host::world_recharge_last_unknown_field() == 22);
  assert(host::world_recharge_counter(32769) == 300);
  bytes[128] = std::byte{20};
  bytes[129] = std::byte{0x80};
  assert(host::world_recharge_sparse(memory, 32769, 128, 2) == 2);
  assert(host::world_recharge_last_packet_failed() == 1);

  assert(host::world_entity_install(65537) == 1);
  assert(host::world_recharge_present(32769) == 0);
  assert(host::world_recharge_present(65537) == 0);
  assert(host::world_recharge_sparse(memory, 32769, 64, packet.size()) == 0);
  assert(host::world_recharge_sparse(memory, 65537, 64, packet.size()) == 2);
  assert(host::world_recharge_counter(65537) == 300);
  host::reset_world_state_runtime();
  assert(host::world_recharge_present(65537) == 0);
  assert(host::world_recharge_last_unknown_field() == 0);
  assert(host::world_recharge_last_packet_failed() == 0);
}

void web_lifecycle() {
  host::reset_world_state_runtime();
  assert(host::world_entity_install(32769) == 1);
  assert(host::world_entity_install(32770) == 1);
  host::world_web_begin_update();
  assert(host::world_web_attach(32769, 1) == 1);
  assert(host::world_web_attach(32770, 2) == 1);
  assert(host::world_web_count() == 2);
  assert(host::world_web_handle(0) == 32769);
  assert(host::world_web_handle(1) == 32770);
  assert(host::world_web_present(32769) == 1);
  assert(host::world_web_value(32769) == 1);
  const auto* rendered =
      host::world_web_render(32769, 16.0f, 25.5f, 1.0, 1, 0, 0.0f, 0.0f);
  assert(rendered && rendered->bytes != 0);
  const auto* empty =
      host::world_web_render(32771, 16.0f, 25.5f, 1.0, 1, 0, 0.0f, 0.0f);
  assert(empty && empty->bytes == 15);
  assert(empty->data[0] == 3 && empty->data[5] == 14 && empty->data[10] == 4);
  assert(host::world_web_sparse(32769, 255) == 2);
  assert(host::world_web_value(32769) == 255);
  assert(host::world_web_remove(32769) == 3);
  assert(host::world_web_count() == 1);
  assert(host::world_web_handle(0) == 32770);
  assert(host::world_web_remove(32769) == 0);
  assert(host::world_web_remove(2) == 4);
  assert(host::world_entity_install(65538) == 1);
  assert(host::world_web_sparse(65538, 7) == 1);
  assert(host::world_web_value(65538) == 7);
  assert(host::world_web_remove(32770) == 0);
  host::reset_world_state_runtime();
  assert(host::world_web_count() == 0);
}

}  // namespace

int main() {
  full_and_sparse();
  references_and_reset();
  vitals_lifecycle();
  recharge_lifecycle();
  transform_lifecycle();
  web_lifecycle();
}
