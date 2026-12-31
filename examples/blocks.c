// Copyright Nick Oak. See LICENSE and NOTICE.libebur128.
#include <peakfold.h>
#include <stdio.h>

int main(void) {
    // Two 32-frame stereo buffers. The last frame of the first has a left pulse.
    float first[64] = {0}, second[64] = {0};
    first[62] = 1.0f;
    pf_plan plan;
    pf_init(&plan, 48000);
    pf_channel left, right;
    pf_reset(&left);
    pf_reset(&right);
    pf_push(&plan, &left, first, 32, 2);
    pf_push(&plan, &right, first+1, 32, 2);
    printf("first %.6f %.6f\n", left.last, right.last);
    pf_push(&plan, &left, second, 32, 2);
    pf_push(&plan, &right, second+1, 32, 2);
    printf("next %.6f %.6f\n", left.last, right.last);
    pf_push(&plan, &left, second, 32, 2);
    printf("later %.6f running %.6f\n", left.last, left.peak);
    return !(left.last == 0 && left.peak == 1 && right.peak == 0);
}
