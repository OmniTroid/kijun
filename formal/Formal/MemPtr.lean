import Cxx.Sema.Elab
/-! Variant members: pointers to data members and the mem-initializers of a union
(MODEL.md 14; `memPtrEq`, `oneUnion` in `Cxx/Sema/Elab.lean`).

- `memPtrEq_refl`, `memPtrEq_symm`: the equality of member pointer values ([expr.eq]/5) is reflexive
  and symmetric, whatever the depth semantic analysis chose.
- `memPtrEq_null`: a null member pointer value equals only a null one.
- `memPtrEq_union`: with the depth of a union (0), any two values that are not null are equal: all
  members of a union compare equal.
- `memPtrEq_anon`, `memPtrEq_distinct`: with the depth of another class (1), two members of one
  anonymous union member are equal, and members at different places among the class's subobjects
  are not.
- `oneUnion_ok_anon`, `oneUnion_ok_union`: designations that pass the check of [class.base.init]/10
  name at most one member of each anonymous union member, and, in a constructor of a union, at most
  one member of the union. -/
namespace MemPtrProps
open Cxx Cxx.Elab

theorem memPtrEq_refl (n : Nat) (p : Option (List Nat)) : memPtrEq n p p = true := by
  cases p <;> simp [memPtrEq]

theorem memPtrEq_symm (n : Nat) (p q : Option (List Nat)) : memPtrEq n p q = memPtrEq n q p := by
  cases p <;> cases q <;> simp [memPtrEq, Bool.beq_comm]

theorem memPtrEq_null (n : Nat) (q : Option (List Nat)) : memPtrEq n none q = true ↔ q = none := by
  cases q <;> simp [memPtrEq]

theorem memPtrEq_union (p q : List Nat) : memPtrEq 0 (some p) (some q) = true := by
  simp [memPtrEq]

theorem memPtrEq_anon (k j j' : Nat) : memPtrEq 1 (some [k, j]) (some [k, j']) = true := by
  simp [memPtrEq]

theorem memPtrEq_distinct (k k' : Nat) (a b : List Nat) (h : k ≠ k') :
    memPtrEq 1 (some (k :: a)) (some (k' :: b)) = false := by
  simp [memPtrEq, h]

/-- A list of designations passes the check if no two of them are `oneUnion`. -/
def passes (u : Bool) (fs : List (Nat × Option Nat)) : Prop := ∀ f ∈ fs, ∀ g ∈ fs, oneUnion u f g = false

theorem oneUnion_ok_anon (u : Bool) (fs : List (Nat × Option Nat)) (h : passes u fs)
    (k j j' : Nat) (hj : (k, some j) ∈ fs) (hj' : (k, some j') ∈ fs) : j = j' := by
  have := h _ hj _ hj'
  simpa [oneUnion] using this

theorem oneUnion_ok_union (fs : List (Nat × Option Nat)) (h : passes true fs)
    (f g : Nat × Option Nat) (hf : f ∈ fs) (hg : g ∈ fs) : f = g := by
  have := h _ hf _ hg
  simpa [oneUnion] using this

end MemPtrProps
