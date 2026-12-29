import Cxx.Eval.Machine
/-! The machine's constant mode (S52, DESIGN.md component 7, MODEL.md 9.2): the evaluation, at a point of semantic
analysis, of a core constant expression that invokes a defined constexpr function ([expr.const.core]/2,
[dcl.constexpr]/4: an invocation of a constexpr function produces the result of an equivalent non-constexpr function),
in the abstract machine of `Machine.lean`, each bullet of [expr.const.core]/2 a check at the step that meets it (`State.cmode`).
Semantic analysis reaches it through `Env.constHook`, which `translateWithLog` sets to `constEvalCall`: this module
imports the machine, which imports semantic analysis. Mirrored by `lang::constEvalCall` in `src/lang/machine.cpp`. -/
namespace Cxx.Eval
open Elab (NotConstant Consts ConstQuery CVal)

/-- The rule of [expr.const.core]/2 a stop of the constant mode names: an operation with undefined or erroneous behavior
(the machine's `.undefined` and `.erroneous` stops, its message the rule), a comparison whose result is unspecified, the
check of a bullet (`Stop.notConst`); the machine's own limits and internal stops are not in the reference yet, never
ill-formed. -/
def stopWhy : Stop → NotConstant
  | .notConst r => r
  | .undefined m | .erroneous m => .operation m
  | .unspecified _ => .unspecified
  | .notYet m => .notYet m
  | .limit m => .notYet s!"a limit of the abstract machine ({m})"
  | .internal m => .notYet s!"an internal stop of the abstract machine ({m})"
  | .thrown .. => .exception
  | .terminate _ => .exception

/-- The result of the constant mode as a constant value (S52): an integer, `bool`, enumeration or floating-point value
(`CVal.int`, the machine's `Val.int` being its value or its encoding, as `constEval` gives them); a pointer, a pointer
to member, an object of class type are not in the reference yet (slices 2 and 3 of CLAUDE.md "Next"). -/
def resultVal : Val → Except NotConstant CVal
  | .int v => .ok (.int v)
  | .ptr _ => .error (.notYet "a result of pointer type (slice 2 of the constant evaluation of calls, CLAUDE.md \"Next\")")
  | .memPtr _ => .error (.notYet "a result of pointer to member type (slice 2 of the constant evaluation of calls, CLAUDE.md \"Next\")")
  | .obj _ => .error (.notYet "a result of class type (slice 3 of the constant evaluation of calls, CLAUDE.md \"Next\")")
  | .void | .dyn .. => .error (.notYet "a result that is not a value")

/-- The machine's fuel in the constant mode: larger than any depth the policy's limits allow, so they decide
(DESIGN.md "Termination"). -/
def constFuel : Nat := 100000000

/-- [expr.const.core]/2: `e` evaluated as a core constant expression in the machine's constant mode, at the point the
query describes (S52): a fresh state (no output, no program start, `constPhase` unset), the program's snapshot, the
objects whose lifetime did not begin within the evaluation made on demand (`outsideVar`), the open orders lexical
([intro.execution]/16); its value at the boundary (`resultVal`), or the rule it meets (`stopWhy`). The machine's own
step limit is a multiple of the policy's count of full-expressions, so that the policy decides. -/
def constEvalCall (q : ConstQuery) (e : TExpr) : Except NotConstant CVal :=
  let c : Ctx := { target := q.target, prog := q.prog, frame := {} }
  let go : M Val := fullExprD constFuel c (evalR constFuel c e)
  let s0 : State := { layouts := q.prog.layouts, target := q.target, stepLimit := 64 * q.steps + 1000000,
                      cmode := some { consts := q.consts, callWhy := q.callWhy, notUsable := q.notUsable,
                                      depth := q.depth, steps := q.steps } }
  match go.run s0 with
  | .ok v _ => resultVal v
  | .error x _ => .error (stopWhy x)

end Cxx.Eval
