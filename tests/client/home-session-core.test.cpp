#include "net/home_session.hpp"
#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <span>
#include <string_view>

using florr::client::net::HomeConnectionPhase;
using florr::client::net::PacketReader;
using florr::client::net::PacketWriter;
using florr::client::net::complete_home_socket_open;
using florr::client::net::home_hello_size;
using florr::client::net::read_home_connection_token;
using florr::client::net::write_home_hello;

namespace {

constexpr std::string_view expected_build =
    "52618caec8c835bda88ce34c17aa6214ef3f7f84";

void fresh_hello(std::string_view account_token,
                 std::string_view expected_token) {
  std::array<std::byte, 256> storage{};
  PacketWriter writer(storage);
  assert(write_home_hello(writer, {{}, account_token}));
  assert(!writer.failed());
  assert(home_hello_size({{}, account_token}) == writer.size());

  PacketReader reader(writer.bytes());
  assert(reader.read_byte() == 48);
  assert(reader.read_cstring() == expected_build);
  assert(reader.read_cstring() == expected_token);
  assert(reader.read_cstring() == expected_build);
  assert(reader.remaining() == 0);
  assert(!reader.failed());
}

void resume_hello_takes_precedence() {
  std::array<std::byte, 64> storage{};
  PacketWriter writer(storage);
  assert(write_home_hello(writer, {"connection", "account"}));
  assert(home_hello_size({"connection", "account"}) == writer.size());

  PacketReader reader(writer.bytes());
  assert(reader.read_byte() == 49);
  assert(reader.read_cstring() == "connection");
  assert(reader.remaining() == 0);
  assert(!reader.failed());
}

void string_size_selects_resume_before_cstring_encoding() {
  const auto token = std::string_view("\0ignored", 8);
  std::array<std::byte, 2> storage{};
  PacketWriter writer(storage);
  assert(write_home_hello(writer, {token, "account"}));
  assert(writer.size() == storage.size());
  assert(writer.bytes()[0] == std::byte{49});
  assert(writer.bytes()[1] == std::byte{});
  assert(home_hello_size({token, "account"}) == 2);
}

void physical_token_is_bounded_by_packet_or_nul() {
  const auto read = [](std::span<const std::uint8_t> bytes) {
    return read_home_connection_token(std::as_bytes(bytes));
  };
  assert(!read({}));
  const std::array<std::uint8_t, 3> ordinary{2, 'x', 0};
  assert(!read(ordinary));
  const std::array<std::uint8_t, 1> empty{3};
  const auto empty_token = read(empty);
  assert(empty_token && empty_token->empty());
  const std::array<std::uint8_t, 5> terminated{3, 'a', 'b', 0, 'x'};
  assert(read(terminated) == "ab");
  const std::array<std::uint8_t, 3> unterminated{3, 'a', 'b'};
  assert(read(unterminated) == "ab");
  const std::array<std::uint8_t, 3> binary{3, 0xff, 0x80};
  const auto raw = read(binary);
  assert(raw && raw->size() == 2);
  assert(static_cast<std::uint8_t>((*raw)[0]) == 0xff);
  assert(static_cast<std::uint8_t>((*raw)[1]) == 0x80);
}

void bounded_storage() {
  constexpr auto fresh_size = 1 + 2 * (expected_build.size() + 1) + 1;
  std::array<std::byte, fresh_size> exact{};
  PacketWriter exact_writer(exact);
  assert(write_home_hello(exact_writer, {}));
  assert(exact_writer.size() == exact.size());
  assert(!exact_writer.failed());

  std::array<std::byte, fresh_size - 1> short_storage{};
  PacketWriter short_writer(short_storage);
  assert(!write_home_hello(short_writer, {}));
  assert(short_writer.failed());
  assert(!write_home_hello(short_writer, {"resume", {}}));

  std::array<std::byte, 1> short_resume{};
  PacketWriter resume_writer(short_resume);
  assert(!write_home_hello(resume_writer, {"resume", {}}));
  assert(resume_writer.failed());

  PacketWriter empty_writer(std::span<std::byte>{});
  assert(!write_home_hello(empty_writer, {}));
  assert(empty_writer.failed());
}

void hello_precedes_the_connection_notification_gate() {
  auto phase = HomeConnectionPhase::connecting;
  std::array<std::byte, 128> storage{};
  PacketWriter writer(storage);
  assert(write_home_hello(writer, {}));
  assert(phase == HomeConnectionPhase::connecting);
  assert(complete_home_socket_open(phase));
  assert(phase == HomeConnectionPhase::open);
  assert(!complete_home_socket_open(phase));

  writer.reset();
  assert(write_home_hello(writer, {}));
  assert(!writer.bytes().empty());
  assert(!complete_home_socket_open(phase));
  assert(phase == HomeConnectionPhase::open);

  phase = HomeConnectionPhase::inactive;
  writer.reset();
  assert(write_home_hello(writer, {"reconnect", {}}));
  assert(writer.bytes()[0] == std::byte{49});
  assert(!complete_home_socket_open(phase));
  assert(phase == HomeConnectionPhase::inactive);
}

}  // namespace

int main() {
  fresh_hello({}, {});
  fresh_hello("account", "account");
  fresh_hello(std::string_view("account\0ignored", 15), "account");
  resume_hello_takes_precedence();
  string_size_selects_resume_before_cstring_encoding();
  physical_token_is_bounded_by_packet_or_nul();
  bounded_storage();
  hello_precedes_the_connection_notification_gate();
}
