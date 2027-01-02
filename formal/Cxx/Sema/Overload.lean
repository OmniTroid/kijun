import Cxx.Syntax.Ast
/-! Implicit conversion sequences as values, their ranking ([over.best.ics], [over.ics.rank]), and
the selection of the best viable function ([over.match.best]) by a tournament (MODEL.md section 7).

Semantic analysis forms the sequences, since it knows the types, the classes and the arguments;
this module only compares them, so it is pure. Each rule of [over.ics.rank] is one definition, in
the order of the draft. -/
namespace Cxx.Overload

/-- [over.ics.scs]/3, Table: the rank of a conversion. -/
inductive Rank where
  | exact | promotion | conversion
  deriving BEq, Repr, DecidableEq

def Rank.toNat : Rank → Nat
  | .exact => 0
  | .promotion => 1
  | .conversion => 2

/-- Which promotion an integral promotion of an unscoped enumeration with a fixed underlying type
is ([conv.prom]/4, [over.ics.rank]/4.2): to the underlying type, or to the promoted underlying type. -/
inductive EnumProm where
  | other | toUnderlying | toPromotedUnderlying
  deriving BEq, Repr

/-- A pointer conversion ([conv.ptr]): a null pointer conversion (/1), to a pointer to `void` (/2),
or to a pointer to a base class `b` of the class `d` (/3), with `above`, the base classes of `b`,
by which [over.ics.rank]/4.4 compares two such conversions; formed also for an ambiguous or an
inaccessible base, which makes the program ill-formed only once the conversion is necessitated
([conv.ptr]/3, [over.best.ics.general]/2). -/
inductive PtrConv where
  | null
  | toVoid
  | toBase (d b : Lookup.ClassId) (above : List Lookup.ClassId)
  deriving BEq, Repr

/-- A pointer-to-member conversion ([conv.mem]): the null member pointer conversion (/1), or from a
pointer to member of class `b` to one of its derived class `d` (/2), with `above`, the base classes of
`d`, by which [over.ics.rank]/4.5 compares two such conversions; formed also for an ambiguous, an
inaccessible or a transitively virtual base, which makes the program ill-formed only once the
conversion is necessitated ([conv.mem]/2, [over.best.ics.general]/2). -/
inductive MemPtrConv where
  | null
  | toDerived (b d : Lookup.ClassId) (above : List Lookup.ClassId)
  deriving BEq, Repr

/-- The conversions of [over.ics.scs], Table, other than the Lvalue Transformations, which
[over.ics.rank]/3.2.1 excludes and which have Exact Match rank. -/
inductive Conv where
  /-- A qualification conversion ([conv.qual]), a Qualification Adjustment. -/
  | qual
  /-- An integral promotion ([conv.prom]). -/
  | intProm (e : EnumProm)
  /-- The floating-point promotion ([conv.fpprom]). -/
  | fpProm
  /-- Integral, floating-point and floating-integral conversions ([conv.integral], [conv.double],
  [conv.fpint]). -/
  | intConv
  | fpConv
  | fpIntConv
  | ptrConv (k : PtrConv)
  /-- A pointer-to-member conversion ([conv.mem]), of Conversion rank ([over.ics.scs]/3). -/
  | memPtrConv (k : MemPtrConv)
  /-- A boolean conversion ([conv.bool]), and whether it converts a pointer or a pointer to member. -/
  | boolConv (fromPointer : Bool)
  /-- The derived-to-base Conversion of a class `d` to its base class `b`, whose base classes are
  `above` ([over.best.ics.general]/7, [over.ics.ref]/1), ambiguous or not, as for `toBase`. It is no
  standard conversion, but has Conversion rank. -/
  | derivedToBase (d b : Lookup.ClassId) (above : List Lookup.ClassId)
  deriving BEq, Repr

def Conv.rank : Conv → Rank
  | .qual => .exact
  | .intProm _ | .fpProm => .promotion
  | _ => .conversion

/-- One conversion of a sequence, with the types it converts from and to. -/
structure Step where
  conv : Conv
  src : Ty
  dst : Ty
  deriving BEq, Repr

/-- A reference binding ([dcl.init.ref], [over.ics.ref]): of a reference to `const`-qualified or
unqualified `ty`, an rvalue reference or not, to an rvalue or not, and whether it is the implicit
object parameter of a non-static member function declared without a ref-qualifier
([over.ics.rank]/3.2.3). -/
structure Binding where
  const : Bool
  ty : Ty
  rvalueRef : Bool := false
  toRvalue : Bool
  implicitObject : Bool := false
  deriving BEq, Repr

/-- A standard conversion sequence ([over.ics.scs]): the type of the argument after the Lvalue
Transformation, the conversions in canonical order, and the reference binding it includes. -/
structure Scs where
  src : Ty
  steps : List Step := []
  ref : Option Binding := none
  /-- The sequence for the implicit object parameter of a static member function, or for a contrived
  object argument ([over.call.func]/3): neither better nor worse than any other standard conversion
  sequence ([over.best.ics.general]/8). -/
  anyObject : Bool := false
  deriving BEq, Repr

/-- [over.ics.scs]/3: the worst rank of its conversions; a reference binding has Exact Match rank
([over.ics.ref]/1), and so has the identity. -/
def Scs.rank (s : Scs) : Rank :=
  s.steps.foldl (fun r st => if st.conv.rank.toNat > r.toNat then st.conv.rank else r) .exact

/-- The type the sequence yields, the cv-unqualified referenced type for a reference binding
([over.ics.rank]/3.2.5). -/
def Scs.yields (s : Scs) : Ty :=
  match s.ref with
  | some b => b.ty
  | none => (s.steps.getLast?.map (·.dst)).getD s.src

/-- The conversion that the user-defined conversion of a user-defined conversion sequence is
([over.ics.user]/1, [over.ics.rank]/3.3): the constructor at index `idx` of class `cls`, or the
aggregate initialization of class `cls` ([over.ics.list]/2, /8). The subset has no conversion
functions. -/
inductive UserConv where
  | ctor (cls : Lookup.ClassId) (idx : Nat)
  | aggregate (cls : Lookup.ClassId)
  deriving DecidableEq, Repr

/-- An implicit conversion sequence ([over.best.ics.general]/3): a standard conversion sequence, a
user-defined one with its second standard conversion sequence ([over.ics.user]/2), or the ambiguous
conversion sequence of an argument that several user-defined conversions convert, none of them best
([over.best.ics.general]/12). The subset forms no ellipsis conversion sequence (it has no `...`). -/
inductive Ics where
  | std : Scs → Ics
  | user : UserConv → Scs → Ics
  | ambiguous
  deriving BEq, Repr

/-! [conv.qual] on the subset's types, which have no `volatile`, no arrays of unknown bound and no
function pointers. -/

/-- The kind of one level `P_i` of a qualification-decomposition ([conv.qual]/1): a pointer, or a
pointer to member of a class. -/
inductive Level where
  | ptr | memPtr (cls : Lookup.ClassId)
  deriving DecidableEq, Repr

/-- The qualification-decomposition of a type: `cv_1 ... cv_n` (`const` or not) with the levels
`P_0 ... P_{n-1}`, and `U`. A prvalue has no top-level qualification, so `cv_0` is empty. -/
def decompose : Ty → List (Level × Bool) × Ty
  | .ptr c t => let (l, u) := decompose t; ((.ptr, c) :: l, u)
  | .memPtr cls c t => let (l, u) := decompose t; ((.memPtr cls, c) :: l, u)
  | t => ([], t)

/-- [conv.qual]/2: two types are similar if their qualification-decompositions have the same
levels and the same `U`. -/
def similar (t1 t2 : Ty) : Bool :=
  let (l1, u1) := decompose t1
  let (l2, u2) := decompose t2
  u1 == u2 && l1.map (·.1) == l2.map (·.1)

/-- [conv.qual]/3: a prvalue of type `T1` converts to `T2` if they are similar and the cv-combined
type is `T2`: every `cv^2_j` contains `cv^1_j`, and where it adds `const` at level `j`, `const` is in
every `cv^2_k` for `0 < k < j`. The identity included. -/
def qualConv (t1 t2 : Ty) : Bool :=
  let (l1, u1) := decompose t1
  let (l2, u2) := decompose t2
  u1 == u2 && l1.length == l2.length &&
    (l1.zip l2).all (fun ((p1, _), (p2, _)) => p1 == p2) &&
    go true (l1.zip l2)
where
  /-- `constAbove`: every level so far in `T2` is `const` -/
  go (constAbove : Bool) : List ((Level × Bool) × (Level × Bool)) → Bool
    | [] => true
    | ((_, c1), (_, c2)) :: rest =>
      (c2 || !c1) && (c1 == c2 || constAbove) && go (constAbove && c2) rest

/-- The type of a qualification-decomposition ([conv.qual]/1): its levels over `U`. -/
def compose : List (Level × Bool) → Ty → Ty
  | [], u => u
  | (.ptr, c) :: l, u => .ptr c (compose l u)
  | (.memPtr cls, c) :: l, u => .memPtr cls c (compose l u)

/-- [expr.const.cast]/3: an object pointer type ([basic.compound]/3: a pointer to an object type or to
`void`) or a pointer to data member type, the subset's pointers to members being to data members. -/
def objectPtr : Ty → Bool
  | .ptr _ (.func ..) => false
  | .ptr .. | .memPtr .. => true
  | _ => false

/-- [expr.const.cast]/3: a prvalue of type `T1` converts to `T2` by a const_cast if they are similar object
pointer or pointer to data member types whose qualification-decompositions have each `P^1_i` the same as
`P^2_i`: in the subset, whose levels have no arrays of unknown bound (nor arrays: pointers to arrays are
outside it), similar types ([conv.qual]/2). -/
def constCastable (t1 t2 : Ty) : Bool := objectPtr t1 && objectPtr t2 && similar t1 t2

/-- [expr.const.cast]/6: a conversion from `T1` to `T2` casts away constness if they are different and, for
some `n` up to the levels of both, there is no qualification conversion ([conv.qual]/3) from `T1` to the
type with `T1`'s levels `P^1_0 ... P^1_{n-1}` and `U_1` and `T2`'s qualifications `cv^2_1 ... cv^2_n` (a
prvalue has no `cv_0`). -/
def castsAwayConst (t1 t2 : Ty) : Bool :=
  let (l1, u1) := decompose t1
  let (l2, _) := decompose t2
  t1 != t2 && (List.range (min l1.length l2.length + 1)).any fun n =>
    !qualConv t1 (compose ((l1.take n).zip (l2.take n) |>.map (fun ((p, _), (_, c)) => (p, c))) (compose (l1.drop n) u1))

/-- [expr.cast]/4: for a static_cast followed by a const_cast, the type of the static_cast: the target type
with the qualification of the operand's type added at each level the two have in common, so that the
static_cast casts away no constness ([expr.static.cast]/1) and the const_cast converts to the target. -/
def addConstOf : Ty → Ty → Ty
  | .ptr tc tt, .ptr fc ft => .ptr (tc || fc) (addConstOf tt ft)
  | .memPtr k tc tt, .memPtr _ fc ft => .memPtr k (tc || fc) (addConstOf tt ft)
  | t, _ => t

/-! [over.ics.rank]/4: standard conversion sequences of the same rank. -/

def Scs.hasConv (s : Scs) (p : Conv → Bool) : Bool := s.steps.any (p ·.conv)

def isPtrToBool : Conv → Bool
  | .boolConv true => true
  | _ => false

/-- /4.4: the derived-to-base conversion of the sequence, of a pointer, or of a class: the target
(`none` for `void`) and its base classes. -/
def Scs.toBase (s : Scs) : Option (Bool × Option (Lookup.ClassId × List Lookup.ClassId)) :=
  s.steps.findSome? fun st => match st.conv with
    | .ptrConv (.toBase _ b n) => some (true, some (b, n))
    | .ptrConv .toVoid => some (true, none)
    | .derivedToBase _ b n => some (false, some (b, n))
    | _ => none

/-- /4.5: the pointer-to-member conversion of the sequence to a derived class: the target and its base
classes. -/
def Scs.toDerived (s : Scs) : Option (Lookup.ClassId × List Lookup.ClassId) :=
  s.steps.findSome? fun st => match st.conv with
    | .memPtrConv (.toDerived _ d n) => some (d, n)
    | _ => none

/-- [over.ics.rank]/4, for sequences of the same rank: whether `a` is the better conversion. -/
def para4 (a b : Scs) : Bool :=
  -- /4.1: a conversion that does not convert a pointer or a pointer to member to bool is better
  -- than one that does
  (!a.hasConv isPtrToBool && b.hasConv isPtrToBool) ||
  -- /4.2: the promotion of an enumeration with a fixed underlying type to that type is better than
  -- the one to the promoted underlying type
  (a.hasConv (· == .intProm .toUnderlying) && b.hasConv (· == .intProm .toPromotedUnderlying)) ||
  -- /4.3 needs two different floating-point types of equal conversion rank; the standard
  -- floating-point types have distinct ranks ([conv.rank]/2), so it never applies here
  -- /4.4, /4.5: of conversions of one source (the sources differ only for the second standard
  -- conversion sequence of a conversion function, which the subset does not have): `B*` to `A*` is
  -- better than `B*` to `void*` (/4.4); `C*` to `B*` better than `C*` to `A*`, and `C` to `B` better
  -- than `C` to `A` (/4.5): the target of `a` is derived, directly or indirectly, from that of `b`
  (match a.toBase, b.toBase with
   | some (true, some _), some (true, none) => true
   | some (pa, some (_, above)), some (pb, some (y, _)) => pa == pb && above.contains y
   | _, _ => false) ||
  -- /4.5: `A::*` to `B::*` is better than `A::*` to `C::*`: the target of `b` is derived from that of `a`
  (match a.toDerived, b.toDerived with
   | some (x, _), some (_, above) => above.contains x
   | _, _ => false)

/-! [over.ics.rank]/3.2: the rules for two standard conversion sequences, in the order of the draft.
The ladder "or, if not that" is read lexicographically, as MODEL.md section 7 reads that of
[over.match.best]. -/

/-- /3.2.1: `a` is a proper subsequence of `b`, in canonical form without Lvalue Transformations;
the identity is a subsequence of any other sequence. -/
def properSub (a b : Scs) : Bool :=
  a.steps.length < b.steps.length && a.steps.isSublist b.steps

/-- /3.2.2 -/
def rankRule (a b : Scs) : Bool :=
  a.rank.toNat < b.rank.toNat || (a.rank == b.rank && para4 a b)

/-- /3.2.3: both include reference bindings, neither of the implicit object parameter of a
non-static member function without a ref-qualifier, and `a` binds an rvalue reference to an
rvalue where `b` binds an lvalue reference. -/
def rvalueRule (a b : Scs) : Bool :=
  match a.ref, b.ref with
  | some x, some y => !x.implicitObject && !y.implicitObject && x.rvalueRef && x.toRvalue && !y.rvalueRef
  | _, _ => false

/-- /3.2.4 (S92): both include reference bindings, `a` binds an lvalue reference to an lvalue of function type and `b` an
rvalue reference to one (the bound type a function type, an lvalue, [dcl.init.ref]/5.1, /5.3.1). -/
def functionRule (a b : Scs) : Bool :=
  match a.ref, b.ref with
  | some x, some y =>
    (match x.ty, y.ty with | .func .., .func .. => true | _, _ => false) &&
      !x.rvalueRef && !x.toRvalue && y.rvalueRef && !y.toRvalue
  | _, _ => false

/-- /3.2.5: the sequences differ only in their qualification conversion and yield similar types
`T1` and `T2`, not the same, with `const T2` reference-compatible with `T1` ([dcl.init.ref]/4: a
pointer to `T1` converts to a pointer to `const T2`). -/
def qualRule (a b : Scs) : Bool :=
  let noQual (s : Scs) := s.steps.filter (·.conv != .qual)
  let t1 := a.yields
  let t2 := b.yields
  noQual a == noQual b && t1 != t2 && similar t1 t2 &&
    qualConv (.ptr false t1) (.ptr true t2)

/-- /3.2.6: both bind references, to `T1` and to `T2`, not the same type, with `T2`
reference-compatible with `T1` (a pointer to `T1` converts to a pointer to `T2`). Two
derived-to-base bindings of one argument to different classes are decided by /4.4 before. -/
def refRule (a b : Scs) : Bool :=
  match a.ref, b.ref with
  | some x, some y => (x.const, x.ty) != (y.const, y.ty) && qualConv (.ptr x.const x.ty) (.ptr y.const y.ty)
  | _, _ => false

/-- /3.2.7 compares sequences of different source types, which arise only for the second standard
conversion sequences of conversion functions ([over.ics.rank]/4.4, note); the subset has none. -/
def sourceRule (_ _ : Scs) : Bool := false

/-- The rules of /3.2 in order. -/
def scsRules : List (Scs → Scs → Bool) :=
  [properSub, rankRule, rvalueRule, functionRule, qualRule, refRule, sourceRule]

/-- The first rule that favours one of the two decides ("or, if not that"). -/
def ladder : List (Scs → Scs → Bool) → Scs → Scs → Bool
  | [], _, _ => false
  | r :: rs, a, b => if r a b then !r b a else if r b a then false else ladder rs a b

/-- The result of comparing two conversion sequences ([over.ics.rank]/1). -/
inductive Order where
  | better | worse | same
  deriving DecidableEq, Repr

def Order.flip : Order → Order
  | .better => .worse
  | .worse => .better
  | .same => .same

/-- From the relation "better", the comparison; a pair each better than the other would be
indistinguishable, which the rules never produce. -/
def order (better : Bool) (worse : Bool) : Order :=
  if better && !worse then .better else if worse && !better then .worse else .same

/-- [over.ics.rank]/3.2 for two standard conversion sequences; that of the implicit object parameter
of a static member function is neither better nor worse than any other ([over.best.ics.general]/8). -/
def compareScs (a b : Scs) : Order :=
  if a.anyObject || b.anyObject then .same else order (ladder scsRules a b) (ladder scsRules b a)

/-- [over.ics.rank]: /2.1, a standard conversion sequence is better than a user-defined one; /3.3,
of two user-defined ones that contain the same constructor or initialize the same class by
aggregate initialization, the one with the better second standard conversion sequence is better;
otherwise sequences of the same form are indistinguishable. The ambiguous conversion sequence ranks
as a user-defined sequence indistinguishable from any other ([over.best.ics.general]/12). -/
def compare : Ics → Ics → Order
  | .std a, .std b => compareScs a b
  | .std _, .user .. | .std _, .ambiguous => .better
  | .user .., .std _ | .ambiguous, .std _ => .worse
  | .user u a, .user v b => if u == v then compareScs a b else .same
  | .user .., .ambiguous | .ambiguous, .user .. | .ambiguous, .ambiguous => .same

/-- [over.match.best.general]/2 for two viable functions, given the implicit conversion sequences of
the arguments: `F1` is better than `F2` if no argument's sequence is worse and some argument's is
better. The other tie-breakers of /2 concern contexts of user-defined conversion, function
templates, constraints, constructors, rewritten candidates and class template argument deduction,
none of which a call of a function the subset can declare has, so they never apply. -/
def betterFunction (f1 f2 : List Ics) : Bool :=
  (f1.zip f2).all (fun (a, b) => compare a b != .worse) && (f1.zip f2).any (fun (a, b) => compare a b == .better)

/-- No argument's implicit conversion sequence of `f1` is worse than that of `f2`
([over.match.best.general]/2, its first condition). -/
def notWorse (f1 f2 : List Ics) : Bool :=
  (f1.zip f2).all (fun (a, b) => compare a b != .worse)

/-- A candidate constructor's class for the tie-breaker of [over.match.best.general]/2 between
constructors: the class whose constructor it is (for an inherited constructor, the base class it was
inherited from, [class.inhctor.init]/1), the classes of which it is a derived class, its height (the
length of the longest chain of base classes below it, greater than each of its base classes'), and the
types of its parameters. -/
structure CtorOrigin where
  cls : Nat
  bases : List Nat
  height : Nat
  params : List Ty
  deriving Repr

/-- [over.match.best.general]/2: "`F1` is a constructor for a class `D`, `F2` is a constructor for a base
class `B` of `D`, and for all arguments the corresponding parameters of `F1` and `F2` have the same type"
(the subset's constructors have no default arguments, so a candidate has a parameter for each argument
and no other). The height, smaller for a base class, makes the relation asymmetric by construction. -/
def ctorTie (a b : CtorOrigin) : Bool :=
  decide (b.height < a.height) && a.bases.contains b.cls && a.params == b.params

/-- [over.match.best.general]/2 for two viable constructors: better by the conversion sequences, or, if
not that (no sequence is worse either way, so all are indistinguishable), by the tie-breaker between
constructors of a class and of its base class. The tie-breakers between them concern conversion
functions, function templates and constraints, which no constructor of the subset has. -/
def betterCtor (f1 f2 : List Ics × Option CtorOrigin) : Bool :=
  betterFunction f1.1 f2.1 ||
    (notWorse f1.1 f2.1 && match f1.2, f2.2 with
      | some a, some b => ctorTie a b
      | _, _ => false)

/-- What [over.match.oper]/3 makes a candidate of an operator expression: a rewritten candidate (/3.4:
for `!=` a non-rewritten candidate of `x == y`, for `==` and `!=` the synthesized candidate with the order
of the two parameters reversed of one of `y == x`), and whether it is such a synthesized one. -/
structure Rewrite where
  rewritten : Bool
  reversed : Bool
  deriving DecidableEq, Repr

/-- [over.match.best.general]/2's tie-breakers between candidates of an operator expression: "`F2` is a
rewritten candidate and `F1` is not", or, if not that, "`F1` and `F2` are rewritten candidates, and `F2`
is a synthesized candidate with reversed order of parameters and `F1` is not". -/
def rewriteTie (a b : Rewrite) : Bool :=
  (b.rewritten && !a.rewritten) || (a.rewritten && b.rewritten && b.reversed && !a.reversed)

/-- [over.match.best.general]/2 for two viable candidates of an operator expression: better by the
conversion sequences of the operands, or, if not that (none is worse either way), by the tie-breakers of
rewritten candidates. The others concern conversion functions, function templates, constraints and
constructors, which no operator function of the subset is or has. -/
def betterOperator (f1 f2 : List Ics × Rewrite) : Bool :=
  betterFunction f1.1 f2.1 || (notWorse f1.1 f2.1 && rewriteTie f1.2 f2.2)

/-! [over.match.best.general]/3, footnote: a tournament finds the only candidate that can be best,
and a second pass verifies it. Never by sorting: "better" is not transitive (MODEL.md, Fact O2).
`Formal/Overload.lean` proves that this returns exactly the candidate better than every other one
whenever "better" is asymmetric (Lemma O3). -/

variable {α : Type} [DecidableEq α]

def step (gt : α → α → Bool) (w g : α) : α := if gt g w then g else w

def best (gt : α → α → Bool) : List α → Option α
  | [] => none
  | x :: xs =>
    let w := xs.foldl (step gt) x
    if (x :: xs).all (fun g => g == w || gt w g) then some w else none

end Cxx.Overload
