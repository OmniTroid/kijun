import Cxx.Sema.Types
import Cxx.Eval.Machine
/-! Properties of class layout (`Cxx.classLayout`, [class.mem.general]/24, [basic.align])
and of the order on pointers into one object (`Cxx.Eval.firstLess`, [expr.rel]/4). -/
namespace Classes
open Cxx

/-- Rounding up to an alignment never moves backwards. -/
theorem alignUp_ge (x a : Nat) : x ≤ alignUp x a := by
  unfold alignUp
  split
  · exact Nat.le_refl x
  · rename_i h
    have ha : 0 < a := by
      cases a with
      | zero => simp at h
      | succ n => exact Nat.succ_pos n
    have h1 := Nat.div_add_mod' (x + a - 1) a
    have h2 := Nat.mod_lt (x + a - 1) ha
    generalize (x + a - 1) / a * a = q at h1 ⊢
    generalize (x + a - 1) % a = r at h1 h2
    omega

/-- The rounded offset satisfies the alignment. -/
theorem alignUp_dvd (x a : Nat) (ha : 0 < a) : a ∣ alignUp x a := by
  unfold alignUp
  have : (a == 0) = false := by
    cases a with
    | zero => exact absurd ha (Nat.lt_irrefl 0)
    | succ n => rfl
  simp only [this]
  exact Nat.dvd_mul_left a _

/-- The padding inserted before a member is less than its alignment. -/
theorem alignUp_lt (x a : Nat) (ha : 0 < a) : alignUp x a < x + a := by
  unfold alignUp
  have : (a == 0) = false := by
    cases a with
    | zero => exact absurd ha (Nat.lt_irrefl 0)
    | succ n => rfl
  simp only [this, Bool.false_eq_true, ↓reduceIte]
  have h1 := Nat.div_mul_le_self (x + a - 1) a
  generalize (x + a - 1) / a * a = q at h1 ⊢
  omega

/-- Moving a member past the empty subobjects of its class placed before never moves it back. -/
theorem avoidEmpty_ge (placed mine : List (Nat × Lookup.ClassId)) (a : Nat) :
    ∀ (fuel o : Nat), o ≤ avoidEmpty placed mine a fuel o
  | 0, o => by simp [avoidEmpty]
  | fuel + 1, o => by
    simp only [avoidEmpty]
    split
    · exact Nat.le_trans (Nat.le_add_right o a) (avoidEmpty_ge placed mine a fuel (o + a))
    · exact Nat.le_refl o

/-- It moves in steps of the alignment, so an aligned offset stays aligned. -/
theorem avoidEmpty_dvd (placed mine : List (Nat × Lookup.ClassId)) (a : Nat) :
    ∀ (fuel o : Nat), a ∣ o → a ∣ avoidEmpty placed mine a fuel o
  | 0, o, h => by simpa [avoidEmpty] using h
  | fuel + 1, o, h => by
    simp only [avoidEmpty]
    split
    · exact avoidEmpty_dvd placed mine a fuel (o + a) (Nat.dvd_add h (Nat.dvd_refl a))
    · exact h

/-- A member that is not a bit-field starts at or after the end of the fields before it, so
members do not overlap and later members have higher addresses ([class.mem.general]/24,
note). (S77: aligned to the larger of its type's alignment and its alignment-specifiers', `Field.align`.) -/
theorem fieldStep_offset (t : Target) (L : Layouts) (cur al : Nat) (offs : List Nat) (emp : List (Nat × Lookup.ClassId))
    (f : Field) (hw : f.width = none) :
    let a := max (L.sizeAlign t f.ty).2 f.align
    let o := avoidEmpty emp (L.emptiesOf t f.ty) a (emp.length + 1) (alignUp ((cur + 7) / 8) a)
    let r := fieldStep t L (cur, al, offs, emp) f
    r.2.2.1 = offs ++ [o] ∧ (cur + 7) / 8 ≤ o ∧ r.1 = (o + (L.sizeAlign t f.ty).1) * 8 := by
  simp only [fieldStep, hw, true_and, and_true]
  exact Nat.le_trans (alignUp_ge _ _) (avoidEmpty_ge _ _ _ _ _)

/-- Its offset satisfies its alignment (S77: the larger of its type's and its alignment-specifiers', `fieldStep_offset`'s `a`). -/
theorem fieldStep_aligned (t : Target) (L : Layouts) (cur : Nat) (emp : List (Nat × Lookup.ClassId)) (f : Field)
    (h : 0 < max (L.sizeAlign t f.ty).2 f.align) :
    max (L.sizeAlign t f.ty).2 f.align ∣ avoidEmpty emp (L.emptiesOf t f.ty) (max (L.sizeAlign t f.ty).2 f.align) (emp.length + 1)
      (alignUp ((cur + 7) / 8) (max (L.sizeAlign t f.ty).2 f.align)) :=
  avoidEmpty_dvd _ _ _ _ _ (alignUp_dvd _ _ h)

/-- The bit where a bit-field of width `w`, `0 < w ≤ u`, starts after bit `cur`, in storage units
of `u` bits. -/
def bitStart (cur w u : Nat) : Nat := if cur / u == (cur + w - 1) / u then cur else alignUp cur u

/-- `fieldStep` places a bit-field at `bitStart`, with units of the alignment of its type (S82: one no wider than its type's size
in bits). -/
theorem fieldStep_bit (t : Target) (L : Layouts) (cur al : Nat) (offs : List Nat) (emp : List (Nat × Lookup.ClassId))
    (f : Field) (w : Nat) (hw : f.width = some w) (h0 : 0 < w) (ha : f.align = 0)
    (hn : w ≤ 8 * (L.sizeAlign t f.ty).1) :
    (fieldStep t L (cur, al, offs, emp) f).1 = bitStart cur w (8 * (L.sizeAlign t f.ty).2) + w := by
  obtain ⟨w', rfl⟩ : ∃ w', w = w' + 1 := ⟨w - 1, by omega⟩
  have hn' : ¬ (8 * (L.sizeAlign t f.ty).1 < w' + 1) := by omega
  simp only [fieldStep, hw, bitStart, ha, Nat.max_zero, hn', ↓reduceIte]

/-- [class.bit]/1 under the target's policy: a bit-field starts at or after the fields before
it and lies within one storage unit, an aligned unit of the size of its type (here its
alignment), so it does not straddle a boundary of one. -/
theorem bitStart_unit (cur w u : Nat) (h0 : 0 < w) (hu : w ≤ u) :
    cur ≤ bitStart cur w u ∧ bitStart cur w u / u = (bitStart cur w u + w - 1) / u := by
  unfold bitStart
  by_cases h : cur / u = (cur + w - 1) / u
  · simp [h]
  · have hb : (cur / u == (cur + w - 1) / u) = false := by simp [h]
    simp only [hb, Bool.false_eq_true, ↓reduceIte]
    refine ⟨alignUp_ge _ _, ?_⟩
    have hpos : 0 < u := by omega
    obtain ⟨k, hk⟩ := alignUp_dvd cur u hpos
    rw [hk]
    have e1 : u * k / u = k := Nat.mul_div_cancel_left k hpos
    have e2 : (u * k + w - 1) / u = k := by
      have : u * k + w - 1 = u * k + (w - 1) := by omega
      rw [this, Nat.mul_add_div hpos, Nat.div_eq_of_lt (by omega)]
      simp
    rw [e1, e2]

/-- Placing a field never lowers the alignment. -/
theorem fieldStep_align_ge (t : Target) (L : Layouts) (cur al : Nat) (offs : List Nat) (emp : List (Nat × Lookup.ClassId))
    (f : Field) : al ≤ (fieldStep t L (cur, al, offs, emp) f).2.1 := by
  simp only [fieldStep]
  split
  · exact Nat.le_max_left _ _
  · exact Nat.le_refl _
  · split
    · exact Nat.le_max_left _ _
    · cases hn : f.named <;> simp [Nat.le_max_left]

/-- The alignment of a class is at least 1 and at least that of each member placed so far. -/
theorem fold_align_pos (t : Target) (L : Layouts) :
    ∀ (fs : List Field) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)), 1 ≤ acc.2.1 →
      1 ≤ (fs.foldl (fieldStep t L) acc).2.1
  | [], _, h => h
  | f :: fs, (cur, al, offs, emp), h => by
    simp only [List.foldl]
    apply fold_align_pos t L fs
    exact Nat.le_trans h (fieldStep_align_ge t L cur al offs emp f)

/-- Placing a base class never lowers the alignment (`baseStep`). -/
theorem baseStep_align_ge (L : Layouts) (acc : Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat))
    (kb : Nat × Lookup.ClassId) : acc.2.1 ≤ (baseStep L acc kb).2.1 := by
  obtain ⟨ds, al, sz, emp, offs⟩ := acc
  unfold baseStep
  cases L.cls? kb.2 with
  | none => exact Nat.le_refl _
  | some b =>
    simp only
    split <;> exact Nat.le_max_left _ _

theorem fold_bases_align_pos (L : Layouts) :
    ∀ (bs : List (Nat × Lookup.ClassId)) (acc : Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat)),
      1 ≤ acc.2.1 → 1 ≤ (bs.foldl (baseStep L) acc).2.1
  | [], _, h => h
  | b :: bs, acc, h => by
    simp only [List.foldl]
    exact fold_bases_align_pos L bs _ (Nat.le_trans h (baseStep_align_ge L acc b))

/-- [class.pre]/7 (note): a complete object of class type has nonzero size. -/
theorem classLayout_size_pos (t : Target) (L : Layouts) (id : Lookup.ClassId) (fs : List Field) (std : Bool)
    (bases : List Lookup.ClassId) (pod : Bool) (dyn : Bool) (vb : List Nat) :
    1 ≤ (classLayout t L id fs std bases pod dyn vb).size := by
  have h : ∀ x a, 1 ≤ alignUp (max x 1) a := fun x a => Nat.le_trans (Nat.le_max_right _ 1) (alignUp_ge _ _)
  exact h _ _

/-- [expr.sizeof]/2: the size includes the padding for an array of the class: it is a
multiple of the alignment. -/
theorem classLayout_size_dvd (t : Target) (L : Layouts) (id : Lookup.ClassId) (fs : List Field) (std : Bool)
    (bases : List Lookup.ClassId) (pod : Bool) (dyn : Bool) (vb : List Nat) :
    (classLayout t L id fs std bases pod dyn vb).align ∣ (classLayout t L id fs std bases pod dyn vb).size := by
  have h : ∀ x a, max 1 a ∣ alignUp (max x 1) (max 1 a) := fun x a =>
    alignUp_dvd _ _ (Nat.lt_of_lt_of_le Nat.zero_lt_one (Nat.le_max_left 1 a))
  exact h _ _

/-- The order on paths is antisymmetric: if the first difference makes `a` the smaller,
it makes `b` the larger ([expr.rel]/5 needs the two results to agree). -/
theorem firstLess_swap : ∀ (a b : List Nat) (v : Bool), Eval.firstLess a b = some v → Eval.firstLess b a = some (!v)
  | [], _, _, h => by simp [Eval.firstLess] at h
  | _ :: _, [], _, h => by simp [Eval.firstLess] at h
  | x :: xs, y :: ys, v, h => by
    unfold Eval.firstLess at h ⊢
    by_cases hxy : x = y
    · subst hxy
      simp at h ⊢
      exact firstLess_swap xs ys v h
    · have h1 : (x == y) = false := beq_eq_false_iff_ne.mpr hxy
      have h2 : (y == x) = false := beq_eq_false_iff_ne.mpr (fun e => hxy e.symm)
      rw [h1] at h
      rw [h2]
      simp at h ⊢
      subst h
      rcases Nat.lt_or_gt_of_ne hxy with hlt | hgt
      · simp [hlt, Nat.lt_asymm hlt]
      · simp [hgt, Nat.lt_asymm hgt]

/-- A path is not less than itself. -/
theorem firstLess_self : ∀ (a : List Nat), Eval.firstLess a a = none
  | [] => rfl
  | x :: xs => by simp [Eval.firstLess, firstLess_self xs]

end Classes
