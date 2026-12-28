#include "core/descriptor_helpers.hpp"
#include "host/descriptor_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::DescriptorFields;
using florr::client::core::LinearMemory;
using florr::client::core::descriptor_fields;
using florr::client::core::descriptor_kind;
using florr::client::core::descriptor_state;
using florr::client::core::descriptor_scale_10;
using florr::client::core::descriptor_scale_12;
using florr::client::core::descriptor_scale_54;
using florr::client::core::descriptor_scale_value;

namespace {

void typed_tables_cover_both_descriptor_modes() {
  assert(descriptor_scale_value({.kind = 0, .alternate_scale = false}) == 1.0);
  assert(descriptor_scale_value({.kind = 9, .alternate_scale = false}) == 256.0);
  assert(descriptor_scale_value({.kind = 0, .alternate_scale = true}) == 1.0);
  assert(descriptor_scale_value({.kind = 7, .alternate_scale = true}) == 5.4);
  assert(descriptor_scale_value({.kind = 9, .alternate_scale = true}) == 6.4);
  assert(descriptor_scale_value({.kind = 10, .alternate_scale = true}) == 0.0);

  const DescriptorFields fields{.kind = 7, .alternate_scale = true};
  assert(descriptor_scale_value(fields, 1.2) == 6.48f);
  assert(descriptor_scale_value(fields, 10.0) == 54.0f);
  assert(descriptor_scale_value(fields, 5.4) == 29.16f);
}

void linear_memory_is_only_an_abi_decoder() {
  std::array<std::byte, 64> bytes{};
  LinearMemory memory(bytes);
  memory.store<std::uint8_t>(0, 5, 7);
  memory.store<std::uint8_t>(0, 28, 1);

  const auto fields = descriptor_fields(memory, 0);
  assert(fields.kind == 7 && fields.alternate_scale);
  assert(descriptor_scale_12(memory, 0) == 6.48f);
  assert(descriptor_scale_10(memory, 0) == 54.0f);
  assert(descriptor_scale_54(memory, 0) == 29.16f);
}

void kind_only_helpers_do_not_require_the_scale_flag() {
  std::array<std::byte, 6> bytes{};
  LinearMemory memory(bytes);
  memory.store<std::uint8_t>(0, 5, 4);
  assert(descriptor_kind(memory, 0) == 4);
  assert(descriptor_state(memory, 0) == 3);
}

}  // namespace

int main() {
  typed_tables_cover_both_descriptor_modes();
  linear_memory_is_only_an_abi_decoder();
  kind_only_helpers_do_not_require_the_scale_flag();
}
