import Cxx.Eval.Const
import Formal.ConstDyn
/-! Union members of classes with non-trivial special members (S60; [class.default.ctor]/2, /3, [class.copy.ctor]/10,
[class.copy.assign]/7, [class.dtor]/7, /8, /13, [class.base.init]/14, [except.ctor]/3, [class.union.general]/2, [basic.life]/7;
MODEL.md's union section, 9.1, 9.2 and 14). The cheap properties:

- `membersTrivialDtor_union`, `membersTrivialDtor_nonunion`: a union's defaulted destructor is trivial unless user-provided
  or virtual, whatever its members ([class.dtor]/8: "either `X` is a union or"); for a class that is not a union the members'
  part is S59's (`S59.membersTrivialDtor`, copied).
- `unionDtorDeleted_nonunion`, `unionDtorDeleted_plain`: [class.dtor]/7's second rule for unions deletes no destructor of a
  class that is not a union, nor of a union without default member initializers and anonymous union members, so the
  destructors of every class S59 accepted are as deleted as before.
- `variantCopyNontrivial_member`, `variantCopyNontrivial_nonunion`, `variantCopyNontrivial_trivial`: a union with a variant
  member of a class type whose copy constructor is not trivial has its defaulted copy constructor deleted
  ([class.copy.ctor]/10); the rule never applies to a class that is not a union, nor to a union whose members' copy
  constructors are trivial (every union S59 accepted).
- `knownVariants_plain`: a class that is not a union and has no anonymous union member has no variant member known to be
  initialized, so its constructors' potential invocations of destructors and their `TExpr.done` steps are S59's.
- `dtorPlanOf_union`, `partsOf_trivial`: the plan of destruction of a union destroys no member, and that of another class
  names no subobject of a member whose destructor is trivial, an anonymous union member's among them, so never a variant
  member ([class.dtor]/13).
- `dynAny_dynObjsA`, `dynObjsA_eq`: within a type without dynamic objects within unions, `dynObjsA` with any active members
  is S56's `dynObjsS`, so `Env.foldRecords` and `Eval.dynRecords` are S56's for every object S59 could fold or make
  (`Formal/ConstDyn.lean`'s `foldRecords_nondyn`, `dynRecords_nil`, restated). -/
namespace Cxx

namespace Elab

/-- S59's members' part of [class.dtor]/8, before the union clause. -/
def S59.membersTrivialDtor (env : Env) (ms : List MemberDecl) : Bool :=
  ms.all fun m => match scalarOf m.ty with
    | .classT id => ((env.cls? id).map (·.trivialDtor)).getD true
    | _ => true

theorem membersTrivialDtor_union (env : Env) (ms : List MemberDecl) (h : ∀ m ∈ ms, m.base = false) :
    env.membersTrivialDtor true ms = true := by
  simp only [Env.membersTrivialDtor, List.all_eq_true]
  intro m hm
  simp [h m hm]

theorem membersTrivialDtor_nonunion (env : Env) (ms : List MemberDecl) :
    env.membersTrivialDtor false ms = S59.membersTrivialDtor env ms := rfl

theorem unionDtorDeleted_nonunion (env : Env) (ms : List MemberInfo) : env.unionDtorDeleted false ms = false := by
  simp [Env.unionDtorDeleted]

theorem unionDtorDeleted_plain (env : Env) (isUnion : Bool) (ms : List MemberInfo)
    (h : ∀ m ∈ ms, m.hasInit = false ∧ m.anon = false) : env.unionDtorDeleted isUnion ms = false := by
  simp only [Env.unionDtorDeleted, Bool.and_eq_false_iff]
  right
  simp only [List.any_eq_false]
  intro m hm
  simp [(h m hm).1, (h m hm).2]

theorem variantCopyNontrivial_member (env : Env) (ms : List MemberInfo) (m : MemberInfo) (id : Lookup.ClassId) (c : ClassInfo)
    (hm : m ∈ ms) (ha : m.anon = false) (ht : scalarOf m.ty = .classT id) (hc : env.cls? id = some c)
    (hn : c.trivialCopy = false) : env.variantCopyNontrivial true ms = true := by
  simp only [Env.variantCopyNontrivial, Bool.true_and, List.any_eq_true]
  exact ⟨m, hm, by simp [ha, ht, hc, hn]⟩

theorem variantCopyNontrivial_nonunion (env : Env) (ms : List MemberInfo) : env.variantCopyNontrivial false ms = false := by
  simp [Env.variantCopyNontrivial]

theorem variantCopyNontrivial_trivial (env : Env) (isUnion : Bool) (ms : List MemberInfo)
    (h : ∀ m ∈ ms, ∀ id c, scalarOf m.ty = .classT id → env.cls? id = some c → c.trivialCopy = true) :
    env.variantCopyNontrivial isUnion ms = false := by
  simp only [Env.variantCopyNontrivial, Bool.and_eq_false_iff]
  right
  simp only [List.any_eq_false]
  intro m hm
  cases ht : scalarOf m.ty with
  | classT id =>
    cases hc : env.cls? id with
    | none => simp [ht, hc]
    | some c => simp [ht, hc, h m hm id c ht hc]
  | _ => simp [ht]

theorem knownVariants_plain (env : Env) (ci : ClassInfo) (d : List (Nat × Option Nat)) (hu : ci.isUnion = false)
    (ha : ∀ m ∈ ci.members, m.anon = false) : env.knownVariants ci d = [] := by
  simp only [Env.knownVariants, hu, Bool.false_eq_true, ↓reduceIte, List.flatMap_eq_nil_iff]
  intro x hx
  have := ha x.1 (List.fst_mem_of_mem_zipIdx hx)
  simp [this]

theorem partsOf_trivial (hasDtor : Lookup.ClassId → Bool) (fuel : Nat) (p : List Nat) (a : Lookup.ClassId) (h : hasDtor a = false) :
    DtorPlan.partsOf hasDtor (fuel + 1) p (.classT a) = [] := by
  simp [DtorPlan.partsOf, h]

theorem dtorPlanOf_union (env : Env) (ci : ClassInfo) (c : ClassLayout) (h : env.layouts.cls? ci.id = some c)
    (hu : c.isUnion = true) : (env.dtorPlanOf ci).parts = [] := by
  simp [Env.dtorPlanOf, h, hu]

end Elab

namespace Layouts

theorem flatMap_congr' {α β : Type} {l : List α} {f g : α → List β} (h : ∀ x ∈ l, f x = g x) :
    l.flatMap f = l.flatMap g := by
  induction l with
  | nil => rfl
  | cons a t ih =>
    simp only [List.flatMap_cons]
    rw [h a (by simp), ih (fun x hx => h x (by simp [hx]))]

/-- An object of a type for which `dynAny` is false has no dynamic object, within its unions or not. -/
theorem dynAny_dynObjsA (L : Layouts) (fuel : Nat) : ∀ (act : List Nat → Option Nat) (nv : Bool) (t : Ty),
    dynInUnion.dynAny L fuel t = false → L.dynObjsA act fuel nv t = [] := by
  induction fuel with
  | zero => intro act nv t h; simp [dynInUnion.dynAny] at h
  | succ fuel ih =>
    intro act nv t h
    cases t with
    | array c e n =>
      simp only [dynInUnion.dynAny] at h
      simp [dynObjsA, ih _ false e h]
    | classT id =>
      simp only [dynInUnion.dynAny] at h
      cases hc : L.cls? id with
      | none => simp [hc] at h
      | some c =>
        simp only [hc, Bool.or_eq_false_iff, List.any_eq_false, List.mem_append, List.mem_map] at h
        obtain ⟨hd, hm⟩ := h
        simp only [dynObjsA, hc]
        split
        · split
          · rename_i k _
            split
            · rename_i t ht
              have := hm t (Or.inl (List.mem_of_getElem? ht))
              simp [ih _ false t (by simpa using this)]
            · rfl
          · rfl
        · simp only [hd, Bool.false_and, Bool.false_eq_true, ↓reduceIte, List.nil_append, List.append_eq_nil_iff,
            List.flatMap_eq_nil_iff]
          refine ⟨?_, ?_⟩
          · intro x hx
            have := hm x.1 (Or.inl (List.fst_mem_of_mem_zipIdx hx))
            split
            · rfl
            · simp [ih _ _ x.1 (by simpa using this)]
          · split
            · rfl
            · simp only [List.flatMap_eq_nil_iff]
              intro x hx
              have := hm (.classT x.1) (Or.inr ⟨x.1, List.fst_mem_of_mem_zipIdx hx, rfl⟩)
              simp [ih _ true (.classT x.1) (by simpa using this)]
    | _ => simp [dynObjsA]

/-- Within a type without dynamic objects within unions, the dynamic objects given the unions' active members are S56's. -/
theorem dynObjsA_eq (L : Layouts) (fuel : Nat) : ∀ (act : List Nat → Option Nat) (nv : Bool) (t : Ty),
    L.dynInUnion fuel t = false → L.dynObjsA act fuel nv t = L.dynObjsS fuel nv t := by
  induction fuel with
  | zero => intro act nv t h; simp [dynInUnion] at h
  | succ fuel ih =>
    intro act nv t h
    cases t with
    | array c e n =>
      simp only [dynInUnion] at h
      simp [dynObjsA, dynObjsS, ih _ false e h]
    | classT id =>
      simp only [dynInUnion] at h
      cases hc : L.cls? id with
      | none => simp [dynObjsA, dynObjsS, hc]
      | some c =>
        simp only [hc] at h
        simp only [dynObjsA, dynObjsS, hc]
        by_cases hu : c.isUnion = true
        · simp only [hu, ↓reduceIte, List.any_eq_false] at h ⊢
          split
          · split
            · rename_i k _ t ht
              have := h t (List.mem_of_getElem? ht)
              simp [dynAny_dynObjsA L fuel _ false t (by simpa using this)]
            · rfl
          · rfl
        · simp only [hu, Bool.false_eq_true, ↓reduceIte, List.any_eq_false, List.mem_append, List.mem_map] at h ⊢
          congr 1
          · congr 1
            apply flatMap_congr'
            intro x hx
            have := h x.1 (Or.inl (List.fst_mem_of_mem_zipIdx hx))
            split
            · rfl
            · rw [ih _ _ x.1 (by simpa using this)]
          · split
            · rfl
            · apply flatMap_congr'
              intro x hx
              have := h (.classT x.1) (Or.inr ⟨x.1, List.fst_mem_of_mem_zipIdx hx, rfl⟩)
              rw [ih _ true (.classT x.1) (by simpa using this)]
    | _ => simp [dynObjsA, dynObjsS]

theorem dynObjsActive_eq (L : Layouts) (act : List Nat → Option Nat) (t : Ty) (h : L.dynInUnion 1000 t = false) :
    L.dynObjsActive act t = L.dynObjs t :=
  dynObjsA_eq L 1000 act false t h

end Layouts

end Cxx
