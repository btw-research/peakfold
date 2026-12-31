# Bounding an interpolated peak

[Peakfold](../README.md) asks whether the largest output in a group of frames could exceed a peak already measured. The filter can overshoot even when every input is smaller than that peak. A second piece of information helps. When adjacent steps are nearly equal, the samples form a nearly straight line and the filter has less room to overshoot.

## Which bound does the code use?

Take the entire group **including its input history**. Let `A` be the largest absolute sample. Let `D` be the largest absolute value of `(c − b) − (b − a)` over consecutive triples, computed in binary32.

| Factor | Amplitude bound | Bound using the change in slope |
|---|---|---|
| 4× | 1.865 A | 1.001 A + 0.302 D |
| 2× | 2.308 A | 1.0002 A + 0.417 D |

For eligible groups the [header](../include/peakfold.h) first checks the amplitude bound. If that fails and `A` is below the current peak, it tries the second bound. Either bound at or below the current peak suffices to skip the filter outputs. Both tests preserve the samples needed for the next group.

The default group size is 64 frames. Groups shorter than eight frames are evaluated directly. A skip requires a positive peak valid for the current query. A single group starting from zero goes straight to the filter. All-zero windows are trivial. The numerical bounds apply only for `10⁻²⁰ ≤ A ≤ 16`.

## What Lean proves

For each phase, a filter row gives a weighted sum of real samples. The [12-entry](Bank12.lean) and [24-entry](Bank24.lean) banks represent the 4× and 2× filters. Each bank includes the delayed unit sample. The other rows come from rounding the [libebur128 filter convention](../NOTICE) to integers in units of 2⁻⁴⁰. The 24-entry Lean table uses an additional common factor of 28 to clear denominators. Divide its reported linear forms by 28 × 2⁴⁰ and the 12-entry forms by 2⁴⁰.

[Peakfold.certify](Peakfold.lean) establishes the exact largest absolute response across all phases and all real inputs with magnitude at most one and absolute second differences at most `t`. The two banks cover five and nine intervals respectively, spanning 0 through 4. Larger `t` cannot further relax the constraints because the second-difference weights are 1, −2 and 1.

1. Split each filter row into weights on samples and weights on second differences. The triangle inequality gives a line in `t`.
2. Check that each phase's line lies below the proposed maximum at both endpoints. Linearity extends that inequality across the interval.
3. Exhibit inputs attaining the maximum for one phase at the endpoints. Mixing the inputs interpolates both the constraint and the response, proving attainability throughout.

The code needs only upper bounds. It uses the amplitude bound and an inflated first line of the curve. The underlying decomposition still gives an upper bound beyond the interval where it is sharp.

## Where floating point enters

[Transfer.lean](Transfer.lean) proves that a skip preserves the maximum **provided** the following conditions hold.

- Every exact second difference has magnitude at most `D + A/100000`.
- The rounded output differs from the exact response of the fixed-point table by at most `A/100000`.
- The evaluated bound is at least the corresponding rational ceiling below.

[Margins.lean](Margins.lean) checks the ceilings for every phase under these assumptions.

| Factor | Amplitude ceiling | Ceiling using the change in slope |
|---|---|---|
| 4× | 1.86499 A | 1.00099 A + 0.30199 D |
| 2× | 2.30799 A | 1.00019 A + 0.41699 D |

The following error estimates are separate from the Lean proofs. Assume the arithmetic in the [usage guide](../README.md). At initialization `pf_matches` requires every generated fractional tap to be within 2⁻⁴⁰ of its stored value in a binary64 comparison. A mismatch disables the skips. The filter then uses its generated coefficients directly.

- Allowing 2⁻³⁹ per tap for the comparison and coefficient difference costs at most 24 × 2⁻³⁹ A. The sum of absolute products is below 2.31 A. With `v = 2⁻⁵³`, at most 48 ordered binary64 operations contribute at most `2.31 A × 48v/(1 − 48v) + 100 × 2⁻¹⁰²²`. The final cast adds at most `2.32 × 2⁻²⁴ A + 2⁻¹²⁶`. Together these fit within the response allowance.
- Each inner subtraction in binary32 costs at most `2 × 2⁻²⁴ A + 2⁻¹²⁶` and the outer subtraction at most `4.01 × 2⁻²⁴ A + 2⁻¹²⁶`. Their combined error fits the second-difference allowance. Taking the maximum preserves the bound.
- Rounding the positive constants, products and sum in binary64 costs less than `10⁻¹² (A + D)` for the second bound and `10⁻¹² A` for the first. The gap between the two tables covers that cost.

The proofs leave IEEE operations, the C implementation, compiler behavior and delay history outside their scope. They make no claim about an audio standard.

## Replay the checks

From the repository root with Python 3.10 or newer, run

```sh
python3 formal/certificates/check.py
python3 formal/certificates/guard.py
```

The first command checks the rational witnesses and prints the intervals and lines. The second compares all 60 reference coefficients in the header against the two JSON tables. To check the generated Lean sources in a clean disposable checkout, run the following commands. The generator rewrites both banks, the margins and the audit. Expect an empty diff.

```sh
python3 -B formal/certificates/to_lean.py
git diff --exit-code -- formal/Bank12.lean formal/Bank24.lean formal/Margins.lean formal/Audit.lean
```

The proofs use Lean 4.19.0 with the [locked mathlib dependencies](lake-manifest.json). From the repository root, with Lake available and those dependencies provisioned, run

```sh
cd formal
lake build
lake env lean Audit.lean
```

[Audit.lean](Audit.lean) prints the axioms used by 21 declarations. Check for dependencies outside `propext`, `Classical.choice` and `Quot.sound`. The finite certificates use kernel reduction.

For background, see Adler and Monteiro on [parametric linear programming](https://link.springer.com/article/10.1007/BF01758841) and Rump on [floating-point summation and dot products](https://link.springer.com/article/10.1007/s10543-011-0342-4).
