/* Peakfold. Stream the 49-tap true peak of interleaved audio.
 * Build without fast-math or contraction. One plan per rate, one state per
 * channel. See README.md for the supported arithmetic and filter convention.
 */
#ifndef OAK_PEAKFOLD_H
#define OAK_PEAKFOLD_H

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __FAST_MATH__
#error "Build Peakfold with strict floating point"
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum { PF_HISTORY = 23, PF_SPAN = 1024 };
typedef struct {
  double h[3][24];
  unsigned factor;
  int screened;
} pf_plan;
typedef struct {
  float delay[PF_HISTORY];
  double last, peak;
} pf_channel;

/* A different math library can perturb the generated coefficients.
 * Disable shortcuts if a coefficient lies too far from the certified bank. */
static inline int pf_matches(const pf_plan *p) {
  static const int64_t reference[60] = {
      -184104399LL,    5383190395LL,    -20369558943LL,  50868964268LL,
      -113751873157LL, 317410706198LL,  985673857103LL,  -177525528159LL,
      76040541572LL,   -33103819334LL,  11390890953LL,   -1794101890LL,
      -1084133094LL,   11389817391LL,   -37057504087LL,  88113662717LL,
      -199154161889LL, 688045378156LL,  688045378156LL,  -199154161889LL,
      88113662717LL,   -37057504087LL,  11389817391LL,   -1084133094LL,
      -1794101890LL,   11390890953LL,   -33103819334LL,  76040541572LL,
      -177525528159LL, 985673857103LL,  317410706198LL,  -113751873157LL,
      50868964268LL,   -20369558943LL,  5383190395LL,    -184104399LL,
      -130181469LL,    1268621613LL,    -3806490432LL,   8054576236LL,
      -14403453258LL,  23407935134LL,   -35969789586LL,  53768782591LL,
      -80434720882LL,  125529504795LL,  -224443262774LL, 696976668396LL,
      696976668396LL,  -224443262774LL, 125529504795LL,  -80434720882LL,
      53768782591LL,   -35969789586LL,  23407935134LL,   -14403453258LL,
      8054576236LL,    -3806490432LL,   1268621613LL,    -130181469LL};
  if (p->factor != 4 && p->factor != 2)
    return 0;
  size_t i = p->factor == 4 ? 0 : 36;
  for (unsigned f = 1; f < p->factor; f++) {
    for (unsigned j = 0; j < 48 / p->factor; j++) {
      double ideal = (double)reference[i++] / 1099511627776.0;
      if (!(fabs(p->h[f - 1][j] - ideal) <= 1.0 / 1099511627776.0))
        return 0;
    }
  }
  return 1;
}

static inline void pf_init(pf_plan *p, unsigned long rate) {
  memset(p, 0, sizeof(*p));
  p->factor = rate < 96000 ? 4 : (rate < 192000 ? 2 : 1);
  const double pi = 3.14159265358979323846;
  for (unsigned k = 1; k < p->factor; ++k) {
    for (unsigned j = k; j < 48; j += p->factor) {
      double t = (j - 24.0) * pi / p->factor;
      p->h[k - 1][j / p->factor] =
          (sin(t) / t) * (0.5 * (1.0 - cos((2.0 * pi * j) / 48.0)));
    }
  }
  p->screened = pf_matches(p);
}
static inline void pf_reset(pf_channel *s) { memset(s, 0, sizeof(*s)); }
static inline float pf_larger(float x, float y) { return x > y ? x : y; }

#if !defined(PF_SCALAR) &&                                                     \
    ((defined(__GNUC__) && __GNUC__ >= 12) ||                                  \
     (defined(__clang__) && __clang_major__ >= 13)) &&                         \
    (defined(__SSE2__) || defined(__aarch64__))
#if defined(__AVX512F__) && !defined(PF_AVX2_MAX)
#define PF_ND 8
#define PF_NF 16
#elif defined(__AVX__)
#define PF_ND 4
#define PF_NF 8
#else
#define PF_ND 2
#define PF_NF 4
#endif

typedef float pf_vec __attribute__((vector_size(PF_NF * 4)));
typedef int32_t pf_mask __attribute__((vector_size(PF_NF * 4)));
typedef double pf_wide __attribute__((vector_size(PF_ND * 8)));
typedef float pf_half __attribute__((vector_size(PF_ND * 4)));
static inline pf_vec pf_load(const float *x) {
  pf_vec v;
  memcpy(&v, x, sizeof v);
  return v;
}
static inline pf_wide pf_expand(const float *x) {
  pf_half v;
  memcpy(&v, x, sizeof v);
  return __builtin_convertvector(v, pf_wide);
}
static inline pf_vec pf_abs(pf_vec x) {
  return (pf_vec)((pf_mask)x & INT32_MAX);
}
static inline pf_vec pf_max(pf_vec x, pf_vec y) {
  pf_mask m = x > y;
  return (pf_vec)((m & (pf_mask)x) | (~m & (pf_mask)y));
}
static inline float pf_hmax(pf_vec x) {
#if PF_NF == 16
  x = pf_max(x, __builtin_shufflevector(x, x, 8, 9, 10, 11, 12, 13, 14, 15, 0,
                                        1, 2, 3, 4, 5, 6, 7));
  x = pf_max(x, __builtin_shufflevector(x, x, 4, 5, 6, 7, 0, 1, 2, 3, 12, 13,
                                        14, 15, 8, 9, 10, 11));
  x = pf_max(x, __builtin_shufflevector(x, x, 2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8,
                                        9, 14, 15, 12, 13));
  x = pf_max(x, __builtin_shufflevector(x, x, 1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11,
                                        10, 13, 12, 15, 14));
#endif
#if PF_NF == 8
  x = pf_max(x, __builtin_shufflevector(x, x, 4, 5, 6, 7, 0, 1, 2, 3));
  x = pf_max(x, __builtin_shufflevector(x, x, 2, 3, 0, 1, 6, 7, 4, 5));
  x = pf_max(x, __builtin_shufflevector(x, x, 1, 0, 3, 2, 5, 4, 7, 6));
#endif
#if PF_NF == 4
  x = pf_max(x, __builtin_shufflevector(x, x, 2, 3, 0, 1));
  x = pf_max(x, __builtin_shufflevector(x, x, 1, 0, 3, 2));
#endif
  return x[0];
}
#else
#define PF_ND 1
#define PF_NF 1
#endif

/* Bits describe a comparison experiment. The production call below uses one
 * compile-time policy. */
enum { PF_FULL = 0, PF_ENVELOPE = 1, PF_CHORD = 2, PF_CENTER = 4 };
typedef struct {
  uint64_t frames, envelope, chord, center;
} pf_work;

static inline float pf_amplitude(const float *x, size_t n) {
  size_t i = 0;
  float best = 0;
#if PF_NF > 1
  pf_vec v = {0};
  for (; i + PF_NF <= n; i += PF_NF)
    v = pf_max(pf_abs(pf_load(x + i)), v);
  if (i && i < n) {
    v = pf_max(pf_abs(pf_load(x + (n - PF_NF))), v);
    i = n;
  }
  best = pf_hmax(v);
#endif
  for (; i < n; i++)
    best = pf_larger(fabsf(x[i]), best);
  return best;
}

/* Bound departure from a straight line across a candidate block. */
static inline float pf_bend(const float *x, size_t n) {
  size_t i = 2;
  float best = 0;
#if PF_NF > 1
  pf_vec v = {0};
  for (; i + PF_NF <= n; i += PF_NF) {
    pf_vec a = pf_load(x + i - 2), b = pf_load(x + i - 1), c = pf_load(x + i);
    v = pf_max(pf_abs((c - b) - (b - a)), v);
  }
  if (i > 2 && i < n) {
    const float *s = x + (n - PF_NF);
    pf_vec a = pf_load(s - 2), b = pf_load(s - 1), c = pf_load(s);
    v = pf_max(pf_abs((c - b) - (b - a)), v);
    i = n;
  }
  best = pf_hmax(v);
#endif
  for (; i < n; i++)
    best = pf_larger(fabsf((x[i] - x[i - 1]) - (x[i - 1] - x[i - 2])), best);
  return best;
}

#ifdef PF_BENCH_CENTRE
/* Four interpolating taps in float. The omitted taps have a separate envelope.
 */
static inline float pf_center4(const pf_plan *p, const float *x, size_t n,
                               unsigned d) {
  float best = 0;
  for (unsigned k = 1; k < p->factor; k++) {
    const double *h = p->h[k - 1] + d - 2;
    size_t i = 0;
#if PF_NF > 1
    pf_vec v = {0};
    for (; i + PF_NF <= n; i += PF_NF) {
      const float *a = x + i - d + 2;
      pf_vec z = pf_load(a) * (float)h[0];
      for (int j = 1; j < 4; j++)
        z += pf_load(a - j) * (float)h[j];
      v = pf_max(pf_abs(z), v);
    }
    best = pf_larger(pf_hmax(v), best);
#endif
    for (; i < n; i++) {
      const float *a = x + i - d + 2;
      float z = a[0] * (float)h[0];
      for (int j = 1; j < 4; j++)
        z += a[-j] * (float)h[j];
      best = pf_larger(fabsf(z), best);
    }
  }
  return best;
}

#endif
/* The double operations inside each dot are in increasing delay order.
 * Adjacent output frames are independent lanes. Round once to binary32. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline float
pf_filter(const pf_plan *p, const float *x, size_t n, unsigned d) {
  float best = pf_amplitude(x - d, n);
  /* The delayed unit phase still passes through a double-to-float
   * conversion in libebur128. In FTZ mode that can discard a nonzero
   * subnormal. Preserve that conversion, even if constant folding sees
   * the unit coefficient. Rounding the maximum suffices by monotonicity. */
  if (best != 0 && best < FLT_MIN) {
    volatile double unit = best;
    best = (float)unit;
  }
#if PF_NF > 1
  pf_vec vmax = {0};
#endif
  for (unsigned k = 1; k < p->factor; k++) {
    const double *h = p->h[k - 1];
    size_t i = 0;
#if PF_NF > 1
    for (; i < n - n % PF_NF; i += PF_NF) {
      pf_wide u = {0}, v = {0};
      for (unsigned j = 0; j < 2 * d; j++) {
        const float *a = x + i - j;
        u += pf_expand(a) * h[j];
        v += pf_expand(a + PF_ND) * h[j];
      }
      pf_half low = __builtin_convertvector(u, pf_half);
      pf_half high = __builtin_convertvector(v, pf_half);
      pf_vec z;
      memcpy(&z, &low, sizeof low);
      memcpy((unsigned char *)&z + sizeof low, &high, sizeof high);
      vmax = pf_max(pf_abs(z), vmax);
    }
#endif
    for (; i < n; i++) {
      const float *a = x + i;
      double z = 0;
      for (unsigned j = 0; j < 2 * d; j++)
        z += a[-(int)j] * h[j];
      best = pf_larger(fabsf((float)z), best);
    }
  }
#if PF_NF > 1
  best = pf_larger(pf_hmax(vmax), best);
#endif
  return best;
}

/* The caller supplies a lower bound on the reported answer. It must apply
 * to this same call. In particular, never use an earlier call's maximum to
 * optimize a request for the last-call peak. */
static inline double pf_run(const pf_plan *p, float *delay, const float *input,
                            size_t n, size_t stride, double floor_peak,
                            int sample, unsigned mode, size_t tile,
                            pf_work *work, double *sample_max) {
  double best = floor_peak;
  if (p->factor == 1) {
    for (size_t i = 0; i < n; i++) {
      double a = fabs((double)input[i * stride]);
      if (a > best)
        best = a;
    }
    return best;
  }
  if (!p->screened)
    mode = PF_FULL;
  unsigned d = 24 / p->factor, past = 2 * d - 1;
  float buf[PF_SPAN + PF_HISTORY];
  float *x = buf + past;
  if (n == 0)
    return best;
  memcpy(buf, delay, past * sizeof(float));
  if (tile == 0 || tile > PF_SPAN)
    tile = PF_SPAN;
  /* With no earlier winner and just one tile, the amplitude screen must
   * fail. Its bound includes that very tile's largest sample, multiplied
   * by a factor greater than one. The bend term is nonnegative. */
  if (n <= tile && floor_peak == 0)
    mode = PF_FULL;
  for (;;) {
    size_t len = n < PF_SPAN ? n : (size_t)PF_SPAN;
    if (stride == 1)
      memcpy(x, input, len * sizeof(float));
    else
      for (size_t i = 0; i < len; ++i)
        x[i] = input[i * stride];
    if (sample) {
      float a = pf_amplitude(x, len);
      if (a > best)
        best = a;
      if (sample_max && a > *sample_max)
        *sample_max = a;
    }
    for (size_t j = 0; j < len;) {
      size_t size = len - j < tile ? len - j : tile;
      const float *s = x + j;
      j += size;
      if (work)
        work->frames += size;
      if (mode && best > 0 && size >= 8) {
        double a = pf_amplitude(s - past, size + past);
        if (a == 0 || ((mode & PF_ENVELOPE) && a >= 1e-20 && a <= 16 &&
                       a * (d == 6 ? 1.865 : 2.308) <= best)) {
          if (work)
            work->envelope += size;
          continue;
        }
        if (a >= 1e-20 && a <= 16) {
          if ((mode & PF_CHORD) && a < best) {
            double b = pf_bend(s - past, size + past);
            if (a * (d == 6 ? 1.001 : 1.0002) + b * (d == 6 ? 0.302 : 0.417) <=
                best) {
              if (work)
                work->chord += size;
              continue;
            }
          }
#ifdef PF_BENCH_CENTRE
          if ((mode & PF_CENTER) && a <= best) {
            double b = pf_center4(p, s, size, d);
            if (b + a * (d == 6 ? 0.251 : 0.631) <= best) {
              if (work)
                work->center += size;
              continue;
            }
          }
#endif
        }
      }
      double value =
          d == 6 ? pf_filter(p, s, size, 6) : pf_filter(p, s, size, 12);
      if (value > best)
        best = value;
    }
    n -= len;
    memmove(buf, buf + len, past * sizeof(float));
    if (!n)
      break;
    input += len * stride;
  }
  memcpy(delay, buf, past * sizeof(float));
  return best;
}

#ifndef PF_MODE
#define PF_MODE (PF_ENVELOPE | PF_CHORD)
#endif
#ifndef PF_TILE
#define PF_TILE 64
#endif

static inline double pf_push(const pf_plan *p, pf_channel *ch,
                             const float *samples, size_t frames,
                             size_t stride) {
  ch->last = pf_run(p, ch->delay, samples, frames, stride, 0, 1, PF_MODE,
                    PF_TILE, NULL, NULL);
  if (ch->last > ch->peak)
    ch->peak = ch->last;
  return ch->last;
}
/* A recording-wide maximum with no last-call queries. Keep a separate
 * instance for each channel. An all-zero initializer is valid. */
typedef struct {
  float delay[PF_HISTORY];
  double peak;
} pf_scan;
static inline double pf_accumulate(const pf_plan *p, pf_scan *s,
                                   const float *samples, size_t frames,
                                   size_t stride) {
  s->peak = pf_run(p, s->delay, samples, frames, stride, s->peak, 1, PF_MODE,
                   PF_TILE, NULL, NULL);
  return s->peak;
}

#ifdef __cplusplus
}
#endif
#endif
