#include "host/linear_memory.hpp"
#include "net/home_session.hpp"
#include "net/packet_writer.hpp"

#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

#if defined(CLIENT_BROWSER_RUNTIME)
#include <emscripten/emscripten.h>
#define HOME_SESSION_EXPORT(name) EMSCRIPTEN_KEEPALIVE
#else
#define HOME_SESSION_EXPORT(name) __attribute__((export_name(name)))
#endif

namespace {

constexpr auto no_token = std::numeric_limits<std::uint32_t>::max();

std::string_view text(std::uint32_t pointer, std::uint32_t length) noexcept {
  const auto bytes = florr::client::core::wasm_memory().region(pointer, length);
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

florr::client::net::HomeHelloCredentials credentials(
    std::uint32_t connection, std::uint32_t connection_length,
    std::uint32_t account, std::uint32_t account_length) noexcept {
  return {text(connection, connection_length), text(account, account_length)};
}

}  // namespace

extern "C" {

HOME_SESSION_EXPORT("home_hello_size")
std::uint32_t home_hello_size(
    std::uint32_t connection, std::uint32_t connection_length,
    std::uint32_t account, std::uint32_t account_length) {
  const auto size = florr::client::net::home_hello_size(
      credentials(connection, connection_length, account, account_length));
  return size && *size <= std::numeric_limits<std::uint32_t>::max()
             ? static_cast<std::uint32_t>(*size)
             : 0;
}

HOME_SESSION_EXPORT("home_hello_write")
std::uint32_t home_hello_write(
    std::uint32_t connection, std::uint32_t connection_length,
    std::uint32_t account, std::uint32_t account_length,
    std::uint32_t destination, std::uint32_t capacity) {
  const auto input =
      credentials(connection, connection_length, account, account_length);
  const auto size = florr::client::net::home_hello_size(input);
  if (!size || *size > capacity) return 0;
  auto bytes =
      florr::client::core::wasm_memory().region(destination, capacity);
  florr::client::net::PacketWriter writer(bytes);
  return florr::client::net::write_home_hello(writer, input)
             ? static_cast<std::uint32_t>(writer.size())
             : 0;
}

HOME_SESSION_EXPORT("home_connection_token_size")
std::uint32_t home_connection_token_size(std::uint32_t packet,
                                          std::uint32_t length) {
  const auto token = florr::client::net::read_home_connection_token(
      florr::client::core::wasm_memory().region(packet, length));
  return token ? static_cast<std::uint32_t>(token->size()) : no_token;
}

HOME_SESSION_EXPORT("home_connection_token_copy")
std::uint32_t home_connection_token_copy(
    std::uint32_t packet, std::uint32_t length,
    std::uint32_t destination, std::uint32_t capacity) {
  const auto token = florr::client::net::read_home_connection_token(
      florr::client::core::wasm_memory().region(packet, length));
  if (!token || token->size() > capacity) return no_token;
  const auto output = florr::client::core::wasm_memory().region(
      destination, token->size());
  if (!token->empty()) {
    std::memmove(output.data(), token->data(), token->size());
  }
  return static_cast<std::uint32_t>(token->size());
}

}  // extern "C"
