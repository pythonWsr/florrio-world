#include "core/small_string.hpp"

namespace florr::client::core {

std::int32_t compare_small_string(std::string_view value,
                                  std::string_view other) noexcept {
  return value.compare(other);
}

}  // namespace florr::client::core
