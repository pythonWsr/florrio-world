#include "home_session.hpp"

#include "packet_writer.hpp"

#include <algorithm>
#include <limits>

namespace florr::client::net {

namespace {

// Original f4027; see docs/client/recovery/native-home-session-evidence.md.
constexpr std::string_view build = "52618caec8c835bda88ce34c17aa6214ef3f7f84";
constexpr std::uint8_t fresh_hello = 48;
constexpr std::uint8_t resume_hello = 49;

std::size_t cstring_length(std::string_view value) noexcept {
  const auto end = value.find('\0');
  return end == std::string_view::npos ? value.size() : end;
}

}  // namespace

std::optional<std::size_t> home_hello_size(
    HomeHelloCredentials credentials) noexcept {
  const bool resume = !credentials.connection_token.empty();
  const auto token_length = cstring_length(
      resume ? credentials.connection_token : credentials.account_token);
  const auto fixed_size = resume ? std::size_t{2} : 2 * (build.size() + 1) + 2;
  if (token_length > std::numeric_limits<std::size_t>::max() - fixed_size) {
    return std::nullopt;
  }
  return token_length + fixed_size;
}

bool write_home_hello(PacketWriter& writer,
                      HomeHelloCredentials credentials) noexcept {
  if (!credentials.connection_token.empty()) {
    return writer.write_byte(resume_hello) &&
           writer.write_cstring(credentials.connection_token);
  }
  return writer.write_byte(fresh_hello) &&
         writer.write_cstring(build) &&
         writer.write_cstring(credentials.account_token) &&
         writer.write_cstring(build);
}

std::optional<std::string_view> read_home_connection_token(
    std::span<const std::byte> packet) noexcept {
  if (packet.empty() || packet.front() != std::byte{3}) return std::nullopt;
  const auto token = packet.subspan(1);
  const auto end = std::find(token.begin(), token.end(), std::byte{});
  const auto count = static_cast<std::size_t>(end - token.begin());
  if (!count) return std::string_view{};
  return std::string_view{reinterpret_cast<const char*>(token.data()), count};
}

bool complete_home_socket_open(HomeConnectionPhase& phase) noexcept {
  if (phase != HomeConnectionPhase::connecting) return false;
  phase = HomeConnectionPhase::open;
  return true;
}

}  // namespace florr::client::net
