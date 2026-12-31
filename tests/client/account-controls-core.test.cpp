#include "ui/account_controls.hpp"
#include "ui/account_text.hpp"

#include <cassert>
#include <cstdint>

using namespace florr::client;

int main() {
  constexpr ui::ButtonColor color{23, 167, 241};
  constexpr ui::ButtonColor gray{119, 119, 119};
  ui::AccountProviderLinks links{true, true, true};
  for (const auto provider : {ui::AccountProvider::passkey,
                              ui::AccountProvider::discord,
                              ui::AccountProvider::apple}) {
    const auto linked = ui::account_provider_presentation(
        provider, color, &links, core::PasskeyMode::link);
    assert(linked.color == gray && !linked.interactive && linked.linked_label);
    const auto absent = ui::account_provider_presentation(
        provider, color, nullptr, core::PasskeyMode::idle);
    assert(absent.color == color && absent.interactive && !absent.linked_label);
  }
  links = {};
  const auto linking = ui::account_provider_presentation(
      ui::AccountProvider::passkey, color, &links, core::PasskeyMode::link);
  assert(linking.color == gray && !linking.interactive && !linking.linked_label);
  const auto discord = ui::account_provider_presentation(
      ui::AccountProvider::discord, color, &links, core::PasskeyMode::link);
  assert(discord.color == color && discord.interactive && !discord.linked_label);

  ui::ButtonControl control;
  constexpr input::InputGeneration generation{19};
  control.target.pointer.generation = generation;
  control.keyboard_activation_down = true;
  control.target.pointer.primary_down = true;
  control.target.pointer.primary_pressed = true;
  control.target.pointer.active_touches = 3;
  assert(!ui::account_provider_released(discord, control, generation));
  control.target.pointer.released_touches = 1;
  assert(ui::account_provider_released(discord, control, generation));
  assert(!ui::account_provider_released(linking, control, generation));
  assert(!ui::account_provider_released(discord, control, {20}));
  control.target.pointer.released_touches = 0;
  control.target.pointer.primary_released = true;
  assert(ui::account_provider_released(discord, control, generation));

  ui::AccountSupportPinReveal reveal;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::AccountText text(catalog);
  net::HomeProfileHeader profile;
  profile.support_pin = "synthetic-pin";
  const auto hidden = text.update(ui::AccountTextKind::support_pin, &profile,
                                   reveal.revealed()).text();
  reveal.after_cell_registered(true, control, generation);
  assert(reveal.revealed());
  assert(text.text(ui::AccountTextKind::support_pin).text() == hidden);
  assert(text.update(ui::AccountTextKind::support_pin, &profile,
                      reveal.revealed()).text() != hidden);
  control.target.pointer.primary_released = false;
  reveal.after_cell_registered(true, control, generation);
  assert(reveal.revealed());
  control.target.pointer.primary_released = true;
  reveal.after_cell_registered(true, control, {20});
  assert(reveal.revealed());
  reveal.after_cell_registered(true, control, generation);
  assert(!reveal.revealed());
  control.target.pointer.released_touches = 2;
  reveal.after_cell_registered(true, control, generation);
  assert(reveal.revealed());  // Mouse and multiple touches still toggle once.
  text.update(ui::AccountTextKind::support_pin, nullptr, reveal.revealed());
  assert(reveal.revealed());  // A skipped/cull branch makes no state mutation.
  reveal.after_cell_registered(false, control, {20});
  assert(!reveal.revealed());  // Absence clears even with stale input.
}
