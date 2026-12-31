import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! A `dynamic_cast` whose result is the operand or its implicit conversion, checked by [basic.life]/7, /8 and
[expr.dynamic.cast]/7 (S75; MODEL.md 9.1's S75 [D] and [I]s, 9.4's S75 [I]). The cheap properties:

- `kids_dynCheck`, `seq_dynCheck`, `constPtr_dynCheck`, `constPath_dynCheck`, `whyNot_dynCheck`: the node the machine checks is
  its operand to the walkers, the sequencing step and constant evaluation, so every constant evaluation is unchanged.
- `dynOperand_null`: the check passes the null pointer value ([expr.dynamic.cast]/4, /6); `dynLife_ok`: an object within its
  lifetime whose allocation records no construction state (no ended lifetime, no vacant place, no union on its path) passes. -/
namespace Cxx

theorem kids_dynCheck (c : Lookup.ClassId) (g : Bool) (a : TExpr) : (TExpr.dynCheck c g a).kids = [a] := rfl

theorem seq_dynCheck (o : Seq) (f : Nat) (c : Lookup.ClassId) (g : Bool) (a : TExpr) :
    Sequencing.expr o (f + 1) (TExpr.dynCheck c g a) = TExpr.dynCheck c g (Sequencing.expr o f a) := by
  simp [Sequencing.expr]

namespace Elab

theorem constPtr_dynCheck (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    constPtr t L consts (.dynCheck c g p) = constPtr t L consts p := by
  rw [constPtr]

theorem constPath_dynCheck (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    constPath t L consts (.refGlv (.dynCheck c g p)) = constPath t L consts (.refGlv p) := by
  rw [constPath, constPath, constPtr_dynCheck]

theorem whyNot_dynCheck (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (c : Lookup.ClassId) (g : Bool) (p : TExpr) :
    whyNot t L consts nu cw (fuel + 1) (.dynCheck c g p) = whyNot t L consts nu cw fuel p := by
  simp only [whyNot]

end Elab

namespace Eval

theorem dynOperand_null (cls : Lookup.ClassId) (glv : Bool) (s : State) :
    (dynOperand cls .null glv).run s = .ok .null s := by
  have h : (Ptr.null == Ptr.null) = true := rfl
  simp [dynOperand, h, pure, EStateM.pure, EStateM.run]

theorem stateOf_go_nil (L : Layouts) (a : Alloc) (hs : a.states = []) :
    ∀ (pre p : List Nat), stateOf.go L a pre p none = none := by
  intro pre p
  induction p generalizing pre with
  | nil => rfl
  | cons k rest ih => simp [stateOf.go, hs, ih]

theorem stateOf_nil (L : Layouts) (a : Alloc) (p : List Nat) (hs : a.states = []) : stateOf L a p = none := by
  unfold stateOf
  simp [hs, stateOf_go_nil L a hs]

theorem endedCase_nil (a : Alloc) (p : List Nat) (he : a.ended = []) : endedCase a p = none := by
  simp [endedCase, he]

/-- An object of the class within its lifetime, in an allocation that records no construction state, no ended lifetime, no
vacant place, and no union on its path: the check passes it. -/
theorem dynLife_ok (L : Layouts) (a : Alloc) (path : List Nat) (cls : Lookup.ClassId) (hl : a.live = true)
    (hn : a.noObj = false) (hty : unqual (L.typeAt a.ty path) = .classT cls) (he : a.ended = []) (hv : a.vacant = [])
    (hu : unionSteps L a.ty [] path = []) (hs : a.states = []) : dynLife L a path cls = .ok := by
  simp [dynLife, hl, hn, hty, endedCase_nil a path he, hv, hu, stateOf_nil L a path hs, hs]

end Eval
end Cxx
