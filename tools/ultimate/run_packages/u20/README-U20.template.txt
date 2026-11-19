Theft4-NX U20 - console test package (2026-11-19). ONE session: every preset on the same scenes, from the debug menu.
Docs: docs/switch-port/21-u20-cpu-layout.md, run-protocol.md "Dalla U20", run-index.md (U20-*).

WHAT THE NRO IS
  U19 + three things:
  - The thread layout: GTA IV's threads recognised by role (the RenderThread, the RAGE audio engine, the streamer,
    the task workers ...) and moved between cores WHILE THE GAME RUNS. Core 3 (the process has it in title takeover)
    takes the light threads that do not make the audio; the mixer never moves. MAX-B's street: cores 0-2 full, core 3
    unused; U17-C2 (the mixer on core 3) gave 14.4 fps instead of 9.4 but lost the audio.
  - The debug menu: the game menu (A+B+X+Y+L+R, close with +) has three new tabs (L / R to change tab):
    Debug (every option by category; * = taken at the next start), Bench (presets and benchmark), Threads (each
    thread's CPU, core mask and priority now).
  - The benchmark: each segment writes logs/bench/t4_bench.csv (one row) and logs/bench/seg_NNN.txt.
  Not in it: LTO, PGO, any overclock. Standard clocks: CPU 1020, GPU 460.8, memory 1331.2 MHz.
  The log must say:  build {STAMP} (everyday).  Another stamp: another NRO, the run does not count.

FILES (sdmc:/switch/theft4-ultimate/)
  theft4-ultimate.nro        U20, {NRO_BYTES} bytes, SHA-256 {NRO_SHA}
  gta4.toml                  = gta4-U20.toml (no periodic captures, no stack sampling: clean measurements)
  gta4-U20-CPU.toml, -CPUaudio, -Full   FALLBACK ONLY: the presets as files, if the menu does not open
  Do NOT copy any deko3d_shaders.bin or pipeline_list.bin: keep the SD's.

BEFORE (rename, never delete)
  1. theft4-ultimate.nro (U19) -> theft4-ultimate-u19.nro;  2. gta4.toml (yours) -> gta4-own.toml (if not done);
  3. logs/ of the last run -> logs-U19-<run>;  4. copy the new NRO and the four tomls; gta4-U20.toml -> gta4.toml.

THE SESSION (hbmenu through title takeover, hold R; standard clocks; no overlay or clock tool during the run)
  0. Load the save. Open the menu (A+B+X+Y+L+R), tab Debug: check the rows are there. Tab Threads: the threads show
     names like "T4 Render", "T4 Streamer", "T4 TaskWkr" (if they show XThread... only, say so). Close with +.
  1. For each scene (do them in this order; the same place and the same way each time):
       KITCHEN still (camera on the lamp, nothing moving), STREET ON FOOT (the same block, walking),
       STREET BY CAR (the same road), GARAGE (inside, still).
     In each scene, for each preset in this order: Baseline, CPU, CPU+audio, Full:
       a. Menu -> tab Bench -> Preset: choose it -> "Apply preset" (press A) -> Scene: choose the scene ->
          Duration: 60 s -> Benchmark: Start -> close the menu with +.
       b. Play the scene for 60 s (the segment stops by itself; the Bench tab shows "Start" again and the last
          result line).
       c. Note what you hear (gaps, robotic voice) and see (stutters, missing textures, slow loading).
     The four presets take 4-5 minutes a scene. Streets: start each segment at the same spot.
  2. Optional, if time: in the street, Debug tab, try single keys (e.g. only "Main thread priority" 0x3A, or
     "Task workers" cores 0-3) with a 60 s segment each, scene "Other".
  3. The GPU census (rows marked * are taken at the NEXT start): Bench -> Preset Full -> Apply preset, close the menu
     (it is written to gta4.toml), quit. Start the game again, load the save, play the street 60 s with a segment
     (scene Street on foot). Then Bench -> "Reset Debug keys" (everything back to the defaults), close, quit.

BRING BACK TO THE PC (into out/console-runs/U20-session/)
  logs/ (with logs/bench/ and logs/rex/), deko3d.log, deko3d_variants.txt, gta4.toml as the menu left it, your notes.

IF SOMETHING GOES WRONG
  - The menu does not open: copy gta4-U20-CPU.toml (or -CPUaudio, -Full) to gta4.toml, restart, play the scenes;
    t4_bench_auto_after_s = 60 in gta4.toml starts one 60 s segment by itself 60 s after the first frame.
  - Audio breaks with a preset: note which, press "Reset Debug keys" (live), continue with the next preset.
  - Loading or streaming very slow with CPU presets (core 3 shared with the system): note it; set "Streamer (LZX)"
    in Debug to "0-3, prefer 3" and run that segment again (scene Other).
