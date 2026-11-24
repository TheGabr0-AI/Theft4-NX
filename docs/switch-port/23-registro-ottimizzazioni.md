# Registro delle ottimizzazioni (Theft4-NX, GTA IV su Switch Erista)

Memoria tecnica del progetto, creata in U31 (2026-11-24): una riga per intervento, con quello che si sa davvero di
lui. Ogni ciclo parte da qui. I dettagli restano dove sono già (doc 19 = matrice per ciclo, doc 20 = migrazione e run
U13-U19, doc 22 = rapporti U21-U31): questa pagina rimanda, non ripete.

## Regola permanente (U31)

1. Una modifica che riduce davvero la CPU o il frame time, senza regressioni, **resta**, anche se il guadagno è piccolo.
2. Una funzione nativa equivalente all'originale e meno costosa **resta**, anche per un risparmio piccolo.
3. Un guadagno sotto la precisione della misura **non è dimostrato**: la modifica resta come *candidata* e si cerca una
   misura migliore (più avvii, un contatore dedicato, un profilo per funzione).
4. Si valuta il netto: una funzione più veloce che peggiora un altro thread si giudica sul frame, non sulla funzione.
5. Beneficio incerto o dipendente dalla configurazione: chiave di ritorno documentata.
6. Si toglie solo ciò che è inutile, ridondante, controproducente, incompatibile o rischioso senza motivo; mai per
   semplificare il codice.
7. Le soglie di accettazione (per esempio −3 % ms/frame) valgono per la **build complessiva** e per le regressioni
   (p95, p99, audio, stabilità, immagine), non per ogni singolo intervento.

Precisione della misura sulla console [SW]: tra due avvii della stessa NRO nella stessa sessione, ±1-2 % di ms/frame
(U30: 67,94 contro 69,32 ms); i draw per frame cambiano del 5-10 % tra avvii (3.027-3.439) e spostano con sé i tempi
del render. Sotto il 2 % un confronto tra NRO diverse non è dimostrato con 2 avvii.

Classi: **PV** positivo e verificato sulla Switch · **PN** positivo ma non ancora misurato sulla Switch (o sotto la
precisione) · **N** neutro · **I** inconcludente · **NEG** negativo · **INC** incompatibile · **C** correzione (non è
una questione di velocità).

## Registro

| Modifica | Componente | Guadagno misurato | Guadagno stimato | Costo introdotto | Correttezza | Classe e decisione |
|---|---|---:|---:|---|---|---|
| Layout dei thread `t4_core_*` (leggeri sul core 3, 4 core) | thread | [SW U20-U22] strada 9,8 → 12,1 fps (scene libere) | — | core 3 all'80 % | invariata | **PV**, default da U22 |
| Nativi audio esatti: riverbero `828C6740`, limiter `828C5A58`, filtro `828C2D28` | mixer | [SW U18 MAX-A] mixer 5,12 → 4,37 ms/blocco, consegna 100 % | — | codice da mantenere | guard 0 differenze | **PV**, tenuti |
| Nativi audio U22 (route mute, multicanale NEON, shaper, resampler, riverbero fermo) | mixer | [SW U22-U23] mixer 4,43 → 3,38 ms/blocco, 83 → 63 % di un core | — | non bit-esatti dove indicato (via libera di Chansey) | test host; ascolto | **PV**, default da U23 |
| Filtro voce a pipeline NEON | mixer | [SW U23] dentro il −20 % del mixer | 11-27 % di un core | — | bit-esatto (test host) | **PV**, tenuto |
| Priorità XAudio 0x2D | mixer | [SW U11] consegna stabile | — | — | — | **PV**, tenuta |
| Clamp 7e3 tranne le luci additive | renderer | — | — | — | vetri giusti, nessun disco della lampada (U19) | **C**, tenuto; sospettato per il flickering (§ sotto) |
| Barriera delle texture lette dai vertex shader | renderer | — | — | barriere in più | ipotesi per le luci che lampeggiano | **C/I**, tenuta |
| `census::On()` in linea | render | — | ~1 % del core 1 | nessuno | stessa semantica | **PN**, tenuto |
| `banjo_renut_stream_redeem = false` | render | — | ~0,8 ms/frame del render | — | regola della base | **PN**, tenuto |
| Porte della base 142-235 (render, CAS, cache per sito, ecc.) | vari | [SW] nessuna regressione misurata | caso per caso (doc 19 §8-§14) | — | guard 0 differenze | **PN**, tenute |
| Priorità dei worker a 0x3A (U27) | thread | [SW U27] +0,81 ms/frame, p95 +2,31 | — | attese di un core | — | **NEG**, respinta (default −1); non riproporre |
| Mixer sul core 3 (U17 C1/C2) | audio | [SW U17] fps +16 % ma audio perso | — | consegna audio | — | **INC** con l'audio al 100 %, respinta; non riproporre |
| LTO di tutto il programma | compilatore | [SW U28] −3,4 % contro un solo avvio A valido | — | build lunga, 1 job | invariata | **I** → candidata (sotto la precisione con un avvio); da rimisurare con A/B/A |
| Dieta dei registri (`elide_lr_stores`, `non_argument_as_local`) | codice generato | [SW U29] **−4,9 %** ms/frame; main 38,9 → 36,9 ms | −4 … −7 % | 128 funzioni in ctx | audit e verifiche statiche | **PV**, default da U30 |
| 146 copie native in più (U30) | main, worker | [SW U30] nessuna differenza dimostrabile (+1,7 % ms/frame, dentro il rumore; worker −5 % di un core, render invariato per draw) | — | binario +1,3 MB | guard 0 differenze su 32,7 M chiamate | **I** → candidate, tenute (esatte, senza costo misurato) |
| Port 250: copy-run barriers spente | renderer | [SW U29 F1] nessuna differenza | — | — | Blur: meno ghosting | **N**, default della base |
| Port 251-254: fase dei comandi sul core 3 | render | [SW U30] **non è mai partita** (system core −1) | ~7,7 ms/frame fuori dal core 1 | core 3 +11 % | da provare | **PN**, attivata in U31 |
| `banjo_deko3d_kick_submit` spento (port 251-254) | render | [SW U30] kickoff 73 → 29 al secondo, 4,2 → 1,5 ms/s di libnx | — | — | — | **PN**, tenuto |
| Salto delle resolve invariate | renderer | [SW U28-U29] 0 salti: non fa niente in GTA IV | — | — | — | **N**, lasciato (default della base); escluso dal flickering |
| Depth hand-over | renderer | [SW U30] FLICKER: visivo non conclusivo, ms/frame uguale | — | — | — | **I**, tenuto |
| Cache dei frame XMA senza terminate | audio | — | — | un avviso nel log | il crash U29 non chiude più il gioco | **C**, default da U30 |
| Fusione `lvlx`/`lvrx`/`vor` nelle copie (U31) | codice generato | — | ciclo dei vertici di `8294E390` (28,7 % dei worker) −15/−20 % per vertice (ELF: percorso veloce fuori linea); da 0 a −1,5 ms/frame di CPU dei worker | +rami di ritorno nelle copie; layout da migliorare (U32) | PC: 8,4 M caricamenti controllati, 0 differenze (`theft4_merged_loads_verify`); guard 0 su 57 M | **PN**, nuova in U31 |

## Cronologia delle decisioni

- U18-U23: l'audio passa da limite a non-limite con i nativi; il mixer resta su 0-2 (C1/C2 respinte per l'audio).
- U20-U22: il layout dei thread diventa default.
- U27: le priorità dei worker respinte (misura negativa).
- U28: LTO non adottata per la soglia −5 % su un avvio. **U31: riclassificata candidata** secondo la regola 3.
- U29-U30: la dieta dei registri misurata e adottata.
- U30: copie e port in prova. U31 (questa lettura): la fase dei comandi non era attiva; le copie sono esatte e
  neutre nella misura, quindi restano (regole 2-3).
