# U21: analisi delle run U20, menu che si apre davvero, benchmark senza menu, report CPU

Data: 2026-11-19. Base: U20 (`ef845a0`, doc 21). Etichette dei dati in tutto il documento:
**[SW]** misura fisica su Switch (log della console), **[PC]** misura sul PC, **[S]** stima derivata (formula indicata).
Niente qui è inventato: dove un dato manca è scritto.

## 1. Le quattro run U20 (fonti e cosa contengono)

L'utente ha riportato i log dentro `out/console-runs/u20/COPY_TO_SD/switch/theft4-ultimate/<run>/` (le cartelle sono i
nomi reali; non ci sono copie del `gta4.toml` usato, la configurazione si legge dalle righe `[threads]` del log):

| cartella | ora (log) | config caricata (dal log) | layout realmente applicato (righe `[threads]`, riletto dal kernel) | menu |
|---|---|---|---|---|
| `U20` | 21:29-21:33 | `gta4-U20.toml` = U19-A (tutte le chiavi t4 a 0) | nessuno spostamento: tutti i thread "core base (key 0)" | combo premuta 13 volte (`menu shortcut: the game menu`), **mai** `game menu: open` |
| `CPU` | 21:37 | `gta4-U20-CPU.toml` | streamer/diskcache/path/log/uam/renut_bg `mask 0x8 pref 3`; task/anim worker `mask 0xF`; misc `0xF pref 3`; main e RenderThread `0x3A` | non premuto |
| `CPUaudio` | 21:43 | `gta4-U20-CPUaudio.toml` | come CPU + RAGE audio e audio update `0xF pref 3` | non premuto |
| `Full` | 21:49 | `gta4-U20-Full.toml` | come CPUaudio (+ censimento barriere letto all'avvio) | non premuto |

Configurazione richiesta = applicata in tutte e quattro (ogni riga `[threads]` riporta la maschera riletta, uguale a quella
chiesta). Il mixer non è mai stato spostato (`T4 Mixer` sempre `0x2D`, maschera `0x7`). Script: `out/u21/u20_runs.py`,
`out/u21/prof_blocks.py`, `out/u21/thread_table.py` (copiati in `tools/ultimate/run_analysis/`).

### 1.1 Perché la prima run era "nettamente peggiore" [SW]

Dal primo `menu shortcut` (21:30:00) il thread **`main (UI)` passa da 0,7 % a 104-128 % di un core** e ci resta fino alla
fine, a **priorità 0x2C** (sopra tutti i thread di gioco 0x3A/0x3B) sui core 0-2. In strada la run `U20` fa **5,4 fps**
(mediana) contro 9,8 di U19-A: il thread UI ruba circa un core intero ai thread del frame.

Causa (catena ricostruita, codice + binario):
1. la combo invia F8 al thread UI → `GameMenuDialog::Open()`;
2. `Open()` chiama `theft4::bench::EnsureSampler()` (U20), che faceva `std::thread(SamplerMain).detach()`;
3. sulla Switch `pthread_detach` di newlib/libnx **restituisce sempre ENOSYS** (disassemblato nell'ELF U20:
   `pthread_detach: ... mov w0, #0x58; ret`), quindi `std::thread::detach()` lancia `std::system_error`
   (`std::thread::detach()+0x34 → __throw_system_error`). La base aveva già incontrato lo stesso lancio (sasrt-nx port 72,
   commento in `cpu/banjo_hot_guest.cpp`);
4. il thread del sampler parte (compare `"T4 bench"` nel profilo dal blocco successivo) ma `Open()` non arriva mai a
   `REXLOG_INFO("game menu: open")` né a impostare lo stato: il menu resta chiuso;
5. l'eccezione finisce in `std::terminate` → gestore di crash della base; il gioco non si è chiuso e il thread UI è rimasto
   al 100 % (il punto esatto in cui gira non è nel log: non c'è stack sampling e `rex_crash.log` non è tra i file
   riportati; va cercato sulla SD in `logs/rex/`).

Le run CPU/CPUaudio/Full non hanno toccato la combo: `main (UI)` resta a 0,7 %. Quindi **le tre run con i preset sono
confrontabili tra loro e con U19, la run `U20` no**.

### 1.2 Confronto per carico [SW, scene libere: indicativo, non controllato]

Finestre di 10 s del report ReNut raggruppate per draw a frame (le scene non erano identiche; i numeri sono mediane):

| run | strada (≥2500 draw/frame) fps | p99 ms | GPU ms/frame | render thread ms | CPU totale (di 400 %) | interni (300-2500) fps | GPU ms |
|---|---:|---:|---:|---:|---:|---:|---:|
| U19-A (baseline, stesse chiavi) | 9,8 (4 fin.) | 157 | 37,4 | 50,5 | 349 | 24,2 | 38,5 |
| U19-M | 9,9 (8) | 150 | 42,0 | 54,3 | 338 | 27,9 | 27,6 |
| MAX-A (U18) | 9,7 (6) | 176 | 39,1 | 52,6 | 342 | 25,4 | 37,5 |
| U20 `U20` (bug UI) | 5,4 (4) | 280 | 47,8 | 62,7 | 334 | 18,6 | 33,2 |
| U20 `CPU` | **12,1** (10) | 104 | 47,4 | 53,4 | 332 | **26,6** | 37,2 |
| U20 `CPUaudio` | 11,0 (7) | 121 | 47,3 | 55,0 | 339 | 26,6 | 37,2 |
| U20 `Full` | 11,6 (5) | 107 | 48,9 | 55,5 | 340 | 26,4 | 37,6 |

Lettura: i preset U20 stanno sopra U19/MAX in strada (+13-23 %) e con p99 più basso, coerente con il "leggermente
meglio, 1-2 fps" dell'utente. **Non è una misura controllata** (scene, durata e percorso diversi): la run U21 col piano
automatico serve a confermarla. Negli interni il frame (37,6 ms a 26,6 fps) coincide con il tempo GPU (37,2 ms): lì il
limite è la **GPU**, non la CPU. Il "GPU ms" di ReNut è l'intervallo fra i timestamp d'inizio e fine frame sulla coda, che
include le attese della GPU sul lavoro inviato in ritardo: in strada (47 ms su 83-100 ms di frame) non è tutto lavoro GPU.

### 1.3 Il core 3 [SW]

Con il preset CPU il CPU totale resta ~332-340 % di 400 %, come U19 (~338-349 %): il lavoro spostato sul core 3 non si
somma, sostituisce attesa. L'occupazione **per core** non è nei log U20 (la leggeva solo il campionatore del benchmark, che
non è mai partito per il bug del menu): in U21 il piano automatico la registra (`core0..3` nel CSV). Il mixer resta sui
core 0-2 (U17-C2: sul core 3 l'audio si rompe).

## 2. Correzioni U21 (implementato; verificato sul PC; da verificare sulla Switch)

| cosa | dove | verifica |
|---|---|---|
| Il campionatore è un thread libnx (`threadCreate`, 0x2C, 256 KB), niente `std::thread::detach` | `cpu/t4_bench.cpp` `EnsureSampler` | PC: compila/linka; Switch: build |
| Combo **L+R+Su** (default di `input_menu_combo`; la scorciatoia overlay debug F3 sulle stesse tre si fa da parte) | SDK `switch_input_driver.cpp`, riga del menu | Switch: build; la console dirà |
| Log di ogni passo: `game menu: opening`, `open`, `ImGui frame 1/120 drawn (WxH); overlay so far: recorded N (with draws D), presented P; presents without it: ...` | `game_menu.cpp`, `overlay_drawer.cpp` | PC: righe presenti |
| `t4_menu_open_after_s`: il menu si apre da solo (separa input e disegno) | `t4_bench.cpp`, `game_menu.cpp` `WantsFrame` | PC: si apre, si chiude, F8 lo riapre |
| `t4_preset = "CPU"` (preset per nome dal toml, chiavi live al primo frame) | `t4_bench.cpp`, `gta4_debug_options.cpp` `ApplyPresetLive` | PC: chiavi applicate |
| `t4_bench_plan` + `t4_bench_warmup_s`: preset in sequenza, riscaldamento, segmento, ritorno a `t4_preset` | `t4_bench.cpp` `PlanTick` (sul thread del campionatore) | PC: piano Baseline→CPU, 2 segmenti nel CSV |
| Scheda "Debug" rinominata **Options**; durata predefinita del segmento 30 s | `game_menu.cpp` | — |
| Parser del piano puro + test host | `cpu/bench_plan.h`, `tools/ultimate/test_bench_plan.cpp` | host: tutti i controlli passano |

Sul PC il menu non si vede, ed è spiegato: i dialoghi dell'app usano la copia di Dear ImGui dell'eseguibile, mentre il
drawer dell'SDK rende la propria (log PC: `recorded 1078 (with draws 0)`). Sulla Switch esiste una sola copia (gpu.cmake,
`app_imgui.h`): la riga `with draws D, presented P` lo proverà sulla console. **Il menu non è dichiarato funzionante.**

## 3. Report CPU per Chansey

Fonti: (A) **[SW]** U20 run `CPU`, 10 finestre in strada, CPU per thread dal profilo a 10 s (tick del kernel), priorità e
maschera rilette dal kernel; (B) **[SW]** MAX-A (U18, 18/11), 8 intervalli in strada con stack sampling a 1 ms, simboli
dall'ELF `u18max-b-base` (`tools/ultimate/run_analysis/prof_sym.py`); (C) **[S]** ms a frame = CPU del thread × quota della
funzione × durata media del frame (95,4 ms in B; 82,6 ms in A). Nessuna misura PC in questa sezione.

### 3.1 Thread in strada [SW, fonte A: 12,1 fps mediani, CPU totale 332 % di 400 %]

| thread (ruolo, funzione d'ingresso) | CPU % di un core | priorità | core preferito | maschera | [S] ms CPU / frame |
|---|---:|---|---|---|---:|
| XAudio mixer `T4 Mixer` (82169400) | 85,2 | 0x2D | -1 | 0x7 | 70,5 (audio continuo, non legato al frame) |
| ReNut render (host) | 60,8 | 0x2C | 1 | 0x2 | 50,3 |
| Main XThread (829A0810) | 42,5 | 0x3A | -1 | 0x7 | 35,1 |
| [GTA] RenderThread `T4 Render` (82193B80) | 41,1 | 0x3A | -1 | 0x7 | 34,0 |
| sysTaskManager ×3 `T4 TaskWkr` (827EE518) | 36,0 (somma) | 0x3B | -1 | 0xF | 29,8 |
| [RAGE Audio] Engine `T4 RageAudio` (828935C0) | 24,6 | 0x3B | -1 | 0x7 | 20,4 |
| pgStreamer `T4 Streamer` (827DE808) | 12,4 | 0x3B | 3 | 0x8 | 10,3 |
| XMA Decoder (host) | 9,8 | 0x2B | -1 | 0x7 | 8,1 |
| crmtScheduler ×3 `T4 AnimWkr` (8272A710) | 9,5 (somma) | 0x3B | -1 | 0xF | 7,9 |
| GTA Audio Update `T4 AudioUpd` (8221D838) | 3,4 | 0x3B | -1 | 0x7 | 2,8 |

"Core effettivamente usato": non misurato in U20 (§1.3). Attese del thread di gioco sul renderer [SW]: ~10 attese di fence
al secondo, 144-151 ms/s (~15 % del tempo del thread). Render thread ReNut 55-66 ms/frame, GPU 49 ms/frame,
~5.000 draw/frame, 750-860 barriere "fragments"/frame (finestre di `CPU/logs/renut_001.log`).

### 3.2 Funzioni più costose [SW, fonte B: 10,5 fps medi, 95,4 ms/frame]

| thread | funzione (indirizzo guest o simbolo host) | % dei campioni del thread | [S] ms/frame |
|---|---|---:|---:|
| mixer (95,2 % di un core) | `sub_8216D7E0` (router/mix XAudio, generato) | 36,5 | 33,2 |
| mixer | `rage_biquad` 828C2D28 (nativo esatto) | 15,7 | 14,3 |
| mixer | `rage_reverb` 828C6740 (nativo esatto) | 11,7 | 10,6 |
| mixer | `sub_82185E38` | 8,9 | 8,0 |
| mixer | `sub_828C7848` | 5,9 | 5,4 |
| mixer | `rage_limiter` 828C5A58 (nativo) | 3,4 | 3,1 |
| ReNut render (59,7 %) | `FastDrawLocked` | 18,7 | 10,6 |
| ReNut render | `PushFloatConstants` | 7,4 | 4,2 |
| ReNut render | `WholeGeometryTry` | 6,7 | 3,8 |
| ReNut render | `FillTextures` | 5,2 | 3,0 |
| RenderThread (40,9 %) | `CaptureDelta` (cattura del device per draw) | 9,0 | 3,5 |
| RenderThread | `memmove` | 4,3 | 1,7 |
| RenderThread | `render_thread::Push` | 3,9 | 1,5 |
| Main (37,8 %) | piatto: prima funzione `sub_828D9E50` | 3,4 | 1,2 |
| RAGE audio (26,6 %) | `sub_828A0A38` / `sub_8289F7A8` / `sub_828AA448` / `sub_82896E28` | 20,1 / 13,9 / 10,7 / 8,1 | 5,1 / 3,5 / 2,7 / 2,1 |
| pgStreamer (12,3 %) | `sub_829B2600` (decompressione LZX) | 79,9 | 9,4 |
| task worker (3 × 11,5 %) | `sub_8294E390` (attesa/scansione dei job) | 26-30 | ~3 ciascuno |
| XMA Decoder (10,2 %) | `memmove` / `DecodeFrame` / `memset` | 18,7 / 7,2 / 7,2 | 1,8 / 0,7 / 0,7 |
| uam (8,7 %) | compilatore Mesa (nv50_ir, glsl) | sparso | — |

Spinlock: `xeKeKfAcquireSpinLock` 1,2 % del mixer; `RtlEnterCriticalSection_raw` 1,6 % del RAGE audio. Nessun lock singolo
domina.

### 3.3 Opportunità (lavoro da togliere, non da spostare), in ordine di guadagno atteso

1. **Mixer XAudio `sub_8216D7E0`**: 31 % di un core da solo. Un nativo esatto (stesso output bit per bit, come
   biquad/reverb/limiter, con modalità di verifica A/B) è la riduzione più grande disponibile. Rischio audio: solo se
   non esatto; va fatto con il verificatore della base (`localize_native.py`, `banjo_hand_*` con verify).
2. **ReNut render thread** (`FastDrawLocked`, push delle costanti, `WholeGeometryTry`): ~60 % di un core, ~5.000 draw/frame.
   Meno lavoro per draw (costanti già spinte: "the same 58-66 %" nel report; texture slot già 70-75 % dalla cache).
3. **Cattura per draw sul RenderThread** (`CaptureDelta` + `memmove`, ~13 % del thread): device snapshot da 470-490 byte
   a draw, 500k draw/10 s.
4. **pgStreamer LZX `sub_829B2600`**: 80 % del thread, un candidato nativo puro (decompressione deterministica).
5. **Task worker `sub_8294E390`**: 26-30 % del loro tempo nella funzione d'attesa dei job: da verificare se è attesa
   attiva (allora `gta4_job_poll_yield`, già presente come opzione *, è la leva).

Nessuna di queste è implementata in U21: la priorità di U21 era rendere misurabile la prossima prova (menu, piano).

## 4. GPU e glitch [nessun fix in U21]

Prove disponibili: MAX-A (clamp 7e3 globale off → niente disco, finestre nere), MAX-B (varianti di barrier: glitch
uguali, chiavi caricate), U19 (clamp selettivo: nessuna differenza percepita), U20 (750-860 barriere "fragments"/frame con il
preset CPU nel report, ~1.800 nella stima U20 sul totale; 4.000-5.000 draw). Nessuna di queste isola la prima divergenza:
servono catture dello stesso frame a confronto (PC D3D12 contro deko3d) della scena della lampada. In U21 non si applica
nessun fix basato su ipotesi. Prossimo passo proposto (dopo la verifica del menu): catture `banjo_renut_capture` della
stessa inquadratura nelle due pipeline, passata per passata, per i tre difetti separati (luci/ombre, disco, vetri).

## 5. Deadpool-NX

`D:\theft4-tmp\research\deadpool-nx` aggiornato con `git fetch` il 2026-11-19: la testa remota è ancora `bbccab91`
(quella studiata in doc 21 §3). Nessun elemento nuovo; le conclusioni del doc 21 restano valide.

## 6. La prossima prova sulla Switch (breve, a tappe)

Pacchetto `out/console-runs/u21` (NRO `135452db9f16+u21`, 67.938.501 byte, SHA-256
`02f7b21a7141ff9e386e8a0bc7cacfe530ee390441775b8c3312369d0ed91c85`; generatori in `tools/ultimate/run_packages/u21/`),
istruzioni in `README-U21.txt`. Tappa 1 (2 minuti): L+R+Su apre il menu? Le tre schede?
Un preset si applica? Se la tappa 1 fallisce: `gta4-U21-menucheck.toml` (apertura automatica) dice se il problema è
l'input o il disegno, e la tappa 2 si fa comunque **senza menu** con `gta4-U21-plan.toml` (Baseline, CPU, CPU+audio due
volte, 30 s ciascuno, in strada da fermi).
