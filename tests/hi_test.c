/*
 * Highness - LV2 test harness
 *
 * Loads the plugin with the raw LV2 C API, exercises the DSP with a few
 * control/audio scenarios and checks the results against the expected
 * behaviour of the circuit (KAT TB Plush: 4n7/100k/22k/6k8/2k4, BC239,
 * ~33 dB small-signal peak into 1 MOhm, bass cut, asymmetric clipping).
 *
 * Usage: ./hi_test /path/to/highness.lv2/highness_dsp.so
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dlfcn.h>

#include "lv2host.h"

typedef struct _LV2_Descriptor LV2_Descriptor;
typedef void *LV2_Handle;

struct _LV2_Descriptor {
  const char *plugin_uri;
  LV2_Handle (*instantiate)(const LV2_Descriptor *, double, const char *,
                            const void *const *);
  void (*connect_port)(LV2_Handle, unsigned int, void *);
  void (*activate)(LV2_Handle);
  void (*run)(LV2_Handle, unsigned int);
  void (*deactivate)(LV2_Handle);
  void (*cleanup)(LV2_Handle);
  void *reserved;
};

/* DPF port layout: audio in, audio out, parameters, lv2:enabled */
enum { LEVEL, GUITAR, NCTRL };
#define P_IN      0
#define P_OUT     1
#define P_CTRL0   2
#define P_ENABLED 4

#define BLOCK 1024

static int failures = 0;
static const LV2_Descriptor *desc;
static float ctrl[NCTRL];
static float enabled = 1.0f;
static float in[BLOCK], out[BLOCK];

static void
check(int ok, const char *msg)
{
  printf("%s: %s\n", ok ? "PASS" : "FAIL", msg);
  if (!ok)
    ++failures;
}

static void
defaults(void)
{
  ctrl[LEVEL] = 1.0f;
  ctrl[GUITAR] = 10000.0f;
}

static LV2_Handle
open_plugin(double sr)
{
  LV2_Handle h = desc->instantiate(desc, sr, NULL,
                                   (const void *const *)host_get_features(BLOCK));
  if (!h)
    return NULL;
  for (int i = 0; i < NCTRL; ++i)
    desc->connect_port(h, P_CTRL0 + i, &ctrl[i]);
  enabled = 1.0f;
  desc->connect_port(h, P_ENABLED, &enabled);
  desc->connect_port(h, P_OUT, out);
  desc->connect_port(h, P_IN, in);
  desc->activate(h);
  return h;
}

static void
close_plugin(LV2_Handle h)
{
  desc->deactivate(h);
  desc->cleanup(h);
}

/* Render `total` samples of `sig` through `h` in fixed BLOCK chunks
   (pat == NULL) or in the repeating block-size pattern `pat`. A host may
   run in freewheeling/offline mode and pick any block size, so the output
   must not depend on the chunking. */
static void
render_blockpattern(LV2_Handle h, const float *sig, float *dst, int total,
                    const int *pat, int npat)
{
  int pos = 0, k = 0;
  while (pos < total) {
    int n = pat ? pat[k++ % npat] : BLOCK;
    if (n > total - pos)
      n = total - pos;
    memcpy(in, sig + pos, (size_t)n * sizeof(float));
    desc->run(h, (uint32_t)n);
    memcpy(dst + pos, out, (size_t)n * sizeof(float));
    pos += n;
  }
}

/* Run a sine of the given frequency and amplitude (V rms) for ~0.6 s,
   return the output rms over the last block; *finite reports NaN/Inf,
   *peak is the largest absolute sample. */
static double
sine_rms(LV2_Handle h, double sr, double freq, double amp, int *finite,
         double *peak)
{
  static long phase = 0;
  int nblocks = (int)(0.6 * sr / BLOCK) + 1;
  double acc = 0, mx = 0;
  *finite = 1;
  for (int b = 0; b < nblocks; ++b) {
    for (int i = 0; i < BLOCK; ++i, ++phase)
      in[i] = (float)(amp * sqrt(2.0) * sin(2.0 * M_PI * freq * phase / sr));
    desc->run(h, BLOCK);
    for (int i = 0; i < BLOCK; ++i) {
      if (!isfinite(out[i]))
        *finite = 0;
      if (fabs(out[i]) > mx)
        mx = fabs(out[i]);
    }
  }
  for (int i = 0; i < BLOCK; ++i)
    acc += (double)out[i] * out[i];
  if (peak)
    *peak = mx;
  return sqrt(acc / BLOCK);
}

static double
db(double x)
{
  return 20.0 * log10(x + 1e-30);
}

int
main(int argc, char **argv)
{
  if (argc < 2) {
    fprintf(stderr, "usage: %s plugin.so\n", argv[0]);
    return 1;
  }
  void *lib = dlopen(argv[1], RTLD_NOW);
  if (!lib) {
    fprintf(stderr, "cannot dlopen %s: %s\n", argv[1], dlerror());
    return 1;
  }
  const LV2_Descriptor *(*desc_fn)(unsigned int) =
    (const LV2_Descriptor * (*)(unsigned int)) dlsym(lib, "lv2_descriptor");
  desc = desc_fn ? desc_fn(0) : NULL;
  check(desc != NULL && desc->plugin_uri != NULL, "lv2_descriptor(0)");
  if (!desc)
    return 1;
  check(desc_fn(1) == NULL, "single plugin in the library");

  const double SR = 48000;
  int fin;
  double r, r1, r2, peak;

  defaults();
  LV2_Handle h = open_plugin(SR);
  check(h != NULL, "instantiate @48k");
  if (!h)
    return 1;

  /* --- startup: the circuit starts at its DC operating point --------- */
  {
    memset(in, 0, sizeof in);
    desc->run(h, BLOCK);
    double mx = 0;
    for (int i = 0; i < BLOCK; ++i)
      mx = fmax(mx, fabs(out[i]));
    check(mx < 1e-5, "startup: no thump (caps start at the bias)");
  }

  /* --- silence in -> silence out ------------------------------------- */
  r = sine_rms(h, SR, 440, 0.0, &fin, NULL);
  check(fin && r < 1e-6, "silent input gives silent output");

  /* --- small-signal gain, guitar 10k, LEVEL 1 ------------------------ */
  /* analytic reduced circuit: 25.9 dB at 1 kHz into 1 MOhm */
  defaults();
  r = sine_rms(h, SR, 1000, 0.001, &fin, NULL);
  printf("      gain 1 kHz (10k source) = %+.2f dB\n", db(r / 0.001));
  check(fin && db(r / 0.001) > 24.5 && db(r / 0.001) < 27.5,
        "1 kHz small-signal gain ~25.9 dB");

  /* --- bass cut: 100 Hz is far below the 1 kHz level ----------------- */
  {
    double g1 = sine_rms(h, SR, 1000, 0.001, &fin, NULL) / 0.001;
    double g2 = sine_rms(h, SR, 100, 0.001, &fin, NULL) / 0.001;
    printf("      100 Hz vs 1 kHz: %+.1f dB\n", db(g2 / g1));
    check(db(g2 / g1) < -15.0, "input network cuts the bass (100 Hz)");
  }

  /* --- treble peak: 3.4 kHz is above the 1 kHz level ----------------- */
  {
    double g1 = sine_rms(h, SR, 1000, 0.001, &fin, NULL) / 0.001;
    double g2 = sine_rms(h, SR, 3400, 0.001, &fin, NULL) / 0.001;
    printf("      3.4 kHz vs 1 kHz: %+.1f dB\n", db(g2 / g1));
    check(db(g2 / g1) > 2.0 && db(g2 / g1) < 9.0,
          "treble peak ~+3.4 dB over 1 kHz");
  }

  /* --- GUITAR: the source impedance changes the voicing -------------- */
  /* 50 Ohm vs 20 kOhm at 3.4 kHz: analytic -6.7 dB (input divider and
     highpass corner move with the source impedance). */
  {
    ctrl[GUITAR] = 50.0f;
    double g1 = sine_rms(h, SR, 3400, 0.001, &fin, NULL) / 0.001;
    ctrl[GUITAR] = 20000.0f;
    double g2 = sine_rms(h, SR, 3400, 0.001, &fin, NULL) / 0.001;
    printf("      GUITAR 50 vs 20k at 3.4 kHz: %+.1f dB\n", db(g2 / g1));
    check(fin && db(g2 / g1) < -4.5 && db(g2 / g1) > -9.0,
          "GUITAR source impedance moves the treble response");
    defaults();
  }

  /* --- single-ended compression and asymmetry ------------------------ */
  /* 0.2 V peak: gain falls ~3.7 dB and the negative (cutoff) half is
     clipped harder than the positive one (analytic |min|/max ~2.2). */
  {
    double g_small = sine_rms(h, SR, 1000, 0.001, &fin, NULL) / 0.001;

    /* measure the two half-cycles of the last period at 1 kHz */
    defaults();
    sine_rms(h, SR, 1000, 0.2, &fin, &peak);
    double g_big = sine_rms(h, SR, 1000, 0.2, &fin, NULL) / 0.2;
    printf("      gain 0.2 Vrms = %+.2f dB (small %.2f)\n",
           db(g_big), db(g_small));
    check(db(g_big) < db(g_small) - 3.0, "hot input compresses the stage");

    /* half-cycle asymmetry: run 30 ms and track min/max */
    long ph = 0;
    double mx = 0, mn = 0;
    for (int b = 0; b < 3; ++b) {
      for (int i = 0; i < BLOCK; ++i, ++ph)
        in[i] = (float)(0.2 * sqrt(2.0) * sin(2.0 * M_PI * 1000.0 * ph / SR));
      desc->run(h, BLOCK);
      for (int i = 0; i < BLOCK; ++i) {
        mx = fmax(mx, out[i]);
        mn = fmin(mn, out[i]);
      }
    }
    printf("      output max %+.2f  min %+.2f  ratio %.2f\n", mx, mn,
           fabs(mn) / (mx + 1e-9));
    check(mx > 1.0 && mn < -1.0 && fabs(mn) / mx > 1.5,
          "asymmetric clipping (cutoff side clips harder)");
    defaults();
  }

  /* --- LEVEL: mutes at 0, +6 dB at 2 --------------------------------- */
  ctrl[LEVEL] = 0.0f;
  r = sine_rms(h, SR, 1000, 0.05, &fin, NULL);
  check(fin && r < 1e-5, "LEVEL 0 mutes");
  ctrl[LEVEL] = 1.0f;
  r1 = sine_rms(h, SR, 1000, 0.001, &fin, NULL);
  ctrl[LEVEL] = 2.0f;
  r2 = sine_rms(h, SR, 1000, 0.001, &fin, NULL);
  printf("      LEVEL 2 vs 1: %+.1f dB\n", db(r2 / r1));
  check(fin && fabs(db(r2 / r1) - 6.0) < 0.5, "LEVEL 2 = +6 dB");
  defaults();

  /* --- bypass (lv2:enabled): click-free crossfade to exact dry -------- */
  {
    char msg[200];
    long ph = 0;
    double wetstep = 0, drystep = 0, fadestep = 0, maxdiff = 0, prev = 0;
    enabled = 1.0f;
    for (int b = 0; b < 48; ++b) {
      for (int i = 0; i < BLOCK; ++i, ++ph)
        in[i] = (float)(0.05 * sin(2.0 * M_PI * 220.0 * ph / SR));
      desc->run(h, BLOCK);
      for (int i = 1; i < BLOCK; ++i) {
        if (b == 47)
          wetstep = fmax(wetstep, fabs(out[i] - out[i - 1]));
        drystep = fmax(drystep, fabs(in[i] - in[i - 1]));
      }
      prev = out[BLOCK - 1];
    }
    enabled = 0.0f;
    for (int b = 0; b < 4; ++b) {
      for (int i = 0; i < BLOCK; ++i, ++ph)
        in[i] = (float)(0.05 * sin(2.0 * M_PI * 220.0 * ph / SR));
      desc->run(h, BLOCK);
      for (int i = 0; i < BLOCK; ++i) {
        if (b < 2)
          fadestep = fmax(fadestep, fabs(out[i] - prev));
        prev = out[i];
        if (b >= 2)
          maxdiff = fmax(maxdiff, fabs((double)out[i] - in[i]));
      }
    }
    snprintf(msg, sizeof msg,
             "bypass fade: max step %.5f (wet %.5f, dry %.5f): no click",
             fadestep, wetstep, drystep);
    check(fadestep <= 1.2 * fmax(wetstep, drystep), msg);
    check(maxdiff < 1e-6, "bypassed: output == input after the 10 ms fade");
    enabled = 1.0f;
    r = sine_rms(h, SR, 440, 0.05, &fin, NULL);
    check(fin && r > 0.05, "re-enabled: effect back");
  }
  defaults();

  /* --- long run with random control changes -------------------------- */
  int stable = 1;
  srand(1);
  for (int b = 0; b < 2048 && stable; ++b) {
    if (b % 16 == 0) {
      ctrl[LEVEL] = rand() % 201 / 100.0f;
      ctrl[GUITAR] = rand() % 20001;
    }
    for (int i = 0; i < BLOCK; ++i)
      in[i] = (rand() % 2001 / 1000.0f - 1.0f) * 0.8f;
    desc->run(h, BLOCK);
    for (int i = 0; i < BLOCK; ++i)
      if (!isfinite(out[i]) || fabsf(out[i]) > 20.0f)
        stable = 0;
  }
  check(stable, "2048 blocks noise + random controls: finite, bounded");
  close_plugin(h);

  /* --- other sample rates -------------------------------------------- */
  const double rates[] = { 44100, 88200, 96000, 192000 };
  for (int i = 0; i < 4; ++i) {
    char msg[120];
    defaults();
    LV2_Handle h2 = open_plugin(rates[i]);
    r = h2 ? sine_rms(h2, rates[i], 1000, 0.001, &fin, NULL) : -1;
    snprintf(msg, sizeof msg, "@%.0f Hz: finite, ~25.9 dB at 1 kHz (%.2f dB)",
             rates[i], h2 ? db(r / 0.001) : -99.0);
    check(h2 && fin && db(r / 0.001) > 24.0 && db(r / 0.001) < 28.0, msg);
    if (h2)
      close_plugin(h2);
  }

  /* ---- freewheeling: block size must not change the output ----------- */
  {
    static float sig[4096], fixed[4096], patched[4096];
    const int pat[] = { 1, 3, 7, 33, 2, BLOCK - 1, 5, BLOCK / 2 };
    char msg[160];
    for (int i = 0; i < 4096; ++i)
      sig[i] = (i == 0) ? 0.5f : (i == 700) ? -0.25f : 0.0f;
    defaults();
    LV2_Handle ha = open_plugin(48000.0);
    render_blockpattern(ha, sig, fixed, 4096, NULL, 0);
    close_plugin(ha);
    defaults();
    LV2_Handle hb = open_plugin(48000.0);
    render_blockpattern(hb, sig, patched, 4096, pat,
                        (int)(sizeof pat / sizeof pat[0]));
    close_plugin(hb);
    double maxdiff = 0.0;
    for (int i = 0; i < 4096; ++i) {
      double d = fabs(fixed[i] - patched[i]);
      if (d > maxdiff)
        maxdiff = d;
    }
    snprintf(msg, sizeof msg,
             "block size 1..%d does not change the output (maxdiff %.1e)",
             BLOCK, maxdiff);
    check(ha && hb && maxdiff < 1e-6, msg);
  }

  dlclose(lib);
  printf("\n%s (%d failure%s)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
