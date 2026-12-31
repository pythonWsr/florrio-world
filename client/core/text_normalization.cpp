#include "core/text_normalization.hpp"

#include "third_party/utf8proc/utf8proc.h"

#include <cstdlib>
#include <limits>
#include <memory>

namespace florr::client::core {
namespace {

struct Utf8BufferDeleter {
  void operator()(utf8proc_uint8_t* buffer) const noexcept { std::free(buffer); }
};

constexpr auto options = static_cast<utf8proc_option_t>(
    UTF8PROC_STABLE | UTF8PROC_COMPAT | UTF8PROC_COMPOSE | UTF8PROC_IGNORE |
    UTF8PROC_CASEFOLD | UTF8PROC_LUMP | UTF8PROC_STRIPMARK);

}  // namespace

NormalizedText normalize_client_text(std::string_view input) {
  if (input.size() >
      static_cast<std::size_t>(std::numeric_limits<utf8proc_ssize_t>::max()))
    return {{}, TextNormalizationError::overflow};
  utf8proc_uint8_t* destination{};
  // The C API consumes UTF-8 bytes, not client objects or an emulated heap.
  const auto* bytes =
      reinterpret_cast<const utf8proc_uint8_t*>(input.data());
  const auto length = utf8proc_map(
      bytes, static_cast<utf8proc_ssize_t>(input.size()), &destination, options);
  const std::unique_ptr<utf8proc_uint8_t, Utf8BufferDeleter> owned(destination);
  if (length < 0)
    return {{}, static_cast<TextNormalizationError>(length)};
  return {std::string(destination, destination + length)};
}

}  // namespace florr::client::core
