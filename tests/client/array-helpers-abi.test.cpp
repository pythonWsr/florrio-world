#include "host/array_helpers_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace {

namespace core = florr::client::core;

void compatibility_ranges_retain_word_values() {
  std::array<std::byte, 256> bytes{};
  const core::LinearMemory memory(bytes);
  memory.store<std::uint32_t>(17, 0, 0x11223344u);
  memory.store<std::uint32_t>(21, 0, 0x55667788u);
  memory.store<std::uint32_t>(25, 0, 0x99aabbccu);
  core::copy_words_forward(memory, 21, 17, 3);
  assert(memory.load<std::uint32_t>(21) == 0x11223344u);
  assert(memory.load<std::uint32_t>(25) == 0x11223344u);
  assert(memory.load<std::uint32_t>(29) == 0x11223344u);
  memory.store<std::uint32_t>(21, 0, 2);
  memory.store<std::uint32_t>(25, 0, 3);
  core::reverse_words(memory, 17, 29);
  assert(memory.load<std::uint32_t>(17) == 3);
  assert(memory.load<std::uint32_t>(21) == 2);
  assert(memory.load<std::uint32_t>(25) == 0x11223344u);
  core::reverse_bytes(memory, 17, 21);
  assert(memory.load<std::uint32_t>(17) == 0x03000000u);

  core::copy_words_forward(memory, 0xffffffffu, 0xffffffffu, 0);
  core::reverse_words(memory, 0xffffffffu, 0xffffffffu);
  core::reverse_bytes(memory, 0xffffffffu, 0xffffffffu);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    std::array<std::byte, 64> bytes{};
    const core::LinearMemory memory(bytes);
    const std::string_view mode(argv[1]);
    if (mode == "partial-word") core::reverse_words(memory, 8, 13);
    if (mode == "invalid-range") core::reverse_bytes(memory, 16, 8);
    if (mode == "out-of-bounds") core::copy_words_forward(memory, 32, 8, 16);
    return 1;
  }
  compatibility_ranges_retain_word_values();
}
