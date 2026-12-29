#include "net/packet_writer.hpp"
#include "net/settings_profile.hpp"
#include "wire/codec.hpp"
#include "wire/identity.hpp"
#include "wire/projection.hpp"
#include "wire/requests.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace wire = florr::wire;
namespace net = florr::client::net;
using Bytes = std::vector<std::uint8_t>;

Bytes unhex(const std::string& value) {
  if (value == "-") return {};
  if (value.size() % 2) throw std::runtime_error("Odd fixture hex");
  Bytes bytes;
  for (std::size_t index = 0; index < value.size(); index += 2) {
    bytes.push_back(static_cast<std::uint8_t>(
        std::stoul(value.substr(index, 2), nullptr, 16)));
  }
  return bytes;
}

std::string hex(std::span<const std::uint8_t> bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  result.reserve(bytes.size() * 2);
  for (const auto byte : bytes) {
    result.push_back(digits[byte >> 4]);
    result.push_back(digits[byte & 15]);
  }
  return result;
}

Bytes settings(bool equip, bool shake, bool command) {
  net::SettingsProfile profile;
  profile.equip_drops = equip;
  profile.screen_shake = shake;
  std::array<std::byte, net::settings_profile_max_encoded_bytes + 6> bytes{};
  net::PacketWriter writer(bytes);
  const bool ok = command ? net::write_settings_profile_command(writer, profile)
                          : net::write_settings_profile(writer, profile);
  if (!ok) throw std::runtime_error("Fixture settings overflow");
  const auto view = writer.bytes();
  const auto* begin = reinterpret_cast<const std::uint8_t*>(view.data());
  return {begin, begin + view.size()};
}

Bytes profile(std::uint8_t flags, std::int64_t experience, bool cached,
              const std::string& nickname = {}) {
  wire::Writer body;
  body.varuint(12).cstring("fixture-handle").cstring("1234").cstring(nickname)
      .u8(0).varint64(0).varint64(experience);
  for (std::size_t index = 0; index < 1190; ++index) body.varuint(0);
  for (std::size_t index = 0; index < 142; ++index) body.u8(0);
  body.u8(flags).varint64(0).varuint(0);
  if (cached) {
    const auto payload = settings(false, false, false);
    body.varuint(15 ^ 1).varuint(static_cast<std::uint32_t>(payload.size()))
        .append(payload);
  }
  body.varuint(1);
  return wire::Writer{}.varuint(72)
      .varuint(static_cast<std::uint32_t>(body.bytes.size()))
      .append(body.bytes).bytes;
}

Bytes reliable(std::uint32_t epoch, std::uint32_t sequence, Bytes command) {
  const std::array records{wire::ReliableCommand{sequence, std::move(command)}};
  return wire::reliable_frame(epoch, records);
}

void inspect(wire::Codec& codec, const Bytes& encoded) {
  const auto decoded = codec.try_decode_client(encoded);
  if (!decoded) throw std::runtime_error("Client fixture decode failed");
  wire::Reader reader(*decoded);
  const auto opcode = reader.u8();
  std::cout << "{\"opcode\":" << static_cast<unsigned>(opcode);
  if (opcode == wire::protocol::transport::client_reliable) {
    const auto batch = wire::parse_client_requests(*decoded);
    std::cout << ",\"epoch\":" << batch.epoch << ",\"requests\":[";
    bool first = true;
    for (const auto& request : batch.records) {
      if (!first) std::cout << ',';
      first = false;
      std::cout << "{\"sequence\":" << request.sequence
                << ",\"command\":" << request.command
                << ",\"payload\":\"" << hex(request.payload) << "\"}";
    }
    if (batch.opaque_tail) throw std::runtime_error("Unknown client request");
    std::cout << ']';
  }
  std::cout << "}\n";
}

}  // namespace

int main() {
  wire::Codec codec;
  std::string line;
  while (std::getline(std::cin, line)) {
    try {
      std::istringstream input(line);
      std::string operation;
      input >> operation;
      if (operation == "reset") {
        codec.reset();
        std::cout << "{}\n";
        continue;
      }
      if (operation == "receive") {
        std::string value;
        input >> value;
        inspect(codec, unhex(value));
        continue;
      }
      std::uint32_t epoch{}, sequence{};
      input >> epoch >> sequence;
      Bytes frame;
      if (operation == "profile") {
        unsigned flags{}, cached{};
        std::int64_t experience{};
        std::string nickname;
        input >> flags >> experience >> cached;
        input >> nickname;
        frame = reliable(epoch, sequence, profile(
            static_cast<std::uint8_t>(flags), experience, cached != 0, nickname));
      } else if (operation == "command") {
        std::string value;
        input >> value;
        frame = reliable(epoch, sequence, unhex(value));
      } else if (operation == "invalid") {
        std::string value;
        input >> value;
        const auto blob = unhex(value);
        frame = reliable(epoch, sequence, wire::Writer{}.varuint(72)
            .varuint(static_cast<std::uint32_t>(blob.size())).append(blob).bytes);
      } else if (operation == "settings") {
        unsigned equip{}, shake{};
        input >> equip >> shake;
        frame = reliable(epoch, sequence, settings(equip != 0, shake != 0, true));
      } else if (operation == "update") {
        unsigned equip{}, shake{};
        input >> equip >> shake;
        const auto payload = wire::Writer{}.varuint(3 ^ 1).varuint(1).u8(equip)
            .varuint((13 - 3) ^ 1).varuint(1).u8(shake).varuint(1).bytes;
        frame = reliable(epoch, sequence, wire::Writer{}.varuint(43)
            .varuint(static_cast<std::uint32_t>(payload.size()))
            .append(payload).bytes);
      } else if (operation == "notice") {
        frame = reliable(epoch, sequence, wire::notice_command("fixture"));
      } else if (operation == "snapshot" || operation == "unknown") {
        std::uint32_t acknowledgment{};
        unsigned flags{};
        input >> acknowledgment >> flags;
        std::vector<Bytes> records{wire::view_delta(32781, 0, flags)};
        if (operation == "unknown") {
          records.push_back(wire::SparseEntity(32781).u8(199, 1).finish());
        }
        frame = wire::snapshot_frame(epoch, sequence, acknowledgment, {}, records);
      } else if (operation == "empty") {
        std::uint32_t acknowledgment{};
        input >> acknowledgment;
        frame = wire::snapshot_frame(epoch, sequence, acknowledgment, {}, {});
      } else {
        throw std::runtime_error("Unknown fixture operation");
      }
      const auto encoded = codec.try_encode_server(frame);
      if (!encoded) throw std::runtime_error("Server fixture encode failed");
      std::cout << "{\"frame\":\"" << hex(*encoded) << "\"}\n";
    } catch (const std::exception& error) {
      std::cerr << error.what() << '\n';
      std::cout << "{\"error\":\"fixture failure\"}\n";
    }
    std::cout.flush();
  }
}
