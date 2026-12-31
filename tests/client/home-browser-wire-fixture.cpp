#include "net/packet_writer.hpp"
#include "net/settings_profile.hpp"
#include "net/wire/codec.hpp"
#include "net/wire/reliable.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace wire = florr::wire;
namespace net = florr::client::net;
using Bytes = std::vector<std::uint8_t>;

std::span<const std::byte> bytes(std::span<const std::uint8_t> value) {
  return std::as_bytes(value);
}

Bytes owned_bytes(std::span<const std::byte> value) {
  Bytes output;
  output.reserve(value.size());
  for (const auto byte : value) {
    output.push_back(std::to_integer<std::uint8_t>(byte));
  }
  return output;
}

class FixtureWriter {
 public:
  FixtureWriter() = default;
  FixtureWriter(const FixtureWriter&) = delete;
  FixtureWriter& operator=(const FixtureWriter&) = delete;

  FixtureWriter& byte(std::uint8_t value) {
    require(writer_.write_byte(value));
    return *this;
  }
  FixtureWriter& varuint(std::uint32_t value) {
    require(writer_.write_varuint32(value));
    return *this;
  }
  FixtureWriter& signed64(std::int64_t value) {
    auto encoded = (static_cast<std::uint64_t>(value) << 1) ^
                   (value < 0 ? UINT64_MAX : 0);
    do {
      const auto payload = static_cast<std::uint8_t>(encoded & 127);
      encoded >>= 7;
      byte(static_cast<std::uint8_t>(payload | (encoded ? 128 : 0)));
    } while (encoded);
    return *this;
  }
  FixtureWriter& cstring(std::string_view value) {
    require(writer_.write_cstring(value));
    return *this;
  }
  FixtureWriter& append(std::span<const std::uint8_t> value) {
    require(writer_.write_bytes(bytes(value)));
    return *this;
  }
  FixtureWriter& fixed_u32(std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
      byte(static_cast<std::uint8_t>(value >> shift));
    }
    return *this;
  }
  FixtureWriter& handle(std::uint32_t value) {
    return fixed_u32(std::rotr(value, 15));
  }
  FixtureWriter& float32(float value) {
    return fixed_u32(std::bit_cast<std::uint32_t>(value));
  }
  Bytes finish() const { return owned_bytes(writer_.bytes()); }

 private:
  static void require(bool success) {
    if (!success) throw std::runtime_error("Fixture packet overflow");
  }

  std::array<std::byte, 8192> storage_{};
  net::PacketWriter writer_{storage_};
};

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
  return owned_bytes(writer.bytes());
}

Bytes length_prefixed(std::uint32_t command, const Bytes& payload) {
  return FixtureWriter{}.varuint(command)
      .varuint(static_cast<std::uint32_t>(payload.size())).append(payload).finish();
}

Bytes profile(std::uint8_t flags, std::int64_t experience, bool cached,
              const std::string& nickname = {},
              std::span<const std::uint32_t> inventory = {}) {
  // Neutral v12 data, following the original-consumed header/fixed/tail schema.
  FixtureWriter body;
  body.varuint(12).cstring("fixture-handle").cstring("1234").cstring(nickname)
      .byte(0).signed64(0).signed64(experience);
  for (std::size_t index = 0; index < 1190; ++index)
    body.varuint(index < inventory.size() ? inventory[index] : 0);
  for (std::size_t index = 0; index < 142; ++index) body.byte(0);
  body.byte(flags).signed64(0).varuint(0);
  if (cached) {
    const auto payload = settings(false, false, false);
    body.varuint(15 ^ 1).varuint(static_cast<std::uint32_t>(payload.size()))
        .append(payload);
  }
  body.varuint(1);
  return length_prefixed(72, body.finish());
}

Bytes reliable(std::uint32_t epoch, std::uint32_t sequence, Bytes command) {
  auto body = FixtureWriter{}.varuint(sequence).append(command).finish();
  wire::transform_reliable_body(body);
  return FixtureWriter{}.byte(5).varuint(epoch).append(body).finish();
}

Bytes view_record(std::uint8_t flags) {
  return FixtureWriter{}.handle(32781).byte(203).varuint(1)
      .varuint(44 ^ 1).handle(0).varuint((51 - 44) ^ 1).float32(1)
      .varuint((52 - 51) ^ 1).byte(flags).varuint(1).finish();
}

Bytes unknown_record() {
  return FixtureWriter{}.handle(32781).byte(203).varuint(1)
      .varuint(199 ^ 1).byte(1).varuint(1).finish();
}

Bytes snapshot(std::uint32_t epoch, std::uint32_t tick,
               std::uint32_t acknowledgment, std::span<const Bytes> records) {
  FixtureWriter block;
  block.varuint(0).byte(0).byte(0);
  for (const auto& record : records) block.append(record);
  const auto payload = block.handle(0).finish();
  return FixtureWriter{}.byte(1).varuint(epoch).varuint(tick)
      .varuint(acknowledgment).varuint(static_cast<std::uint32_t>(payload.size()))
      .append(payload).byte(0).byte(0).varuint(0).byte(0).byte(0).varuint(0)
      .finish();
}

void skip_request_payload(net::PacketReader& reader, std::uint32_t command) {
  switch (command) {
    case 27:
    case 46:
      return;
    case 2:
      (void)reader.read_cstring();
      return;
    case 24:
      for (unsigned index = 0; index < 4; ++index) (void)reader.read_cstring();
      return;
    case 75:
      (void)reader.read_varuint32();
      return;
    case 93:
      (void)reader.read_byte();
      return;
    case 1:
    case 43:
    case 57:
    case 90:
      (void)reader.read_bytes(reader.read_varuint32());
      return;
    default:
      throw std::runtime_error("Unsupported homepage fixture request " +
                               std::to_string(command));
  }
}

void inspect(wire::Codec& codec, const Bytes& encoded) {
  const auto decoded = codec.try_decode_client(encoded);
  if (!decoded) throw std::runtime_error("Client fixture decode failed");
  net::PacketReader reader(bytes(*decoded));
  const auto opcode = reader.read_byte();
  std::ostringstream result;
  result << "{\"opcode\":" << static_cast<unsigned>(opcode);
  if (opcode == wire::protocol::transport::client_reliable) {
    const auto epoch = reader.read_varuint32();
    if (reader.failed()) throw std::runtime_error("Malformed fixture epoch");
    const auto encoded_body = reader.read_bytes(reader.remaining());
    auto body = owned_bytes(encoded_body);
    wire::transform_reliable_body(body);
    net::PacketReader requests(bytes(body));
    result << ",\"epoch\":" << epoch << ",\"requests\":[";
    bool first = true;
    while (requests.remaining()) {
      const auto sequence = requests.read_varuint32();
      const auto command = requests.read_varuint32();
      const auto start = requests.cursor();
      skip_request_payload(requests, command);
      if (requests.failed()) throw std::runtime_error("Malformed fixture request");
      const auto payload = std::span(body).subspan(start, requests.cursor() - start);
      if (!first) result << ',';
      first = false;
      result << "{\"sequence\":" << sequence << ",\"command\":" << command
             << ",\"payload\":\"" << hex(payload) << "\"}";
    }
    result << ']';
  }
  if (reader.failed()) throw std::runtime_error("Malformed fixture frame");
  std::cout << result.str() << "}\n";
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
      } else if (operation == "inventory") {
        std::array<std::uint32_t, 1190> inventory{};
        unsigned count{};
        input >> count;
        for (unsigned index = 0; index < count; ++index) {
          unsigned type{}, rarity{};
          std::uint32_t quantity{};
          if (!(input >> type >> rarity >> quantity) ||
              type >= 119 || rarity >= 10)
            throw std::runtime_error("Invalid fixture inventory");
          inventory[type * 10 + rarity] = quantity;
        }
        frame = reliable(epoch, sequence, profile(0, 0, false, {}, inventory));
      } else if (operation == "command") {
        std::string value;
        input >> value;
        frame = reliable(epoch, sequence, unhex(value));
      } else if (operation == "invalid") {
        std::string value;
        input >> value;
        const auto blob = unhex(value);
        frame = reliable(epoch, sequence, length_prefixed(72, blob));
      } else if (operation == "settings") {
        unsigned equip{}, shake{};
        input >> equip >> shake;
        frame = reliable(epoch, sequence, settings(equip != 0, shake != 0, true));
      } else if (operation == "update") {
        unsigned equip{}, shake{};
        input >> equip >> shake;
        const auto payload = FixtureWriter{}.varuint(3 ^ 1).varuint(1).byte(equip)
            .varuint((13 - 3) ^ 1).varuint(1).byte(shake).varuint(1).finish();
        frame = reliable(epoch, sequence, length_prefixed(43, payload));
      } else if (operation == "notice") {
        frame = reliable(epoch, sequence, FixtureWriter{}.varuint(78)
            .cstring("fixture").byte(255).byte(210).byte(120).finish());
      } else if (operation == "snapshot" || operation == "unknown") {
        std::uint32_t acknowledgment{};
        unsigned flags{};
        input >> acknowledgment >> flags;
        std::vector<Bytes> records{view_record(static_cast<std::uint8_t>(flags))};
        if (operation == "unknown") {
          records.push_back(unknown_record());
        }
        frame = snapshot(epoch, sequence, acknowledgment, records);
      } else if (operation == "empty") {
        std::uint32_t acknowledgment{};
        input >> acknowledgment;
        frame = snapshot(epoch, sequence, acknowledgment, {});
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
