#include "host/descriptor_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::LinearMemory;
namespace host = florr::client::host;

namespace {

void abi_decodes_descriptor_fields_and_delegates_scale() {
  std::array<std::byte, 128> bytes;
  bytes.fill(std::byte{0xa5});
  LinearMemory memory(bytes);
  constexpr std::uint32_t descriptor = 16;
  memory.store<std::uint8_t>(descriptor, 5, 7);
  memory.store<std::uint8_t>(descriptor, 28, 1);
  const auto before = bytes;

  const auto fields = host::read_descriptor_fields(memory, descriptor);
  assert(fields.kind == 7 && fields.alternate_scale);
  assert(host::descriptor_scale(memory, descriptor) == 5.4);
  assert(host::descriptor_scale(memory, descriptor, 10.0) == 54.0f);
  assert(bytes == before);
}

}  // namespace

int main() {
  abi_decodes_descriptor_fields_and_delegates_scale();
}
