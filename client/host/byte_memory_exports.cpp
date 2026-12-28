#include "host/byte_memory_abi.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>
#include <cstring>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {

void imported_copy(void* context, std::uint32_t destination,
                   std::uint32_t source, std::uint32_t count) noexcept {
  auto& memory = *static_cast<florr::client::core::LinearMemory*>(context);
  if (count == 0) return;
  const auto source_bytes = memory.region(source, count);
  const auto destination_bytes = memory.region(destination, count);
  std::memcpy(destination_bytes.data(), source_bytes.data(), count);
}

florr::client::core::MemoryCopyImport copy_import(
    florr::client::core::LinearMemory& memory) noexcept {
  return {&memory, imported_copy};
}

}  // namespace

extern "C" {

CLIENT_EXPORT("byte_memory_copy") std::uint32_t byte_memory_copy(
    std::uint32_t destination, std::uint32_t source, std::uint32_t count) {
  auto memory = florr::client::core::wasm_memory();
  return florr::client::core::copy_bytes(
      memory, destination, source, count, copy_import(memory));
}

CLIENT_EXPORT("byte_memory_move") std::uint32_t byte_memory_move(
    std::uint32_t destination, std::uint32_t source, std::uint32_t count) {
  auto memory = florr::client::core::wasm_memory();
  return florr::client::core::move_bytes(
      memory, destination, source, count, copy_import(memory));
}

CLIENT_EXPORT("byte_memory_fill") std::uint32_t byte_memory_fill(
    std::uint32_t destination, std::uint32_t value, std::uint32_t count) {
  return florr::client::core::fill_bytes(
      florr::client::core::wasm_memory(), destination, value, count);
}

CLIENT_EXPORT("byte_memory_compare") std::int32_t byte_memory_compare(
    std::uint32_t left, std::uint32_t right, std::uint32_t count) {
  return florr::client::core::compare_bytes(
      florr::client::core::wasm_memory(), left, right, count);
}

CLIENT_EXPORT("byte_memory_find") std::uint32_t byte_memory_find(
    std::uint32_t address, std::uint32_t value, std::uint32_t count) {
  return florr::client::core::find_byte(
      florr::client::core::wasm_memory(), address, value, count);
}

CLIENT_EXPORT("byte_memory_string_length") std::uint32_t
byte_memory_string_length(std::uint32_t address) {
  return florr::client::core::string_length(
      florr::client::core::wasm_memory(), address);
}

CLIENT_EXPORT("byte_memory_compare_strings") std::int32_t
byte_memory_compare_strings(std::uint32_t left, std::uint32_t right) {
  return florr::client::core::compare_strings(
      florr::client::core::wasm_memory(), left, right);
}

CLIENT_EXPORT("byte_memory_compare_strings_n") std::int32_t
byte_memory_compare_strings_n(std::uint32_t left, std::uint32_t right,
                              std::uint32_t count) {
  return florr::client::core::compare_strings_n(
      florr::client::core::wasm_memory(), left, right, count);
}

CLIENT_EXPORT("byte_memory_compare_ascii_folded") std::int32_t
byte_memory_compare_ascii_folded(std::uint32_t left, std::uint32_t right) {
  return florr::client::core::compare_ascii_folded_strings(
      florr::client::core::wasm_memory(), left, right);
}

CLIENT_EXPORT("byte_memory_compare_ascii_folded_n") std::int32_t
byte_memory_compare_ascii_folded_n(std::uint32_t left, std::uint32_t right,
                                   std::uint32_t count) {
  return florr::client::core::compare_ascii_folded_strings_n(
      florr::client::core::wasm_memory(), left, right, count);
}

CLIENT_EXPORT("byte_memory_decode_utf8") std::int32_t byte_memory_decode_utf8(
    std::uint32_t input, std::int32_t available, std::uint32_t output) {
  return florr::client::core::decode_utf8_code_point(
      florr::client::core::wasm_memory(), input, available, output);
}

}  // extern "C"
