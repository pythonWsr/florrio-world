#include "net/home_account_token_ingress.hpp"

#include "core/local_storage.hpp"
#include "net/home_socket_open.hpp"

namespace florr::client::net {

HomeAccountTokenIngress parse_home_account_token_ingress(PacketReader& reader) {
  HomeAccountTokenIngress result;
  (void)reader.read_bytes(0);
  while (!reader.failed() && reader.remaining()) {
    const auto byte = reader.read_byte();
    if (byte == 0) {
      result.complete = true;
      break;
    }
    result.value.push_back(static_cast<char>(byte));
  }
  return result;
}

void apply_home_account_token_ingress(
    core::LocalStorage& storage, const HomeAccountTokenIngress& message,
    bool skip_effects) {
  if (!skip_effects) storage.write(home_account_token_key, message.value);
}

}  // namespace florr::client::net
