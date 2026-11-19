# U20: il collo di bottiglia CPU, Deadpool-NX, il layout dei thread, il Debug Menu e il benchmark integrato

Data: 2026-11-19. Base: `32c6b46` (U19). Clock di riferimento: CPU 1020, GPU 460,8, memoria 1331,2 MHz, nessun overclock,
niente LTO/PGO. **Nessuna misura su console di U20 ancora**: tutto quello che è "atteso" qui è un'ipotesi da misurare con
la run comparativa (sezione 7), non un risultato.

## 1. Baseline: cosa dicono i dati esistenti

**U19 (A/L/G/M).** I log della sessione U19 non sono sul PC (`out/console-runs/U19-*` non esiste): il giudizio "nessuna
differenza percepibile" è dell'utente e non è confermabile in numeri da qui. Lo è per MAX-A/MAX-B, che U19 ha solo ritoccato
(clamp 7e3 per modo di miscela e `census::On()` in linea: nessuna delle due tocca il tempo di frame della strada, e L/G
erano run di controllo visivo, M la sola variante di scheduling: il main a 0x3A da solo).

**MAX-B, run A (`out/console-runs/18MAX-A`, ELF `u18max-b-base`), strada (8 intervalli < 12 fps), `prof_sym.py`:**

| thread | ruolo (U20) | CPU (% di un core) | dove |
|---|---|---|---|
| XThreadE8ECD9C0, 0x2D | mixer XAudio | 95,2 | router `8216D7E0` 36,5 %, biquad nativo 15,7, riverbero nativo 11,7, `82185E38` 8,9 |
| ? (core 1, 0x2C) | render thread di ReNut | 59,7 | FastDrawLocked 18,7, PushFloatConstants 7,4, WholeGeometryTry 6,7, FillTextures 5,2 |
| XThreadE8F741E0, 0x3B | [GTA] RenderThread | 40,9 | CaptureDelta 9,0, memmove 4,3, Push 3,9, codice di rendering del gioco |
| Main XThread, 0x3B | main | 37,8 | piatto (nessuna funzione oltre 3,4 %) |
| XThreadF7200340, 0x3B | [RAGE Audio] Engine Thread | 26,6 | `828A0A38` 20,1, `8289F7A8` 13,9, `828AA448` 10,7 |
| XThreadF6FE73C0, 0x3B | pgStreamer::Worker | 12,3 | LZX `829B2600` 79,9 % |
| 3 x XThread..., 0x3B | sysTaskManager worker | 3 x 11,5 | `8294E390` ~28 % ciascuno |
| XMA Decoder, 0x2B | host | 10,2 | memmove, DecodeFrame |
| ? (core 2, 0x3B) | uam (Mesa nv50) | 8,7 | compilazioni di varianti in background |

Il processo ha **4 core (mask 0xF)** in title takeover, ma ogni thread del gioco ha mask **0x7**
(`banjo_system_core = 0`: il wrap di `svcSetThreadCoreMask` toglie il core 3 a ogni maschera di più core). Sui core 0-2: il
render thread di ReNut fisso sul core 1 a 0x2C, il mixer a 0x2D (sopra i thread del gioco), e **tutto il resto a 0x3B**,
time-sliced a 10 ms: main, RenderThread, audio RAGE, streaming, worker, uam (fisso sul core 2). Domanda sui core 0-2: ~338 %
su 300 %.

**Percorso critico.** Dal log ReNut della stessa run (10 s, strada): 8,0-9,6 fps, frame medio 104-125 ms, p99 185-203 ms;
render thread di ReNut occupato 57-72 ms a frame (non saturo), GPU 39-42 ms; il thread del gioco aspetta il renderer ~6 %
(fence, 60-64 ms al secondo). Il frame non è limitato né dal render thread dell'host né dalla GPU: è la catena del gioco
(main e RenderThread, ~40 % ciascuno di CPU) che **aspetta un core** dietro gli altri thread a 0x3B.

**Prova già in archivio (U17).** C2 (il mixer da solo sul core 3) dava **14,4 fps in strada contro 9,4** (+53 %) liberando
un core intero dai core 0-2; perdeva l'audio (72 %) perché il mixer (~1 core) non ci sta in quello che il sistema lascia del
core 3, e affamava i servizi del sistema (letture SD 10 -> 51 ms) perché girava a 0x2D. C1 (mixer che preferisce il core 3):
+16 % e audio 81 %. **Conclusione: la leva CPU più grande misurata finora è liberare i core 0-2; non va spostato il mixer ma
i thread leggeri che non fanno l'audio, a bassa priorità.**

**Altri risultati ancora validi.** Il nativo del biquad non dà niente (latenza della catena seriale); il router del mix è
limitato dalla memoria; limiter e riverbero nativi restano il guadagno audio di MAX-A; cucina e filmato sono limitati dalla
GPU (37-38 ms); la risoluzione dinamica non scala la GPU (U16): **la GPU non è limitata dal riempimento**. In strada il
contatore deko3d dà ~1.800 barriere Fragments e ~1.900 invalidazioni di texture **a frame** (145.271 e 152.030 in 81 frame)
su ~4.000-5.000 draw: candidato principale del costo GPU per draw, da censire per motivo (sezione 5).

## 2. I thread di GTA IV, per ruolo (letti dal codice generato e dall'immagine)

`sysIpcCreateThread` (`sub_827DAF00`, 14 chiamanti) passa a `CreateThread` il trampolino `0x827DADF0` e un blocco la cui prima
parola è la funzione del thread; il nome (r7) viene scartato, ma è una stringa dell'immagine: letta da `out/renut_image.bin`.
Il processore Xenon è passato a `XSetThreadProcessor` (r9).

| funzione | nome nel gioco | hw Xenon | ruolo |
|---|---|---|---|
| `82193B80` | [GTA] RenderThread | 3 | render |
| `828935C0` | [RAGE Audio] - Engine Thread | 5 | rage_audio |
| `8221D838` | GTA Audio Update | 5 | audio_upd |
| `827DE808` | [RAGE] pgStreamer::Worker (in ciclo) | var. | streamer (LZX) |
| `827DB8B0` | [RAGE] DiskCache | 2 | diskcache |
| `827EE518` | worker di sysTaskManager (nome dal chiamante) | maschera | task_worker |
| `8272A710` | [RAGE] crmtScheduler[%d] | var. | anim_worker |
| `822A0720` | PathServerThread | - | path |
| `821966D0` | RMPTFX Update | 1 | particles |
| `82972EF0`, `82207EE0`, `826261C0`, `825F5BD8`, `8298E6B0` | netConnectionManager, Telemetry, Enumerate Content, AsyncProbeMgr, (dal chiamante) | | guest_misc |
| `82169400` / `821694C8` (ExCreateThread) | XAudio supervisor (mixer) / peon | | mixer / xaudio |

## 3. Deadpool-NX (BanhMi93P/deadpool-nx, 48 commit, clonato in `D:\theft4-tmp\research\deadpool-nx`)

Stessa architettura (renut_nx_ultimate_base fino ai port 142-154, ReXGlue, ReNut, plume/deko3d). I commit propri di Deadpool
(`8c90b5ca` ... `bbccab91`) sono:

| commit | cosa | trasferibile a GTA IV |
|---|---|---|
| `cc060d4a` | spegne di default i port 144-151 "pericolosi": `banjo_async_present` (picchi di pacing 60-130 ms), `spin_hint_yield` ("stalli di spinlock"), `blur_small_alloc_mb` (allocatore UE3), `native_16bit`, `dynamic_texture_rows`, `stream_redeem`, `texture_pool` (texture nere in UE3) | **idea sì, valori no**: per GTA IV U18-1/MAX-A non hanno mostrato regressioni; `banjo_async_present` e `blur_small_alloc_mb` sono nel Debug Menu (*) per un A/B. `spin_hint_yield` è un'opzione del codegen (rigenerazione + guardia): non in questo ciclo |
| `8c90b5ca` | TLS dei thread azzerata all'uscita (`RexSwitchSanitizeThreadTls`, distruttori pthread rotti), `TimerQueue` senza `std::jthread`, spinlock del kernel tollerante a contesti non guest, wrap di `__cxa_get_globals` | correzioni di stabilità di uscita/eccezioni: GTA IV non ne ha i sintomi; non importate |
| `f33b6316`, `bbccab91` | XMA 5.1: divisione dei pacchetti e blocco; `host_path_file` | correzione XMA da tenere d'occhio se compaiono blocchi audio; non riprodotta qui |
| `ea2dffc5`, `405b73af` | FMOD (riverbero), cache dei target inutilizzati, shader | specifici di UE3/FMOD |
| `bbccab91` | `switch_perf.cpp` riformattato + `deadpool_perf_log` | nessun meccanismo nuovo: è il profiler della base |
| README | LTO + PGO nella release; la guida di SASRT: "il guadagno CPU più grande è stato PGO + LTO (+9,2 % fps)" | conferma che LTO/PGO restano la leva successiva, esclusi da questo ciclo (vincolo dell'utente) |

**Nessuna ottimizzazione di scheduling o di core in Deadpool-NX** (le 596 righe di `xthread.cpp` sono riformattazione).
Il layout dei thread di U20 non viene da lì: viene dalla misura C1/C2 di U17 e dal profilo di MAX-B.

## 4. Il layout dei thread (CPU, il cambiamento principale)

`ultimate/app/src/cpu/gta4_threads.{h,cpp}` e `gta4_threads_rules.h` (regole pure, test host).

- **Classificazione.** `XThread::Execute` chiama (simbolo debole, solo Switch) `RexAppGuestThreadStarting(entry, context,
  base, name, game_cpu)` sul thread nuovo, prima della prima istruzione guest. Per il trampolino RAGE si legge la prima parola
  del blocco (`context`): la funzione reale -> ruolo. Il thread prende un nome leggibile nel profilo ("T4 Render",
  "T4 Streamer", "G 82972EF0"...). I thread dell'host si riconoscono dal nome che si danno: ora nominati `renut render`,
  `rnbg <lavoro>` (prebuild, ring cleaner, list writer, spare chunk), `uam compile`; già nominati `XMA Decoder`,
  `Log writer`.
- **Chiavi** (`Theft4/Threads`, tutte a caldo: il menu chiama `ApplyLayout` dopo ogni cambio): `t4_core_<ruolo>` per
  streamer, diskcache, rage_audio, audio_update, task_workers, anim_workers, path_server, particles, guest_misc,
  xma_decoder, uam, renut_bg, log_writer: 0 la maschera della base, 1 core 0-2, 2 solo core 3, 3 core 0-3 preferendo il 3,
  4 core 0-3. `t4_prio_main`, `t4_prio_render`: -1 (0x3B della base) o 0x38-0x3A. **Mai spostati**: mixer, peon XAudio,
  render thread di ReNut (risultati U17).
- **Applicazione.** `__real_svcSetThreadCoreMask` (il wrap toglierebbe il core 3) e `svcSetThreadPriority` sull'handle del
  thread; maschera e priorità di partenza registrate e restituite con la chiave a 0/-1. Una riga `[threads]` per thread e per
  cambio: maschera, core preferito e priorità **riletti dal kernel**, con il prima.
- **Rischi.** Il sistema usa circa metà del core 3 (banjo-nx): i thread spostati lì ricevono meno CPU (lo streaming può
  rallentare i caricamenti; il benchmark registra la CPU di ognuno). I thread spostati restano a 0x3B, sotto i servizi del
  sistema che C2 affamava a 0x2D; l'XMA decoder è a 0x2B e per questo non è nei preset. La catena main/RenderThread a 0x3A
  passa davanti agli altri thread del gioco, non al mixer né al render thread dell'host.

**Preset** (`gta4_debug_options.cpp`, una tabella con il valore di ogni chiave in ogni preset):

| chiave | Baseline | CPU | CPU+audio | GPU | Full |
|---|---|---|---|---|---|
| t4_prio_main / t4_prio_render | base | 0x3A | 0x3A | base | 0x3A |
| t4_core_streamer, diskcache, path_server, log_writer, uam, renut_bg | base | solo core 3 | solo core 3 | base | solo core 3 |
| t4_core_guest_misc | base | 0-3 pref. 3 | 0-3 pref. 3 | base | 0-3 pref. 3 |
| t4_core_task_workers, anim_workers | base | core 0-3 | core 0-3 | base | core 0-3 |
| t4_core_rage_audio, audio_update | base | base | 0-3 pref. 3 | base | 0-3 pref. 3 |
| sasrt_deko3d_diag_barriers (*) | off | off | off | on | on |

CPU spostabile stimata dal profilo di MAX-B: CPU ~55 % di core fuori dai core 0-2 (streaming 12, uam 9, renut_bg ~6,
worker parzialmente, misc), CPU+audio ~85 % (più audio RAGE 27 e update). **Stima, non misura.**

## 5. GPU

Nessuna modifica del renderer in U20 (nessuna cattura GPU possibile da qui). Fatto: il preset GPU accende il censimento dei
motivi delle barriere (`sasrt_deko3d_diag_barriers`, `barrierWhy` di plume): con ~1.800 barriere Fragments a frame in strada,
il prossimo intervento GPU parte da quali transizioni le producono. Il tempo GPU per frame (timestamp di ReNut) è misurato in
ogni segmento del benchmark separatamente dal render thread: un guadagno CPU non viene scambiato per un guadagno GPU.

## 6. Debug Menu e benchmark

**Menu.** Il menu di gioco della base (blur-nx, porta 158/177-180: ImGui, A+B+X+Y+L+R, chiuso con +, chiavi applicate con
`SetFlagByName`, `gta4.toml` riscritto chiave per chiave alla chiusura) con tre schede nuove:
- **Debug**: le opzioni per categoria (CPU e scheduling, affinità, job system, rendering e deko3d, shader e pipeline,
  memoria e cache, audio, diagnostica), ognuna con id stabile (la chiave), default (quello della NRO), descrizione nel piè di
  pagina; `*` = letta all'avvio (scritta per il prossimo). Solo chiavi che il codice legge davvero: a caldo solo dove il codice
  la rilegge a ogni uso (layout, `switch_yield_backoff`, campionatore). Le altre (`gta4_hand_*`, barriera dei vertex shader,
  clamp, resolve skip, async present, allocatore, cache XMA, `gta4_job_poll_yield`) sono latch all'avvio: marcate `*`.
- **Bench**: preset + "Apply preset", scena, durata (30/60/90/120 s o manuale), Start/Stop, "Reset Debug keys" (ogni chiave al
  default: tolta da `gta4.toml` alla chiusura); sotto, i numeri degli ultimi 5 s.
- **Threads**: ogni thread con CPU, ruolo, maschera e priorità attuali.

**Benchmark** (`t4_bench.{h,cpp}`, `bench_stats.h`): tempi di frame dallo Swap del gioco (anello di 32.768), GPU e render
thread dalle misure di ReNut, draw a frame; con il campionatore (`t4_bench_sampler`, ~0,3 ms al secondo; spegnibile) la CPU
di ogni core (idle letto spostandosi su ogni core: include il lavoro del sistema sul core 3) e di ogni thread, consegna audio
(contatori 24/25 del profiler) e ms del mixer per blocco. Un segmento parte e si ferma sul tick del campionatore (frame,
core e thread sullo stesso intervallo). Uscite: `logs/bench/t4_bench.csv` (una riga a segmento: fps, frame medio/p50/p95/p99/
max, oltre 50/100 ms, 1 % low, GPU, render, draw, core 0-3, audio, mixer, CPU per ruolo, opzioni) e `logs/bench/seg_NNN.txt`
(tutti i thread con maschera e priorità rilette dal kernel, il layout applicato).

## 7. La run comparativa (una sessione)

Pacchetto `out/console-runs/u20` (README-U20.txt; generatori in `tools/ultimate/run_packages/u20/`): NRO, `gta4.toml` =
`gta4-U20.toml` (le chiavi di U19-A senza catture periodiche né campionamento a stack) e, solo come riserva se il menu non si
aprisse, `gta4-U20-{CPU,CPUaudio,Full}.toml`. Sessione: per ogni scena (cucina ferma, strada a piedi, strada in auto, garage)
i preset Baseline, CPU, CPU+audio, Full dalla scheda Bench, un segmento da 60 s ciascuno dallo stesso punto; poi il
censimento delle barriere (Full applicato, riavvio, 60 s di strada); infine Reset. Da riportare: `logs/` (con `bench/` e
`rex/`), `deko3d.log`, `deko3d_variants.txt`, il `gta4.toml` lasciato dal menu, le note d'ascolto. Regole di lettura in
`run-protocol.md` "Dalla U20".

## 8. Prove (2026-11-19)

- **Test host** `tools/ultimate/test_gta4_threads_rules.cpp` (clang 22 dell'host, `-std=c++20 -Wall`): ruoli delle 14
  funzioni RAGE e degli ingressi XAudio/main, nomi dei thread dell'host, ogni modo di core contro le maschere di processo
  0x3/0x7/0xB/0xF (mai un core fuori dal processo, il preferito sempre nella maschera, niente core 3 con 0x7), percentili e
  1 % low su serie note: **tutto passato**.
- **Build PC** (stessa ora di configurazione di U19, `SOURCE_DATE_EPOCH=1795012260`): `version.h` invariato, **nessun passo
  del generatore** (`codegen.build.stamp` stesso mtime; copia di sicurezza di `app/generated` in
  `D:\theft4-backups\generated-u20-before`), `rexglue.exe` ricollegato (l'SDK cambiato) senza effetto sul codegen (è una
  dipendenza order-only). Un primo tentativo fermato da un errore di compilazione in `t4_bench.cpp`, corretto.
- **Run PC** (`out/u20/pc-smoke`, `--game_data_root=<cartella del gioco>`, `--t4_bench_auto_after_s=20`): segmento automatico
  di 25 s scritto (`t4_bench.csv`, `seg_001.txt`: 8.215 frame, p50/p95/p99, GPU e render thread, le opzioni), menu aperto e
  chiuso con F8/Esc (log). **Il PC non disegna gli overlay ImGui** in questo percorso (né il menu né l'FPS della base:
  catture identiche con e senza): il menu si verifica sulla console. Senza `--game_data_root` il PC aspetta il dialogo della
  cartella subito dopo "Vsync off" (sembra un blocco, non lo è).
- **Build Switch** (`tools/ultimate/build_switch.bat everyday`, 1 job, `THEFT4_BUILD_LABEL=u20`, fuori dall'albero dei
  processi di Claude Code): commit `0216cef` poi `ef845a0` (l'etichetta del preset nei segmenti), incrementale, exit 0;
  stamp **`ef845a0d3cb9+u20`** (pulito). `package_switch.py` (cache U10 `uam110-sw8-bnx4`, manifest `dksh-u10.json`):
  tutti i controlli passati; **NRO 67.922.117 byte, SHA-256 `43225c90302e8cdd7651299df08d038a4f4036e2f3ae596a09d8ae0df9698953`**;
  manifest `ultimate-manifests/switch-u20.json`. Nell'ELF: `RexAppGuestThreadStarting` definito (il riferimento debole
  dell'SDK si risolve), `ApplyLayout`, `OnGameFrame`, `DrawLive`, le chiavi `t4_*` e i testi del menu.
- **Non verificato (serve la console):** che il kernel accetti le maschere con il core 3 per i thread dell'applicazione
  (C1/C2 di U17 dicono di sì), quanto del core 3 resta ai thread spostati, l'effetto su fps/p95/p99, l'audio con il preset
  CPU+audio, il disegno e la navigazione del menu.
- **Push:** `git@github.com: Permission denied (publickey)`; commit locali su `sync-clean` (nessuna chiave o credenziale
  toccata).

## 9. Dopo la console (U21, 2026-11-19)

Letto in `22-u21-report.md`: il Debug Menu non si apriva (`std::thread::detach` lancia su Switch, §1.1 del doc 22), le run
con i preset da toml danno strada 11,0-12,1 fps contro 9,8 di U19-A (scene libere). Lo studio Deadpool-NX (§3 qui sopra)
resta valido: la testa remota è ancora `bbccab91` (`git fetch` del 2026-11-19), nessun commit nuovo.
