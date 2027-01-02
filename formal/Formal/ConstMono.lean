import Lean
import Cxx.Sema.Elab
/-! `constInit` accepts every initializer it accepted before S46 (S46's and S47's open item, proved in S48; MODEL.md
9.2). `S45.constEval`, `S45.constPtr`, `S45.constMemPtr` and `S45.constPath` are S45's evaluators, copied from commit
5deac27, and `S45.constInit` S45's `constInit` over them (its text is today's). S54 restated them for today's tree: S45's
`constPath` reads `TExpr.refGlv` as the `deref` it replaces in reference glvalues, and string literal roots carry their
evaluation's identity as S45's tree's would (`TExpr.strLit`'s), so the theorem keeps its meaning.

- `mono_all`: wherever one of S45's four evaluators gives a value, today's gives the same value (S46 added only cases
  where they gave none: `constPtr` of `.upcast`, `.downcast` and `.downcastRef`, `constPath` of `.base` through a
  virtual base class). By their mutual functional induction, with the hypothesis `old = some v → new = some v`. S56
  restated it, and `constInit_mono` with it, for layouts in which no class has a virtual base class (`hL`): S56 fixed
  `constPath` of a member access of a base class subobject through the place of a virtual base class among the bases,
  which S45 gave as the path through the place, where no value is written (a read gave 0), and which today's gives as the
  virtual base class subobject of the most derived object (`constPath_member_root`: the root is kept either way, so
  `constAddr_static` holds for every layout).
- `constAddr_static`: a glvalue `constInit.constAddr` accepts designates, by today's `constPath`, an object whose root
  has static storage duration; so where today's `constPtr` finds the address of one that S45's did not, it is
  constexpr-representable at namespace scope (`addr_static`, `addr_mono`).
- `constInit_mono`: `S45.constInit fuel e = true → constInit fuel e = true`. -/
open Lean Meta Elab Tactic in
/-- For every hypothesis `ih : ∀ v, A = some v → B = some v`, splits on `A`: in the `some x` case adds `B = some x`. -/
partial def Formal.ConstMono.splitIhsCore : TacticM Unit := do
  let g ← getMainGoal
  g.withContext do
  for d in (← getLCtx) do
    if d.isImplementationDetail then continue
    let ty ← instantiateMVars d.type
    let .forallE _ _ body _ := ty | continue
    let .forallE _ prem _ _ := body | continue
    let some (_, a, rhs) := prem.eq? | continue
    unless rhs.isAppOfArity ``Option.some 2 do continue
    if a.hasLooseBVars then continue
    -- already split?
    let hn := d.userName
    let aStx ← Term.exprToSyntax a
    let ihStx := mkIdent hn
    evalTactic (← `(tactic| cases hA : $aStx:term <;> first | (rename_i x; have := $ihStx:ident x hA; clear $ihStx:ident) | clear $ihStx:ident))
    -- recurse on all goals
    let gs ← getGoals
    let mut out := []
    for g' in gs do
      setGoals [g']
      Formal.ConstMono.splitIhsCore
      out := out ++ (← getGoals)
    setGoals out
    return

open Lean Elab Tactic in
elab "split_ihs" : tactic => Formal.ConstMono.splitIhsCore


namespace Cxx
namespace Elab
namespace S45
mutual
/-- The value of an integral or floating-point constant expression, if it is one ([expr.const.core]): no
variable other than one usable in constant expressions whose value constant evaluation represents, and no
undefined operation; pointers and pointers to data members as operands of comparisons, conversions to `bool`
and pointer subtraction. -/
def constEval (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option Int
  | .intLit _ v => some v
  | .floatLit _ v => some (Int.ofNat v)
  | .floatConv to from' a => do
    let v ← constEval t L consts a
    (FloatArith.conv t to from' v).toOption
  | .fneg ty a => do
    let v ← constEval t L consts a
    let f := ty.format t
    let r := FloatArith.neg f v.toNat
    if FloatArith.constantOk f [v.toNat] r then some (Int.ofNat r) else none
  | .farith op ty a b _ => do
    let x ← constEval t L consts a
    let y ← constEval t L consts b
    let f := ty.format t
    let r ← (FloatArith.arith f op x.toNat y.toNat).toOption
    -- [expr.const.core]/2: results that are not finite
    if FloatArith.constantOk f [x.toNat, y.toNat] r then some (Int.ofNat r) else none
  | .fcmp op ty a b _ => do
    let x ← constEval t L consts a
    let y ← constEval t L consts b
    pure (if FloatArith.cmp (ty.format t) op x.toNat y.toNat then 1 else 0)
  -- [expr.const.core]/2: a temporary of scalar type whose lifetime began within the evaluation (a cast's to a
  -- reference type, S43): the value of the prvalue it was materialized from
  | .load _ (.temp (.basic _) v) | .load _ (.constObj (.temp (.basic _) v)) => constEval t L consts v
  | .load _ (.temp (.enumT _) v) | .load _ (.constObj (.temp (.enumT _) v)) => constEval t L consts v
  | .load _ lv => do
    match ← constRead t L consts (← constPath t L consts lv) with
    | .int v => some v
    | _ => none
  | .intConv to a => (constEval t L consts a).map (convertInt t to)
  | .neg ty a => do
    let v ← constEval t L consts a
    (IntArith.neg t ty v).toOption
  | .bitNot ty a => (constEval t L consts a).map fun v => convertInt t ty (-v - 1)
  | .logNot a => (constEval t L consts a).map fun v => if v == 0 then 1 else 0
  | .arith op ty a b _ => do
    let x ← constEval t L consts a
    let y ← constEval t L consts b
    (IntArith.arith t op ty x y).toOption
  | .shift left ty a b => do
    let x ← constEval t L consts a
    let y ← constEval t L consts b
    (IntArith.shift t left ty x y).toOption
  | .cmp op _ a b _ => do
    let x ← constEval t L consts a
    let y ← constEval t L consts b
    pure (if IntArith.cmp op x y then 1 else 0)
  | .logAnd a b => do
    let x ← constEval t L consts a
    if x == 0 then pure 0 else constEval t L consts b
  | .logOr a b => do
    let x ← constEval t L consts a
    if x != 0 then pure 1 else constEval t L consts b
  | .cond false c a b => do
    let x ← constEval t L consts c
    if x != 0 then constEval t L consts a else constEval t L consts b
  | .enumConv u range a => do
    let v ← constEval t L consts a
    match range with
    | some (lo, hi) => if lo ≤ v && v ≤ hi then some v else none
    | none => some (convertInt t u v)
  -- [expr.comma]/1: the left operand is a discarded-value expression, evaluated first; naming a
  -- variable evaluates nothing [expr.const.core]/2 excludes, as in `E.m` for a static member `m`,
  -- whose object expression is so evaluated ([expr.ref]/2)
  | .comma (.var ..) b => constEval t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then constEval t L consts b else none
  -- [expr.const.core]/2: not an equality operator whose result is unspecified
  | .memPtrCmp ne n a b _ => do
    let x ← constMemPtr t L consts a
    let y ← constMemPtr t L consts b
    let r ← memPtrEq L n x y
    pure (if r != ne then 1 else 0)
  -- [conv.bool]: the null pointer value is false, any other true
  | .ptrToBool a => do
    match ← constPtr t L consts a with
    | .null => some 0
    | _ => some 1
  -- [expr.add]/5
  | .ptrDiff a b _ => do (← constPtr t L consts a).diff (← constPtr t L consts b)
  -- [expr.eq]/4, [expr.rel]/5, [expr.const.core]/2: not an equality or relational operator whose result is
  -- unspecified
  | .ptrCmp op a b _ => do
    let x ← constPtr t L consts a
    let y ← constPtr t L consts b
    let r ← ptrCmpResult op (cmpPtr t L consts x y)
    pure (if r then 1 else 0)
  | _ => none
/-- The value of a constant expression of pointer type ([basic.compound]/3): the null pointer value, the address of
an object a constant glvalue designates, the array-to-pointer conversion of one, a pointer read from an object
usable in constant expressions, and pointer arithmetic within an array object ([expr.add]/4), none where it is
undefined. -/
def constPtr (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option CPtr
  | .nullPtr => some .null
  | .zero (.ptr ..) => some .null
  | .addr x => do consts.ptrTo L (← constPath t L consts x)
  | .decay _ x => do consts.decayOf L (← constPath t L consts x)
  | .load (.ptr ..) lv => do
    match ← constRead t L consts (← constPath t L consts lv) with
    | .ptr p => some p
    | _ => none
  | .ptrAdd _ sub p i _ => do
    let pv ← constPtr t L consts p
    let iv ← constEval t L consts i
    pv.add (if sub then -iv else iv)
  | .index _ _ p i => do
    let pv ← constPtr t L consts p
    let iv ← constEval t L consts i
    pv.add iv
  | .cond false c a b => do
    let x ← constEval t L consts c
    if x != 0 then constPtr t L consts a else constPtr t L consts b
  | .comma (.var ..) b => constPtr t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then constPtr t L consts b else none
  | _ => none
/-- The value of a constant expression of pointer to data member type: a member pointer value,
chosen by a conditional or a comma's right operand, read from an object usable in constant expressions, and
converted between a base and a derived class, none where a conversion is undefined ([expr.const.core]/2). -/
def constMemPtr (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option (Option MemPtrV)
  | .memPtr p => some p
  | .zero (.memPtr ..) => some none
  | .load (.memPtr ..) lv => do
    match ← constRead t L consts (← constPath t L consts lv) with
    | .memPtr p => some p
    | _ => none
  | .memPtrConv d p a => do
    match ← constMemPtr t L consts a with
    | none => some none
    | some v => (MemPtr.toDerived L d p v).map some
  | .memPtrCast _ p a => do
    match ← constMemPtr t L consts a with
    | none => some none
    | some v => (MemPtr.toBase p v).map some
  | .cond false c a b => do
    let x ← constEval t L consts c
    if x != 0 then constMemPtr t L consts a else constMemPtr t L consts b
  | .comma (.var ..) b => constMemPtr t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then constMemPtr t L consts b else none
  | _ => none
/-- The object a constant glvalue designates (`CLoc`): a variable or a temporary a reference extends, a string
literal object, a `type_info` object; the object a constant pointer points to ([expr.unary.op]/1: not the null
pointer value, nor past the end of an array: undefined), so through references, subscripts and `->`; a member or a
base class subobject ([expr.ref]/8), not a virtual base class's; the subobject a constant pointer to data member
selects ([expr.mptr.oper]/2, `MemPtr.apply`; the null member pointer value undefined, /6); a glvalue conditional's
chosen operand and a comma's right operand. -/
def constPath (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option CLoc
  | .var o g => some { root := .obj o g }
  -- a temporary a reference extends, its values those `reachedExtends` finds (S43)
  | .extend tmp g _ _ => some { root := .obj (.temp tmp) g }
  | .strLit b us k => some { root := .str b us k }
  | .typeInfo ty => some { root := .typeInfo ty }
  | .comma (.var ..) b => constPath t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then constPath t L consts b else none
  -- S54: a reference's glvalue, `.deref` in S45's tree (`TExpr.refGlv`), read as S45 read it
  | .deref p | .refGlv p => do (← constPtr t L consts p).target
  -- a member subobject or a base class subobject, by its index among the subobjects ([expr.ref]/8)
  | .member _ k a => do
    let l ← constPath t L consts a
    some { l with path := l.path ++ [k] }
  | .base c k a =>
    if (L.cls? c).any (·.isVirtualSlot k) then none else do
    let l ← constPath t L consts a
    some { l with path := l.path ++ [k] }
  | .memAccess _ x m => do
    let l ← constPath t L consts x
    let some v ← constMemPtr t L consts m | none
    let rt ← consts.rootTy l.root
    let p ← MemPtr.apply L rt l.path v
    some { l with path := p }
  | .cond true c a b => do
    let x ← constEval t L consts c
    if x != 0 then constPath t L consts a else constPath t L consts b
  | _ => none
end
def constInit (t : Target) (L : Layouts) (consts : Consts) : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e =>
    let rec constAddr : Nat → TExpr → Bool
      | 0, _ => false
      | fuel + 1, x => match x with
        | .var _ true | .strLit .. | .extend _ true _ _ => true
        -- a `type_info` object has static storage duration ([expr.typeid]/1)
        | .typeInfo _ => true
        | .member _ _ a => constAddr fuel a
        | .deref (.index _ _ (.decay _ a) i) => constAddr fuel a && (constEval t L consts i).isSome
        | _ => false
    -- the root of such a glvalue, if constant evaluation knows its object's type it decides
    let rec rootOf : Nat → TExpr → Option CRoot
      | 0, _ => none
      | fuel + 1, x => match x with
        | .var o g => some (.obj o g)
        | .extend tmp g _ _ => some (.obj (.temp tmp) g)
        | .strLit b us k => some (.str b us k)
        | .typeInfo ty => some (.typeInfo ty)
        | .member _ _ a | .deref (.index _ _ (.decay _ a) _) => rootOf fuel a
        | _ => none
    -- a constant pointer value that is constexpr-representable at namespace scope ([expr.const.init]/2, /3): null,
    -- or to or past an object with static storage duration
    let staticPtr (p : CPtr) : Bool := match p with
      | .null => true
      | .elem a .. => a.root.static
      -- S92: the constructor `CPtr.fn` added, which S45's `constPtr` never gives
      | .fn _ => true
    match e with
    | .intLit .. | .floatLit .. | .nullPtr | .zero _ => true
    -- an implicitly defined default constructor of a polymorphic class is constexpr
    -- ([class.default.ctor]/4): recording the dynamic type is part of a constant initialization
    | .setDynamic .. => true
    -- the construction states are part of it too (MODEL.md 9.1), and what is known to be initialized
    -- ([except.ctor]/3)
    | .setState .. | .done .. => true
    -- the marks of full-expressions of its own ([intro.execution]/5)
    | .fullStart | .fullEnd => true
    | .addr x | .decay _ x => match constPtr t L consts e with
      | some p => staticPtr p
      | none => constAddr fuel x && (rootOf fuel x).all fun r => (consts.rootTy r).isNone
    | .build _ inits => inits.all (constInit t L consts fuel ·.2)
    | .inThis _ x => constInit t L consts fuel x
    | e => (constEval t L consts e).isSome || (constMemPtr t L consts e).isSome || (constPtr t L consts e).any staticPtr
end S45

theorem S45.constEval_load {t : Target} {L : Layouts} {consts : Consts} {a : Ty} {lv : TExpr}
    (h1 : ∀ (a : Basic) (v : TExpr), lv = TExpr.temp (Ty.basic a) v → False)
    (h2 : ∀ (a : Basic) (v : TExpr), lv = (TExpr.temp (Ty.basic a) v).constObj → False)
    (h3 : ∀ (a : Lookup.EnumId) (v : TExpr), lv = TExpr.temp (Ty.enumT a) v → False)
    (h4 : ∀ (a : Lookup.EnumId) (v : TExpr), lv = (TExpr.temp (Ty.enumT a) v).constObj → False) :
    S45.constEval t L consts (.load a lv) = (do
      match ← constRead t L consts (← S45.constPath t L consts lv) with
      | .int v => some v
      | _ => none) := by
  rw [S45.constEval.eq_def]; split <;> first | rfl | (exfalso; simp_all; done) | (cases ‹TExpr.load _ _ = _›; rfl)

theorem constEval_load {t : Target} {L : Layouts} {consts : Consts} {a : Ty} {lv : TExpr}
    (h1 : ∀ (a : Basic) (v : TExpr), lv = TExpr.temp (Ty.basic a) v → False)
    (h2 : ∀ (a : Basic) (v : TExpr), lv = (TExpr.temp (Ty.basic a) v).constObj → False)
    (h3 : ∀ (a : Lookup.EnumId) (v : TExpr), lv = TExpr.temp (Ty.enumT a) v → False)
    (h4 : ∀ (a : Lookup.EnumId) (v : TExpr), lv = (TExpr.temp (Ty.enumT a) v).constObj → False) :
    constEval t L consts (.load a lv) = (do
      match ← constRead t L consts (← constPath t L consts lv) with
      | .int v => some v
      | _ => none) := by
  rw [constEval.eq_def]; split <;> first | rfl | (exfalso; simp_all; done) | (cases ‹TExpr.load _ _ = _›; rfl)

set_option maxHeartbeats 8000000 in
theorem mono_all (t : Target) (L : Layouts) (consts : Consts) (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false) :
    (∀ e v, S45.constEval t L consts e = some v → constEval t L consts e = some v) ∧
    (∀ e v, S45.constMemPtr t L consts e = some v → constMemPtr t L consts e = some v) ∧
    (∀ e v, S45.constPtr t L consts e = some v → constPtr t L consts e = some v) ∧
    (∀ e v, S45.constPath t L consts e = some v → constPath t L consts e = some v) := by
  apply S45.constEval.mutual_induct t L consts
    (motive_1 := fun e => ∀ v, S45.constEval t L consts e = some v → constEval t L consts e = some v)
    (motive_2 := fun e => ∀ v, S45.constMemPtr t L consts e = some v → constMemPtr t L consts e = some v)
    (motive_3 := fun e => ∀ v, S45.constPtr t L consts e = some v → constPtr t L consts e = some v)
    (motive_4 := fun e => ∀ v, S45.constPath t L consts e = some v → constPath t L consts e = some v)
  all_goals (intros; rename_i v h)
  all_goals (try (simp only [S45.constEval, S45.constPtr, S45.constMemPtr, S45.constPath] at h; done))
  all_goals split_ihs
  all_goals (try (simp_all [S45.constEval, S45.constPtr, S45.constMemPtr, S45.constPath, constEval, constPtr, constMemPtr, constPath]; done))
  all_goals (try (simp only [S45.constPath, constPath, hL, Option.bind_eq_bind] at h ⊢; simp only [*, Option.bind_some] at h ⊢; (repeat' split) <;> simp_all; done))
  all_goals (try (simp only [S45.constEval, S45.constPtr, S45.constMemPtr, S45.constPath, constEval, constPtr, constMemPtr, constPath, Option.bind_eq_bind] at h ⊢; simp only [*, Option.bind_some] at h ⊢; (repeat' split) <;> simp_all; done))
  all_goals (try (rw [S45.constEval.eq_def] at h; rw [constEval.eq_def]; (repeat' split) <;> simp_all; done))
  all_goals (try (rw [S45.constEval.eq_def] at h; rw [constEval.eq_def]; split at h <;> (try (exfalso; simp_all; done)) <;> simp_all <;> (repeat' split) <;> simp_all; done))
  all_goals (try (revert h; simp only [S45.constPtr, constPtr, S45.constMemPtr, constMemPtr]; simp only [*, Option.bind_some, imp_self]; done))
  all_goals (try (rw [S45.constEval_load ‹_› ‹_› ‹_› ‹_›] at h; rw [constEval_load ‹_› ‹_› ‹_› ‹_›]; revert h; simp only [*, Option.bind_some, imp_self]; done))
  all_goals (revert h; simp only [S45.constPtr, constPtr, S45.constMemPtr, constMemPtr]; rw [‹S45.constPath t L consts _ = some _›, ‹constPath t L consts _ = some _›]; simp only [Option.bind_eq_bind, Option.bind_some]; generalize constRead t L consts _ = c; rcases c with _ | ⟨_ | _ | _⟩ <;> simp)

theorem evalSome {t : Target} {L : Layouts} {consts : Consts} {e : TExpr} (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false)
    (h : (S45.constEval t L consts e).isSome = true) : (constEval t L consts e).isSome = true := by
  cases hh : S45.constEval t L consts e with
  | none => simp [hh] at h
  | some v => simp [(mono_all t L consts hL).1 e v hh]

theorem memPtrSome {t : Target} {L : Layouts} {consts : Consts} {e : TExpr} (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false)
    (h : (S45.constMemPtr t L consts e).isSome = true) : (constMemPtr t L consts e).isSome = true := by
  cases hh : S45.constMemPtr t L consts e with
  | none => simp [hh] at h
  | some v => simp [(mono_all t L consts hL).2.1 e v hh]

theorem decayOf_elem {consts : Consts} {L : Layouts} {loc : CLoc} {p : CPtr}
    (h : consts.decayOf L loc = some p) : ∃ n, p = .elem loc 0 n false := by
  unfold Consts.decayOf at h
  simp only [Option.bind_eq_bind, Option.bind_eq_some_iff] at h
  obtain ⟨rt, _, h⟩ := h
  split at h <;> simp_all
  exact ⟨_, h.symm⟩

theorem add_elem {l : CLoc} {i n : Nat} {s : Bool} {j : Int} {q : CPtr}
    (h : (CPtr.elem l i n s).add j = some q) : ∃ i', q = .elem l i' n s := by
  unfold CPtr.add at h
  split at h <;> simp_all
  exact ⟨_, h.2.symm⟩

theorem target_elem {l : CLoc} {i n : Nat} {s : Bool} {loc : CLoc}
    (h : (CPtr.elem l i n s).target = some loc) : loc.root = l.root := by
  unfold CPtr.target at h
  split at h <;> simp_all
  split at h <;> (obtain ⟨_, rfl⟩ := h) <;> rfl

theorem constPath_member_root {t : Target} {L : Layouts} {consts : Consts} {c : Lookup.ClassId} {k : Nat} {a : TExpr}
    {loc : CLoc} (h : constPath t L consts (.member c k a) = some loc) :
    ∃ l, constPath t L consts a = some l ∧ loc.root = l.root := by
  simp only [constPath, Option.bind_eq_bind, Option.bind_eq_some_iff] at h
  obtain ⟨l, hl, h⟩ := h
  refine ⟨l, hl, ?_⟩
  split at h
  · simp only [Option.bind_eq_some_iff] at h
    obtain ⟨rt, _, h⟩ := h
    split at h
    · simp at h
    · simp only [Option.some.injEq] at h; rw [← h]
  · simp only [Option.some.injEq] at h; rw [← h]

/-- A glvalue `constAddr` accepts designates, by the new `constPath`, an object whose root has static storage
duration. -/
theorem constAddr_static (t : Target) (L : Layouts) (consts : Consts) :
    ∀ fuel x loc, constInit.constAddr t L consts fuel x = true → constPath t L consts x = some loc → loc.root.static = true := by
  intro fuel
  induction fuel with
  | zero => intro x loc h; simp [constInit.constAddr] at h
  | succ n ih =>
    intro x loc h hp
    unfold constInit.constAddr at h
    split at h
    case h_5 => obtain ⟨l, hl, hr⟩ := constPath_member_root hp; rw [hr]; exact ih _ l h hl
    all_goals (try simp only [constPath, Option.bind_eq_bind, Option.bind_eq_some_iff, Option.some.injEq] at hp) <;> (try subst_vars) <;> (try simp [CRoot.static]; done) <;> (try (simp at h; done))
    · obtain ⟨q, hq, ht⟩ := hp
      simp only [constPtr, Option.bind_eq_bind, Option.bind_eq_some_iff] at hq
      obtain ⟨pv, hpv, iv, _, hadd⟩ := hq
      obtain ⟨l, hl, hd⟩ := hpv
      obtain ⟨n', rfl⟩ := decayOf_elem hd
      obtain ⟨i', rfl⟩ := add_elem hadd
      rw [target_elem ht]
      simp only [Bool.and_eq_true] at h
      exact ih _ _ h.1 hl

theorem constAddr_mono (t : Target) (L : Layouts) (consts : Consts) (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false) :
    ∀ fuel x, S45.constInit.constAddr t L consts fuel x = true → constInit.constAddr t L consts fuel x = true := by
  intro fuel
  induction fuel with
  | zero => intro x h; simp [S45.constInit.constAddr] at h
  | succ n ih =>
    intro x h
    unfold S45.constInit.constAddr at h
    unfold constInit.constAddr
    split at h <;> simp_all [evalSome hL]

theorem rootOf_same (t : Target) (L : Layouts) (consts : Consts) :
    ∀ fuel x, S45.constInit.rootOf fuel x = constInit.rootOf fuel x := by
  intro fuel
  induction fuel with
  | zero => intro x; simp [S45.constInit.rootOf, constInit.rootOf]
  | succ n ih =>
    intro x
    unfold S45.constInit.rootOf constInit.rootOf
    split <;> simp_all

theorem ptrTo_elem {consts : Consts} {L : Layouts} {loc : CLoc} {p : CPtr}
    (h : consts.ptrTo L loc = some p) : ∃ l i n s, p = .elem l i n s ∧ l.root = loc.root := by
  unfold Consts.ptrTo at h
  split at h
  · simp only [Option.some.injEq] at h; exact ⟨_, _, _, _, h.symm, rfl⟩
  · simp only [Option.bind_eq_bind, Option.bind_eq_some_iff] at h
    obtain ⟨rt, _, h⟩ := h
    split at h <;> simp only [Option.some.injEq] at h <;> exact ⟨_, _, _, _, h.symm, rfl⟩

/-- The address (or array-to-pointer conversion) of a glvalue `constAddr` accepts is, if the new `constPtr` finds
it, a pointer into an object with static storage duration. -/
theorem addr_static {t : Target} {L : Layouts} {consts : Consts} {n : Nat} {x : TExpr} {p : CPtr} {aty : Ty}
    (hc : constInit.constAddr t L consts n x = true)
    (hp : constPtr t L consts (.addr x) = some p ∨ constPtr t L consts (.decay aty x) = some p) :
    ∃ l i m s, p = .elem l i m s ∧ l.root.static = true := by
  rcases hp with hp | hp <;> simp only [constPtr, Option.bind_eq_bind, Option.bind_eq_some_iff] at hp <;>
    obtain ⟨loc, hl, hq⟩ := hp
  · obtain ⟨l, i, m, s, rfl, hr⟩ := ptrTo_elem hq
    exact ⟨l, i, m, s, rfl, hr ▸ constAddr_static t L consts n x loc hc hl⟩
  · obtain ⟨m, rfl⟩ := decayOf_elem hq
    exact ⟨loc, 0, m, false, rfl, constAddr_static t L consts n x loc hc hl⟩

theorem addr_mono {t : Target} {L : Layouts} {consts : Consts} {n : Nat} {x e : TExpr} {aty : Ty} (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false)
    (he : e = .addr x ∨ e = .decay aty x)
    (h : (match S45.constPtr t L consts e with
      | some p => (match p with | .null => true | .elem a .. => a.root.static | .fn _ => true)
      | none => S45.constInit.constAddr t L consts n x && (S45.constInit.rootOf n x).all fun r => (consts.rootTy r).isNone) = true) :
    (match constPtr t L consts e with
      | some p => (match p with | .null => true | .elem a .. => a.root.static | .fn _ => true)
      | none => constInit.constAddr t L consts n x && (constInit.rootOf n x).all fun r => (consts.rootTy r).isNone) = true := by
  have mPtr := (mono_all t L consts hL).2.2.1
  revert h
  cases hp : S45.constPtr t L consts e with
  | some p => rw [mPtr _ _ hp]; exact id
  | none =>
    intro h
    simp only [Bool.and_eq_true] at h
    cases hq : constPtr t L consts e with
    | none => simp only [Bool.and_eq_true]; exact ⟨constAddr_mono t L consts hL n x h.1, rootOf_same t L consts n x ▸ h.2⟩
    | some q =>
      obtain ⟨l, i, m, s, rfl, hs⟩ := addr_static (constAddr_mono t L consts hL n x h.1)
        (by rcases he with rfl | rfl; exact Or.inl hq; exact Or.inr hq)
      simpa using hs

set_option maxHeartbeats 4000000 in
/-- `constInit` accepts every initializer S45's accepted (S47's open item, proved in S48). -/
theorem constInit_mono (t : Target) (L : Layouts) (consts : Consts) (hL : ∀ c k, (L.cls? c).any (fun x => x.isVirtualSlot k) = false) :
    ∀ fuel e, S45.constInit t L consts fuel e = true → constInit t L consts fuel e = true := by
  have ⟨mEval, mMem, mPtr, _⟩ := mono_all t L consts hL
  intro fuel
  induction fuel with
  | zero => intro e h; simp [S45.constInit] at h
  | succ n ih =>
    intro e h
    rw [S45.constInit.eq_def] at h
    rw [constInit.eq_def]
    simp only at h ⊢
    split at h
    all_goals (split <;> (try (exfalso; simp_all; done)))
    all_goals (try (simp; done))
    all_goals (try (injections; subst_vars))
    -- `.addr x`, `.decay x`
    all_goals (try (exact addr_mono (aty := .basic .int) hL (Or.inl rfl) h; done))
    all_goals (try (exact addr_mono hL (Or.inr rfl) h; done))
    -- `.build`
    all_goals (try (simp only [List.all_eq_true] at h ⊢; intro y hy; exact ih _ (h y hy); done))
    -- `.inThis`
    all_goals (try (exact ih _ h; done))
    -- the rest
    all_goals (
      simp only [Bool.or_eq_true] at h ⊢
      rcases h with (h | h) | h
      · exact Or.inl (Or.inl (Or.inl (evalSome hL h)))
      · exact Or.inl (Or.inl (Or.inr (memPtrSome hL h)))
      · left; right
        revert h
        cases hp : S45.constPtr t L consts _ with
        | none => simp
        | some p => rw [mPtr _ _ hp]; exact id)
end Elab
end Cxx
