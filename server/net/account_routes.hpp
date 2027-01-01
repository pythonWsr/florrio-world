#pragma once

#include "net/http.hpp"
#include "net/registration_guard.hpp"

namespace florr::world {
class WorldCatalog;
}

namespace florr::app {
class Sessions;
}

namespace florr::net {

[[nodiscard]] bool is_account_route(std::string_view target);
[[nodiscard]] AccountResponse handle_account_request(
    std::string_view method, std::string_view target, std::string_view content_type,
    std::string_view body, store::Guests& guests, RegistrationGuard& registration,
    const world::WorldCatalog* catalog = nullptr, std::string_view client_ip = {},
    bool app_admin = false);
[[nodiscard]] AccountResponse handle_chat_preferences_request(std::string_view method,
                                                              std::string_view authorization,
                                                              std::string_view content_type,
                                                              std::string_view body,
                                                              store::Guests& guests,
                                                              app::Sessions& sessions);
[[nodiscard]] AccountResponse handle_guild_ui_request(std::string_view method,
                                                      std::string_view authorization,
                                                      std::string_view content_type,
                                                      std::string_view body,
                                                      store::Guests& guests,
                                                      app::Sessions& sessions);
[[nodiscard]] AccountResponse handle_preferences_request(std::string_view method,
                                                         std::string_view authorization,
                                                         std::string_view content_type,
                                                         std::string_view body,
                                                         store::Guests& guests,
                                                         app::Sessions& sessions);
[[nodiscard]] AccountResponse handle_talent_presets_request(std::string_view method,
                                                            std::string_view authorization,
                                                            std::string_view content_type,
                                                            std::string_view body,
                                                            store::Guests& guests,
                                                            app::Sessions& sessions);

}  // namespace florr::net
