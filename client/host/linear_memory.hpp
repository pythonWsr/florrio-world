#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace florr::client::core {

// Compatibility signatures retain the core namespace, but only host adapters
// may include this header. Addresses and field offsets are not semantic state.
// Wasm instruction offsets do not wrap with their wasm32 address operand.
class LinearMemory {
 public:
  explicit LinearMemory(std::span<std::byte> bytes) noexcept
      : base_(reinterpret_cast<std::uintptr_t>(bytes.data())), size_(bytes.size()) {}

  LinearMemory(std::uintptr_t base, std::size_t size) noexcept
      : base_(base), size_(size) {}

  template <class T>
  T load(std::uint32_t address, std::uint32_t offset = 0) const noexcept {
    static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>);
    const auto source = checked_address(address, offset, sizeof(T));
    auto bits = std::array<std::byte, sizeof(T)>{};
    const auto bytes = reinterpret_cast<const volatile std::uint8_t*>(source);
    for (std::size_t index = 0; index < sizeof(T); ++index)
      bits[index] = static_cast<std::byte>(bytes[index]);
    if constexpr (std::endian::native != std::endian::little && sizeof(T) > 1)
      reverse_bytes(bits);
    return std::bit_cast<T>(bits);
  }

  template <class T>
  void store(std::uint32_t address, std::uint32_t offset, T value) const noexcept {
    static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>);
    const auto destination = checked_address(address, offset, sizeof(T));
    auto bits = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
    if constexpr (std::endian::native != std::endian::little && sizeof(T) > 1) {
      reverse_bytes(bits);
    }
    auto bytes = reinterpret_cast<volatile std::uint8_t*>(destination);
    for (std::size_t index = 0; index < sizeof(T); ++index)
      bytes[index] = std::to_integer<std::uint8_t>(bits[index]);
  }

  std::span<std::byte> region(std::uint32_t address, std::uint64_t count) const noexcept {
    const auto start = checked_address(address, 0, count);
    return std::span<std::byte>(reinterpret_cast<std::byte*>(start),
                                static_cast<std::size_t>(count));
  }

  std::size_t size() const noexcept { return size_; }

 private:
  static void reverse_bytes(auto& bytes) noexcept {
    for (std::size_t index = 0; index < bytes.size() / 2; ++index) {
      const auto byte = bytes[index];
      bytes[index] = bytes[bytes.size() - 1 - index];
      bytes[bytes.size() - 1 - index] = byte;
    }
  }

  std::uintptr_t checked_address(
      std::uint32_t address, std::uint32_t offset, std::uint64_t count) const noexcept {
    const auto start = static_cast<std::uint64_t>(address) + offset;
    const auto limit = static_cast<std::uint64_t>(size_);
    if (start > limit || count > limit - start) __builtin_trap();
    return base_ + static_cast<std::uintptr_t>(start);
  }

  std::uintptr_t base_{};
  std::size_t size_{};
};

// The standalone Emscripten candidate has a fixed exported memory. Host adapters
// use this single checked boundary for little-endian ABI marshalling.
inline LinearMemory wasm_memory() noexcept {
  const auto bytes = static_cast<std::size_t>(__builtin_wasm_memory_size(0)) * 65536u;
  return LinearMemory(0, bytes);
}

}  // namespace florr::client::core
