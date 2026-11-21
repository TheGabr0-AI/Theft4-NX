// Theft4-NX (U25, 2026-11-21): hand-written natives of GTA IV's RAGE Audio engine thread. Included by
// banjo_hand_natives.h inside namespace banjo::hand, after gta4_audio_nx.h (its anx_detail helpers).
//
// sub_82896E28 (hand.txt id=rage_slots calls=828A0A38): a voice's 3D parameters for the active listener slots.
// U24's console profile (2 ms sampler, the street): 10.9 % of the RageAudio thread (43 % of a core). Its listing:
//   for k in 0..4: w = the word at env + 4 * (X + 1376 + 4k) (X: the word at [r13 + 0] + 1712, the thread's index);
//     active when w's BITS are not 0 and the voice's slot mask (byte 211) has bit k: memcpy(stack copy k, voice, 224),
//     weight[k] = w as a float, sub_828A0A38(env, copy k, k); inactive: weight[k] = the constant at 0x82000BFC;
//   then sub_828969B0(env, voice, weights, count, copies). With count == 1 that one takes the first weight that is not
//   (fcmpu) the constant, runs sub_82896118(voice, copy) and memcpy(voice, copy, 224), returning the voice in r3.
//   82896118 only stores within the voice's first 216 bytes and calls nothing: the memcpy after it overwrites all of
//   it (dead). The profile's samples: none in 828969B0's mixing path, 26 in 82896118, ~31 in the two memcpys.
// The native, for that case only (one active slot whose weight is not the constant): sub_828A0A38 run on the voice
// itself (no copy in, no dead field copy, no copy out), r3 = the voice. What the guest sees is the same: the voice's
// 224 bytes as the copy's would be, r3; the stack below the caller's SP (the copies, the weights) is dead. It rests on
// 828A0A38 reading and writing its block only through r4 (the voice is on 828AA448's stack, not reachable otherwise):
// gta4_hand_rage_slots_verify (a PC key) runs both forms on every call and compares the 224 bytes. Every other case
// (no slot, several, a weight equal to the constant, a NaN constant) declines: the generated copy runs.
#pragma once

namespace rage_detail {
bool SlotsVerifyKey();                                  // banjo_hot_guest.cpp: gta4_hand_rage_slots_verify
void SlotsMismatch(uint32_t voice, uint32_t k, uint32_t first_byte);
void SlotsCount(bool native);                           // calls the native took / declined (the 10 s line)
void SlotsNoise();                                      // verify: two runs of the original's form differed
}  // namespace rage_detail

namespace n_rage_slots {

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace anx_detail;
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    return false;  // the guard's logged forms run the generated copy
  } else {
    if (!On(kRageSlots)) [[unlikely]]
      return false;
    const uint32_t env = ctx.r3.u32, voice = ctx.r4.u32;
    const uint32_t x = L32(base, L32(base, ctx.r13.u32) + 1712u);
    const uint8_t mask = L8(base, voice + 211u);
    uint32_t count = 0, slot = 0;
    for (uint32_t k = 0; k < 5; ++k) {
      const uint32_t w = L32(base, env + 4u * (x + 1376u + 4u * k));
      if (w != 0 && (mask & (1u << k))) {
        ++count;
        slot = k;
      }
    }
    const float c = LF(base, 0x82000BFCu);
    float w;
    {
      const uint32_t bits = L32(base, env + 4u * (x + 1376u + 4u * slot));
      std::memcpy(&w, &bits, 4);
    }
    // 828969B0's search: the first weight != c (fcmpu: a NaN weight counts as found); an inactive slot's c == c.
    if (count != 1 || c != c || !(w != c)) {
      rage_detail::SlotsCount(false);
      return false;
    }
    const uint64_t sp = ctx.r1.u64;
    const uint32_t frame = uint32_t(sp) - 1344u;  // the original's frame: 828A0A38's own sits below it
    if (rage_detail::SlotsVerifyKey()) [[unlikely]] {
      // The original's form on its stack copy (frame + 112 + 224 k), then the voice in place; the bytes compared, the
      // original's kept. 828A0A38 runs twice: a PC test key.
      uint8_t before[224], copy_out[224];
      std::memcpy(before, ::banjo::hot::Raw(base, voice), 224);
      const uint32_t copy = frame + 112u + 224u * slot;
      std::memcpy(::banjo::hot::Raw(base, copy), before, 224);
      ctx.r1.u64 = frame;
      ctx.r3.u64 = env, ctx.r4.u64 = copy, ctx.r5.u64 = slot;
      ctx.lr = 0x82896ED4;
      C::sub_828A0A38(ctx, base, s);
      std::memcpy(copy_out, ::banjo::hot::Raw(base, copy), 224);
      const bool voice_untouched = std::memcmp(before, ::banjo::hot::Raw(base, voice), 224) == 0;
      // Then the voice in place, then the original's form again on a second copy. 828A0A38 reads state other threads
      // write (the listener, the environment), so two runs of the SAME form can differ (U25 PC: 167 in 1,005,000): the
      // in-place result counts as a mismatch only when it differs from both of its neighbours in time; the two
      // copies' difference is counted as that noise.
      ctx.r1.u64 = frame;
      ctx.r3.u64 = env, ctx.r4.u64 = voice, ctx.r5.u64 = slot;
      ctx.lr = 0x82896ED4;
      C::sub_828A0A38(ctx, base, s);
      uint8_t in_place[224];
      std::memcpy(in_place, ::banjo::hot::Raw(base, voice), 224);
      const uint32_t copy2 = frame + 112u + 224u * ((slot + 1u) % 5u);
      std::memcpy(::banjo::hot::Raw(base, copy2), before, 224);
      ctx.r1.u64 = frame;
      ctx.r3.u64 = env, ctx.r4.u64 = copy2, ctx.r5.u64 = slot;
      ctx.lr = 0x82896ED4;
      C::sub_828A0A38(ctx, base, s);
      const uint8_t* copy2_out = ::banjo::hot::Raw(base, copy2);
      if (std::memcmp(copy2_out, copy_out, 224) != 0) rage_detail::SlotsNoise();
      uint32_t first = 0xFFFFFFFFu;
      if (std::memcmp(in_place, copy2_out, 224) != 0)
        for (uint32_t i = 0; i < 224 && first == 0xFFFFFFFFu; ++i)
          if (in_place[i] != copy_out[i]) first = i;
      if (!voice_untouched || first != 0xFFFFFFFFu)
        rage_detail::SlotsMismatch(voice, slot, voice_untouched ? first : 0xFFFFFFFEu);
      std::memcpy(::banjo::hot::Raw(base, voice), copy_out, 224);
      ::banjo::hot::Card(base, voice, 224);
    } else {
      ctx.r1.u64 = frame;
      ctx.r3.u64 = env, ctx.r4.u64 = voice, ctx.r5.u64 = slot;
      ctx.lr = 0x82896ED4;  // the original's return address after its bl 828A0A38
      C::sub_828A0A38(ctx, base, s);
    }
    ctx.r1.u64 = sp;
    ctx.r3.u64 = voice;  // memcpy's result in the original
    rage_detail::SlotsCount(true);
    return true;
  }
}

}  // namespace n_rage_slots
