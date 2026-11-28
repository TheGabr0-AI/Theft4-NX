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
| T3 | Priorità dei worker a 0x3A (U27) | thread | +0,81 ms/frame, p95 +2,31 ms | — | — | attese di un core | p95 peggiore | alta | **NEG** → scartata (default −1); non riproporre |
| T4 | Mixer sul core 3 (U17 C1/C2) | audio | C1 +16 %, C2 **+53 %** fps in strada, audio 81 / 72 % (il mixer chiedeva ~1,06 core) | — | — | consegna audio | audio < 100 % | alta | **INC** con il mixer di allora → **riaperto in U33** (riga T5): da U18-U25 il mixer costa la metà (5,12 → 2,67 ms a blocco, 50 % di un core) |
| T5 | Mixer come chiave live del layout (`t4_core_mixer`, U33) e preset `U33mix3` (solo core 3) / `U33mix3p` (preferisce il core 3) | thread, audio | **U33 MIX (dentro un avvio): solo core 3 −4,1 % ms/frame, p95 −6,1 %, p99 −6,4 %**, core 0-2 −10,6 punti, core 3 98,3 %; RAGE Audio −5,7 punti, audio 99,61 %, uno scatto di 269 ms. Preferisce il core 3: +0,7 % (nessun effetto). Spostamento provato nei log (`mask 0x8 preferred 3`) | piano e preset: `test_bench_plan` PASS | 0 … −10 % [stima U33] | RAGE Audio schiacciato sul core 3 | audio 99,61 %, 1 frame > 100 ms | media (un avvio, un segmento) | **CAND** → default 0; il difetto (RAGE sotto il mixer) si prova a togliere con T6 |
| T6 | `U34mixR` (U34): mixer solo sul core 3 **e** RAGE Audio sui core 0-2 (`t4_core_rage_audio = 1`) | thread, audio | **U34 CPU (dentro un avvio, NRO B): 58,55 ms contro 62,61 della media dei due U25audio (−6,5 %), p95 −9,2 %, p99 −9,8 %**, core 3 96,7 %, core 0-2 −5 punti l'uno, RAGE Audio 26,5 % (37,0 nei due U25audio), audio 99,99 %, 0 frame > 100 ms | `test_bench_plan` PASS | −4/−5 % [stima U34] | core 3 saturo | audio 99,99 %, nessuno scatto | media (un avvio, un segmento; i due U25audio dell'avvio differiscono dell'8,5 %) | **PV** → nel preset `U35safe` (il default per giocare con la U35); il default del codice resta 0 finché U35 non lo conferma con A/B/A |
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
| R13 | Query di occlusione D3D di GTA IV (ipotesi per lampioni e insegne, U34) | renderer | — | — | — | — | Renut non esegue i pacchetti GPU: un `GetData` non agganciato legge memoria rimasta (blur-nx port 76); GTA IV non ne aggancia nessuno e la sentinella di XDK 2.0.11164 non c'è nel suo codice (D3D 2.0.6274) | nessuna | **I** → da verificare nel codice (U35); nessuna modifica |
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
| R15 | `t4_restore_clear_skip` (U35): il ripristino EDRAM della depth lasciato fuori prima di un clear di tutta la depth e lo stencil del target (`ClearTargetsLocked`) | GPU | da misurare (U35, `U35safe` contro `U35base` dentro un avvio; contatore nel log `[renut] U35 EDRAM depth restores`) | `run_all` PASS, compila (Switch) | fino a ~1 ms a ripristino saltato (U34: ~1,75 ripristini a frame, tutti nella depth 1280x1280 della base EDRAM 0) [stima] | nessuno | esatto (i pixel del ripristino sono tutti riscritti dal clear) | nessuna | **CAND** → in `U35safe` |
| R16 | `t4_restore_elide` (U35, l'esperimento aggressivo): il ripristino della copia delle parole di GTA IV senza il passaggio della depth quando il target è proprio la superficie da cui viene la depth risolta, invariata (generazione, scritture, estensione); scritto solo lo stencil (clear + passaggio a depth 0) | GPU | da misurare (U35, `U35aggr` contro `U35safe`; contatore `t4_restore_elide`) | `run_all` PASS, compila | ~1 ms a ripristino (un passaggio a schermo intero che scrive la depth dallo shader e ne toglie la compressione) [stima] | la depth del target resta la sua (più fine dei 20e4 delle parole); un pixel con depth > 0 ma parola 0 avrebbe stencil 0xFF invece di 0x80 | rischio illuminazione: guardare la fascia `U35aggr` | nessuna | **CAND/A-B** → solo nel preset `U35aggr`, spento di default |
| R17 | `t4_color_handover_off` (U35): il colour hand-over spento mentre il gioco gira | GPU, render | da misurare (U35 EXTRA, facoltativa) | `run_all` PASS | U34 in strada: ~1.900 resolve a 10 s lasciati nell'immagine e **tutti** disegnati dopo (1.200 per un draw che scrive il target: una copia in mezzo a un passaggio) [codice+log] | — | nessuno atteso (è il percorso della base senza hand-over) | nessuna | **CAND/A-B** → preset `U35nohand` |
| D3 | `t4_preset_u35` / `t4_bench_plan_u35` / `t4_bench_scene_u35` (U35): un toml per un A/B/A tra due NRO | diagnostica | — | `config_check` PASS, 0 default cambiati | — | — | la NRO U34 avvisa "unknown cvar" e li ignora | — | **C** → strumento di prova |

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
