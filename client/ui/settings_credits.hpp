#pragma once

#include "ui/checkbox.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace florr::client::ui {

enum class SettingsCreditsText : std::uint8_t {
  made_by,
  game_icons,
  twemoji,
  tiles,
  special_thanks,
  translators,
};

struct SettingsCreditsTextDescriptor {
  SettingsCreditsText kind{};
  std::string_view translation_key{};
  std::string_view argument{};
  float font_size{};
};

const SettingsCreditsTextDescriptor& settings_credits_text(SettingsCreditsText kind) noexcept;
std::span<const SettingsCreditsTextDescriptor> settings_credits_attributions() noexcept;
std::span<const std::string_view> settings_credits_special_thanks() noexcept;

enum class SettingsCreditsLink : std::uint8_t {
  privacy_policy,
  terms_of_service,
};

struct SettingsCreditsLinkDescriptor {
  SettingsCreditsLink kind{};
  std::string_view translation_key{};
  std::string_view url{};
};

const SettingsCreditsLinkDescriptor& settings_credits_link(SettingsCreditsLink kind) noexcept;

// These are the existing text owners, not approximations of their wrapping.
// wrapped_text is measured against the current minimum width. translator_names
// is the parsed UI/Language/Credits document, preserving its explicit lines.
struct SettingsCreditsMeasurers {
  void* context{};
  CheckboxExtent (*wrapped_text)(void*, const SettingsCreditsTextDescriptor&,
                                 float width) noexcept {};
  CheckboxTextMetrics (*special_thanks_name)(void*, std::string_view) noexcept {};
  CheckboxExtent (*translator_names)(void*) noexcept {};
  bool translators_present{};
};

enum class SettingsCreditsCellKind : std::uint8_t {
  wrapped_text,
  name,
  gap,
  special_thanks,
  translators,
  translator_names,
  links,
  link,
};

struct SettingsCreditsCell {
  SettingsCreditsCellKind kind{};
  // Text, name or link index according to kind; gaps and groups use zero.
  std::size_t index{};
  CheckboxConstraints constraints{};
  CheckboxSizeRange size{};
  input::Point origin{};
};

struct SettingsCreditsStackMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints remaining_constraints{};
  std::array<SettingsCreditsCell, 14> cells{};
  std::size_t count{};

  std::span<const SettingsCreditsCell> content() const noexcept { return {cells.data(), count}; }
};

struct SettingsCreditsLinksMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints content_constraints{};
  SettingsCreditsStackMetrics content{};
};

// The links have a five-pixel inset: a 20px gap, two 290x30px links separated
// by 10px, and a fixed 300x100px aggregate independent of label width.
SettingsCreditsLinksMetrics
measure_settings_credits_links(CheckboxConstraints constraints) noexcept;

struct SettingsCreditsContentMetrics {
  SettingsCreditsStackMetrics content{};
  SettingsCreditsStackMetrics special_thanks{};
  SettingsCreditsStackMetrics translators{};
  SettingsCreditsLinksMetrics links{};
};

// The inner Credits tree only. Its scroll owner and outer ten-pixel inset
// retain separate layout/state lifetimes and are not included here.
SettingsCreditsContentMetrics
measure_settings_credits_content(CheckboxConstraints constraints,
                                 const SettingsCreditsMeasurers& measurers) noexcept;

}  // namespace florr::client::ui
