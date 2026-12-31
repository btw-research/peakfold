#include "peakfold.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif
#ifdef PF_SNDFILE
#include <sndfile.h>
#endif

enum { FRAMES = 16384, CHANNEL_LIMIT = 256 };

static int fail(const char *msg) {
  fprintf(stderr, "peakfold: %s\n", msg);
  return 2;
}

static unsigned number(const char *v) {
  if (*v < '0' || *v > '9')
    return 0;
  char *end;
  errno = 0;
  unsigned long n = strtoul(v, &end, 10);
  if (errno || *end || n > UINT_MAX)
    return 0;
  return (unsigned)n;
}

static int read_stream(unsigned rate, unsigned ch, void *audio) {
  if (!ch || ch > CHANNEL_LIMIT || !rate)
    return fail("expected a positive rate and 1 to 256 channels");
  size_t width = ch * sizeof(float);
  float *data = malloc(FRAMES * width);
  pf_scan *states = calloc(ch, sizeof(pf_scan));
  if (!data || !states) {
    free(data);
    free(states);
    return fail("out of memory");
  }
  pf_plan plan;
  pf_init(&plan, rate);
  uint64_t total = 0;
  int status = 0;
  for (;;) {
    size_t n;
#ifdef PF_SNDFILE
    if (audio) {
      SNDFILE *file = audio;
      sf_count_t count = sf_readf_float(file, data, FRAMES);
      if (count < 0 || sf_error(file) != SF_ERR_NO_ERROR) {
        status = fail(sf_strerror(file));
        break;
      }
      n = (size_t)count;
    } else
#else
    (void)audio;
#endif
    {
      size_t bytes = fread(data, 1, FRAMES * width, stdin);
      if (ferror(stdin)) {
        status = fail("stdin read error");
        break;
      }
      if (bytes % width) {
        status = fail("incomplete frame");
        break;
      }
      n = bytes / width;
    }
    if (!n)
      break;
    if (UINT64_MAX - total < n) {
      status = fail("frame count overflow");
      break;
    }
    total += n;
    for (size_t j = 0; j < n * ch; ++j) {
      if (!(fabsf(data[j]) <= 16.0f)) {
        status = fail("expected finite samples in [-16,16]");
        break;
      }
    }
    if (status)
      break;
    for (unsigned j = 0; j < ch; j++)
      pf_accumulate(&plan, states + j, data + j, n, ch);
  }
  if (!status && !total)
    status = fail("empty input");
  if (!status) {
    double peak = 0;
    printf("{\"rate\":%u,\"channels\":%u,\"frames\":%" PRIu64
           ",\"factor\":%u,\"peaks\":[",
           rate, ch, total, plan.factor);
    for (unsigned j = 0; j < ch; ++j) {
      peak = peak > states[j].peak ? peak : states[j].peak;
      printf("%s%.17g", j ? "," : "", states[j].peak);
    }
    printf("],\"peak\":%.17g,\"dbtp\":", peak);
    if (peak > 0)
      printf("%.9f", 20 * log10(peak));
    else
      printf("null");
    printf("}\n");
    if (fflush(stdout) || ferror(stdout))
      status = fail("write error");
  }
  free(data);
  free(states);
  return status;
}

int main(int argc, char **argv) {
  if (argc == 4 && !strcmp(argv[1], "--raw")) {
    uint32_t u = 1;
    if (*(unsigned char *)&u != 1 || sizeof(float) != 4)
      return fail("raw input needs a little-endian binary32 system");
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    return read_stream(number(argv[2]), number(argv[3]), NULL);
  }
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    puts("peakfold --raw RATE CHANNELS < interleaved.f32le");
#ifdef PF_SNDFILE
    puts("peakfold path.wav");
#endif
    return 0;
  }
#ifdef PF_SNDFILE
  if (argc == 2) {
    SF_INFO info = {0};
    SNDFILE *file = sf_open(argv[1], SFM_READ, &info);
    if (!file)
      return fail(sf_strerror(NULL));
    int status =
        read_stream((unsigned)info.samplerate, (unsigned)info.channels, file);
    if (sf_close(file))
      return fail("close error");
    return status;
  }
#endif
  return fail("run peakfold --help for usage");
}
