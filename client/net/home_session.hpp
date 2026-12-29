#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace florr::client::net {

class PacketWriter;

struct HomeHelloCredentials {
  std::string_view connection_token;
  std::string_view account_token;
};

enum class HomeConnectionPhase : std::uint8_t {
  inactive,
  connecting,
  open,
};

// Writes a logical physical hello; the transport still owns sending it.
std::optional<std::size_t> home_hello_size(
    HomeHelloCredentials credentials) noexcept;
bool write_home_hello(PacketWriter& writer,
                      HomeHelloCredentials credentials) noexcept;

// f4018 takes bytes through the first NUL or the end of physical packet 3.
// The result borrows the packet, and an empty token differs from no update.
std::optional<std::string_view> read_home_connection_token(
    std::span<const std::byte> packet) noexcept;

// Call after the hello attempt, not as a guard around writing or sending it.
// A true result requests the original consumer's connection notification.
bool complete_home_socket_open(HomeConnectionPhase& phase) noexcept;

}  // namespace florr::client::net
