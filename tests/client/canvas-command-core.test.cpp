#include "render/canvas_commands.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using florr::client::render::CanvasCommands;
using florr::client::render::FillRule;

void expect_bytes(const CanvasCommands& commands,
                  std::span<const std::uint8_t> expected) {
  const auto actual = commands.command_bytes();
  assert(actual.size() == expected.size());
  assert(std::equal(actual.begin(), actual.end(), expected.begin(),
      [](std::byte left, std::uint8_t right) {
        return std::to_integer<std::uint8_t>(left) == right;
      }));
  assert(commands.command_data() == actual.data());
  assert(commands.command_size() == actual.size());
}

void element_binding_uses_the_surface_allocator() {
  static CanvasCommands commands;
  commands.reset();
  std::string element = "canvas";
  const auto root = commands.create_surface_from_element(element, false);
  assert(root == 1);
  element.assign("changed");
  const auto offscreen = commands.create_surface(0, 0, 320, 180);
  assert(offscreen == 2);
  constexpr std::array<std::uint8_t, 27> expected{
      53, 1, 0, 0, 0, 'c', 'a', 'n', 'v', 'a', 's', 0, 0,
      0, 2, 0, 0, 0, 64, 1, 0, 0, 180, 0, 0, 0, 0};
  expect_bytes(commands, expected);

  commands.clear();
  commands.release_surface(root);
  assert(commands.create_surface_from_element("overlay", true) == root);
  constexpr std::array<std::uint8_t, 19> reused{
      1, 1, 0, 0, 0,
      53, 1, 0, 0, 0, 'o', 'v', 'e', 'r', 'l', 'a', 'y', 0, 1};
  expect_bytes(commands, reused);

  commands.clear();
  assert(commands.create_surface_from_element({}, true) == 3);
  constexpr std::array<std::uint8_t, 7> empty_id{53, 3, 0, 0, 0, 0, 1};
  expect_bytes(commands, empty_id);
  commands.reset();
  assert(commands.create_surface_from_element("canvas", true) == 1);
}

void element_ids_keep_utf8_bytes_and_command_alignment() {
  static CanvasCommands commands;
  commands.reset();
  constexpr char element[] = "\xe4\xb8\xbb\xe7\x94\xbb\xe5\xb8\x83";
  assert(commands.create_surface_from_element(element, true) == 1);
  commands.save(1);
  constexpr std::array<std::uint8_t, 21> expected{
      53, 1, 0, 0, 0, 0xe4, 0xb8, 0xbb, 0xe7, 0x94, 0xbb, 0xe5, 0xb8,
      0x83, 0, 1, 3, 1, 0, 0, 0};
  expect_bytes(commands, expected);
}

void image_loading_copies_opaque_payload_bytes() {
  static CanvasCommands commands;
  commands.reset();
  std::string source = "static/a";
  std::array<std::byte, 4> payload{
      std::byte{'<'}, std::byte{0}, std::byte{0xff}, std::byte{'>'}};
  const auto image = commands.load_image(source, payload);
  assert(image == 1);
  source.assign("changed");
  payload.fill(std::byte{0x7f});
  commands.draw_image(0, image);
  constexpr std::array<std::uint8_t, 39> expected{
      71, 1, 0, 0, 0, 's', 't', 'a', 't', 'i', 'c', '/', 'a', 0,
      4, 0, 0, 0, '<', 0, 0xff, '>',
      37, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  expect_bytes(commands, expected);
}

void image_handles_are_independent_and_reusable() {
  static CanvasCommands commands;
  commands.reset();
  assert(commands.create_surface_from_element("canvas", false) == 1);
  const auto first = commands.load_image("a.png");
  const auto second = commands.load_image("");
  assert(first == 1 && second == 2);
  commands.clear();
  commands.release_image(first);
  assert(commands.load_image("b.png") == first);
  assert(commands.load_image("c.png") == 3);
  constexpr std::array<std::uint8_t, 35> expected{
      72, 1, 0, 0, 0,
      71, 1, 0, 0, 0, 'b', '.', 'p', 'n', 'g', 0, 0, 0, 0, 0,
      71, 3, 0, 0, 0, 'c', '.', 'p', 'n', 'g', 0, 0, 0, 0, 0};
  expect_bytes(commands, expected);

  commands.clear();
  assert(commands.load_image({}) == 4);
  constexpr std::array<std::uint8_t, 10> empty_source{
      71, 4, 0, 0, 0, 0, 0, 0, 0, 0};
  expect_bytes(commands, empty_source);
  commands.reset();
  assert(commands.load_image("") == 1);
}

void image_payload_length_is_little_endian_and_not_terminated() {
  static CanvasCommands commands;
  commands.reset();
  std::array<std::byte, 257> payload{};
  for (std::size_t index = 0; index < payload.size(); ++index) {
    payload[index] = static_cast<std::byte>(index);
  }
  assert(commands.load_image("static/a", payload) == 1);
  commands.restore(9);
  constexpr std::array<std::uint8_t, 18> prefix{
      71, 1, 0, 0, 0, 's', 't', 'a', 't', 'i', 'c', '/', 'a', 0,
      1, 1, 0, 0};
  const auto actual = commands.command_bytes();
  assert(actual.size() == prefix.size() + payload.size() + 5);
  for (std::size_t index = 0; index < prefix.size(); ++index) {
    assert(actual[index] == static_cast<std::byte>(prefix[index]));
  }
  assert(std::equal(payload.begin(), payload.end(), actual.begin() + prefix.size()));
  constexpr std::array<std::byte, 5> suffix{
      std::byte{4}, std::byte{9}, std::byte{0}, std::byte{0}, std::byte{0}};
  assert(std::equal(suffix.begin(), suffix.end(), actual.end() - suffix.size()));
}

void image_payload_can_fill_the_command_capacity() {
  static CanvasCommands commands;
  commands.reset();
  constexpr std::size_t capacity = 1u << 20;
  const std::vector<std::byte> payload(capacity - 10, std::byte{0xa5});
  assert(commands.load_image("", payload) == 1);
  assert(commands.command_size() == capacity);
  const auto bytes = commands.command_bytes();
  assert(bytes[6] == std::byte{0xf6} && bytes[7] == std::byte{0xff} &&
      bytes[8] == std::byte{0x0f} && bytes[9] == std::byte{0});
  assert(std::equal(payload.begin(), payload.end(), bytes.begin() + 10));
  commands.clear();
  assert(commands.load_image("") == 2);
}

void path_fill_rules_match_the_host_bits() {
  static CanvasCommands commands;
  commands.reset();
  commands.fill_path(0x04030201, 0x08070605, FillRule::nonzero);
  commands.fill_path(0x04030201, 0x08070605, FillRule::even_odd);
  constexpr std::array<std::uint8_t, 20> expected{
      10, 1, 2, 3, 4, 5, 6, 7, 8, 1,
      10, 1, 2, 3, 4, 5, 6, 7, 8, 0};
  expect_bytes(commands, expected);
}

void text_stops_at_the_first_nul_without_losing_command_alignment() {
  static CanvasCommands commands;
  commands.reset();
  constexpr std::string_view text{"before\0after", 12};
  commands.fill_text(7, text, 0, 0);
  commands.stroke_text(7, std::string_view{"\0x", 2}, 0, 0);
  commands.save(7);
  constexpr std::array<std::uint8_t, 39> expected{
      40, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      'b', 'e', 'f', 'o', 'r', 'e', 0,
      41, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      3, 7, 0, 0, 0};
  expect_bytes(commands, expected);
}

}  // namespace

int main() {
  element_binding_uses_the_surface_allocator();
  element_ids_keep_utf8_bytes_and_command_alignment();
  image_loading_copies_opaque_payload_bytes();
  image_handles_are_independent_and_reusable();
  image_payload_length_is_little_endian_and_not_terminated();
  image_payload_can_fill_the_command_capacity();
  path_fill_rules_match_the_host_bits();
  text_stops_at_the_first_nul_without_losing_command_alignment();
}
