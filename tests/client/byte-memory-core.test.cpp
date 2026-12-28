#include "core/byte_memory.hpp"
#include "host/byte_memory_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

using florr::client::core::LinearMemory;
using florr::client::core::MemoryCopyImport;
using florr::client::core::compare_ascii_folded_strings;
using florr::client::core::compare_ascii_folded_strings_n;
using florr::client::core::compare_bytes;
using florr::client::core::compare_strings;
using florr::client::core::compare_strings_n;
using florr::client::core::copy_bytes;
using florr::client::core::decode_utf8_code_point;
using florr::client::core::fill_bytes;
using florr::client::core::find_byte;
using florr::client::core::move_bytes;
using florr::client::core::string_length;

namespace {

void typed_byte_operations_use_caller_owned_views() {
  std::array<std::byte, 8> source{
      std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
  std::array<std::byte, 8> destination{};
  copy_bytes(destination, source);
  assert(compare_bytes(destination, source) == 0);
  fill_bytes(destination, std::byte{7});
  assert(compare_bytes(destination, source) == 6);
  assert(find_byte(source, std::byte{3}) == 2);
  assert(!find_byte(source, std::byte{9}));

  move_bytes(std::span(source).subspan(1), std::span(source).first(7));
  assert(source[1] == std::byte{1});
  assert(source[2] == std::byte{2});

  assert(compare_strings("a", "az") == -'z');
  assert(compare_strings_n("ab", "ac", 1) == 0);
  assert(compare_ascii_folded_strings("Ab", "aC") == 'b' - 'c');
  assert(compare_ascii_folded_strings_n("Ab", "aC", 1) == 0);
  assert(string_length(std::string_view("ab\0tail", 7)) == 2);
}

void typed_utf8_result_retains_the_sentinel_contract() {
  const std::array input{std::byte{0xe4}, std::byte{0xb8}, std::byte{0xad}};
  const auto parsed = decode_utf8_code_point(input);
  assert(parsed.ok() && parsed.value == 0x4e2d && parsed.consumed == 3);
  const auto truncated = decode_utf8_code_point(std::span(input).first(2));
  assert(!truncated.ok() && truncated.value == 0xffffffffu &&
         truncated.consumed == -3);
  const auto empty = decode_utf8_code_point(std::span<const std::byte>{});
  assert(!empty.ok() && empty.value == 0xffffffffu && empty.consumed == 0);
}

struct CopyCalls {
  LinearMemory* memory{};
  std::uint32_t count{};

  static void copy(void* context, std::uint32_t destination,
                   std::uint32_t source, std::uint32_t bytes) noexcept {
    auto& calls = *static_cast<CopyCalls*>(context);
    ++calls.count;
    const auto source_bytes = calls.memory->region(source, bytes);
    const auto destination_bytes = calls.memory->region(destination, bytes);
    std::memcpy(destination_bytes.data(), source_bytes.data(), bytes);
  }

  [[nodiscard]] MemoryCopyImport import() noexcept { return {this, copy}; }
};

void byte_operations_preserve_wasm_return_values() {
  std::array<std::byte, 2048> storage{};
  LinearMemory memory(storage);
  memory.store<std::uint8_t>(0, 0, 'a');
  memory.store<std::uint8_t>(0, 1, 'Z');
  memory.store<std::uint8_t>(0, 2, 0);
  memory.store<std::uint8_t>(32, 0, 'b');
  memory.store<std::uint8_t>(32, 1, 'Z');
  memory.store<std::uint8_t>(32, 2, 0);

  assert(compare_strings(memory, 0, 32) == 'a' - 'b');
  assert(compare_strings_n(memory, 0, 32, 1) == 'a' - 'b');
  assert(compare_strings_n(memory, 0, 32, 0) == 0);

  memory.store<std::uint8_t>(64, 0, 'a');
  memory.store<std::uint8_t>(64, 1, 0);
  memory.store<std::uint8_t>(96, 0, 'a');
  memory.store<std::uint8_t>(96, 1, 'b');
  memory.store<std::uint8_t>(96, 2, 0);
  assert(compare_strings(memory, 64, 96) == -'b');
  assert(compare_strings_n(memory, 64, 96, 2) == -'b');

  memory.store<std::uint8_t>(128, 0, 'A');
  memory.store<std::uint8_t>(128, 1, 'b');
  memory.store<std::uint8_t>(128, 2, 0);
  memory.store<std::uint8_t>(160, 0, 'a');
  memory.store<std::uint8_t>(160, 1, 'C');
  memory.store<std::uint8_t>(160, 2, 0);
  assert(compare_ascii_folded_strings(memory, 128, 160) == 'b' - 'c');
  assert(compare_ascii_folded_strings_n(memory, 128, 160, 1) == 0);
  assert(compare_ascii_folded_strings_n(memory, 128, 160, 2) == 'b' - 'c');

  memory.store<std::uint8_t>(192, 0, 3);
  memory.store<std::uint8_t>(192, 1, 4);
  memory.store<std::uint8_t>(224, 0, 3);
  memory.store<std::uint8_t>(224, 1, 9);
  assert(compare_bytes(memory, 192, 224, 2) == 4 - 9);
  assert(compare_bytes(memory, 192, 224, 0) == 0);
  assert(compare_bytes(memory, 0xffffffffu, 0xffffffffu, 0) == 0);
  assert(string_length(memory, 0) == 2);
  assert(find_byte(memory, 0, 'Z', 2) == 1);
  assert(find_byte(memory, 0, 'x', 2) == 0);
  assert(find_byte(memory, 0xffffffffu, 'x', 0) == 0);
  assert(compare_strings_n(memory, 0xffffffffu, 0xffffffffu, 0) == 0);
  assert(compare_ascii_folded_strings_n(memory, 0xffffffffu, 0xffffffffu, 0) ==
         0);
}

void copy_move_and_fill_use_import_and_overlap_semantics() {
  std::array<std::byte, 2048> storage{};
  LinearMemory memory(storage);
  for (std::uint32_t index = 0; index < 512; ++index)
    memory.store<std::uint8_t>(64, index, static_cast<std::uint8_t>(index));

  CopyCalls calls{&memory};
  assert(copy_bytes(memory, 1024, 64, 511, calls.import()) == 1024);
  assert(calls.count == 0);
  assert(copy_bytes(memory, 1024, 64, 512, calls.import()) == 1024);
  assert(calls.count == 1);
  for (std::uint32_t index = 0; index < 512; ++index)
    assert(memory.load<std::uint8_t>(1024, index) ==
           static_cast<std::uint8_t>(index));

  for (std::uint32_t index = 0; index < 8; ++index)
    memory.store<std::uint8_t>(1500, index, static_cast<std::uint8_t>(index));
  move_bytes(memory, 1501, 1500, 7, calls.import());
  for (std::uint32_t index = 0; index < 7; ++index)
    assert(memory.load<std::uint8_t>(1501, index) ==
           static_cast<std::uint8_t>(index));
  fill_bytes(memory, 1510, 0x123, 4);
  for (std::uint32_t index = 0; index < 4; ++index)
    assert(memory.load<std::uint8_t>(1510, index) == 0x23);
}

void utf8_decoder_writes_sentinel_until_success() {
  std::array<std::byte, 64> storage{};
  LinearMemory memory(storage);
  constexpr std::uint32_t input = 0;
  constexpr std::uint32_t output = 32;
  memory.store<std::uint8_t>(input, 0, 0xf0);
  memory.store<std::uint8_t>(input, 1, 0x9f);
  memory.store<std::uint8_t>(input, 2, 0x98);
  memory.store<std::uint8_t>(input, 3, 0x80);
  assert(decode_utf8_code_point(memory, input, 4, output) == 4);
  assert(memory.load<std::uint32_t>(output) == 0x1f600);

  memory.store<std::uint8_t>(input, 0, 0xc0);
  memory.store<std::uint32_t>(output, 0, 0);
  assert(decode_utf8_code_point(memory, input, 1, output) == -3);
  assert(memory.load<std::uint32_t>(output) == 0xffffffffu);
  assert(decode_utf8_code_point(memory, input, 0, output) == 0);
  assert(memory.load<std::uint32_t>(output) == 0xffffffffu);
}

}  // namespace

int main() {
  typed_byte_operations_use_caller_owned_views();
  typed_utf8_result_retains_the_sentinel_contract();
  byte_operations_preserve_wasm_return_values();
  copy_move_and_fill_use_import_and_overlap_semantics();
  utf8_decoder_writes_sentinel_until_success();
}
