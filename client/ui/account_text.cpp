#include "ui/account_text.hpp"

#include <string>
#include <string_view>

namespace florr::client::ui {
namespace {

std::size_t text_index(AccountTextKind kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= 6) __builtin_trap();
  return index;
}

}  // namespace

AccountText::AccountText(core::LocalizationCatalog& catalog) : catalog_(catalog) {
  for (auto& text : texts_) text.set_font_size(16.0f);
}

render::MeasuredText& AccountText::update(
    AccountTextKind kind, const net::HomeProfileHeader* profile,
    bool support_pin_revealed) {
  std::string value;
  const auto translate = [this](std::string_view key) {
    return catalog_.translate(key).text;
  };
  switch (kind) {
    case AccountTextKind::display_name:
      if (profile)
        value = profile->nickname.empty()
            ? translate("UI/Login/GuestName") : profile->nickname;
      break;
    case AccountTextKind::account_id_label:
      if (profile) value = translate("UI/Login/AccountID");
      break;
    case AccountTextKind::account_id:
      value = profile ? profile->public_handle : translate("UI/Login/Connecting");
      break;
    case AccountTextKind::support_pin:
      if (profile && !profile->support_pin.empty()) {
        if (support_pin_revealed) {
          const std::array<net::TranslationArgument, 1> arguments{
              profile->support_pin};
          value = catalog_.translate("UI/Login/SupportPIN", arguments).text;
        } else {
          value = translate("UI/Login/SupportPINHidden");
        }
      }
      break;
    case AccountTextKind::support_pin_instructions1:
      if (profile) value = translate("UI/Login/SupportPINInstructions1");
      break;
    case AccountTextKind::support_pin_instructions2:
      if (profile) value = translate("UI/Login/SupportPINInstructions2");
      break;
  }

  auto& text = texts_[text_index(kind)];
  if (text.text() != value) text.set_text(value);
  if (text.font_size() != 16.0f) text.set_font_size(16.0f);
  return text;
}

const render::MeasuredText& AccountText::text(AccountTextKind kind) const noexcept {
  return texts_[text_index(kind)];
}

void AccountText::invalidate_measurements() noexcept {
  for (auto& text : texts_) text.invalidate();
}

}  // namespace florr::client::ui
