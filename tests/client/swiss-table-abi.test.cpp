#include "host/swiss_table_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace {

namespace core = florr::client::core;

void compatibility_result_keeps_slot_and_displacement() {
  std::array<std::byte, 256> bytes{};
  const core::LinearMemory memory(bytes);
  for (std::uint32_t index = 0; index < 23; ++index)
    memory.store<std::uint8_t>(32, index, 0xff);
  memory.store<std::uint8_t>(32, 10, 0xfe);
  core::find_first_available_slot(memory, 160, 32, 15, 0);
  assert(memory.load<std::uint32_t>(160) == 10);
  assert(memory.load<std::uint32_t>(160, 4) == 8);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    std::array<std::byte, 256> bytes{};
    const core::LinearMemory memory(bytes);
    const std::string_view mode(argv[1]);
    if (mode == "full") {
      for (std::uint32_t index = 0; index < 23; ++index)
        memory.store<std::uint8_t>(32, index, 0xff);
      core::find_first_available_slot(memory, 160, 32, 15, 0);
    }
    if (mode == "invalid-mask")
      core::find_first_available_slot(memory, 160, 32, 8, 0);
    if (mode == "out-of-bounds")
      core::find_first_available_slot(memory, 160, 248, 15, 0);
    return 1;
  }
  compatibility_result_keeps_slot_and_displacement();
}
