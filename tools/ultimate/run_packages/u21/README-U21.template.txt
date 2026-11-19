Theft4-NX U21 - console test package (2026-11-19). A SHORT test in two stages. Do not start stage 2 if stage 1 fails
(except with the "plan" toml, which needs no menu).
Docs: docs/switch-port/22-u21-report.md (what U20's logs showed and what U21 changed), run-protocol.md "Dalla U21".

WHAT CHANGED SINCE U20
  - U20's menu never opened: its opening started the benchmark's sampler with a call that throws on the Switch, and the
    UI thread then spun at ~110 % of a core ABOVE the game threads (that is why U20's first run was so slow: 5.4 fps in
    the street). Fixed (the sampler is a libnx thread now).
  - The menu combo is now L + R + UP (D-pad up), pressed together during the game. + (PLUS) closes it.
  - Tabs: Options (was "Debug"), Bench, Threads (L / R change tab).
  - The benchmark also runs WITHOUT the menu, from gta4.toml (t4_bench_plan; see stage 2).
  The log must say:  build {STAMP} (everyday).  Another stamp: another NRO, the run does not count.
  Not in it: LTO, PGO, any overclock. Standard clocks: CPU 1020, GPU 460.8, memory 1331.2 MHz.

FILES (sdmc:/switch/theft4-ultimate/)
  theft4-ultimate.nro           U21, {NRO_BYTES} bytes, SHA-256 {NRO_SHA}
  gta4.toml                     = gta4-U21.toml (stage 1; no plan, nothing opens by itself)
  gta4-U21-plan.toml            stage 2: the benchmark without the menu
  gta4-U21-menucheck.toml       only if L+R+Up does not open the menu (the menu opens by itself after 60 s)
  gta4-U21-CPU.toml, -CPUaudio, -Full   a preset without the menu (t4_preset), if ever needed
  Do NOT copy any deko3d_shaders.bin or pipeline_list.bin: keep the SD's.

BEFORE (rename, never delete)
  1. theft4-ultimate.nro (U20) -> theft4-ultimate-u20.nro;  2. logs/ -> logs-U20-<last>;  3. copy the NRO and the tomls;
  gta4-U21.toml -> gta4.toml.  (U20's own result folders U20/CPU/CPUaudio/Full can stay where they are.)

STAGE 1 - THE MENU (2 minutes; hbmenu through title takeover, hold R; no overlay or clock tool)
  a. Load the save. In the game, hold L and R and press UP.  -> does the menu appear?  (note YES / NO)
  b. If yes: R to go to the tabs Options, Bench, Threads: does each show its rows? (Threads: names like "T4 Render").
  c. Bench tab: Preset "CPU" -> "Apply preset" (A). Options tab: do the rows show the CPU values (e.g. Streamer
     "core 3 only")? Then Bench -> "Reset Options keys" (A). Close with +.
  d. Quit the game. Bring back logs/ (all of it: logs/rex/ too, and rex_crash.log if there is one) BEFORE stage 2:
     copy it to the PC as logs-U21-stage1.
  If the menu does NOT appear: copy gta4-U21-menucheck.toml to gta4.toml, start again, load the save and wait 60 s
  after the game's first frame: the menu opens by itself. Note whether you see it. Close with +, quit, bring back logs/
  as logs-U21-menucheck. (This tells the buttons from the drawing.) Then go on with stage 2 anyway.

STAGE 2 - THE BENCHMARK WITHOUT THE MENU (about 6 minutes)
  a. Copy gta4-U21-plan.toml to gta4.toml. Start the game, load the save, walk to a busy street (the same block as
     always) and STAND STILL there, camera still, before 2 minutes from the start.
  b. From 2 minutes after the first frame the game measures by itself, 6 times: Baseline, CPU, CPU+audio, Baseline,
     CPU, CPU+audio (5 s of change, then 30 s each: about 3.5 minutes). Do nothing; listen (gaps, robotic voice) and
     look (stutters). The log says "[bench] plan done" at the end.
  c. Quit. Bring back logs/ (with logs/bench/ and logs/rex/) as logs-U21-plan, deko3d.log, your notes.
  If the menu worked in stage 1 you may also use the Bench tab instead, the same way as U20's README said (30 s
  segments), but the plan is the comparable measurement: do it first.

BRING BACK TO THE PC (into out/console-runs/U21-session/)
  logs-U21-stage1 (or logs-U21-menucheck), logs-U21-plan, deko3d.log, gta4.toml as it ended, your notes.

IF SOMETHING GOES WRONG
  - The game is slow from the start of stage 1, as U20's first run: note it and bring the logs back (the log shows the
    UI thread's CPU).
  - Audio breaks in a CPU+audio segment: note at which minute; the plan goes on by itself.
