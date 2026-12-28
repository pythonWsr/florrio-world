#include "core/animation_tables.hpp"

namespace florr::client::core {

static_assert(AnimationTimeScaleTable::values[0] == 960000.0f);
static_assert(AnimationTimeScaleTable::values[9] == 2000.0f);

}  // namespace florr::client::core
