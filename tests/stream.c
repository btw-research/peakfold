#include "peakfold.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t rng = 1557397236u;
static size_t checks = 0, comparisons = 0;
static uint32_t step(void) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng;
}
static void check(int ok, const char *why) {
  checks++;
  if (!ok) {
    fprintf(stderr, "%s, check %zu\n", why, checks);
    exit(1);
  }
}

/* Independent indexing. i is an absolute position in the original channel.
 * Use the same optional rate and the same coefficients. No circular buffers,
 * SIMD, shortcut, copy of the prefix, or reference to a prior update. */
static double brute(const pf_plan *p, const float *x, size_t pos, size_t n,
                    unsigned stride) {
  double value = 0;
  for (size_t i = pos; i < pos + n; i++) {
    double a = fabs(x[i * stride]);
    if (a > value)
      value = a;
    if (p->factor == 1)
      continue;
    unsigned d = 24 / p->factor;
    if (i >= d) {
      a = fabs(x[(i - d) * stride]);
      if (a > value)
        value = a;
    }
    for (unsigned k = 1; k < p->factor; k++) {
      double z = 0;
      for (unsigned r = 0; r < 2 * d && r <= i; r++)
        z += (double)x[(i - r) * stride] * p->h[k - 1][r];
      a = fabs((double)(float)z);
      if (a > value)
        value = a;
    }
  }
  return value;
}

static void exercise(const float *pcm, size_t frames, unsigned channels,
                     unsigned rate, size_t fixed) {
  pf_plan p;
  pf_init(&p, rate);
  if (rate < 192000)
    check(p.screened, "unexpected coefficient drift");
  for (unsigned c = 0; c < channels; c++) {
    const float *x = pcm + c;
    pf_channel st;
    pf_reset(&st);
    pf_scan scan = {0};
    double life = 0;
    for (size_t pos = 0; pos < frames;) {
      size_t n = fixed ? fixed : (step() % 1311 + 1);
      if (n > frames - pos)
        n = frames - pos;
      double ref = brute(&p, x, pos, n, channels);
      if (ref > life)
        life = ref;
      check(pf_push(&p, &st, x + pos * channels, n, channels) == ref, "call");
      check(st.last == ref && st.peak == life, "public state");
      check(pf_accumulate(&p, &scan, x + pos * channels, n, channels) == life,
            "whole recording");
      pos += n;
      comparisons += n;
      if ((step() & 3) == 0) {
        check(pf_push(&p, &st, NULL, 0, channels) == 0 && st.peak == life,
              "empty");
        check(pf_accumulate(&p, &scan, NULL, 0, channels) == life,
              "empty scan");
      }
    }
    pf_reset(&st);
    check(pf_push(&p, &st, x, frames, channels) == life, "fresh");
    check(pf_push(&p, &st, NULL, 0, channels) == 0 && st.peak == life,
          "empty last call");
    if (p.factor > 1) {
      p.h[0][0] += 0.1;
      p.screened = pf_matches(&p);
      check(!p.screened, "drift guard");
      pf_reset(&st);
      check(pf_push(&p, &st, x, frames, channels) ==
                brute(&p, x, 0, frames, channels),
            "fallback");
      pf_init(&p, rate);
    }
  }
}

enum { LENGTH = 10013, MAX_CHANNELS = 11 };
static float pcm[LENGTH * MAX_CHANNELS];
static void signals(unsigned ch, int kind) {
  float last = 0;
  for (int i = 0; i < LENGTH * (int)ch; i++) {
    float r = (float)((int)(step() % 200001) - 100000) * 1e-5f;
    float f = 0;
    switch (kind) {
    case 0:
      f = 0;
      break;
    case 1:
      f = step() % 19 == 0 ? r : 0;
      break;
    case 2:
      f = i % 2 ? 1.0f : -1.0f;
      break;
    case 3:
      f = ldexpf(r, (int)(step() % 151) - 146);
      break;
    case 4:
      f = (float)(sin(i * .08321) * (.8 + .2 * cos(i * .064)));
      break;
    case 5:
      f = last * .985f + r * .015f;
      break;
    case 6:
      f = r * 1e-21f;
      break;
    case 7:
      f = r * 1e-18f;
      break;
    case 8:
      f = i < 850 ? 16 * r : 1e-6f * r;
      break;
    case 9:
      f = i == 4095 ? 1.0f : (i == 4096 ? -1.0f : 0.0f);
      break;
    case 10:
      f = (float)((i % 71) - 35) / 35;
      break;
    case 11:
      f = r * FLT_MIN;
      break;
    default:
      f = r;
    }
    pcm[i] = f;
    last = f;
  }
}
static void subnormal_boundary(void) {
  pf_plan plan;
  pf_channel state;
  pf_scan scan = {0};
  float data[1036] = {0};
  const float q = 0x1p-149f;
  data[1022] = data[1023] = 2 * q;
  const size_t count[] = {1024, 0, 10, 1, 1};
  const unsigned block[] = {2, 0, 1, 3, 2};
  const unsigned running[] = {2, 2, 2, 3, 3};
  pf_init(&plan, 96000);
  pf_reset(&state);
  size_t pos = 0;
  for (size_t i = 0; i < 5; ++i) {
    check(pf_push(&plan, &state, data + pos, count[i], 1) == q * block[i],
          "subnormal block peak");
    check(state.peak == q * running[i], "subnormal running peak");
    check(pf_accumulate(&plan, &scan, data + pos, count[i], 1) == q * running[i],
          "subnormal scan peak");
    pos += count[i];
  }
  pf_reset(&state);
  check(pf_push(&plan, &state, data, pos, 1) == 3 * q, "subnormal single call");
}

/* Near underflow the rounded output can exceed 1.865 times the input.
 * The guards must leave nonzero groups below the amplitude cutoff alone. */
static void tiny_amplitude(void) {
  const float q = 0x1p-149f;
  const float x[] = {-q, q, -q, q, -q, q,
                     q, -q, q, -q, q, -q};
  const size_t n = sizeof(x) / sizeof(x[0]);
  check(n == 12, "tiny sample count");
  pf_plan p;
  pf_init(&p, 48000);
  const double ref = brute(&p, x, 0, n, 1);
  check(ref == 2 * q && ref > 1.865 * q, "rounded tiny peak");
  pf_scan scan = {0};
  check(pf_accumulate(&p, &scan, x, n, 1) == ref, "tiny peak");
  /* Start with a previous winner so the single-tile shortcut is eligible. */
  float history[PF_HISTORY] = {0};
  pf_work work = {0};
  check(pf_run(&p, history, x, n, 1, ref, 1, PF_MODE, PF_TILE, &work, NULL) == ref,
        "tiny peak with prior maximum");
  check(work.frames == 12 && !work.envelope && !work.chord, "tiny fallback");
}

int main(void) {
  tiny_amplitude();
  subnormal_boundary();
  const unsigned rates[] = {8000,   44100,  48000,  95999, 96000,
                            176400, 191999, 192000, 384000};
  const size_t chunks[] = {1,  2,  3,  7,  8,  11,   12,   15,   16,   17,   23,
                           24, 25, 63, 64, 65, 1023, 1024, 1025, 4800, 10013};
  for (unsigned k = 0; k < sizeof(rates) / sizeof(*rates); ++k) {
    for (int kind = 0; kind < 13; kind++) {
      unsigned ch = 1 + (step() % MAX_CHANNELS);
      signals(ch, kind);
      exercise(pcm, LENGTH, ch, rates[k], 0);
    }
  }
  signals(2, 12);
  for (size_t j = 0; j < sizeof(chunks) / sizeof(*chunks); j++) {
    exercise(pcm, 2050, 2, 48000, chunks[j]);
    exercise(pcm, 2050, 2, 96000, chunks[j]);
  }
  /* A unit pulse at the end of the preceding call must still be visible. */
  float pulse[64] = {1};
  for (unsigned rate = 48000; rate <= 96000; rate *= 2) {
    pf_plan p;
    pf_channel s;
    pf_init(&p, rate);
    pf_reset(&s);
    check(pf_push(&p, &s, pulse, 1, 1) == 1, "pulse");
    check(pf_push(&p, &s, pulse + 1, 16, 1) == 1, "delayed pulse");
    check(pf_push(&p, &s, pulse + 1, 47, 1) == brute(&p, pulse, 17, 47, 1),
          "pulse tail");
  }
  printf("Checks %zu, channel samples %zu, vector lanes %d, mode %d\n", checks,
         comparisons, PF_NF, PF_MODE);
  return 0;
}
