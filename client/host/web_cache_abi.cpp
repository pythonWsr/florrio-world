#include "host/semantic_runtime.hpp"
#include "render/web_cache.hpp"

namespace {
florr::client::render::WebCache cache;
}

namespace florr::client::host {

void reset_web_cache_runtime() noexcept { cache.reset(); }

}  // namespace florr::client::host

extern "C" {

__attribute__((export_name("web_cache_select")))
const florr::client::render::WebCacheSelection* web_cache_select(
    float scale, std::uint32_t color, std::uint32_t grayscale) {
  return &cache.select(scale, color, grayscale != 0);
}

__attribute__((export_name("web_cache_reset")))
void web_cache_reset() { florr::client::host::reset_web_cache_runtime(); }

__attribute__((export_name("web_cache_invalidate")))
void web_cache_invalidate(std::uint32_t surface) { cache.invalidate(surface); }

}  // extern "C"
