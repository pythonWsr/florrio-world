#include "gameplay_input_command.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <limits>

namespace florr::client::net {
namespace {

bool write_float(PacketWriter& writer, float value) noexcept {
  static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
  const auto bits = std::bit_cast<std::uint32_t>(value);
  const std::array<std::byte, 4> bytes{
      static_cast<std::byte>(bits),
      static_cast<std::byte>(bits >> 8),
      static_cast<std::byte>(bits >> 16),
      static_cast<std::byte>(bits >> 24)};
  return writer.write_bytes(bytes);
}

}  // namespace

bool write_gameplay_input_command(
    PacketWriter& writer, const input::GameplayInputSample& sample) noexcept {
  std::array<std::byte, gameplay_input_command_max_bytes> bytes{};
  PacketWriter command(bytes);
  if (!command.write_byte(73) || !command.write_varuint32(sample.buttons) ||
      !write_float(command, sample.angle) ||
      !write_float(command, sample.distance) ||
      !command.write_byte(sample.rotation_control) ||
      !write_float(command, sample.zoom)) {
    return false;
  }
  return writer.write_bytes(command.bytes());
}

}  // namespace florr::client::net
