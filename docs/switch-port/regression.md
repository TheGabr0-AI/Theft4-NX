# Regressione automatica (tools/regress)

Perché: in U23 il merge della port 202 dell'Ultimate Base ha portato `sasrt_renut_depth_restore` da true a false. GTA IV
ne ha bisogno (ridisegna come colore la profondità risolta): sulla console la scena era trasparente. I log PC lo
mostravano già (0 righe "EDRAM depth restore" contro 8-12 della build prima), ma nessuno li ha confrontati. Questi
strumenti fanno il confronto da soli. Solo libreria standard Python (D:\Python\python.exe, 3.11+ per tomllib) e il g++
di MSYS2 (D:\MSYS2\ucrt64\bin).

## Gli strumenti

| strumento | tipo | cosa controlla |
|---|---|---|
| `config_check.py` | C. config | default effettivi delle cvar (default C++ `REXCVAR_DEFINE_*`, o il valore di `ultimate/app/gta4_switch_defaults.toml` se lo imposta); chiavi richieste da GTA IV (`required_keys.toml`); chiavi dei toml (defaults, `gta4_switch.toml`, ultimo `out/uNN/variants/*.toml`, `--toml`) che esistono, di tipo giusto, nel `.range()`/`.allowed()`; preset (`bench_plan.h` kKeys = `PresetName()` kNames = enum `Preset`, stesso numero e ordine), opzioni del menu debug che sono cvar e con la scelta di default uguale al default effettivo; `t4_preset`/`t4_bench_plan` dei toml che nominano preset esistenti; confronto con `defaults_snapshot.json` |
| `renderer_log_check.py` | B. log renderer | firma di un `renut_*.log` (renderer, finestre di 10 s, prima finestra di gameplay, righe EDRAM depth restore e del suo stencil, hand-over profondità/colore dal gameplay, uam falliti, tipi di righe di errore, fps/draw) e confronto con un log buono secondo la tabella `RULES` |
| `pc_smoke.ps1` | B. log renderer | lancia `ultimate\app\out\pc\renut.exe` N secondi (default 120: intro e primo gameplay senza input) con le chiavi di `gta4_switch_defaults.toml` come `--chiave=valore` (il PC non legge quel toml: senza, gira coi default C++, cioè depth restore spento; esclusi i tasti solo-Switch come `renut_gpu_backend`; `-NoSwitchDefaults` per i default nudi), copia il log in `out\regress\pc-smoke\<nome>\`, catture PNG opzionali (`-CaptureEvery`), con `-Ref` lancia il controllo del log |
| `kernels/diff_bench.cpp` | A. nativi | ogni kernel di `gta4_audio_nx_kernels.h` (e `limiter::DivS` di `gta4_limiter_native.inc`) contro un riferimento nell'ordine PowerPC, su input casuali, limite (silenzio, -0, denormali, 1e30, NaN/Inf) e "di gioco" (sweep sinusoidale, rumore a -20 dBFS); max/media delle differenze, istogramma in passi a 16 bit, NaN/Inf, canary attorno ai buffer, tempi (PC x86 via simde, NON Switch) |
| `bench_compare.py` | D. benchmark | `t4_bench.csv` della console (dati SWITCH): per preset media/min/max, delta contro il preset base (default `CPU+audio`) e delta accoppiato con il segmento base dello stesso ciclo (l'fps cala nel corso di una sessione); `audio_pct < 99.9` = FAIL; `--ref` confronta con una run precedente |
| `run_all.py` | E. runner | compila ed esegue i test host (`test_audio_nx`, `test_bench_plan`, `test_fpcr_one_mode` con -std=c++23, `diff_bench`), `config_check check`, l'autotest dello scanner e delle regole dei log (U23 deve fallire), opzionalmente log e benchmark; scrive `out/regress/<data-ora>/report.md` e `report.json`; con `--since <rev>` elenca i file cambiati per sottosistema come "modifiche sospette" dei test falliti |
| `run_all.py` `natives_reproducible` (U26) | A. nativi | i tre `gta4_{biquad,reverb,limiter}_native.inc` (gitignorati, codice del gioco) contro ciò che `tools/ultimate/gen_*_native.py --out <tmp>` scrive oggi dalla copia di `app/generated/hot` (righe vuote a parte): una modifica fatta a mano in un `.inc` e assente dal generatore è un FAIL prima che una rigenerazione la cancelli. SKIP senza `app/generated/hot` |
| `bisect_host.py` | E. bisect | `git bisect` di un test host (o di `config_check`) in un worktree temporaneo `out/regress/bisect-wt`, mai nel working tree principale; stampa il primo commit cattivo e rimuove il worktree. Solo test che girano sul PC: log della console e benchmark non sono bisezionabili |

## Come e quando

- **Prima di ogni build Switch**: `D:\Python\python.exe tools\regress\run_all.py` (codice di uscita 0 = nessun FAIL).
  Opzioni: `--quick`, `--since <rev>`, `--only <test>`.
- **Dopo ogni merge dell'Ultimate Base**:
  `D:\Python\python.exe tools\regress\config_check.py diff --from <pre-merge> --to WORKTREE` (ogni default effettivo
  cambiato, aggiunto o tolto; `[REQUIRED KEY]` marca le chiavi di GTA IV; "masked" = default C++ cambiato ma coperto
  dal toml). Rivisti i cambi: `config_check.py snapshot --out tools\regress\defaults_snapshot.json`.
  `config_check.py check --rev <commit>` controlla un commit senza toccare il working tree.
- **Dopo ogni run sulla console**, contro l'ultima run buona:
  `renderer_log_check.py --ref <buono>\renut_001.log --new <nuovo>\renut_001.log` e
  `bench_compare.py <nuovo>\bench\t4_bench.csv --ref <buono>\bench\t4_bench.csv`
  (o tutto insieme: `run_all.py --log-pair REF NEW --bench NEW.csv --bench-ref OLD.csv`).
- **Dopo una build PC**: `powershell -ExecutionPolicy Bypass -File tools\regress\pc_smoke.ps1 -Ref out\u24\pc-restore-on\renut.log`.
- **Trovare il commit**: `bisect_host.py --test <nome> --good <rev> --bad <rev>` (`--dry-run` per il piano).

## Soglie

- Config: chiave richiesta diversa = FAIL; chiave toml sconosciuta, tipo errato, fuori range, preset inesistente,
  liste dei preset incoerenti = FAIL; default cambiato rispetto allo snapshot = WARN (FAIL se chiave richiesta).
- Log: depth restore assente dove il riferimento ne ha = FAIL (chiavi `sasrt_renut_depth_restore`,
  `gta4_renut_depth_restore_stencil_fast`); pass di stencil del restore sparito = FAIL; hand-over di profondità nel
  gameplay dove il riferimento ne ha 0 = FAIL (`banjo_deko3d_depth_handover`); uam falliti in più, tipi di errore
  nuovi, gameplay mai raggiunto = FAIL; hand-over colore nuovo, draw mediani -50 %, fps mediani -20 %, errori noti
  molto più frequenti, renderer diversi = WARN. Gameplay = prima finestra dopo quella di boot con >= 20.000 draw.
  Attenzione: le run buone U22/U24 hanno anche loro ~1 hand-over di profondità a frame in strada; il sintomo che
  distingue U23 è l'assenza delle righe di restore.
- Kernel (tabella in testa a `diff_bench.cpp`): esatti a bit (VoiceFilterRow<2|4>, RowSilent, Flush, U64ToDoubleBits,
  Resample contro il kernel U22, DivS), a valore (ShapeRow con salto del silenzio: solo il segno dello zero),
  a limite (McBiquad4 1e-5, ShapeOne 1e-6, Resample 2e-6, VoiceFilterRow Fast mezzo passo a 16 bit = 1.525e-5,
  RampPeak 1e-6). d = |kernel - rif| / max(1, |rif|). Righe che vanno in overflow apposta (1e30, FLT_MAX, Inf, NaN):
  differenze stampate (`ovf max`, `excus`), non valutate.
- Benchmark: `audio_pct < 99.9` in un segmento = FAIL; con `--ref`, fps -5 % o mixer +5 % ms a blocco = WARN.

## Aggiungere

- **Una chiave richiesta**: in `tools/regress/required_keys.toml` una tabella `[nome_cvar]` con `value` e `reason`.
- **Un kernel**: in `diff_bench.cpp` una funzione `Run<Nome>(Case, std::mt19937&, Diff&)` (riferimento contro kernel
  con `d.Add(kernel, rif)` o `d.AddBits`, buffer in `Guard`) e, se si vuole il tempo, `Bench<Nome>(Timing&)`; poi una
  riga in `kKernels` con contratto e limite, e una riga nella tabella dei contratti in testa al file.
- **Una regola dei log**: una riga in `RULES` di `renderer_log_check.py` (id, livello, condizione su firma ref/new,
  messaggio, sottosistema, chiavi implicate); un contatore nuovo va estratto in `signature()`.
- **Un test host**: una voce in `HOST_TESTS` di `run_all.py` (sottosistemi, sorgente, flag g++); diventa anche
  bisezionabile.

## Limiti noti

- Lo scanner delle cvar non legge i file generati (`ultimate/app/generated/`, chiavi di `BANJO_HOT_HOOK`): una chiave
  toml di quelle risulterebbe sconosciuta. Dei rami `#if` capisce solo quelli di piattaforma (Switch/Windows/Mac);
  13 default sono espressioni C++ e vengono confrontati come testo; alcune cvar sono definite due volte (es.
  `katamari_keys.cpp`) e vale la prima trovata (riportato come INFO).
- `run_all.py --since` usa `git diff --name-only`, che su questo working tree impiega alcuni minuti.
- I tempi di `diff_bench` sono del PC con l'emulazione NEON di simde: servono solo come tendenza tra due build.
