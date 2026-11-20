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
