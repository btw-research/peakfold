import Mathlib.Data.Real.Basic
import Mathlib.Tactic.Linarith
import Mathlib.Tactic.FieldSimp
import Mathlib.Tactic.Ring

/-!
# Exact worst-case peak from amplitude and curvature

An integer tap vector acts on a signal over the reals. We certify a whole
interval of curvature ratios with two endpoint waves and one dual witness
per phase. No correctness premise about a linear programming solver.
-/
namespace Peakfold

abbrev Signal := ℕ → ℝ
abbrev Taps := List ℤ

def shift {α : Type} (x : ℕ → α) (i : ℕ) := x (i + 1)

def bend (x : Signal) (i : ℕ) := x i - 2 * x (i + 1) + x (i + 2)

def response : Taps → Signal → ℝ
  | [], _ => 0
  | h :: r, x => h * x 0 + response r (shift x)

def cost : Taps → ℤ
  | [] => 0
  | h :: r => |h| + cost r

def plus : Taps → Taps → Taps
  | [], r => r
  | h :: l, [] => h :: l
  | h :: l, k :: r => (h + k) :: plus l r

/-- Stencil transpose applied to the curvature prices. -/
def transpose (w : Taps) : Taps :=
  plus w (0 :: plus (w.map (fun j => (-2:ℤ) * j)) (0 :: w))

theorem plus_resp (a b : Taps) (x : Signal) :
    response (plus a b) x = response a x + response b x := by
  induction a generalizing b x with
  | nil => simp [response, plus]
  | cons h r ih =>
    cases b with
    | nil => simp [response, plus]
    | cons k s =>
      simp only [plus, response, Int.cast_add, ih]
      ring

theorem scale (a : Taps) (x : Signal) (d : ℤ) :
    response (a.map (fun j => d * j)) x = d * response a x := by
  induction a generalizing x with
  | nil => simp [response]
  | cons h r ih =>
    simp only [List.map_cons, response, Int.cast_mul, ih]
    ring

def mix (s : ℝ) (x y : Signal) : Signal := fun i => (1-s)*x i + s*y i

theorem mix_resp (a : Taps) (x y : Signal) (s : ℝ) :
    response a (mix s x y) = (1-s)*response a x + s*response a y := by
  induction a generalizing x y with
  | nil => simp [response]
  | cons h r ih =>
    rw [response, response, response]
    change (h:ℝ) * ((1-s)*x 0+s*y 0) + response r (mix s (shift x) (shift y)) = _
    rw [ih]
    ring

theorem bend_resp (a : Taps) (x : Signal) :
    response a (bend x) = response a x - 2*response a (shift x) +
      response a (shift (shift x)) := by
  induction a generalizing x with
  | nil => simp [response]
  | cons h r ih =>
    simp only [response]
    rw [show shift (bend x) = bend (shift x) from rfl, ih]
    simp only [bend, shift]
    ring

theorem dual_identity (a w : Taps) (x : Signal) :
    response (plus a (transpose w)) x = response a x + response w (bend x) := by
  rw [plus_resp, bend_resp]
  simp only [transpose, plus_resp, response, scale, Int.cast_zero, Int.cast_neg,
    Int.cast_ofNat]
  ring

def Within (n : ℕ) (x : Signal) (a : ℝ) :=
  ∀ i, i < n → |x i| ≤ a

def Fits (n : ℕ) (t : ℝ) (x : Signal) :=
  Within n x 1 ∧ Within (n-2) (bend x) t

theorem price (a : Taps) (x : Signal) (A : ℝ) (hx : Within a.length x A) :
    |response a x| ≤ cost a * A := by
  induction a generalizing x with
  | nil => simp [response, cost]
  | cons h r ih =>
    have h0 := hx 0 (by simp)
    have hr : Within r.length (shift x) A := fun i hi => hx (i+1) (by simpa using hi)
    rw [response, cost, Int.cast_add, add_mul, Int.cast_abs]
    refine (abs_add_le _ _).trans (add_le_add ?_ (ih _ hr))
    rw [abs_mul]
    exact mul_le_mul_of_nonneg_left h0 (abs_nonneg _)

/-- The integer equality is a local check on the taps. -/
abbrev Dual (n : ℕ) (h a w : Taps) :=
  a.length = n ∧ w.length = n-2 ∧ plus a (transpose w) = h

theorem upper {n : ℕ} {h a w : Taps} {x : Signal} {t : ℝ}
    (cert : Dual n h a w) (hx : Fits n t x) :
    |response h x| ≤ (cost a:ℝ) + (cost w:ℝ) * t := by
  obtain ⟨ha, hw, rfl⟩ := cert
  have hs := price a x 1 (by rw [ha]; exact hx.1)
  have ht := price w (bend x) t (by rw [hw]; exact hx.2)
  rw [dual_identity]
  rw [mul_one] at hs
  exact (abs_add_le _ _).trans (add_le_add hs ht)

def idot : Taps → (ℕ → ℤ) → ℤ
  | [], _ => 0
  | h :: r, x => h*x 0 + idot r (shift x)

def wave (s : Taps) (i : ℕ) : ℤ := s[i]?.getD 0
noncomputable def normWave (s : Taps) (d : ℤ) : Signal := fun i => (wave s i:ℝ) / d

theorem scale_dot (h : Taps) (x : ℕ → ℤ) (d : ℤ) :
    response h (fun i => (x i:ℝ)/d) = (idot h x:ℝ)/d := by
  induction h generalizing x with
  | nil => simp [response, idot]
  | cons a h ih =>
    rw [response, idot]
    change (a:ℝ)*((x 0:ℝ)/d) + response h (fun i => ((shift x) i:ℝ)/d) = _
    rw [ih, Int.cast_add, Int.cast_mul]
    ring

abbrev Endpoint (n : ℕ) (h wavelet : Taps) (u v p q : ℤ) :=
  0 < q ∧
  (∀ i : Fin n, |wave wavelet i| ≤ q) ∧
  (∀ i : Fin (n-2), |wave wavelet i - 2 * wave wavelet (i.val+1) +
                        wave wavelet (i.val+2)| ≤ p) ∧
  idot h (wave wavelet) = u*q + v*p

def line (u v : ℤ) (t : ℝ) := (u:ℝ) + v*t
noncomputable def atRatio (p q : ℤ) : ℝ := (p:ℝ)/q

theorem endpoint {n : ℕ} {h s : Taps} {u v p q : ℤ}
    (c : Endpoint n h s u v p q) :
    Fits n (atRatio p q) (normWave s q) ∧
    response h (normWave s q) = line u v (atRatio p q) := by
  obtain ⟨hp, ha, hb, hz⟩ := c
  have hq : (0:ℝ) < q := by exact_mod_cast hp
  refine ⟨⟨?_, ?_⟩, ?_⟩
  · intro i hi
    rw [normWave, abs_div, abs_of_pos hq, div_le_iff₀ hq, one_mul]
    exact_mod_cast ha ⟨i,hi⟩
  · intro i hi
    have hh : |(wave s i:ℝ) - 2 * (wave s (i+1):ℝ) + (wave s (i+2):ℝ)| ≤ (p:ℝ) := by
      exact_mod_cast hb ⟨i,hi⟩
    unfold bend normWave atRatio
    rw [← mul_div_assoc, ← sub_div, ← add_div, abs_div, abs_of_pos hq]
    exact div_le_div_of_nonneg_right hh hq.le
  · unfold normWave line atRatio
    rw [scale_dot, hz, Int.cast_add, Int.cast_mul, Int.cast_mul]
    field_simp

theorem weighted_abs {x y X Y s : ℝ} (hx : |x| ≤ X) (hy : |y| ≤ Y)
    (hl : 0 ≤ s) (hu : s ≤ 1) :
    |(1-s)*x + s*y| ≤ (1-s)*X + s*Y := by
  refine (abs_add_le _ _).trans ?_
  rw [abs_mul, abs_mul, abs_of_nonneg (sub_nonneg.mpr hu), abs_of_nonneg hl]
  exact add_le_add (mul_le_mul_of_nonneg_left hx (sub_nonneg.mpr hu))
    (mul_le_mul_of_nonneg_left hy hl)

theorem fits_mix {n : ℕ} {l r s : ℝ} {x y : Signal}
    (hl : 0 ≤ s) (hu : s ≤ 1) (hx : Fits n l x) (hy : Fits n r y) :
    Fits n ((1-s)*l+s*r) (mix s x y) := by
  constructor
  · intro i hi
    have h := weighted_abs (hx.1 i hi) (hy.1 i hi) hl hu
    unfold mix
    linarith
  · intro i hi
    rw [show bend (mix s x y) i = (1-s)*bend x i + s*bend y i from by
      simp only [mix, bend]
      ring]
    exact weighted_abs (hx.2 i hi) (hy.2 i hi) hl hu

theorem parameter {l r t : ℝ} (hl : l ≤ t) (hr : t ≤ r) :
    ∃ s : ℝ, 0 ≤ s ∧ s ≤ 1 ∧ t = (1-s)*l+s*r := by
  rcases (hl.trans hr).eq_or_lt with h | h
  · exact ⟨0, le_rfl, by norm_num, by linarith⟩
  · have hd := sub_pos.mpr h
    refine ⟨(t-l)/(r-l), div_nonneg (sub_nonneg.mpr hl) hd.le, ?_, ?_⟩
    · rw [div_le_iff₀ hd]
      linarith
    · field_simp
      ring

theorem line_mix (u v : ℤ) (s l r : ℝ) :
    line u v ((1-s)*l+s*r) = (1-s)*line u v l + s*line u v r := by
  unfold line
  ring

abbrev Positioned (u v a b p q : ℤ) :=
  0 < q ∧ a*q+b*p ≤ u*q+v*p

theorem positioned {u v a b p q : ℤ} (h : Positioned u v a b p q) :
    line a b (atRatio p q) ≤ line u v (atRatio p q) := by
  have hq : (0:ℝ) < q := by exact_mod_cast h.1
  have hz : (a:ℝ)*q + b*p ≤ (u:ℝ)*q + v*p := by exact_mod_cast h.2
  unfold atRatio line
  field_simp
  exact div_le_div_of_nonneg_right hz hq.le

/-- An entire interval is covered by one decomposition. -/
abbrev CapCert (n : ℕ) (h a w : Taps) (u v p q r d : ℤ) :=
  Dual n h a w ∧ Positioned u v (cost a) (cost w) p q ∧
    Positioned u v (cost a) (cost w) r d

def Caps (n : ℕ) (h : Taps) (u v p q r d : ℤ) :=
  ∀ (t : ℝ), atRatio p q ≤ t → t ≤ atRatio r d →
    ∀ x, Fits n t x → |response h x| ≤ line u v t

theorem cap {n : ℕ} {h a w : Taps} {u v p q r d : ℤ}
    (c : CapCert n h a w u v p q r d) : Caps n h u v p q r d := by
  intro t hl hr x hx
  have hh : |response h x| ≤ line (cost a) (cost w) t := upper c.1 hx
  refine hh.trans ?_
  obtain ⟨s, hs, hs', ht⟩ := parameter hl hr
  rw [ht, line_mix, line_mix]
  exact add_le_add
    (mul_le_mul_of_nonneg_left (positioned c.2.1) (sub_nonneg.mpr hs'))
    (mul_le_mul_of_nonneg_left (positioned c.2.2) hs)

/-- The maximum ranges over every listed phase and over all feasible real inputs.
The signs of output samples do not matter. -/
def Sharp (n : ℕ) (phases : List Taps) (u v p q r d : ℤ) :=
  ∀ (t : ℝ), atRatio p q ≤ t → t ≤ atRatio r d →
    (∀ h ∈ phases, ∀ x, Fits n t x → |response h x| ≤ line u v t) ∧
    ∃ h ∈ phases, ∃ x, Fits n t x ∧ response h x = line u v t

theorem certify {n : ℕ} {phases : List Taps} {h s₀ s₁ : Taps} {u v p q r d : ℤ}
    (hc : ∀ f ∈ phases, Caps n f u v p q r d)
    (hh : h ∈ phases)
    (lo : Endpoint n h s₀ u v p q)
    (hi : Endpoint n h s₁ u v r d) :
    Sharp n phases u v p q r d := by
  intro t hl hr
  refine ⟨fun f hf => hc f hf t hl hr, h, hh, ?_⟩
  obtain ⟨hl₀, hl₁⟩ := endpoint lo
  obtain ⟨hr₀, hr₁⟩ := endpoint hi
  obtain ⟨s, hs, hs', ht⟩ := parameter hl hr
  refine ⟨mix s (normWave s₀ q) (normWave s₁ d), ?_, ?_⟩
  · rw [ht]
    exact fits_mix hs hs' hl₀ hr₀
  · rw [mix_resp, hl₁, hr₁, ht, line_mix]

end Peakfold
