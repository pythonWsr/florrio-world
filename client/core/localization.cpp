#include "core/localization.hpp"

#include "core/content_keys.hpp"
#include "core/localization_format.hpp"
#include "core/string_registry.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace florr::client::core {
namespace {

using Argument = net::TranslationArgument;
using Arguments = std::span<const Argument>;
constexpr std::string_view kEnglish = "en_US";
struct LocaleAlias {
  std::string_view alias;
  std::string_view canonical;
};

constexpr std::array<LocaleAlias, 5> kLocaleAliases{{
    {"en", "en_US"},
    {"vn", "vi_VN"},
    {"pt", "pt_BR"},
    {"ja", "ja_JP"},
    {"ru", "ru_RU"},
}};

std::string_view canonical_locale(std::string_view locale) noexcept {
  for (const auto& alias : kLocaleAliases) {
    if (alias.alias == locale) return alias.canonical;
  }
  return locale;
}

// Recovery resource bounds, not inferred restrictions of the original client.
constexpr std::size_t kMaximumDepth = 64;
constexpr std::size_t kMaximumOutput = 1024 * 1024;
constexpr std::size_t kMaximumSteps = 100'000;

struct TemplateNode {
  std::string literal;
  std::vector<TemplateNode> expression;
  bool is_expression{};
};

struct Template {
  std::vector<TemplateNode> nodes;
  std::size_t invalid{};
};

bool is_space(char value) noexcept {
  return value == '\t' || value == '\n' || value == '\f' || value == '\r' ||
         value == ' ';
}

std::string_view trim(std::string_view text) noexcept {
  while (!text.empty() && is_space(text.front())) text.remove_prefix(1);
  while (!text.empty() && is_space(text.back())) text.remove_suffix(1);
  return text;
}

class TemplateParser {
 public:
  explicit TemplateParser(std::string_view source) : source_(source) {}

  Template parse() {
    Template result;
    result.nodes = nodes(false, 0);
    result.invalid = invalid_;
    return result;
  }

 private:
  std::vector<TemplateNode> nodes(bool nested, std::size_t depth) {
    std::vector<TemplateNode> result;
    std::string literal;
    const auto flush = [&] {
      if (!literal.empty()) {
        result.push_back({std::move(literal), {}, false});
        literal.clear();
      }
    };
    while (cursor_ < source_.size()) {
      const auto character = source_[cursor_++];
      if (character == '\\') {
        if (cursor_ == source_.size()) {
          ++invalid_;
          break;
        }
        const auto escaped = source_[cursor_++];
        if (escaped == '{') literal += '{';
        else ++invalid_;
      } else if (character == '{') {
        flush();
        if (depth >= kMaximumDepth) {
          ++invalid_;
          cursor_ = source_.size();
          break;
        }
        result.push_back({{}, nodes(true, depth + 1), true});
      } else if (character == '}' && nested) {
        flush();
        return result;
      } else {
        literal += character;
      }
    }
    if (nested) ++invalid_;
    flush();
    return result;
  }

  std::string_view source_;
  std::size_t cursor_{};
  std::size_t invalid_{};
};

using Dictionary =
    std::unordered_map<std::string, Template, StringKeyHash, StringKeyEqual>;

std::vector<std::string_view> split(std::string_view text, char separator) {
  std::vector<std::string_view> parts;
  for (;;) {
    const auto end = text.find(separator);
    parts.push_back(text.substr(0, end));
    if (end == std::string_view::npos) return parts;
    text.remove_prefix(end + 1);
  }
}

std::optional<std::size_t> index_value(std::string_view text) noexcept {
  if (text.empty()) return {};
  std::size_t value{};
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) return {};
  return value;
}

std::optional<double> numeric_value(const Argument& argument) noexcept {
  if (const auto* value = std::get_if<std::int32_t>(&argument)) return *value;
  if (const auto* value = std::get_if<std::uint32_t>(&argument)) return *value;
  if (const auto* value = std::get_if<double>(&argument)) return *value;
  return {};
}

std::optional<double> parse_number(std::string_view text) {
  std::string owned(text);
  char* end{};
  const auto value = std::strtod(owned.c_str(), &end);
  if (end == owned.c_str() || end != owned.c_str() + owned.size()) return {};
  return value;
}

std::optional<std::int32_t> signed_integer_prefix(std::string_view text) noexcept {
  if (text.empty()) return {};
  std::int32_t value{};
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{}) return {};
  return value;
}

std::int64_t digit_integer(double value) noexcept {
  constexpr double maximum = 0x1p63;
  if (!std::isfinite(value) || value < -maximum || value >= maximum) {
    return std::numeric_limits<std::int64_t>::min();
  }
  return static_cast<std::int64_t>(value);
}

std::string escape_argument(std::string_view text) {
  std::string escaped;
  escaped.reserve(text.size());
  for (const auto character : text) {
    if (character == '<') escaped += "&lt;";
    else if (character == '>') escaped += "&gt;";
    else escaped += character;
  }
  return escaped;
}

std::string plain_argument(const Argument& argument) {
  if (const auto* value = std::get_if<std::int32_t>(&argument)) {
    return std::to_string(*value);
  }
  if (const auto* value = std::get_if<std::uint32_t>(&argument)) {
    return std::to_string(*value);
  }
  if (const auto* value = std::get_if<double>(&argument)) {
    return format_locale_number(*value, LocaleNumberStyle::plain);
  }
  if (const auto* value = std::get_if<std::string>(&argument)) return *value;
  return {};
}

void add_report(LocaleLoadReport& target, const LocaleLoadReport& source) {
  target.loaded += source.loaded;
  target.skipped += source.skipped;
  target.invalid += source.invalid;
}

}  // namespace

struct LocalizationCatalog::State {
  std::unordered_map<std::string, Dictionary, StringKeyHash, StringKeyEqual> locales;
  Dictionary base;
  std::string selected{kEnglish};

  const Template* find(std::string_view key, std::string_view locale) const noexcept {
    const auto language = locales.find(locale);
    if (language != locales.end()) {
      const auto found = language->second.find(key);
      if (found != language->second.end()) return &found->second;
    }
    const auto common = base.find(key);
    return common == base.end() ? nullptr : &common->second;
  }

  class Renderer {
   public:
    Renderer(const State& state, const TranslationContext& context)
        : state_(state), context_(context) {}

    TranslationResult translate(std::string_view key, Arguments arguments) {
      auto locale = std::string_view(state_.selected);
      auto* text = state_.find(key, locale);
      if (!text) {
        locale = kEnglish;
        text = state_.find(key, locale);
      }
      if (!text) fail(TranslationError::missing_key);
      else {
        render_template(*text, arguments, locale, result_.text, 0);
        // The original catalog resolver treats an empty selected-locale
        // rendering as untranslated and retries the English entry. Preserve
        // genuine rendering failures instead of hiding them behind fallback.
        if (result_.text.empty() && result_.error == TranslationError::none &&
            locale != kEnglish) {
          if (const auto* english = state_.find(key, kEnglish)) {
            result_.text.clear();
            render_template(*english, arguments, kEnglish, result_.text, 0);
          }
        }
      }
      return std::move(result_);
    }

    TranslationResult format(const Template& text, Arguments arguments) {
      render_template(text, arguments, state_.selected, result_.text, 0);
      return std::move(result_);
    }

   private:
    void fail(TranslationError error) noexcept {
      if (result_.error == TranslationError::none) result_.error = error;
      ++result_.errors;
    }

    bool enter(std::size_t depth) {
      if (depth >= kMaximumDepth) {
        fail(TranslationError::recursion_limit);
        return false;
      }
      if (++steps_ > kMaximumSteps) {
        fail(TranslationError::output_limit);
        return false;
      }
      return true;
    }

    void append(std::string& destination, std::string_view text) {
      if (text.size() > kMaximumOutput - destination.size()) {
        fail(TranslationError::output_limit);
        return;
      }
      destination += text;
    }

    void render_template(const Template& text, Arguments arguments,
                         std::string_view locale, std::string& output,
                         std::size_t depth) {
      if (text.invalid) {
        fail(TranslationError::invalid_template);
        return;
      }
      render_nodes(text.nodes, arguments, locale, output, depth);
    }

    void render_nodes(const std::vector<TemplateNode>& nodes, Arguments arguments,
                      std::string_view locale, std::string& output,
                      std::size_t depth) {
      if (!enter(depth)) return;
      for (const auto& node : nodes) {
        if (!node.is_expression) {
          append(output, node.literal);
          continue;
        }
        std::string expression;
        render_nodes(node.expression, arguments, locale, expression, depth + 1);
        evaluate(expression, arguments, locale, output, depth + 1);
      }
    }

    void evaluate(std::string_view expression, Arguments arguments,
                  std::string_view locale, std::string& output,
                  std::size_t depth) {
      if (expression.empty()) return;
      if (expression.front() == '#' || expression.front() == '@') {
        reference(expression, arguments, locale, output, depth);
      } else if (expression.front() == '!') {
        function(expression.substr(1), arguments, locale, output, depth);
      } else {
        const auto parts = split(expression, ':');
        const auto index = index_value(parts.front());
        if (!index || *index >= arguments.size()) {
          fail(TranslationError::invalid_argument);
          return;
        }
        argument(arguments[*index], std::span(parts).subspan(1), locale,
                 output, depth);
      }
    }

    std::optional<std::vector<Argument>> mapped_arguments(
        const std::vector<std::string_view>& parts, Arguments arguments) {
      std::vector<Argument> mapped;
      for (const auto part : parts) {
        const auto dash = part.find('-');
        const auto first = index_value(part.substr(0, dash));
        if (!first) {
          fail(TranslationError::invalid_argument);
          return {};
        }
        if (dash == std::string_view::npos) {
          if (*first >= arguments.size()) {
            fail(TranslationError::invalid_argument);
            return {};
          }
          mapped.push_back(arguments[*first]);
          continue;
        }
        auto end = arguments.size();
        if (dash + 1 != part.size()) {
          const auto last = index_value(part.substr(dash + 1));
          if (!last) {
            fail(TranslationError::invalid_argument);
            return {};
          }
          if (*last < *first) continue;
          if (*last < end) end = *last + 1;
        }
        if (*first >= end) continue;
        mapped.insert(mapped.end(), arguments.begin() + *first,
                      arguments.begin() + end);
      }
      return mapped;
    }

    void reference(std::string_view expression, Arguments arguments,
                   std::string_view locale, std::string& output,
                   std::size_t depth) {
      while (!expression.empty()) {
        const auto english = expression.front() == '@';
        expression.remove_prefix(1);
        const auto next = expression.find_first_of("#@");
        const auto candidate = expression.substr(0, next);
        const auto colon = candidate.find(':');
        const auto key = candidate.substr(0, colon);
        const auto language = english ? kEnglish : locale;
        if (const auto* found = state_.find(key, language)) {
          if (colon == std::string_view::npos) {
            render_template(*found, arguments, language, output, depth + 1);
          } else {
            const auto mapping = split(candidate.substr(colon + 1), ':');
            if (auto mapped = mapped_arguments(mapping, arguments)) {
              render_template(*found, *mapped, language, output, depth + 1);
            }
          }
          return;
        }
        if (next == std::string_view::npos) break;
        expression.remove_prefix(next);
      }
      fail(TranslationError::missing_key);
    }

    std::uint32_t grouping(std::string_view locale) {
      const auto* setting = state_.find("UI/Tooltip/Grouping", locale);
      if (!setting) return 1000;
      std::string text;
      render_template(*setting, {}, locale, text, 0);
      const auto value = index_value(text);
      return value && *value <= std::numeric_limits<std::uint32_t>::max()
                 ? static_cast<std::uint32_t>(*value)
                 : 1000;
    }

    void grouped(double value, std::string_view locale, std::string& output,
                 std::size_t depth) {
      auto number = format_locale_grouped(value, grouping(locale));
      const auto key = "UI/Tooltip/Group" + std::to_string(number.group);
      if (const auto* text = state_.find(key, locale)) {
        const std::array<Argument, 1> arguments{std::move(number.text)};
        render_template(*text, arguments, locale, output, depth + 1);
      } else {
        append(output, number.text);
      }
    }

    void time(double value, bool tooltip,
              std::span<const std::string_view> modifiers,
              std::string_view locale, std::string& output, std::size_t depth) {
      const auto selected = select_locale_time(value, tooltip);
      std::string key = tooltip ? "UI/TooltipTime/" : "UI/Time/";
      key += selected.unit;
      const auto context = modifiers.size() > 1 ? modifiers[1] : std::string_view{};
      const std::array<Argument, 2> arguments{selected.quantity,
                                             std::string(context)};
      if (const auto* text = state_.find(key, locale)) {
        render_template(*text, arguments, locale, output, depth + 1);
      } else {
        fail(TranslationError::missing_key);
      }
    }

    void argument(const Argument& value,
                  std::span<const std::string_view> modifiers,
                  std::string_view locale, std::string& output,
                  std::size_t depth) {
      if (modifiers.empty()) {
        if (std::holds_alternative<net::TranslationEntity>(value)) {
          fail(TranslationError::invalid_argument);
        } else {
          append(output, escape_argument(plain_argument(value)));
        }
        return;
      }

      const auto modifier = modifiers.front();
      if (const auto* entity = std::get_if<net::TranslationEntity>(&value)) {
        if (modifiers.size() != 1) {
          fail(TranslationError::invalid_argument);
          return;
        }
        std::string_view key;
        if (modifier == "base") {
          key = entity->kind == net::TranslationEntity::Kind::mob
                    ? mob_key(entity->type) : petal_key(entity->type);
          if (key.empty()) key = "none";
        } else if (modifier == "rarity") {
          key = rarity_key(entity->rarity);
          if (key.empty()) key = "?";
        }
        if (key.empty()) {
          fail(TranslationError::invalid_argument);
          return;
        }
        append(output, key);
        return;
      }
      if (const auto* text = std::get_if<std::string>(&value)) {
        if (modifier == "raw") append(output, *text);
        else {
          fail(TranslationError::invalid_argument);
        }
        return;
      }

      const auto numeric = numeric_value(value);
      if (!numeric) {
        fail(TranslationError::invalid_argument);
        return;
      }
      if (modifiers.size() > 2 ||
          (modifiers.size() == 2 && modifier != "time" &&
           modifier != "tooltipTime")) {
        fail(TranslationError::invalid_argument);
        return;
      }
      if (modifier == "short") {
        grouped(*numeric, locale, output, depth);
      } else if (modifier == "tooltip") {
        if (!context_.alt_pressed && *numeric >= 1000.0) {
          grouped(*numeric, locale, output, depth);
        } else {
          append(output, format_locale_tooltip_quantity(*numeric));
        }
      } else if (modifier == "perc") {
        append(output, context_.alt_pressed
                           ? format_locale_tooltip_quantity(*numeric * 100.0)
                           : format_locale_number(*numeric,
                                                  LocaleNumberStyle::percentage));
      } else if (modifier == "1orN") {
        append(output, *numeric == 1.0 ? "1" : "N");
      } else if (modifier == "lastDigit" || modifier == "secondToLastDigit") {
        auto digit = digit_integer(*numeric);
        digit = modifier == "lastDigit" ? digit % 10 : (digit % 100) / 10;
        append(output, std::to_string(digit < 0 ? -digit : digit));
      } else if (modifier == "time" || modifier == "tooltipTime") {
        time(*numeric, modifier == "tooltipTime", modifiers, locale, output, depth);
      } else {
        if (const auto precision = signed_integer_prefix(modifier)) {
          append(output, std::holds_alternative<double>(value)
                             ? format_locale_fixed(*numeric, *precision)
                             : plain_argument(value));
        }
        fail(TranslationError::invalid_argument);
      }
    }

    void function(std::string_view expression, Arguments,
                  std::string_view, std::string& output, std::size_t) {
      const auto parts = split(expression, ':');
      const auto name = parts.front();
      if (name == "input" && parts.size() == 1) {
        append(output, context_.touch_input ? "Touch" : "Mouse");
        return;
      }
      if (name == "zws") {
        // The client uses this marker to keep adjacent inline labels
        // separated without introducing visible whitespace.
        append(output, "\xE2\x80\x8B");
        return;
      }
      if (name == "cmp" || name == "math") {
        if (parts.size() != 4) {
          fail(TranslationError::invalid_argument);
          return;
        }
        const auto left = parse_number(parts[1]);
        const auto right = parse_number(parts[3]);
        if (!left || !right) {
          fail(TranslationError::invalid_argument);
          return;
        }
        const auto operation = parts[2];
        if (name == "cmp") {
          bool value{};
          if (operation == "<") value = *left < *right;
          else if (operation == "<=") value = *left <= *right;
          else if (operation == ">") value = *left > *right;
          else if (operation == ">=") value = *left >= *right;
          else if (operation == "==") value = *left == *right;
          else if (operation == "!=") value = *left != *right;
          else if (operation == "%%") value = std::fmod(*left, *right) == 0.0;
          else {
            fail(TranslationError::invalid_operation);
            return;
          }
          append(output, value ? "1" : "0");
        } else {
          double value{};
          if (operation == "%") value = std::fmod(*left, *right);
          else if (operation == "+") value = *left + *right;
          else if (operation == "-") value = *left - *right;
          else if (operation == "*") value = *left * *right;
          else if (operation == "/") value = *left / *right;
          else {
            fail(TranslationError::invalid_operation);
            return;
          }
          append(output, format_locale_number(value, LocaleNumberStyle::plain));
        }
        return;
      }
      if (name == "choose") {
        if (parts.size() < 4) {
          fail(TranslationError::invalid_argument);
          return;
        }
        const auto value = parse_number(parts[1]);
        const auto radix = parse_number(parts[2]);
        if (!value || !radix) {
          fail(TranslationError::invalid_argument);
          return;
        }
        auto remaining = *value;
        std::size_t index = 3;
        while (!(remaining < *radix) && index + 1 < parts.size()) {
          remaining /= *radix;
          ++index;
        }
        append(output, parts[index]);
        return;
      }
      if (name == "rand") {
        if (parts.size() != 3 || !context_.random_integer) {
          fail(TranslationError::invalid_argument);
          return;
        }
        const auto first = signed_integer_prefix(parts[1]);
        const auto last = signed_integer_prefix(parts[2]);
        if (!first || !last) {
          fail(TranslationError::invalid_argument);
          return;
        }
        append(output, std::to_string(context_.random_integer(
                           context_.random_context, *first, *last)));
        return;
      }
      fail(TranslationError::unknown_function);
    }

    const State& state_;
    const TranslationContext& context_;
    TranslationResult result_;
    std::size_t steps_{};
  };
};

LocalizationCatalog::LocalizationCatalog() : state_(std::make_unique<State>()) {}
LocalizationCatalog::~LocalizationCatalog() = default;
LocalizationCatalog::LocalizationCatalog(LocalizationCatalog&&) noexcept = default;
LocalizationCatalog& LocalizationCatalog::operator=(LocalizationCatalog&&) noexcept = default;

void LocalizationCatalog::reset() { *state_ = State{}; }

LocaleLoadReport LocalizationCatalog::load_resources(
    std::span<const LocaleResource> source) {
  LocaleLoadReport report;
  for (const auto& resource : source) {
    if (resource.locale.empty()) {
      add_report(report, load(resource.locale, resource.name, resource.text));
    }
  }
  for (const auto& resource : source) {
    if (!resource.locale.empty()) {
      add_report(report, load(resource.locale, resource.name, resource.text));
    }
  }
  return report;
}

LocaleLoadReport LocalizationCatalog::load(std::string_view locale,
                                         std::string_view name,
                                         std::string_view text) {
  LocaleLoadReport report;
  if (name == "changelog.txt") {
    ++report.skipped;
    return report;
  }
  locale = canonical_locale(locale);
  auto& dictionary = locale.empty() ? state_->base
                                   : state_->locales[std::string(locale)];
  while (!text.empty()) {
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    if (end == std::string_view::npos) text = {};
    else text.remove_prefix(end + 1);
    while (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    const auto nonblank = trim(line);
    if (nonblank.empty() || nonblank.front() == '#') {
      ++report.skipped;
      continue;
    }
    const auto separator = line.find('=');
    if (separator == std::string_view::npos) {
      ++report.invalid;
      continue;
    }
    const auto key = trim(line.substr(0, separator));
    if (key.empty()) {
      ++report.invalid;
      continue;
    }
    auto compiled = TemplateParser(line.substr(separator + 1)).parse();
    if (compiled.invalid) {
      ++report.invalid;
      continue;
    }
    dictionary.insert_or_assign(std::string(key), std::move(compiled));
    ++report.loaded;
  }
  return report;
}

bool LocalizationCatalog::select_locale(std::string_view locale) {
  locale = canonical_locale(locale);
  if (state_->locales.find(locale) == state_->locales.end()) return false;
  state_->selected = locale;
  return true;
}

std::string_view LocalizationCatalog::locale() const noexcept {
  return state_->selected;
}

std::size_t LocalizationCatalog::key_count(std::string_view locale) const noexcept {
  locale = canonical_locale(locale);
  auto count = state_->base.size();
  const auto language = state_->locales.find(locale);
  if (language == state_->locales.end()) return count;
  for (const auto& [key, value] : language->second) {
    if (state_->base.find(key) == state_->base.end()) ++count;
  }
  return count;
}

bool LocalizationCatalog::contains(std::string_view key, bool english) const noexcept {
  return state_->find(key, english ? kEnglish : std::string_view(state_->selected)) ||
         (!english && state_->find(key, kEnglish));
}

TranslationResult LocalizationCatalog::translate(
    std::string_view key, Arguments arguments,
    const TranslationContext& context) const {
  return State::Renderer(*state_, context).translate(key, arguments);
}

TranslationResult LocalizationCatalog::format(
    std::string_view text, Arguments arguments,
    const TranslationContext& context) const {
  return State::Renderer(*state_, context).format(TemplateParser(text).parse(),
                                                arguments);
}

}  // namespace florr::client::core
