import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! A `dynamic_cast` whose result is the operand or its implicit conversion, checked by [basic.life]/7, /8 and
[expr.dynamic.cast]/7, and objects in the storage of array new-expressions of unsigned char (S75; MODEL.md 9.1's S75 [D] and
[I]s, 9.4's S75 [I]). The cheap properties:

- `kids_dynCheck`, `seq_dynCheck`, `constPtr_dynCheck`, `constPath_dynCheck`, `whyNot_dynCheck`: the node the machine checks is
  its operand to the walkers, the sequencing step and constant evaluation, so every constant evaluation is unchanged.
- `dynOperand_null`: the check passes the null pointer value ([expr.dynamic.cast]/4, /6); `dynLife_ok`: an object within its
  lifetime whose allocation records no construction state (no ended lifetime, no vacant place, no union on its path) passes.
- `storageBaseAlign_old`: the alignment the policy guarantees of a storage root's start is S74's for every allocation that is not
  an array new-expression's array; `storageBaseAlign_noCookie`: an array new-expression's array without array allocation
  overhead is aligned as the allocation function's result is.
- `pow2Floor_pos`, `pow2Floor_le`, `pow2Floor_pow`, `pow2Floor_ge`, `draftCharArrayAlign_dvd`: the draft's guarantee for arrays of
  char and unsigned char ([expr.new]'s amount-of-space paragraph, `draftCharArrayAlign`) is a power of two dividing the policy's
  alignment for every size, on every implementation whose strictest fundamental alignment is at most the default new alignment;
  `alignCase_draft`: for every object with fundamental alignment that fits in the array, the policy's alignment verdict is the
  one the draft's guarantee gives, so no program's definedness rests on the policy where the draft guarantees it.
- `viewArrayBad_old`: off allocation function calls' storage and array new-expressions' arrays, `viewChoose` refuses exactly the
  arrays it refused before S75. -/
namespace Cxx

theorem kids_dynCheck (c : Lookup.ClassId) (g : Bool) (a : TExpr) : (TExpr.dynCheck c g a).kids = [a] := rfl

theorem seq_dynCheck (o : Seq) (f : Nat) (c : Lookup.ClassId) (g : Bool) (a : TExpr) :
    Sequencing.expr o (f + 1) (TExpr.dynCheck c g a) = TExpr.dynCheck c g (Sequencing.expr o f a) := by
  simp [Sequencing.expr]

namespace Elab

theorem constPtr_dynCheck (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    constPtr t L consts (.dynCheck c g p) = constPtr t L consts p := by
  rw [constPtr]

theorem constPath_dynCheck (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    constPath t L consts (.refGlv (.dynCheck c g p)) = constPath t L consts (.refGlv p) := by
  rw [constPath, constPath, constPtr_dynCheck]

theorem whyNot_dynCheck (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    whyNot t L consts nu cw (fuel + 1) (.dynCheck c g p) = whyNot t L consts nu cw fuel p := by
  simp only [whyNot]

end Elab

namespace Eval

theorem dynOperand_null (cls : Lookup.ClassId) (glv : Bool) (s : State) :
    (dynOperand cls .null glv).run s = .ok .null s := by
  have h : (Ptr.null == Ptr.null) = true := rfl
  simp [dynOperand, h, pure, EStateM.pure, EStateM.run]

theorem stateOf_go_nil (L : Layouts) (a : Alloc) (hs : a.states = []) :
    ∀ (pre p : List Nat), stateOf.go L a pre p none = none := by
  intro pre p
  induction p generalizing pre with
  | nil => rfl
  | cons k rest ih => simp [stateOf.go, hs, ih]

theorem stateOf_nil (L : Layouts) (a : Alloc) (p : List Nat) (hs : a.states = []) : stateOf L a p = none := by
  unfold stateOf
  simp [hs, stateOf_go_nil L a hs]

theorem endedCase_nil (a : Alloc) (p : List Nat) (he : a.ended = []) : endedCase a p = none := by
  simp [endedCase, he]

/-- An object of the class within its lifetime, in an allocation that records no construction state, no ended lifetime, no
vacant place, and no union on its path: the check passes it. -/
theorem dynLife_ok (L : Layouts) (a : Alloc) (path : List Nat) (cls : Lookup.ClassId) (hl : a.live = true)
    (hn : a.noObj = false) (hty : unqual (L.typeAt a.ty path) = .classT cls) (he : a.ended = []) (hv : a.vacant = [])
    (hu : unionSteps L a.ty [] path = []) (hs : a.states = []) : dynLife L a path cls = .ok := by
  simp [dynLife, hl, hn, hty, endedCase_nil a path he, hv, hu, stateOf_nil L a path hs, hs]

/-- S74's alignment of a storage root's start, copied. -/
def S74.storageBaseAlign (t : Target) (L : Layouts) (al : Alloc) : Nat :=
  if al.call.isSome || (al.dynamic && !al.arrayNew) then al.storageAlign
  else (L.sizeAlign t al.ty).2

/-- (S77: for an allocation without an alignment its variable's alignment-specifiers give, `Alloc.declAlign`.) -/
theorem storageBaseAlign_old (t : Target) (L : Layouts) (al : Alloc) (h : (al.dynamic && al.arrayNew) = false)
    (hd : al.declAlign = 0) :
    storageBaseAlign t L al = S74.storageBaseAlign t L al := by
  unfold storageBaseAlign S74.storageBaseAlign
  by_cases hc : (al.call.isSome || (al.dynamic && !al.arrayNew)) = true
  · simp only [hc, ite_true]
  · simp only [hc, ite_false, h, Bool.false_eq_true, hd, Nat.max_zero]

theorem storageBaseAlign_noCookie (t : Target) (L : Layouts) (al : Alloc) (hc : al.call = none) (hd : al.dynamic = true)
    (ha : al.arrayNew = true) (hk : al.cookie = 0) : storageBaseAlign t L al = al.storageAlign := by
  simp [storageBaseAlign, hc, hd, ha, hk]

theorem pow2Floor_pos : ∀ n, 0 < pow2Floor n
  | 0 => by simp [pow2Floor]
  | 1 => by simp [pow2Floor]
  | n + 2 => by
    rw [pow2Floor]
    have := pow2Floor_pos ((n + 2) / 2)
    omega
decreasing_by omega

theorem pow2Floor_le : ∀ n, 0 < n → pow2Floor n ≤ n
  | 0 => by intro h; omega
  | 1 => by intro; simp [pow2Floor]
  | n + 2 => by
    intro _
    rw [pow2Floor]
    have := pow2Floor_le ((n + 2) / 2) (by omega)
    omega
decreasing_by omega

theorem pow2Floor_pow : ∀ n, ∃ k, pow2Floor n = 2 ^ k
  | 0 => ⟨0, by simp [pow2Floor]⟩
  | 1 => ⟨0, by simp [pow2Floor]⟩
  | n + 2 => by
    obtain ⟨k, hk⟩ := pow2Floor_pow ((n + 2) / 2)
    exact ⟨k + 1, by rw [pow2Floor, hk, Nat.pow_succ]; omega⟩
decreasing_by omega

/-- Every power of two no greater than `n` is no greater than `pow2Floor n`. -/
theorem pow2Floor_ge : ∀ n j, 2 ^ j ≤ n → 2 ^ j ≤ pow2Floor n
  | 0, j => by intro h; have := Nat.one_le_two_pow (n := j); omega
  | 1, j => by
    intro h
    have : j = 0 := by
      cases j with
      | zero => rfl
      | succ j => have := Nat.one_le_two_pow (n := j); rw [Nat.pow_succ] at h; omega
    subst this; simp [pow2Floor]
  | n + 2, j => by
    intro h
    rw [pow2Floor]
    cases j with
    | zero => have := pow2Floor_pos ((n + 2) / 2); rw [Nat.pow_zero]; omega
    | succ j =>
      have h2 : 2 ^ j ≤ (n + 2) / 2 := by rw [Nat.pow_succ] at h; omega
      have := pow2Floor_ge ((n + 2) / 2) j h2
      rw [Nat.pow_succ]; omega
decreasing_by all_goals omega

theorem pow_dvd_of_le {i j : Nat} (h : 2 ^ i ≤ 2 ^ j) : 2 ^ i ∣ 2 ^ j :=
  Nat.pow_dvd_pow 2 ((Nat.pow_le_pow_iff_right (by decide)).mp h)

/-- The draft's guarantee for an array of char or unsigned char of `n` bytes divides the default new alignment, for every
strictest fundamental alignment `mf` of at most it (x86-64 Linux 16, arm64 Darwin 8): the policy's start (`Alloc.storageAlign`,
16 or a larger alignment argument) is aligned at least as the draft requires. -/
theorem draftCharArrayAlign_dvd (mf n : Nat) (hmf : mf ≤ defaultNewAlignment) : draftCharArrayAlign mf n ∣ defaultNewAlignment := by
  unfold draftCharArrayAlign
  by_cases hn : n = 0
  · simp [hn]
  · simp only [hn, beq_iff_eq, ite_false]
    obtain ⟨k, hk⟩ := pow2Floor_pow mf
    have hle : pow2Floor mf ≤ 16 := by
      by_cases h0 : mf = 0
      · subst h0; simp [pow2Floor]
      · have := pow2Floor_le mf (by omega); simp [defaultNewAlignment] at hmf; omega
    have hd : pow2Floor mf ∣ 16 := by
      rw [hk]; rw [hk] at hle
      exact pow_dvd_of_le (j := 4) (by simpa using hle)
    have hmin : min (pow2Floor mf) (pow2Floor n) ∣ pow2Floor mf := by
      obtain ⟨k2, hk2⟩ := pow2Floor_pow n
      rw [hk, hk2]
      by_cases hkk : 2 ^ k ≤ 2 ^ k2
      · rw [Nat.min_eq_left hkk]; exact Nat.dvd_refl _
      · rw [Nat.min_eq_right (by omega)]; exact pow_dvd_of_le (by omega)
    exact Nat.dvd_trans hmin (by simpa [defaultNewAlignment] using hd)

theorem alignCase_ge (base algn s : Nat) (ha : 0 < algn) (hb : algn ≤ base) :
    alignCase base algn s = if s % algn != 0 then 1 else 0 := by
  unfold alignCase
  have hm : min base algn = algn := Nat.min_eq_right hb
  simp only [hm]
  have h0 : (algn != 0) = true := by simp; omega
  have h1 : ¬ algn > base := by omega
  by_cases hs : (s % algn != 0) = true
  · simp [h0, hs]
  · simp only [h0, Bool.true_and, hs, ite_false, h1]

/-- For an object of alignment `2 ^ j` with fundamental alignment (at most `mf`) at offset `s` of an array new-expression's
array of char or unsigned char of `n` bytes without array allocation overhead, within it, the policy's verdict
(`alignCase` on `storageBaseAlign`) is the one the draft's guarantee gives: the policy decides no case the draft decides. -/
theorem alignCase_draft (t : Target) (L : Layouts) (al : Alloc) (mf n s j : Nat) (hc : al.call = none)
    (hd : al.dynamic = true) (ha : al.arrayNew = true) (hk : al.cookie = 0) (hmf : mf ≤ defaultNewAlignment)
    (hj : 2 ^ j ≤ mf) (hfit : s + 2 ^ j ≤ n) :
    alignCase (storageBaseAlign t L al) (2 ^ j) s = alignCase (draftCharArrayAlign mf n) (2 ^ j) s := by
  have hpos : 0 < 2 ^ j := Nat.two_pow_pos j
  have hp : 2 ^ j ≤ storageBaseAlign t L al := by
    rw [storageBaseAlign_noCookie t L al hc hd ha hk]
    simp [Alloc.storageAlign, defaultNewAlignment] at hmf ⊢
    omega
  have hq : 2 ^ j ≤ draftCharArrayAlign mf n := by
    unfold draftCharArrayAlign
    have hn : (n == 0) = false := by simp; omega
    simp only [hn, ite_false, Bool.false_eq_true]
    exact Nat.le_min.mpr ⟨pow2Floor_ge mf j hj, pow2Floor_ge n j (by omega)⟩
  rw [alignCase_ge _ _ _ hpos hp, alignCase_ge _ _ _ hpos hq]

/-- S74's refusal of an array of unsigned char by `viewChoose`, copied. -/
def S74.viewArrayBad (bl : Alloc) : Bool :=
  !bl.live || bl.const || bl.call.isSome || bl.reuses.isSome || bl.reusedBy.isSome || bl.dynamic

theorem viewArrayBad_old (bl : Alloc) (hc : bl.call = none) (hd : bl.dynamic = false) :
    viewArrayBad bl = S74.viewArrayBad bl := by
  simp [viewArrayBad, S74.viewArrayBad, hc, hd]

end Eval
end Cxx
