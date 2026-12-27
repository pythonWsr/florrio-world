#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// Original f90 / a.Ka, used by f365 for copies of at least 512 bytes.
struct MemoryCopyImport {
  void* context;
  void (*copy)(void* context, std::uint32_t destination,
               std::uint32_t source, std::uint32_t count) noexcept;
};

std::uint32_t copy_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept;
std::uint32_t move_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept;
std::uint32_t fill_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t value, std::uint32_t count) noexcept;
std::int32_t compare_bytes(LinearMemory memory, std::uint32_t left,
                           std::uint32_t right, std::uint32_t count) noexcept;
std::uint32_t find_byte(LinearMemory memory, std::uint32_t address,
                        std::uint32_t value, std::uint32_t count) noexcept;

std::uint32_t string_length(LinearMemory memory, std::uint32_t address) noexcept;
std::int32_t compare_strings(LinearMemory memory, std::uint32_t left,
                             std::uint32_t right) noexcept;
std::int32_t compare_strings_n(LinearMemory memory, std::uint32_t left,
                               std::uint32_t right, std::uint32_t count) noexcept;
std::int32_t compare_ascii_folded_strings(LinearMemory memory, std::uint32_t left,
                                         std::uint32_t right) noexcept;
std::int32_t compare_ascii_folded_strings_n(LinearMemory memory, std::uint32_t left,
                                           std::uint32_t right,
                                           std::uint32_t count) noexcept;

// Writes UINT32_MAX before decoding; returns 0 for no input and -3 for invalid UTF-8.
std::int32_t decode_utf8_code_point(LinearMemory memory, std::uint32_t input,
                                   std::int32_t available,
                                   std::uint32_t output) noexcept;

}  // namespace florr::client::core
