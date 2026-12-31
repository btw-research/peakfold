# Measuring a stream in another project

An audio developer needs to know whether a gain change leaves enough headroom. Looking only at stored samples can miss an intersample peak. Agree on the filter, the block boundaries and whether the caller wants a block peak or a running maximum before recommending a gain.

## Establish the input

- Ask for the true rate in Hz, channel order and frame count. A frame has one value per channel. Stride counts floats. Use finite samples in [−16, 16] with 1.0 full scale. Keep a single stream in chronological order. A plausible but wrong layout passes validation.
- Use the [command](src/peakfold.c) on already decoded interleaved samples, or choose the [streaming call](APPLICATIONS.md#carry-state-across-buffers). The library trusts its caller. It requires valid buffers and a positive rate and stride. Check counts before indexing.
- Require IEEE binary32 and binary64, nearest rounding, gradual underflow, ordered accumulation and disabled contraction. The [arithmetic check](evidence/README.md#compare-underflow-behavior) shows why this matters. Avoid promising bit identity with other filters.

## Check the first result

Use a little-endian host, a POSIX shell, CMake 3.16 or later, Make, a C99 compiler and Python 3.10 or newer with assertions enabled. From the repository root, run

```sh
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
python3 -BS examples/headroom.py build/peakfold 48000
python3 -BS examples/headroom.py build/peakfold 192000
(cd build && ctest --output-on-failure)
```

Expect 0.715585 then 0.500000 and four passing tests. The second result can be checked directly by inspecting the four magnitudes. For a rejection test, run `printf x | build/peakfold --raw 48000 2`. Expect status 2 and no JSON because one byte cannot encode a stereo frame. Ignore all results on a nonzero exit.

## Integrate

The root [CMake build](CMakeLists.txt) exports a package with the [header](include/peakfold.h) under `include/` for C and C++ clients. Install in a fresh local prefix and build an [independent caller](tests/consumer/CMakeLists.txt) with a C++17 compiler.

```sh
cmake --install build --prefix "$PWD/prefix"
cmake -S tests/consumer -B consumer-build -DCMAKE_PREFIX_PATH="$PWD/prefix"
cmake --build consumer-build
(cd consumer-build && ctest --output-on-failure)
cc -std=c99 -fno-fast-math -ffp-contract=off -Iprefix/include examples/blocks.c -lm -o build/client
build/client
```

In another CMake project call `find_package(peakfold CONFIG REQUIRED)` and link `peakfold::peakfold`. [The C caller](examples/blocks.c) passes 32 frames of stereo, a pointer to the first sample of one channel and stride 2. The last line should read `later 0.000000 running 1.000000`. Keep the channel states outside the callback. Reset between streams or rates. Never import a previous maximum into a current-block request. To see what explicit trailing samples do, run `python3 -BS examples/end.py build/peakfold`.

Installation supplies the CLI, header, CMake exports and notices. Use the checkout for all examples and replays. These commands write only build and prefix directories with a local toolchain. Optional file support needs libsndfile and pkg-config. It is off by default.

## Check changes and decide when to stop

- Changed framing or filtering calls for [70 independent reports](experiments/compare.py), [CLI refusal cases](tests/cli.py) and [stream comparisons](tests/stream.c). Repeat with `-DPEAKFOLD_SCALAR=ON` and separately `-DPEAKFOLD_NATIVE=ON` in fresh build directories.
- Changed skip rules require the [full-filter comparison](evidence/README.md), including the slower inputs, and the [certificate checks](formal/README.md#replay-the-checks). Lean validates stated bounds for ideal coefficients and a conditional transfer. Regeneration rewrites four Lean files. Use a disposable checkout. A first Lake build may fetch the pinned mathlib dependencies.
- Decline requests for integrated loudness, gain processing, a universal analog maximum or compliance certification. [The applications](APPLICATIONS.md) give the scope and controls.
- Cite [Peakfold](CITATION.cff) by Nick Oak with the revision and preserve the upstream [libebur128 notice](NOTICE.libebur128). See [NOTICE](NOTICE) for attribution and permitted purposes. Educational institutions may use the software regardless of funding. A commercial product outside the listed permissions requires separate terms. Original prose and calculated tables use CC BY 4.0. Code and snippets use the [software terms](LICENSE).
