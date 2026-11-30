// Theft4-NX (2026-11-13, docs/switch-port/20 section 2.14): GTA IV's job workers poll their job's queue without ever
// giving up the core.
//
// sub_828E2350 is the loop of each of the game's three job worker threads (run U8-B's stack samples: more than half of
// their active samples in it and in the spinlock it takes, about 45 % of a core in all, on the three cores the game
// shares with the audio mixer and the main thread). Each pass takes the spinlock at 0x8312F23C (sub_82221358: a
// compare-and-swap, then a counting delay of 8 to 1,024 steps, never a yield), claims up to *0x82A939D4 items from the
// shared index at 0x83130250 against the job's total (*(*(ctx+20)+8)), releases the lock, runs the claimed items
// (sub_828E1F68) and goes round again until the job's byte +12 says it is over. With nothing left to claim a worker goes
// straight back to the lock: three of them do, on three cores the 360 gave six hardware threads.
//
// This hook is the generated function's own statements (app/generated/renut_recomp.140.cpp, same macros and the same
// compile definitions: BANJO_HOT_SOURCES and the CPU rounds' definitions, app/CMakeLists.txt), so every guest load,
// store, call and register is as the original makes them, plus one host call: when a pass claimed nothing and the job is
// still open, rex::thread::MaybeYield() (the SDK's polling-wait policy, switch_yield_backoff: a yield, then 100 us sleeps
// for a thread that keeps polling). The guest sees only time pass, as when its thread is not scheduled. The function is
// reached only through the function table (no generated code calls it directly), so this strong definition replaces the
// weak sub_828E2350 at link time and no generated file changes. gta4_job_poll_yield = false: the original loop.
#include "renut_pch.h"

#include <atomic>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/thread.h>
#include <rex/runtime.h>
#include <rex/system/thread_state.h>

#if defined(__aarch64__)
#include <arm_acle.h>
#elif defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

REXCVAR_DEFINE_BOOL(gta4_job_poll_yield, true, "Theft4/CPU",
                    "GTA IV's job workers (sub_828E2350): a pass that claims no item of a job still open gives up the "
                    "core (rex::thread::MaybeYield, switch_yield_backoff) before polling again; false: the original "
                    "loop, which polls without pause")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// Theft4-NX (U43, docs/switch-port/22 section 29.5): the main thread runs the rest of the job it waits for. The job is
// RAGE's physics broadphase: sub_828E4288 (the main thread) appends collision pairs to it (48-byte entries at
// *(*(job+20)+0), the count at +8) while sub_828E2500 has started *0x82A939D0 tasks running sub_828E2350 (above), which
// claim them; then it closes the job (byte +12 = 1) and sub_828E35D0 waits for all the tasks (sub_827EE320 ->
// WaitForMultipleObjects, wait-all) before its post-pass. U41's wait census: the main thread waited ~24 % of its time on
// those tasks, two waits a frame each. With this key that wait first claims pairs exactly as a task does (the same
// spin lock sub_82221358 at 0x8312F23C, the same index 0x83130250 and chunk *0x82A939D4, the same calls of
// sub_828E1F68(job, entry +0, +8, +16)) until none is left, then waits for the tasks' last claims. A fourth worker on
// the thread that would otherwise sleep: the pairs' work is unchanged, only which thread runs which pairs (the three
// tasks already run them on any of three threads). The thread's guest registers are kept and put back whole, and the
// host's FP control register too. Live, off by default; the U43 presets turn it on (U43nohelp: off).
REXCVAR_DEFINE_BOOL(t4_main_helps_jobs, false, "Theft4/U43",
                    "GTA IV's main thread runs the remaining physics pairs of the job it waits for (its tasks' claim "
                    "loop on its own thread) instead of sleeping until the three task workers finish them");

REX_EXTERN(__imp__sub_828E1F68);
REX_EXTERN(__imp__sub_82221358);

#if defined(__SWITCH__)
// Theft4-NX (2026-11-14, U9): the SDK's semaphores (ultimate/sdk/src/core/threading_posix.cpp, threading_posix.cpp is
// the Switch's threading only); named in the same start-up line, so a console log says which wait the run had.
REXCVAR_DECLARE(bool, thread_semaphore_address_wait);
#endif

namespace {
std::atomic<bool> g_logged{false};
std::atomic<uint32_t> g_job{0};  // U43: the job the tasks last ran (sub_828E2350's r29)
std::atomic<uint64_t> g_helps{0}, g_helped_pairs{0};

bool YieldOn() {
  static const bool on = REXCVAR_GET(gta4_job_poll_yield);
  if (!g_logged.exchange(true, std::memory_order_relaxed)) {
    REXLOG_INFO("[gta4] job workers' poll loop (sub_828E2350): {}", on ? "an idle pass yields (gta4_job_poll_yield)"
                                                                       : "the original loop (gta4_job_poll_yield off)");
#if defined(__SWITCH__)
    REXLOG_INFO("[gta4] semaphores: {}", REXCVAR_GET(thread_semaphore_address_wait)
                                             ? "address waits, a release hands its units over (thread_semaphore_address_wait)"
                                             : "the condition variable (thread_semaphore_address_wait off)");
#endif
  }
  return on;
}
}  // namespace

REX_HOOK_RAW(sub_828E2350) {
	REX_FUNC_PROLOGUE();
	REX_R1_LOCAL();
	PPCXERRegister xer{};
	PPCCRRegister cr6{};
	PPCRegister r25{};
	PPCRegister r26{};
	PPCRegister r27{};
	PPCRegister r28{};
	PPCRegister r29{};
	PPCRegister r30{};
	PPCRegister r31{};
	uint32_t ea{};
	const bool yield = YieldOn();
	REX_DEAD_DEF(r12, ctx.r12.u64 = ctx.lr);
	ctx.lr = 0x828E2358;
	ea = -144 + r1l.u32;
	REX_CHAIN_STORE(REX_STORE_U32(ea, r1l.u32));
	r1l.u32 = ea; REX_R1_SYNC();
	r25.s64 = 0;
	r29.u64 = REX_LOAD_D_U32(ctx.r3.u32, 68);
	g_job.store(r29.u32, std::memory_order_relaxed);  // U43: t4_main_helps_jobs
	ctx.r8.s64 = -2095906816;
	ctx.r11.u64 = r25.u64;
	ctx.r10.u64 = r25.u64;
	ctx.r9.s64 = 1;
	r26.s64 = -2102853632;
	r27.s64 = -2095906816;
	r28.s64 = ctx.r8.s64 + -3524;
loc_828E2380:
	REX_LOOP_BARRIER();
	ctx.r9.u64 = ctx.r9.u32 & 0xFF;
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	if (!cr6.eq) goto loc_828E2394;
	cr6.compare<int32_t>(ctx.r10.s32, 0, xer);
	if (!cr6.gt) goto loc_828E242C;
loc_828E2394:
	ctx.r9.u64 = REX_LOAD_D_U32(r29.u32, 20);
	ctx.r8.u64 = ((uint32_t)(ctx.r11.u32 << 1));
	cr6.compare<int32_t>(ctx.r10.s32, 0, xer);
	ctx.r11.u64 = ctx.r11.u64 + ctx.r8.u64;
	ctx.r11.u64 = ((uint32_t)(ctx.r11.u32 << 4));
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r9.u32, 0);
	ctx.r11.u64 = ctx.r11.u64 + ctx.r9.u64;
	if (!cr6.gt) goto loc_828E23E0;
	r31.s64 = ctx.r11.s64 + 8;
	r30.u64 = ctx.r10.u64;
loc_828E23BC:
	REX_LOOP_BARRIER();
	ctx.r3.u64 = r29.u64;
	ctx.r6.u64 = REX_LOAD_D_U32(r31.u32, 8);
	ctx.r5.u64 = REX_LOAD_D_U32(r31.u32, 0);
	ctx.r4.u64 = REX_LOAD_D_U32(r31.u32, -8);
	ctx.lr = 0x828E23D0;
	__imp__sub_828E1F68(ctx, base); REX_R1_ASSUMED();
	r30.s64 = r30.s64 + -1;
	r31.s64 = r31.s64 + 48;
	cr6.compare<uint32_t>(r30.u32, 0, xer);
	if (!cr6.eq) goto loc_828E23BC;
loc_828E23E0:
	ctx.r3.u64 = r28.u64;
	ctx.lr = 0x828E23E8;
	__imp__sub_82221358(ctx, base); REX_R1_KEEP();
	ctx.r10.u64 = REX_LOAD_D_U32(r29.u32, 20);
	ctx.r11.u64 = REX_LOAD_D_U32(r27.u32, 592);
	ctx.r9.u64 = REX_LOAD_D_U32(r26.u32, 14804);
	ctx.r10.u64 = REX_LOAD_D_U32(ctx.r10.u32, 8);
	ctx.r10.u64 = ctx.r10.u64 - ctx.r11.u64;
	cr6.compare<int32_t>(ctx.r10.s32, ctx.r9.s32, xer);
	if (cr6.lt) goto loc_828E2408;
	ctx.r10.u64 = ctx.r9.u64;
loc_828E2408:
	ctx.r9.u64 = ctx.r11.u64 + ctx.r10.u64;
	REX_STORE_D_U32_C(r27.u32, 592, ctx.r9.u32);
	std::atomic_thread_fence(std::memory_order_acq_rel);
	REX_STORE_D_U32_C(r28.u32, 0, r25.u32);
	ctx.r9.u64 = REX_LOAD_D_U32(r29.u32, 20);
	ctx.r9.u64 = REX_LOAD_D_U8(ctx.r9.u32, 12);
	ctx.r9.u64 = ctx.r9.u32 == 0 ? 32 : __builtin_clz(ctx.r9.u32);
	ctx.r9.u64 = ((ctx.r9.u32 >> 5) & 0x1u);
	// Theft4-NX: the only addition. Nothing claimed (r10 <= 0) and the job still open (r9 = 1, its byte +12 zero): the next
	// pass would only take the lock again. Give the core to whoever has work first (the lock is released above).
	if (yield && ctx.r10.s32 <= 0 && ctx.r9.u32 != 0)
		rex::thread::MaybeYield();
	goto loc_828E2380;
loc_828E242C:
	r1l.s64 = r1l.s64 + 144; REX_R1_SYNC();
	return;
}

// U43 (t4_main_helps_jobs, above): the SDK calls this on a guest thread about to block in a multiple wait
// (xboxkrnl_threading.cpp), with its guest context bound. Only the physics job's own wait helps: a wait for all
// (wait type 0) of exactly the job's tasks, while the job is closed (its producer is done: the thread waiting is the
// producer) and has pairs nobody claimed yet.
extern "C" void RexAppBeforeMultiWait(uint32_t count, uint32_t wait_type) {
  static thread_local bool inside = false;  // a pair's own waits do not help again
  if (wait_type != 0 || inside || !REXCVAR_GET(t4_main_helps_jobs))
    return;
  const uint32_t job = g_job.load(std::memory_order_relaxed);
  rex::runtime::ThreadState* ts = job ? rex::runtime::ThreadState::Get() : nullptr;
  PPCContext* guest = ts ? ts->context() : nullptr;
  rex::Runtime* runtime = guest ? rex::Runtime::instance() : nullptr;
  uint8_t* base = runtime ? runtime->virtual_membase() : nullptr;
  if (!base)
    return;
  PPCContext& ctx = *guest;
  constexpr uint32_t kTaskCount = 0x82A939D0u, kChunk = 0x82A939D4u, kIndex = 0x83130250u, kLock = 0x8312F23Cu;
  if (count != REX_LOAD_D_U32(kTaskCount, 0))
    return;
  const uint32_t desc = REX_LOAD_D_U32(job, 20);
  if (!desc || REX_LOAD_D_U8(desc, 12) == 0 || int32_t(REX_LOAD_D_U32(desc, 8) - REX_LOAD_D_U32(kIndex, 0)) <= 0)
    return;
  inside = true;
  const PPCContext saved = ctx;  // every guest register as the wait's caller left them
#if defined(__aarch64__)
  const unsigned fpcr = __builtin_aarch64_get_fpcr();
#elif defined(__x86_64__) || defined(_M_X64)
  const unsigned mxcsr = _mm_getcsr();
#endif
  uint64_t pairs = 0;
  for (;;) {
    // sub_828E2350's claim, statement for statement: the lock, min(count - index, chunk) from the index, the index
    // moved on, a full fence, the lock released.
    ctx.r3.u64 = kLock;
    ctx.lr = 0x828E23E8;
    __imp__sub_82221358(ctx, base);
    const uint32_t first = REX_LOAD_D_U32(kIndex, 0);
    int32_t n = int32_t(REX_LOAD_D_U32(REX_LOAD_D_U32(job, 20), 8) - first);
    const int32_t chunk = int32_t(REX_LOAD_D_U32(kChunk, 0));
    if (!(n < chunk))
      n = chunk;
    if (n > 0)
      REX_STORE_D_U32_C(kIndex, 0, first + uint32_t(n));
    std::atomic_thread_fence(std::memory_order_acq_rel);
    REX_STORE_D_U32_C(kLock, 0, 0u);
    if (n <= 0)
      break;
    // The claimed pairs, as the task runs them (48-byte entries; r3 the job, r4-r6 the entry's words 0, 8, 16).
    uint32_t entry = REX_LOAD_D_U32(REX_LOAD_D_U32(job, 20), 0) + first * 48u;
    for (int32_t i = 0; i < n; ++i, entry += 48) {
      ctx.r3.u64 = job;
      ctx.r4.u64 = REX_LOAD_D_U32(entry, 0);
      ctx.r5.u64 = REX_LOAD_D_U32(entry, 8);
      ctx.r6.u64 = REX_LOAD_D_U32(entry, 16);
      ctx.lr = 0x828E23D0;
      __imp__sub_828E1F68(ctx, base);
      ctx.r1 = saved.r1;  // as the task's loop, each call from the same frame
    }
    pairs += uint64_t(n);
  }
  ctx = saved;
#if defined(__aarch64__)
  __builtin_aarch64_set_fpcr(fpcr);
#elif defined(__x86_64__) || defined(_M_X64)
  _mm_setcsr(mxcsr);
#endif
  inside = false;
  const uint64_t helps = g_helps.fetch_add(1, std::memory_order_relaxed) + 1;
  const uint64_t total = g_helped_pairs.fetch_add(pairs, std::memory_order_relaxed) + pairs;
  if ((helps & (helps - 1)) == 0 || helps % 20000 == 0)
    REXLOG_INFO("[gta4] U43 main thread helped its physics tasks {} times, {} pairs run on it (t4_main_helps_jobs)",
                helps, total);
}