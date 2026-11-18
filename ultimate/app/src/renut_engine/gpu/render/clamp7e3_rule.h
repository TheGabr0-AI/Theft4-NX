// Theft4-NX (U19, 2026-11-19, docs/switch-port/20 section 2.29): which colour targets of a draw get the 7e3 clamp
// (dishonored_renut_clamp_7e3, constant 990's mask: render/draw.cpp SasrtSpecWordsOf). Plain functions of the guest's
// register words, so tools/ultimate/test_clamp7e3_rule.cpp checks them on the PC (D3D12 never reaches the clamp).
#pragma once

#include <cstdint>

namespace renut::gpu::clamp7e3 {

// A 2_10_10_10_FLOAT (7e3) target with colour exponent bias 0: RB_COLOR_INFO format 3, or 12
// (2_10_10_10_FLOAT_AS_16_16_16_16, the same storage), bias bits 20-25 zero.
constexpr bool Is7e3Bias0(uint32_t color_info_word) {
  const uint32_t format = (color_info_word >> 16) & 0xFu;
  return (format == 3u || format == 12u) && ((color_info_word >> 20) & 0x3Fu) == 0u;
}

// RB_BLENDCONTROL's colour part ONE / ADD / ONE (source bits 0-4 = 1, function bits 5-7 = 0, destination bits 8-12 = 1):
// an additive light. The alpha part (bits 16-28) does not matter.
constexpr bool ColourAdditive(uint32_t blend_control) { return (blend_control & 0x1FFFu) == 0x0101u; }

// Colour target i is clamped: a 7e3 target with bias 0, unless skip_additive and its colour blend is additive.
// blend_control: the draw's four RB_BLENDCONTROL words (nullptr: none known, every 7e3 target clamped).
constexpr bool ClampTarget(uint32_t color_info_word, const uint32_t *blend_control, uint32_t i, bool skip_additive) {
  return Is7e3Bias0(color_info_word) && !(skip_additive && blend_control && ColourAdditive(blend_control[i]));
}

}  // namespace renut::gpu::clamp7e3
