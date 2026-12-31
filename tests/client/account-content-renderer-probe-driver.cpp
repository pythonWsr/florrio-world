#include "browser/login_icons.hpp"
#include "core/localization_data.hpp"
#include "ui/account_content_renderer.hpp"

#include <algorithm>
#include <bit>
#include <iomanip>
#include <iostream>
#include <memory>

namespace {
using namespace florr::client;

constexpr std::array providers{ui::AccountProvider::passkey,
                                ui::AccountProvider::discord,
                                ui::AccountProvider::apple};

struct Fixture {
  core::LocalizationCatalog catalog;
  render::TextMeasurer measurer{
      {nullptr,
       [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(std::count_if(
                    text.begin(), text.end(), [](unsigned char byte) {
                      return (byte & 0xc0) != 0x80;
                    })) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  net::HomeProfileHeader profile;
  ui::AccountContentState state;
  ui::AccountSupportPinReveal reveal;
  browser::LoginIconRenderer icons;
  ui::AccountContentRenderer renderer;
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands =
      std::make_unique<render::CanvasCommands>();

  Fixture() : renderer(catalog, measurer, reveal, 250.0f,
      {.context = this,
       .state = [](void* opaque) noexcept {
         return static_cast<Fixture*>(opaque)->state;
       },
       .draw_icon = [](void* opaque, render::CanvasCommands& commands,
                       std::uint32_t surface, ui::AccountProvider kind,
                       const input::Affine& transform) {
         const auto action = kind == ui::AccountProvider::passkey
             ? browser::TitleLoginAction::passkey
             : kind == ui::AccountProvider::discord
                 ? browser::TitleLoginAction::discord
                 : browser::TitleLoginAction::apple;
         (void)static_cast<Fixture*>(opaque)->icons.draw_icon(
             commands, surface, action, transform);
       }}) {
    catalog.load_resources(core::resources());
    catalog.select_locale("en-US");
    renderer.set_sign_out_label("Sign out");
    const ui::TextAtom atom{"Link your accounts"};
    renderer.set_link_info(
        ui::make_single_line_text_document(std::span{&atom, 1}));
    unsigned id = 1;
    for (const auto kind : providers)
      renderer.provider_control(kind).target.id = {id++};
    renderer.sign_out_control().target.id = {id++};
    renderer.pin_control().target.id = {id};
    while (registry.generation().value < 7)
      (void)registry.dispatch_frame({});
  }

  ~Fixture() {
    renderer.release(registry);
    commands->clear();
    icons.release(*commands);
  }
};

float nonnegative(float value) { return std::max(value, 0.0f); }

}  // namespace

int main() {
  Fixture fixture;
  ui::AccountContentView view{.surface = 77};
  ui::AccountContentMeasureInput input;
  unsigned mode{}, generation{}, active_touches{}, alignment{}, outer_alignment{};
  int hovered{}, pressed{};
  bool profile{}, revealed{}, pin_released{};
  bool preserve_reveal{};
  std::array<std::string, 3> labels;
  std::vector<std::string> link_info;
  std::size_t line_count{};
  while (std::cin >> input.passkey_layout_progress >>
         view.passkey_visual_progress >> input.passkey_available >>
         input.provider_button_width >> profile >>
         fixture.state.links.passkey >> fixture.state.links.discord >>
         fixture.state.links.apple >> mode >> revealed >> generation >>
         pin_released >> hovered >> pressed >> active_touches >>
         alignment >> outer_alignment >> preserve_reveal >>
         input.constraints.minimum.width >> input.constraints.minimum.height >>
         input.constraints.maximum.width >> input.constraints.maximum.height >>
         view.clip.left >> view.clip.top >> view.clip.width >> view.clip.height >>
         view.clip_origin.x >> view.clip_origin.y >>
         view.transform[0] >> view.transform[1] >> view.transform[2] >>
         view.transform[3] >> view.transform[4] >> view.transform[5] >>
         std::quoted(fixture.profile.nickname) >>
         std::quoted(fixture.profile.public_handle) >>
         std::quoted(fixture.profile.support_pin) >>
         std::quoted(labels[0]) >> std::quoted(labels[1]) >> std::quoted(labels[2]) >>
         line_count) {
    std::vector<std::string> lines(line_count);
    for (auto& line : lines) std::cin >> std::quoted(line);
    if (lines != link_info) {
      ui::TextDocument document;
      for (const auto& line : lines) {
        const ui::TextAtom atom{line};
        document.append_line(std::span{&atom, 1});
      }
      fixture.renderer.set_link_info(std::move(document));
      link_info = std::move(lines);
    }
    fixture.state.profile = profile ? &fixture.profile : nullptr;
    fixture.state.passkey_mode = static_cast<core::PasskeyMode>(mode);
    view.horizontal_alignment = static_cast<ui::CheckboxAlignment>(alignment);
    view.vertical_alignment = static_cast<ui::CheckboxAlignment>(outer_alignment);
    view.provider_button_width = input.provider_button_width;
    if (!preserve_reveal && fixture.reveal.revealed() != revealed) {
      ui::ButtonControl release;
      release.target.pointer = {.generation = {7}, .primary_released = true};
      fixture.reveal.after_cell_registered(true, release, {7});
    }
    for (std::size_t index = 0; index < providers.size(); ++index)
      fixture.renderer.set_provider_label(providers[index], labels[index]);
    const auto limits = input.constraints;
    input.constraints = {
        {nonnegative(limits.minimum.width + -40.0f),
         nonnegative(limits.minimum.height + -40.0f)},
        {nonnegative(limits.maximum.width + -40.0f),
         nonnegative(limits.maximum.height + -40.0f)}};
    const auto content =
        ui::measure_account_content(fixture.renderer.layout_input(input));
    const auto pad = [](ui::CheckboxExtent extent) {
      return ui::CheckboxExtent{extent.width + 40.0f, extent.height + 40.0f};
    };
    const ui::CheckboxSizeRange padded{
        pad(content.size.minimum), pad(content.size.preferred),
        pad(content.size.maximum)};
    const ui::AccountOuterMetrics outer{
        limits, input.constraints, padded, padded};
    std::array<ui::ButtonControl*, 5> controls{
        &fixture.renderer.provider_control(providers[0]),
        &fixture.renderer.provider_control(providers[1]),
        &fixture.renderer.provider_control(providers[2]),
        &fixture.renderer.sign_out_control(), &fixture.renderer.pin_control()};
    for (std::size_t index = 0; index < controls.size(); ++index) {
      auto& control = *controls[index];
      control.target.pointer = {
          .generation = {generation},
          .primary_down = static_cast<int>(index) == pressed,
          .primary_released = index == 4 && pin_released,
          .hovered = static_cast<int>(index) == hovered};
      control.target.pointer.active_touches = static_cast<int>(index) == pressed
          ? active_touches : 0;
    }
    fixture.commands->clear();
    fixture.registry.clear_registrations();
    fixture.renderer.render(*fixture.commands, fixture.registry, outer, content, view);
    for (const auto value : std::array{
             padded.minimum.width, padded.minimum.height,
             padded.preferred.width, padded.preferred.height,
             padded.maximum.width, padded.maximum.height})
      std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
    std::cout << fixture.registry.registration_count() << ' '
              << fixture.reveal.revealed() << ' ';
    (void)fixture.registry.dispatch_frame({});
    std::cout << '[';
    bool first = true;
    for (const auto* target : fixture.registry.previous_registrations()) {
      if (!first) std::cout << ',';
      first = false;
      std::cout << target->id.value;
    }
    std::cout << "] ";
    fixture.registry = input::InputRegistry{};
    while (fixture.registry.generation().value < 7)
      (void)fixture.registry.dispatch_frame({});
    constexpr std::string_view hex = "0123456789abcdef";
    for (const auto byte : fixture.commands->command_bytes()) {
      const auto value = std::to_integer<unsigned>(byte);
      std::cout << hex[value >> 4] << hex[value & 15];
    }
    std::cout << '\n';
  }
}
