import Cxx.Eval.Const
/-! Placement new-expressions reusing a region of an object's storage for an object of another type or at an offset (S69;
[basic.life]/2, /9, /10, /11, [intro.object]/2, /3, /4, [basic.align]/1; MODEL.md 9.1's S69 [D] and [I]s). The cheap properties:

- `endedCase_old`, `endedCase_none`: without `Alloc.partly` entries, which only S69's reuses add, `endedCase` is S61's
  `endedAlong` (some false where an entry is at or above the path), so `checkEnded` and `checkLifetimeCall` decide as before.
- `killOne_old`, `killOne_regions`: the storage of an allocation without region allocations ends as before; with them, each
  region allocation ends with it ([basic.life]/2: its storage released).
- `regionFits_within`: an object `placeRegion` creates in a region lies within its storage root's storage.
- `alignCase_zero`, `alignCase_one`: [basic.align]/1: where `alignCase` accepts the address, it is aligned for the type for every
  address of the root's start the policy allows (a multiple of the base alignment, which the type's alignment divides); where it
  calls it undefined, it is misaligned for every such address.
- `regionSurvives_none`, `regionSurvives_provider`, `regionSurvives_keep`: the lifetimes the reuse ends are those of the objects
  overlapping the region that the new object is not nested within: without arrays providing storage and without a place it
  replaces every overlapped object ends; an array providing storage and the objects it is a subobject of keep theirs, and so do
  the objects at or above the place the new object replaces ([intro.object]/2, /3, /4).
- `overlapObjs_ended`, `overlapObjs_disjoint`, `exactObjs_outside`: the walks stop at an object whose lifetime ended and at one
  whose storage the region does not overlap (or, for the exact match, does not contain).
- `regionBase_pure`, `regionOf_none`: an allocation that is no region is its own storage root at offset 0, so [expr.eq]/4's
  comparison of two pointers into it is unchanged (`ptrCmp` adds the offsets, 0 for both).
- `reusedAlloc_reused`, `reusedAlloc_partly`: S62's reuse at a place removes S69's entries at or below it, as it removes
  `Alloc.ended`'s. -/
namespace Cxx

namespace Eval

theorem endedCase_none (a : Alloc) (p : List Nat) (h : endedAlong a p = false) : endedCase a p = none := by
  unfold endedCase
  have : a.ended.filter (·.isPrefixOf p) = [] := by
    unfold endedAlong at h
    simp only [List.filter_eq_nil_iff]
    intro x hx
    have := List.any_eq_false.mp h x hx
    simpa using this
  simp [this]

theorem endedCase_old (a : Alloc) (p : List Nat) (hp : a.partly = []) :
    endedCase a p = (if endedAlong a p then some false else none) := by
  by_cases h : endedAlong a p
  · rw [if_pos h]
    unfold endedAlong at h
    obtain ⟨x, hx, hxp⟩ := List.any_eq_true.mp h
    have hm : x ∈ a.ended.filter (·.isPrefixOf p) := List.mem_filter.mpr ⟨hx, hxp⟩
    unfold endedCase
    cases hl : a.ended.filter (·.isPrefixOf p) with
    | nil => rw [hl] at hm; simp at hm
    | cons y ys => simp [hp]
  · rw [if_neg h]
    exact endedCase_none a p (by simpa using h)

theorem killOne_old (arr : Array Alloc) (i : Nat) (a : Alloc) (h : arr[i]? = some a) (hr : a.regions = [])
    (hb : a.around = none) : killOne arr i = arr.set! i { a with live := false } := by
  simp [killOne, h, hr, hb]

theorem killOne_regions (arr : Array Alloc) (i : Nat) (a : Alloc) (h : arr[i]? = some a) (hb : a.around = none) :
    killOne arr i = a.regions.foldl killRegion (arr.set! i { a with live := false }) := by
  unfold killOne
  rw [h]
  simp [hb]

theorem regionFits_within (total s size : Nat) (h : regionFits total s size = true) : s + size ≤ total := by
  simpa [regionFits] using h

theorem alignCase_zero (base algn s k : Nat) (h : alignCase base algn s = 0) (ha : 0 < algn) (hd : algn ∣ base) :
    algn ∣ k * base + s := by
  unfold alignCase at h
  dsimp only at h
  by_cases h1 : (min base algn != 0 && s % min base algn != 0) = true
  · rw [if_pos h1] at h; exact absurd h (by decide)
  · rw [if_neg h1] at h
    by_cases h2 : algn > base
    · rw [if_pos h2] at h; exact absurd h (by decide)
    · have hg : min base algn = algn := Nat.min_eq_right (by omega)
      rw [hg] at h1
      have hs : s % algn = 0 := by
        simp only [bne_iff_ne, ne_eq, Bool.and_eq_true, decide_eq_true_eq, not_and, Decidable.not_not] at h1
        exact h1 (by omega)
      exact Nat.dvd_add (Nat.dvd_trans hd (Nat.dvd_mul_left base k)) (Nat.dvd_of_mod_eq_zero hs)

theorem alignCase_one (base algn s k : Nat) (h : alignCase base algn s = 1)
    (hd : min base algn ∣ base) (hd2 : min base algn ∣ algn) : ¬ algn ∣ k * base + s := by
  unfold alignCase at h
  dsimp only at h
  have hs : ¬ min base algn ∣ s := by
    intro hds
    have h0 : s % min base algn = 0 := Nat.mod_eq_zero_of_dvd hds
    have h1 : ¬ (min base algn != 0 && s % min base algn != 0) = true := by simp [h0]
    rw [if_neg h1] at h
    split at h <;> exact absurd h (by decide)
  intro hz
  apply hs
  have h3 : min base algn ∣ k * base + s := Nat.dvd_trans hd2 hz
  have h4 : min base algn ∣ k * base := Nat.dvd_trans hd (Nat.dvd_mul_left base k)
  exact (Nat.dvd_add_right h4).mp h3

theorem regionSurvives_none (x : Nat) (q : List Nat) : regionSurvives [] none x q = false := by
  simp [regionSurvives]

theorem regionSurvives_provider (providers : List (Nat × List Nat)) (keep : Option Loc) (x : Nat) (p q : List Nat)
    (hp : (x, p) ∈ providers) (hq : q.isPrefixOf p = true) : regionSurvives providers keep x q = true := by
  simp only [regionSurvives, Bool.or_eq_true, List.any_eq_true]
  exact Or.inl ⟨(x, p), hp, by simp [hq]⟩

theorem regionSurvives_keep (providers : List (Nat × List Nat)) (k : Loc) (q : List Nat)
    (hq : q.isPrefixOf k.path = true) : regionSurvives providers (some k) k.alloc q = true := by
  simp [regionSurvives, hq]

theorem overlapObjs_ended (t : Target) (L : Layouts) (al : Alloc) (s e f : Nat) (path : List Nat) (ty : Ty) (off : Nat)
    (part : Part) (h : endedAlong al path = true) : overlapObjs t L al s e (f + 1) path ty off part = .ok ([], false) := by
  simp [overlapObjs, h]

/-- S74: restated with the way the walk reaches the object (`Part`) and its size (`partSize`; for `Part.obj` the type's, as S69's). -/
theorem overlapObjs_disjoint (t : Target) (L : Layouts) (al : Alloc) (s e f : Nat) (path : List Nat) (ty : Ty) (off : Nat)
    (part : Part) (h : endedAlong al path = false) (hd : off + partSize t L part ty ≤ s ∨ e ≤ off) :
    overlapObjs t L al s e (f + 1) path ty off part = .ok ([], true) := by
  have : (decide (off + partSize t L part ty ≤ s) || decide (e ≤ off)) = true := by
    rcases hd with hd | hd <;> simp [hd]
  simp only [overlapObjs, h, Bool.false_eq_true, ite_false, this, ite_true]
  split <;> rfl

/-- S74: restated with `Part` and `partSize`. -/
theorem exactObjs_outside (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) (f : Nat) (path : List Nat) (ty : Ty)
    (off : Nat) (part : Part) (h : (decide (off ≤ s) && decide (e ≤ off + partSize t L part ty)) = false) :
    exactObjs t L s e same (f + 1) path ty off part = .ok [] := by
  simp only [exactObjs, h, Bool.not_false, ite_true]

/-- The storage root and offset `regionBase` gives for an allocation, as a pure function of it. -/
def Alloc.regionOf (al : Alloc) (a : Nat) : Nat × Nat :=
  match al.region with
  | some (r, off) => (r, off)
  | none => (a, 0)

theorem regionOf_none (al : Alloc) (a : Nat) (h : al.region = none) : al.regionOf a = (a, 0) := by
  simp [Alloc.regionOf, h]

theorem regionBase_pure (a : Nat) : regionBase a = (do pure ((← getAlloc a).regionOf a)) := by
  unfold regionBase Alloc.regionOf
  congr 1
  funext al
  cases al.region with
  | none => rfl
  | some x => cases x; rfl

theorem reusedAlloc_reused (a : Alloc) (p : List Nat) (i n : Nat) :
    (reusedAlloc a p i n).reused = a.reused.filter (fun q => !p.isPrefixOf q) := by
  simp [reusedAlloc]

theorem reusedAlloc_partly (a : Alloc) (p : List Nat) (i n : Nat) :
    (reusedAlloc a p i n).partly = a.partly.filter (fun q => !p.isPrefixOf q) := by
  simp [reusedAlloc]

end Eval
end Cxx
