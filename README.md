# Peakfold

Audio engineers can measure true peak in a stream of interleaved PCM samples. Peakfold reports the peak per channel and across the stream, and skips interpolation where it cannot raise that answer.

## Why this exists

You want to raise the gain by half. Every stored sample in [this test](examples/headroom.py) has magnitude 0.5, so the loudest sample would reach 0.75. But at 48 kHz the meter finds **0.715585 between samples**. Multiply that by 1.5 and the estimate crosses full scale.

## What's inside

- A [C99 and C++17 header](include/peakfold.h) with separate calls for a block and a running maximum. The [command-line meter](src/peakfold.c) accepts raw floats and writes JSON.
- [Examples](APPLICATIONS.md) for choosing headroom, carrying state and checking what happens at the end of a stream.
- [70 direct comparisons](evidence/reports.csv) and a [timed test](evidence/README.md) against a build that runs the full filter. [Lean proofs](formal/README.md) cover mathematical bounds that let the detector skip work.

## How can the peak fall between samples?

A digital recording gives you values at separate instants. A reconstruction filter estimates the values in between by adding weighted contributions from nearby samples. Some weights are negative. The result can extend beyond both neighbors.

Take a repeating sequence of four values.

| Position | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| Stored value | 0.5 | 0.5 | −0.5 | −0.5 |

At 48 kHz the meter checks the samples and three intermediate positions per interval. It reports the largest absolute value. The short test starts with zero history and ends after 16 repetitions. Changing the sampling rate or extending the input can change the answer.

## Try 64 frames

Run the first example at **48,000 Hz**. The same samples at 192,000 Hz are a separate control at the end of this guide.

From the checkout root on a little-endian system, use a C99 compiler such as GCC or Clang, CMake 3.16 or later, Make and Python 3.10 or later. This builds the meter locally. No audio file is needed.

```sh
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
python3 -BS examples/headroom.py build/peakfold 48000
```

```text
64 frames, 4x, peak 0.715585, -2.90677 dBTP
```

Full scale is 1. The reading in dBTP is 20 times the base-ten logarithm of the peak. You have about 2.91 dB of room by this measure. A gain of 1.5 would add about 3.52 dB.

## Use the result

- [Choose headroom](APPLICATIONS.md#choose-headroom) for an interleaved stream. Read `peaks` for the channels and `peak` for the largest. The CLI gives `dbtp: null` for silence.
- [Carry state across buffers](APPLICATIONS.md#carry-state-across-buffers). A silent block can still see the delayed peak of an earlier pulse.
- [Check the end of a stream](APPLICATIONS.md#check-the-end-of-a-stream). Two final half-scale samples read 0.5. Add 24 zeros at 48 kHz and they read 0.625774.
- [Decide whether to skip work](APPLICATIONS.md#measure-the-cost-of-skipping). Quiet stretches after a loud pulse help. Dense noise can make the detector slower.

### Send raw samples

`--raw RATE CHANNELS` reads headerless little-endian IEEE binary32 floats from standard input. Give an integer rate in Hz from 1 through the C implementation’s `UINT_MAX` and 1–256 channels. Use decimal digits only for both arguments. Each frame holds one sample per channel in order. Use finite values in [−16, 16] with 1.0 representing full scale. The meter preserves overshoots.

Empty input, a partial frame, a nonfinite or out-of-range sample, or an invalid rate or channel count causes a diagnostic on standard error and exit status 2. Discard the result on any nonzero exit. The tool has no way to detect an incorrect but plausible rate or channel layout.

```sh
build/peakfold --raw 48000 2 < stereo.f32
```

### Stream one channel at a time

For stereo, start at `stereo` for the left channel and `stereo + 1` for the right. The stride counts floats. Use 2 for stereo and 1 for contiguous mono. Pass the number of **frames** in this block.

```c
#include <peakfold.h>

double left_peak(const float *stereo, size_t frames) {
    pf_plan plan;
    pf_init(&plan, 48000);
    pf_scan left = {0};
    return pf_accumulate(&plan, &left, stereo, frames, 2);
}
```

This function measures one buffer. For multiple blocks, initialize the plan and state **outside** the loop. Share one read-only plan per rate, keep separate state per channel and feed blocks in chronological order. The header trusts the caller to validate the rate, samples, lengths and stride.

| Reading | State | What each call returns |
|---|---|---|
| Entire stream so far | Zero-initialize a `pf_scan` | `pf_accumulate` returns the running peak, also in `state.peak`. |
| Current block and stream | Initialize a `pf_channel` with `pf_reset` | `pf_push` returns the block peak in `state.last` and updates `state.peak`. |

A zero-frame call leaves the running peak and history unchanged. Its block peak is zero. Reset state for a new stream or a rate change.

Use IEEE binary32 and binary64 with round-to-nearest, gradual underflow and ordered sums. With GCC or Clang use `-fno-fast-math -ffp-contract=off` and link `-lm` where needed. The CMake target `peakfold::peakfold` supplies these options. Configure with `-DPEAKFOLD_SCALAR=ON` to disable explicit vector operations. When copying the header, carry [LICENSE](LICENSE), [NOTICE](NOTICE) and [NOTICE.libebur128](NOTICE.libebur128) with it.

## What the shortcuts save

In the [paired test](evidence/README.md#time-the-same-input-twice), both builds gave byte-identical JSON on all 80 timed pairs. Each processed 262,144 stereo frames. Below are medians of ten trials in milliseconds at 48 kHz on one Linux host. The full control uses the same vectorized filter with skips disabled.

| Synthetic input | Detector | Full detector | Command | Full command |
|---|---:|---:|---:|---:|
| Quiet tail after a pulse | 0.3218 | 4.4819 | 3.8477 | 8.9005 |
| Plateau after a pulse | 0.4050 | 4.2881 | 3.6804 | 8.5000 |
| Dense noise | 4.7332 | 4.5195 | 8.5381 | 8.7718 |
| Silence | 4.3945 | 4.3978 | 7.8955 | 8.2415 |

On noise the detector lost all ten trials. The command includes process startup, input and formatting. Those costs can obscure a small difference. See [every pair](evidence/timings.csv), including 96 kHz, and the [skip counts](evidence/summary.csv). These are synthetic tests on one machine. They do not predict a file decoder's speed.

## When can a block be skipped?

Suppose a loud pulse has already set the peak. For each new group of frames, Peakfold bounds the filter output using the largest magnitude in the group and its history. If that bound is too loose, the change in slope between consecutive samples can tighten it. A block that cannot beat the peak needs only its history carried forward. Otherwise the meter evaluates the filter in increasing delay order and rounds each output to binary32.

A running peak can rule out a quiet block. A request for that block's own peak starts the comparison afresh. The [proof guide](formal/README.md) gives the bounds, coefficient checks and limits of the Lean results.

For the 4× filter let `A` be the largest sample magnitude in the group and its history. **For 10⁻²⁰ ≤ A ≤ 16**, with the checked coefficients and arithmetic above, the amplitude bound is `1.865 A`. The detector evaluates tiny nonzero groups directly. Rounding at the very bottom of the floating-point range can exceed that bound, as this [twelve-sample test](tests/stream.c) shows.

With a peak of 1 already recorded, a maximum magnitude of 0.2 gives a bound of 0.373. No new winner is possible. You can also compare channels. In this 4× example, starting from silence, a channel with maximum magnitude 0.125 cannot beat a channel containing a 0.25 sample. Its upper bound is 0.233125, below the other channel’s lower bound of 0.25. [Lean](formal/README.md#what-lean-proves) checks bounds for fixed-point coefficient tables on real inputs and a conditional transfer argument. The numerical error estimates, compiler and C execution need separate checks.

## What the meter counts

The convention comes from the [49-tap Hann-windowed sinc in libebur128](https://github.com/jiixyj/libebur128/blob/1f3fc73c9526c462405613e4fedca5d0f9fad9fc/ebur128/ebur128.c#L265-L318) by Jan Kokemüller and contributors.

| Input rate | Factor | Delayed sample | Prior samples retained per channel |
|---|---|---|---|
| Below 96 kHz | 4× | 6 frames | 11 |
| 96 kHz to below 192 kHz | 2× | 12 frames | 23 |
| 192 kHz and above | 1× | Sample peak only | 0 |

Each original sample counts immediately. Interpolation starts with zero history and includes a delayed copy of the original sample. A pulse at the end of one call can therefore reappear in the next call's peak. **There is no automatic tail padding.** Appending zeros asks a different question and can change the reading.

True peak here depends on this filter and these boundaries. Other meters can differ. This estimate does not guarantee a continuous-time maximum, playback voltage or compliance with an audio standard.

### When two meters disagree

Take a 96 kHz mono signal. Let `q = 2⁻¹⁴⁹`, the smallest positive binary32 value. Send 1,022 zeros, two samples of `2q` and twelve zeros. With gradual underflow, Peakfold reports `3q`. The [stream test](tests/stream.c) checks the result in one call and across a block boundary.

On x86-64 Linux, [this libebur128 revision](https://github.com/jiixyj/libebur128/blob/1f3fc73c9526c462405613e4fedca5d0f9fad9fc/ebur128/ebur128.c#L956-L1025) returned `2q` for the same input via `ebur128_add_frames_float` and `ebur128_true_peak`. That path turns on flush-to-zero. A control build that left the rounding environment alone returned `3q`. See the [arithmetic control](evidence/README.md#compare-underflow-behavior).

## Check the implementation

From the same root after the build, run

```sh
python3 -BS examples/headroom.py build/peakfold 192000
python3 -BS experiments/compare.py build/peakfold > build/reports.csv
cmp build/reports.csv evidence/reports.csv
(cd build && ctest --output-on-failure)
```

At 192 kHz expect 0.5 because there is no interpolation. The [independent calculation](experiments/compare.py) constructs the filter and sums each output directly. The [stream checks](tests/stream.c) compare both interfaces on different block sizes. See [AGENTS.md](AGENTS.md) for installation, changes, rejection tests and [the proof replay](formal/README.md#replay-the-checks).

## Credit and terms

Nick Oak developed Peakfold with OpenAI Codex assistance in engineering, experiments, formalization and writing. This research has not been peer reviewed. Cite [Peakfold](CITATION.cff) with the revision you used.

Original software, snippets and Lean proofs are source-available under [PolyForm Noncommercial 1.0.0](LICENSE). Educational institutions and public research organizations may use the software regardless of funding. Original writing and calculated tables are [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). See [NOTICE](NOTICE) for attribution and [the original libebur128 notice](NOTICE.libebur128) for upstream permissions.

For separate commercial software terms, open a nonconfidential request to connect in [public issues](https://github.com/btw-research/peakfold/issues). Keep private details out of the issue.
