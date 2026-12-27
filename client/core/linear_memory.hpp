#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace florr::client::core {

// Addresses are wasm32 values; an instruction's immediate offset does not wrap.
class LinearMemory {
 public:
  explicit LinearMemory(std::span<std::byte> bytes) noexcept : bytes_(bytes) {}

  template <class T>
  T load(std::uint32_t address, std::uint32_t offset = 0) const noexcept {
    static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>);
    T value;
    const auto source = effective_region(address, offset, sizeof(T));
    std::memcpy(&value, source.data(), sizeof(T));
    if constexpr (std::endian::native != std::endian::little && sizeof(T) > 1) {
      auto bits = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
      for (std::size_t i = 0; i < sizeof(T) / 2; ++i) {
        const auto byte = bits[i];
        bits[i] = bits[sizeof(T) - 1 - i];
        bits[sizeof(T) - 1 - i] = byte;
      }
      value = std::bit_cast<T>(bits);
    }
    return value;
  }

  template <class T>
  void store(std::uint32_t address, std::uint32_t offset, T value) const noexcept {
    static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>);
    const auto destination = effective_region(address, offset, sizeof(T));
    if constexpr (std::endian::native != std::endian::little && sizeof(T) > 1) {
      auto bits = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
      for (std::size_t i = 0; i < sizeof(T) / 2; ++i) {
        const auto byte = bits[i];
        bits[i] = bits[sizeof(T) - 1 - i];
        bits[sizeof(T) - 1 - i] = byte;
      }
      std::memcpy(destination.data(), bits.data(), sizeof(T));
    } else {
      std::memcpy(destination.data(), &value, sizeof(T));
    }
  }

  std::span<std::byte> region(std::uint32_t address, std::uint64_t count) const noexcept {
    return effective_region(address, 0, count);
  }

  std::size_t size() const noexcept { return bytes_.size(); }

 private:
  std::span<std::byte> effective_region(
      std::uint32_t address, std::uint32_t offset, std::uint64_t count) const noexcept {
    const auto start = static_cast<std::uint64_t>(address) + offset;
    const auto limit = static_cast<std::uint64_t>(bytes_.size());
    if (start > limit || count > limit - start) __builtin_trap();
    return bytes_.subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(count));
  }

  std::span<std::byte> bytes_;
};

}  // namespace florr::client::core
