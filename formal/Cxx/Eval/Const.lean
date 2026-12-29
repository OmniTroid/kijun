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
    -- S56: into the constant mode's `type_info` object of a type, as the `type_info` object of that type
    match s.ctinfos.find? (·.2 == a) with
    | some (t, _) => .ok (CPtr.elem { root := .typeInfo t, path := path } i n single)
    | none =>
    -- S56: into the unspecified object a reference not usable is treated as binding to (S41's reading)
    if s.cunspec.any (·.2 == a) then .error .unknownRef
    else if s.ctemps.contains a then .error .tempResult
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

/-- S55: a scalar of the result object of a class prvalue (`constEvalObj`) as a constant value: a pointer into that object
itself (`State.cresult`) as one into the variable's or temporary's object it is (`CRoot.obj`, with its storage duration),
any other value by `resultVal`. -/
def resultValIn (s : State) : Val → Except NotConstant CVal
  | .ptr (.elem a path i n) => match s.cresult with
    | some (o, g, r) => if r == a then .ok (.ptr (CPtr.elem { root := .obj o g, path := path } i n false)) else resultVal s (.ptr (.elem a path i n))
    | none => resultVal s (.ptr (.elem a path i n))
  | .ptr (.whole a path past) => match s.cresult with
    | some (o, g, r) => if r == a then .ok (.ptr (CPtr.elem { root := .obj o g, path := path } (if past then 1 else 0) 1 true)) else resultVal s (.ptr (.whole a path past))
    | none => resultVal s (.ptr (.whole a path past))
  | v => resultVal s v

/-- S55: the constituent values of the object of type `ty` whose cells start at `off` among `cells` ([intro.object]/12: of a
scalar its value; otherwise those of its direct subobjects other than inactive union members), each with its path below
`path`: array elements in order, a class's members (its base class subobjects first) in order, a union's active member
(the union's first cell records it). A scalar without a value (one no initialization reached, [basic.indet]/1) makes the prvalue no constant
expression ([expr.const.const]/4, `NotConstant.erroneousResult`). S56: an object of a dynamic class too (before, `dynSlice`
stopped): a record of the dynamic type is no scalar of the object and no constituent value, so it is not given (the folded
form writes the records of a completed construction, `Env.foldObject`); the places of virtual base classes among a class's
bases hold no subobject of the object (`ClassLayout.isVirtualSlot`), and a most derived object's (`nv` false) virtual base
class subobjects follow its members, by the index of each after them (`ClassLayout.vbases`, as `Layouts.canon` gives their
paths), a base class subobject having only its non-virtual part (`nv`). S57: each union with the record of its active
member at its own path, as `Elab.CVal.unionRec` (`-1` for none), so the boundary tells a member without scalars and no
member apart (`Env.foldLits`). -/
def objVals (L : Layouts) (cells : Array (Option Val)) : Nat → Bool → Ty → Nat → List Nat → Except NotConstant (List (List Nat × Val))
  | 0, _, _, _, _ => .error (.notYet "an object nested too deeply for the constant mode's boundary")
  | fuel + 1, _, .array _ e n, off, path =>
    (List.range n).foldlM (fun acc i => do
      pure (acc ++ (← objVals L cells fuel false e (off + i * L.cellCount e) (path ++ [i])))) []
  | fuel + 1, nv, .classT id, off, path =>
    match L.cls? id with
    | none => .error (.notYet "an object of a class without a layout at the constant mode's boundary")
    | some c =>
      -- S57: the record of its active member at its own path first (`Elab.CVal.unionRec`), then the member's constituent
      -- values; a union without an active member has none ([intro.object]/12: an inactive union elemental subobject's are
      -- not among them; before S57 not in the reference yet)
      if c.isUnion then
        match cells[off]? with
        | some (some (.int k)) =>
          match c.members[k.toNat]? with
          | some t => do
            pure ((path, .int k) :: (← objVals L cells fuel false t (off + L.cellIndex (.classT id) [k.toNat]) (path ++ [k.toNat])))
          | none => .error (.notYet "a union whose record of its active member names no member")
        | _ => .ok [(path, .int (-1))]
      else do
        let ms ← c.members.zipIdx.foldlM (fun acc (t, k) =>
          if c.isVirtualSlot k then pure acc else do
            pure (acc ++ (← objVals L cells fuel (decide (k < c.bases)) t (off + L.cellIndex (.classT id) [k]) (path ++ [k])))) []
        if nv then pure ms
        else c.vbases.zipIdx.foldlM (fun acc (v, j) => do
          pure (acc ++ (← objVals L cells fuel true (.classT v) (off + L.cellIndex (.classT id) [c.members.length + j])
            (path ++ [c.members.length + j])))) ms
  | _ + 1, _, _, off, path =>
    match cells[off]? with
    | some (some v) => .ok [(path, v)]
    | _ => .error .erroneousResult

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
  | .ok v s => resultVal s v
  | .error x _ => .error (stopWhy x)

/-- S55 (DESIGN.md component 7's S55 [D]): the initialization of the subobject at `p`, of class type, of an object of type
`ty` by the class prvalue `e` (a constructor's or a class result's initialization), evaluated as a core constant expression
in the machine's constant mode, as `constEvalCall` evaluates a value: the object an allocation created within the
evaluation, registered as the result object of the variable or temporary `obj` if given (`State.cresult`: its name in its
own initializer designates it, and a pointer into it at the boundary points into that object), the subobject's
construction not begun when a constructor initializes it (`TExpr.byCtor`; MODEL.md 9.1's `declUnconstructed`, so
[class.cdtor]/1, /3 are checked as at run time), the initialization one full-expression (`fullExprD`: its temporaries
destroyed at its end, [class.temporary]/4); its constituent values by their paths from the subobject (`objVals`), each a
constant value by `resultValIn` ([expr.const.init]/2, /3 for pointers, as for a scalar result), or the rule it meets. -/
def constEvalObj (q : ConstQuery) (obj : Option (Obj × Bool)) (ty : Ty) (p : List Nat) (e : TExpr) :
    Except NotConstant (List (List Nat × CVal)) :=
  let c : Ctx := { target := q.target, prog := q.prog, frame := {} }
  let L := q.prog.layouts
  let go : M Nat := do
    let a ← alloc ty (noCells L ty)
    if let some (o, g) := obj then modify fun s => { s with cresult := some (o, g, a) }
    let loc : Loc := { alloc := a, path := p }
    if e.byCtor then setStateAt loc .unconstructed
    fullExprD constFuel c (initSub constFuel c loc e)
    pure a
  let s0 : State := { layouts := L, target := q.target, stepLimit := 64 * q.steps + 1000000,
                      cmode := some { consts := q.consts, callWhy := q.callWhy, notUsable := q.notUsable,
                                      depth := q.depth, steps := q.steps } }
  match go.run s0 with
  | .ok a s =>
    match s.allocs[a]? with
    | none => .error (.notYet "an internal stop of the abstract machine (the result object's allocation)")
    | some al => do
      -- the subobject a most derived object unless it is a base class subobject (`Layouts.latticeRoot`), which has its
      -- non-virtual part only
      let vs ← objVals L al.cells 1000 (L.latticeRoot ty p != p) (L.typeAt ty p) (L.cellIndex ty p) []
      vs.mapM fun (q, v) => do pure (q, ← resultValIn s v)
  | .error x _ => .error (stopWhy x)

/-- S55: [expr.const.defns]/3's hypothetical expression `E` "whose only effect is to destroy" the object `o` of type `ty`
(with static storage duration if `static`), evaluated as a core constant expression in the machine's constant mode "if
the lifetime of `a` and its non-mutable subobjects ... were considered to start within `E`": the object an allocation with
the values `Consts.vals` has (`outsideVar`, so a pointer value of it into itself designates it), then no longer an object
whose lifetime did not begin within the evaluation (its reads and modifications constant), destroyed by its class's plan
(`destroyObj`: its destructor's body, then its subobjects, [class.dtor]/13; an array's elements in the reverse order) in one
full-expression; `ok` if it is a core constant expression, else the rule it meets. -/
def constEvalDestroy (q : ConstQuery) (o : Obj) (static : Bool) (ty : Ty) : Except NotConstant Unit :=
  let c : Ctx := { target := q.target, prog := q.prog, frame := {} }
  let go : M Unit := do
    let loc ← outsideVar o static
    modify fun s => { s with outside := s.outside.filter (·.alloc != loc.alloc) }
    fullExprD constFuel c (destroyObj constFuel c loc ty)
  let s0 : State := { layouts := q.prog.layouts, target := q.target, stepLimit := 64 * q.steps + 1000000,
                      cmode := some { consts := q.consts, callWhy := q.callWhy, notUsable := q.notUsable,
                                      depth := q.depth, steps := q.steps } }
  match go.run s0 with
  | .ok () _ => .ok ()
  | .error x _ => .error (stopWhy x)

end Cxx.Eval
