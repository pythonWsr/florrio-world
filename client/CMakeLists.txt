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

file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS core/*.cpp host/*.cpp net/*.cpp world/*.cpp input/*.cpp ui/*.cpp render/*.cpp)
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
  --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sSUPPORT_LONGJMP=0
  -sINITIAL_MEMORY=268435456 -sALLOW_MEMORY_GROWTH=0
  -sSTACK_SIZE=1048576 -sMALLOC=dlmalloc -sERROR_ON_UNDEFINED_SYMBOLS=1
  -Wl,--export-memory=Nf -Wl,--export-table -Wl,--trace)
if(CLIENT_CONFIGURATION STREQUAL "diagnostic")
  target_compile_definitions(client PRIVATE CLIENT_DIAGNOSTIC=1)
  target_compile_options(client PRIVATE -O0 -g)
  target_link_options(client PRIVATE -O0 -g)
else()
  target_compile_options(client PRIVATE -O3)
  target_link_options(client PRIVATE -O3)
endif()
set_target_properties(client PROPERTIES OUTPUT_NAME "client" SUFFIX ".wasm")
