// Theft4-NX U26: dsp_probe, phase 1-4 of the "audio on the ADSP" track (docs/switch-port/22-u21-report.md, section 11).
//
// A standalone NRO, separate from the game: it never touches Theft4's files or settings. It asks the system audio
// renderer (audren, whose command lists the ADSP executes) to do the work GTA IV's XAudio mixer does on a CPU core today
// for the parts audren offers to homebrew through libnx's audrv: per-voice resampling (32 kHz sources played at 48 kHz,
// a different pitch each), one biquad per voice, a gain into a submix and the submixes into the stereo final mix.
// For each tier of N voices (GTA IV's street mixes ~77 resampled voices a 5 ms block and ~27 filtered ones) it runs
// 10 s and logs:
//   - the host CPU time of audrvUpdate (all the CPU the DSP path costs this process; audren's own thread runs in the
//     system's audio process, not on the game's cores),
//   - the voices the renderer dropped (audren drops voices when the DSP runs out of its time budget: the capacity),
//   - the samples each voice played against 10 s x 32,000 x its pitch (that the DSP really rendered them),
//   - the same work done by a plain C reference on this CPU core (linear resampler, biquad, two gains), per 5 ms frame:
//     what the DSP saves.
// Log: sdmc:/switch/theft4-dsp-probe/dsp_probe.log. The tone is quiet (each voice at 0.5/N). + quits.
#include <inttypes.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include <switch.h>

#define MAX_VOICES 256
// U27: no submixes. U26 console: "FAIL: audrvCreate 0x00001759" (LibnxError_BadInput): libnx's audrvCreate refuses
// num_final_mix_channels < config->num_mix_buffers, so with audrv the final mix takes every mix buffer and
// audrvMixAdd has none left. The voices go straight into the final mix; submixes need audren without audrv.
#define SUBMIXES 0
#define SRC_RATE 32000
#define OUT_RATE 48000
#define FRAME 240  // output samples per 5 ms audren frame at 48 kHz
#define TIER_S 10

static const int kTiers[] = {16, 32, 64, 96, 128, 192, 256};

static FILE *g_log;
static void Log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void Log(const char *fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  printf("%s\n", buf);
  if (g_log) {
    fprintf(g_log, "%s\n", buf);
    fflush(g_log);
  }
  consoleUpdate(NULL);
}

static inline double TicksToUs(u64 t) { return (double)t * 1e6 / (double)armGetSystemTickFreq(); }

// A peaking EQ (+3 dB at 1 kHz, Q 1): poles and zeros both inside the unit circle, so it stays stable whichever way
// round audrv takes the numerator and the denominator.
typedef struct { float b0, b1, b2, a1, a2; } Biquad;
static Biquad PeakingEq(void) {
  const double A = pow(10.0, 3.0 / 40.0), w = 2.0 * M_PI * 1000.0 / OUT_RATE, alpha = sin(w) / 2.0;
  const double a0 = 1.0 + alpha / A;
  Biquad q = {(float)((1.0 + alpha * A) / a0), (float)(-2.0 * cos(w) / a0), (float)((1.0 - alpha * A) / a0),
              (float)(-2.0 * cos(w) / a0), (float)((1.0 - alpha / A) / a0)};
  return q;
}

// The CPU reference: what one voice costs a mixer that does it itself, for one 5 ms frame.
typedef struct { double pos; float z1, z2, x1, x2; } RefVoice;
static void RefFrame(const s16 *src, int src_len, RefVoice *v, float step, const Biquad *q, float gl, float gr,
                     float *out) {
  double pos = v->pos;
  float x1 = v->x1, x2 = v->x2, y1 = v->z1, y2 = v->z2;
  for (int i = 0; i < FRAME; ++i) {
    const int k = (int)pos;
    const float f = (float)(pos - k);
    const float s0 = src[k % src_len], s1 = src[(k + 1) % src_len];
    const float x = (s0 + (s1 - s0) * f) * (1.0f / 32768.0f);
    const float y = q->b0 * x + q->b1 * x1 + q->b2 * x2 - q->a1 * y1 - q->a2 * y2;
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    out[2 * i] += y * gl;
    out[2 * i + 1] += y * gr;
    pos += step;
    if (pos >= src_len) pos -= src_len;
  }
  v->pos = pos; v->x1 = x1; v->x2 = x2; v->z1 = y1; v->z2 = y2;
}

int main(void) {
  consoleInit(NULL);
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  PadState pad;
  padInitializeDefault(&pad);
  mkdir("sdmc:/switch/theft4-dsp-probe", 0777);
  g_log = fopen("sdmc:/switch/theft4-dsp-probe/dsp_probe.log", "w");
  Log("Theft4-NX dsp_probe (U26): audren voices on the ADSP against a CPU reference; %d s a tier", TIER_S);

  // One second of a 32 kHz sine, shared by every voice (each its own pitch), looped.
  const int src_len = SRC_RATE;
  const size_t pool_size = ((size_t)src_len * sizeof(s16) + 0xFFF) & ~(size_t)0xFFF;
  s16 *pool = memalign(0x1000, pool_size);
  if (!pool) { Log("FAIL: no memory for the pool"); goto end; }
  memset(pool, 0, pool_size);
  for (int i = 0; i < src_len; ++i) pool[i] = (s16)(12000.0 * sin(2.0 * M_PI * 220.0 * i / SRC_RATE));
  armDCacheFlush(pool, pool_size);

  static const AudioRendererConfig cfg = {
      .output_rate = AudioRendererOutputRate_48kHz,
      .num_voices = MAX_VOICES,
      .num_effects = 0,
      .num_sinks = 1,
      .num_mix_objs = 1 + SUBMIXES,
      .num_mix_buffers = 2 + 2 * SUBMIXES,
  };
  Result rc = audrenInitialize(&cfg);
  if (R_FAILED(rc)) { Log("FAIL: audrenInitialize 0x%08" PRIx32, rc); goto end; }
  AudioDriver drv;
  rc = audrvCreate(&drv, &cfg, 2);
  if (R_FAILED(rc)) { Log("FAIL: audrvCreate 0x%08" PRIx32, rc); audrenExit(); goto end; }
  const int mp = audrvMemPoolAdd(&drv, pool, pool_size);
  audrvMemPoolAttach(&drv, mp);
  static const u8 sink_ch[] = {0, 1};
  audrvDeviceSinkAdd(&drv, AUDREN_DEFAULT_DEVICE_NAME, 2, sink_ch);
  rc = audrvUpdate(&drv);
  if (R_SUCCEEDED(rc)) rc = audrenStartAudioRenderer();
  if (R_FAILED(rc)) { Log("FAIL: start 0x%08" PRIx32, rc); goto close; }
  Log("phase 1 (access): audren started, %d voices, %d submixes, %d mix buffers, 48 kHz, 5 ms frames", MAX_VOICES,
      SUBMIXES, cfg.num_mix_buffers);

  const Biquad q = PeakingEq();
  static AudioDriverWaveBuf wb[MAX_VOICES];
  static float pitch[MAX_VOICES];
  static RefVoice ref[MAX_VOICES];
  static float ref_out[2 * FRAME];
  bool quit = false;
  for (size_t t = 0; t < sizeof(kTiers) / sizeof(kTiers[0]) && !quit; ++t) {
    const int n = kTiers[t];
    const float vol = 0.5f / (float)n;
    for (int v = 0; v < n; ++v) {
      pitch[v] = 0.75f + 0.5f * (float)v / (float)MAX_VOICES;  // 0.75-1.25: every voice resampled, none alike
      memset(&wb[v], 0, sizeof(wb[v]));
      wb[v].data_raw = pool;
      wb[v].size = pool_size;
      wb[v].start_sample_offset = 0;
      wb[v].end_sample_offset = src_len;
      wb[v].is_looping = true;
      audrvVoiceInit(&drv, v, 1, PcmFormat_Int16, SRC_RATE);
      audrvVoiceSetDestinationMix(&drv, v, AUDREN_FINAL_MIX_ID);
      audrvVoiceSetMixFactor(&drv, v, (v & 1) ? 0.3f : 0.7f, 0, 0);
      audrvVoiceSetMixFactor(&drv, v, (v & 1) ? 0.7f : 0.3f, 0, 1);
      audrvVoiceSetVolume(&drv, v, vol);
      audrvVoiceSetPitch(&drv, v, pitch[v]);
      audrvVoiceSetBiquadFilter(&drv, v, 0, 1.0f, q.a1, q.a2, q.b0, q.b1, q.b2);
      audrvVoiceAddWaveBuf(&drv, v, &wb[v]);
      audrvVoiceStart(&drv, v);
    }
    // Phase 2-3: the DSP renders; audrvUpdate once per 5 ms frame, as a game's audio thread would.
    u64 upd_ticks = 0, upd_max = 0, calls = 0, fails = 0;
    const u64 start = armGetSystemTick(), freq = armGetSystemTickFreq();
    while (armGetSystemTick() - start < (u64)TIER_S * freq) {
      const u64 a = armGetSystemTick();
      if (R_FAILED(audrvUpdate(&drv))) ++fails;
      const u64 d = armGetSystemTick() - a;
      upd_ticks += d;
      if (d > upd_max) upd_max = d;
      ++calls;
      audrenWaitFrame();
      padUpdate(&pad);
      if (padGetButtonsDown(&pad) & HidNpadButton_Plus) { quit = true; break; }
    }
    const double secs = (double)(armGetSystemTick() - start) / (double)freq;
    u64 drops = 0, played = 0, expected = 0;
    int short_voices = 0;
    for (int v = 0; v < n; ++v) {
      drops += audrvVoiceGetVoiceDropsCount(&drv, v);
      const u64 p = audrvVoiceGetPlayedSampleCount(&drv, v), e = (u64)(secs * SRC_RATE * pitch[v]);
      played += p;
      expected += e;
      if (p + SRC_RATE / 10 < e) ++short_voices;  // more than 0.1 s behind
    }
    for (int v = 0; v < n; ++v) audrvVoiceStop(&drv, v);
    audrvUpdate(&drv);
    // Phase 4: the same work on this core.
    memset(ref, 0, sizeof(ref));
    const int frames = 400;  // 2 s of audio
    const u64 r0 = armGetSystemTick();
    for (int f = 0; f < frames; ++f) {
      memset(ref_out, 0, sizeof(ref_out));
      for (int v = 0; v < n; ++v)
        RefFrame(pool, src_len, &ref[v], pitch[v] * (float)SRC_RATE / (float)OUT_RATE, &q, (v & 1) ? 0.3f : 0.7f,
                 (v & 1) ? 0.7f : 0.3f, ref_out);
    }
    const double ref_us = TicksToUs(armGetSystemTick() - r0) / frames;
    const double upd_us = calls ? TicksToUs(upd_ticks) / (double)calls : 0.0;
    // U28: the console's U27 run: at 192 and 256 voices 1001 updates in 10 s and half the samples, 0 drops: the ADSP took
    // two 5 ms frames for each (audrenWaitFrame waited 10 ms), heard as a buzz. 'dropped' alone does not show it.
    const double realtime = (double)calls / (secs * 200.0);
    Log("tier %3d voices: %.1f s, %" PRIu64 " updates (%" PRIu64 " failed); audrvUpdate %.1f us mean, %.1f max "
        "(%.2f %% of a core at one a 5 ms frame); DSP dropped %" PRIu64 " voice-frames; played %.4f of the expected "
        "samples, %d voices > 0.1 s short | CPU reference %.1f us a frame (%.2f %% of a core) -> saved %.2f %% of a core"
        " | %s (frames at %.2f of real time)",
        n, secs, calls, fails, upd_us, TicksToUs(upd_max), upd_us / 50.0, drops,
        expected ? (double)played / (double)expected : 0.0, short_voices, ref_us, ref_us / 50.0,
        (ref_us - upd_us) / 50.0, realtime < 0.95 ? "OVER the DSP's 5 ms budget: the saving does not count" : "in time",
        realtime);
  }
  Log("done%s. The verdict per tier: the DSP did the work if 'dropped' is 0, 'played' ~1.0000 and the tier is in time.",
      quit ? " (stopped by +)" : "");
close:
  audrvClose(&drv);
  audrenExit();
end:
  Log("press + to quit");
  while (appletMainLoop()) {
    padUpdate(&pad);
    if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
    consoleUpdate(NULL);
  }
  if (g_log) fclose(g_log);
  free(pool);
  consoleExit(NULL);
  return 0;
}
