#include "net/account_routes.hpp"

#include "app/session.hpp"
#include "core/json.hpp"
#include "world/world_catalog.hpp"

namespace florr::net {

bool is_account_route(std::string_view target) {
  const auto path = route_path(target);
  return path == "/world/accounts/register" || path == "/world/accounts/token" ||
         path == "/world/accounts/reset-password" || path == "/world/accounts/verify" ||
         path == "/world/accounts/policy" || path == "/world/accounts/captcha";
}

AccountResponse handle_account_request(std::string_view method, std::string_view target,
                                       std::string_view content_type, std::string_view body,
                                       store::Guests& guests, RegistrationGuard& guard,
                                       const world::WorldCatalog* catalog,
                                       std::string_view client_ip, bool app_admin) {
  if (!is_account_route(target)) {
    return error(404, "unknown-route");
  }
  if (route_path(target) == "/world/accounts/captcha") {
    return method == "GET" ? guard.challenge() : error(405, "method-not-allowed");
  }
  if (route_path(target) == "/world/accounts/policy") {
    if (method != "GET") {
      return error(405, "method-not-allowed");
    }
    const auto settings = guests.cached_world_settings().value;
    return {200, std::string("{\"allowGuests\":") +
                     (settings->allow_guests ? "true" : "false") +
                     ",\"levelCap\":" + std::to_string(guests.progression().level_cap) +
                     ",\"tpMultiplier\":" + std::to_string(guests.progression().tp_multiplier) +
                     ",\"cancelMarkConfinement\":" +
                     (settings->cancel_mark_confinement ? "true" : "false") +
                     ",\"crownSummonRarity\":" +
                     std::to_string(settings->gameplay_tuning.crown_summon_rarity) +
                     (catalog ? ",\"catalog\":" + catalog->json() : "") + "}"};
  }
  if (method != "POST") {
    return error(405, "method-not-allowed");
  }
  if (auto failure = validate_json_body(body, content_type, 4096)) {
    return *failure;
  }
  core::JsonValue input;
  try {
    input = core::parse_json(body);
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (!input.is_object()) {
    return error(400, "invalid-request");
  }
  if (route_path(target) == "/world/accounts/verify") {
    const auto* token = input.find("token");
    if (!token || !token->is_string()) {
      return error(400, "invalid-request");
    }
    if (!client_ip.empty()) {
      if (auto blocked = guard.check_login_allowed(client_ip, {})) return *blocked;
    }
    if (!guests.account_for_token(token->as_string()).empty()) {
      return AccountResponse{204, {}};
    }
    if (!client_ip.empty()) guard.record_login_failure(client_ip, {});
    return error(401, "invalid-token");
  }
  const auto* name = input.find("username");
  const auto* password = input.find("password");
  if (!password || !password->is_string() || (name && !name->is_string())) {
    return error(400, "invalid-request");
  }
  const bool registration = route_path(target) == "/world/accounts/register";
  store::AccountResult account;
  if (route_path(target) == "/world/accounts/reset-password") {
    const auto* token = input.find("token");
    if (!token || !token->is_string()) {
      return error(400, "invalid-request");
    }
    if (!client_ip.empty()) {
      if (auto blocked = guard.check_login_allowed(client_ip, {})) return *blocked;
    }
    const auto resolved = guests.account_for_token(token->as_string());
    if (!resolved.empty() && is_account_banned(resolved, guests)) {
      return error(403, "account-banned");
    }
    account = guests.reset_password(token->as_string(), password->as_string(),
                                    name ? name->as_string() : "");
    if (!account.success && account.error == "invalid-token" && !client_ip.empty()) {
      guard.record_login_failure(client_ip, {});
    }
  } else {
    if (!name) {
      return error(400, "invalid-request");
    }
    if (registration) {
      const auto* id = input.find("captchaId");
      const auto* answer = input.find("captchaAnswer");
      if (!id || !answer || !id->is_string() || !answer->is_string())
        return error(400, "captcha-required");
      if (auto failure = guard.consume(id->as_string(), answer->as_string()))
        return *failure;
      account = guests.register_account(name->as_string(), password->as_string(), app_admin);
    } else {
      if (auto blocked = guard.check_login_allowed(client_ip, name->as_string())) {
        return *blocked;
      }
      account = guests.account_token(name->as_string(), password->as_string());
      if (account.success) {
        guard.record_login_success(client_ip, name->as_string());
      } else if (account.error == "invalid-credentials") {
        guard.record_login_failure(client_ip, name->as_string());
      }
    }
  }
  if (!account.success) {
    const bool unauthorized =
        account.error == "invalid-credentials" || account.error == "invalid-token";
    return error(account.error == "name-taken" ? 409 : unauthorized ? 401 : 400, account.error);
  }
  // Both stored fields use the game's ASCII name alphabet or hexadecimal tokens.
  return {registration ? 201U : 200U, "{\"username\":\"" + account.name + "\",\"token\":\"" +
                                          account.token + "\",\"url\":\"/?token=" + account.token +
                                          "\"}"};
}

AccountResponse handle_chat_preferences_request(std::string_view method,
                                                std::string_view authorization,
                                                std::string_view content_type,
                                                std::string_view body, store::Guests& guests,
                                                app::Sessions& sessions) {
  if (method != "GET" && method != "POST") {
    return error(405, "method-not-allowed");
  }
  const auto account = authenticated_account(authorization, guests);
  if (account.empty()) {
    return error(401, "invalid-token");
  }
  if (method == "GET") {
    const auto settings = guests.social_settings(account);
    return {200, std::string("{\"superCraft\":") +
                     (settings.super_craft_chat ? "true}" : "false}")};
  }
  if (is_account_banned(account, guests, sessions.unix_seconds())) {
    return error(403, "account-banned");
  }
  if (auto failure = validate_json_body(body, content_type, 256)) {
    return *failure;
  }
  core::JsonValue input;
  try {
    input = core::parse_json(body);
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (!input.is_object() || input.size() != 1) {
    return error(400, "invalid-request");
  }
  const auto* enabled = input.find("superCraft");
  if (!enabled || !enabled->is_boolean()) {
    return error(400, "invalid-request");
  }
  if (!sessions.set_super_craft_chat(account, enabled->as_bool())) {
    return error(401, "invalid-token");
  }
  return {200, std::string("{\"superCraft\":") + (enabled->as_bool() ? "true}" : "false}")};
}

namespace {
std::string guild_ui_json(const app::Sessions::GuildUiState& ui) {
  auto append_strings = [](std::string& out, const std::vector<std::string>& list) {
    out += '[';
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out += ',';
      out += core::quote_json(list[i]);
    }
    out += ']';
  };
  std::string out = std::string("{\"inGuild\":") + (ui.in_guild ? "true" : "false") +
                    ",\"name\":" + core::quote_json(ui.name) +
                    ",\"tag\":" + core::quote_json(ui.tag) +
                    ",\"leaderName\":" + core::quote_json(ui.leader_name) +
                    ",\"parentGuildName\":" + core::quote_json(ui.parent_guild_name) +
                    ",\"parentGuildTag\":" + core::quote_json(ui.parent_guild_tag) +
                    ",\"totalMembers\":" + std::to_string(ui.total_members) +
                    ",\"ownMembers\":" + std::to_string(ui.own_members) +
                    ",\"maxMembers\":" + std::to_string(ui.max_members) +
                    ",\"page\":" + std::to_string(ui.page) +
                    ",\"pageCount\":" + std::to_string(ui.page_count) +
                    ",\"pageSize\":" + std::to_string(ui.page_size) +
                    ",\"officerCount\":" + std::to_string(ui.officer_count) +
                    ",\"maxOfficers\":" + std::to_string(ui.max_officers) +
                    ",\"isLeader\":" + (ui.is_leader ? "true" : "false") +
                    ",\"isOfficer\":" + (ui.is_officer ? "true" : "false") +
                    ",\"subGuildNames\":";
  append_strings(out, ui.sub_guild_names);
  out += ",\"leaderNames\":";
  append_strings(out, ui.leader_names);
  out += ",\"officerNames\":";
  append_strings(out, ui.officer_names);
  out += ",\"memberNames\":";
  append_strings(out, ui.member_names);
  out += ",\"memberRawNames\":";
  append_strings(out, ui.member_raw_names);
  out += '}';
  return out;
}

std::string preferences_json(const store::PlayerUiPreferences& prefs) {
  return std::string("{\"autoSwitchTalents\":") + (prefs.auto_switch_talents ? "true" : "false") +
         ",\"hideLowRarityDrops\":" + (prefs.hide_low_rarity_drops ? "true" : "false") + "}";
}

std::string talent_presets_json(const app::Sessions::TalentPresetsState& state) {
  constexpr std::uint32_t kMaxTalentPresetSlots = 20;
  std::string out = "{\"activeSlot\":" + std::to_string(state.active_slot) + ",\"slots\":[";
  for (std::uint32_t slot = 0; slot < kMaxTalentPresetSlots; ++slot) {
    if (slot > 0) out += ',';
    const store::TalentPreset* found = nullptr;
    for (const auto& preset : state.presets) {
      if (preset.slot == slot) {
        found = &preset;
        break;
      }
    }
    out += "{\"slot\":" + std::to_string(slot) + ",\"saved\":" + (found ? "true" : "false") +
           ",\"count\":" + std::to_string(found ? found->talents.size() : std::size_t{}) +
           ",\"talents\":[";
    if (found) {
      bool first = true;
      for (const auto id : found->talents) {
        if (!first) out += ',';
        first = false;
        out += std::to_string(id);
      }
    }
    out += "]}";
  }
  out += "]}";
  return out;
}
}  // namespace

AccountResponse handle_guild_ui_request(std::string_view method, std::string_view authorization,
                                        std::string_view content_type, std::string_view body,
                                        store::Guests& guests, app::Sessions& sessions) {
  if (method != "GET" && method != "POST") {
    return error(405, "method-not-allowed");
  }
  const auto account = authenticated_account(authorization, guests);
  if (account.empty()) {
    return error(401, "invalid-token");
  }
  if (method == "GET") {
    return {200, guild_ui_json(sessions.guild_ui_state(account))};
  }
  if (is_account_banned(account, guests, sessions.unix_seconds())) {
    return error(403, "account-banned");
  }
  if (auto failure = validate_json_body(body, content_type, 512)) {
    return *failure;
  }
  core::JsonValue input;
  try {
    input = core::parse_json(body);
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (!input.is_object()) {
    return error(400, "invalid-request");
  }
  if (const auto* action = input.find("action")) {
    if (!action->is_string()) {
      return error(400, "invalid-request");
    }
    const auto& action_name = action->as_string();
    if (action_name == "set-officer") {
      if (input.size() != 3) return error(400, "invalid-request");
      const auto* name = input.find("name");
      const auto* officer = input.find("officer");
      if (!name || !name->is_string() || name->as_string().empty() || !officer ||
          !officer->is_boolean()) {
        return error(400, "invalid-request");
      }
      const auto result =
          sessions.set_guild_officer_by_name(account, name->as_string(), officer->as_bool());
      if (!result.ok) {
        return error(result.status, result.error);
      }
      return {200, guild_ui_json(result.state)};
    }
    if (action_name == "leave") {
      if (input.size() != 1) return error(400, "invalid-request");
      const auto result = sessions.leave_guild_ui(account);
      if (!result.ok) {
        return error(result.status, result.error);
      }
      return {200, guild_ui_json(result.state)};
    }
    if (action_name == "command") {
      if (input.size() != 2) return error(400, "invalid-request");
      const auto* command = input.find("command");
      if (!command || !command->is_string() || command->as_string().empty()) {
        return error(400, "invalid-request");
      }
      const auto result = sessions.execute_guild_command(account, command->as_string());
      if (!result.ok) {
        return error(result.status, result.error);
      }
      return {200, guild_ui_json(result.state)};
    }
    return error(400, "invalid-request");
  }
  if (input.size() != 1) {
    return error(400, "invalid-request");
  }
  const auto* page = input.find("page");
  if (!page || !page->is_number()) {
    return error(400, "invalid-request");
  }
  std::int64_t value{};
  try {
    value = page->as_integer();
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (value < 0 || value > 100) {
    return error(400, "invalid-request");
  }
  return {200, guild_ui_json(sessions.set_guild_page(account, static_cast<std::size_t>(value)))};
}

AccountResponse handle_preferences_request(std::string_view method, std::string_view authorization,
                                           std::string_view content_type, std::string_view body,
                                           store::Guests& guests, app::Sessions& sessions) {
  if (method != "GET" && method != "POST") {
    return error(405, "method-not-allowed");
  }
  const auto account = authenticated_account(authorization, guests);
  if (account.empty()) {
    return error(401, "invalid-token");
  }
  if (method == "GET") {
    return {200, preferences_json(sessions.ui_preferences(account))};
  }
  if (is_account_banned(account, guests, sessions.unix_seconds())) {
    return error(403, "account-banned");
  }
  if (auto failure = validate_json_body(body, content_type, 512)) {
    return *failure;
  }
  core::JsonValue input;
  try {
    input = core::parse_json(body);
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (!input.is_object() || input.size() == 0 || input.size() > 3) {
    return error(400, "invalid-request");
  }
  std::optional<bool> auto_switch;
  std::optional<bool> hide_drops;
  std::optional<std::string> language;
  for (const auto& [key, val] : input.members()) {
    if (key == "autoSwitchTalents") {
      if (!val.is_boolean()) return error(400, "invalid-request");
      auto_switch = val.as_bool();
    } else if (key == "hideLowRarityDrops") {
      if (!val.is_boolean()) return error(400, "invalid-request");
      hide_drops = val.as_bool();
    } else if (key == "language") {
      if (!val.is_string() || val.as_string().empty() || val.as_string().size() > 32) {
        return error(400, "invalid-request");
      }
      language = val.as_string();
    } else {
      return error(400, "invalid-request");
    }
  }
  if (!auto_switch && !hide_drops && !language) {
    return error(400, "invalid-request");
  }
  if ((auto_switch || hide_drops) &&
      !sessions.set_ui_preferences(account, auto_switch, hide_drops)) {
    return error(401, "invalid-token");
  }
  if (language) {
    sessions.set_session_language(account, *language);
  }
  return {200, preferences_json(sessions.ui_preferences(account))};
}

AccountResponse handle_talent_presets_request(std::string_view method,
                                              std::string_view authorization,
                                              std::string_view content_type, std::string_view body,
                                              store::Guests& guests, app::Sessions& sessions) {
  if (method != "GET" && method != "POST") {
    return error(405, "method-not-allowed");
  }
  const auto account = authenticated_account(authorization, guests);
  if (account.empty()) {
    return error(401, "invalid-token");
  }
  if (method == "GET") {
    return {200, talent_presets_json(sessions.talent_presets_state(account))};
  }
  if (is_account_banned(account, guests, sessions.unix_seconds())) {
    return error(403, "account-banned");
  }
  if (auto failure = validate_json_body(body, content_type, 512)) {
    return *failure;
  }
  core::JsonValue input;
  try {
    input = core::parse_json(body);
  } catch (const core::JsonError&) {
    return error(400, "invalid-request");
  }
  if (!input.is_object() || (input.size() != 1 && input.size() != 2)) {
    return error(400, "invalid-request");
  }
  const auto* action = input.find("action");
  if (!action || !action->is_string()) {
    return error(400, "invalid-request");
  }
  const auto& act = action->as_string();
  if (act != "load" && act != "save" && act != "delete" && act != "save-current") {
    return error(400, "invalid-request");
  }
  std::int64_t slot_num{};
  if (act != "save-current") {
    const auto* slot = input.find("slot");
    if (!slot || !slot->is_number()) {
      return error(400, "invalid-request");
    }
    try {
      slot_num = slot->as_integer();
    } catch (const core::JsonError&) {
      return error(400, "invalid-request");
    }
    if (slot_num < 0 || slot_num >= 20) {
      return error(400, "invalid-request");
    }
  }
  const auto state =
      sessions.mutate_talent_preset(account, act, static_cast<std::uint32_t>(slot_num));
  if (!state.ok) {
    const unsigned status = state.error == "unknown-account" ? 401
                            : state.error == "preset-not-found" ? 404
                                                                : 409;
    return error(status, state.error.empty() ? "talent-preset-failed" : state.error);
  }
  return {200, talent_presets_json(state)};
}
}  // namespace florr::net
