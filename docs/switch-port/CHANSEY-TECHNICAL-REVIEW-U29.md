# Theft4-NX: technical review for ChanseyIsTheBest (U29, 2026-11-23)

A self-contained summary of the GTA IV port on renut_nx_ultimate_base, written so that it can be read without the
project's conversation history. Every number carries its source:

| tag | meaning |
|---|---|
| **[SW]** | measured on a retail Switch (Erista), standard clocks, the project's benchmark plan, no diagnostic on |
| **[SW+diag]** | measured on the Switch with a diagnostic on (wait census and/or stack sampler: they cost frames) |
| **[PC]** | measured on the Windows PC build (clang-cl): never used as a Switch timing |
| **[static]** | read from the built ARM binaries (code size, symbol tables): a proxy, not a timing |
| **[est.]** | computed, not measured |
| **[code]** | read in the source or in the generated code |

**Where the code is.** Repository `https://github.com/TheGabr0-AI/Theft4-NX`, branch `sync-clean`. The public branch
currently ends at `fe59f5d` (U18, 2026-11-18): the 24 commits since then (U19-U29) exist only in the local clone,
because every push since U18 has failed on SSH authentication. Paths below are those of the local tree; at `fe59f5d`
most of them exist in an earlier form. The commits of this review are listed in section 11; they will be on GitHub
once the push works.

---

## 1. Project and goal

- **Theft4-NX**: Grand Theft Auto IV (Xbox 360, Europe, base `default.xex` 0.0.0.6 without title update, XDK 2.0.6274)
  statically recompiled to AArch64 and run natively on Nintendo Switch homebrew (libnx, devkitA64 GCC).
- Built on **renut_nx_ultimate_base** (imported at `3e6ae026`, `tools/ultimate/BASE_COMMIT`; ports 236-241 taken
  later), ReXGlue 0.10 code generator and its post-codegen passes (`ultimate/tools/post_codegen.py`), **deko3d**
  renderer through plume (no Vulkan driver linked), the base's XAudio / XMA path with GTA-specific natives.
- Goal: a playable frame rate (target 30 fps, at least a stable 20-25) at 720p on standard clocks, with the game's
  audio delivered at 100 % and no visual regression. Today: **13-15 fps**.

## 2. Reference configuration

| item | value |
|---|---|
| console | Switch Erista (Tegra X1, 4 x Cortex-A57; core 3 shared with the system) |
| clocks | CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz (read back by the NRO each 10 s); no overclock |
| mode | handheld (Reverse-NX says handheld), 1280x720, `renut_resolution = "720p"`, MSAA 1, no dynamic resolution |
| launch | hbmenu through title takeover, or a forwarder; application mode, 4 cores (mask 0xF) |
| compiler | devkitA64 GCC, `-O3`, `-ffp-contract=off -fno-strict-aliasing -fno-math-errno` on the generated code |
| codegen keys | cr/ctr/xer/reserved as locals, skip_msr, dform split, inline fcti/fctiwz/div, fp mode lookahead, rotate shifts, dcbt prefetch, spin_hint_yield, non_volatile_as_local (v64-v127 kept); U29: elide_lr_stores and non_argument_as_local (section 9) |
| thread layout | main and GTA RenderThread 0x3A on cores 0-2; mixer 0x2D on 0-2; renut render 0x2C on core 1; task/anim workers 0x3B on 0-3; RAGE Audio / AudioUpd prefer core 3 |
| scene | the same street on foot (save loaded, player standing still, fixed camera) from 2:30 after launch |
| benchmark | `t4_bench_plan` segments of 45 s after 5 s warm-up, written to `logs/bench/t4_bench.csv` and compared by `tools/regress/bench_compare.py` |

## 3. Current state [SW]

| run (build) | fps | ms/frame mean | p95 | p99 | GPU ms | audio |
|---|---|---|---|---|---|---|
| U24 (2026-11-20) | 13.46-14.13 | 70.8-74.3 | - | - | ~49 | 100 % |
| U26 (2026-11-21) | 13.43-13.85 | 72.2-74.5 | 77.8-83.0 | - | 48.6-49.5 | 100 % |
| U27 (2026-11-22), defaults | 14.47-15.41 | 64.9-69.1 | 72.1-75.6 | 76.1-79.9 | 48.8-49.7 | 100 % |
| U28 A, `-O3` (2026-11-23) | 13.31-13.81 | 72.4-75.1 | 77.9-81.8 | 82.2-85.2 | 49.5-49.8 | 100 % |
| U28 B, LTO (same session) | 14.02-14.28 | 70.0-71.3 | 76.2-79.0 | 80.2-82.8 | 48.4-49.3 | 100 % |

- Sessions differ (time of day in the game, start position): only comparisons inside one session are measurements.
  Within one launch the frame drifts by up to +2.7 ms over three segments.
- Every frame is over 50 ms; 1 % lows 11-12 fps. The GPU is busy ~49 ms of a ~72 ms frame: it is **not** the limit
  today and will not be until the frame drops under ~50 ms.

## 4. Technical history U18-U29 (what moved and what did not)

| U | change | result |
|---|---|---|
| U18 | exact natives for RAGE reverb / limiter / biquad; base ports 157-181 | mixer 5.12 -> 4.37 ms a block [SW]; fps unchanged |
| U20 | CPU thread layout (main/RenderThread 0x3A, pinned helpers) | the only change with a visible fps effect: +10-20 % [SW, scenes not identical] |
| U21 | automatic benchmark plan, menu | made A/Bs possible |
| U22 | inexact audio natives (your go-ahead), XMA frame cache | mixer -24 % [SW]; fps unchanged |
| U23 | FPCR "one mode" in the audio threads | mixer ~-3 % [SW] |
| U24 | first per-function console profile; renderer regression of U23 fixed | 13.5-14.1 fps |
| U25 | 30 audio candidates, 8 done (spin locks, counters, resampler gather, limiter divide, RAGE slot native); anti-regression suite (`tools/regress/run_all.py`) | audio exact or within noise; fps unchanged |
| U26 | wait census (who waits for whom, per chain) | located the main thread's waits (section 6) |
| U27 | task/anim workers at the main's priority 0x3A (A/B) | main's waits 18.0 -> 13.5 ms a frame, frame **+0.81 ms** (worse), p95 +2.3 [SW]: rejected |
| U28 | the same commit built with LTO (A, B, A) | -3.4 % vs the one valid A launch [SW]: under the 5 % bar, not adopted (section 9) |
| U29 | the register diet's last two codegen keys (section 9) | packaged for the console, not measured yet |

## 5. CPU profile

### 5.1 Threads and cores [SW, U28 launch 2 segment 4, 71.3 ms a frame]

Cores busy (system included): **0: 94.5 %, 1: 90.6 %, 2: 89.7 %, 3: 80.3 %**.

| thread (entry) | cores (mask) | priority | % of one core | ms CPU a frame [est.] |
|---|---|---|---|---|
| Main XThread (829A0810) | 0-2 | 0x3A | 53.2 | ~38 |
| renut render (host, translates the guest command buffer to deko3d) | 1 | 0x2C | 50.9 | ~36 |
| T4 Mixer (XAudio, 82169400) | 0-2 | 0x2D | 49.9 | time-driven |
| [GTA] RenderThread (82193B80) | 0-2 | 0x3A | 39.4 | ~28 |
| RAGE Audio engine (828935C0) | 0-3, prefers 3 | 0x3B | 35.3 | time-driven |
| sysTaskManager x3 (827EE518) | 0-3 | 0x3B | 50.3 (3 x 16.7) | ~36 |
| crmtScheduler x3 (8272A710) | 0-3 | 0x3B | 12.4 (3 x 4.1) | ~9 |
| XMA decoder (host) | 0-2 | 0x2B | 10.1 | time-driven |
| GTA Audio Update (8221D838) | 0-3, prefers 3 | 0x3B | 4.4 | |
| others (particles, path, streamer, UI, timers) | | | ~10 | |

Frame threads ~204 % of a core, audio ~104 %, total thread time ~320 % on ~355 % of busy cores [SW, U27 stage 1].

### 5.2 Hot functions [SW+diag: U24-U26 stack sampler, 2 ms, street]

| thread | functions (share of the thread's samples) |
|---|---|
| Main | flat: `828D9E50` 4.2 %, `828DC908` 2.5 %, `827D5840` 2.0 %, `823F7618` 1.9 %, `82430508` 1.7 % |
| Mixer | router `8216D7E0` 31.7-33.9 %, reverb native 13.3 %, resampler `82185E38` 10.4-12.1 %, `82178398` 6.5-7.2 %, limiter 4-6.6 %, voice filter 4.8-6.8 % |
| renut render | `FastDrawLocked` 17-20.8 %, `PushFloatConstants` 5.3-7.6 %, `WholeGeometryTry` 5.8-8.2 %, `QueueCapture` 4.7 %, `FillTextures` 4.3 % |
| RAGE Audio | `828A0A38` 19.5-20.9 %, `828AA448` 10.5-13.2 %, `8289F7A8` 12.1-13.0 %, `8289C980` 5.7-7.7 % |
| GTA RenderThread | `CaptureDelta` 9.2-9.8 %, `8285D398` 4.9 %, `82850F98` 3.8 %, `Push` 3.3-3.7 % |
| task workers | GJK `8294E390` 25.8-36 %, `82954120` 5-7 %, `82221530` ~7 % |
| XMA decoder | `memmove` 14.7 %, `malloc`/`free` 13 %, `memset` 7.4 %, decoding ~25 % |
| pgStreamer | LZX `829B2600` 80-85 % (but only ~2-12 % of a core) |

Cost of `msr fpcr` mode switches (U24): mixer ~7 %, RAGE 8.7 %, main and task workers ~3.5 %, render 1.4 % of the
thread; U23's FPCR one mode removed most of it in the audio threads.

## 6. Critical path

Read in the generated code [code] and the wait census [SW+diag, U26 stage 1, 13.4 fps]:

```
main     |== update (CPU ~39 ms, flat) ==|-- waits ~20.5 ms on workers --|-- ready without a core ~6 ms --|kick +4020|
RT       ...draws frame N-1 (~36 ms)...|------------- blocked on semaphore +4020: 36.7 ms a frame -------------|
GPU      ...busy ~49.7 ms of ~73...
```

- The game runs its RenderThread **pipelined** (byte `+4040` = 0 in `sub_82192C28`): the main thread hands frame N
  over at `82192D50` while the RenderThread draws N-1, and the census never sees the main waiting for the
  RenderThread. **The main thread is the critical path.**
- The main's three waits are joins on its own workers: the crmtScheduler join (`sub_82729A08` <- `822836C0`,
  9.0 ms a frame, woken by the anim workers at `827DAD40`), `sub_8218C388` <- `8222B800` (5.4 ms, the task workers at
  `827EE5C0`) and a virtual call in the loop of `sub_828E4288` (~4.5 ms, the task workers).
- U27 raised those workers to the main's priority: the main's waits fell from 18.0 to 13.5 ms a frame [SW+diag] and
  the frame got 0.81 ms **longer** [SW, paired]: the saved wait turned into waiting for a core. With cores 0-2 at
  90-96 % the frame is bounded by the **sum** of CPU work on the four cores, not by one chain or one priority. The
  only levers left are those that remove CPU work from the frame threads, or move it to core 3's ~20 % of idle time.

## 7. Audio

- Path: GTA's XAudio router and voices (guest code) mixed by the host mixer thread at 48 kHz, 256-sample blocks
  (5.33 ms), RAGE's own DSP chain (reverb, biquad, limiter, voice filter) partly as natives, XMA decoded by the host
  decoder with a frame cache (94.6 % of frames answered from it [SW]).
- Delivered: **100.00 %** in every benchmark segment since U24 (0 requests without data) [SW]. Mixer 2.5-2.8 ms per
  block (~50 % of a core), RAGE Audio 21-38 % of a core depending on the scene.
- Natives: exact (bit for bit, with a verify mode) for reverb, limiter, biquad; inexact with your go-ahead (U22) for
  the voice filter, multichannel filter, waveshaper, resampler, silent routes and floors (`gta4_anx_*`, all live
  keys). Constraint: a native may change samples within the agreed tolerance, never state the game reads back.
- Rejected: halving the reverb rate (audible), folding the 5 listener slots to stereo (the game already does it),
  moving the mixer or lowering its priority (U27: no fps gain, audio at risk).
- ADSP probe (U27-U28, separate NRO, not the game): the DSP keeps real time up to 128 voices; 192 and 256 run at half
  speed. Moving the game's mix to the DSP is research, not planned.

## 8. Renderer

- GPU ~49 ms a frame [SW] at ~3,000-3,400 draws a frame; shadows ~7.7 ms (2,066 draws at ~3.7 us: front-end bound),
  resolves 6.0 + 1.9 ms, two full-screen passes 4.7 ms (U25 GPU profile [SW+diag]). Not on the critical path today.
- Depth/stencil: `sasrt_renut_depth_restore` on (required: without it GTA's deferred lighting breaks); depth
  hand-over on (135 depth resolves not drawn per 10 s, sampled from the target image); depth words view for
  vertex-shader depth reads; `banjo_deko3d_vertex_texture_barrier` on (a vertex shader sampling a texture waits for
  the GPU's earlier writes).
- Visual problems [SW, user notes]: flicker on signs, windows, some lights, cars and shadows, plus image noise. In
  U28's three launches the worst flicker (signs, windows) stopped at ~3:25 after launch while other lights kept
  flickering. That time coincides with nothing in the configuration (the logs show the same keys before and after);
  U26 saw it stop at ~5:00. Our reading: emissive night lights switching off with the game's clock (time of day), so
  the bug is in how lights and emissives are drawn, not in a timer of the port.
- U28 meant to test `banjo_renut_resolve_skip` off in the middle segment of each launch, but that key is latched at
  start (`LatchTuning`), so the preset never changed it: **no evidence yet** for or against the resolve skip. U29
  tests it from the toml, one launch, and first `banjo_deko3d_copy_run_barriers` off: your port 250 turned that key off
  after Blur's ghosting, fringes and grain; GTA IV still has it on.

## 9. LTO (U28) and the register diet (U29)

### 9.1 LTO [SW]

Same commit `8a63529`, `-O3` (A) and `-O3` + LTO (B, `BANJO_SWITCH_LTO=ON`, 502 LTRANS partitions, one job), launched
A, B, A, 3 segments of 45 s each:

| launch | segments | ms/frame | p95 | audio | note |
|---|---|---|---|---|---|
| 1 A | 72.39 / 72.41 / 75.11 | mean 73.30 | 77.9-81.8 | 100 % | valid |
| 2 B | 71.33 / 70.02 / 71.15 | mean 70.83 | 76.2-79.0 | 100 % | valid |
| 3 A | 42.31 / 65.99 / 63.40 | - | - | 100 % | the player died; hospital respawn: segment 1 a loading stall (max 552 ms), segments 2-3 another place (GPU 42 vs 49.6 ms): not comparable |

B is 3.4 % faster than the only valid A launch, below the 5 % bar we set, and the A-B-A bracket against drift is
broken, so `-O3` stays the reference. Why LTO buys little here [code]: the generated game code (~99 % of the code)
is 159 large translation units in which `post_codegen.py`'s `inline_leaves` already copies tiny leaf functions into
the calling files (21,252 cross-file calls go to 8,293 inline copies), and the 502 LTRANS partitions limit
cross-partition inlining for the rest. PGO waits until a build wins on the console.

### 9.2 The register diet (U29) [static; console pending]

U29's change: the two codegen keys of the base that GTA IV had left off, after this game's audits.

- `non_argument_as_local` (r0, r2, r11, r12, f0, v32-v63 as C++ locals). `ultimate/tools/non_argument_audit.py` on
  the raw generator output without the option: ENTRY 342 (the save/restore helpers kept by name, 124 functions
  reading a caller's r11/r12/r0/f0: split pieces, MSVC funclets), RET 2, HANDOVER 0; `tools/diet_keep_list.py`: 128
  functions kept in ctx (`ultimate/app/config/register_diet.toml`). With the option: 34,049 functions localize
  them, HANDOVER 0; `read_before_write.py --volatile`: 0; the non-volatile report is the same 3 known lines as before.
- `elide_lr_stores` (no `ctx.lr = <return address>` before each call). Host readers of `ctx.lr` (grep of `app/src`
  and `sdk/src`): logs, the stack sampler, the stall watchdog, the wait census's caller field (diagnostics), natives
  that store it where the original does; the one hook that compares it (Banjo's townsfolk) is not built for GTA IV.
- Generated code [static]: `ctx.lr` stores 164,863 -> 14,960, `ctx.r11` uses 779,799 -> 9,404, `ctx.r12` 82,336 ->
  5,164, `ctx.f0` 115,559 -> 27.
- Static forecast [static + est.]: `tools/ultimate/run_analysis/diet_weight.py` weights each sampled function's
  machine-code size in ELF A (no diet) and ELF B (diet) by the samples of two U26 console profiles (37 intervals each).
  B/A: main 0.928, task workers 0.92, anim workers 0.95, GTA RenderThread 0.96, mixer 0.97, RAGE Audio 0.965,
  renut render 1.000 (host code); **0.958 CPU-weighted**, identical on both profiles. ELF `.text` 65.8 MB -> 62.4 MB
  (-5.2 %). Under the CPU-sum model of section 6 that is ~10 points of a core removed from the frame threads (-4.9 %)
  plus ~3 points freed by the audio threads on cores 0-2: **forecast -4 % to -7 % ms a frame** (about 70.8 -> 66-68 ms),
  more only if executed instructions drop more than size. Acceptance: at least -4 % against the mean of the two A
  launches of an A, B, A run, p95/p99 not worse, audio 100 %, no visual difference.
- Correctness so far [PC]: clang-cl build with the diet, two launches (benchmark plan 110 s; every native's verify mode
  150 s): no crash; in the verify launch 0 differences (r1 mirror over 506 M calls, 48.9 M hot-copy calls compared
  with the generated originals). Reproducibility: two independent codegen + post-codegen runs with the diet give the
  same 921 files.
- Three post-codegen generators of hand-written audio natives (`tools/ultimate/gen_{biquad,reverb,limiter}_native.py`)
  expected `l_r11` / `ll_f0` in the copies; with the diet those registers are plain locals (`r11`, `f0`). The scripts
  now accept both spellings and check the register's role; on the no-diet copy they emit the same files as before.
- Reference from your base's family [other project, console]: Mass Effect NX measured `non_argument_as_local` at
  -2 % of the main thread and its "diet" (with `elide_lr_stores`, D-form split, inline fctiwz, which GTA IV already
  had) at -10 % (`refs/masseffect-nx/docs/optimization-paths.md`).

## 10. Optimisations tried

| change | measured result | verdict |
|---|---|---|
| CPU thread layout (U20) | +10-20 % fps [SW, scenes not identical] | kept, the default |
| exact audio natives (U18) | mixer -15 % [SW], fps unchanged | kept |
| inexact audio natives (U22) | mixer -24 % [SW], fps unchanged | kept |
| FPCR one mode, audio threads (U23) | mixer -3 % [SW] | kept |
| FPCR one mode, every thread (U25cpu) | fps +0.01, RAGE Audio +4 points, p95 +2.3 ms [SW] | not adopted |
| `log_level` warn vs info | within noise [SW] | warn to play |
| idle job workers yield (`gta4_job_poll_yield`) | ~1.1 core freed (U8) [SW] | kept |
| workers at 0x3A (U27) | +0.81 ms a frame, p95 +2.3 [SW] | rejected |
| LTO (U28) | -3.4 % vs one valid A [SW] | not adopted (under 5 %) |
| texture-cache shortcut A/B 170 (U26) | no cost, no visible change [SW] | kept |
| `banjo_renut_resolve_skip` off | never applied (latched at start) | retest in U29 |
| register diet (U29) | static -4.2 % CPU-weighted code size, -5.2 % text; PC: correct | console A/B pending |

## 11. Code and entry points

| what | where |
|---|---|
| codegen config, diet | `ultimate/app/renut_config.toml`, `ultimate/app/config/register_diet.toml` |
| audits | `ultimate/tools/non_argument_audit.py`, `diet_keep_list.py`, `read_before_write.py`; logs in `out/u29/` (not committed) |
| thread layout and priorities | `ultimate/app/src/cpu/gta4_threads.cpp`, `gta4_debug_options.cpp` (presets, `ApplyPresetLive`) |
| job poll native | `ultimate/app/src/cpu/gta4_job_poll.cpp` (`sub_828E2350`) |
| audio natives | `ultimate/app/src/cpu/hot/banjo_hand_natives.h`, `gta4_rage_natives.h`, `banjo_xaudio_native.cpp` |
| renderer tuning keys | `ultimate/app/src/renut_engine/gpu/banjo_renut_tuning.cpp` (`LatchTuning`), `render/draw.cpp` |
| benchmark | `ultimate/app/src/cpu/t4_bench.cpp`, `bench_plan.h`; `tools/regress/bench_compare.py` |
| wait census | `ultimate/sdk/src/kernel/xboxkrnl/xboxkrnl_threading.cpp`; `tools/ultimate/run_analysis/wait_chains.py` |
| profile naming | `tools/ultimate/run_analysis/prof_sym.py`; U29's static forecast `diet_weight.py` |
| reports | `docs/switch-port/22-u21-report.md` (sections 1-14), `19-optimization-matrix.md`, `16-deko3d-devlog.md`, `run-index.md` |

Commits (local, see the note at the top): U27 `7c192dc`, `e46d0e2`; U28 `e0f7b39`, `8a63529`, `d1d95cf`; U29
`06fae4e` (NACP name per build, `bench_compare` by launch, restart-key warning), `525bc87` (the register diet,
`ultimate/app/config/register_diet.toml`) and the U29 documentation commit (the native generators adapted, this
review, `docs/switch-port/22-u21-report.md` section 14).

## 12. Open problems, by priority

1. **The frame is CPU-sum bound** on cores 0-2 (90-96 %), with core 3 ~20 % idle. Every frame thread must cost
   less, or work must move to core 3.
2. **The main thread's ~39 ms of flat guest code**: no function over 4.2 %; only whole-program codegen changes reach
   it (U29's diet is the first).
3. **The joins on the workers** (~18 ms a frame): GJK in the task workers (`8294E390`, ~13 % of a core), animation
   jobs that take ~3.4 ms of work each but ~9 ms to join.
4. **Audio costs ~1 core** for the whole session (mixer ~50 %, RAGE Audio 20-40 %): the router `8216D7E0` alone is
   ~16 % of a core.
5. **renut render ~50 % of core 1** at priority 0x2C, above the main thread's 0x3A on that core.
6. **Flicker and image noise** on lights and emissives (section 8), cause unknown.
7. The push to GitHub (SSH authentication), which keeps this work off the public branch.

## 13. Requests

We would value a technical answer with files, functions and reasons rather than a general look. In particular:

1. **CPU and job system.** Have you seen a GTA-like main thread whose joins on its own sysTaskManager /
   crmtScheduler workers cost more than the work itself (9 ms of join for ~3.4 ms of work per worker) on a
   CPU-full Switch? What did you change (scheduling, worker count, wake-up path, core 3), and in which port?
2. **Core 3.** Your ports 251-254 move banjo-nx's deko3d command stage to the system core in four-core mode. For a
   game whose renut render thread is ~50 % of core 1 at 0x2C, would you expect the command stage on core 3 to free
   core 1 for the main thread, and which keys of port 251 are safe to take first?
3. **Lean render thread (ports 242-249).** Which of them measured best on the console in your games, so that we can
   port those first (`FillTextures` skips, the A/B word as a plain int, `TextureFetch::FromGuest` in NEON)?
4. **The register diet.** Any known trap of `elide_lr_stores` / `non_argument_as_local` in an MSVC-compiled 360 game
   with SEH funclets and setjmp beyond what `non_argument_audit.py` and `read_before_write.py` catch?
5. **XAudio router** `8216D7E0` (~16 % of a core): is there a native of the XAudio route loop in any port that we
   could adapt (exact, or within your inexact tolerance)?
6. **Flicker on emissive lights.** Have you seen night lights / signs flicker in a deko3d port, and was it the copy-run
   barriers (port 250), the resolve skip, depth hand-over or vertex-shader depth reads?

| # | question | why we ask | where in our code |
|---|---|---|---|
| 1 | best fix for worker joins slower than the work on a full CPU | 18 ms a frame of main-thread waits; priorities made it worse | `gta4_threads.cpp`, `sub_82729A08`, `sub_8218C388`, `sub_828E4288` |
| 2 | command stage on core 3 (ports 251-254): expected effect and safe subset | core 3 has ~20 % idle; core 1 is full with renut render | `banjo_renut_record.cpp`, `video.cpp` (not yet ported) |
| 3 | which of ports 242-249 paid off on the console | renut render ~36 ms a frame of CPU | `render/draw.cpp`, `banjo_renut_tuning.cpp` |
| 4 | traps of the register diet beyond the two audits | U29 enables it for the whole game | `config/register_diet.toml` |
| 5 | an XAudio router native | the largest single audio function | `banjo_xaudio_native.cpp`, `sub_8216D7E0` |
| 6 | cause of emissive light flicker in deko3d ports | flicker persists since U19 | `banjo_renut_deko3d.cpp`, `render/draw.cpp` |
| 7 | is PGO worth it on top of the diet in your experience, and how did you train it | LTO gave only -3.4 % | `app/CMakeLists.txt` (`BANJO_PGO`) |
