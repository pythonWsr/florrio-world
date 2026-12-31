#include "ui/account_text.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

std::string read_bytes() {
  std::string token, value;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    value.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return value;
}

void write_bytes(std::string_view value) {
  for (const auto byte : value)
    std::cout << std::hex << std::setw(2) << std::setfill('0')
              << static_cast<unsigned>(static_cast<unsigned char>(byte));
  std::cout << std::dec;
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace net = florr::client::net;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  render::TextMeasurer measurer({
      .width = [](void*, std::string_view value, float size) noexcept {
        return static_cast<double>(value.size()) * size;
      },
      .cache_measurements = true});
  std::string locale;
  unsigned kind, present, revealed, cached;
  std::uint32_t font;
  while (std::cin >> locale >> kind >> present >> revealed >> cached >> font) {
    if (!catalog.select_locale(locale)) return 1;
    net::HomeProfileHeader profile;
    profile.public_handle = read_bytes();
    profile.support_pin = read_bytes();
    profile.nickname = read_bytes();
    const auto initial = read_bytes();
    ui::AccountText owner(catalog);
    const auto selected = static_cast<ui::AccountTextKind>(kind);
    auto& text = owner.update(selected, nullptr, false);
    text.set_text(initial);
    text.set_font_size(std::bit_cast<float>(font));
    if (cached) (void)measurer.width(text);
    owner.update(selected, present ? &profile : nullptr, revealed != 0);
    std::cout << "{\"text\":\"";
    write_bytes(text.text());
    std::cout << "\",\"font\":" << std::bit_cast<std::uint32_t>(text.font_size())
              << ",\"cached\":" << (text.cached() ? "true" : "false") << "}\n";
  }
}
