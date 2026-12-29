#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"
#include "net/settings_profile.hpp"
#include "ui/settings.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

namespace net = florr::client::net;
namespace ui = florr::client::ui;

void installation_does_not_authenticate_or_discard_hidden_settings() {
  ui::SettingsModel model;
  model.page = 1;
  model.alpha = 1;
  model.tab = ui::SettingsTab::controls;
  model.next_sequence = 57;
  net::SettingsProfile profile;
  profile.loadouts[19].petals[19] = {117, 9};
  profile.loadouts[19].zoom = 1.25f;
  profile.tracked_achievement = 141;
  profile.anonymize_scoreboard_names = true;
  profile.local_chat = false;
  profile.touch_controls = true;
  assert(ui::receive_settings_snapshot(model, profile) ==
         net::SettingsProfileResolution::installed);
  assert(model.initialized);
  assert(!model.account_data && !model.profile_ready);
  assert(model.page == 1 && model.alpha == 1 &&
         model.tab == ui::SettingsTab::controls);
  assert(model.next_sequence == 57);
  assert(ui::settings_snapshot(model) == profile);
  assert(model.touch_controls.enabled);
  assert(!model.touch_controls.modified);
}

void equality_and_conflicts_preserve_current_ui_values_and_float_bits() {
  ui::SettingsModel model;
  net::SettingsProfile profile;
  profile.loadouts[0].zoom = -0.0f;
  ui::install(model, profile);
  profile.loadouts[0].zoom = 0.0f;
  assert(ui::receive_settings_snapshot(model, profile) ==
         net::SettingsProfileResolution::unchanged);
  assert(std::bit_cast<std::uint32_t>(model.profile.loadouts[0].zoom) ==
         0x80000000u);
  ui::set_page(model, 1);
  model.alpha = 1;
  assert(ui::set_field(model, 3, false));
  assert(ui::receive_settings_snapshot(model, profile) ==
         net::SettingsProfileResolution::reply_current);
  assert(!model.equip_drops.enabled && model.equip_drops.modified && model.dirty);
  assert(ui::queue_count(model) == 0);
  const auto current = ui::settings_snapshot(model);
  assert(!current.equip_drops);
  assert(profile.equip_drops);
  std::array<std::byte, net::settings_profile_max_encoded_bytes + 6> bytes{};
  net::PacketWriter writer(bytes);
  assert(net::write_settings_profile_command(writer, current));
  net::PacketReader reader(writer.bytes());
  assert(reader.read_varuint32() == 90);
  const auto payload = reader.read_bytes(reader.read_varuint32());
  net::PacketReader snapshot(payload);
  const auto decoded = net::read_settings_profile(snapshot);
  assert(decoded == current);
  assert(!snapshot.failed() && !snapshot.remaining());
  assert(!reader.failed() && !reader.remaining());
}

void sparse_updates_clear_only_received_modifications() {
  ui::SettingsModel model;
  constexpr std::array<std::byte, 4> update{
      std::byte{7}, std::byte{1}, std::byte{1}, std::byte{1}};
  net::PacketReader not_initialized(update);
  const auto ignored = ui::receive_settings_update(model, not_initialized);
  assert(!ignored.applied && not_initialized.cursor() == 0);
  assert(!model.initialized);

  ui::install(model, {});
  ui::set_page(model, 1);
  model.alpha = 1;
  assert(ui::set_field(model, 3, false));
  assert(ui::set_field(model, 6, false));
  assert(model.equip_drops.modified && model.auto_join_squads.modified);
  net::PacketReader reader(update);
  const auto applied = ui::receive_settings_update(model, reader);
  assert(applied.applied);
  assert(applied.contains(net::SettingsProfileField::auto_join_squads));
  assert(!applied.contains(net::SettingsProfileField::equip_drops));
  assert(model.auto_join_squads.enabled && !model.auto_join_squads.modified);
  assert(!model.equip_drops.enabled && model.equip_drops.modified);
  assert(model.dirty);
  ui::set_readiness(model, true, true, true);
  ui::flush(model);
  assert(ui::queue_count(model) == 1);
  const auto* command = ui::queue_peek(model, 0);
  assert(command);
  net::PacketReader queued(std::as_bytes(
      std::span(command->bytes).first(command->length)));
  assert(queued.read_varuint32() == command->sequence);
  assert(queued.read_byte() == 43);
  assert(queued.read_varuint32() == 4);
  assert(queued.read_sparse_delta() == 3);
  assert(!queued.read_length_prefixed_bool());
  assert(queued.read_sparse_delta() == 0);
  assert(!queued.failed() && !queued.remaining());
}

void complete_writer_uses_its_own_bounded_storage() {
  net::SettingsProfile profile;
  for (auto& loadout : profile.loadouts)
    for (auto& petal : loadout.petals) petal = {255, 255};
  profile.tracked_achievement = 0xffffffffu;
  std::array<std::byte, net::settings_profile_max_encoded_bytes + 6> bytes{};
  net::PacketWriter writer(bytes);
  assert(net::write_settings_profile_command(writer, profile));
  assert(writer.size() == 1338);
}

void sparse_acknowledgment_keeps_the_frame_dirty_latch() {
  ui::SettingsModel model;
  ui::install(model, {});
  ui::set_readiness(model, true, true, true);
  ui::set_page(model, 1);
  model.alpha = 1;
  assert(ui::set_field(model, 3, false));
  constexpr std::array<std::byte, 4> update{
      std::byte{2}, std::byte{1}, std::byte{1}, std::byte{1}};
  net::PacketReader reader(update);
  const auto applied = ui::receive_settings_update(model, reader);
  assert(applied.contains(net::SettingsProfileField::equip_drops));
  assert(model.equip_drops.enabled && !model.equip_drops.modified);
  assert(model.dirty);
  ui::flush(model);
  assert(!model.dirty && ui::queue_count(model) == 1);
  constexpr std::array<std::byte, 3> empty_delta{
      std::byte{43}, std::byte{1}, std::byte{1}};
  assert(std::ranges::equal(ui::queue_peek(model, 0)->envelope(), empty_delta));
}

void unsequenced_envelopes_preserve_legacy_sequence_encoding() {
  for (const auto sequence :
       {0u, 3u, 127u, 128u, 16383u, 16384u, 2097151u, 2097152u,
        268435455u, 268435456u, 0xffffffffu}) {
    ui::SettingsModel model;
    ui::install(model, {});
    ui::set_readiness(model, true, true, true);
    ui::set_page(model, 1);
    model.alpha = 1;
    ui::set_sequence(model, sequence);
    assert(ui::set_field(model, 3, false));
    ui::flush(model);
    const auto* command = ui::queue_peek(model, 0);
    assert(command && command->sequence == sequence);
    net::PacketReader legacy(std::as_bytes(
        std::span(command->bytes).first(command->length)));
    assert(legacy.read_varuint32() == sequence);
    const auto expected = legacy.read_bytes(legacy.remaining());
    assert(std::ranges::equal(command->envelope(), expected));
    constexpr std::array<std::byte, 6> envelope{
        std::byte{43}, std::byte{4}, std::byte{2},
        std::byte{1}, std::byte{0}, std::byte{1}};
    assert(std::ranges::equal(command->envelope(), envelope));
    assert(!legacy.failed());
  }
  assert(ui::SettingsCommand{}.envelope().empty());
}

void every_checkbox_subset_keeps_original_field_order() {
  constexpr std::array<std::uint8_t, 15> fields{
      3, 6, 7, 8, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22, 23};
  for (std::uint32_t mask = 1; mask < (1u << fields.size()); ++mask) {
    ui::SettingsModel model;
    ui::install(model, {});
    ui::set_readiness(model, true, true, true);
    ui::set_page(model, 1);
    model.alpha = 1;
    std::array<bool, fields.size()> values{};
    for (std::size_t i = fields.size(); i-- > 0;) {
      values[i] = !ui::value(model, fields[i]);
      if (mask & (1u << i))
        assert(ui::set_field(model, fields[i], values[i]));
    }
    ui::flush(model);
    const auto* command = ui::queue_peek(model, 0);
    assert(command);
    net::PacketReader reader(command->envelope());
    assert(reader.read_byte() == 43);
    assert(reader.read_varuint32() == 1u + 3u * std::popcount(mask));
    std::uint32_t previous = 0;
    for (std::size_t i = 0; i < fields.size(); ++i) {
      if (!(mask & (1u << i))) continue;
      assert(reader.read_sparse_delta() == fields[i] - previous);
      assert(reader.read_length_prefixed_bool() == values[i]);
      previous = fields[i];
    }
    assert(reader.read_sparse_delta() == 0);
    assert(!reader.failed() && !reader.remaining());
  }
}

struct CommandHandoffProbe {
  ui::SettingsModel* model{};
  std::uint32_t expected_queue_size{};
  std::uint32_t accepted{};
  std::uint32_t limit{};
  std::uint32_t attempts{};
  std::array<std::array<std::byte, 6>, 3> commands{};

  static bool enqueue(void* context,
                      std::span<const std::byte> envelope) noexcept {
    auto& probe = *static_cast<CommandHandoffProbe*>(context);
    assert(ui::queue_count(*probe.model) == probe.expected_queue_size);
    const auto* command = ui::queue_peek(*probe.model, 0);
    assert(command && std::ranges::equal(command->envelope(), envelope));
    ++probe.attempts;
    if (probe.accepted == probe.limit) return false;
    assert(envelope.size() == probe.commands[probe.accepted].size());
    std::ranges::copy(envelope, probe.commands[probe.accepted].begin());
    ++probe.accepted;
    --probe.expected_queue_size;
    return true;
  }
};

void handoff_pops_only_successful_commands_in_fifo_order() {
  ui::SettingsModel model;
  ui::install(model, {});
  ui::set_readiness(model, true, true, true);
  ui::set_page(model, 1);
  model.alpha = 1;
  assert(ui::set_field(model, 3, false));
  ui::flush(model);
  assert(ui::set_field(model, 3, true));
  ui::flush(model);
  assert(ui::set_field(model, 11, true));
  ui::flush(model);
  assert(ui::queue_count(model) == 3);
  assert(ui::handoff_settings_commands(model, {}) == 0);
  assert(ui::queue_count(model) == 3);
  CommandHandoffProbe probe{&model, 3, 0, 1};
  const ui::SettingsCommandSink sink{&probe, CommandHandoffProbe::enqueue};
  assert(ui::handoff_settings_commands(model, sink) == 1);
  assert(probe.attempts == 2 && ui::queue_count(model) == 2);
  assert(ui::queue_peek(model, 0)->sequence == 4);
  assert(ui::queue_peek(model, 1)->sequence == 5);
  probe.limit = 3;
  assert(ui::handoff_settings_commands(model, sink) == 2);
  assert(probe.attempts == 4 && ui::queue_count(model) == 0);
  constexpr std::array<std::array<std::byte, 6>, 3> expected{{
      {std::byte{43}, std::byte{4}, std::byte{2}, std::byte{1},
       std::byte{0}, std::byte{1}},
      {std::byte{43}, std::byte{4}, std::byte{2}, std::byte{1},
       std::byte{1}, std::byte{1}},
      {std::byte{43}, std::byte{4}, std::byte{10}, std::byte{1},
       std::byte{1}, std::byte{1}},
  }};
  assert(probe.commands == expected);
  assert(ui::handoff_settings_commands(model, sink) == 0);
  assert(probe.attempts == 4);
}

}  // namespace

int main() {
  installation_does_not_authenticate_or_discard_hidden_settings();
  equality_and_conflicts_preserve_current_ui_values_and_float_bits();
  sparse_updates_clear_only_received_modifications();
  complete_writer_uses_its_own_bounded_storage();
  sparse_acknowledgment_keeps_the_frame_dirty_latch();
  unsequenced_envelopes_preserve_legacy_sequence_encoding();
  every_checkbox_subset_keeps_original_field_order();
  handoff_pops_only_successful_commands_in_fifo_order();
}
