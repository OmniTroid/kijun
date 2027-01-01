import Cxx.Eval.Const
/-! The machine's constant mode and its use by semantic analysis (S52; [expr.const.core]/2, [dcl.constexpr]/4,
[intro.execution]/16, [implimits]; DESIGN.md component 7, MODEL.md 9.2; `Env.constValue`, `Env.constInt`,
`Env.assertVerdict`, `Env.foldStep`, `Env.foldCalls`, `Env.constCall` in `Cxx/Sema/Elab.lean`, `resultVal`, `stopWhy` in
`Cxx/Eval/Const.lean`, the constant mode's steps in `Cxx/Eval/Machine.lean`).

- `constValue_constEval`, `constValue_constPtr`, `constValue_constMemPtr`: where one of today's pure evaluators gives a
  value, `Env.constValue` is that value; `constValue_not_call`: where they give none and `whyNot` names a rule other
  than the invocation of a defined constexpr function or (S53) a temporary holding a pointer into another
  (`NotConstant.machine`), it is that rule, the constant mode not entered; so every verdict of S51 for an expression
  without such a call or such a temporary is unchanged. `constInt_constEval` is the same for `Env.constInt`.
- `assertVerdict_old`: a static_assert-declaration's verdict is `staticAssertVerdict`'s unless that is
  `constexprCall` or (S53) `tempPtr`.
- `foldStep_old`, `foldCalls_old`: an initialization none of whose expressions has a call of a defined constexpr
  function as the first rule `whyNot` meets is not changed by the folding of `elabVar`, so the variables' constant
  initialization, values and potential usability are S51's (`TGlobal.classify`, `Env.storeConst`, `constInit_mono`).
- `constCall_default`: without the hook `translateWithLog` sets, the constant mode answers `constexprCall`, S51's stop.
- `resultVal_int`, `resultVal_memPtr`, `resultVal_obj`, `resultVal_null`: at the boundary an integer converts to
  `CVal.int` of the same value, a pointer to member to itself (S53), the null pointer value to `CPtr.null` (S53); a class
  result is a stop (`NotConstant.notYet`). S52's `resultVal_ptr` (every pointer a stop) no longer holds: S53's pointers
  are in `Formal/ConstPtr.lean`.
- `stopWhy_undefined`, `stopWhy_erroneous`, `stopWhy_limit`, `stopWhy_internal`, `stopWhy_notYet`: the machine's
  undefined and erroneous operations are [expr.const.core]/2's bullet with the machine's message, never a stop; its own
  limits and internal stops are stops, never ill-formed.
- `policy_constexprDepth`, `policy_constexprSteps`: the policy's defaults, 512 and 1,048,576 ([implimits]).
- `unsequenced_unset_const`, `inOrder_unset_const`: in the constant mode an order the sequencing step has not decided is
  evaluated as written ([intro.execution]/16), what `Sequencing.fix .written` would record; `inOrder_unset_run`: outside
  it, it is still the machine's internal stop. -/
namespace Cxx

namespace Elab

theorem constValue_constEval (env : Env) (e : TExpr) (v : Int)
    (h : constEval env.target env.layouts env.consts e = some v) : env.constValue e = .ok (.int v) := by
  simp [Env.constValue, h]

theorem constValue_constPtr (env : Env) (e : TExpr) (p : CPtr)
    (h0 : constEval env.target env.layouts env.consts e = none)
    (h : constPtr env.target env.layouts env.consts e = some p) : env.constValue e = .ok (.ptr p) := by
  simp [Env.constValue, h0, h]

theorem constValue_constMemPtr (env : Env) (e : TExpr) (m : Option MemPtrV)
    (h0 : constEval env.target env.layouts env.consts e = none)
    (h1 : constPtr env.target env.layouts env.consts e = none)
    (h : constMemPtr env.target env.layouts env.consts e = some m) : env.constValue e = .ok (.memPtr m) := by
  simp [Env.constValue, h0, h1, h]

theorem constValue_not_call (env : Env) (e : TExpr)
    (h0 : constEval env.target env.layouts env.consts e = none)
    (h1 : constPtr env.target env.layouts env.consts e = none)
    (h2 : constMemPtr env.target env.layouts env.consts e = none)
    (h : (whyNot env.target env.layouts env.consts env.notUsable env.callWhy 1000 e).machine = false) :
    env.constValue e = .error (whyNot env.target env.layouts env.consts env.notUsable env.callWhy 1000 e) := by
  unfold Env.constValue
  simp only [h0, h1, h2, h]
  rfl

theorem constInt_constEval (env : Env) (e : TExpr) (v : Int)
    (h : constEval env.target env.layouts env.consts e = some v) : env.constInt e = some v := by
  simp [Env.constInt, h]

theorem assertVerdict_old (env : Env) (b : TExpr)
    (h : ∀ r, staticAssertVerdict env.target env.layouts env.consts env.notUsable env.callWhy b = .error r → r.machine = false) :
    env.assertVerdict b = staticAssertVerdict env.target env.layouts env.consts env.notUsable env.callWhy b := by
  unfold Env.assertVerdict
  split
  · rename_i r0 heq; simp [h r0 heq, heq]
  · rfl

/-- An expression the folding leaves: no temporary a reference extends that its constant evaluation reaches has an
initializer the constant mode folds (S54: `Env.foldExtends` leaves it), and one of today's evaluators gives a value, or
`whyNot` names a rule the constant mode does not decide (S53: neither `constexprCall` nor `tempPtr`). -/
def unfolded (env : Env) (e : TExpr) : Prop :=
  env.foldExtends 1000 e = .ok e ∧
  ((constEval env.target env.layouts env.consts e).isSome = true ∨ (constPtr env.target env.layouts env.consts e).isSome = true ∨
    (constMemPtr env.target env.layouts env.consts e).isSome = true ∨
    (whyNot env.target env.layouts env.consts env.notUsable env.callWhy 1000 e).machine = false)

theorem foldStep_old (env : Env) (ty : Ty) (p : List Nat) (e : TExpr) (h : unfolded env e) :
    env.foldStep ty (p, e) = .ok (p, e) := by
  obtain ⟨hx, h⟩ := h
  unfold Env.foldStep
  simp only [hx, bind, Except.bind]
  rcases h with h | h | h | h
  · simp [h]
  · simp [h]
  · simp [h]
  · split
    · rfl
    · simp [h]

theorem foldCalls_old (env : Env) (ty : Ty) (inits : Inits) (h : ∀ pe ∈ inits, unfolded env pe.2) :
    env.foldCalls ty inits = .ok inits := by
  unfold Env.foldCalls
  induction inits with
  | nil => rfl
  | cons pe rest ih =>
    obtain ⟨p, e⟩ := pe
    have h1 : env.foldStep ty (p, e) = .ok (p, e) := foldStep_old env ty p e (h (p, e) (by simp))
    have h2 := ih (fun x hx => h x (by simp [hx]))
    simp only [List.mapM_cons, h1, h2]
    rfl

theorem constCall_default (env : Env) (e : TExpr) (h : env.constHook = fun _ _ => .error .constexprCall) :
    env.constCall e = .error .constexprCall := by
  simp [Env.constCall, h]

end Elab

namespace Eval

theorem resultVal_int (s : State) (v : Int) : resultVal s (.int v) = .ok (.int v) := rfl

theorem resultVal_null (s : State) : resultVal s (.ptr .null) = .ok (.ptr .null) := rfl

theorem resultVal_memPtr (s : State) (m : Option MemPtrV) : resultVal s (.memPtr m) = .ok (.memPtr m) := rfl

theorem resultVal_obj (s : State) (cs : List (Option Val)) (ps : Option (List (Nat × Nat × Repr.Pad))) :
    ∃ m, resultVal s (.obj cs ps) = .error (.notYet m) := ⟨_, rfl⟩

theorem stopWhy_undefined (m : String) : stopWhy (.undefined m) = .operation m ∧ (stopWhy (.undefined m)).stops = false :=
  ⟨rfl, rfl⟩

theorem stopWhy_erroneous (m : String) : stopWhy (.erroneous m) = .operation m := rfl

theorem stopWhy_limit (m : String) : (stopWhy (.limit m)).stops = true := rfl

theorem stopWhy_internal (m : String) : (stopWhy (.internal m)).stops = true := rfl

theorem stopWhy_notYet (m : String) : (stopWhy (.notYet m)).stops = true := rfl

theorem unsequenced_unset_const {α β : Type} (ma : M α) (mb : M β) (s : State) (h : s.cmode.isSome = true) :
    (unsequenced .unset ma mb).run s = (unsequenced .written ma mb).run s := by
  simp [unsequenced, inConst, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

theorem inOrder_unset_const {α : Type} (xs : List α) (s : State) (h : s.cmode.isSome = true) :
    (inOrder .unset xs).run s = (inOrder .written xs).run s := by
  simp [inOrder, inConst, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

theorem inOrder_unset_run {α : Type} (xs : List α) (s : State) (h : s.cmode = none) :
    (inOrder .unset xs).run s = (undecided : M (List α)).run s := by
  simp [inOrder, inConst, h, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

end Eval

theorem policy_constexprDepth : Policy.default.constexprDepth = 512 := rfl

theorem policy_constexprSteps : Policy.default.constexprSteps = 1048576 := rfl

end Cxx
