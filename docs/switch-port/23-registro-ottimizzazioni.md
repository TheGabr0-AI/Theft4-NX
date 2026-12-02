# Registro delle ottimizzazioni (Theft4-NX, GTA IV su Switch Erista)

Memoria tecnica del progetto, creata in U31 (2026-11-24) e riordinata in U32 (2026-11-24): una riga per intervento,
con quello che si sa davvero di lui. **Ogni ciclo parte da qui**; un intervento non si toglie senza una riga nella
cronologia che dica perché. I dettagli restano dove sono già (doc 19 = matrice per ciclo, doc 20 = migrazione e run
U13-U19, doc 22 = rapporti U21-U32): questa pagina rimanda, non ripete.

## Regola permanente (U31, confermata U32)

1. Una modifica che riduce davvero la CPU o il frame time, senza regressioni, **resta**, anche se il guadagno è piccolo
   (0,1 %, 0,5 %, 1 %): dieci guadagni piccoli fanno un guadagno grande.
2. Una funzione nativa equivalente all'originale e meno costosa **resta**, anche per un risparmio piccolo.
3. Un guadagno sotto la precisione della misura **non è dimostrato**: la modifica resta come *candidata* e si cerca una
   misura migliore (più avvii, un contatore dedicato, un profilo per funzione). Non si scarta per questo.
4. Si valuta il netto: una funzione più veloce che peggiora un altro thread si giudica sul frame, non sulla funzione.
   Un carico spostato da un core a un altro non è un guadagno finché il frame non scende.
5. Beneficio incerto o dipendente dalla configurazione: chiave di ritorno documentata.
6. Si toglie solo ciò che è inutile, ridondante, controproducente, incompatibile o rischioso senza motivo; mai per
   semplificare il codice.
7. Le soglie di promozione si valutano per intervento tenendo conto della qualità della misura; la soglia della build
   complessiva (−3 % di ms/frame contro la media di due avvii A) decide il default della build, non la sorte dei singoli
   interventi. Le regressioni (p95, p99, audio, stabilità, immagine) si guardano sempre.

Precisione della misura sulla console [SW]: tra due avvii della stessa NRO nella stessa sessione ±1-2,6 % di ms/frame
(U30: 67,94 contro 69,32 ms; U31: 68,95 contro 70,72 ms; **U32: 70,45 contro 67,91 ms, 3,7 %**: da U33 i confronti
che contano si fanno anche dentro un avvio, preset alternati A B C A; U33: 68,30 contro 67,24 ms, 1,6 %, e la B con il
10,5 % di draw in più); i draw per frame cambiano del 5-10 % tra avvii
(3.027-3.439) e spostano con sé i tempi del render; la CPU dei task worker cambia fino al 13 % tra due avvii A (U31:
48,3 contro 54,7 % di un core). Sotto il 2 % un confronto tra NRO diverse non è dimostrato con 2 avvii.

Etichette: **[SW]** misura sulla console · **[PC]** misura o test sul PC (mai un guadagno Switch) · **[stima]** stima
ingegneristica · **[codice]** letto nel codice o nell'ELF.

Stati: **PV** positivo e verificato sulla Switch · **CAND** candidato (positivo atteso o sotto la precisione, da
ritestare) · **N** neutro · **I** inconcludente · **NEG** negativo · **INC** incompatibile · **C** correzione (non è una
questione di velocità). Confidenza della misura: alta (≥ 3 avvii o effetto > 3 %), media (2 avvii, effetto 2-3 %),
bassa (un avvio, o dentro il rumore), nessuna (non misurato).

## Registro

| ID | Modifica (versione) | Componente | Misura [SW] | Misura [PC] | Stima | Costo | Effetti (p95/p99, stabilità, audio, grafica) | Confidenza | Stato → decisione e motivo |
|---|---|---|---|---|---|---|---|---|---|
| T1 | Layout dei thread `t4_core_*`: leggeri sul core 3, 4 core (U20-U22) | thread | strada 9,8 → 12,1 fps (scene libere) | — | — | core 3 all'80 % | nessuna regressione | alta | **PV** → mantenuto, default da U22 |
| T2 | Priorità XAudio 0x2D (U11) | mixer | consegna stabile | — | — | — | audio 100 % | alta | **PV** → mantenuta |
| T3 | Priorità dei worker a 0x3A (U27) | thread | U27: +0,81 ms/frame, p95 +2,31 ms **con i core 0-2 saturi** | — | — | attese di un core | p95 peggiore | alta (U27) | **NEG in U27** → riprovata in U39 (J2) perché in U38risk i core 0-2 hanno margine (81-88 %) |
| T4 | Mixer sul core 3 (U17 C1/C2) | audio | C1 +16 %, C2 **+53 %** fps in strada, audio 81 / 72 % (il mixer chiedeva ~1,06 core) | — | — | consegna audio | audio < 100 % | alta | **INC** con il mixer di allora → **riaperto in U33** (riga T5): da U18-U25 il mixer costa la metà (5,12 → 2,67 ms a blocco, 50 % di un core) |
| T5 | Mixer come chiave live del layout (`t4_core_mixer`, U33) e preset `U33mix3` (solo core 3) / `U33mix3p` (preferisce il core 3) | thread, audio | **U33 MIX (dentro un avvio): solo core 3 −4,1 % ms/frame, p95 −6,1 %, p99 −6,4 %**, core 0-2 −10,6 punti, core 3 98,3 %; RAGE Audio −5,7 punti, audio 99,61 %, uno scatto di 269 ms. Preferisce il core 3: +0,7 % (nessun effetto). Spostamento provato nei log (`mask 0x8 preferred 3`) | piano e preset: `test_bench_plan` PASS | 0 … −10 % [stima U33] | RAGE Audio schiacciato sul core 3 | audio 99,61 %, 1 frame > 100 ms | media (un avvio, un segmento) | **CAND** → default 0; il difetto (RAGE sotto il mixer) si prova a togliere con T6 |
| T6 | `U34mixR` (U34): mixer solo sul core 3 **e** RAGE Audio sui core 0-2 (`t4_core_rage_audio = 1`) | thread, audio | **sette avvii su sette (U34-U37): U37 A −7,5 % (p95 −9,7 %), U37 B (U37fast, coppia centrata) −1,4 % (p95 −3,2 %)**; audio 99,95-100 % | `test_bench_plan` PASS | — | core 3 saturo (94-97 %): **lo streamer sul core 3 ne soffre (U38, ST1)** | coda più stretta; streaming più lento | alta (7 avvii) | **PV** → U38fast, U38risk |
| A1 | Nativi audio esatti: riverbero `828C6740`, limiter `828C5A58`, filtro `828C2D28` (U18) | mixer | mixer 5,12 → 4,37 ms/blocco, consegna 100 % | guard 0 differenze | — | codice da mantenere | nessuno | alta | **PV** → mantenuti (`gta4_hand_reverb/limiter/biquad`, ON nei log U31) |
| A2 | Nativi audio U22 (route mute, multicanale NEON, shaper, resampler, riverbero fermo) | mixer | mixer 4,43 → 3,38 ms/blocco, 83 → 63 % di un core | test host | — | non bit-esatti dove indicato (via libera di Chansey) | ascolto ok | alta | **PV** → default da U23 (`gta4_anx_*`) |
| A3 | Filtro voce a pipeline NEON + `gta4_anx_voice_fast` (U23-U25) | mixer | dentro il −20 % del mixer; voice_fast mixer −2 % (U24) | bit-esatto (test host) | 11-27 % di un core | — | precisione = originale contro doppia | alta | **PV** → mantenuto |
| A4 | Contatori del censimento audio senza atomiche (relaxed), spinlock guest per via rapida (U25) | mixer | dentro U25 | esatti | ~6 % + ~6 % del mixer | — | nessuno | media | **PV** → mantenuti |
| A5 | Resampler: un load da 4 byte a corsia (U25) | mixer | dentro U25 | identico a U22 su 400 chiamate | ~8 % del mixer | — | nessuno | media | **PV** → mantenuto |
| A6 | Limiter con divisione single (`DivS`, U25) | mixer | dentro U25 | 0 differenze su 10 M coppie | 18 dei 26 campioni del limiter | — | nessuno | media | **PV** → mantenuto (nel generatore `gen_limiter_native`) |
| A7 | `82896E28` slot RAGE sul posto, niente `memcpy` di 224 byte (U25) | RAGE Audio | dentro U25 | verifica PC 1 su 970.584 (rumore) | 10,9 % di RAGE | — | nessuno | media | **PV** → mantenuto (`gta4_hand_rage_slots`, ON nei log U31) |
| A8 | Modo FPCR audio 2 (`gta4_fpcr_one_mode = 2`, U25) | mixer, RAGE | mixer −4 %, RAGE −8,7 % (U24) | — | — | — | audio 100 % | alta | **PV** → default U25; il modo 3 (ovunque) resta A/B, non default |
| A10 | `U34fpcr3` (U34): il modo FPCR 3 (nessun `msr fpcr` in ogni thread del gioco) come preset dentro un avvio | tutti i thread del gioco | **U34 CPU: 62,64 ms contro 62,61 (+0,05 %)**, p95 −0,5 %, un frame di 107,8 ms (1 % low 12,3 fps) | `test_fpcr_one_mode` PASS | 0 … −2 % [stima] | denormali scalari a zero (non esatto) | uno scatto | bassa (un segmento) | **N** → nessun guadagno: resta spento (modo 2, A8); non riproporre senza un motivo nuovo |
| A9 | Cache dei frame XMA senza terminate (U30) | audio | — | — | — | un avviso nel log | il crash U29 non chiude più il gioco | — | **C** → default da U30 |
| R1 | Clamp 7e3 tranne le luci additive (U19) | renderer | — | — | — | — | vetri giusti, nessun disco della lampada | — | **C** → mantenuto; sospettato per il flickering: la prova U31 FLICKER non è valida (crash della U31, §17 doc 22); **ripetuta in U33** (FLICKER, B, una chiave) |
| R2 | `sasrt_renut_depth_restore` | renderer | spento rompe la grafica (U23) | — | — | — | grafica | alta | **C** → sempre attivo |
| R3 | Barriera delle texture lette dai vertex shader | renderer | — | — | — | barriere in più | ipotesi per le luci che lampeggiano | — | **C/I** → mantenuta |
| R4 | Salto delle resolve invariate (`banjo_renut_resolve_skip`) | renderer | 0 salti in GTA IV (U28-U29) | — | — | — | — | alta | **N** → default della base; non è la soluzione del flickering |
| R5 | Depth hand-over | renderer | U30 FLICKER: visivo non conclusivo, ms/frame uguale | — | — | — | — | bassa | **I** → mantenuto |
| R6 | Port 250: copy-run barriers spente | renderer | nessuna differenza (U29 F1) | — | — | — | Blur: meno ghosting | media | **N** → default della base |
| R7 | `census::On()` in linea | render | — | — | ~1 % del core 1 | nessuno | stessa semantica | nessuna | **CAND** → mantenuto |
| R8 | `banjo_renut_stream_redeem = false` | render | — | — | ~0,8 ms/frame del render | — | regola della base | nessuna | **CAND** → mantenuto |
| R9 | `banjo_deko3d_kick_submit` spento (port 251-254, U30) | render | kickoff 73 → 29 al secondo, 4,2 → 1,5 ms/s di libnx | — | — | — | nessuno | media | **CAND** → mantenuto (meno lavoro di libnx; il frame non lo mostra) |
| R10 | Fase dei comandi deko3d sul core 3 (port 251-254 U30; core 3 U31; correzione U32) | render | U30: mai partita (system core −1). U31: partita, **crash** al primo depth restore (B e FLICKER). **U32 STAGE: stabile** (4,5 min, audio 100 %), renut render −5,2 ms/frame, attese del RenderThread 4,5 → 1,2 ms/frame, `renut stage` 6,2 % del core 3; **frame +0,9 %**, p95 +2,2 % contro B | non provabile (il PC usa Vulkan) | ~7,7 ms/frame fuori dal core 1 [stima U30] | core 3, RAGE Audio +1,5 punti | nessuno | media (un avvio) | **N** → spenta di default (sposta lavoro, il frame non scende: regola 4); codice e chiave restano |
| R13 | Query di occlusione D3D di GTA IV (ipotesi per lampioni e insegne, U34) | renderer | — | — | — | — | Renut non esegue i pacchetti GPU: un `GetData` non agganciato legge memoria rimasta (blur-nx port 76); GTA IV non ne aggancia nessuno e la sentinella di XDK 2.0.11164 non c'è nel suo codice (D3D 2.0.6274) | nessuna | **ESCLUSA (U45)**: nel codice ricompilato di GTA IV nessun pacchetto `EVENT_WRITE_ZPD` (solo `EVENT_WRITE`, `EVENT_WRITE_SHD`, `WAIT_REG_MEM`): GTA IV non usa le occlusion query di D3D |
| R14 | `B3D105989610E354`: "due schermi a draw" (U34, dal profilo U33) | GPU | 4,32 ms a frame, 3,69 M pixel | — | — | — | — | — | **spiegato (U35, doc 22 §21.3)**: l'etichetta del profilo resta fino al marcatore seguente, quindi contiene la copia (0,92 M pixel) **e** il passaggio del ripristino della depth che la segue (0,92 M); nessun lavoro doppio nello shader. Le leve sono R15-R16 |
| R12 | Leve GPU già nella base: tiled cache, cap dei registri, texture drop tracked, read wait tracked, lazy depth resolve (valutate U33) | renderer | non provate su GTA IV | — | — | — | altri port [SW loro]: tiled cache **+3,96 ms** (vivapinata-nx), cap **più lento** (sasrt-nx), texture drop **immagine sbagliata**, lazy depth nessuna differenza | media (misure di altri giochi) | **NEG/N** → non applicate; la GPU (49 ms, 72 % occupata) non è sul percorso critico a 69 ms (doc 22 §18.3-18.4) |
| R11 | Porte della base 142-235 (render, CAS, cache per sito, ecc.) | vari | nessuna regressione misurata | guard 0 differenze | caso per caso (doc 19 §8-§14) | — | nessuno | bassa | **CAND** → mantenute |
| G1 | Dieta dei registri (`elide_lr_stores`, `non_argument_as_local`, U29) | codice generato | **−4,9 %** ms/frame; main 38,9 → 36,9 ms | audit e verifiche statiche | −4 … −7 % | 128 funzioni in ctx | nessuno | alta | **PV** → baseline da U30; non tornare all'O3 precedente |
| G2 | LTO di tutto il programma (U28) | compilatore | U28 −3,4 % contro un solo avvio A valido. **U32 (con G5): −0,20 %** contro la media di due A che differiscono del 3,7 %; p95 −0,6 %, p99 −1,0 % | compila e linka (U28: 16 + 51 min; U32: 59 min in tutto) | qualche % su tutti i thread | build lunga (1 job LTRANS), NRO +5,3 % (U32: 71,2 contro 67,7 MB) | nessuna regressione (U28, U32) | bassa | **CAND** → tenuta nella build cumulativa (U32, U33, U34); la RISERVA senza LTO non è stata avviata: LTO e G5 non si separano. **U33:** B +3,6 % contro la media A ma con il 10,5 % di draw in più (scena): nel rumore, nessuna regressione dimostrata |
| G6 | PGO (`BANJO_PGO`, U33-U34): flavour `pgogen` / `pgo` di `build_switch.bat` | compilatore | **U34 A/B/A/B (U33 contro U34 PGO, 8 segmenti): 61,11 contro 70,46 ms (−13,3 %, 14,2 → 16,4 fps), p95 −11,8 %, p99 −11,9 %**; renderer dell'host 52,5 → 41,0 % di un core, render 37,2 → 25,2 ms; GPU uguale (49,0 contro 49,4 ms); audio 100 % | profilo: 562 .gcda su 562 oggetti; `.text.hot` 1.180 → 2.785 sezioni (doc 22 §20.2) | 0 … −10 % [stima] | build PGO+LTO lunga; il profilo si perde per le funzioni il cui grafo cambia | nessuna regressione, nessun crash | alta (4 + 4 segmenti, effetto 13 %) | **PV** → baseline da U35 (la NRO U34 PGO è la A della U35) |
| D1 | Campionatore delle funzioni tenuto come dice il toml (`ApplyPresetLive`, U33) | diagnostica | U32 PROFILE: spento dal preset U25audio a ogni segmento, nessun campione. **U33 PROFILE: `Stack sampling: active`, 14.734 campioni** | — | — | nessuno nel test principale (spento) | — | alta | **C** → verificato sulla console |
| D2 | `t4_bench_frame_cap` e il preset `U34cap10` (U34): limite di fps live per la prova del flickering | diagnostica | da usare (U34 FLICKER) | `config_check` PASS, 0 default cambiati | — | una lettura di chiave a frame | nessuno (0 = spento) | — | **C** → strumento di prova, spento di default |
| G3 | 146 copie native in più (U30) | main, worker | nessuna differenza dimostrabile (U30 +1,7 % nel rumore) | guard 0 differenze su 32,7 M chiamate | — | binario +1,3 MB | nessuno | bassa | **CAND** → mantenute (esatte, senza costo misurato) |
| G4 | Fusione `lvlx`/`lvrx`/`vor` nelle copie (U31) | codice generato | U31 B mai misurata (crash); NOSTAGE (U31 senza fase) +1,2 % contro la media A, dentro il 2,6 % tra i due A | 8,4 M caricamenti controllati, 0 differenze; guard 0 su 57 M | ciclo dei vertici di `8294E390` −15/−20 % per vertice | +rami di ritorno nelle copie | nessuno | bassa | **CAND** → mantenuta |
| G5 | Fusione senza il controllo dell'offset quando il registro vale 16 (U32) | codice generato | U32 B (con la LTO): **task worker −9,0 %** di CPU (46,8 contro 51,5 % di un core, −3,3 ms/frame), frame nel rumore | selftest 13 controlli; PC U32: 8,4 M caricamenti controllati, 0 diversi; guard 0 su 54,6 M | 12 dei 46 siti, tutti e 7 quelli di `8294E390`: nell'ELF della B niente `cbnz` né salti presi, ~34 istruzioni a vertice contro ~39 [codice] | nessuno | nessuno atteso | media (U32 −9,0 %, U33 −7,9 % di CPU dei worker) | **CAND** → in U32-U34 B; riduzione di CPU ripetuta, frame nel rumore (1,3 % del totale) |
| R15 | `t4_restore_clear_skip` (U35): il ripristino EDRAM della depth lasciato fuori prima di un clear di tutta la depth e lo stencil | GPU | **U35 B: 0 attivazioni su 13.001 ripristini**; GPU 48,5 contro 48,7 ms (rumore) | `run_all` PASS | — | nessuno | esatto | alta (contatore) | **N** → nessun ripristino è seguito da un clear completo di sola depth; codice spento, fuori dai preset U36 |
| R16 | `t4_restore_elide` (U35): il ripristino della copia delle parole senza il passaggio della depth | GPU | **U35 B: 0 attivazioni su 13.001 ripristini** | `run_all` PASS | — | — | — | alta (contatore) | **N** → la condizione (stessa superficie, invariata, provenienza nota) non vale mai; U36 stampa la provenienza nei ripristini (D4) per capire quale parte manca |
| R17 | `t4_color_handover_off` (U35): il colour hand-over spento mentre il gioco gira | GPU, render | U35 EXTRA: GPU −1,3 ms; U36 B: nessuna differenza di GPU; **U37: dentro U37risk (−4,8 % di frame contro U37base, −3,5 % contro U37fast, con il binning che costa GPU): il guadagno di U37risk è dal lato CPU** | `run_all` PASS | — | — | nessun difetto visto in U36-U37 | media | **CAND** → in U38fast e U38risk |
| D3 | `t4_preset_u35` / `t4_bench_plan_u35` / `t4_bench_scene_u35` (U35): un toml per un A/B/A tra due NRO | diagnostica | — | `config_check` PASS, 0 default cambiati | — | — | la NRO U34 avvisa "unknown cvar" e li ignora | — | **C** → strumento di prova |

| U1 | Port 373 + 387 della base (U36): dati e bss dell'NRO su blocchi da 2 MB (`ssasr_code_blocks_data`, on; toml `gta4.toml`) | memoria, tutto | **U36: NRO B contro A alle stesse ore 58,99 / 59,62 ms (−1,1 %) e 58,22 / 57,69 (+0,9 %): nessuna differenza misurabile**; l'avvio funziona | `run_all` PASS | ssasr-nx −0,35 ms (altro gioco) | ~35 MB di heap | nessun problema all'avvio | media | **C** → resta attivo (nessun danno), nessun guadagno |
| U2 | Port 378 della base (U36): resolve di colore di un target intatto dal clear = clear della destinazione (`ssasr_resolve_cleared_as_clear`, live) | GPU | **U36 B: 0 eventi** (il contatore scrive il primo: nessuna riga) | `run_all` PASS | ssasr-nx A/B 302 | — | esatto | alta (contatore) | **N** → fuori dai preset U37 |
| U3 | Port 283 della base (U36): buffer audout rifiutati riaggiunti | audio | 0 rifiuti nei log U34-U35 | merge pulito | — | — | solo robustezza | — | **C** → sempre attivo |
| S1 | SMAA sul composite di GTA IV `CC0C2F3146CCC96E` (U36): `banjo_renut_smaa_after_ps`, `banjo_renut_smaa` false di default e live | GPU, immagine | U36 B: applicato su ogni frame, GPU +2,8 ms; **U37 seg 6: GPU 52,80 contro ~50,0 (+2,8 ms) di nuovo, frame invariato; le catture prima/dopo non sono tra i file copiati** | `run_all` PASS | — | GPU +2,8 ms | target RGBA16F [ipotesi] | alta (contatore) | **CAND/qualità** → fuori da U38; da guardare le catture sulla SD |
| D4 | Il log dei ripristini EDRAM con la provenienza della copia delle parole, anche 1 su 2000 (U36) | diagnostica | — | — | — | una riga ogni ~2000 ripristini | — | — | **C** |

| M1 | MSAA 2x del gioco (`msaa_level = 2`, U36 facoltativo) | GPU, immagine | **U36 MSAA: GPU 53,0 / 53,8 ms contro 49,9 (+3,1 / +3,9 ms), frame 59,60 / 56,85 ms; l'utente non vede differenze**; lista delle pipeline 2,21 contro 1,95 MB | — | — | GPU +3-4 ms | la luce in differita sul G-buffer risolto: poco guadagno sui bordi | media (un avvio) | **N** → `msaa_level = 1` resta |
| P1 | Port 260 della base (U37): i 13 elementi dei round 2-4 del render thread di sasrt-nx (`sasrt_rt2_*`, `sasrt_rt3_*`, `sasrt_rt4_*`, on) | CPU render thread | **U37: B (U37base) 59,82 / 63,19 ms contro A (U25audio) 59,94 / 61,43: uguali entro la deriva**, con il profilo U33 (le funzioni cambiate senza profilo) | `run_all` PASS, build PGO+LTO | base: 1-3 % del render thread a round | — | — | media | **C** → resta; U38 lo compila con il profilo nuovo (PGO2) |
| G2 | Tiled cache di Maxwell (binning) e decompressione lazy della depth dal vivo (`t4_gpu_binning`, `t4_gpu_lazy_depth`, U37) | GPU, banda | **U37 B: GPU 51,70 / 51,06 ms in U37risk contro 49,81 / 49,72 in U37base (+1,6 ms); nessun difetto riferito** | `run_all` PASS | tw2de_nx: GPU 40,4 → 36 ms; vivapinata-nx più lento | GPU +1,6 ms | — | media (una coppia) | **N** → fuori dai preset U38 (le chiavi restano); id G1 in U37, rinominato G2 (G1 è la dieta dei registri U29) |
| PGO2 | Profilo PGO nuovo sul codice U37 (NRO di addestramento `pgogen`, U37) | CPU, tutto | raccolto con il toml della prova (mixer strumentato sul core 3, audio 81-85 %, mondo incompleto); **U38: B (U38base) 58,23 ms contro A (U34, U25audio) 58,97 alla stessa ora: −1,3 %, entro il rumore** | `pgo_merge.py` (`ultimate/pgo-u37-trn`; `pgo-inplace` invariato) | U34: −13,3 % con il profilo U33 | una sessione | profilo parziale | media (un segmento di A) | **N** → sostituito da PGO3 |

| ST1 | Lo streamer sopra i thread di gioco del core 3: `t4_prio_streamer` = 0x2E (U38, live) | streaming, I/O | U37 (causa): letture ~3x più lente con il mixer sul core 3. **U38: U38stream contro U38base −0,1 % di frame (coppia centrata); letture guidando 140-190 ms per MB** | `run_all` PASS | — | ~2-12 % del core 3 | gli altri 0x3B del core 3 più in ritardo | media (una coppia) | **C** → resta in U38fast/U38risk e quindi in U39fast (neutro sul frame, utile allo streaming) |
| ST2 | Finestre di read-ahead pigre sulle letture sequenziali, riempite tramite la cache per intervalli: `rex_io_window_lazy` (U38, live) | streaming, I/O | **U38: lavorano (in auto 300-600 letture servite dalla RAM ogni 15 s, 154 finestre prese, fino a 348 riempimenti dalla cache per intervalli); frame invariato (U38stream −0,1 %)** | `run_all` PASS | Mass Effect | RAM: ≤ 32 MB di finestre | ampliamento a fine corsa, solo su letture sequenziali | media | **C** → in U39fast |
| AV1 | Indice della cache DKSH letto a blocchi da 4 MB (`LoadCache`, U38) | avvio | U37 B: 52,1 s a SD fredda; **U38: indice caricato 2,2 s dopo l'inizio del log** | build | — | 4 MB temporanei | — | alta (misurato) | **PV** → in ogni preset |
| BN1 | Il piano del benchmark contato dall'ingresso in gioco (`t4_bench_origin_draws`, `t4_bench_play_after_s`, U38; `t4_bench_origin_fps`, U39) | misura | **U38: ingresso preso 2,0 s dopo il primo frame, nel caricamento (> 300 draw a 60 fps): sbagliato.** U39: serve anche un secondo con ≤ 40 frame, soglia 500 draw nel toml | `run_all` PASS | — | — | un caricamento lento sotto i 40 fps con molti draw | — | **C** → toml della prova U39 |
| X1 | Decoder XMA sul core 3 (`t4_core_xma_decoder = 2`, U38risk) | CPU, audio | U38: −5,2 % contro U38fast, −7,3 % contro U38base; **U39: U39fast (= U38risk) −4,7 % contro U39base, p95 −9,5 %; audio 98,6-99,9 % (100 % in base): sul core 3 il decoder a 0x2B è sopra il mixer (AU1)** | `test_bench_plan` PASS | U17 C2 | ~10 % del core 3 (al 99 %) | audio (AU1) | alta (tre coppie in due avvii) | **PV** → U40fast, U40aggressive |

| HR1 | Il render thread di Renut nel layout: `t4_prio_host_render` = 58 (0x3A), `t4_core_host_render` = 1 (core 0-2) (U39, live) | thread, render | **U39: U39hr +0,05 % contro U39fast; in U39aggressive il render thread 28,1 ms a frame contro 22,4 e p95 +3,6 %, p99 +8 %** | `run_all` PASS | X1 | — | il render thread aspetta il gioco | media (un segmento + una coppia) | **N** → fuori dai preset U40 (le chiavi restano) |
| J2 | Worker dei lavori e delle animazioni a 0x3A (`t4_prio_task_workers`, `t4_prio_anim_workers` = 58), riprova di T3 con i core 0-2 non saturi (U39) | thread | **U39: U39jobs −0,65 % contro U39fast (un segmento), p95 63,9 contro 62,1** | `run_all` PASS | T3 | — | — | bassa (un segmento) | **N** → fuori dai preset U40 |
| PGO3 | Profilo PGO dalla sessione di addestramento U38 (toml giusto, audio 99,99 %, 16 min) (U39) | CPU, tutto | **U39: B (U39base) 61,30 ms contro A (U34, U25audio) 60,11 a fine avvio: entro la deriva, neutro** | `pgo_merge.py` (`ultimate/pgo-u38-trn`) | PGO2 | — | profilo parziale | media | **C** → resta il profilo della U40 (il codice del gioco non cambia) |
| PR1 | Il campionatore delle funzioni in una fascia del piano (`U39prof`) | misura | **U39: 2.806 campioni nel codice, simbolizzati con l'ELF B (`out/u40/samples.py`): il thread principale piatto (≤ 2,6 % a funzione, 37-40 % nel kernel); mixer: routing 34 %, riverbero 15 %; Renut: `FastDrawLocked` ~25 % (con la copia `.constprop`)** | `test_bench_plan` PASS | — | +3,6 ms a frame nella fascia | — | alta | **C** → U40prof, con il profilo GPU per tipo di lavoro |

| DRS1 | La risoluzione dinamica che agisce in GTA IV: budget live `t4_drs_budget_ms`, lato CPU `t4_drs_cpu_mode` = 1 (solo il render thread) (U40) | GPU | **U40: 540 righe in media in fast e aggressive (il minimo; 40 ms mai raggiunti); GPU 48,80 → 43,15 ms (−11,6 %); fast contro base −9,6 % sulla media con il layout di U39fast (che ne vale ~4,7), p99 +6 %; l'utente: immagine di fast quasi uguale a occhio** | `run_all` PASS | sasrt-nx: GPU 37 → 28-30 ms a 612 righe | — | code a 540 | alta (due coppie in un avvio) | **C** → U41fast, U41aggressive, il toml da giocare |
| KS1 | Invio della GPU a pezzi durante il frame: `banjo_deko3d_kick_submit` acceso nel toml della prova, `t4_kick_submit_hold` live (U40) | GPU, latenza | **U40: aggressive (con FL1) = fast sulla media, GPU +2,4 ms, attese sulle fence ~9,5 ms a frame contro 3-4, p95/p99 peggiori** | `run_all` PASS | banjo c41: −2,3 % | — | — | media (con FL1 nello stesso preset) | **N** → fuori dai preset U41 (la chiave resta) |
| AU1 | Il mixer sopra il decoder XMA sul core 3: `t4_prio_mixer` = 42 (0x2A) (U40, live) | audio | **U40: audio 100,00 % in tutti gli 8 segmenti (U39 con mixer e XMA sul core 3: 98,6-99,9 %); l'utente: audio stabile** | `run_all` PASS | — | — | — | alta | **C** → U41fast, U41aggressive |
| FL1 | Barriera dei vertex shader che leggono texture anche dopo i draw che scrivono depth: `t4_vs_tex_barrier_depth_draws` (U40, live) | immagine | **U40: ~100 barriere a frame (il log: 10.000 ogni ~5,5 s), l'utente: il lampeggio di insegne, vetri e luci resta in aggressive; GPU +2,4 ms con KS1** | `run_all` PASS | fnxf_xiii (port 161) | ~1-2 ms di GPU | — | media | **N** → non è la causa del lampeggio; fuori dai preset U41 |
| BN2 | L'altezza 3D media del segmento nel CSV (`lines`, U40) | misura | — | `run_all` PASS | — | — | — | — | **C** |

| PO1 | La popolazione di GTA IV per chiavi live: `t4_density_traffic`, `_parked`, `_peds`, `_scenario` (richiesta del gioco × chiave, una volta a frame; U41) | CPU, GPU, tutto | **U41: aggressive (0,5) contro fast (1,0) −11,7 % ms (18,7 → 21,2 fps), p95 −10,9 %; thread principale 31,2 → 25,4 ms a frame, worker 25,2 → 20,9; scatti fino a 559 ms al cambio di fascia; setter trovati** | `run_all` PASS, `config_check` PASS | LibertyRecomp: 0,4-0,45 | — | città più vuota | alta (tre segmenti contro due) | **C, riserva** → spenta in tutti i preset U42 per scelta dell'utente (la popolazione non si tocca); per un futuro obiettivo di 30 fps |
| DG1 | Avvio di diagnosi: `t4_wait_census`, profilo GPU per shader con contatori a 540 righe, `audio_speaker_config = 1` (U41) | misura, audio | **U41: il thread principale aspetta i worker dei lavori ~24 % e delle animazioni ~13 %, il RenderThread aspetta il via ~30 %; `E500863C` 5,1 ms di notte; stereo senza effetto sul mixer (2,42 ms a blocco)** | `config_check` PASS | U26-U27 | profili accesi | — | alta | **C** → letto (doc 22 §28) |

| AS1 | Il gioco che mixa in stereo (`audio_speaker_config = 1`, U41 DIAGNOSI) | audio, CPU | **U41: mixer 2,42-2,43 ms a blocco contro 2,38-2,52 in 5.1: nessun effetto** | — | blur-nx | — | — | alta | **N** |
| PR2 | Il percorso critico prima: thread principale 0x39, worker dei lavori e delle animazioni 0x3A, RenderThread 0x3B (U42aggressive, live) | thread | **U42: aggressive 52,89 ms (18,9 fps) contro fast 56,37 (−6,2 %), base 62,58; p95 65,4 contro 64,2; GPU 44,0 ms a 540 righe = 86 % del frame** | `run_all` PASS | — | — | p95 un po' peggiore | media (3 contro 2 fasce, un avvio) | **C** → base dei preset U43 |
| SY1 | La base sincronizzata fino al port 460 (`3c2c86b3`, U43): port 255-460, i conflitti fusi un port alla volta, gli hook dell'XDK di GTA IV compresi; host50, i giri del render thread di deadpool/sasrt, la pulizia dei percorsi caldi (459), gli audit dei memo (450, 458) | tutto | **U43: −10 % a parità di preset** (U43nohelp 58,8-59,0 ms contro U42aggressive 52,9); il thread di render di Renut +35-40 % a draw (8,4 → 11,3 µs a 720), fence del gioco 15 → 149 ms/s; ~250 shader compilati in gioco (costante 926 bit 31, `one_x` con la DRS) | `run_all` PASS | ssasr-nx host50 +3,7 % | — | PGO U38 non più valida per le funzioni cambiate (ipotesi principale) | alta (due avvii) | **R** (regressione) → U44: profilo PGO nuovo e campioni del render thread prima di tenerlo o toglierne parti |
| VB1 | La barriera delle texture dei vertex shader solo per un'immagine letta e scritta dopo l'ultima (`t4_vs_barrier_precise`, live; U43) | GPU | **U43: 437.071 barriere lasciate fuori, 16.385 fatte (−96 %); U43 = U43old (60,5 contro 59,1 ms), GPU uguale** | `run_all` PASS | — | — | — | alta | **C** neutro → **spenta in U44** (default `false`, fuori dai preset U44): un rischio di correttezza senza guadagno |
| MH1 | Il thread principale esegue le coppie della broadphase rimaste mentre aspetta i lavori (`t4_main_helps_jobs`, live; `RexAppBeforeMultiWait`; U43) | CPU, percorso critico | **U43: 196.249 coppie fatte dal thread principale, U43 = U43nohelp (60,5 contro 59,0 ms), CPU del thread principale 56 → 67 %** | `run_all` PASS | — | — | — | alta | **N** → spento (codice tenuto); la broadphase non è il percorso critico |
| KW1 | Le attese del kernel di sleeping-dogs-nx e tekken6-nx: handle a strisce, sezioni critiche sull'address wait, mutant veloce (port 401-403, all'avvio; U43) | CPU, attese | **U43: U43nohelp avvio 1 = avvio 2 (58,97 contro 58,79 ms); avvio 1 con 7 blocchi oltre 1 s (fino a 2,68 s), avvio 2 con 2** | `config_check` PASS | sleeping-dogs-nx, tekken6-nx | — | blocchi | media | **N** → spente |
| FL2 | Lo Zcull spento, solo per la diagnosi del lampeggio (`banjo_deko3d_zcull = false`, avvio FLICKER; U43) | immagine | **U43 FLICKER: il lampeggio resta con lo Zcull spento** | — | — | GPU in più | — | alta (l'utente) | **N** |
| PG4 | Il profilo PGO della U44: l'addestramento della sessione 1 (NRO T `323b6660f597+u44trn`, 14 min a fasi) sul codice sincronizzato, `ultimate/pgo-u44-trn` (U44) | tutto | U44 s1: le funzioni calde del thread di render hanno tutte conteggi (31.1); la sessione 2 misura F contro N | `run_all` PASS | sasrt-nx, banjo-nx (la PGO) | — | — | da misurare | **PV** → U44 s2: F 19,97 fps (fasce senza stalli) contro N 15,33 (+30 %), il thread di render di Renut 30-32 contro 49-54 ms; rifatto in U45 (PG5) |
| OB1 | Il test dei triangoli fuori dal buffer dei port 394/448 spento (`ssasr_oob_triangles = false`, toml; U44) | render thread | **U44 s1: le sue due letture della memoria del gioco ~3,3 % dei campioni del thread di render; 0 draw tagliati in tutta la sessione** | `config_check` PASS | — | — | un draw fuori dal buffer disegnato intero (mai visto in GTA IV) | alta (campioni + rapporto) | **candidata** |
| OX1 | Una sola variante delle pipeline a ogni altezza (`sasrt_gpu_one_x = false`, toml; U44) | shader | U43: ~250 compilazioni in gioco col bit 31 di 926; U44 s1: 46 cambi di altezza in ~5 min | `config_check` PASS | — | — | il piegamento di one_x perso a 720 righe (poca ALU) | media | **candidata** |
| DR1 | La risoluzione dinamica su tre altezze (540 648 720) e gli insiemi di target tenuti (`banjo_renut_dynamic_steps = 1`, `banjo_renut_dynamic_up_s = 2`, `t4_drs_keep_sets`; U44) | scatti | U44 s1: 46 cambi in ~5 min, target ricreati sul thread di render (blocchi da 5-10 ms) | `run_all` PASS | — | — | ~50 MB di target in più con la memoria non bassa; passi di risoluzione più grandi | media | **candidata** |
| FZ1 | Il compilatore degli shader prende la priorità di chi aspetta solo se aspetta un thread che disegna (`plume_deko3d.cpp`; U45) | blocchi | **U44 s2: 16 stalli di 1-7,9 s, tutti con uam a 0x3B sul core 3 (prestata dal worker delle pipeline) e T4 Path (0x3B, solo core 3) fermo con la sezione critica 0x82C8E1F0 che AudioUpd e il thread principale aspettano** | `run_all` PASS | — | — | una compilazione aspettata dal worker delle pipeline più lenta (in sottofondo) | alta (dump + codice) | **candidata** |
| DG2 | Il proprietario di una sezione critica aspettata nei dump del watchdog (lock count, ricorsione, thread per nome; U45) | diagnostica | — | `run_all` PASS | — | un indirizzo e un puntatore a ogni attesa con il watchdog acceso | nessuno | — | **C** |
| MD1 | I delta marcati tengono i pezzi 0x3140 e 0x3180 sempre confrontati (`t4_marked_tail_compare`; U45) | thread di render del gioco | **ogni avvio U43-U44 (e l'addestramento U44) li perdeva entro un minuto su quei due pezzi; da lì `Lines64DifferMask` 8,9 % del thread** | `run_all` PASS; compilato | ssasr-nx (host50 #2) | 2 pezzi da 64 byte a draw | un terzo pezzo non marcato: il controllo a campione torna al confronto completo | media | **candidata** |
| DR2 | La risoluzione dinamica conta solo i frame della GPU con un frame nuovo del gioco (`t4_drs_game_frames_only`; U45) | scatti | U44 s2: durante uno stallo 521 frame ripetuti da ~1 ms in 10 s, l'altezza a 720 e la GPU a 41-43 ms dopo | `run_all` PASS; compilato | — | — | nessuno | alta | **candidata** |
| PG5 | Il profilo PGO della U45: l'addestramento su una partita vera (a piedi, auto, combattimento, interni, strada; NRO T `ffaa3ac7ad62+u45trn`) | tutto | da fare (sessione 1) | — | — | — | — | — | **da addestrare** |

## Cronologia delle decisioni

- U11: priorità XAudio 0x2D tenuta.
- U17: mixer sul core 3 respinto (C1/C2 perdono audio).
- U18-U23: l'audio passa da limite a non-limite con i nativi; il mixer resta su 0-2.
- U19: clamp 7e3 tranne le luci additive (correzione del disco delle lampade).
- U20-U22: il layout dei thread diventa default.
- U23: `sasrt_renut_depth_restore` deve restare acceso (spento rompe la grafica).
- U25: nativi audio U25 (A4-A8) default; FPCR modo 2 default, modo 3 solo A/B.
- U27: le priorità dei worker respinte (misura negativa).
- U28: LTO non adottata per la soglia −5 % su un avvio. U28-U29: resolve skip senza effetto in GTA IV.
- U29-U30: la dieta dei registri misurata (−4,9 %) e adottata come baseline.
- U30: copie e port in prova; kick_submit spento. U31 (lettura di U30): la fase dei comandi non era mai partita; le copie
  sono esatte e neutre nella misura, quindi restano (regole 2-3). La LTO torna **candidata** (regola 3).
- U31: fase dei comandi accesa davvero e fusione dei caricamenti; la B **crasha** al primo depth restore.
- U32 (lettura di U31): la causa del crash è la chiamata `Deko3DInvalidateZcull` sul proxy della fase (doc 22 §17.1);
  corretta, con un test, ma la fase resta spenta di default fino a una prova STAGE riuscita. La NOSTAGE (U31 senza la
  fase) è nel rumore contro A: la fusione resta candidata. U32 B = dieta + tutto il resto + fusione senza controllo
  dell'offset + LTO (cumulativa).
- U33 (lettura di U32): B −0,20 % (nel 3,7 % tra i due A), task worker −9 %: LTO e G5 restano candidate. STAGE stabile
  ma neutra sul frame (+0,9 %): resta spenta (N). La GPU (49 ms, 72 % occupata), il renderer dell'host e i worker non
  decidono il frame (doc 22 §18.4); il main e i thread ad alta priorità sui core 0-2 sì. Riaperta la riga T4 (mixer
  sul core 3) con il mixer di oggi: prova MIX dentro un avvio (T5). PGO preparata (G6, sessione nella U33). Il
  profilo per funzione U32 era vuoto per un difetto dei preset (D1, corretto). Leve GPU della base valutate e non
  applicate (R12). FLICKER del clamp 7e3 ripetuta (R1).
- U34 (lettura di U33, doc 22 §19): il mixer si è spostato davvero (log) e solo sul core 3 dà −4,1 % ma schiaccia RAGE
  Audio (T5) → T6. Il frame segue la somma della CPU di tutti i core (357 % di 400; audio 118 % di un core; profilo
  piatto): per i 20 fps serve togliere ~1 core di lavoro. Intervento sostanziale: **la PGO** (G6) con il profilo della
  console, contro la U33 come A (stesso codice). FPCR modo 3 di nuovo in prova come preset (A10). Il flickering della
  run PGO mescola velocità, scena, ora del gioco e codice: la prova FLICKER isola la velocità (D2). Nuove ipotesi
  registrate: query di occlusione (R13), passaggio a schermo intero doppio (R14). Nessuna ottimizzazione positiva tolta.
- U34 completata (doc 22 §20): la build PGO ripresa da dove la memoria del PC l'aveva fermata (59 passi, nessuna
  ricompilazione completa), NRO verificata sul file; il profilo è applicato (sezioni calde e fredde, inlining), il
  guadagno no: lo dice la sessione U34. FPCR: le scritture ridondanti erano già tolte, il 2,2 % sono cambi di modo
  veri (A10 resta A/B). Query di occlusione: ricerca statica inconcludente (R13). Piano U35: il lavoro per draw del
  renderer dell'host e del RenderThread (~25 ms di CPU a frame) è la voce esatta più grande dopo la PGO.
- U35 (lettura di U34, doc 22 §21): **la PGO vale −13,3 %** (alta confidenza: G6 → PV, baseline). `U34mixR` −6,5 % con
  l'audio al 99,99 % (T6 → PV, nel preset `U35safe`); FPCR modo 3 nessun guadagno (A10 → N). Il frame (61 ms) è ancora
  limitato dalla CPU, ma la GPU resta a ~49 ms: senza togliere lavoro GPU la U35 non può andare oltre ~20 fps. Il
  "doppio" di `B3D10598` era l'etichetta del profilo (R14 spiegato). Interventi U35: il ripristino saltato prima di un
  clear completo (R15, esatto), il ripristino della copia delle parole senza il passaggio della depth (R16, aggressivo,
  A/B), l'hand-over di colore spento come prova (R17), un toml per l'A/B/A (D3).
- U36 (lettura di U35, doc 22 §22): il mixer sul core 3 migliora media e coda in quattro avvii su quattro (T6 → PV, preset
  principale U36). R15 e R16 non sono mai scattati (N). L'hand-over spento toglie 1,3 ms di GPU in un segmento (R17,
  seconda misura in U36). Dalla base (port 255-393): dati su blocchi da 2 MB (U1), resolve di un target appena pulito
  come clear (U2), buffer audio rifiutati (U3); i giri del render thread caldo rimandati a un ciclo con nuovo profilo
  PGO; trovato e evitato il commit 264 che cambia i `.gcda`. SMAA non era mai attivo in GTA IV: ora è un preset (S1).
- U37 (lettura di U36, doc 22 §23): il mixer sul core 3 vince in sei avvii su sei (T6, U37fast). Resolve-come-clear mai
  attivo (U2 N), hand-over spento senza effetto alla seconda misura (R17 N), blocchi da 2 MB senza differenza (U1 C).
  SMAA applicato davvero (+2,8 ms di GPU) ma senza differenza vista: catture in U37smaa (S1). MSAA 2x: +3-4 ms di GPU,
  nessun beneficio visto (M1 N). Dalla base il port 260 (P1); dal vivo il tiled cache e la depth lazy (G1, U37risk,
  il primo segmento della prova); una NRO per rifare la PGO sul codice nuovo (PGO2).
- U38 (lettura di U37 e della sua sessione di addestramento, doc 22 §24): il mixer sul core 3 vince la settima volta (T6),
  ma con lo streamer sullo stesso core a 0x3B le letture del mondo rallentano di circa tre volte (ST1): nella sessione di
  addestramento, strumentata e con il toml della prova, il mondo è sparito. Il tiled cache costa GPU (G2, già G1, N); il port 260 è
  neutro con il profilo vecchio (P1 C). Il "minuto" prima del disclaimer era la lettura della cache DKSH (AV1). U38: lo
  streamer a 0x2E, le finestre di lettura pigre (ST2), il profilo nuovo dalla sessione U37 (PGO2), il decoder XMA sul
  core 3 come rischio (X1), il benchmark dall'ingresso in gioco (BN1).
- U39 (lettura di U38, doc 22 §25): il decoder XMA sul core 3 vale −5,2 % (X1 PV): un thread sopra il gioco sui core 0-2
  costa più della sua CPU. Lo streamer a 0x2E e le finestre pigre sono neutri sul frame (ST1, ST2 C); l'indice DKSH in
  2,2 s (AV1 PV); il profilo U37 entro il rumore (PGO2 N). U39: il render thread di Renut (HR1) e i worker (J2, riprova di
  T3) a 0x3A, il profilo pulito di U38 (PGO3), il campionatore delle funzioni (PR1), l'ingresso in gioco corretto (BN1).
- U40 (lettura di U39, doc 22 §26): il piazzamento dei thread è esaurito (HR1, J2 N; U39fast resta il layout); la GPU
  è ferma a 49 ms e la risoluzione dinamica non scendeva mai per il budget del lato CPU (DRS1); il gracchiamento della
  U39 coincide con mixer e decoder XMA sul core 3 (AU1). U40: DRS1, KS1, AU1, il candidato del lampeggio FL1, l'altezza
  3D nel CSV (BN2).
- U41 (lettura di U40, doc 22 §27): la DRS scende davvero (540 righe, GPU −11,6 %, DRS1 C), ma il passaggio principale
  non scala e a 540 la GPU è ferma ~22 % del frame: il limite è la CPU (quattro core all'83-97 %, thread principale e
  RenderThread quasi in serie). KS1 e FL1 N (il lampeggio resta), AU1 C. U41: la popolazione del gioco dal vivo (PO1),
  l'avvio di diagnosi (DG1).
- U42 (lettura di U41, doc 22 §28): la popolazione a metà vale −11,7 % (PO1 C, ma spenta per scelta: riserva per i 30
  fps); il percorso critico è il thread principale che aspetta i suoi worker; `sub_8294E390` è la collisione (GJK), non
  la visibilità; lo stereo non cambia il mixer (AS1 N). U42: popolazione originale ovunque, il percorso critico prima in
  aggressive (PR2).
- U43 (lettura di U42, doc 22 §29): aggressive 18,9 fps con la popolazione originale (PR2 C, −6,2 % contro fast); a 540
  righe la GPU è l'86 % del frame. U43: la base intera fino al port 460 (SY1), la barriera precisa (VB1), il thread
  principale che aiuta la broadphase (MH1), le attese del kernel di altri port (KW1), lo Zcull come sospetto del
  lampeggio (FL2).
- U44 (lettura di U43, doc 22 §30): la U43 è −10 % (SY1 R: il thread di render di Renut +35-40 % a draw, ~250 shader
  compilati in gioco); l'aiuto del thread principale (MH1) e le attese del kernel (KW1) N, la barriera precisa (VB1)
  neutra e tenuta, lo Zcull non è il lampeggio (FL2 N). U44: sessione 1 (profilo del render thread con la NRO U43,
  addestramento PGO), poi la U44 finale col profilo nuovo.
- U44 finale (lettura della sessione 1, doc 22 §31): il thread di render della U43 è uniformemente più lento (il profilo
  PGO perso: PG4, il profilo nuovo); il test dei triangoli fuori dal buffer (OB1) spento; una variante delle pipeline (OX1);
  la risoluzione dinamica senza target ricreati (DR1); la barriera precisa (VB1) spenta. Gli stalli oltre 1 s: il thread
  principale aspetta una sezione critica, il proprietario non identificato. Sessione 2: U42 contro U44 (e senza PGO).
- U45 (doc 22 §32): la sessione 2 della U44 letta (F ~20 fps, N ~15: PG4 PV); i blocchi di 1-8 s spiegati e
  corretti (FZ1), il proprietario dei lock nei dump (DG2), i delta marcati tenuti (MD1), la risoluzione dinamica
  senza i frame ripetuti (DR2), R13 esclusa; sessione 1: l'addestramento PG5 su una partita vera.
