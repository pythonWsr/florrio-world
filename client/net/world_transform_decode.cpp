#include "net/world_transform_decode.hpp"

namespace florr::client::net {
namespace {

constexpr double angle_unit = 0x1.922147658a371p-14;

template <typename Value>
void replace_field(Value& destination, Value value, WorldTransformField field,
                   const WorldTransformState& state,
                   WorldTransformObserver observer) noexcept {
  const bool changed = destination != value;
  destination = value;
  if (changed) observer.notify(field, state);
}

}  // namespace

bool decode_transform_field(PacketReader& reader, WorldTransformState& state,
                            std::uint32_t field,
                            WorldTransformObserver observer) noexcept {
  switch (field) {
    case 29:
      replace_field(state.x, reader.read_finite_float32(),
                    WorldTransformField::x, state, observer);
      return true;
    case 30:
      replace_field(state.y, reader.read_finite_float32(),
                    WorldTransformField::y, state, observer);
      return true;
    case 32:
      replace_field(state.angle,
                    static_cast<double>(reader.read_fixed_u16()) * angle_unit,
                    WorldTransformField::angle, state, observer);
      return true;
    default:
      return false;
  }
}

std::uint32_t decode_transform_sparse(PacketReader& reader,
                                     WorldTransformState& state,
                                     WorldTransformObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_transform_field(reader, state, field, observer)) return field;
  }
}

void reset_world_transform(WorldTransformState& state) noexcept {
  state = {};
}

}  // namespace florr::client::net
