#include "ui/settings_credits.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

constexpr std::array<SettingsCreditsTextDescriptor, 6> text_descriptors{{
    {SettingsCreditsText::made_by, "UI/Credits/MadeBy", "Matheus Valadares", 18.0f},
    {SettingsCreditsText::game_icons, "UI/Credits/SomeIcons", "game-icons.net", 16.0f},
    {SettingsCreditsText::twemoji, "UI/Credits/SomeIcons", "twemoji.twitter.com", 16.0f},
    {SettingsCreditsText::tiles, "UI/Credits/SomeTiles", "kenney.nl", 16.0f},
    {SettingsCreditsText::special_thanks, "UI/Credits/SpecialThanks", {}, 18.0f},
    {SettingsCreditsText::translators, "UI/Credits/Translators", {}, 18.0f},
}};

constexpr std::array<std::string_view, 12> special_thanks_names{
    "Furaken", "geo",         "kt6543",   "Nickon775", "Primrose",   "NerdyAuk",
    "IOMAN",   "SizzleGames", "Dre4dful", "GiraR487",  "TechCourse", "-Sam8375"};

constexpr std::array<SettingsCreditsLinkDescriptor, 2> link_descriptors{{
    {SettingsCreditsLink::privacy_policy, "UI/Settings/PrivacyPolicy", "pp.txt"},
    {SettingsCreditsLink::terms_of_service, "UI/Settings/TermsOfService", "tos.txt"},
}};

float nonnegative(float value) noexcept {
  if (std::isnan(value)) {
    return value;
  }
  return value > 0.0f ? value : 0.0f;
}

CheckboxSizeRange fixed(CheckboxExtent extent) noexcept {
  return {extent, extent, extent};
}

CheckboxExtent stacked(CheckboxExtent current, CheckboxExtent child) noexcept {
  return {current.width < child.width ? child.width : current.width, child.height + current.height};
}

CheckboxExtent spaced(CheckboxExtent current, float height) noexcept {
  return {nonnegative(current.width), current.height + height};
}

class CreditsStack {
 public:
  explicit CreditsStack(CheckboxConstraints constraints) noexcept {
    metrics_.remaining_constraints = constraints;
  }

  CheckboxConstraints constraints() const noexcept { return metrics_.remaining_constraints; }

  void append(SettingsCreditsCellKind kind, std::size_t index, CheckboxSizeRange size) noexcept {
    if (metrics_.count == metrics_.cells.size()) {
      __builtin_trap();
    }
    metrics_.cells[metrics_.count++] = {kind, index, metrics_.remaining_constraints, size, {}};
    if (kind == SettingsCreditsCellKind::gap) {
      metrics_.size = {
          spaced(metrics_.size.minimum, size.minimum.height),
          spaced(metrics_.size.preferred, size.preferred.height),
          spaced(metrics_.size.maximum, size.maximum.height),
      };
    } else {
      metrics_.size = {stacked(metrics_.size.minimum, size.minimum),
                       stacked(metrics_.size.preferred, size.preferred),
                       stacked(metrics_.size.maximum, size.maximum)};
    }
    metrics_.remaining_constraints.minimum.height =
        nonnegative(metrics_.remaining_constraints.minimum.height - size.minimum.height);
    metrics_.remaining_constraints.maximum.height =
        nonnegative(metrics_.remaining_constraints.maximum.height - size.maximum.height);
  }

  void gap(float height) noexcept {
    append(SettingsCreditsCellKind::gap, 0, fixed({0.0f, height}));
  }

  void wrapped(SettingsCreditsText kind, const SettingsCreditsMeasurers& measurers) noexcept {
    const auto extent = measurers.wrapped_text(measurers.context, settings_credits_text(kind),
                                               metrics_.remaining_constraints.minimum.width);
    append(SettingsCreditsCellKind::wrapped_text, static_cast<std::size_t>(kind), fixed(extent));
  }

  SettingsCreditsStackMetrics finish() const noexcept {
    auto result = metrics_;
    float top = 0.0f;
    for (std::size_t index = 0; index < result.count; ++index) {
      auto& cell = result.cells[index];
      cell.origin = {result.size.minimum.width * 0.5f - cell.size.minimum.width * 0.5f, top};
      top = cell.size.minimum.height + top;
    }
    return result;
  }

 private:
  SettingsCreditsStackMetrics metrics_{};
};

SettingsCreditsStackMetrics
measure_special_thanks(CheckboxConstraints constraints,
                       const SettingsCreditsMeasurers& measurers) noexcept {
  CreditsStack stack(constraints);
  stack.wrapped(SettingsCreditsText::special_thanks, measurers);
  stack.gap(10.0f);
  for (std::size_t index = 0; index < special_thanks_names.size(); ++index) {
    const auto text = measurers.special_thanks_name(measurers.context, special_thanks_names[index]);
    stack.append(SettingsCreditsCellKind::name, index, fixed(measure_checkbox_text(text)));
  }
  return stack.finish();
}

SettingsCreditsStackMetrics
measure_translators(CheckboxConstraints constraints,
                    const SettingsCreditsMeasurers& measurers) noexcept {
  CreditsStack stack(constraints);
  if (!measurers.translators_present) {
    return stack.finish();
  }
  stack.gap(10.0f);
  stack.wrapped(SettingsCreditsText::translators, measurers);
  stack.gap(10.0f);
  stack.append(SettingsCreditsCellKind::translator_names, 0,
               fixed(measurers.translator_names(measurers.context)));
  return stack.finish();
}

}  // namespace

const SettingsCreditsTextDescriptor& settings_credits_text(SettingsCreditsText kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= text_descriptors.size()) {
    __builtin_trap();
  }
  return text_descriptors[index];
}

std::span<const SettingsCreditsTextDescriptor> settings_credits_attributions() noexcept {
  return {text_descriptors.data(), 4};
}

std::span<const std::string_view> settings_credits_special_thanks() noexcept {
  return special_thanks_names;
}

const SettingsCreditsLinkDescriptor& settings_credits_link(SettingsCreditsLink kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= link_descriptors.size()) {
    __builtin_trap();
  }
  return link_descriptors[index];
}

SettingsCreditsLinksMetrics
measure_settings_credits_links(CheckboxConstraints constraints) noexcept {
  const CheckboxConstraints inner{{290.0f, nonnegative(constraints.minimum.height + -10.0f)},
                                  {290.0f, nonnegative(constraints.maximum.height + -10.0f)}};
  CreditsStack stack(inner);
  stack.gap(20.0f);
  stack.append(SettingsCreditsCellKind::link,
               static_cast<std::size_t>(SettingsCreditsLink::privacy_policy),
               fixed({290.0f, 30.0f}));
  stack.gap(10.0f);
  stack.append(SettingsCreditsCellKind::link,
               static_cast<std::size_t>(SettingsCreditsLink::terms_of_service),
               fixed({290.0f, 30.0f}));
  return {fixed({300.0f, 100.0f}), inner, stack.finish()};
}

SettingsCreditsContentMetrics
measure_settings_credits_content(CheckboxConstraints constraints,
                                 const SettingsCreditsMeasurers& measurers) noexcept {
  if (!measurers.wrapped_text || !measurers.special_thanks_name ||
      (measurers.translators_present && !measurers.translator_names)) {
    __builtin_trap();
  }
  SettingsCreditsContentMetrics result;
  CreditsStack stack(constraints);
  stack.wrapped(SettingsCreditsText::made_by, measurers);
  stack.gap(20.0f);
  for (const auto kind : {SettingsCreditsText::game_icons, SettingsCreditsText::twemoji,
                          SettingsCreditsText::tiles}) {
    stack.wrapped(kind, measurers);
    stack.gap(10.0f);
  }
  result.special_thanks = measure_special_thanks(stack.constraints(), measurers);
  stack.append(SettingsCreditsCellKind::special_thanks, 0, result.special_thanks.size);
  result.translators = measure_translators(stack.constraints(), measurers);
  stack.append(SettingsCreditsCellKind::translators, 0, result.translators.size);
  result.links = measure_settings_credits_links(stack.constraints());
  stack.append(SettingsCreditsCellKind::links, 0, result.links.size);
  result.content = stack.finish();
  return result;
}

}  // namespace florr::client::ui
