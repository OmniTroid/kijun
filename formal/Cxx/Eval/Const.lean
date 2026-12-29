import Cxx.Eval.Machine
/-! The machine's constant mode (S52, DESIGN.md component 7, MODEL.md 9.2): the evaluation, at a point of semantic
analysis, of a core constant expression that invokes a defined constexpr function ([expr.const.core]/2,
[dcl.constexpr]/4: an invocation of a constexpr function produces the result of an equivalent non-constexpr function),
in the abstract machine of `Machine.lean`, each bullet of [expr.const.core]/2 a check at the step that meets it (`State.cmode`).
Semantic analysis reaches it through `Env.constHook`, which `translateWithLog` sets to `constEvalCall`: this module
imports the machine, which imports semantic analysis. Mirrored by `lang::constEvalCall` in `src/lang/machine.cpp`. -/
namespace Cxx.Eval
open Elab (NotConstant Consts ConstQuery CVal CPtr)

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

/-- At the boundary (S53), the machine's pointer value as a constant value, the inverse of `valOfC` on the allocations of
objects whose lifetime did not begin within the evaluation: the null pointer value; a pointer into such an object
(`State.outside`) as `CPtr.elem` of its root (`CRoot.obj`, with static storage duration as named), its path, element and
bound (an object that is not an array element the single element of an array of one); into a string literal object of
the evaluation (`State.cstrs`) as `CRoot.str` (static storage duration, [lex.string]/9). A pointer into an object created
within the evaluation, which has ended: into a temporary the temporary materialization conversion created, S48's
`tempResult` ([I], CWG1634); into a temporary a reference in a body of the evaluation extends, or into a variable or a
parameter of a function the evaluation invoked, `localResult` ([expr.const.init]/2, /3); (S54) into a temporary the
evaluated expression's own reference extends, still live, not in the reference yet (semantic analysis folds those its
constant evaluation reaches, `Env.foldExtends`). -/
def resultAt (s : State) (a : Nat) (path : List Nat) (i n : Nat) (single : Bool) : Except NotConstant CPtr :=
  match s.outside.find? (·.alloc == a), s.cstrs.find? (·.alloc == a) with
  | some x, _ => .ok (CPtr.elem { root := .obj x.obj x.static, path := path } i n single)
  | none, some x => .ok (CPtr.elem { root := .str x.basic x.units x.ev, path := path } i n single)
  | none, none =>
    if s.ctemps.contains a then .error .tempResult
    -- S54: one a reference in an invoked function's body extends has ended with that reference's block, a local's storage
    -- ([expr.const.init]/2: the variable to whose lifetime its lifetime is extended is a local of the function); one the
    -- evaluated expression's own reference extends is the declaration's, which semantic analysis folds (`Env.foldExtends`)
    -- where its constant evaluation reaches it
    else if s.cextends.contains a then
      if ((s.allocs[a]?).map (·.live)).getD false then
        .error (.notYet "a result pointing into a temporary a reference extends in the expression evaluated, which semantic analysis did not fold (CLAUDE.md \"Next\")")
      else .error .localResult
    else .error .localResult

/-- `resultAt` of a pointer value: an object that is not an array element the single element of an array of one. -/
def resultPtr (s : State) : Ptr → Except NotConstant CPtr
  | .null => .ok CPtr.null
  | .elem a path i n => resultAt s a path i n false
  | .whole a path past => resultAt s a path (if past then 1 else 0) 1 true

/-- The result of the constant mode as a constant value (S52): an integer, `bool`, enumeration or floating-point value
(`CVal.int`, the machine's `Val.int` being its value or its encoding, as `constEval` gives them); (S53) a pointer value
by `resultPtr`, a pointer to member value as it is; an object of class type is not in the reference yet (slice 3 of
CLAUDE.md "Next"). -/
def resultVal (s : State) : Val → Except NotConstant CVal
  | .int v => .ok (.int v)
  | .ptr p => (resultPtr s p).map .ptr
  | .memPtr m => .ok (.memPtr m)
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
                                      depth := q.depth, steps := q.steps, nontrivialDtor := q.nontrivialDtor } }
  match go.run s0 with
  | .ok v s => resultVal s v
  | .error x _ => .error (stopWhy x)

end Cxx.Eval
