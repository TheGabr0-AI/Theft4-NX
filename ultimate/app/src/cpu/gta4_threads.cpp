// Theft4-NX (2026-11-19, U20, docs/switch-port/21-u20-cpu-layout.md): GTA IV's threads by role, placed on the
// console's cores and changed while the game runs.
//
// Why. MAX-B on the console (doc 20 section 2.29), the street: cores 0-2 asked for ~338 % of their 300 % while core 3,
// granted to the process in title takeover (mask 0xF), ran none of the game's threads (banjo_system_core 0: every
// multi-core mask loses core 3). The main thread and [GTA] RenderThread, the frame's chain, wait for a core behind the
// streaming, the RAGE audio engine, the task workers and Renut's shader compiles, all at the same 0x3B. U17-C2 (the
// mixer alone on core 3) gave the street 14.4 fps against 9.4 by freeing cores 0-2, and lost the audio (the mixer, ~1
// core, does not fit in what the system leaves of core 3). The threads moved here are the light ones that do not
// make the audio: what core 3 can hold, measured by the benchmark (t4_bench.cpp) in one session, choice by choice.
//
// How. Each guest thread is classified once on its own thread before its code runs (XThread::Execute's
// RexAppGuestThreadStarting): RAGE's threads by the function sysIpcCreateThread put first in the trampoline's block,
// XAudio's by entry, the main thread by name (gta4_threads_rules.h); host threads by the name they give themselves
// (profiler.cpp's thread hooks). A role's key gives its threads a core mask (t4_core_*) or a priority (t4_prio_*);
// 0 / -1 give back what the thread had when it registered. The guest code and what it computes are untouched: a
// placement only.
#include "gta4_threads.h"
#include "gta4_fpcr.h"

#include <algorithm>
#include <cstdio>
#include <mutex>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/platform.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <rex/system/xthread.h>

#if REX_PLATFORM_SWITCH
#include <switch.h>
extern "C" Result __real_svcSetThreadCoreMask(Handle handle, s32 preferred_core, u32 affinity_mask);
extern "C" unsigned RexSwitchProcessCoreMask(void);
#endif

#define T4_CORE_KEY(name, what)                                                                                     \
  REXCVAR_DEFINE_INT32(t4_core_##name, 0, "Theft4/Threads",                                                         \
                       what " (Switch): 0 the base's mask (cores 0-2), 1 cores 0-2, 2 core 3 only, 3 cores 0-3 "    \
                            "preferring 3, 4 cores 0-3. Applied at once to the running threads")                     \
      .range(0, 4)

T4_CORE_KEY(streamer, "GTA IV's [RAGE] pgStreamer::Worker threads (resource reads and LZX decompression, ~12 % of a core)");
T4_CORE_KEY(diskcache, "GTA IV's [RAGE] DiskCache thread");
T4_CORE_KEY(rage_audio, "GTA IV's [RAGE Audio] - Engine Thread (~27 % of a core in the street; feeds the mixer)");
T4_CORE_KEY(audio_update, "GTA IV's GTA Audio Update thread");
T4_CORE_KEY(task_workers, "GTA IV's sysTaskManager workers (the jobs the main thread waits for, 3 x ~11 %)");
T4_CORE_KEY(anim_workers, "GTA IV's [RAGE] crmtScheduler animation workers");
T4_CORE_KEY(path_server, "GTA IV's PathServerThread (path finding)");
T4_CORE_KEY(particles, "GTA IV's RMPTFX Update thread (particles)");
T4_CORE_KEY(guest_misc, "GTA IV's other threads (network, telemetry, content enumeration, probes, XAPI threads)");
T4_CORE_KEY(xma_decoder, "The SDK's XMA Decoder thread (priority 0x2B: above the system's low threads on core 3)");
T4_CORE_KEY(uam, "deko3d's uam shader compiler thread (base: pinned to core 2, ~9 % of it in the street)");
T4_CORE_KEY(renut_bg, "Renut's background workers: pipeline prebuild, ring cleaner, list writer, spare image chunk "
                      "(base: pinned to core 2)");
T4_CORE_KEY(log_writer, "The log writer thread");
// U33 (docs/switch-port/22 section 18): the mixer as a live layout key, so a benchmark plan compares its placements in
// one launch. U17-C2 (core 3 only) gave the street +53 % fps and lost audio when the mixer took ~1.06 cores; since
// U18-U25 it takes ~0.50 (2.67 ms a 5.33 ms block). gta4_xaudio_supervisor_core3 (U17, read at start) stays as it was.
T4_CORE_KEY(mixer, "GTA IV's XAudio supervisor thread, the mixer (entry 0x82169400, priority 0x2D, ~50 % of a core)");

// U39 (doc 22 section 25): Renut's render thread, which the base pins to core 1 at 0x2C. U38's console run: the XMA
// decoder (0x2B, ~10 % of a core) moved off cores 0-2 took 5.2 % off the frame (U38risk against U38fast), more than its
// CPU share: a thread above the game's 0x3A preempts the main thread wherever it wakes. The render thread is the next
// such thread (40-47 % of core 1); these keys try it at the game's priority and on cores 0-2.
T4_CORE_KEY(host_render, "Renut's render thread (base: core 1 only, 0x2C; 40-47 % of that core in the street)");
REXCVAR_DEFINE_INT32(t4_prio_host_render, -1, "Theft4/Threads",
                     "Renut's render thread's host priority (Switch): -1 the base's 0x2C (above every game thread), 58 "
                     "(0x3A) the main thread's. Applied at once")
    .range(-1, 0x3B);
REXCVAR_DEFINE_INT32(t4_prio_main, -1, "Theft4/Threads",
                     "GTA IV's main thread's host priority (Switch): -1 the base's 0x3B (time-sliced with every game "
                     "thread), 0x38-0x3A runs it before them. Applied at once")
    .range(-1, 0x3B);
REXCVAR_DEFINE_INT32(t4_prio_render, -1, "Theft4/Threads",
                     "GTA IV's [GTA] RenderThread's host priority (Switch): -1 the base's 0x3B, 0x38-0x3A runs it "
                     "before the other game threads. Applied at once")
    .range(-1, 0x3B);
// U27: the main thread joins these each frame (U26 console census: ~9.8 ms a frame waiting on the crmtScheduler join
// sub_82729A08 for ~3.4 ms of work a worker, plus the sysTaskManager jobs). At 0x3B they are rotated every 10 ms on
// cores 0-2 with every other 0x3B thread (the kernel's preemption priority there is 59), so a join waits behind RAGE
// Audio, the streamer and each other; at 0x3A (the main thread's own) a worker runs as soon as it is woken.
REXCVAR_DEFINE_INT32(t4_prio_task_workers, -1, "Theft4/Threads",
                     "GTA IV's sysTaskManager workers' host priority (Switch): -1 the base's 0x3B, 0x3A the main "
                     "thread's (no 10 ms rotation behind the other game threads). Applied at once")
    .range(-1, 0x3B);
REXCVAR_DEFINE_INT32(t4_prio_anim_workers, -1, "Theft4/Threads",
                     "GTA IV's crmtScheduler animation workers' host priority (Switch): -1 the base's 0x3B, 0x3A the "
                     "main thread's. Applied at once")
    .range(-1, 0x3B);
// U38 (doc 22 section 24): the streamer sits on core 3 (CPU+audio's layout, key 2) at 0x3B. Core 3's game threads are
// not time-sliced (its preemption priority is the system's), so a read's wake-up waited behind any 0x3B thread running
// there, and since U34mixR the mixer (0x2D, ~50 % of the core) too. U37 console: B (mixer on core 3) 5.4 s inside reads
// a 15 s at the first streaming against 1.9-3.5 s in A, the training (core 3 at 99.6 %) up to 14.7 s with single reads
// of 2.5-6.3 s: the road gone, textures and NPCs missing. 0x2E: below the mixer, above every 0x3B thread.
REXCVAR_DEFINE_INT32(t4_prio_streamer, -1, "Theft4/Threads",
                     "GTA IV's [RAGE] pgStreamer::Worker threads' host priority (Switch): -1 the base's 0x3B, 0x2E "
                     "(46) above core 3's other game threads (right below the mixer's 0x2D). Applied at once")
    .range(-1, 0x3B);

// U40 (doc 22 section 26): with the mixer and the XMA decoder both on core 3 (U39fast), the decoder's 0x2B preempts the
// mixer's 0x2D ~1,500 times a second and Renut's ring cleaner runs there at 0x2D too: audio delivered 98.6-99.9 % in
// U39fast / U39aggressive against 100 % in U39base (the short crackle of the U39 run). 0x2A puts the mixer above both;
// the decoder answers from its frame cache 90 % of the time and decodes ahead of the mixer's need.
REXCVAR_DEFINE_INT32(t4_prio_mixer, -1, "Theft4/Threads",
                     "GTA IV's XAudio mixer thread's host priority (Switch): -1 the base's (gta4_xaudio_thread_priority, "
                     "0x2D), 42 (0x2A) above the XMA decoder's 0x2B and the ring cleaner's 0x2D. Applied at once")
    .range(-1, 0x3B);

namespace theft4::threads {
namespace {

int CoreModeOf(Role r) {
  switch (r) {
    case Role::kStreamer: return REXCVAR_GET(t4_core_streamer);
    case Role::kDiskCache: return REXCVAR_GET(t4_core_diskcache);
    case Role::kRageAudio: return REXCVAR_GET(t4_core_rage_audio);
    case Role::kAudioUpdate: return REXCVAR_GET(t4_core_audio_update);
    case Role::kTaskWorker: return REXCVAR_GET(t4_core_task_workers);
    case Role::kAnimWorker: return REXCVAR_GET(t4_core_anim_workers);
    case Role::kPathServer: return REXCVAR_GET(t4_core_path_server);
    case Role::kParticles: return REXCVAR_GET(t4_core_particles);
    case Role::kGuestMisc: return REXCVAR_GET(t4_core_guest_misc);
    case Role::kHostXma: return REXCVAR_GET(t4_core_xma_decoder);
    case Role::kHostUam: return REXCVAR_GET(t4_core_uam);
    case Role::kHostBackground: return REXCVAR_GET(t4_core_renut_bg);
    case Role::kHostLog: return REXCVAR_GET(t4_core_log_writer);
    case Role::kMixer: return REXCVAR_GET(t4_core_mixer);  // U33
    case Role::kHostRender: return REXCVAR_GET(t4_core_host_render);  // U39
    default: return 0;  // main, render, XAudio's other threads: never moved by the layout
  }
}

int PriorityOf(Role r) {
  if (r == Role::kMain) return REXCVAR_GET(t4_prio_main);
  if (r == Role::kRender) return REXCVAR_GET(t4_prio_render);
  if (r == Role::kTaskWorker) return REXCVAR_GET(t4_prio_task_workers);
  if (r == Role::kAnimWorker) return REXCVAR_GET(t4_prio_anim_workers);
  if (r == Role::kStreamer) return REXCVAR_GET(t4_prio_streamer);  // U38
  if (r == Role::kHostRender) return REXCVAR_GET(t4_prio_host_render);  // U39
  if (r == Role::kMixer) return REXCVAR_GET(t4_prio_mixer);  // U40
  return -1;
}

struct Entry {
  uint32_t handle;
  Role role;
  char label[32];
  uint32_t entry;
  int32_t game_cpu;
  int32_t base_pref, base_prio;
  uint64_t base_mask;
  bool moved = false, reprio = false;
};

std::mutex g_mutex;
std::vector<Entry> g_threads;

#if REX_PLATFORM_SWITCH
// Under g_mutex. The thread's mask and priority as its role's keys say now; back to its own when they say 0 / -1.
void ApplyLocked(Entry& e, bool log) {
  const int mode = CoreModeOf(e.role);
  const CoreChoice c = CoreModeMask(mode, RexSwitchProcessCoreMask());
  Result core_rc = 0, prio_rc = 0;
  if (c.change) {
    core_rc = __real_svcSetThreadCoreMask(e.handle, c.preferred, c.mask);
    e.moved = R_SUCCEEDED(core_rc) || e.moved;
  } else if (e.moved) {
    core_rc = __real_svcSetThreadCoreMask(e.handle, e.base_pref, u32(e.base_mask));
    if (R_SUCCEEDED(core_rc)) e.moved = false;
  }
  const int want = PriorityOf(e.role);
  if (want >= 0) {
    // U40: the priority before the first change is the one a return to -1 restores (the mixer is registered at 0x3B and
    // takes gta4_xaudio_thread_priority's 0x2D afterwards).
    if (!e.reprio) {
      s32 now = -1;
      if (R_SUCCEEDED(svcGetThreadPriority(&now, e.handle)) && now >= 0) e.base_prio = now;
    }
    prio_rc = svcSetThreadPriority(e.handle, u32(want));
    e.reprio = R_SUCCEEDED(prio_rc) || e.reprio;
  } else if (e.reprio) {
    prio_rc = svcSetThreadPriority(e.handle, u32(e.base_prio));
    if (R_SUCCEEDED(prio_rc)) e.reprio = false;
  }
  if (log || R_FAILED(core_rc) || R_FAILED(prio_rc)) {
    s32 pref = -1, prio = -1;
    u64 mask = 0;
    svcGetThreadCoreMask(&pref, &mask, e.handle);
    svcGetThreadPriority(&prio, e.handle);
    REXLOG_INFO("[threads] {} ({}{}): core {} (key {}){}, priority {}{}: now mask 0x{:X} preferred {} priority 0x{:X} "
                "(it had mask 0x{:X} preferred {} priority 0x{:X})",
                e.label, RoleName(e.role),
                e.entry ? fmt::format(", entry {:08X}, game hw {}", e.entry, e.game_cpu) : std::string(),
                CoreModeText(mode), mode, R_FAILED(core_rc) ? fmt::format(" REFUSED 0x{:X}", core_rc) : std::string(),
                want < 0 ? std::string("the base's") : fmt::format("0x{:X}", want),
                R_FAILED(prio_rc) ? fmt::format(" REFUSED 0x{:X}", prio_rc) : std::string(), mask, pref, prio,
                e.base_mask, e.base_pref, e.base_prio);
  }
}

void Register(uint32_t handle, Role role, const char* label, uint32_t entry, int32_t game_cpu) {
  if (!handle) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = std::find_if(g_threads.begin(), g_threads.end(), [&](const Entry& e) { return e.handle == handle; });
  if (it == g_threads.end()) {
    Entry e{};
    e.handle = handle;
    s32 pref = -1, prio = -1;
    u64 mask = 0;
    svcGetThreadCoreMask(&pref, &mask, handle);
    svcGetThreadPriority(&prio, handle);
    e.base_pref = pref, e.base_mask = mask, e.base_prio = prio;
    g_threads.push_back(e);
    it = g_threads.end() - 1;
  }
  it->role = role;
  std::snprintf(it->label, sizeof(it->label), "%s", label ? label : "?");
  it->entry = entry;
  it->game_cpu = game_cpu;
  ApplyLocked(*it, true);
}
#endif

}  // namespace

void ApplyLayout() {
#if REX_PLATFORM_SWITCH
  std::lock_guard<std::mutex> lock(g_mutex);
  for (Entry& e : g_threads) {
    const bool moves = CoreModeOf(e.role) != 0 || PriorityOf(e.role) >= 0;
    ApplyLocked(e, moves || e.moved || e.reprio);
  }
#endif
}

std::vector<ThreadInfo> Snapshot() {
  std::vector<ThreadInfo> out;
#if REX_PLATFORM_SWITCH
  std::lock_guard<std::mutex> lock(g_mutex);
  for (const Entry& e : g_threads) {
    ThreadInfo t;
    t.handle = e.handle;
    t.role = e.role;
    t.label = e.label;
    t.entry = e.entry;
    t.game_cpu = e.game_cpu;
    t.base_prio = e.base_prio, t.base_pref = e.base_pref, t.base_mask = e.base_mask;
    s32 pref = -1, prio = -1;
    u64 mask = 0;
    svcGetThreadCoreMask(&pref, &mask, e.handle);
    svcGetThreadPriority(&prio, e.handle);
    t.prio = prio, t.pref = pref, t.mask = mask;
    out.push_back(std::move(t));
  }
#endif
  return out;
}

std::string LayoutSummary() {
  std::string s = fmt::format(
      "keys: streamer {} diskcache {} rage_audio {} audio_update {} task_workers {} anim_workers {} path_server {} "
      "particles {} guest_misc {} xma_decoder {} uam {} renut_bg {} log_writer {} mixer {} prio_main {} prio_render {} "
      "prio_task_workers {} prio_anim_workers {} prio_streamer {} host_render {} prio_host_render {} prio_mixer {}",
      REXCVAR_GET(t4_core_streamer), REXCVAR_GET(t4_core_diskcache), REXCVAR_GET(t4_core_rage_audio),
      REXCVAR_GET(t4_core_audio_update), REXCVAR_GET(t4_core_task_workers), REXCVAR_GET(t4_core_anim_workers),
      REXCVAR_GET(t4_core_path_server), REXCVAR_GET(t4_core_particles), REXCVAR_GET(t4_core_guest_misc),
      REXCVAR_GET(t4_core_xma_decoder), REXCVAR_GET(t4_core_uam), REXCVAR_GET(t4_core_renut_bg),
      REXCVAR_GET(t4_core_log_writer), REXCVAR_GET(t4_core_mixer), REXCVAR_GET(t4_prio_main), REXCVAR_GET(t4_prio_render),
      REXCVAR_GET(t4_prio_task_workers), REXCVAR_GET(t4_prio_anim_workers), REXCVAR_GET(t4_prio_streamer),
      REXCVAR_GET(t4_core_host_render), REXCVAR_GET(t4_prio_host_render), REXCVAR_GET(t4_prio_mixer));
#if REX_PLATFORM_SWITCH
  s += " | applied:";
  for (const ThreadInfo& t : Snapshot())
    s += fmt::format(" {}[{}]=mask 0x{:X}/pref {}/prio 0x{:X};", t.label, RoleName(t.role), t.mask, t.pref, t.prio);
#else
  s += " | applied: (the layout acts on the Switch only)";
#endif
  return s;
}

}  // namespace theft4::threads

#if REX_PLATFORM_SWITCH
using namespace theft4::threads;

// profiler.cpp's thread hooks: a host thread that named itself; guest threads are registered at their start.
void Gta4ThreadNamed(u32 handle, const char* name) {
  if (IsGuestName(name)) return;
  const Role role = HostRole(name);
  if (role != Role::kOther) Register(handle, role, name, 0, -1);
}

void Gta4ThreadClosed(u32 handle) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_threads.erase(std::remove_if(g_threads.begin(), g_threads.end(), [&](const Entry& e) { return e.handle == handle; }),
                  g_threads.end());
}

// XThread::Execute, on the new guest thread before its first guest instruction.
extern "C" void RexAppGuestThreadStarting(uint32_t entry, uint32_t context, uint8_t* base, const char* name,
                                          uint32_t game_cpu) {
  (void)base;
  uint32_t rage_func = 0;
  if (entry == kRageTrampoline && context) {
    if (auto* runtime = rex::Runtime::instance(); runtime && runtime->memory())
      rage_func = rex::memory::load_and_swap<uint32_t>(runtime->memory()->TranslateVirtual<const uint8_t*>(context));
  }
  const Role role = GuestRole(entry, rage_func, name);
  theft4::fpcr::SetThreadClass(FpcrClass(role));  // U23: gta4_fpcr_one_mode's class, on this thread
  char label[32];
  if (const char* l = RoleLabel(role))
    std::snprintf(label, sizeof(label), "%s", l);
  else if (role == Role::kGuestMisc)
    std::snprintf(label, sizeof(label), "G %08X", rage_func ? rage_func : entry);
  else
    std::snprintf(label, sizeof(label), "%s", name ? name : "?");
  if (role != Role::kMain) {
    if (auto* thread = rex::system::XThread::GetCurrentThread())
      thread->set_name(label);  // the profiler's line names the role (Gta4ThreadNamed skips these names)
  }
  Register(threadGetCurHandle(), role, label, rage_func ? rage_func : entry, int32_t(game_cpu));
}
#else
void Gta4ThreadNamed(uint32_t, const char*) {}
void Gta4ThreadClosed(uint32_t) {}
#endif
