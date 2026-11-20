// Theft4-NX (2026-11-19, U20, docs/switch-port/21-u20-cpu-layout.md): GTA IV's threads by role, and the core mask a
// layout choice asks for. Pure functions (no platform calls): tools/ultimate/test_gta4_threads_rules.cpp tests them on
// the host.
//
// The roles come from the game's own thread creations (U20, read from the generated code and the image):
// sysIpcCreateThread (sub_827DAF00) passes CreateThread the trampoline 0x827DADF0 and a block whose first word is the
// thread's function; the names below are the strings the game passes it (r7), read from the image at those addresses.
#pragma once

#include <cstdint>
#include <cstring>

namespace theft4::threads {

enum class Role : uint8_t {
  kOther = 0,     // a host thread the layout never moves
  kMain,          // "Main XThread": the game's update
  kRender,        // [GTA] RenderThread (0x82193B80, Xenon hw 3): builds the frame's draws
  kMixer,         // XAudio supervisor (0x82169400): the mixer, ~1 core
  kXAudioPeon,    // XAudio's other processing threads (0x821694C8)
  kRageAudio,     // [RAGE Audio] - Engine Thread (0x828935C0, hw 5): ~27 % of a core in the street
  kAudioUpdate,   // GTA Audio Update (0x8221D838, hw 5)
  kStreamer,      // [RAGE] pgStreamer::Worker (0x827DE808): reads and LZX-decompresses resources, ~12 %
  kDiskCache,     // [RAGE] DiskCache (0x827DB8B0, hw 2)
  kTaskWorker,    // sysTaskManager workers (0x827EE518): the jobs the main thread waits for, 3 x ~11 %
  kAnimWorker,    // [RAGE] crmtScheduler[%d] (0x8272A710): animation workers
  kPathServer,    // PathServerThread (0x822A0720)
  kParticles,     // RMPTFX Update (0x821966D0, hw 1)
  kGuestMisc,     // every other guest thread (net, telemetry, content enumeration, probes, XAPI threads)
  kHostRender,    // Renut's render thread (pinned to core 1 by the base: never moved here)
  kHostXma,       // the SDK's XMA Decoder
  kHostUam,       // deko3d's uam shader compiler thread
  kHostBackground,// Renut's background workers (pipeline prebuild, ring cleaner, list writer, spare image chunk)
  kHostLog,       // the log writer
  kCount
};

inline const char* RoleName(Role r) {
  static const char* const kNames[] = {"other",      "main",      "render",       "mixer",       "xaudio",
                                       "rage_audio", "audio_upd", "streamer",     "diskcache",   "task_worker",
                                       "anim_worker", "path",     "particles",    "guest_misc",  "host_render",
                                       "xma",        "uam",       "renut_bg",     "log"};
  static_assert(sizeof(kNames) / sizeof(kNames[0]) == size_t(Role::kCount), "a name per role");
  return size_t(r) < size_t(Role::kCount) ? kNames[size_t(r)] : "?";
}

// The thread label the profiler shows (at most 15 characters survive the host's thread name).
inline const char* RoleLabel(Role r) {
  switch (r) {
    case Role::kRender: return "T4 Render";
    case Role::kMixer: return "T4 Mixer";
    case Role::kXAudioPeon: return "T4 XAudio";
    case Role::kRageAudio: return "T4 RageAudio";
    case Role::kAudioUpdate: return "T4 AudioUpd";
    case Role::kStreamer: return "T4 Streamer";
    case Role::kDiskCache: return "T4 DiskCache";
    case Role::kTaskWorker: return "T4 TaskWkr";
    case Role::kAnimWorker: return "T4 AnimWkr";
    case Role::kPathServer: return "T4 Path";
    case Role::kParticles: return "T4 Particles";
    default: return nullptr;  // the name it has (main, misc, host threads)
  }
}

constexpr uint32_t kRageTrampoline = 0x827DADF0;  // sysIpcCreateThread's CreateThread entry
constexpr uint32_t kXAudioSupervisor = 0x82169400;
constexpr uint32_t kXAudioPeon = 0x821694C8;

// A guest thread's role: its entry, the RAGE function (the first word of the trampoline's block; 0 for any other
// entry) and its XThread name so far.
inline Role GuestRole(uint32_t entry, uint32_t rage_func, const char* xthread_name) {
  if (xthread_name && std::strncmp(xthread_name, "Main XThread", 12) == 0) return Role::kMain;
  if (entry == kXAudioSupervisor) return Role::kMixer;
  if (entry == kXAudioPeon) return Role::kXAudioPeon;
  if (entry == kRageTrampoline) {
    switch (rage_func) {
      case 0x82193B80: return Role::kRender;
      case 0x828935C0: return Role::kRageAudio;
      case 0x8221D838: return Role::kAudioUpdate;
      case 0x827DE808: return Role::kStreamer;
      case 0x827DB8B0: return Role::kDiskCache;
      case 0x827EE518: return Role::kTaskWorker;
      case 0x8272A710: return Role::kAnimWorker;
      case 0x822A0720: return Role::kPathServer;
      case 0x821966D0: return Role::kParticles;
      default: break;
    }
  }
  return Role::kGuestMisc;
}

// U23: a guest thread's class for gta4_fpcr_one_mode (cpu/gta4_fpcr.cpp): 1 the mixer, 2 the other audio threads,
// 3 the rest.
inline unsigned char FpcrClass(Role r) {
  switch (r) {
    case Role::kMixer: return 1;
    case Role::kXAudioPeon:
    case Role::kRageAudio:
    case Role::kAudioUpdate: return 2;
    default: return 3;
  }
}

// A host thread's role from the name it gave itself (guest threads are classified at their start instead).
inline Role HostRole(const char* name) {
  if (!name) return Role::kOther;
  auto starts = [name](const char* p) { return std::strncmp(name, p, std::strlen(p)) == 0; };
  if (starts("XMA Decoder")) return Role::kHostXma;
  if (starts("uam compile")) return Role::kHostUam;
  if (starts("rnbg")) return Role::kHostBackground;
  if (starts("Log writer")) return Role::kHostLog;
  if (starts("renut render")) return Role::kHostRender;
  return Role::kOther;
}

// Guest threads are named by the layout ("T4 ...", "G 8xxxxxxx") or by the game/SDK ("Main XThread", "XThread...").
inline bool IsGuestName(const char* name) {
  return name && (std::strncmp(name, "T4 ", 3) == 0 || std::strncmp(name, "G 8", 3) == 0 ||
                  std::strncmp(name, "Main XThread", 12) == 0 || std::strncmp(name, "XThread", 7) == 0);
}

// A layout choice (the t4_core_* keys): 0 leave the base's mask, 1 cores 0-2, 2 core 3 only, 3 cores 0-3 preferring
// core 3, 4 cores 0-3. Within the process's mask: without core 3 (an applet launch) choices 2-4 change nothing.
struct CoreChoice {
  bool change;         // false: the thread keeps (or gets back) the mask it had when it registered
  int32_t preferred;   // -1: the kernel's "don't care"
  uint32_t mask;
};

inline CoreChoice CoreModeMask(int mode, uint32_t process_mask) {
  const uint32_t app = process_mask & 0x7u;
  const bool has3 = (process_mask & 0x8u) != 0;
  switch (mode) {
    case 1: return app ? CoreChoice{true, -1, app} : CoreChoice{false, -1, 0};
    case 2: return has3 ? CoreChoice{true, 3, 0x8u} : CoreChoice{false, -1, 0};
    case 3: return has3 ? CoreChoice{true, 3, app | 0x8u} : CoreChoice{false, -1, 0};
    case 4: return has3 ? CoreChoice{true, -1, app | 0x8u} : CoreChoice{false, -1, 0};
    default: return CoreChoice{false, -1, 0};
  }
}

inline const char* CoreModeText(int mode) {
  switch (mode) {
    case 1: return "cores 0-2";
    case 2: return "core 3 only";
    case 3: return "0-3, prefers 3";
    case 4: return "cores 0-3";
    default: return "base";
  }
}

}  // namespace theft4::threads
