#include "core/trigonometry.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <limits>

namespace florr::client::core {
namespace {

constexpr std::uint64_t sign_bit = 0x8000000000000000ull;
constexpr std::uint64_t fraction_bits = 0x000fffffffffffffull;

constexpr std::array<std::int32_t, 4> precision_terms = {3, 4, 4, 6};

// 24-bit digits of 2/pi at 4593760, followed by two zero alignment words.
constexpr std::array<std::uint32_t, 692> two_over_pi_digits = {
    0xa2f983u, 0x6e4e44u, 0x1529fcu, 0x2757d1u, 0xf534ddu, 0xc0db62u, 0x95993cu, 0x439041u,
    0xfe5163u, 0xabdebbu, 0xc561b7u, 0x246e3au, 0x424dd2u, 0xe00649u, 0x2eea09u, 0xd1921cu,
    0xfe1debu, 0x1cb129u, 0xa73ee8u, 0x8235f5u, 0x2ebb44u, 0x84e99cu, 0x7026b4u, 0x5f7e41u,
    0x3991d6u, 0x398353u, 0x39f49cu, 0x845f8bu, 0xbdf928u, 0x3b1ff8u, 0x97ffdeu, 0x05980fu,
    0xef2f11u, 0x8b5a0au, 0x6d1f6du, 0x367ecfu, 0x27cb09u, 0xb74f46u, 0x3f669eu, 0x5fea2du,
    0x7527bau, 0xc7ebe5u, 0xf17b3du, 0x0739f7u, 0x8a5292u, 0xea6bfbu, 0x5fb11fu, 0x8d5d08u,
    0x560330u, 0x46fc7bu, 0x6babf0u, 0xcfbc20u, 0x9af436u, 0x1da9e3u, 0x91615eu, 0xe61b08u,
    0x659985u, 0x5f14a0u, 0x68408du, 0xffd880u, 0x4d7327u, 0x310606u, 0x1556cau, 0x73a8c9u,
    0x60e27bu, 0xc08c6bu, 0x47c419u, 0xc367cdu, 0xdce809u, 0x2a8359u, 0xc4768bu, 0x961ca6u,
    0xddaf44u, 0xd15719u, 0x053ea5u, 0xff0705u, 0x3f7e33u, 0xe832c2u, 0xde4f98u, 0x327dbbu,
    0xc33d26u, 0xef6b1eu, 0x5ef89fu, 0x3a1f35u, 0xcaf27fu, 0x1d87f1u, 0x21907cu, 0x7c246au,
    0xfa6ed5u, 0x772d30u, 0x433b15u, 0xc614b5u, 0x9d19c3u, 0xc2c4adu, 0x414d2cu, 0x5d000cu,
    0x467d86u, 0x2d71e3u, 0x9ac69bu, 0x006233u, 0x7cd2b4u, 0x97a7b4u, 0xd55537u, 0xf63ed7u,
    0x1810a3u, 0xfc764du, 0x2a9d64u, 0xabd770u, 0xf87c63u, 0x57b07au, 0xe71517u, 0x5649c0u,
    0xd9d63bu, 0x3884a7u, 0xcb2324u, 0x778ad6u, 0x23545au, 0xb91f00u, 0x1b0af1u, 0xdfce19u,
    0xff319fu, 0x6a1e66u, 0x615799u, 0x47fbacu, 0xd87f7eu, 0xb76522u, 0x89e832u, 0x60bfe6u,
    0xcdc4efu, 0x09366cu, 0xd43f5du, 0xd7de16u, 0xde3b58u, 0x929bdeu, 0x2822d2u, 0xe88628u,
    0x4d58e2u, 0x32cac6u, 0x16e308u, 0xcb7de0u, 0x50c017u, 0xa71df3u, 0x5be018u, 0x34132eu,
    0x621283u, 0x014883u, 0x5b8ef5u, 0x7fb0adu, 0xf2e91eu, 0x434a48u, 0xd36710u, 0xd8ddaau,
    0x425faeu, 0xce616au, 0xa4280au, 0xb499d3u, 0xf2a606u, 0x7f775cu, 0x83c2a3u, 0x883c61u,
    0x78738au, 0x5a8cafu, 0xbdd76fu, 0x63a62du, 0xcbbff4u, 0xef818du, 0x67c126u, 0x45ca55u,
    0x36d9cau, 0xd2a828u, 0x8d61c2u, 0x77c912u, 0x142604u, 0x9b4612u, 0xc459c4u, 0x44c5c8u,
    0x91b24du, 0xf31700u, 0xad43d4u, 0xe54929u, 0x10d5fdu, 0xfcbe00u, 0xcc941eu, 0xeece70u,
    0xf53e13u, 0x80f1ecu, 0xc3e7b3u, 0x28f8c7u, 0x940593u, 0x3e71c1u, 0xb3092eu, 0xf3450bu,
    0x9c1288u, 0x7b20abu, 0x9fb52eu, 0xc29247u, 0x2f327bu, 0x6d550cu, 0x90a772u, 0x1fe76bu,
    0x96cb31u, 0x4a1679u, 0xe27941u, 0x89dff4u, 0x9794e8u, 0x84e6e2u, 0x973199u, 0x6bed88u,
    0x365f5fu, 0x0efdbbu, 0xb49a48u, 0x6ca467u, 0x427271u, 0x325d8du, 0xb8159fu, 0x09e5bcu,
    0x25318du, 0x3974f7u, 0x1c0530u, 0x010c0du, 0x68084bu, 0x58ee2cu, 0x90aa47u, 0x02e774u,
    0x24d6bdu, 0xa67df7u, 0x72486eu, 0xef169fu, 0xa6948eu, 0xf691b4u, 0x5153d1u, 0xf20acfu,
    0x339820u, 0x7e4bf5u, 0x6863b2u, 0x5f3eddu, 0x035d40u, 0x7f8985u, 0x295255u, 0xc06437u,
    0x10d86du, 0x324832u, 0x754c5bu, 0xd4714eu, 0x6e5445u, 0xc1090bu, 0x69f52au, 0xd56614u,
    0x9d0727u, 0x50045du, 0xdb3bb4u, 0xc576eau, 0x17f987u, 0x7d6b49u, 0xba271du, 0x296996u,
    0xacccc6u, 0x5414adu, 0x6ae290u, 0x89d988u, 0x50722cu, 0xbea404u, 0x940777u, 0x7030f3u,
    0x27fc00u, 0xa871eau, 0x49c266u, 0x3de064u, 0x83dd97u, 0x973fa3u, 0xfd9443u, 0x8c860du,
    0xde4131u, 0x9d3992u, 0x8c70ddu, 0xe7b717u, 0x3bdf08u, 0x2b3715u, 0xa0805cu, 0x93805au,
    0x921110u, 0xd8e80fu, 0xaf806cu, 0x4bffdbu, 0x0f9038u, 0x761859u, 0x15a562u, 0xbbcb61u,
    0xb989c7u, 0xbd4010u, 0x04f2d2u, 0x277549u, 0xf6b6ebu, 0xbb22dbu, 0xaa140au, 0x2f2689u,
    0x768364u, 0x333b09u, 0x1a940eu, 0xaa3a51u, 0xc2a31du, 0xaeedafu, 0x12265cu, 0x4dc26du,
    0x9c7a2du, 0x9756c0u, 0x833f03u, 0xf6f009u, 0x8c402bu, 0x99316du, 0x07b439u, 0x15200cu,
    0x5bc3d8u, 0xc492f5u, 0x4badc6u, 0xa5ca4eu, 0xcd37a7u, 0x36a9e6u, 0x9492abu, 0x6842ddu,
    0xde6319u, 0xef8c76u, 0x528b68u, 0x37dbfcu, 0xaba1aeu, 0x3115dfu, 0xa1ae00u, 0xdafb0cu,
    0x664d64u, 0xb705edu, 0x306529u, 0xbf5657u, 0x3aff47u, 0xb9f96au, 0xf3be75u, 0xdf9328u,
    0x3080abu, 0xf68c66u, 0x15cb04u, 0x0622fau, 0x1de4d9u, 0xa4b33du, 0x8f1b57u, 0x09cd36u,
    0xe9424eu, 0xa4be13u, 0xb52333u, 0x1aaaf0u, 0xa8654fu, 0xa5c1d2u, 0x0f3f0bu, 0xcd785bu,
    0x76f923u, 0x048b7bu, 0x721789u, 0x53a6c6u, 0xe26e6fu, 0x00ebefu, 0x584a9bu, 0xb7dac4u,
    0xba66aau, 0xcfcf76u, 0x1d02d1u, 0x2df1b1u, 0xc1998cu, 0x77adc3u, 0xda4886u, 0xa05df7u,
    0xf480c6u, 0x2ff0acu, 0x9aecddu, 0xbc5c3fu, 0x6dded0u, 0x1fc790u, 0xb6db2au, 0x3a25a3u,
    0x9aaf00u, 0x9353adu, 0x0457b6u, 0xb42d29u, 0x7e804bu, 0xa707dau, 0x0eaa76u, 0xa1597bu,
    0x2a1216u, 0x2db7dcu, 0xfde5fau, 0xfedb89u, 0xfdbe89u, 0x6c76e4u, 0xfca906u, 0x70803eu,
    0x156e85u, 0xff87fdu, 0x073e28u, 0x336761u, 0x86182au, 0xeabd4du, 0xafe7b3u, 0x6e6d8fu,
    0x396795u, 0x5bbf31u, 0x48d784u, 0x16df30u, 0x432dc7u, 0x356125u, 0xce70c9u, 0xb8cb30u,
    0xfd6cbfu, 0xa200a4u, 0xe46c05u, 0xa0dd5au, 0x476f21u, 0xd21262u, 0x845cb9u, 0x496170u,
    0xe0566bu, 0x015299u, 0x375550u, 0xb7d51eu, 0xc4f133u, 0x5f6e13u, 0xe4305du, 0xa92e85u,
    0xc3b21du, 0x3632a1u, 0xa4b708u, 0xd4b1eau, 0x21f716u, 0xe4698fu, 0x77ff27u, 0x80030cu,
    0x2d408du, 0xa0cd4fu, 0x99a520u, 0xd3a2b3u, 0x0a5d2fu, 0x42f9b4u, 0xcbda11u, 0xd0be7du,
    0xc1db9bu, 0xbd17abu, 0x81a2cau, 0x5c6a08u, 0x17552eu, 0x550027u, 0xf0147fu, 0x8607e1u,
    0x640b14u, 0x8d4196u, 0xdebe87u, 0x2afddau, 0xb6256bu, 0x34897bu, 0xfef305u, 0x9ebfb9u,
    0x4f6a68u, 0xa82a4au, 0x5ac44fu, 0xbcf82du, 0x985ad7u, 0x95c7f4u, 0x8d4d0du, 0xa63a20u,
    0x5f57a4u, 0xb13f14u, 0x953880u, 0x0120ccu, 0x86dd71u, 0xb6dec9u, 0xf560bfu, 0x11654du,
    0x6b0701u, 0xacb08cu, 0xd0c0b2u, 0x485551u, 0x0efb1eu, 0xc37295u, 0x3b06a3u, 0x3540c0u,
    0x7bdc06u, 0xcc45e0u, 0xfa294eu, 0xc8cad6u, 0x41f3e8u, 0xde647cu, 0xd8649bu, 0x31bed9u,
    0xc397a4u, 0xd45877u, 0xc5e369u, 0x13daf0u, 0x3c3abau, 0x461846u, 0x5f7555u, 0xf5bdd2u,
    0xc6926eu, 0x5d2eacu, 0xed440eu, 0x423e1cu, 0x87c461u, 0xe9fd29u, 0xf3d6e7u, 0xca7c22u,
    0x35916fu, 0xc5e008u, 0x8dd7ffu, 0xe26a6eu, 0xc6fdb0u, 0xc10893u, 0x745d7cu, 0xb2ad6bu,
    0x9d6ecdu, 0x7b723eu, 0x6a11c6u, 0xa9cff7u, 0xdf7329u, 0xbac9b5u, 0x5100b7u, 0x0db2e2u,
    0x24ba74u, 0x607de5u, 0x8ad874u, 0x2c150du, 0x0c1881u, 0x94667eu, 0x162901u, 0x767a9fu,
    0xbefdfdu, 0xef4556u, 0x367ed9u, 0x13d9ecu, 0xb9ba8bu, 0xfc97c4u, 0x27a831u, 0xc36ef1u,
    0x36c594u, 0x56a8d8u, 0xb5a8b4u, 0x0ecccfu, 0x2d8912u, 0x34576fu, 0x89562cu, 0xe3ce99u,
    0xb920d6u, 0xaa5e6bu, 0x9c2a3eu, 0xcc5f11u, 0x4a0bfdu, 0xfbf4e1u, 0x6d3b8eu, 0x2c86e2u,
    0x84d4e9u, 0xa9b4fcu, 0xd1eeefu, 0xc9352eu, 0x61392fu, 0x442138u, 0xc8d91bu, 0x0afc81u,
    0x6a4afbu, 0xd81c2fu, 0x84b453u, 0x8c994eu, 0xcc2254u, 0xdc552au, 0xd6c6c0u, 0x96190bu,
    0xb8701au, 0x649569u, 0x605a26u, 0xee523fu, 0x0f117fu, 0x11b5f4u, 0xf5cbfcu, 0x2dbc34u,
    0xeebc34u, 0xcc5de8u, 0x605eddu, 0x9b8e67u, 0xef3392u, 0xb817c9u, 0x9b5861u, 0xbc57e1u,
    0xc68351u, 0x103ed8u, 0x4871ddu, 0xdd1c2du, 0xa118afu, 0x462c21u, 0xd7f359u, 0x987ad9u,
    0xc0549eu, 0xfa864fu, 0xfc0656u, 0xae79e5u, 0x362289u, 0x22ad38u, 0xdc9367u, 0xaae855u,
    0x382682u, 0x9be7cau, 0xa40d51u, 0xb13399u, 0x0ed7a9u, 0x480569u, 0xf0b265u, 0xa7887fu,
    0x974c88u, 0x36d1f9u, 0xb39221u, 0x4a827bu, 0x21cf98u, 0xdc9f40u, 0x5547dcu, 0x3a74e1u,
    0x42eb67u, 0xdf9dfeu, 0x5fd45eu, 0xa4677bu, 0x7aacbau, 0xa2f655u, 0x23882bu, 0x55ba41u,
    0x086e59u, 0x862a21u, 0x834739u, 0xe6e389u, 0xd49ee5u, 0x40fb49u, 0xe956ffu, 0xca0f1cu,
    0x8a59c5u, 0x2bfa94u, 0xc5c1d3u, 0xcfc50fu, 0xae5adbu, 0x86c547u, 0x624385u, 0x3b8621u,
    0x94792cu, 0x876110u, 0x7b4c2au, 0x1a2c80u, 0x12bf43u, 0x902688u, 0x893c78u, 0xe4c4a8u,
    0x7bdbe5u, 0xc23ac4u, 0xeaf426u, 0x8a67f7u, 0xbf920du, 0x2ba365u, 0xb1933du, 0x0b7cbdu,
    0xdc51a4u, 0x63dd27u, 0xdde169u, 0x19949au, 0x9529a8u, 0x28ce68u, 0xb4ed09u, 0x209f44u,
    0xca984eu, 0x638270u, 0x237c7eu, 0x32b90fu, 0x8ef5a7u, 0xe75614u, 0x08f121u, 0x2a9db5u,
    0x4d7e6fu, 0x5119a5u, 0xabf9b5u, 0xd6df82u, 0x61dd96u, 0x023616u, 0x9f3ac4u, 0xa1a283u,
    0x6ded72u, 0x7a8d39u, 0xa9b882u, 0x5c326bu, 0x5b2746u, 0xed3400u, 0x7700d2u, 0x55f4fcu,
    0x4d5901u, 0x8071e0u, 0x000000u, 0x000000u,
};

constexpr std::array<std::uint64_t, 8> half_pi_term_bits = {
    0x3ff921fb40000000ull, 0x3e74442d00000000ull,
    0x3cf8469880000000ull, 0x3b78cc5160000000ull,
    0x39f01b8380000000ull, 0x387a252040000000ull,
    0x36e3822280000000ull, 0x3569f31d00000000ull,
};

constexpr std::array<std::uint32_t, 4> atan2_quadrant_bits = {
    0x3f490fdbu, 0xbf490fdbu, 0x4016cbe4u, 0xc016cbe4u,
};
constexpr std::array<std::uint32_t, 4> atan2_infinite_x_bits = {
    0x00000000u, 0x80000000u, 0x40490fdbu, 0xc0490fdbu,
};
constexpr std::array<std::uint64_t, 4> atan_high_bits = {
    0x3fddac670561bb4full, 0x3fe921fb54442d18ull,
    0x3fef730bd281f69bull, 0x3ff921fb54442d18ull,
};
constexpr std::array<std::uint64_t, 4> atan_low_bits = {
    0x3c7a2b7f222f65e2ull, 0x3c81a62633145c07ull,
    0x3c7007887af0cbbdull, 0x3c91a62633145c07ull,
};

double magnitude(double value) noexcept {
  return std::bit_cast<double>(std::bit_cast<std::uint64_t>(value) & ~sign_bit);
}

std::uint32_t magnitude_high_word(double value) noexcept {
  return static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(value) >> 32) &
         0x7fffffffu;
}

std::int32_t truncate_or_minimum(double value) noexcept {
  return magnitude(value) < 0x1p+31
             ? static_cast<std::int32_t>(value)
             : std::numeric_limits<std::int32_t>::min();
}

std::int32_t add_wrapped(std::int32_t value, std::uint32_t amount) noexcept {
  return std::bit_cast<std::int32_t>(
      std::bit_cast<std::uint32_t>(value) + amount);
}

std::int32_t arithmetic_shift_right(std::uint32_t value,
                                    unsigned shift) noexcept {
  if (shift == 0) return std::bit_cast<std::int32_t>(value);
  if ((value & 0x80000000u) == 0)
    return std::bit_cast<std::int32_t>(value >> shift);
  return std::bit_cast<std::int32_t>(~((~value) >> shift));
}

std::int32_t subtract_wrapped(std::int32_t left, std::int32_t right) noexcept {
  return add_wrapped(left, 0u - std::bit_cast<std::uint32_t>(right));
}

std::uint32_t indexed_address(std::uint32_t base, std::int32_t index,
                              unsigned shift) noexcept {
  return base + (std::bit_cast<std::uint32_t>(index) << shift);
}

struct ReductionScratch {
  LinearMemory memory;
  std::uint32_t frame;

  double product(std::int32_t index) const noexcept {
    return memory.load<double>(indexed_address(frame, index, 3));
  }
  void product(std::int32_t index, double value) const noexcept {
    memory.store<double>(indexed_address(frame, index, 3), 0, value);
  }
  double result_term(std::int32_t index) const noexcept {
    return memory.load<double>(indexed_address(frame + 160u, index, 3));
  }
  void result_term(std::int32_t index, double value) const noexcept {
    memory.store<double>(indexed_address(frame + 160u, index, 3), 0, value);
  }
  double factor(std::int32_t index) const noexcept {
    return memory.load<double>(indexed_address(frame + 320u, index, 3));
  }
  void factor(std::int32_t index, double value) const noexcept {
    memory.store<double>(indexed_address(frame + 320u, index, 3), 0, value);
  }
  std::int32_t digit(std::int32_t index) const noexcept {
    return memory.load<std::int32_t>(indexed_address(frame + 480u, index, 2));
  }
  void digit(std::int32_t index, std::int32_t value) const noexcept {
    memory.store<std::int32_t>(indexed_address(frame + 480u, index, 2), 0, value);
  }
  std::int32_t high_digit(std::int32_t last) const noexcept {
    return memory.load<std::int32_t>(indexed_address(frame, last, 2), 476);
  }
  void high_digit(std::int32_t last, std::int32_t value) const noexcept {
    memory.store<std::int32_t>(indexed_address(frame, last, 2), 476, value);
  }
};

std::int32_t reduce_near_multiple(LinearMemory memory, double angle,
                                 std::uint32_t result, double leading,
                                 double trailing, std::int32_t multiple,
                                 bool negative) noexcept {
  if (!negative) {
    leading = -leading;
    trailing = -trailing;
  }
  const auto first = angle + leading;
  const auto reduced = first + trailing;
  memory.store<double>(result, 0, reduced);
  memory.store<double>(result, 8, (first - reduced) + trailing);
  return negative ? -multiple : multiple;
}

}  // namespace

void initialize_trigonometry_data(LinearMemory memory) noexcept {
  for (std::uint32_t i = 0; i < atan_high_bits.size(); ++i) {
    memory.store<std::uint64_t>(TrigonometryDataLayout::atan_high + (i << 3),
                                0, atan_high_bits[i]);
    memory.store<std::uint64_t>(TrigonometryDataLayout::atan_low + (i << 3), 0,
                                atan_low_bits[i]);
  }
  for (std::uint32_t i = 0; i < precision_terms.size(); ++i) {
    memory.store<std::int32_t>(TrigonometryDataLayout::precision_terms + (i << 2),
                               0, precision_terms[i]);
  }
  for (std::uint32_t i = 0; i < two_over_pi_digits.size(); ++i) {
    memory.store<std::uint32_t>(TrigonometryDataLayout::two_over_pi + (i << 2),
                                0, two_over_pi_digits[i]);
  }
  for (std::uint32_t i = 0; i < half_pi_term_bits.size(); ++i) {
    memory.store<std::uint64_t>(TrigonometryDataLayout::half_pi_terms + (i << 3),
                                0, half_pi_term_bits[i]);
  }
}

// f799.
double scale_binary(double value, std::int32_t exponent) noexcept {
  if (exponent >= 1024) {
    value *= 0x1p+1023;
    if (std::bit_cast<std::uint32_t>(exponent) < 2047u) {
      exponent -= 1023;
    } else {
      value *= 0x1p+1023;
      exponent = (exponent < 3069 ? exponent : 3069) - 2046;
    }
  } else if (exponent <= -1023) {
    value *= 0x1p-969;
    if (std::bit_cast<std::uint32_t>(exponent) > 0xfffff838u) {
      exponent += 969;
    } else {
      value *= 0x1p-969;
      exponent = (exponent > -2960 ? exponent : -2960) + 1938;
    }
  }
  const auto scale_bits =
      static_cast<std::uint64_t>(static_cast<std::uint32_t>(exponent + 1023)) << 52;
  return value * std::bit_cast<double>(scale_bits);
}

// f1005.
double kernel_cosine(double angle, double tail) noexcept {
  const auto square = angle * angle;
  const auto half_square = square * 0x1p-1;
  const auto base = 0x1p+0 - half_square;
  const auto compensated = (0x1p+0 - base) - half_square;
  const auto fourth_power = square * square;
  const auto polynomial =
      square *
      (square * (square * (square * 0x1.a01a019cb159p-16 +
                           -0x1.6c16c16c15177p-10) +
                 0x1.555555555554cp-5) +
       fourth_power * fourth_power *
           (square * (square * -0x1.8fae9be8838d4p-37 +
                      0x1.1ee9ebdb4b1c4p-29) +
            -0x1.27e4f809c52adp-22));
  const auto correction =
      compensated + (polynomial - angle * tail);
  return base + correction;
}

// f1006.
double kernel_sine(double angle, double tail, std::uint32_t has_tail) noexcept {
  const auto square = angle * angle;
  const auto cube_of_square = square * (square * square);
  const auto high_polynomial =
      cube_of_square *
      (square * 0x1.5d93a5acfd57cp-33 + -0x1.ae5e68a2b9cebp-26);
  const auto low_polynomial =
      square * (square * 0x1.71de357b1fe7dp-19 +
                -0x1.a01a019c161d5p-13) +
      0x1.111111110f8a6p-7;
  const auto polynomial = high_polynomial + low_polynomial;
  const auto cube = square * angle;
  if (has_tail == 0) {
    return cube * (square * polynomial + -0x1.5555555555549p-3) + angle;
  }
  return angle -
         ((square * (tail * 0x1p-1 - polynomial * cube) - tail) +
          cube * 0x1.5555555555549p-3);
}

// f1744. This is the fdlibm-style 24-bit Payne-Hanek convolution recovered
// directly from the Wasm loops. The arrays mirror the original stack regions:
// q[20], fq[20], f[20], and iq[20].
std::int32_t reduce_large_half_pi(
    LinearMemory memory, std::uint32_t chunks, std::uint32_t result,
    std::int32_t binary_exponent, std::int32_t chunk_count,
    std::uint32_t precision, std::uint32_t /*frame*/) noexcept {
  const auto jk = memory.load<std::int32_t>(
      TrigonometryDataLayout::precision_terms, precision << 2);
  const auto jp = jk;
  const auto jx = chunk_count - 1;
  auto jv = (binary_exponent - 3) / 24;
  if (jv < 0) jv = 0;
  auto q0 = binary_exponent - 24 * (jv + 1);

  std::array<double, 20> f{};
  std::array<double, 20> fq{};
  std::array<double, 20> q{};
  // Wasm stores these as i32 words. Keep their bit patterns unsigned so every
  // carry, complement, mask, and shift follows i32 wrapping semantics.
  std::array<std::uint32_t, 20> iq{};

  auto ipio2 = [&](std::int32_t index) noexcept {
    return memory.load<std::int32_t>(
        indexed_address(TrigonometryDataLayout::two_over_pi, index, 2));
  };
  auto pio2 = [&](std::int32_t index) noexcept {
    return memory.load<double>(
        indexed_address(TrigonometryDataLayout::half_pi_terms, index, 3));
  };
  auto x = [&](std::int32_t index) noexcept {
    return memory.load<double>(indexed_address(chunks, index, 3));
  };

  auto j = jv - jx;
  const auto m = jx + jk;
  for (std::int32_t index = 0; index <= m; ++index, ++j)
    f[static_cast<std::size_t>(index)] =
        j < 0 ? 0.0 : static_cast<double>(ipio2(j));
  for (std::int32_t index = 0; index <= jk; ++index) {
    double sum = 0.0;
    for (std::int32_t inner = 0; inner <= jx; ++inner)
      sum += x(inner) * f[static_cast<std::size_t>(jx + index - inner)];
    q[static_cast<std::size_t>(index)] = sum;
  }
  auto jz = jk;

  double z = 0.0;
  std::int32_t n = 0;
  std::int32_t ih = 0;
  for (;;) {
    std::int32_t index = 0;
    z = q[static_cast<std::size_t>(jz)];
    for (auto inner = jz; inner >= 1; --inner) {
      const auto fw = truncate_or_minimum(0x1p-24 * z);
      iq[static_cast<std::size_t>(index++)] = std::bit_cast<std::uint32_t>(
          truncate_or_minimum(z - 0x1p+24 * static_cast<double>(fw)));
      z = q[static_cast<std::size_t>(inner - 1)] + static_cast<double>(fw);
    }

    z = scale_binary(z, q0);
    z -= 8.0 * std::floor(z * 0x1p-3);
    n = truncate_or_minimum(z);
    z -= static_cast<double>(n);
    ih = 0;
    if (q0 > 0) {
      const auto shift = 24 - q0;
      const auto top = arithmetic_shift_right(
          iq[static_cast<std::size_t>(jz - 1)], static_cast<unsigned>(shift));
      n = add_wrapped(n, std::bit_cast<std::uint32_t>(top));
      iq[static_cast<std::size_t>(jz - 1)] -=
          std::bit_cast<std::uint32_t>(top) << shift;
      ih = arithmetic_shift_right(
          iq[static_cast<std::size_t>(jz - 1)],
          static_cast<unsigned>(23 - q0));
    } else if (q0 == 0) {
      ih = arithmetic_shift_right(iq[static_cast<std::size_t>(jz - 1)], 23);
    } else if (z >= 0.5) {
      ih = 2;
    }

    if (ih > 0) {
      n = add_wrapped(n, 1);
      std::int32_t carry = 0;
      for (index = 0; index < jz; ++index) {
        const auto word = iq[static_cast<std::size_t>(index)];
        if (carry == 0 && word != 0) {
          carry = 1;
          iq[static_cast<std::size_t>(index)] = 0x1000000u - word;
        } else if (carry != 0) {
          iq[static_cast<std::size_t>(index)] = 0xffffffu - word;
        }
      }
      if (q0 > 0) {
        if (q0 == 1)
          iq[static_cast<std::size_t>(jz - 1)] &= 0x7fffff;
        else if (q0 == 2)
          iq[static_cast<std::size_t>(jz - 1)] &= 0x3fffff;
      }
      if (ih == 2) {
        z = 1.0 - z;
        if (carry != 0) z -= scale_binary(1.0, q0);
      }
    }

    if (z == 0.0) {
      std::uint32_t any = 0;
      for (index = jz - 1; index >= jk; --index)
        any |= iq[static_cast<std::size_t>(index)];
      if (any == 0) {
        auto k = 1;
        while (iq[static_cast<std::size_t>(jk - k)] == 0) ++k;
        for (index = jz + 1; index <= jz + k; ++index) {
          f[static_cast<std::size_t>(jx + index)] =
              static_cast<double>(ipio2(jv + index));
          double sum = 0.0;
          for (std::int32_t inner = 0; inner <= jx; ++inner)
            sum += x(inner) *
                   f[static_cast<std::size_t>(jx + index - inner)];
          q[static_cast<std::size_t>(index)] = sum;
        }
        jz += k;
        continue;
      }
    }
    break;
  }

  if (z == 0.0) {
    --jz;
    q0 -= 24;
    while (iq[static_cast<std::size_t>(jz)] == 0) {
      --jz;
      q0 -= 24;
    }
  } else if (precision == 3) {
    z = scale_binary(z, -q0);
    if (z >= 0x1p+24) {
      const auto fw = truncate_or_minimum(0x1p-24 * z);
      iq[static_cast<std::size_t>(jz)] = std::bit_cast<std::uint32_t>(
          truncate_or_minimum(z - 0x1p+24 * static_cast<double>(fw)));
      ++jz;
      q0 += 24;
      iq[static_cast<std::size_t>(jz)] = std::bit_cast<std::uint32_t>(fw);
    } else {
      iq[static_cast<std::size_t>(jz)] =
          std::bit_cast<std::uint32_t>(truncate_or_minimum(z));
    }
  }

  auto fw = scale_binary(1.0, q0);
  for (auto index = jz; index >= 0; --index) {
    q[static_cast<std::size_t>(index)] =
        fw * static_cast<double>(std::bit_cast<std::int32_t>(
                   iq[static_cast<std::size_t>(index)]));
    fw *= 0x1p-24;
  }
  for (auto index = jz; index >= 0; --index) {
    fw = 0.0;
    for (std::int32_t k = 0; k <= jp && k <= jz - index; ++k)
      fw += pio2(k) * q[static_cast<std::size_t>(index + k)];
    fq[static_cast<std::size_t>(jz - index)] = fw;
  }

  if (precision == 0) {
    fw = 0.0;
    for (auto index = jz; index >= 0; --index)
      fw += fq[static_cast<std::size_t>(index)];
    memory.store<double>(result, 0, ih == 0 ? fw : -fw);
  } else if (precision == 1 || precision == 2) {
    fw = 0.0;
    for (auto index = jz; index >= 0; --index)
      fw += fq[static_cast<std::size_t>(index)];
    memory.store<double>(result, 0, ih == 0 ? fw : -fw);
    fw = fq[0] - fw;
    for (std::int32_t index = 1; index <= jz; ++index)
      fw += fq[static_cast<std::size_t>(index)];
    memory.store<double>(result, 8, ih == 0 ? fw : -fw);
  } else if (precision == 3) {
    for (auto index = jz; index >= 1; --index) {
      fw = fq[static_cast<std::size_t>(index - 1)] +
           fq[static_cast<std::size_t>(index)];
      fq[static_cast<std::size_t>(index)] +=
          fq[static_cast<std::size_t>(index - 1)] - fw;
      fq[static_cast<std::size_t>(index - 1)] = fw;
    }
    for (auto index = jz; index >= 2; --index) {
      fw = fq[static_cast<std::size_t>(index - 1)] +
           fq[static_cast<std::size_t>(index)];
      fq[static_cast<std::size_t>(index)] +=
          fq[static_cast<std::size_t>(index - 1)] - fw;
      fq[static_cast<std::size_t>(index - 1)] = fw;
    }
    fw = 0.0;
    for (auto index = jz; index >= 2; --index)
      fw += fq[static_cast<std::size_t>(index)];
    if (ih == 0) {
      memory.store<double>(result, 0, fq[0]);
      memory.store<double>(result, 8, fq[1]);
      memory.store<double>(result, 16, fw);
    } else {
      memory.store<double>(result, 0, -fq[0]);
      memory.store<double>(result, 8, -fq[1]);
      memory.store<double>(result, 16, -fw);
    }
  }
  return n & 7;
}

// f711.
float kernel_cosine_float(double angle) noexcept {
  const auto square = angle * angle;
  const auto fourth_power = square * square;
  const auto sixth_power = square * fourth_power;
  const auto tail =
      square * 0x1.99342e0ee5069p-16 + -0x1.6c087e80f1e27p-10;
  return static_cast<float>(
      0x1p+0 + square * -0x1.ffffffd0c5e81p-2 +
      fourth_power * 0x1.55553e1053a42p-5 + sixth_power * tail);
}

// f712.
float kernel_sine_float(double angle) noexcept {
  const auto square = angle * angle;
  const auto cube = square * angle;
  const auto fourth_power = square * square;
  const auto seventh_power = cube * fourth_power;
  const auto tail =
      square * 0x1.6cd878c3b46a7p-19 + -0x1.a00f9e2cae774p-13;
  return static_cast<float>(
      seventh_power * tail +
      (cube * (square * 0x1.11110896efbb2p-7 +
               -0x1.5555554cbac77p-3) +
       angle));
}

// f1331.
std::int32_t reduce_float_argument(LinearMemory memory, float angle,
                                   std::uint32_t output,
                                   std::uint32_t frame) noexcept {
  const auto bits = std::bit_cast<std::uint32_t>(angle);
  const auto magnitude = bits & 0x7fffffffu;
  if (magnitude <= 1305022426u) {
    const auto promoted = static_cast<double>(angle);
    auto multiple = (promoted * 0x1.45f306dc9c883p-1 + 0x1.8p+52) -
                    0x1.8p+52;
    auto reduced = promoted + multiple * -0x1.921fb5p+0;
    reduced += multiple * -0x1.110b4611a6263p-26;
    auto quadrant = truncate_or_minimum(multiple);
    if (reduced < -0x1.921fb6p-1) {
      multiple -= 1.0;
      reduced = promoted + multiple * -0x1.921fb5p+0;
      reduced += multiple * -0x1.110b4611a6263p-26;
      quadrant = add_wrapped(quadrant, 0xffffffffu);
    } else if (reduced > 0x1.921fb6p-1) {
      multiple += 1.0;
      reduced = promoted + multiple * -0x1.921fb5p+0;
      reduced += multiple * -0x1.110b4611a6263p-26;
      quadrant = add_wrapped(quadrant, 1);
    }
    memory.store<double>(output, 0, reduced);
    return quadrant;
  }
  if (magnitude >= 2139095040u) {
    const auto invalid = static_cast<double>(angle - angle);
    memory.store<double>(output, 0, invalid);
    return 0;
  }
  const auto truncated_bits =
      magnitude - ((magnitude >> 23) - 150u << 23);
  const auto reduced_input =
      static_cast<double>(std::bit_cast<float>(truncated_bits));
  memory.store<double>(frame, 8, reduced_input);
  const auto quadrant = reduce_large_half_pi(
      memory, frame + 8u, frame,
      static_cast<std::int32_t>((magnitude >> 23) - 150u), 1, 0, frame);
  const auto reduced = memory.load<double>(frame);
  memory.store<double>(output, 0, reduced);
  if ((bits & sign_bit) != 0) {
    memory.store<double>(output, 0, -reduced);
    return std::bit_cast<std::int32_t>(
        0u - std::bit_cast<std::uint32_t>(quadrant));
  }
  return quadrant;
}

// f416.
float cosine_float(LinearMemory memory, float angle, std::uint32_t frame,
                   std::uint32_t reduction_frame) noexcept {
  const auto bits = std::bit_cast<std::uint32_t>(angle);
  const auto magnitude = bits & 0x7fffffffu;
  if (magnitude <= 1061752794u) {
    if (magnitude < 964689920u) return 1.0f;
    return kernel_cosine_float(static_cast<double>(angle));
  }
  if (magnitude <= 1081824209u) {
    const auto promoted = static_cast<double>(angle);
    if (magnitude >= 1075235812u) {
      const auto offset = (bits & sign_bit) ? 0x1.921fb54442d18p+1
                                           : -0x1.921fb54442d18p+1;
      return static_cast<float>(
          -kernel_cosine_float(promoted + offset));
    }
    if ((bits & sign_bit) != 0)
      return kernel_sine_float(promoted + 0x1.921fb54442d18p+0);
    return kernel_sine_float(0x1.921fb54442d18p+0 - promoted);
  }
  if (magnitude <= 1088565717u) {
    const auto promoted = static_cast<double>(angle);
    if (magnitude >= 1085271520u) {
      const auto offset = (bits & sign_bit) ? 0x1.921fb54442d18p+2
                                           : -0x1.921fb54442d18p+2;
      return static_cast<float>(kernel_cosine_float(promoted + offset));
    }
    if ((bits & sign_bit) != 0)
      return kernel_sine_float(-0x1.2d97c7f3321d2p+2 - promoted);
    return kernel_sine_float(promoted - 0x1.2d97c7f3321d2p+2);
  }
  if (magnitude >= 2139095040u) return angle - angle;
  const auto quadrant =
      static_cast<std::uint32_t>(
          reduce_float_argument(memory, angle, frame + 8u, reduction_frame)) &
      3u;
  const auto reduced = memory.load<double>(frame, 8);
  switch (quadrant) {
    case 0: return kernel_cosine_float(reduced);
    case 1: return -kernel_sine_float(reduced);
    case 2: return -kernel_cosine_float(reduced);
    default: return kernel_sine_float(reduced);
  }
}

// f417.
float sine_float(LinearMemory memory, float angle, std::uint32_t frame,
                 std::uint32_t reduction_frame) noexcept {
  const auto bits = std::bit_cast<std::uint32_t>(angle);
  const auto magnitude = bits & 0x7fffffffu;
  if (magnitude <= 1061752794u) {
    if (magnitude < 964689920u) return angle;
    return kernel_sine_float(static_cast<double>(angle));
  }
  const auto promoted = static_cast<double>(angle);
  if (magnitude <= 1081824209u) {
    if (magnitude <= 1075235811u) {
      if ((bits & sign_bit) != 0)
        return static_cast<float>(
            -kernel_cosine_float(promoted + 0x1.921fb54442d18p+0));
      return kernel_cosine_float(promoted - 0x1.921fb54442d18p+0);
    }
    const auto offset = (bits & sign_bit) ? 0x1.921fb54442d18p+1
                                         : -0x1.921fb54442d18p+1;
    return static_cast<float>(-kernel_sine_float(promoted + offset));
  }
  if (magnitude <= 1088565717u) {
    if (magnitude <= 1085271519u) {
      if ((bits & sign_bit) != 0)
        return kernel_cosine_float(promoted + 0x1.2d97c7f3321d2p+2);
      return static_cast<float>(
          -kernel_cosine_float(promoted - 0x1.2d97c7f3321d2p+2));
    }
    const auto offset = (bits & sign_bit) ? 0x1.921fb54442d18p+2
                                         : -0x1.921fb54442d18p+2;
    return static_cast<float>(kernel_sine_float(promoted + offset));
  }
  if (magnitude >= 2139095040u) return angle - angle;
  const auto quadrant =
      static_cast<std::uint32_t>(
          reduce_float_argument(memory, angle, frame + 8u, reduction_frame)) &
      3u;
  const auto reduced = memory.load<double>(frame, 8);
  switch (quadrant) {
    case 0: return kernel_sine_float(reduced);
    case 1: return kernel_cosine_float(reduced);
    case 2: return -kernel_sine_float(reduced);
    default: return static_cast<float>(-kernel_cosine_float(reduced));
  }
}

// f1758.
float atan_float(float value) noexcept {
  const auto bits = std::bit_cast<std::uint32_t>(value);
  const auto magnitude = bits & 0x7fffffffu;
  if (magnitude >= 1283457024u) {
    if (magnitude > 2139095040u) return value;
    return std::copysign(0x1.921fb4p+0f, value);
  }
  auto x = value;
  std::uint32_t region;
  if (magnitude <= 1054867455u) {
    if (magnitude < 964689920u) return value;
    region = 0xffffffffu;
  } else {
    x = std::fabs(value);
    if (magnitude <= 1066926079u) {
      if (magnitude <= 1060110335u) {
        x = (2.0f * x - 1.0f) / (2.0f + x);
        region = 0;
      } else {
        x = (x - 1.0f) / (x + 1.0f);
        region = 1;
      }
    } else if (magnitude <= 1075576831u) {
      x = (x - 1.5f) / (1.0f + 1.5f * x);
      region = 2;
    } else {
      x = -1.0f / x;
      region = 3;
    }
  }
  const auto square = x * x;
  const auto fourth = square * square;
  const auto odd =
      fourth * (-0x1.b4248ep-4f * fourth - 0x1.99953p-3f);
  const auto even =
      square * (fourth * (0x1.f9584ap-5f * fourth +
                          0x1.23ea1ap-3f) +
                0x1.555552p-2f);
  if (magnitude <= 1054867455u) {
    return x - x * (odd + even);
  }
  const float atanhi[] = {0x1.0c1524p-1f, 0x1.921fb6p-1f,
                          0x1.dac67cp-1f, 0x1.921fb6p+0f};
  const float atanlo[] = {0x1.7b8e4p-29f, 0x1.0b4612p-25f,
                          0x1.7b8e4p-25f, 0x1.0b4612p-24f};
  const auto residual = (x * (odd + even) - atanlo[region]) - x;
  const auto base = atanhi[region] - residual;
  return std::copysign(base, value);
}

// f1759.
double atan_double(double value) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  const auto magnitude =
      static_cast<std::uint32_t>(bits >> 32) & 0x7fffffffu;
  if (magnitude >= 1141899264u) {
    // The Wasm branch returns the original NaN, retaining its payload and
    // sign; infinities receive the signed pi/2 constant.
    if ((bits & ~sign_bit) > 0x7ff0000000000000ull) return value;
    return std::copysign(0x1.921fb54442d18p+0, value);
  }

  std::uint32_t region;
  auto x = value;
  if (magnitude <= 1071382527u) {
    if (magnitude < 1044381696u) return value;
    region = 0xffffffffu;
  } else {
    x = std::fabs(value);
    if (magnitude <= 1072889855u) {
      if (magnitude <= 1072037887u) {
        x = (2.0 * x - 1.0) / (2.0 + x);
        region = 0;
      } else {
        x = (x - 1.0) / (x + 1.0);
        region = 1;
      }
    } else if (magnitude <= 1073971199u) {
      x = (x - 1.5) / (1.0 + 1.5 * x);
      region = 2;
    } else {
      x = -1.0 / x;
      region = 3;
    }
  }

  const auto square = x * x;
  const auto fourth = square * square;
  const auto odd =
      fourth *
      (fourth *
           (fourth *
                (fourth *
                     (fourth * -0x1.2b4442c6a6c2fp-5 +
                      -0x1.dde2d52defd9ap-5) +
                 -0x1.3b0f2af749a6dp-4) +
             -0x1.c71c6fe231671p-4) +
       -0x1.999999998ebc4p-3);
  const auto even =
      square *
      (fourth *
           (fourth *
                (fourth *
                     (fourth *
                          (fourth * 0x1.0ad3ae322da11p-6 +
                           0x1.97b4b24760debp-5) +
                      0x1.10d66a0d03d51p-4) +
                 0x1.745cdc54c206ep-4) +
             0x1.24924920083ffp-3) +
       0x1.555555555550dp-2);
  if (magnitude <= 1071382527u) return x - x * (odd + even);

  const auto atan_high = std::bit_cast<double>(atan_high_bits[region]);
  const auto atan_low = std::bit_cast<double>(atan_low_bits[region]);
  const auto residual = (x * (odd + even) - atan_low) - x;
  const auto base = atan_high - residual;
  return std::copysign(base, value);
}

// f651.
float atan2_float(float y, float x) noexcept {
  const auto y_bits = std::bit_cast<std::uint32_t>(y);
  const auto x_bits = std::bit_cast<std::uint32_t>(x);
  const auto y_abs = y_bits & 0x7fffffffu;
  const auto x_abs = x_bits & 0x7fffffffu;
  if (!((y_abs < 2139095041u) && (x_abs <= 2139095040u)))
    return y + x;
  if (x_bits == 0x3f800000u) return atan_float(y);
  const auto quadrant = ((x_bits >> 30) & 2u) | (y_bits >> 31);
  if (y_abs == 0) {
    if (quadrant == 2) return 0x1.921fb6p+1f;
    if (quadrant == 3) return -0x1.921fb6p+1f;
    return std::copysign(0.0f, y);
  }
  if (x_abs != 2139095040u) {
    if (x_abs == 0) return std::copysign(0x1.921fb6p+0f, y);
    if (y_abs == 2139095040u || x_abs + 218103808u < y_abs)
      return std::copysign(0x1.921fb6p+0f, y);
    auto result =
        ((quadrant & 2u) != 0 && y_abs + 218103808u < x_abs)
            ? 0.0f
            : atan_float(std::fabs(y / x));
    switch (quadrant) {
      case 0: return result;
      case 1: return -result;
      case 2:
        return 0x1.921fb6p+1f - (result + 0x1.777a5cp-24f);
      default:
        return result + -0x1.921fb6p+1f + 0x1.777a5cp-24f;
    }
  }
  if (y_abs == 2139095040u)
    return std::bit_cast<float>(atan2_quadrant_bits[quadrant]);
  return std::bit_cast<float>(atan2_infinite_x_bits[quadrant]);
}

// f1743.
std::int32_t reduce_half_pi(LinearMemory memory, double angle,
                            std::uint32_t result, std::uint32_t frame) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(angle);
  const auto high_word = static_cast<std::uint32_t>(bits >> 32);
  const auto high_magnitude = high_word & 0x7fffffffu;
  const auto negative = (bits & sign_bit) != 0;
  bool medium = false;

  if (high_magnitude <= 1074752122u) {
    if ((high_word & 1048575u) == 598523u) {
      medium = true;
    } else if (high_magnitude <= 1073928572u) {
      return reduce_near_multiple(memory, angle, result, 0x1.921fb544p+0,
                                  0x1.0b4611a626331p-34, 1, negative);
    } else {
      return reduce_near_multiple(memory, angle, result, 0x1.921fb544p+1,
                                  0x1.0b4611a626331p-33, 2, negative);
    }
  } else if (high_magnitude <= 1075594811u) {
    if (high_magnitude <= 1075183036u) {
      if (high_magnitude == 1074977148u) {
        medium = true;
      } else {
        return reduce_near_multiple(memory, angle, result, 0x1.2d97c7f3p+2,
                                    0x1.90e91a79394cap-33, 3, negative);
      }
    } else if (high_magnitude == 1075388923u) {
      medium = true;
    } else {
      return reduce_near_multiple(memory, angle, result, 0x1.921fb544p+2,
                                  0x1.0b4611a626331p-32, 4, negative);
    }
  } else {
    medium = high_magnitude <= 1094263290u;
  }

  if (medium) {
    auto multiple =
        (angle * 0x1.45f306dc9c883p-1 + 0x1.8p+52) + -0x1.8p+52;
    auto leading = angle + multiple * -0x1.921fb544p+0;
    auto trailing = multiple * 0x1.0b4611a626331p-34;
    const auto first_remainder = leading - trailing;
    auto count = truncate_or_minimum(multiple);
    if (first_remainder < -0x1.921fb54442d18p-1) {
      count = add_wrapped(count, 0xffffffffu);
      multiple += -0x1p+0;
      trailing = multiple * 0x1.0b4611a626331p-34;
      leading = angle + multiple * -0x1.921fb544p+0;
    } else if (first_remainder > 0x1.921fb54442d18p-1) {
      count = add_wrapped(count, 1);
      multiple += 0x1p+0;
      trailing = multiple * 0x1.0b4611a626331p-34;
      leading = angle + multiple * -0x1.921fb544p+0;
    }

    auto reduced = leading - trailing;
    memory.store<double>(result, 0, reduced);
    const auto source_exponent = static_cast<std::int32_t>(high_magnitude >> 20);
    const auto exponent = [](double value) noexcept {
      return static_cast<std::int32_t>(
          (std::bit_cast<std::uint64_t>(value) >> 52) & 2047u);
    };
    if (source_exponent - exponent(reduced) >= 17) {
      const auto second_correction = multiple * 0x1.0b4611a6p-34;
      const auto second_leading = leading - second_correction;
      trailing = multiple * 0x1.3198a2e037073p-69 -
                 ((leading - second_leading) - second_correction);
      reduced = second_leading - trailing;
      memory.store<double>(result, 0, reduced);
      if (source_exponent - exponent(reduced) < 50) {
        leading = second_leading;
      } else {
        const auto third_correction = multiple * 0x1.3198a2ep-69;
        leading = second_leading - third_correction;
        trailing = multiple * 0x1.b839a252049c1p-104 -
                   ((second_leading - leading) - third_correction);
        reduced = leading - trailing;
        memory.store<double>(result, 0, reduced);
      }
    }
    memory.store<double>(result, 8, (leading - reduced) - trailing);
    return count;
  }

  if (high_magnitude >= 2146435072u) {
    const auto invalid = angle - angle;
    memory.store<double>(result, 0, invalid);
    memory.store<double>(result, 8, invalid);
    return 0;
  }

  auto chunk_value =
      std::bit_cast<double>((bits & fraction_bits) | 0x4170000000000000ull);
  const auto chunks = frame + 16u;
  for (std::uint32_t index = 0; index < 2; ++index) {
    const auto chunk = static_cast<double>(truncate_or_minimum(chunk_value));
    memory.store<double>(chunks + (index << 3), 0, chunk);
    chunk_value = (chunk_value - chunk) * 0x1p+24;
  }
  memory.store<double>(frame, 32, chunk_value);
  auto last_chunk = 2u;
  while (memory.load<double>(chunks + (last_chunk << 3)) == 0x0p+0) {
    --last_chunk;
  }
  auto count = reduce_large_half_pi(
      memory, chunks, frame,
      static_cast<std::int32_t>(high_magnitude >> 20) - 1046,
      static_cast<std::int32_t>(last_chunk + 1u), 1, frame);
  const auto leading = memory.load<double>(frame);
  if (negative) {
    memory.store<double>(result, 0, -leading);
    memory.store<double>(result, 8, -memory.load<double>(frame, 8));
    count = std::bit_cast<std::int32_t>(0u - std::bit_cast<std::uint32_t>(count));
  } else {
    memory.store<double>(result, 0, leading);
    memory.store<double>(result, 8, memory.load<double>(frame, 8));
  }
  return count;
}

// f400.
double sine(LinearMemory memory, double angle, std::uint32_t frame) noexcept {
  const auto high_magnitude = magnitude_high_word(angle);
  if (high_magnitude <= 1072243195u) {
    return high_magnitude < 1045430272u ? angle : kernel_sine(angle, 0x0p+0, 0);
  }
  if (high_magnitude >= 2146435072u) return angle - angle;
  const auto quadrant =
      static_cast<std::uint32_t>(
          reduce_half_pi(memory, angle, frame, frame - 48u)) &
      3u;
  const auto leading = memory.load<double>(frame);
  const auto trailing = memory.load<double>(frame, 8);
  switch (quadrant) {
    case 0: return kernel_sine(leading, trailing, 1);
    case 1: return kernel_cosine(leading, trailing);
    case 2: return -kernel_sine(leading, trailing, 1);
    default: return -kernel_cosine(leading, trailing);
  }
}

// f405.
double cosine(LinearMemory memory, double angle, std::uint32_t frame) noexcept {
  const auto high_magnitude = magnitude_high_word(angle);
  if (high_magnitude <= 1072243195u) {
    return high_magnitude < 1044816030u ? 0x1p+0
                                      : kernel_cosine(angle, 0x0p+0);
  }
  const auto invalid = angle - angle;
  if (high_magnitude >= 2146435072u) return invalid;
  const auto quadrant =
      static_cast<std::uint32_t>(
          reduce_half_pi(memory, angle, frame, frame - 48u)) &
      3u;
  const auto leading = memory.load<double>(frame);
  const auto trailing = memory.load<double>(frame, 8);
  switch (quadrant) {
    case 0: return kernel_cosine(leading, trailing);
    case 1: return -kernel_sine(leading, trailing, 1);
    case 2: return -kernel_cosine(leading, trailing);
    default: return kernel_sine(leading, trailing, 1);
  }
}

}  // namespace florr::client::core
