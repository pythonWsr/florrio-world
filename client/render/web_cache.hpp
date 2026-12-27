#pragma once

#include <array>
#include <cstdint>

namespace florr::client::render {

struct WebCacheSelection {
  std::uint32_t drawable;
  std::uint32_t created;
  std::uint32_t surface;
  std::uint32_t width;
  std::uint32_t height;
  float scale;
  float source_width;
  float source_height;
};

class WebCache {
 public:
  const WebCacheSelection& select(float scale, std::uint32_t color, bool grayscale) noexcept;
  void reset() noexcept;
  void invalidate(std::uint32_t surface) noexcept;

 private:
  struct Entry {
    std::uint32_t surface;
    std::uint32_t size;
    float scale;
    bool grayscale;
    bool valid;
  };
  struct Entries {
    Entry* data{};
    std::uint32_t count{};
    std::uint32_t capacity{};
  };
  std::array<Entries, 3> entries_{};
  std::uint32_t next_surface_{1};
  WebCacheSelection selection_{};
};

}  // namespace florr::client::render
