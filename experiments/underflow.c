// Copyright Nick Oak. See LICENSE and NOTICE.libebur128.
// Optional comparison with an external copy of libebur128.
#include <ebur128.h>
#include <peakfold.h>
#include <stdio.h>

int main(void) {
    const float q = 0x1p-149f;
    float input[1036] = {0};
    input[1022] = input[1023] = 2 * q;
    pf_plan p;
    pf_scan s = {0};
    pf_init(&p, 96000);
    double peak = pf_accumulate(&p, &s, input, 1036, 1);
    if (!(q > 0 && peak == 3 * (double)q)) return 1;

    ebur128_state *ref = ebur128_init(1, 96000, EBUR128_MODE_TRUE_PEAK);
    if (!ref) return 2;
    double other = 0;
    int failed = ebur128_add_frames_float(ref, input, 1036) ||
                 ebur128_true_peak(ref, 0, &other);
    ebur128_destroy(&ref);
    if (failed) return 3;
    printf("units of 2^-149, Peakfold %.17g, libebur128 %.17g\n", peak/q, other/q);
    return 0;
}
