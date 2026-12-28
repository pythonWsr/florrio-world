#include "host/array_helpers_abi.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

extern "C" {

CLIENT_EXPORT("array_copy_words_forward") void array_copy_words_forward(
    std::uint32_t destination, std::uint32_t source, std::uint32_t count) {
  florr::client::core::copy_words_forward(
      florr::client::core::wasm_memory(), destination, source, count);
}

CLIENT_EXPORT("array_reverse_bytes") void array_reverse_bytes(
    std::uint32_t first, std::uint32_t end) {
  florr::client::core::reverse_bytes(
      florr::client::core::wasm_memory(), first, end);
}

CLIENT_EXPORT("array_reverse_words") void array_reverse_words(
    std::uint32_t first, std::uint32_t end) {
  florr::client::core::reverse_words(
      florr::client::core::wasm_memory(), first, end);
}

}  // extern "C"
