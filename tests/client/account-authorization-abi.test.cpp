#include <cassert>
#include <cstdint>
#include <cstring>

extern "C" {
void account_authorization_reset();
std::uint32_t account_authorization_begin(std::uint32_t, std::uint32_t,
                                          std::uint32_t);
std::uint32_t account_authorization_policy_response(std::uint32_t, std::uint32_t,
                                                    std::uint32_t, std::uint32_t,
                                                    std::uint32_t);
std::uint32_t account_authorization_storage_response(std::uint32_t, std::uint32_t,
                                                     std::uint32_t, std::uint32_t);
std::uint32_t account_authorization_verification_response(std::uint32_t,
                                                          std::uint32_t);
std::uint32_t account_authorization_persistence_response(std::uint32_t,
                                                         std::uint32_t);
std::uint32_t account_authorization_link_cleanup_response(std::uint32_t,
                                                          std::uint32_t);
std::uint32_t account_authorization_can_start_session();
std::uint32_t account_authorization_profile_ready();
std::uint32_t account_authorization_token_length();
std::uint32_t account_authorization_token_copy(std::uint32_t, std::uint32_t);
}

int main() {
  account_authorization_reset();
  const char linked[] =
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  const auto generation = account_authorization_begin(
      reinterpret_cast<std::uintptr_t>(linked), sizeof(linked) - 1, 1);
  assert(account_authorization_policy_response(generation, 200, 1, 1, 0));
  assert(account_authorization_verification_response(generation, 204));
  assert(account_authorization_persistence_response(generation, 1));
  assert(account_authorization_link_cleanup_response(generation, 1));
  assert(account_authorization_can_start_session());
  assert(!account_authorization_profile_ready());
  assert(account_authorization_token_length() == 64);
  char output[64]{};
  assert(account_authorization_token_copy(
             reinterpret_cast<std::uintptr_t>(output), sizeof(output)) == 64);
  assert(std::memcmp(output, linked, sizeof(output)) == 0);
  assert(account_authorization_token_copy(
             reinterpret_cast<std::uintptr_t>(output), sizeof(output) - 1) == 0);
  // A stale async event must be rejected before even checking its old buffer.
  assert(!account_authorization_storage_response(
      generation - 1, 1, 0xfffffff0u, 0xffffffffu));
}
