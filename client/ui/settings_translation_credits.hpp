#pragma once

#include "ui/text_document.hpp"

#include <optional>
#include <string_view>

namespace florr::client::ui {

struct SettingsTranslationCreditsOptions {
  float font_size{16.0f};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  TextHorizontalAlignment horizontal{TextHorizontalAlignment::start};
  TextVerticalAlignment vertical{TextVerticalAlignment::font_center};
};

// This domain builder covers the retained translator names and <n/> separators.
// Other markup and entities remain unsupported rather than becoming literal text.
std::optional<TextDocument> make_settings_translation_credits(
    std::string_view source,
    const SettingsTranslationCreditsOptions& options = {});

}  // namespace florr::client::ui
