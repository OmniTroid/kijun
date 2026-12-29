import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! The constant evaluation of calls of constexpr functions, slice 3a (S55; [dcl.constexpr]/4, /6, [expr.const.core]/2,
[expr.const.const]/4, [expr.const.defns]/3, [expr.call]/7, [class.dtor]/13; DESIGN.md component 7, MODEL.md 9.2):
constructors and destructors of classes without records of the dynamic type, class results and constant destruction in the
machine's constant mode (`constCtor`, `constDtor` in `Cxx/Eval/Machine.lean`; `objVals`, `resultValIn`, `constEvalObj`,
`constEvalDestroy` in `Cxx/Eval/Const.lean`; `Env.dtorPlans`, `Env.foldObject`, `Env.foldValue` in `Cxx/Sema/Elab.lean`;
`Sequencing.paramEndsOf`).

- `snapshot_dtors`, `snapshot_nontrivialCtors`, `dtorPlans_cls`: the snapshot's plans of destruction are those of the classes
  complete at the point whose destructor is not trivial, the function `Elab.finish` gives the program's at the end with
  (step 1), one per such class.
- `paramEndsOf_funs`, `paramEndsOf_not_class`, `paramEndsOf_atExit`: the constant mode's points of destruction of parameters
  are the policy's (`Sequencing.paramAtEnd`), so S52's reading (every parameter ends when its function exits) for a type that
  is not a class under either choice and for every type under `ParamEnd.atExit`.
- `constCtor_ref`, `constDtor_ref`: in reference execution the checks of the constant mode do nothing.
- `constCtor_call`, `constCtor_undefined`: in the constant mode the invocation of a constructor that `Env.callWhy` calls a
  non-constexpr or undefined constexpr function stops with that rule before any step of the constructor;
  `ctorInto_checks_first`: `ctorInto` runs that check first.
- `resultValIn_none`, `resultValIn_int`, `resultValIn_memPtr`: a scalar of a class result is a constant value as a scalar
  result is (`resultVal`), but for a pointer into the result object itself; `objVals_none`, `objVals_some`: a scalar without
  a value makes the class result no constant expression ([expr.const.const]/4), one with a value is its only constituent
  value.
- `foldObject_build`: the folded form of a class result is a `build` of literals.
-/
namespace Cxx

namespace Elab

theorem snapshot_dtors (env : Env) : env.snapshot.dtors = env.dtorPlans := rfl

theorem snapshot_nontrivialCtors (env : Env) : env.snapshot.nontrivialCtors = env.nontrivialCtors := rfl

/-- Each plan of the snapshot is a class's complete at the point, whose destructor is not trivial. -/
theorem dtorPlans_cls (env : Env) (p : DtorPlan) (h : p ∈ env.dtorPlans) :
    ∃ ci ∈ env.classes, ci.trivialDtor = false ∧ p.cls = ci.id := by
  simp only [Env.dtorPlans, List.mem_map, List.mem_filter] at h
  obtain ⟨ci, ⟨hm, ht⟩, rfl⟩ := h
  exact ⟨ci, hm, by simpa using ht, rfl⟩

/-- The folded form of a class result is a `build` of the class's type. -/
theorem foldObject_build (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) (x : TExpr)
    (h : env.foldObject c vals = .ok x) : ∃ lits, x = .build (.classT c) lits := by
  simp only [Env.foldObject, bind, Except.bind] at h
  split at h
  · simp at h
  · rename_i lits _
    split at h
    · simp at h
    · rename_i recs _
      simp only [pure, Except.pure, Except.ok.injEq] at h
      exact ⟨lits ++ recs, h.symm⟩

end Elab

namespace Sequencing

theorem paramEndsOf_funs (p : Policy) (prog : Program) :
    (paramEndsOf p prog).funs.map (·.paramsAtEnd) = prog.funs.map fun f => f.params.map fun (_, t) => paramAtEnd p prog t := by
  simp [paramEndsOf]

/-- For a parameter of a type that is not a class, S52's reading under either choice. -/
theorem paramEndsOf_not_class (p : Policy) (prog : Program) (ty : Ty) (h : ∀ id, ty ≠ .classT id) :
    paramAtEnd p prog ty = false := by
  unfold paramAtEnd
  split
  · rename_i id _; exact absurd rfl (h id)
  · rfl
  · rfl

/-- Under `ParamEnd.atExit` every parameter ends when its function exits, S52's reading for every type. -/
theorem paramEndsOf_atExit (p : Policy) (prog : Program) (hp : p.paramEnd = .atExit) :
    ∀ f ∈ (paramEndsOf p prog).funs, f.paramsAtEnd.all (· == false) = true := by
  intro f hf
  simp only [paramEndsOf, List.mem_map] at hf
  obtain ⟨g, _, rfl⟩ := hf
  simp [paramAtEnd, hp]

end Sequencing

namespace Eval
open Elab (CPtr CVal NotConstant)

theorem constCtor_ref (f : Lookup.FunId) (loc : Loc) (s : State) (h : s.cmode = none) :
    (constCtor f loc).run s = .ok () s := by
  simp [constCtor, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure, EStateM.pure]

theorem constDtor_ref (f : Lookup.FunId) (s : State) (h : s.cmode = none) :
    (constDtor f).run s = .ok () s := by
  simp [constDtor, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure, EStateM.pure]

/-- [expr.const.core]/2: "an invocation of a non-constexpr function", before any step of the constructor. -/
theorem constCtor_call (f : Lookup.FunId) (loc : Loc) (s : State) (cm : ConstMode) (h : s.cmode = some cm)
    (hc : cm.callWhy f false = .call) :
    (constCtor f loc).run s = .error (.notConst .call) s := by
  simp [constCtor, h, hc, notConst, stop, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run,
    throw, throwThe, MonadExceptOf.throw, EStateM.throw]

/-- "an invocation of an undefined constexpr function", before any step of the constructor. -/
theorem constCtor_undefined (f : Lookup.FunId) (loc : Loc) (s : State) (cm : ConstMode) (h : s.cmode = some cm)
    (hc : cm.callWhy f false = .undefinedConstexpr) :
    (constCtor f loc).run s = .error (.notConst .undefinedConstexpr) s := by
  simp [constCtor, h, hc, notConst, stop, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run,
    throw, throwThe, MonadExceptOf.throw, EStateM.throw]

/-- `ctorInto` makes the constant mode's check of the invocation before it initializes the parameters. -/
theorem ctorInto_checks_first (fuel : Nat) (c : Ctx) (f : Lookup.FunId) (args : List TExpr) (o : Seq) (loc : Loc)
    (complete finish : Bool) :
    ∃ k : Unit → M Unit, ctorInto (fuel + 1) c f args o loc complete finish = constCtor f loc >>= k :=
  ⟨_, by simp only [ctorInto]; rfl⟩

theorem resultValIn_none (s : State) (v : Val) (h : s.cresult = none) : resultValIn s v = resultVal s v := by
  unfold resultValIn
  split <;> simp_all

theorem resultValIn_int (s : State) (v : Int) : resultValIn s (.int v) = .ok (.int v) := rfl

theorem resultValIn_memPtr (s : State) (m : Option MemPtrV) : resultValIn s (.memPtr m) = .ok (.memPtr m) := rfl

/-- [expr.const.const]/4: a scalar of the result object without a value. -/
theorem objVals_none (L : Layouts) (cells : Array (Option Val)) (fuel : Nat) (b : Basic) (off : Nat) (path : List Nat)
    (nv : Bool) (h : cells[off]? = some none) : objVals L cells (fuel + 1) nv (.basic b) off path = .error .erroneousResult := by
  simp [objVals, h]

theorem objVals_some (L : Layouts) (cells : Array (Option Val)) (fuel : Nat) (b : Basic) (off : Nat) (path : List Nat)
    (v : Val) (nv : Bool) (h : cells[off]? = some (some v)) : objVals L cells (fuel + 1) nv (.basic b) off path = .ok [(path, v)] := by
  simp [objVals, h]

end Eval
end Cxx
