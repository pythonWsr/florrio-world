#include "browser/home_nickname_prompt.hpp"
#include "core/localization_data.hpp"

#include <cassert>
#include <memory>
#include <string>

namespace {

using namespace florr::client;

struct Host {
  unsigned updates{};
  browser::HomeNicknameInputPlacement placement{};
  std::string value{};

  browser::HomeNicknameInputSink sink() noexcept {
    return {this, [](void* context,
                     const browser::HomeNicknameInputPlacement& placement,
                     std::string_view value) noexcept {
      auto& host = *static_cast<Host*>(context);
      ++host.updates;
      host.placement = placement;
      host.value = value;
    }};
  }
};

void nickname_prompt() {
  render::TextMeasurer measurer{{
      nullptr, [](void*, std::string_view value, float size) noexcept {
        return static_cast<double>(value.size()) * size * 0.5;
      }, nullptr, nullptr, false, true}};
  core::LocalizationCatalog catalog;
  assert(catalog.load_resources(core::resources()).invalid == 0);
  browser::HomeNicknamePrompt prompt{measurer, catalog};
  input::InputRegistry registry;
  const auto commands = std::make_unique<render::CanvasCommands>();
  Host host;
  prompt.set_native_input_sink(host.sink());
  prompt.refresh_labels();
  const auto paint = [&](bool enabled = true) {
    commands->clear();
    prompt.begin_frame();
    assert(!prompt.rendered());
    const auto result = prompt.render(
        *commands, registry, 77, {1, 0, 0, 1, 0, 0}, enabled);
    assert(prompt.rendered());
    return result;
  };
  const auto size = prompt.measure({{1, 1}, {2, 2}});
  assert(size.preferred.width == 565.0f);
  assert(size.preferred.height == 186.0000152587890625f);
  assert(size.minimum == size.preferred && size.maximum == size.preferred);
  assert(prompt.metrics().button.width == 89.5f);
  assert(prompt.placement().input.x == 50.0f);
  assert(prompt.placement().input.y == 30.0f);
  assert(!prompt.valid() && !paint());
  assert(registry.registration_count() == 1);
  assert(host.updates == 1 && host.value.empty());
  assert(host.placement.x == 55.0f && host.placement.y == 35.0f);
  assert(host.placement.width == 345.0f && host.placement.height == 40.0f);
  assert(host.placement.font_size == 32.0f);
  assert(host.placement.padding == 7.68);
  assert(host.placement.max_length == 13);
  assert(host.placement.enabled && !host.placement.request_focus);

  prompt.set_input("AbC_123");
  assert(prompt.valid() && prompt.input() == "AbC_123");
  registry.clear_registrations();
  assert(!paint() && registry.registration_count() == 1);
  const input::Point center{
      prompt.placement().button.x + prompt.metrics().button.width * 0.5f,
      prompt.placement().button.y + prompt.metrics().button.height * 0.5f};
  assert(registry.dispatch_frame({center, true, true}).has_value());
  assert(!paint());
  assert(registry.dispatch_frame({center, false, false, true}).has_value());
  assert(paint());
  assert(registry.dispatch_frame({{-1000.0f, -1000.0f}}).has_value());
  assert(!paint());

  registry.reset();
  prompt.request_focus(true);
  assert(!paint(false) && registry.registration_count() == 0);
  assert(!host.placement.enabled && host.placement.request_focus);
  prompt.set_input("a__bc");
  assert(!prompt.valid());
  assert(prompt.rejection() == core::NicknameRejection::adjacent_separators);
  assert(!paint() && registry.registration_count() == 1);
  assert(registry.dispatch_frame({center, true, true}).has_value());
  assert(!paint());
  assert(registry.dispatch_frame({center, false, false, true}).has_value());
  assert(!paint());
  prompt.set_error("Nickname already taken.");
  (void)prompt.measure({});
  assert(prompt.placement().error.y == 166.4000091552734375f);
  prompt.set_error({});
  assert(prompt.measure({}).preferred == size.preferred);

  commands->clear();
  (void)prompt.render(*commands, registry, 77, {2, 0, 0, 2, 11, 17});
  assert(host.placement.x == 121.0f && host.placement.y == 87.0f);
  assert(host.placement.width == 690.0f && host.placement.height == 80.0f);
  assert(host.placement.font_size == 64.0f && host.placement.padding == 15.36);
  registry.reset();
  commands->clear();
  prompt.release(*commands);
  assert(commands->command_size() == 10);
  commands->clear();
  prompt.release(*commands);
  assert(commands->command_size() == 0);
}

}  // namespace

int main() { nickname_prompt(); }
