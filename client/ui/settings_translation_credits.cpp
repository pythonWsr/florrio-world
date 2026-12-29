#include "ui/settings_translation_credits.hpp"

namespace florr::client::ui {

std::optional<TextDocument> make_settings_translation_credits(
    std::string_view source, const SettingsTranslationCreditsOptions& options) {
  TextDocument document;
  const TextStyle style{options.font_size, options.fill, 0.12f, options.stroke};
  const auto append_line = [&]() -> TextLine& {
    auto& line = document.append_line();
    line.set_horizontal_alignment(options.horizontal);
    line.set_vertical_alignment(options.vertical);
    return line;
  };
  std::size_t position = 0;
  while (position < source.size()) {
    const auto marker = source.find_first_of("<&", position);
    const auto end = marker == std::string_view::npos ? source.size() : marker;
    if (end != position) {
      if (document.lines().empty()) append_line();
      document.line(document.lines().size() - 1)
          .append({source.substr(position, end - position), style});
    }
    if (marker == std::string_view::npos) break;
    if (source.substr(marker, 4) != "<n/>") return {};
    append_line().set_minimum_height(12.0f);
    position = marker + 4;
  }
  return document;
}

}  // namespace florr::client::ui
