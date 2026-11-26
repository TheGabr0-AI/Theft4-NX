# Protocollo ridotto dei run (dal run 30)

Vale per ogni run sulla console finché non viene sostituito. Nasce dai run
27–29 (06 §29): NRO forse vecchia, cache non cancellata, clock imposti da
Horizon OC (CPU 918 / GPU 192 MHz invece di 1020 / 460,8), e niente tempo per
3 avvii da 15 minuti.

**Un solo avvio per configurazione**, **5 minuti dall'ingresso in partita**
(Niko che si muove), poi uscita con + tenuto 1 s. Log in
`out/console-runs/runNN/` (`game.log`, `game-crash.log`, `game-exit.log`) e,
nella stessa cartella, una riga in `note.txt`: cosa si è visto, quando si è
entrati in partita, cosa si è premuto.

**Tre controlli prima di ogni avvio:**

1. **NRO sovrascritto:** copiare l'NRO della cartella del run su
   `sdmc:/switch/theft4/`, sovrascrivendo (fino al run 34 `switch-game.nro`;
   dal run 37 l'NRO ha il nome della variante: `theft4.nro` NVK,
   `theft4-dk.nro`, `theft4-dk-debug.nro`, fatti da
   `tools/switch-game/build_variants.sh`, e lo stesso nome nel menu homebrew).
   Nella schermata di avvio (10 s, cvar `nx_startup_summary_s`) il commit deve
   essere quello del file `COMMIT` della cartella del run, senza `-dirty`
   (run 37: `17f3a18-dirty`, costruito senza commit: dichiarato nel devlog).
2. **Cache cancellata:** cancellare `sdmc:/switch/theft4/runtime-cache`
   (intera). Nella schermata: `cache files: runtime-cache 0`. Se un run vuole
   la cache calda, lo dice il suo piano.
3. **Horizon OC (o sys-clk) disattivato o con il profilo di default:** nella
   schermata `clocks read` deve dare quello che dice `clocks wanted`; una riga
   rossa `CLOCKS READ != WANTED` vuol dire che il run non è confrontabile.

**Dichiarazione obbligatoria** in ogni analisi di questi run: *campione unico:
nessuna differenza è dimostrata.* Un numero diverso tra due run è un indizio da
ripetere, non un risultato; si confrontano solo run con la stessa NRO, la
stessa cache iniziale e gli stessi clock letti.

**Dal run 31** (06 §30 D): i default di `sync-clean` sono la configurazione
del run 28, quindi `game.toml` può restare senza righe; ogni cvar si spegne
ancora una a una dal toml. Run 30: Horizon OC risultava `RUNNING` ma i clock
letti erano quelli voluti per tutto l'avvio: è il caso "profilo di default",
che vale. La cache invece non era cancellata (controllo 2): annotarlo se
succede di nuovo.

**Dal run 45: più avvii con la stessa NRO.** Un run può avere gli avvii A, B, C… con la
stessa NRO. Ogni avvio differisce da A per **una sola** riga del `.toml` (in genere
l'interruttore della novità), in sottocartelle `NN-logs/A/`, `B/`, … del run.
Prima si fa A; B e C sono facoltativi e si fanno solo se c'è tempo, e solo se la loro differenza da A può rispondere alla domanda aperta. Esempio, run 45: B spegneva lo skip, ma la regressione stava altrove, quindi non è servito (16 §R1). Se c'è un solo avvio, i log vanno direttamente in `NN-logs/`. Prima di ogni
avvio: SHA-256 della NRO sulla scheda contro quello del devlog, `captures/` vuota, log
vecchi rinominati.

**Misure da leggere per prime** (16-deko3d-devlog.md §P, 17-optimization-roadmap.md
§6): `threads in the last` (thread del titolo: front end, coda, Present; recorder:
attesa/lavoro; CPU dei campioni), `GPU time from timestamps`, `cpu` e `cpu by core`,
la riga dei frame/s. Le PNG si misurano tutte e alcune si aprono.

**Dal run 56: benchmark e profilo nella stessa sessione.** I benchmark ufficiali solo a CPU 1020 / GPU 460,8 /
memoria di serie, senza profili sys-clk/Horizon OC (righe `clocks:` di ogni heartbeat). Il campionatore parte dopo
`nx_profile_start_s` secondi (run 56: 420): le finestre prima della riga `profile: sampling starts now` sono il
benchmark, quelle dopo il profilo (`where.py --stacks`); i frame «anatomia» (`run 56 anatomy frame ... (not a benchmark
frame)`) si escludono dalle finestre. Run con numero di draw per frame molto diverso si confrontano solo normalizzati
(draw/s, µs per draw), mai in fps.

**Automazione (valutata, non ancora attiva; 17 §5):** con FTP e nxlink di Sphaira
(Sphaira in modalità applicazione) il PC può caricare la NRO, avviarla e
riprendersi log e catture senza sysmodule nuovi. Mancano due cvar del gioco
(`nx_auto_exit_s`, `nx_input_script`) e lo script `tools/console-loop/run_loop.py`.
Gli avvii fatti da nxlink usano un loader diverso dal forwarder: base nuova, mai
mescolati nei confronti. sys-botbase si installa solo con il consenso esplicito
dell'utente.

**Dal run 66: NRO ReNut** (`theft4-renut.nro`, `build_variants.sh renut`, `18-renut-migration.md` §6c-§6d). Gli
shader del gioco sono dentro l'NRO: sulla scheda vanno solo l'NRO e `game.toml` della cartella del run (niente
`deko3d/`). Prima di ogni avvio, oltre ai tre controlli: cancellare `sdmc:/switch/theft4/deko3d_shaders.bin` (la cache
DKSH che l'NRO scrive; il primo avvio compila le varianti sulla console e fa parte della misura). La riga
`nx_gpu = vulkan, but this build has no Vulkan backend` è innocua: questa NRO usa sempre ReNut. Log in più da
riportare: `deko3d.log` e `game.prev.log` (l'avvio precedente). Un crash si legge con `addr2line -f -C -i -e
switch-game-renut.elf <pc - base> <lr - base> <caller...>` sull'ELF della stessa cartella: `game-crash.log` dà gli
indirizzi già meno la base del modulo. Un `far` meno la base dell'arena guest (riga `memory_switch: guest arena` di
`game.log`) maggiore di 0xB01FFFFF è un indirizzo fuori dall'arena: un VA guest tradotto senza `rex_guest_table`
(run 66). Dal run 67 la cartella del run ha anche `README.txt` e `SHA256SUMS.txt`; l'ELF serve solo sul PC.
Un `ERROR TERMINATION: std::terminate (uncaught ...)` senza fault (run 67) non ha indirizzi da leggere: il thread che
termina è quello con lo stesso id `t...` della riga `export stubs at exit`; si risale all'ultima riga di quel thread e
alle funzioni che possono lanciare lì (sull'ELF, `objdump -d`: un `std::system_error` "Function not implemented" su
Switch è una chiamata pthread senza implementazione in libnx, per esempio `pthread_detach`). **Dal run 68:** con
`gta4_renut_capture_s` acceso, l'uscita con `+` deve scrivere `gta4_renut_capture_s: capture thread joined in N ms`;
senza quella riga l'uscita non è passata da `ExitGame`.

**Dal run 68 (il gioco arriva al gameplay): run grafici ReNut.** Le catture (`gta4_renut_capture_s`) sono la prova
principale: si guardano tutte e si dice per ciascuna cosa c'è e cosa manca, separando le parti **forward** del frame
di GTA IV (cielo, luna, finestre dei LOD lontani, acqua, HUD/minimappa) da quelle **differite** (suolo, palazzi vicini,
personaggi, auto: G-buffer 2x in tre tile, ricostruzione della depth, illuminazione). Un bordo nero che segue
l'orizzonte e si sposta con la telecamera non è un viewport tagliato: è la parte differita. Il confronto si fa con il
PC (D3D12) allo stesso punto del filmato iniziale (catture ogni 10 s; il numero di frame nel nome **non** identifica la
scena, dipende dagli fps). Con `banjo_renut_diag_resolve_trace = true` le righe `[trace]` di un frame ogni 30 s danno,
per ogni resolve e cambio di target, quanti texel non sono zero e le medie dei byte: il primo passaggio che diventa
nero è lì (le letture dei target multisample del PC escono a zero anche quando la scena è giusta: lì valgono solo
quelle 1x e delle texture). Righe da cercare per prime: `multisampled colour resolves drawn`, `restored from colour`,
`copy and 2D engines` (con il resolve disegnato i `blits` devono restare quasi fermi). Gli fps del primo avvio
contano anche le compilazioni uam (`uam N compiles (avg ...)`): si valutano a parte.

**Dal run 70: la scheda per le NRO ReNut** (tabella completa in `18-renut-migration.md` §6h). In `sdmc:/switch/theft4/`
si **tengono** `deko3d_shaders.bin` (cache DKSH delle varianti compilate da uam: con la cache calda il run 69 ha
compilato 5 varianti contro le 295 del run 68 a freddo) e `pipeline_list.bin` (le pipeline da precostruire all'avvio):
li scrive l'NRO ReNut stessa, si invalidano da soli se il compilatore cambia, e restano validi finché il pacchetto degli
shader del gioco non cambia. Si cancellano solo se una NRO cambia il pacchetto o uam (lo dice il README del run).
`deko3d_glsl.bin` accanto all'NRO **non** deve esserci (sostituirebbe il pacchetto incluso). Ignorati da ReNut:
`deko3d/` (vecchio renderer), `runtime-cache/` (vecchie build Vulkan), `cache/` e `cache1/` (non montate). Prima di ogni
avvio: log vecchi rinominati, `captures/` vuota. Le finestre a 2-5 fps che coincidono con i frame tracciati
(`banjo_renut_diag_resolve_trace`) sono il costo della misura, non del gioco.

**Dal run 71: run di ottimizzazione** (`19-optimization-matrix.md`). Il trace dei resolve è uno strumento di
diagnosi grafica: **mai acceso** in un run che misura prestazioni o audio (nel run 70 ogni frame tracciato fermava il
gioco 10-15 s). Il campionatore CPU (`nx_profile`) parte dopo `nx_profile_start_s` secondi: le finestre prima sono il
benchmark, quelle dopo il profilo della stessa sessione (`tools/switch-game/where.py --profile game.log --elf
<ELF del run>`). Il profilo GPU per tipo di lavoro (`renut_gpu_profile`, secondi tra le righe) costa pochi timestamp.
Ogni modifica si confronta con la baseline del run 71 sulla stessa scena: introduzione, filmato, poi gioco a piedi e in
auto. Da riportare sempre: fps e tempo GPU delle righe `[renut] ... game frames`, righe `audio:`, i blocchi visti
(quando e quanto), cosa manca a schermo. **Dal run 72:** stesso percorso del run 71 (introduzione e filmato senza
salti, a piedi fino all'auto, guida verso il primo obiettivo, oltre il quarto minuto): a piedi e in auto il frame rate
cambia di quasi la metà, quindi un confronto vale solo sullo stesso tratto. Quando il README lo chiede, copiare nei log
anche `deko3d_shaders.bin` e `pipeline_list.bin` della scheda (restano anche sulla scheda): servono a costruire e
verificare la cache degli shader offline.

**Dalla Ultimate Base (U8, 2026-11-13; `20-ultimate-base-migration.md` §2.12-§2.13).** Cartella sulla scheda
`sdmc:/switch/theft4-ultimate/` (la NRO `theft4-ultimate.nro`, `gta4.toml`, `deko3d_shaders.bin`, `pipeline_list.bin`;
il gioco resta in `sdmc:/switch/theft4/game/`). Si tengono `deko3d_shaders.bin` e `pipeline_list.bin`; le catture vanno in
`capturas/` (non `captures/`), i log in `logs/` (`renut_001.log`, `logs/rex/rex_profile.log`). Prima di ogni avvio:
`logs/` e `capturas/` spostate, nessuno strumento di clock (il run U8-1 ha letto 2193 MHz nel boost), e nei run di misura
`banjo_deko3d_compile_wait_boost = false` (il pacchetto lo mette). **Salvataggio:** il gioco carica da solo l'ultimo
salvataggio, `renut/B13EBABEBABEBABE/545407F2/00000001/SGTA412/` con `renut/B13EBABEBABEBABE/545407F2/Headers/00000001/
SGTA412.header`. Un run che deve partire dall'inizio (filmato iniziale, velocità della cutscene) si fa dopo aver copiato
`renut/` sul PC e rinominato `renut/B13EBABEBABEBABE` in `B13EBABEBABEBABE.bak`; un run che deve partire tutte le volte
dallo stesso punto (bisezioni) non salva mai. I numeri si leggono con `tools/ultimate/u8_run_report.py <cartella>
[--baseline <cartella>]` (dai 60 s in poi) e le catture con `tools/ultimate/u8_capture_compare.py <capturas> --reference
<capturas>`: si confrontano fps solo sullo stesso percorso, la quota audio e le compilazioni sempre. Il campionatore
degli stack (`switch_profile_stacks`) costa CPU (U8-B: 333 % contro 300 %): i suoi fps non sono un risultato. Per una
domanda di grafica il riferimento è la build PC (D3D12) fatta partire con `--user_data_root` su una **copia** di `renut/`
della scheda: stesso salvataggio, stessa stanza, catture ogni 15 s.

**Dalla U10 (2026-11-14; `20-ultimate-base-migration.md` §2.16).** Sulla scheda nessun file si cancella: quelli del run precedente si **rinominano** (`gta4.toml` -> `gta4-own.toml` e ritorno alla fine, la NRO, `deko3d_shaders.bin`, `pipeline_list.bin`, `deko3d_variants.txt`, `deko3d.log`, `logs/`, `capturas/` con il suffisso del run). Il percorso del run si scrive e si rispetta; i numeri si confrontano per tratto (stanza / strada) riconosciuto dai draw per frame e dalle catture, non per tempo (U10-A: "la stanza scende a 8 fps" era la strada). `deko3d_glsl.bin` accanto alla NRO solo nelle prove che lo chiedono (sostituisce il pacchetto incluso), e via subito dopo. **Sul PC:** `input_script` (SDK) muove Niko con pressioni e levette temporizzate (percorsi ripetibili per gli A/B); per una sessione libera la tastiera con `--mnk_mode=true` (WASD, frecce per la telecamera, `;` = A, `'` = B, `L` = X, `P` = Y, `X` = Start), sempre su una **copia** del salvataggio, con catture ogni 5 s; il confronto di grafica col PC vale solo nello stesso punto e alla stessa ora del gioco.

**Dalla U12 (2026-11-15; `20-ultimate-base-migration.md` §2.18-§2.19).** `deko3d_shaders.bin` e `pipeline_list.bin` **restano al loro posto** tra le run (il gioco scrive `pipeline_list.bin` e lo rilegge all'avvio successivo): si rinominano solo la NRO precedente, `logs/`, `capturas/` e i toml. Le chiavi che mandano i draw per la via completa (`banjo_renut_diag_draw_log_s`, `gta4_diag_ps_constants`) stanno solo nelle run di viste, mai in quelle di misura. Le run di viste si fanno **da fermi** dalla comparsa della stanza (stessa inquadratura del riferimento PC), con `note.txt`. **Lo stencil si confronta solo con plume D3D12 corretto** (`stencilRef`, U13): prima ogni test di stencil del PC usava ref 0. **Guardia PC delle copie:** una differenza (completa o di prefisso) conta solo se si ripete in tre passaggi di fila; una copia con una differenza di NaN si esclude con le copie che la portano come membro inline.

**Dalla U17 (2026-11-16; `20-ultimate-base-migration.md` §2.24).** Due build non committate dello stesso commit si
distinguono dallo stamp del log: `tools\ultimate\build_switch.bat` aggiunge `THEFT4_BUILD_LABEL` (`6be295853eed-dirty+u17`);
una run il cui log non dice `+u17` ha avviato la NRO precedente. La NRO resta `theft4-ultimate.nro` (quella precedente si
rinomina `theft4-ultimate-u16.nro`), un toml per run `gta4-U17-<run>.toml` copiato come `gta4.toml`, e dopo la run
`logs/` -> `logs-U17-<run>/`, `capturas/` -> `capturas-U17-<run>/`. Ogni variante cambia **una** leva rispetto ad A (o a G0
per le prove G); la modalità esclusiva del core 3 (C2) è facoltativa e mai di default. Le catture a raffica:
`nfsmw_captura_max` conta le **raffiche** (`banjo_captura_rafaga` PNG ciascuna), e l'attesa `nfsmw_captura_cada_s` parte dopo
la codifica dei PNG. Le patch dei pacchetti si scrivono con `git diff --output=` (un `Out-File` di PowerShell aggiunge BOM e
CRLF e la patch non si applica più) e si controllano con `git apply --check --reverse`.

**Smoke:** `switch-smoke.nro` della stessa cartella del run fa anche il
passo 8 (deko3d contro NVK, `13-deko3d-spike.md`, ~1–2 minuti, schermo fermo
sull'ultima immagine della sonda Vulkan); il risultato sono le righe `gpu
bench:` di `smoke.log`, da copiare nella cartella del run.

**Dalla U18 (2026-11-16; `20-ultimate-base-migration.md` §2.25).** `gta4_xaudio_supervisor_core3` resta 0 in ogni run (C1/C2
respinte: audio peggiore; C2 rallenta anche il file system). Le raffiche di catture (`banjo_captura_rafaga`) costano ~4 ms di
render thread a frame: solo nelle run di viste, mai in quelle di misura. **Nuova partita (prima missione) senza toccare il
salvataggio:** (1) copiare l'intera `renut/` della scheda sul PC in `out/console-runs/<pacchetto>/save-backup-<data>/` e
annotare lo SHA-256 di `SGTA412` e di `SGTA412.header`; (2) sulla scheda **rinominare** (non cancellare)
`renut/B13EBABEBABEBABE` in `B13EBABEBABEBABE.bak`; (3) avviare: senza salvataggio il gioco parte dal filmato iniziale;
non toccare nulla fino alla fine dei titoli (il PC, 2026-11-16, mette Niko al volante a ~376 s con il percorso giallo sul
radar), poi annotare in `note.txt` se Niko è in auto o a piedi, se compaiono il radar e l'obiettivo; un salvataggio
automatico, se arriva, va nella cartella nuova; (4) a fine run rinominare la cartella nuova in
`B13EBABEBABEBABE.newgame-<run>` e `B13EBABEBABEBABE.bak` di nuovo in `B13EBABEBABEBABE`; (5) ricontrollare gli SHA-256 del
salvataggio ripristinato contro il punto (1). Nessun file del salvataggio si cancella o si sovrascrive.

**Dalla U18 MAX (2026-11-17; `20-ultimate-base-migration.md` §2.27, richiesta dell'utente).** Al massimo 2-3 sessioni su
console in tutto: MAX-A con ogni ottimizzazione accesa (una sessione: A misura, L lampeggiamenti con raffiche, P profilo GPU,
L2/L3 facoltative di 2 minuti sul disco della lampada); MAX-B solo per una regressione o un problema concreto visto in
MAX-A; MAX-C solo se indispensabile. Niente run per singolo port. Un problema di una sola funzione si spegne nel toml con la
sua chiave (elenco nel README del pacchetto) prima di pensare a una NRO nuova.

**Dalla U18 MAX-B (2026-11-18; `20-ultimate-base-migration.md` §2.28).**
- **Dopo una rigenerazione la build PC non si riconfigura.** `tools/ultimate/build_pc.bat` lancia `cmake -S ... -B ...` a
  ogni chiamata: la configurazione riscrive `rex/version.h` (ora della configurazione), `rexglue.exe` si ricollega e il
  passo del generatore rilancia `post_codegen` sull'albero già elaborato, che non è idempotente (MAX-B: 182 file diversi
  dal manifest). Dopo `regenerate.ps1` si compila con `tools\ultimate\env.bat` + `cmake --build ultimate\app\out\pc -j 2`
  e si confronta `ultimate/app/generated` con il manifest (`outputs.sha256`) prima di qualsiasi prova; se il passo del
  generatore è comunque da rifare (dipendenze di ninja scadute dopo la rigenerazione), si mette da parte
  `generated/codegen.stamp` (rinominandolo) così il codegen riscrive da zero e `post_codegen` gira su codice nuovo. La
  build Switch non ha questo passo (`SOURCE_DATE_EPOCH` fissa `version.h`).
- **Chiavi booleane sul PC:** dalla riga di comando `--chiave=false` e `--no-chiave` non hanno effetto (`cvar::Init`,
  CLI11; `=true`, interi e stringhe sì). Per spegnere una chiave sul PC: un `renut.toml` accanto a `renut.exe` con la sola
  chiave, rinominato (non cancellato) dopo la run. Il log dice lo stato di ogni nativo a mano ("hand-written native of
  ...: ON/off"): controllarlo sempre.
- **Ordine della sessione MAX-B:** L per prima (compila una volta le varianti nuove delle pipeline col clamp 7e3 spento,
  in background), poi A (misura con la cache già calda, come MAX-A), poi V0.
- **Memoria:** la build PC a 4 job è stata interrotta per memoria (203/414, 15,9 GB di RAM); a 2 job è passata. Una
  sola build o rigenerazione alla volta, la build Switch a 1 job.

**Dalla U19 (2026-11-19; `20-ultimate-base-migration.md` §2.29).**
- **Build lunghe fuori da Claude Code:** la build Switch (e quella PC) si avvia con `Invoke-CimMethod Win32_Process Create`
  su un lanciatore PowerShell (`tools/ultimate/run_detached.ps1 -Name <tag> -Cmd "<riga cmd>"`: log, memoria ogni 5 s,
  watchdog sotto 700 MB di commit, file `.done`), seguita con Monitor. Lanciata come shell in background di Claude Code
  veniva uccisa (MAX-B a 166/407, nessun errore di GCC) anche con la memoria libera.
- **Build PC senza nuova ora di configurazione:** in un `cmd` con `tools/ultimate/env.bat`, `set SOURCE_DATE_EPOCH=<il
  minuto che REXGLUE_BUILD_TIMESTAMP di app/out/pc/rexglue-sdk/include/rex/version.h ha già, nell'ora locale della
  macchina>`, poi `cmake -S ultimate/app -B ultimate/app/out/pc`, `ninja -C ultimate/app/out/pc -n`, `cmake --build
  ultimate/app/out/pc -j 2` (U19: 20261118_1431 GMT = 1795012260). La riconfigurazione (ninja la rifà a ogni build per i
  glob) lascia `version.h` uguale (stessi byte e stessa data: controllarlo), quindi niente passo del generatore.
- **Leggere lo stato del clamp 7e3 e della barriera dal log:** le righe `[7e3] a pipeline with the 7e3 clamp` vengono anche
  dal precaricamento di `pipeline_list.bin` (chiavi vecchie): non dicono lo stato dei draw. Lo stato vero: le varianti
  nuove di `deko3d_variants.txt` (con o senza ` 990=`, `tools/ultimate/run_analysis/clamp_twins.py`); la barriera: il
  contatore `barriers: N primitives` della riga `[renut] deko3d`.
- **Strumenti di lettura** (`tools/ultimate/run_analysis/`): `prof_sym.py` (profilo della console simbolizzato per thread
  con l'ELF della NRO, sugli intervalli in una fascia di fps), `burst_diff.py` / `burst_spots.py` (quanto e dove cambia una
  raffica a camera ferma), `thumbs.py` (griglia di miniature fra due tempi, per confrontare run), `clamp_twins.py`,
  `blend990.py` (modi di miscela delle pipeline col clamp).
- **Sessione U19:** L per prima (60 s FERMI sotto la lampada con la camera ferma, poi il percorso fino al garage e il filmato
  dell'ufficio: la camera ferma è ciò che rende misurabile l'intermittenza), poi A (misura), G e M solo se c'è tempo (G solo se
  L mostra ancora vetri neri). `deko3d_shaders.bin` e `pipeline_list.bin` restano quelli della SD.

**Dalla U20 (2026-11-19; `21-u20-cpu-layout.md`).**
- **Una sessione, molti preset, dal Debug Menu.** Il menu di gioco (A+B+X+Y+L+R, chiuso con +; L/R cambiano scheda) ha
  le schede Debug (ogni opzione per categoria; `*` = presa al prossimo avvio), Bench (preset, scena, durata, Start/Stop,
  Reset) e Threads (CPU, maschera e priorità di ogni thread ora). Le chiavi del layout (`t4_core_*`, `t4_prio_*`) si
  applicano subito ai thread in corsa: niente toml per variante, niente riavvii tra un preset e l'altro.
- **Ordine:** per ogni scena (cucina ferma, strada a piedi, strada in auto, garage) i preset Baseline, CPU, CPU+audio,
  Full, un segmento da 60 s ciascuno, partendo dallo stesso punto. Poi il censimento delle barriere (riga `*`): Full
  applicato, riavvio, 60 s di strada. Infine Reset.
- **Cosa conta:** `logs/bench/t4_bench.csv` (fps, frame medio/p50/p95/p99/max, oltre 50/100 ms, 1 % low, GPU, render
  thread, draw, core 0-3 occupati, audio consegnato, ms del mixer per blocco, CPU per ruolo, opzioni) e
  `logs/bench/seg_NNN.txt` (ogni thread con maschera e priorità **rilette dal kernel**). Le righe `[threads]` del log dicono
  cosa è stato applicato a ogni thread a ogni cambio; `[bench]` l'inizio e il risultato di ogni segmento. Un confronto vale
  solo fra segmenti della stessa scena e della stessa sessione; la media fps da sola non basta (p95/p99, oltre 50 ms).
- **Misura pulita:** il `gta4.toml` della U20 non fa catture periodiche e non campiona gli stack (entrambi costano tempo
  di thread). Il campionatore del benchmark (`t4_bench_sampler`, ~0,3 ms al secondo) si spegne dalla scheda Debug per
  misurare senza; i segmenti portano allora solo frame, GPU e render thread.
- **Il PC non mostra gli overlay ImGui** nel percorso D3D12 di GTA IV (né il menu né l'FPS della base): il menu si prova
  sulla console. Sul PC il benchmark si prova con `--t4_bench_auto_after_s=N` (un segmento automatico) e
  `--game_data_root=<cartella del gioco>` (senza, il PC aspetta il dialogo della cartella dopo "Vsync off").

**Dalla U21 (2026-11-19; `22-u21-report.md`).**
- **Il menu si apre con L+R+Su** (`input_menu_combo`, default `L+R+UP`; la scorciatoia overlay F3 sugli stessi tasti cede
  il posto). Schede Options (ex Debug), Bench, Threads. Il log scrive ogni passo: `game menu: opening`, `game menu: open`,
  `ImGui frame 1/120 drawn (WxH); overlay so far: recorded N (with draws D), presented P; presents without it: ...`. Sulla
  console D e P > 0 = il menu è disegnato e presentato. Sul PC D resta 0 (i dialoghi dell'app usano un'altra copia di
  Dear ImGui): il PC non prova il menu.
- **Prima la prova del menu, breve.** Se L+R+Su non apre il menu, `t4_menu_open_after_s = 60` (`gta4-U21-menucheck.toml`)
  lo apre da solo: distingue l'input dal disegno. Non si chiede una sessione lunga se questa tappa fallisce.
- **Il benchmark senza menu:** `t4_bench_plan = "Baseline,CPU,CPUaudio,Baseline,CPU,CPUaudio"`, `t4_bench_auto_after_s`
  (inizio, 120 s nel toml della run), `t4_bench_auto_seconds = 30`, `t4_bench_warmup_s = 5`. Ogni passo imposta le
  chiavi live del preset (le stesse del menu), aspetta, misura, scrive una riga in `logs/bench/t4_bench.csv`; alla fine
  torna a `t4_preset`. Ordine ABCABC: la deriva della scena si vede (stesso preset, due valori). `t4_preset = "CPU"`
  sceglie un preset per nome senza menu (chiavi live al primo frame).
- **Confronti:** solo fra segmenti della stessa sessione, stessa scena, da fermi; le run libere (U20) sono indicative.
- **Un thread a priorità alta che consuma un core** (U20: `main (UI)`) si vede nel profilo a 10 s: controllare
  `main (UI)` < 2 % prima di leggere gli fps.

**Dalla U22 (2026-11-20; doc 22 §7).**
- **Prima di ogni run, la NRO giusta.** In U21 tutte e cinque le run hanno eseguito la NRO U20 (stamp nel log alla riga 3:
  `build ef845a0d3cb9+u20`). Le NRO vecchie vanno fuori da `sdmc:/switch/` (hbmenu le elenca tutte con lo stesso nome);
  da U22 la versione NACP è `0.7.0-<etichetta>` e va letta in hbmenu prima di giocare. Leggere lo stamp nel log è il primo
  passo dell'analisi di ogni cartella.
- **A/B dei nativi audio nella stessa sessione:** `t4_bench_plan` con i preset `AudioNX` e `CPUaudio+NX` (chiavi a caldo);
  la riga `[audio-nx]` (con `gta4_anx_census = true`) dice ogni 10 s quante route/righe sono state saltate.
- **Rigenerare le copie calde a mano:** `reg_liveness.py` va rilanciato prima di `localize_native.py --list --bulk` (il
  suo JSON vale solo per l'albero da cui è stato fatto: senza, "data NOT available" e copie diverse), poi
  `limiter_lazy_log10.py --hot`. Una funzione con un nativo in `hand.txt` deve stare in `localized.txt` (altrimenti sparisce
  dai bulk). Controllo: build PC con la guardia, 0 differenze.
- **Glitch:** `banjo_renut_diag_draw_log_s` + `gta4_drawlog_every_s` da fermi davanti al difetto; `drawlog_diff.py LOG A B`
  dà la prima passata diversa tra due frame (o tra il log PC e quello Switch con `--other`).
- **Dalla U23: una sessione in tappe, senza menu e senza rinominare file sulla console.** Ogni tappa ha la sua cartella
  `TAPPA-N-.../gta4.toml` da copiare sopra quello della SD; `t4_bench_scene` dà ai file dei segmenti il nome della tappa
  (`seg_U23-street_001.txt`), così la tappa dopo non li sovrascrive. La tappa del profilo (stack sampling) è l'ultima:
  `rex_profile.log` tiene solo l'ultimo avvio e il precedente (`.prev.log`, porta 193). I tempi delle istruzioni sono "dal
  tasto A in hbmenu", con un margine di 30 s sul primo segmento.
- **Dalla U24: il campionatore di stack non parte dall'avvio.** `switch_profile_stacks` è riletto una volta al secondo:
  il toml lo tiene spento e il piano lo accende solo nei segmenti `Profile`, alternati a `CPUaudio` nello stesso punto (il
  suo costo è la differenza). In U23, acceso dall'avvio a 1 ms, il caricamento è durato 2:29 invece di ~47 s. Ogni tappa
  ha la sua cartella di ritorno (`TAPPA-N/logs`): copiare i log dopo **ogni** tappa, rinominando `logs` sulla SD.
- **Prima di consegnare una NRO dopo un merge della base**: confrontare con la build precedente le righe del renderer che
  dicono quali percorsi lavorano (`EDRAM depth restore`, `depth hand-over`, `colour hand-over`) anche sul log PC. In U23
  il PC mostrava già 0 ripristini contro 12 di U22.
- **Dalla U25: prima di ogni build Switch, `D:\Python\python.exe tools\regress\run_all.py` deve dare PASS**, e dopo
  ogni merge della base `tools\regress\config_check.py diff --from <prima> --to WORKTREE` va letto (ogni default
  cambiato). Dopo ogni prova sulla console: `bench_compare.py` sui CSV (deltas appaiati: gli fps scendono nella sessione)
  e `renderer_log_check.py` contro l'ultima run buona. Il campionatore a 2 ms non ha un costo misurabile (U24 tappa 2).

## U30 (2026-11-24): tre regole nuove

- **Le esclusioni delle copie native sono righe `# out: XXXXXXXX motivo`** in `app/src/cpu/hot/localized_bulk.txt`, non
  commenti: `tools/switch_hot_bulk.py --merge` rispetta solo quelle. Dopo ogni merge: un avvio PC con il guard e
  `banjo_hot_bulk_lines = true`; una copia nuova entra solo se è stata raggiunta e non ha differenze.
- **Una chiave che una prova cambia deve comparire nel log** dell'avvio (U29 F1 non si poteva verificare): prima di
  preparare la prova, cercare la riga che ne dice il valore; se non c'è, aggiungerla.
- **Leggere i contatori della scorciatoia prima di provarla come causa** di un difetto (U28-U29: il salto delle
  resolve non scattava mai; due prove sulla console per una chiave che non faceva niente).

## U31 (2026-11-24): due regole nuove

- **Una funzione nuova va vista partire nel log prima di attribuirle un risultato.** U30 ha misurato "la fase dei comandi
  sul core 3" che non era mai partita (la porta richiede il system core della base; GTA IV ha `banjo_system_core 0`).
  Per ogni intervento che crea un thread o accende un percorso: la riga di avvio (`[renut] deko3d command stage: thread
  on ... core 3`) e il thread nell'elenco del benchmark (`renut stage`) vanno cercati nel primo avvio della prova; il
  pacchetto U31 lo controlla nella lettura.
- **Un'ottimizzazione esatta e senza costo misurato non si toglie** (doc 23, la regola permanente): le soglie valgono
  per la build complessiva. Un confronto di NRO sotto il ±2 % con due avvii A è "non dimostrato", e i draw per frame
  di ogni avvio vanno letti accanto al tempo del render (cambiano del 5-10 % con la scena).

## U32 (2026-11-24): tre regole nuove

- **Una funzione nuova e non ancora vista girare in gioco non entra nel test principale.** U31 B ha perso la prova
  intera per la fase dei comandi (crash al primo depth restore). Da U32: spenta di default, prova a parte (STAGE) dopo
  i tre avvii A, B, A; entra nella B solo dopo una STAGE senza crash e con l'audio al 100 %.
- **Una prova facoltativa che usa la NRO B eredita i suoi difetti.** La FLICKER della U31 era la B completa e ha
  crashato come lei: non dice nulla sul clamp. Una variante si legge solo se il suo avvio arriva ai segmenti del
  benchmark.
- **Il profilo per funzione e quello della GPU si raccolgono in un avvio a parte** (PROFILE: `switch_profile_stacks`,
  `renut_gpu_profile = 10`), mai negli avvii che si confrontano; il suo ms/frame contro quello della B della stessa
  sessione dà il costo del campionatore.

## U33 (2026-11-25): tre regole nuove

- **Un confronto che conta si fa anche dentro un avvio.** In U32 i due avvii A della stessa NRO differivano del 3,7 %:
  più dell'effetto atteso di molti interventi. Quando l'intervento è una chiave live, la prova alterna i preset nello
  stesso avvio (A B C A: la deriva dell'avvio si annulla nella media dei due A), come la MIX della U33.
- **Un preset non spegne gli strumenti del toml.** `switch_profile_stacks` resta il valore che il toml aveva al primo
  preset (U32: il preset U25audio lo spegneva a ogni segmento e la PROFILE non aveva campioni). Prima di leggere una
  PROFILE: `rex_profile.log` deve dire `Stack sampling: active`.
- **Una NRO strumentata (PGO) non si misura.** La sessione PGO serve solo al profilo: normale gioco, la stessa strada
  compresa, chiusura con HOME e 15 s di attesa (il profilo si scrive alla perdita del fuoco). Una sessione per profilo;
  `pgo_merge.py` rifiuta due stream senza `--all` e uno più vecchio della NRO con `--gen-build`.

## U34 (2026-11-26): tre regole nuove

- **La A di un confronto è lo stesso codice senza l'intervento.** Per la PGO la A è la U33 (stesso codice, LTO, nessun
  profilo), non la U29 Diet: la differenza tra A e B è solo la PGO. Ordine A B A B, così ogni NRO ha due avvii.
- **Un'osservazione visiva fatta in un'altra scena non è un confronto.** La run PGO della U33 aveva meno flickering ma
  era più lenta, in altre strade e ~6 ore di gioco più avanti (un minuto di gioco = 2 secondi). Una prova del
  flickering si fa nella strada di riferimento, alla stessa ora dell'orologio del gioco, con una sola cosa che cambia
  dentro l'avvio (FLICKER: 10 fps a fasce alterne, `t4_bench_frame_cap`).
- **Un posizionamento dei thread si giudica con i thread che sposta.** La MIX U33 ha dato −4 % ma RAGE Audio, che
  preferisce il core 3, ha perso 5,7 punti sotto il mixer: il guadagno era in parte lavoro non fatto. Si guardano
  `cpu_rage_audio`, `audio_pct` e `over100` del segmento, non solo `ft_mean_ms`.
