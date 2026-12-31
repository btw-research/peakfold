import Peakfold

/-!
# From the integer template to a conservative screening test

Two error hypotheses isolate the floating point obligations. This file
checks the margins and the logic of skipping a block, conditional on those
hypotheses. It is not a semantics of C or of IEEE floating-point operations.
-/
namespace Peakfold

def Screen (n : ℕ) (Q α β : ℤ) (h : Taps) : Prop :=
  ∀ (x : Signal) (A D y : ℝ), 0 ≤ A → 0 ≤ D → Within n x A →
    Within (n-2) (bend x) (D + A/100000) →
    |y - response h x / Q| ≤ A/100000 →
    |y| ≤ (α * A + β * D) / 100000

abbrev ScreenCert (n : ℕ) (Q α β : ℤ) (h a w : Taps) :=
  Dual n h a w ∧ 0 < Q ∧
    100000 * cost a + cost w + Q ≤ α * Q ∧ 100000 * cost w ≤ β * Q

theorem screen {n : ℕ} {Q α β : ℤ} {h a w : Taps}
    (cert : ScreenCert n Q α β h a w) : Screen n Q α β h := by
  intro x A D y ha hd hx hb hy
  obtain ⟨⟨ea, ew, rfl⟩, pos, ca, cb⟩ := cert
  have hq : (0:ℝ) < Q := by exact_mod_cast pos
  have hα : 100000 * (cost a:ℝ) + (cost w:ℝ) + Q ≤ (α:ℝ) * Q := by exact_mod_cast ca
  have hβ : 100000 * (cost w:ℝ) ≤ (β:ℝ) * Q := by exact_mod_cast cb
  have pa := price a x A (by rw [ea]; exact hx)
  have pw := price w (bend x) (D+A/100000) (by rw [ew]; exact hb)
  have hp := (abs_add_le _ _).trans (add_le_add pa pw)
  rw [dual_identity] at hy
  have hm := (abs_add_le (y - (response a x + response w (bend x)) / Q)
    ((response a x + response w (bend x)) / Q))
  rw [sub_add_cancel, abs_div, abs_of_pos hq] at hm
  refine hm.trans ((add_le_add hy (div_le_div_of_nonneg_right hp hq.le)).trans ?_)
  have left := mul_le_mul_of_nonneg_right hα ha
  have right := mul_le_mul_of_nonneg_right hβ hd
  rw [add_comm, ← le_sub_iff_add_le, div_le_iff₀ hq]
  linarith

theorem skip {n : ℕ} {Q α β : ℤ} {h : Taps}
    (hs : Screen n Q α β h) (x : Signal) (A D y low eval : ℝ)
    (ha : 0 ≤ A) (hd : 0 ≤ D) (hx : Within n x A)
    (hb : Within (n-2) (bend x) (D + A/100000))
    (hy : |y - response h x / Q| ≤ A/100000)
    (he : (α * A + β * D) / 100000 ≤ eval) (hl : eval ≤ low) :
    max low |y| = low :=
  max_eq_left ((hs x A D y ha hd hx hb hy).trans (he.trans hl))

end Peakfold
