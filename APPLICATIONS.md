# Choosing a peak measurement

## Choose headroom

A gain stage will multiply every sample in a decoded stream. Is the largest stored value enough to set the gain? Give [the meter](src/peakfold.c) the actual sample rate, number of interleaved channels and little-endian binary32 values. [Build it once](README.md#try-64-frames), then run from the checkout root.

```sh
python3 -BS examples/headroom.py build/peakfold 48000
python3 -BS examples/headroom.py build/peakfold 192000
```

With the same 64 input frames, expect 0.715585 at 48 kHz and 0.5 at 192 kHz. For an estimated peak of 0.715585, doubling the gain would cross full scale. Check the processed output too, especially after filtering or a nonlinear stage. This meter estimates true peak under [one filter convention](README.md#what-the-meter-counts). It does not measure integrated loudness.

## Carry state across buffers

An editor wants to light a warning only when the current buffer crosses a threshold. A file scanner wants the maximum for the whole file. Both need history for each channel.

Use [`pf_push`](include/peakfold.h) for the first question. It returns the current block peak and keeps the running maximum in `peak`. For just the second question use `pf_accumulate` with a `pf_scan`. Its return value is the running maximum.

In [a stereo example](examples/blocks.c) the last left sample of the first block is one. The second block is silent. The filter still emits a delayed copy of the pulse there. Run `./build/peakfold_blocks`. The first two left block peaks are one. A later left block reads zero and the running peak remains one. The right channel stays silent throughout. [Stream tests](tests/stream.c) check this even across a single-frame split. A peak recorded earlier cannot tell you whether this block alone crossed the threshold.

## Check the end of a stream

Two scanners agree on most inputs but disagree on short cuts. Before adjusting a limiter, check whether one scanner appends silence to finish its filter.

```sh
python3 -BS examples/end.py build/peakfold
```

[The experiment](examples/end.py) submits 38 zeros and two half-scale samples, then measures the same stream with 24 explicit zeros appended. It prints rate, frames, interpolation factor and peak. At 48 kHz the peak rises from 0.5 to 0.625774. At 96 kHz it rises to 0.633897. At 192 kHz it stays at 0.5. Inspect the `end` and `padded` rows in the [direct calculations](evidence/reports.csv). Passing zero frames will never append those samples. Use the boundary convention that belongs to the requested measurement.

## Measure the cost of skipping

A developer with decoded samples wants to reduce time spent interpolating. Compare the [running-peak detector](include/peakfold.h) with its full-filter build on the same initialized streams, with the same chunk sizes. [Time the detector and the CLI separately](evidence/README.md#time-the-same-input-twice). Inspect the [recorded trials](evidence/timings.csv) before budgeting a gain.

Both programs returned the same report on every timing pair. The shortcut skipped 524,160 of 524,288 channel samples on the 48 kHz quiet-tail case. With dense noise it skipped only 832 and lost every detector trial. Decoding, disk access and a complete loudness meter all introduce costs this comparison does not measure.
