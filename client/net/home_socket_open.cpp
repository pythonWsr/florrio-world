#include "net/home_socket_open.hpp"

#include "core/local_storage.hpp"
#include "net/packet_writer.hpp"

#include <string>
#include <vector>

namespace florr::client::net {

HomeSocketOpenResult dispatch_home_socket_open(
    HomeConnectionPhase& phase, std::string_view connection_token,
    core::LocalStorage& storage, HomeSocketOpenEffects effects) {
  if (!effects.socket_present || !effects.socket_ready ||
      !effects.attempt_send) __builtin_trap();
  const auto account_token = connection_token.empty()
      ? storage.read(home_account_token_key) : std::nullopt;
  const HomeHelloCredentials credentials{
      connection_token, account_token ? std::string_view(*account_token)
                                      : std::string_view{}};
  const auto size = home_hello_size(credentials);
  if (!size) __builtin_trap();
  std::vector<std::byte> hello(*size);
  PacketWriter writer(hello);
  if (!write_home_hello(writer, credentials)) __builtin_trap();

  HomeSocketOpenResult result;
  if (effects.socket_present(effects.context) &&
      effects.socket_ready(effects.context)) {
    result.sent = effects.attempt_send(effects.context, writer.bytes());
  }
  if (complete_home_socket_open(phase) && effects.notify_opened) {
    result.notified = true;
    effects.notify_opened(effects.context);
  }
  return result;
}

}  // namespace florr::client::net
