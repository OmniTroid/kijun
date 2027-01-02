import Cxx.Sema.Elab
import Cxx.Policy
/-! The sequencing step of semantic analysis: where the draft leaves the order of evaluations open,
the policy's order is written into the typed tree, so that the machine executes an order semantic
analysis chose and never chooses one itself (DESIGN.md, build order; MODEL.md 14). It also decides
by the policy when each parameter is destroyed ([expr.call]/7, `paramAtEnd`). Mirrored by
`Sema::sequence` in `src/lang/sema.cpp`.

The constructs whose order is open, each a node with a `Seq` that elaboration leaves `unset`:
- the operands of the arithmetic, comparison and pointer operators (`arith`, `cmp`, `farith`,
  `fcmp`, `ptrAdd`, `ptrDiff`, `ptrCmp`, `memPtrCmp`): unsequenced ([intro.execution]/10);
- the initializations of the parameters of a call (`call`, `mcall`, and `ctor` for a
  parenthesized expression-list or a single initializer): indeterminately sequenced
  ([expr.call]/8, [intro.execution]/14).

Every other order is fixed by its rule and is the node's own: `&&`, `||` ([expr.log.and]/2,
[expr.log.or]/2), `,` ([expr.comma]/1), `?:` ([expr.cond]/1), shifts ([expr.shift]/4), subscripts
([expr.sub]/1), `.*` ([expr.mptr.oper]/4), assignment, right before left ([expr.assign]/1), also in
operator notation ([over.match.oper]/2; `mcall`'s `argsFirst`), the postfix-expression of a call
before its arguments ([expr.call]/8), braced-init-lists ([dcl.init.list]/4, a `ctor` elaboration
already marks `written`), aggregate elements ([dcl.init.aggr]/8, `build`), and mem-initializers
([class.base.init]/15). A called function's body never interleaves with the caller's evaluations
([intro.execution]/12): the machine runs it whole at the point the call is evaluated.

[intro.execution]/16: in an evaluation as a core constant expression the open orders are lexical,
so the initializer of a constant-initialized variable gets `written` whatever the policy. -/
namespace Cxx.Sequencing

/-- The order the policy gives a node whose order is open. -/
def Seq.ofPolicy (p : Policy) : Seq :=
  match p.order with
  | .leftToRight => .written
  | .rightToLeft => .reversed

/-- `o` where the order is open; an order a rule fixes stays. -/
def fix (o s : Seq) : Seq := if s == .unset then o else s

/-- Every open order in a typed expression made `o`. -/
def expr (o : Seq) : Nat → TExpr → TExpr
  | 0, e => e
  | f + 1, e =>
    let go := expr o f
    match e with
    | .intLit .. | .floatLit .. | .strLit .. | .nullPtr | .memPtr _ | .var .. | .old | .rhs | .thisPtr | .zero _
    | .setDynamic .. | .setState .. | .done .. | .endActive | .uninit _ | .padding _ => e
    | .load t a => .load t (go a)
    | .ucharValue a => .ucharValue (go a)
    | .decay ty a => .decay ty (go a)
    | .intConv b a => .intConv b (go a)
    | .ptrToBool a => .ptrToBool (go a)
    | .floatConv b b' a => .floatConv b b' (go a)
    | .fneg b a => .fneg b (go a)
    -- [intro.execution]/10: the operands of these operators are unsequenced
    | .farith op b x y s => .farith op b (go x) (go y) (fix o s)
    | .fcmp op b x y s => .fcmp op b (go x) (go y) (fix o s)
    | .arith op b x y s => .arith op b (go x) (go y) (fix o s)
    | .cmp op b x y s => .cmp op b (go x) (go y) (fix o s)
    | .ptrAdd t sub x y s => .ptrAdd t sub (go x) (go y) (fix o s)
    | .ptrDiff x y s => .ptrDiff (go x) (go y) (fix o s)
    | .ptrCmp op x y s => .ptrCmp op (go x) (go y) (fix o s)
    | .memPtrCmp ne n x y s => .memPtrCmp ne n (go x) (go y) (fix o s)
    | .neg b a => .neg b (go a)
    | .bitNot b a => .bitNot b (go a)
    | .logNot a => .logNot (go a)
    | .shift l b x y => .shift l b (go x) (go y)
    | .index t first x y => .index t first (go x) (go y)
    | .logAnd x y => .logAnd (go x) (go y)
    | .logOr x y => .logOr (go x) (go y)
    | .cond l c x y => .cond l (go c) (go x) (go y)
    | .assign t l r => .assign t (go l) (go r)
    | .compound t l r nv => .compound t (go l) (go r) (go nv)
    | .postIncr t l nv => .postIncr t (go l) (go nv)
    | .deref a => .deref (go a)
    | .refGlv a => .refGlv (go a)
    | .addr a => .addr (go a)
    -- [expr.call]/8: the initializations of the parameters are indeterminately sequenced
    | .call n args s => .call n (args.map go) (fix o s)
    -- S92: the same through a pointer, the postfix-expression first ([expr.call]/8)
    | .callPtr t f args s => .callPtr t (go f) (args.map go) (fix o s)
    | .fnAddr _ => e
    | .mcall c n obj args first s v => .mcall c n (go obj) (args.map go) first (fix o s) v
    -- S61: the object expression is the call's postfix-expression's; no argument, so no open order
    | .dtorCall c f obj v => .dtorCall c f (go obj) v
    | .pseudoDtor t g obj => .pseudoDtor t g (go obj)
    | .ctor c k args s => .ctor c k (args.map go) (fix o s)
    -- [class.inhctor.init]/1: a single function call, whose parameters are initialized as a call's
    | .inherit c k args s omits full sub =>
      .inherit c k (args.map go) (fix o s) omits (full.map fun (p, x) => (p, go x)) (sub.map fun (p, x) => (p, go x))
    | .inherited .. => e
    | .comma x y => .comma (go x) (go y)
    | .enumConv b r a => .enumConv b r (go a)
    | .temp t a => .temp t (go a)
    | .extend tmp g t a => .extend tmp g t (go a)
    | .constObj a => .constObj (go a)
    | .member c k a => .member c k (go a)
    | .build t inits => .build t (inits.map fun (p, x) => (p, go x))
    -- S62: [expr.new]/25: the allocation function's invocation, after its one placement argument, is sequenced before the
    -- new-initializer's evaluations, whose own orders are an initialization's
    | .placementNew t c p z inits f d => .placementNew t c (go p) z (inits.map fun (q, x) => (q, go x)) f d
    -- S65: the arguments of a replaceable form with a new-placement, indeterminately sequenced ([expr.call]/8), the bound's
    -- evaluation among them for an array (the size argument's); the order left `unset` with fewer than two
    | .newObj t c z inits f d al nt s =>
      .newObj t c z (inits.map fun (q, x) => (q, go x)) f d (al.map go) (nt.map go) (if al.isSome && nt.isSome then fix o s else s)
    | .deleteObj t dt p d => .deleteObj t dt (go p) d
    -- S64: [expr.new]/8, /25: the bound (the allocation function's argument) and the placement argument are evaluated before
    -- the allocation function is invoked, which is sequenced before the new-initializer's evaluations; S66: the placement
    -- argument of `operator new[](std::size_t, void*)` and a run-time bound, two arguments of that call, indeterminately
    -- sequenced ([expr.call]/8) as S65's
    | .newArray t c pl b m k z inits rz rest f d al nt s fb =>
      .newArray t c (pl.map go) (b.map go) m k z (inits.map fun (q, x) => (q, go x)) rz (rest.map fun (q, x) => (q, go x)) f d
        (al.map go) (nt.map go) (if ([pl.isSome, b.isSome, al.isSome, nt.isSome].filter id).length ≥ 2 then fix o s else s) fb
    | .deleteArray t dt p d => .deleteArray t dt (go p) d
    -- S67: a call of an allocation or deallocation function by its operator-function-id, its parameters' initializations
    -- indeterminately sequenced as any call's ([expr.call]/8)
    | .allocCall nw ar ps fn args s => .allocCall nw ar ps fn (args.map go) (fix o s)
    | .fromVoid t a => .fromVoid t (go a)
    | .memAccess c x y => .memAccess c (go x) (go y)
    | .inThis p a => .inThis p (go a)
    | .activate ds a => .activate ds (go a)
    | .base c k a => .base c k (go a)
    | .upcast c n a => .upcast c n (go a)
    | .downcast c n a => .downcast c n (go a)
    | .downcastRef c n a => .downcastRef c n (go a)
    | .dynCast c t a => .dynCast c t (go a)
    | .dynCastRef c t a => .dynCastRef c t (go a)
    | .dynCheck c g a => .dynCheck c g (go a)
    | .typeInfo _ => e
    | .typeidDyn c star a => .typeidDyn c star (go a)
    -- [over.match.oper]/2: the operands of an operator function called in operator notation are
    -- sequenced as for the built-in operator, those of `==` and `!=` not at all ([intro.execution]/10)
    | .opCall rev a s => .opCall rev (go a) (fix o s)
    | .memPtrConv c n a => .memPtrConv c n (go a)
    | .memPtrCast c n a => .memPtrCast c n (go a)
    | .asBase a => .asBase (go a)
    | .target a => .target (go a)
    | .throwE t a => .throwE t (go a)
    | .rethrow | .caught | .caughtValue _ | .fullStart | .fullEnd => e

def inits (o : Seq) (is : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  is.map fun (p, x) => (p, expr o 1000000 x)

def stmt (o : Seq) : Nat → TStmt → TStmt
  | 0, s => s
  | f + 1, s =>
    let go := stmt o f
    let ex := expr o 1000000
    match s with
    | .expr l e => .expr l (ex e)
    | .decl l id ty z is => .decl l id ty z (inits o is)
    | .block ss => .block (ss.map go)
    | .group ss => .group (ss.map go)
    | .ifS c t e => .ifS (ex c) (go t) (e.map go)
    | .whileS ds c b => .whileS (ds.map go) (ex c) (go b)
    | .doS b c => .doS (go b) (ex c)
    | .forS i ds c it b => .forS (i.map go) (ds.map go) (c.map ex) (it.map ex) (go b)
    | .ret l e => .ret l (e.map ex)
    | .switchS c vs d b => .switchS (ex c) vs d (go b)
    | .caseL v b => .caseL v (go b)
    | .defaultL b => .defaultL (go b)
    | .brk | .cont | .nop | .staticInit .. => s
    | .tryS b hs => .tryS (b.map go) (hs.map fun h => { h with inits := inits o h.inits, body := h.body.map go })

/-- Whether an object of class `id` has a reference member, of its own or of a subobject (a cell of reference type,
[class.mem.general]/7). -/
def hasRefMember (L : Layouts) (id : Lookup.ClassId) : Bool :=
  (L.cellTypes (.classT id)).any fun t => match t with | .ref .. => true | _ => false

/-- [expr.call]/7, implementation-defined: whether a parameter of type `ty` is destroyed at the end
of the full-expression containing the call (`ParamEnd.itanium`: a class with a destructor that is not trivial, or,
since S45, with a reference member; `ParamEnd.atExit`, S46: none). -/
def paramAtEnd (p : Policy) (prog : Program) (ty : Ty) : Bool :=
  match p.paramEnd, ty with
  | .itanium, .classT id => prog.dtors.any (·.cls == id) || hasRefMember prog.layouts id
  | .itanium, _ => false
  | .atExit, _ => false

/-- The program with the point at which each parameter is destroyed decided by the policy ([expr.call]/7, `paramAtEnd`), and
nothing else: the program's snapshot the machine's constant mode runs (S55, MODEL.md 9.2 [D]), whose open orders stay
`unset` (read as written there, [intro.execution]/16), so that a parameter the constant mode creates ends when it would at
run time under the policy, as [dcl.constexpr]/4's equivalence asks. -/
def paramEndsOf (p : Policy) (prog : Program) : Program :=
  { prog with funs := prog.funs.map fun f => { f with paramsAtEnd := f.params.map fun (_, t) => paramAtEnd p prog t } }

/-- The query of the machine's constant mode with its snapshot's points of destruction of parameters (`paramEndsOf`). -/
def withParamEnds (p : Policy) (q : Elab.ConstQuery) : Elab.ConstQuery :=
  { q with prog := paramEndsOf p q.prog }

/-- The program with every open order decided by the policy, and the point at which each
parameter is destroyed. -/
def program (p : Policy) (prog : Program) : Program :=
  let o := Seq.ofPolicy p
  { prog with
    funs := prog.funs.map fun f =>
      { f with body := f.body.map (stmt o 1000000), vbody := f.vbody.map (stmt o 1000000), inits := inits o f.inits,
               vinits := inits o f.vinits,
               paramsAtEnd := f.params.map fun (_, t) => paramAtEnd p prog t,
               -- [except.spec]/4, /8: a destructor's exception specification is non-throwing, and that of a
               -- function declared `noexcept` (/2; only the implementation's headers have one); where the
               -- search for a handler leaves its body, the policy says whether its own automatic objects
               -- are destroyed before std::terminate ([except.handle]/7, [except.terminate]/2)
               nothrow := if ((prog.functions.get? f.fn).map Lookup.Fun.nonThrowing).getD false || prog.nothrowFns.contains f.fn
                 then some p.terminateUnwind.own else none }
    -- [except.handle]/8, [except.terminate]/2: whether the stack is unwound when no handler is found
    unwindUncaught := p.terminateUnwind.uncaught
    -- the exception a failed dynamic_cast to a reference type throws, elaborated at the end ([expr.dynamic.cast]/10)
    badCast := prog.badCast.map (expr o 1000000)
    -- and the one a typeid of the null pointer value throws ([expr.typeid]/3)
    badTypeid := prog.badTypeid.map (expr o 1000000)
    -- and the one an array new-expression throws for an invalid bound ([expr.new]/8, S64)
    badArrayNewLength := prog.badArrayNewLength.map (expr o 1000000)
    -- [intro.execution]/16: a constant initializer is evaluated as a core constant expression
    globals := prog.globals.map fun g => { g with inits := inits (if g.constant then .written else o) g.inits } }

end Cxx.Sequencing
