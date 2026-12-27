import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! Classes and enumerations defined in typedef declarations and their typedef names for linkage purposes
([dcl.typedef]/4, /5; MODEL.md 3 and 14, S38; `Parse.linkageName` in `Cxx/Syntax/Parser.lean`,
`linkageViolation`, `linkageError`, `Env.linkRoot`, `Env.unnamedOf`, `Env.mangleCtx` in
`Cxx/Sema/Elab.lean`).

- `linkageName_first`, `linkageName_none`, `linkageName_mem`: the typedef name for linkage purposes is the
  first declarator of the class's own type, none if no declarator has it, and always one of the
  declaration's type aliases of that type; since S39 the type with its top-level const, so
  `linkageName_const`: none if every declarator is of a const-qualified type, and `linkageName_unqualified`:
  without const-qualified ones, S38's result.
- `linkageError_none_root`, `linkageError_ok`, `linkRoot_none`: [dcl.typedef]/5's check accepts every
  class that is neither an unnamed class with a typedef name for linkage purposes nor a member class of
  one, and every class that breaks none of its restrictions.
- `unnamedOf_mem`: the `Ut` numbering of a class counts only unnamed members without a typedef name for
  linkage purposes; with `unnamedIndex_lt` and `unnamedIndex_ne` (`Formal/LocalName.lean`) the numbers of
  the other unnamed members stay distinct and ordered.
- `mangleCtx_cls_member_unlinked`, `mangleCtx_enm_member_unlinked`: an unnamed member class or enumeration
  without one is named exactly as before (S37's `Ut` name); `mangleCtx_cls_member_linked`,
  `mangleCtx_enm_member_linked`, `mangleCtx_cls_linked_global`: one with it is named by it. -/
namespace Cxx
open Cxx.Lookup (ClassId EnumId)

namespace Parse

theorem linkageName_first (b : Ty) (pre post : List (String × (Bool × Ty) × Nat)) (n : String) (l : Nat)
    (h : ∀ x ∈ pre, x.2.1 ≠ (false, b)) : linkageName b (pre ++ (n, (false, b), l) :: post) = some (n, l) := by
  unfold linkageName
  rw [List.find?_append]
  have hpre : pre.find? (fun x => x.2.1 == (false, b)) = none := by
    rw [List.find?_eq_none]
    intro x hx
    simpa using h x hx
  simp [hpre]

theorem linkageName_none (b : Ty) (ns : List (String × (Bool × Ty) × Nat)) (h : ∀ x ∈ ns, x.2.1 ≠ (false, b)) :
    linkageName b ns = none := by
  unfold linkageName
  have : ns.find? (fun x => x.2.1 == (false, b)) = none := by
    rw [List.find?_eq_none]
    intro x hx
    simpa using h x hx
  simp [this]

theorem linkageName_mem (b : Ty) (ns : List (String × (Bool × Ty) × Nat)) (n : String) (l : Nat)
    (h : linkageName b ns = some (n, l)) : (n, (false, b), l) ∈ ns := by
  unfold linkageName at h
  cases hf : ns.find? (fun x => x.2.1 == (false, b)) with
  | none => simp [hf] at h
  | some x =>
    simp [hf] at h
    have hm := List.mem_of_find?_eq_some hf
    have hb := List.find?_some hf
    obtain ⟨n', q', l'⟩ := x
    simp at h hb
    obtain ⟨rfl, rfl⟩ := h
    subst hb
    exact hm

/-- S39: a declarator of type `const C` gives no typedef name for linkage purposes ([dcl.typedef]/4): if
every type alias of the declaration is const-qualified (`typedef const struct { } CT;`), there is none. -/
theorem linkageName_const (b : Ty) (ns : List (String × (Bool × Ty) × Nat)) (h : ∀ x ∈ ns, x.2.1.1 = true) :
    linkageName b ns = none := by
  apply linkageName_none
  intro x hx heq
  have := h x hx
  rw [heq] at this
  exact Bool.false_ne_true this

/-- S39: for the type aliases of a declaration none of which is const-qualified, the typedef name for
linkage purposes is the one S38 gave: the first of type `b`. -/
theorem linkageName_unqualified (b : Ty) (ns : List (String × Ty × Nat)) :
    linkageName b (ns.map fun (n, t, l) => (n, (false, t), l)) =
      (ns.find? (·.2.1 == b)).map fun (n, _, l) => (n, l) := by
  unfold linkageName
  induction ns with
  | nil => rfl
  | cons x xs ih =>
    obtain ⟨n, t, l⟩ := x
    by_cases hb : t = b
    · subst hb; simp
    · simp [List.find?_cons, hb]
      simpa using ih

end Parse

namespace Elab

theorem linkageError_none_root (d : ClassDef) : linkageError none d = none := rfl

theorem linkageError_ok (r : Option (String × Nat)) (d : ClassDef) (h : linkageViolation d = none) :
    linkageError r d = none := by
  unfold linkageError
  cases r with
  | none => rfl
  | some p => obtain ⟨t, l⟩ := p; simp [h]

/-- A class with no typedef name for linkage purposes of its own, analyzed outside a class that has one
(`Env.linkedBy`), and not a member class, is not restricted by [dcl.typedef]/5. -/
theorem linkRoot_none (env : Env) (d : ClassDef) (h1 : d.linkName = none) (h2 : env.linkedBy = none)
    (h3 : d.outer = none) : env.linkRoot d = none := by
  simp [Env.linkRoot, h1, h2, h3]

/-- Every event the `Ut` numbering of class `o` counts is that of an unnamed member class without a typedef
name for linkage purposes, or the first event of an unnamed member enumeration without one. -/
theorem unnamedOf_mem (env : Env) (o : ClassId) (a : Nat) (h : a ∈ env.unnamedOf o) :
    (∃ i c u, (i, Lookup.Event.classDecl c "" u (some o)) ∈ env.log ∧ i.val = a ∧ env.classLink c = none) ∨
    (∃ ei ∈ env.enums, ei.outer = some o ∧ ei.linkName = none) := by
  unfold Env.unnamedOf at h
  rcases List.mem_append.mp h with h | h
  · left
    obtain ⟨⟨i, e⟩, hm, he⟩ := List.mem_filterMap.mp h
    cases e with
    | classDecl c n u o' =>
      cases o' with
      | none => simp at he
      | some o' =>
        simp only at he
        split at he
        · rename_i hc
          simp at hc
          obtain ⟨⟨hn, ho⟩, hl⟩ := hc
          subst hn; subst ho
          simp at he
          exact ⟨i, c, u, hm, he, by simpa using hl⟩
        · simp at he
    | _ => simp at he
  · right
    obtain ⟨ei, hm, he⟩ := List.mem_filterMap.mp h
    by_cases hc : ei.outer == some o && ei.linkName.isNone
    · simp at hc
      exact ⟨ei, hm, hc.1, by simpa using hc.2⟩
    · simp at hc
      by_cases h1 : ei.outer = some o
      · have h2 := hc h1
        simp [h1, h2] at he
      · simp [h1] at he

/-- An unnamed member class without a typedef name for linkage purposes is named as S37 names it. -/
theorem mangleCtx_cls_member_unlinked (env : Env) (c c' o : ClassId) (ev : Lookup.EventId) (n : String) (u : Bool)
    (h : env.classKeys.get? c = some (.unnamed ev)) (hd : env.log.lookup ev = some (.classDecl c' n u (some o)))
    (hl : env.classLink c = none) (hloc : env.isLocalClass 1000 o = false)
    (hns : env.internalNs 1000 (env.nsOfScope (env.classNs 1000 o)) = false) :
    env.mangleCtx.cls c = .ok { name := "", parent := .cls o, unnamed := some (env.unnamedIndex o ev.val) } := by
  simp [Env.mangleCtx, h, hd, hl, hloc, hns]
  rfl

/-- An unnamed member class with a typedef name for linkage purposes is named by it. -/
theorem mangleCtx_cls_member_linked (env : Env) (c c' o : ClassId) (ev : Lookup.EventId) (n t : String) (u : Bool)
    (h : env.classKeys.get? c = some (.unnamed ev)) (hd : env.log.lookup ev = some (.classDecl c' n u (some o)))
    (hl : env.classLink c = some t) :
    env.mangleCtx.cls c = .ok { name := t, parent := .cls o } := by
  simp [Env.mangleCtx, h, hd, hl]
  rfl

/-- An unnamed class of the global namespace with a typedef name for linkage purposes is named by it. -/
theorem mangleCtx_cls_linked_global (env : Env) (c c' : ClassId) (ev : Lookup.EventId) (n t : String) (u : Bool)
    (h : env.classKeys.get? c = some (.unnamed ev)) (hd : env.log.lookup ev = some (.classDecl c' n u none))
    (hl : env.classLink c = some t) (hf : env.localFnOf (.cls c) = none)
    (hs : ((env.classes.find? (·.id == c)).map (·.nsScope)).getD ⟨0⟩ = ⟨0⟩) :
    env.mangleCtx.cls c = .ok { name := t, parent := .global } := by
  simp [Env.mangleCtx, h, hd, hl, hf, hs]
  rfl

/-- An unnamed member enumeration without a typedef name for linkage purposes is named as S37 names it. -/
theorem mangleCtx_enm_member_unlinked (env : Env) (e : EnumId) (o : ClassId) (ev : Lookup.EventId)
    (h : env.enumKeys.get? e = some (.unnamed ev)) (ho : (env.enums.find? (·.id == e)).bind (·.outer) = some o)
    (hl : env.enumLink e = none) (hloc : env.isLocalClass 1000 o = false)
    (hns : env.internalNs 1000 (env.nsOfScope (env.classNs 1000 o)) = false) :
    env.mangleCtx.enm e = .ok { name := "", parent := .cls o, unnamed := some (env.unnamedIndex o ev.val) } := by
  simp [Env.mangleCtx, h, ho, hl, hloc, hns]
  rfl

/-- An unnamed member enumeration with a typedef name for linkage purposes is named by it. -/
theorem mangleCtx_enm_member_linked (env : Env) (e : EnumId) (o : ClassId) (ev : Lookup.EventId) (t : String)
    (h : env.enumKeys.get? e = some (.unnamed ev)) (ho : (env.enums.find? (·.id == e)).bind (·.outer) = some o)
    (hl : env.enumLink e = some t) :
    env.mangleCtx.enm e = .ok { name := t, parent := .cls o } := by
  simp [Env.mangleCtx, h, ho, hl]
  rfl

end Elab
end Cxx
