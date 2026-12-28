#pragma once

#include "core/localization_data.hpp"
#include "net/localized_arguments.hpp"

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace florr::client::core {

enum class TranslationError {
  none,
  invalid_template,
  invalid_argument,
  unknown_function,
  missing_key,
  recursion_limit,
  output_limit,
  invalid_operation,
};

struct TranslationResult {
  std::string text;
  TranslationError error{};
  std::size_t errors{};

  [[nodiscard]] bool ok() const noexcept {
    return error == TranslationError::none;
  }
};

struct TranslationContext {
  bool touch_input{};
  void* random_context{};
  std::int32_t (*random_integer)(void*, std::int32_t, std::int32_t){};
  bool alt_pressed{};
};

struct LocaleLoadReport {
  std::size_t loaded{};
  std::size_t skipped{};
  std::size_t invalid{};
};

// Templates are compiled once when loaded. The catalog owns its keys, literal
// text and syntax trees; arguments and embedded resources never alias the heap
// layout of the original client.
class LocalizationCatalog {
 public:
  LocalizationCatalog();
  ~LocalizationCatalog();
  LocalizationCatalog(LocalizationCatalog&&) noexcept;
  LocalizationCatalog& operator=(LocalizationCatalog&&) noexcept;
  LocalizationCatalog(const LocalizationCatalog&) = delete;
  LocalizationCatalog& operator=(const LocalizationCatalog&) = delete;

  void reset();
  LocaleLoadReport load_resources(std::span<const LocaleResource> source);
  LocaleLoadReport load(std::string_view locale, std::string_view name,
                        std::string_view text);
  bool select_locale(std::string_view locale);
  [[nodiscard]] std::string_view locale() const noexcept;
  [[nodiscard]] std::size_t key_count(std::string_view locale) const noexcept;
  [[nodiscard]] bool contains(std::string_view key,
                              bool english = false) const noexcept;
  [[nodiscard]] TranslationResult translate(
      std::string_view key,
      std::span<const net::TranslationArgument> arguments = {},
      const TranslationContext& context = {}) const;
  [[nodiscard]] TranslationResult format(
      std::string_view text,
      std::span<const net::TranslationArgument> arguments = {},
      const TranslationContext& context = {}) const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace florr::client::core
