#include "core/byte_memory.hpp"

#include <cstdint>

namespace florr::client::core {
namespace {

constexpr bool contains_zero_byte(std::uint32_t word) noexcept {
  return (~word & (word - 0x01010101u) & 0x80808080u) != 0;
}

constexpr std::uint32_t fold_ascii(std::uint32_t byte) noexcept {
  return byte - 65u < 26u ? byte | 32u : byte;
}

template <class T>
void copy_unit(LinearMemory memory, std::uint32_t destination,
               std::uint32_t source, std::uint32_t offset = 0) noexcept {
  const auto value = memory.load<T>(source, offset);
  memory.store<T>(destination, offset, value);
}

}  // namespace

// f365. Word accesses and their order remain visible for overlapping ranges.
std::uint32_t copy_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept {
  if (count >= 512) {
    host.copy(host.context, destination, source, count);
    return destination;
  }

  const auto end = destination + count;
  auto cursor = destination;
  if (((destination ^ source) & 3u) == 0) {
    if ((cursor & 3u) != 0 && count != 0) {
      do {
        copy_unit<std::uint8_t>(memory, cursor, source);
        ++source;
        ++cursor;
        if ((cursor & 3u) == 0) break;
      } while (cursor < end);
    }

    const auto word_end = end & ~3u;
    if (word_end >= 64 && cursor <= word_end - 64u) {
      const auto last_block = word_end - 64u;
      do {
        for (std::uint32_t offset = 0; offset < 64; offset += 4) {
          copy_unit<std::uint32_t>(memory, cursor, source, offset);
        }
        source += 64;
        cursor += 64;
      } while (cursor <= last_block);
    }
    if (cursor < word_end) {
      do {
        copy_unit<std::uint32_t>(memory, cursor, source);
        source += 4;
        cursor += 4;
      } while (cursor < word_end);
    }
  } else if (end >= 4 && destination <= end - 4u) {
    const auto last_group = end - 4u;
    do {
      copy_unit<std::uint8_t>(memory, cursor, source);
      copy_unit<std::uint8_t>(memory, cursor, source, 1);
      copy_unit<std::uint8_t>(memory, cursor, source, 2);
      copy_unit<std::uint8_t>(memory, cursor, source, 3);
      source += 4;
      cursor += 4;
    } while (cursor <= last_group);
  }

  if (cursor < end) {
    do {
      copy_unit<std::uint8_t>(memory, cursor, source);
      ++source;
      ++cursor;
    } while (cursor != end);
  }
  return destination;
}

// f447. The non-overlap dispatch uses the original wrapped unsigned inequality.
std::uint32_t move_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t source, std::uint32_t count,
                         const MemoryCopyImport& host) noexcept {
  if (destination == source) return destination;
  const auto end = destination + count;
  if (source - end <= 0u - (count << 1)) {
    return copy_bytes(memory, destination, source, count, host);
  }

  const bool same_alignment = ((destination ^ source) & 3u) == 0;
  if (destination < source) {
    auto cursor = destination;
    if (same_alignment) {
      while ((cursor & 3u) != 0) {
        if (count == 0) return destination;
        copy_unit<std::uint8_t>(memory, cursor, source);
        ++source;
        --count;
        ++cursor;
      }
      while (count > 3) {
        copy_unit<std::uint32_t>(memory, cursor, source);
        source += 4;
        cursor += 4;
        count -= 4;
      }
    }
    while (count != 0) {
      copy_unit<std::uint8_t>(memory, cursor, source);
      ++cursor;
      ++source;
      --count;
    }
    return destination;
  }

  if (same_alignment) {
    if ((end & 3u) != 0) {
      do {
        if (count == 0) return destination;
        --count;
        copy_unit<std::uint8_t>(memory, destination + count, source + count);
      } while (((destination + count) & 3u) != 0);
    }
    while (count > 3) {
      count -= 4;
      copy_unit<std::uint32_t>(memory, destination + count, source + count);
    }
  }
  while (count != 0) {
    --count;
    copy_unit<std::uint8_t>(memory, destination + count, source + count);
  }
  return destination;
}

// f396. End stores precede the aligned interior, including on a later trap.
std::uint32_t fill_bytes(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t value, std::uint32_t count) noexcept {
  if (count == 0) return destination;
  const auto byte = static_cast<std::uint8_t>(value);
  memory.store<std::uint8_t>(destination, 0, byte);
  const auto end = destination + count;
  memory.store<std::uint8_t>(end - 1u, 0, byte);
  if (count < 3) return destination;
  memory.store<std::uint8_t>(destination, 2, byte);
  memory.store<std::uint8_t>(destination, 1, byte);
  memory.store<std::uint8_t>(end - 3u, 0, byte);
  memory.store<std::uint8_t>(end - 2u, 0, byte);
  if (count < 7) return destination;
  memory.store<std::uint8_t>(destination, 3, byte);
  memory.store<std::uint8_t>(end - 4u, 0, byte);
  if (count < 9) return destination;

  const auto alignment = (0u - destination) & 3u;
  const auto aligned = destination + alignment;
  const auto word = (value & 255u) * 0x01010101u;
  memory.store<std::uint32_t>(aligned, 0, word);
  const auto aligned_count = (count - alignment) & ~3u;
  const auto aligned_end = aligned + aligned_count;
  memory.store<std::uint32_t>(aligned_end - 4u, 0, word);
  if (aligned_count < 9) return destination;
  memory.store<std::uint32_t>(aligned, 8, word);
  memory.store<std::uint32_t>(aligned, 4, word);
  memory.store<std::uint32_t>(aligned_end - 8u, 0, word);
  memory.store<std::uint32_t>(aligned_end - 12u, 0, word);
  if (aligned_count < 25) return destination;
  memory.store<std::uint32_t>(aligned, 24, word);
  memory.store<std::uint32_t>(aligned, 20, word);
  memory.store<std::uint32_t>(aligned, 16, word);
  memory.store<std::uint32_t>(aligned, 12, word);
  memory.store<std::uint32_t>(aligned_end - 16u, 0, word);
  memory.store<std::uint32_t>(aligned_end - 20u, 0, word);
  memory.store<std::uint32_t>(aligned_end - 24u, 0, word);
  memory.store<std::uint32_t>(aligned_end - 28u, 0, word);

  const auto prefix = (aligned & 4u) | 24u;
  auto remaining = aligned_count - prefix;
  if (remaining < 32) return destination;
  const auto double_word = static_cast<std::uint64_t>(word) * 0x100000001ull;
  auto cursor = aligned + prefix;
  do {
    memory.store<std::uint64_t>(cursor, 24, double_word);
    memory.store<std::uint64_t>(cursor, 16, double_word);
    memory.store<std::uint64_t>(cursor, 8, double_word);
    memory.store<std::uint64_t>(cursor, 0, double_word);
    cursor += 32;
    remaining -= 32;
  } while (remaining > 31);
  return destination;
}

// f378.
std::int32_t compare_bytes(LinearMemory memory, std::uint32_t left,
                           std::uint32_t right, std::uint32_t count) noexcept {
  if (count >= 4 && ((left | right) & 3u) == 0) {
    do {
      const auto left_word = memory.load<std::uint32_t>(left);
      const auto right_word = memory.load<std::uint32_t>(right);
      if (left_word != right_word) break;
      right += 4;
      left += 4;
      count -= 4;
    } while (count > 3);
  }
  while (count != 0) {
    const auto left_byte = memory.load<std::uint8_t>(left);
    const auto right_byte = memory.load<std::uint8_t>(right);
    if (left_byte != right_byte) {
      return static_cast<std::int32_t>(left_byte) - right_byte;
    }
    ++right;
    ++left;
    --count;
  }
  return 0;
}

// f492.
std::uint32_t find_byte(LinearMemory memory, std::uint32_t address,
                        std::uint32_t value, std::uint32_t count) noexcept {
  const auto target = value & 255u;
  if ((address & 3u) != 0 && count != 0) {
    do {
      if (memory.load<std::uint8_t>(address) == target) return address;
      --count;
      ++address;
      if ((address & 3u) == 0) break;
    } while (count != 0);
  }
  if (count == 0) return 0;
  if (memory.load<std::uint8_t>(address) != target && count >= 4) {
    const auto pattern = target * 0x01010101u;
    do {
      if (contains_zero_byte(memory.load<std::uint32_t>(address) ^ pattern)) break;
      address += 4;
      count -= 4;
    } while (count > 3);
  }
  while (count != 0) {
    if (memory.load<std::uint8_t>(address) == target) return address;
    ++address;
    --count;
  }
  return 0;
}

// f397.
std::uint32_t string_length(LinearMemory memory, std::uint32_t address) noexcept {
  auto cursor = address;
  if ((cursor & 3u) != 0) {
    do {
      if (memory.load<std::uint8_t>(cursor) == 0) return cursor - address;
      ++cursor;
    } while ((cursor & 3u) != 0);
  }
  std::uint32_t word_address;
  do {
    word_address = cursor;
    cursor += 4;
  } while (!contains_zero_byte(memory.load<std::uint32_t>(word_address)));
  do {
    cursor = word_address;
    ++word_address;
  } while (memory.load<std::uint8_t>(cursor) != 0);
  return cursor - address;
}

// f377. Its first load comes from the right-hand string.
std::int32_t compare_strings(LinearMemory memory, std::uint32_t left,
                             std::uint32_t right) noexcept {
  auto right_byte = memory.load<std::uint8_t>(right);
  auto left_byte = memory.load<std::uint8_t>(left);
  if (left_byte != 0 && left_byte == right_byte) {
    do {
      right_byte = memory.load<std::uint8_t>(right, 1);
      left_byte = memory.load<std::uint8_t>(left, 1);
      if (left_byte == 0) break;
      ++right;
      ++left;
    } while (left_byte == right_byte);
  }
  return static_cast<std::int32_t>(left_byte) - right_byte;
}

// f1127.
std::int32_t compare_strings_n(LinearMemory memory, std::uint32_t left,
                               std::uint32_t right, std::uint32_t count) noexcept {
  if (count == 0) return 0;
  auto left_byte = memory.load<std::uint8_t>(left);
  std::uint32_t stopped_left = 0;
  if (left_byte != 0) {
    for (;;) {
      const auto right_byte = memory.load<std::uint8_t>(right);
      if (right_byte == 0 || --count == 0 || left_byte != right_byte) {
        stopped_left = left_byte;
        break;
      }
      ++right;
      left_byte = memory.load<std::uint8_t>(left, 1);
      ++left;
      if (left_byte == 0) break;
    }
  }
  const auto right_byte = memory.load<std::uint8_t>(right);
  return static_cast<std::int32_t>(stopped_left & 255u) - right_byte;
}

// f522.
std::int32_t compare_ascii_folded_strings(LinearMemory memory, std::uint32_t left,
                                         std::uint32_t right) noexcept {
  auto left_byte = memory.load<std::uint8_t>(left);
  std::uint32_t stopped_left = 0;
  if (left_byte != 0) {
    for (;;) {
      const auto right_byte = memory.load<std::uint8_t>(right);
      if (right_byte == 0 ||
          (left_byte != right_byte && fold_ascii(left_byte) != fold_ascii(right_byte))) {
        stopped_left = left_byte;
        break;
      }
      ++right;
      left_byte = memory.load<std::uint8_t>(left, 1);
      ++left;
      if (left_byte == 0) break;
    }
  }
  const auto right_byte = memory.load<std::uint8_t>(right);
  return static_cast<std::int32_t>(fold_ascii(stopped_left & 255u)) -
         static_cast<std::int32_t>(fold_ascii(right_byte));
}

// f619.
std::int32_t compare_ascii_folded_strings_n(LinearMemory memory, std::uint32_t left,
                                           std::uint32_t right,
                                           std::uint32_t count) noexcept {
  if (count == 0) return 0;
  auto left_byte = memory.load<std::uint8_t>(left);
  std::uint32_t stopped_left = 0;
  if (left_byte != 0) {
    for (;;) {
      const auto right_byte = memory.load<std::uint8_t>(right);
      if (right_byte == 0 || --count == 0 ||
          (left_byte != right_byte && fold_ascii(left_byte) != fold_ascii(right_byte))) {
        stopped_left = left_byte;
        break;
      }
      ++right;
      left_byte = memory.load<std::uint8_t>(left, 1);
      ++left;
      if (left_byte == 0) break;
    }
  }
  const auto right_byte = memory.load<std::uint8_t>(right);
  return static_cast<std::int32_t>(fold_ascii(stopped_left & 255u)) -
         static_cast<std::int32_t>(fold_ascii(right_byte));
}

// f1228. The native helper accepts a signed-negative available count as four.
std::int32_t decode_utf8_code_point(LinearMemory memory, std::uint32_t input,
                                   std::int32_t available,
                                   std::uint32_t output) noexcept {
  memory.store<std::uint32_t>(output, 0, 0xffffffffu);
  if (available == 0) return 0;
  const auto first = memory.load<std::uint8_t>(input);
  if (first < 128) {
    memory.store<std::uint32_t>(output, 0, first);
    return 1;
  }
  if (first < 194 || first > 244) return -3;
  const auto count = available < 0 ? 4u : static_cast<std::uint32_t>(available);
  if (first < 224) {
    if (count < 2) return -3;
    const auto second = memory.load<std::uint8_t>(input, 1);
    if ((second & 192u) != 128u) return -3;
    const auto code_point = ((static_cast<std::uint32_t>(first) << 6) & 1984u) |
                            (second & 63u);
    memory.store<std::uint32_t>(output, 0, code_point);
    return 2;
  }
  if (first < 240) {
    if (count < 3) return -3;
    const auto second = memory.load<std::uint8_t>(input, 1);
    if ((second & 192u) != 128u) return -3;
    const auto third = memory.load<std::uint8_t>(input, 2);
    if ((third & 192u) != 128u) return -3;
    if (first == 237 && second > 159) return -3;
    const auto code_point = ((static_cast<std::uint32_t>(first) << 12) & 61440u) |
                            ((second & 63u) << 6) | (third & 63u);
    if (code_point < 2048) return -3;
    memory.store<std::uint32_t>(output, 0, code_point);
    return 3;
  }
  if (count < 4) return -3;
  const auto second = memory.load<std::uint8_t>(input, 1);
  if ((second & 192u) != 128u) return -3;
  const auto third = memory.load<std::uint8_t>(input, 2);
  if ((third & 192u) != 128u) return -3;
  const auto fourth = memory.load<std::uint8_t>(input, 3);
  if ((fourth & 192u) != 128u) return -3;
  if ((first == 240 && second < 144) || (first == 244 && second > 143)) return -3;
  const auto code_point = ((static_cast<std::uint32_t>(first) << 18) & 1835008u) |
                          ((second & 63u) << 12) | ((third & 63u) << 6) | (fourth & 63u);
  memory.store<std::uint32_t>(output, 0, code_point);
  return 4;
}

}  // namespace florr::client::core
