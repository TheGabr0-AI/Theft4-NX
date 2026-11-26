# Theft4-NX: technical review for ChanseyIsTheBest (U29, updated for U30, U31, U32 and U33, 2026-11-25)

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

**Where the code is.** Repository `https://github.com/TheGabr0-AI/Theft4-NX`, branch `sync-clean`.

- **Public** (on GitHub today): up to `fe59f5d` (U18, 2026-11-18) only.
- **Local only** (not on GitHub; every push since U18 failed on SSH authentication): every commit from U19 to U33,
  including all those this review names (U27 `7c192dc`, `e46d0e2`; U28 `e0f7b39`, `8a63529`, `d1d95cf`; U29
  `06fae4e`, `525bc87`, `f1fa641`; U30, U31 and U32 in section 11). File paths below are those of the local tree; at `fe59f5d` many
  of them exist in an earlier form or not at all. Nothing here should be read as "available on GitHub" until the push
  works; on request we can send the files or a patch series directly.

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
| U29 A, `-O3` (2026-11-23, launch 3) | 13.71-13.84 | 72.3-72.9 (72.60) | 77.9-78.4 | 80.6-81.3 | 49.7 | 100 % |
| U29 B, register diet (same session, launch 2) | 14.29-14.68 | 68.1-70.0 (69.06, **-4.9 %**) | 73.0-77.5 | 75.9-81.7 | 50.0-50.1 | 100 % |

- Sessions differ (time of day in the game, start position): only comparisons inside one session are measurements.
  Within one launch the frame drifts by up to +2.7 ms over three segments.
- Every frame is over 50 ms; 1 % lows 11-12 fps. The GPU is busy ~50 ms of a ~69-72 ms frame: not the limit today,
  but **a ceiling of ~20 fps** at 720p as it is (section 6.1).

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
| U29 | the register diet's last two codegen keys (section 9) | **-4.9 % ms a frame** vs the one valid -O3 launch [SW]; main 38.9 -> 36.9 ms of CPU a frame; kept as the default |
| U30 | your ports 250-254, 146 more machine copies (main thread, 16.4 % of its samples), the XMA cache made fail-soft | **+1.7 % ms a frame** vs the mean of two A launches [SW], inside the ±2 % between the two A launches: not shown either way; per draw the renderer is unchanged (B drew 5 % more draws: the scene). **The command stage never started**: the port gates it on the base's system core, and GTA IV runs `banjo_system_core 0` (its own layout puts threads on core 3): log `system core -1`, no stage thread. Our U30 report said otherwise |
| U31 | the stage really on core 3 (pinned by us when the process has core 3, thread `renut stage`), the 360 unaligned-load idiom (`lvlx`/`lvrx`/`vor`) merged into one load in the machine copies (the GJK support loop of `8294E390` among them), a permanent optimisation register | **B crashed** at the first EDRAM depth restore (our bug, not the port's: see the U32 row); B without the stage ran: +1.2 % ms a frame vs the mean of two A launches [SW], inside the 2.6 % between them |
| U32 | the crash fixed (`plume::Deko3DInvalidateZcull`, a call Theft4 added after its depth restore in U7, took the stage's recorder for a `Deko3DCommandList`; now a recorded op played on the stage, and a static check that no app source calls a plume list function directly); the stage **off by default** until a console launch shows it safe; the merged loads without the run-time offset test where the offset register is 16 throughout (all 7 sites of `8294E390`); the whole program with LTO | packaged: A = U29 diet, B = U32 (LTO), A; optional STAGE and PROFILE launches |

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

### 6.1 Why a frame does not finish in 33.3 ms [SW, U29 B, 69.1 ms a frame]

Three stages each exceed 33.3 ms on their own:

| stage | per frame | source | what it means |
|---|---|---|---|
| GPU | 50.0 ms busy | [SW] timestamps | a ceiling of ~20 fps even with an infinitely fast CPU; 30 fps needs a third of the GPU work gone |
| main thread | 36.9 ms of its own CPU + 13.5-18 ms of joins on its workers + ~6 ms ready without a core | [SW] / [SW+diag U26-U27] | the critical path: the frame is ~37 ms of work and ~32 ms of waiting |
| renut render (host translation to deko3d, core 1, 0x2C) | 36.1 ms of CPU | [SW] | pipelined with the main thread, but a frame cannot leave faster than this thread translates it |

The guest RenderThread (27.6 ms) and the audio threads (mixer 50 %, RAGE Audio 34 % of a core, time-driven) are under
33 ms but occupy the cores the others need (cores 0-2 at 90-94 %). The realistic next milestone is ~20 fps (50 ms),
where the GPU becomes the wall.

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
  start (`LatchTuning`), so the preset never changed it: no evidence then. U29
  tested both from the toml, one key per launch [SW]: `banjo_deko3d_copy_run_barriers` off and
  `banjo_renut_resolve_skip` off; neither changed the flicker in the street. The logs then showed that **the resolve
  skip never fires in GTA IV** (0 skips in every report of every U28/U29 launch): it is ruled out. U30 takes your port
  250 (copy-run barriers off by default, now logged at start) and tests the depth hand-over off in an optional launch.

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

### 9.2 The register diet (U29) [static and SW: -4.9 %]

U29's change: the two codegen keys of the base that GTA IV had left off, after this game's audits. **Console result**
[SW, U29, A launch 3 against B launch 2, two 45 s segments each]: 72.60 -> 69.06 ms a frame (-4.9 %), p95 and p99 not
worse, audio 100 %; per thread, CPU a frame: main 38.9 -> 36.9 ms (-5.1 %), task workers 34.9 -> 32.7 (-6.3 %), GTA
RenderThread 29.0 -> 27.6 (-4.8 %), renut render (host) unchanged. The forecast below said -4 to -7 %. One valid A
launch only (the first crashed in the XMA frame cache, not in the diet: `std::bad_alloc` in host code, made fail-soft
in U30).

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
| register diet (U29) | **-4.9 % ms a frame** [SW], main 38.9 -> 36.9 ms of CPU a frame; static -4.2 % CPU-weighted code size | kept, the default |
| ports 250-254, command stage on core 3 (U30) | the stage never ran in U30 (no system core with `banjo_system_core 0`); `kick_submit` off: kickoffs 73 -> 29 a second [SW] | U31: stage pinned to core 3 by us; it ran for 40 s, then B crashed at the first depth restore (our Zcull call on the proxy); U32: fixed, off by default, optional STAGE launch |
| 146 more bulk machine copies (U30) | PC guard: 0 differences over 32.7 M compared calls; [SW U30] no difference above the noise (task workers -5 % of a core in one launch, not in another) | kept as candidates: exact, no measured cost |
| merged unaligned vector loads in the copies (U31) | 46 sites in 26 copies, 7 in the GJK support loop (`8294E390`, 28.7 % of the task workers' samples [SW+diag U26]); ~12 of ~35 ARM instructions a vertex were the load [static]; U31's ELF still tested `r27 == 16` at every vertex (`cbnz` and two taken branches) | U31 B never measured (crash); U31 without the stage: inside the noise [SW]; U32 drops the offset test where the register is provably 16; candidate |
| resolve skip as the flicker cause | 0 skips in every U28/U29 report: it never fires in GTA IV | ruled out |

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
| reports | `docs/switch-port/22-u21-report.md` (sections 1-17), `23-registro-ottimizzazioni.md` (the register), `19-optimization-matrix.md`, `16-deko3d-devlog.md`, `run-index.md` |

Commits (local, see the note at the top): U27 `7c192dc`, `e46d0e2`; U28 `e0f7b39`, `8a63529`, `d1d95cf`; U29
`06fae4e` (NACP name per build, `bench_compare` by launch, restart-key warning), `525bc87` (the register diet,
`ultimate/app/config/register_diet.toml`), `f1fa641` (the U29 documentation, the native generators adapted); U30
`37bf5bc` (ports 250-254 merged, the 146 copies with 58 `# out:` lines, the XMA cache, the barrier log line) and the U30
documentation commit `424aa50`; U31: the stage on core 3 (`banjo_renut_record.cpp`, `StageCore`), the merged loads
(`ultimate/tools/localize_native.py` `merge_vector_loads`, `banjo_hand_natives.h` `RightBytesMask`,
`tools/regress/selftest_merge_loads.py`), the register `docs/switch-port/23-registro-ottimizzazioni.md` (commits
`c2a5bf5`, `0901aab`); U32 `3a08f6a`: the stage's Zcull op (`banjo_renut_record.cpp` `kD3InvalidateZcull`,
`banjo_renut_record.h` `InvalidateZcull`), the stage off by default, `tools/regress/selftest_stage_routing.py`,
`localize_native.py` `const16_regs`. All local: see the note at the top.

## 12. Open problems, by priority

1. **Three stages over 33.3 ms** (section 6.1): GPU 50 ms, main thread 37 ms of CPU plus waits, renut render 36 ms.
   The frame is CPU-sum bound on cores 0-2 (90-94 %), with core 3 ~19 % idle.
2. **The main thread's ~37 ms of flat guest code**: no function over 4.2 %; 62.5 % of its samples were still in plain
   generated code before U30 (only 33.6 % in machine copies), against 74-81 % copies in the workers and RAGE Audio.
   U30 adds 204 machine copies, 27.8 % of the main thread's samples.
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
2. **Core 3.** U30 took your ports 250-254 whole, but the stage gates itself on the base's system core and GTA IV
   runs `banjo_system_core 0` (our `t4_core_*` layout places RAGE Audio, AudioUpd, the streamer and `uam` on core 3),
   so it never started. U31 pins it to core 3 at 0x2E when the process has core 3, and leaves the warm helper off.
   (U31's crash was ours: a Theft4 call after the depth restore, `plume::Deko3DInvalidateZcull`, bypassed `record::`;
   fixed in U32. If your ports add plume deko3d calls that take the list, `selftest_stage_routing.py` may help.)
   Our core 3 already holds RAGE Audio (0x3B, prefers core 3, ~34 % of a core), AudioUpd, the streamer and `uam`.
   Which of these did you move off core 3 for banjo-nx, did RAGE-like audio threads suffer under the stage, and is
   pinning the stage without the system-core mode a configuration you would expect to work?
3. **Machine copies on a flat main thread.** Before U30 62.5 % of GTA IV's main-thread samples were plain generated
   code; U30 adds 204 bulk copies at `--min-samples 2` (27.8 % of its samples). Is there a known lower bound of
   function size or call count under which a copy loses on the console (sasrt-nx's 40-instruction rule aside), and
   did a port measure a frame-time gain from copies on its main thread? (Ports 242-249 turned out to be in our tree
   since U25; our U29 review said otherwise.)
4. **The register diet.** Any known trap of `elide_lr_stores` / `non_argument_as_local` in an MSVC-compiled 360 game
   with SEH funclets and setjmp beyond what `non_argument_audit.py` and `read_before_write.py` catch?
5. **XAudio router** `8216D7E0` (~16 % of a core): is there a native of the XAudio route loop in any port that we
   could adapt (exact, or within your inexact tolerance)?
6. **Flicker on emissive lights.** Have you seen night lights / signs / glass flicker in a deko3d port? In GTA IV the
   resolve skip never fires (0 skips in every launch), the copy-run barriers (port 250) and the depth hand-over off
   (U30) changed nothing visible. It seems to fade when the signs switch off. U31 meant to test our own U19 rule (the launch was void: it used the
   crashing B) that leaves
   ONE/ONE additive pipelines on 7e3 targets unclamped (the 360 saturates the blended sum in EDRAM; we let it run
   past). Did a port see overbright additive sums on 7e3 targets flicker in bloom or exposure?
8. **GPU at 50 ms a frame.** Our next wall after the CPU: shadows ~7.7 ms (2,066 draws at ~3.7 us), resolves
   6.0 + 1.9 ms, two full-screen passes 4.7 ms. Which GPU-side change paid most in your ports at 720p?

| # | question | why we ask | where in our code |
|---|---|---|---|
| 1 | best fix for worker joins slower than the work on a full CPU | 18 ms a frame of main-thread waits; priorities made it worse | `gta4_threads.cpp`, `sub_82729A08`, `sub_8218C388`, `sub_828E4288` |
| 2 | what else must leave core 3 with the command stage (ports 251-254, in U30) | core 3 ~19 % idle; RAGE Audio prefers it | `banjo_renut_record.cpp`, `gta4_threads.cpp` |
| 3 | when a machine copy loses; frame gains from copies on a main thread | main thread 37 ms of flat code | `app/src/cpu/hot/localized_bulk.txt`, `tools/switch_hot_bulk.py` |
| 4 | traps of the register diet beyond the two audits | U29 enables it for the whole game | `config/register_diet.toml` |
| 5 | an XAudio router native | the largest single audio function | `banjo_xaudio_native.cpp`, `sub_8216D7E0` |
| 6 | cause of emissive light flicker in deko3d ports | flicker persists since U19 | `banjo_renut_deko3d.cpp`, `render/draw.cpp` |
| 7 | is PGO worth it on top of the diet in your experience, and how did you train it | LTO gave only -3.4 % | `app/CMakeLists.txt` (`BANJO_PGO`) |
| 8 | the GPU-side change that paid most at 720p | GPU 50 ms a frame = a 20 fps ceiling | renderer profile, doc 22 section 12.5 |

## 14. U33 addendum (2026-11-25): what U32 showed, and what U33 tries

**U32 on the console [SW, three launches A, B, A plus STAGE and PROFILE, no crash, audio 100 % everywhere].**

| launch | ms/frame | p95 | p99 | GPU ms | task workers (% of a core) | renut render |
|---|---:|---:|---:|---:|---:|---:|
| A1 U29 diet | 70.45 | 76.18 | 80.78 | 49.74 | 50.9 | 50.6 |
| B U32 (LTO + physics loop without the offset test) | 69.04 | 74.69 | 78.88 | 49.32 | **46.8** | 50.9 |
| A2 U29 diet | 67.91 | 74.14 | 78.58 | 48.72 | 52.1 | 49.7 |
| STAGE (B, command stage on core 3) | 69.64 | 76.31 | 79.36 | 49.32 | 49.3 | **43.4** |

- B −0.20 % against the mean of the two A, which differ from each other by **3.7 %**: no measurable gain or loss.
  Task workers −9 % CPU (−3.3 ms a frame) with no effect on the frame.
- STAGE: stable, renut render −5.2 ms a frame, the game RenderThread's fence waits 4.5 → 1.2 ms a frame, frame +0.9 %.
  Off by default.
- GPU by kind of work in the street [SW+diag]: 49.1 ms a frame; scene 1280x720 23.0 ms (988 draws, 23 µs each),
  shadow depth 1280x1280 8.3 ms (2,145 draws, 3.9 µs each, already without pixel shader on the fast path), two
  full-screen 1280x720 draws 5.0 ms, colour resolves 4.3 ms (~35 a frame), depth resolves 2.1 ms, present 1.3 ms;
  77 fragment barriers and 640 pipeline binds a frame. The GPU is busy 72 % of the frame.
- The U32 PROFILE has **no function samples**: our bench preset reset `switch_profile_stacks` to its default at every
  segment (fixed in U33).

**What decides the frame [SW].** Neither the GPU (72 % busy, flat while the frame varies), nor the host render thread
(STAGE −5.2 ms, frame unchanged), nor the task workers (−3.3 ms CPU, frame unchanged). Cores 0-2 stay at 274-275 % of
300 in every launch. What is left is the main thread (37 ms of its own CPU, flat code) and the threads that run
**above** it on cores 0-2: renut render (0x2C, core 1), the XAudio mixer (0x2D, 50 % of a core in 2.7 ms bursts every
5.3 ms) and the XMA decoder (0x2B). Our strongest archived result is U17-C2: the mixer alone on core 3 gave **+53 %
fps** in the street, rejected because the mixer then cost ~1.06 cores and lost audio (72 %). Since U18-U25 it costs
half (5.12 → 2.67 ms a block).

**U33 [implemented; Switch: to measure].**

1. `t4_core_mixer`: the mixer as a live layout key (0 base, 2 core 3 only, 3 prefers core 3), with presets `U33mix3` /
   `U33mix3p` so one launch alternates U25audio, U33mix3, U33mix3p, U25audio (no launch-to-launch drift).
2. PGO for GTA IV for the first time: `build_switch.bat pgogen` (instrumented, `BANJO_PGO=generate`) and `pgo`
   (`BANJO_PGO=use` + LTO). One console session with the instrumented NRO, then the optimised build (U34).
3. PROFILE with the sampler working, the per-pixel-shader GPU profile with pixel and Zcull counters, a resolve trace
   and the main thread's wait census.
4. FLICKER: the 7e3 clamp on additive lights too, alone (U31's attempt never reached the street).
5. No renderer change in B: the base's ready GPU switches were measured slower or wrong in other ports (tiled cache
   +3.96 ms in vivapinata-nx, register cap slower in sasrt-nx, texture-drop tracking wrong picture), lazy depth resolve
   neutral; and the GPU is not on the critical path at 69 ms.

**Questions (new).**

| # | question | why we ask | where in our code |
|---|---|---|---|
| 9 | did any port move XAudio's mixer to core 3 with audio intact, and at what priority (we keep 0x2D) | U17-C2 +53 % fps, audio lost when it cost a core; now half | `ultimate/app/src/cpu/gta4_threads.cpp` (`t4_core_mixer`), `gta4_xaudio_threads.cpp` |
| 10 | PGO training: one session or several, scene coverage, and how much it paid over LTO alone | first PGO for GTA IV (U33 session, U34 build) | `tools/ultimate/build_switch.bat` (`pgogen`, `pgo`), `ultimate/tools/pgo_merge.py` |
| 11 | shadow-depth draws at 3.9 µs each (2,145 a frame, no pixel shader): what cut front-end cost per draw in your ports | 8.3 ms of 49 ms of GPU | `render/draw.cpp` (`DrawsWithoutPixelShader`), plume deko3d |

## 15. U34 addendum (2026-11-26): what U33 showed, and what U34 tries

**U33 on the console [Switch: measured].** A/B/A: B (U32's code again, LTO) +3.6 % ms/frame against the two A, but its
launch drew 10.5 % more draws (scene noise; U32 had the same code at −0.2 %); task workers −7.9 % CPU (U32: −9.0 %).
**MIX: the mixer did move** (log: `mask 0x8 preferred 3` at 3:20, back to `0x7` at 5:02). Core 3 only: **−4.1 %
ms/frame, p95 −6.1 %, p99 −6.4 %** inside one launch, but RAGE Audio (prefers core 3, priority 0x3B, below the mixer's
0x2D) lost 5.7 points of a core, audio 99.61 %, one 269 ms hitch: part of the gain was audio work not done. "Prefers
core 3": no effect. The function sampler worked this time (14,734 samples in the street).

**The frame is bound by the sum of CPU work over all four cores [Switch: measured].** 357 % of 400 busy; the main
thread, in a 69.6 ms frame, runs ~40 ms, waits ~21 ms for the task and animation workers, and is ready-but-not-running
~9 ms. Four results agree: U17-C2 (+53 % with ~1 core freed), U33 MIX (−4.1 % with 10.6 points freed on cores 0-2),
the worker CPU cut (−3.3 ms, 1.3 % of the total: frame within noise), STAGE (work moved, not removed: frame flat).
**20 fps needs ~1 core of work removed (−28 %).** Where the CPU goes: audio **118 % of a core** (mixer 57, RAGE Audio 43,
XMA 11, update 5), rendering 105 % (Renut render 59, the game's RenderThread 46), simulation ~122 %. The profile is flat
(top function 4.35 % of all samples, top 30 = 45 %); `msr fpcr` holds 2.2 % of all samples.

**U34 [implemented; Switch: to measure].**
1. **The first PGO build of GTA IV**: the U33 console session's profile (562 of 562 instrumented objects), LTO, same
   sources as the instrumented build (checked against the generation manifest), `-fprofile-partial-training`. A/B/A/B
   against U33 (same code, no profile).
2. In-launch presets: `U34mixR` (mixer on core 3 only **and** RAGE Audio on cores 0-2), `U34fpcr3` (FPCR one mode in
   every game thread).
3. Flicker: the U33 PGO run (less flicker for the user) was slower (9-11 fps), elsewhere, and ~6 game hours later. A
   live 10 fps cap (`U34cap10`) alternated in the reference street isolates frame time; the instrumented NRO standing in
   the reference street isolates its code layout.

**Questions (new).**

| # | question | why we ask | where in our code |
|---|---|---|---|
| 12 | does GTA IV (D3D 2.0.6274) use D3D occlusion queries for coronas / street lights, and how does that XDK's GetData read its blocks (no `0xFFFFFEED` immediate in its code) | Renut runs no GPU packets: an unanswered GetData reads leftover memory (blur-nx port 76); lights that switch on and off | `renut_engine/gpu/d3d/hooks/state.cpp` (`AnswerOcclusionQuery`, `RENUT_D3DQUERY_GETDATA_HOOK`) |
| 13 | a full-screen pass (`B3D105989610E354`, one fetch) shades 1.84 M pixels per draw at 720p, twice the other full-screen passes: a known rect-list / full-screen-triangle double in Renut? | 4.3 ms of 48.8 ms of GPU | `renut_engine/gpu/render/draw.cpp` |
| 14 | an audio budget for RAGE on Switch: did any RAGE port cut the mixer or the audio engine thread's work without an audible change | audio is a third of the CPU | `ultimate/app/src/cpu/hot/gta4_audio_nx*.h` |
