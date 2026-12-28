#pragma once

#include "render/native_path.hpp"

#include <cstdint>

extern "C" {

const std::uint32_t* native_path_stroke_round(
    const florr::client::render::NativePoint* points, std::uint32_t point_count,
    const std::uint8_t* verbs, std::uint32_t verb_count, float width);

const std::uint32_t* native_path_stroke_round_flattened(
    const florr::client::render::NativePoint* points, std::uint32_t point_count,
    const std::uint8_t* verbs, std::uint32_t verb_count, float width);

}
