#pragma once

#include "shop_reader.hpp"
#include "wire/protocol.hpp"
#include "wire/reader.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace florr::test {

struct ParsedSparseRecord {
  std::uint32_t handle{};
  std::vector<std::uint32_t> components;
  std::map<std::uint32_t, std::vector<std::uint8_t>> fields;
};

inline void skip_sparse_field(std::uint32_t field, wire::Reader& reader) {
  namespace ef = wire::protocol::entity_field;
  namespace tags = wire::protocol::tags;
  switch (field) {
    case ef::health:
    case ef::shield:
    case ef::health_flags:
    case ef::gaze:
    case 7U:  // flower_skin
    case ef::mana:
    case ef::selected_loadout:
    case ef::petal_flags:
    case ef::slot_health:
    case ef::slot_index:
    case ef::slot_flags:
    case ef::render_layer:
    case ef::render_flags:
    case ef::loot_flags:
    case ef::mob_state:
    case ef::map_changing:
    case ef::view_flags:
    case ef::web_flags:
    case ef::mob_flags:
    case 71U:  // rift_mode
    case ef::projectile_flags:
      (void)reader.u8();
      break;
    case ef::angle:
    case ef::effect_flags:
      (void)reader.take(2);
      break;
    case ef::portal_color:
      (void)reader.take(3);
      break;
    case ef::orbit_speed:
    case ef::player_score:
    case ef::radius:
    case ef::position_x:
    case ef::position_y:
    case ef::view_follow:
    case ef::camera_x:
    case ef::camera_y:
    case ef::view_zoom:
    case ef::petal_reload_multiplier:
    case ef::petal_health_bonus:
    case ef::attached_source:
    case ef::petal_owner:
    case ef::segment_leader:
      (void)reader.take(4);
      break;
    case ef::shop_next_rotation:
    case ef::unix_seconds:
    case ef::monotonic_milliseconds:
      (void)reader.take(8);
      break;
    case ef::player_level:
    case ef::player_rarity:
    case ef::flower_flags:
    case ef::slot_counter:
    case ef::slot_recharge:
    case ef::loot_count:
    case 64U:  // rift_timer_remaining
    case ef::scoreboard_count:
    case 67U:  // rift_timer_duration
    case ef::scoreboard_alive:
    case ef::projectile_type:
      (void)reader.varuint();
      break;
    case ef::name:
    case ef::name_metadata:
    case ef::guild_name:
    case ef::guild_motd:
    case ef::guild_leader:
    case ef::guild_tag:
      (void)reader.cstring();
      break;
    case ef::talents:
      (void)reader.take(wire::protocol::profile::talent_bytes);
      break;
    case ef::equipment:
      for (std::size_t slot = 0; slot < wire::protocol::profile::equipment_slots; ++slot) {
        (void)reader.varuint();
        if (reader.varuint()) (void)reader.u8();
      }
      if (reader.varuint() != tags::end) {
        throw std::runtime_error("Unexpected equipment terminator");
      }
      break;
    case ef::petal_descriptor:
    case ef::mob_descriptor:
      (void)reader.varuint();
      (void)reader.u8();
      break;
    case ef::slot_petals:
    case ef::scoreboard_ids:
    case ef::guild_member_ids:
    case ef::guild_member_flowers:
    case ef::squad_member_flowers:
    case ef::squad_member_ids:
      while ((reader.varuint() ^ tags::xor_mask) != 0) (void)reader.u32();
      break;
    case ef::loot_descriptor: {
      const auto kind = reader.varuint();
      (void)reader.varuint();
      if (kind == 0) (void)reader.u8();
      break;
    }
    case ef::shop_offers:
      (void)read_shop_offers(reader);
      break;
    case ef::map_resource:
      (void)reader.varuint();
      (void)reader.varuint();
      break;
    case ef::death_source: {
      const auto variant = reader.varuint();
      if (variant == 1) {
        (void)reader.varuint();
        (void)reader.u8();
      } else if (variant == 2) {
        (void)reader.varuint();
      } else {
        (void)reader.cstring();
      }
      break;
    }
    case ef::squad_invite:
      if (reader.u8()) (void)reader.cstring();
      break;
    case 48U: {  // split_entities
      const auto count = reader.varuint();
      if (count > 0) {
        for (std::uint32_t i = 0; i < count; ++i) {
          (void)reader.varuint();
          (void)reader.u32();
        }
        if (reader.varuint() != tags::end) {
          throw std::runtime_error("Unexpected split entity terminator");
        }
      }
      break;
    }
    case ef::guild_invite:
      if (reader.u8()) {
        (void)reader.cstring();
        (void)reader.cstring();
      }
      break;
    case ef::assembler_offer:
      if (reader.u8()) {
        (void)reader.u8();
        (void)reader.varuint();
      }
      break;
    case ef::status_labels:
      while ((reader.varuint() ^ tags::xor_mask) != 0) {
        if (!reader.u8()) continue;
        const auto variant = reader.varuint();
        (void)reader.varuint();
        if (variant == 0) (void)reader.u8();
        (void)reader.u8();
        (void)reader.varuint();
      }
      break;
    case ef::scoreboard_scores:
      while ((reader.varuint() ^ tags::xor_mask) != 0) (void)reader.varuint();
      break;
    case ef::scoreboard_names:
    case ef::guild_member_names:
    case ef::guild_member_maps:
    case ef::guild_member_accounts:
    case ef::squad_member_names:
    case ef::squad_member_guild_tags:
      while ((reader.varuint() ^ tags::xor_mask) != 0) (void)reader.cstring();
      break;
    case ef::guild_member_flags:
    case ef::squad_member_flags:
      while ((reader.varuint() ^ tags::xor_mask) != 0) (void)reader.u8();
      break;
    case ef::unique_cooldowns:
      while ((reader.varuint() ^ tags::xor_mask) != 0) (void)reader.varint64();
      break;
    default:
      throw std::runtime_error("Unsupported sparse field in test reader: " + std::to_string(field));
  }
}

inline std::optional<ParsedSparseRecord> read_entity_record(
    wire::Reader& reader, std::span<const std::uint8_t> backing) {
  namespace eh = wire::protocol::entity_header;
  namespace tags = wire::protocol::tags;
  const auto handle = reader.u32();
  if (!handle) return std::nullopt;
  const auto header = reader.u8();
  std::vector<std::uint32_t> components;
  std::uint32_t component{};
  while (const auto delta = reader.varuint() ^ tags::xor_mask) {
    component += delta;
    components.push_back(component);
  }
  if (header != eh::xor_mask) {
    // Full geometry record: radius_flags(1) + radius(4) + parent(4) + y(4) + angle(2) + x(4).
    (void)reader.take(19);
    return ParsedSparseRecord{handle, std::move(components), {}};
  }
  ParsedSparseRecord parsed{handle, std::move(components), {}};
  std::uint32_t field{};
  for (;;) {
    const auto encoded = reader.varuint();
    if (encoded == tags::end) break;
    field += encoded ^ tags::xor_mask;
    const auto start = backing.size() - reader.remaining();
    skip_sparse_field(field, reader);
    const auto end = backing.size() - reader.remaining();
    parsed.fields.emplace(field, std::vector<std::uint8_t>(backing.begin() + start,
                                                           backing.begin() + end));
  }
  return parsed;
}

inline std::optional<ParsedSparseRecord> parse_sparse_record(
    std::span<const std::uint8_t> record) {
  wire::Reader reader(record);
  auto parsed = read_entity_record(reader, record);
  if (!parsed || !reader.empty()) return std::nullopt;
  return parsed;
}

inline std::vector<ParsedSparseRecord> parse_snapshot_sparse_records(
    std::span<const std::uint8_t> frame) {
  namespace transport = wire::protocol::transport;
  std::vector<ParsedSparseRecord> result;
  if (frame.empty() || frame.front() != transport::world_snapshot) return result;
  wire::Reader reader(frame);
  (void)reader.u8();       // opcode
  (void)reader.varuint();  // epoch
  (void)reader.varuint();  // tick
  (void)reader.varuint();  // input_ack
  const auto block = reader.take(reader.varuint());
  wire::Reader section(block);
  const auto deleted = section.varuint();
  (void)section.take(transport::snapshot_deletion_prefix_bytes);
  (void)section.take(static_cast<std::size_t>(deleted) * 4u);
  (void)section.take(transport::snapshot_entity_prefix_bytes);
  while (auto rec = read_entity_record(section, block)) {
    if (!rec->fields.empty() || !rec->components.empty()) {
      result.push_back(std::move(*rec));
    }
  }
  return result;
}

inline bool sparse_record_matches(const ParsedSparseRecord& candidate,
                                  const ParsedSparseRecord& expected,
                                  bool match_handle = true) {
  if (match_handle && candidate.handle != expected.handle) return false;
  for (const auto comp : expected.components) {
    if (std::find(candidate.components.begin(), candidate.components.end(), comp) ==
        candidate.components.end()) {
      return false;
    }
  }
  for (const auto& [field_id, payload] : expected.fields) {
    const auto found = candidate.fields.find(field_id);
    if (found == candidate.fields.end() || found->second != payload) return false;
  }
  return true;
}

inline bool records_contain_sparse(std::span<const std::vector<std::uint8_t>> records,
                                   std::span<const std::uint8_t> expected_record,
                                   bool match_handle = true) {
  const auto expected = parse_sparse_record(expected_record);
  if (!expected) return false;
  for (const auto& raw : records) {
    const auto parsed = parse_sparse_record(raw);
    if (parsed && sparse_record_matches(*parsed, *expected, match_handle)) return true;
  }
  return false;
}

inline bool frames_contain_sparse(std::span<const std::vector<std::uint8_t>> frames,
                                  std::span<const std::uint8_t> expected_record,
                                  bool match_handle = true) {
  const auto expected = parse_sparse_record(expected_record);
  if (!expected) return false;
  for (const auto& frame : frames) {
    for (const auto& parsed : parse_snapshot_sparse_records(frame)) {
      if (sparse_record_matches(parsed, *expected, match_handle)) return true;
    }
  }
  return false;
}

}  // namespace florr::test
