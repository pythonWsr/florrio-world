#include "host/linear_memory.hpp"
#include "host/localized_arguments_abi.hpp"
#include "host/semantic_runtime.hpp"

#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {

using Result = florr::client::net::LocalizedArgumentsResult;
std::vector<std::optional<Result>> results;

Result& get_result(std::uint32_t handle) {
  if (handle == 0 || handle > results.size() || !results[handle - 1]) {
    __builtin_trap();
  }
  return *results[handle - 1];
}

const florr::client::net::TranslationArgument& get_argument(
    std::uint32_t handle, std::uint32_t index) {
  auto& result = get_result(handle);
  if (index >= result.arguments.size()) __builtin_trap();
  return result.arguments[index];
}

std::uint32_t allocate_result(Result result) {
  for (std::uint32_t index = 0; index < results.size(); ++index) {
    if (!results[index]) {
      results[index] = std::move(result);
      return index + 1;
    }
  }
  results.emplace_back(std::move(result));
  return static_cast<std::uint32_t>(results.size());
}

}  // namespace

namespace florr::client::host {

void reset_localized_arguments_runtime() { results.clear(); }

std::span<const net::TranslationArgument> localized_arguments_view(
    std::uint32_t handle) {
  if (handle == 0) return {};
  return get_result(handle).arguments;
}

}  // namespace florr::client::host

extern "C" {

CLIENT_EXPORT("localized_arguments_decode") std::uint32_t
localized_arguments_decode(std::uint32_t data, std::uint32_t length) {
  const auto memory = florr::client::core::wasm_memory();
  const auto bytes = memory.region(data, length);
  const auto packet = std::span<const std::byte>(bytes.data(), bytes.size());
  florr::client::net::PacketReader reader(packet);
  return allocate_result(florr::client::net::decode_localized_arguments(reader));
}

CLIENT_EXPORT("localized_arguments_release") void localized_arguments_release(
    std::uint32_t handle) {
  if (handle == 0 || handle > results.size()) return;
  results[handle - 1].reset();
}

CLIENT_EXPORT("localized_arguments_error") std::uint32_t
localized_arguments_error(std::uint32_t handle) {
  return static_cast<std::uint32_t>(get_result(handle).error);
}

CLIENT_EXPORT("localized_arguments_count") std::uint32_t
localized_arguments_count(std::uint32_t handle) {
  return static_cast<std::uint32_t>(get_result(handle).arguments.size());
}

CLIENT_EXPORT("localized_arguments_kind") std::uint32_t
localized_arguments_kind(std::uint32_t handle, std::uint32_t index) {
  const auto& argument = get_argument(handle, index);
  return static_cast<std::uint32_t>(argument.index() + 1);
}

CLIENT_EXPORT("localized_arguments_i32") std::int32_t localized_arguments_i32(
    std::uint32_t handle, std::uint32_t index) {
  const auto* value = std::get_if<std::int32_t>(&get_argument(handle, index));
  return value ? *value : 0;
}

CLIENT_EXPORT("localized_arguments_u32") std::uint32_t localized_arguments_u32(
    std::uint32_t handle, std::uint32_t index) {
  const auto* value = std::get_if<std::uint32_t>(&get_argument(handle, index));
  return value ? *value : 0;
}

CLIENT_EXPORT("localized_arguments_f64") double localized_arguments_f64(
    std::uint32_t handle, std::uint32_t index) {
  const auto* value = std::get_if<double>(&get_argument(handle, index));
  return value ? *value : 0.0;
}

CLIENT_EXPORT("localized_arguments_string_copy") std::uint32_t
localized_arguments_string_copy(std::uint32_t handle, std::uint32_t index,
                                char* destination, std::uint32_t capacity) {
  const auto* value = std::get_if<std::string>(&get_argument(handle, index));
  if (!value || !destination || capacity < value->size()) return 0;
  std::memcpy(destination, value->data(), value->size());
  return static_cast<std::uint32_t>(value->size());
}

CLIENT_EXPORT("localized_arguments_entity_kind") std::uint32_t
localized_arguments_entity_kind(std::uint32_t handle, std::uint32_t index) {
  const auto* value =
      std::get_if<florr::client::net::TranslationEntity>(&get_argument(handle, index));
  return value ? static_cast<std::uint32_t>(value->kind) + 1 : 0;
}

CLIENT_EXPORT("localized_arguments_entity_type") std::uint32_t
localized_arguments_entity_type(std::uint32_t handle, std::uint32_t index) {
  const auto* value =
      std::get_if<florr::client::net::TranslationEntity>(&get_argument(handle, index));
  return value ? value->type : 0;
}

CLIENT_EXPORT("localized_arguments_entity_rarity") std::uint32_t
localized_arguments_entity_rarity(std::uint32_t handle, std::uint32_t index) {
  const auto* value =
      std::get_if<florr::client::net::TranslationEntity>(&get_argument(handle, index));
  return value ? value->rarity : 0;
}

}  // extern "C"
