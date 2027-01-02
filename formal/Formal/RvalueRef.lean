import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Rvalue references (S90; [dcl.ref]/2, /5, /7, [dcl.init.ref]/5, [expr.call]/15, [expr.const.cast]/1, /4,
[expr.prim.id.unqual]/15, [over.ics.rank]/3.2.3, Itanium ABI <type>): the cheap properties.

- `refOver_ref`, `refOver_other`, `rrefOver_ref`, `rrefOver_other`: reference collapsing through a typedef-name
  (`int& &&` is `int&`, `int&& &` is `int&`, `int&& &&` is `int&&`), a spelled reference to a reference left to `checkTy`.
- `refOver_idem`, `rrefOver_idem`: collapsing again changes nothing.
- `icsRefWith_rvalue_lvalue`, `bindRefOf_rvalue_lvalue`: no binding of an rvalue reference to an lvalue of a
  reference-related type ([over.ics.ref]/3, [dcl.init.ref]/5.4).
- `callResult_rvalue`, `callResult_lvalue`: a call whose return type is an rvalue reference is an xvalue, an lvalue
  reference an lvalue (S89's result).
- `constCast_rvalue_xvalue`: a const_cast to an rvalue reference gives an xvalue.
- `moveEligible_rvalue_local`: an id-expression naming a local rvalue reference is move-eligible, an xvalue.
- `rvalueRule_int`, `compareScs_rvalue_better`: /3.2.3 on `f(int&&)` against `f(const int&)` for an rvalue.
- `mangle_rvalue_int`, `mangle_lvalue_int`: `int&&` is `Oi`, `int&` `Ri`.
- `refOperand_lvalue`, `bindRefOf_lvalue`: for an lvalue reference (`rv` false), the functions are S89's (copied as
  `S89.refOperand`, `S89.bindRefOf`), so every program without `&&` elaborates to the tree it gave. -/
namespace Cxx

namespace Parse

theorem refOver_ref (c c' : Bool) (u : Ty) (rv : Bool) : refOver true c (.ref c' u rv) = .ref c' u false := rfl

theorem refOver_other (spec c : Bool) (t : Ty) (h : ∀ c' u rv, t ≠ .ref c' u rv) : refOver spec c t = .ref c t false := by
  unfold refOver
  split
  · rename_i c' u rv; exact absurd rfl (h c' u rv)
  · rfl

theorem rrefOver_ref (c c' : Bool) (u : Ty) (rv : Bool) : rrefOver true c (.ref c' u rv) = .ref c' u rv := rfl

theorem rrefOver_other (spec c : Bool) (t : Ty) (h : ∀ c' u rv, t ≠ .ref c' u rv) : rrefOver spec c t = .ref c t true := by
  unfold rrefOver
  split
  · rename_i c' u rv; exact absurd rfl (h c' u rv)
  · rfl

/-- `int& &&`, `int&& &` and `int&& &&` through typedef-names ([dcl.ref]/7's example `LRI&&`, `RRI&`, `RRI&&`). -/
theorem collapse_example (c : Bool) (u : Ty) :
    rrefOver true c (.ref false u false) = .ref false u false ∧ refOver true c (.ref false u true) = .ref false u false ∧
    rrefOver true c (.ref false u true) = .ref false u true := ⟨rfl, rfl, rfl⟩

theorem refOver_idem (spec c c' : Bool) (t : Ty) : refOver true c (refOver spec c' t) = refOver spec c' t := by
  have h : ∃ a u, refOver spec c' t = .ref a u false := by
    unfold refOver
    split
    · split <;> exact ⟨_, _, rfl⟩
    · exact ⟨_, _, rfl⟩
  obtain ⟨a, u, hx⟩ := h
  rw [hx]; rfl

theorem rrefOver_idem (spec c c' : Bool) (t : Ty) : rrefOver true c (rrefOver spec c' t) = rrefOver spec c' t := by
  have h : ∃ a u b, rrefOver spec c' t = .ref a u b := by
    unfold rrefOver
    split
    · split
      · rename_i a u b _; exact ⟨a, u, b, rfl⟩
      · exact ⟨_, _, _, rfl⟩
    · exact ⟨_, _, _, rfl⟩
  obtain ⟨a, u, b, hx⟩ := h
  rw [hx]; rfl

end Parse

namespace Elab

/-- S92: for an argument that designates no overload set and is no function lvalue (which binds an rvalue reference,
[dcl.init.ref]/5.3.1). -/
theorem icsRefWith_rvalue_lvalue (user : UserConvs) (env : Env) (c : Bool) (t : Ty) (r : R)
    (hl : r.cat = .lvalue) (hr : env.refRelated t r.ty = true) (ho : r.ovl = none) (hf : isFnTy r.ty = false) :
    icsRefWith user env c t r true = .ok none := by
  have hne : (Cat.lvalue != Cat.lvalue) = false := rfl
  obtain ⟨e, ty, cat, cst, zl, bit, ovl⟩ := r
  simp only at hl hr ho hf
  subst hl; subst ho
  unfold icsRefWith
  simp only [ovlSelect]
  cases ty
  case func => simp [isFnTy] at hf
  all_goals (simp only [hne, hr, Bool.false_eq_true, ite_false, ite_true, pure, Except.pure]; split <;> rfl)

theorem bindRefOf_rvalue_lvalue (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R)
    (use : RefUse) (hl : r.cat = .lvalue) (hr : env.refRelated t r.ty = true) :
    bindRefOf conv env c t true r use =
      err env "an rvalue reference cannot bind to an lvalue of a reference-related type ([dcl.init.ref]/5.4)" := by
  have hx : (Cat.lvalue == Cat.xvalue) = false := rfl
  have hll : (Cat.lvalue == Cat.lvalue) = true := rfl
  unfold bindRefOf
  simp [hl, hx, hll, rvalueRefBlocked, hr]

/-- S92: of a reference to an object type (a reference to function gives a function lvalue, [expr.call]/15). -/
theorem callResult_rvalue (c : Bool) (t : Ty) (rc : Bool) (call : TExpr) (hf : isFnTy t = false) :
    (callResult (.ref c t true) rc call).cat = .xvalue := by
  cases t <;> simp_all [callResult, isFnTy]

theorem callResult_lvalue (c : Bool) (t : Ty) (rc : Bool) (call : TExpr) (hf : isFnTy t = false) :
    callResult (.ref c t false) rc call = { e := .refGlv call, ty := t, cat := .lvalue, const := c } := by
  cases t <;> simp_all [callResult, isFnTy]

/-- S92, [expr.call]/15: a call returning a reference to function, lvalue or rvalue, is a function lvalue. -/
theorem callResult_fn (c : Bool) (r : Ty) (ps : List Ty) (cl rv rc : Bool) (call : TExpr) :
    callResult (.ref c (.func r ps cl rc) rv) rc call = { e := call, ty := .func r ps cl rc, cat := .lvalue } := rfl

theorem constCast_rvalue_xvalue (env : Env) (tc : Bool) (t : Ty) (r r' : R)
    (h : constCast env (.ref tc t true) r = .ok r') : r'.cat = .xvalue := by
  unfold constCast at h
  generalize constCastOperand true r = q at h
  simp only [Bool.true_and, Bool.not_true, Bool.false_and, Bool.false_eq_true, ite_false] at h
  repeat' (first | (split at h) | (cases h; done))
  all_goals first | (cases h; rfl) | simp_all

theorem moveEligible_rvalue_local (n : String) (ref : Ref) (r : R) (ty : Ty) (v : Lookup.VarId)
    (h : r.e = .refGlv (.load ty (.var (.var v) false))) (hc : r.cat = .lvalue) :
    (moveEligible (.ident n ref) r true).cat = .xvalue := by
  have hl : (Cat.lvalue == Cat.lvalue) = true := rfl
  unfold moveEligible
  rw [h]
  simp [hc, hl]

/-- A local reference not of rvalue reference type (`rvLocal` false) is not implicitly movable: it keeps its category. -/
theorem moveEligible_lvalue_local (n : String) (ref : Ref) (r : R) (ty : Ty) (v : Lookup.VarId)
    (h : r.e = .refGlv (.load ty (.var (.var v) false))) : moveEligible (.ident n ref) r false = r := by
  unfold moveEligible
  rw [h]
  simp

end Elab

namespace Overload

/-- [over.ics.rank]/3.2.3: `int&&` bound to an rvalue beats `const int&` bound to it. -/
theorem rvalueRule_int :
    rvalueRule { src := .basic .int, ref := some { const := false, ty := .basic .int, rvalueRef := true, toRvalue := true } }
      { src := .basic .int, ref := some { const := true, ty := .basic .int, toRvalue := true } } = true ∧
    rvalueRule { src := .basic .int, ref := some { const := true, ty := .basic .int, toRvalue := true } }
      { src := .basic .int, ref := some { const := false, ty := .basic .int, rvalueRef := true, toRvalue := true } } = false :=
  ⟨rfl, rfl⟩

theorem compareScs_rvalue_better :
    compareScs { src := .basic .int, ref := some { const := false, ty := .basic .int, rvalueRef := true, toRvalue := true } }
      { src := .basic .int, ref := some { const := true, ty := .basic .int, toRvalue := true } } = .better := by
  decide

end Overload

namespace Mangle

theorem mangle_rvalue_int (C : Ctx) : mangle C (.ref false (.basic .int) true) = .ok "Oi" := by
  rfl

theorem mangle_lvalue_int (C : Ctx) : mangle C (.ref false (.basic .int) false) = .ok "Ri" := by
  rfl

end Mangle

namespace S89

open Elab

def refOperand (env : Env) (c : Bool) (t : Ty) (r0 : R) : Except Err R :=
  let r0 := refPrvalue c r0
  if r0.bit.isNone && (c || !r0.const || r0.cat == .prvalue) then env.asBase t r0 else pure r0

def bindRefOf (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R) (use : RefUse) :
    Except Err (TExpr × Option TExpr) := do
  let compatible := Overload.qualConv (.ptr r.const r.ty) (.ptr c t) && r.bit.isNone
  let temporary : Except Err (TExpr × Option TExpr) :=
    if use == .returned then err env "a return statement binds a reference to a temporary"
    else err env "a mem-initializer binds a reference member to a temporary"
  let ownRule := use == .returned || use == .memInit
  if r.cat == .lvalue && compatible then
    if ownRule && boundTemp r.e then temporary else pure (.addr r.e, none)
  else if !c then err env "a reference to a non-const type cannot bind to this expression"
  else if r.cat == .xvalue && compatible then
    if ownRule && boundTemp r.e then temporary else pure (.addr r.e, none)
  else do
    let v ← conv t r
    match use with
    | .variable => do env.dtorCheck t; pure (.intLit .int 0, some v)
    | .argument | .cast | .member => do env.dtorCheck t; pure (.addr (.constObj (.temp t v)), none)
    | .returned | .memInit => temporary

end S89

namespace Elab

theorem refOperand_lvalue (env : Env) (c : Bool) (t : Ty) (r : R) : refOperand env c t false r = S89.refOperand env c t r := by
  simp [refOperand, S89.refOperand]

theorem bindRefOf_lvalue (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R) (use : RefUse) :
    bindRefOf conv env c t false r use = S89.bindRefOf conv env c t r use := by
  unfold bindRefOf S89.bindRefOf
  simp only [Bool.not_false, Bool.true_and, ite_false, Bool.false_eq_true]
  cases c <;> cases use <;> simp

end Elab

end Cxx
