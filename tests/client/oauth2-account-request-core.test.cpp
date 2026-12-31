#include "net/identity_operation.hpp"
#include "net/oauth2_account_request.hpp"
#include "net/oauth2_request.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace net = florr::client::net;

int main() {
  const std::string provider{"discord\0tail", 12};
  const std::string credential{"credential\0tail", 15};
  const std::string additional{"additional\0tail", 15};
  for (const std::uint64_t bits : {
           0ull, 0x8000000000000000ull, 1ull, 0x8000000000000001ull,
           0x0010000000000000ull, 0x7fefffffffffffffull,
           0x7ff0000000000000ull, 0xfff0000000000000ull,
           0x7ff8000012345678ull, 0xfff8000012345678ull,
       }) {
    const net::OAuth2AccountRequest request{
        provider, credential, additional, std::bit_cast<double>(bits)};
    const auto size = *net::oauth2_account_request_size(request);
    assert(size == 39);
    for (std::size_t capacity = 0; capacity <= size; ++capacity) {
      std::vector<std::byte> bytes(capacity + 2, std::byte{0x7a});
      net::PacketWriter writer(std::span(bytes).subspan(1, capacity));
      assert(net::write_oauth2_account_request(writer, request) ==
             (capacity == size));
      assert(writer.failed() == (capacity < size));
      assert(writer.size() <= capacity);
      assert(bytes.front() == std::byte{0x7a} && bytes.back() == std::byte{0x7a});
      if (capacity != size) continue;
      net::PacketReader reader(writer.bytes());
      assert(reader.read_byte() == 92);
      assert(reader.read_cstring() == "discord");
      assert(reader.read_cstring() == "credential");
      assert(reader.read_cstring() == "additional");
      assert(std::bit_cast<std::uint64_t>(reader.read_float64()) == bits);
      assert(!reader.failed() && !reader.remaining());
    }
  }
  assert(net::oauth2_account_request_size({}) == 12);
  net::IdentityOperation identity;
  const auto submission = identity.submit({true, true, false, true, true});
  assert(submission.primary == net::IdentityAction::submit_oauth2_data);
  assert(submission.submit_oauth2_login);
  assert(identity.submitted());
  assert(identity.submit({true, true, false, true, true}).primary ==
         net::IdentityAction::none);
  identity.reset_submission();
  assert(identity.submit({true, true, true, true, true}).primary ==
         net::IdentityAction::authenticate_passkey);
}
