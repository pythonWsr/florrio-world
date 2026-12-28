#include "host/linear_memory.hpp"
#include "core/localization.hpp"
#include "core/localization_data.hpp"
#include "core/random.hpp"
#include "host/localized_arguments_abi.hpp"
#include "host/semantic_runtime.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <utility>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {

florr::client::core::LocalizationCatalog catalog;
std::uint32_t random_engine{1};

std::int32_t random_integer(void* state, std::int32_t minimum,
                            std::int32_t maximum) {
  auto& engine = *static_cast<std::uint32_t*>(state);
  const auto value = florr::client::core::random_integer(
      engine, std::bit_cast<std::uint32_t>(minimum),
      std::bit_cast<std::uint32_t>(maximum));
  return std::bit_cast<std::int32_t>(value);
}

florr::client::core::TranslationContext context{
    false, &random_engine, random_integer};
florr::client::core::TranslationResult result;
florr::client::core::LocaleLoadReport loaded;

std::string_view text(std::uint32_t pointer, std::uint32_t length) {
  const auto bytes = florr::client::core::wasm_memory().region(pointer, length);
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::uint32_t copy(std::string_view value, std::uint32_t destination,
                   std::uint32_t capacity) {
  if (capacity < value.size()) return 0;
  const auto bytes =
      florr::client::core::wasm_memory().region(destination, value.size());
  if (!value.empty()) std::memcpy(bytes.data(), value.data(), value.size());
  return static_cast<std::uint32_t>(value.size());
}

}  // namespace

namespace florr::client::host {

void reset_localization_runtime() {
  reset_localized_arguments_runtime();
  catalog.reset();
  random_engine = 1;
  context = {false, &random_engine, random_integer};
  result = {};
  loaded = {};
}

}  // namespace florr::client::host

extern "C" {

CLIENT_EXPORT("localization_reset") void localization_reset() {
  florr::client::host::reset_localization_runtime();
}

CLIENT_EXPORT("localization_load_embedded") std::uint32_t
localization_load_embedded() {
  loaded = catalog.load_resources(florr::client::core::resources());
  return static_cast<std::uint32_t>(loaded.loaded);
}

CLIENT_EXPORT("localization_load") std::uint32_t localization_load(
    std::uint32_t locale_pointer, std::uint32_t locale_length,
    std::uint32_t name_pointer, std::uint32_t name_length,
    std::uint32_t text_pointer, std::uint32_t text_length) {
  loaded = catalog.load(text(locale_pointer, locale_length),
                        text(name_pointer, name_length),
                        text(text_pointer, text_length));
  return static_cast<std::uint32_t>(loaded.loaded);
}

CLIENT_EXPORT("localization_load_skipped") std::uint32_t
localization_load_skipped() {
  return static_cast<std::uint32_t>(loaded.skipped);
}

CLIENT_EXPORT("localization_load_invalid") std::uint32_t
localization_load_invalid() {
  return static_cast<std::uint32_t>(loaded.invalid);
}

CLIENT_EXPORT("localization_select") std::uint32_t localization_select(
    std::uint32_t pointer, std::uint32_t length) {
  return catalog.select_locale(text(pointer, length)) ? 1 : 0;
}

CLIENT_EXPORT("localization_locale_size") std::uint32_t
localization_locale_size() {
  return static_cast<std::uint32_t>(catalog.locale().size());
}

CLIENT_EXPORT("localization_locale_copy") std::uint32_t localization_locale_copy(
    std::uint32_t destination, std::uint32_t capacity) {
  return copy(catalog.locale(), destination, capacity);
}

CLIENT_EXPORT("localization_key_count") std::uint32_t localization_key_count(
    std::uint32_t pointer, std::uint32_t length) {
  return static_cast<std::uint32_t>(catalog.key_count(text(pointer, length)));
}

CLIENT_EXPORT("localization_contains") std::uint32_t localization_contains(
    std::uint32_t pointer, std::uint32_t length, std::uint32_t english) {
  return catalog.contains(text(pointer, length), english != 0) ? 1 : 0;
}

CLIENT_EXPORT("localization_touch_input") void localization_touch_input(
    std::uint32_t enabled) {
  context.touch_input = enabled != 0;
}

CLIENT_EXPORT("localization_alt_pressed") void localization_alt_pressed(
    std::uint32_t enabled) {
  context.alt_pressed = enabled != 0;
}

CLIENT_EXPORT("localization_random_seed") void localization_random_seed(
    std::uint32_t seed) {
  seed %= 2147483647u;
  random_engine = seed ? seed : 1u;
}

CLIENT_EXPORT("localization_translate") std::uint32_t localization_translate(
    std::uint32_t pointer, std::uint32_t length, std::uint32_t arguments) {
  result = catalog.translate(text(pointer, length),
                             florr::client::host::localized_arguments_view(arguments),
                             context);
  return static_cast<std::uint32_t>(result.text.size());
}

CLIENT_EXPORT("localization_format") std::uint32_t localization_format(
    std::uint32_t pointer, std::uint32_t length, std::uint32_t arguments) {
  result = catalog.format(text(pointer, length),
                          florr::client::host::localized_arguments_view(arguments),
                          context);
  return static_cast<std::uint32_t>(result.text.size());
}

CLIENT_EXPORT("localization_result_size") std::uint32_t
localization_result_size() {
  return static_cast<std::uint32_t>(result.text.size());
}

CLIENT_EXPORT("localization_result_copy") std::uint32_t localization_result_copy(
    std::uint32_t destination, std::uint32_t capacity) {
  return copy(result.text, destination, capacity);
}

CLIENT_EXPORT("localization_result_error") std::uint32_t
localization_result_error() {
  return static_cast<std::uint32_t>(result.error);
}

CLIENT_EXPORT("localization_result_errors") std::uint32_t
localization_result_errors() {
  return static_cast<std::uint32_t>(result.errors);
}

}  // extern "C"
