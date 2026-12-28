#include "net/localized_arguments.hpp"

namespace florr::client::net {

LocalizedArgumentsResult decode_localized_arguments(PacketReader& reader) {
  if (reader.failed()) return {{}, LocalizedArgumentError::malformed_packet};
  const auto initial_remaining = reader.remaining();
  const auto count = reader.read_varuint32();
  if (reader.failed()) return {{}, LocalizedArgumentError::malformed_packet};
  if (count > maximum_localized_arguments) {
    return {{}, LocalizedArgumentError::too_many_arguments};
  }

  LocalizedArgumentsResult result;
  result.arguments.reserve(count);
  const auto consumed = [&] { return initial_remaining - reader.remaining(); };

  // docs/protocol/social-52618cae.json records the f1538 tag meanings. The
  // value-oriented wire layout is also shared by server/wire/localized_chat.hpp.
  for (std::uint32_t index = 0; index < count; ++index) {
    if (consumed() >= maximum_localized_argument_bytes) {
      return {{}, LocalizedArgumentError::message_too_large};
    }
    const auto tag = reader.read_varuint32();
    if (reader.failed()) return {{}, LocalizedArgumentError::malformed_packet};
    if (consumed() >= maximum_localized_argument_bytes) {
      return {{}, LocalizedArgumentError::message_too_large};
    }

    switch (tag) {
      case 3:
        result.arguments.emplace_back(reader.read_varint32());
        break;
      case 7:
        result.arguments.emplace_back(reader.read_varuint32());
        break;
      case 10:
        result.arguments.emplace_back(reader.read_float64());
        break;
      case 11: {
        const auto text = reader.read_cstring(
            maximum_localized_argument_bytes - consumed());
        if (reader.failed()) {
          return {{}, consumed() >= maximum_localized_argument_bytes
                          ? LocalizedArgumentError::message_too_large
                          : LocalizedArgumentError::malformed_packet};
        }
        result.arguments.emplace_back(std::string(text));
        break;
      }
      case 12:
      case 15: {
        const auto type = reader.read_varuint32();
        const auto rarity = reader.read_byte();
        result.arguments.emplace_back(TranslationEntity{
            tag == 12 ? TranslationEntity::Kind::mob : TranslationEntity::Kind::petal,
            type, rarity});
        break;
      }
      default:
        return {{}, LocalizedArgumentError::unsupported_tag};
    }
    if (reader.failed()) return {{}, LocalizedArgumentError::malformed_packet};
    if (consumed() > maximum_localized_argument_bytes) {
      return {{}, LocalizedArgumentError::message_too_large};
    }
  }
  return result;
}

}  // namespace florr::client::net
