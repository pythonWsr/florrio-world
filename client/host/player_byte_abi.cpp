#include "host/player_byte_abi.hpp"

#include "net/packet_reader.hpp"
#include "net/player_byte_decode.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::host {
namespace {

struct ReaderLayout {
  static constexpr std::uint32_t data = 0;
  static constexpr std::uint32_t length = 4;
  static constexpr std::uint32_t cursor = 8;
  static constexpr std::uint32_t bit_cursor = 12;
};

struct PlayerByteLayout {
  static constexpr std::uint32_t type = 12;
  static constexpr std::uint32_t rarity = 14;
  static constexpr std::uint32_t gaze = 15;
  static constexpr std::uint32_t byte = 16;
  static constexpr std::uint32_t flags = 20;
};

class ReaderBinding {
 public:
  ReaderBinding(core::LinearMemory memory, std::uint32_t address) noexcept
      : memory_(memory),
        address_(address),
        reader_(packet(memory, address),
                memory.load<std::uint32_t>(address, ReaderLayout::cursor),
                memory.load<std::uint32_t>(address, ReaderLayout::bit_cursor)) {}

  net::PacketReader& reader() noexcept { return reader_; }

  void commit() const noexcept {
    memory_.store<std::uint32_t>(address_, ReaderLayout::cursor, reader_.cursor());
    memory_.store<std::uint32_t>(address_, ReaderLayout::bit_cursor,
                                 reader_.bit_cursor());
  }

 private:
  static std::span<const std::byte> packet(core::LinearMemory memory,
                                           std::uint32_t address) noexcept {
    const auto data = memory.load<std::uint32_t>(address, ReaderLayout::data);
    const auto length = memory.load<std::uint32_t>(address, ReaderLayout::length);
    return memory.region(data, length);
  }

  core::LinearMemory memory_;
  std::uint32_t address_;
  net::PacketReader reader_;
};

struct PlayerByteWriter {
  core::LinearMemory memory;
  std::uint32_t component;

  static void update(void* context, net::PlayerByteField field,
                     const net::PlayerByteState& state) noexcept {
    const auto& output = *static_cast<const PlayerByteWriter*>(context);
    switch (field) {
      case net::PlayerByteField::type:
        output.memory.store<std::uint16_t>(output.component, PlayerByteLayout::type,
                                           state.type);
        break;
      case net::PlayerByteField::rarity:
        output.memory.store<std::uint8_t>(output.component, PlayerByteLayout::rarity,
                                          state.rarity);
        break;
      case net::PlayerByteField::gaze:
        output.memory.store<std::uint8_t>(output.component, PlayerByteLayout::gaze,
                                          state.gaze);
        break;
      case net::PlayerByteField::byte:
        output.memory.store<std::uint8_t>(output.component, PlayerByteLayout::byte,
                                          state.byte);
        break;
      case net::PlayerByteField::flags:
        output.memory.store<std::uint32_t>(output.component, PlayerByteLayout::flags,
                                           state.flags);
        break;
    }
  }

  net::PlayerByteObserver observer() noexcept { return {this, update}; }
};

}  // namespace

void decode_player_byte_prefix(core::LinearMemory memory, std::uint32_t reader,
                               std::uint32_t component) noexcept {
  ReaderBinding input(memory, reader);
  PlayerByteWriter output{memory, component};
  net::PlayerByteState state;
  net::decode_player_byte_prefix(input.reader(), state, output.observer());
  input.commit();
}

std::uint32_t decode_player_byte_sparse(core::LinearMemory memory,
                                       std::uint32_t reader,
                                       std::uint32_t component) noexcept {
  ReaderBinding input(memory, reader);
  PlayerByteWriter output{memory, component};
  net::PlayerByteState state;
  const auto field =
      net::decode_player_byte_sparse(input.reader(), state, output.observer());
  input.commit();
  return field;
}

void reset_player_byte_fields(core::LinearMemory memory,
                              std::uint32_t component) noexcept {
  net::PlayerByteState state;
  net::reset_player_byte_fields(state);
  const auto identity = static_cast<std::uint32_t>(state.type) |
                        (static_cast<std::uint32_t>(state.rarity) << 16) |
                        (static_cast<std::uint32_t>(state.gaze) << 24);
  memory.store<std::uint32_t>(component, PlayerByteLayout::type, identity);
  memory.store<std::uint8_t>(component, PlayerByteLayout::byte, state.byte);
  memory.store<std::uint32_t>(component, PlayerByteLayout::flags, state.flags);
}

std::uint32_t read_player_byte_variable(core::LinearMemory memory,
                                       std::uint32_t reader) noexcept {
  ReaderBinding input(memory, reader);
  const auto value = input.reader().read_varuint32();
  input.commit();
  return value;
}

}  // namespace florr::client::host

extern "C" {

__attribute__((export_name("player_byte_decode_prefix")))
void player_byte_decode_prefix(std::uint32_t reader, std::uint32_t component) {
  florr::client::host::decode_player_byte_prefix(
      florr::client::core::wasm_memory(), reader, component);
}

__attribute__((export_name("player_byte_decode_sparse")))
std::uint32_t player_byte_decode_sparse(std::uint32_t reader,
                                       std::uint32_t component) {
  return florr::client::host::decode_player_byte_sparse(
      florr::client::core::wasm_memory(), reader, component);
}

__attribute__((export_name("player_byte_reset_fields")))
void player_byte_reset_fields(std::uint32_t component) {
  florr::client::host::reset_player_byte_fields(
      florr::client::core::wasm_memory(), component);
}

__attribute__((export_name("player_byte_read_u32")))
std::uint32_t player_byte_read_u32(std::uint32_t reader) {
  return florr::client::host::read_player_byte_variable(
      florr::client::core::wasm_memory(), reader);
}

}
