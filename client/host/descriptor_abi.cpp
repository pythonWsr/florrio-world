#include "host/descriptor_abi.hpp"

namespace florr::client::host {
struct DescriptorMemoryLayout {
  static constexpr std::uint32_t kind = 5;
  static constexpr std::uint32_t alternate_scale = 28;
  static constexpr std::uint32_t header = 4;
  static constexpr std::uint32_t parent = 64;
  static constexpr std::uint32_t parent_flag = 12;
  static constexpr std::uint32_t marker_present = 0;
  static constexpr std::uint32_t marker_value = 4;
};

namespace {

core::DescriptorFields decode_fields(core::LinearMemory memory,
                                     std::uint32_t descriptor) noexcept {
  return {.kind = memory.load<std::uint8_t>(descriptor, DescriptorMemoryLayout::kind),
          .alternate_scale =
              memory.load<std::uint8_t>(
                  descriptor, DescriptorMemoryLayout::alternate_scale) != 0};
}

core::DescriptorHeader decode_header(core::LinearMemory memory,
                                     std::uint32_t descriptor) noexcept {
  return {memory.load<std::uint16_t>(descriptor, DescriptorMemoryLayout::header)};
}

void write_marker(core::LinearMemory memory, std::uint32_t destination,
                  core::FloatMarker marker) noexcept {
  memory.store<float>(destination, DescriptorMemoryLayout::marker_present,
                      marker.value);
  memory.store<std::uint8_t>(destination, DescriptorMemoryLayout::marker_value,
                             marker.present ? 1u : 0u);
}

}  // namespace

core::DescriptorFields read_descriptor_fields(core::LinearMemory memory,
                                              std::uint32_t descriptor) noexcept {
  return decode_fields(memory, descriptor);
}

std::uint8_t read_descriptor_kind(core::LinearMemory memory,
                                  std::uint32_t descriptor) noexcept {
  return memory.load<std::uint8_t>(descriptor, DescriptorMemoryLayout::kind);
}

core::DescriptorHeader read_descriptor_header(core::LinearMemory memory,
                                              std::uint32_t descriptor) noexcept {
  return decode_header(memory, descriptor);
}

void write_descriptor_marker(core::LinearMemory memory,
                             std::uint32_t destination,
                             core::FloatMarker marker) noexcept {
  write_marker(memory, destination, marker);
}

double descriptor_scale(core::LinearMemory memory,
                        std::uint32_t descriptor) noexcept {
  return core::descriptor_scale_value(read_descriptor_fields(memory, descriptor));
}

float descriptor_scale(core::LinearMemory memory, std::uint32_t descriptor,
                       double multiplier) noexcept {
  return core::descriptor_scale_value(read_descriptor_fields(memory, descriptor),
                                      multiplier);
}

}  // namespace florr::client::host

namespace florr::client::core {

std::uint8_t descriptor_kind(LinearMemory memory,
                             std::uint32_t descriptor) noexcept {
  return host::read_descriptor_kind(memory, descriptor);
}

DescriptorFields descriptor_fields(LinearMemory memory,
                                   std::uint32_t descriptor) noexcept {
  return host::read_descriptor_fields(memory, descriptor);
}

std::uint32_t descriptor_kind_is_below_seven(
    LinearMemory memory, std::uint32_t descriptor, std::uint32_t) noexcept {
  return descriptor_kind_is_below_seven(
             DescriptorFields{host::read_descriptor_kind(memory, descriptor), false})
             ? 1u
             : 0u;
}

std::uint32_t descriptor_parent_flag_clear(LinearMemory memory, std::uint32_t,
                                           std::uint32_t record) noexcept {
  const auto parent_record =
      memory.load<std::uint32_t>(record, host::DescriptorMemoryLayout::parent);
  return memory.load<std::uint8_t>(
             parent_record, host::DescriptorMemoryLayout::parent_flag) == 0
             ? 1u
             : 0u;
}

void initialize_descriptor_marker(LinearMemory memory, std::uint32_t destination,
                                  std::uint32_t, std::uint32_t) noexcept {
  host::write_descriptor_marker(memory, destination, descriptor_marker());
}

void initialize_marker_10(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  host::write_descriptor_marker(memory, destination, marker_10());
}

void initialize_marker_14(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  host::write_descriptor_marker(memory, destination, marker_14());
}

void initialize_marker_50(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  host::write_descriptor_marker(memory, destination, marker_50());
}

void initialize_marker_10_if_present(LinearMemory memory,
                                     std::uint32_t destination, std::uint32_t,
                                     std::uint32_t source) noexcept {
  host::write_descriptor_marker(
      memory, destination,
      marker_10_if_present(memory.load<std::uint8_t>(source) != 0));
}

float descriptor_scale_12(LinearMemory memory,
                          std::uint32_t descriptor) noexcept {
  return descriptor_scale_value(
      host::read_descriptor_fields(memory, descriptor), 1.2);
}

float descriptor_scale_5(LinearMemory memory,
                         std::uint32_t descriptor) noexcept {
  return descriptor_scale_value(
      host::read_descriptor_fields(memory, descriptor), 5.0);
}

float descriptor_scale_10(LinearMemory memory,
                          std::uint32_t descriptor) noexcept {
  return descriptor_scale_value(
      host::read_descriptor_fields(memory, descriptor), 10.0);
}

float descriptor_scale_54(LinearMemory memory,
                          std::uint32_t descriptor) noexcept {
  return descriptor_scale_value(
      host::read_descriptor_fields(memory, descriptor), 5.4);
}

std::uint32_t descriptor_state(LinearMemory memory,
                               std::uint32_t descriptor) noexcept {
  return core::descriptor_state(
      DescriptorFields{host::read_descriptor_kind(memory, descriptor), false});
}

std::uint32_t descriptor_rarity_bucket(
    LinearMemory memory, std::uint32_t descriptor) noexcept {
  return core::descriptor_rarity_bucket(
      host::read_descriptor_header(memory, descriptor));
}

std::uint32_t descriptor_category(LinearMemory memory,
                                  std::uint32_t descriptor) noexcept {
  return core::descriptor_category(
      DescriptorFields{host::read_descriptor_kind(memory, descriptor), false});
}

float descriptor_color_scale(LinearMemory memory,
                             std::uint32_t descriptor) noexcept {
  return core::descriptor_color_scale(
      host::read_descriptor_header(memory, descriptor));
}

}  // namespace florr::client::core
