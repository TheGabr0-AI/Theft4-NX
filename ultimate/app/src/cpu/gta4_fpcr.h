// Theft4-NX (U23): gta4_fpcr_one_mode, the flush mode kept on by thread class (gta4_fpcr.cpp, rex/ppc/context.h).
#pragma once

namespace theft4::fpcr {

void Init();                             // the key read, its change callback registered (once)
void SetThreadClass(unsigned char c);    // on the thread itself: 1 mixer, 2 other audio, 3 the rest

}  // namespace theft4::fpcr
