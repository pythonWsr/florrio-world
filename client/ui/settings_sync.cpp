#include "ui/settings.hpp"

namespace florr::client::ui {

net::SettingsProfileResolution receive_settings_snapshot(
    SettingsModel& model, const net::SettingsProfile& received) noexcept {
  auto current = settings_snapshot(model);
  bool initialized = model.initialized;
  const auto resolution =
      net::reconcile_settings_profile(current, initialized, received);
  if (resolution == net::SettingsProfileResolution::installed)
    install(model, current);
  return resolution;
}

net::SettingsProfileUpdateResult receive_settings_update(
    SettingsModel& model, net::PacketReader& reader) noexcept {
  auto current = settings_snapshot(model);
  const auto result =
      net::apply_settings_profile_update(reader, current, model.initialized);
  acknowledge_settings_update(model, current, result);
  return result;
}

}  // namespace florr::client::ui
