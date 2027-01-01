import Cxx.Eval.Const
/-! The constant evaluation of calls of constexpr functions, slice 3b (S56; [expr.const.core]/2, /9, [class.virtual]/2,
[expr.call]/2, [class.cdtor]/4 to /6, [expr.dynamic.cast]/9, /10, [expr.typeid]/3, /4, [dcl.constexpr]/4, /6; DESIGN.md
component 7, MODEL.md 9.2): objects of polymorphic classes and of classes with virtual base classes, member and virtual calls,
`dynamic_cast` and `typeid` in the machine's constant mode. The cheap properties:

- `snapshot_vtables`, `snapshot_dynClasses`, `vtables_cls`, `dynTables_cls`: the snapshot's tables of final overriders and of
  base class subobjects are those `Elab.finish` gives the program at the end (`Env.vtables`, `Env.dynTables`, the same
  functions), one per polymorphic class complete at the point (step 1).
- `dynObjs_scalar`, `foldRecords_nondyn`, `foldObject_nondyn`: a class without dynamic subobjects gets no records in its
  folded form, which is S55's `build` of literals (`S55.foldObject`, copied).
- `dynRecords_nil`: for an object without dynamic subobjects, the records of a completed construction the constant mode
  writes for an outside object are nothing, so `outsideVarF` makes such an object as S55 did.
- `constMember_ref`, `constMember_call`, `constMember_undefined`: in reference execution the check of a member function's
  invocation does nothing; in the constant mode a non-constexpr or undefined constexpr function stops with that rule.
- `resultAt_typeInfo`, `resultAt_unspec`: at the boundary a pointer into the constant mode's `type_info` object of a type is
  one into that type's `type_info` object (`CRoot.typeInfo`), and one into the unspecified object of a reference not usable
  is `unknownRef` (S41's reading).
- `dynUnknownAt_created`: the dynamic type of an object created within the evaluation is never constexpr-unknown. -/
namespace Cxx

namespace Elab

theorem snapshot_vtables (env : Env) : env.snapshot.vtables = env.vtables := rfl

theorem snapshot_dynClasses (env : Env) : env.snapshot.dynClasses = env.dynTables := rfl

/-- Each table of final overriders of the snapshot is a polymorphic class's complete at the point. -/
theorem vtables_cls (env : Env) (v : VTable) (h : v ∈ env.vtables) :
    ∃ ci ∈ env.classes, ci.virtuals.isEmpty = false ∧ v.cls = ci.id := by
  simp only [Env.vtables, List.mem_map, List.mem_filter] at h
  obtain ⟨ci, ⟨hm, ht⟩, rfl⟩ := h
  exact ⟨ci, hm, by simpa using ht, rfl⟩

/-- Each table of base class subobjects of the snapshot is a polymorphic class's complete at the point. -/
theorem dynTables_cls (env : Env) (d : DynCast.DynClass) (h : d ∈ env.dynTables) :
    ∃ ci ∈ env.classes, ci.virtuals.isEmpty = false ∧ d = env.dynClassOf ci := by
  simp only [Env.dynTables, List.mem_map, List.mem_filter] at h
  obtain ⟨ci, ⟨hm, ht⟩, rfl⟩ := h
  exact ⟨ci, hm, by simpa using ht, rfl⟩

theorem dynObjs_scalar (L : Layouts) (b : Basic) : L.dynObjs (.basic b) = [] := by
  simp [Layouts.dynObjs, Layouts.dynObjsS]

/-- S55's folded form of a class initialization: a `build` of the literals of its constituent values (`Env.foldLits`, S55's
body of `Env.foldObject`). -/
def S55.foldObject (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) : Except NotConstant TExpr := do
  let lits ← env.foldLits c vals
  pure (.build (.classT c) lits)

/-- A class with no dynamic subobject outside unions and none within them gets no records in its folded form (S60: whatever
the union records of its values, `Layouts.dynObjsActive_eq` in `Formal/VariantSpecial.lean`, proved there; restated here
with that equation as its hypothesis). -/
theorem foldRecords_nondyn (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal))
    (he : env.layouts.dynObjsActive (unionActive vals) (.classT c) = env.layouts.dynObjs (.classT c))
    (hd : env.layouts.dynObjs (.classT c) = []) : env.foldRecords c vals = [] := by
  simp [Env.foldRecords, he, hd]

/-- For such a class the folded form is S55's, with S83's mark of its padding bits first (`TExpr.padding .maybeZero`). -/
theorem foldObject_nondyn (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal))
    (h : env.foldRecords c vals = []) : env.foldObject c vals = (S55.foldObject env c vals).map fun x => match x with
      | .build t lits => .build t (([], .padding .maybeZero) :: lits)
      | x => x := by
  simp only [Env.foldObject, S55.foldObject, h, bind, Except.bind]
  cases env.foldLits c vals <;> simp [pure, Except.pure, Except.map]

end Elab

namespace Eval
open Elab (CPtr CVal NotConstant)

theorem dynRecords_nil (loc : Loc) (ty : Ty) (s : State)
    (he : ∀ act, s.layouts.dynObjsActive act ty = s.layouts.dynObjs ty) (h : s.layouts.dynObjs ty = []) :
    (dynRecords loc ty).run s = .ok () s := by
  simp [dynRecords, he, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure, EStateM.pure,
    List.forM]

theorem constMember_ref (f : Lookup.FunId) (s : State) (h : s.cmode = none) :
    (constMember f).run s = .ok () s := by
  simp [constMember, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure, EStateM.pure]

/-- [expr.const.core]/2: "an invocation of a non-constexpr function", for the member function a member call invokes (for a
virtual call its final overrider), before any step of its body. -/
theorem constMember_call (f : Lookup.FunId) (s : State) (cm : ConstMode) (h : s.cmode = some cm)
    (hc : cm.callWhy f false = .call) :
    (constMember f).run s = .error (.notConst .call) s := by
  simp [constMember, h, hc, notConst, stop, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run,
    throw, throwThe, MonadExceptOf.throw, EStateM.throw]

/-- "an invocation of an undefined constexpr function", likewise. -/
theorem constMember_undefined (f : Lookup.FunId) (s : State) (cm : ConstMode) (h : s.cmode = some cm)
    (hc : cm.callWhy f false = .undefinedConstexpr) :
    (constMember f).run s = .error (.notConst .undefinedConstexpr) s := by
  simp [constMember, h, hc, notConst, stop, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run,
    throw, throwThe, MonadExceptOf.throw, EStateM.throw]

theorem resultAt_typeInfo (s : State) (a : Nat) (path : List Nat) (i n : Nat) (single : Bool) (t : Ty)
    (h0 : s.outside.find? (·.alloc == a) = none) (h1 : s.cstrs.find? (·.alloc == a) = none)
    (h : s.ctinfos.find? (·.2 == a) = some (t, a)) :
    resultAt s a path i n single = .ok (CPtr.elem { root := .typeInfo t, path := path } i n single) := by
  simp [resultAt, h0, h1, h]

theorem resultAt_unspec (s : State) (a : Nat) (path : List Nat) (i n : Nat) (single : Bool)
    (h0 : s.outside.find? (·.alloc == a) = none) (h1 : s.cstrs.find? (·.alloc == a) = none)
    (hi : s.ctinfos.find? (·.2 == a) = none) (hu : s.cunspec.any (·.2 == a) = true) :
    resultAt s a path i n single = .error .unknownRef := by
  simp [resultAt, h0, h1, hi, hu]

/-- An object created within the evaluation, neither an outside object nor an unspecified one, has no constexpr-unknown
dynamic type. -/
theorem dynUnknownAt_created (a : Nat) (s : State) (h0 : s.outside.find? (·.alloc == a) = none)
    (hu : s.cunspec.any (·.2 == a) = false) :
    (dynUnknownAt a).run s = .ok none s := by
  simp [dynUnknownAt, h0, hu, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure,
    EStateM.pure]

end Eval
end Cxx
