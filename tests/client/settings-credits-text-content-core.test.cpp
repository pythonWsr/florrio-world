#include "ui/settings_credits_text_content.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {

struct Host {
  double factor{0.5};
  std::size_t calls{};

  static double width(void* opaque, std::string_view text,
                      float font_size) noexcept {
    auto& host = *static_cast<Host*>(opaque);
    ++host.calls;
    return static_cast<double>(text.size()) * font_size * host.factor;
  }

  render::TextMeasurementHost callbacks() noexcept {
    return {.context = this, .width = width, .cache_measurements = true};
  }
};

constexpr ui::CheckboxConstraints constraints{
    {2000.0f, 2000.0f}, {2000.0f, 2000.0f}};

std::vector<std::byte> paint(ui::SettingsCreditsTextContent& content, Host& host,
                             render::TextMeasurer& measurer,
                             ui::CheckboxClip clip = {-10000.0f, -10000.0f,
                                                       20000.0f, 20000.0f}) {
  static render::CanvasCommands commands;
  commands.reset();
  const auto metrics = content.measure(constraints, host.callbacks(), measurer);
  content.render_text(commands, measurer, host.callbacks(), metrics,
                      {.context = 77,
                       .transform = {0.75f, 0.25f, -0.5f, 1.5f, 40.0f, -20.0f},
                       .clip = clip});
  const auto bytes = commands.command_bytes();
  return {bytes.begin(), bytes.end()};
}

bool contains_text(std::span<const std::byte> commands,
                   std::string_view text) {
  const auto bytes = std::as_bytes(std::span(text.data(), text.size()));
  return std::search(commands.begin(), commands.end(), bytes.begin(), bytes.end()) !=
         commands.end();
}

void owned_source_and_cache_lifetime() {
  Host host;
  render::TextMeasurer measurer(host.callbacks());
  ui::SettingsCreditsTextContent content;
  std::string source(60, 'A');
  content.set_text(ui::SettingsCreditsText::made_by, source);
  source.assign("replaced");
  const auto initial_metrics = content.measure(constraints, host.callbacks(), measurer);
  const auto initial = paint(content, host, measurer);
  assert(contains_text(initial, std::string(60, 'A')));
  assert(!contains_text(initial, source));
  assert(!contains_text(initial, "Privacy Policy"));
  assert(!contains_text(initial, "Terms of Service"));
  const auto calls = host.calls;
  assert(paint(content, host, measurer) == initial);
  assert(host.calls == calls);

  host.factor = 1.0;
  const auto retained = content.measure(constraints, host.callbacks(), measurer);
  assert(retained.content.size.minimum == initial_metrics.content.size.minimum);
  assert(host.calls == calls);
  content.invalidate_measurements();
  const auto changed = content.measure(constraints, host.callbacks(), measurer);
  assert(host.calls > calls);
  assert(changed.content.size.minimum.width >
         initial_metrics.content.size.minimum.width);
}

void translators_are_owned_and_atomic() {
  Host host;
  render::TextMeasurer measurer(host.callbacks());
  ui::SettingsCreditsTextContent content;
  assert(!content.translators_present());
  std::string source = "First<n/>Second";
  assert(content.set_translators(source));
  source.assign("replaced");
  assert(content.translators_present());
  const auto initial = paint(content, host, measurer);
  assert(contains_text(initial, "First"));
  assert(contains_text(initial, "Second"));
  assert(!contains_text(initial, source));
  const auto metrics = content.measure(constraints, host.callbacks(), measurer);
  assert(metrics.translators.count == 4);
  assert(metrics.links.size.minimum == (ui::CheckboxExtent{300.0f, 100.0f}));

  for (const std::string_view unsupported :
       {"name&", "First<n />Second", "<c>name</c>", "<sym/>"}) {
    assert(!content.set_translators(unsupported));
    assert(content.translators_present());
    assert(paint(content, host, measurer) == initial);
  }
  assert(paint(content, host, measurer,
               {100000.0f, 100000.0f, 1.0f, 1.0f}).empty());
}

void visibility_uses_original_trim_set() {
  Host host;
  render::TextMeasurer measurer(host.callbacks());
  ui::SettingsCreditsTextContent content;
  const auto empty = paint(content, host, measurer);
  for (const std::string_view source : {"", " \t\n\f\r ", "\n\n", "\t"}) {
    assert(content.set_translators(source));
    assert(!content.translators_present());
    assert(content.measure(constraints, host.callbacks(), measurer).translators.count == 0);
    assert(paint(content, host, measurer) == empty);
  }
  assert(content.set_translators("\v"));
  assert(content.translators_present());
  assert(content.set_translators("<n/>"));
  assert(content.translators_present());
  assert(content.measure(constraints, host.callbacks(), measurer).translators.count == 4);
}

}  // namespace

int main() {
  owned_source_and_cache_lifetime();
  translators_are_owned_and_atomic();
  visibility_uses_original_trim_set();
}
