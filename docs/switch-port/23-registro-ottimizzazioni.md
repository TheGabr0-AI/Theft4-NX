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
che contano si fanno anche dentro un avvio, preset alternati A B C A); i draw per frame cambiano del 5-10 % tra avvii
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
| T5 | Mixer come chiave live del layout (`t4_core_mixer`, U33) e preset `U33mix3` (solo core 3) / `U33mix3p` (preferisce il core 3) | thread, audio | da misurare (U33 MIX: confronto dentro un avvio, A B C A) | piano e preset: `test_bench_plan` PASS; il layout agisce solo sulla Switch | 0 … −10 % ms/frame [stima]; base: U17-C2 +53 % | core 3 all'80 %: RAGE Audio in parte sui core 0-2 | rischio audio: `audio_pct`, ascolto | nessuna | **CAND** → default 0 (come prima); diventa default solo con −3 % e audio 100 % |
| A1 | Nativi audio esatti: riverbero `828C6740`, limiter `828C5A58`, filtro `828C2D28` (U18) | mixer | mixer 5,12 → 4,37 ms/blocco, consegna 100 % | guard 0 differenze | — | codice da mantenere | nessuno | alta | **PV** → mantenuti (`gta4_hand_reverb/limiter/biquad`, ON nei log U31) |
| A2 | Nativi audio U22 (route mute, multicanale NEON, shaper, resampler, riverbero fermo) | mixer | mixer 4,43 → 3,38 ms/blocco, 83 → 63 % di un core | test host | — | non bit-esatti dove indicato (via libera di Chansey) | ascolto ok | alta | **PV** → default da U23 (`gta4_anx_*`) |
| A3 | Filtro voce a pipeline NEON + `gta4_anx_voice_fast` (U23-U25) | mixer | dentro il −20 % del mixer; voice_fast mixer −2 % (U24) | bit-esatto (test host) | 11-27 % di un core | — | precisione = originale contro doppia | alta | **PV** → mantenuto |
| A4 | Contatori del censimento audio senza atomiche (relaxed), spinlock guest per via rapida (U25) | mixer | dentro U25 | esatti | ~6 % + ~6 % del mixer | — | nessuno | media | **PV** → mantenuti |
| A5 | Resampler: un load da 4 byte a corsia (U25) | mixer | dentro U25 | identico a U22 su 400 chiamate | ~8 % del mixer | — | nessuno | media | **PV** → mantenuto |
| A6 | Limiter con divisione single (`DivS`, U25) | mixer | dentro U25 | 0 differenze su 10 M coppie | 18 dei 26 campioni del limiter | — | nessuno | media | **PV** → mantenuto (nel generatore `gen_limiter_native`) |
| A7 | `82896E28` slot RAGE sul posto, niente `memcpy` di 224 byte (U25) | RAGE Audio | dentro U25 | verifica PC 1 su 970.584 (rumore) | 10,9 % di RAGE | — | nessuno | media | **PV** → mantenuto (`gta4_hand_rage_slots`, ON nei log U31) |
| A8 | Modo FPCR audio 2 (`gta4_fpcr_one_mode = 2`, U25) | mixer, RAGE | mixer −4 %, RAGE −8,7 % (U24) | — | — | — | audio 100 % | alta | **PV** → default U25; il modo 3 (ovunque) resta A/B, non default |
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
| R12 | Leve GPU già nella base: tiled cache, cap dei registri, texture drop tracked, read wait tracked, lazy depth resolve (valutate U33) | renderer | non provate su GTA IV | — | — | — | altri port [SW loro]: tiled cache **+3,96 ms** (vivapinata-nx), cap **più lento** (sasrt-nx), texture drop **immagine sbagliata**, lazy depth nessuna differenza | media (misure di altri giochi) | **NEG/N** → non applicate; la GPU (49 ms, 72 % occupata) non è sul percorso critico a 69 ms (doc 22 §18.3-18.4) |
| R11 | Porte della base 142-235 (render, CAS, cache per sito, ecc.) | vari | nessuna regressione misurata | guard 0 differenze | caso per caso (doc 19 §8-§14) | — | nessuno | bassa | **CAND** → mantenute |
| G1 | Dieta dei registri (`elide_lr_stores`, `non_argument_as_local`, U29) | codice generato | **−4,9 %** ms/frame; main 38,9 → 36,9 ms | audit e verifiche statiche | −4 … −7 % | 128 funzioni in ctx | nessuno | alta | **PV** → baseline da U30; non tornare all'O3 precedente |
| G2 | LTO di tutto il programma (U28) | compilatore | U28 −3,4 % contro un solo avvio A valido. **U32 (con G5): −0,20 %** contro la media di due A che differiscono del 3,7 %; p95 −0,6 %, p99 −1,0 % | compila e linka (U28: 16 + 51 min; U32: 59 min in tutto) | qualche % su tutti i thread | build lunga (1 job LTRANS), NRO +5,3 % (U32: 71,2 contro 67,7 MB) | nessuna regressione (U28, U32) | bassa | **CAND** → tenuta nella build cumulativa (U32, U33); la RISERVA senza LTO non è stata avviata: LTO e G5 non si separano |
| G6 | PGO (`BANJO_PGO`, U33): flavour `pgogen` / `pgo` di `build_switch.bat`, NRO P strumentata | compilatore | da misurare: sessione U33 (P), build U34 | — | 0 … −15 % (tipico −5/−10 %) [stima da sa2-nx ~15 %, base +9,2 % su SASRT, masseffect-nx 0] | una sessione di gioco per profilo; una build PGO+LTO (~1 h) | nessuno atteso (stesso codice, disposizione diversa) | nessuna | **CAND** → il profilo della sessione U33, la NRO nella U34 |
| D1 | Campionatore delle funzioni tenuto come dice il toml (`ApplyPresetLive`, U33) | diagnostica | U32 PROFILE: spento dal preset U25audio a ogni segmento, nessun campione | — | — | nessuno nel test principale (spento) | — | — | **C** → la PROFILE U33 ha i campioni |
| G3 | 146 copie native in più (U30) | main, worker | nessuna differenza dimostrabile (U30 +1,7 % nel rumore) | guard 0 differenze su 32,7 M chiamate | — | binario +1,3 MB | nessuno | bassa | **CAND** → mantenute (esatte, senza costo misurato) |
| G4 | Fusione `lvlx`/`lvrx`/`vor` nelle copie (U31) | codice generato | U31 B mai misurata (crash); NOSTAGE (U31 senza fase) +1,2 % contro la media A, dentro il 2,6 % tra i due A | 8,4 M caricamenti controllati, 0 differenze; guard 0 su 57 M | ciclo dei vertici di `8294E390` −15/−20 % per vertice | +rami di ritorno nelle copie | nessuno | bassa | **CAND** → mantenuta |
| G5 | Fusione senza il controllo dell'offset quando il registro vale 16 (U32) | codice generato | U32 B (con la LTO): **task worker −9,0 %** di CPU (46,8 contro 51,5 % di un core, −3,3 ms/frame), frame nel rumore | selftest 13 controlli; PC U32: 8,4 M caricamenti controllati, 0 diversi; guard 0 su 54,6 M | 12 dei 46 siti, tutti e 7 quelli di `8294E390`: nell'ELF della B niente `cbnz` né salti presi, ~34 istruzioni a vertice contro ~39 [codice] | nessuno | nessuno atteso | nessuna | **CAND** → in U32 B |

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
