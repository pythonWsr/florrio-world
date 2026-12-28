#include "host/byte_memory_abi.hpp"

#include <algorithm>
#include <limits>

namespace florr::client::core {
namespace {

std::size_t remaining(LinearMemory memory, std::uint32_t address) noexcept {
  if (static_cast<std::size_t>(address) > memory.size()) __builtin_trap();
  return memory.size() - static_cast<std::size_t>(address);
}

std::string_view string_view(
    LinearMemory memory, std::uint32_t address,
    std::size_t count = std::numeric_limits<std::size_t>::max()) noexcept {
  const auto bytes =
      memory.region(address, std::min(remaining(memory, address), count));
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

void copy_import(const MemoryCopyImport& host, std::uint32_t destination,
                  std::uint32_t source, std::uint32_t count) noexcept {
  if (host.copy == nullptr) __builtin_trap();
  host.copy(host.context, destination, source, count);
}

}  // namespace

std::uint32_t copy_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept {
  if (count >= 512u) {
    copy_import(host, destination, source, count);
  } else if (count != 0) {
    copy_bytes(memory.region(destination, count), memory.region(source, count));
  }
  return destination;
}

std::uint32_t move_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept {
  if (destination == source || count == 0) return destination;
  const auto separated =
      static_cast<std::uint64_t>(source) >=
          static_cast<std::uint64_t>(destination) + count ||
      static_cast<std::uint64_t>(destination) >=
          static_cast<std::uint64_t>(source) + count;
  if (count >= 512u && separated) {
    copy_import(host, destination, source, count);
  } else {
    move_bytes(memory.region(destination, count), memory.region(source, count));
  }
  return destination;
}

std::uint32_t fill_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t value, std::uint32_t count) noexcept {
  if (count != 0) {
    fill_bytes(memory.region(destination, count),
                static_cast<std::byte>(value & 0xffu));
  }
  return destination;
}

std::int32_t compare_bytes(LinearMemory memory, std::uint32_t left,
                           std::uint32_t right, std::uint32_t count) noexcept {
  if (count == 0) return 0;
  return compare_bytes(memory.region(left, count), memory.region(right, count));
}

std::uint32_t find_byte(LinearMemory memory, std::uint32_t address,
                        std::uint32_t value, std::uint32_t count) noexcept {
  if (count == 0) return 0;
  const auto found = find_byte(memory.region(address, count),
                               static_cast<std::byte>(value & 0xffu));
  return found ? address + static_cast<std::uint32_t>(*found) : 0;
}

std::uint32_t string_length(LinearMemory memory, std::uint32_t address) noexcept {
  return static_cast<std::uint32_t>(string_length(string_view(memory, address)));
}

std::int32_t compare_strings(LinearMemory memory, std::uint32_t left,
                             std::uint32_t right) noexcept {
  return compare_strings(string_view(memory, left), string_view(memory, right));
}

std::int32_t compare_strings_n(LinearMemory memory, std::uint32_t left,
                               std::uint32_t right,
                               std::uint32_t count) noexcept {
  if (count == 0) return 0;
  return compare_strings_n(string_view(memory, left, count),
                            string_view(memory, right, count), count);
}

std::int32_t compare_ascii_folded_strings(LinearMemory memory,
                                          std::uint32_t left,
                                          std::uint32_t right) noexcept {
  return compare_ascii_folded_strings(string_view(memory, left),
                                       string_view(memory, right));
}

std::int32_t compare_ascii_folded_strings_n(LinearMemory memory,
                                            std::uint32_t left,
                                            std::uint32_t right,
                                            std::uint32_t count) noexcept {
  if (count == 0) return 0;
  return compare_ascii_folded_strings_n(string_view(memory, left, count),
                                         string_view(memory, right, count),
                                         count);
}

std::int32_t decode_utf8_code_point(LinearMemory memory, std::uint32_t input,
                                   std::int32_t available,
                                   std::uint32_t output) noexcept {
  memory.store<std::uint32_t>(output, 0, 0xffffffffu);
  if (available == 0) return 0;
  const auto count =
      available < 0 ? std::size_t{4} : static_cast<std::size_t>(available);
  const auto parsed = decode_utf8_code_point(
      memory.region(input, std::min(count, remaining(memory, input))));
  if (parsed.ok()) memory.store<std::uint32_t>(output, 0, parsed.value);
  return parsed.consumed;
}

}  // namespace florr::client::core
