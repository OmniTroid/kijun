import Cxx.Eval.Const
import Formal.PadBits
/-! The padding of objects implicit object creation creates over bytes (S84; [obj.lifetime]/5, [intro.object]/13, [basic.indet]/1,
[basic.types.general]/2; MODEL.md 9.1's and 9.4's S84 entries). The cheap properties:

- `familyPadAt_root`: without region allocations in the family, a byte's padding state is the storage root's (`padAt`), as before
  S84; `padAt_fresh`: a region allocation just made (its padding state opaque, no range changed) knows no padding bit. -/
namespace Cxx.Eval

theorem familyPadAt_root (t : Target) (L : Layouts) (root : Alloc) (fam : List (Nat × Alloc)) (x : Nat)
    (h : ∀ p ∈ fam, p.2.region = none) : familyPadAt t L root fam x = padAt root x := by
  unfold familyPadAt
  rw [List.filterMap_eq_nil_iff.mpr]
  · rfl
  · intro p hp
    obtain ⟨i, b⟩ := p
    have hb : b.region = none := h (i, b) hp
    simp [hb]

theorem padAt_fresh (a : Alloc) (x : Nat) (h1 : a.pad = .opaque) (h2 : a.pads = []) : padAt a x = .opaque := by
  unfold padAt
  split
  · rfl
  · simp [h2, h1]

end Cxx.Eval
/-! Steps 3 to 5. -/
namespace Cxx.Repr

/-- S84: the padding states of S81 do not depend on the bit's position. -/
theorem bit_old (p : Pad) (hb : ∀ v, p ≠ .byte v) (j : Nat) : p.bit j = p.bit 0 := by
  cases p with
  | byte v => exact absurd rfl (hb v)
  | _ => rfl

theorem bit_wideStore (j : Nat) : Pad.wideStore.bit j = .opaque := rfl

theorem ofByte_zero : Pad.ofByte 0 = .zero := rfl

theorem ofByte_ne_zero (v : Nat) (h1 : 0 < v) (h2 : v < 256) : Pad.ofByte v = .byte v := by
  have : v % 256 = v := Nat.mod_eq_of_lt h2
  simp [Pad.ofByte, this]
  omega

/-- S84: a byte whose eight bits are padding bits in the state `.byte v` reads as the byte `v`. -/
theorem ofBits_byte : ∀ v, v < 256 → 0 < v → ofBits ((List.range 8).map fun j => (Pad.byte v).bit j) = .val v := by
  decide +kernel

end Cxx.Repr

namespace Cxx.Eval

/-- S84: a byte with no padding bit gets no padding state. -/
theorem padOfBits_none (bs : List (Option Repr.Bit)) (h : ∀ b ∈ bs, b = none) : padOfBits bs = none := by
  have : bs.filterMap id = [] := by
    rw [List.filterMap_eq_nil_iff]
    intro b hb
    simp [h b hb]
  simp [padOfBits, this]

/-- S84: padding bits over a byte whose value is `v` (every bit of it a padding bit of the created object) get `Pad.ofByte v`: `zero`
over a byte of value 0. -/
theorem padOfBits_val : ∀ v, v < 256 →
    padOfBits ((List.range 8).map fun j => some ((Repr.Byte.val v).bitAt j)) = some (Repr.Pad.ofByte v) := by
  decide +kernel

theorem padOfBits_zero : padOfBits ((List.range 8).map fun j => some ((Repr.Byte.val 0).bitAt j)) = some .zero := by
  decide

/-- S84: over an erroneous, indeterminate or not known byte, the old state. -/
theorem padOfBits_err : padOfBits ((List.range 8).map fun j => some (Repr.Byte.err.bitAt j)) = some .err := by decide
theorem padOfBits_indet : padOfBits ((List.range 8).map fun j => some (Repr.Byte.indet.bitAt j)) = some .indet := by decide
theorem padOfBits_opaque : padOfBits ((List.range 8).map fun j => some (Repr.Byte.opaque.bitAt j)) = some .opaque := by decide

/-- S84: the ranges `coalescePads` gives are not empty. -/
theorem coalescePads_lt (per : List (Nat × Repr.Pad)) : ∀ r ∈ coalescePads per, r.1 < r.2.1 := by
  induction per with
  | nil => intro r h; simp [coalescePads] at h
  | cons hd rest ih =>
    obtain ⟨y, q⟩ := hd
    intro r hr
    unfold coalescePads at hr
    cases hc : coalescePads rest with
    | nil => rw [hc] at hr; simp at hr; subst hr; simp
    | cons r0 more =>
      obtain ⟨lo, hi, q0⟩ := r0
      rw [hc] at hr
      have h0 := ih (lo, hi, q0) (by rw [hc]; simp)
      have hm : ∀ r ∈ more, r.1 < r.2.1 := fun r h => ih r (by rw [hc]; simp [h])
      simp only at hr h0
      split at hr
      · rename_i hb
        simp only [Bool.and_eq_true, beq_iff_eq] at hb
        cases hr with
        | head => simp; omega
        | tail _ h => exact hm r h
      · cases hr with
        | head => simp
        | tail _ h =>
          cases h with
          | head => simpa using h0
          | tail _ h => exact hm r h

/-- S84: every byte `createdPads` computes a padding state for is covered by a range with that state (`coalescePads`), so the
`setPads` of the ranges give it (`Formal/PadBits.lean`'s `padAt_latest`). -/
theorem coalescePads_cover (per : List (Nat × Repr.Pad)) :
    ∀ x p, (x, p) ∈ per → ∃ r ∈ coalescePads per, r.1 ≤ x ∧ x < r.2.1 ∧ r.2.2 = p := by
  induction per with
  | nil => intro x p h; cases h
  | cons hd rest ih =>
    obtain ⟨y, q⟩ := hd
    intro x p hx
    unfold coalescePads
    cases hc : coalescePads rest with
    | nil =>
      cases hx with
      | head => exact ⟨(y, y + 1, q), by simp, by simp, by simp, rfl⟩
      | tail _ hm =>
        obtain ⟨r, hr, _⟩ := ih x p hm
        rw [hc] at hr; cases hr
    | cons r0 more =>
      obtain ⟨lo, hi, q0⟩ := r0
      have hlt := coalescePads_lt rest (lo, hi, q0) (by rw [hc]; simp)
      simp only at hlt ⊢
      split
      · rename_i hb
        simp only [Bool.and_eq_true, beq_iff_eq] at hb
        obtain ⟨hlo, hq⟩ := hb
        cases hx with
        | head => exact ⟨(y, hi, q), by simp, by simp, by simp; omega, rfl⟩
        | tail _ hm =>
          obtain ⟨r, hr, h1, h2, h3⟩ := ih x p hm
          rw [hc] at hr
          cases hr with
          | head => exact ⟨(y, hi, q), by simp, by simp at h1 ⊢; omega, by simpa using h2, by simp at h3 ⊢; rw [← h3, hq]⟩
          | tail _ h => exact ⟨r, List.mem_cons_of_mem _ h, h1, h2, h3⟩
      · cases hx with
        | head => exact ⟨(y, y + 1, q), by simp, by simp, by simp, rfl⟩
        | tail _ hm =>
          obtain ⟨r, hr, h1, h2, h3⟩ := ih x p hm
          rw [hc] at hr
          exact ⟨r, List.mem_cons_of_mem _ hr, h1, h2, h3⟩

/-- S84: the reason of step 5 changes only `reprStop`'s message: with or without it a stop, not in the reference yet. -/
theorem reprStop_kind {α : Type} (copy wide : Bool) (s : State) :
    (reprStop copy wide : M α).run s = .error (.notYet (reprStopMsg copy wide)) s := rfl

theorem reprStopMsg_old (copy : Bool) : reprStopMsg copy false =
    s!"a read of {if copy then "an object of class type with a subobject" else "an object"} that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet" := by
  cases copy <;> rfl

end Cxx.Eval
