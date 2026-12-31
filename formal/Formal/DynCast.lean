import Cxx.Eval.Machine
/-! `dynamic_cast` (MODEL.md 14; `DynCast.cast` in `Cxx/Sema/DynCast.lean`, `dynCast` in
`Cxx/Sema/Elab.lean`).

- `cast_self`: when the dynamic class is the target class and the operand points to a public base class
  subobject of the most derived object, the result is the whole object (the empty path)
  ([expr.dynamic.cast]/9, first step).
- `cast_some`: a successful result is a subobject of the target class (the most derived object or one of
  its base class subobjects), and either the subobject pointed to is a public base class subobject of it
  by the table of its class (the first step, a downcast) or both are base class subobjects of the most
  derived object, the one pointed to public and the result unambiguous and public (the second step, a
  crosscast).
- `cast_perm`: the result does not depend on the order of the lists of subobjects of the tables, only on
  the subobjects in them: the draft's two steps say what the result is, not in which order to look.
- `dynCast_upcast`, `dynCast_same`: [expr.dynamic.cast]/4 ("equivalent to `B* bp = dp;`") and /3: the cast
  to a pointer to a base class, or to the same class, is the implicit conversion `convertStd`, the one
  copy-initialization makes (`dynCast_copyInit`: `convertTo` for a pointer type). -/
namespace Cxx.DynCast
open Cxx.Lookup (ClassId)

theorem within_self (s : Access.Sub) : within {} s = s := by
  cases s with
  | mk virt path => cases virt <;> simp [within]

/-- The table of a class in one set of tables is that in the other, up to the order of its list. -/
def TabRel : Option DynClass → Option DynClass → Prop
  | some a, some b => a.cls = b.cls ∧ a.subs.Perm b.subs
  | none, none => True
  | _, _ => False

theorem any_perm {α : Type} {l l' : List α} (p : α → Bool) (h : l.Perm l') : l.any p = l'.any p := by
  apply Bool.eq_iff_iff.mpr
  simp only [List.any_eq_true]
  exact ⟨fun ⟨x, hx, px⟩ => ⟨x, h.mem_iff.mp hx, px⟩, fun ⟨x, hx, px⟩ => ⟨x, h.mem_iff.mpr hx, px⟩⟩

theorem one_perm {α : Type} {l l' : List α} (h : l.Perm l') : one l = one l' := by
  match l, l' with
  | [], l' => rw [← h.nil_eq]
  | [x], l' => rw [← List.singleton_perm.mp h]
  | x :: y :: r, [] => exact absurd h.length_eq (by simp)
  | x :: y :: r, [z] => exact absurd h.length_eq (by simp)
  | x :: y :: r, z :: w :: r' => rfl

theorem one_mem {α : Type} {l : List α} {x : α} (h : one l = some x) : x ∈ l := by
  match l with
  | [y] => simp [one] at h; simp [h]
  | [] => simp [one] at h
  | _ :: _ :: _ => simp [one] at h

theorem derives_perm (tables tables' : ClassId → Option DynClass) (m m' : DynClass)
    (ht : ∀ k, TabRel (tables k) (tables' k)) (hm : m.subs.Perm m'.subs) (x : DynSub) (sp : List Nat) (pub : Bool) :
    derives tables m x sp pub = derives tables' m' x sp pub := by
  unfold derives
  have h := ht x.cls
  revert h
  cases tables x.cls <;> cases tables' x.cls <;> simp [TabRel]
  intro _ hc
  rw [any_perm _ hm]
  congr; funext g; congr 1; exact any_perm _ hc

theorem cross_perm (m m' : DynClass) (hm : m.subs.Perm m'.subs) (sp : List Nat) (c : ClassId) :
    cross m sp c = cross m' sp c := by
  unfold cross
  rw [any_perm _ hm, one_perm (hm.filter _)]

/-- [expr.dynamic.cast]/9: the run-time check depends on the subobjects the tables list, not on their
order. -/
theorem cast_perm (tables tables' : ClassId → Option DynClass) (m m' : DynClass)
    (ht : ∀ k, TabRel (tables k) (tables' k)) (hc : m.cls = m'.cls) (hm : m.subs.Perm m'.subs)
    (sp : List Nat) (c : ClassId) : cast tables m sp c = cast tables' m' sp c := by
  unfold cast
  have hself : self m = self m' := by simp [self, hc]
  have hd : derives tables m = derives tables' m' := by
    funext x sp pub; exact derives_perm tables tables' m m' ht hm x sp pub
  rw [hd, hself, cross_perm m m' hm,
    one_perm (((List.Perm.cons (self m') hm).filter (·.cls == c)).filter (derives tables' m' · sp false))]

/-- [expr.dynamic.cast]/9: when the most derived object is of the target class and the operand points to
a public base class subobject of it, the result is that object. -/
theorem cast_self (tables : ClassId → Option DynClass) (m : DynClass) (sp : List Nat)
    (hm : tables m.cls = some m) (hno : ∀ g ∈ m.subs, g.cls ≠ m.cls)
    (hs : ∃ g ∈ m.subs, g.path = sp ∧ g.pub = true) : cast tables m sp m.cls = some [] := by
  obtain ⟨g, hg, hp, hpub⟩ := hs
  have hfilter : (self m :: m.subs).filter (·.cls == m.cls) = [self m] := by
    rw [List.filter_cons_of_pos (by simp [self])]
    rw [List.filter_eq_nil_iff.mpr (fun a ha => by simpa using hno a ha)]
  have hder : ∀ pub, derives tables m (self m) sp pub = true := by
    intro pub
    simp only [derives, self, hm, List.any_eq_true, Bool.and_eq_true, beq_iff_eq]
    exact ⟨g, hg, hp, g, hg, by rw [within_self], by cases pub <;> simp [hpub]⟩
  unfold cast
  rw [hfilter]
  simp only [List.filter, hder, one, ite_true]
  rfl

theorem cross_some {m : DynClass} {sp : List Nat} {c : ClassId} {p : List Nat} (h : cross m sp c = some p) :
    ∃ f ∈ m.subs, f.cls = c ∧ f.path = p ∧ f.pub = true ∧ ∃ g ∈ m.subs, g.path = sp ∧ g.pub = true := by
  unfold cross at h
  split at h
  · rename_i hany
    obtain ⟨g, hg, hgp⟩ := List.any_eq_true.mp hany
    simp only [Bool.and_eq_true, beq_iff_eq] at hgp
    split at h
    · rename_i f hf
      have hmem := List.mem_filter.mp (one_mem hf)
      split at h
      · simp at h
        exact ⟨f, hmem.1, by simpa using hmem.2, h, by assumption, g, hg, hgp.1, hgp.2⟩
      · simp at h
    · simp at h
  · simp at h

/-- [expr.dynamic.cast]/9: a successful result is the most derived object or one of its base class
subobjects, of the target class; the subobject pointed to is a public base class subobject of it by its
class's table (the first step), or both are base class subobjects of the most derived object, the one
pointed to public, the result public (the second step). -/
theorem cast_some (tables : ClassId → Option DynClass) (m : DynClass) (sp : List Nat) (c : ClassId)
    (p : List Nat) (h : cast tables m sp c = some p) :
    ∃ x, x.cls = c ∧ x.path = p ∧
      (((x = self m ∨ x ∈ m.subs) ∧ derives tables m x sp true = true) ∨
       (x ∈ m.subs ∧ x.pub = true ∧ ∃ g ∈ m.subs, g.path = sp ∧ g.pub = true)) := by
  unfold cast at h
  split at h
  · rename_i x hx
    have hmem := List.mem_filter.mp (List.mem_filter.mp (one_mem hx)).1
    split at h
    · rename_i hd
      simp at h
      refine ⟨x, by simpa using hmem.2, h, Or.inl ⟨?_, hd⟩⟩
      simpa using hmem.1
    · obtain ⟨f, hf, hfc, hfp, hfpub, hg⟩ := cross_some h
      exact ⟨f, hfc, hfp, Or.inr ⟨hf, hfpub, hg⟩⟩
  · obtain ⟨f, hf, hfc, hfp, hfpub, hg⟩ := cross_some h
    exact ⟨f, hfc, hfp, Or.inr ⟨hf, hfpub, hg⟩⟩

end Cxx.DynCast

namespace Cxx.Elab

/-- [expr.dynamic.cast]/4: `dynamic_cast` to a pointer to a base class (of a complete class, not casting
away constness) is the implicit conversion: the node and the messages of `convertStd`, on the operand the machine checks
(S75, `TExpr.dynCheck`). -/
theorem dynCast_upcast (env : Env) (r : R) (tc fc : Bool) (b d : Lookup.ClassId)
    (hty : (rvalue r).ty = .ptr fc (.classT d)) (hb : env.complete (.classT b) = true)
    (hd : env.complete (.classT d) = true) (hc : (fc && !tc) = false)
    (hbase : (env.baseSteps (.classT d) (.classT b)).isSome = true) :
    dynCast env (.ptr tc (.classT b)) r =
      (do let e ← convertStd env (.ptr tc (.classT b)) { rvalue r with e := .dynCheck d false (rvalue r).e }
          pure { e := e, ty := .ptr tc (.classT b), cat := .prvalue }) := by
  unfold dynCast
  simp only [hty, hb, hd, hc, hbase]
  simp

/-- [expr.dynamic.cast]/3: to a pointer to the same class, the implicit (qualification) conversion, on the operand the
machine checks (S75). -/
theorem dynCast_same (env : Env) (r : R) (tc fc : Bool) (d : Lookup.ClassId)
    (hty : (rvalue r).ty = .ptr fc (.classT d)) (hd : env.complete (.classT d) = true) (hc : (fc && !tc) = false) :
    dynCast env (.ptr tc (.classT d)) r =
      (do let e ← convertStd env (.ptr tc (.classT d)) { rvalue r with e := .dynCheck d false (rvalue r).e }
          pure { e := e, ty := .ptr tc (.classT d), cat := .prvalue }) := by
  unfold dynCast
  simp only [hty, hd, hc]
  simp

/-- The conversion of copy-initialization to a pointer type is `convertStd` (`B* bp = dp;`). -/
theorem dynCast_copyInit (env : Env) (r : R) (tc : Bool) (t : Ty) :
    convertTo env (.ptr tc t) r = convertStd env (.ptr tc t) r := by
  unfold convertTo
  split <;> simp_all [carryIf, ucharLike]

end Cxx.Elab

/-! [expr.dynamic.cast]/7 to /10 for a glvalue operand (`Eval.dynCastRef`): the run-time check is the
pointer form's on the operand's address. -/
namespace Cxx.Eval

/-- The reference form of the run-time check agrees with the pointer form on the address: the same
check (`dynCastPtr`, `glv` selecting only the messages of its undefined cases), the same result where it
succeeds, and failure exactly where the pointer form gives the null pointer value. -/
theorem dynCastRef_ptr (prog : Program) (cls tgt : Lookup.ClassId) (p : Ptr) (h : p ≠ .null) :
    dynCastRef prog cls tgt p =
      (do let q ← dynCastPtr prog cls (some tgt) p true; pure (match q with | .null => none | _ => some q)) := by
  cases p with
  | null => exact absurd rfl h
  | _ => rfl

/-- ... so a result is never the null pointer value: an lvalue's address. -/
theorem dynCastRef_some (q : Ptr) (h : (match q with | .null => (none : Option Ptr) | _ => some q) = some q) :
    q ≠ .null := by
  intro hq; subst hq; simp at h

end Cxx.Eval
