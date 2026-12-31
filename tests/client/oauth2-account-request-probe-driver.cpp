#include "net/identity_operation.hpp"
#include "net/oauth2_account_request.hpp"
#include "net/oauth2_request.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace net = florr::client::net;

namespace {

std::string decode(std::string_view token) {
  assert(token.starts_with('+') && token.size() % 2 == 1);
  token.remove_prefix(1);
  std::string result;
  for (std::size_t at = 0; at < token.size(); at += 2) {
    unsigned byte{};
    const auto parsed = std::from_chars(
        token.data() + at, token.data() + at + 2, byte, 16);
    assert(parsed.ec == std::errc{});
    result.push_back(static_cast<char>(byte));
  }
  return result;
}

void print(std::span<const std::byte> bytes) {
  constexpr char hex[] = "0123456789abcdef";
  std::cout << '"';
  for (const auto value : bytes) {
    const auto byte = std::to_integer<unsigned>(value);
    std::cout << hex[byte >> 4] << hex[byte & 15];
  }
  std::cout << '"';
}

}  // namespace

int main() {
  unsigned stored, pending, active, guest;
  std::uint32_t initial_sequence;
  std::uint64_t scalar_bits;
  while (std::cin >> stored >> pending >> active >> guest >>
         initial_sequence >> scalar_bits) {
    std::array<std::string, 7> values;
    for (auto& value : values) {
      std::string token;
      assert(static_cast<bool>(std::cin >> token));
      value = decode(token);
    }
    const net::OAuth2AccountRequest account{
        values[0], values[1], values[2], std::bit_cast<double>(scalar_bits)};
    const net::OAuth2LoginRequest login{
        values[3], values[4], values[5], values[6]};
    net::IdentityOperation operation;
    std::vector<std::vector<std::byte>> commands;
    auto sequence = initial_sequence;
    for (unsigned repetition = 0; repetition < 2; ++repetition) {
      const auto submission = operation.submit({
          stored != 0, pending != 0, false, guest != 0, active != 0});
      if (submission.primary == net::IdentityAction::none) continue;
      if (submission.primary == net::IdentityAction::submit_oauth2_data) {
        std::vector<std::byte> bytes(*net::oauth2_account_request_size(account));
        net::PacketWriter writer(bytes);
        assert(net::write_oauth2_account_request(writer, account));
        commands.push_back(std::move(bytes));
      } else {
        assert(submission.primary == net::IdentityAction::initialize);
        std::array<std::byte, 1> bytes{};
        net::PacketWriter writer(bytes);
        assert(net::write_initialize_command(writer));
        commands.emplace_back(bytes.begin(), bytes.end());
      }
      ++sequence;
      if (!submission.submit_oauth2_login) continue;
      std::vector<std::byte> bytes(*net::oauth2_login_request_size(login));
      net::PacketWriter writer(bytes);
      assert(net::write_oauth2_login_request(writer, login));
      commands.push_back(std::move(bytes));
      ++sequence;
    }
    std::cout << "{\"submitted\":" << (operation.submitted() ? "true" : "false")
              << ",\"sequence\":" << sequence << ",\"commands\":[";
    bool separator = false;
    for (const auto& command : commands) {
      if (separator) std::cout << ',';
      separator = true;
      print(command);
    }
    std::cout << "]}\n";
  }
}
