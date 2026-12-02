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

## 7. U22 (2026-11-20): la sessione U21 letta, i nativi audio non esatti, il menu, la caccia ai glitch

Livelli usati: **analizzato** · **implementato** · **testato su PC** · **verificato su Switch** · **misurato su Switch**.

### 7.1 La sessione U21 [SW: log letti; nessuna misura nuova della build U21]

Le cinque cartelle (`out/console-runs/u21/COPY_TO_SD/switch/theft4-ultimate/{U21,plan,CPU,CPUaudio,Full}`) dicono tutte,
alla riga 3 del log, `build ef845a0d3cb9+u20 (everyday)` e `game menu buttons: A+B+X+Y+L+R`: **la console ha avviato
la NRO U20** (la sua copia rinominata `theft4-ultimate-u20.nro` era nella stessa cartella, con lo stesso nome in hbmenu).
La NRO U21 (`135452db9f16+u21`) non è mai stata eseguita. Di conseguenza:

- **"Il menu si apre ma è vuoto"**: in U20 L+R+Su è la scorciatoia F3 (`menu shortcut: F3` 8 volte nella run U21, 2 in
  `plan`), che apre l'overlay di debug dell'SDK (`overlay_debug.txt` salvato accanto al toml). Quell'overlay non ha mai
  ricevuto le statistiche: `ReXApp::SetGuestFrameStats` non ha chiamanti, quindi la finestra "Debug" è vuota (solo il
  titolo). **Corretto in U22** (`renut_app.h`: le statistiche di Renut, fps e ms). Il menu del gioco U21/U22 non è
  ancora stato visto sulla console.
- **Crash del piano**: `plan/logs/rex/rex_crash.log`, `std::terminate: std::system_error: Function not implemented`,
  simboli con l'ELF U20: `__terminate` ← `std::thread::detach()` ← `theft4::bench::EnsureSampler()` ←
  `theft4::bench::Start` ← `OnGameFrame` ← `D3DDevice_Swap_hook`. È il segmento automatico di U20 (`t4_bench_auto_after_s
  = 120` del toml del piano, che U20 conosce) con il `detach()` che libnx non supporta: lo stesso difetto già corretto in
  U21 (thread libnx). Avvenuto 2 minuti dopo l'avvio, come il toml chiedeva.
- **CPU / CPUaudio / Full "non migliori, forse peggio"**: i toml U21 dicevano solo `t4_preset = "..."`, chiave che U20
  non ha: le tre run sono **U20 con il layout base**. Tabella (`tools/ultimate/run_analysis/u20_runs.py`, finestre di
  10 s raggruppate per carico; scene libere):

| run (NRO) | layout reale | strada: fps mediani | p99 ms | draw/frame | CPU tot % |
|---|---|---:|---:|---:|---:|
| "U21" (U20) | base | 9,9 | 146 | 4.197 | 300 |
| "plan" (U20) | base (crash a 2 min) | 15,2 (1 finestra) | 101 | 2.947 | 292 |
| "CPU" (U20) | base | 9,2 | 156 | 4.275 | 300 |
| "CPUaudio" (U20) | base | 9,7 | 147 | 4.309 | 300 |
| "Full" (U20) | base | 10,2 | 130 | 3.633 | 301 |
| U20 `CPU` (toml con le chiavi) | CPU | 12,1 | 104 | 3.988 | 332 |
| U20 `CPUaudio` | CPU+audio | 11,0 | 121 | 4.009 | 339 |
| U20 `Full` | Full | 11,6 | 107 | 4.068 | 340 |

  Lettura [SW, indicativa: scene non identiche]: con il layout base la CPU totale si ferma a ~300 % (il core 3 non
  lavora per il gioco); con i layout CPU di U20 sale a 332-340 % e la strada passa da 9,2-10,2 a 11,0-12,1 fps
  (p99 da 130-156 a 104-121 ms), a carico simile (~4.000 draw/frame). È la conferma più solida finora che il layout
  CPU aiuta: **U22 lo usa come default** (`t4_preset = "CPUaudio"`: audio riferito buono in U20; il mixer resta su 0-2).
  La prima run U20 (5,4 fps) resta esclusa (thread UI al 104-128 %, §1.1).

**Perché è successo e cosa cambia**: hbmenu mostra ogni `.nro` sotto `/switch` con il nome del NACP ("Theft4 Ultimate"
per tutte). Da U22 la versione NACP porta l'etichetta della build (`0.7.0-u22`, `build_switch.bat` →
`THEFT4_NRO_VERSION`) e il README chiede di spostare le NRO vecchie fuori da `/switch` e di controllare la versione in
hbmenu prima di giocare.

### 7.2 Nativi audio non esatti (via libera di Chansey) [implementato; testato su PC: §7.6; Switch: da misurare]

Codice: `ultimate/app/src/cpu/hot/gta4_audio_nx.h` (nativi), `gta4_audio_nx_kernels.h` (kernel puri, testati sul PC),
`gta4_audio_nx_tune.h` + `src/cpu/gta4_audio_nx.cpp` (chiavi, censimento). Modello: `ChanseyIsTheBest/blur-nx`
(`app/src/cpu/hot/blur_hand_natives_audio.h`, `app/src/blur_nx_mix.cpp`, letti nel codice: soglia di silenzio dei
guadagni #21, righe silenziose #197, effetti fermi sulle voci mute #197b, rampa costante #24, copia del ricampionatore
#49; regola: possono cambiare i campioni, mai lo stato che il gioco rilegge). Ogni nativo ha la sua chiave **a caldo**,
spenta di default; il preset **AudioNX** (indice 5) le accende tutte, **CPUaudio+NX** (6) le unisce al layout CPU+audio:
il piano automatico le alterna nella stessa sessione, nello stesso punto (A/B). Nelle forme della guardia (PC) i nativi
non esatti rinunciano. Letti dal listato PowerPC (`tools/renut-gta4/asm.py` sul codice generato):

| # | funzione (quota del mixer, U20 strada [SW]) | cosa fa il gioco | intervento | esatto? | chiave |
|---|---|---|---|---|---|
| 1 | `8216DBB0` mix XAudio (dentro i 36,5 % del router `8216D7E0`) | per route: dst += src × rampa di guadagno, 256 campioni | route con |guadagno| < soglia su tutta la rampa: non mixata | no (-80 dB) | `gta4_anx_mix_floor` |
| 2 | idem | | sorgente tutta zero: non mixata | sì a meno del segno di 0 | `gta4_anx_mix_silent` |
| 3 | `828C2D28` filtro voce, 2 coppie biquad (15,7 %) | LPF/HPF in cascata su un canale | riga muta e stati < -120 dB: stati a 0, niente calcolo | no | `gta4_anx_filter_silent` |
| 4 | `828C7848` biquad multicanale (5,9 %) | TDF-II, 1-2 stadi, maschera canali | 4 canali per vettore NEON, ogni corsia la catena del suo canale con le stesse op fuse | sì sul A57 (test: differenza 0) | `gta4_anx_mc_filter` |
| 5 | idem | | canale muto con stati < soglia: saltato | no | `gta4_anx_filter_silent` |
| 6 | `828C3AA0` waveshaper (2,2 %) | guadagno, clamp, tabella 201 parole, dry/wet | forma tabella in float host (la forma "curva" resta del gioco) | sì (test: 0) | `gta4_anx_shaper` |
| 7 | idem | | riga muta: una costante | sì a meno del segno di 0 | `gta4_anx_shaper` + `filter_silent` |
| 8 | `828C6740` riverbero Freeverb (11,7 %) | 8 comb + 4 allpass per canale | ingresso muto e uscita < -100 dB da ≥16 frame: non calcolato | no (coda < -100 dB) | `gta4_anx_reverb_idle` |
| 9 | `82188C28` ricampionatore 16 bit (8,9 % con `82185E38`) | interpolazione lineare 32.32, rampa di guadagno, 8 campioni a blocco costruiti un halfword alla volta | campioni raccolti, interpolazione 4 corsie | no: ≤ 3,6e-7 (1/85 di un passo a 16 bit) | `gta4_anx_resampler` |
| 10 | (configurazione) | il gioco mixa 5.1, la porta riduce a stereo | `audio_speaker_config = 1`: il gioco mixa stereo da sé | da ascoltare | toml `-stereo` |

Non fatti, con il perché: **limiter** `828C5A58` (3,4 %: già nativo, sul bus master che in strada non è mai muto);
**router** `8216D7E0` come nativo intero (il suo costo è nel mix #1-2 e nei cambi di FPCR: vedi §7.4); **RAGE audio**
(`828A0A38`, `8289F7A8`, `828AA448`, `82896E28`: logica di gioco, non DSP: nessuna approssimazione sicura senza capirne lo
stato); **XMA decoder** (host, `memmove` 18,7 %: già frame cache al 92-94 %).

Correttezza [PC]: `tools/ultimate/test_audio_nx.cpp` (g++ -mfma; riferimenti scritti dal listato PowerPC, nell'ordine
dell'originale): biquad multicanale 1 e 2 stadi **differenza 0**, waveshaper **differenza 0**, ricampionatore a 5
rapporti (0,5-2,0) **≤ 3,6e-7** assoluto, silenzio / -0 / denormali / NaN, conversione u64→double di `sub_829939A0`.

### 7.3 Menu e overlay [implementato; testato su PC; da verificare su Switch]

- Il menu del gioco (U21: L+R+Su, schede Options / Bench / Threads) non è cambiato: non è mai stato eseguito sulla console
  (§7.1). Sul PC le sue finestre usano un'altra copia di ImGui e non si vedono (doc 22 §2): il PC non lo prova. La prova
  è la tappa 1 del pacchetto U22, con `gta4-U22-menucheck.toml` di riserva (apertura automatica: separa i tasti dal
  disegno) e i log "game menu: opening" / "ImGui frame N drawn" / "overlay so far" della U21.
- La scheda Options ha il gruppo "Audio, inexact (U22)": le 7 chiavi dei nativi, a caldo. Il preset si sceglie anche
  senza menu (`t4_preset`, `t4_bench_plan`: nomi `AudioNX`, `CPUaudio+NX`; `test_bench_plan` aggiornato).
- L'overlay di debug F3 dell'SDK (la "finestra vuota" vista in U21 con la NRO U20) ora mostra fps e ms di Renut. Sulla
  Switch L+R+Su resta del menu del gioco (U21); F3 si apre dal menu/tastiera.

### 7.4 CPU oltre l'audio [analizzato; il layout come default è implementato]

- **Layout CPU+audio come default** (§7.1: +15-20 % in strada [SW, indicativo]): `gta4-U22.toml` ha `t4_preset =
  "CPUaudio"`. Il piano misura comunque Baseline contro CPUaudio nella stessa sessione.
- **FPCR in una sola modalità** (`BLUR_FPCR_ONE_MODE`, blur-nx +4,6 % fps): GTA IV la tiene spenta dalla U15 (regola
  dell'audio esatto). Con il via libera all'audio non esatto è la leva più ampia rimasta, ma tocca tutto il codice di
  gioco (denormali scalari) ed è una scelta di compilazione: ricompila ogni file generato (ore a 1 job). Non in U22:
  proposta come variante a sé (NRO separata) dopo la misura dei nativi, ed è nella richiesta a Chansey (§7.7).
- **Router `8216D7E0` intero come nativo** (tabella delle route in un passaggio, niente cambi di FPCR): ora che il 97 %
  delle route non si mixa (§7.6) il suo costo residuo è il giro sulle route e i cambi di modo; da misurare sulla console
  prima di scriverlo (la quota del router nel profilo U22 dirà quanto resta).
- **ReNut / RenderThread / LZX / task worker** (§3.3): invariati in U22; nessuna riduzione implementata. LTO e PGO: non
  usati (vincolo delle prove: build quotidiana, nessun profilo affidabile della build attuale).

### 7.5 Glitch grafici [analizzato; strumento implementato; nessuna correzione]

Le prove esistenti (MAX-A: clamp 7e3 globale spento → niente disco ma finestre nere; MAX-B: varianti di barriera →
glitch uguali; U19: clamp selettivo per le luci additive → nessuna differenza percepita; U20: ~750-1.800 barriere di
frammento a frame) escludono le barriere come causa unica e legano il disco delle lampade alla saturazione 7e3, ma
nessuna isola la **prima passata che diverge**. Correggere senza quella prova sarebbe un'altra ipotesi: in U22 nessun
cambiamento di rendering. Implementato invece lo strumento per trovarla sulla console:
- `gta4_drawlog_every_s` / `gta4_drawlog_max` (draw.cpp): il draw log di Renut (`banjo_renut_diag_draw_log_s`, ogni
  draw di due frame: shader, target, formato, depth, stato) ripetuto ogni N secondi, con l'hash della chiave di pipeline
  per draw (la variante: il clamp 7e3 ne fa parte);
- `tools/ultimate/run_analysis/drawlog_diff.py`: i frame come passate (target colore + depth) e la **prima passata e il
  primo draw che differiscono** tra due frame (o tra un log PC e uno Switch). Provato sul PC (3 catture, 17 passate).
Un difetto che lampeggia da fermi deve mostrarsi come due frame con passate o varianti diverse; se le passate sono
uguali, la differenza è nei dati (texture, costanti) e il passo seguente è la lettura delle costanti della passata
(`gta4_diag_ps_constants`). Tappa 4 del pacchetto (`gta4-U22-drawlog.toml`).

### 7.6 Test sul PC [testato su PC; nessuna misura di tempo valida per la console]

| prova | condizioni | risultato |
|---|---|---|
| host `test_audio_nx` | g++ -mfma, riferimenti dal listato PowerPC | 4/4 kernel: filtro multicanale e waveshaper differenza 0; ricampionatore ≤ 3,6e-7; casi limite |
| host `test_bench_plan` | nomi AudioNX / CPUaudio+NX | superato |
| A: guardia | build PC U22, nativi spenti, guardia di default, 130 s (intro + gioco) | 54.999 chiamate confrontate, **0 differenze**: le copie rigenerate (`reg_liveness` + `localize_native`) uguali agli originali |
| B: nativi accesi | tutte le chiavi, guardia spenta | mix: 3,5-3,8 M route ogni 10 s (~370.000/s), **97,2-97,6 % sotto -80 dB**, 1,4-1,7 % sorgente muta; filtro voce 0,2-0,8 % saltato; multicanale: ~5.400 canali/s tutti muti (0 eseguiti); riverbero 100 % fermo; ricampionatore ~3,6 M campioni/s; waveshaper mai chiamato in questa scena |
| B contro C | dump di 30 s (`audio_dump_output_s`) con e senza nativi | RMS medio -32,3 / -32,4 dBFS, picco 0,168 / 0,155, 0 NaN, 0 secondi muti, 0 campioni a fondo scala; per secondo entro 1-2 dB (run non allineate) |
| E: percorsi forzati | filtro multicanale, waveshaper e ricampionatore accesi, salti dei muti spenti | il filtro NEON elabora ~5.400 canali/s nel gioco; uscita come C (-32,4 dBFS, picco 0,155, 0 NaN) |
| D: piano | Baseline → AudioNX → CPUaudio+NX, 15 s ciascuno, + draw log ogni 10 s | chiavi a caldo applicate e tolte (route saltate 0 → 97,4 % → 0); 3 catture del draw log |

Lettura: la quasi totalità delle route XAudio di GTA IV ha guadagno nullo (matrici 5.1 con molti zeri e voci senza
uscita): il mix NEON (`8216DBB0`, ~62 % del router, cioè ~22 % del thread del mixer [SW, U18-U20]) si riduce a circa
3 chiamate su 100. **Stima [S]**, da misurare sulla console: il thread del mixer da ~85-95 % a ~65-75 % di un core.
Non è una misura: la prova è il piano della tappa 2 (A/B nella stessa sessione).

### 7.7 Richiesta per Chansey [preparata, non inviata]

Testo pronto in `out/u22/chansey_request.md` e nella pagina condivisibile (link nel report finale): tabella thread e
funzioni, evidenze sul mixer e su `8216D7E0`, i 10 interventi di U22, l'autorizzazione al non esatto e al lieve calo di
qualità, e le domande: il router intero come nativo, FPCR in una modalità (tutto il gioco o solo i thread audio), mix a
24 kHz o bus stereo, il thread RAGE audio, il "voice floor" sull'intera catena di una voce.

### 7.8 Pacchetto U22

`out/console-runs/u22` (generatori `tools/ultimate/run_packages/u22/`): NRO, `gta4.toml` (= `gta4-U22.toml`) e le
varianti `-plan`, `-NX`, `-AudioNX`, `-stereo`, `-drawlog`, `-menucheck`; `README-U22.txt` con le tappe (NRO
controllata in hbmenu, menu, A/B audio, gioco con i nativi, glitch). NRO `d7adb6c291bc+u22`, 68.143.301 byte,
SHA-256 `b9651afb46c61fa7cd34e97e3b72a54b51bc1db55602e1f193953e11cef14aaf`, NACP `0.7.0-u22`, cache DKSH di riferimento
U10 (`438346a3…`, non copiata: resta quella della SD). `package_switch.py` con `--allow-dirty`: l'etichetta `+u22` dello
stamp non coincide alla lettera con HEAD e il percorso di uscita di `make_tomls.py` era stato corretto dopo il commit
(nessun file che entri nella NRO).

## 8. U23 (2026-11-20): la sessione U22 letta, verso i 30 fps

Livelli: **analizzato** · **implementato** · **testato su PC** · **verificato su Switch** · **misurato su Switch**.

### 8.1 La sessione U22 [SW: un solo log, letto per intero]

`out/console-runs/u22/COPY_TO_SD/switch/theft4-ultimate/Logs/` contiene **una sola sessione** (08:57-09:15, 17 min):
`logs/renut_001.log` riga 62 `build d7adb6c291bc+u22 (everyday)` (la NRO giusta), `logs/bench/seg_001..009.txt` e
`t4_bench.csv`, `rex_profile.log` (103 finestre di 10 s, **stack sampling spento**: nessun dato per funzione),
`banjo_profiler.log` (solo hitch), nessun `rex_crash.log`, **nessuna riga `[drawlog]`** (la tappa 4 non è stata fatta), il
piano automatico non è stato usato (nessun `t4_bench_plan` nel log): i segmenti sono stati avviati dal menu (che **si apre e
disegna**: `game menu: ImGui frame 1 drawn (1280x720) ... recorded 4075 (with draws 4074)`). La configurazione di ogni
segmento è letta dalla riga `options at the start` del suo file (non dai nomi dei preset: "custom" vuol dire chiavi
toccate dal menu).

| seg | scena | durata | configurazione reale (dalle opzioni) | fps | p95 / p99 ms | GPU ms | mixer ms/blocco (% core) | usabile |
|---|---|---:|---|---:|---|---:|---|---|
| 1 | cucina | 1,0 s | CPU+audio, nativi spenti | 27,5 | 37,7 / 38,0 | 36,0 | 4,47 (82) | no (1 s) |
| 2 | strada a piedi | 39,3 s | CPU+audio, nativi spenti | **11,44** | 106,7 / 117,6 | 47,9 | 4,62 (85) | sì |
| 3, 4 | strada a piedi | 1,0 s | idem | 11,7 / 11,6 | - | 50 | - | no |
| 5 | strada a piedi | 62,3 s | CPU+audio, nativi spenti | **10,46** | 122,2 / 138,4 | 44,2 | 4,43 (83); 67 richieste senza dati | sì |
| 6 | strada a piedi | 1,0 s | layout base, nativi spenti | 9,2 | - | 40 | - | no |
| 7 | strada a piedi | 60,3 s | **layout base + nativi** (AudioNX) | **10,17** | 131,9 / 148,8 | 41,9 | **3,38 (63)**; 0 senza dati | sì |
| 8 | strada in auto | 53,2 s | layout base + nativi (non CPU+NX) | **13,52** | 114,1 / 128,4 | 36,8 | 3,30 (62) | sì |
| 9 | filmato | 60,2 s | layout base + nativi | 26,32 | 42,9 / 45,3 | 37,3 | 3,0 (60) | sì |

Correzioni a quanto riferito:
- **I 13,5 fps sono il segmento 8, in macchina**, con il layout base e i nativi audio (le chiavi del layout erano state
  rimesse a 0 dal menu prima del segmento 6). A piedi i valori validi sono 10,2-11,4 fps.
- "Macchina e filmato con CPU+NX": in realtà **AudioNX** (layout base). Il confronto CPU+NX in strada non esiste.
- Il segmento 6 (layout base senza nativi) dura 1 s: non c'è un "base senza nativi" di U22 da confrontare con il 7.

Cosa dicono i dati [SW]:
1. **Nativi audio**: mixer da 4,43-4,62 a 3,30-3,38 ms per blocco (**-24 %**, da 83-85 % a 62-63 % di un core), consegna
   da 98,6-99,4 % a 100 %. È il risparmio reale sulla console. Il censimento della console (righe `[audio-nx]`, strada):
   route sotto -80 dB **69-74 %** (sul PC 97 %: la strada della console è più rumorosa), riverbero fermo 33 %, filtro voce
   **4.400-11.000 chiamate al secondo** (0,6-0,8 % saltate), multicanale 30.000 canali eseguiti su 54.000 in 10 s.
2. **FPS invariati dai nativi**: seg 7 (base + nativi) 10,17 contro seg 5 (CPU+audio senza) 10,46: due variabili insieme,
   ma nessuno dei due mostra un salto. I core 0-2 restano saturi (96-98 %) in tutti i segmenti in strada, il core 3 al
   31-74 %. Il CPU liberato dal mixer (~20 % di un core) se lo prende in parte il thread RAGE audio (21 → 38 %, 975 yield
   al secondo: attende il mixer cedendo il core) e il resto si distribuisce: il frame non accelera perché nessun singolo
   thread della catena del frame era limitato da quel 20 %.
3. **Il collo di bottiglia in strada**: frame ~90 ms con main 37-46 % (34-41 ms a frame), RenderThread 33-36 %, render
   thread di Renut 44-52 % (40-47 ms), GPU 42-48 ms. Nessuno arriva a 90 ms da solo: la somma della domanda sui core 0-2
   (~290-300 % su 300 %) è il limite (thread pronti che aspettano un core), più le attese reciproche main → render → GPU.
   **Ogni ms di CPU tolto sui core 0-2 conta, ma il frame scende solo quando cala la somma**: per questo U23 punta a
   togliere lavoro al mixer (il consumatore più grande: 60 % di un core anche con i nativi) e ai thread di gioco.
4. In macchina (seg 8) 2.385 draw/frame contro 3.500-4.000 a piedi: meno draw, frame più corto. In filmato (912 draw)
   26 fps limitati dalla GPU (37 ms = frame).

### 8.2 Cronologia delle prestazioni in strada (solo run valide) [SW]

| run | NRO / layout | strada fps | nota |
|---|---|---:|---|
| U17-A | U17, base | 9,4 | percorso dell'utente |
| U18-B0 | U18-1, base | 9,7 | |
| U18 MAX-A | + nativi esatti riverbero/limiter | 9,3 | mixer 5,12 → 4,37 ms/blocco, fps uguali |
| U18 MAX-B A | + porte 157-181 | 6,3-10,9 | finestre nere (clamp) |
| U20 `CPU` / `CPUaudio` / `Full` | U20, layout CPU | 12,1 / 11,0 / 11,6 (mediane di finestre) | scene libere |
| U21 (= NRO U20) | U20, layout base | 9,2-10,2 | `t4_preset` ignorato |
| U22 seg 2 / 5 | U22, CPU+audio, nativi spenti | 11,4 / 10,5 | menu |
| U22 seg 7 | U22, base, nativi accesi | 10,2 | |
| U22 seg 8 (auto) | U22, base, nativi accesi | 13,5 (in auto) | non confrontabile con "a piedi" |

Esclusi: la prima run U20 (5,4 fps, thread UI al 104-128 %), le cinque run U21 (NRO U20, preset non applicati), i
segmenti di 1 s di U22. Lettura: il **layout CPU** è l'unico intervento con un effetto visibile sugli fps (+10-20 %,
U20/U22, scene non identiche); i nativi esatti (U18) e non esatti (U22) hanno ridotto il mixer del 15 % e del 24 % senza
un effetto misurabile sugli fps a piedi. Nessuna run ha ancora confrontato due configurazioni nello stesso punto con il
piano automatico: è la tappa 1 di U23.

### 8.3 Interventi U23 [implementato; testato su PC: §8.6; Switch: da misurare]

| # | cosa | dove | stato | default | chiave / preset |
|---|---|---|---|---|---|
| 1 | **Filtro voce `828C2D28` nativo NEON a pipeline**: i quattro biquad in serie (LPF×2, HPF×2) come quattro corsie, ogni corsia uno stadio sfasato di un campione; stesse operazioni fuse dell'originale | `hot/gta4_audio_nx_kernels.h` `VoiceFilterRow`, `hot/gta4_audio_nx.h` `VoicePipeline` | **bit-esatto** nel test host (60 righe, silenzio, denormali, -0) e chiamata per chiamata nel gioco sul PC (`gta4_anx_voice_verify`) | **on** | `gta4_anx_voice_filter`; preset `U22audio` lo spegne |
| 2 | **Modo FPCR unico per classe di thread** (CG-13 a run time): niente `msr fpcr` (~40 ns) a ogni passaggio scalare/VMX nei thread del livello | `sdk/include/rex/ppc/context.h`, `sdk/src/system/xthread.cpp`, `app/src/cpu/gta4_fpcr.cpp`, `gta4_threads.cpp` | test host (`test_fpcr_one_mode`), PC: livello 3 su tutti i thread | off | `gta4_fpcr_one_mode` 0-3 a caldo; preset `FPCRaudio` (2), `FPCRall` (3) |
| 3 | Nativi audio U22 **accesi di default** | `gta4_switch_defaults.toml` | misurato su Switch (§8.1) | **on** | `gta4_anx_*` |
| 4 | `banjo_renut_stream_redeem = false` (regola della base, doc `render-thread-turn-offs.md`: 0 righe "made cacheable again" in 17 min di gioco) | `gta4_switch_defaults.toml` | esatto in entrambi i sensi | off | `banjo_renut_stream_redeem` |
| 5 | **Porte 182-235 della base** (`7c24c4b5`): semaforo che sveglia un thread per unità (192), stampo della build in ogni log (193), correzioni XMA (198), spinlock IRQL (201), GLSL scompattato a richiesta (228, memoria), pipeline del draw prima della lista (229), compilazione mai dietro al resto (234), strumenti | `ultimate/` (`ult_port_sync.py`, 10 conflitti risolti a mano) | compilato su PC e Switch; PC: avvio e gioco | quelle della base | `thread_semaphore_wake_one` ecc. |
| 6 | `t4_bench_scene`: le tappe di una sessione non si sovrascrivono i file dei segmenti | `t4_bench.cpp` | test host del piano | - | - |

Perché questi, in quest'ordine [S, dai dati di §8.1 e di MAX-A]: il mixer resta il primo consumatore (60 % di un core) e
il filtro voce ne era la funzione più cara dopo il mix (16 % di un core in U18, 4.400-11.000 chiamate/s su Switch): il suo
costo era la catena seriale (~128 cicli a campione, 32 µs a chiamata [S: 16 % / 5.000 chiamate]), che la pipeline porta a
~20 cicli (la ricorrenza di uno stadio: fmul 5 + fma 4 + fadd 5 + fma 4 sull'A57). **Stima [S]**: 25 µs × 4.400-11.000
chiamate/s = **11-27 % di un core** in meno sul mixer. Il modo FPCR: in U8 il 29 % dei campioni del router cadeva sulle
`msr fpcr`; blur-nx ha misurato +4,6 % fps con la forma di compilazione; qui è una chiave a caldo, quindi il piano lo
misura nella stessa sessione per l'audio (livello 2) e per tutto il gioco (livello 3).

Non fatto in U23, con il perché:
- **Router `8216D7E0` intero**: dopo il filtro voce è il prossimo candidato, ma il profilo per funzione con i nativi U22
  non esiste (stack sampling spento nella sessione U22): la tappa 3 lo produce.
- **RAGE audio** (`sub_828932B8`: ciclo con timer e `Sleep`; 975 yield/s): il suo CPU cresce quando il mixer ne lascia;
  sostituire le attese senza il profilo per funzione sarebbe un'ipotesi.
- **LZX `829B2600`, task worker, RenderThread `CaptureDelta`, render thread di Renut**: nessun dato per funzione aggiornato
  (ultimo: MAX-A, U18). La tappa 3 dà la lista calda di U23 per scegliere la prossima riscrittura con i numeri.
- **LTO / PGO**: nessun profilo rappresentativo della build attuale; la build quotidiana resta senza.

### 8.4 Base, blur-nx, progetti Liberty [analizzato il 2026-11-20]

- **Ultimate Base**: da `66bb4eb6` (U18) a `7c24c4b5`: porte 182-235 (sei commit) e `docs/render-thread-turn-offs.md`.
  Classificazione: *integrate* tutte le porte di codice (87 file puliti, 20 nuovi, 10 conflitti risolti: CMake, stampo,
  censimento degli stadi (la nostra forma, equivalente), semaforo (porta 192 nella nostra forma), draw log (la finestra
  di culdcept-nx con la nostra ripetizione `gta4_drawlog_every_s` e l'hash della pipeline), FFmpeg `config.h` (la nostra),
  tre strumenti); *non pertinente*: `d3d/hooks/shader.cpp` della porta 196 (GetFunction per XDK 6534/11626, contenitori
  0x10: GTA IV è 2.0.6274 con contenitori 0x11); *spente di default anche nella base*: 195 (deadzone), 202, 214, 221, 231
  (richiede `BLUR_FPCR_ONE_MODE`). Dal documento delle chiavi del render thread: `sasrt_gpu_skip_inert_draws` resta acceso
  (il log U22 ne conta 222 in una finestra), `banjo_renut_stream_redeem` spento (§8.3), `switch_perf_count_calls` lasciato
  acceso (~2.500 chiamate/s a ~0,1 µs: 0,025 % di un core, ma alimenta la riga libnx del report), `banjo_renut_tags_check`
  invariato (la sua riga non compare nel log di GTA IV: nulla da decidere).
- **blur-nx** (`03c0c0a1`) e **Liberty** (`4a9d7ac`): nessun commit nuovo dal 19/11.
- **LibertyFlux** (`2850fc19`, 12/10, fermo da 5 settimane): riscrive l'eseguibile **PC x86** (`fn_00509ff0` ...), 37.413
  funzioni, 20.424 "verificate" una per una contro l'originale e **nessuna eseguita nel gioco** (README). Indirizzi e ABI
  non sono quelli della build Xbox 360: 0 occorrenze dei nostri indirizzi caldi. L'audio PC è DirectSound
  (`audVoiceDSound`), non il mixer XAudio con i DSP che costano a noi: nessun algoritmo da trasferire per il mixer. Utile
  come mappa dei nomi RAGE (strutture, 340 documentate) quando si riscrive logica di gioco.
- **LibertyRecomp** (OZORDI, `1922957`, 23/09): "native temporal rendering" e impostazioni grafiche; il nostro renderer è
  Renut sulla base, quindi niente da prendere ora; da rivedere se si valuta un TAA/upscaler.

### 8.5 Glitch [analizzato; nessuna correzione in U23]

Stato delle ipotesi (prove: MAX-A L/L2/L3, MAX-B A/L/V0, U19, U22):
| difetto | ipotesi | stato |
|---|---|---|
| disco della lampada | il clamp 7e3 sulle luci additive ONE/ONE | **confermata** (L3: senza clamp nessun disco); corretta in U19 con `gta4_renut_clamp_7e3_skip_additive` |
| disco | regola alfa di halo3 | **smentita** (L2) |
| finestre nere (garage, ufficio) | NaN del vetro in SRC_ALPHA senza il clamp | **confermata** (MAX-B senza clamp: nere; U17/MAX-A con clamp: mai) |
| vetri che lampeggiano | barriera dei vertex shader | **smentita** (V0 contro L: uguali) |
| luci esterne / ombre che lampeggiano | barriera Fragments che non trattiene i vertici (porta 161) | **ancora possibile** (mai inquadrate in V0) |
| bicchieri sul tavolo | ordine/composizione dei trasparenti, riflesso | **non verificabile** con i dati: nessun draw log di console |

U22 non ha prodotto draw log (tappa non eseguita): la tappa 2 di U23 è la stessa prova, con il draw log che dalla porta 222
registra anche i clear. Senza due frame della console a confronto (prima passata diversa, `drawlog_diff.py`) nessuna
correzione grafica: regola del progetto.

### 8.6 Test sul PC [testato su PC; nessuna misura di tempo valida per la console]

| prova | condizioni | risultato |
|---|---|---|
| host `test_audio_nx` (MinGW g++ -mfma) | filtro voce: 3 modi (LPF, HPF, entrambi) × 20 righe, con silenzio, -0, denormali | pipeline **identica bit per bit** al riferimento scritto dal listato (segno degli zeri compreso); gli altri kernel invariati (multicanale e waveshaper 0, ricampionatore ≤ 4,2e-7) |
| host `test_fpcr_one_mode` | `context.h` su x86 (MXCSR), 8 combinazioni classe/livello, un thread ciascuna | salti solo nei thread del livello, parola in cache uguale al registro, `restoreGuestBits` forzato, livello abbassato a caldo: tutti superati |
| host `test_bench_plan` | nomi FPCRaudio, FPCRall, U22audio | superato |
| build PC | porte 182-235 + U23, ricompilato tutto il codice generato (`context.h`) | 0 errori (il primo tentativo: simboli TLS non esportabili dalla DLL dell'SDK sul PC, risolto con una funzione esportata; la Switch legge la TLS in linea) |
| A: filtro voce, verifica in gioco | `gta4_anx_voice_verify`: ogni chiamata eseguita dalla pipeline e dal nativo esatto sullo stesso stato, byte confrontati | ~380.000 chiamate in 150 s: **nessuna differenza pari a un passo a 16 bit** (3,05e-5); ~90 % sotto 1e-7, massimo 1,08e-5 (-99 dB). Le differenze sono negli ultimi bit: il nativo esatto usa `fmaf`, che sul PC (clang-cl senza istruzione FMA) passa per la libreria; sull'A57 entrambi sono l'istruzione `fmadd s` [ipotesi: confermata solo dall'identità nel test host con FMA hardware] |
| B: FPCR livello 3 | tutti i thread in un modo, filtro voce, 150 s | nessun crash; autoverifiche del codice generato 0 differenze; audio come C: RMS -44,2 dBFS, picco 0,066, 0 NaN, 0 campioni a fondo scala |
| C: riferimento | FPCR 0, filtro voce spento | come sopra |

Il primo giro di A dava differenze su quasi tutte le chiamate: era il banco di prova (la pipeline restituisce `r3 = 0`
e il nativo esatto veniva poi chiamato con `r3 = 0`), corretto prima delle misure riportate.

### 8.7 Pacchetto U23

`out/console-runs/u23` (generatori `tools/ultimate/run_packages/u23/`): `COPY_TO_SD/switch/theft4-ultimate/` con la NRO
e `gta4.toml` (per giocare: layout CPU+audio, tutti i nativi audio), tre cartelle `TAPPA-1-strada`, `TAPPA-2-glitch`,
`TAPPA-3-profilo` con un solo `gta4.toml` ciascuna (si copia sopra quello della SD: nessun file da rinominare sulla
console), `LEGGIMI-U23.txt` (istruzioni passo per passo), ELF e mappa per i simboli. NRO `7208d940f76a+u23`, 69.941.445
byte, SHA-256 `b23b7d68ae3859e14f8487d699ba8fff64b8ed0d71d1343e073572959085ee61`, NACP `0.7.0-u23`; cache DKSH di
riferimento `438346a3…` (non copiata: resta quella della SD). Controlli di `package_switch.py` superati (`--allow-dirty`
per l'etichetta `+u23` dello stamp). Build Switch: 3 job, picco del compilatore 4,9 GB, minimo di memoria impegnabile 4,3 GB.

Cosa decide la prova (tappa 1, stesso punto, stessa sessione, 2 × 30 s per preset):
- **CPUaudio contro U22audio**: il guadagno reale del filtro voce (mixer ms/blocco, CPU del mixer, fps);
- **FPCRaudio contro CPUaudio**: il modo FPCR sui thread audio;
- **FPCRall contro CPUaudio**: il modo FPCR su tutto il gioco (fps; e se qualcosa nel gioco cambia, lo si vede qui).
La tappa 3 dà il profilo per funzione della build U23 (il primo dopo MAX-A): da lì la prossima riscrittura (router
`8216D7E0`, RAGE audio, Renut, LZX) con i suoi numeri.

## 9. U24 (2026-11-20): il renderer di U23, il primo profilo per funzione, la pulizia del disco

### 9.1 La prova U23 sulla console [SW: letta per intero]

I log sono nelle cartelle delle tappe (`out/console-runs/u23/TAPPA-1-strada`, `TAPPA-2-glitch`, `TAPPA-3-profilo`; nessuna
cartella `RITORNO`). Build provata: `7208d940f7+changes` nello stamp di `rex_stderr.log` (lo stamp `+u23` della NRO,
NACP 0.7.0-u23 come riferito; lo SHA-256 riferito è troncato, il pacchetto lo dà per intero).

| tappa | log | cosa dice |
|---|---|---|
| 1 strada | `renut_001.log` 22:11:53–22:13:49 (116 s), nessun `logs/bench` | il log finisce prima del piano (che partiva a 180 s): né segmenti né CSV. In gioco da ~22:12:40: 18–20 fps, render thread 27–32 ms, GPU 35–38 ms |
| 2 glitch | `renut_001.1.log` + `renut_001.log`, 22:16–22:21 | in casa 28–30 fps; draw log non letto (scena rotta) |
| 3 profilo | `renut_001.log` 22:23:41–22:28:48, `seg_U23-profile_001.txt` | caricamento 2:29 (tappa 1: ~47 s) con il campionatore a 1 ms acceso dall'avvio; in strada 12,99 fps (con il campionatore) |

Il "caricamento infinito" della tappa 3 viene dal campionatore di stack acceso fin dall'avvio (ogni ms ferma un thread
del gioco), non dal renderer. In U24 il campionatore parte solo nei segmenti del piano che lo chiedono (§9.6).

### 9.2 La causa del renderer rotto [SW: dai log; PC: riprodotta nei log; correzione NON ancora vista sulla console]

**Porta 202 della base (U23)**: `sasrt_renut_depth_restore` spento di default (in Sonic 4 disegnava bianco il cielo). GTA IV
ridisegna come colore il resolve della profondità (la "copia delle parole di profondità", la chiave nostra
`gta4_renut_depth_restore_stencil_fast`) e ha bisogno del ripristino.

| prova | U22 (console) | U23 (console, 3 tappe) |
|---|---|---|
| riga `EDRAM depth restore (sasrt_renut_depth_restore) ... (drawn)` | presente | assente |
| `depth hand-over`: resolve non disegnati / immagini prese a un clear intero | 0 per tutta la sessione | 0 fino al primo fotogramma di gioco, poi ~1 a fotogramma (128–206 ogni 10 s) |
| PC, run da 150 s (D3D12) | U22: 12 ripristini | U23: 0; U24 A/B stessa build: off 0, on 12 |

Le altre differenze U22→U23 controllate: è l'unico default invertito tra tutte le cvar (`git diff` di tutte le
definizioni); il codegen cambia solo di namespace (porta 187); `FieldOfOffset` (Culdcept) classifica 0x2F98–0x3080 come
dichiarazione **oltre** che coda: per GTA IV (layout XDK 2.0.5632) è un sovrainsieme del campo di prima, quindi solo più
prudente; `gta4_fpcr_one_mode` era 0 in tutte e tre le tappe (riga `[fpcr]`), il filtro voce tocca solo righe audio.
Errore mio in U23: il dato era già nei log PC U23 (0 ripristini) e non l'ho confrontato con U22.

Correzione: `sasrt_renut_depth_restore = true` in `gta4_switch_defaults.toml`. Rollback: `false` in `gta4.toml`. Le catture
PC A/B (`out/u24/pc-restore-off`, `pc-restore-on`) non sono allo stesso fotogramma e non mostrano la trasparenza della
console: la prova sul PC è nei log, non nelle immagini. **La conferma è la tappa 1 di U24.**

### 9.3 Il primo profilo per funzione della console [SW: misurato, tappa 3 U23]

`tools/ultimate/rex_profile_rank.py` (nuovo) dà un nome ai campioni di `rex_profile.log` con l'ELF della stessa build. 13
report in strada (12–16 fps), campionatore 1 ms, 11.591 campioni in esecuzione. Le quote sono dei campioni del thread
(misura), non tempi assoluti; il render thread è falsato dal renderer rotto.

| thread (CPU % di un core) | funzioni (quota dei campioni del thread) |
|---|---|
| Mixer XAudio (68 %) | router `8216D7E0` 33,6 % (con il mix dei canali inlinato; ~16 % dei suoi campioni su `msr fpcr`), `82185E38` 12,4 % (smista al resampler `82188C28`, inlinato), reverb nativo `828C6740` 11,9 %, filtro voce `VoiceFilterRow<2>` 10,4 % e `<4>` 1,3 %, `82178398` 5,5 %, limiter 3,3 %, filtro multicanale 2,0 %, `821743C0` 1,9 %, waveshaper 1,5 % |
| RAGE Audio (48 %) | `828A0A38` 25,6 %, `8289F7A8` 15,1 %, `82896E28` 13,6 % (ciclo di 5 canali: `memcpy` di 224 byte + `828A0A38`), `828AA448` 10,0 %, `8289C980` 4,3 %, `828BFE48` 2,7 %, `828A69C0` 2,5 %, `828AB1B8` 2,3 % |
| Main (53 %) | sparso: `82430508` 3,3 %, `828D9E50` 2,5 % |
| T4 Render (48 %) | `CaptureDelta` (host) 13,8 %, `Push` 4,4 % |
| renut render (62 %) | `FastDrawLocked` 18,7 %, `WholeGeometryTry` 7,8 %, `PushFloatConstants` 6,3 % |
| TaskWkr (3 × ~15 %) | `8294E390` 27 %, `82954120` 6,5 %, `82221530` 6,3 % |
| XMA decoder (11 %) | `memmove` 14,7 %, `malloc`/`free` 13 %, `memset` 7,4 %, decodifica vera ~25 % |
| AnimWkr / Streamer | `827A52D8` 22 % / `829B2600` 85 % (2,8 % di un core) |

### 9.4 Opportunità audio (24 candidate) [analizzato; 2 implementate o in A/B]

| # | funzione | quota misurata | proposta | accuratezza / rischio | stato |
|---|---|---|---|---|---|
| 1 | `8216D7E0` router: `msr fpcr` | ~16 % del router (~5 % del mixer) | flush mode fisso nel mixer (`gta4_fpcr_one_mode` 1–2) | denormali scalari a zero; PC: 0 differenze (U23) | implementato U23, **A/B tappa 1 (FPCRaudio)** |
| 2 | router: mix dei canali | ciclo NEON più caldo del router | accumulare in un buffer nativo (little-endian) per destinazione, un solo byte-swap alla fine | esatto se l'ordine delle somme resta | proposta (serve possedere il router intero) |
| 3 | router: spinlock/IRQL | 4 chiamate kernel reali a chiamata | lock nativo leggero | esatto | da misurare (numero di chiamate) |
| 4 | router: rotte sotto la soglia | 94,2 % delle rotte saltate | uscita anticipata prima di caricare la rampa | esatto rispetto a U22 | proposta |
| 5 | `82185E38`→`82188C28` resampler | 12,4 % | rapporto 1,0: copia con guadagno senza interpolare | ≤1 ulp | proposta (contare i rapporti) |
| 6 | reverb `828C6740` | 11,9 % | comb a 4 corsie NEON | inesatto, piccolo | proposta |
| 7 | reverb | idem | metà frequenza sulle code | udibile? | scartata per ora |
| 8 | filtro voce, 2 stadi | 10,4 % | catena critica 2 fma invece di 4 operazioni | campione ≤9,45e-6 (0,31 passo a 16 bit) | **implementato U24, A/B tappa 1 (VoiceFast)** |
| 9 | filtro voce, 4 stadi | 1,3 % | idem | idem | implementato U24 |
| 10 | `82178398` | 5,5 % | da studiare (752 istruzioni, 13 chiamate) | – | da analizzare |
| 11 | limiter `828C5A58` | 3,3 % | picco sotto soglia: guadagno 1 senza calcolo | inesatto trascurabile | proposta |
| 12 | filtro multicanale `828C7848` | 2,0 % | già NEON (U22) | – | fatto |
| 13 | `821743C0` | 1,9 % | da studiare | – | da analizzare |
| 14 | waveshaper `828C3AA0` | 1,5 % | già nativo (U22) | – | fatto |
| 15 | `821686F8`, `8216A288` | 1,25 % ciascuna | da studiare | – | da analizzare |
| 16 | RAGE `828A0A38` (×5 canali) | 25,6 % di RAGE (~12 % di un core) | con `audio_speaker_config = 1` calcolare solo i canali usati | da verificare cosa sono i 5 canali | analisi |
| 17 | RAGE `82896E28` | 13,6 % di RAGE | evitare la `memcpy` di 224 byte a canale | esatto | proposta |
| 18 | RAGE `8289F7A8` | 15,1 % | nativo (1002 istruzioni) | da definire | analisi |
| 19 | RAGE `828AA448` | 10,0 % | nativo (830 istruzioni) | da definire | analisi |
| 20 | RAGE `8289C980`, `828BFE48`, `828A69C0`, `828AB1B8` | 2,3–4,3 % ciascuna | da studiare | – | analisi |
| 21 | XMA: `malloc`/`free` per frame | 13 % del decoder | buffer in pool | esatto | proposta (codice host, sicura) |
| 22 | XMA: `memmove` | 14,7 % del decoder | decodifica direttamente nel buffer finale | esatto | proposta |
| 23 | XMA: `memset` | 7,4 % | azzerare solo la parte non scritta | esatto | proposta |
| 24 | GTA Audio Update (`825E1AB8`, `82607AF8`) | 4 % di un core in tutto | basso | – | non prioritaria |

### 9.5 Ultimate Base e altri progetti [verificato il 2026-11-20 sera]

- Base: un commit nuovo, `bb677227`, porte 236–241 (giro sul render thread di banjo-nx: censimenti tolti dalla build Switch,
  un byte letto per draw, `noclone`, la chiave NaN letta fuori dai cicli, compilazione urgente senza pausa). Categoria 2
  (trasferibili), **non integrate in U24**: toccano il renderer, e la build che deve confermare la correzione del renderer
  non deve contenere altre modifiche al renderer. Prima cosa di U25.
- blur-nx, Liberty, LibertyFlux: nessun commit nuovo. LibertyRecompAndroid: 12 commit (0.5.8–0.5.9.3, poi "hiatus"); idee per
  il codegen (registri vettoriali volatili come locali, `vmaddfp` fuso, ordine delle funzioni dal PGO); LSE/ARMv8.2 non
  vale per l'A57; nessun file di licenza nel repository: nessun codice copiato.

### 9.6 Implementato in U24 [testato su host; Switch: da misurare]

- `sasrt_renut_depth_restore = true` (§9.2).
- `gta4_anx_voice_fast` (spento di default; preset 10 `VoiceFast`): test host 3 modi × 200 righe di rumore a fondo scala,
  campione ≤9,45e-6, stato ≤9,0e-6 (limite: mezzo passo a 16 bit; il primo limite, un quarto di passo, non era rispettato).
  Stima, non misura: catena da ~28 a ~18 cicli a campione sull'A57.
- `switch_profile_stacks` riletto una volta al secondo (sdk `switch_perf.cpp`) e preset 11 `Profile`: il costo del
  campionatore si misura nella stessa sessione (tappa 2: CPUaudio contro Profile, 2 ms).
- `tools/ultimate/rex_profile_rank.py`; test `test_bench_plan` aggiornato.

### 9.7 Pulizia del disco C: [eseguita]

C: era a 2,6 GB liberi. Le cartelle di `out/console-runs` più vecchie di U20 (U7–U19, run38–run72, 18MAX-*, u18max-b-*,
baseline-ingame: 96 cartelle, 37.766 MB) **spostate** su `D:\Theft4-NX-archive\console-runs`, ognuna copiata, confrontata file per file con SHA-256
e rimossa da C: solo dopo il confronto (manifesti `<cartella>.sha256` accanto; indice
`out/console-runs/ARCHIVED-ON-D.txt`). Restano su C: u20–u23 e le loro basi. C: da 2,6 a 39,2 GB liberi. Nient'altro cancellato (non toccati:
sorgenti, `.git`, build incrementali in `ultimate/app/out`, SDK e toolchain, `C:\Backup Switch`, WSL, i 4,8 GB dell'installer
di Visual Studio in `%TEMP%`: non è certo che l'installer non li usi più). Script `out/u24/archive_console_runs.ps1`; il
suo codice d'uscita 1 è l'ultimo di robocopy ("file copiati"), non un errore: 96 cartelle su 96 confrontate.

### 9.8 Pacchetto U24

`out/console-runs/u24` (`tools/ultimate/run_packages/u24/`): `COPY_TO_SD`, `TAPPA-1-strada`, `TAPPA-2-profilo`,
`TAPPA-3-glitch` (un `gta4.toml` ciascuna), `LEGGIMI-U24.txt`, ELF e mappa. NRO `bfe12e814d16+u24`, 69.949.637 byte,
SHA-256 `4150a109637e85038943b71b969442a4ef9ea77d93ad41695648076a762e3bc5`, NACP `0.7.0-u24`; manifesto
`ultimate-manifests/switch-u24.json`. Build incrementale (25 passi), picco del compilatore 3,4 GB. Controllato nell'ELF:
`sasrt_renut_depth_restore = true` nei default incorporati, la chiave `gta4_anx_voice_fast`, lo stamp.

Cosa decide la prova: tappa 1, la scena visibile (la correzione) e, nello stesso punto, CPUaudio contro VoiceFast (il
filtro voce veloce), FPCRaudio (il modo FPCR, mai misurato perché U23 non ha eseguito il piano) e U22audio (il filtro voce
esatto spento); tappa 2, il profilo per funzione con il renderer giusto e il costo del campionatore a 2 ms; tappa 3, il
draw log dei difetti che lampeggiano. Non testato: la catena veloce nel gioco sul PC (solo test host), le NRO non girano
sul PC.

## 10. U25 (2026-11-21): più riscritture, sistema anti-regressione

### 10.1 La prova U24 sulla console [SW: misurato]

Renderer corretto (confermato dal giocatore: la correzione `sasrt_renut_depth_restore = true` funziona; glitch "quasi del
tutto spariti", forse le finestre lontane: da ricontrollare nella missione con Roman). Tutte e tre le tappe complete,
preset riconosciuti (righe `[bench] t4_preset`), segmenti interi (30,1-30,2 s e 45,2 s), audio 100 % in ogni segmento.

| tappa 1, strada (stesso punto) | fps | mixer ms/blocco | CPU mixer | CPU RAGE |
|---|---|---|---|---|
| CPU+audio (U24 default) | 14,13 / 13,46 | 3,07 / 3,08 | 57,5 / 57,8 | 41,2 / 42,0 |
| VoiceFast | 14,18 / 13,90 | 3,00 / 3,02 | 56,3 / 56,6 | 42,6 / 41,8 |
| FPCRaudio | 14,22 / 13,86 | 2,97 / 2,92 | 55,6 / 54,7 | 41,6 / 42,5 |
| U22audio (filtro voce nativo spento) | 13,83 / 12,67 | 3,23 / 3,53 | 60,6 / 66,2 | 43,5 / 47,3 |

Differenze appaiate (`tools/regress/bench_compare.py`): VoiceFast +0,24 fps, −0,06 ms; FPCRaudio +0,24 fps, −0,13 ms;
U22audio −0,55 fps, +0,30 ms. Gli fps scendono nella sessione (CPU+audio 14,13 → 13,46): solo il confronto appaiato vale.
Tappa 2: il campionatore a 2 ms non ha un costo distinguibile dalla deriva (Profile 13,77 / 13,52 contro 14,43 / 13,43).

**GPU: 47,6-48,7 ms a fotogramma in strada** (somma degli intervalli delle command list, `video.cpp` `CollectGpuTime`:
le attese della CPU escluse). Con la CPU infinita la strada farebbe ~21 fps: **i 30 fps richiedono anche ~30 % di GPU in
meno**. La CPU (70 ms a fotogramma, core 0-2 al 92-96 %) resta il limite di oggi; la GPU sarà il prossimo.

Confronto con U22/U23: U22 a piedi 10,2-11,4 fps (altra configurazione, nativi in parte spenti), U23 non confrontabile
(renderer rotto, scena trasparente = meno lavoro GPU). U24 14,1-14,2 nella stessa strada è il nuovo riferimento.

### 10.2 Profilo aggiornato (U24 tappa 2, 4.097 campioni a 2 ms) [SW]

| thread (% di un core) | prime funzioni (quota del thread) |
|---|---|
| Mixer (61) | router `8216D7E0` 31,7, reverb 13,9, resampler (`82185E38`) 12,1, `82178398` 6,5, filtro voce 6,8, limiter 4,0, spinlock 4,0, `821686F8` 2,2 |
| Main (53) | sparso: `828D9E50` 3,8, `82430508` 2,0 |
| TaskWkr (3 × ~17) | GJK `8294E390` 25,8, `82954120` 7,0, `82221530` 6,9 |
| RAGE Audio (43) | `828A0A38` 20,9, `8289F7A8` 13,0, `82896E28` 10,9, `828AA448` 10,5, `8289C980` 5,7 |
| renut render (51) | `FastDrawLocked` 17,0, `WholeGeometryTry` 8,2, `PushFloatConstants` 5,3 |
| T4 Render (40) | `CaptureDelta` 9,8, `Push` 3,7 |

Su `msr fpcr` (cambi di modo flush): mixer ~7 %, RAGE 8,7 %, main e task worker ~3,5 %, render 1,4 %.

### 10.3 Opportunità audio (30) e loro stato [analisi da profilo SW; stime marcate]

| # | dove | quota misurata | intervento | stato |
|---|---|---|---|---|
| 1 | contatori del censimento audio | ~6 % del mixer (ldxr/stxr) | load/store relaxed | **fatto U25** (esatto per l'audio) |
| 2 | spinlock/IRQL guest | ~6 % del mixer | via rapida nei `_raw` | **fatto U25** (esatto) |
| 3 | resampler, gather | ~8 % del mixer | un load da 4 byte a corsia | **fatto U25** (identico a U22, 400 chiamate) |
| 4 | limiter, divisione double | 18 dei 26 campioni del limiter | divisione single | **fatto U25** (0 differenze su 10 M coppie e nella verifica PC) |
| 5 | `82896E28`, slot RAGE | 10,9 % di RAGE | nativo sul posto con uno slot | **fatto U25** (verifica PC: 1 su 970.584, entro il rumore) |
| 6 | modo FPCR audio | mixer −4 %, RAGE −8,7 % stimato | `gta4_fpcr_one_mode = 2` | **default U25** (misurato U24) |
| 7 | filtro voce, catena | mixer −2 % | `gta4_anx_voice_fast` | **default U25** (misurato U24; precisione = originale contro doppia) |
| 8 | modo FPCR ovunque | ~4 % di un core stimato | `gta4_fpcr_one_mode = 3` | **A/B U25** (preset U25cpu/U25all) |
| 9 | reverb, blocco comb | 13,9 % del mixer | 4 fmul + 3 faddp, tbl unico, comb srotolati | proposta (stima 4-6 % mixer, bit-esatto, 1-2 giorni) |
| 10 | router, ciclo delle rotte | 31,7 % del mixer | nativo del ciclo (rampa, floor, mix) | proposta (stima 4-7 %, 2-4 giorni) |
| 11 | memset `8298EB40` | in `821686F8` 2,2 % | nativo memset + una card | proposta (1,5-2 %) |
| 12 | memset VMX `829A1260` | nel router | idem | proposta |
| 13 | resampler generico `8217D0D8` | 2,2 % del mixer | nativo col kernel | proposta (1,5-2 %) |
| 14 | resampler passo 2^32 | ? | via senza interpolazione | da contare (censimento) |
| 15 | `RowSilent` via stack | minore | NEON `umaxv` | proposta |
| 16 | flag del modo FPCR in `PPCContext` | 0,3-0,5 % | niente TLS a ogni cambio | proposta |
| 17 | `82178398` (voce sorgente) | 6,5 % | prefetch della voce seguente | proposta (1-2 %, incerto) |
| 18 | `8289F7A8` mandate riverbero | 13,0 % di RAGE | nativo, ciclo 4 altoparlanti NEON | proposta (stima 9-10 % RAGE) |
| 19 | `828A0A38` parametri 3D | 20,9 % di RAGE | nativo a pezzi (panning, clamp, 82896058) | proposta (stima 14 %, grande) |
| 20 | `828AA448` slot hardware | 10,5 % di RAGE | puntatori calcolati una volta | proposta (stima 4-5 %) |
| 21 | `8289C980`, `828AB1B8`, `828A69C0` | 13,4 % di RAGE | prefetch nei cicli dei suoni | proposta (1-3 %) |
| 22 | `utf8_to_utf16` nel thread RAGE | 1,3 % | conversione da memorizzare | da capire |
| 23 | XMA `malloc`/`free` | 13 % del decoder | buffer in pool | proposta (codice host) |
| 24 | XMA `memmove`/`memset` | 22 % del decoder | scrivere nel buffer finale | proposta |
| 25 | `821737C0` dispatch effetti | 1,4 % | – | non conviene |
| 26 | 5 canali → stereo | – | – | scartata: i 5 sono slot d'ascolto, il gioco piega già a stereo |
| 27 | riverbero a metà frequenza | – | – | scartata (udibile) |
| 28 | byte-swap della destinazione | ~5,7 % mixer (ciclo NEON) | – | non conviene (legato alla memoria) |
| 29 | GTA Audio Update | 4 % di un core | – | non prioritaria |
| 30 | `828C5A58` limiter `fsel`/`fcvt` intorno | resto del limiter | single | proposta (dopo #4) |

### 10.4 CPU non audio [analisi; nessuna riscrittura in U25 oltre al modo FPCR]

GJK (`8294E390`, ~13 % di un core nei task worker: bound con vertici int16, ciclo spigoli): nativo esatto di `8290CEA8`
(funzione supporto, stima 2,2 % di un core, 1-2 giorni) primo passo; il GJK intero 6-8 % (1-2 settimane). `CaptureDelta`
(~4,5 % di un core sul RenderThread del gioco): spostare il confronto su renut render (core 3) con `DeltasVerifyOn`.
`823E61F0` (budget dei pesi d'animazione): nativo float esatto ~1 %. Gli altri (82954120, 82950DC0, 828D9E50,
8285D2A0) sono piatti o legati a cache miss.

### 10.5 Sistema anti-regressione [implementato e provato]

`docs/switch-port/regression.md`. `tools/regress/run_all.py`: test host, `diff_bench` (kernel esatti e con limite, con
canary contro gli sconfinamenti), `config_check` (default effettivi a qualunque revisione, chiavi richieste, preset),
`renderer_log_check` (righe del renderer contro un log di riferimento), `bench_compare` (CSV della console, appaiati),
`bisect_host.py` (bisect in un worktree separato). Provato sui casi reali: `config_check --rev 7208d94` e la bisezione
trovano il commit U23 della regressione; `renderer_log_check` boccia U23 contro U22 e U24 e promuove U24. Ha già trovato
un problema in U25: il limite della catena veloce del filtro voce (mezzo passo a 16 bit contro l'originale) non valeva
con un passa-alto a 96 Hz (8,3e-5); contro la doppia precisione le due forme hanno lo stesso errore (96 Hz: 2,27e-5
entrambe), quindi il contratto è ora "non peggiore dell'originale" (`TestVoiceFastAccuracy`) e il limite contro
l'originale 2,5e-4. Esito su U25: **PASS 9/9**.

### 10.6 Base e altri progetti

Porte 236-241 (`bb677227`) integrate (merge pulito, 10 file): censimenti compilati via nella build Switch, una lettura per
draw, `noclone`, chiave NaN letta fuori dai cicli, compilazioni urgenti senza pausa. Run PC: 8 ripristini della
profondità come U24, nessun nuovo tipo di errore. Porte 242-249 (`478e99ed`, uscite il 21/11 notte) integrate anche
loro (merge pulito, 12 file): statiche senza guardia di thread, la parola A/B come int semplice, i conteggi per draw del
rapporto spenti solo con il log spento (`banjo_renut_draw_counts`, acceso), le risposte di `On()` come byte, i salti di
`FillTextures` (A/B 170) e di `PrefetchShaderBehind` (A/B 171), `TextureFetch::FromGuest` in NEON, `banjo_renut_ring_spin_us`
(esperimento, 0). `config_check`: nessun default cambiato, due cvar nuove. Il render thread di Renut sta sul core 1, uno
dei tre saturi. blur-nx, Liberty, LibertyFlux: nessun commit nuovo; LibertyRecompAndroid: nessuno dopo il 27/10.

### 10.7 Pacchetto U25 e prova

`out/console-runs/u25` (`tools/ultimate/run_packages/u25/`): `COPY_TO_SD` (una sola NRO), `TAPPA-1-strada`,
`TAPPA-2-profilo`, `LEGGIMI-U25.txt`, ELF e mappa. NRO `319bf9c154f7+u25`, 69.953.733 byte, SHA-256
`d15de966c93669da4f7593aabc7d8e0d724ebd9ec2b48940297c255b7cac995b`, NACP `0.7.0-u25`; manifesto
`ultimate-manifests/switch-u25.json`. Controllato nell'ELF: `sasrt_renut_depth_restore = true`, `gta4_anx_voice_fast = true`,
`gta4_fpcr_one_mode = 2`, `gta4_hand_rage_slots`, i preset U24base/U25all. `config_check` sui toml delle tappe: PASS.
Prima della build: `run_all` PASS 9/9; run PC (180 s) con le verifiche del nativo RAGE e del limiter accese; run PC di
riferimento con `renderer_log_check` contro U24: PASS.

Tappa 1 (strada, stesso punto di U24): U24base / U25audio / U25cpu / U25all due volte. Si leggono: U25audio contro
U24base (i due default nuovi, compilati in tutti i preset: porte 236-249, spinlock, contatori, resampler, limiter, nativo
RAGE, quindi U24base NON è la build U24: misura solo le due chiavi), U25cpu e U25all (il modo FPCR in tutti i thread, non
esatto per i denormali scalari: guardare la fisica). Il guadagno di ciò che è compilato si legge contro U24 (stessa strada,
14,1-14,2 fps, mixer 3,07 ms). Tappa 2: profilo a 2 ms e GPU per tipo di lavoro (`renut_gpu_profile = 10`).

## 11. U26 (2026-11-21): dove aspetta il frame, log e SD, `.inc` riproducibili, flickering, audio sul DSP

### 11.1 La prova U25 sulla console [SW: misurato, due tappe lette per intero]

Preset riconosciuti (righe `[bench] t4_preset`, colonna `options`), segmenti interi (30,1-30,3 s; 45,2-45,3 s), audio
100 % in ognuno. Confronto appaiato (`bench_compare.py --base U24base`, tappa 1, strada):

| preset | fps (Δ appaiato) | mixer ms/blocco | CPU mixer | CPU RAGE | p95 ms |
|---|---|---|---|---|---|
| U24base (i due default nuovi spenti) | 13,40 | 2,83 | 53,0 | 37,6 | 80,8 |
| U25audio (default) | 13,55 (+0,15: +0,13 / +0,17) | 2,65 | 49,7 | 35,9 | 81,1 |
| U25cpu (modo FPCR 3 ovunque) | 13,41 (+0,01) | 2,87 | 53,9 | 41,5 | 83,0 |
| U25all | 13,50 (+0,10) | 2,77 | 52,1 | 41,8 | 80,1 |

- **Nessun guadagno fps distinguibile dal rumore** (deriva nella sessione ±0,4). Il mixer è sceso davvero: 3,07 ms/blocco
  in U24 → 2,64-2,92 in U25 (tutti i preset: i nativi U25 sono compilati), CPU del mixer 55,6-57,8 % → 49,6-54,8 %.
- **Il modo FPCR 3 peggiora**: RAGE Audio +4 punti, p95 +2,3 ms, mixer +0,85. Il default resta il modo 2 (U25).
- Stessa strada: U24 14,1-14,2 fps, U25 13,1-13,9. Non leggo un peggioramento (sessioni diverse, deriva), né un guadagno.
- GPU 49,5-50,2 ms a frame (U24 47,6-48,7), draw 3.000-3.270. Tappa 2: U25audio 13,74 / 13,35, Profile 13,92 / 13,03.
- **GPU per tipo di lavoro** (tappa 2, `renut_gpu_profile`, 136 frame in strada, 49,4 ms): passata principale 1280×720
  colore+profondità 22,9 ms (775 draw/frame), ombre 1280×1280 profondità 7,7 ms (2.066 draw/frame: ~3,7 µs a draw, limite
  di front-end, non di riempimento), resolve 6,0 ms, resolve di profondità 1,9, due passate 1280×720 a schermo intero
  4,7 ms (2,35 ms l'una), present 1,2, il resto < 1 ms ciascuno.
- Barriere deko3d in strada (contatori cumulativi, differenze su 10 s): ~76 Fragments, ~6 Primitives, ~2 full e ~83
  invalidazioni di texture a frame (U20 ne contava ~1.800: non sono più un costo GPU rilevante).

**Perché l'audio più leggero non sposta gli fps** (tappa 2, 906 campioni a 2 ms per thread in strada; i campioni presi
dentro una chiamata al kernel = bloccato; `tools/ultimate/run_analysis/prof_waits.py`, nuovo):

| thread | CPU | bloccato | pronto ma senza core (stima) | dove si blocca |
|---|---|---|---|---|
| Main | 56,7 % | 35,3 % | ~8 % | NtWaitForMultipleObjectsEx da `sub_829A2278` 22,5 %, semaforo `sub_829A96E8` 11,9 % |
| [GTA] RenderThread | 39,2 % | 59,3 % | ~1,5 % | semaforo `sub_829A96E8` **50,1 %**, fence del renderer 6,5 % |
| renut render | 50,7 % | 52,9 % | ~0 | in attesa di lavoro 52,3 % |
| mixer | 55,3 % | 44,2 % | ~0 | |

Main + RenderThread + attese fence ≈ 100 % del tempo reale (anche in U24: 53 + 40 + 8): **i due thread del gioco si
passano il testimone invece di lavorare in parallelo**. 72 ms a frame ≈ 39 ms di main + 28 di RenderThread + 5 di fence;
la GPU è occupata 50 ms su 72 e il render thread di ReNut 37. La contesa dei core costa al main ~8 %: liberare CPU
(mixer, DSP) vale al massimo quell'8 % finché la catena resta seriale. È il collo di bottiglia principale trovato in U26
[SW: misurato]. Gli stack host si fermano ai wrapper di attesa di RAGE (il codice ricompilato non tiene la catena x29):
per sapere **quale** oggetto, serve il censimento delle attese (§11.2).

### 11.2 Il censimento delle attese [implementato; PC: §11.7; Switch: tappa 1 U26]

`t4_wait_census` (spento di default, init-only; `xboxkrnl_threading.cpp`): attorno a `NtWaitForSingleObjectEx`,
`NtWaitForMultipleObjectsEx`, `KeWaitForMultipleObjects` misura il tempo reale dell'attesa e risale lo stack **guest**
(catena di r1, LR salvato a back−8: il codice generato scrive `ctx.lr` prima di ogni `bl`) per 4 chiamanti sopra il
wrapper. Ogni 10 s un blocco `[waits]`: le 24 catene con più ms/s, per thread (id e nome), tipo di attesa, LR e
catena. Spento: una lettura di uno static per attesa. Con i dati: identificare gli oggetti (semaforo del RenderThread,
attese del main) e capire se la serializzazione è del gioco o introdotta dall'emulazione (un evento segnalato tardi, una
fence, un `Swap`), poi romperla. Decisione dopo la prova, non prima.

### 11.3 Log e SD [misurato su SW; corretto]

- `log_level` non era nel toml: default `info`. Il report di 10 s gira sul game thread (thread del gioco) e **costa
  2,0-5,6 ms ogni 10 s** (riga "the last 10 s report took", tappa 1): 0,03 % del tempo, non i 45 ms visti da Chansey.
  Il log è già scritto in RAM e scaricato sulla SD da un thread proprio (`log_file_writer`, core 3) una volta al secondo:
  la scrittura differita proposta esiste già. ~3.200 righe in 9 minuti (~2 KB/s).
- **Il problema reale**: i warning forzavano un flush, cioè una scrittura SD a sé, e sono ~300 righe
  `[io] SLOW: read` a sessione, a raffiche proprio mentre lo streamer legge la SD. Corretto (`logging.cpp`
  `EffectiveFlushLevel`): con `log_file_writer` solo gli errori forzano il flush; i warning restano nel log e vanno col
  lotto di 1 s; crash ed exit scrivono tutto come prima (`RexLogUnwrittenTail`, `FlushLogging`).
- Con `log_level = "warn"` i contatori per-draw del report (`banjo_renut_draw_counts`) restavano accesi (si spegnevano
  solo con `off`): ora si spengono anche a `warn`, dove nessuno li scrive (`banjo_renut_tuning.cpp`).
- Il `gta4.toml` per giocare (COPY_TO_SD) ha `log_level = "warn"`; i toml delle prove restano a `info`. Tappa 2 U26:
  stesso piano a `warn` contro la tappa 1 a `info` (fps, p95/p99; il caricamento a cronometro, indicativo).

### 11.4 Artefatti generati [verificato; corretto]

`gta4_{biquad,reverb,limiter}_native.inc` (gitignorati, scritti da `gen_*_native.py`): rigenerati in una cartella
temporanea e confrontati. Biquad e riverbero: identici a parte una riga vuota. **Limiter: diverso.** La modifica U25
(divisione single, `DivS`) è nel generatore (6 occorrenze in entrambi); il file U25 era stato ritoccato a mano su una
copia vecchia del codegen (lo diceva un commento: "put in by hand"), quindi la rigenerazione portava anche i cambi del
codegen intanto arrivati nel resto della funzione (`sub_827F9E98` invece di `__imp__sub_827F9E98`, `r11` passato alla
chiamata, `REX_VSEL`). Rigenerato dal generatore (copia U25 in `out/u26/backup/gta4_limiter_native.u25.inc`). La prima build Switch è fallita proprio qui: il codegen di oggi scrive le chiamate reali come `sub_X(ctx, base)`, che gcc rifiuta nel template (`-Wtemplate-body`, nessuna dichiarazione in `banjo_hot_guest.cpp`; clang-cl sul PC le accettava): era il secondo ritocco a mano di U25 (`REX_EXTERN(__imp__…)`), assente dal generatore. Ora è nel generatore (`gen_limiter_native.py`: le chiamate reali riscritte in `__imp__sub_X` e dichiarate); il `.inc` rigenerato differisce da quello U25 solo per `r11` passato alle due chiamate reali e per la macro `REX_VSEL` del codegen. Verificato
con la build PC e `gta4_hand_limiter_verify` (§11.7). Nuovo test statico `run_all.py` `natives_reproducible` (tabella
in `regression.md`): fallisce se un `.inc` differisce dall'uscita del suo generatore.

### 11.5 Flickering di ombre, vetri e auto [analizzato; prova A/B nella stessa NRO]

`renderer_log_check` U24 contro U25 (tappa 1): PASS (restore EDRAM 8/8 righe, hand-over, nessun tipo d'errore nuovo):
non è la regressione U23. Tra U24 e U25 il renderer ha preso le porte 236-249 dell'Ultimate Base; le uniche che
cambiano **cosa** si lega (non solo quanto costa) sono le scorciatoie delle texture di banjo-nx batch #18 e #29, entrambe
sull'A/B 170: `FillTextures` che salta confronto e copia delle parole di slot quando nessuno chiede, e
`SlotLastEpochHolds` che salta il confronto dell'epoca della texture finché `g_texture_bind_gen` non cambia (con la
risposta del memo che segna `checked_gen` anche nei casi "memo con il solo controllo del frame", 79.144 in 10 s). Ombre,
riflessi di vetri e carrozzerie sono texture scritte dalla GPU ogni frame: una risposta stantia lì sfarfalla. Ipotesi,
non provata. Prova: tappa 3, `banjo_renut_ab_target = 170`, `banjo_renut_ab_s = 30` (spenta e accesa ogni 30 s, righe
`[renut A/B]`): se il flickering segue le metà spente/accese, è lei e si spegne nel default. Nessuna modifica grafica
nella build principale.

### 11.6 Audio sul DSP [ricerca; prototipo implementato; Switch: tappa 4]

Fatti (fonti: Switchbrew "Audio services", header libnx 4.x installati, esempi devkitPro, sorgenti di yuzu/Ryujinx):
- Il renderer audio di sistema (`audren:u`, `IAudioRenderer`) genera **comandi per l'ADSP** e li invia in memoria di
  dispositivo; l'ADSP li esegue a quanti di 5 ms (240 campioni a 48 kHz). È questo che usano i giochi commerciali. Anche
  l'Opus hardware è libopus sull'ADSP.
- Da homebrew, libnx `audrv` espone: voci PCM8/16/24/32/float/ADPCM con **ricampionamento (pitch) sul DSP**, volume,
  **2 biquad per voce**, submix con **matrice di mix** e sink del dispositivo. **Non espone gli effetti** (riverbero,
  I3DL2, delay, aux, limiter): l'ABI li prevede (revisioni BehaviorInfo 3-14), le strutture sono ricostruibili dai
  sorgenti di Ryujinx (`ReverbParameter.cs`) e yuzu (`I3dl2Reverb`), ma vanno scritte in libnx. Il buffer delle
  prestazioni (tempo DSP per voce/mix) è nell'ABI e non in `audrv`.
- **Codice proprio sul DSP: no** senza firmware firmato (il firmware ADSP lo carica il sistema; su S2 esiste solo una
  shell di debug). Quindi non si porta sul DSP il codice Xbox 360: si **ricrea** il grafo di XAudio con le primitive di
  audren.
- Il port oggi usa `audout` (tutto mixato in CPU, poi PCM al sistema).

Cosa si può spostare, contro il profilo U25 del mixer: router/mix (30 %), resampler `82185E38` (10 %), filtro voce
(8 %), volumi: sì, con le primitive esistenti (~50 % del mixer). Riverbero (14 %) e limiter (5,5 %): solo estendendo
libnx con gli effetti, e con un suono diverso da quello di XAudio (algoritmi del sistema, non del gioco). RAGE Audio
(42 %, logica 3D e mandate): resta su CPU. Ostacolo principale: il mixer di GTA IV è XAudio **dentro il gioco** (codice
guest), quindi servono le import/funzioni di XAudio sostituite (voce sorgente → voce audren, submix → mix audren,
`SetOutputMatrix` → mix factor, `SetFilterParameters` → biquad, `SetFrequencyRatio` → pitch, XMA già decodificato in
PCM16 → wavebuf), con il fallback CPU invariato.

**Prototipo** `tools/dsp_probe` (NRO separata, non tocca il gioco; fasi 1-4 della richiesta): avvia audren, poi per
16/32/64/96/128/192/256 voci (GTA IV in strada: ~77 voci ricampionate e ~27 filtrate a blocco) suona 10 s di voci 32 kHz
a pitch diversi con un biquad e due livelli di mix (4 submix → finale), e registra: CPU dell'host per `audrvUpdate`, voci
scartate dal DSP (il segnale di sovraccarico del suo budget), campioni suonati contro quelli attesi, e lo stesso lavoro
fatto da un riferimento C sulla CPU (ms a frame di 5 ms risparmiati). Limite noto: niente rilettura dell'uscita del DSP
(serve il sink a buffer circolare, nell'ABI ma non in `audrv`): la correttezza si verifica con i conteggi e all'ascolto.
Esito atteso dalla tappa 4: se a 96-128 voci il DSP non scarta nulla e `audrvUpdate` costa molto meno del riferimento,
il passo successivo è l'HLE delle voci XAudio dietro una chiave spenta di default.

**Priorità, con i numeri di §11.1:** il DSP toglierebbe ~25-30 % di un core dai core 0-2, ma finché main e RenderThread
sono serializzati il guadagno fps è limitato (main pronto senza core ~8 %). Va avanti in parallelo, non prima.
### 11.7 Implementato in U26 e prove [PC: testato; Switch: da misurare]

- `logging.cpp` `EffectiveFlushLevel`: con `log_file_writer` il flush forzato solo dagli errori (§11.3).
- `banjo_renut_tuning.cpp`: contatori per-draw spenti anche a `log_level = "warn"`.
- `xboxkrnl_threading.cpp`: `t4_wait_census` (§11.2), spento di default.
- `gen_limiter_native.py`: le chiamate reali dichiarate dal generatore; `.inc` del limiter rigenerato (§11.4).
- `tools/regress/run_all.py`: test `natives_reproducible`. `tools/ultimate/run_analysis/prof_waits.py`: bloccato /
  CPU / pronto per thread e stack d'attesa dal `rex_profile.log`. `tools/dsp_probe` (§11.6).
- **Non cambiati**: default di renderer, audio, scheduling, FPCR (il modo 3 resta fuori dai default: §11.1).

Prove: `run_all.py --quick` PASS 8/8 (`natives_reproducible`, `diff_bench` sul `DivS` del limiter rigenerato,
`config_check` con i toml U26: PASS, `t4_wait_census` riconosciuta). Build PC (clang-cl) e run di 180 s con
`gta4_hand_limiter_verify` e `gta4_hand_rage_slots_verify`: nessuna `DIFFERENCE sub_828C5A58`, slot RAGE 0 discrepanze;
`renderer_log_check` contro il PC U25: PASS; censimento delle attese attivo (53 catene in 10 s; esempio: il
RenderThread, id 10, attende in `sub_82193000` ai ritorni `82193138` e `821930C0` sopra il suo ingresso `82193B98`). Il
primo anello della catena vale `BEBEBEBE` (il wrapper `sub_829A96E8` non salva LR in quel punto): gli anelli successivi
sono validi. Il campo `entry` (ingresso guest del thread, anche attraverso il trampolino RAGE) è stato aggiunto dopo la
run PC ed è compilato solo nella build Switch. Build Switch (gcc, -j3, ricompilazione completa): la prima fallita per il
limiter (§11.4), la seconda exit 0. `theft4-dsp-probe.nro` compilata con devkitA64/libnx (252.101 byte), non eseguita
(serve la console).

### 11.8 Pacchetto U26 e prova

`out/console-runs/u26` (`tools/ultimate/run_packages/u26/`): `COPY_TO_SD` (NRO + `gta4.toml` per giocare, `log_level =
"warn"`), `TAPPA-1-attese`, `TAPPA-2-warn`, `TAPPA-3-flicker`, `TAPPA-4-dsp` (la NRO della sonda), `LEGGIMI-U26.txt`, ELF e
mappa. NRO `4b443f2bcb21-dirty+u26` (costruita dal working tree poi committato senza altre modifiche al codice),
69.966.021 byte, SHA-256 `308c40be41e02dfca1aa7335f45bc4b2cb0c3aca47d906de0d0e24f8dc7b62ee`, NACP `0.7.0-u26`;
manifesto `ultimate-manifests/switch-u26.json`. Sonda: SHA-256
`e9072b8903f107316ed4ab3bc960b778c881aecad55342f9514ab5f2427706cc`. Circa 28 minuti: tappa 1 dove aspettano i thread,
tappa 2 il log a `warn`, tappa 3 il flickering con l'A/B 170 (annotare i minuti con e senza), tappa 4 il DSP.

## 12. U27 (2026-11-21): il percorso critico del frame, i worker alla priorità del main, chi sveglia chi

Legenda: **[SW]** misurato sulla Switch; **[SW+diag]** misurato sulla Switch con uno strumento attivo (censimento
delle attese e/o campionatore di stack: costano frame, vedi sotto); **[PC]** misurato sul PC (mai un dato di tempo per
la console); **[stima]** calcolato, non misurato; **[codice]** letto nel codice generato o nel sorgente.

### 12.1 La prova U26 sulla console [SW, quattro tappe lette per intero]

| tappa | preset (segmenti da 45 s) | fps | ms/frame medio | p95 | GPU ms | strumenti |
|---|---|---|---|---|---|---|
| 1 attese | U25audio / Profile / U25audio / Profile | 13,82 / 13,30 / 13,49 / 12,96 | 72,4 / 75,2 / 74,1 / 77,2 | 77,9-85,1 | 48,8-49,7 | censimento sempre; stack in Profile [SW+diag] |
| 2 warn | stessi | 13,85 / 13,83 / 13,43 / 13,26 | 72,2 / 72,3 / 74,5 / 75,4 | 77,8-83,0 | 48,6-49,5 | stack in Profile [SW+diag] |
| 3 flicker | U25audio, A/B 170 ogni 30 s | 13,1-14,3 sia accesa sia spenta | | | 48,9-50,0 | [SW] |
| 4 DSP | sonda separata | `FAIL: audrvCreate 0x00001759` | | | | |

- Riferimento: U24 14,1-14,2 fps, U25 13,1-13,9, U26 13,0-13,9 nella stessa strada. **Nessun cambiamento** misurabile
  da U24 (sessioni diverse: deriva ±0,4 fps). Audio 100 % consegnato in ogni segmento, mixer 2,71-2,77 ms/blocco.
- `log_level = "warn"` (tappa 2) contro `info` (tappa 1): stessa forbice di fps; il guadagno atteso era ≤ 0,03 %
  (§11.3), non misurabile. Il default per giocare resta `warn`, le prove a `info`.
- Il campionatore di stack (Profile) costa ~0,4-0,5 fps contro U25audio nella stessa sessione (13,30 contro 13,82;
  12,96 contro 13,49): i numeri di funzione qui sotto sono [SW+diag].

### 12.2 La catena del frame: chi aspetta chi [SW+diag: censimento U26 tappa 1; codice: `ultimate/app/generated`]

Strumento nuovo: `tools/ultimate/run_analysis/wait_chains.py` (somma i blocchi `[waits]` di una finestra per thread e
catena; ms/s, attese/s, ms per attesa, ms a frame). Finestra 17:45:30-17:49:30 (24 blocchi, 13,4 fps). Il censimento
U26 aveva la tabella piena (512 catene, ~2.750 perse a blocco, quasi tutte catene con parole di stack vecchie):
le somme sono limiti inferiori, ma le catene per-frame del main e del RenderThread entrano sempre (sono le prime).

Le due funzioni del passaggio main → RenderThread, lette nel codice generato [codice]:

- `sub_82192C28` (main, fine frame): se il byte `+4040` è 0 aspetta il semaforo `+4024` ("frame finito") del frame
  **precedente**, poi prepara (`sub_821948F0`, `sub_82195000`, `sub_821DD3D8`, `sub_821979B8`), scambia gli indici dei
  buffer (`+7200`, `+4032`) e rilascia `+4020` ("inizia il frame") a `82192D50`. Se `+4040` ≠ 0 aspetta `+4024`
  **dopo** il rilascio: il modo sincrono (il byte `0x82AA3DA0` chiede di scambiare i due modi).
- `sub_82193000` (RenderThread, ciclo): esegue i comandi in coda (`+4048`); a coda vuota aspetta `+4020`, disegna
  (`sub_821DD3D8`, `sub_82196F60`, `sub_821EB1E0`), rilascia `+4024`.

Il censimento non vede mai il main fermo su `+4024` (né a `82192C50` né a `82192D90`): il gioco è nel modo **pipelined**
e il RenderThread finisce il frame prima che il main torni a chiederlo. Quindi:

```
main     |== update (CPU ~39 ms) ==|-- attese ~20,5 ms --|-- pronto senza core ~6 ms --|kick +4020|== update ...
RT       ...disegna frame N-1 (~36 ms)...|------- fermo su +4020: 36,7 ms/frame -------|disegna N ...
GPU      ...49,7 ms occupata su ~73...
```

| thread (id) | attende in | primitiva | ms/frame | per attesa | /s | chi lo sveglia | lavoro bloccato |
|---|---|---|---|---|---|---|---|
| RenderThread (10) | `sub_82193000` → `82193104` | semaforo `+4020` | **36,7** | 36,6 ms | 13,4 | main, `sub_82192C28` a `82192D50` | nessuno: non ha lavoro finché il main non consegna |
| main (4) | `sub_82729A08` ← `822836C0` (`sub_82283490`) | semaforo `0x82F0F3F8+22628+36` (join del crmtScheduler) | **9,0** | 9,8 ms | 12,3 | l'ultimo worker delle animazioni (id 17-19, `sub_8272xxxx`) | tutto il resto del frame del main |
| main (4) | sotto `sub_8218C388` ← `8222B800` (`sub_8222B498` ← `sub_8222CE78`) | NtWaitForMultipleObjects | **5,4** | 5,4 ms | 13,4 | i task worker (id 7-9, a `827EE5C0`) [PC: censimento U27] | idem |
| main (4) | chiamata virtuale nel ciclo di `sub_828E4288` (ritorno `828E4790`) | NtWaitForMultipleObjects | **~4,5** (più catene) | 3,7-7,7 ms | ~14 | i task worker (id 7-9, a `827EE5C0`) [PC: censimento U27] | idem |
| task worker (7-9) | `827EE53C` | semaforo | (inattivi ~78 %) | 1,4 ms | ~540 | il main / chi accoda | |
| worker animazioni (17-19) | `8272A640` | semaforo | (inattivi ~85 %) | ~60 ms | 14 | il main (una volta a frame) | |

**Il percorso critico è il main**, non il RenderThread [SW+diag + codice]: il RenderThread aspetta il main per metà
del frame, il main non aspetta mai il RenderThread. "Main + RenderThread ≈ 100 %" di U26 (§11.1) era una coincidenza
dei numeri, non un passaggio di testimone: il RenderThread è pronto, la GPU ha ~23 ms di margine. Il frame è
`CPU del main (~39 ms, piatta: la funzione più cara è 4,2 %) + attese del main (~20,5 ms) + main pronto senza core
(~6 ms)`. Per questo il mixer più leggero di U25 non ha spostato gli fps: non è su questa catena.

**Perché il join delle animazioni costa 9,8 ms per ~3,4 ms di lavoro per worker** [stima dai dati SW + regola del
kernel]: i tre worker (crmtScheduler, `0x8272A710`) e i task worker (sysTaskManager, `0x827EE518`) girano a 0x3B; sui
core 0-2 il kernel di Horizon ruota i thread della priorità 59 (0x3B) ogni 10 ms (la sua priorità di preemption su
quei core), quindi un worker svegliato dal main aspetta il turno dietro RAGE Audio (41 % di un core, 0x3B), gli altri
worker, le particelle e l'audio update. Il main e il RenderThread sono a 0x3A dal preset CPU di U20 proprio per questo;
i worker che il main aspetta no. È la spiegazione più probabile dell'attesa più lunga del percorso critico (dedotta:
la tappa 1 U27 la mette alla prova con il solo cambio di priorità).

**Conferma sul PC** [PC, censimento U27, 180 s; solo chi sveglia chi, nessun tempo]: il join delle animazioni del main è
svegliato dai worker 17/18/19 (a `827DAD40`), le attese sotto `sub_8218C388` e nel ciclo di `sub_828E4288` dai task
worker 7/8/9 (a `827EE5C0`), il RenderThread dal main (id 4). Le tre attese del main sono tutte join sui worker: sono
esattamente i thread a cui U27 alza la priorità.

### 12.3 Intervento U27: i worker che il main aspetta alla priorità del main [implementato; PC: compilato e avviato; Switch: da misurare]

- `gta4_threads.cpp`: chiavi live `t4_prio_task_workers` e `t4_prio_anim_workers` (-1 = 0x3B come prima, 58 = 0x3A),
  applicate dal layout come `t4_prio_main`. Nessun codice del gioco toccato, nessun semaforo cambiato: l'ordine e la
  sincronizzazione del gioco restano identici; cambia solo quando i worker ottengono il core.
- Preset `U27jobs` (task + animazioni a 0x3A) e `U27anim` (solo animazioni), entrambi `U25audio` (= default U26) con
  una variabile in più; menu e `t4_bench_plan` li conoscono (`bench_plan.h`, test aggiornato).
- **Default invariato** (-1): rischio noto, l'audio. A 0x3A i worker passano davanti a RAGE Audio (0x3B) quando sono
  pronti; il mixer (0x2D) resta sopra a tutti. Diventa default solo se la tappa 1 U27 mostra fps su e audio 100 %.
- Atteso [stima]: il join da ~9,8 a ~4 ms e parte delle altre due attese del main (se sono anch'esse lavoro dei
  worker): 5-9 ms su ~73, cioè +7-14 % di fps. Da dimostrare: obiettivo minimo −10 % di ms/frame, appaiato, con audio
  100 %.

### 12.4 Chi sveglia chi: il censimento U27 [implementato; PC: verificato; Switch: tappa 2 U27]

- Ogni `NtSetEvent`, `KeSetEvent`, `NtReleaseSemaphore`, `KeReleaseSemaphore` registra, quando il censimento è acceso,
  il thread e il chiamante guest dell'ultimo segnale per oggetto; ogni attesa terminata da un oggetto aggiunge alla
  sua riga `woken by id N at XXXXXXXX`. Risponde alla domanda "quale thread sblocca le attese 2 e 3 del main".
- Tabella a 4.096 catene con indice hash (U26: 512, piena), 32 righe a blocco. Il cammino dello stack resta dentro lo
  stack del thread (base e fine dal PCR): sul PC un segnale vicino all'ingresso del thread usciva dallo stack (lettura di
  una pagina non mappata, crash); i thread host (senza contesto guest) segnalano come id 0.

### 12.5 GPU [analisi; nessuna modifica in U27]

GPU 48,6-50,0 ms a frame [SW] contro un frame di ~73: **non è sul percorso critico** e non lo sarà finché il frame non
scende sotto ~50 ms (≈ 20 fps). Ridurla oggi non alza gli fps; la priorità resta la catena del main. Opportunità
ordinate per guadagno atteso, quando la GPU tornerà il limite [stime dal profilo GPU U25, §11.1]:
1. **Ombre 7,7 ms, 2.066 draw a ~3,7 µs**: limite di front-end, non di riempimento. Costo per draw da tagliare
   (aggiornamenti di costanti e cambi di stato tra draw della stessa mappa); il conteggio dei byte di costanti per draw
   delle ombre è il primo dato da raccogliere.
2. **Resolve 6,0 + 1,9 ms**: già con `banjo_renut_resolve_skip`; resta da vedere quali resolve leggono davvero il
   risultato nello stesso frame.
3. **Due passate a schermo intero 4,7 ms**: candidate a una passata unica se leggono la stessa sorgente.
Nessuna è stata implementata: senza una misura per-draw sulla console sarebbero modifiche al renderer a rischio di
glitch per un guadagno che oggi non diventa fps.

### 12.6 Flickering [analizzato; nessuna modifica]

- Tappa 3 U26 [SW]: A/B 170 spenta e accesa ogni 30 s, fps 13,1-14,3 in entrambe le metà: nessun costo misurabile.
  Dalle note dell'utente il flickering compare dal minuto 1:00 entrando in strada (finestre, insegne, auto, alcune
  ombre, luci) e cala dopo ~5:00 quando le insegne si spengono, senza un'alternanza a 30 s riferita.
- Nel codice [codice]: `SlotLastEpochHolds` salta il confronto dei bucket solo se `g_texture_bind_gen` non è cambiato, e
  **ogni** scrittura dei bucket (`BumpTexturePage`, `BumpTextureVa`, gli unici scrittori di `g_texture_page_epochs` /
  `g_texture_va_epochs`) incrementa anche `g_texture_bind_gen`: la scorciatoia è equivalente al confronto completo. Una
  texture riscritta dalla GPU ogni frame non cambia il proprio binding (stesso descrittore, contenuto nuovo nella stessa
  memoria), quindi una "risposta stantia" lì non può nascere da 170. L'ipotesi 170 è **indebolita, non esclusa**
  (manca l'annotazione minuto per minuto).
- Lo spegnimento delle insegne a ~5:00 coincide con l'ora del giorno del gioco (le luci emissive si spengono): indica
  che il glitch riguarda luci ed emissivi, non che una scorciatoia sia la causa. Prossimo candidato da isolare in una
  tappa a parte: le opzioni del renderer con l'asterisco nei default (`banjo_renut_resolve_skip`,
  `gta4_renut_clamp_7e3_skip_additive`), una per volta.

### 12.7 DSP [corretto; Switch: tappa 3 U27]

`0x1759` = modulo 345 (libnx), descrizione 11 = `LibnxError_BadInput`. In libnx `audrvCreate` la sola uscita BadInput
è `if (num_final_mix_channels < config->num_mix_buffers)`, prima di qualunque chiamata al servizio: la sonda chiedeva 2
canali finali con 10 mix buffer (4 submix × 2 + 2). È un limite di `audrv` (con `audrv` il mix finale prende tutti i
mix buffer e `audrvMixAdd` non ne trova), non del DSP né di `audren`, che aveva accettato la stessa configurazione.
Sonda corretta: voci direttamente nel mix finale (`SUBMIXES 0`, 2 mix buffer), stesse misure. Il passaggio per submix
richiederà `audren` senza `audrv`. Resta una ricerca separata: non tocca l'audio del gioco.

### 12.8 Rapporto CPU per Chansey (U26, la strada di riferimento, 720p, clock standard)

Fonte: U26 tappa 1, segmento 2 (Profile, 45,2 s, 13,30 fps, 75,2 ms/frame) per core e thread; 35 intervalli da 10 s a
10-16 fps (13,85 fps medi) per le funzioni (`prof_sym.py`, campioni a 2 ms); censimento delle attese 17:45:30-17:49:30.
**Tutto [SW+diag]**: censimento acceso, campionatore di stack acceso nei segmenti Profile (~−0,5 fps). Nessun dato PC.

Core (sistema compreso): 0 93,2 %, 1 92,8 %, 2 92,9 %, 3 83,0 %.

| thread | core (maschera, preferito) | priorità | CPU % di un core | ms CPU/frame [stima] | bloccato | funzioni più care (% dei campioni del thread, ms/frame [stima]) |
|---|---|---|---|---|---|---|
| Main XThread | 0-2 | 0x3A | 51,8 | ~39 | ~20,5 ms/frame (join animazioni 9,0; `sub_8218C388` 5,4; `sub_828E4288` ~4,5) | piatta: `828D9E50` 4,2 % 1,65; `828DC908` 2,5 % 0,98; `827D5840` 2,0 %; `823F7618` 1,9 %; `82430508` 1,7 %; `824E1EF8` 1,4 % |
| T4 Mixer (XAudio) | 0-2 | 0x2D | 51,3 | ~38 | in attesa del blocco successivo | `8216D7E0` (router) 33,9 % 13,2; riverbero nativo 13,3 % 5,2; resampler `82185E38` 10,4 % 4,1; `82178398` 7,2 %; limiter nativo 6,6 %; filtro voce NEON 4,8 % |
| renut render (host) | 1 | 0x2C | 48,5 | ~36 | in attesa di lavoro (U25 tappa 2: 52 %) | `FastDrawLocked` 20,8 % 7,7; `PushFloatConstants` 7,6 % 2,8; `WholeGeometryTry` 5,8 %; `QueueCapture` 4,7 %; `FillTextures` 4,3 %; `BindWholeStreams` 3,7 % |
| T4 RageAudio | 0-3, pref. 3 | 0x3B | 41,0 | ~31 | | `828A0A38` 19,5 % 5,9; `828AA448` 13,2 % 4,0; `8289F7A8` 12,1 % 3,7; `8289C980` 7,7 %; `RtlEnterCriticalSection` 2,4 % |
| T4 Render ([GTA] RenderThread) | 0-2 | 0x3A | 38,2 | ~29 | **36,7 ms/frame** sul semaforo `+4020` (aspetta il main) | `CaptureDelta` 9,2 % 2,7; `8285D398` 4,9 %; `82850F98` 3,8 %; `Push` 3,3 %; `PrefetchDeltaLines` 2,8 % |
| T4 TaskWkr × 3 | 0-3 | 0x3B | 16,2 / 16,1 / 15,9 | ~12 ciascuno | ~78 % inattivi | `8294E390` 27-36 % 3,2-4,3; `82221530` ~7 %; `82954120` 5-7 %; `824A3610`; `82950DC0` |
| XMA Decoder | 0-2 | 0x2B | 11,0 | ~8 | | |
| T4 AudioUpd | 0-3, pref. 3 | 0x3B | 5,3 | ~4 | | |
| T4 AnimWkr × 3 | 0-3 | 0x3B | 4,9 / 4,4 / 4,2 | ~3,4 ciascuno | il main li aspetta 9,8 ms a frame | |
| altri (particelle, streamer, path, UI, timer) | | | ≤ 1,7 ciascuno | | | |

Relazioni (§12.2): il main consegna il frame al RenderThread a `82192D50`; il RenderThread non blocca mai il main (modo
pipelined); la GPU è occupata ~49 ms su ~73. Il collo di bottiglia è il main: ~39 ms di CPU piatta + ~20,5 ms di attese
su lavoro di altri thread + ~6 ms senza core. Domande per Chansey: (1) nei suoi port il main aspetta i worker allo
stesso modo, e la priorità dei worker uguale a quella del main ha dato problemi audio? (2) `sub_8218C388` e il ciclo di
`sub_828E4288`: li riconosce (DrawList / sysTaskManager)? (3) Il byte `+4040` (modo sincrono del RenderThread) è mai
acceso nei suoi port?

Differenze U25 → U26 → U27: U25 e U26 stessa forbice di fps (13,0-13,9) [SW]; U26 ha aggiunto solo strumenti e
correzioni di log. U27: la priorità dei worker (A/B in tappa 1), il censimento con chi sveglia chi; nessun default
cambiato. I numeri U27 arriveranno dalla tappa 1 U27.

### 12.9 Prove sul PC e pacchetto U27

- `tools/regress/run_all.py --since 00b90e4`: PASS 8/8 (`test_bench_plan` con i preset U27, `natives_reproducible`,
  `config_check`). `config_check diff --from 00b90e4`: aggiunte solo `t4_prio_task_workers = -1` e
  `t4_prio_anim_workers = -1`, 0 default effettivi cambiati; `sasrt_renut_depth_restore` effettivo `true`. I tre toml
  U27: PASS.
- Build PC (clang-cl) e run: vedi §12.10. Nessun tempo PC usato come guadagno.

### 12.10 Pacchetto U27 e prova

- Build PC (clang-cl) ok. Run PC 180 s con `t4_wait_census`: nessun crash, 17 blocchi `[waits]` con `woken by` (§12.2).
  Due run precedenti si erano chiusi con 0xC0000005: `current_ppc_context()` su un thread host che segnala un evento,
  poi il cammino dello stack oltre la cima dello stack del thread (lettura di guest `0x70320000`); entrambi corretti.
  La stessa build senza censimento: 60 s senza errori. Nessun tempo PC usato come guadagno.
- Build Switch (gcc, `-j3`, incrementale: 12 passi, `xboxkrnl_threading.cpp`, `gta4_threads.cpp`,
  `gta4_debug_options.cpp`, `t4_bench.cpp`, `game_menu.cpp` ricompilati): exit 0. Dal commit `7c192dc` senza modifiche
  (`git diff HEAD` vuoto); `package_switch.py --allow-dirty` solo perché il controllo confronta lo stamp con l'etichetta
  `+u27` contro HEAD nudo.
- `out/console-runs/u27` (`tools/ultimate/run_packages/u27/`): NRO `7c192dc2e812+u27`, **69.974.213 byte**, SHA-256
  `71a55948882521451052161d095b90cb9fa1e8717eb5a477853130cfb78d17b4`, NACP `0.7.0-u27`; manifesto
  `ultimate-manifests/switch-u27.json`; sonda DSP SHA-256 `01717dd1d5df92eec42e72ef256e151181732576f590d8212ba2ea99631adc92`
  (252.101 byte). `COPY_TO_SD` (NRO + `gta4.toml` per giocare: default U26, `log_level = "warn"`), `TAPPA-1-ab`,
  `TAPPA-2-attese`, `TAPPA-3-dsp`, `LEGGIMI-U27.txt`, ELF e mappa, `SHA256SUMS.txt`, `package.json`.
- Configurazione attiva nella build: tutti i default U26 (nessun default cambiato). Modifiche attive solo nei preset
  della tappa 1: `U27jobs` = `t4_prio_task_workers = 58`, `t4_prio_anim_workers = 58`; `U27anim` =
  `t4_prio_anim_workers = 58`. Il censimento con chi sveglia chi solo nella tappa 2.
- Prova (~18 minuti): tappa 1 A/B appaiato nella strada di riferimento, nessuno strumento acceso (U25audio ×3,
  U27jobs ×2, U27anim ×1, 45 s ciascuno da 180 s); tappa 2 censimento; tappa 3 sonda DSP. Criterio: U27jobs almeno
  −10 % di ms/frame contro i segmenti U25audio adiacenti, audio 100 %, p95 non peggiore; altrimenti resta spento.

## 13. U28 (2026-11-23): U27 letta, le priorità dei worker respinte, il frame limitato dalla somma della CPU, la LTO

### 13.1 La prova U27 sulla console [SW, tre tappe lette per intero]

**Tappa 1 (A/B delle priorità), sequenza ricostruita dal log** (`[bench] plan step`, colonna `options`, righe
`layout at the end ... applied`: le priorità sono state davvero applicate, 0x3A sui worker nei segmenti U27):

| seg | preset | inizio | durata | frame | fps | ms/frame | p95 | p99 | audio | mixer ms/blocco | CPU main / RAGE |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | U25audio (= U26) | 09:16:41 | 45,2 s | 696 | 15,41 | 64,89 | 72,10 | 76,07 | 100 % | 2,73 | 56,2 / 35,9 |
| 2 | U27jobs | 09:17:32 | 45,2 s | 675 | 14,94 | 66,94 | 75,17 | 80,06 | 100 % | 2,87 | 57,9 / 41,7 |
| 3 | U25audio | 09:18:24 | 45,2 s | 654 | 14,47 | 69,12 | 75,58 | 79,90 | 100 % | 2,78 | 57,3 / 36,1 |
| 4 | U27jobs | 09:19:15 | 45,2 s | 658 | 14,56 | 68,70 | 77,12 | 82,20 | 100 % | 2,87 | 58,7 / 42,2 |
| 5 | U27anim | 09:20:06 | 237,8 s (sospeso) | 499 | 14,32 | 69,81 | 76,68 | 81,39 | 100 % | 2,81 | (diluita) |
| 6 | U25audio | — | non eseguito | | | | | | | | |

- **La sospensione**: l'ultimo rapporto a 10 s prima del vuoto è delle 09:20:37, il successivo delle 09:24:04 (204 s
  senza righe; nessuna riga `Switch: ...` di focus: sospensione automatica per inattività, non HOME). I 499 frame del
  segmento 5 sono tutti prima (499 × 69,81 ms = 34,8 s dall'inizio alle 09:20:06 = 09:20:41) e nessun intervallo
  contiene il vuoto (max 84,3 ms; il gioco non aveva ancora fatto un frame dopo il risveglio quando il segmento si è
  chiuso, 0,1 s dopo): **i tempi di frame del segmento 5 valgono**, le percentuali di CPU e core no (medie su 237,8 s;
  `bench_compare.py` ora le scarta da solo). Blocchi audio 6.536 = 34,9 s a 187,5 al secondo: anche l'audio contava
  solo da sveglio, 100 % consegnato. Il segmento 6 non è mai partito (il log finisce alle 09:24:06). Segmenti 1-4
  completi, transizioni corrette (5 s di riscaldamento ciascuna).
- **Deriva**: U25audio 64,89 → 69,12 ms in due cicli (+6,5 %): solo il confronto appaiato vale.
- **Confronto appaiato** (`bench_compare.py --baseline U25audio`): U27jobs **+0,81 ms** di frame (−0,42 / +2,05),
  p95 **+2,31 ms**, p99 +3,15 ms, CPU di RAGE Audio **+5,95 punti**, mixer +0,12 ms a blocco, core 0-2 +1,5-3 punti.
  U27anim contro il seg 3: +0,69 ms, p95 +1,10 (un solo segmento, nessun U25audio dopo: indicativo).
- **Audio**: 100 % consegnato in ogni segmento (0 richieste senza dati), anche con i worker a 0x3A. Il costo c'è
  ma non si sente: RAGE Audio (0x3B, ora dietro ai worker) gira più a lungo.

**Tappa 2 (censimento, strumenti accesi; non è un benchmark)**: U27jobs 67,88 ms, U25audio 71,30 (ordine fisso, la
deriva della tappa 1 è dello stesso ordine: non è un guadagno). `wait_chains.py`, id 4 = main, finestre dei segmenti:

| attesa del main (ms a frame) | U25audio | U27jobs | chi sveglia |
|---|---|---|---|
| join delle animazioni `sub_82729A08` (via `822836C0`) | **8,5** (9,38 ms ad attesa) | **4,2** (6,07) | id 17/18/19 a `827DAD40` |
| job `8222B800` (`sub_8218C388`) | 5,1 | 4,4 | id 7/8/9 a `827EE5C0` |
| job `828E4790` (`sub_828E4288`) | 3,0 + 0,9 | 3,2 + 1,3 | id 7/8/9 |
| totale nelle catene stampate | **18,0** | **13,5** | |
| RenderThread (id 10) aspetta il main (`82193104`) | 36,1 | 29,9 | id 4 |

- **L'ipotesi meccanica era giusta**: a 0x3A i worker delle animazioni partono subito e il main li aspetta la metà.
- **Il frame non si accorcia**: CPU del main a frame 38,2 → 37,5 ms, attese −4,5 ms, ma il resto (pronto senza core
  + attese non stampate) 15,1 → 16,9 ms. Con i worker alla sua priorità il main divide i core 0-2 con loro a turni:
  il tempo tolto alle attese diventa attesa di un core. Il RenderThread riceve il frame prima (29,9 contro 36,1 ms di
  attesa) ma il frame dopo parte allo stesso momento.

**Tappa 3 (sonda DSP)**, `dsp_probe.log`:

| voci | update in 10 s | campioni suonati | voci scartate | `audrvUpdate` (media / max µs) | riferimento CPU (µs a frame) | in tempo reale |
|---|---|---|---|---|---|---|
| 16 | 2.000 | 0,9988 | 0 | 160 / 652 | 142 | sì |
| 32 | 2.001 | 0,9990 | 0 | 174 / 667 | 284 | sì |
| 64 | 2.001 | 0,9992 | 0 | 193 / 697 | 567 | sì |
| 96 | 2.000 | 0,9988 | 0 | 213 / 821 | 851 | sì |
| 128 | 2.000 | 0,9990 | 0 | 233 / 909 | 1.135 | sì |
| 192 | **1.001** | **0,4994** | 0 | 317 / 1.003 | 1.706 | **no** |
| 256 | **1.001** | **0,4993** | 0 | 345 / 812 | 2.278 | **no** |

- **I rumori**: la sonda suona apposta un tono a 220 Hz (ogni voce a 0,5/N, intonata tra 0,75 e 1,25): le voci
  partono tutte in fase dal campione 0 subito dopo ogni riga del log (la riga del livello precedente), quindi un
  breve colpo forte che poi si sparpaglia in un ronzio basso. Il "piccolo rumore a ogni riga" è l'attacco del livello
  nuovo, voluto (nessuna dissolvenza). Nessun errore: 0 update falliti, 0 voci scartate.
- **Il beep prolungato** sono i livelli 192 e 256 (gli ultimi 20 s): 1.001 update invece di 2.000 e metà dei campioni,
  con 0 voci scartate. L'ADSP non finisce un frame di 5 ms con quelle voci (PCM16 a 32 kHz ricampionato + biquad,
  tutto nel mix finale): ogni `audrenWaitFrame` aspetta due frame, l'uscita è a metà velocità e si sente un ronzio a
  ~100 Hz. È il **limite di capacità** dell'ADSP per questo tipo di voce, non un guasto, e il contatore `dropped`
  non lo mostra. Corretto in U28 (circoscritto, solo la sonda): ogni livello dice se è rimasto in tempo reale e
  i risparmi dei livelli fuori tempo non contano.
- **Cosa resta valido**: fino a 128 voci l'ADSP fa tutto, al costo di 0,16-0,23 ms di CPU a frame di 5 ms (3,2-4,7 %
  di un core) contro 0,14-1,14 ms del riferimento CPU della sonda; a 128 voci il risparmio stimato è il 18 % di un
  core. [stima: il riferimento è il mix semplice della sonda, non il mixer di GTA IV] Il mixer di GTA IV costa 51 %
  di un core, ma con riverbero, submix e filtri di XAudio che l'ADSP non esegue: resta un prototipo separato, nessuna
  modifica al percorso audio.

### 13.2 Decisione sulle priorità dei worker [SW: misurato]

**Respinte.** Criterio (−10 % di ms/frame appaiato, audio 100 %, p95 non peggiore): U27jobs +1,2 % di ms/frame, p95
+3,1 %; U27anim +1,0 %, p95 +1,5 %. Nessuno dei due casi 1-2 del piano si avvera; l'audio non peggiora (caso 3 non
serve). Le chiavi restano nel codice con il default −1 (0x3B, il comportamento di sempre: nessun effetto), come
strumento di diagnosi; i preset U27jobs / U27anim restano per riprodurre la prova. Nessun default cambiato.

### 13.3 Il collo di bottiglia: la somma della CPU, non una catena [SW: U27 tappa 1, segmento 1]

CPU per thread (% di un core) a 15,4 fps, 64,9 ms a frame:

| gruppo | thread | % di un core | ms a frame |
|---|---|---|---|
| frame | main 56,2, Render (guest) 39,3, render di Renut 49,4, task worker 3 × 15 = 45,6, anim worker 13,7 | **204** | 132 |
| audio (a tempo, non a frame) | mixer 51,2, RAGE Audio 35,9, XMA 9,8, AudioUpd 5,2, Audio Worker 1,6 | **104** | |
| altro | particelle, path, streamer, guest misc, UI, timer | ~10 | |
| totale dei thread | | **~320** | |
| core occupati (sistema incluso) | 0: 94,7, 1: 90,6, 2: 89,7, 3: 80,5 | **355** | |

- Quattro core quasi pieni, i core 0-2 al 90-96 %: il frame è limitato dalla **somma** del lavoro, distribuito su
  cinque thread di frame che si aspettano a vicenda. Spostare l'attesa (priorità) non toglie lavoro: U27 lo
  dimostra. U24/U25 (mixer −8 % di un core) ha dato +1 % (nel rumore): il core liberato va in parte a RAGE Audio, che
  aspetta il mixer cedendo il core (§8.1).
- **Risposta alle domande del piano**: non è la priorità (U27), non sono i task troppo piccoli (ogni task worker aspetta lavoro ~597
  volte al secondo, 1,3 ms ad attesa, il 76 % del tempo; il main fa solo ~28 join di job al secondo, 3,5-5 ms l'uno), non è una dipendenza seriale evitabile senza
  toccare il codice del gioco (il main aspetta il risultato dei job che lancia; farlo lavorare durante l'attesa
  cambierebbe l'ordine delle sincronizzazioni del gioco: escluso senza una prova di correttezza). È **la CPU totale**:
  ogni thread di frame deve costare meno.
- **Leva con il guadagno più largo e senza toccare il comportamento**: il codice ricompilato è compilato a `-O3`
  **senza LTO e senza PGO** (`BANJO_PGO` vuoto, `BANJO_SWITCH_LTO=OFF` in `app/out/switch/CMakeCache.txt`): mai fatte
  per Theft4 (doc 19 §8-9: rinviate per la memoria del link). Il profilo piatto (funzione prima al 4,2 %) è proprio
  il caso in cui conta una compilazione migliore di tutto: sa2-nx ~15 % (LTO+PGO), la guida della base +9,2 % fps su
  SASRT. [stime di altri progetti]

### 13.4 Intervento U28: la stessa NRO con la LTO [implementato; PC: compilata; Switch: da misurare]

- `tools/ultimate/build_switch.bat lto`: i sorgenti e le opzioni di everyday, cartella `app/out/switch-lto`,
  `BANJO_SWITCH_LTO=ON` (gioco ricompilato, app, renderer di Renut, plume, runtime dell'SDK e FFmpeg in GIMPLE,
  ottimizzati insieme al link), un job LTRANS per la memoria del PC (16 GB). Le salvaguardie della base restano
  (`-ffp-contract=off` e `-fno-strict-aliasing` al link, xxHash senza accessi non allineati, i quattro file SDK fuori
  LTO, `-mearly-ra=none`). Nessuna differenza di comportamento attesa: stesse opzioni del compilatore sul codice,
  solo l'ottimizzazione tra file.
- Build [PC]: commit `8a63529`, compilazione 16 min (856 passi, `-j3`), link 51 min (WPA, poi 502 partizioni
  LTRANS una alla volta); picco dei compilatori 3,5 GB, minimo 4,0 GB di commit liberi: nessun problema di memoria.
  Avvisi del link: solo `-Wodr` su quattro enum Vulkan (`VkFormat`, `VkStructureType`, `VkObjectType`, `VkQueryType`:
  gli header dell'SDK e quelli di plume sono di due versioni). Vulkan non è linkato in questa build deko3d e
  `-fno-strict-aliasing` è attivo: nessun effetto atteso, da ricordare se un giorno si linka NVK.
- NRO A `8a635295a6ee+u28` (everyday, -O3): 69.978.309 byte, SHA-256
  `79f4dd32085ae26bd47a83be8a2d961bfc9a091f5c430e7724283611537d4632`. NRO B `8a635295a6ee+u28lto`: 73.689.285 byte
  (+5,3 %: più inlining), SHA-256 `d45bd4c20a6b2e873e64698dc991173a3e8387112eda205cf48811aacaf4343b`. Manifesti
  `ultimate-manifests/switch-u28.json`, `switch-u28lto.json`. `package_switch.py` conosce ora il flavour `lto` e due
  effetti della LTO: `plume::Deko3DInvalidateZcull` inlinato nei due chiamanti (nessun simbolo proprio) e gli shader
  statici dell'overlay come `g_overlay_*_deko3d.lto_priv.N` (33 shader host in entrambe; un primo pacchetto ne contava
  31 per la regex, tenuto in `out/console-runs/u28lto-base-conteggio31`). Il confronto dello stamp accetta l'etichetta
  (`<commit>+u28`): non serve più `--allow-dirty` per le build etichettate.
- Atteso [stima]: qualche punto percentuale di CPU su tutti i thread di frame; se arriva al 5-10 % del frame è il
  primo guadagno reale da U24. Criterio per farne la build di default: −5 % di ms/frame contro la media dei due avvii
  A (lo stesso segmento dei due), audio 100 %, p95 non peggiore, nessuna differenza visiva. Altrimenti resta un
  flavour di prova.
- Il PGO è il passo dopo (U29): serve una NRO strumentata e una sessione sulla console; si fa sulla base che vince
  questa prova.

### 13.5 Flickering [diagnosi separata nella stessa prova]

`U28resolve` (preset 18) = U25audio con `banjo_renut_resolve_skip` spento, una variabile sola. In ogni avvio della
prova è il segmento centrale (3:30-4:15 dal lancio), tra due U25audio: l'utente annota il flickering nei tre tratti;
il log dà il costo (GPU, fps) appaiato. Il percorso prestazionale non cambia (il confronto LTO usa gli stessi segmenti
nelle due NRO).

### 13.6 Altro implementato in U28 [PC: provato]

- Niente sospensione automatica durante un piano di benchmark (`appletSetMediaPlaybackState(true)` fino a "plan done";
  riga `[bench] auto-sleep off during the plan`).
- Due NRO nella stessa cartella: i segmenti si numerano dopo le righe già nel CSV (prima un secondo avvio scriveva
  sopra `seg_*_001.txt`), ogni riga del CSV ha la colonna `build` (lo stamp), `bench_compare.py` separa le build e
  confronta le medie per preset.
- `bench_compare.py`: i segmenti interrotti (tempo reale molto più lungo dei frame) tengono i tempi di frame e
  perdono CPU e core.
- PC (clang-cl, build incrementale): due avvii con un piano di un segmento da 10 s nella stessa cartella di log
  (`out/u28/pc_bench_check.ps1`, `out/u28/pc-bench`): righe 1 e 2 nel CSV, `seg_U28pc_001.txt` e `_002.txt` entrambi
  presenti, colonna `build` presente (vuota sul PC: solo la build Switch riceve lo stamp; nell'ELF delle due NRO la
  stringa `8a635295a6ee+u28` / `+u28lto` c'è). Nessun tempo del PC usato come guadagno.
- `run_all.py`: PASS 8/8. `config_check`: PASS sui due toml U28, 19 nomi di preset coerenti, **0 default effettivi
  cambiati da U27**; `sasrt_renut_depth_restore` resta attivo.

### 13.7 Tabella di consegna (strada di riferimento, 720p, clock standard)

| run | fps | ms/frame | p95 | p99 | CPU main / core 0-2 | attesa del main sui worker | audio | regressioni |
|---|---|---|---|---|---|---|---|---|
| U24 (CPU+audio, default U24) [SW] | 13,46 / 14,13 | 70,8 / 74,3 (da fps) | — | — | core 0-2 92-96 % | — | 100 % | — |
| U26 (U25audio, tappa 2 a `warn`) [SW] | 13,43 / 13,85 | 72,2 / 74,5 | 77,8-83,0 (tappa) | — | — | 20,5 ms (tappa 1) [SW+diag] | 100 % | — |
| U27 U25audio [SW] | 14,47-15,41 | 64,9-69,1 | 72,1-75,6 | 76,1-79,9 | 56,2-57,3 % / 89-95 % | 18,0 ms [SW+diag] | 100 % | — |
| U27 U27jobs [SW] | 14,56-14,94 | +0,81 appaiato | +2,31 | +3,15 | +1,55 punti / +1,5-3 punti | 13,5 ms [SW+diag] | 100 % (RAGE +6 punti) | p95/p99 peggio |
| U27 U27anim [SW] | 14,32 | +0,69 (1 seg) | +1,10 | +1,49 | (sospeso) | — | 100 % | — |
| U28 LTO | da misurare | | | | | | | |

U24, U26 e U27 sono sessioni diverse (deriva ±0,4 fps nella stessa sessione, scene di inizio diverse): solo i
confronti dentro una sessione sono misure.

## 14. U29 (2026-11-23): U28 letta, la LTO non adottata, la dieta dei registri per tutto il gioco, il nome nel forwarder

Legenda come in §12: **[SW]**, **[SW+diag]**, **[PC]**, **[statico]** (letto negli ELF ARM compilati: dimensioni del
codice, simboli; un indicatore, non un tempo), **[stima]**, **[codice]**.

### 14.1 La prova U28 sulla console [SW, `out/console-runs/u28`, tre avvii letti per intero]

| avvio | NRO | seg | preset (effettivo) | fps | ms/frame | p50 | p95 | p99 | max | GPU ms | audio | note |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A `+u28` (-O3) | 1 | U25audio | 13,81 | 72,39 | 72,35 | 77,89 | 82,18 | 88,8 | 49,73 | 100 % | |
| 1 | A | 2 | U28resolve (= U25audio) | 13,81 | 72,41 | 72,11 | 80,16 | 85,16 | 88,6 | 49,77 | 100 % | resolve skip **non** cambiato |
| 1 | A | 3 | U25audio | 13,31 | 75,11 | 74,67 | 81,76 | 85,15 | 101,4 | 49,53 | 100 % | deriva +2,7 ms nell'avvio |
| 2 | B `+u28lto` (LTO) | 4 | U25audio | 14,02 | 71,33 | 71,30 | 77,64 | 81,76 | 86,7 | 49,27 | 100 % | |
| 2 | B | 5 | U28resolve (= U25audio) | 14,28 | 70,02 | 69,81 | 76,20 | 80,18 | 87,2 | 48,80 | 100 % | |
| 2 | B | 6 | U25audio | 14,06 | 71,15 | 71,03 | 78,96 | 82,76 | 93,1 | 48,40 | 100 % | |
| 3 | A | 7 | U25audio | 23,63 | 42,31 | 49,76 | 77,27 | 84,26 | **552,6** | 27,86 | 100 % | **morte e ospedale**: caricamento |
| 3 | A | 8 | U28resolve (= U25audio) | 15,15 | 65,99 | 65,73 | 74,43 | 81,18 | 89,7 | **42,00** | 100 % | altro luogo |
| 3 | A | 9 | U25audio | 15,77 | 63,40 | 63,63 | 68,99 | 72,11 | 77,4 | **42,50** | 100 % | altro luogo |

- Mixer 2,52-2,81 ms a blocco, 0 richieste senza dati in tutti i segmenti. Core (sistema incluso) avvii 1-2:
  0 93,8-95,2 %, 1 89,6-90,9 %, 2 89,5-90,7 %, 3 79,7-81,0 %. CPU per thread (avvio 1 / avvio 2, media): main 53,2 /
  53,7 %, RenderThread 38,4 / 38,9, renut render 48,5 / 49,6, mixer 51,6 / 49,8, RAGE Audio 37,0 / 34,3, task worker
  48,6 / 49,8 (somma di tre).
- **L'avvio 3 non è confrontabile**: nel segmento 7 il giocatore è morto (massimo 552 ms, frame di caricamento e menu,
  "23,6 fps"); nei segmenti 8-9 il gioco riparte dall'ospedale: GPU 42 contro 49,6 ms, RAGE Audio 21-28 % contro
  34-38 %, draw ~3.030 contro ~3.200. È un'altra scena: le sue cifre non dicono niente sulla build.
- **U28resolve non ha mai spento il resolve skip**: `banjo_renut_resolve_skip` è letto una volta all'avvio
  (`LatchTuning`, chiave `restart` nella tabella delle opzioni), e `ApplyPresetLive` salta le chiavi `restart` senza dirlo.
  Nei tre avvii la riga delle opzioni di ogni segmento U28resolve dice `banjo_renut_resolve_skip=true*`. I segmenti
  U28resolve sono quindi U25audio a tutti gli effetti (stessa forbice: 72,41 contro 72,39 ms nell'avvio 1).
- **Flickering alle ~3:25**: nei log tra 3:20 e 3:35 dal lancio c'è solo la fine del segmento 1 e il layout dei
  thread riapplicato con gli stessi valori; nessuna opzione del renderer cambia. Il calo del flickering di insegne e
  finestre non viene dalla prova (§14.4).

### 14.2 La LTO: non adottata [SW]

- Confronto possibile: solo l'avvio 1 (A) contro l'avvio 2 (B), tre segmenti ciascuno (i segmenti U28resolve sono
  U25audio): A 73,30 ms medi, B 70,83: **−3,4 %**; p95 A 77,9-81,8, B 76,2-79,0 (non peggiore); audio 100 % in entrambe.
  Per posizione nell'avvio: −1,5 %, −3,3 %, −5,3 %.
- Criterio fissato in U28: −5 % contro la media dei due avvii A, audio 100 %, p95 non peggiore, nessuna differenza
  visiva. **Non raggiunto**: −3,4 % contro un solo A, la parentesi A-B-A è rotta (avvio 3 in un altro luogo), la
  deriva dentro un avvio (+2,7 ms in A) è della stessa grandezza. La percezione dell'utente (B "peggiore") non è
  confermata dai numeri, che danno B leggermente più veloce: non decide nessuna delle due.
- Decisione: **-O3 resta il riferimento**; la LTO resta un flavour (`build_switch.bat lto`) e non entra nella prova
  U29. Il PGO non si fa finché una base LTO non vince sulla console.
- Perché la LTO dà poco qui [codice]: ~99 % del codice è il gioco generato, 159 unità di traduzione grandi;
  `post_codegen.py` (`inline_leaves`) copia già le foglie piccole nei file che le chiamano (21.252 chiamate tra file
  vanno a 8.293 copie inline), cioè il guadagno tipico della LTO (inlining tra file) è già preso; le 502 partizioni
  LTRANS limitano l'inlining tra partizioni per il resto. È un limite di architettura, non una configurazione
  sbagliata: la LTO c'era davvero (+5,3 % di dimensione, `Deko3DInvalidateZcull` inlinata, `.lto_priv`).
- `bench_compare.py` [verificato]: l'esclusione dei contatori CPU per i segmenti interrotti (U28) **non** è scattata su
  nessun segmento U28 (nessuno ha tempo reale > 1,15 × i frame): nessuna distorsione da lì. La distorsione c'era
  altrove: la tabella "per build" raggruppava per stringa di build, quindi i due avvii A finivano in una media sola,
  segmento della morte compreso. Corretto (§14.6).

### 14.3 Il forwarder con lo stesso nome [risolto nel packaging; verificato sul NACP, non su una console]

- Causa [codice]: `CMakeLists.txt` passava sempre `NAME "Theft4 Ultimate"` a `nacptool --create`; la versione
  (`0.7.0-u28` / `0.7.0-u28lto`) era l'unica differenza. hbmenu mostra la versione, ma un forwarder (e la Home) prende
  il **titolo** del NACP nella lingua della console: per entrambe "Theft4 Ultimate".
- Ora: `THEFT4_NRO_NAME` (CMake) per build; `build_switch.bat` lo prende da `THEFT4_NRO_NAME` o, con un'etichetta, da
  "Theft4-NX <etichetta>". `package_switch.py` legge **tutte e 16** le voci di lingua del NACP e fallisce se: il nome
  non comincia con "Theft4", le lingue non hanno tutte lo stesso nome, il nome differisce da quello chiesto alla build
  (NRO vecchia), una build etichettata ha il nome semplice. `assemble_u29.py` fallisce se le due NRO hanno lo stesso
  nome o la stessa versione. U29: A **"Theft4-NX U29 - O3"** (`0.7.0-u29o3`, file `theft4-ultimate-u29-o3.nro`), B
  **"Theft4-NX U29 - Diet"** (`0.7.0-u29diet`, `theft4-ultimate-u29-diet.nro`). Nessuna LTO in U29, quindi nessuna
  "Theft4-NX U29 - LTO". Gli altri campi (autore "Theft4-NX", cartella `sdmc:/switch/theft4-ultimate/`, ID dei
  salvataggi) non cambiano: il gioco non legge il nome del NACP.
- Non verificato: un forwarder generato sulla console (non ho lo strumento qui). Il LEGGIMI chiede di rifare i
  forwarder e, se lo strumento chiede un Title ID, di usarne due.

### 14.4 Flickering: ipotesi e prova [analisi; prova facoltativa nel pacchetto]

- Dati [SW, note dell'utente]: in tutti e tre gli avvii U28, dopo ~3:25 insegne e finestre smettono di flickerare;
  restano luci intermittenti e rumore. Anche nell'avvio 3, dove a ~3:00 la scena era cambiata (ospedale). In U26 il
  calo era a ~5:00.
- Nessuna opzione del renderer cambia a quell'ora (§14.1); le chiavi `banjo_renut_resolve_skip` e
  `gta4_renut_clamp_7e3_skip_additive` sono le stesse dall'avvio. Lettura più probabile: le luci emissive notturne
  (finestre, insegne) si spengono con l'ora del giorno del gioco; il difetto sta nel modo in cui si disegnano
  luci ed emissivi, e quando si spengono non si vede più. Le luci che restano intermittenti sono dello stesso tipo.
- **Ipotesi circoscritta** (una, da confermare o smentire): `banjo_deko3d_copy_run_barriers` (porta 161, attiva da
  noi). La base l'ha spenta di default (porta 250, 2026-11-21) dopo che sulla console di Blur produceva ghosting,
  frange di colore e **grana** in 4 corse su 4, e niente in 3 su 3 senza. È l'unica differenza nota tra la nostra
  configurazione e quella della base che abbia una prova di artefatti visivi su deko3d; "rumore nell'immagine" e luci
  intermittenti sono compatibili con una copia di buffer letta prima che finisca (nessuna barriera tra copie
  consecutive). Seconda candidata, solo se la prima non cambia niente: `banjo_renut_resolve_skip` (mai provata davvero).
- **Prova** (facoltativa, ~4 minuti ciascuna, `out/console-runs/u29/FLICKER-1`, `FLICKER-2`): NRO A, un avvio con
  `banjo_deko3d_copy_run_barriers = false` dall'avvio, poi (se serve) uno con `banjo_renut_resolve_skip = false`; una
  chiave sola per avvio, letta all'avvio; l'utente guarda 2:40-3:25 (il tratto in cui il flickering si vede di più);
  un segmento del piano dà il costo GPU. Esiti: meno flickering/rumore con la prima → la chiave va spenta di
  default (come la base); nessuna differenza → si passa alla seconda; nessuna delle due → il problema è altrove
  (vertex shader che leggono la depth, hand-over della depth: le prossime, una per volta).
- Port 263 (`sasrt_gpu_seed_cpu_direct` spento dalla base per esplosioni di vertici in banjo-nx): da noi 0 usi nel
  log U28 (GTA IV non ha memexport con semi in questa strada): non è un candidato.

### 14.5 La dieta dei registri: l'intervento U29 [implementato; statico e PC: verificato; Switch: da misurare]

Perché questa leva: il frame è limitato dalla somma della CPU (§13.3); il main è piatto (prima funzione 4,2 %); la
LTO non ha trovato margine perché l'inlining tra file era già fatto. Restava il costo che ogni funzione generata paga
per il modo in cui il codice C++ è scritto: due chiavi del generatore che la base usa in tutti i port con la
"dieta" (Katamari, Blur, Mass Effect) e che GTA IV aveva lasciato spente in attesa delle verifiche.

- `non_argument_as_local`: r0, r2, r11, r12, f0, v32-v63 come variabili C++ locali invece che campi di `ctx`
  (memoria, perché `ctx` esce verso ogni chiamata: ogni scrittura è una store, ogni lettura dopo una chiamata una load).
- `elide_lr_stores`: niente `ctx.lr = <indirizzo di ritorno>` prima di ogni chiamata.
- Verifiche [codice + statico], sull'uscita grezza del generatore (le passate di `post_codegen` cambiano la grafia dei
  registri, gli strumenti sono scritti per l'uscita grezza):
  - senza l'opzione (`out/u29/gen_raw`): `tools/non_argument_audit.py`: ENTRY 342 (gli helper di salvataggio, tenuti
    per nome dal generatore, e 124 funzioni che leggono r11/r12/r0/f0 del chiamante: pezzi divisi, funclet MSVC),
    RET 2 (r11 da `sub_8299A290`, `sub_8299E918`), HANDOVER 0 → `tools/diet_keep_list.py`: **128 funzioni** tengono
    quei registri in `ctx` (`app/config/register_diet.toml`);
  - con l'opzione (`out/u29/gen_diet_raw`): 34.049 funzioni li localizzano, HANDOVER 0; `read_before_write.py
    --volatile` 0; il rapporto dei non volatili identico a prima (le stesse 3 righe note);
  - sul codice finale (`app/generated`, dopo `post_codegen`): `read_before_write.py --volatile` 0;
    `non_argument_audit.py --with-option` dà invece migliaia di "HANDOVER": controllato a campione (`sub_82120FB8`: tiene
    r12 locale e lo scrive da `ctx.lr` prima di leggerlo), è la grafia delle passate che lo strumento non conosce;
  - lettori host di `ctx.lr` (grep di `app/src`, `sdk/src`): log, campionatore di stack, watchdog, il chiamante nel
    censimento delle attese (diagnostica: con la dieta nomina un chiamante vecchio), nativi che lo salvano dove lo
    salva l'originale; l'unico hook che lo confronta (`townsfolk.cpp`, di Banjo) non è compilato per GTA IV. Lettori
    host di r11/f0 (`gta4_job_poll.cpp`, `banjo_xaudio_native.cpp`): li scrivono prima di leggerli.
- Codice generato [statico]: `ctx.lr =` 164.863 → 2 dopo `post_codegen` (14.960 nell'uscita grezza), `ctx.r11`
  779.799 → 9.870, `ctx.r12` 82.336 → ~5.000, `ctx.f0` 115.559 → 26.
- I tre nativi audio generati (`gen_{biquad,reverb,limiter}_native.py`) cercavano `l_r11` / `ll_f0` nella copia; con la
  dieta r11 e f0 sono locali della copia (`r11`, `f0`). Gli script riconoscono ora le due forme e controllano che il
  registro abbia lo stesso ruolo (letto come base delle tabelle, mai scritto nel ciclo; il picco del limiter letto
  come `f0` dopo `loc_828C5CC0`); sulla copia senza dieta danno lo stesso file di prima (verificato), sulla copia con
  la dieta lo stesso numero di slot portati in locale (biquad 144 letture, 64 scritture).
- Riproducibilità [verificato]: due esecuzioni indipendenti di codegen + `post_codegen` con la dieta (la mia e quella
  rilanciata dalla build PC) danno gli stessi 921 file (differiscono solo i 4 stamp). La rigenerazione **senza** dieta
  dallo stesso commit invece **non** ridà l'albero U28: 686 righe diverse su 48 file `.cpp` (annotazioni
  `REX_R1_KEEP` / `REX_R1_ASSUMED`, una copia inline) e una copia hot in più (`n_8274EEB0`), il limiter senza
  `REX_VSEL`: l'albero U28 era stato prodotto da versioni precedenti degli strumenti, con passate rifatte il 19 e il 21/11.
  Per questo la NRO A di U29 non è la U28: è ricompilata dalla rigenerazione di questo commit senza dieta (A e B
  differiscono solo per le due chiavi). La prima A, dall'albero U28, è tenuta in `out/console-runs/u29o3-base-u28tree`.
- Test PC [PC, `out/u29/pc-test`]: build clang-cl con la dieta; avvio 1 (piano di due segmenti da 20 s) 110 s,
  avvio 2 con `banjo_cpu_verify`, `gta4_hand_limiter_verify`, `gta4_hand_rage_slots_verify`, `gta4_anx_voice_verify`
  150 s: nessun crash, nessun errore; nell'avvio di verifica 0 differenze (mirror di r1 su 506 milioni di chiamate, 0
  write-back del LR dimostrati ridondanti, stack forward 935.768 controlli, 48,9 milioni di chiamate di copie hot
  confrontate con l'originale). Nell'avvio 1 il confronto delle copie sul PC ha spento tre copie audio
  (`828C7848`, `828C2D28`, `828C6740`) per differenze di registri d'uscita: **le stesse** comparivano nel PC di U28
  senza dieta (`out` PC del 23/11 10:09: `sub_828C6740 r4 copy=0xdc2faf24 original=0x7031fb80`, valori identici),
  quindi non vengono dalla dieta. Il PC non dà tempi per la console: le sue cifre non sono usate.
- **Previsione [statico + stima]** (`diet_weight.py` sui due profili U26 della console con lo stack sampler, 37
  intervalli ciascuno, ELF A e B di U29): codice delle funzioni campionate, B/A pesato con i campioni:

  | thread (% di un core in U26) | B/A, profilo tappa 1 | B/A, tappa 2 |
  |---|---|---|
  | main (54) | 0,929 | 0,927 |
  | task worker (49, somma) | 0,916 | 0,922 |
  | anim worker (15) | 0,947 | 0,955 |
  | RenderThread del gioco (41) | 0,961 | 0,960 |
  | mixer (54) | 0,970 | 0,971 |
  | RAGE Audio (41) | 0,966 | 0,962 |
  | renut render (52, codice host) | 1,000 | 1,000 |
  | pesato sulla CPU | **0,958** | **0,958** |

  `.text` dell'ELF 65.802.847 → 62.372.479 byte (−5,2 %), NRO −4,9 %. Rapporti fuori da 0,5-1,5 (simboli diversi
  nelle due build) esclusi; 86-100 % dei campioni confrontati per thread. Dimensione ≠ tempo: le store e load
  tolte sono nei cammini caldi (in Mass Effect −4,8 % di istruzioni e −15 % di store per `non_argument_as_local`), quindi
  il tempo dovrebbe scendere almeno quanto la dimensione [stima].
  Dal profilo al frame [stima, modello "somma della CPU" di §13.3]: CPU tolta ai thread di frame ≈ main 3,8 + task
  3,9 + anim 0,7 + RenderThread 1,6 = 10 punti di un core su ~204 (−4,9 %), più ~3 punti liberati dall'audio sui
  core 0-2. **Previsione: ms/frame −4 % ... −7 %** (U28 avvio 2: 70,8 → 66-68 ms, 14,1 → 14,7-15,2 fps); oltre il −7 %
  solo se le istruzioni scendono più della dimensione, come in Mass Effect (main −10 %).
  **Criterio per adottarla** (la dieta è esatta: nessun comportamento cambia, quindi la soglia è la misura, non il
  rischio): B almeno **−4 %** di ms/frame contro la media dei due avvii A dello stesso segmento, p95 e p99 non
  peggiori, audio 100 %, nessuna differenza visiva o crash. Tra 0 e −4 %: inconcludente, resta A; peggio di A:
  respinta, e si cerca perché (lo strumento è `bench_compare.py`, con le sezioni per avvio).

### 14.6 Altro implementato in U29 [PC: provato]

- `bench_compare.py`: una sezione per **avvio** (righe consecutive della stessa build), non per stringa di build; un
  segmento con un frame massimo oltre 3 volte il suo p99 (caricamento, morte, cambio di scena) è escluso da medie e
  coppie e nominato; un avvio con la GPU a più dell'8 % dal primo è segnalato come un altro luogo (WARN).
  `selftest_bench_compare.py` (in `run_all.py`, `bench_selftest`) lo prova su un CSV sintetico con la forma di U28.
- `ApplyPresetLive` avvisa (`[bench] preset ...: <chiave> = <valore> needs a restart ...: not applied`) quando un preset
  chiede un altro valore a una chiave letta all'avvio, invece di saltarla in silenzio.
- `build_switch.bat diet` (cartella `app/out/switch-diet`) per la B; `package_switch.py` conosce il flavour.
- Strumento [statico] `tools/ultimate/run_analysis/diet_weight.py`: dimensione di ogni funzione campionata in due ELF,
  pesata con i campioni di un profilo della console.
- Errori miei durante U29, corretti: (1) una generazione in una cartella a parte riscrive comunque
  `app/generated/rexglue.cmake`; la prima build A compilava il codice grezzo e si è fermata (ripristinato, la copia
  sbagliata in `out/u29/rexglue.cmake.pointing-to-gen_diet_raw`); (2) `regenerate.ps1` svuota `ultimate/out/regen`
  prima di partire: i log della rigenerazione del 18/11 sono andati persi (i successivi sono in
  `out/u29/regen-logs-nodiet-check` e `ultimate/out/regen`); (3) la build PC lanciata insieme alla B ha rigenerato
  `app/generated` mentre la B compilava; la B è stata rifatta da zero in una cartella nuova (la vecchia in
  `app/out/switch-diet-try-stale-pch`).

### 14.7 Pacchetto e prova U29

- Commit: `06fae4e` (nome NACP per build, `bench_compare` per avvio, avviso chiavi da riavvio), `525bc87` (la dieta,
  `config/register_diet.toml`), più il commit di questa documentazione con gli script dei nativi adattati. Le due
  build portano lo stamp `525bc87094f1-dirty`: la A con l'include della dieta tolto da `renut_config.toml` (l'unica
  differenza dal commit, voluta: A = la rigenerazione di questo commit senza dieta), la B con le modifiche a
  `gen_{biquad,reverb,limiter}_native.py` non ancora nel commit mentre compilava (committate subito dopo; sulla copia
  senza dieta danno gli stessi file).
- NRO A `525bc87094f1-dirty+u29o3`, "Theft4-NX U29 - O3", `0.7.0-u29o3`: **69.814.469 byte**, SHA-256
  `2cd1ccaf7bd86a05cf58fcb470042f658b4609cd87e69d0b500ef7fc75a586a2`. NRO B `525bc87094f1-dirty+u29diet`,
  "Theft4-NX U29 - Diet", `0.7.0-u29diet`: **66.382.021 byte**, SHA-256
  `3cedbd4fb1dad500fb8b52711bad89fd876e6c6e334127a85205b6c685e25431`. Manifesti `ultimate-manifests/switch-u29o3.json`,
  `switch-u29diet.json`, `gen-u29-diet.json` (generazione con la dieta); la prima A dall'albero U28
  (`06fae4e28303+u29o3`, 69.978.309 byte, `3c6f98bf…`) in `switch-u29o3-u28tree.json`, non nella prova.
- Pacchetto `out/console-runs/u29` (script `tools/ultimate/run_packages/u29/`): `COPY_TO_SD` (le due NRO con nomi di
  file diversi, `gta4.toml` della prova), `GIOCARE`, `FLICKER-1` (copy-run barriers spente), `FLICKER-2` (resolve skip
  spento), `elf-A`, `elf-B`, `LEGGIMI-U29.txt`, `SHA256SUMS.txt`, `package.json`. Clock standard, nessun overclock.
- Prova (~13 minuti): tre avvii A, B, A; da 2:30 fermi nella strada di riferimento; piano U25audio × 2, 45 s ciascuno
  da 150 s; nessuno strumento acceso; la sospensione automatica è bloccata durante il piano; morire o cambiare zona
  invalida l'avvio (va rifatto). Facoltativo: F1 e F2 (~4 minuti ciascuna, §14.4).

### 14.8 Tabella di consegna (strada di riferimento, 720p, clock standard)

| run | fps | ms/frame | p95 | p99 | CPU main / core 0-2 | audio | regressioni |
|---|---|---|---|---|---|---|---|
| U24 (CPU+audio) [SW] | 13,46 / 14,13 | 70,8 / 74,3 (da fps) | — | — | core 0-2 92-96 % | 100 % | — |
| U26 (U25audio, `warn`) [SW] | 13,43 / 13,85 | 72,2 / 74,5 | 77,8-83,0 | — | — | 100 % | — |
| U27 U25audio [SW] | 14,47-15,41 | 64,9-69,1 | 72,1-75,6 | 76,1-79,9 | 56,2-57,3 % / 89-95 % | 100 % | — |
| U28 A -O3, avvio 1 [SW] | 13,31-13,81 | 72,39-75,11 (73,30) | 77,9-81,8 | 82,2-85,2 | 52,9-53,4 % / 89,9-95,2 % | 100 % | — |
| U28 B LTO, avvio 2 [SW] | 14,02-14,28 | 70,02-71,33 (70,83, −3,4 %) | 76,2-79,0 | 80,2-82,8 | 53,2-54,5 % / 89,5-94,6 % | 100 % | nessuna misurata |
| U28 A, avvio 3 [SW] | (15,2-15,8) | (63,4-66,0) | | | | 100 % | altro luogo: escluso |
| U29 B dieta | da misurare | previsione −4 ... −7 % [stima] | | | | | |

Le sessioni sono diverse: valgono solo i confronti dentro una sessione. Nessun dato PC in questa tabella.

## 15. U30 (2026-11-24): U29 letta (la dieta adottata), il limite dei 33 ms, i port 250-254, 204 copie native in più

Legenda come in §12 e §14: **[SW]**, **[SW+diag]**, **[PC]**, **[statico]**, **[stima]**, **[codice]**.

### 15.1 La prova U29 sulla console [SW, `out/console-runs/u29`, letta per intero]

Ordine reale degli avvii (dai log, non dal LEGGIMI): `renut_004` A, `renut_005` B, `renut_006` A; poi le due prove del
flickering (`FLICKER-1`, `FLICKER-2`, NRO A). I log U28 (`renut_001-003`, segmenti 1-9) erano ancora sulla SD.

| avvio | NRO | seg | fps | ms/frame | p50 | p95 | p99 | GPU ms | audio | note |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A `+u29o3` | — | — | — | — | — | — | — | — | **crash a 56 s** (uscita di casa), nessun segmento |
| 2 | B `+u29diet` | 10 | 14,68 | 68,12 | 68,10 | 72,98 | 75,88 | 49,98 | 100 % | |
| 2 | B | 11 | 14,29 | 70,00 | 69,64 | 77,47 | 81,72 | 50,11 | 100 % | |
| 3 | A | 12 | 13,71 | 72,94 | 72,92 | 78,44 | 80,60 | 49,74 | 100 % | |
| 3 | A | 13 | 13,84 | 72,26 | 72,08 | 77,89 | 81,25 | 49,66 | 100 % | |
| F1 | A, copy-run barriers off (dal toml) | 1 | 13,86 | 72,17 | 72,10 | 78,26 | 81,78 | 48,88 | 100 % | non verificabile dal log (§15.5) |
| F2 | A, resolve skip off | 1 | 13,40 | 74,64 | 74,58 | 80,59 | 84,31 | 50,49 | 100 % | |

- **La dieta dei registri: −4,9 %** (B 69,06 ms contro A 72,60, lo stesso segmento dei due avvii), p95 72,98-77,47
  contro 77,89-78,44 (non peggiore), p99 75,88-81,72 contro 80,60-81,25, audio 100 % in entrambe, nessun crash di B.
  CPU per frame [SW]: main 38,9 → **36,9 ms** (−5,1 %), task worker 34,9 → 32,7 (−6,3 %), RenderThread del gioco
  29,0 → 27,6 (−4,8 %), RAGE Audio 36,8 → 34,0 % di un core (−7,6 %), renut render (codice host) invariato
  (50,7-52,3 %). È la previsione statica di U29 (−4 ... −7 %; main −7,2 % di codice) confermata thread per thread.
  Limite: un solo avvio A valido (il primo è crollato), e B veniva prima di A: la deriva tra avvii (U28: ±2-3 ms)
  è della stessa grandezza. **Decisione: la dieta resta il default** (è esatta e la misura va nel verso previsto);
  −4,9 % sono 0,7 fps, non percepibili a occhio: la nota dell'utente è coerente con i numeri.
- Configurazione verificata nei log: B `525bc87094f1-dirty+u29diet (diet)`, A `+u29o3 (everyday)`; i 29 tasti live
  uguali nei due; il codice generato della B è quello analizzato (stessa generazione, `gen-u29-diet.json`, 921 file
  identici in due esecuzioni).

### 15.2 Il crash della prima A [SW: `rex_crash.log`; codice]

- `std::terminate: std::bad_alloc` nel thread del decoder XMA: `XmaDecoder::WorkerThreadMain` → `XmaContext::Work` →
  `Decode` → `DecodeFrame` → `operator new[]` (ELF della A, `addr2line`). L'unico `new[]` di quel percorso è il nodo
  della cache dei frame XMA (`AddNode`, `banjo_xma_frame_cache`), al massimo 24 MB (`banjo_xma_frame_cache_mb`).
- Non dipende dalla dieta (la A non ce l'ha), né dal codice ricompilato (codice host dell'SDK). Quattro secondi prima
  il log diceva "heap 1496 MB free" (deko3d), mentre il gioco caricava l'esterno (`anim.img`, blocchi deko3d da 205 a
  379 MB in 4 s). Perché l'allocatore abbia rifiutato un blocco ≤ 24 MB con quella memoria libera **non è dimostrato**
  (un picco transitorio di un altro thread o un limite dell'allocatore). Gli altri cinque avvii U28-U29 hanno
  attraversato la stessa uscita senza errori.
- Correzione U30: la cache è facoltativa, quindi un'allocazione rifiutata non deve chiudere il gioco: `new
  (std::nothrow)`, il frame non viene messo in cache (si decodifica come senza la cache), e una riga
  `XMA frame cache: N bytes refused by the allocator (...)` dice quanto si chiedeva e quanto era in cache (al massimo 8
  righe). Se la memoria manca davvero, il prossimo errore avrà un nome invece di un `terminate`.

### 15.3 Che cosa impedisce oggi un frame in 33,3 ms [SW: U29 B; SW+diag: censimento U26-U27; codice]

Tre stadi del frame superano ciascuno, da soli, 33,3 ms:

1. **La GPU: 50,0 ms di lavoro a frame** (timestamp, U29 B). Anche con la CPU infinitamente veloce il gioco non supera
   ~20 fps a 720p così com'è. Per 30 fps la GPU deve perdere un terzo del suo lavoro.
2. **Il main thread: 36,9 ms di CPU propria a frame**, più le attese sui suoi worker (join delle animazioni e dei
   task: 13,5-18 ms a frame nel censimento U26-U27) e il tempo pronto senza core (~6 ms). È il percorso critico
   (§12.2: il RenderThread aspetta il main, mai il contrario).
3. **renut render (la traduzione dei comandi in deko3d, codice host): 36,1 ms di CPU a frame** sul core 1, a priorità
   0x2C (sopra il main). È in pipeline col main, ma un frame non può uscire più spesso di quanto questo thread lo
   traduca.

Il RenderThread del gioco (27,6 ms) e l'audio (mixer 50 %, RAGE 34 % di un core, a tempo, non a frame) stanno sotto i
33 ms ma occupano i core che servono agli altri: i core 0-2 sono al 90-94 % [SW]. Il frame (69 ms) è quindi
`CPU del main (37) + attese sui worker e sui core (~32)`, con la GPU (50) appena sotto: il primo traguardo
realistico è **~20 fps (50 ms)**, dove la GPU diventa il limite; i 30 fps chiedono −34 % alla GPU e −40 % al main.

| thread / core | lavoro | ms a frame | % di un core | attesa | sul percorso critico | leva U30 |
|---|---|---:|---:|---|---|---|
| main (0-2, 0x3A) | update del gioco, piatto | 36,9 [SW] | 53,5 [SW] | 13,5-18 ms sui worker [SW+diag] | **sì** | 204 copie native (27,8 % dei suoi campioni) |
| task worker × 3 (0-3) | job, GJK `8294E390` | 32,7 (somma) [SW] | 47,3 [SW] | inattivi ~76 % [SW+diag] | sì, tramite i join del main | copie native (16,2 % dei campioni) |
| anim worker × 3 (0-3) | crmtScheduler | ~9 [SW] | 13,7 [SW] | inattivi ~85 % | sì, tramite il join | — |
| RenderThread (0-2, 0x3A) | cattura dei draw | 27,6 [SW] | 40,0 [SW] | 36,7 ms sul main [SW+diag] | no (aspetta il main) | copie (4,7 %) |
| renut render (core 1, 0x2C) | traduzione in deko3d | 36,1 [SW] | 52,3 [SW] | — | stadio in pipeline, ~36 ms | **fase dei comandi sul core 3** (port 251) |
| GPU | 3.200 draw | 50,0 [SW] | — | — | tetto ~20 fps | nessuna in U30 |
| mixer (0-2, 0x2D) | XAudio | a tempo | 50,0 [SW] | — | no, ma ruba core 0-2 | — |
| RAGE Audio (pref. 3) | motore audio | a tempo | 34,0 [SW] | — | no | — |
| core 3 | sistema + RAGE + helper | — | 80,7 busy [SW] | ~19 % libero | — | riceve la fase dei comandi |

### 15.4 Le porte della base: che cosa c'era e che cosa entra [codice]

- **Correzione di U29**: i port 242-249 (`478e99ed`) erano già integrati dal 21/11 (§10.6); il rapporto U29 per
  Chansey e la mia analisi li davano per mancanti. Il merge a tre vie di U30 lo conferma: nessuna differenza nei file
  che toccano solo loro.
- **Port 250** (`3f93050d`): `banjo_deko3d_copy_run_barriers` spento di default (Blur: ghosting e frange con la
  chiave accesa). Entra: U29 F1 non ha mostrato peggioramenti spegnendolo; ora il log dice il valore (§15.5).
- **Port 251-254** (`83b7e242`): la fase dei comandi deko3d su un thread del core 3 (`banjo_deko3d_command_stage`,
  priorità 0x2E, solo in modo a 4 core: GTA IV gira con la maschera 0xF), il thread che scalda la cache delle
  copie (`banjo_renut_warm_helper`), l'invio dalla fase (`banjo_deko3d_stage_submit`, `kick_submit` spento su Switch),
  `uam` sul core 2 nella base (254), la variante generica per pipeline nello strumento offline (253). Merge a tre vie
  file per file (`git merge-file`, ours = il nostro albero, base = il file prima del port, theirs = dopo): 18 file,
  1.830 righe; 3 conflitti risolti:
  - `banjo_renut_tuning.cpp`: tenuta la nostra condizione dei conteggi per draw (spenti anche a `warn`, U26);
  - `tools/deko3d_variant_cache.py`: tenuta la nostra variante generica sempre (U8), che copre la `--generic` del port;
  - `render/draw.cpp`: il port tiene in cache le risposte di specializzazione (`SpecKeep`) senza lo stato di blend;
    GTA IV passa anche il blend (`f.rs[0-3]`) a `SasrtSpecWordsOf` (la nostra modifica): con la cache del port un
    cambio di solo blend avrebbe riusato parole sbagliate. Le parole di blend entrano nella chiave e nelle due chiamate
    (`sk.blend`), così la cache è esatta anche per GTA IV.
- Il core 3 è davvero libero? [SW U29]: 80,7 % occupato (sistema compreso), RAGE Audio (0x3B, preferisce il 3) ~34 %,
  AudioUpd, streamer, path, log, `uam`, thread di Renut. La fase a 0x2E passa davanti a RAGE Audio sul core 3; RAGE
  ha la maschera 0xF e può andare sui core 0-2. Non spostato `uam` (resta sul core 3 come nel nostro layout misurato):
  se la fase lo affama, il log delle compilazioni (`uam: compile`, `BLOCKING`) lo mostrerà. Effetto atteso [stima]: il
  lavoro di plume/libdeko3d (una parte dei 36 ms di renut render) esce dal core 1, dove a 0x2C toglie tempo al main e ai
  worker.
- Port 255-263: 255 risoluzione dinamica per modo (GTA IV a 720p fissi: non serve), 256-260 handoff di sasrt-nx (da
  leggere: non in U30), 261 (parole di depth dell'alias), 262 (boost GPU in portatile con i clock a 0: i nostri clock
  si leggono), 263 (`sasrt_gpu_seed_cpu_direct`: 0 usi in GTA IV). Nessuno in U30.

### 15.5 Flickering [SW: log U29; analisi]

- **Il salto delle resolve è escluso con i dati**: `resolves of an unchanged source not done again
  (banjo_renut_resolve_skip): 0 colour, 0 depth` in ogni rapporto di ogni avvio U28 e U29 (27-32 rapporti per avvio,
  casa e strada, chiave accesa). Non salta mai niente in GTA IV: spegnerlo non può cambiare l'immagine. I "bicchieri
  migliori in casa" di F2 non vengono da lì.
- `banjo_deko3d_copy_run_barriers` (F1): nessun log ne riportava il valore. Spento di default da U30 (port 250) e
  ora scritto all'avvio (`[deko3d] barriers: ... copy runs without barriers false ...`).
- Ipotesi successiva, una: il **depth hand-over** (`banjo_deko3d_depth_handover`): ~135 resolve di profondità per 10 s
  in strada non vengono disegnate e i passaggi dopo campionano l'immagine del target di profondità finché il target
  non viene riusato. È l'unica scorciatoia attiva in ogni frame che cambia ciò che leggono gli effetti colpiti (ombre,
  luci, vetri, insegne: tutti leggono la profondità). Prova facoltativa U30 (`FLICKER`, NRO B, una chiave, ~4 minuti).
  Se non cambia niente, le prossime (una per volta): la lettura della profondità nei vertex shader (barriera già
  attiva: `banjo_deko3d_vertex_texture_barrier`), `banjo_gpu_depth_words_view`.
- L'ora del giorno: il calo dopo ~3:25 non coincide con nessun cambio di chiave in U28 né in U29; resta la lettura
  di §14.4 (le luci emissive si spengono).

### 15.6 Copie native del main thread [implementato; PC: guard; statico; Switch: da misurare]

- Il main è il percorso critico e il suo codice è piatto: nei tre profili U26 con lo stack sampler [SW+diag] il **62,5 %
  dei suoi campioni era codice generato semplice** e solo il 33,6 % in copie native (contro il 74 % dei task worker e
  l'81 % di RAGE Audio). Una copia (`tools/localize_native.py`) tiene in variabili locali anche i registri degli
  argomenti (r3-r10, f1-f13, v0-v13), che la dieta lascia in `ctx`, e porta dentro le funzioni piccole che chiama
  (inlining, niente passaggio dei registri a ogni chiamata).
- `tools/switch_hot_bulk.py --merge --min-samples 2` sui tre profili U26: 204 candidate (27,8 % dei campioni del main).
  **Errore mio, trovato dal guard del PC**: il merge aveva rimesso 16 funzioni che la lista escludeva a mano (U10-U18:
  NaN diversi in una lane vettoriale, o mai eseguite sul PC), perché l'esclusione era scritta solo in commenti; il
  guard del PC le ha trovate di nuovo diverse (con altre 2 nuove: `822EBF68`, `827F66A8`). Rimedio: un avvio PC con il
  guard e `banjo_hot_bulk_lines` (180 s): tenute le **146** raggiunte senza differenze; escluse con righe `# out:`
  (che lo strumento rispetta) le 16 di prima, le 2 nuove e le 40 mai raggiunte sul PC (non verificabili). Un nuovo
  `--merge` ora aggiunge 0 funzioni.
- Copertura delle 146 [SW+diag, profili U26]: main **16,4 %** dei campioni, RenderThread 4,4 %, task worker 1,7 %,
  RAGE Audio 1,8 %. Le prime del main tra quelle tenute: `822275F0` 0,54 %, `823FDFD8` 0,46 %, `8284F830` 0,46 %,
  `823F83B8`, `82437110`, `82394818`, `82297DB0`, `827EE478` 0,31 % ciascuna: il main resta piatto, il guadagno è nella somma.
- Statico [statico, `diet_weight.py`, U29 B contro U30]: la dimensione del codice delle funzioni campionate resta
  ~uguale (main B/A 1,006-1,010, renut render 1,035-1,039 per il codice dei port 251-254; `.text` 62,4 → 63,7 MB): una
  copia porta dentro le funzioni che chiama, quindi la dimensione non misura ciò che toglie (i passaggi dei registri e
  le chiamate). **Per le copie non c'è una previsione statica affidabile**: si vede solo sulla console.
- Fase dei comandi [stima, profili U26]: plume e libdeko3d sono il 21,3 % dei campioni di renut render, ~7,7 ms di CPU
  a frame che girano oggi sul core 1 a 0x2C (sopra il main) e passano sul core 3. Con il modello "somma della CPU"
  (§13.3) sono ~11 punti di un core liberati sui core 0-2, se il core 3 li assorbe senza spingere RAGE Audio sui core
  0-2.
- **Previsione U30 contro U29 B [stima]: da 0 a −8 % di ms/frame** (fase dei comandi 0 ... −5 %, copie 0 ... −3 %),
  un intervallo largo perché nessuna delle due parti ha un indicatore statico. Criterio per adottarla: almeno −3 %
  contro la media dei due avvii A, p95 e p99 non peggiori, audio 100 %, nessun crash né differenza visiva. La CPU per
  thread dei segmenti dirà quale parte ha agito: la fase come calo di renut render e aumento del core 3, le copie come
  calo della CPU del main a frame.

### 15.7 Prove e test [PC; statico]

- `tools/regress/run_all.py`: PASS 8, WARN 1 (`config_check`, i 4 default cambiati dai port, rivisti), poi lo snapshot dei default aggiornato: `config_check` PASS con 0 avvisi. `config_check`: PASS; `config_check diff --from f1fa641`: 4 default effettivi cambiati, tutti dei port: `banjo_deko3d_copy_run_barriers` false (250), `banjo_deko3d_kick_submit` false sulla Switch (251: invia la fase), `banjo_system_core_uam` false (254; il nostro layout tiene comunque `uam` sul core 3), `sasrt_gpu_handover_with_smaa` true sulla Switch (SMAA è spento in GTA IV); 9 chiavi nuove dei port;
  `sasrt_renut_depth_restore` effettivo `true`. `natives_reproducible`: i tre nativi audio = i loro generatori.
- Riproducibilità: la rigenerazione U30 rifatta in place dalla build PC (dopo una modifica all'SDK, che ricollega il
  generatore) dà gli stessi file (differiscono solo i 4 stamp).
- PC [PC, `out/u30/pc-test`, `pc-hotcount`]: lista finale, due avvii (piano 110 s; verifica dei nativi 150 s): nessun
  crash; nell'avvio di verifica **0 differenze** (mirror di r1 su 382 milioni di chiamate, 400 copie in massa raggiunte
  e tutte accese, 32,7 milioni di chiamate confrontate con l'originale); nell'avvio normale solo le tre copie audio
  note da U28 (`828C7848`, `828C2D28`, `828C6740`, gli stessi valori). La prima lista (204 copie) aveva dato 13
  copie nuove diverse: è stata corretta prima della build (§15.6). I tempi PC di U30 non valgono: la build Switch
  compilava in parallelo.
- Il PC non esegue il renderer deko3d: la fase dei comandi sul core 3 (port 251) è provata solo sulla console. È il
  default della base (banjo-nx, Katamari): il rischio è nostro (GTA IV, il nostro layout sul core 3).

### 15.8 Pacchetto e prova U30

- Commit U30: `37bf5bc` (codice: port 250-254, 146 copie, cache XMA, log delle barriere) e il commit di questa documentazione. La NRO B porta lo stamp `f1fa641b7ec5-dirty+u30`: compilata dall'albero di lavoro che il
  commit U30 contiene così com'è (nessun file in `ultimate/` o `tools/ultimate/` modificato dopo l'inizio della build).
- NRO A = la B di U29, invariata: "Theft4-NX U29 - Diet", `0.7.0-u29diet`, 66.382.021 byte,
  `3cedbd4fb1dad500fb8b52711bad89fd876e6c6e334127a85205b6c685e25431`. NRO B **"Theft4-NX U30"**, `0.7.0-u30`,
  **67.713.221 byte**, SHA-256 `b488feba904748e54470ee660e356113e2a2e5db014e67911a8db979b92b2b32`. Manifesti
  `ultimate-manifests/switch-u30.json`, `gen-u30.json`.
- Pacchetto `out/console-runs/u30` (`tools/ultimate/run_packages/u30/`): `COPY_TO_SD` (le due NRO, il `gta4.toml` della
  prova), `GIOCARE`, `FLICKER` (depth hand-over spento), `elf-A`, `elf-B`, `LEGGIMI-U30.txt`, `SHA256SUMS.txt`.
- Prova (~12 minuti): A, B, A; da 2:30 fermi nella strada di riferimento; U25audio × 2, 45 s ciascuno da 150 s; nessuno
  strumento acceso. Facoltativa: un avvio di B con il depth hand-over spento (~4 minuti).

## 16. U31 (2026-11-24): U30 letta, la fase dei comandi accesa davvero, i caricamenti non allineati fusi

Etichette come in §15: [SW] misura della console, [SW+diag] console con diagnostica, [PC] misura del PC, [stima],
[statico] lettura del codice o del binario.

### 16.1 U30 sulla console [SW: `out/console-runs/u30`, `bench_compare.py` per avvio]

Tre avvii A (U29 dieta), B (U30), A, due segmenti di 45 s ciascuno nella strada, più l'avvio facoltativo FLICKER (B,
depth hand-over spento). Nessun crash, audio 100 % in tutti i segmenti.

| avvio | NRO | fps | ms/frame | p95 | p99 | GPU ms | render ms | draw | core 0/1/2/3 % | main | T4 Render | renut render | worker (somma) | RAGE Audio |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---:|---:|---:|
| 1 | A | 14,72 | 67,94 | 73,50 | 77,36 | 49,44 | 35,02 | 3.051 | 94,7/90,6/89,9/80,9 | 53,9 | 38,9 | 50,8 | 50,0 | 33,9 |
| 2 | B | 14,32 | 69,83 | 75,62 | 78,77 | 49,63 | 37,59 | 3.209 | 94,3/91,1/90,6/81,5 | 53,4 | 41,0 | 53,5 | 47,6 | 34,4 |
| 3 | A | 14,43 | 69,32 | 74,55 | 79,14 | 49,83 | 35,55 | 3.078 | 94,8/91,1/89,9/81,1 | 53,6 | 38,2 | 50,6 | 50,4 | 35,5 |
| F | B, hand-over spento | 14,48 | 69,06 | — | — | 49,37 | 38,21 | 3.354 | — | 52,3 | 40,2 | 54,8 | 50,1 | — |

(thread in % di un core; worker = somma dei task worker.)

- **B contro la media dei due A: +1,7 % ms/frame (69,83 contro 68,63), p95 +1,6 ms, p99 +0,6 ms.** I due A differiscono
  tra loro di 1,38 ms (2,0 %): la differenza di B è dentro la precisione di due avvii. Non è un guadagno; non è
  una perdita dimostrata. Coerente con la nota dell'utente ("nessun miglioramento percepibile, forse peggio").
- **I draw:** B ha disegnato il 5 % di draw in più (3.153-3.354 nei suoi tre avvii, FLICKER compreso, contro
  3.027-3.125 degli A). È la scena, non il codice: la stessa NRO U29 O3 andava da 3.290 a 3.439 tra avvii. Per draw
  il render è identico: renut render 16,65 / 16,44 (A) contro 16,67 / 16,34 (B, FLICKER) millesimi di core per draw,
  T4 Render 12,73 / 12,39 contro 12,78 / 11,99. L'aumento di render thread e renut render di B (+2,5 e +2,8 punti di
  core) è spiegato dai draw.
- **A. Port 251-254 e il core 3: la fase dei comandi non è mai partita.** `renut_002.log` (B): `system core: process
  cores 0xF, system core -1 (banjo_system_core 0; game threads on 0x7)`, e nessuna riga `deko3d command stage`;
  nell'elenco dei thread non c'è un thread della fase. La porta la accende solo con il "system core" della base
  (`RexSwitchSystemCore() >= 0`); GTA IV gira con `banjo_system_core = 0` perché il core 3 lo assegna il suo layout
  (`t4_core_*`). In U30 quindi: lavoro trasferito 0, risparmio del render thread 0, costo sul core 3 0 (core 3 81,5 %
  contro 80,9-81,1 %). L'affermazione di U30 "la fase dei comandi sul core 3" era sbagliata: corretta qui e nel
  rapporto per Chansey. Gli altri effetti delle porte erano attivi: `kick_submit` spento (kickoff 73 → 29 al
  secondo, libnx 4,2 → 1,5 ms/s), copy-run barriers spente (riga `[deko3d] barriers` nel log).
- **B. Le 146 copie.** La NRO non ha lo stack sampler acceso (benchmark senza diagnostica pesante), quindi quali copie
  la console raggiunga non si può dire da U30; la scelta veniva dai profili U26 [SW+diag]. Per thread: main −0,5 punti
  (53,4 contro 53,9 / 53,6), task worker −2,6 punti di core (47,6 contro 50,0 / 50,4: −5 %), ma l'avvio FLICKER della
  stessa B ha 50,1. Nessun effetto misurabile sopra il rumore. Il codice delle copie è esatto (guard: 0 differenze su
  32,7 M chiamate) e non costa CPU misurabile: per la regola del registro (doc 23, regole 2-3) **restano come
  candidate**. Le più costose dei profili U26: `sub_8294E390` (28,7 % dei campioni dei task worker: la ricerca del
  vertice di supporto della fisica, §16.3), `sub_82221530` (7,1 %, non copiabile), `sub_82954120` (5,8 %); il main
  è piatto (la prima, `sub_828D9E50`, 3,7 %).
- **FLICKER:** la chiave era davvero spenta (la riga `depth hand-over` manca nel log del FLICKER; nell'avvio B normale:
  141 resolve non disegnate ogni 10 s). Visivamente non conclusivo [utente]: il depth hand-over non è la causa
  principale del flickering. Il costo di tenerlo spento: nessuno misurabile (69,06 ms, dentro il rumore).

### 16.2 Baseline e percorso critico [SW U30]

- **Baseline: A = U29 dieta** (`0.7.0-u29diet`): la migliore misurata e stabile (U29 −4,9 %; in U30 67,9-69,3 ms).
  U30 non la batte. U31 B parte da U30 (porte e copie tenute: esatte, senza costo misurato) e aggiunge §16.3-16.4.
- Il frame [SW U30, A]: 68,6 ms; GPU 49,6 ms; main 53,7 % di un core = 36,9 ms di CPU a frame; T4 Render 38,5 % =
  26,4 ms; renut render 50,7 % = 34,8 ms (core 1, priorità 0x2C sopra il main); task worker 50 % = 34,3 ms su tre
  thread; mixer 50 % (audio, fuori dal percorso del frame); RAGE Audio 34 % sul core 3. Core 0-2 al 90-95 %.
- Che cosa impedisce i 33,3 ms: la stessa risposta di §15.3, ora con U30. La GPU a 49,6 ms è il tetto (~20 fps); prima
  di arrivarci il frame è limitato dalla **somma della CPU sui core 0-2** (main, RenderThread, renut render, worker,
  mixer: ~2,8 core di lavoro su 3), cioè il main che aspetta un core e i worker. Togliere lavoro dai core 0-2 (o
  spostarlo sul core 3, che ha ~19 % libero) accorcia il frame; spostarlo tra i core 0-2 no (U27).

### 16.3 Che cosa fa U31 [implementato; PC: guard e test; Switch: da misurare]

1. **La fase dei comandi sul core 3, accesa davvero** (`banjo_renut_record.cpp`): `StageCore()` = il system core della
   base se c'è, altrimenti il core 3 quando il processo lo ha (maschera 0xF). Il thread si chiama `renut stage`
   (visibile nell'elenco dei thread del benchmark), fissato al core 3 con la svc reale (quella avvolta toglie il core 3
   dalle maschere con `banjo_system_core 0`), priorità 0x2E come nella base (sopra RAGE Audio, 0x3B, che ha la
   maschera 0xF e può passare sui core 0-2; sotto il mixer 0x2D, che sta sui core 0-2). Il cache-warming helper resta
   spento (vuole ancora il system core): meno carico sul core 3. Chiave di ritorno `banjo_deko3d_command_stage = false`
   (prova facoltativa NOSTAGE). [stima] plume + libdeko3d = 21,3 % di renut render (~7,4 ms a frame) escono dal core 1;
   il core 3 passa da ~81 % a ~92 %. Rischi: RAGE Audio spinto sui core 0-2 (parte del guadagno resa), l'audio
   (misurato: `audio_pct`), la correttezza della fase con il nostro renderer (la base la usa con Banjo; GTA IV non l'ha
   mai eseguita). Il PC non usa deko3d: niente prova sul PC.
2. **Caricamenti vettoriali non allineati fusi nelle copie** (`tools/localize_native.py`, `merge_vector_loads`;
   CMake `THEFT4_HOT_MERGED_LOADS`). L'idioma della 360 `lvlx vA,e1` / `lvrx vB,e2` / `vor vC,vA,vB` è generato come due
   load allineati con una permutazione da tabella ciascuno (la seconda dietro un ramo). Quando e2 = e1 + 16, vC sono i
   16 byte a e1, vA quei byte con gli ultimi (e1 & 15) azzerati e vB il complemento: nella forma veloce delle copie
   (`f_*`) tutti e tre vengono da un solo load a e1 con due maschere esatte (`RightBytesMask`); vA e vB morti
   spariscono al compilatore. Le istruzioni originali restano nel ramo di riserva e nella forma `o_*` con cui il guard
   confronta. [statico] 46 terne in 26 copie; 7 in `sub_8294E390`, la ricerca del vertice di supporto (un Duff's device
   a 4 passi su vertici compressi a 3 × int16): l'ARM64 di U30 fa ~35 istruzioni per vertice, ~12 delle quali per
   il caricamento. [statico, ELF della U31] il percorso veloce c'è (controllo del giro dei 4 GB, un `ldr q` non
   allineato, un `tbl` con la maschera d'inversione costante) ma il compilatore l'ha messo **fuori linea** dietro un
   `cbnz` su r27 (= 16), con due salti presi per vertice; la tabella della metà sinistra e la seconda metà (anch'essa
   fuori linea nella U30) spariscono. Risparmio reale ~6-8 istruzioni e un caricamento di tabella per vertice:
   [stima] −15/−20 % per vertice (non −30 %), da 0 a ~−1,5 ms di CPU dei worker a frame. Il layout migliore (uscire dal
   ciclo una sola volta su r27 == 16) è per la U32.
3. **Registro delle ottimizzazioni** (doc 23) con la regola permanente del U31 (non scartare un guadagno piccolo e
   reale; soglie sulla build complessiva).
4. **Flickering, una prova mirata** (§16.5).

Non fatto in U31: una riscrittura nativa a mano dell'intera `sub_8294E390` (793 istruzioni PPC, 11 chiamate: il ciclo
dei vertici è la parte vettoriale; il resto è la scelta delle forme e il simplesso), la LTO di nuovo (candidata, doc
23), altre porte della base (255-263, valutate in §15.4), un nuovo profilo GPU (la GPU resta a 49,4-50,0 ms in ogni
avvio U30: §15.3 ha già le fasi; diventa la priorità quando la CPU scende sotto).

Stime [non misure]: fase dei comandi da 0 a −5 % ms/frame (dipende da quanto RAGE Audio viene spinto sui core 0-2);
caricamenti fusi da 0 a −2 %; insieme da 0 a −7 %. Criterio di adozione della build: almeno −3 % contro la media dei
due avvii A, p95/p99 non peggiori, audio 100 %, nessun crash o difetto visivo nuovo. Se B non passa, la NOSTAGE
dice quale dei due interventi pesa.

### 16.4 Test [PC]

- **Generazione:** due rigenerazioni da zero (`tools/ultimate/regenerate.ps1`, 1.217 file, 37.067 funzioni, manifest
  `gen-u31.json`). Confronto file per file con l'albero costruito della U30 (`app/generated-u30-built`): fuori da
  `hot/` cambiano solo i tre timbri della codegen; in `hot/` le 26 copie con le terne e le 12 liste dei frammenti (solo
  i commenti con le dimensioni). Tolti i blocchi `THEFT4_HOT_MERGED_LOADS_OFF`, le 26 copie sono byte per byte quelle
  della U30. Un primo tentativo con `post_codegen.py` sull'albero già elaborato non era idempotente (un
  `REX_LOOP_BARRIER` in più, l'hoist del flush, l'ordine di una macro del PCH: lo stesso difetto di doc 19 §9):
  scartato, conservato in `app/generated-u31-reprocessed`.
- **Guard** (avvio di verifica, 180 s, chiavi di verifica di tutti i nativi): 0 differenze su 57,0 M chiamate
  confrontate (394-401 copie raggiunte). `sub_8294E390` è raggiunta (2.249-2.412 chiamate per avvio) ma **non
  confrontabile** dal guard (chiama funzioni fuori dalla copia): per questo la U31 ha un controllo proprio.
- **`theft4_merged_loads_verify`** (chiave PC, compilata via sulla Switch): a ogni caricamento fuso rifà `lvlx` e
  `lvrx` con le istruzioni originali agli stessi indirizzi e confronta i tre vettori: **8.388.608 caricamenti
  controllati, 0 differenze** (avvio di 180 s, ogni copia con una terna).
- `run_all.py`: PASS 10/10 (nuovo `merge_loads_selftest`: l'idioma con un'istruzione in mezzo si fonde, la forma
  `o_*` no, uno store, una scrittura del registro d'indirizzo o un'etichetta in mezzo la fermano), `config_check`
  0 avvisi (`sasrt_renut_depth_restore` acceso), `natives_reproducible` PASS.
- Avvio benchmark PC: 63-67 fps, nessun crash, audio presente. Non è un guadagno della Switch e non è confrontabile
  con U30 (allora la build Switch girava in parallelo).
- La fase dei comandi non si prova sul PC (usa Vulkan, non deko3d).

### 16.5 Flickering [analisi; prova facoltativa U31]

- Escluse con i dati: il salto delle resolve (0 salti, §15.5), le copy-run barriers (spente da U30, nessun cambio),
  il depth hand-over (U30 FLICKER: chiave spenta e verificata nel log, visivo non conclusivo).
- L'indizio U30 [utente]: il flickering resta, "forse meno evidente dopo lo spegnimento delle insegne"; U28-U29 avevano
  già visto il calo dopo ~3:25 quando le luci emissive si spengono (§14.4). Il fenomeno segue le **luci additive**
  (insegne, lampioni, finestre accese: ONE/ONE).
- L'unica regola del nostro renderer che tratta a parte proprio quelle è `gta4_renut_clamp_7e3_skip_additive` (U19):
  le pipeline ONE/ONE/ADD su un target 7e3 non vengono limitate (per togliere il disco della lampada). Sulla 360 la
  somma in EDRAM si satura al massimo del formato 7e3; da noi, con lo skip, la somma delle luci additive può superarlo
  e i passaggi che la leggono dopo (bloom, adattamento dell'esposizione) vedono valori più grandi che variano con
  ogni luce: un candidato coerente con un flickering legato alle insegne.
- Prova (FLICKER U31, NRO B, una chiave): `gta4_renut_clamp_7e3_skip_additive = false`, ogni target 7e3 limitato.
  Lettura: flickering di insegne e luci meno o assente → la causa è la somma additiva oltre il 7e3, e la correzione
  giusta è saturare la somma (non ogni contributo); disco della lampada di nuovo visibile → conferma che la regola
  U19 è all'origine dei due difetti. Nessun cambio → anche questa regola è esclusa.

### 16.6 Pacchetto U31

Cartella `out/console-runs/u31`, istruzioni `LEGGIMI-U31.txt`, script `tools/ultimate/run_packages/u31/`.

| | nome nel forwarder | file | versione | byte | SHA-256 | build |
|---|---|---|---|---:|---|---|
| A | "Theft4-NX U29 - Diet" | `theft4-ultimate-u29-diet.nro` | 0.7.0-u29diet | 66.382.021 | `3cedbd4f…` | `525bc87094f1-dirty+u29diet` (la stessa di U30) |
| B | "Theft4-NX U31" | `theft4-ultimate-u31.nro` | 0.7.0-u31 | 67.717.317 | `3fac7aa50342a4d7acaca5458656583237350e9a0742e54d68f5d235d5bf677c` | `424aa50b8419-dirty+u31` |

Il timbro di B nomina `424aa50` sporco: le modifiche non committate al momento della configurazione sono esattamente
quelle del commit `c2a5bf5` (fatto durante la build, nessun file di `ultimate/` cambiato dopo). Flavour `diet`
(cartella `app/out/switch-diet`: le stesse opzioni di `everyday`, che la U30 B usava; lo stesso `app/generated`).
L'ELF di B contiene `renut stage` e la riga `deko3d command stage: thread on {} core`.

Prova (~13 minuti): avvii A, B, A, fermi nella strada da 2:30 a 4:20, chiusura a 4:30; il piano U25audio × 2, 45 s
da 150 s. Facoltative, una chiave ciascuna sulla NRO B: NOSTAGE (`banjo_deko3d_command_stage = false`, 4:30) e
FLICKER (`gta4_renut_clamp_7e3_skip_additive = false`, 3:40; osservare insegne, luci e l'eventuale disco della
lampada). Da leggere per primo nel log di B: la riga `[renut] deko3d command stage: thread on the core 3` e il thread
`renut stage` nell'elenco dei thread dei segmenti; poi `bench_compare.py` per avvio.

## 17. U32 (2026-11-24): U31 letta (il crash della B trovato e corretto), la fase dei comandi spenta di default, la fisica senza il controllo dell'offset, la LTO nella build cumulativa

Etichette come sopra: **[SW]** console, **[PC]**, **[codice]** (sorgenti, log, ELF), **[stima]**. Il registro di tutte le
ottimizzazioni è il doc 23 (riordinato in U32 con le colonne misura Switch, misura PC, stima, costo, effetti,
confidenza, stato e decisione).

### 17.1 Il crash della U31 B [SW: `out/console-runs/u31`; codice]

- **Fatti.** Avvio 2 (B, U31 completa) e FLICKER (U31 completa con una chiave del renderer) si chiudono nello stesso
  punto: `rex_crash.log` di entrambi, `memory access fault`, pc `image+0x3169ab0`, istruzione `ldp x19, x3, [x0, #0x70]`
  con `x0 = 2` (far 0x80 e 0x72). Simbolizzato con l'ELF della B (`aarch64-none-elf-addr2line`):
  `dk::detail::CmdBufWriter::reserve` ← `dkCmdBufBarrier` ← `RestoreDepthFromColorLocked` ← `GatherTargetsWords` ←
  `DrawStateLocked` ← `QueueCapture` ← `render_thread::Execute` ← `render_thread::Run`. È il RenderThread.
- L'ultima riga di log di entrambi è la prima `EDRAM depth restore (sasrt_renut_depth_restore): ... (drawn)`, al frame
  2735 (B) e 4001 (FLICKER): il primo depth restore disegnato, cioè l'ingresso nella scena di gioco. Il crash è
  deterministico, non legato a tempi o carico.
- La fase dei comandi era partita normalmente: `deko3d command stage: thread on the core 3 at priority 0x2E` a 0,1 s
  dall'avvio, e per 40 s il record worker ha suonato 600-648 liste ogni 10 s (`0 direct`), senza errori. Affinity,
  priorità, avvio del thread e inizializzazione non c'entrano: il thread era vivo e lavorava da 40 s; nessuna
  allocazione fallita (heap 1.615 MB libero), nessun avviso prima del crash.
- **Causa [codice].** Con `banjo_deko3d_command_stage` acceso la lista dei comandi del renderer (`s.command_list`) è il
  registratore della fase (`banjo_renut_record.cpp`, `g_proxy`), non una `plume::Deko3DCommandList`. Le chiamate deko3d
  di plume che prendono la lista passano da `record::` (`banjo_renut_record.h`), che le registra per la fase; una sola
  no: `plume::Deko3DInvalidateZcull(cmd)`, aggiunta da Theft4 (fix del run 68, U7) in `RestoreDepthFromColorLocked`
  dopo il depth restore, che fa `static_cast<Deko3DCommandList *>` del registratore e legge un `cmd` che non esiste:
  `dkCmdBufBarrier` su un puntatore 2. La base non la conosce (non è sua), per questo il port della fase non la copre.
- **Dimostrazione che è la fase e non altro.** La NOSTAGE è la stessa NRO della B con la sola chiave
  `banjo_deko3d_command_stage = false` (diff dei due `gta4.toml`: quella riga e il nome della scena); con la chiave
  spenta la lista è quella reale e `Deko3DInvalidateZcull` è corretta: la NOSTAGE passa i depth restore (gioca 4
  minuti). Il FLICKER cambia solo `gta4_renut_clamp_7e3_skip_additive` e crasha nello stesso punto: la chiave del clamp
  non c'entra, e la prova FLICKER non dice nulla sul flickering.
- **Correzione [codice].** Un'operazione registrata in più (`kD3InvalidateZcull`, suonata sulla fase con la lista
  reale), un wrapper `record::InvalidateZcull(cmd)` come quelli delle altre chiamate, e i due chiamanti di `draw.cpp` lo usano. Nessuna
  attesa nuova, nessuna sincronizzazione nuova: è un comando nel flusso, in ordine con gli altri.
- **Test di regressione** `tools/regress/selftest_stage_routing.py` (in `run_all`, `stage_routing`): legge da
  `plume_deko3d.h` le 18 funzioni che prendono una `RenderCommandList *` e fallisce se un sorgente dell'app (fuori da
  `banjo_renut_record.*`) ne chiama una direttamente (eccezione dichiarata: la blend constant di `backend.cpp`, che
  chiede prima a `record::`); controlla anche che ogni operazione del registratore abbia il suo `case` in `Play`.
  Sul `draw.cpp` della U31 fallisce (le due righe 16166 e 16235), sul nuovo passa.
- **Decisione.** La correzione è nella U32, ma la fase non è mai stata vista girare in gioco con GTA IV: è **spenta di
  default** (`banjo_deko3d_command_stage = false`, prima `BANJO_SWITCH_DEFAULT(true, false)`), e una prova facoltativa
  STAGE la accende. Il test principale non dipende da lei. Il codice resta tutto (U30-U31-U32).

### 17.2 U31 A/B/A e NOSTAGE in numeri [SW]

| avvio | segmenti ms/frame | ms/frame | p50 | p95 | p99 | GPU | draw/frame | render (% core) | task worker (somma) | core 0/1/2/3 | audio |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|
| A1 (U29 dieta) | 68,83 · 69,07 | 68,95 | 68,90 | 74,69 | 78,34 | 49,42 | 3.244 | 39,5 | 48,3 | 94,5/91,1/90,2/80,6 | 100 % |
| B (U31) | — | crash prima del primo segmento | | | | | | | | | |
| A3 (U29 dieta) | 71,57 · 69,89 | 70,72 | 70,85 | 76,25 | 80,38 | 49,73 | 3.134 | 37,4 | 54,7 | 94,8/90,7/89,5/79,9 | 100 % |
| NOSTAGE (U31, fase spenta) | 70,74 · 70,61 | 70,67 | 70,50 | 76,95 | 81,66 | 49,70 | 3.244 | 40,9 | 47,6 | 94,4/91,0/90,4/81,5 | 100 % |

(medie pesate sui frame dei due segmenti di ogni avvio; `t4_bench.csv` dei due avvii.)

- **Variabilità tra avvii.** I due A differiscono del **2,6 %** (68,95 contro 70,72 ms), più che in U30 (2 %); la CPU dei
  task worker cambia del 13 % tra i due A (48,3 contro 54,7 % di un core) e i draw del 3,5 %. Il segmento 3 (71,57 ms)
  è il più lento di tutta la sessione.
- **NOSTAGE contro la media dei due A: +1,2 %** di ms/frame (70,67 contro 69,84), p95 +1,9 %, p99 +2,9 %, GPU uguale
  (49,70 contro 49,58), draw +1,7 %, render +6 % di un core, worker −7,7 %. Tutto dentro la variabilità tra i due A:
  **né un guadagno né una perdita dimostrati.** Limiti del confronto: un solo avvio, 50 minuti dopo gli A (22:55
  contro 21:56-22:02), in una sessione diversa della console; il primo tentativo NOSTAGE (`renut_001.log`, 857 byte) si
  è fermato a 4 s dall'avvio, dopo il caricamento della cache DKSH, senza `rex_crash.log`: chiuso a mano o un'uscita
  senza fault, non si sa.
- **Le 26 copie con i caricamenti fusi sono attive nella NOSTAGE**: la fusione è nel codice compilato (non ha chiavi
  di toml) e il log dice `native copies IN PLACE: 442 copies are their generated functions` contro le 296 della U29
  dieta. Che il loro codice sia raggiunto lo dicono i profili U29 (`sub_8294E390` 429 campioni, 28,7 % dei worker);
  quanto pesi in U31 non si può dire: il campionatore era spento (`Stack sampling: disabled`) come in U30.
- **GPU** 49,4-49,7 ms/frame in tutti gli avvii: il tetto dei ~20 fps resta, nessun intervento lo ha toccato.
- **Audio** 100 % in tutti, mixer 2,63-2,68 ms a blocco.

### 17.3 Il ciclo dei vertici di `sub_8294E390` nell'ELF della U31 [codice]

- `f_sub_8294E390<Fast>` è 44 KB di codice (0x291cd70, 0xadac byte). Il ciclo dei vertici (vertici di 3 int16 a passo
  6 byte, il GJK della fisica) è srotolato 4 volte dal compilatore: per vertice un caricamento da 16 byte, `tbl` (lo
  scambio dei byte), `sxtl2` + `scvtf` (int16 → float), `fmla` (il `vmaddfp`, scala e spostamento), `fmul` + `and` +
  due `faddp` (il prodotto scalare a 3 componenti), `fcmgt` e due selezioni (il massimo e il suo vertice), `cmeq` +
  `xtn` + `fmov` + `cmn` + `csel` (il `vcmpequw.` con CR6 e l'indice): ~30 istruzioni NEON, già compatte; le
  conversioni e il prodotto scalare sono quelli del PowerPC e non si toccano (semantica).
- **Lo spreco.** Ogni vertice comincia con `cbnz w7` (w7 = r27, l'offset del `lvrx`, che vale sempre 16): il percorso
  fuso è fuori linea, con un salto in avanti, 4 istruzioni di controllo (il test dei 4 GB di `Straight`), il
  caricamento, un `ldr` della costante di `tbl` e un salto indietro. Due salti presi e ~6 istruzioni per vertice su
  ~36. Il compilatore non sa che r27 vale 16 (lo è dall'inizio della funzione: `r27.s64 = 16;` prima di ogni label, mai
  riscritto), e il test `e2 == e1 + 16` resta.
- **U32 [codice].** `localize_native.py` (`const16_regs`): quando il registro dell'offset è posto a 16 una sola volta,
  al primo livello della funzione prima di ogni label o `goto`, e non è mai riscritto né preso per indirizzo, il test
  scritto è solo `Straight(e1, 16)`. 12 dei 46 siti (tutti e 7 di `sub_8294E390`, 5 nel ciclo e 2 nella sua
  `sub_8290CEA8`; poi `sub_8225A1C0` e `sub_82954120`); gli altri 34 (le copie di memoria `sub_829D0DB0` / `CC8`,
  ripetute in 20 copie) hanno un offset variabile e tengono il test. Le altre funzioni della fisica e dei worker con lo
  stesso idioma sono già tra le 26 copie; altre si vedranno solo con un profilo per funzione (prova PROFILE).
- **Stima [stima]:** ~15-20 % del ciclo dei vertici; il ciclo è la parte calda di una funzione che fa ~10 ms di CPU dei
  worker a frame (28,7 % di ~36 ms): da 0 a −1,5 ms di CPU dei worker a frame. Effetto sul frame da 0 a −2 %: conta
  solo la parte che accorcia le attese del Main sui worker (~20,5 ms/frame in U27).
- Non fatto, per rischio: riscrivere a mano tutta `sub_8294E390` (793 istruzioni, 11 chiamate, 7 vere). Il ciclo
  caldo è già vicino al minimo che la semantica PowerPC permette; una riscrittura cambierebbe poco nel ciclo e molto nel
  rischio.

### 17.4 Che cosa contiene la U32 B [implementato; PC: test; Switch: da misurare]

| intervento | stato | da dove |
|---|---|---|
| dieta dei registri (baseline) | PV | U29 |
| nativi audio U18-U25 (A1-A8 del doc 23), FPCR modo 2, slot RAGE, biquad, filtro voce veloce | PV, attivi (righe `ON` nei log U31) | U18-U25 |
| layout dei thread, priorità XAudio 0x2D | PV | U11-U22 |
| port della base fino a 254, kick_submit spento | CAND | U30 |
| 146 copie native in più | CAND | U30 |
| caricamenti fusi nelle copie | CAND | U31 |
| **fusione senza il controllo dell'offset dove il registro vale 16** | CAND, nuova | U32 |
| **correzione del crash della fase dei comandi** | C, nuova | U32 |
| **fase dei comandi: spenta di default** (prova STAGE) | decisione | U32 |
| **LTO di tutto il programma** | CAND | U28 → U32 |

Non toccati, per le regole: `sasrt_renut_depth_restore` acceso; `banjo_renut_resolve_skip` non usato contro il
flickering; il clamp 7e3 com'è; nessuna priorità dei worker U27; il mixer sui core 0-2.

**Stima di B contro A [stima]:** LTO da 0 a −4 % (U28: −3,4 % su un avvio), fisica da 0 a −2 %, insieme da 0 a −5 %.
Criterio per il default della build: −3 % di ms/frame contro la media dei due A, p95/p99 non peggiori, audio 100 %,
nessun crash né difetto visivo nuovo. Sotto il −3 % senza regressioni, gli interventi restano candidati (regola 7 del
doc 23).

### 17.5 Percorso critico e GPU [analisi]

- Che cosa fa ogni intervento sul percorso critico: la fisica senza il controllo è **lavoro eliminato** sui worker
  (istruzioni e salti tolti, nessuno spostato); la LTO è **lavoro eliminato** ovunque (inlining tra file, meno
  chiamate); la fase dei comandi, quando accesa, è **lavoro spostato** dal core 1 al core 3 (non eliminato: conta solo
  se il core 1 è sul percorso critico e il core 3 non toglie tempo a RAGE Audio, preferenza core 3).
- La GPU resta a ~49,6 ms/frame: anche con la CPU a zero il frame non scenderebbe sotto ~50 ms (20 fps). Per andare
  oltre servirà ridurre il lavoro della GPU. L'ultimo profilo per passata (riportato nel rapporto per Chansey, §13
  punto 8: ombre ~7,7 ms con 2.066 draw da ~3,7 µs, resolve 6,0 + 1,9 ms, due passate a schermo intero 4,7 ms) è di una
  build precedente; il benchmark di U30-U31 dà solo il totale. La
  prova PROFILE accende `renut_gpu_profile = 10` (il tempo della GPU per tipo di lavoro: draw per target, resolve,
  mip, present) insieme al campionatore delle funzioni: è il dato che serve per scegliere un intervento GPU che non sia
  a caso. Nessuna modifica grafica in U32.

### 17.6 Profilo per funzione [prova separata]

- Il campionatore (`switch_profile_stacks`, 1 ms) era spento in U30 e U31 per non alterare i tempi. In U32 c'è una
  prova separata, PROFILE (NRO B, un segmento, campionatore e profilo GPU accesi): i suoi tempi **non** si confrontano
  con gli altri; il costo del campionatore si legge confrontando i suoi ms/frame con quelli di B nella stessa sessione.
  I campioni si nominano con `tools/ultimate/rex_profile_rank.py` e l'ELF della B (`elf-B` del pacchetto).

### 17.7 Test e build [PC e codice]

- **Rigenerazioni.** Due generazioni da zero (`regenerate.ps1`, l'albero U31 tenuto come `app/generated-u31-built`,
  la prima U32 come `generated-u32-first`): le due U32 sono **identiche** file per file (diverso solo
  `codegen.times.json`, i tempi). Contro l'albero U31 cambiano solo `hot/`: 4 copie (`n_8225A1C0`, `n_8290CEA8`,
  `n_8294E390`, `n_82954120`), e in esse solo le 12 righe `mlk_N = ...`; i 12 file `banjo_hot_bulk_*.inc` cambiano
  perché le copie più corte si ridistribuiscono tra i frammenti (equilibrati per dimensione): l'insieme delle 434
  copie è lo stesso. Nessun `post_codegen` su un albero già elaborato.
- `run_all`: **PASS 11/11** (nuovo `stage_routing`; `merge_loads_selftest` ora 13 controlli; `natives_reproducible`,
  `config_check` 0 avvisi). `config_check` sui quattro toml U32: PASS. `sasrt_renut_depth_restore` acceso in tutti.
- **ELF della B [codice].** Nel ciclo dei vertici di `f_sub_8294E390` (LTO) ogni vertice è codice in linea: il test dei
  4 GB (non preso), il caricamento da 16 byte, `tbl`, poi la conversione e il prodotto scalare come prima; **niente più
  `cbnz w7` né salti presi** verso il blocco fuori linea. ~34 istruzioni a vertice contro ~39 della U31.
- **Build B** (`build_switch.bat lto`, cartella `app/out/switch-lto`): 229 passi di compilazione e il link LTO (WPA e
  le partizioni LTRANS una alla volta) in 59 min (23:04-00:03); picco dei compilatori 3,4 GB, minimo 5,1 GB di commit liberi.
  NRO `3a08f6a138c7+u32` (commit pulito), 71.194.821 byte, SHA-256
  `8b6b5562f2208127aa07be9ecbd1b547be1c088454e2e7ce1e60c5a300bc652a`, NACP "Theft4-NX U32", `0.7.0-u32`; 33 shader host;
  cache DKSH `uam110-sw8-bnx4`. La LTO inlinea `Deko3DInvalidateZcull` anche nel `Play` della fase.
- **Build della riserva** (`build_switch.bat diet`, `app/out/switch-diet`): 186 passi, NRO `3a08f6a138c7+u32nolto`,
  67.717.317 byte, SHA-256 `9f9944403c34c9beabcaece75431a987584a88ec3a4e7459da9719aee5ae5178`.
- **PC [PC, non un tempo Switch].** Build PC (clang-cl): la build ha rigenerato l'albero sul posto, uguale file per file
  alla generazione pulita (solo i tre stamp di codegen e i tempi). Avvio di benchmark: 62-67 fps, nessun crash.
  Avvio di verifica (`banjo_cpu_verify`, le verifiche dei nativi audio, `theft4_merged_loads_verify`): guard **0
  differenze su 54,6 M chiamate confrontate** (392 delle 434 copie bulk raggiunte; `sub_8294E390` raggiunta, 2.458
  chiamate non confrontabili perché escono dalla copia: la coprono le verifiche per sito); **caricamenti fusi: 8.388.608
  controllati, 0 diversi**; autoverifiche del codice generato 0 differenze. La fase dei comandi non si prova sul PC
  (Vulkan): la sua correzione è coperta dal test statico `stage_routing` e dalla prova STAGE.

### 17.8 Pacchetto U32

- Cartella `out/console-runs/u32` (`tools/ultimate/run_packages/u32/assemble_u32.py`), istruzioni `LEGGIMI-U32.txt`:
  - A: `theft4-ultimate-u29-diet.nro`, "Theft4-NX U29 - Diet", `0.7.0-u29diet`, 66.382.021 byte, SHA-256 `3cedbd4f…`
    (la stessa di U30 e U31), build `525bc87094f1-dirty+u29diet`;
  - B: `theft4-ultimate-u32.nro`, "Theft4-NX U32", `0.7.0-u32`, 71.194.821 byte, SHA-256 `8b6b5562…`, build
    `3a08f6a138c7+u32` (LTO);
  - RISERVA: `theft4-ultimate-u32-nolto.nro`, "Theft4-NX U32 - No LTO", `0.7.0-u32nolto`, 67.717.317 byte, SHA-256
    `9f994440…`, build `3a08f6a138c7+u32nolto` (lo stesso codice senza LTO): solo se la B non parte;
  - toml: `COPY_TO_SD` (la prova: U25audio due volte, 45 s da 150 s, nessuna diagnostica), `GIOCARE`, `STAGE`
    (`banjo_deko3d_command_stage = true`), `PROFILE` (`switch_profile_stacks = true`, `renut_gpu_profile = 10`, un
    segmento); ELF e mappe in `elf-A`, `elf-B`, `elf-C`. Manifesti `ultimate-manifests/gen-u32.json`,
    `switch-u32.json`, `switch-u32nolto.json`.
- Sequenza: A, B, A (stessa strada, fermi da 2:30 a 4:20, chiusura a 4:30, ~13 minuti), poi facoltative STAGE e
  PROFILE. Nessuna prova FLICKER: la U31 non l'ha resa valida e non c'è un'ipotesi nuova da isolare.
- Lettura: `bench_compare.py` per avvio; prima di tutto la riga `deko3d command stage` deve **mancare** nei log di B
  (spenta) ed esserci in quello STAGE; nel PROFILE `rex_profile_rank.py` con `elf-B`.

## 18. U33 (2026-11-25): U32 letta, il percorso critico ristabilito con i dati, il mixer sul core 3 provato dentro un avvio, la PGO pronta, il profilo per funzione riparato

Etichette come in §17: **[SW]** console, **[PC]**, **[codice]** (sorgenti, log, ELF), **[stima]**. Registro: doc 23.

### 18.1 La prova U32 sulla console [SW, `out/console-runs/u32`, tutti i log letti]

Ordine reale (dai `build` del CSV e dai log): `renut_001` A, `renut_002` B, `renut_003` A, poi STAGE (B) e PROFILE (B)
in cartelle proprie. Nessun crash in nessuno dei cinque avvii, audio 100 % in tutti i segmenti.

| avvio | NRO | ms/frame | p50 | p95 | p99 | fps | 1 % low | GPU ms | render ms | draw | main | T4 Render | renut render | task worker | RAGE | mixer ms/blocco |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| A1 | U29 Diet | 70,45 | 70,43 | 76,18 | 80,78 | 14,20 | 12,12 | 49,74 | 36,17 | 3.233 | 53,4 | 38,6 | 50,6 | 50,9 | 34,5 | 2,70 |
| B | U32 (LTO) | **69,04** | 68,89 | 74,69 | 78,88 | 14,48 | 12,39 | 49,32 | 35,43 | 3.217 | 54,5 | 39,8 | 50,9 | **46,8** | 35,0 | 2,67 |
| A2 | U29 Diet | 67,91 | 67,67 | 74,14 | 78,58 | 14,73 | 12,47 | 48,72 | 34,27 | 3.009 | 53,4 | 37,7 | 49,7 | 52,1 | 34,2 | 2,70 |
| STAGE | U32, fase accesa | 69,64 | 69,42 | 76,31 | 79,36 | 14,36 | — | 49,32 | 30,32 | 3.169 | 54,5 | 38,6 | **43,4** | 49,3 | 36,5 | 2,65 |
| PROFILE | U32, profilo GPU | 67,75 | 67,74 | 72,73 | 74,69 | 14,76 | 12,94 | 49,15 | 37,15 | 3.339 | 52,7 | 41,8 | 54,6 | 50,0 | 31,6 | 2,64 |

(medie pesate sui frame dei due segmenti; thread in % di un core; `tools/ultimate` + script di analisi in
`out/u33`.)

1. **B contro la media dei due A: −0,20 % di ms/frame** (69,04 contro 69,18), p50 −0,24 %, p95 −0,63 %, p99 −1,00 %,
   fps +0,14 %, 1 % low +0,8 %. I due A differiscono tra loro del **3,7 %** (70,45 contro 67,91: la deriva più grande
   finora, A2 è il più veloce di tutta la sessione). **Nessun guadagno né perdita dimostrati.**
2. **LTO**: nessun vantaggio misurabile sul frame, nessuna metrica peggiore (p95/p99 leggermente migliori, dentro il
   rumore). La RISERVA senza LTO non è stata avviata (B non ha crashato): l'effetto della LTO e quello della fisica (G5)
   non si separano con questi dati. Decisione: la LTO resta (regola 1: nessuna regressione; candidata, regola 3).
3. **Fisica (G5)**: CPU dei task worker **−9,0 %** (46,8 contro 51,5 % di un core: −3,3 ms di CPU a frame), la più
   grande differenza di thread della sessione, nella direzione prevista. Il main non attende meno in modo visibile
   (54,5 contro 53,4 % di un core; 37,6 ms di CPU a frame contro 36,9). Che sia la fisica e non la LTO non si può
   dire (vedi 2); la variabilità dei worker tra due A è fino al 13 % (U31), qui i due A sono a 50,9 e 52,1.
4. **Copie native raggiunte**: sulla console non si sa. Le copie sono "in place" (`native copies IN PLACE: 442 copies
   are their generated functions (434 of them bulk) ... no per-copy key, no guard, no counts`) e il campionatore è
   rimasto spento anche nella PROFILE (§18.2). Il PC (U32) ne raggiungeva 392 delle 434.
5. **Funzioni calde**: **mancano** (§18.2).
6. **Lavoro, sincronizzazioni, attese** [SW]: core 0/1/2/3 al 94,4/90,3/89,6/80,8 % in B (come A). Attese del
   RenderThread del gioco sul renderer (fence): 15 al secondo, 60-75 ms al secondo (≈ 4,5 ms a frame) in B. Il
   censimento delle attese del main (`t4_wait_census`) non era acceso in U32: entra nella PROFILE U33.
7. **Peso dei thread** [SW, B, ms di CPU a frame]: main 37,6; renut render 35,1 (core 1, 0x2C); mixer 50 % di un core
   (audio, a tempo); T4 Render 27,4; task worker 32,3 (somma di tre); RAGE Audio 35 % di un core (core 3); anim worker
   ~9,5; XMA 9,5 % di un core. La fase dei comandi (STAGE): `renut stage` 6,2 % del core 3.
8. **GPU per tipo di lavoro**: §18.3.
9. **STAGE** [SW]: renut render 50,9 → **43,4 %** (−5,2 ms a frame sul core 1), render ms 35,4 → 30,3, attese del
   RenderThread sulle fence **4,5 → 1,2 ms a frame**; il thread `renut stage` prende il 6,2 % del core 3; RAGE Audio
   +1,5 punti, task worker +2,5; core 0-2 occupati come prima (275,4 contro 274,3 %). **Frame: +0,9 %** contro B (69,64
   contro 69,04), p95 +2,2 %: nessun guadagno. Sposta lavoro dal core 1 al core 3 e accorcia le attese del RenderThread,
   ma il frame non è deciso da loro (§18.4). Stabile: 4,5 minuti senza crash, audio 100 % (la correzione U32 regge).
   **Decisione: resta spenta di default**, codice e chiave restano (regola 5).
10. **Stabilità, audio, grafica**: nessun crash, audio 100 % e mixer 2,64-2,70 ms a blocco in tutti; nessun frame
    sopra 100 ms nei segmenti misurati (`over100` = 0; quelli di `banjo_profiler.log` sono fuori dai segmenti); la
    qualità grafica non si legge dai log e per la U32 non ho note visive dell'utente.

### 18.2 Che cosa manca nei log U32 [SW, codice]

- **Il profilo per funzione della PROFILE è vuoto.** `rex_profile.log`: `Stack sampling: disabled (1 ms)` e "no
  samples" per ogni thread, benché il toml dicesse `switch_profile_stacks = true`. Causa [codice]: il piano del
  benchmark applica il preset U25audio (`ApplyPresetLive`), che imposta ogni chiave live che non nomina al valore di
  default dell'opzione: `switch_profile_stacks` = false, a ogni segmento, e il campionatore la rilegge ogni secondo.
  Corretto in U33 (§18.5).
- Le copie native raggiunte sulla console (vedi 18.1.4) e quindi il peso di `sub_8294E390` dopo G5.
- La RISERVA senza LTO (non avviata, come previsto: serviva solo se B non partiva).
- Il profilo GPU per shader nella strada (non chiesto in U32: solo per tipo di lavoro).

### 18.3 La GPU per tipo di lavoro [SW, PROFILE, 27 rapporti da 10 s in strada, `renut_gpu_profile = 10`]

| lavoro | ms a frame | % | draw a frame | µs a draw |
|---|---:|---:|---:|---:|
| draw 1280x720 colore + profondità (scena principale) | 23,00 | 46,8 | 988 | 23,3 |
| draw 1280x1280 solo profondità (ombre) | 8,28 | 16,9 | 2.145 | 3,9 |
| draw 1280x720 solo colore (2 a frame, a schermo intero) | 5,04 | 10,3 | 2 | 2.525 |
| resolve di colore | 4,25 | 8,6 | (35 a frame) | ~120 |
| resolve di profondità | 2,11 | 4,3 | (~5 a frame) | ~420 |
| present e overlay | 1,26 | 2,6 | 1 | — |
| draw 640x360 colore | 1,08 | 2,2 | — | — |
| draw 320x180 colore + profondità | 0,97 | 2,0 | 89 | 10,9 |
| draw 256x256 colore + profondità | 0,91 | 1,9 | 210 | 4,3 |
| draw 1280x1280 colore (1 a frame) | 0,90 | 1,8 | 1 | 908 |
| il resto (320x180, 256x256, 1x1, 160x90, 80x45, upload) | 1,3 | 2,6 | | |
| **totale** | **49,11** | | 3.200 | |

Per frame [SW, contatori deko3d]: 3.200 draw, 640 cambi di pipeline (543 di stato), 920 texture legate, **77 barriere
fragment** (83 invalidazioni di texture), 2 complete, 6 di primitive; ~35 resolve di colore disegnate, ~5 di
profondità (2 decompressioni con il target legato, 14 rimandate, 3 fatte per una lettura); 2 readback 1x1 della
luminanza (completati uno o due frame dopo, nessuna attesa).

- **La GPU lavora 49 ms in un frame di 68-69: è occupata al 72 %.** Il tempo è misurato dentro le liste dei comandi
  (gli intervalli tra due liste non contano), quindi è lavoro della GPU, non attesa del suo input.
- La scena principale (47 %) costa 23 µs a draw: shading e banda a 720p, distribuiti su ~1.000 draw. Le ombre (17 %)
  costano 3,9 µs a draw su 2.145 draw: limitate dal front-end e dai vertici (i draw di sola profondità vanno già senza
  pixel shader nel percorso veloce: `DrawsWithoutPixelShader`; il contatore "0 depth-only" del rapporto conta solo il
  percorso lento). Le resolve (13 %) sono copie a banda piena dell'EDRAM emulata.
- **Le leve GPU già pronte nella base sono state misurate da altri port e non pagano** (`ultimate/docs/off-by-default.md`):
  tiled cache **più lenta** (+3,96 ms in vivapinata-nx, nessun guadagno in sasrt-nx), cap dei registri **più lento**
  (G-buffer 23,7 contro 19,4 ms in sasrt-nx), `sasrt_gpu_texture_drop_tracked` **sbagliata** (immagine slavata),
  `sasrt_gpu_read_wait_tracked` inerte senza di lei, `sasrt_gpu_lazy_depth_resolve` nessuna differenza. Il present ha
  già texel load, tabella di gamma e rampa identità; il LUT a 2 fetch non si applica al formato del frame di GTA IV.
- Un avvio PC con il profilo per shader [PC, `out/u33/pc-gpudiag`] è in un interno (target 256x256 e 128x128, niente
  ombre 1280x1280): non identifica i due pass a schermo intero della strada. Lo shader 1280x720 visto sul PC
  (`B3D105989610E354`) è piccolo (un fetch): il costo della GPU non è concentrato in uno shader evidente.
- **Conclusione GPU per U33**: nessuna modifica grafica nella B. Non per prudenza generica: (a) a 68 ms la GPU non è sul
  percorso critico (§18.4), quindi qualunque riduzione si vedrebbe solo nella colonna `gpu_ms`, non nel frame; (b) le
  modifiche esatte già scritte sono state misurate inutili o dannose su altri port; (c) quale shader pesi nella strada
  si sa solo dal profilo per shader sulla console, che la PROFILE U33 raccoglie (§18.5). Il lavoro GPU diventa il
  limite quando la CPU scende sotto ~49 ms.

### 18.4 Il percorso critico: che cosa decide i 69 ms [SW, U32 e archivio]

Quattro fatti della stessa sessione:

1. **GPU**: 49 ms su 69, occupata al 72 %, stabile (±1 ms) mentre il frame va da 62 a 75 ms: non è lei.
2. **Renderer dell'host e RenderThread**: la STAGE toglie 5,2 ms a frame dal core 1 e 3,3 ms di attese al RenderThread:
   frame invariato (+0,9 %).
3. **Task worker**: −3,3 ms di CPU a frame in B: frame invariato.
4. **Core 0-2 saturi** in tutti gli avvii (274-275 % di 300), anche nella STAGE: il core liberato si riempie subito.

Resta il **main thread** (37 ms di CPU propria a frame, codice piatto) con le sue attese: sui worker (U26-U27:
13,5-18 ms a frame) e su un core libero. Sui core 0-2 girano sopra di lui (priorità più alta) il renderer dell'host
(0x2C, 35 ms a frame, solo core 1), **il mixer (0x2D, il 50 % di un core, raffiche di 2,7 ms ogni 5,3 ms, su qualunque
dei core 0-2)** e il decoder XMA (0x2B, 10 %). L'archivio ha la prova più forte del progetto su questa leva: **U17-C2,
il mixer solo sul core 3: 14,4 fps in strada contro 9,4 (+53 %)**, respinta perché il mixer chiedeva ~1,06 core e non
ci stava in quello che il sistema lascia del core 3 (audio 72 %; C1, che preferiva il core 3: +16 %, audio 81 %). Da U18-U25 il mixer costa la metà (5,12 → 2,67 ms a blocco): la condizione
che aveva fatto scartare la prova non c'è più. Il registro (T4) diceva "non riproporre": la riga va riletta con il
mixer di oggi, ed è quello che fa la prova MIX.

Leva CPU strutturale ancora mai usata: **la PGO**. Il codice ricompilato è piatto (la prima funzione del main al 3,7 %):
è il caso in cui conta come il compilatore dispone salti e funzioni. Altri port della base: sa2-nx ~+15 % (LTO+PGO),
la guida della base +9,2 % fps su SASRT; masseffect-nx nessun guadagno. La LTO c'è già (G2).

### 18.5 Che cosa fa U33 [implementato; PC: test; Switch: da misurare]

1. **Il mixer come chiave live del layout** (`t4_core_mixer`, `gta4_threads.cpp`): 0 = la maschera di sempre (core
   0-2), 2 = solo core 3, 3 = preferisce il core 3 e può andare sui 0-2. È un posizionamento: il codice e l'audio che
   produce sono gli stessi. Due preset nuovi (`U33mix3` = U25audio + mixer 2; `U33mix3p` = U25audio + mixer 3; una
   variabile ciascuno) permettono **il confronto dentro lo stesso avvio** (prova MIX: U25audio, U33mix3, U33mix3p,
   U25audio): niente deriva tra avvii, che in U32 valeva il 3,7 %. La chiave U17 `gta4_xaudio_supervisor_core3`
   (solo all'avvio) resta com'era, spenta.
2. **La PGO pronta**: due flavour di `tools/ultimate/build_switch.bat`: `pgogen` (le opzioni di diet con
   `BANJO_PGO=generate`, senza LTO: GCC conta prima dell'inliner) e `pgo` (le opzioni di `lto` con `BANJO_PGO=use`, il
   profilo in `ultimate/pgo-inplace`); `package_switch.py` li conosce. La NRO P ("Theft4-NX U33 - PGO", stesso commit
   della B) scrive `pgo/banjo_pgo_<N>.stream` ogni 2 minuti e quando il gioco perde il fuoco (HOME); sul PC
   `ultimate/tools/pgo_merge.py <cartella> ultimate/pgo-inplace` fa il profilo, `build_switch.bat pgo` la NRO
   ottimizzata (U34). Il meccanismo è quello di sa2-nx e della base (`banjo_pgo.cpp`), mai usato prima su GTA IV.
3. **Il campionatore riparato**: `ApplyPresetLive` dà a `switch_profile_stacks`, quando il preset non lo nomina, il
   valore che il toml aveva al primo preset (non più il default "off"); il preset Profile lo accende come prima.
4. **PROFILE U33** (facoltativa, B): campionatore, profilo GPU per pixel shader (`banjo_renut_diag_gpu_shaders`) con i
   contatori di pixel e Zcull (`renut_gpu_profile_counters`), una traccia delle resolve ogni 30 s, il censimento delle
   attese del main (`t4_wait_census`). Dà: le funzioni del main, lo shader e il pass da ottimizzare in strada, chi
   sblocca le attese del main.
5. **FLICKER U33** (facoltativa, B): `gta4_renut_clamp_7e3_skip_additive = false`, l'unica modifica (§18.7).

Tutto il resto della U32 B resta (doc 23): dieta, LTO, nativi audio, FPCR modo 2, slot RAGE, biquad, voice fast,
resampler, limiter, contatori senza atomiche, copie U30, caricamenti fusi U31-U32, correzione Zcull della fase.

### 18.6 Previsioni [stima] e criteri

- **MIX** [stima]: da 0 a −10 % di ms/frame nei segmenti col mixer sul core 3 contro i due U25audio dello stesso
  avvio; il rischio è l'audio (il core 3 è all'80 % e ospita RAGE Audio, che dovrà in parte spostarsi sui core 0-2).
  Criterio per il default U34: −3 % o meglio, p95/p99 non peggiori, `audio_pct` 100 % e nessun difetto udito.
- **PGO** [stima, da altri port]: da 0 a −15 % (tipico −5/−10 %) sulla CPU di tutti i thread, misurabile solo con la
  NRO della U34 (`build_switch.bat pgo` dopo la sessione).
- **A/B/A**: B ha il codice della U32 B: atteso nel rumore (±3 %). Serve come seconda misura della LTO e come
  riferimento della sessione.
- Il traguardo del −10 % contro U29 Diet non si raggiunge con la sola B: dipende da MIX e PGO. Nessuna delle due è
  garantita.

### 18.7 Flickering [analisi; prova facoltativa U33]

- Esclusi con i dati (U28-U30): salto delle resolve (0 salti), copy-run barriers, depth hand-over (visivo non
  conclusivo). La prova del clamp 7e3 della U31 **non è un risultato**: la B crashava prima della strada.
- Ipotesi in prova (una sola modifica): la somma delle luci additive (ONE/ONE) su target 7e3 non limitata
  (`gta4_renut_clamp_7e3_skip_additive`, U19) supera il massimo del formato che la Xenos satura in EDRAM; i passaggi
  che la leggono (bloom, esposizione) vedono valori che cambiano con ogni luce. Lettura: lampeggio meno o assente →
  causa trovata (la correzione giusta sarà saturare la somma, non ogni contributo); ritorna il disco delle lampade →
  conferma il legame con la regola U19; nessun cambio → anche questa regola esclusa.
- Restano da isolare, una per volta e nelle prossime prove: la barriera delle texture lette nei vertex shader (R3),
  `banjo_gpu_depth_words_view`, il depth restore (sempre acceso: non si tocca).
- Non lo dichiaro risolto senza una prova visiva ripetibile.

### 18.8 Test e build [PC e codice]

- **Rigenerazioni.** Due generazioni da zero (`regenerate.ps1`, manifest `out/u33/gen-u33-first.json` e
  `gen-u33.json`, copiato in `ultimate-manifests/gen-u33.json`): 1.217 file, 37.067 funzioni; le due sono **identiche**
  file per file (diverso solo `codegen.times.json`), e uguali al manifest della generazione U32 (stessa differenza
  sola). Il generatore non è cambiato in U33.
- **Un errore mio, trovato e rimediato prima delle build Switch.** Per non ricompilare tutto avevo rimesso in
  `app/generated` l'albero costruito della U32 (stessi byte, date vecchie). La build PC ha allora rieseguito sul posto
  codegen (`1 module(s) up to date`) e `post_codegen` su file già elaborati: 150 file diversi (il passo
  `flush_hoist` non è idempotente, lo stesso difetto di doc 19 §9 e di §16.4). L'eseguibile PC dei test qui sotto è
  stato compilato da quell'albero. Prima delle build Switch (che non eseguono codegen: nessuna regola nel loro
  `build.ninja`) l'albero è stato sostituito con la generazione 1 e controllato contro il manifest della 2: 1.217 file,
  diverso solo `codegen.times.json`. **Le NRO B e P sono compilate dall'albero pulito.** Prima della prossima build PC
  serve una rigenerazione (`regenerate.ps1`), non un ripristino.
- `run_all`: **PASS 11/11** (0 avvisi; `test_bench_plan` con i preset nuovi, `natives_reproducible`, `config_check`,
  `stage_routing`, `merge_loads_selftest`). `config_check` sui sei toml U33: PASS; `diff --from 9b57f23`: una sola
  chiave nuova (`t4_core_mixer = 0`), 0 default effettivi cambiati; `sasrt_renut_depth_restore` acceso.
- **PC [PC, non un tempo Switch], `out/u33/pc-test`.** Avvio 1, il piano della MIX (4 × 10 s) con
  `switch_profile_stacks = true` dalla riga di comando: i quattro segmenti hanno `t4_core_mixer` = 0, 2, 3, 0 e
  `switch_profile_stacks=true` in tutti, anche nei due U25audio (la correzione D1 funziona); 65-67 fps (sul PC il
  layout non agisce). Avvio 2 (verifica): guard **0 differenze su 61,2 M chiamate confrontate** (399 delle 434 copie
  bulk raggiunte; 9 differenze una volta sola e non ripetute, come nei cicli precedenti), caricamenti fusi
  **8.388.608 controllati, 0 diversi**, autoverifiche del codice generato 0 differenze. Limite: l'albero di questo
  eseguibile ha la differenza di `flush_hoist` descritta sopra (posizione del cambio di modo del FPSCR in 150 file).
- La chiave del mixer agisce solo sulla Switch: si prova sulla console (MIX).

- **Build B** (`build_switch.bat lto`, `app/out/switch-lto`, dall'albero pulito): 181 passi più il link LTO, 20:56-21:56;
  NRO `51be7e0a01b8+u33` (commit pulito), **71.198.917 byte**, SHA-256
  `5124cf491996a142e59ec96fa4de8738f0447b66bae07a71ca6a867de7a0cb1d`, NACP "Theft4-NX U33", `0.7.0-u33`; l'ELF contiene
  `t4_core_mixer`, `U33mix3p` e la riga del campionatore; `Deko3DInvalidateZcull` inlineata dalla LTO.
- **Build P** (`build_switch.bat pgogen`, `app/out/switch-pgogen`, stesso commit e stesso albero): 1.113 passi in 71 min;
  NRO `51be7e0a01b8+u33pgo`, **99.952.837 byte**, SHA-256 `8f568338665d887db0ab207208466bb8ef4af012ed4a25b584166eed706101b0`,
  NACP "Theft4-NX U33 - PGO", `0.7.0-u33pgo`, `BANJO_PGO=generate`; sezione `gcov_info` con 562 oggetti strumentati,
  `.bss` 45 MB (i contatori), `__gcov_info_to_gcda` presente.

### 18.9 Pacchetto U33

- Cartella `out/console-runs/u33` (`tools/ultimate/run_packages/u33/assemble_u33.py`, toml da `make_tomls.py`),
  istruzioni `LEGGIMI-U33.txt`, `SHA256SUMS.txt`, `package.json`; manifesti `ultimate-manifests/gen-u33.json`,
  `switch-u33.json`, `switch-u33pgo.json`.

| | nome nel forwarder | file | versione | byte | SHA-256 | build |
|---|---|---|---|---:|---|---|
| A | "Theft4-NX U29 - Diet" | `theft4-ultimate-u29-diet.nro` | 0.7.0-u29diet | 66.382.021 | `3cedbd4f…` | `525bc87094f1-dirty+u29diet` (la stessa di U30-U32) |
| B | "Theft4-NX U33" | `theft4-ultimate-u33.nro` | 0.7.0-u33 | 71.198.917 | `5124cf49…` | `51be7e0a01b8+u33` (LTO) |
| P | "Theft4-NX U33 - PGO" | `PGO/theft4-ultimate-u33-pgo.nro` | 0.7.0-u33pgo | 99.952.837 | `8f568338…` | `51be7e0a01b8+u33pgo` (strumentata) |

- toml: `COPY_TO_SD` (la prova: U25audio due volte, 45 s da 150 s, nessuna diagnostica), `MIX` (U25audio, U33mix3,
  U33mix3p, U25audio), `PGO` (gioco normale), `PROFILE`, `FLICKER`, `GIOCARE`; ELF e mappe in `elf-A`, `elf-B`, `elf-P`.
- Sequenza (~35 minuti obbligatori): A, B, A come in U32; poi MIX (B, fermi da 2:30 a 6:00, chiusura a 6:10); poi PGO
  (P, ~12 minuti di gioco con la strada di riferimento, chiusura con HOME e 15 s di attesa). Facoltative PROFILE e
  FLICKER.
- Lettura: `bench_compare.py` per avvio; nella MIX i quattro segmenti di una sola NRO (`t4_core_mixer` nelle opzioni di
  ogni segmento: 0, 2, 3, 0) con `audio_pct` e le note d'ascolto; nella PROFILE prima di tutto `Stack sampling: active`.
  Dopo la sessione: `python ultimate/tools/pgo_merge.py <SD>/pgo ultimate/pgo-inplace --gen-build
  out/console-runs/u33pgo-base/theft4-ultimate.elf`, poi `tools\ultimate\build_switch.bat pgo` (U34).

## 19. U34 (2026-11-26): U33 letta, il frame limitato dalla somma della CPU di tutti i core, la prima NRO PGO di GTA IV, il mixer spostato davvero, il flickering separato in quattro fattori

Etichette come in §17-§18: **[SW]** console, **[PC]**, **[codice]** (sorgenti, log, ELF), **[stima]**. Registro: doc 23.
Script di questa lettura: `out/u34` (tabelle `u33_tables.txt`, ranking `profile_rank.txt` / `.csv`).

### 19.1 La sessione U33 [SW, `out/console-runs/u33`, log grezzi letti]

Ordine reale (colonna `build` del CSV): `renut_001` A, `renut_002` B, `renut_003` A; poi MIX (B), PGO (P), PROFILE (B)
in cartelle proprie. FLICKER: c'è solo il toml (nessun log nella cartella): il risultato è la nota dell'utente
("non risolve"). Nessun crash, audio 100 % in tutti i segmenti tranne quello del mixer sul core 3 (99,61 %).

| avvio | NRO | ms/frame | p95 | p99 | GPU ms | draw/frame | render (% core) | renut render | task worker | RAGE | core 0/1/2/3 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| A1 | U29 Diet | 68,30 | 73,11 | 77,07 | 48,65 | 3.030 | 37,2 | 49,4 | 55,4 | 33,1 | 94,8/90,6/89,4/80,0 |
| B | U33 (LTO) | 70,23 | 75,81 | 79,37 | 49,49 | **3.360** | 41,1 | 53,1 | **47,8** | 35,5 | 94,6/91,3/90,7/81,5 |
| A2 | U29 Diet | 67,24 | 72,79 | 76,36 | 49,75 | 3.053 | 39,6 | 51,7 | 48,4 | 35,8 | 94,8/91,4/90,6/81,0 |

(medie pesate sui frame dei due segmenti; `out/u34/u33_tables.txt`.)

- **B contro la media dei due A: +3,6 %** (70,23 contro 67,77 ms), p95 +3,9 %, p99 +3,5 %. Ma l'avvio B ha disegnato
  il **10,5 % di draw in più** (3.360 contro 3.042: inquadratura o traffico diversi) e con loro +7 % di CPU del
  RenderThread e +5 % del renderer dell'host; in U32 lo stesso codice era −0,2 %. Lettura: B è nel rumore della scena,
  non una regressione dimostrata del codice; la LTO (G2) resta senza guadagno dimostrato.
- **Task worker −7,9 %** di CPU contro la media A (in U32 −9,0 %): seconda misura nella stessa direzione della
  fusione senza il controllo dell'offset (G5): la riduzione di CPU dei worker è ripetuta (confidenza media); il frame
  non la mostra (§19.3).
- **Perché U33 non ha aumentato gli fps:** non conteneva un intervento sul frame. B era il codice della U32 B (una
  seconda misura voluta); la MIX ha dato −4 % in un solo segmento (§19.2), cioè 0,6 fps per 50 secondi, sotto la soglia
  di percezione; la PGO era solo la raccolta del profilo (la NRO P è strumentata e lenta per costruzione).

### 19.2 MIX: il mixer si è spostato davvero; perché non si è sentito [SW, `MIX/logs`]

Prova nei log (`renut_001.log`, righe `[threads] T4 Mixer`): all'avvio `mask 0x7 preferred -1` (core 0-2); a 3:20
(09:30:45) `core 3 only (key 2) ... now mask 0x8 preferred 3 priority 0x2D`; a 4:11 `core 0-3, prefers 3 (key 3) ... mask
0xF preferred 3`; a 5:02 `core base (key 0) ... mask 0x7`. Ogni segmento del CSV porta `t4_core_mixer=0/2/3/0`. La
chiave è letta, applicata al thread giusto (entry 82169400, priorità 0x2D) e il kernel la accetta (nessun `REFUSED`).

| segmento | t4_core_mixer | ms/frame | p95 | p99 | core 0-2 (somma) | core 3 | RAGE Audio | audio | >100 ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 U25audio | 0 | 70,39 | 75,89 | 78,53 | 275,3 | 80,8 | 36,5 | 100 % | 0 |
| 2 U33mix3 | 2 (solo core 3) | **67,98** | **71,64** | **74,14** | **264,2** | **98,3** | **30,3** | 99,61 % | 1 (269,5 ms) |
| 3 U33mix3p | 3 (preferisce 3) | 71,38 | 76,16 | 80,52 | 274,6 | 84,8 | 34,7 | 100 % | 0 |
| 4 U25audio | 0 | 71,42 | 76,70 | 79,85 | 274,2 | 80,3 | 35,5 | 100 % | 0 |

- **Solo core 3: −4,1 % ms/frame, p95 −6,1 %, p99 −6,4 %** contro la media dei due U25audio dello stesso avvio. I core
  0-2 perdono 10,6 punti di occupazione, il core 3 sale al 98,3 % (saturo). **RAGE Audio perde 5,7 punti**: preferisce il
  core 3 ed è sotto il mixer di priorità (0x3B contro 0x2D); la consegna scende al 99,61 % e c'è uno scatto di 269 ms
  (1 % low 9,3 fps). Parte del guadagno viene dal lavoro **non fatto** da RAGE Audio: non è un guadagno pulito.
- **Preferisce il core 3: nessun effetto** (+0,7 %): il core 3 sale di 4,5 punti soltanto; il mixer, svegliato ogni
  5,3 ms, trova il core 3 occupato e gira dove c'è posto (core 0-2), come prima.
- **Perché "non si è sentito":** −4 % sono 0,6 fps (14,0 → 14,7) per 50 secondi, poi il gioco è tornato da solo al
  layout normale: sotto la soglia di percezione. La prova ha funzionato; è la misura a essere piccola.
- **U34mixR** (§19.5): il mixer solo sul core 3 **e** RAGE Audio sui core 0-2 (`t4_core_rage_audio = 1`), così RAGE non
  è più schiacciato sotto il mixer. Netto atteso sui core 0-2: −51 + 36 = −15 punti [stima], −4/−5 % se il frame segue
  la somma della CPU (§19.3), audio 100 %.

### 19.3 Il vero limite: la somma della CPU su tutti i core [SW, PROFILE U33 + censimento delle attese]

Il campionatore questa volta funziona (`Stack sampling: active (1 ms)`, 14.734 campioni in 17 rapporti da 10 s in
strada: la correzione D1 della U33 è verificata sulla console). CPU per thread in strada (PROFILE U33, % di un core; ms
a frame con 69,6 ms a frame):

| thread | % core | ms/frame | che cosa |
|---|---:|---:|---|
| renut render (host, core 1, 0x2C) | 59,2 | 41,2 | traduzione D3D → deko3d (`FastDrawLocked` 21 %, `WholeGeometryTry` 9 %, `PushFloatConstants` 7 %) |
| Main (0x3A) | 57,2 | 39,8 | simulazione, codice piatto (prima funzione 2,7 %) |
| T4 Mixer (XAudio, 0x2D) | 57,0 | (a tempo) | mix (`8216D7E0` 30 %, il suo ciclo interno è già NEON), riverbero nativo 15 %, `82185E38` 12 % |
| task worker (3) | ~49,5 | 34,4 | fisica `8294E390` 26 %, `82221530` 8 %, `82954120` 6 % |
| T4 Render ([GTA] RenderThread) | 46,2 | 32,2 | costruzione del frame + cattura dello stato (`Lines64DifferMask` 7,5 %, `CaptureDelta` 4 %) |
| RAGE Audio | 43,1 | (a tempo) | motore audio (`828A0A38` 21 %, `8289F7A8` 15 %, `828AA448` 13 %) |
| anim worker (3) | ~15 | 10,4 | animazioni (`827A52D8` 18 %) |
| XMA decoder | 11,1 | (a tempo) | decodifica; `memmove` + `malloc`/`free` + `memset` = 40 % del thread |
| AudioUpd, streamer, particelle, timer, altri | ~15 | — | |
| **totale** | **~357 % di 400** | **~248 ms di CPU a frame** | |

Il main, in un frame di 69,6 ms [SW, `t4_wait_census`, 18 rapporti in strada]: **~40 ms gira**, **~21 ms aspetta i
worker** (270-350 ms/s di attese: task worker 7/8/9 ~170 ms/s, anim worker 17/18/19 ~130 ms/s), **~9 ms è pronto ma non
gira** (il core è preso da un thread di priorità più alta o dal giro dei 0x3B). Le attese del RenderThread sul
renderer: 54-60 fence al secondo, il limite dei frame in anticipo 0,1 ms: il RenderThread non frena il main.

Quattro misure dicono che il frame segue **la somma** del lavoro, non un thread:
1. U17-C2: il mixer (~1 core di allora) tolto dai core 0-2 → **+53 %** fps.
2. U33 MIX: 10,6 punti di core tolti dai core 0-2 → **−4,1 %** ms/frame (10,6 / 275 = 3,9 %).
3. U32-U33: task worker −3,3 ms di CPU a frame (1,3 % del totale) → frame fermo, cioè nel rumore (±2-4 %).
4. U32 STAGE: 5,2 ms spostati dal core 1 al core 3 (lavoro spostato, non tolto, su un core già all'80 %) → frame uguale.

Conseguenze, in numeri:
- **20 fps (50 ms) chiedono −28 % di lavoro CPU totale: ~70 ms di CPU a frame, circa un core intero.** 30 fps
  (33 ms) chiedono di dimezzarlo.
- Dove sta la CPU: **audio 118 % di un core** (mixer 57, RAGE 43, XMA 11, AudioUpd 5, worker audio 2: un terzo della
  macchina, a tempo, indipendente dagli fps), **rendering 105 %** (renut render 59 + RenderThread 46), **simulazione
  ~122 %** (main 57, worker ~65).
- Il profilo è **piatto**: la funzione più calda pesa il 4,35 % di tutti i campioni, le prime 30 il 45 %. Nessuna
  riscrittura di una funzione, da sola, vale più del 2-4 % del totale. Le scritture del FPCR (`msr fpcr`, ~40 ns
  l'una) pesano il **2,2 %** dei campioni (task worker 4,3 %, mixer 4,0 %, main 2,6 %, RAGE 2,3 %).
- La GPU (48,8 ms a frame nella PROFILE) **non** è sul percorso critico a 69 ms, ma a 50 ms lo diventa: per i 20 fps
  bisognerà togliere anche lavoro GPU (§19.7).

### 19.4 L'intervento sostanziale della U34: la PGO, tutto il programma ricompilato con il profilo della console [implementato; PC: build; Switch: da misurare]

Scelta e perché:
- Con un limite che è la somma della CPU e un profilo piatto, la sola leva che tocca **tutti** i ~357 punti di CPU (il
  codice ricompilato del gioco, il renderer dell'host, il mixer, i nativi) è il compilatore. La LTO c'è già; mancava la
  disposizione guidata dal profilo: quali salti sono presi, quali funzioni sono calde, dove inlineare, che cosa tenere
  fuori dalla cache delle istruzioni. Nei port della stessa base: sa2-nx ~+15 % (LTO+PGO), la guida della base +9,2 %
  fps su SASRT, masseffect-nx 0.
- Il profilo è **di GTA IV sulla console**: la sessione U33 P (≈12 minuti: la strada di riferimento, poi a piedi e in
  auto nel quartiere), `pgo/banjo_pgo_1.stream` 8,6 MB scritto il 26/11 alle 20:45, più recente della NRO P (25/11
  23:08); `ultimate/tools/pgo_merge.py ... --gen-build out/console-runs/u33pgo-base/theft4-ultimate.elf`: **562 file
  .gcda, uno per ciascuno dei 562 oggetti strumentati**, `runs = 1`, `sum_max = 1.924.893.440`.
- Le stesse sorgenti della P: `ultimate/app/generated` controllato contro `ultimate-manifests/gen-u33.json` file per
  file (1.217 file: diverso solo `codegen.times.json`). Le sole sorgenti cambiate dopo la P sono i tre preset U34
  (`gta4_debug_options.*`, `bench_plan.h`, `katamari_keys.cpp`): codice freddo, che perde il suo profilo
  (`-Wno-coverage-mismatch`) senza effetto sul frame.
- Il codice che la sessione non ha eseguito (missioni, altre isole) è compilato **come senza profilo**
  (`-fprofile-partial-training`): nessuna regressione per le parti non viste.
- Rischio: stesso codice, disposizione diversa; un crash indicherebbe un difetto latente, non della PGO. Reversibile:
  la NRO A (U33) resta sulla SD; nessuna chiave da cambiare.
- **Stima [stima]:** da 0 a −10 % di CPU su tutti i thread, quindi da 0 a −10 % di ms/frame (il frame segue la
  somma). Non basta da sola per i 20 fps (−28 %): è il passo più grande disponibile senza toccare il comportamento.
  Criterio per il default: −3 % contro la media dei due A, p95/p99 non peggiori, audio 100 %, nessun crash.

Build [PC]: `tools\ultimate\build_switch.bat pgo` (`BANJO_PGO=use`, LTO, `app/out/switch-pgo`, commit `af12ce2`):
**Non finita.** Configurazione con il profilo (`-- banjo: PGO use (.../pgo-inplace)`), nessun avviso di profilo non corrispondente nel log; la compilazione è arrivata al passo 1.057 di 1.113 (le sorgenti del renderer, prima del link LTO) ed è stata fermata dal sistema per memoria insufficiente del PC (16 GB; Claude Code chiude i processi in background sotto pressione). Il compilatore interrotto ha lasciato `masseffect_native_targets.cpp.obj` FAILED: non è un errore del codice. La ripresa (`tools\ultimate\build_switch.bat pgo` con `THEFT4_BUILD_LABEL=u34pgo` e `THEFT4_NRO_NAME="Theft4-NX U34 - PGO"`) riparte dai 1.056 oggetti già compilati: restano ~56 compilazioni e il link LTO (~1 h). Log: `out/u34/build-pgo.log`.

### 19.5 Le prove CPU dentro un avvio (U34mixR, U34fpcr3) e perché nessuna funzione nativa nuova [implementato; PC: test]

Tre preset live nuovi, una variabile ciascuno contro U25audio (`gta4_debug_options.cpp`, `bench_plan.h`):
- **U34mixR** = mixer solo sul core 3 (`t4_core_mixer = 2`) e RAGE Audio sui core 0-2 (`t4_core_rage_audio = 1`): la
  MIX della U33 senza il suo difetto (§19.2).
- **U34fpcr3** = `gta4_fpcr_one_mode = 3`: nessun `msr fpcr` nei thread del gioco (oggi solo in quelli audio, A8). Il
  modo 3 non è esatto per i denormali scalari (diventano zero): per questo resta una prova A/B e non un default.
- **U34cap10** = un limite di 10 fps applicato mentre il gioco gira (`t4_bench_frame_cap`, nuova chiave live letta dal
  limitatore a ogni frame; 0 = nessuno, il `frame_cap` del toml resta com'è): la prova del flickering (§19.6).

Nessuna funzione nativa nuova in U34, per scelta e con i dati: (a) il ciclo più caldo del mixer (`8216D7E0`, 30 % del
mixer) è già un ciclo NEON (ELF della B, 0x2ea3350-0x2ea33c4: quattro vettori a iterazione, `rev32` + `fmla` +
`rev32`, 256 campioni a chiamata; i campioni cadono su `ldp`/`stp`: limitato dalla memoria), più un `msr fpcr` che pesa
il 13 % della funzione (lo toglie U34fpcr3, se regge); (b) le prime funzioni di RAGE Audio (`828A0A38` 618 istruzioni,
`8289F7A8` 1.002, `828AA448` 830) sono logica di controllo del motore audio, non cicli di calcolo: riscriverle costerebbe
molto e varrebbe al massimo il 2-3 % del totale; (c) la fisica `8294E390` ha già avuto G4-G5. Con un profilo piatto la
PGO fa per tutte le funzioni quello che una riscrittura farebbe per una.

### 19.6 Il flickering e la run PGO [analisi; prova U34 FLICKER]

Che cosa distingue la run PGO dalle altre [SW, log e toml]:
1. **Velocità:** 8-12 fps in strada (`rex_profile.log` di P) contro 14-15.
2. **Scena:** gioco normale per ~12 minuti (a piedi, in auto, quartiere e strade vicine) contro un marciapiede fermo.
3. **Orologio del gioco:** in GTA IV un minuto di gioco dura 2 secondi: 12 minuti reali sono ~6 ore di gioco, contro le
   ~2 ore degli avvii da 4,5 minuti. La run PGO ha visto altre ore (altra luce, altri lampioni accesi o spenti, forse
   altro meteo).
4. **Codice:** la NRO P è un'altra disposizione del codice (strumentata, senza LTO) con la CPU piena (350 %).

La run PGO mescola quindi quattro fattori e nessun log dice quale conta. La prova U34 li separa:
- **FLICKER (NRO B, un avvio):** 45 s normali, 45 s a 10 fps, 45 s normali, 45 s a 10 fps, **nella stessa strada e negli
  stessi minuti dell'orologio**: cambia solo la durata del frame (e la CPU diventa più libera).
- **FLICKERP (facoltativa, NRO P ferma nella strada di riferimento):** la disposizione e la lentezza della P nella
  stessa scena e alla stessa ora degli altri avvii.

| FLICKER (10 fps) | FLICKERP (P ferma) | lettura |
|---|---|---|
| meno lampeggio | meno lampeggio | dipende dal tempo del frame: logica del gioco legata al `dt`, o risultati della GPU che arrivano con frame di ritardo |
| uguale | meno lampeggio | dipende dalla disposizione o dalla strumentazione della P (una corsa tra thread) |
| uguale | uguale | la differenza della run PGO era la scena o l'ora: si cerca nel gioco (luci, orario, streaming) |

Ipotesi lette nel codice e non ancora dimostrate [codice]:
- **Query di occlusione.** Renut non esegue i pacchetti della GPU: un `D3DQuery_GetData` senza risposta dice "non
  pronto" per sempre o legge la memoria rimasta (blur-nx, port 76: le luci di Blur non comparivano;
  `d3d/hooks/state.cpp`, `AnswerOcclusionQuery`). Per GTA IV **nessun `GetData` è agganciato** (la lista dei hook non ne
  ha) e la sentinella di XDK 2.0.11164 (`0xFFFFFEED`, `li -275`) non compare nel codice generato di GTA IV (D3D 2.0.6274,
  più vecchio): non so ancora se GTA IV usi le query D3D (coronas, lampioni) né come la sua versione le scriva. Se le
  usa, un valore letto dalla memoria rimasta cambia con i tempi: lampioni e insegne che si accendono e si spengono. È
  la prima ipotesi da verificare nel codice (U35: trovare `CreateQuery` / `Issue` / `GetData` di D3D 2.0.6274).
- **Logica adattiva del gioco** (il caso Tekken 6): non ho trovato un controllo del tempo del frame che spenga effetti,
  ma la ricerca completa (chi legge la durata del frame del gioco e decide ombre, luci, coronas) non è fatta. Non lo
  dichiaro escluso.
- **Giorno/notte e streaming:** GTA IV accende i lampioni uno a uno attorno al tramonto (non tutti insieme) e le luci
  "2dfx" sono attaccate ai modelli: compaiono e spariscono con il dettaglio del modello che lo streaming carica e
  scarica. Le due cose sembrano un lampeggio senza essere un errore del renderer; lo streaming della Switch è lento
  (`SLOW: read ... 33-238 ms` nei log). Logica giorno/notte non modificata: nessun difetto identificato.
- Non toccati in U34 (regole): `sasrt_renut_depth_restore` acceso, il clamp 7e3 com'è (FLICKER U33: nessun
  miglioramento per l'utente), nessuna modifica grafica nella B.

### 19.7 La GPU in strada per shader [SW, PROFILE U33, `renut_gpu_profile = 10`, rapporto delle 21:48]

48,8 ms a frame: **resolve di colore 7,39 ms**, ombre 1280x1280 senza pixel shader 5,80 ms (1.824 draw), poi i passaggi
a schermo intero: `B3D105989610E354` **4,32 ms** (2 draw che ombreggiano 3,69 M pixel: **due schermi a draw**, il doppio
degli altri passaggi a schermo intero, che fanno 0,92 M), `7B14CAC2A31D4199` 3,62 ms (1 draw, 945 righe di GLSL),
`CC0C2F3146CCC96E` 2,88 ms, `E500863CDDB98A9F` 2,95 ms (18 draw additivi), resolve di profondità 1,88 ms, present
1,25 ms. I passaggi a schermo intero insieme fanno ~15 ms (31 %). `B3D10598` ha un solo fetch: il suo costo è di banda,
e che ombreggi due schermi per draw è la prima cosa da capire (U35): se metà del lavoro è doppio, sono ~2 ms. Nessuna
modifica GPU in U34: a 69 ms non cambierebbe il frame (§19.3) e serve prima capire il raddoppio.

### 19.8 Test [PC e codice]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i tre preset U34, `config_check` 0 avvisi). `config_check` sui cinque
  toml U34: PASS; `diff --from 1ed646e`: **una chiave nuova** (`t4_bench_frame_cap = 0`), **0 default effettivi
  cambiati**; `sasrt_renut_depth_restore` acceso.
- Albero generato = generazione U33 (manifest `gen-u33.json`, 1.217 file, diverso solo `codegen.times.json`).
- Profilo PGO: 562 oggetti su 562, un solo stream, della build P.
- La chiave `t4_bench_frame_cap` e i preset agiscono sulla console; sul PC non ho fatto una run (l'eseguibile PC va
  rigenerato prima, §18.8): la verifica è la sessione U34, che li stampa nelle opzioni di ogni segmento.

### 19.9 Pacchetto e protocollo U34

Non assemblato: manca la NRO B (§19.4). Pronti: `tools/ultimate/run_packages/u34/` (`make_tomls.py`, i cinque toml in `out/u34/variants` controllati da `config_check`; `assemble_u34.py`, che rifiuta di partire senza `out/console-runs/u34pgo-base` con `BANJO_PGO=use`; `LEGGIMI-U34.template.txt`). Dopo la build: `package_switch.py --build ultimate/app/out/switch-pgo --out out/console-runs/u34pgo-base --manifest docs/switch-port/ultimate-manifests/switch-u34pgo.json`, poi `assemble_u34.py`. Sessione prevista (~40 minuti, una sola volta): A (U33), B (U34 PGO), A, B, U25audio x 2 ciascuno; poi CPU (B: U25audio, U34mixR, U34fpcr3, U25audio); poi FLICKER (B: U25audio, U34cap10, U25audio, U34cap10); facoltativa FLICKERP (NRO P della U33 ferma nella strada).

## 20. U34 completata e il piano U35 (2026-11-27)

### 20.1 La build U34 ripresa [PC]

- Stato prima della ripresa: `app/out/switch-pgo` con `build.ninja` e `.ninja_log`, 929 file oggetto; `ninja -n` (senza
  eseguire nulla): **59 passi** rimasti, cioè nessuna ricompilazione completa; il profilo `ultimate/pgo-inplace`: 562
  `.gcda`. Le variabili d'ambiente che lo script legge davvero sono `THEFT4_VS_ROOT`, `THEFT4_PYTHON`,
  `THEFT4_BUILD_LABEL`, `THEFT4_NRO_NAME` (e `THEFT4_SWITCH_JOBS`), con il `4`: i nomi `THEFT_*` non sono letti.
- Ripresa con il comando ufficiale `tools\ultimate\build_switch.bat pgo`, `THEFT4_SWITCH_JOBS=1` per tenere bassa la
  memoria (9,2 GB liberi alla partenza, 9,8 GB all'inizio del link): la riconfigurazione ha aggiunto 4 passi (lo stamp
  del commit e `version.h`), 63 in tutto, poi il link LTO con le partizioni LTRANS una alla volta; fine alle 23:00,
  `exit 0`. Nel log: nessun avviso di profilo non corrispondente; le note `mismatching definition` sono delle
  intestazioni Vulkan di plume (ODR, vengono dalla LTO), non del profilo.
- Lo stamp è `9cea638bd445+u34pgo`: il commit è passato da `af12ce2` a `9cea638` per la sola documentazione (nessun
  file di `ultimate/` cambiato), quindi le sorgenti compilate sono quelle di `af12ce2`; `uncommitted_changes: false`.
- **NRO B** [PC, verificata sul file]: `theft4-ultimate-u34-pgo.nro`, **71.219.397 byte**, SHA-256
  `f25f3cd36ad9e8d6f9935b3b18798d602b6dad6e4bb9b9281b637a12319b625f`, NACP "Theft4-NX U34 - PGO" / "Theft4-NX" /
  `0.7.0-u34pgo`; `BANJO_PGO=use`, `BANJO_SWITCH_LTO=ON`; 33 shader host, pacchetto GLSL 2.017.600 byte, cache DKSH
  `uam110-sw8-bnx4`; nessun simbolo del driver Vulkan. L'ELF contiene `U34mixR`, `U34cap10`, `t4_bench_frame_cap` e lo
  stamp (l'ELF della A no): non viene da un albero vecchio. Manifest `ultimate-manifests/switch-u34pgo.json`.
- Pacchetto `out/console-runs/u34` (`assemble_u34.py`): A = U33 (`5124cf49…`, la stessa della U33), B = U34 PGO, toml
  COPY_TO_SD / CPU / FLICKER / FLICKERP / GIOCARE, ELF e mappe in `elf-A` e `elf-B`, `LEGGIMI-U34.txt` con byte e SHA.

### 20.2 Che cosa ha fatto la PGO al codice [codice, ELF A = U33 contro ELF B = U34]

| | A (U33, LTO) | B (U34, LTO + PGO) |
|---|---:|---:|
| sezioni d'ingresso `.text.hot` (mappa del link) | 1.180 | **2.785** |
| sezioni `.text.unlikely` | 309 | **503** |
| testo (`size`) | 67.224.802 byte | 67.244.646 byte (+20 KB) |
| spazio occupato dalle 30 funzioni più calde | 48,8 MB | 42,4 MB |

Le funzioni più calde del profilo U33 nelle due build (byte):

| funzione | campioni U33 | A | B |
|---|---:|---:|---:|
| `8216D7E0` (mixer) | 641 | 12.364 | 13.476 |
| `8294E390` (fisica) | 607 | 44.308 | 56.164 |
| `828A0A38` (RAGE Audio) | 412 | 31.396 | 37.748 |
| `FastDrawLocked` (renderer) | 408 | 30.628 | **90.020** |
| `8289F7A8` (RAGE Audio) | 302 | 13.540 | 19.428 |
| `82221530` (worker) | 170 | 8.404 | 16.312 |
| `82954120` (fisica) | 137 | 122.632 | 111.932 |
| `VoiceFilterRow<2,true>` | 129 | 440 | 0 (inlineata nel chiamante) |

(`out/u34/pgo_compare.txt`.) Lettura [codice]: il profilo è applicato. Il compilatore ha spostato il doppio delle
funzioni tra le calde e il 60 % in più tra le fredde, ha inlineato molto di più nei percorsi caldi (`FastDrawLocked`
triplica: le chiamate del suo percorso veloce dentro di lui) e ha ristretto quelli freddi (`82954120` −9 %), a parità di
dimensione totale. Le funzioni calde restano sparse (42 MB): la disposizione per vicinanza vale poco con un codice così
grande e un profilo piatto. **Nulla di questo è un guadagno misurato**: lo dice solo la console (U34 A/B/A/B).
Disposizione e flickering: la B ha un'altra disposizione del codice come la P della U33; se il lampeggio dipendesse dalla
disposizione, B e A lo mostrerebbero diverso nella stessa strada (avvii 1-4): per questo l'avviso del LEGGIMI chiede di
guardarlo anche lì.

### 20.3 Quanto lavoro va tolto per i 20 fps, e da dove [SW U33 + stima]

Il frame segue la somma della CPU (§19.3): 357 % di 400, ~248 ms di CPU per un frame di 69,6 ms. **20 fps = 50 ms:
servono ~70 ms di CPU in meno a frame (−28 %)**, circa un core intero; 30 fps ne chiedono ~125 (−50 %). Il lavoro
spostato da un core all'altro non conta finché i core restano tutti pieni (regola 4 del doc 23).

| leva | dove | CPU a frame oggi | potenziale [stima] | esatta? | stato |
|---|---|---:|---:|---|---|
| PGO (G6) | tutto | 248 ms | −12 … −25 ms | sì | U34, da misurare |
| mixer sul core 3 e RAGE sui core 0-2 (T6) | core 0-2 | mixer ~40 ms equivalenti | ~−10 ms sui core 0-2 | sì (posizione) | U34 CPU, da misurare |
| FPCR modo unico ovunque (A10) | main, worker, RenderThread | `msr fpcr` = 2,2 % dei campioni | ≤ −5 ms | no (denormali scalari) | U34 CPU, solo A/B |
| percorso per draw del renderer dell'host | renut render: `FastDrawLocked` 21 %, `WholeGeometryTry` 9 %, `PushFloatConstants` 7 %, `FillTextures` 4 %, `PagesClean` 3 % (59 % di un core) | ~18 ms | −5 … −8 ms | sì | U35 |
| cattura dello stato sul RenderThread del gioco | `Lines64DifferMask` 7,5 %, `CaptureDelta` 4 %, `Push` 3 %, `memmove` 3 %, `QueueDraw` 3 % (46 % di un core) | ~7 ms | −2 … −4 ms | sì | U35 |
| allocazioni del decoder XMA | `memmove` + `malloc` / `free` + `memset` = 40 % del thread (11 % di un core) | ~3 ms | −2 ms | sì | U35 |
| lavoro del gioco (distanza di dettaglio, densità) | simulazione e draw insieme | — | grande | no (qualità) | ultimo passo, solo dopo i precedenti (Chansey) |

Somma delle leve esatte: **~−35 … −55 ms**, cioè 54-60 ms, 17-18,5 fps se le stime reggono: la PGO e il renderer dell'host sono le
due voci grandi. Per i 20 fps con margine la U35 deve togliere lavoro per draw nel renderer (le due righe sopra
valgono insieme ~25 ms di CPU a frame), non spostarlo.

### 20.4 FPCR [codice]

Le scritture ridondanti sono **già** eliminate: `enableFlushMode` / `disableFlushMode` (`sdk/include/rex/ppc/context.h`)
scrivono solo quando la parola in cache dice il modo opposto, `storeFromGuest` rilegge il registro con `mrs` e salta la
scrittura uguale, e il passo `flush_hoist` di post-codegen sposta i cambi fuori dai cicli. Il 2,2 % che resta sono
cambi veri tra codice VMX (flush acceso, come lo Xenon) e codice FPU scalare (flush spento): toglierli vuol dire tenere
un modo solo, che è esatto per il VMX ma non per i denormali scalari. Per questo il modo 3 (A10) resta una prova dentro
un avvio con ascolto e controllo della fisica, mai un default senza misura.

### 20.5 Il mixer [SW U33 + codice]

Il costo del mixer per blocco è già sceso da 5,12 a 2,65 ms (A1-A8); il suo ciclo più caldo è un ciclo NEON limitato
dalla memoria. La strategia della U34 (T6) protegge RAGE Audio spostandolo sui core 0-2 invece di lasciarlo sotto il
mixer sul core 3; il criterio è `audio_pct` 100 %, nessun `over100`, `cpu_rage_audio` non più basso dei due U25audio.
Se T6 perde ancora audio, il passo successivo è ridurre il lavoro del mixer per rotta (accumulare più sorgenti nella
stessa destinazione prima di scriverla: oggi ogni rotta rilegge e riscrive 1 KB di destinazione), non spostarlo.

### 20.6 Flickering: le query di occlusione nel codice di GTA IV [codice]

Cercato nel codice generato (1.217 file): la sentinella `0xFFFFFEED` (`li -275`, `lis -1`/`ori 65261`) non c'è; nessuna
intestazione PM4 `EVENT_WRITE_ZPD` (0xC0005B00) costruita come costante (sei funzioni costruiscono `EVENT_WRITE`); una
ricerca per la forma dell'oggetto query di XDK 2.0.11164 (+4, +20, +24, +28, +148 dallo stesso registro) trova solo
falsi positivi (per esempio `sub_829EE3D0`, una tabella copiata parola per parola). **Non so ancora se GTA IV usi le
query D3D**: la versione 2.0.6274 le costruisce in un altro modo o il gioco non le usa. La prova FLICKER della U34 resta
il modo più rapido per sapere se il lampeggio dipende dai tempi; il passo nel codice per la U35 è dinamico: contare sul
PC le chiamate alle funzioni D3D della zona 0x829C0000-0x829F0000 per frame e trovare quella chiamata una volta per
lampione.

### 20.7 Test e verifiche

- `run_all` dopo la build: **PASS 11/11**. `config_check` dei toml U34: PASS (§19.8).
- File finale verificato sul disco: byte, SHA-256, NACP, opzioni CMake, simboli e stringhe dell'ELF (sopra).
- Nessun guadagno dichiarato: nessuna misura PC conta per la Switch; la sessione U34 (LEGGIMI) è la verifica.

## 21. U35 (2026-11-28): U34 letta (la PGO −13,3 %), la GPU come muro dei 20 fps, il ripristino della depth ridotto, un toml per l'A/B/A

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**. Registro: doc 23 (righe T6, A10, G6, R14-R17, D3).
Script di questa lettura: `out/u35/u34_tables.py`.

### 21.1 La sessione U34 [SW, `out/console-runs/u34`, CSV del benchmark]

Avvii A (U33), B (U34 PGO), A, B (U25audio × 2 ciascuno), poi CPU, FLICKER, FLICKERP; nessun crash, audio 100 % in
ogni segmento U25audio.

| | A (U33) | B (U34 PGO) | B − A |
|---|---:|---:|---:|
| ms/frame (media dei 4 segmenti) | 70,46 | **61,11** | **−13,3 %** (14,2 → 16,4 fps) |
| p95 | 76,92 | 67,88 | −11,8 % |
| p99 | 81,05 | 71,40 | −11,9 % |
| GPU ms | 49,4 | 49,0 | uguale |
| render ms (thread del renderer) | 37,2 | 25,2 | −32 % |
| renderer dell'host (% di un core) | 52,5 | 41,0 | −22 % |
| core 0/1/2/3 | 95/91/91/83 | 94/88/89/80 | |

- **La PGO è il guadagno più grande dalla U29** (alta confidenza: otto segmenti, i due B e i due A coerenti tra loro). Il
  renderer dell'host è il thread che guadagna di più (`FastDrawLocked` 30 → 90 KB inlineato, §20.2).
- **CPU (B):** `U34mixR` 58,55 ms contro 62,61 della media dei due U25audio dell'avvio (**−6,5 %**, p95 −9,2 %, p99
  −9,8 %), core 3 al 96,7 %, RAGE Audio 26,5 % (37,0), audio 99,99 %, nessun frame > 100 ms. `U34fpcr3` +0,05 % con un
  frame di 108 ms: nessun guadagno (A10 → N). Cautela: i due U25audio dello stesso avvio differiscono dell'8,5 % (60,0 e
  65,2 ms); il −6,5 % è una misura di un segmento.
- **FLICKER (B):** a 10 fps la GPU scende da 49,1 a 44,4 ms a frame: ~4,7 ms del tempo GPU misurato sono attesa o
  contesa con la CPU, non lavoro. Il tempo GPU "vero" in strada è ~44 ms.
- **Le insegne spente "verso 3:05" (nota dell'utente):** nella FLICKER il limite a 10 fps parte a 3:20 (piano
  U25audio 2:30-3:20, U34cap10 3:20-4:10): a 3:05 il gioco andava a velocità normale. Il limite non è la causa; restano
  l'orologio del gioco (1 minuto di gioco = 2 s: a 3:05 dall'avvio sono passate ~1,5 ore di gioco dal caricamento) e lo
  streaming dei modelli (le luci 2dfx sono dei modelli). Nessuna modifica: serve l'ora del gioco nel log (U36).

### 21.2 Dove sta il limite dopo la PGO [SW U34 + stima]

- Frame 61 ms, GPU ~44-49 ms: **il frame è ancora della CPU** (core 0-2 all'88-94 %), ma con −20 % di CPU il frame
  arriverebbe a ~49 ms e lì si ferma la GPU: **~20 fps è il tetto finché la GPU fa 44-49 ms**. 24 fps (41,7 ms) chiedono
  sia ~−32 % di CPU sia ≥ −8 ms di GPU; 30 fps (33,3 ms) chiedono di dimezzare entrambe.
- La GPU (profilo U33, 48,4 ms): resolve di colore 6,4 ms, ombre 1280x1280 6,1 ms (2.197 draw senza pixel shader:
  ~2,8 µs a draw), resolve di depth 4,2 ms, l'etichetta `B3D10598` 4,3 ms, poi i passaggi a schermo intero.
- La CPU del renderer dell'host: 41 % di un core per ~3.200 draw = **~7,8 µs a draw**, ma profilo piatto e già lavorato
  in profondità (pacchetti dell'host, memo delle geometrie, NEON del confronto dello stato, push delle costanti per
  gruppo cambiato): nessuna funzione sola vale più del 2 % del totale. Il layout del codice è già raccolto (le funzioni
  calde nei primi ~6 MB del testo; lo "span di 42 MB" del §20.2 era dato da `memmove`/`mutexUnlock` della libc a 53 MB).
- Verificato e scartato per la U35 (già fatto nella base o senza margine): VS solo posizione per le ombre (passo `vsout`,
  costante 905, già attivo), allocazioni del decoder XMA (dentro FFmpeg; la cache dei frame serve il 94 %), riordino
  delle funzioni calde (già raccolte dal linker script), modo FPCR unico (A10 N).

### 21.3 `B3D105989610E354`: il "doppio" spiegato, e dove va il lavoro del ripristino [codice + log U34]

`gpu_profile.cpp` attribuisce il tempo di un'etichetta fino al marcatore seguente: l'etichetta della copia delle parole
contiene la copia (un draw, 0,92 M pixel) **e** il ripristino EDRAM della depth che il draw seguente fa partire (un
passaggio a schermo intero, 0,92 M pixel; il passaggio a depth 0 non ha pixel shader). Due copie e due ripristini a frame:
3,69 M pixel. Nessun calcolo doppio nello shader (R14).

Il log della U34 (`EDRAM depth restore`): ~1,75 ripristini a frame (2.000 ogni ~70 s), **tutti nella depth 1280x1280
della base EDRAM 0** (la superficie delle ombre, che condivide base e pitch con il colore 1280x720 della scena dove la
copia scrive). Ogni ripristino: clear dello stencil, un passaggio che scrive la depth dallo shader (toglie la compressione
della depth) e il passaggio a depth 0.

### 21.4 Gli interventi U35 [implementato; PC: test; Switch: compilato]

| ID | chiave (live) | dove | che cosa | esatto? |
|---|---|---|---|---|
| T6 | `t4_core_mixer = 2`, `t4_core_rage_audio = 1` | layout | il layout di `U34mixR` nel preset per giocare | sì (posizione) |
| R15 | `t4_restore_clear_skip` | `render/draw.cpp` `ClearTargetsLocked` | un clear di sola depth e stencil prende il target senza il ripristino e lo disegna solo se non copre tutto il target; se lo copre, il colore è segnato come già ripristinato | sì |
| R16 | `t4_restore_elide` | `RestoreDepthFromColorLocked`, `NoteGta4DepthWordsCopy`, `EnsureDepthWordsLocked` | quando le parole della copia vengono da una resolve della depth **di questo stesso target**, invariato da allora (generazione, scritture, estensione dalla (0,0)), il passaggio della depth è tolto: lo stencil come prima (0 fuori, 0xFF dentro con un clear, 0x80 dove la depth è 0 con il passaggio a depth 0) | quasi: il target tiene la sua depth, più fine dei 20e4 delle parole |
| R17 | `t4_color_handover_off` | `banjo_renut_tuning.cpp` `ColorHandOverOn` | hand-over di colore spento mentre il gioco gira (U34: ~1.900 a 10 s, tutti disegnati dopo) | sì (percorso della base) |
| D3 | `t4_preset_u35`, `t4_bench_plan_u35`, `t4_bench_scene_u35` | `t4_bench.cpp` | la NRO U35 legge le sue righe, la U34 le ignora: un toml solo per A/B/A | — |

Preset: `U35base` = U25audio (il comportamento della NRO U34), `U35safe` = layout `U34mixR` + R15, `U35aggr` = U35safe
+ R16, `U35nohand` = U35safe + R17. Tutte le chiavi nuove sono spente di default nel codice (`config_check diff --from
ad9ecb8`: 6 chiavi aggiunte, **0 default effettivi cambiati**).

Perché R16 è l'esperimento aggressivo: tocca il percorso che decide l'illuminazione (lo stencil del ripristino è quello
che il passaggio ambientale e le luci testano, U13) e salta un lavoro che il gioco chiede esplicitamente. La condizione
è stretta (stessa superficie, nessuna scrittura dalla resolve, estensione coperta) e il contatore nel log dice quante
volte vale; se non vale mai, la fascia `U35aggr` è uguale a `U35safe` e lo si legge nel log, non a vista. Limite noto:
un pixel con depth > 0 ma parola 0 (oltre il limite dei 20e4, il cielo lontanissimo) prende 0xFF invece di 0x80.

PGO e modifiche: il profilo di GCC (`-fprofile-use`, `--param=profile-func-internal-id` 0) cerca ogni funzione per
nome, non per riga: le righe aggiunte non tolgono il profilo alle altre; lo perdono solo le funzioni il cui grafo cambia
(`ClearTargetsLocked`, `RestoreDepthFromColorLocked`, `NoteGta4DepthWordsCopy`, `EnsureDepthWordsLocked`,
`ColorHandOverOn`, `OnGameFrame`: nessuna è tra le calde). `GatherTargetsWords` non è stata toccata apposta.

### 21.5 Stime [stima, nessuna misura]

| intervento | GPU | CPU | ms/frame atteso |
|---|---:|---:|---:|
| T6 (misurato in U34) | — | core 0-2 −15 punti | −6,5 % (misura di un segmento) |
| R15 | 0 … −2 ms (se i clear delle ombre coprono il target) | trascurabile | 0 finché il frame è della CPU |
| R16 | 0 … −2 ms (se la provenienza vale) | trascurabile | 0 finché il frame è della CPU |
| R17 | 0 … −1 ms (meno copie a metà passaggio, meno barriere) | qualche decimo di ms | 0 … −1 % |

Onestamente: R15-R17 tolgono lavoro alla GPU, che oggi **non** è sul percorso critico (61 contro ~44-49 ms); il loro
guadagno si vedrà nel `gpu_ms` del CSV subito, negli fps solo quando la CPU scenderà sotto la GPU. La U35 può
ragionevolmente portare 16,4 → ~17,5 fps (T6) con la GPU ~1-3 ms più leggera; non i 24 fps.

### 21.6 Test e build [PC, Switch toolchain]

- `run_all`: **PASS 11/11** dopo ogni commit (`test_bench_plan` con i quattro preset U35). `config_check check` sui tre
  toml U35: PASS (0 errori, 0 avvisi); `config_check diff --from ad9ecb8`: 6 chiavi aggiunte, 0 default effettivi cambiati.
- Build `tools\ultimate\build_switch.bat pgo` (`THEFT4_BUILD_LABEL=u35`, `THEFT4_NRO_NAME="Theft4-NX U35 - PGO"`,
  `THEFT4_SWITCH_JOBS=1`, `THEFT4_VS_ROOT=D:\Microsoft Visual Studio`, `THEFT4_PYTHON=D:\Python\python.exe`; commit
  `db3156a`): incrementale, 23 passi, **22 compilati senza errori** (tra cui `render/draw.cpp`, `surfaces.cpp`,
  `banjo_renut_tuning.cpp`, `t4_bench.cpp`, `gta4_debug_options.cpp`). Il passo 23 (il link LTO, ~1 h) è stato fermato
  da Claude Code per memoria del PC insufficiente, come in U34 (§19.4). **Ripresa** (stesso script, 8 passi: lo stamp, la
  versione e il link; nessun oggetto ricompilato): link LTO finito, `exit 0`, nessun avviso di profilo non
  corrispondente; stamp `47d6c35822ca+u35` (sopra `db3156a` solo documentazione). Log: `out\u35\build-pgo.log`
  (`build-pgo-first.log` la prima parte).
- **NRO B** [PC, verificata sul file]: `theft4-ultimate-u35-pgo.nro`, **71.440.581 byte**, SHA-256
  `2f33f30ccf1aaaa9a17679759df929fba2bc72e405fae4bc75f0ab99bb31f304` (uguale a `renut.nro` della build), NACP
  "Theft4-NX U35 - PGO" / "Theft4-NX" / `0.7.0-u35`, LTO + PGO use; 33 shader host, pacchetto GLSL 2.017.600 byte,
  cache DKSH `uam110-sw8-bnx4`. L'ELF contiene lo stamp, `t4_restore_clear_skip`, `t4_restore_elide`,
  `t4_color_handover_off`, `t4_bench_plan_u35` e i nomi dei preset U35. Manifest `ultimate-manifests/switch-u35pgo.json`.
- Pacchetto `out/console-runs/u35` (`assemble_u35.py`): A = U34 PGO (`f25f3cd3…`), B = U35; toml COPY_TO_SD / EXTRA /
  GIOCARE (`config_check` PASS), ELF e mappe in `elf-A` / `elf-B`, `LEGGIMI-U35.txt` con byte e SHA-256.
- Dopo il link: `package_switch.py --build ultimate/app/out/switch-pgo --out out/console-runs/u35pgo-base --manifest
  docs/switch-port/ultimate-manifests/switch-u35pgo.json`, poi `tools/ultimate/run_packages/u35/assemble_u35.py`
  (controlla nomi NACP diversi, LTO e PGO in entrambe, scrive `LEGGIMI-U35.txt` con byte e SHA-256).

### 21.7 La prova U35 (pacchetto pronto)

Un solo `gta4.toml` (COPY_TO_SD) per tre avvii, ~25 minuti, clock standard, portatile:
1. **A** (U34 PGO, `f25f3cd3…`): U25audio, U34mixR, U25audio (2:30-5:00).
2. **B** (U35): U35base, U35safe, U35aggr, U35safe, U35base (2:30-6:40); guardare la luce tra 4:10 e 5:00.
3. **A** di nuovo.
Facoltativo EXTRA (B): U35safe, U35nohand × 2. Da leggere: ms/frame, p95/p99, `gpu_ms` per segmento (R15-R17 devono
abbassare il `gpu_ms` di `U35safe`/`U35aggr`), CPU per thread e core, `audio_pct`, e nel `renut_*.log` le righe
`[renut] U35 EDRAM depth restores` / `t4_restore_elide` (quante volte valgono R15 e R16). Criteri: R15 e T6 nel
default del codice con `gpu_ms` non peggiore, audio ≥ 99,9 %, p95 non peggiore; R16 solo se il contatore è > 0, il
`gpu_ms` scende e la luce è uguale a vista.

### 21.8 Stato

| intervento | analizzato | implementato | testato PC | compilato Switch | sulla Switch | misurato |
|---|---|---|---|---|---|---|
| PGO (G6) | sì | U34 | — | sì | sì | **−13,3 %** |
| layout mixR (T6) | sì | U34 (preset) | `test_bench_plan` | sì | sì | **−6,5 %** (un segmento) |
| R15 restore skip | sì | sì | `run_all` | sì (NRO U35) | no | no |
| R16 restore elide | sì | sì | `run_all` | sì (NRO U35) | no | no |
| R17 hand-over off | sì | sì | `run_all` | sì (NRO U35) | no | no |
| D3 toml A/B/A | sì | sì | `config_check` | sì (NRO U35) | no | — |
| XMA, FPCR, layout codice, VS solo posizione | sì | no (già fatto o senza margine, §21.2) | — | — | — | — |

## 22. U36 (2026-11-28): U35 letta (il mixer sul core 3 confermato quattro volte, R15/R16 mai attivi), la base sincronizzata dove serve, SMAA sul composite di GTA IV

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**. Script della lettura: `out/u36/tables.py`.

### 22.1 La sessione U35 [SW, `out/console-runs/u35`, CSV e `renut_*.log` letti]

Avvii A (U34 PGO: U25audio, U34mixR, U25audio), B (U35: U35base, U35safe, U35aggr, U35safe, U35base), A di nuovo, poi
EXTRA (B: U35safe, U35nohand, U35safe). Nessun crash; audio 100 % tranne U34mixR del terzo avvio (99,98 %) e U35nohand
(99,94 %).

| avvio | segmento | ms/frame | p50 | p95 | p99 | max | GPU ms | core 3 |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| A1 | U25audio | 59,61 | 59,65 | 65,53 | 69,41 | 71,77 | 49,84 | 78,9 |
| A1 | U34mixR | 58,57 | 58,54 | 63,41 | 65,17 | 67,98 | 50,10 | 96,9 |
| A1 | U25audio | 61,76 | 61,75 | 68,40 | 71,49 | 77,15 | 49,91 | 79,2 |
| B | U35base | 59,29 | 58,95 | 66,40 | 72,16 | 78,13 | 48,79 | 82,3 |
| B | U35safe | 57,37 | 57,15 | 62,32 | 64,29 | 65,80 | 48,49 | 95,5 |
| B | U35aggr | 58,79 | 58,80 | 63,61 | 65,72 | 68,34 | 48,53 | 95,9 |
| B | U35safe | 59,37 | 59,35 | 63,70 | 66,15 | 68,73 | 48,42 | 94,9 |
| B | U35base | 60,57 | 60,51 | 66,87 | 70,50 | 72,89 | 48,52 | 79,0 |
| A3 | U25audio | 59,18 | 58,99 | 65,64 | 68,39 | 71,85 | 49,30 | 79,8 |
| A3 | U34mixR | 56,69 | 56,45 | 61,49 | 63,98 | 65,80 | 49,23 | 96,2 |
| EXTRA | U35safe | 59,09 | 59,13 | 63,45 | 65,72 | 72,19 | 49,31 | 95,3 |
| EXTRA | U35nohand | 59,79 | 59,23 | 63,79 | 65,47 | **486,53** | **47,90** | 97,0 |
| EXTRA | U35safe | 59,50 | 59,37 | 63,53 | 66,64 | 119,26 | 49,16 | 96,9 |

- **Il mixer sul core 3 (layout `U34mixR`) migliora la distribuzione in ogni avvio in cui c'è** (U34 CPU, A1, A3, B):
  media −6,5 / −3,5 / −4,2 / −2,6 %, **p95 −9,2 / −5,3 / −6,3 / −5,4 %, p99 −9,8 / −7,5 / −6,4 / −8,6 %** contro i
  segmenti di riferimento dello stesso avvio. È l'impressione di "più stabile" dell'utente, misurata: il guadagno sulla
  coda (p95/p99) è più grande e più ripetibile di quello sulla media. Confidenza alta (4 avvii) → **PV**, nel preset
  principale U36.
- **R15 (`t4_restore_clear_skip`) e R16 (`t4_restore_elide`) non sono mai scattati**: il log di B conta 13.001 ripristini
  (~2 a frame), "0 without their depth pass, 0 left out before a whole clear". La differenza U35safe − U35base è tutta
  del layout. GPU 48,5 contro 48,7 ms: nel rumore. → **N** (codice tenuto spento; U36 stampa la provenienza della copia
  nei ripristini per capire perché R16 non vale).
- **R17 (colour hand-over spento): GPU −1,3 ms** (47,90 contro 49,24 della media dei due U35safe dello stesso avvio),
  frame +0,8 % (la CPU decide ancora il frame), un blocco di 486 ms tra 4 e 14 s dopo il cambio (cinque richieste audio
  senza dati: si è fermato tutto il sistema; non attribuibile alla chiave, che agisce solo sulle resolve). Confidenza
  bassa (un segmento) → **CAND**, nel preset U36 per una seconda misura.
- La NRO U35 (U35base) contro la U34 (U25audio) nella stessa sessione: 59,93 contro 60,18 ms: le funzioni modificate
  (profilo PGO perso per loro) non hanno costato nulla di misurabile.
- **Le luci e il rumore:** in nessun log c'è l'ora del gioco; le insegne che si spengono e il rumore che "si attenua e
  torna" non si possono legare ai segmenti con questi dati. Non dichiaro una causa. Fatto verificato utile: SMAA girava
  su **0 frame** (vedi §22.3), quindi nessuna parte del rumore viene da SMAA.

### 22.2 La base di Chansey: cosa c'è dopo il port 254 e cosa entra in U36 [codice, base `origin/main` b724b9f6]

Il nostro ultimo allineamento è il port 254 (U30, `83b7e242`; `tools/ultimate/BASE_COMMIT` dice `3e6ae026`, più
vecchio: i port 236-254 sono entrati a mano). Dopo: 32 commit, port 255-393. `ult_port_sync.py --range` prende solo i
commit "Port N:"; con l'elenco completo (24 commit con codice, `out/u36/ports.json`) la prova a secco dà 229 file
puliti, 214 nuovi, ~100 blocchi in conflitto in ~50 file e 17 file nella forma di GTA IV (gli hook dell'XDK 2.0.6274).
**Trappola trovata:** il commit 264 (katamari-nx 1.0.2) cambia `pgo-inplace/*.gcda`: una sincronizzazione cieca avrebbe
fuso il profilo PGO di Katamari nel nostro. Esclusi sempre.

| port | che cosa | console di chi | decisione U36 |
|---|---|---|---|
| 373 + 387 | dati e bss dell'NRO su blocchi da 2 MB (on) | ssasr-nx −0,35 ms a frame | **integrato** (file della base identico al nostro; il nome del toml adattato a `gta4.toml`) |
| 378 (resolve come clear) | resolve di un target intatto dal clear completo = clear della destinazione | ssasr-nx A/B 302 (esatto) | **integrato** come chiave live, nel preset U36 |
| 283 | i buffer che audout rifiuta riaggiunti invece che persi | blur-nx (crash all'avvio) | **integrato** (merge a tre vie pulito); nei nostri log 0 rifiuti: solo robustezza |
| 255, 257, 272 | risoluzione dinamica per modo | — | escluso: GTA IV a 720p fissi |
| 256 | thread di compilazione sul core 2 | sasrt-nx | escluso: i nostri compile sono già sul core 2 (`t4_core_uam = 2`) |
| 259, 264-267, 278 | file compressi (ZXC, HEVC, Opus), indice VFS, DLC, filmati WMV3 | — | escluso: formati di media che GTA IV non usa (264 tocca anche `pgo-inplace`) |
| 260, 312-318, 377 | giri del render thread (PagesClean, WholeGeometryTry, push delle costanti, delta) | sasrt-nx, deadpool-nx | **rimandati**: cambiano le funzioni più calde del renderer, che la PGO ha ottimizzato (`FastDrawLocked` +22 % di CPU guadagnata con la PGO); vanno presi insieme a un nuovo profilo PGO (U37) |
| 375 | host50: i setter del device in forma ospite | ssasr-nx +3,7 % fps | **rimandato**: dipende dagli hook e dal layout del device di GTA IV (file nella nostra forma), lavoro a mano |
| 376 | submit worker | ssasr-nx −0,9 ms | escluso: sposta lavoro su un altro core (regola 4: i nostri core sono pieni) |
| 379 | membri per riferimento nelle copie | ssasr-nx −0,6 ms | rimandato: rigenera il codice del gioco, cioè tutto il profilo PGO da rifare |
| 270-271, 282 | memoria (break sotto il lock di malloc, riserva CPU, pin GPU ritentati) | sasrt-nx, blur-nx | rimandati: conflitti in `surfaces.cpp`, `plume_deko3d.cpp`, `blur_small_alloc.cpp`; nessun crash di questo tipo nei nostri log |
| 268, 275, 280, 285 | tiling predicato (gemelli di tile) | Katamari, banjo | escluso: GTA IV disegna già una volta i frame a tile (hook EndTiling nostri) |
| 284-311 (asura), 334-369 (dmc, pokersmash), 319-333 | correzioni di altri giochi, tutte spente di default o di formati/salvataggi | — | da rivedere una per una in U37 con il nuovo profilo; nessuna con una misura GPU/CPU su un gioco come GTA IV |
| 370-371, 380-386, 388-393 | strumenti, censimenti, prompt, guardia del layout | — | escluso per ora (nessun effetto a runtime o spento) |

Onestamente: la U36 **non** è una sincronizzazione completa con la base. Lo è per le tre voci con una misura o una
correzione chiara e un costo di integrazione piccolo. Il resto richiede un ciclo con un nuovo profilo PGO (U37: build
`pgogen` → sessione di gioco di ~10 minuti → build `pgo`), perché tocca proprio le funzioni dove la PGO ha dato il −13 %.

### 22.3 SMAA e MSAA [codice + log]

- `banjo_renut_smaa` era **true** ma `banjo_renut_smaa_after_ps` era il composite di N&B (`981A6A58F2ABFA42`): in ogni
  log GTA IV "SMAA (banjo_renut_smaa ...): 0 frames". GTA IV giocava senza anti-aliasing.
- Il composite finale di GTA IV è `CC0C2F3146CCC96E` (doc 20 §2.18: tone mapping con la luminanza 1x1 e le prese del
  bloom, un draw a frame, prima dell'HUD). U36: `banjo_renut_smaa_after_ps = "CC0C2F3146CCC96E"`, `banjo_renut_smaa`
  **false** di default (nessun cambio d'immagine senza il preset). SMAA gira subito dopo quel draw (`draw.cpp`, il
  percorso completo; `smaa.cpp` `SmaaRunLocked`: una volta a frame, sul target del composite se RGBA8/BGRA8/RGBA16F),
  **prima dell'HUD**; la riga dei 10 s dirà quanti frame. `banjo_renut_smaa` è letta a ogni frame: il preset `U36smaa` la
  accende dentro l'avvio, così il `gpu_ms` di SMAA si misura contro U36 nello stesso avvio.
- Effetto collaterale verificato nel codice: il composite in lista passa sul percorso completo (un draw a frame) e
  segna `g_composite_seen` (la scala dell'UI: a 720p fissi in portatile non cambia nulla; agganciato non verificato).
- MSAA: GTA IV chiede MSAA (G-buffer 2x in tre tile, viste 4x: log "resolve of a 640x360 4x view"); `msaa_level = 1`
  lo toglie. `msaa_level` è letto all'avvio: la prova MSAA 2x è un avvio a sé (facoltativo), con un avviso nel LEGGIMI
  (mai provato con questo renderer sulla console).

### 22.4 Gli interventi U36 [implementato; PC: test; Switch: build]

| ID | dove | prima | dopo | chiave |
|---|---|---|---|---|
| T6 | layout (preset) | mixer sui core 0-2, RAGE preferisce il core 3 | mixer solo sul core 3, RAGE sui core 0-2 | preset U36 |
| R17 | `banjo_renut_tuning.cpp` `ColorHandOverOn` | resolve lasciate nell'immagine e disegnate dopo | disegnate alla resolve | `t4_color_handover_off` (U36) |
| U1 | `sdk/src/ui/switch_code_blocks.cpp` `Apply` | testo e dati in sola lettura su blocchi da 2 MB | anche .data/.bss (35 MB di copia nello heap) | `ssasr_code_blocks_data` (true; `= false` nel toml) |
| U2 | `render/draw.cpp` `DrawResolveCopy` → `SsasrResolveAsClearLocked` | ogni resolve di colore una copia | resolve di un target intatto dal clear a 0/1 = clear | `ssasr_resolve_cleared_as_clear` (U36) |
| U3 | `sdk/src/audio/switch/switch_audio_system.cpp` `FillAndAppend`, `RetryUnappended` | buffer rifiutato perso per sempre | riaggiunto ogni 5 ms | sempre |
| S1 | `banjo_renut_tuning.cpp` | SMAA su 0 frame | SMAA dopo `CC0C2F3146CCC96E` quando acceso | preset U36smaa |
| D4 | `RestoreDepthFromColorLocked` | log dei primi 8 ripristini | anche 1 su 2000, con la provenienza della copia | — |

Esclusi dalla U36 per i dati: R15 e R16 (0 attivazioni), FPCR modo 3 (A10, nessun guadagno).

### 22.5 Stime [stima]

T6 è misurato (−2,6 … −6,5 % media, −5 … −9 % p95); R17 −1,3 ms di GPU (un segmento); U1 −0,35 ms in ssasr-nx (un altro
gioco); U2 e SMAA non misurati. Con la CPU ancora a ~57-59 ms e la GPU a ~48 ms, la U36 può dare ~17-17,5 fps e una coda
più stretta; **non 24 fps**. Il lavoro grosso che resta è nel renderer caldo (U37, con nuovo profilo PGO) e nella GPU
(ripristini ~2 a frame, resolve, ombre).

### 22.6 Test, build, pacchetto [PC, Switch toolchain]

- `run_all`: **PASS 11/11** (`test_bench_plan` con U36base / U36 / U36smaa). `config_check diff --from 805c13c`: 2 default
  effettivi cambiati (`banjo_renut_smaa` true → false, `banjo_renut_smaa_after_ps` → `CC0C2F3146CCC96E`, rivisti, snapshot
  aggiornato), 3 chiavi aggiunte. `config_check check` sui tre toml U36: PASS.
- Build `build_switch.bat pgo` incrementale (15 passi, `THEFT4_BUILD_LABEL=u36`), link LTO finito, `exit 0`, nessun
  avviso di profilo non corrispondente. Stamp `843fa169834c+u36`.
- **NRO B** [verificata sul file]: `theft4-ultimate-u36-pgo.nro`, 71.465.157 byte, SHA-256
  `30b9304c356f630b91192ac622d2f7bb8c440fa0c7ba17c11df266403970b807` (uguale a `renut.nro` della build), NACP
  "Theft4-NX U36 - PGO" / `0.7.0-u36`, LTO + PGO use. L'ELF contiene lo stamp, `ssasr_code_blocks_data`,
  `ssasr_resolve_cleared_as_clear`, `CC0C2F3146CCC96E`, `U36smaa`, le righe "and data" / "data left" del codice dei blocchi
  e il nome `gta4.toml` nel percorso del toml. Manifest `ultimate-manifests/switch-u36pgo.json`.
- Pacchetto `out/console-runs/u36` (`tools/ultimate/run_packages/u36`): A = U34 PGO (`f25f3cd3…`), B = U36; COPY_TO_SD
  (A: U25audio, U34mixR, U25audio; B: U36base, U36, U36smaa, U36, U36base; da 120 s), MSAA (B, `msaa_level = 2`, U36
  × 2), GIOCARE (A U25audio, B U36), `LEGGIMI-U36.txt` con byte e SHA-256.
- **Non verificato sulla console:** tutto il §22.4 tranne T6. Primo rischio: l'avvio con i dati su blocchi da 2 MB (il
  LEGGIMI dice come spegnerli con `ssasr_code_blocks_data = false`).

## 23. U37 (2026-11-28): U36 letta, il port 260 della base, il tiled cache di Maxwell e la decompressione lazy della depth dal vivo, un NRO per rifare la PGO

### 23.1 La sessione U36 [SW, `out/console-runs/u36`, CSV, segmenti, `renut_*.log`, `rex_profile*.log` letti]

Cinque `renut_*.log` (cinque avvii) e undici segmenti nel CSV:

| log | avvio | ora | segmenti | note |
|---|---|---|---|---|
| `renut_001.log` | A (`9cea638bd445+u34pgo`) | 23:14:26 | nessuno completo | un segmento iniziato alle 23:16:56, chiuso prima della fine: avvio con il problema ai controller |
| `renut_002.log` | A | 23:17:42 | nessuno | 1.007 byte: chiuso dopo ~10 s |
| `renut_003.log` | **A, il riferimento** | 23:18:09 | 1-3 (23:20:21-23:22:49) | il primo avvio rimasto 4:40 in strada |
| `renut_004.log` | B (`843fa169834c+u36`) | 23:23:17 | 4-8 | |
| `renut_005.log` | A di nuovo | 23:29:51 | 9-11 | la A finale del piano A/B/A |

Nel CSV non c'è nessun segmento dei due avvii falliti (il benchmark scrive una riga solo a segmento finito): i
segmenti 1-3 sono solo di `renut_003`, senza mescolare avvii.

| seg | avvio | preset effettivo | fps | ms | p95 | p99 | GPU | render | draw | core 0-3 % | audio |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A1 | U25audio | 16,77 | 59,62 | 65,41 | 68,62 | 49,22 | 25,43 | 3261 | 94/87/89/79 | 100 |
| 2 | A1 | U34mixR | 17,33 | 57,69 | 61,96 | 63,79 | 49,26 | 25,00 | 3155 | 92/84/82/96 | 100 |
| 3 | A1 | U25audio | 16,75 | 59,72 | 66,02 | 68,83 | 48,70 | 23,95 | 3051 | 93/87/89/78 | 100 |
| 4 | B | U36base | 16,95 | 58,99 | 65,60 | 68,67 | 49,99 | 24,46 | 3294 | 94/88/90/80 | 100 |
| 5 | B | U36 | 17,18 | 58,22 | 62,40 | 65,41 | 49,95 | 23,95 | 3196 | 92/84/82/96 | 100 |
| 6 | B | U36smaa | 16,79 | 59,56 | 64,03 | 65,65 | **52,72** | 23,71 | 3091 | 92/83/82/96 | 100 |
| 7 | B | U36 | 16,63 | 60,14 | 64,72 | 66,98 | 49,87 | 23,24 | 3065 | 92/84/82/96 | 100 |
| 8 | B | U36base | 15,92 | 62,81 | 69,71 | 73,71 | 49,39 | 22,61 | 2968 | 94/87/88/79 | 100 |
| 9 | A3 | U25audio | 17,51 | 57,10 | 63,04 | 66,03 | 49,27 | 25,11 | 3199 | 94/87/89/79 | 100 |
| 10 | A3 | U34mixR | 18,07 | 55,33 | 59,80 | 62,09 | 48,93 | 24,65 | 3106 | 91/84/81/96 | 100 |
| 11 | A3 | U25audio | 16,74 | 59,73 | 66,46 | 71,39 | 48,77 | 23,69 | 3031 | 94/87/88/79 | 100 |

- **I preset sono stati applicati:** le opzioni stampate all'inizio di ogni segmento cambiano esattamente come previsto
  (seg 5: mixer 0→2, RAGE Audio 3→1, hand-over off, resolve-come-clear on; seg 6: solo SMAA; seg 7: SMAA di nuovo off;
  seg 8: tutto come seg 4). Tutte le chiavi dei preset sono live (lette a ogni uso o a ogni frame); MSAA (`msaa_level`)
  è l'unica letta all'avvio, ed è fuori dai preset.
- **Mixer sul core 3 (quinta e sesta conferma):** A1 −3,3 % ms (p95 −5,7 %, p99 −7,2 %), A3 −5,3 % (p95 −7,6 %, p99
  −9,6 %), B (U36 contro U36base, coppie simmetriche) −2,8 % (p95 −6,1 %, p99 −7,0 %). Sei avvii su sei a favore.
- **NRO U36 contro U34 (stesse fasce orarie):** 2:00 58,99 contro 59,62 ms (−1,1 %), 2:50 58,22 contro 57,69 (+0,9 %):
  uguali entro il rumore. I dati e il bss su blocchi da 2 MB (port 373/387) non danno una differenza misurabile.
- **Il picco a 2:50 e il 4:30 che non lo ripete:** seg 5 e seg 7 hanno opzioni identiche (diff vuoto a parte SMAA, spento
  di nuovo) e la GPU uguale (49,95 / 49,87 ms); cambia il gioco: i draw scendono in tutto l'avvio (3294 → 2968), il frame
  sale (58,99 → 62,81 ms tra i due U36base, +3,8 ms). La stessa deriva c'è nella A3 (57,10 → 59,73 ms tra i due
  U25audio, +2,6 ms), non nella A1 (59,62 → 59,72). I segmenti 7-8 (4:30-6:10) sono più tardi di qualsiasi segmento
  della A (che finisce a 4:30). Clock fissi per tutta la sessione (CPU 1020, GPU 460,8 MHz in ogni riga di
  `rex_profile`), SoC 46-52 °C: niente limitazione termica. **Conclusione: il picco a 2:50 è reale nel segmento ma non
  è attribuibile a U36; il calo dopo 4:30 è una deriva della scena dentro l'avvio (misurata anche in A3), con causa non
  determinabile dai log** (nessuna ora del gioco, campionatore spento). Per questo U37 usa un piano simmetrico.
- **Resolve-come-clear (port 378):** 0 eventi (il contatore scrive la prima occorrenza: nessuna riga). **Hand-over
  spento:** GPU 49,95 contro 49,99 ms (seg 5 contro 4): il −1,3 ms della U35 non si ripete. Nessuno dei due è vantaggioso
  in GTA IV: U37fast li lascia fuori; U37risk tiene l'hand-over spento come variabile.

### 23.2 SMAA e MSAA [codice + log]

- **SMAA viene applicato davvero:** la riga `[renut] SMAA (banjo_renut_smaa, ...)` dice 132 / 169 / 171 / 167 / 167
  frame ogni 10 s nel seg 6 (tutti i frame; 0 prima e dopo). Percorso nel codice: `CompositePs` riconosce
  `CC0C2F3146CCC96E` (le varianti della pipeline nel `deko3d_variants.txt` della sessione: `targets 1 format0 10`,
  cioè R16G16B16A16_FLOAT, un formato che `SmaaRunLocked` accetta), `draw.cpp` lo chiama subito dopo il draw del
  composite e prima di qualsiasi draw successivo (l'HUD), una volta a frame; i tre passaggi scrivono il target del
  composite (rosso, verde e blu); nessun passaggio successivo lo riscrive per intero (il resolve verso il front buffer lo
  copia). **Costo: GPU +2,8 ms** (52,72 contro 49,9), frame invariato (la CPU limita). Perché non si vede: da
  dimostrare. Ipotesi (non verificata): il target è un 16F e i valori potrebbero non essere nello spazio gamma per cui
  la soglia di luma 0,1 di SMAA è fatta, quindi pochi bordi trovati. U37: il segmento U37smaa salva ogni 15 s le due
  immagini (`banjo_renut_diag_smaa_compare_s = 15`, `capturas/smaa_NNN_off.tga` e `_on.tga`) e il log scrive quanti
  pixel SMAA ha cambiato. SMAA resta fuori dal preset principale.
- **MSAA 2x viene applicato ai target ma non migliora l'immagine finale in modo visibile:** `msaa_level` lo legge
  `surfaces.cpp` alla creazione dei target e può solo abbassare i campioni che GTA IV chiede; con 1 (il default della
  prova) i target MSAA del gioco sono a 1 campione, con 2 il G-buffer resta 2x. La lista delle pipeline cresce (2,21
  contro 1,95 MB) e la GPU sale a 53,0 / 53,8 ms contro 49,9 (+3,1 / +3,9 ms, un avvio a parte). GTA IV fa la luce in
  differita sul G-buffer risolto: i bordi della geometria guadagnano poco. **Escluso:** costo senza beneficio visibile.

### 23.3 La base: cosa entra in U37 [codice, base `origin/main` b724b9f6]

- **Port 260 (base 1a886e40, sasrt-nx's render-thread rounds 2-4): integrato.** Merge a tre vie di `render_thread.cpp`,
  `draw.cpp`, `surfaces.cpp/.h`, `sasrt_gpu_round.cpp/.h`, `xmemory.cpp/.h`: pulito tranne un blocco in
  `RenderStateIdLocked`, risolto tenendo la parola della firma con il gamma e il bias dei target di Theft4 (U18,
  `sig[7]`) in tutte e due le funzioni di hash (la CRC32C della base già la include; nella moltiplicazione 7 → 8 parole).
  13 elementi, ognuno con la sua chiave, accesi come nella base: drop throttle, coda NEON di PagesClean, prefetch del
  ring, memo della leggibilità (con la generazione degli accessi della SDK), memo delle texture a due vie, repeat ring,
  bitmap degli export, memo degli alias di colore, memo delle superfici a 256, depth bias, push uniti, id dello stato con
  CRC32C, export sul fast path. Misura della base: 1-3 % del render thread a round (altro gioco). Esclusi dallo stesso
  commit i port 256-259 (core dei compile, carry della DRS, stub, codec dei media); tolta la funzione del 257 rimasta
  senza chiamante.
- **Port 316 (deadpool, render thread):** dentro il commit unico 284-333 (0b55adf1): non separabile in questo ciclo.
- **Port 375 (host50) e 377 (loads):** 866b3dc8 ha 28 blocchi in conflitto nella prova a secco (draw.cpp 6, queued.cpp 5, switch_code_blocks.cpp 4, ...) e il 375
  dipende dagli offset del device del gioco di ssasr: rimandati, non dichiarati fatti.
- **Port 270-271 (memoria):** un blocco in conflitto in `surfaces.cpp`; **282:** due (`blur_small_alloc.cpp`,
  `plume_deko3d.cpp`). Sono correzioni di robustezza della memoria (nessun errore di memoria nei log U34-U36): rimandati.

### 23.4 Gli interventi U37 [implementato; PC: test; Switch: compilato]

| # | file / funzione | prima | dopo | perché | rischio |
|---|---|---|---|---|---|
| P1 | port 260 (sopra) | i 13 elementi assenti | accesi in ogni preset della NRO B | CPU del render thread | medio: codice nuovo nel percorso caldo, profilo PGO non suo |
| G1 | `sasrt_gpu_round.cpp` `LatchNow` / `RefreshEffective` / `PollT4Live`, `banjo_renut_tuning.cpp` `StatsRenderThreadFrame` | `sasrt_gpu_tiled_cache` e `sasrt_gpu_lazy_depth_resolve` solo dal toml all'avvio (spenti) | latched disponibili, accesi dal vivo da `t4_gpu_binning` / `t4_gpu_lazy_depth` una volta a frame sul render thread (dove l'A/B applica le sue metà) | G-buffer e luci additive sono il caso del tiled cache (tw2de_nx: GPU 40,4 → 36 ms, +5 % fps; vivapinata-nx più lento: va misurato sul gioco) | alto: mai visto su GTA IV; spento di default |
| S2 | `gta4_debug_options.cpp/.h`, `bench_plan.h` | preset fino a U36smaa | U37base (31) = U25audio, U37fast (32) = U34mixR, U37risk (33) = U37fast + G1 + hand-over spento, U37smaa (34) = U37fast + SMAA | il piano della prova | — |
| T1 | pacchetto | — | piano B simmetrico (risk, base, fast, base, risk, smaa) prima della A; catture SMAA | la deriva dentro l'avvio misurata in U36 | — |

Profilo PGO: la NRO B usa il profilo della U33 (`ultimate/pgo-inplace`, 562 oggetti). Le funzioni che il port 260 ha
cambiato perdono il loro profilo (GCC lo scarta per il checksum del CFG, `-Wno-coverage-mismatch`); le altre lo
tengono (il profilo è per nome). Per questo il pacchetto porta anche **la NRO di addestramento** (`build_switch.bat
pgogen`, stesso commit): 12-15 minuti di gioco in strada scrivono `pgo/banjo_pgo_<N>.stream`, `ultimate/tools/pgo_merge.py`
li fonde nel profilo nuovo, e il ciclo successivo compila con quello.

### 23.5 Stime [stima, nessuna misura]

- P1: −0,5 / −1 ms di CPU del render thread su ~24 ms (1-3 % a round, tre round, misura di un altro gioco); sul frame
  meno, finché i core restano pieni.
- G1: da −0 a −5 ms di GPU (tw2de −10 %, vivapinata peggio); sul frame conta solo quando la CPU scende sotto la GPU, ma
  riduce anche la banda della memoria condivisa con la CPU.
- 24 fps: non raggiungibili con questa build. CPU ~57-59 ms e GPU ~49 ms a frame: servono −17 ms di CPU **e** −8 ms di GPU.

### 23.6 Test, build, pacchetto [PC, Switch toolchain]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 31-34). `config_check`: PASS, 0 avvisi; dalla U36 (0a0a907) **15 chiavi nuove** (i 13 `sasrt_rt*` del port 260, on; `t4_gpu_binning`, `t4_gpu_lazy_depth`, off), **0 default effettivi cambiati**; snapshot aggiornato. I due toml del pacchetto: PASS.
- **NRO B** (`build_switch.bat pgo`, 410 passi, il link LTO compreso; 0 avvisi di profilo non corrispondente): `57f17eb5f279+u37`, 71.571.653 byte, SHA-256 `71221dcf22017e361febc432e8d0f1123e6ab66c3797f7a2d9162786588049aa`, NACP "Theft4-NX U37 - PGO", `0.7.0-u37`, LTO e `BANJO_PGO=use` (il profilo U33). Nell'ELF: lo stamp, `t4_gpu_binning`, `t4_gpu_lazy_depth`, `U37risk`, `U37smaa`, `sasrt_rt4_state_id_crc`, la riga "U37 live GPU items".
- NRO A: la U34 PGO, `9cea638bd445+u34pgo`, SHA-256 `f25f3cd36ad9e8d6f9935b3b18798d602b6dad6e4bb9b9281b637a12319b625f`.
- **NRO T** (`build_switch.bat pgogen`, stesso commit, senza LTO, `BANJO_PGO=generate`): `57f17eb5f279+u37pgogen`, 100.083.909 byte, SHA-256 `24b35ff12d8e970a25bf3488d2994d905d1aa8c2223c7d1be96b2b66f7059540`, NACP "Theft4-NX U37 - PGO training", `0.7.0-u37pgogen`.
- Pacchetto `out/console-runs/u37` (`tools/ultimate/run_packages/u37/assemble_u37.py`, toml da `make_tomls.py`): COPY_TO_SD (A, B, il toml della prova), GIOCARE, PGO_TRAINING, `LEGGIMI-U37.txt`, `SHA256SUMS.txt`, `package.json`; manifest `ultimate-manifests/switch-u37pgo.json`.
- **Non verificato sulla Switch:** niente di U37. Rischi: il tiled cache sull'immagine di GTA IV (U37risk), il port 260 nel percorso caldo, il profilo PGO vecchio per le funzioni cambiate.

### 23.7 La prova U37 (pacchetto pronto)

Un toml per due avvii, B prima: B `U37risk, U37base, U37fast, U37base, U37risk, U37smaa` (2:00-7:00, coppie
simmetriche contro la deriva; catture SMAA ogni 15 s nell'ultima fascia), poi A `U25audio, U34mixR, U25audio`.
Facoltativo, dopo: 12-15 minuti di gioco con la NRO T per il profilo PGO nuovo. Se U37risk rompe l'immagine o
si blocca, il LEGGIMI dice quale riga cambiare per tornare a U37base/U37fast.

## 24. U38 (2026-11-29): U37 e la sua sessione di addestramento lette, lo streaming affamato sul core 3, il minuto prima del disclaimer, un profilo PGO nuovo

### 24.1 La sessione U37 [SW, `out/console-runs/u37`, CSV, segmenti, `renut_*.log`, `rex_profile*.log` letti]

Tre avvii: B `renut_001.log` (11:18:59-11:27:05, `57f17eb5f279+u37`), A `renut_002.log` (11:29:24-11:34:07, U34 PGO),
T `PGO_TRAINING/logs/renut_001.log` (11:37:32-11:52:26, `57f17eb5f279+u37pgogen`). **La cartella `u37/MSAA` indicata
nel prompt non esiste** (nessuna prova MSAA in U37, come da piano). Nessun avvio fallito nel CSV.

| seg | avvio | preset effettivo | fps | ms | p95 | p99 | GPU | render | draw | core 0-3 % | audio |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | B | U37risk | 17,46 | 57,26 | 60,61 | 63,35 | 51,70 | 28,65 | 3247 | 91/85/81/95 | 100 |
| 2 | B | U37base | 16,72 | 59,82 | 65,94 | 70,30 | 49,81 | 27,64 | 3129 | 93/87/89/79 | 100 |
| 3 | B | U37fast | 16,49 | 60,66 | 65,45 | 68,26 | 50,04 | 27,42 | 3040 | 92/85/83/97 | 99,95 |
| 4 | B | U37base | 15,83 | 63,19 | 69,34 | 72,94 | 49,72 | 26,82 | 2971 | 94/87/89/79 | 100 |
| 5 | B | U37risk | 16,72 | 59,80 | 64,06 | 66,19 | 51,06 | 26,67 | 2920 | 91/84/83/94 | 100 |
| 6 | B | U37smaa | 16,47 | 60,71 | 65,05 | 67,43 | 52,80 | 26,14 | 2850 | 91/83/82/96 | 100 |
| 7 | A | U25audio | 16,68 | 59,94 | 66,28 | 68,92 | 49,44 | 25,47 | 3259 | 94/88/89/80 | 100 |
| 8 | A | U34mixR | 17,82 | 56,13 | 61,08 | 62,74 | 48,95 | 24,98 | 3132 | 91/84/83/96 | 100 |
| 9 | A | U25audio | 16,28 | 61,43 | 69,03 | 71,78 | 48,68 | 23,50 | 3018 | 95/88/90/81 | 100 |

- **Preset applicati:** le opzioni stampate a ogni segmento cambiano come previsto (seg 1 e 5: binning, depth lazy,
  hand-over off, mixer 2 / RAGE Audio 1; seg 6: solo SMAA in più di U37fast).
- **Coppie simmetriche (B, centrate sul seg 3):** U37risk 58,53 ms contro U37base 61,51 (**−4,8 %**, p95 −7,8 %);
  U37fast 60,66 (−1,4 %, p95 −3,2 %). GPU: U37risk 51,38 contro 49,77 ms (**+1,6 ms**): il tiled cache costa GPU, non
  ne fa risparmiare; il guadagno del frame viene dalla parte CPU (hand-over spento o variazione). SMAA: GPU +2,8 ms
  (52,80), frame invariato.
- **A (U34):** U34mixR −7,5 % (p95 −9,7 %) contro la media dei due U25audio: settima conferma del mixer sul core 3.
- **NRO U37 contro U34 alla stessa ora e con lo stesso preset:** non c'è una fascia con lo stesso preset alla stessa
  ora; i due riferimenti (B 59,82/63,19, A 59,94/61,43) sono uguali entro la deriva: **port 260 + profilo U33 = U34**.
- **Worker:** task worker 49-53 % in tutto (tre thread), RAGE Audio 25-38 %, streamer 0,1-1,9 %, mixer 46-49 %.
- **Avvio di B: il "minuto"** è misurato. `renut_001.log`: 11:18:59 inizio, **52,1 s di silenzio** nel log dentro la
  lettura della cache DKSH (`deko3d_shaders.bin`, 9373 varianti, 23,7 MB), primo frame 11:19:58; poi ~55 s di schermata
  di caricamento a 60 fps; gioco da ~11:20:55. A e T, subito dopo: la stessa lettura 2,6 s. Causa nel codice:
  `LoadCache` faceva un `fseek` e tre `fread` piccoli per record, e ogni `fseek` svuota il buffer di stdio: 9373
  letture SD sparse, ~5,5 ms l'una a SD fredda (prima esecuzione della sessione), 0,28 ms dopo. **Il piano di U37 partiva
  quindi dopo ~64 s di gioco, non 120**: i 120 s si contavano dal primo frame (logo e caricamento compresi).

### 24.2 Streaming [SW: righe `[io]` dei tre log; codice: `host_path_file.cpp`, `gta4_threads.cpp`, preset]

La catena, con dove i log la misurano:
1. **Richiesta** (thread principale di GTA IV, la coda di pgStreamer): non misurata.
2. **Lettura SD** (i due thread `[RAGE] pgStreamer::Worker`, `NtReadFile` → `HostPathFile::ReadSync` → `pread`):
   misurata (`[io] 15 s`: letture, MB, ms dentro le letture, la peggiore; `SLOW` > 8 ms; `(REREAD)`).
3. **Decompressione LZX** (stesso thread streamer): CPU dello streamer 0,1-1,9 % di un core nei segmenti B e A.
4-6. **Elaborazione, allocazione, preparazione** (stesso thread, poi il thread principale): non misurate.
7. **Upload GPU**: Renut carica una texture al primo uso (hash della memoria guest): `textures: 599 checks proven, 8
   hashed`, nessuna attesa.
8. **Attivazione nel mondo** (thread principale): non misurata.

Cosa dicono i numeri:
- **Il collo di bottiglia è l'attesa dentro le letture, non la banda né la decompressione.** In strada il gioco legge
  poco (2-12 MB ogni 15 s, 0,2-0,8 MB/s) ma con **~8 ms per lettura** da 32 KB (B 11:24:07: 220 letture, 8 MB, 1868 ms;
  A 11:33:17: 392, 12,2 MB, 3080 ms). Lo streamer usa poca CPU: aspetta.
- **Il 67-77 % delle letture è sequenziale** (`[io] ranges: ... sequential`), il **20-80 % dei byte è riletto**
  (`already read before`), ma la finestra di read-ahead non serve nulla in gioco (`window: 0 hits / 0 fills / 300
  direct`): le finestre si decidono all'apertura con un limite di 16, il gioco tiene aperti i suoi archivi per tutta la
  sessione, e i primi 16 file aperti all'avvio hanno preso tutti i posti tenendoli anche dopo che l'audit li aveva spenti.
  La cache per intervalli (64 MB) ha una soglia di 256 KB: le letture da 32 KB non ci entrano (`47 below the floor`).
- **Lo streamer affamato sul core 3.** Il layout CPU+audio (alla base di U25audio e di tutti i preset successivi) mette
  lo streamer sul core 3 (chiave 2) a 0x3B, con disk cache, path server, log, uam e lavori di Renut; U34mixR ci ha
  aggiunto il mixer (0x2D, metà core). Sul core 3 i thread di gioco a 0x3B non sono a tempo (la priorità di preemption è
  quella di sistema): la ripresa di una lettura aspetta qualunque 0x3B in corsa e il mixer. Misura, la stessa fase (il
  caricamento della strada e i due intervalli da 15 s dopo): **B (U37risk, mixer sul core 3) 77,7 / 19,3 / 24,9 MB in
  4356 / 5431 / 5272 ms, peggiori 69 / 236 / 355 ms; A (U25audio, mixer fuori) 87,6 / 23,0 / 40,9 MB in 4191 / 1929 /
  3530 ms, peggiori 40 / 32 / 29 ms**: dopo il caricamento B impiega 212-281 ms per MB, A 84-86 (circa tre volte meno),
  e le letture peggiori di B sono 7-12 volte più lunghe.

**L'addestramento PGO (T), 15 minuti:**

| seg | preset | fps | ms | p95 | over 100 ms | GPU | render | draw | core 3 % | audio |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | U37risk | 11,03 | 90,66 | 113,20 | 130 | 50,89 | 77,66 | 3912 | 99,6 | 81,46 |
| 2 | U37base | 8,98 | 111,41 | 135,69 | 311 | 40,86 | 63,38 | 2999 | 95,3 | 99,95 |
| 3 | U37fast | 17,45 | 57,31 | 77,30 | 3 | 36,84 | 39,46 | **1740** | 99,7 | 84,43 |
| 4 | U37base | 16,74 | 59,73 | 79,94 | 3 | 43,88 | 41,86 | **1695** | 89,1 | 100 |
| 5 | U37risk | 11,79 | 84,85 | 104,36 | 48 | 46,07 | 68,79 | 3144 | 99,6 | 84,92 |
| 6 | U37smaa | 16,61 | 60,21 | 69,03 | 8 | 50,37 | 53,82 | 2408 | 99,7 | 85,17 |

- **T ha girato con il toml della prova** (i segmenti `U37B` con il piano U37risk...U37smaa), non con quello di GIOCARE
  indicato dal LEGGIMI: il mixer sul core 3 per quattro fasce su sei.
- **NRO T contro B:** stesso commit, stesse priorità e stesso layout, stesso toml; differenze: niente LTO, contatori su
  ogni arco (`-fprofile-generate -fprofile-update=single`), 100 MB contro 71,6. Il codice strumentato è più lento
  ovunque: render thread di Renut 53-78 ms a frame contro 26-29, `host_render` 56-89 % di un core, mixer 55-66 %.
- **Audio disturbato:** 81-85 % dei blocchi consegnati nelle fasce con il mixer sul core 3 (core 3 al 99,6-99,7 %),
  99,95-100 % nelle due U37base: il mixer strumentato non sta nel core 3.
- **Strada sparita, texture e NPC mancanti, caricamenti lenti:** dentro le letture fino a **14,7 s per 15 s**
  (11:41:29-11:42:31: 107-224 letture, 1,6-5,4 MB), letture singole fino a **6,3 s** (11:50:14) e 2,5 s (11:41:45); i
  draw scendono a 1695-1740 nei seg 3-4 (il mondo non c'era: meno oggetti da disegnare, per questo quelle due fasce
  "vanno" a 17 fps). Stessa causa della B, amplificata: streamer a 0x3B sul core 3 saturo.
- **Shader:** 12 compilazioni uam in T (16,1 s in media, in background, aggiunte alla cache DKSH della SD), 0 in B.
- **Il profilo:** `pgo/banjo_pgo_1.stream` (8,5 MB, 562 oggetti, una sessione, del build T). Rappresenta il codice
  del renderer, dell'audio e del gioco in strada; sottorappresenta gli NPC e il traffico (mondo incompleto per minuti),
  sovrarappresenta lo streaming. Con `-fprofile-partial-training` (già nelle opzioni) le funzioni mai eseguite non
  diventano "fredde". **Usato per la B di U38, con questi limiti scritti; il prossimo profilo con una sessione a fasi
  e il toml giusto (24.6).** Un solo gioco, una sola sessione: nessun profilo di altri giochi mescolato.

### 24.3 Dove va la CPU [il flusso PGO di T letto come profilo d'esecuzione: `out/u38/pgo_rank2.py`]

Il flusso contiene, per ogni funzione, i contatori degli archi eseguiti; l'id della funzione è il `profile_id` di GCC
(pubbliche: CRC32 del nome assembler; statiche: CRC32 di file assoluto, nome e oggetto senza `.obj`, formula trovata
per prova su `draw.cpp`: 183 statiche; le copie del gioco: il file è `generated/hot/n_<ID>.h`). Nomi trovati per il
54,4 % dei conteggi. Sono archi eseguiti, non tempo.

| quota | funzione | modulo |
|---|---|---|
| 6,1 % | `FastDrawLocked` | Renut, `draw.cpp` (19,4 % in tutto) |
| 5,0 % | `theft4::anx::VoiceFilterRow<2, true>` (filtro voce NEON) | mixer |
| 4,4 % | `sub_8216D7E0` (copia calda: il routing del mixer XAudio, 22,5 % del mixer nel devlog 16) | mixer |
| 4,0 % | riverbero RAGE nativo (`n_rage_reverb_exact`, 828C6740) | mixer |
| 2,1 % | `PushFloatConstants` | Renut |
| 1,7 % | `PrefetchDeltaLines` | Renut, `queued.cpp` (7,2 % in tutto) |
| 1,5 % | limiter RAGE nativo (828C5A58) | mixer |
| 0,7-0,8 % ciascuna | `sub_82185E38` (mixer), `sub_82178398`, `sub_828A0A38`, `sub_827A52D8`, `sub_8294E390` | gioco |
| 0,8-0,9 % ciascuna | `RenderStateIdLocked`, `FillTextures`, `SetLoopConstants`, `ShaderRegisters` | Renut |

Copie calde del gioco ~45 % (mixer compreso), renderer ~31 %, **mixer ~16 %** (routing, filtro voce, riverbero, limiter,
`sub_82185E38`). La CPU è satura (360 % di 400 % nei segmenti): non c'è un singolo punto che da solo dia il 30 %. La
leva più concentrata è il mixer: occupa metà del core 3, dove servono spazio lo streamer (24.2), RAGE Audio e il decoder
XMA; un mixer più leggero (per esempio il riverbero a metà frequenza, il filtro voce saltato per le voci a filtro
neutro) libera core 3 e poi, spostando lì RAGE Audio, i core del gioco. È il primo candidato del ciclo successivo:
richiede l'ascolto sulla console e non è in U38.

### 24.4 Pipeline shader [codice + log]

- **PC:** gli shader Xenos (microcodice del 360) sono tradotti offline in GLSL (`deko3d_glsl.bin`, nella NRO) e
  compilati offline per Maxwell in DKSH da `tools/ultimate/gta4_dksh_cache.py` con uam (il compilatore GLSL di deko3d,
  tag `uam110-sw8-bnx4`): `deko3d_shaders.bin`, 9373 varianti, 23,7 MB, specifico per Maxwell e per quel tag.
- **Switch:** le varianti mancanti si compilano in background sul thread `uam compile` (core 3), mentre i draw usano la
  variante generica (B: 3478 stadi in generica nel frattempo, 1163 letti dalla cache in background, **0 draw in attesa**),
  e si **aggiungono alla stessa cache sulla SD** (persistente: T ne ha aggiunte 12). `pipeline_list.bin` (2,2 MB) elenca
  gli stati delle pipeline per ricostruirle all'avvio (`rnbg pipeline prebuild worker`).
- **Ricompilazioni inutili, stutter da compilazione:** nessuna nei log B/A (0 compilazioni, 0 attese). La sola cosa da
  correggere era la lettura dell'indice della cache all'avvio (24.1, corretta in U38). Spostare altra compilazione sulla
  Switch non ha vantaggi: tutto è già precompilato sul PC e persistente.

### 24.5 Interventi U38 [implementato; PC: test; Switch: compilato]

| file, funzione | prima | dopo | perché | rischio | test |
|---|---|---|---|---|---|
| `gta4_threads.cpp`, `PriorityOf` | streamer a 0x3B | chiave live `t4_prio_streamer` (-1 / 46 = 0x2E) | 24.2: le letture aspettano dietro i thread 0x3B e il mixer sul core 3 | lo streamer (~2-12 % di un core) davanti agli altri 0x3B del core 3 | `run_all` |
| `host_path_file.cpp`, `ReadSync` / `FillWindow` / `DropLazyWindow` | finestre decise all'apertura, 16 in tutto, mai restituite | `rex_io_window_lazy` (live): finestra da 512 KB (`rex_io_window_lazy_kb`) presa alla seconda lettura sequenziale, fino a 64 file (`_max`), riempita solo da letture sequenziali, restituita quando l'audit fallisce (definitivamente alla quarta), riempimenti cercati e salvati nella cache per intervalli | 24.2: 67-77 % sequenziale a ~8 ms per 32 KB; 20-80 % di riletture | stessi byte (solo file di sola lettura); RAM: 32 MB di finestre al massimo, cache intervalli 192 MB nel toml | `run_all`; log `[io] ... lazy windows` |
| `xboxkrnl_io.cpp` | — | la riga `[io] paths/window` conta finestre pigre e riempimenti dalla cache | verifica sul log | — | — |
| `banjo_renut_deko3d.cpp`, `LoadCache` | `fseek` + 3 `fread` per record | intestazioni lette da un buffer di 4 MB | 24.1: 52,1 s a SD fredda | nessuno (stessa logica di troncamento) | sulla console: il numero di varianti deve restare 9373 |
| `t4_bench.cpp`, `PlanTick` | piano contato dal primo frame | `t4_bench_origin_draws` (ingresso in gioco: 3 s di fila con ≥ N draw a frame; 300 s senza: primo frame), `t4_bench_play_after_s`; riga `[bench] gameplay entered` | 24.1: piano a ~64 s di gioco | nessuno (la A non la legge) | `run_all` |
| `gta4_debug_options.*`, `bench_plan.h` | preset fino a U37 | U38base (35), U38fast (36), U38risk (37), U38stream (38) | 24.6 | — | `test_bench_plan` |
| `build_switch.bat` | profilo sempre `pgo-inplace` | `THEFT4_PGO_DIR` (vuoto: `pgo-inplace`, passato sempre) | il profilo nuovo senza toccare quello U33 | — | configure: `banjo: PGO use (.../pgo-u37-trn)` |
| profilo PGO | U33 (`pgo-inplace`, 562 .gcda del 26/11) | `ultimate/pgo-u37-trn`: il flusso di T con il nome della cartella riscritto (`pgo-inplace` → `pgo-u37-trn`, stessa lunghezza), `pgo_merge.py` | il codice di U37/U38 (port 260 nel renderer) con il suo profilo | profilo con i limiti di 24.2 | `pgo-inplace` verificato identico (hash) dopo il merge |

Preset (tutti live): **U38base** = U25audio (riferimento); **U38stream** = U38base + streamer 0x2E + finestre pigre;
**U38fast** = U34mixR + hand-over spento + streaming; **U38risk** = U38fast + decoder XMA sul core 3 (a 0x2B oggi
interrompe il thread principale sui core 0-2: ~7-10 % di un core spostato; rischio audio). Tiled cache e depth lazy
fuori da U38 (U37: +1,6 ms di GPU, nessun guadagno proprio). SMAA fuori (le catture U37smaa non sono tornate nei file
copiati: da verificare sulla SD).

**Valutato e non implementato in U38, con il motivo:**
- Approssimazioni della simulazione (NPC, traffico, fisica, IA lontani): nessun punto d'ingresso noto nel codice
  ricompilato del gioco; servirebbe prima il reverse engineering di `CPopulation` / `CPed` (funzioni non ancora
  identificate nelle copie calde). Non tentato alla cieca.
- Luci, ombre, riflessi meno frequenti: la GPU non limita oggi (frame 57-63 ms contro GPU 49-52); un risparmio di GPU
  non cambia il frame finché la CPU non scende sotto ~50 ms. Stesso motivo per il DRS: **esiste e funziona su deko3d
  nel codice (port 52 di sasrt-nx, `banjo_renut_dynamic_resolution`, passi a multipli di 36 righe, 5 s tra i cambi, budget
  alzato al tempo della CPU); è di sola lettura all'avvio**, quindi in GIOCARE (540-720 righe = 75-100 %) e non nella
  prova a risoluzione fissa. Non verificato su GTA IV.
- Riscrittura nativa di funzioni del gioco: le più calde sono già copie localizzate; senza i nomi delle statiche degli
  shard (24.3) la scelta sarebbe alla cieca.
- Port della base 316, 375/377, 270-271, 282: stessi conflitti di U37 (23.3), invariati.

### 24.6 La prova U38 e l'addestramento [pacchetto]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 35-38). `config_check`: PASS, 0 avvisi; da U37 (ccce0e6) **6 chiavi nuove** (`t4_prio_streamer`, `rex_io_window_lazy`, `_kb`, `_max`, `t4_bench_origin_draws`, `t4_bench_play_after_s`), **0 default effettivi cambiati**; snapshot aggiornato. I tre toml del pacchetto: PASS.
- **NRO B** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate/pgo-u37-trn`, 685 passi, il link LTO compreso): `e143f42bf641+u38`, 71.403.717 byte, SHA-256 `f85e85ec87bd700f43b39eea620ecb66bd3c7994df83e43b050b386e4875ad81`, NACP "Theft4-NX U38 - PGO", `0.7.0-u38`, LTO e `BANJO_PGO=use` con il profilo della sessione U37.
- NRO A: la U34 PGO, `9cea638bd445+u34pgo`, SHA-256 `f25f3cd36ad9e8d6f9935b3b18798d602b6dad6e4bb9b9281b637a12319b625f` (non legge le chiavi `*_u35`: un toml per due).
- **NRO T** (`build_switch.bat pgogen`, stesso commit): `e143f42bf641+u38pgogen`, 100.104.389 byte, SHA-256 `ea47eded18489b0c96b12a34a45b951f0aae790b5b99e77fd2acbb0c7ee522ec`, NACP "Theft4-NX U38 - PGO training", `0.7.0-u38pgogen`.
- Pacchetto `out/console-runs/u38` (`tools/ultimate/run_packages/u38/assemble_u38.py`, toml da `make_tomls.py`).
- **Non verificato sulla Switch:** niente di U38.

La prova: B (U38) con il piano dall'ingresso in gioco + 120 s: `U38risk, U38base, U38fast, U38stream, U38fast, U38base, U38risk` (2:00-7:50 di gioco, ogni coppia centrata sulla quarta fascia), poi A (U34) da 175 s dopo il suo primo frame: `U25audio, U34mixR, U25audio`. Facoltativo, dopo: l'addestramento con la NRO T e il suo toml (U38stream, nessun benchmark), in quattro fasi (a piedi tra la gente, in auto per più quartieri, azione, interni).

## 25. U39 (2026-11-29): U38 letta (il decoder XMA fuori dai core del gioco −5,2 %), i thread sopra il gioco come leva, il render thread di Renut, il profilo dalla sessione U38

### 25.1 La sessione U38 [SW, `out/console-runs/u38`, CSV, `renut_*.log`, `rex_profile*.log` letti]

B `renut_001.log` (13:58:08, `e143f42bf641+u38`), A `renut_002.log` (U34, un solo segmento: l'avvio è stato chiuso dopo
il primo), T `PGO_TRAINING` (13:17-13:37, `+u38pgogen`).

| seg | preset | fps | ms | p95 | p99 | GPU | render | draw | core 0-3 % | audio |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | U38risk | 18,33 | 54,55 | 58,41 | 60,22 | 49,02 | 24,67 | 3339 | 88/81/84/99 | 99,81 |
| 2 | U38base | 17,17 | 58,23 | 64,43 | 68,30 | 48,97 | 24,12 | 3304 | 93/88/89/79 | 100 |
| 3 | U38fast | 17,37 | 57,57 | 62,52 | 64,94 | 48,26 | 22,67 | 3101 | 92/84/81/96 | 100 |
| 4 | U38stream | 16,78 | 59,58 | 67,23 | 71,19 | 48,04 | 22,18 | 3013 | 93/88/89/79 | 100 |
| 5 | U38fast | 16,94 | 59,05 | 63,67 | 66,27 | 48,43 | 22,03 | 2971 | 92/82/81/95 | 100 |
| 6 | U38base | 16,39 | 61,02 | 68,31 | 73,54 | 48,08 | 21,72 | 2909 | 94/89/90/80 | 100 |
| 7 | U38risk | 17,87 | 55,95 | 65,70 | 73,18 | 47,03 | 21,88 | 2869 | 88/81/84/99 | 99,98 |
| 8 | A U25audio | 16,96 | 58,97 | 65,71 | 69,07 | 48,64 | 23,90 | 3083 | 93/87/88/79 | 100 |

- **Coppie centrate sul seg 4:** U38risk 55,25 ms contro U38base 59,63 (**−7,3 %**, p95 −7,9 %); U38fast 58,31
  (−2,2 %); **U38risk contro U38fast −5,2 %: l'unica differenza è il decoder XMA sul core 3**; U38stream contro U38base
  −0,1 %: lo streaming nuovo non cambia il frame.
- **Perché lo XMA pesa più della sua CPU (~10 % di un core):** a 0x2B è sopra il thread principale (0x3A) e si sveglia
  ~1500 volte al secondo (`[xma] kicks`): ogni sveglia sui core 0-2 interrompe il gioco. Con lo XMA sul core 3 i core
  0-2 scendono all'81-88 %: il gioco ha **margine di CPU sui core 0-2 e il frame resta a 55 ms**: il limite è la catena
  delle dipendenze (attese dei lavori, del render thread), non il volume di CPU.
- **GPU 47-49 ms contro un frame di 55:** il prossimo 10 % di CPU arriva al muro della GPU (~20 fps).
- **Avvio:** indice DKSH in 2,2 s dall'inizio del log (U37: 52,1 s). **Ingresso in gioco: preso 2,0 s dopo il primo
  frame, sbagliato** (il caricamento supera i 300 draw a frame del contatore del benchmark): il piano è partito come in
  U37. Corretto in U39 (25.3).
- **Letture:** le finestre pigre lavorano (in auto 300-600 letture servite dalla RAM ogni 15 s, 154 finestre prese,
  fino a 348 riempimenti dalla cache per intervalli); le letture restano 140-190 ms per MB guidando. Secondario per il frame.
- **Training U38:** il toml giusto (mixer `mask 0x7`, streamer 0x2E), audio 99,99 %, 16 minuti, 12,3 fps medi (codice
  strumentato). **Profilo pulito**: usato per la U39.
- **Il profilo U37 nella B di U38:** U38base 58,23 contro A 58,97 alla stessa ora (−1,3 %): entro il rumore.

### 25.2 Dove va il frame [profilo del training U38 come archi, `out/u39/pgo_rank_u38t.txt`; CSV per il tempo]

Archi (non tempo): filtro voce 5,8 %, `FastDrawLocked` 5,2 %, routing del mixer `sub_8216D7E0` 4,9 %, riverbero 4,6 %,
`PushFloatConstants` 1,8 %, limiter 1,6 %, `PrefetchDeltaLines` 1,6 %; poi copie del gioco (`sub_828A0A38`,
`sub_8289F7A8`, `sub_82178398`, `sub_827A52D8`, `sub_8294E390`) ~0,8-1,2 % ciascuna. Tempo (CSV, % di un core per
ruolo in U38risk): thread principale 59-62, task worker 52-53 (tre), mixer 48-49, render thread del gioco 43-47,
Renut 39-45, RAGE Audio 22-26. **Per il tempo per funzione serve il campionatore: U39prof (25.3) lo dà dalla console.**

### 25.3 Interventi U39 [implementato; PC: test; Switch: compilato]

| file, funzione | prima | dopo | perché | rischio |
|---|---|---|---|---|
| `gta4_threads.cpp` | il render thread di Renut fuori dal layout (core 1, 0x2C) | chiavi live `t4_prio_host_render` (-1 / 58 = 0x3A), `t4_core_host_render` | 25.1: un thread sopra 0x3A sui core 0-2 interrompe il gioco (XMA: −5,2 %); Renut usa il 40-47 % del core 1 | GPU servita più tardi (la GPU è vicina al frame); attese sui lock di Renut |
| preset | U38 | **U39base** = U25audio; **U39fast** = U38risk; **U39jobs** = + worker dei lavori e delle animazioni a 0x3A; **U39hr** = + Renut a 0x3A sui core 0-2; **U39aggressive** = entrambi; **U39prof** = U39aggressive + campionatore | U27 respinse i worker a 0x3A con i core saturi: ora i core 0-2 hanno margine | U39jobs: i worker davanti a RAGE Audio e allo streamer |
| `t4_bench.cpp` | ingresso in gioco = ≥ N draw a frame | anche ≤ `t4_bench_origin_fps` (40) frame in quel secondo | 25.1 | — |
| profilo PGO | `pgo-u37-trn` | `ultimate/pgo-u38-trn` (flusso del training U38, cartella riscritta, `pgo_merge.py`; `pgo-inplace` e `pgo-u37-trn` verificati invariati) | profilo pulito | — |

**Valutato e non fatto in U39:** riscritture native e approssimazioni del mixer (riverbero a metà frequenza, filtro voce
saltato a taglio alto) e della simulazione (NPC/traffico lontani): senza il tempo per funzione e senza i punti
d'ingresso di `CPopulation`/`CPed` nel codice ricompilato sarebbero scelte alla cieca; U39prof misura il tempo.

### 25.4 Build e prova [pacchetto]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 39-44 e il piano U39). `config_check`: PASS, 0 avvisi; da U38 (1e8a255) **3 chiavi nuove** (`t4_prio_host_render` -1, `t4_core_host_render` 0, `t4_bench_origin_fps` 40), **0 default effettivi cambiati**; snapshot aggiornato (1567 chiavi). I due toml del pacchetto: PASS.
- **NRO B** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate/pgo-u38-trn`, 482 passi, il link LTO compreso): `54fb6b62fdab+u39`, 71.297.221 byte, SHA-256 `88e56f91ff18b27d7a139fdaaa61e2cc7c89016208c435f5ce524b12bf4012ca`, NACP "Theft4-NX U39 - PGO", `0.7.0-u39`, LTO e `BANJO_PGO=use` con il profilo della sessione U38. Nell'ELF: lo stamp, `t4_prio_host_render`, `t4_core_host_render`, `U39aggressive`, `U39prof`, `t4_bench_origin_fps`.
- NRO A: la U34 PGO, `9cea638bd445+u34pgo`, SHA-256 `f25f3cd36ad9e8d6f9935b3b18798d602b6dad6e4bb9b9281b637a12319b625f` (non legge le chiavi `*_u35`: un toml per due).
- NRO T (addestramento PGO): non compilata (il profilo U38 è pulito e recente).
- Pacchetto `out/console-runs/u39` (`tools/ultimate/run_packages/u39/assemble_u39.py`, toml da `make_tomls.py`).
- **Non verificato sulla Switch:** niente di U39.

La prova: B (U39) dall'ingresso in gioco (≥ 500 draw a frame **e** ≤ 40 frame in quel secondo) + 120 s: `U39aggressive, U39base, U39fast, U39jobs, U39hr, U39fast, U39base, U39aggressive, U39prof` (2:00-9:30 di gioco; le coppie aggressive/base/fast centrate su U39jobs-U39hr), poi facoltativa A (U34) da 175 s dopo il suo primo frame: `U25audio, U34mixR, U25audio`. **Atteso, non misurato:** con la GPU a 47-49 ms il tetto è ~20 fps; U39prof dà il tempo per funzione su cui scegliere le riscritture native della U40.

## 26. U40 (2026-11-29): U39 letta (i thread esauriti, la GPU ferma a 49 ms), la risoluzione dinamica che in GTA IV non scendeva mai, il mixer sopra il decoder XMA, il candidato del lampeggio delle luci

### 26.1 La sessione U39 [SW, `out/console-runs/u39`, CSV, `renut_001.log`, `rex_profile.prev.log` letti]

B `54fb6b62fdab+u39` (segmenti 1-9), A U34 (segmento 10). Medie per preset (le coppie centrate sul segmento 4,5):

| preset | seg | ms | contro U39base | p95 | p99 | GPU | render | audio % | main % | Renut % |
|---|---|---|---|---|---|---|---|---|---|---|
| U39base | 2, 7 | 61,30 | — | 68,61 | 71,52 | 49,08 | 22,25 | 100,00 | 57,5 | 36,3 |
| U39fast | 3, 6 | 58,43 | −4,7 % | 62,11 | 65,11 | 48,72 | 22,39 | 99,31 | 61,0 | 38,5 |
| U39aggressive | 1, 8 | 58,08 | −5,3 % | 64,33 | 70,35 | 49,89 | 28,12 | 98,97 | 61,0 | 43,0 |
| U39jobs | 4 | 58,05 | −5,3 % | 63,94 | 67,40 | 49,67 | 23,09 | 99,60 | 62,8 | 39,9 |
| U39hr | 5 | 58,46 | −4,6 % | 62,54 | 64,74 | 49,58 | 25,08 | 99,94 | 61,7 | 39,4 |
| U39prof | 9 | 61,71 | (campionatore) | 68,84 | 73,06 | 48,15 | 27,19 | 98,95 | 62,4 | 38,8 |
| A U25audio | 10 | 60,11 | — | 67,31 | 70,73 | 49,43 | 23,86 | 100,00 | 56,1 | 39,5 |

- **U39fast conferma U38risk:** −4,7 % sulla media, **p95 −9,5 %**.
- **I thread sono esauriti:** U39jobs −0,65 %, U39hr +0,05 %, U39aggressive −0,59 % contro U39fast: rumore. Aggressive
  peggiora le code (p95 +3,6 %, p99 +8 %) e il render thread di Renut (28,1 ms a frame contro 22,4: a 0x3A sui core 0-2
  aspetta il gioco). **Il piazzamento U39fast è quello da tenere**; aggressive non è il migliore e U40 non lo usa.
- **Profilo U38 (PGO3):** A (U34) 60,11 ms al segmento 10 contro U39base 61,30: entro la deriva dell'avvio; neutro.
- **Audio:** 100 % con il mixer sui core 0-2 (base, A), **98,6-99,9 % con mixer e decoder XMA entrambi sul core 3**
  (fast, aggressive, prof): sul core 3 il decoder (0x2B) è sopra il mixer (0x2D) e si sveglia ~1.500 volte al secondo, e
  il ring cleaner di Renut gira lì a 0x2D. È il breve gracchiamento riferito della U39.
- **Il frame è della GPU:** GPU 48-50 ms in ogni preset; "input → presente" 29 ms ma "input → GPU finita" 82 ms: il frame
  inviato aspetta in coda dietro il precedente; l'invio a pezzi (`banjo_deko3d_kick_submit`) è spento, il frame va alla
  GPU intero alla presentazione. Le attese del gioco sul renderer: ~2,5 ms a frame (fence).
- **Campionatore (U39prof, `out/u40/samples.txt`, simboli dell'ELF B):** il thread principale è **piatto** (nessuna
  funzione sopra il 2,6 % dei suoi campioni) e sta nel kernel il 37-40 % del tempo; il mixer: routing `sub_8216D7E0`
  34 %, riverbero 15 %, `sub_82185E38` 10 %, biquad 9 %, `sub_82178398` 8 %, limiter 4 %; Renut: `FastDrawLocked` 21 % (+3
  % la copia `.constprop`), `WholeGeometryTry` 9 %, `PushFloatConstants` 8 %; task worker: `sub_8294E390` 28 %; animazioni:
  `sub_827A52D8` 19 %, `sub_823E61F0` 17 %. Nessuna funzione del thread principale vale una riscrittura nativa: il suo
  tempo è distribuito su centinaia di funzioni del gioco.

### 26.2 Dove va la GPU [profilo per tipo di lavoro U33 in strada, 48,8 ms; codice]

Resolve di colore 7,4 ms (9,8 M pixel: ~10 schermi a frame), ombre 1280x1280 5,8 ms (1.824 draw senza pixel shader),
passaggi a schermo intero 1280x720 ~14,5 ms (`B3D10598` 4,3, `7B14CAC2` 3,6, `CC0C2F31` 2,9, `A11692B3` 1,5,
`1A6669BB` 1,1, ...), resolve di depth 1,9, G-buffer e trasparenti il resto. **In Renut la risoluzione dinamica scala i
target 1280x720** (`SurfaceRenderScale`: G-buffer, luci, composite, i loro resolve); i buffer di post-process di metà
schermo o meno (bloom, DOF, SSAO) e la mappa delle ombre restano alla loro misura. ~25-30 ms dei 49 scalano con i pixel
[stima dal profilo]; a 540 righe (0,5625 dei pixel) il risparmio atteso è 10-13 ms di GPU [stima, da misurare].

**Perché in GTA IV non scendeva mai [codice]:** `sasrt_dynamic_cpu_aware` (acceso) alza il budget al tempo "CPU" del
frame quando è più lungo: il massimo tra il render thread (22 ms) e `frame_stats::cpu_ms` = il frame del thread di gioco
meno le sue attese sulle fence (~2,5 ms). In GTA IV il thread di gioco aspetta i suoi worker e il suo render thread
(37-40 % nel kernel), attese che lì non sono tolte: budget ~55 ms contro una GPU di 49 → mai un passo giù. In U16-D
(14 cambi) la GPU era dominata dal ripristino della depth in nove passaggi; da allora la regola è rimasta e la chiave del
toml "da giocare" non faceva niente.

### 26.3 Interventi U40 [implementato; PC: test; Switch: compilato]

| file, funzione | prima | dopo | perché | rischio |
|---|---|---|---|---|
| `render/surfaces.cpp` `NoteGpuFrameForDynamicResolution` | budget `banjo_renut_dynamic_gpu_ms` alzato dal tempo del thread di gioco | chiavi live `t4_drs_budget_ms` (0 = il toml, 999 = mai giù) e `t4_drs_cpu_mode` (1 = solo il render thread) | 26.2 | difetti a 540-684 righe (mai visti in uso: la DRS non è mai scesa dalla U17) |
| `cpu/t4_bench.cpp` | — | colonna `lines` (altezza 3D media del segmento, per frame GPU) in coda al CSV e nel `seg_*.txt` | misura la DRS fascia per fascia | — |
| `backend/video.cpp` | `banjo_deko3d_kick_submit` letto all'avvio | `t4_kick_submit_hold` live (lo stesso percorso della metà spenta dell'A/B 179) | la GPU parte prima nel frame | banjo c41: −2,3 % in un altro gioco |
| `cpu/gta4_threads.cpp` | mixer 0x2D sotto il decoder XMA 0x2B sul core 3 | `t4_prio_mixer` live (42 = 0x2A); il ritorno a −1 rimette la priorità che il thread aveva prima della prima modifica (il mixer è registrato a 0x3B e prende 0x2D dopo) | 26.1 audio | lo XMA più in ritardo (il 90 % dalla sua cache) |
| `render/textures.cpp` `VertexTextureBarrierLocked` | la barriera dei vertex shader che leggono texture conta solo i cambi di layout | `t4_vs_tex_barrier_depth_draws` live: anche un draw che scrive depth conta, il vertex shader successivo aspetta | il test di visibilità delle luci di GTA IV (`vs_44297F746E7C4B27`, cinque letture della depth attorno a ogni luce) leggeva una depth scritta da draw senza barriera dopo di loro: **candidato** del lampeggio di lampioni e insegne | barriere Primitives in più (contate nel log) |
| preset | U39 | **U40base** = U39base con la DRS tenuta a 720; **U40fast** = U39fast + DRS 40 ms (render thread come lato CPU) + mixer 0x2A; **U40aggressive** = U40fast con DRS 34 ms + kick submit + la barriera candidata; **U40prof** = aggressive + `renut_gpu_profile` 10 s + campionatore | 26.1 | — |

**Valutato e non fatto in U40 [codice, dati]:**
- Riscritture native del thread principale: il suo profilo è piatto (26.1); nessuna funzione vale da sola più del 2,6 %.
- LOD della simulazione (NPC, traffico, fisica): nel codice ricompilato non ci sono simboli né punti d'ingresso noti di
  `CPopulation`/`CPed`/`CVehicle`; una modifica alla cieca del gioco rischia il gameplay senza un guadagno misurabile
  finché il frame è della GPU.
- Mixer nativo con NEON (routing `sub_8216D7E0`, 34 % del mixer): il mixer è sul core 3, fuori dal percorso critico del
  frame; il problema audio misurato era la priorità (sopra), non la CPU.
- Formati più leggeri (`renut_post_process_precision = "Game"`) e il limite dell'anisotropia: letti all'avvio, non
  confrontabili nello stesso avvio; da provare dopo la DRS.
- Profilo PGO nuovo: le funzioni calde sono le stesse della U39 (codice del gioco invariato); `pgo-u38-trn` resta.

### 26.4 Build e prova [pacchetto]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 45-48 e il piano U40). `config_check`: PASS, 0 avvisi; da U39 (54fb6b6) **5 chiavi nuove** (`t4_drs_budget_ms` 0, `t4_drs_cpu_mode` -1, `t4_kick_submit_hold` false, `t4_prio_mixer` -1, `t4_vs_tex_barrier_depth_draws` false), **0 default effettivi cambiati**; snapshot aggiornato (1572 chiavi). I due toml del pacchetto: PASS. Prima del build: i file cambiati compilati con il compilatore della Switch (`-fsyntax-only`, i comandi di ninja).
- **NRO B** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate/pgo-u38-trn`, 39 passi incrementali, il link LTO compreso): `20e0c94a3b6f+u40`, 71.461.061 byte, SHA-256 `7edf337b94c5aa16d97b9bfc158a0d61b44eedcc6501d3e7d0b1e764c3d9684b`, NACP "Theft4-NX U40 - PGO", `0.7.0-u40`, LTO e `BANJO_PGO=use`. Nell'ELF: lo stamp, `t4_drs_budget_ms`, `t4_drs_cpu_mode`, `t4_kick_submit_hold`, `t4_prio_mixer`, `t4_vs_tex_barrier_depth_draws`, `U40aggressive`, `U40prof`.
- Nessuna NRO A in questo pacchetto: il riferimento è U40base nello stesso avvio (il toml accende la DRS e il kick submit, letti all'avvio, che una NRO vecchia non saprebbe trattenere).
- Pacchetto `out/console-runs/u40` (`tools/ultimate/run_packages/u40/assemble_u40.py`, toml da `make_tomls.py`).
- **Non verificato sulla Switch:** niente di U40. Nessun guadagno è dichiarato: la DRS è la leva più grande ma non è mai stata misurata in GTA IV a risoluzione ridotta dopo il ripristino in due passaggi (U17).

La prova: un avvio, dall'ingresso in gioco + 120 s, 10 s di assestamento e 45 s per fascia: `U40aggressive, U40base, U40fast, U40aggressive, U40fast, U40base, U40aggressive, U40prof` (2:00-9:20 di gioco; ogni preset centrato sulla quarta fascia). Da leggere: ms, p95, p99, GPU e `lines` per preset; l'audio; le barriere di FL1 nel log; il profilo GPU per tipo di lavoro a risoluzione ridotta (U40prof: che cosa scala e che cosa no); le note dell'utente su nitidezza e lampeggio.

## 27. U41 (2026-11-29): U40 letta (la DRS scende davvero a 540, ma la GPU non è più il limite), la popolazione di GTA IV dimezzabile dal vivo, un avvio di diagnosi

### 27.1 La sessione U40 [SW, `out/console-runs/u40`, CSV, `renut_001.log`, `rex_profile.log`, `banjo_profiler.log` letti]

B `20e0c94a3b6f+u40`, un avvio, 8 segmenti. Medie per preset:

| preset | seg | ms | fps | p95 | p99 | GPU | render (Renut) | righe 3D | audio % |
|---|---|---|---|---|---|---|---|---|---|
| U40base | 2, 6 | 61,13 | 16,4 | 67,28 | 71,36 | 48,80 | 26,59 | 720 | 100 |
| U40fast | 3, 5 | 55,28 | 18,1 | 65,34 | 75,72 | 43,15 | 30,13 | 540 | 100 |
| U40aggressive | 1, 4 | 55,57 | 18,0 | 71,01 | 80,47 | 45,59 | 34,90 | 540 | 100 |
| U40aggressive | 7 | 61,53 | 16,3 | 83,45 | 95,57 | 42,20 | 35,16 | 555 | 100 (stallo di 1,64 s) |
| U40prof | 8 | 62,03 | (misura) | 84,53 | 101,15 | 42,42 | 35,46 | 544 | 100 |

- **La DRS funziona:** in fast e aggressive l'altezza media è **540 righe** (il minimo): il budget di 40 ms non è mai
  raggiunto. **GPU −5,65 ms (−11,6 %)** a 540 contro 720 nello stesso avvio, per il 56 % dei pixel.
- **fast contro base −9,6 %** sulla media (16,4 → 18,1 fps), ma due effetti insieme: il layout di U39fast valeva
  −4,7 % nella U39; la DRS ~−5 %. p95 −2,9 %, **p99 +6 %** (code più lunghe a 540).
- **aggressive = fast** sulla media (55,57 contro 55,28 senza il segmento 7), **GPU +2,4 ms** (kick submit + ~100
  barriere a frame di FL1), code peggiori, attese del thread di gioco sulle fence ~9,5 ms a frame contro 3-4 in fast.
  **KS1 e FL1 → N.** L'utente: il lampeggio di insegne, vetri e luci c'è ancora in aggressive: FL1 non è la causa.
- **Audio 100 % in tutti i segmenti** (mixer a 0x2A sopra il decoder XMA): il gracchiamento della U39 non si è ripetuto
  (AU1 → C).

### 27.2 Che cosa scala con la risoluzione e che cosa no [profilo GPU U33 a 720 contro U40prof a 540]

| lavoro | U33, 720 righe | U40prof, 540 righe |
|---|---|---|
| draw 1280x720 / 960x540 colore+depth (G-buffer, luci, passaggi a schermo intero) | 22,75 ms (804 draw) | **23,44 ms** (769 draw) |
| resolve di colore | 7,43 | 3,97 |
| ombre (1280² → 960²) | 6,73 (1.973 draw) | 5,47 (1.685 draw) |
| `B3D10598` e il ripristino (colore) | 4,31 | 3,28 |
| resolve di depth | 1,91 | 1,04 |
| present + upscale | 1,25 | 1,89 |

**Il passaggio principale non scala** (22,7 → 23,4 ms) benché a 720 fosse fatto per due terzi di passaggi a schermo
intero (`7B14CAC2` 3,6, `CC0C2F31` 2,9, luci `E500863C` 2,8, volumi 2,4 ms...). Scalano i resolve e le ombre (meno draw).
Nello stesso avvio U40: solo ~13 ms dei 49 di GPU a 720 sono proporzionali ai pixel. La scena (sera, U40) non è quella
del profilo U33 e il profilo U40 non ha la suddivisione per shader (letta solo all'avvio): **l'avvio 2 della U41 la
misura a 540 con i contatori dei pixel** (se i passaggi a schermo intero ombreggiano ancora 0,92 M pixel, la DRS non li
riduce davvero; se ne ombreggiano 0,52 M, il loro costo non viene dai pixel: banda contesa con la CPU, U34 FLICKER: a 10
fps la GPU scende di 4,7 ms).

### 27.3 Dove sta il limite adesso [SW, CSV U38-U40, censimento delle attese U27]

- A 540 righe **la GPU lavora 43 ms in un frame di 55**: è ferma ~22 % del tempo. Il frame è della CPU.
- **I quattro core sono occupati all'83-97 %** (fast: 88 / 83 / 84 / 97 %): ~3,3 core di lavoro a frame (gioco 31,7 ms,
  render di Renut 26,7, mixer 26, RenderThread del gioco 24,4, worker dei lavori 31, RAGE Audio 13, animazioni 11).
- **Thread principale + RenderThread del gioco = 95-110 % di un core in tutti i 26 segmenti U38-U40**: lavorano quasi
  uno dopo l'altro. Il codice di GTA IV è asincrono (`sub_82192C28`: il thread principale aspetta la fine del frame
  precedente all'inizio, `sub_82193000` il RenderThread aspetta il via; il flag di modo sincrono `+4040` resta 0, si
  cambia solo da un widget di debug). Il censimento U27 diceva: il RenderThread aspetta il via del thread principale il
  46 % del tempo; il thread principale aspetta i suoi worker. Il percorso critico è **il thread principale e i lavori
  che aspetta**, rallentati da tutto ciò che occupa i core (i thread di rendering sono sopra i worker).
- Conseguenza: altra GPU tolta da sola non porta a 23-27 fps; servono meno lavoro CPU (−25 % circa per 40 ms) **e** la
  GPU sotto i 40 ms. La leva che toglie lavoro a tutti i thread insieme è la quantità di mondo simulato e disegnato.

### 27.4 Interventi U41 [implementato; PC: test; Switch: compilato]

| file, funzione | prima | dopo | perché | rischio |
|---|---|---|---|---|
| `cpu/gta4_population.cpp` (nuovo) | i moltiplicatori di densità del gioco com'erano | `t4_density_traffic`, `_parked`, `_peds`, `_scenario` live (1 = la console): a ogni frame la richiesta del gioco × la chiave | 27.3: ogni auto e pedone costa IA, animazione, fisica, visibilità, draw su ogni thread e sulla GPU | città più vuota (voluto); la popolazione segue in secondi |
| `cpu/t4_bench.cpp` | — | chiama la popolazione a ogni frame; il `seg_*.txt` scrive "richiesta → effettiva" per canale | prova che la chiave agisce | — |
| preset | U40 | **U41base** = U40base; **U41fast** = U40fast; **U41aggressive** = U40fast a 34 ms + popolazione 0,5; **U41prof** = aggressive + profili | 27.1: tolti kick submit e FL1 | — |

**Come sono stati trovati i moltiplicatori [codice].** Un'altra ricompilazione di GTA IV (LibertyRecomp, USA TU8,
`glue/rexglue-sdk-main/gta4-recomp/src/gta4_population_hooks.cpp` nel repository) documenta i suoi: i setter dei
comandi di script (uno scrive lo stesso argomento nei due globali dei veicoli, poi uno ciascuno, a 0x20 e 0x18 byte) e
i setter dei pedoni (ambientali, poi scenario corrente/prossimo, a 0x10). I suoi indirizzi non esistono in questo
eseguibile (EU); le stesse forme e le stesse distanze sì: `sub_8255E240/E260/E278` → auto **0x82A2FC30**, parcheggiate
**0x82A2FC34** (lette da `sub_8232BAA8`, `sub_8232BCC8`, `sub_8232DED8` / `sub_821CC588`, azzerate all'avvio da
`sub_8232A278`); `sub_8238AC90` → pedoni **0x82A30E74** (letti da `sub_821CD2C8`), `sub_8238ACA0` → scenario
**0x82A30E78 / 0x82A30E7C** (letti da `sub_8238B278`), tutti e tre azzerati da `sub_8238C9B8`. I setter sono anche
copiati inline altrove, quindi la chiave agisce sul valore in memoria (una volta a frame), non sui setter; prima della
prima scrittura le parole dei setter sono confrontate in memoria (un altro eseguibile lascia la funzione spenta, nel
log). La distanza di disegno dello stesso port (`flt_82A931BC`) non ha un corrispondente sicuro qui: non toccata.

**L'avvio 2 (DIAGNOSI)**, lo stesso NRO con quello che si legge solo all'avvio: `t4_wait_census` (chi aspetta chi, con
chi lo sveglia: il percorso critico del frame), il profilo GPU per shader con i contatori dei pixel a 540 righe, e
`audio_speaker_config = 1` (il gioco mixa per due canali invece di 5.1: i ms a blocco del mixer contro l'avvio 1).

**Valutato e non fatto [codice, dati]:**
- Altre riduzioni della GPU (ombre a frequenza ridotta, resolve, upscale nel present): a 540 la GPU non è il limite;
  aspettano la suddivisione per shader dell'avvio 2.
- Riscritture native: il thread principale resta piatto; `sub_8294E390` (28 % dei worker, la visibilità con i piani
  del frustum) è una funzione di 2.111 righe già nella copia calda: non riscrivibile senza una prova sulla console.
- Isolare il thread principale su un core, il RenderThread sotto i worker: posizionamento, esaurito dalla U39; dopo il
  censimento.

### 27.5 Build e prova [pacchetto]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 49-52 e il piano U41). `config_check`: PASS, 0 avvisi; da U40 (b05f2b3) **4 chiavi nuove** (`t4_density_traffic`, `_parked`, `_peds`, `_scenario`, tutte 1.0), **0 default effettivi cambiati**; snapshot aggiornato (1576 chiavi). I tre toml del pacchetto: PASS.
- **NRO B** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate/pgo-u38-trn`, 11 passi incrementali, il link LTO compreso): `cda3ea427a0c+u41`, 71.481.541 byte, SHA-256 `6e6544198dc66269cb709e5e39921e63461d794bf93181273e398c7c2d9c3dd7`, NACP "Theft4-NX U41 - PGO", `0.7.0-u41`, LTO e `BANJO_PGO=use`. Nell'ELF: lo stamp, `t4_density_traffic`, `U41aggressive`, `[population]`.
- Pacchetto `out/console-runs/u41` (`tools/ultimate/run_packages/u41/assemble_u41.py`, toml da `make_tomls.py`): COPY_TO_SD (avvio 1), DIAGNOSI (avvio 2), GIOCARE.
- **Non verificato sulla Switch:** niente di U41, nemmeno che le parole dei setter in memoria siano quelle attese (il log dice `[population] the density setters found` oppure `another executable`).

Avvio 1: dall'ingresso in gioco + 120 s, 20 s di assestamento e 40 s per fascia: `U41aggressive, U41base, U41fast, U41aggressive, U41fast, U41base, U41aggressive, U41prof` (2:00-10:00). Avvio 2: `U41prof` due volte con il censimento delle attese, il profilo GPU per shader e il mix stereo (2:00-4:00). Da leggere: ms, p95, p99, GPU, `lines` e "population at the end" per preset; il censimento (`[waits]`: chi aspetta chi nel frame); il profilo per shader a 540 con i pixel; `mixer_ms_block` dell'avvio 2 contro l'1; le note dell'utente sulla città dimezzata.

## 28. U42 (2026-11-29): U41 letta (la popolazione a metà vale −11,7 %, il percorso critico è il thread principale che aspetta i suoi worker, `sub_8294E390` è la collisione e non la visibilità), la popolazione originale in tutti i preset

### 28.1 La sessione U41 [SW, `out/console-runs/u41` avvio 1 e `DIAGNOSI`, CSV, `seg_*.txt`, `renut_001.log`, `rex_profile.log` letti]

B `cda3ea427a0c+u41`. Avvio 1, medie per preset (il preset attivo e la popolazione per segmento dal `seg_*.txt`:
"traffic 1.00 -> 0.50" in aggressive e prof, "1.00 -> 1.00" in base e fast; le parole dei setter sono state trovate,
`[population] the density setters found`):

| preset | seg | popolazione | ms | fps | p95 | p99 | max | GPU | righe | audio % |
|---|---|---|---|---|---|---|---|---|---|---|
| U41base | 2, 6 | 1,0 | 61,84 | 16,2 | 69,62 | 75,60 | 146 | 49,39 | 720 | 99,93-100 |
| U41fast | 3, 5 | 1,0 | 53,45 | 18,7 | 64,09 | 76,70 | 259 | 42,59 | 540 | 100 |
| U41aggressive | 1, 4, 7 | 0,5 | 47,17 | 21,2 | 57,13 | 67,71 | 559 | 42,76 | 540 | 100 |
| U41prof | 8 | 0,5 | 45,28 | (campionatore) | 54,01 | 63,03 | 70 | 41,91 | 540 | 100 |

- **Gli effetti separati:** fast contro base −13,6 % (il layout di U39fast, ~−5 %, e la DRS a 540, la GPU −6,8 ms);
  **aggressive contro fast −11,7 % (+13 % di fps) dalla sola popolazione** (stessa DRS a 540: il budget di 34 contro
  40 ms non cambia nulla, entrambe al minimo). Il thread principale 31,2 → 25,4 ms a frame, i worker dei lavori 25,2 →
  20,9. Con la popolazione a metà il frame (47 ms) è quasi alla GPU (42,8): l'unica configurazione vicina ai 23 fps.
- Gli scatti di aggressive (234 e 559 ms) sono lo streaming della popolazione che cambia a ogni fascia.
- **Avvio 2 (DIAGNOSI, U41prof due volte, popolazione 0,5, censimento e profili accesi):** 22,4 e 20,7 fps, non
  confrontabili (misure accese).
- **Stereo (`audio_speaker_config = 1`): nessun effetto.** Mixer 2,42-2,43 ms a blocco contro 2,38-2,52 dell'avvio 1:
  GTA IV continua a mixare in 5.1.

### 28.2 Chi aspetta chi [SW, `t4_wait_census`, DIAGNOSI, 11 blocchi da 10 s nei due segmenti]

| thread | attesa | su chi |
|---|---|---|
| thread principale (id 4) | **395 ms/s** | worker dei lavori 7/8/9 (`WaitForMultiple`, ~2 a frame ciascuno) **~238 ms/s**; worker delle animazioni 17/18/19 ~128 ms/s; RenderThread 26 ms/s |
| RenderThread del gioco (id 10) | **300 ms/s** | il via del thread principale (`sub_82193000`, il semaforo +4020) |
| worker dei lavori (7, 8, 9) | ~765 ms/s ciascuno | svegliati dal thread principale ~750 volte al secondo ciascuno |

**Il percorso critico è il thread principale: il suo lavoro (~57 % del tempo) più l'attesa dei lavori che affida ai
worker (~24 %) e alle animazioni (~13 %).** Il RenderThread ha margine (aspetta il 30 %). Le catene dei chiamanti sono
vuote in questa build (le copie calde tengono `r1` in un registro locale e non scrivono la catena dei frame): solo chi
sveglia chi.

### 28.3 La funzione del 28 % [codice: `sub_8294E390`, 859 istruzioni PPC; campioni DIAGNOSI]

Non è la visibilità: è il **supporto della collisione** (GJK) di RAGE. Uno `switch` su 13 tipi di forma (sfera,
capsula, box, poliedro...) e, per i poliedri, un ciclo che cerca il vertice di massimo prodotto scalare lungo una
direzione su vertici quantizzati a 16 bit (`lvlx`/`lvrx`, `vupkhsh`, `vcfsx`, `vmaddfp`, `vmsum3fp128`, `vcmpgtfp`,
`vsel`; quattro vertici per giro). Nei campioni della DIAGNOSI è il 16 % dei worker dei lavori (28 % nella U39), poi
`sub_82221530` 10 %, `sub_821C2D10` 7 %, `sub_82954120` 5 % (il chiamante della GJK). Il ciclo dei vertici ha già
avuto la fusione dei caricamenti `lvlx`/`lvrx` (G4, −15/−20 % a vertice) e quella senza controllo (G5, worker −9 %). Una
riscrittura nativa esatta deve rifare in NEON le stesse operazioni nello stesso ordine (le stesse regole della copia
calda) e deve scegliere lo stesso vertice in caso di parità (il primo massimo, `vcmpgtfp` stretto): non fatta in U42
senza un test di equivalenza sulla console.

### 28.4 La GPU per shader a 540 righe [SW, DIAGNOSI con i contatori; contro U33 a 720]

| shader / lavoro | 540 (U41, sera) | pixel | 720 (U33) | pixel |
|---|---|---|---|---|
| luci locali `E500863C` (additive) | **5,12 ms**, 17,5 draw | 1,29 M (2,5 schermi) | 2,92 | 0,87 M |
| ombre, VS `606CAAE1` senza pixel shader | 3,90 ms, 1.788 draw | — | 5,78 (1.877 draw) | — |
| luce del sole `7B14CAC2` | 3,02 | 0,48 M | 3,61 | 0,92 M |
| copia + ripristino `B3D10598` | 2,81 | 1,91 M | 4,31 | 3,69 M |
| G-buffer `A802D336` | 2,42, 333 draw | 1,05 M | 1,72 | 0,50 M |
| composite `CC0C2F31` | 2,21 | 0,48 M | 2,88 | 0,92 M |
| resolve 1280x720 (due formati) | 2,36 | 3,88 M | 7,43 (tutti) | 9,83 M |
| `A11692B3` | 1,43 | 0,48 M | 1,52 | 0,92 M |

I passaggi a schermo intero scalano, ma meno dei pixel (`7B14CAC2` 3,9 → 6,3 ns a pixel, `A11692B3` 1,6 → 3,0): il
loro costo non è nei pixel (letture delle texture di ingresso, banda contesa con la CPU). La scena di sera ha molte più
luci: `E500863C` è il primo costo GPU di notte. Il riflesso dell'ambiente (192x192, 175 draw, 0,38 ms) e dell'acqua
(240x135, 42 draw, 0,54 ms) sono piccoli.

### 28.5 Interventi U42 [implementato; PC: test; Switch: compilato]

| file | prima | dopo | perché | rischio |
|---|---|---|---|---|
| `cpu/gta4_debug_options.*` preset | U41 | **U42base** = U41base; **U42fast** = U41fast; **U42aggressive** = U42fast a 34 ms + thread principale 0x39, worker dei lavori e delle animazioni 0x3A, RenderThread 0x3B; **popolazione 1 in tutti e tre** | 28.2: i worker che il thread principale aspetta stavano sotto il RenderThread, che ha margine | il RenderThread in ritardo (il thread principale aspetterebbe il semaforo +4024); RAGE Audio sotto tutti (audio) |
| `t4_density_*` | U41aggressive a 0,5 | spente in ogni preset, chiavi restano | richiesta dell'utente: la popolazione non si tocca | — |

**Valutato e non fatto in U42 [codice, dati]:**
- Il riflesso dell'ambiente ogni due frame (l'altro port lo fa ogni 6): 0,4 ms di GPU e ~3 % dei draw; poco guadagno per
  un rischio di difetti nei target dell'EDRAM.
- Ombre ogni due frame, ombre dei draw piccoli, luci saltate: cambiano l'immagine (l'altro port: "le ombre non si
  riducono").
- Il thread principale che esegue lui stesso i lavori mentre aspetta (un quarto worker): l'indice condiviso
  `0x83130250` e il pezzo `*0x82A939D4` lo permetterebbero, ma `sub_828E1F68` riceve il contesto del worker (possibili dati
  per worker): da verificare prima.
- La GJK in NEON (28.3); il mixer (stereo senza effetto, nessuna funzione nuova dopo le native U18).

### 28.6 Build e prova [pacchetto]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 53-55 e il piano U42). `config_check`: PASS, 0 avvisi; **0 chiavi nuove, 0 default effettivi cambiati** (solo preset). I due toml del pacchetto: PASS.
- **NRO B** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate/pgo-u38-trn`, 10 passi incrementali, il link LTO compreso): `5870dffebf03+u42`, 71.481.541 byte, SHA-256 `f530487ac75d6681694bc01ebba30dc5942787a7f44ffca78f1f120906ed8afd`, NACP "Theft4-NX U42 - PGO", `0.7.0-u42`, LTO e `BANJO_PGO=use`. Nell'ELF: lo stamp, `U42aggressive`.
- Pacchetto `out/console-runs/u42` (`tools/ultimate/run_packages/u42/assemble_u42.py`, toml da `make_tomls.py`): COPY_TO_SD (un avvio), GIOCARE.
- **Non verificato sulla Switch:** niente di U42. Atteso con la popolazione originale: U42fast come U41fast (~18,7 fps); U42aggressive da misurare. **I 23 fps con la popolazione originale non sono raggiunti da nulla di misurato finora** (28.7).

Avvio unico: dall'ingresso in gioco + 120 s, 10 s di assestamento e 45 s per fascia: `U42aggressive, U42base, U42fast, U42aggressive, U42fast, U42base, U42aggressive` (2:00-8:25). Da leggere: ms, p95, p99, GPU, la CPU per thread, l'audio (RAGE Audio sotto tutti in aggressive) e gli scatti.

### 28.7 Quanto manca ai 23 fps con la popolazione originale [stima dai dati U41]

U41fast: 53,45 ms (18,7 fps), GPU 42,6 ms. Per 43,5 ms (23 fps) servono **−10 ms sul percorso critico del thread principale** (lavoro proprio ~31 ms, attese dei worker ~20 ms a frame) e poi la GPU sotto i ~40 ms. La popolazione a metà ne toglie 6. Le leve rimaste, in ordine di resa stimata: i lavori dei worker (collisione GJK, `sub_8294E390` e i suoi chiamanti) più veloci o eseguiti anche dal thread principale; le attese dei worker accorciate (PR2); il thread di rendering di Renut (~29 ms a frame sul core 1, sopra il gioco); le luci locali di notte sulla GPU (`E500863C`, 5,1 ms).

## 29. U43 (2026-11-30): U42 letta (aggressive 18,9 fps, la GPU a 44 ms a 540 righe), la base sincronizzata fino al port 460, la barriera delle texture dei vertex shader solo quando serve

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**.

### 29.1 La sessione U42 [SW, `out/console-runs/u42`, `t4_bench.csv`, `seg_U42B_*.txt`, `renut_002.log` letti]

Un avvio, B `5870dffebf03+u42`, sette fasce da 45 s, popolazione 1,0 in tutte (`seg_*.txt`: "traffic 1.00 -> 1.00" ovunque).
Nessun crash, audio 100 % in ogni fascia (mixer 2,41-2,72 ms a blocco).

| preset | fasce | ms | fps | p95 | p99 | GPU ms | righe | render Renut ms | main % | RenderThread % | renut render % | task worker % |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| U42base | 2, 6 | 62,58 | 15,98 | 67,90 | 72,57 | 49,52 | 720 | 26,8 | 58,0 | 40,8 | 42,8 | 51,8 |
| U42fast | 3, 5 | 56,37 | 17,74 | 64,18 | 72,04 | 43,90 | 540 | 29,5 | 58,0 | 44,8 | 46,6 | 55,5 |
| U42aggressive | 1, 4, 7 | **52,89** | **18,94** | 65,35 | 74,33 | 44,00 | 540 | 33,2 | 63,6 | 52,9 | 53,4 | 59,2 |

- **PR2 (il percorso critico prima) vale −6,2 % contro fast** (52,89 contro 56,37 ms; per fascia 50,73 / 52,07 / 55,86:
  la terza, a fine avvio, con p95 71 e p99 81, la scena che cambia nell'avvio come in U36). Contro base −15,5 %.
  L'utente: 19-20 fps percepiti in aggressive.
- **In aggressive la GPU è l'86 % del frame** (44,0 su 50,7 ms nella fascia migliore): con la CPU più veloce il muro è di
  nuovo la GPU. A 540 righe il frame sotto i 43,5 ms (23 fps) chiede **anche** la GPU sotto i ~40 ms.
- I core 0-3 al 93-98 %; il thread di render di Renut 53 % di un core (33 ms a frame di lavoro occupato), il
  RenderThread di GTA IV 53 %, il thread principale 64 %.
- `uam`: 14 compilazioni in tutto l'avvio (media 5 s, in fondo), 1.211 varianti lette dalla cache: la cache DKSH U10
  regge.

### 29.2 La base di Chansey: tutti i port dal 255 al 460 [codice, base `origin/main` `3c2c86b3`]

Prima della U43 la nostra copia della base era al port 254 più 260, 283, 373, 378, 387 (doc 22 §22-§23). Dopo: 27 commit
con codice (port 255-460). Metodo:

1. `ult_port_sync.py` della base (copia con `pgo-inplace/` aggiunto ai percorsi saltati: il commit 264 cambia i `.gcda`
   di Katamari) con l'elenco completo (`ports43.json`: i 24 commit di U36 più 643a73d7, dadaf9c2, 24b21a3b): 363 file
   puliti, 157 nuovi, 48 in conflitto.
2. Ogni file in conflitto rifatto **un port alla volta** (lo strumento, quando un file ha già i marcatori di un port
   precedente, li fonde come testo: `draw.cpp` e `banjo_renut_tuning.cpp` avevano conflitti annidati), con una decisione
   per blocco.
3. I file degli hook dell'XDK di GTA IV (`d3d/hooks/*`, `d3d_native*`, che lo strumento lascia "a mano") fusi anch'essi
   port per port: le modifiche della base sono strutturali (host50, i setter con lo stato fisso, i log); gli offset di
   Katamari entrati con il port 435 (`FenceNoWrite` 0x5404, `FenceRingBits` 0x3A30) sostituiti con quelli di GTA IV
   (21512, 14904); i `static_assert` del port 334 confrontano i due layout (`d3d.h` e `d3d_native.h`) alla compilazione.
4. Un file ignorato (`sdk/thirdparty/FFmpeg/config.h`, port 264) aveva un conflitto: la forma della base.
   `tools/ultimate/BASE_COMMIT` = `3c2c86b3` (lo script delle librerie terze prende da lì lz4 e zxc, nuovi), la copia
   di `config.h` aggiornata.

| port | che cosa | decisione U43 |
|---|---|---|
| 255-283 (sasrt, banjo, blur) | render thread, memoria, DRS per modo, media | **integrati**; i media (259, 264-267, 278) compilati ma inerti per GTA IV; libopus opzionale sulla Switch (senza: silenzio, la via del PC) |
| 284-333 (asura, ilomilo, deadpool, S4ep2, blur) | correzioni di altri giochi (spente) e giri del render thread (deadpool `rs_id_4way`, `delta_copies`, `publish_all_direct`: accesi, esatti) | **integrati** |
| 334-369 (dmc, pokersmash) | layout guard, frammenti di shader, shard delle copie per CMake | **integrati** (`BANJO_HOT_SHARD_FILES` con i nostri file in più) |
| 370-393 (ssasr) | host50 (le 50 idee del thread di gioco, esatte, **accese**), il delta chain, il thread batch, submit worker (spento) | **integrati** |
| 394-399 (ssasr 1.0, Gears, Fable 2, tekken6, sleeping dogs) | triangoli oltre il fetch, query di occlusione reali (spente), guardie | **integrati**; il controllo dei toml alla configurazione (394) gira sui nostri due toml |
| 400-412 | attese del kernel di sleeping-dogs (opzione di build, spenta), handle a strisce (401), sezioni critiche sull'address wait (402), mutant veloce (403), PulseEvent esatto (404) | **integrati**; 401-403 accesi solo nell'avvio 1 del test (29.5) |
| 413-419 | stencil D3D12, giro degli shader | **integrati**; 419 (nove slot dei tipi di fetch) a **4** per GTA IV (`renut_fetch_spec_slots`): nove cambierebbero le chiavi delle pipeline e la cache DKSH U10 non risponderebbe più |
| 420-444 | **il nostro giro** (Theft4-NX) nella forma della base | la forma della base, tranne dove la nostra è di GTA IV o misurata: gli spin lock diretti con atomiche acquire/release (la base usa le `atomic_cas` generiche), il ripristino dello stencil in due passate e il drop dello Zcull sempre (la base: chiavi, spente), `ssasr_resolve_cleared_as_clear` e `t4_color_handover_off` live, il nostro semaforo sull'address wait, i campi del drawlog. Le dimensioni del port 441 a 1 MiB nel toml |
| 445-459 | forme esatte più economiche, audit delle chiavi dei memo (458: header ripuntati, slot di fetch tenuti, filtri: **candidati del lampeggio**), 44 chiavi calde senza guardia (459) | **integrati** |
| 460 | prompt | documentazione |

Esclusi: nessun port per intero; dentro i port, le parti di Katamari (toml, `dist/`, `pgo*`) come sempre.

### 29.3 Ottimizzazione nuova: la barriera delle texture dei vertex shader solo quando serve [codice]

`banjo_deko3d_vertex_texture_barrier` (port 161, acceso per GTA IV da U18 come ipotesi del lampeggio, che è rimasto)
fa una barriera **Primitives** (tutto il lavoro precedente della GPU finito) con la cache delle texture svuotata **al
primo draw con un vertex shader che legge texture dopo qualsiasi cambio di layout verso o da un layout di scrittura**:
ogni cambio di render target e ogni resolve del frame, qualunque cosa legga quel vertex shader. Indizi del costo: il
passaggio principale a 1280x720 non scende con la risoluzione (U40: 22,7 → 23,4 ms a 540 righe), segno di stalli per
draw e non di pixel; la sola variante FL1 (le barriere anche dopo i draw di depth, ~100 a frame) costava +2,4 ms di GPU
(U40).

U43 (`render/textures.cpp`, chiave live `t4_vs_barrier_precise`, vera di default): ogni immagine plume porta il numero
dell'ultimo cambio di layout verso o da un layout di scrittura (`RenderTexture::t4WriteSerial`); ogni slot bindless
ricorda la sua immagine (`Video::SetTextureSlotLocked`, azzerata a `FreeTextureSlotLocked`); al draw, gli slot dei
fetch del vertex shader (`textureFetchMask` e le parole `texture_indices` del draw) → la barriera solo se una di quelle
immagini è cambiata dopo l'ultima barriera. Le scritture fatte mentre l'immagine resta in un layout di scrittura sono
coperte dal suo cambio verso la lettura, che viene prima di ogni campionamento; i draw di depth senza cambio di layout
(FL1) restano sulla regola globale. Un vertex shader con la maschera "sconosciuta" (bit 31) o uno slot fuori tabella:
la barriera come prima. La riga `[renut] U43 vertex-texture barriers: N made, M left out` ogni 16.384 barriere.

Rischio: un'immagine scritta da una via che non cambia layout e non passa da `TransitionTextureLocked` /
`TransitionSurfaceLocked` / `TransitionDepthImageLocked` (nessuna trovata nel codice); ritorno: `t4_vs_barrier_precise
= false` (live, anche dal menu Debug).

### 29.4 Ottimizzazione nuova: il thread principale esegue il resto del lavoro che aspetta [codice]

Il lavoro che il thread principale aspetta (U41: ~24 % del suo tempo, ~2 attese a frame per worker) è la **broadphase
della fisica di RAGE**. Ricostruito dal codice generato:

- `sub_828E4288` (thread principale) produce le coppie in collisione: entrate da 48 byte in `*(*(job+20)+0)`, il loro
  numero in `+8`, mentre i lavori già partiti le consumano;
- `sub_828E2500` azzera l'indice condiviso `0x83130250` e lancia `*0x82A939D0` lavori RAGE (`sub_827EEB88`) che eseguono
  `sub_828E2350(job)`: sotto lo spin lock `0x8312F23C` (`sub_82221358`) prendono fino a `*0x82A939D4` coppie e chiamano
  `sub_828E1F68(job, parola 0, 8, 16)` per ciascuna (la narrowphase, `sub_82950DC0`, con la GJK `sub_8294E390`), finché il
  job è aperto o restano coppie;
- finite le coppie, `sub_828E4288` chiude il job (`byte +12 = 1`) e chiama `sub_828E35D0`, che aspetta **tutti** i lavori
  (`sub_827EE320` → `WaitForMultipleObjects`, attesa di tutti) e poi fa un suo passaggio finale.

Quando chiude il job, le coppie non ancora prese restano ai tre worker e il thread principale dorme. U43
(`app/src/cpu/gta4_job_poll.cpp`, chiave live `t4_main_helps_jobs`): l'SDK chiama `RexAppBeforeMultiWait(count, tipo)`
in `KeWaitForMultipleObjects` e `NtWaitForMultipleObjectsEx` prima di bloccare (definizione debole vuota, come la 424);
GTA IV la definisce: se l'attesa è "tutti" su esattamente i lavori del job, il job è chiuso e restano coppie, il thread
prende e esegue coppie **con le stesse istruzioni del worker** (lo stesso spin lock, lo stesso indice e lo stesso
blocco, la stessa chiamata) finché non ne restano, poi aspetta gli ultimi blocchi dei worker. I registri ospiti vengono
salvati e rimessi interi, il registro di controllo FP dell'host anche; il job lo registra l'hook dei worker (`r29`). Le
coppie sono le stesse e fatte una volta: cambia solo quale thread fa quale coppia (già oggi una qualsiasi dei tre).

Rischio: una funzione sotto `sub_828E1F68` che dipenda dal thread di lavoro (nessun uso di `r13` in `sub_828E1F68`;
le sue chiamate sono già eseguite da tre thread insieme). Spento di default nel codice, acceso nei preset U43 e U43old,
spento in U43base e U43nohelp: l'avvio 1 lo misura e l'avvio 2 non lo usa. Una riga `[gta4] U43 main thread helped its
physics tasks N times, M pairs` dice che gira.

### 29.5 Preset e prova [codice]

| preset | base | differenza |
|---|---|---|
| U43base (56) | U42base (720 righe) | barriera come prima, nessun aiuto: il riferimento |
| U43 (57) | U42aggressive | barriera precisa + aiuto del thread principale + resolve di un target pulito come clear (`ssasr_resolve_cleared_as_clear`, port 378, esatto) |
| U43old (58) | U43 | barriera come prima (la barriera da sola) |
| U43nohelp (59) | U43 | senza l'aiuto (l'aiuto da solo) |

Avvio 1 (`gta4-U43-test1.toml`): `U43, U43base, U43old, U43nohelp, U43, U43nohelp, U43old, U43` da +120 s, 10 s + 45 s a
fascia, con i port 401-403 accesi (`kernel_handle_lookup_striped`, `kernel_critsec_direct_futex`,
`thread_mutant_acquire_fast`). Avvio 2 (`test2`): quei tre spenti e niente aiuto, `U43nohelp, U43base, U43nohelp, U43old,
U43nohelp` (U43nohelp contro quello dell'avvio 1: le chiavi del kernel; il ripiego se l'avvio 1 si blocca). Avvio
FLICKER facoltativo: lo Zcull spento (`banjo_deko3d_zcull = false`), solo U43 (29.7). GIOCARE: U43nohelp.

### 29.6 Valutato e non fatto in U43 [codice]

- **La GJK in NEON** (`sub_8294E390`): 16 % dei worker nella DIAGNOSI U41; con l'aiuto del thread principale il suo costo
  si divide su quattro thread. Resa stimata −1/−2 ms a frame, rimandata.
- **Le luci locali** (`E500863C`, 5,1 ms di notte): nessuna riduzione esatta trovata senza cambiare l'immagine.
### 29.7 Il lampeggio di insegne, cassonetti e ombre [codice, ipotesi]

Già esclusi dalle prove: il clamp 7e3 (R1), la barriera dei vertex shader (R3, FL1), le resolve saltate (R4), il
depth hand-over (R5, inconcludente), i kick submit (KS1), la fase dei comandi. Due piste nuove in U43:

1. **I memo del percorso veloce** (port 450 e 458 della base, entrati con il sync): risposte tenute con tipi di fetch
   vecchi (fetch 4-8), header di superfici ripuntati, slot di fetch e filtri tenuti. Un oggetto che a volte si
   disegna con la texture o il filtro di un altro è proprio un lampeggio di pochi oggetti. Se la U43 lo riduce, la causa
   era lì (da guardare nell'avvio 1).
2. **Lo Zcull** (mai provato): deko3d lo azzera solo al cambio di target di depth; noi dopo i ripristini della depth e le
   copie. Un'immagine di depth scambiata (hand-over, immagini tenute) o una depth scritta da una via che lo Zcull non
   vede lascerebbe dati vecchi e taglierebbe pixel buoni a frame alterni. L'avvio FLICKER (Zcull spento, solo
   diagnosi: costa GPU) lo dice.

### 29.8 Stima [stima]

Dal sync: host50 (ssasr-nx +3,7 % di fps), i giri del render thread di deadpool e sasrt e la pulizia dei percorsi caldi
(459) sul thread di render di Renut (33 ms a frame in aggressive); la barriera precisa sulla GPU (fino a qualche ms se le
barriere sono ~100-200 a frame); l'aiuto del thread principale sul percorso critico (fino a −3/−6 ms se le coppie
rimaste alla chiusura sono molte); 401-403 sulle attese del thread principale. La PGO del profilo U38 non copre più le
funzioni del renderer cambiate dal sync (GCC le compila senza profilo): una parte del −13 % della PGO può mancare finché
non si rifà l'addestramento. **I 23 fps non sono dimostrati finché la console non li misura.**

### 29.9 Build, prova e pacchetto [PC, Switch toolchain]

- `run_all`: **PASS 11/11** (`test_bench_plan` con i preset 56-59). `config_check`: PASS; snapshot rifatto (i default
  cambiati dalla base: il pavimento DRS agganciato 972, il seed-direct del port 263 spento; `gta4_diag_ps_constants`
  sostituita da `renut_diag_ps_constants` del port 444). I quattro toml del pacchetto: PASS.
- **Nessuna prova sul PC**: un build PC dopo modifiche all'SDK ricollega `rexglue.exe` e rifà `post_codegen` sull'albero
  già processato (non idempotente): non fatto. Il primo controllo è la build della Switch.
- La build della Switch (`build_switch.bat pgo`, profilo `ultimate/pgo-u38-trn`, un job, `-k 0` per vedere tutti gli
  errori in un passo) ha trovato quello che la fusione aveva rotto, corretto in commit a sé: libopus assente
  (2acd7a2, opzionale), `config.h` di FFmpeg in conflitto (file ignorato), `game_menu_combo` doppio (dd3d86f),
  `Deko3DInvalidateZcull` doppia (79b7648), i blocchi degli hook di GTA IV risolti in blocco come "nostri" e rifatti uno
  per uno (328097b, eeef4f6: offset del port 334 ai valori U42, rampa gamma 14988, ritaglio del port 169 lasciato fuori
  come in U42, `RingSinkSize()`), le definizioni FPCR U23 perse con il blocco del port 424 (b98964d, trovate dal link).
- **NRO B** [verificata sul file]: `theft4-ultimate-u43-pgo.nro`, **74.320.069 byte**, SHA-256
  `f12ab2931a730bcc8c8bc1fb2e04f08e7206a764922c0b13413565adc3e70cac`, stamp `b98964dd06c7+u43`, NACP "Theft4-NX U43 -
  PGO" / `0.7.0-u43`, LTO + PGO use. Nell'ELF: lo stamp, `U43nohelp`, le righe "U43 main thread helped" e "U43
  vertex-texture barriers"; nel toml incorporato `renut_fetch_spec_slots = 4`, `renut_ring_sink_mb = 1`,
  `renut_stage_core3_fallback = true`. La NRO è 2,8 MB più grande della U42 (i ~200 port).
- Pacchetto `out/console-runs/u43` (`tools/ultimate/run_packages/u43`): COPY_TO_SD (B + toml dell'avvio 1), AVVIO1
  (vuota, per i log), AVVIO2, FLICKER, GIOCARE (U43nohelp), `LEGGIMI-U43.txt`, `SHA256SUMS.txt`, `package.json`.
- **Non verificato sulla Switch: niente della U43.** Primi rischi: l'avvio con ~200 port nuovi (host50, gli hook fusi),
  l'aiuto del thread principale (spento nell'avvio 2), le chiavi del kernel (spente nell'avvio 2), la cache DKSH con le
  chiavi della lista di pipeline versione 8.

## 30. U44 (2026-11-30): U43 letta (−10 % contro la U42: il thread di render di Renut +35-40 % a draw, ~250 shader compilati in gioco, l'aiuto e le attese del kernel senza effetto), la sessione 1 (profilo e addestramento PGO)

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**.

### 30.1 La sessione U43 [SW, `out/console-runs/u43` AVVIO1, AVVIO2, FLICKER; CSV, `seg_*.txt`, `renut_001.log`, `banjo_profiler.log`, `deko3d_variants.txt` letti]

| avvio | preset | fasce | ms | fps | p99 | max | GPU | render Renut ms | uam % |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1 (401-403 accese) | U43 | 1, 5, 8 | 60,48 | 16,6 | 93,8 | **2.680** | 40,8 | 42,2 | 6,6 |
| 1 | U43base | 2 | 69,13 | 14,5 | 77,9 | 139 | 48,8 | 35,5 | **43,9** |
| 1 | U43old | 3, 7 | 59,05 | 16,9 | 93,7 | 751 | 41,1 | 41,9 | 6,5 |
| 1 | U43nohelp | 4, 6 | 58,97 | 17,0 | 98,2 | 1.166 | 41,6 | 42,2 | 6,6 |
| 2 (401-403 spente) | U43nohelp | 1, 3, 5 | 58,79 | 17,0 | 101,4 | 336 | 41,9 | 45,3 | 3,7 |
| 2 | U43base | 2 | 67,57 | 14,8 | 77,8 | 160 | 49,1 | 37,6 | 30,4 |
| 2 | U43old | 4 | 61,49 | 16,3 | 116,9 | 203 | 45,5 | 48,9 | 0,5 |
| U42 | U42aggressive | 1, 4, 7 | 52,89 | 18,9 | 74,3 | 441 | 44,0 | 33,2 | 2,5 |
| U42 | U42base | 2, 6 | 62,58 | 16,0 | 72,6 | 77 | 49,5 | 26,8 | 1,3 |

**La U43 è una regressione del ~10 % a parità di preset** (U43nohelp ≈ U42aggressive senza novità: 58,8-59,0 contro
52,9 ms; U43base contro U42base: 67,6-69,1 contro 62,6). Le cause, dai log:

1. **Il thread di render di Renut costa di più a draw** [SW]: nello stesso preset a 720 righe 8,4 µs (U42base:
   27,7 ms / 3.305 draw) → 11,3-11,6 µs (U43base); nei preset "aggressive" 9,9 → 13,9 µs (+35-40 %). Nella scena del
   menu (60 fps, ~157 draw a frame) la U43 è invece **più economica** (1,58 contro 1,85 ms a frame): il codice nuovo non
   è più lento in sé, lo è nel gioco. Il gioco aspetta il renderer: **attese sulle fence 15 → 149 ms al secondo**
   (`[renut] game thread's waits for the renderer`), ~10 ms a frame. Il percorso critico della U43 è il thread di
   render, non più la GPU (40-42 ms) né i worker.
   Ipotesi principale: **il profilo PGO** (addestrato sul codice U38) non copre più le funzioni del renderer cambiate
   dal sync, compilate quindi senza profilo (nella U34 la PGO valeva −13,3 % sul frame e `FastDrawLocked` +22 %). In più
   `FastDrawLocked` ha ~110 righe nuove di controlli di altri port (header dei target spostati, depth inutilizzata, dmc,
   asura, ssasr), ciascuno piccolo. Senza campioni per funzione non si può dire quanto pesa ognuno (30.3).
2. **~250 shader compilati durante il gioco** [SW] (U42: 14 in tutto l'avvio): 137 nell'avvio 1, 115 nell'avvio 2,
   altri nella FLICKER, 2-4 s l'uno sul core 3 (il core 3 al 99,7 % anche in U43base; `uam` 43,9 % di un core nella fascia
   a 720). Le varianti nuove differiscono quasi tutte nella costante 926 (`fetch_pad`) col **bit 31 spento**: è
   `one_x` di sasrt ("i target del draw a scala 1"), che ora si spegne alle altezze della risoluzione dinamica; la U42 non
   aveva mai varianti così. Ogni pipeline esiste quindi due volte (720 e scalata). La cache della SD le impara (2.183 →
   2.372 colpi), ma ogni fascia a 720 dopo fasce a 540 ne chiede di nuove.
3. **L'aiuto del thread principale (MH1): nessun guadagno** [SW]: 196.249 coppie eseguite dal thread principale, ma
   U43 = U43nohelp (60,5 contro 59,0 ms) e la CPU del thread principale 56 → 67 %. Conferma che la broadphase non è il
   percorso critico della U43. Tolto dai preset (il codice resta, spento).
4. **Le attese del kernel dei port 401-403 (KW1): nessun guadagno, blocchi lunghi** [SW]: U43nohelp avvio 1 contro
   avvio 2 uguale (58,97 contro 58,79 ms), ma l'avvio 1 ha 7 blocchi oltre 1 s (fino a 2,68 s) contro 2 dell'avvio 2. I
   blocchi dell'avvio 1 hanno il thread principale nell'attesa della broadphase e i worker nel loro ciclo. Spente.
5. **La barriera precisa (VB1) funziona ma non cambia il frame** [SW]: 437.071 barriere lasciate fuori, 16.385 fatte
   (−96 %), U43 contro U43old uguale (60,5 contro 59,1 ms), GPU uguale. Le barriere non erano il costo della GPU. Tenuta
   (nessun danno, meno lavoro).
6. **FLICKER** [SW, l'utente]: con lo Zcull spento il lampeggio resta → FL2 **N**.
7. Audio 100 % in ogni fascia; l'I/O lento (`[io] SLOW`, 300 righe) è come nella U42.

### 30.2 Cosa cambia nella U44 [codice]

| file | cosa | perché |
|---|---|---|
| `cpu/gta4_debug_options.*`, `bench_plan.h` | preset **U44ref** (U42aggressive com'era), **U44** (= U43nohelp: barriera precisa, resolve di un target pulito come clear, niente aiuto), **U44prof** (U44 + campionatore) | 30.1 punti 3-5 |
| toml | 401-403 spenti, `t4_main_helps_jobs` spento | 30.1 punti 3-4 |
| build | **NRO di addestramento PGO** dal codice attuale (`build_switch.bat pgogen`, `THEFT4_BUILD_LABEL=u44trn`) | 30.1 punto 1 |

### 30.3 Il piano: due sessioni sulla console

La regola "la prossima build non deve essere una regressione" esclude una U44 col profilo U38: sarebbe la U43. E le
ottimizzazioni del renderer vanno messe **prima** dell'addestramento (GCC scarta il profilo di una funzione che cambia).

- **Sessione 1** (`out/console-runs/u44s1`, ~25 min): avvio PROFILO con la NRO U43 già sulla SD e il campionatore
  acceso (dove il thread di render passa il tempo sul codice sincronizzato); avvio ADDESTRAMENTO con la NRO T (14 minuti
  a fasi: a piedi, in auto, azione, interni).
- Poi sul PC: le funzioni calde del thread di render dai campioni → correzioni mirate (togliere o rendere economici i
  controlli dei port che costano a GTA IV); il profilo nuovo (`tools/pgo_merge.py`); la U44 finale `build_switch.bat pgo`.
- **Sessione 2**: U44 contro la NRO U42 nello stesso giorno (stessa strada), un avvio ciascuna; poi giocare.

### 30.4 Build e pacchetto della sessione 1 [PC, Switch toolchain]

- `run_all` **PASS 11/11** (`test_bench_plan` con i preset 60-62); `config_check` sui tre toml della sessione: PASS.
- **NRO T** (`build_switch.bat pgogen`, build completa, 755 passi, `-k 0`, nessun errore): `323b6660f597+u44trn`,
  102.971.589 byte, SHA-256 `30df68ed1b6f582843d8ed92b37c3910f839b818cca742e5505dd31e9aad79b7`, NACP "Theft4-NX U44 - PGO
  training" / `0.7.0-u44trn`, `BANJO_PGO=generate`, senza LTO.
- Pacchetto `out/console-runs/u44s1` (`tools/ultimate/run_packages/u44`): PROFILO (toml per la NRO U43 già sulla SD,
  `switch_profile_stacks = true`, preset U43nohelp), PGO_TRAINING (T e il suo toml: U43base, 720 righe, mixer fuori dal
  core 3), GIOCARE (U43 a U43nohelp), `LEGGIMI-U44-sessione1.txt`.
- **Niente di U44 è stato misurato sulla Switch.** Le cause del 30.1 punto 1 sono un'ipotesi da confermare con i campioni
  del PROFILO.

## 31. U44 finale (2026-12-01): la sessione 1 letta (campioni del thread di render, profilo PGO nuovo, stalli), il lavoro che GTA IV non usa tolto dal thread di render, la risoluzione dinamica senza ricreare target, la NRO col PGO nuovo

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**.

### 31.1 La sessione 1 [SW, `out/console-runs/u44s1` PROFILO e PGO_TRAINING]

**PROFILO** (NRO U43 a U43nohelp, campionatore delle pile a 1 ms; `rex_profile.log`, `renut_001.log`,
`banjo_profiler.log`; simboli dall'ELF `out/console-runs/u43/elf-B`; `tools/ultimate/run_analysis/thread_samples.py` e `sym_offsets.py`):

- In strada a 15-21 fps: il thread di render di Renut 38-62 ms a frame, la GPU 36-50 ms, ~3.300 draw a frame
  (~11,5 µs a draw, come la U43). Il gioco aspetta il renderer sulle fence 21-100 ms al secondo.
- **Dove passa il tempo il thread di render** (campioni "in esecuzione" di 7 intervalli in gioco, 1.148 campioni; tra
  parentesi la U41 `DIAGNOSI`, 2.220 campioni, stessa misura): `FastDrawLocked` 22,4 % (19,9), `PushFloatConstants`
  7,7 (7,6), `WholeGeometryTry` 7,4 (10,8), `PagesClean` 4,2 (4,1), `DrawStateLocked` 4,0 (1,0), `Run` 3,9 (7,0),
  `DeviceForDraw` 3,5 (nuova), `FillTextures` 2,7 (3,7), `BindWholeStreams` 2,4, `RenderStateIdLocked` 2,4 (nuova),
  `CapturePool::Give` 2,4, `GetHostSurfaceLocked` 2,2 (1,8). La ripartizione è quasi quella della U41: il +35-40 % a draw
  della U43 è un rallentamento **uniforme**, il segno del profilo PGO perso (le funzioni del renderer cambiate dal sync
  compilate senza profilo, 30.1 punto 1), più le funzioni nuove dei port (~6 punti).
- **Le istruzioni calde** (`tools/ultimate/run_analysis/insn_around.py`): le due di `DrawStateLocked` (38 campioni, ~3,3 % del thread) sono due letture
  della memoria del gioco del test dei triangoli fuori dal buffer dei port 394/448 (`ssasr_oob_triangles`: l'header
  dell'index buffer e l'ultimo triangolo, due cache miss a ogni draw indicizzato), che in tutta la sessione **non ha
  tagliato nessun draw** (nessuna riga del suo rapporto). Le altre calde sono cache miss sugli oggetti del renderer (le
  `CachedStream` in `WholeGeometryTry`/`ProveCopyRange`/`BindWholeStreams`, le catture in `CapturePool::Give`, lo slot
  dell'anello in `Run`): un oggetto freddo toccato per draw.
- **Shader**: in questo avvio solo 7 compilazioni (la cache della SD ha imparato le varianti della U43), 0 draw in
  attesa di una compilazione. Ma la risoluzione dinamica è cambiata **46 volte in ~5 minuti** (540-720, sei altezze) e a
  ogni passaggio per 720 le pipeline passano alla loro copia col bit 31 di 926 (`sasrt_gpu_one_x`), un'altra variante.
- **Target ricreati**: un insieme di target che non è né quello della 3D né il precedente va dopo 8 frame
  (`sasrt_retire_stale_sets`); con sei altezze ogni cambio ne ricreava uno sul thread di render (`deko3d.log`: blocchi
  di memoria da 5-10 ms l'uno, attese del kernel in `dkMemBlockCreate`/`MapBufferEx` tra i campioni).
- **Stalli oltre 1 s** (5 dump del watchdog, 1,4-2,3 s ciascuno): in 4 su 5 il thread principale aspetta l'Event
  0xf80012c8 (impostato ~30 volte in tutta la sessione) dentro `sub_827F13D8`, che è un `RtlEnterCriticalSection`, mentre
  smonta un albero (`sub_822EAD18`, ricorsiva, un `sub_8218BE78` per nodo: probabilmente il rilascio di oggetti di una
  zona): **aspetta una sezione critica tenuta da un altro thread per più di un secondo**. Tutti gli altri thread del
  gioco aspettano; in 3 dump su 5 l'unico che lavora è `uam compile`; il thread di render del gioco (T4 Render) non
  compare nei dump. Chi tiene la sezione critica **non è identificato**: non è un'attesa di fence del renderer (in quei
  frame 0-8 ms). Il prossimo passo: il dump che stampa il proprietario (`OwningThread`) di una sezione critica attesa.
- Negli scatti sotto il secondo (`== during the hitches`): il thread di render del gioco è in `CaptureDelta` e
  nell'anello verso Renut pieno (la contropressione del thread di render di Renut), il principale nell'attesa dei suoi
  worker.

**PGO_TRAINING** (NRO T `323b6660f597+u44trn`, U43base, 14 minuti a fasi): uno stream `banjo_pgo_1.stream` (8,8 MB),
572 file. Fuso con `ultimate/tools/pgo_merge.py` in `ultimate/pgo-inplace` (il profilo U33 di prima spostato, non
cancellato, in `ultimate/pgo-inplace-pre-u44`) e copiato in **`ultimate/pgo-u44-trn`** (quello che la build usa).
**Copertura** [PC, `tools/ultimate/run_analysis/pgo_counts.py`: i record `__gcov_.` dell'ELF di T legati agli ident dei .gcda]: 73.860 funzioni
del renderer, di plume e del backend nel profilo, 23.121 con conteggi; tutte le funzioni calde dei campioni hanno
conteggi alti (`FastDrawLocked` 246 M, `PushFloatConstants` 296 M, `GatherTargets` 201 M, `RenderStateIdLocked`
263 M, `DeviceForDraw` 75 M, `CaptureDelta` 113 M, ...; ~22 M draw nell'addestramento). Il codice della U44 è quello
di T (`323b666`) più le modifiche del 31.2: solo le funzioni toccate lì perdono il profilo (nessuna calda).

### 31.2 Cosa cambia nella U44 [codice, `fa808f3`]

| dove | cosa | perché (31.1) |
|---|---|---|
| build | NRO **col profilo nuovo** (`build_switch.bat pgo`, `THEFT4_PGO_DIR=ultimate\pgo-u44-trn`) | il profilo U38 non valeva più per il renderer sincronizzato |
| `gta4_switch_defaults.toml` | `ssasr_oob_triangles = false` | due cache miss a draw, ~3,3 % del thread di render, nessun taglio in GTA IV |
| `gta4_switch_defaults.toml` | `sasrt_gpu_one_x = false` | una sola variante di ogni pipeline a ogni altezza (prima: copia a 720 e copia scalata) |
| `gta4_switch_defaults.toml` | `banjo_renut_dynamic_steps = 1` (540 648 720; docked 972 1044 1080), `banjo_renut_dynamic_up_s = 2.0` | 540 e 648 tengono per sempre i due codici di scala impostabili |
| `render/surfaces.cpp` | **`t4_drs_keep_sets`** (nuova, accesa): con la risoluzione dinamica attiva e la memoria non bassa, gli insiemi di target dei codici 2, 4, 6 restano come quello della 3D (`sasrt_retire_current_idle_frames`) invece di andare dopo 8 frame | nessun cambio di altezza ricrea più target sul thread di render |
| `render/textures.cpp`, preset | `t4_vs_barrier_precise` spenta di default; **U44 = U44ref = le chiavi di U42aggressive** (senza la barriera precisa né il resolve di un target pulito come clear) | neutra sul frame nella U43 e un rischio di correttezza: un'immagine che la tabella degli slot non conosce salta una barriera necessaria (le luci esterne la usano per i loro test di profondità) |

Non cambiato: popolazione 1, audio, luci, ombre, effetti; l'aiuto del thread principale (MH1) e le attese del kernel
(KW1) restano spenti. `run_all` **PASS 11/11** dopo il nuovo snapshot dei default (i cinque cambi sopra);
`config_check --toml` PASS sui quattro toml della sessione 2.

**Stime** [stima, da confermare nella sessione 2]: il profilo nuovo dovrebbe riportare il thread di render vicino alla
U42 (8,4-9,9 µs a draw contro 11,3-13,9), cioè ~28-33 ms a frame in strada invece di ~39; il test dei triangoli ~1 ms
in meno; niente target ricreati ai cambi di altezza. Il frame resta però limitato anche dalla GPU (36-41 ms nella U43 e
nel PROFILO): 23 fps fissi richiedono anche lavoro sulla GPU (luci locali, ombre), non fatto in questo ciclo.

### 31.3 Non fatto in questo ciclo (e perché)

- Riscritture delle funzioni calde (`FastDrawLocked`, `WholeGeometryTry`, `PushFloatConstants`): ogni funzione cambiata
  dopo l'addestramento perde il profilo (nella U34 la PGO valeva +22 % su `FastDrawLocked`), e i loro costi sono cache
  miss su oggetti del renderer, non istruzioni in più: serve un cambio della disposizione dei dati, da addestrare di nuovo.
- Lo stallo oltre 1 s del thread principale (31.1): il thread principale aspetta una sezione critica durante lo
  smontaggio di un albero; chi la tiene non è nei dump. Serve il proprietario della sezione critica nel dump del watchdog
  (una build in più: non in questa, già avviata quando è emerso).
- GJK, IA, animazioni, priorità, aiuto del thread principale, attese del kernel: fuori da questo ciclo (la richiesta).
- Lampeggio e linee bianche: la barriera precisa è tolta (era l'unica novità della U43 sulla sincronizzazione della GPU);
  le linee bianche vanno confermate nella sessione 2 (anche: pioveva?).

### 31.4 Build e pacchetto della sessione 2 [PC, Switch toolchain]

- **NRO F** (`build_switch.bat pgo`, LTO, `THEFT4_PGO_DIR=ultimate\pgo-u44-trn`): `fa808f38c4b4+u44`, 73210053 byte, SHA-256 `1af2210098c8e3aa69bb40f35fd3c52a557a4f08c56a331bc884b78df8bbc72a`, NACP "Theft4-NX U44 - PGO" / `0.7.0-u44`.
- **NRO N** (`build_switch.bat lto`, stesso commit, senza PGO): `fa808f38c4b4+u44nopgo`, 73312453 byte, SHA-256 `1c8c6862e300d244f6171b6354325aac773f84101db953c1fe506a7f4d5428b6`, NACP "Theft4-NX U44 - senza PGO" / `0.7.0-u44nopgo`.
- Pacchetto `out/console-runs/u44` (`tools/ultimate/run_packages/u44`: `make_tomls_s2.py`, `assemble_u44s2.py`, `LEGGIMI-U44.template.txt`): AVVIO1-U42 (la NRO U42 a U42aggressive), AVVIO2-U44 (F a U44), AVVIO3-U44-senza-PGO (N a U44, facoltativo), GIOCARE; ogni avvio da 120 s, 6 fasce da 10 + 45 s, stessa strada, popolazione 1. `LEGGIMI-U44.txt` in italiano.
- **Niente della U44 è stato misurato sulla Switch**: le stime del 31.2 restano stime fino alla sessione 2.

## 32. U45 (2026-12-02): la sessione 2 della U44 letta (U44 ~20 fps in strada, U42 ~19,5, senza PGO ~15), la causa dei blocchi di 1-8 s trovata e corretta, i delta marcati del renderer tenuti per tutta la partita, il proprietario dei lock nei dump, l'addestramento PGO su una partita vera

Etichette: **[SW]** console, **[PC]**, **[codice]**, **[stima]**.

### 32.1 La sessione 2 della U44 [SW, `out/console-runs/u44`]

Tre avvii, stessa strada, 6 fasce da 45 s da 120 s (`t4_bench.csv`), clock standard, popolazione 1:

| avvio | fps per fascia | media | GPU | render thread | note |
|---|---|---|---|---|---|
| AVVIO1 U42 (U42aggressive) | 19,88 19,59 19,55 19,28 19,43 19,34 | **19,51** | 33,2-34,0 ms | 31,8-34,2 ms | 0 stalli; 1 compilazione |
| AVVIO2 U44 F (U44) | 20,45 **8,10** **12,12** 19,10 20,10 19,36 | 19,97 nelle fasce 1, 5, 6 | 31,6-33,7 ms | 30,2-32,9 ms | **16 stalli** (fino a 7.886 ms), 20 compilazioni da 13,4 s in media |
| AVVIO3 U44 N (senza PGO) | 16,40 15,01 14,57 15,26 15,43 (5 fasce) | **15,33** | 40,6-48,8 ms | 49,3-54,1 ms | 0 stalli; 3 compilazioni |

- **Il PGO nuovo vale**: F contro N +30 % di fps; il thread di render di Renut 30-32 contro 49-54 ms a frame. (N girava a
  621-720 righe: la risoluzione dinamica, che guarda anche la CPU, saliva perché il frame era della CPU; la GPU più
  alta di N è anche per questo.)
- **F contro U42: +2,4 % nelle fasce senza stalli** (19,97 contro 19,51), con il p50 47,9-50,7 contro 49,7-51,4 ms.
- **Dove va la CPU** (fascia 1 di F, % di un core): main 62,8, render di Renut 57,6, render di GTA IV 55,2, mixer 47,5,
  3 task worker 55,7, RageAudio 21,0, animazioni 17,2, XMA 6,7, uam 6,5, AudioUpd 5,9; i core 94,3 / 94,4 / 93,9 /
  99,7 % occupati. **La CPU è satura su tutti e quattro i core**: il frame (49 ms) non è limitato da un thread solo né
  dalla GPU (33 ms), ma dal lavoro totale; il thread principale aspetta i worker ~40 % del frame (sessione 1).

**I blocchi di 1-8 s della U44** (3:20, 3:40, 4:30 dell'utente; 16 dump del watchdog in `banjo_profiler.log`, i nomi
dall'ELF `elf-F` con `tools/ultimate/run_analysis/sym_offsets.py`): in ogni dump
- il thread principale (Main XThread) aspetta il semaforo 0xf8000fe8, rilasciato una volta a frame dal thread
  dell'aggiornamento audio (AudioUpd);
- AudioUpd (da `sub_8229FC10`) e il thread dei percorsi T4 Path (da `sub_82639D00`) aspettano la stessa sezione critica
  globale **0x82C8E1F0** (l'Event 0xf800129c; `sub_827F13D8` è il lock con scope; 11 funzioni la prendono, in due
  gruppi: 0x8229F-0x822A2 e 0x82639-0x8263A); T4 Path risulta svegliato ("set AFTER the wait began") ma non gira per
  6 s;
- in quel momento lavorano solo il mixer, RageAudio e **`uam compile`** (438-448 ms di CPU ogni 2 s, in
  `nv50_ir::PostRADualIssue`), e il thread di render di GTA IV è a 0 % (la GPU 1-4 ms a frame).
La causa: **`Deko3DDevice::compile` prestava la priorità di chi aspetta al thread di uam anche quando aspettava il
worker delle pipeline (0x3B, un thread che non disegna)**. Con la U44 (`sasrt_gpu_one_x = false`) servivano varianti
nuove che la cache della SD non aveva: 20 compilazioni "blocking (prebuild waits)" da 13,4 s in media (il core 3 è
pieno del mixer), ciascuna a 0x3B sul core 3. T4 Path è 0x3B e **solo sul core 3** (`t4_core_path_server = 2`); Horizon
non alterna i thread di pari priorità: finché uam compila, T4 Path non gira, e con lui la sezione critica che AudioUpd
aspetta, e il thread principale che aspetta AudioUpd. La U42 (1 compilazione) e la N (3, dopo che la F aveva riempito la
cache) non ne hanno. Gli scatti di 100-480 ms scendendo in strada (frame 2412-3426) cadono sulla compilazione delle
23:01:28 (stesso meccanismo, più breve) e sul cambio dei delta marcati (sotto).

**I delta marcati spenti in ogni avvio U43-U44**: il sync ha portato `ssasr_renut_host50` #2 (il thread di render del
gioco confronta solo i pezzi del device che i setter o i tag sporchi nominano, invece di tutti i 40 pezzi letti a ogni
draw). Il controllo a campione lo spegne alla prima modifica non marcata, e in **tutti** gli avvii U43, U44 e
nell'addestramento U44 è successo entro un minuto, sempre sui pezzi **0x3140** (il viewport, che GTA IV scrive in
linea) o **0x3180** (scissor, shader, predication). Da lì il confronto di tutto il device a ogni draw
(`Lines64DifferMask` 8,9 % del thread di render di GTA IV nella sessione 1, più parte di `CaptureDelta` 7,7 %).

**La risoluzione dinamica dopo uno stallo**: mentre il gioco è fermo Renut presenta frame ripetuti da ~1 ms di GPU
(521 in 10 s contro 53 frame del gioco); la media scende, l'altezza sale a 720 righe, e quando il gioco riparte la GPU
costa 41-43 ms per qualche secondo (23:04:41-23:05:18).

**Glitch**: l'utente li vede meno, ma restano su insegne, cassonetti, vetri, occhiali da sole (troppo luminosi). La
pista R13 (le occlusion query di D3D non eseguite) è **esclusa [codice]**: nel codice ricompilato di GTA IV non c'è
nessun pacchetto `EVENT_WRITE_ZPD` (ci sono `EVENT_WRITE`, `EVENT_WRITE_SHD`, `WAIT_REG_MEM`). I materiali colpiti
hanno in comune riflessi e speculare (la mappa di riflessione che GTA IV rende a ogni frame): da verificare con le foto
della sessione 1 della U45; nessuna modifica alla cieca.

### 32.2 Cosa cambia nella U45 [codice]

| dove | cosa | perché (32.1) |
|---|---|---|
| `plume_deko3d.cpp` | `Deko3DDevice::compile` presta la priorità solo quando aspetta un thread che disegna | i blocchi di 1-8 s: uam resta a 0x3E (sotto tutti i thread del gioco) quando aspetta il worker delle pipeline |
| `wait_registry`, `xobject.cpp`, `stall_watch_switch.cpp` | ogni attesa registra l'indirizzo guest dell'oggetto e il KTHREAD di chi aspetta; il dump stampa, per un Event dentro una `RTL_CRITICAL_SECTION`, lock count, ricorsione e **il proprietario per nome** | il proprietario che i dump della U44 non sapevano nominare (la richiesta dell'utente) |
| `queued.cpp`, `t4_marked_tail_compare` (accesa) | i delta marcati confrontano sempre i pezzi 0x3140 e 0x3180 | restano accesi per tutta la partita; se un terzo pezzo non marcato salta fuori, il controllo a campione torna al confronto completo di oggi |
| `surfaces.cpp`, `frame_stats` (`t4_drs_game_frames_only`, accesa) | la risoluzione dinamica conta solo i frame della GPU con un frame nuovo del gioco | niente 720 righe dopo uno stallo |
| build | il profilo PGO rifatto sul codice della U45 su una partita vera (sessione 1: a piedi, auto, combattimento, interni, strada ferma) | il profilo U44 era di 14 minuti nella strada; le funzioni dei delta marcati non avevano conteggi |

### 32.3 La sessione 1 della U45 [PC, Switch toolchain; da fare sulla console]

- **NRO T** (`build_switch.bat pgogen`, senza LTO, strumentata): `ffaa3ac7ad62+u45trn`, 102,979,781 byte,
  SHA-256 `6a1b014269704acbbef2798aaaff15133b23d89af2029111186cafa3d953aa4a`, NACP "Theft4-NX U45 - PGO training" / `0.7.0-u45trn`; cache delle shader
  `uam110-sw8-bnx4 1d6f7737741daedb` (quella della U44: la cache della SD resta valida).
- Pacchetto `out/console-runs/u45s1` (`tools/ultimate/run_packages/u45`: `make_tomls_s1.py`, `assemble_u45s1.py`,
  `LEGGIMI-U45-sessione1.template.txt`): un avvio di ~20 minuti a fasi (a piedi 5, in auto 6, combattimento 3, interni
  2, strada ferma 3), al preset U44 con il mixer al core della base; la copia della cache shader della SD in
  `CACHE_SD` (per una cache già pronta nella beta) e le foto dei glitch in `FOTO`.
- Dopo la sessione: `ultimate/pgo-inplace` (il profilo U44) rinominato `pgo-inplace-u44`, lo stream fuso in un
  `pgo-inplace` nuovo (`ultimate/tools/pgo_merge.py --gen-build`), copiato in `ultimate/pgo-u45-trn`; la NRO F con
  `THEFT4_PGO_DIR` lì; sessione 2: U44 contro U45 nella stessa strada (`make_tomls_s2.py`, `assemble_u45s2.py`,
  `LEGGIMI-U45.template.txt`).
- `t4_drs_game_frames_only` è entrata dopo la NRO T (`93e5710`): una volta a frame, nessun peso per il PGO.
- La compilazione dei due oggetti cambiati è stata provata per la Switch; `run_all` PASS 11/11.

### 32.4 Il disco C (2026-12-02)

Prima: C 227,3 GB occupati, 10,1 GB liberi. Archivio ordinato in **`D:\Archivio-C`** (robocopy `/E /COPY:DAT`, i log in
`D:\Archivio-C\_logs`), ogni file confrontato con SHA-256 (originale contro copia riletta da D) prima di toccare C:

| cosa | dimensione | verifica | su C |
|---|---|---|---|
| `C:\Backup Switch` (emuMMC) → `D:\Archivio-C\Backup Switch` | 29,72 GB, 4.206 file | identici, 0 problemi | **originale ancora su C**: lo strumento blocca la cancellazione di una cartella della radice di C; da cancellare a mano |
| `C:\dev\Theft4` (repository vecchio, con `eu-private`) → `D:\Archivio-C\dev\Theft4` | 8,31 GB, 172.586 file | identici, 0 problemi | sostituito da una **giunzione** `C:\dev\Theft4` → D (i percorsi di `renut_switch_shaders.ps1` e `build_variants.sh` funzionano ancora) |
| `Downloads\StarCraft64-NX-v1.5-personal`, `Downloads\gameloft` → `D:\Archivio-C\Downloads` | 1,84 + 1,16 GB | identici, 0 problemi | originali nel **Cestino** |
| `AppData\Local\Temp`: 81 cartelle estratte dal Visual Studio Installer (una ogni 3 ore da ottobre) e `aw4aehul` (i pacchetti temporanei dell'installazione del 16-17 novembre) | ~10,8 GB | — (inutili: copie temporanee dell'installer; la più recente lasciata) | nel **Cestino** |

Dopo: C 19,7 GB liberi (+9,6 GB). Il Cestino (~13,8 GB) **non è stato svuotato**: svuotandolo, C arriva a ~33 GB liberi;
cancellando `C:\Backup Switch` (già verificato su D) a ~63 GB. Non toccati: `C:\dev\Theft4-NX-clean`, `C:\dev\refs`
(cloni di riferimento, citati dagli strumenti), il disco di WSL (14,9 GB), le cache di Edge e dei driver, `Program
Files`, i profili PGO, le cache shader, i log e le build.

### 32.5 Non fatto in questo ciclo, e le stime

- **Niente della U45 è stato misurato sulla Switch.** [stima] I blocchi di 1-8 s non dovrebbero più esserci (la causa
  è nel codice e nei log); i delta marcati tolgono la maggior parte di `Lines64DifferMask` (8,9 %) e una parte di
  `CaptureDelta` dal thread di render del gioco, ~2-4 ms di CPU a frame su core saturi: **+2-4 % di fps** [stima]; il
  profilo nuovo, su una partita vera, qualche punto in più [stima, non misurabile prima della sessione 2]. Con la
  media della U44 a ~20 fps nella strada, **23 fps fissi non sono attesi da questa build**: la CPU è satura su tutti e
  quattro i core e nessuna funzione singola pesa più di qualche %.
- Le leve più grandi che restano, per il ciclo dopo: l'audio (~82 % di un core in tutto, il mixer 47,5 %: le parti
  native sono già NEON), il thread di render di Renut (57,6 %, profilo piatto: la funzione più calda 2,2 %), i target
  della risoluzione dinamica creati in partita (7-76 ms l'uno, una volta 242 ms, sul thread di render: da creare in
  anticipo), una cache shader pronta per chi installa da zero.
- I glitch (insegne, cassonetti, vetri, occhiali troppo luminosi): nessuna modifica alla cieca; R13 escluso; le foto
  della sessione 1 dicono quale materiale sbaglia.
