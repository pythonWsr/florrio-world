#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace florr::client::render {

template <class T>
class PathBuffer {
 public:
  PathBuffer() = default;
  PathBuffer(const PathBuffer&) = delete;
  PathBuffer& operator=(const PathBuffer&) = delete;
  PathBuffer(PathBuffer&& other) noexcept { swap(other); }
  PathBuffer& operator=(PathBuffer&& other) noexcept {
    if (this != &other) { std::free(data_); data_ = nullptr; size_ = capacity_ = 0; swap(other); }
    return *this;
  }
  ~PathBuffer() { std::free(data_); }

  void append(T value) noexcept {
    if (size_ == capacity_) {
      const auto next = capacity_ ? capacity_ * 2 : 32;
      if (next < capacity_ || next > 1'048'576 || next > SIZE_MAX / sizeof(T)) __builtin_trap();
      auto* allocation = static_cast<T*>(std::realloc(data_, next * sizeof(T)));
      if (!allocation) __builtin_trap();
      data_ = allocation;
      capacity_ = next;
    }
    data_[size_++] = value;
  }
  T& operator[](std::size_t index) noexcept { return data_[index]; }
  const T& operator[](std::size_t index) const noexcept { return data_[index]; }
  T* data() noexcept { return data_; }
  const T* data() const noexcept { return data_; }
  std::size_t size() const noexcept { return size_; }
  void clear() noexcept { size_ = 0; }
  T* release() noexcept {
    auto* result = data_;
    data_ = nullptr;
    size_ = capacity_ = 0;
    return result;
  }

 private:
  void swap(PathBuffer& other) noexcept {
    std::swap(data_, other.data_); std::swap(size_, other.size_); std::swap(capacity_, other.capacity_);
  }
  T* data_{};
  std::size_t size_{};
  std::size_t capacity_{};
};

struct NativePoint {
  float x;
  float y;
};

struct NativePath {
  PathBuffer<NativePoint> points;
  PathBuffer<std::uint8_t> verbs;
  PathBuffer<float> conic_weights;
};

struct NativePathView {
  const NativePoint* points;
  std::size_t point_count;
  const std::uint8_t* verbs;
  std::size_t verb_count;
};

NativePath stroke_path_round(NativePathView source, float width) noexcept;
NativePath flatten_path_quadratics(const NativePath& source) noexcept;

}  // namespace florr::client::render
