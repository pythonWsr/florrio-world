#pragma once

namespace florr::client::host {

void reset_localization_runtime();
void reset_localized_arguments_runtime();
void reset_web_cache_runtime() noexcept;
void reset_world_state_runtime() noexcept;

}  // namespace florr::client::host
