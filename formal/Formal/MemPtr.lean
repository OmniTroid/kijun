import Cxx.Sema.Elab
/-! Pointers to data members and the mem-initializers of a union (MODEL.md 14; `memPtrEq`,
`MemPtr.toDerived`, `MemPtr.toBase`, `MemPtr.apply` in `Cxx/Sema/MemPtr.lean`, `oneUnion` in
`Cxx/Sema/Elab.lean`).

- `memPtrEq_refl`, `memPtrEq_symm`: the equality of member pointer values ([expr.eq]/5) is reflexive
  and symmetric, whatever the depth semantic analysis chose; so is its unspecified case.
- `memPtrEq_null`: a null member pointer value equals only a null one.
- `memPtrEq_union`: with the depth of a union (0), any two values of `&U::m` are equal: all members of
  a union compare equal.
- `memPtrEq_anon`, `memPtrEq_distinct`: with the depth of another class (1), two members of one
  anonymous union member are equal, and members at different places among the subobjects of the
  member's class are not, whatever the values' parts; `memPtrEq_parts`: values of one class with
  different parts are unequal.
- `apply_toDerived`: [conv.mem]/2, "the result is the same as if indirecting through the pointer to
  member of `B` with the `B` subobject of `D`": applying the converted value to an object of class `D`
  is applying the original value to its base class subobject at the conversion's path.
- `toBase_toDerived`: [expr.static.cast]/11, the cast back to the base class gives the original value
  ("points to the original member").
- `toDerived_toDerived`: converting by `p` and then by `q` is converting by `q ++ p`, for the values of
  `&C::m` and those converted from them to derived classes; `apply_memPtr` and `toDerived_memPtr`: the
  value of `&C::m` applies, and converts, as S13's path did.
- `oneUnion_ok_anon`, `oneUnion_ok_union`: designations that pass the check of [class.base.init]/10
  name at most one member of each anonymous union member, and, in a constructor of a union, at most
  one member of the union. -/
namespace MemPtrProps
open Cxx Cxx.Elab Cxx.MemPtr

theorem beq_symm {α : Type} [BEq α] [LawfulBEq α] (a b : α) : (a == b) = (b == a) := by
  rw [Bool.eq_iff_iff, beq_iff_eq, beq_iff_eq]; exact eq_comm

theorem related_symm (L : Layouts) (a b : Lookup.ClassId) : related L a b = related L b a := by
  unfold related
  cases h1 : (L.baseClasses 1000 a).contains b <;> cases h2 : (L.baseClasses 1000 b).contains a <;>
    simp [beq_symm a b]

theorem memPtrEq_refl (L : Layouts) (n : Nat) (p : Option MemPtrV) : memPtrEq L n p p = some true := by
  cases p <;> simp [memPtrEq]

theorem memPtrEq_symm (L : Layouts) (n : Nat) (p q : Option MemPtrV) : memPtrEq L n p q = memPtrEq L n q p := by
  cases p <;> cases q <;> simp only [memPtrEq]
  rename_i a b
  rw [related_symm L a.cls b.cls]
  have hc : (a.cls != b.cls) = (b.cls != a.cls) := by simp [bne, beq_symm a.cls b.cls]
  rw [hc, Bool.and_comm (!a.up.isEmpty) (!b.up.isEmpty), beq_symm a.up b.up, beq_symm a.down b.down,
    beq_symm (a.member.take n) (b.member.take n)]

theorem memPtrEq_null (L : Layouts) (n : Nat) (q : Option MemPtrV) : memPtrEq L n none q = some true ↔ q = none := by
  cases q <;> simp [memPtrEq]

theorem memPtrEq_union (L : Layouts) (c : Lookup.ClassId) (p q : List Nat) :
    memPtrEq L 0 (some { cls := c, member := p }) (some { cls := c, member := q }) = some true := by
  simp [memPtrEq]

theorem memPtrEq_anon (L : Layouts) (a : MemPtrV) (k j j' : Nat) :
    memPtrEq L 1 (some { a with member := [k, j] }) (some { a with member := [k, j'] }) = some true := by
  simp [memPtrEq]

theorem memPtrEq_distinct (L : Layouts) (a : MemPtrV) (k k' : Nat) (x y : List Nat) (h : k ≠ k') :
    memPtrEq L 1 (some { a with member := k :: x }) (some { a with member := k' :: y }) = some false := by
  simp [memPtrEq, h]

theorem memPtrEq_parts (L : Layouts) (n : Nat) (a b : MemPtrV) (hc : a.cls = b.cls)
    (h : a.up ≠ b.up ∨ a.down ≠ b.down) : memPtrEq L n (some a) (some b) = some false := by
  simp only [memPtrEq, hc, bne_self_eq_false, Bool.and_false, Bool.false_eq_true, ite_false]
  rcases h with h | h <;> simp [h]

/-! Paths: `cutSuffix` and `Layouts.typeAt`. -/

theorem cutSuffix_eq_some (xs s a : List Nat) : cutSuffix xs s = some a ↔ xs = a ++ s := by
  unfold cutSuffix
  constructor
  · intro h
    split at h
    · rename_i hc
      simp only [Bool.and_eq_true, decide_eq_true_eq, beq_iff_eq] at hc
      cases h
      have := List.take_append_drop (xs.length - s.length) xs
      rw [hc.2] at this
      exact this.symm
    · cases h
  · intro h
    subst h
    simp

theorem cutSuffix_append (xs s : List Nat) : cutSuffix (xs ++ s) s = some xs :=
  (cutSuffix_eq_some _ _ _).2 rfl

theorem cutSuffix_append_right (obj q p : List Nat) : cutSuffix (obj ++ p) (q ++ p) = cutSuffix obj q := by
  cases h : cutSuffix obj q with
  | some a =>
    have := (cutSuffix_eq_some _ _ _).1 h
    exact (cutSuffix_eq_some _ _ _).2 (by simp [this])
  | none =>
    cases h' : cutSuffix (obj ++ p) (q ++ p) with
    | none => rfl
    | some a =>
      have := (cutSuffix_eq_some _ _ _).1 h'
      have h2 : obj = a ++ q := by
        have : obj ++ p = (a ++ q) ++ p := by simpa using this
        exact List.append_cancel_right this
      rw [(cutSuffix_eq_some _ _ _).2 h2] at h
      cases h

theorem typeAt_nil (L : Layouts) (t : Ty) : L.typeAt t [] = t := by
  cases t <;> simp [Layouts.typeAt]

theorem typeAt_append (L : Layouts) (a b : List Nat) (t : Ty) :
    L.typeAt t (a ++ b) = L.typeAt (L.typeAt t a) b := by
  induction a generalizing t with
  | nil => simp [typeAt_nil]
  | cons k rest ih =>
    cases t with
    | array c e n => simp [Layouts.typeAt, ih]
    | classT id =>
      simp only [List.cons_append, Layouts.typeAt]
      split
      · split
        · exact ih _
        · split
          · exact ih _
          · cases b <;> simp [Layouts.typeAt]
      · rename_i heq
        cases b <;> simp [Layouts.typeAt, heq]
    | _ => cases b <;> simp [Layouts.typeAt]

/-! Conversions and indirection. -/

theorem apply_toDerived (L : Layouts) (root : Ty) (obj : List Nat) (d : Lookup.ClassId) (p : List Nat)
    (v v' : MemPtrV) (hv : v.up = [] ∨ v.down = []) (hd : L.typeAt root obj = .classT d)
    (h : toDerived L d p v = some v') : apply L root obj v' = apply L root (obj ++ p) v := by
  unfold toDerived at h
  by_cases hu : v.up = []
  · simp [hu] at h
    subst h
    simp [apply, hu]
  · simp only [List.isEmpty_iff, hu, ite_false] at h
    have hdown : v.down = [] := hv.resolve_left hu
    cases hc : cutSuffix v.up p with
    | some q =>
      rw [hc] at h
      simp only at h
      split at h
      · rename_i hq
        cases h
        have hup := (cutSuffix_eq_some _ _ _).1 hc
        by_cases hq0 : q = []
        · subst hq0
          have hcd : v.cls = d := by
            simpa [typeAt_nil] using hq
          simp [apply, hup, cutSuffix_append, hd, hcd]
        · simp only [apply, List.isEmpty_iff, hq0, hu, ite_false]
          rw [hup, cutSuffix_append_right]
      · cases h
    | none =>
      rw [hc] at h
      simp only at h
      cases hc' : cutSuffix p v.up with
      | none => rw [hc'] at h; cases h
      | some q =>
        rw [hc'] at h
        simp only at h
        split at h
        · rename_i hq
          cases h
          have hp := (cutSuffix_eq_some _ _ _).1 hc'
          have hcut : cutSuffix (obj ++ p) v.up = some (obj ++ q) := by
            rw [hp, ← List.append_assoc]; exact cutSuffix_append _ _
          have hty : L.typeAt root (obj ++ q) = .classT v.cls := by
            rw [typeAt_append, hd]; simpa using hq
          simp [apply, hu, hcut, hty, hdown]
        · cases h

theorem toBase_toDerived (L : Layouts) (d : Lookup.ClassId) (p : List Nat) (v v' : MemPtrV)
    (hv : v.up = [] ∨ v.down = []) (h : toDerived L d p v = some v') : toBase p v' = some v := by
  unfold toDerived at h
  by_cases hu : v.up = []
  · simp [hu] at h
    subst h
    unfold toBase
    by_cases hpd : p ++ v.down = []
    · simp at hpd
      cases v; simp_all
    · have hp : p.isPrefixOf (p ++ v.down) = true := by
        rw [List.isPrefixOf_iff_prefix]; exact List.prefix_append _ _
      simp [hpd, hp]
      cases v; simp_all
  · simp only [List.isEmpty_iff, hu, ite_false] at h
    have hdown : v.down = [] := hv.resolve_left hu
    cases hc : cutSuffix v.up p with
    | some q =>
      rw [hc] at h
      simp only at h
      split at h
      · cases h
        have hup := (cutSuffix_eq_some _ _ _).1 hc
        unfold toBase
        simp [hdown, ← hup]
        cases v; simp_all
      · cases h
    | none =>
      rw [hc] at h
      simp only at h
      cases hc' : cutSuffix p v.up with
      | none => rw [hc'] at h; cases h
      | some q =>
        rw [hc'] at h
        simp only at h
        split at h
        · cases h
          have hp := (cutSuffix_eq_some _ _ _).1 hc'
          unfold toBase
          by_cases hq0 : q = []
          · subst hq0
            simp at hp
            cases v; simp_all
          · have hnp : p.isPrefixOf q = false := by
              cases hx : p.isPrefixOf q with
              | false => rfl
              | true =>
                have hl := ((List.isPrefixOf_iff_prefix).1 hx).length_le
                have : v.up.length > 0 := List.length_pos_iff.2 hu
                rw [hp, List.length_append] at hl
                omega
            rw [hp] at hnp
            have hqp : q.isPrefixOf p = true := by
              rw [List.isPrefixOf_iff_prefix, hp]; exact List.prefix_append _ _
            simp [hq0, hnp, hp]
            cases v; simp_all
        · cases h

theorem toDerived_toDerived (L : Layouts) (d1 d2 : Lookup.ClassId) (p q : List Nat) (v : MemPtrV)
    (hu : v.up = []) :
    (toDerived L d1 p v).bind (toDerived L d2 q) = toDerived L d2 (q ++ p) v := by
  simp [toDerived, hu]

theorem apply_memPtr (L : Layouts) (root : Ty) (obj : List Nat) (c : Lookup.ClassId) (path : List Nat) :
    apply L root obj { cls := c, member := path } = some (obj ++ path) := by
  simp [apply]

theorem toDerived_memPtr (L : Layouts) (d c : Lookup.ClassId) (p path : List Nat) :
    toDerived L d p { cls := c, member := path } = some { cls := c, down := p, member := path } := by
  simp [toDerived]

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

/-- S20: `E1.*E2` designates the subobject reached from `origin` by the value's `down` and `member`, the
steps the machine checks ([class.cdtor]/1, /3, `checkMemPtrPath`): when the checks pass, the result is
`apply`'s, as before S20, and they apply exactly when `apply` gives one. -/
theorem apply_origin (L : Layouts) (root : Ty) (obj : List Nat) (v : MemPtrV) :
    apply L root obj v = (origin L root obj v).map (· ++ (v.down ++ v.member)) := by
  unfold apply origin
  split
  · simp [List.append_assoc]
  · split
    · split <;> simp [List.append_assoc]
    · rfl

end MemPtrProps
