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
