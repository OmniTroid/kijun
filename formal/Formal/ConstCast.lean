import Cxx.Eval.Machine
/-! const_cast, casts in C-style and functional notation that cast away constness, and modifications of const
objects ([expr.const.cast], [expr.cast]/4, [dcl.type.cv]/4; MODEL.md 9.1, 14, S42; `Overload.constCastable`,
`Overload.castsAwayConst` in `Cxx/Sema/Overload.lean`, `Elab.constCast`, `Elab.castExpr` in `Cxx/Sema/Elab.lean`,
`Eval.constInEffect` in `Cxx/Eval/Machine.lean`).

- `constCastable_refl`, `constCastable_symm`: the test of [expr.const.cast]/3 holds of an object pointer or pointer to
  data member type and itself (/2: a cast to its own type), and does not depend on the direction.
- `castsAwayConst_self`: a conversion of a type to itself casts away no constness (/6: "T1 and T2 are different").
- `castsAwayConst_drop`: a pointer to `const T` converted to a pointer to non-const `U` casts away constness, as
  today's static_cast check ("a cast cannot remove const here") and S40's stop say.
- `castsAwayConst_of_old`: wherever the definition before S42 (some level of matching pointers or pointers to members
  of the target drops a const of the source, `oldCastsAwayConst`) finds that a cast casts away constness, /6 does; the
  two differ only where /6 also finds a const added below a level without one (`int**` to `const int**`).
- `castExpr_static`, `castExpr_not_away`: a static_cast, and a cast in C-style or functional notation that casts away
  no constness, elaborate as `staticCast` does, the code before S42 less its stop; the new interpretations are
  reached only by a cast that casts away constness.
- `constCast_value`: the result of a const_cast is the operand's expression, or the prvalue of it, unchanged: so
  constant evaluation (`constPtr`, `constPath`, `constMemPtr`) gives it the operand's value or object.
- `constInEffect_none`: a modification is never undefined by [dcl.type.cv]/4 in an allocation whose complete object is
  not a const object, in a program with no member of a const-qualified type.
- `constInEffect_underway`: nor in one whose complete object is const but under construction or destruction (its
  state not `constructed`), in such a program ([class.ctor.general]/4, [class.dtor]/5). -/
namespace Cxx

namespace Overload

theorem similar_refl (t : Ty) : similar t t = true := by
  simp [similar]

theorem beq_symm {α : Type} [BEq α] [LawfulBEq α] (x y : α) : (x == y) = (y == x) := by
  cases h : (x == y) <;> cases h' : (y == x) <;> simp_all

theorem similar_symm (a b : Ty) : similar a b = similar b a := by
  simp only [similar]
  rcases decompose a with ⟨la, ua⟩
  rcases decompose b with ⟨lb, ub⟩
  simp only
  rw [beq_symm ub ua, beq_symm (List.map _ lb)]

theorem constCastable_refl (t : Ty) (h : objectPtr t = true) : constCastable t t = true := by
  simp [constCastable, h, similar_refl]

theorem constCastable_symm (a b : Ty) : constCastable a b = constCastable b a := by
  simp only [constCastable, similar_symm a b]
  cases objectPtr a <;> cases objectPtr b <;> rfl

theorem castsAwayConst_self (t : Ty) : castsAwayConst t t = false := by
  simp [castsAwayConst]

theorem qualConv_go_false (b : Bool) :
    ∀ (l : List ((Level × Bool) × (Level × Bool))), (∃ x ∈ l, x.1.2 = true ∧ x.2.2 = false) → qualConv.go b l = false
  | [], ⟨_, hx, _⟩ => by cases hx
  | ((p1, c1), (p2, c2)) :: rest, ⟨x, hx, h1, h2⟩ => by
    simp only [qualConv.go]
    cases hx with
    | head => simp_all
    | tail _ hx' =>
      rw [qualConv_go_false (b && c2) rest ⟨x, hx', h1, h2⟩]
      simp

theorem castsAwayConst_drop (t u : Ty) :
    castsAwayConst (.ptr true t) (.ptr false u) = true := by
  have hne : (Ty.ptr true t != Ty.ptr false u) = true := by
    simp only [bne_iff_ne, ne_eq]; intro h; cases h
  simp only [castsAwayConst, decompose, hne, Bool.true_and, List.any_eq_true, List.mem_range]
  refine ⟨1, by simp, ?_⟩
  simp only [List.take, List.drop, List.zip, qualConv, decompose, Bool.not_eq_true']
  rw [qualConv_go_false]
  · simp
  · exact ⟨_, List.mem_cons_self .., rfl, rfl⟩

theorem decompose_ptr (c : Bool) (t : Ty) : decompose (.ptr c t) = ((.ptr, c) :: (decompose t).1, (decompose t).2) := rfl
theorem decompose_memPtr (k : Lookup.ClassId) (c : Bool) (t : Ty) :
    decompose (.memPtr k c t) = ((.memPtr k, c) :: (decompose t).1, (decompose t).2) := rfl

theorem decompose_snd : ∀ t : Ty, decompose (decompose t).2 = ([], (decompose t).2)
  | .ptr c t => by rw [decompose_ptr]; exact decompose_snd t
  | .memPtr k c t => by rw [decompose_memPtr]; exact decompose_snd t
  | .basic _ | .array .. | .ref .. | .enumT _ | .classT _ | .func .. => rfl

theorem decompose_compose (u : Ty) (hu : decompose u = ([], u)) :
    ∀ L : List (Level × Bool), decompose (compose L u) = (L, u)
  | [] => by simpa [compose] using hu
  | (.ptr, c) :: L => by simp [compose, decompose_ptr, decompose_compose u hu L]
  | (.memPtr k, c) :: L => by simp [compose, decompose_memPtr, decompose_compose u hu L]

theorem compose_append (u : Ty) : ∀ A B : List (Level × Bool), compose A (compose B u) = compose (A ++ B) u
  | [], _ => rfl
  | (.ptr, c) :: A, B => by simp [compose, compose_append u A B]
  | (.memPtr k, c) :: A, B => by simp [compose, compose_append u A B]

end Overload

namespace Elab

/-- The definition of casting away constness before S42 (`castsAwayConst` in Elab.lean then): some level of the
target, along matching pointers or pointers to members, drops a const of the source. -/
def oldCastsAwayConst : Ty → Ty → Bool
  | .ptr tc tt, .ptr fc ft => (fc && !tc) || oldCastsAwayConst tt ft
  | .memPtr _ tc tt, .memPtr _ fc ft => (fc && !tc) || oldCastsAwayConst tt ft
  | _, _ => false

open Overload in
theorem old_witness : ∀ (to fr : Ty), oldCastsAwayConst to fr = true →
    ∃ (k : Nat) (x y : Level × Bool), (decompose fr).1[k]? = some x ∧ (decompose to).1[k]? = some y ∧ x.2 = true ∧ y.2 = false
  | .ptr tc tt, .ptr fc ft, h => by
    simp only [oldCastsAwayConst, Bool.or_eq_true, Bool.and_eq_true, Bool.not_eq_true'] at h
    rcases h with ⟨hf, ht⟩ | h
    · exact ⟨0, (.ptr, fc), (.ptr, tc), by simp [decompose_ptr], by simp [decompose_ptr], hf, ht⟩
    · obtain ⟨k, x, y, h1, h2, a, b⟩ := old_witness tt ft h
      exact ⟨k + 1, x, y, by simpa [decompose_ptr] using h1, by simpa [decompose_ptr] using h2, a, b⟩
  | .memPtr k2 tc tt, .memPtr k1 fc ft, h => by
    simp only [oldCastsAwayConst, Bool.or_eq_true, Bool.and_eq_true, Bool.not_eq_true'] at h
    rcases h with ⟨hf, ht⟩ | h
    · exact ⟨0, (.memPtr k1, fc), (.memPtr k2, tc), by simp [decompose_memPtr], by simp [decompose_memPtr], hf, ht⟩
    · obtain ⟨k, x, y, h1, h2, a, b⟩ := old_witness tt ft h
      exact ⟨k + 1, x, y, by simpa [decompose_memPtr] using h1, by simpa [decompose_memPtr] using h2, a, b⟩
  | .ptr .., .basic _, h | .ptr .., .array .., h | .ptr .., .ref .., h | .ptr .., .enumT _, h | .ptr .., .classT _, h
  | .ptr .., .memPtr .., h | .ptr .., .func .., h => by simp [oldCastsAwayConst] at h
  | .memPtr .., .basic _, h | .memPtr .., .array .., h | .memPtr .., .ref .., h | .memPtr .., .enumT _, h
  | .memPtr .., .classT _, h | .memPtr .., .ptr .., h | .memPtr .., .func .., h => by simp [oldCastsAwayConst] at h
  | .basic _, _, h | .array .., _, h | .ref .., _, h | .enumT _, _, h | .classT _, _, h | .func .., _, h => by
    simp [oldCastsAwayConst] at h

open Overload in
theorem castsAwayConst_of_old (to fr : Ty) (h : oldCastsAwayConst to fr = true) :
    Overload.castsAwayConst fr to = true := by
  obtain ⟨k, x, y, h1, h2, a, b⟩ := old_witness to fr h
  have hne : (fr != to) = true := by
    simp only [bne_iff_ne, ne_eq]
    intro e
    subst e
    rw [h1] at h2
    cases h2
    simp_all
  have hu := decompose_snd fr
  unfold Overload.castsAwayConst
  rcases hd1 : decompose fr with ⟨l1, u1⟩
  rcases hd2 : decompose to with ⟨l2, u2⟩
  rw [hd1] at h1 hu
  rw [hd2] at h2
  simp only at h1 h2 hu ⊢
  simp only [hne, Bool.true_and, List.any_eq_true, List.mem_range]
  have hk1 : k < l1.length := (List.getElem?_eq_some_iff.mp h1).1
  have hk2 : k < l2.length := (List.getElem?_eq_some_iff.mp h2).1
  have ex : l1[k] = x := (List.getElem?_eq_some_iff.mp h1).2
  have ey : l2[k] = y := (List.getElem?_eq_some_iff.mp h2).2
  refine ⟨k + 1, by omega, ?_⟩
  rw [compose_append, Bool.not_eq_true', qualConv, decompose_compose u1 hu, hd1]
  simp only
  rw [qualConv_go_false]
  · simp
  · refine ⟨(l1[k], (l1[k].1, l2[k].2)), ?_, by rw [ex]; exact a, by rw [ey]; exact b⟩
    have hk : k < (l1.zip (((l1.take (k + 1)).zip (l2.take (k + 1))).map (fun x => (x.1.1, x.2.2)) ++ l1.drop (k + 1))).length := by
      simp; omega
    have := List.getElem_mem hk
    simp only [List.getElem_zip] at this
    rw [List.getElem_append_left (by simp; omega)] at this
    simpa using this

theorem castExpr_static (env : Env) (c : Bool) (to : Ty) (r : R) :
    castExpr env .static c to r = staticCast env .static c to r := by
  simp [castExpr]

theorem castExpr_not_away (env : Env) (kind : CastKind) (c : Bool) (to : Ty) (r : R) (h : castAway to r = false) :
    castExpr env kind c to r = staticCast env kind c to r := by
  simp [castExpr, h]

theorem constCastOperand_e (rv : Bool) (r : R) :
    (constCastOperand rv r).e = r.e ∨ (constCastOperand rv r).e = tempOf r.const r.ty r.e := by
  unfold constCastOperand
  by_cases h : (rv && r.cat == .prvalue && isClassTy r.ty) = true
  · exact .inr (by rw [if_pos h])
  · exact .inl (by rw [if_neg h])

/-- The value or object of a const_cast is its operand's, its prvalue's, or (S90, a class prvalue cast to an rvalue
reference) the temporary materialized from it. -/
theorem constCast_value (env : Env) (to : Ty) (r r' : R) (h : constCast env to r = .ok r') :
    r'.e = r.e ∨ r'.e = (rvalue r).e ∨ r'.e = tempOf r.const r.ty r.e := by
  unfold constCast at h
  split at h
  · rename_i rv
    have hq := constCastOperand_e rv r
    generalize constCastOperand rv r = q at h hq
    cases rv <;> simp only [Bool.true_and, Bool.false_and, Bool.not_true, Bool.not_false, Bool.false_eq_true,
      ite_false] at h <;> repeat' (first | (split at h) | (cases h; done))
    all_goals (cases h; rcases hq with hq | hq)
    all_goals first | exact .inl hq | exact .inr (.inr hq)
  all_goals (try dsimp only at h)
  all_goals repeat' (first | (split at h) | (cases h; done))
  all_goals (cases h; exact .inr (.inl rfl))

end Elab

namespace Eval

theorem constMemberAlong_none (L : Layouts) (a : Alloc) (p : List Nat)
    (hm : ∀ c ∈ L.classes, c.constMembers = []) : constMemberAlong L a p = false := by
  simp only [constMemberAlong, List.any_eq_false]
  intro n _
  split
  · rename_i k _
    simp only [constMemberAt]
    split
    · rename_i id _
      cases hcl : L.cls? id with
      | none => simp
      | some cl =>
        have : cl.constMembers = [] := hm cl (by
          simp only [Layouts.cls?] at hcl
          exact List.mem_of_find?_eq_some hcl)
        simp [this]
    · simp
  · simp

theorem constInEffect_none (L : Layouts) (a : Alloc) (p : List Nat) (hc : a.const = false)
    (hm : ∀ c ∈ L.classes, c.constMembers = []) : constInEffect L a p = false := by
  simp [constInEffect, hc, constMemberAlong_none L a p hm]

theorem constInEffect_underway (L : Layouts) (a : Alloc) (p : List Nat) (s : CState)
    (hm : ∀ c ∈ L.classes, c.constMembers = [])
    (hs : stateOf L a (mostDerivedAt L a.ty [] p) = some s) (hn : s ≠ .constructed) :
    constInEffect L a p = false := by
  have : constSettled L a p [] = false := by
    cases s <;> simp_all [constSettled]
  simp [constInEffect, this, constMemberAlong_none L a p hm]

end Eval
end Cxx
