// Copyright Nick Oak. See LICENSE and NOTICE.libebur128.
// POSIX benchmark of the detector alone. Input is a fixed stereo test buffer.
#define _POSIX_C_SOURCE 200809L
#include <peakfold.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { FRAMES = 262144, BLOCK = 16384 };
static float input[2 * FRAMES];

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) exit(2);
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + t.tv_nsec;
}

static void measure(const pf_plan *p, pf_scan state[2], int full) {
    for (size_t pos = 0; pos < FRAMES; pos += BLOCK) {
        for (size_t i = 0; i < 2; ++i) {
            const float *start = input + 2 * pos + i;
            if (full)
                state[i].peak = pf_run(p, state[i].delay, start, BLOCK, 2,
                                       state[i].peak, 1, PF_FULL, PF_TILE, NULL, NULL);
            else
                pf_accumulate(p, state + i, start, BLOCK, 2);
        }
    }
}

static pf_work count_skips(const pf_plan *p, const pf_scan expected[2]) {
    pf_work work = {0};
    pf_scan s[2] = {0};
    for (size_t pos = 0; pos < FRAMES; pos += BLOCK)
        for (size_t j = 0; j < 2; ++j)
            s[j].peak = pf_run(p, s[j].delay, input + 2 * pos + j, BLOCK, 2,
                               s[j].peak, 1, PF_MODE, PF_TILE, &work, NULL);
    if (s[0].peak != expected[0].peak || s[1].peak != expected[1].peak ||
        work.frames != 2 * FRAMES || work.envelope + work.chord > work.frames)
        exit(3);
    return work;
}

int main(int argc, char **argv) {
    if (argc != 2 || (strcmp(argv[1], "48000") && strcmp(argv[1], "96000")) ||
        fread(input, sizeof(float), 2 * FRAMES, stdin) != 2 * FRAMES ||
        fgetc(stdin) != EOF || ferror(stdin))
        return 2;
    for (size_t i = 0; i < 2 * FRAMES; ++i)
        if (!(fabsf(input[i]) <= 16.0f)) return 2;
    pf_plan p;
    pf_init(&p, strtoul(argv[1], NULL, 10));
    pf_scan expected[2] = {0}, warm[2] = {0};
    measure(&p, expected, 1);
    measure(&p, warm, 0);
    if (warm[0].peak != expected[0].peak || warm[1].peak != expected[1].peak)
        return 3;
    const pf_work w = count_skips(&p, expected);
    for (int rep = 0; rep < 10; ++rep) {
        uint64_t ns[2];
        for (int j = 0; j < 2; ++j) {
            pf_scan state[2] = {0};
            int full = (rep + j) % 2;
            uint64_t begin = now();
            measure(&p, state, full);
            ns[full] = now() - begin;
            if (!ns[full] || state[0].peak != expected[0].peak ||
                state[1].peak != expected[1].peak) return 3;
        }
        printf("%d,%" PRIu64 ",%" PRIu64 ",%.17g,%.17g,%" PRIu64 ",%" PRIu64 "\n",
               rep, ns[0], ns[1], expected[0].peak, expected[1].peak,
               w.envelope, w.chord);
    }
    return 0;
}
