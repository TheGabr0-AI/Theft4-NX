Theft4-NX U22 - console test package (2026-11-20). Docs: docs/switch-port/22-u21-report.md section 7 (U22).

WHY U21 TOLD US NOTHING NEW
  All five U21 folders say "build ef845a0d3cb9+u20" in their log: the console started U20's NRO (its renamed copy
  theft4-ultimate-u20.nro was still in the same folder, with the same name in hbmenu). So:
  - the "empty window" was U20's debug overlay (L+R+Up = F3 in U20): it never received the frame statistics. Fixed;
  - the plan's crash was U20's benchmark sampler (std::thread::detach, not supported by libnx; fixed in U21);
  - CPU / CPUaudio / Full used t4_preset, which U20 does not know: all five runs were U20 with the base layout
    (street 9.2-10.2 fps; U20's own CPU-layout runs: 11.0-12.1 fps).
  The log must say:  build {STAMP} (everyday).  Another stamp: another NRO, the run does not count.
  Not in it: LTO, PGO, any overclock. Standard clocks: CPU 1020, GPU 460.8, memory 1331.2 MHz.

BEFORE (move, never delete)
  1. MOVE every old NRO OUT of sdmc:/switch/ (for example to sdmc:/theft4-old/): theft4-ultimate.nro (U21 or U20)
     and theft4-ultimate-u20.nro. hbmenu lists every .nro under /switch, all called "Theft4 Ultimate".
  2. logs/ -> logs-U21-session (rename).  3. Copy the NRO and the tomls.  gta4-U22.toml is already gta4.toml.
  4. In hbmenu, on "Theft4 Ultimate", the VERSION must read 0.7.0-u22. If it does not, stop: wrong NRO.
  Do NOT copy any deko3d_shaders.bin or pipeline_list.bin: keep the SD's.

FILES (sdmc:/switch/theft4-ultimate/)
  theft4-ultimate.nro        U22, {NRO_BYTES} bytes, SHA-256 {NRO_SHA}
  gta4.toml                  = gta4-U22.toml: the CPU+audio thread layout (U20's best measured), audio natives OFF
  gta4-U22-plan.toml         stage 2: the A/B of the new audio natives without the menu
  gta4-U22-NX.toml           stage 3: the layout AND the audio natives (listen to it)
  gta4-U22-AudioNX.toml      the audio natives alone (base layout)
  gta4-U22-stereo.toml       stage 3b, optional: the game mixes stereo itself (listen for missing voices)
  gta4-U22-drawlog.toml      stage 4: the glitch hunt (draw logs of flickering frames)
  gta4-U22-menucheck.toml    only if L+R+Up does not open the menu (it opens by itself 60 s after the first frame)

STAGE 1 - THE MENU (2 minutes; gta4.toml as it is)
  a. Load the save. Hold L and R, press UP. Does the "Theft4" menu appear (tabs Options / Bench / Threads)? YES / NO.
     Note what you see (an empty window is the answer we need too).
  b. If yes: R to the tabs; Options has a new group "Audio, inexact (U22)". Close with +.
  c. Quit the game; copy logs/ to the PC as logs-U22-stage1.
  If NO: gta4-U22-menucheck.toml -> gta4.toml, start, load, wait 60 s: does it open by itself? logs as logs-U22-menucheck.

STAGE 2 - THE AUDIO A/B (about 6 minutes, no menu)
  gta4-U22-plan.toml -> gta4.toml. Start, load the save, walk to the usual busy street and STAND STILL there (camera
  still) before 90 s from the start. The game measures by itself 8 times 30 s: Baseline, AudioNX, CPUaudio,
  CPUaudio+NX, twice. LISTEN: from about minute 2 every 35 s the audio natives go on and off. Note any crackle, gap,
  missing siren / engine / voice, and when. The log says "[bench] plan done" at the end. Quit; logs as logs-U22-plan.

STAGE 3 - PLAY WITH IT (5-10 minutes)
  gta4-U22-NX.toml -> gta4.toml. Play normally: drive, a chase if you can, an interior. Notes: fps feel, audio
  (sirens, engines, radio, voices), any crackle. logs as logs-U22-NX.
  3b (optional, 3 minutes): gta4-U22-stereo.toml -> gta4.toml, the same; is any voice or sound missing? logs-U22-stereo.

STAGE 4 - THE GLITCHES (3 minutes)
  gta4-U22-drawlog.toml -> gta4.toml. Go to a place where a light, a lamp's halo or a window FLICKERS (night is best)
  and stand still there, camera still, from 60 s after the start for 2 minutes. Note what flickers and where.
  logs as logs-U22-drawlog (the log is bigger than usual: the draws of 24 frames).

BRING BACK TO THE PC (into out/console-runs/U22-session/)
  the logs-U22-* folders (each with logs/rex/ and logs/bench/), deko3d.log, your notes per stage.

IF SOMETHING GOES WRONG
  - Audio breaks in an AudioNX or CPUaudio+NX segment: note the minute; each native has its own key (gta4_anx_* in
    Options, or false/0 in the toml) to find which one.
  - A crash: logs/rex/rex_crash.log is the first thing to bring back.
