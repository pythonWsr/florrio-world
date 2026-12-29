cmake_minimum_required(VERSION 3.24)
project(florr_client LANGUAGES CXX)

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
    browser/home_background.cpp
    browser/home_nickname_prompt.cpp
    browser/home_passkey_prompt.cpp
    browser/home_ready_scene.cpp
    browser/home_scene.cpp
    browser/home_toolbar_renderer.cpp
    browser/login_icons.cpp
    browser/settings_preferences_host.cpp
    browser/title_scene.cpp
    core/byte_memory.cpp
    core/changelog.cpp
    core/content_keys.cpp
    core/account_authorization.cpp
    core/clock.cpp
    core/experience.cpp
    core/frame_lifecycle.cpp
    core/localization.cpp
    core/localization_data.cpp
    core/localization_format.cpp
    core/nickname_validation.cpp
    core/nickname_input.cpp
    core/passkey_authorization.cpp
    core/numeric_format.cpp
    core/scalar_animation.cpp
    core/string_registry.cpp
    host/home_browser.cpp
    input/keyboard.cpp
    input/rectangle.cpp
    input/registry.cpp
    net/packet_writer.cpp
    net/packet_reader.cpp
    net/home_session.cpp
    net/home_transport.cpp
    net/home_profile.cpp
    net/home_world.cpp
    net/localized_arguments.cpp
    net/settings_profile.cpp
    net/identity_operation.cpp
    net/nickname_request.cpp
    net/passkey_request.cpp
    net/world_transform_decode.cpp
    net/world_view_decode.cpp
    render/canvas_commands.cpp
    render/text_measurement.cpp
    render/vector_icon_cache.cpp
    render/vector_icon_path.cpp
    render/vector_icon_renderer.cpp
    ui/button.cpp
    ui/biome_choice_grid.cpp
    ui/changelog_page.cpp
    ui/checkbox.cpp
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
    ui/login_icon_paths.cpp
    ui/ready_icon_paths.cpp
    ui/navigation.cpp
    ui/nickname_submission.cpp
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
    ui/viewport.cpp
    ui/wrapped_text.cpp)
else()
  file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS
    core/*.cpp host/*.cpp net/*.cpp world/*.cpp input/*.cpp ui/*.cpp render/*.cpp)
  list(REMOVE_ITEM CLIENT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/host/home_browser.cpp")
endif()
add_executable(client ${CLIENT_SOURCES})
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
  target_compile_definitions(client PRIVATE
    CLIENT_CLEAN_BROWSER_RUNTIME=1 EMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0)
  target_link_options(client PRIVATE
    -fno-rtti
    --bind
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node
    "-sINCOMING_MODULE_JS_API=['wasmBinary','locateFile','onRuntimeInitialized','print','printErr','canvas']")
  set_target_properties(client PROPERTIES OUTPUT_NAME "client" SUFFIX ".mjs")
  configure_file(browser/index.html index.html COPYONLY)
  configure_file(browser/home_runner.mjs home_runner.mjs COPYONLY)
  configure_file(host/home_canvas_runtime.mjs home_canvas_runtime.mjs COPYONLY)
  configure_file(host/home_text_runtime.mjs home_text_runtime.mjs COPYONLY)
  configure_file(host/home_io_runtime.mjs home_io_runtime.mjs COPYONLY)
  configure_file(host/home_nickname_input_runtime.mjs home_nickname_input_runtime.mjs COPYONLY)
  configure_file(host/home_passkey_runtime.mjs home_passkey_runtime.mjs COPYONLY)
  configure_file(host/home_settings_preferences_runtime.mjs home_settings_preferences_runtime.mjs COPYONLY)
  configure_file(assets/fonts/Ubuntu-B.ttf assets/fonts/Ubuntu-B.ttf COPYONLY)
  configure_file(assets/fonts/ubuntu-LICENCE.txt assets/fonts/ubuntu-LICENCE.txt COPYONLY)
  configure_file(assets/icons/favicon-16x16.png assets/icons/favicon-16x16.png COPYONLY)
  configure_file(assets/icons/favicon-32x32.png assets/icons/favicon-32x32.png COPYONLY)
  configure_file(assets/icons/apple-touch-icon.png assets/icons/apple-touch-icon.png COPYONLY)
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
