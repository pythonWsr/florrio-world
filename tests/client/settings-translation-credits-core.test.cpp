#include "ui/settings_translation_credits.hpp"

#include <cassert>
#include <string>
#include <string_view>

namespace ui = florr::client::ui;

namespace {

void empty_and_literal_text() {
  auto empty = ui::make_settings_translation_credits("");
  assert(empty && empty->lines().empty());
  std::string source = "names\nremain literal";
  const auto result = ui::make_settings_translation_credits(source);
  source.assign("changed");
  assert(result && result->lines().size() == 1);
  assert(result->line(0).runs().size() == 1);
  assert(result->line(0).runs()[0].text() == "names\nremain literal");
  assert(result->line(0).minimum_height() == 0.0f);
}

void breaks_and_style() {
  const ui::SettingsTranslationCreditsOptions style{
      .font_size = 24.0f,
      .fill = {12, 34, 56},
      .stroke = {78, 90, 123},
      .horizontal = ui::TextHorizontalAlignment::center,
      .vertical = ui::TextVerticalAlignment::bottom,
  };
  const auto result =
      ui::make_settings_translation_credits("<n/>A<n/><n/>B<n/>", style);
  assert(result && result->lines().size() == 4);
  for (const auto& line : result->lines()) {
    assert(line.minimum_height() == 12.0f);
    assert(line.horizontal_alignment() == style.horizontal);
    assert(line.vertical_alignment() == style.vertical);
    for (const auto& run : line.runs()) {
      assert(run.style().font_size == 24.0f);
      assert(run.style().fill == style.fill);
      assert(run.style().stroke == style.stroke);
      assert(run.style().outline_ratio == 0.12f);
    }
  }
  assert(result->line(0).runs()[0].text() == "A");
  assert(result->line(1).runs().empty());
  assert(result->line(2).runs()[0].text() == "B");
  assert(result->line(3).runs().empty());
}

void unsupported_is_explicit() {
  for (const std::string_view source :
       {"<n />", "<n>", "<s val=\"2\">name</s>", "<c>name</c>", "<sym/>",
        "&lt;", "name&", "name<", "<!--comment-->", "<?instruction?>"}) {
    assert(!ui::make_settings_translation_credits(source));
  }
}

}  // namespace

int main() {
  empty_and_literal_text();
  breaks_and_style();
  unsupported_is_explicit();
}
