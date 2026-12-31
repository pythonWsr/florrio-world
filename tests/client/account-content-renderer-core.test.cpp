#include "core/localization_data.hpp"
#include "ui/account_content_renderer.hpp"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace florr::client;

constexpr std::array providers{ui::AccountProvider::passkey,
                                ui::AccountProvider::discord,
                                ui::AccountProvider::apple};

struct Event {
  enum class Kind { icon, provider, sign_out };
  Kind kind;
  ui::AccountProvider provider{};
  std::size_t registrations{};
  std::size_t bytes{};
};

struct Fixture {
  core::LocalizationCatalog catalog;
  unsigned width_calls{};
  render::TextMeasurer measurer{
      {this,
       [](void* opaque, std::string_view text, float size) noexcept {
         ++static_cast<Fixture*>(opaque)->width_calls;
         return static_cast<double>(text.size()) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  net::HomeProfileHeader profile;
  ui::AccountContentState current{.profile = &profile};
  ui::AccountSupportPinReveal reveal;
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands =
      std::make_unique<render::CanvasCommands>();
  std::vector<Event> events;
  bool link_discord_after_passkey{};
  bool remove_profile_on_sign_out{};
  ui::AccountContentRenderer renderer{
      catalog, measurer, reveal, 250.0f,
      {.context = this,
       .state = [](void* opaque) noexcept {
         return static_cast<Fixture*>(opaque)->current;
       },
       .draw_icon = [](void* opaque, render::CanvasCommands&, std::uint32_t,
                       ui::AccountProvider provider, const input::Affine&) {
         static_cast<Fixture*>(opaque)->record(Event::Kind::icon, provider);
       },
       .provider_released = [](void* opaque, ui::AccountProvider provider) {
         auto& fixture = *static_cast<Fixture*>(opaque);
         fixture.record(Event::Kind::provider, provider);
         if (fixture.link_discord_after_passkey &&
             provider == ui::AccountProvider::passkey)
           fixture.current.links.discord = true;
       },
       .sign_out_released = [](void* opaque) {
         auto& fixture = *static_cast<Fixture*>(opaque);
         fixture.record(Event::Kind::sign_out);
         if (fixture.remove_profile_on_sign_out) fixture.current.profile = nullptr;
       }}};
  ui::AccountContentView view{
      .surface = 77, .clip = {-10000, -10000, 20000, 20000},
      .passkey_visual_progress = 1.0f, .provider_button_width = 250.0f};

  Fixture() {
    catalog.load_resources(core::resources());
    catalog.select_locale("en-US");
    profile.nickname = "Original Name";
    profile.public_handle = "public-account";
    profile.support_pin = "visible-only-pin";
    for (const auto provider : providers)
      renderer.set_provider_label(provider, "Provider");
    renderer.set_sign_out_label("Sign out");
    const ui::TextAtom atom{"Link your accounts"};
    renderer.set_link_info(
        ui::make_single_line_text_document(std::span{&atom, 1}));
  }

  ~Fixture() { renderer.release(registry); }

  void record(Event::Kind kind,
              ui::AccountProvider provider = ui::AccountProvider::passkey) {
    events.push_back(
        {kind, provider, registry.registration_count(),
         commands->command_bytes().size()});
  }

  void paint() {
    commands->clear();
    registry.clear_registrations();
    events.clear();
    const auto content = ui::measure_account_content(renderer.layout_input(
        {.constraints = {{600, 568}, {600, 568}},
         .provider_button_width = view.provider_button_width,
         .passkey_layout_progress = 1.0f, .passkey_available = true}));
    const auto pad = [](ui::CheckboxExtent size) {
      return ui::CheckboxExtent{size.width + 40.0f, size.height + 40.0f};
    };
    const ui::CheckboxSizeRange padded{
        pad(content.size.minimum), pad(content.size.preferred),
        pad(content.size.maximum)};
    renderer.render(*commands, registry,
                    {{{640, 608}, {640, 608}}, {{600, 568}, {600, 568}},
                     padded, padded},
                    content, view);
  }

  void releases(bool stale = false, bool touch = false) {
    const auto generation = stale ? input::InputGeneration{0}
                                  : registry.generation();
    for (const auto provider : providers) {
      auto& control = renderer.provider_control(provider);
      control.target.pointer = {.generation = generation,
                                .primary_released = !touch};
      control.target.pointer.released_touches = touch ? 2 : 0;
    }
    renderer.sign_out_control().target.pointer = {
        .generation = generation, .primary_released = !touch};
    renderer.sign_out_control().target.pointer.released_touches = touch ? 2 : 0;
  }

  bool contains_text_bytes(std::string_view text) const {
    const auto bytes = commands->command_bytes();
    return std::search(bytes.begin(), bytes.end(), text.begin(), text.end(),
                       [](std::byte byte, char character) {
                         return std::to_integer<unsigned char>(byte) ==
                                static_cast<unsigned char>(character);
                       }) != bytes.end();
  }
};

void action_order_and_gates() {
  for (const bool touch : {false, true}) {
    Fixture fixture;
    fixture.releases(false, touch);
    fixture.paint();
    assert(fixture.events.size() == 7);
    for (std::size_t index = 0; index < providers.size(); ++index) {
      const auto& icon = fixture.events[index * 2];
      const auto& release = fixture.events[index * 2 + 1];
      assert(icon.kind == Event::Kind::icon && icon.provider == providers[index]);
      assert(release.kind == Event::Kind::provider &&
             release.provider == providers[index]);
      assert(icon.registrations == index + 1);
      assert(release.registrations == index + 1);
      assert(release.bytes > icon.bytes);  // Label drawing precedes the effect.
    }
    const auto& sign_out = fixture.events.back();
    assert(sign_out.kind == Event::Kind::sign_out);
    assert(sign_out.registrations == 3);
    assert(sign_out.bytes > fixture.events[5].bytes);
    assert(fixture.registry.registration_count() == 5);

    fixture.releases(true, touch);
    fixture.paint();
    assert(fixture.events.size() == 3);
    assert(std::all_of(fixture.events.begin(), fixture.events.end(),
                       [](const Event& event) {
                         return event.kind == Event::Kind::icon;
                       }));

    fixture.releases(false, touch);
    fixture.current.links = {true, true, true};
    fixture.paint();
    assert(fixture.events.size() == 4);
    assert(fixture.events.back().kind == Event::Kind::sign_out);
    assert(fixture.events.back().registrations == 0);
    assert(fixture.registry.registration_count() == 2);
  }
}

void effects_refresh_later_children() {
  Fixture fixture;
  fixture.releases();
  fixture.link_discord_after_passkey = true;
  fixture.remove_profile_on_sign_out = true;
  fixture.paint();
  assert(fixture.events.size() == 6);
  assert(fixture.events[1].provider == ui::AccountProvider::passkey);
  assert(fixture.events[2].kind == Event::Kind::icon &&
         fixture.events[2].provider == ui::AccountProvider::discord);
  assert(fixture.events[2].registrations == 1);
  assert(fixture.events[4].kind == Event::Kind::provider &&
         fixture.events[4].provider == ui::AccountProvider::apple);
  assert(fixture.events.back().registrations == 2);
  assert(!fixture.contains_text_bytes(fixture.profile.nickname));
  assert(!fixture.contains_text_bytes(fixture.profile.public_handle));
  assert(fixture.registry.registration_count() == 4);
  assert(!fixture.renderer.pin_control().interaction_registered);
}

void pin_drawing_and_reveal_lifetime() {
  Fixture fixture;
  fixture.renderer.pin_control().target.pointer = {
      .generation = fixture.registry.generation(), .primary_released = true};
  fixture.paint();
  assert(fixture.reveal.revealed());
  assert(!fixture.contains_text_bytes(fixture.profile.support_pin));
  fixture.renderer.pin_control().target.pointer.primary_released = false;
  fixture.paint();
  assert(fixture.contains_text_bytes(fixture.profile.support_pin));

  fixture.current.profile = nullptr;
  fixture.view.clip = {10000, 10000, 1, 1};
  fixture.paint();
  assert(fixture.reveal.revealed());
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.commands->command_bytes().empty());
  fixture.view.clip = {-10000, -10000, 20000, 20000};
  fixture.paint();
  assert(!fixture.reveal.revealed());
  assert(fixture.registry.registration_count() == 5);
  assert(!fixture.renderer.pin_control().interaction_registered);
}

void dimensions_cache_and_release() {
  Fixture fixture;
  fixture.view.provider_button_width = 100.0f;
  fixture.paint();
  const auto& provider =
      fixture.renderer.provider_control(ui::AccountProvider::discord).target;
  const auto& sign_out = fixture.renderer.sign_out_control().target;
  assert(provider.region[1].x - provider.region[0].x == 250.0f);
  assert(sign_out.region[1].x - sign_out.region[0].x == 100.0f);
  const auto measured = fixture.width_calls;
  fixture.paint();
  assert(fixture.width_calls == measured);
  fixture.renderer.invalidate_measurements();
  fixture.paint();
  assert(fixture.width_calls > measured);

  (void)fixture.registry.dispatch_frame({});
  assert(fixture.registry.previous_registrations().size() == 5);
  fixture.renderer.release(fixture.registry);
  assert(fixture.registry.previous_registrations().empty());
  assert(!fixture.registry.selected_target());
  fixture.renderer.release(fixture.registry);
  fixture.paint();
  assert(fixture.registry.registration_count() == 5);
}
}  // namespace

int main() {
  action_order_and_gates();
  effects_refresh_later_children();
  pin_drawing_and_reveal_lifetime();
  dimensions_cache_and_release();
}
