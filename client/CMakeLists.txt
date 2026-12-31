cmake_minimum_required(VERSION 3.24)
project(florr_client LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
  message(FATAL_ERROR "Use the pinned Emscripten toolchain through tools/client/recovery/build.mjs")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CLIENT_CONFIGURATION "diagnostic" CACHE STRING "diagnostic or release")
if(NOT CLIENT_CONFIGURATION MATCHES "^(diagnostic|release)$")
  message(FATAL_ERROR "Unsupported CLIENT_CONFIGURATION")
endif()
set(CLIENT_RUNTIME "standalone" CACHE STRING "standalone or browser")
if(NOT CLIENT_RUNTIME MATCHES "^(standalone|browser)$")
  message(FATAL_ERROR "Unsupported CLIENT_RUNTIME")
endif()

if(CLIENT_RUNTIME STREQUAL "browser")
  set(CLIENT_SOURCES
    browser/changelog_revision.cpp
    browser/discovery_host.cpp
    browser/home_background.cpp
    browser/home_floating_petals.cpp
    browser/home_nickname_prompt.cpp
    browser/home_passkey_prompt.cpp
    browser/home_ready_scene.cpp
    browser/home_scene.cpp
    browser/home_toolbar_renderer.cpp
    browser/login_icons.cpp
    browser/local_storage_host.cpp
    browser/oauth2_host.cpp
    browser/settings_preferences_host.cpp
    browser/session_frame.cpp
    browser/session_world.cpp
    browser/snapshot_playback.cpp
    browser/title_scene.cpp
    core/byte_memory.cpp
    core/changelog.cpp
    core/changelog_read_state.cpp
    core/changelog_source.cpp
    core/content_keys.cpp
    core/account_authorization.cpp
    core/clock.cpp
    core/experience.cpp
    core/frame_lifecycle.cpp
    core/local_storage.cpp
    core/localization.cpp
    core/localization_data.cpp
    core/localization_format.cpp
    core/nickname_validation.cpp
    core/nickname_input.cpp
    core/oauth2_callback.cpp
    core/oauth2_provider.cpp
    core/oauth2_state.cpp
    core/passkey_authorization.cpp
    core/random.cpp
    core/numeric_format.cpp
    core/scalar_animation.cpp
    core/string_registry.cpp
    core/stored_account.cpp
    core/stored_account_startup.cpp
    core/text_normalization.cpp
    host/home_browser.cpp
    input/gameplay_input.cpp
    input/keyboard.cpp
    input/rectangle.cpp
    input/registry.cpp
    net/gameplay_input_command.cpp
    net/packet_writer.cpp
    net/packet_reader.cpp
    net/home_session.cpp
    net/home_account_token_ingress.cpp
    net/home_socket_open.cpp
    net/home_discovery.cpp
    net/home_transport.cpp
    net/home_profile.cpp
    net/home_world.cpp
    net/localized_arguments.cpp
    net/settings_profile.cpp
    net/stored_account_ingress.cpp
    net/identity_operation.cpp
    net/nickname_request.cpp
    net/oauth2_account_request.cpp
    net/oauth2_request.cpp
    net/passkey_request.cpp
    net/world_transform_decode.cpp
    net/world_view_decode.cpp
    render/canvas_commands.cpp
    render/close_icon.cpp
    render/text_measurement.cpp
    render/vector_icon_cache.cpp
    render/vector_icon_path.cpp
    render/vector_icon_renderer.cpp
    ui/button.cpp
    ui/account_content_layout.cpp
    ui/account_content_renderer.cpp
    ui/account_controls.cpp
    ui/account_header.cpp
    ui/account_page.cpp
    ui/account_panel.cpp
    ui/account_panel_layout.cpp
    ui/account_text.cpp
    ui/biome_choice_grid.cpp
    ui/changelog_page.cpp
    ui/checkbox.cpp
    ui/grouped_quantity.cpp
    ui/home_icon_paths.cpp
    ui/home_authorization_gates.cpp
    ui/home_title_stage.cpp
    ui/row_transition.cpp
    ui/home_root.cpp
    ui/home_ready.cpp
    ui/home_ready_activation.cpp
    ui/home_ready_layout.cpp
    ui/home_toolbar.cpp
    ui/home_toolbar_icons.cpp
    ui/home_toolbar_palette.cpp
    ui/home_toolbar_titles.cpp
    ui/inventory_owned_types.cpp
    ui/inventory_cell.cpp
    ui/inventory_content.cpp
    ui/inventory_rarity_layout.cpp
    ui/inventory_search.cpp
    ui/inventory_type_order.cpp
    ui/inventory_type_layout.cpp
    ui/inventory_used_quantities.cpp
    ui/login_icon_paths.cpp
    ui/ready_icon_paths.cpp
    ui/navigation.cpp
    ui/nickname_submission.cpp
    ui/petal_card.cpp
    ui/petal_card_background.cpp
    ui/petal_card_badge.cpp
    ui/petal_card_badge_renderer.cpp
    ui/petal_card_motion.cpp
    ui/petal_card_layer_owner.cpp
    ui/petal_card_quantity.cpp
    ui/petal_card_quantity_renderer.cpp
    ui/petal_card_title.cpp
    ui/petal_card_title_renderer.cpp
    ui/rarity_palette.cpp
    ui/rotated_text.cpp
    ui/settings.cpp
    ui/settings_chrome.cpp
    ui/settings_content.cpp
    ui/settings_credits.cpp
    ui/settings_credits_text_content.cpp
    ui/settings_credits_links.cpp
    ui/settings_browser_preferences.cpp
    ui/settings_dropdown.cpp
    ui/settings_local_record.cpp
    ui/settings_outer.cpp
    ui/settings_panel.cpp
    ui/settings_preferences.cpp
    ui/settings_scroll.cpp
    ui/settings_scroll_input.cpp
    ui/settings_scroll_layout.cpp
    ui/settings_scrollbars.cpp
    ui/settings_standard_content_renderer.cpp
    ui/settings_sync.cpp
    ui/settings_page.cpp
    ui/settings_translation_credits.cpp
    ui/text_document.cpp
    ui/tooltip_quantity.cpp
    ui/viewport.cpp
    ui/wrapped_text.cpp
    world/camera.cpp
    world/transform.cpp
    world/transform_owner.cpp
    world/map_resource.cpp
    world/camera_map_owner.cpp)
else()
  file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS
    core/*.cpp host/*.cpp net/*.cpp world/*.cpp input/*.cpp ui/*.cpp render/*.cpp)
  list(REMOVE_ITEM CLIENT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/host/home_browser.cpp")
endif()
add_library(client_utf8proc STATIC third_party/utf8proc/utf8proc.c)
set_target_properties(client_utf8proc PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_compile_definitions(client_utf8proc PUBLIC UTF8PROC_STATIC)
target_compile_options(client_utf8proc PRIVATE
  -O2 -Wall -Wextra -Werror
  "-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=/client"
  "-ffile-prefix-map=${CMAKE_CURRENT_BINARY_DIR}=/build")
add_executable(client ${CLIENT_SOURCES})
target_link_libraries(client PRIVATE client_utf8proc)
target_include_directories(client PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(client PRIVATE
  -Wall -Wextra -Werror -fno-exceptions -fno-rtti -fno-fast-math
  -Wno-unused-parameter
  -ffp-contract=off -fno-associative-math -fno-finite-math-only
  "-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=/client"
  "-ffile-prefix-map=${CMAKE_CURRENT_BINARY_DIR}=/build"
  -fdebug-compilation-dir=/client)
target_link_options(client PRIVATE
  --no-entry -sFILESYSTEM=0 -sSUPPORT_LONGJMP=0
  -sINITIAL_MEMORY=268435456 -sALLOW_MEMORY_GROWTH=0
  -sSTACK_SIZE=1048576 -sMALLOC=dlmalloc -sERROR_ON_UNDEFINED_SYMBOLS=1
  -Wl,--trace)
if(CLIENT_RUNTIME STREQUAL "browser")
  find_program(CLIENT_NODE_EXECUTABLE NAMES node REQUIRED)
  set(CLIENT_BROWSER_HOST_SOURCES
    browser/home_runner.mjs
    host/home_canvas_runtime.mjs
    host/home_text_runtime.mjs
    host/home_io_runtime.mjs
    host/discovery_runtime.mjs
    host/home_nickname_input_runtime.mjs
    host/home_passkey_runtime.mjs
    host/oauth2_browser_effects.mjs
    host/home_settings_preferences_runtime.mjs)
  list(APPEND CLIENT_BROWSER_HOST_SOURCES host/home_assets_runtime.mjs)
  set(CLIENT_BROWSER_RESOURCE_SOURCES
    assets/fonts/Ubuntu-B.ttf
    assets/fonts/ubuntu-LICENCE.txt
    assets/icons/favicon-16x16.png
    assets/icons/favicon-32x32.png
    assets/icons/apple-touch-icon.png
    third_party/utf8proc/LICENSE.md)
  set(CLIENT_BROWSER_BUNDLER
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/client/recovery/bundle-browser-host.mjs")
  set(CLIENT_BROWSER_HOST_BUNDLE "${CMAKE_CURRENT_BINARY_DIR}/browser_hosts.js")
  add_custom_command(OUTPUT "${CLIENT_BROWSER_HOST_BUNDLE}"
    COMMAND "${CLIENT_NODE_EXECUTABLE}" "${CLIENT_BROWSER_BUNDLER}"
      "${CMAKE_CURRENT_SOURCE_DIR}" "${CLIENT_BROWSER_HOST_BUNDLE}"
    DEPENDS ${CLIENT_BROWSER_HOST_SOURCES} ${CLIENT_BROWSER_RESOURCE_SOURCES}
      "${CLIENT_BROWSER_BUNDLER}"
    VERBATIM)
  add_custom_target(client_browser_hosts DEPENDS "${CLIENT_BROWSER_HOST_BUNDLE}")
  add_dependencies(client client_browser_hosts)
  set_property(TARGET client APPEND PROPERTY LINK_DEPENDS "${CLIENT_BROWSER_HOST_BUNDLE}")
  target_compile_definitions(client PRIVATE
    CLIENT_CLEAN_BROWSER_RUNTIME=1 EMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0)
  target_link_options(client PRIVATE
    -fno-rtti
    --bind
    -sTEXTDECODER=1
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node -sEXPORT_NAME=createFlorrRuntime
    "--extern-post-js=${CLIENT_BROWSER_HOST_BUNDLE}"
    "-sINCOMING_MODULE_JS_API=['wasmBinary','locateFile','onRuntimeInitialized','print','printErr','canvas']")
  set_target_properties(client PROPERTIES OUTPUT_NAME "client" SUFFIX ".mjs")
  configure_file(browser/index.html index.html COPYONLY)
else()
  target_link_options(client PRIVATE
    -sSTANDALONE_WASM=1 -Wl,--export-memory=Nf -Wl,--export-table)
  set_target_properties(client PROPERTIES OUTPUT_NAME "client" SUFFIX ".wasm")
endif()
if(CLIENT_CONFIGURATION STREQUAL "diagnostic")
  target_compile_definitions(client PRIVATE CLIENT_DIAGNOSTIC=1)
  target_compile_options(client PRIVATE -O0 -g)
  target_link_options(client PRIVATE -O0 -g)
else()
  target_compile_options(client PRIVATE -O3)
  target_link_options(client PRIVATE -O3)
endif()
