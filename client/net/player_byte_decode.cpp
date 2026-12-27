#include "net/player_byte_decode.hpp"

#include <cstdint>

namespace florr::client::net {
namespace {

template <class T>
struct __attribute__((packed)) MemoryValue {
  T value;
};

template <class T>
void check_range(std::uint32_t address, std::uint32_t offset) noexcept {
  const auto end = static_cast<std::uint64_t>(address) + offset + sizeof(T);
  const auto memory_bytes = static_cast<std::uint64_t>(__builtin_wasm_memory_size(0)) * 65536;
  if (end > memory_bytes) __builtin_trap();
}

template <class T>
T read(std::uint32_t address, std::uint32_t offset = 0) noexcept {
  check_range<T>(address, offset);
  return reinterpret_cast<const volatile MemoryValue<T>*>(
      static_cast<std::uintptr_t>(address) + offset)->value;
}

template <class T>
void write(std::uint32_t address, std::uint32_t offset, T value) noexcept {
  check_range<T>(address, offset);
  reinterpret_cast<volatile MemoryValue<T>*>(
      static_cast<std::uintptr_t>(address) + offset)->value = value;
}

class Reader {
 public:
  explicit Reader(std::uint32_t address) noexcept : address_(address) {}

  std::uint8_t byte() const noexcept {
    align();
    const auto cursor = read<std::uint32_t>(address_, 8);
    const auto next = cursor + 1;
    if (next > read<std::uint32_t>(address_, 4)) return 0;
    write<std::uint32_t>(address_, 8, next);
    return read<std::uint8_t>(read<std::uint32_t>(address_) + cursor);
  }

  std::uint32_t variable() const noexcept {
    const auto data = read<std::uint32_t>(address_);
    const auto length = read<std::uint32_t>(address_, 4);
    align();
    std::uint32_t result = 0;
    for (std::uint32_t shift = 0; shift <= 28; shift += 7) {
      const auto cursor = read<std::uint32_t>(address_, 8);
      const auto next = cursor + 1;
      if (next > length) break;
      write<std::uint32_t>(address_, 8, next);
      const auto value = read<std::uint8_t>(data + cursor);
      result |= static_cast<std::uint32_t>(value & 127) << shift;
      if (!(value & 128) || next == length) break;
    }
    return result;
  }

 private:
  void align() const noexcept {
    if (!read<std::uint32_t>(address_, 12)) return;
    write<std::uint32_t>(address_, 12, 0);
    write<std::uint32_t>(address_, 8, read<std::uint32_t>(address_, 8) + 1);
  }

  std::uint32_t address_;
};

}  // namespace

void decode_player_byte_prefix(std::uint32_t reader, std::uint32_t component) noexcept {
  const Reader input(reader);
  write<std::uint16_t>(component, 12, static_cast<std::uint16_t>(input.variable()));
  write<std::uint8_t>(component, 14, static_cast<std::uint8_t>(input.variable()));
  write<std::uint8_t>(component, 15, input.byte());
  write<std::uint8_t>(component, 16, input.byte());
  write<std::uint32_t>(component, 20, input.variable());
}

std::uint32_t decode_player_byte_sparse(std::uint32_t reader, std::uint32_t component) noexcept {
  const Reader input(reader);
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = input.variable() ^ 1;
    if (!delta) return 0;
    field += delta;
    switch (field) {
      case 6:
        write<std::uint8_t>(component, 15, input.byte());
        break;
      case 7:
        write<std::uint8_t>(component, 16, input.byte());
        break;
      case 8:
        write<std::uint32_t>(component, 20, input.variable());
        break;
      default:
        return field;
    }
  }
}

void reset_player_byte_fields(std::uint32_t component) noexcept {
  write<std::uint32_t>(component, 12, 1);
  write<std::uint8_t>(component, 16, 0);
  write<std::uint32_t>(component, 20, 0);
}

std::uint32_t read_player_byte_variable(std::uint32_t reader) noexcept {
  return Reader(reader).variable();
}

}  // namespace florr::client::net

extern "C" {
__attribute__((export_name("player_byte_decode_prefix")))
void player_byte_decode_prefix(std::uint32_t reader, std::uint32_t component) {
  florr::client::net::decode_player_byte_prefix(reader, component);
}

__attribute__((export_name("player_byte_decode_sparse")))
std::uint32_t player_byte_decode_sparse(std::uint32_t reader, std::uint32_t component) {
  return florr::client::net::decode_player_byte_sparse(reader, component);
}

__attribute__((export_name("player_byte_reset_fields")))
void player_byte_reset_fields(std::uint32_t component) {
  florr::client::net::reset_player_byte_fields(component);
}

__attribute__((export_name("player_byte_read_u32")))
std::uint32_t player_byte_read_u32(std::uint32_t reader) {
  return florr::client::net::read_player_byte_variable(reader);
}
}
