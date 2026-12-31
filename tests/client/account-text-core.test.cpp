#include "ui/account_text.hpp"

#include <array>
#include <cassert>
#include <string>

namespace {

namespace core = florr::client::core;
namespace net = florr::client::net;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

constexpr std::array kinds{
    ui::AccountTextKind::display_name, ui::AccountTextKind::account_id_label,
    ui::AccountTextKind::account_id, ui::AccountTextKind::support_pin,
    ui::AccountTextKind::support_pin_instructions1,
    ui::AccountTextKind::support_pin_instructions2};

void profile_gates_and_owned_strings() {
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::AccountText text(catalog);
  for (const auto kind : kinds) {
    const auto& value = text.update(kind, nullptr, true);
    assert(value.font_size() == 16.0f);
    assert(value.text() == (kind == ui::AccountTextKind::account_id
                               ? "(connecting)" : ""));
  }

  net::HomeProfileHeader profile;
  profile.public_handle = "account";
  profile.nickname = "nickname";
  profile.support_pin = "test-pin";
  assert(text.update(ui::AccountTextKind::display_name, &profile, false).text()
         == "nickname");
  assert(text.update(ui::AccountTextKind::account_id, &profile, false).text()
         == "account");
  assert(text.update(ui::AccountTextKind::account_id_label, &profile, false).text()
         == "Account ID:");
  assert(text.update(ui::AccountTextKind::support_pin, &profile, false).text()
         == "Support PIN: (click to show)");
  assert(text.update(ui::AccountTextKind::support_pin, &profile, true).text()
         == "Support PIN: test-pin");
  assert(text.update(ui::AccountTextKind::support_pin_instructions1,
                     &profile, false).text()
         == "Save this in case you lose access to your account");
  assert(text.update(ui::AccountTextKind::support_pin_instructions2,
                     &profile, false).text()
         == "Do not share your support PIN with anyone");

  profile.public_handle.clear();
  profile.nickname.clear();
  profile.support_pin.clear();
  assert(text.text(ui::AccountTextKind::display_name).text() == "nickname");
  assert(text.text(ui::AccountTextKind::account_id).text() == "account");
  assert(text.text(ui::AccountTextKind::support_pin).text()
         == "Support PIN: test-pin");
  assert(text.update(ui::AccountTextKind::display_name, &profile, true).text()
         == "Guest");
  assert(text.update(ui::AccountTextKind::account_id, &profile, true).text().empty());
  assert(text.update(ui::AccountTextKind::support_pin, &profile, true).text().empty());
  assert(!text.update(ui::AccountTextKind::support_pin_instructions1,
                      &profile, true).text().empty());
}

void cache_and_localization_lifetime() {
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::AccountText text(catalog);
  unsigned measurements = 0;
  render::TextMeasurer measurer({
      .context = &measurements,
      .width = [](void* context, std::string_view value, float size) noexcept {
        ++*static_cast<unsigned*>(context);
        return static_cast<double>(value.size()) * size;
      },
      .cache_measurements = true});
  net::HomeProfileHeader profile;
  for (const auto kind : kinds) {
    auto& value = text.update(kind, &profile, false);
    (void)measurer.width(value);
    assert(value.cached());
    assert(text.update(kind, &profile, true).cached());
  }
  assert(measurements == kinds.size());
  auto& label = text.update(ui::AccountTextKind::account_id_label, &profile, false);
  assert(label.cached());
  label.set_font_size(24.0f);
  (void)measurer.width(label);
  assert(label.cached());
  assert(!text.update(ui::AccountTextKind::account_id_label,
                      &profile, false).cached());
  assert(label.font_size() == 16.0f);

  assert(catalog.select_locale("zh_CN"));
  assert(text.update(ui::AccountTextKind::account_id_label, &profile, false).text()
         == "\xe8\xb4\xa6\xe5\x8f\xb7ID\xef\xbc\x9a");
  assert(!label.cached());
  assert(text.text(ui::AccountTextKind::display_name).text() == "Guest");
  assert(text.update(ui::AccountTextKind::display_name, &profile, false).text()
         == "\xe6\xb8\xb8\xe5\xae\xa2");
  assert(text.update(ui::AccountTextKind::account_id, nullptr, false).text()
         == "(\xe6\xad\xa3\xe5\x9c\xa8\xe8\xbf\x9e\xe6\x8e\xa5)");

  for (const auto kind : kinds)
    (void)measurer.width(text.update(kind, &profile, false));
  text.invalidate_measurements();
  for (const auto kind : kinds) assert(!text.text(kind).cached());
}

void native_byte_strings_are_not_cstrings() {
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::AccountText text(catalog);
  net::HomeProfileHeader profile;
  profile.public_handle = std::string("h\0x", 3);
  profile.nickname = std::string("\0name", 5);
  profile.support_pin = std::string("\0pin", 4);
  assert(text.update(ui::AccountTextKind::account_id, &profile, false).text()
         == profile.public_handle);
  assert(text.update(ui::AccountTextKind::display_name, &profile, false).text()
         == profile.nickname);
  assert(text.update(ui::AccountTextKind::support_pin, &profile, false).text()
         == "Support PIN: (click to show)");
  const auto formatted = std::string("Support PIN: ") + profile.support_pin;
  assert(text.update(ui::AccountTextKind::support_pin, &profile, true).text()
         == formatted);
}

}  // namespace

int main() {
  profile_gates_and_owned_strings();
  cache_and_localization_lifetime();
  native_byte_strings_are_not_cstrings();
}
