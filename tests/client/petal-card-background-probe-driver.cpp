#include "ui/petal_card_background.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

namespace {
namespace render = florr::client::render;
namespace ui = florr::client::ui;

void read_affine(florr::client::input::Affine& affine) {
  for (auto& value : affine) {
    std::uint32_t bits;
    std::cin >> bits;
    value = std::bit_cast<float>(bits);
  }
}

void read_color(ui::CheckboxColor& color) {
  for (auto& channel : color) {
    unsigned value;
    std::cin >> value;
    channel = static_cast<std::uint8_t>(value);
  }
}

void write_affine(const florr::client::input::Affine& affine) {
  std::cout << '[';
  bool comma = false;
  for (const auto value : affine) {
    if (comma) std::cout << ',';
    comma = true;
    std::cout << std::bit_cast<std::uint32_t>(value);
  }
  std::cout << ']';
}

void write(render::CanvasCommands& commands,
           const ui::PetalCardBackgroundPaint& paint,
           const ui::PetalCardBackgroundRenderer& renderer) {
  constexpr char digits[] = "0123456789abcdef";
  std::cout << "[\"";
  for (const auto byte : commands.command_bytes()) {
    const auto value = std::to_integer<unsigned char>(byte);
    std::cout << digits[value >> 4] << digits[value & 15];
  }
  std::cout << "\",";
  write_affine(paint.local);
  std::cout << ',';
  write_affine(paint.synchronized_transform);
  std::cout << ',' << paint.affine_dirty << ',' << paint.round_join_cached
            << ',' << std::bit_cast<std::uint32_t>(paint.line_width) << ",["
            << unsigned(paint.fill[0]) << ',' << unsigned(paint.fill[1]) << ','
            << unsigned(paint.fill[2]) << "],[" << unsigned(paint.stroke[0])
            << ',' << unsigned(paint.stroke[1]) << ',' << unsigned(paint.stroke[2])
            << "]," << unsigned(paint.composite) << ",[";
  bool comma = false;
  for (unsigned category = 0; category < 12; ++category) {
    if (comma) std::cout << ',';
    comma = true;
    std::cout << '[';
    bool entry_comma = false;
    for (const auto& entry : renderer.entries(category)) {
      if (entry_comma) std::cout << ',';
      entry_comma = true;
      std::cout << '[' << entry.surface << ','
                << std::bit_cast<std::uint32_t>(entry.raster.density) << ','
                << entry.raster.width << ',' << entry.raster.height << ','
                << entry.grayscale << ',' << entry.valid << ']';
    }
    std::cout << ']';
  }
  std::cout << "]]\n";
}
}  // namespace

int main() {
  static render::CanvasCommands commands;
  unsigned count;
  while (std::cin >> count) {
    commands.reset();
    ui::PetalCardBackgroundRenderer renderer;
    for (unsigned index = 0; index < count; ++index) {
      ui::PetalCardBackgroundPaint paint{.canvas = 77};
      unsigned shape, enabled, direct, type, rarity, mode, grayscale, composite;
      unsigned join, dirty, compose, invalidate;
      std::uint32_t side, line;
      std::uint64_t alpha;
      std::cin >> shape >> enabled >> direct >> type >> rarity >> side >> mode
               >> grayscale;
      for (auto& channel : paint.color_transform.premultiplied_tint) {
        unsigned value;
        std::cin >> value;
        channel = static_cast<std::uint8_t>(value);
      }
      std::cin >> composite >> join >> dirty >> compose >> alpha >> line >> invalidate;
      for (auto* affine : {&paint.local, &paint.parent, &paint.density_parent,
                           &paint.synchronized_transform}) read_affine(*affine);
      read_color(paint.fill);
      read_color(paint.stroke);
      paint.color_transform.grayscale = grayscale != 0;
      paint.composite = static_cast<render::CompositeOperation>(composite);
      paint.round_join_cached = join != 0;
      paint.affine_dirty = dirty != 0;
      paint.compose = compose != 0;
      paint.alpha = std::bit_cast<double>(alpha);
      paint.line_width = std::bit_cast<float>(line);
      commands.clear();
      if (invalidate) {
        commands.release_surface(invalidate);
        renderer.invalidate_surface(invalidate);
      }
      if (shape) {
        ui::render_petal_card_background_shape(commands, paint,
                                              std::bit_cast<float>(side));
      } else {
        (void)ui::begin_petal_card_frame(commands, paint, std::bit_cast<float>(side));
        (void)renderer.draw(commands, paint,
            {static_cast<std::uint8_t>(type), static_cast<std::uint8_t>(rarity)},
            enabled != 0, direct != 0, mode != 0);
      }
      write(commands, paint, renderer);
    }
  }
}
