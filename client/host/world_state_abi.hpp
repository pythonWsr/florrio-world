#pragma once

#include "host/linear_memory.hpp"
#include "world/world_state.hpp"

#include <cstdint>

namespace florr::client::render {
struct WebRenderCommands;
}

namespace florr::client::host {

world::WorldState& world_state_runtime() noexcept;
void reset_world_state_runtime() noexcept;

std::uint32_t world_entity_install(std::uint32_t handle) noexcept;
std::uint32_t world_entity_remove(std::uint32_t handle) noexcept;
std::uint32_t world_entity_contains(std::uint32_t handle) noexcept;
std::uint32_t world_entity_count() noexcept;
std::uint32_t world_entity_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept;
std::uint32_t world_entity_last_unknown_field() noexcept;
std::uint32_t world_entity_last_packet_failed() noexcept;
std::uint32_t world_entity_last_packet_cursor() noexcept;

std::uint32_t world_player_full(core::LinearMemory memory,
                                std::uint32_t handle, std::uint32_t input,
                                std::uint32_t length) noexcept;
std::uint32_t world_player_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept;
std::uint32_t world_player_byte(std::uint32_t handle) noexcept;
std::uint32_t world_player_owner(std::uint32_t handle) noexcept;
std::uint32_t world_player_set_owner(std::uint32_t handle,
                                     std::uint32_t owner) noexcept;
std::uint32_t world_player_last_unknown_field() noexcept;
std::uint32_t world_player_last_packet_failed() noexcept;

std::uint32_t world_vitals_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept;
std::uint32_t world_vitals_present(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_health(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_shield(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_flags(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_health_flags(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_mana(std::uint32_t handle) noexcept;
std::uint32_t world_vitals_last_unknown_field() noexcept;
std::uint32_t world_vitals_last_packet_failed() noexcept;

std::uint32_t world_recharge_sparse(core::LinearMemory memory,
                                    std::uint32_t handle, std::uint32_t input,
                                    std::uint32_t length) noexcept;
std::uint32_t world_recharge_present(std::uint32_t handle) noexcept;
std::uint32_t world_recharge_counter(std::uint32_t handle) noexcept;
std::uint32_t world_recharge_health(std::uint32_t handle) noexcept;
std::uint32_t world_recharge_index(std::uint32_t handle) noexcept;
std::uint32_t world_recharge_last_unknown_field() noexcept;
std::uint32_t world_recharge_last_packet_failed() noexcept;

std::uint32_t world_transform_sparse(
    core::LinearMemory memory, std::uint32_t handle, std::uint32_t input,
    std::uint32_t length) noexcept;
std::uint32_t world_transform_present(std::uint32_t handle) noexcept;
double world_transform_x(std::uint32_t handle) noexcept;
double world_transform_y(std::uint32_t handle) noexcept;
double world_transform_angle(std::uint32_t handle) noexcept;
std::uint32_t world_transform_last_unknown_field() noexcept;
std::uint32_t world_transform_last_packet_failed() noexcept;

std::uint32_t world_radius_sparse(core::LinearMemory memory,
                                  std::uint32_t handle, std::uint32_t input,
                                  std::uint32_t length) noexcept;
std::uint32_t world_radius_present(std::uint32_t handle) noexcept;
std::uint32_t world_radius_flags(std::uint32_t handle) noexcept;
double world_radius_value(std::uint32_t handle) noexcept;
double world_radius_target(std::uint32_t handle) noexcept;
std::uint32_t world_radius_pending(std::uint32_t handle) noexcept;
std::uint32_t world_radius_update_serial(std::uint32_t handle) noexcept;
std::uint32_t world_radius_last_unknown_field() noexcept;
std::uint32_t world_radius_last_packet_failed() noexcept;

std::uint32_t world_style_sparse(core::LinearMemory memory,
                                 std::uint32_t handle, std::uint32_t input,
                                 std::uint32_t length) noexcept;
std::uint32_t world_style_present(std::uint32_t handle) noexcept;
std::uint32_t world_style_layer(std::uint32_t handle) noexcept;
std::uint32_t world_style_flags(std::uint32_t handle) noexcept;
std::uint32_t world_style_visible(std::uint32_t handle) noexcept;
std::uint32_t world_style_last_unknown_field() noexcept;
std::uint32_t world_style_last_packet_failed() noexcept;

std::uint32_t world_web_attach(std::uint32_t handle,
                               std::uint32_t value) noexcept;
std::uint32_t world_web_sparse(std::uint32_t handle,
                               std::uint32_t value) noexcept;
void world_web_begin_update() noexcept;
std::uint32_t world_web_remove(std::uint32_t handle) noexcept;
std::uint32_t world_web_present(std::uint32_t handle) noexcept;
std::uint32_t world_web_value(std::uint32_t handle) noexcept;
std::uint32_t world_web_count() noexcept;
std::uint32_t world_web_handle(std::uint32_t index) noexcept;
const render::WebRenderCommands* world_web_render(
    std::uint32_t handle, float elapsed_ms, float radius, double parent_alpha,
    std::uint32_t style_visible, std::uint32_t arriving, float root_x,
    float root_y) noexcept;

std::uint32_t world_set_primary(std::uint32_t handle) noexcept;
std::uint32_t world_set_selection(core::LinearMemory memory,
                                  std::uint32_t primary,
                                  std::uint32_t values,
                                  std::uint32_t count) noexcept;
std::uint32_t world_set_collection(core::LinearMemory memory,
                                   std::uint32_t values,
                                   std::uint32_t count) noexcept;
std::uint32_t world_set_group(std::uint32_t index, std::uint32_t handle,
                              std::uint32_t active) noexcept;
std::uint32_t world_set_current_map(std::uint32_t handle,
                                    std::uint32_t ready) noexcept;
std::uint32_t world_current_map_ready() noexcept;
std::uint32_t world_primary_handle() noexcept;
std::uint32_t world_selection_count() noexcept;
std::uint32_t world_selection_handle(std::uint32_t index) noexcept;
std::uint32_t world_collection_count() noexcept;
std::uint32_t world_collection_handle(std::uint32_t index) noexcept;
std::uint32_t world_group_handle(std::uint32_t index) noexcept;
std::uint32_t world_group_active(std::uint32_t index) noexcept;
std::uint32_t world_frame_count() noexcept;
std::uint32_t world_frame_handle(std::uint32_t index) noexcept;

}  // namespace florr::client::host
