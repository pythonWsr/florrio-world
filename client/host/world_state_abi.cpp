#include "host/world_state_abi.hpp"

#include "net/packet_reader.hpp"
#include "render/web_render.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace florr::client::host {
namespace {

world::WorldState state;
world::WorldSparseUpdate last_entity_update;
std::uint32_t last_unknown_field{};
bool last_packet_failed{};
std::uint32_t last_vitals_unknown_field{};
bool last_vitals_packet_failed{};
std::uint32_t last_recharge_unknown_field{};
bool last_recharge_packet_failed{};
std::uint32_t last_transform_unknown_field{};
bool last_transform_packet_failed{};
std::uint32_t last_radius_unknown_field{};
bool last_radius_packet_failed{};
std::uint32_t last_style_unknown_field{};
bool last_style_packet_failed{};
std::vector<world::EntityHandle> frame_cache;

std::optional<world::EntityHandle> optional_handle(std::uint32_t value) noexcept {
  if (!value) return std::nullopt;
  return world::EntityHandle{value};
}

std::span<const world::EntityHandle> handle_values(
    core::LinearMemory memory, std::uint32_t values, std::uint32_t count,
    std::vector<world::EntityHandle>& owned) {
  owned.clear();
  owned.reserve(count);
  for (std::uint32_t index = 0; index < count; ++index) {
    owned.emplace_back(memory.load<std::uint32_t>(values, index * sizeof(std::uint32_t)));
  }
  return owned;
}

std::uint32_t mutation(world::WorldMutation value) noexcept {
  return static_cast<std::uint32_t>(value);
}

void remember(const world::PlayerByteUpdate& result) noexcept {
  last_unknown_field = result.unknown_field;
  last_packet_failed = result.packet_failed;
}

void invalidate_frame_cache() noexcept {
  frame_cache.clear();
}

}  // namespace

world::WorldState& world_state_runtime() noexcept { return state; }

void reset_world_state_runtime() noexcept {
  state.reset();
  last_entity_update = {};
  last_unknown_field = 0;
  last_packet_failed = false;
  last_vitals_unknown_field = 0;
  last_vitals_packet_failed = false;
  last_recharge_unknown_field = 0;
  last_recharge_packet_failed = false;
  last_transform_unknown_field = 0;
  last_transform_packet_failed = false;
  last_radius_unknown_field = 0;
  last_radius_packet_failed = false;
  last_style_unknown_field = 0;
  last_style_packet_failed = false;
  frame_cache.clear();
}

std::uint32_t world_entity_install(std::uint32_t handle) noexcept {
  const auto result = state.install(world::EntityHandle{handle});
  invalidate_frame_cache();
  return mutation(result);
}

std::uint32_t world_entity_remove(std::uint32_t handle) noexcept {
  const auto result = state.remove(world::EntityHandle{handle});
  invalidate_frame_cache();
  return mutation(result);
}

std::uint32_t world_entity_contains(std::uint32_t handle) noexcept {
  return state.contains(world::EntityHandle{handle}) ? 1u : 0u;
}

std::uint32_t world_entity_count() noexcept {
  return static_cast<std::uint32_t>(state.entity_count());
}

std::uint32_t world_entity_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept {
  last_entity_update = state.apply_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  return mutation(last_entity_update.mutation);
}

std::uint32_t world_entity_last_unknown_field() noexcept {
  return last_entity_update.unknown_field;
}

std::uint32_t world_entity_last_packet_failed() noexcept {
  return last_entity_update.packet_failed ? 1u : 0u;
}

std::uint32_t world_entity_last_packet_cursor() noexcept {
  return last_entity_update.cursor;
}

std::uint32_t world_player_full(core::LinearMemory memory,
                                std::uint32_t handle, std::uint32_t input,
                                std::uint32_t length) noexcept {
  const auto result = state.apply_player_prefix(
      world::EntityHandle{handle}, memory.region(input, length));
  remember(result);
  return mutation(result.mutation);
}

std::uint32_t world_player_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept {
  const auto result = state.apply_player_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  remember(result);
  return mutation(result.mutation);
}

std::uint32_t world_player_byte(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->player ? entity->player->state.byte : 0;
}

std::uint32_t world_player_owner(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->player ? entity->player->owner.value() : 0;
}

std::uint32_t world_player_set_owner(std::uint32_t handle,
                                     std::uint32_t owner) noexcept {
  return state.set_player_owner(world::EntityHandle{handle},
                                optional_handle(owner))
             ? 1u
             : 0u;
}

std::uint32_t world_player_last_unknown_field() noexcept {
  return last_unknown_field;
}

std::uint32_t world_player_last_packet_failed() noexcept {
  return last_packet_failed ? 1u : 0u;
}

std::uint32_t world_vitals_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept {
  const auto result = state.apply_vitals_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  last_vitals_unknown_field = result.unknown_field;
  last_vitals_packet_failed = result.packet_failed;
  return mutation(result.mutation);
}

std::uint32_t world_vitals_present(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->vitals ? 1u : 0u;
}

std::uint32_t world_vitals_health(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->vitals ? entity->vitals->state.health : 0;
}

std::uint32_t world_vitals_shield(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->vitals ? entity->vitals->state.shield : 0;
}

std::uint32_t world_vitals_flags(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->vitals ? entity->vitals->state.health_flags : 0;
}

std::uint32_t world_vitals_health_flags(std::uint32_t handle) noexcept {
  return world_vitals_flags(handle);
}

std::uint32_t world_vitals_mana(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->vitals ? entity->vitals->state.mana : 0;
}

std::uint32_t world_vitals_last_unknown_field() noexcept {
  return last_vitals_unknown_field;
}

std::uint32_t world_vitals_last_packet_failed() noexcept {
  return last_vitals_packet_failed ? 1u : 0u;
}

std::uint32_t world_recharge_sparse(core::LinearMemory memory,
                                    std::uint32_t handle, std::uint32_t input,
                                    std::uint32_t length) noexcept {
  const auto result = state.apply_recharge_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  last_recharge_unknown_field = result.unknown_field;
  last_recharge_packet_failed = result.packet_failed;
  return mutation(result.mutation);
}

std::uint32_t world_recharge_present(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->recharge ? 1u : 0u;
}

std::uint32_t world_recharge_counter(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->recharge ? entity->recharge->state.slot_counter : 0;
}

std::uint32_t world_recharge_health(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->recharge ? entity->recharge->state.slot_health : 0;
}

std::uint32_t world_recharge_index(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->recharge ? entity->recharge->state.slot_index : 0;
}

std::uint32_t world_recharge_last_unknown_field() noexcept {
  return last_recharge_unknown_field;
}

std::uint32_t world_recharge_last_packet_failed() noexcept {
  return last_recharge_packet_failed ? 1u : 0u;
}

std::uint32_t world_transform_sparse(
    core::LinearMemory memory, std::uint32_t handle, std::uint32_t input,
    std::uint32_t length) noexcept {
  const auto result = state.apply_transform_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  last_transform_unknown_field = result.unknown_field;
  last_transform_packet_failed = result.packet_failed;
  return mutation(result.mutation);
}

std::uint32_t world_transform_present(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->transform ? 1u : 0u;
}

double world_transform_x(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->transform ? entity->transform->state.x : 0.0;
}

double world_transform_y(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->transform ? entity->transform->state.y : 0.0;
}

double world_transform_angle(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->transform ? entity->transform->state.angle : 0.0;
}

std::uint32_t world_transform_last_unknown_field() noexcept {
  return last_transform_unknown_field;
}

std::uint32_t world_transform_last_packet_failed() noexcept {
  return last_transform_packet_failed ? 1u : 0u;
}

std::uint32_t world_radius_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept {
  const auto result = state.apply_radius_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  last_radius_unknown_field = result.unknown_field;
  last_radius_packet_failed = result.packet_failed;
  return mutation(result.mutation);
}

std::uint32_t world_radius_present(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius ? 1u : 0u;
}

std::uint32_t world_radius_flags(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius ? entity->radius->state.flags : 0;
}

double world_radius_value(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius ? entity->radius->state.radius : 0.0;
}

double world_radius_target(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius ? entity->radius->animation.target : 0.0;
}

std::uint32_t world_radius_pending(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius && entity->radius->pending ? 1u : 0u;
}

std::uint32_t world_radius_update_serial(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->radius ? entity->radius->update_serial : 0;
}

std::uint32_t world_radius_last_unknown_field() noexcept {
  return last_radius_unknown_field;
}

std::uint32_t world_radius_last_packet_failed() noexcept {
  return last_radius_packet_failed ? 1u : 0u;
}

std::uint32_t world_style_sparse(core::LinearMemory memory,
                                 std::uint32_t handle, std::uint32_t input,
                                 std::uint32_t length) noexcept {
  const auto result = state.apply_style_sparse(
      world::EntityHandle{handle}, memory.region(input, length));
  last_style_unknown_field = result.unknown_field;
  last_style_packet_failed = result.packet_failed;
  return mutation(result.mutation);
}

std::uint32_t world_style_present(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->style ? 1u : 0u;
}

std::uint32_t world_style_layer(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->style ? entity->style->state.layer : 0;
}

std::uint32_t world_style_flags(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->style ? entity->style->state.flags : 0;
}

std::uint32_t world_style_visible(std::uint32_t handle) noexcept {
  const auto* entity = state.resolve(world::EntityHandle{handle});
  return entity && entity->style && entity->style->visible ? 1u : 0u;
}

std::uint32_t world_style_last_unknown_field() noexcept {
  return last_style_unknown_field;
}

std::uint32_t world_style_last_packet_failed() noexcept {
  return last_style_packet_failed ? 1u : 0u;
}

std::uint32_t world_web_attach(std::uint32_t handle,
                               std::uint32_t value) noexcept {
  const auto result =
      state.install_web(world::EntityHandle{handle}, static_cast<std::uint8_t>(value));
  return mutation(result);
}

std::uint32_t world_web_sparse(std::uint32_t handle,
                               std::uint32_t value) noexcept {
  const auto result =
      state.set_web_value(world::EntityHandle{handle}, static_cast<std::uint8_t>(value));
  return mutation(result);
}

void world_web_begin_update() noexcept { state.begin_web_update(); }

std::uint32_t world_web_remove(std::uint32_t handle) noexcept {
  return mutation(state.remove_web(world::EntityHandle{handle}));
}

std::uint32_t world_web_present(std::uint32_t handle) noexcept {
  return state.has_web(world::EntityHandle{handle}) ? 1u : 0u;
}

std::uint32_t world_web_value(std::uint32_t handle) noexcept {
  return state.web_value(world::EntityHandle{handle});
}

std::uint32_t world_web_count() noexcept {
  return static_cast<std::uint32_t>(state.web_count());
}

std::uint32_t world_web_handle(std::uint32_t index) noexcept {
  return state.web_handle(index).value_or(world::EntityHandle{}).value();
}

const render::WebRenderCommands* world_web_render(
    std::uint32_t handle, float elapsed_ms, float radius, double parent_alpha,
    std::uint32_t style_visible, std::uint32_t arriving, float root_x,
    float root_y) noexcept {
  auto* component = state.web_for_draw(world::EntityHandle{handle});
  if (!component) {
    return &render::render_web_empty_frame();
  }
  return &render::render_web_frame(
      component->animation, elapsed_ms, radius, parent_alpha, component->value,
      style_visible != 0, arriving != 0, root_x, root_y);
}

std::uint32_t world_set_primary(std::uint32_t handle) noexcept {
  const auto changed = state.set_primary(optional_handle(handle));
  if (changed) invalidate_frame_cache();
  return changed ? 1u : 0u;
}

std::uint32_t world_set_selection(core::LinearMemory memory,
                                  std::uint32_t primary,
                                  std::uint32_t values,
                                  std::uint32_t count) noexcept {
  std::vector<world::EntityHandle> owned;
  const auto handles = handle_values(memory, values, count, owned);
  const auto changed = state.set_selection(optional_handle(primary), handles);
  if (changed) invalidate_frame_cache();
  return changed ? 1u : 0u;
}

std::uint32_t world_set_collection(core::LinearMemory memory,
                                   std::uint32_t values,
                                   std::uint32_t count) noexcept {
  std::vector<world::EntityHandle> owned;
  const auto handles = handle_values(memory, values, count, owned);
  const auto changed = state.set_collection(handles);
  if (changed) invalidate_frame_cache();
  return changed ? 1u : 0u;
}

std::uint32_t world_set_group(std::uint32_t index, std::uint32_t handle,
                              std::uint32_t active) noexcept {
  const auto changed = state.set_group(index, optional_handle(handle), active != 0);
  if (changed) invalidate_frame_cache();
  return changed ? 1u : 0u;
}

std::uint32_t world_set_current_map(std::uint32_t handle,
                                    std::uint32_t ready) noexcept {
  return state.set_current_map(optional_handle(handle), ready != 0) ? 1u : 0u;
}

std::uint32_t world_current_map_ready() noexcept {
  return state.current_map_ready() ? 1u : 0u;
}

std::uint32_t world_primary_handle() noexcept {
  return state.primary().value_or(world::EntityHandle{}).value();
}

std::uint32_t world_selection_count() noexcept {
  return static_cast<std::uint32_t>(state.selection().size());
}

std::uint32_t world_selection_handle(std::uint32_t index) noexcept {
  const auto values = state.selection();
  return index < values.size() ? values[index].value() : 0;
}

std::uint32_t world_collection_count() noexcept {
  return static_cast<std::uint32_t>(state.collection().size());
}

std::uint32_t world_collection_handle(std::uint32_t index) noexcept {
  const auto values = state.collection();
  return index < values.size() ? values[index].value() : 0;
}

std::uint32_t world_group_handle(std::uint32_t index) noexcept {
  return state.group(index).value_or(world::EntityHandle{}).value();
}

std::uint32_t world_group_active(std::uint32_t index) noexcept {
  return state.group_active(index) ? 1u : 0u;
}

std::uint32_t world_frame_count() noexcept {
  frame_cache = state.frame_entities();
  return static_cast<std::uint32_t>(frame_cache.size());
}

std::uint32_t world_frame_handle(std::uint32_t index) noexcept {
  if (index >= frame_cache.size()) frame_cache = state.frame_entities();
  return index < frame_cache.size() ? frame_cache[index].value() : 0;
}

}  // namespace florr::client::host

extern "C" {

__attribute__((export_name("world_state_reset")))
void world_state_reset() {
  florr::client::host::reset_world_state_runtime();
}

__attribute__((export_name("world_entity_install")))
std::uint32_t world_entity_install(std::uint32_t handle) {
  return florr::client::host::world_entity_install(handle);
}

__attribute__((export_name("world_entity_remove")))
std::uint32_t world_entity_remove(std::uint32_t handle) {
  return florr::client::host::world_entity_remove(handle);
}

__attribute__((export_name("world_entity_contains")))
std::uint32_t world_entity_contains(std::uint32_t handle) {
  return florr::client::host::world_entity_contains(handle);
}

__attribute__((export_name("world_entity_count")))
std::uint32_t world_entity_count() {
  return florr::client::host::world_entity_count();
}

__attribute__((export_name("world_entity_sparse")))
std::uint32_t world_entity_sparse(std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) {
  return florr::client::host::world_entity_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_entity_last_unknown_field")))
std::uint32_t world_entity_last_unknown_field() {
  return florr::client::host::world_entity_last_unknown_field();
}

__attribute__((export_name("world_entity_last_packet_failed")))
std::uint32_t world_entity_last_packet_failed() {
  return florr::client::host::world_entity_last_packet_failed();
}

__attribute__((export_name("world_entity_last_packet_cursor")))
std::uint32_t world_entity_last_packet_cursor() {
  return florr::client::host::world_entity_last_packet_cursor();
}

__attribute__((export_name("world_player_full")))
std::uint32_t world_player_full(std::uint32_t handle, std::uint32_t input,
                                std::uint32_t length) {
  return florr::client::host::world_player_full(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_player_sparse")))
std::uint32_t world_player_sparse(std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) {
  return florr::client::host::world_player_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_player_byte")))
std::uint32_t world_player_byte(std::uint32_t handle) {
  return florr::client::host::world_player_byte(handle);
}

__attribute__((export_name("world_player_owner")))
std::uint32_t world_player_owner(std::uint32_t handle) {
  return florr::client::host::world_player_owner(handle);
}

__attribute__((export_name("world_player_set_owner")))
std::uint32_t world_player_set_owner(std::uint32_t handle,
                                     std::uint32_t owner) {
  return florr::client::host::world_player_set_owner(handle, owner);
}

__attribute__((export_name("world_player_last_unknown_field")))
std::uint32_t world_player_last_unknown_field() {
  return florr::client::host::world_player_last_unknown_field();
}

__attribute__((export_name("world_player_last_packet_failed")))
std::uint32_t world_player_last_packet_failed() {
  return florr::client::host::world_player_last_packet_failed();
}

__attribute__((export_name("world_vitals_sparse")))
std::uint32_t world_vitals_sparse(std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) {
  return florr::client::host::world_vitals_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_vitals_present")))
std::uint32_t world_vitals_present(std::uint32_t handle) {
  return florr::client::host::world_vitals_present(handle);
}

__attribute__((export_name("world_vitals_health")))
std::uint32_t world_vitals_health(std::uint32_t handle) {
  return florr::client::host::world_vitals_health(handle);
}

__attribute__((export_name("world_vitals_shield")))
std::uint32_t world_vitals_shield(std::uint32_t handle) {
  return florr::client::host::world_vitals_shield(handle);
}

__attribute__((export_name("world_vitals_flags")))
std::uint32_t world_vitals_flags(std::uint32_t handle) {
  return florr::client::host::world_vitals_flags(handle);
}

__attribute__((export_name("world_vitals_health_flags")))
std::uint32_t world_vitals_health_flags(std::uint32_t handle) {
  return florr::client::host::world_vitals_health_flags(handle);
}

__attribute__((export_name("world_vitals_mana")))
std::uint32_t world_vitals_mana(std::uint32_t handle) {
  return florr::client::host::world_vitals_mana(handle);
}

__attribute__((export_name("world_vitals_last_unknown_field")))
std::uint32_t world_vitals_last_unknown_field() {
  return florr::client::host::world_vitals_last_unknown_field();
}

__attribute__((export_name("world_vitals_last_packet_failed")))
std::uint32_t world_vitals_last_packet_failed() {
  return florr::client::host::world_vitals_last_packet_failed();
}

__attribute__((export_name("world_recharge_sparse")))
std::uint32_t world_recharge_sparse(std::uint32_t handle, std::uint32_t input,
                                    std::uint32_t length) {
  return florr::client::host::world_recharge_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_recharge_present")))
std::uint32_t world_recharge_present(std::uint32_t handle) {
  return florr::client::host::world_recharge_present(handle);
}

__attribute__((export_name("world_recharge_counter")))
std::uint32_t world_recharge_counter(std::uint32_t handle) {
  return florr::client::host::world_recharge_counter(handle);
}

__attribute__((export_name("world_recharge_health")))
std::uint32_t world_recharge_health(std::uint32_t handle) {
  return florr::client::host::world_recharge_health(handle);
}

__attribute__((export_name("world_recharge_index")))
std::uint32_t world_recharge_index(std::uint32_t handle) {
  return florr::client::host::world_recharge_index(handle);
}

__attribute__((export_name("world_recharge_last_unknown_field")))
std::uint32_t world_recharge_last_unknown_field() {
  return florr::client::host::world_recharge_last_unknown_field();
}

__attribute__((export_name("world_recharge_last_packet_failed")))
std::uint32_t world_recharge_last_packet_failed() {
  return florr::client::host::world_recharge_last_packet_failed();
}

__attribute__((export_name("world_transform_sparse")))
std::uint32_t world_transform_sparse(std::uint32_t handle, std::uint32_t input,
                                     std::uint32_t length) {
  return florr::client::host::world_transform_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_transform_present")))
std::uint32_t world_transform_present(std::uint32_t handle) {
  return florr::client::host::world_transform_present(handle);
}

__attribute__((export_name("world_transform_x")))
double world_transform_x(std::uint32_t handle) {
  return florr::client::host::world_transform_x(handle);
}

__attribute__((export_name("world_transform_y")))
double world_transform_y(std::uint32_t handle) {
  return florr::client::host::world_transform_y(handle);
}

__attribute__((export_name("world_transform_angle")))
double world_transform_angle(std::uint32_t handle) {
  return florr::client::host::world_transform_angle(handle);
}

__attribute__((export_name("world_transform_last_unknown_field")))
std::uint32_t world_transform_last_unknown_field() {
  return florr::client::host::world_transform_last_unknown_field();
}

__attribute__((export_name("world_transform_last_packet_failed")))
std::uint32_t world_transform_last_packet_failed() {
  return florr::client::host::world_transform_last_packet_failed();
}

__attribute__((export_name("world_radius_sparse")))
std::uint32_t world_radius_sparse(std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) {
  return florr::client::host::world_radius_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_radius_present")))
std::uint32_t world_radius_present(std::uint32_t handle) {
  return florr::client::host::world_radius_present(handle);
}

__attribute__((export_name("world_radius_flags")))
std::uint32_t world_radius_flags(std::uint32_t handle) {
  return florr::client::host::world_radius_flags(handle);
}

__attribute__((export_name("world_radius_value")))
double world_radius_value(std::uint32_t handle) {
  return florr::client::host::world_radius_value(handle);
}

__attribute__((export_name("world_radius_target")))
double world_radius_target(std::uint32_t handle) {
  return florr::client::host::world_radius_target(handle);
}

__attribute__((export_name("world_radius_pending")))
std::uint32_t world_radius_pending(std::uint32_t handle) {
  return florr::client::host::world_radius_pending(handle);
}

__attribute__((export_name("world_radius_update_serial")))
std::uint32_t world_radius_update_serial(std::uint32_t handle) {
  return florr::client::host::world_radius_update_serial(handle);
}

__attribute__((export_name("world_radius_last_unknown_field")))
std::uint32_t world_radius_last_unknown_field() {
  return florr::client::host::world_radius_last_unknown_field();
}

__attribute__((export_name("world_radius_last_packet_failed")))
std::uint32_t world_radius_last_packet_failed() {
  return florr::client::host::world_radius_last_packet_failed();
}

__attribute__((export_name("world_style_sparse")))
std::uint32_t world_style_sparse(std::uint32_t handle, std::uint32_t input,
                                 std::uint32_t length) {
  return florr::client::host::world_style_sparse(
      florr::client::core::wasm_memory(), handle, input, length);
}

__attribute__((export_name("world_style_present")))
std::uint32_t world_style_present(std::uint32_t handle) {
  return florr::client::host::world_style_present(handle);
}

__attribute__((export_name("world_style_layer")))
std::uint32_t world_style_layer(std::uint32_t handle) {
  return florr::client::host::world_style_layer(handle);
}

__attribute__((export_name("world_style_flags")))
std::uint32_t world_style_flags(std::uint32_t handle) {
  return florr::client::host::world_style_flags(handle);
}

__attribute__((export_name("world_style_visible")))
std::uint32_t world_style_visible(std::uint32_t handle) {
  return florr::client::host::world_style_visible(handle);
}

__attribute__((export_name("world_style_last_unknown_field")))
std::uint32_t world_style_last_unknown_field() {
  return florr::client::host::world_style_last_unknown_field();
}

__attribute__((export_name("world_style_last_packet_failed")))
std::uint32_t world_style_last_packet_failed() {
  return florr::client::host::world_style_last_packet_failed();
}

__attribute__((export_name("world_web_attach")))
std::uint32_t world_web_attach(std::uint32_t handle, std::uint32_t value) {
  return florr::client::host::world_web_attach(handle, value);
}

__attribute__((export_name("world_web_sparse")))
std::uint32_t world_web_sparse(std::uint32_t handle, std::uint32_t value) {
  return florr::client::host::world_web_sparse(handle, value);
}

__attribute__((export_name("world_web_begin_update")))
void world_web_begin_update() {
  florr::client::host::world_web_begin_update();
}

__attribute__((export_name("world_web_remove")))
std::uint32_t world_web_remove(std::uint32_t handle) {
  return florr::client::host::world_web_remove(handle);
}

__attribute__((export_name("world_web_present")))
std::uint32_t world_web_present(std::uint32_t handle) {
  return florr::client::host::world_web_present(handle);
}

__attribute__((export_name("world_web_value")))
std::uint32_t world_web_value(std::uint32_t handle) {
  return florr::client::host::world_web_value(handle);
}

__attribute__((export_name("world_web_count")))
std::uint32_t world_web_count() {
  return florr::client::host::world_web_count();
}

__attribute__((export_name("world_web_handle")))
std::uint32_t world_web_handle(std::uint32_t index) {
  return florr::client::host::world_web_handle(index);
}

__attribute__((export_name("world_web_render")))
const florr::client::render::WebRenderCommands* world_web_render(
    std::uint32_t handle, float elapsed_ms, float radius, double parent_alpha,
    std::uint32_t style_visible, std::uint32_t arriving, float root_x,
    float root_y) {
  return florr::client::host::world_web_render(
      handle, elapsed_ms, radius, parent_alpha, style_visible, arriving, root_x,
      root_y);
}

__attribute__((export_name("world_set_primary")))
std::uint32_t world_set_primary(std::uint32_t handle) {
  return florr::client::host::world_set_primary(handle);
}

__attribute__((export_name("world_set_selection")))
std::uint32_t world_set_selection(std::uint32_t primary, std::uint32_t values,
                                  std::uint32_t count) {
  return florr::client::host::world_set_selection(
      florr::client::core::wasm_memory(), primary, values, count);
}

__attribute__((export_name("world_set_collection")))
std::uint32_t world_set_collection(std::uint32_t values, std::uint32_t count) {
  return florr::client::host::world_set_collection(
      florr::client::core::wasm_memory(), values, count);
}

__attribute__((export_name("world_set_group")))
std::uint32_t world_set_group(std::uint32_t index, std::uint32_t handle,
                              std::uint32_t active) {
  return florr::client::host::world_set_group(index, handle, active);
}

__attribute__((export_name("world_set_current_map")))
std::uint32_t world_set_current_map(std::uint32_t handle,
                                    std::uint32_t ready) {
  return florr::client::host::world_set_current_map(handle, ready);
}

__attribute__((export_name("world_current_map_ready")))
std::uint32_t world_current_map_ready() {
  return florr::client::host::world_current_map_ready();
}

__attribute__((export_name("world_primary_handle")))
std::uint32_t world_primary_handle() {
  return florr::client::host::world_primary_handle();
}

__attribute__((export_name("world_selection_count")))
std::uint32_t world_selection_count() {
  return florr::client::host::world_selection_count();
}

__attribute__((export_name("world_selection_handle")))
std::uint32_t world_selection_handle(std::uint32_t index) {
  return florr::client::host::world_selection_handle(index);
}

__attribute__((export_name("world_collection_count")))
std::uint32_t world_collection_count() {
  return florr::client::host::world_collection_count();
}

__attribute__((export_name("world_collection_handle")))
std::uint32_t world_collection_handle(std::uint32_t index) {
  return florr::client::host::world_collection_handle(index);
}

__attribute__((export_name("world_group_handle")))
std::uint32_t world_group_handle(std::uint32_t index) {
  return florr::client::host::world_group_handle(index);
}

__attribute__((export_name("world_group_active")))
std::uint32_t world_group_active(std::uint32_t index) {
  return florr::client::host::world_group_active(index);
}

__attribute__((export_name("world_frame_count")))
std::uint32_t world_frame_count() {
  return florr::client::host::world_frame_count();
}

__attribute__((export_name("world_frame_handle")))
std::uint32_t world_frame_handle(std::uint32_t index) {
  return florr::client::host::world_frame_handle(index);
}

}  // extern "C"
