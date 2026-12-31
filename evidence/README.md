# Testing the peak meter

On a long quiet tail the detector can avoid almost every interpolation. On dense noise the cost of deciding whether to skip can exceed the cost of doing the work. The first check in either case is whether both paths found the same peak.

## Calculate the outputs directly

[Build the command](../README.md#try-64-frames) and start in the repository root.

```sh
python3 -BS experiments/compare.py build/peakfold > build/reports.csv
cmp build/reports.csv evidence/reports.csv
```

The [independent calculation](../experiments/compare.py) constructs the fractional filter rows from the Hann window and sinc formula. For each channel and phase it adds the products in increasing delay order and rounds the sum to binary32. Start from silence and stop at the last supplied frame. The whole-stream maximum includes the absolute stored samples. A delayed copy of a sample cannot raise that maximum.

[The 70 reports](reports.csv) cover 14 synthetic streams at 48,000, 95,999, 96,000, 191,999 and 192,000 Hz. Ten stereo cases vary the length around block boundaries. The script requires exact equality for per-channel and overall peaks and checks the dBTP field within 10⁻⁹ dB. Blank cells mark an absent second channel or undefined decibels at zero. For the `end` and `padded` rows the initial 40 frames are identical. The extra 24 zeros reveal an overshoot at both interpolating rates.

This calculation checks the same filter convention using separate code. The [stream tests](../tests/stream.c) also check individual calls, where the delayed sample can matter. [The proofs](../formal/README.md) address the bounds used to skip work.

## Time the same input twice

Summarize the [saved pairs](timings.csv) from the repository root with Python 3.10 or later.

```sh
python3 -BS experiments/summary.py evidence/timings.csv
```

Compare the result with [summary.csv](summary.csv). For each input and rate, the table gives the skipped channel samples, four medians in milliseconds and two counts of strict wins out of ten. Each row of the raw file holds the two peaks, two skip counts and four elapsed times in nanoseconds. Add `envelope` and `chord` to count samples skipped by the amplitude and slope tests.

[The generator](../experiments/timing.py) makes 262,144 stereo frames per case. That is 524,288 channel samples.

- Noise uses the high 16 bits of a linear congruential generator starting at 71239, scaled to [−1, 1).
- The quiet tail divides the noise by 32. The plateau holds the left channel at 0.75 and the right at −0.75. Both start with two frames at 1 and −1.
- Silence keeps both channels at zero. The skip tests require an existing positive peak, so no samples are skipped here.

[The detector test](../experiments/detector.c) times a running maximum over the same memory in blocks of 16,384 frames. The comparison uses the same ordered filter with `PF_FULL` to disable the shortcuts. Input preparation, plan construction, state initialization, checking and the separate pass to count skips are outside the detector timer. The CLI timer includes process startup, pipe transfer, validation, filtering and output collection. It excludes generating the input. Both comparisons warm up each path once and alternate which path goes first over ten timed pairs per case and rate.

At 48 kHz the detector skipped 524,160 samples on the quiet tail and 832 on noise. On noise it lost all ten detector comparisons, even though the CLI won nine. All 80 CLI pairs produced byte-identical reports. The detector also matched both channel peaks in every pair. These timings come from one shared x86-64 Linux VM running Ubuntu 24.04 userland, GCC 13.3 and Python 3.12.3. Scheduler noise, hardware and compiler choices can change the timings.

To collect fresh measurements in Bash on Linux, choose a CPU allowed on your host in place of 4 if necessary. Use a little-endian machine and the [arithmetic settings](../README.md#stream-one-channel-at-a-time). The native builds are specific to the host.

```bash
work=$(mktemp -d)
flags=(-std=c99 -fno-fast-math -ffp-contract=off -O3 -march=native -Iinclude)
cc "${flags[@]}" src/peakfold.c -lm -o "$work/meter"
cc "${flags[@]}" -DPF_MODE=PF_FULL src/peakfold.c -lm -o "$work/full"
cc "${flags[@]}" experiments/detector.c -lm -o "$work/detector"
taskset -c 4 python3 -BS experiments/timing.py "$work/meter" "$work/full" "$work/detector" > "$work/timings.csv"
python3 -BS experiments/summary.py "$work/timings.csv"
```

## Compare underflow behavior

At 96 kHz, set `q` to 2⁻¹⁴⁹ and submit 1,022 zeros, two samples of `2q` and twelve zeros. [The tiny comparison](../experiments/underflow.c) prints peaks in units of `q`. On the x86-64 host Peakfold gave 3 and [libebur128](https://github.com/jiixyj/libebur128/tree/1f3fc73c9526c462405613e4fedca5d0f9fad9fc) gave 2. A second build of the reference with just the two flush-to-zero switches removed gave 3. This difference depends on the floating-point environment and the platform.

For this optional check, point `ref` at a separate local checkout of that exact upstream revision. Run in Bash from the Peakfold root with a Linux C compiler and pthreads. The commands leave the reference checkout alone. The filtered copy is an experimental control only.

```bash
ref=/path/to/libebur128
test "$(git -C "$ref" rev-parse HEAD)" = 1f3fc73c9526c462405613e4fedca5d0f9fad9fc || exit 1
git -C "$ref" diff --quiet HEAD -- ebur128 || exit 1
work=$(mktemp -d)
src="$ref/ebur128/ebur128.c"
once="$ref/ebur128/ebur128/once.pthread.c"
sed -e '/^  TURN_ON_FTZ;$/d' -e '/^  TURN_OFF_FTZ;$/d' "$src" > "$work/gradual.c"
flags=(-std=gnu11 -fPIC -shared -O3 -march=native -ffp-contract=off -I"$ref/ebur128" -Wl,-Bsymbolic)
cc "${flags[@]}" "$src" "$once" -pthread -lm -o "$work/dev.so"
cc "${flags[@]}" "$work/gradual.c" "$once" -pthread -lm -o "$work/gradual.so"
for lib in dev gradual
do
  cc -std=gnu11 -O3 -march=native -ffp-contract=off -fno-fast-math -Iinclude -I"$ref/ebur128" experiments/underflow.c "$work/$lib.so" -pthread -lm -o "$work/$lib"
  "$work/$lib"
done
```

The reference implementation stays under its [upstream terms](../NOTICE.libebur128). The checkout is unnecessary for the normal tests.
