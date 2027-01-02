import Cxx.Sema.FloatArith
import Cxx.Sema.Repr
import Cxx.Sema.Lookup
import Cxx.Sema.Entities
import Cxx.Sema.Overload
import Cxx.Sema.MemPtr
import Cxx.Sema.DynCast
import Cxx.Sema.Except
import Cxx.Sema.Adl
import Cxx.Sema.Mangle
import Cxx.Dialect
import Cxx.Policy
/-! Semantic analysis of the subset: name lookup, types, value categories and the
implicit conversions, producing a typed tree for the evaluator. -/
namespace Cxx
open Lookup (ClassId EnumId VarId TempId VarKey)

/-- How the machine orders evaluations that the draft does not order: the operands of an operator
that are unsequenced ([intro.execution]/10), or the initializations of the parameters of a call,
which are indeterminately sequenced ([expr.call]/8). Elaboration leaves it `unset` where the draft
leaves the order open, and gives the order its rule fixes otherwise ([dcl.init.list]/4); the
sequencing step of semantic analysis (`Sequencing.lean`) then replaces every `unset` by the order
the policy chooses, so the machine never meets one. -/
inductive Seq where
  | unset
  /-- As written: the first operand or argument first. -/
  | written
  /-- The last first. -/
  | reversed
  deriving BEq, Repr, DecidableEq

/-- An object the typed tree names: that of a variable, an entity with an ID from its key (MODEL.md
3), or a temporary whose lifetime a reference extends ([class.temporary]/6), which semantic analysis
numbers from a counter of its own. The machine gives each its object: one for the program if it has
static storage duration, else one in each execution of its block or call ([basic.stc.auto]/1). -/
inductive Obj where
  | var : VarId → Obj
  | temp : TempId → Obj
  /-- The `type_info` object of entry `k` of the program's table (`Program.typeInfos`; [expr.typeid]/1),
  which the implementation creates: no variable, an object with static storage duration. -/
  | typeInfo : Nat → Obj
  deriving DecidableEq, Repr

/-- What a step of a constructor or destructor records of the dynamic type of an object of a
polymorphic class `c` (MODEL.md 14): `c`'s construction has begun and its base class subobject is not
yet initialized; it is initialized, so that calls of virtual functions go to `c`'s final overriders
([class.cdtor]/4) until a more derived class's constructor has its own base class subobject; `c`'s
destruction has begun ([class.dtor]/13). -/
inductive DynPhase where
  | started
  | constructed
  | destroying
  deriving DecidableEq, Repr, BEq

/-- The construction state of a class object (MODEL.md 9.1), Ramananandro's chain: its construction
has not begun; its constructor has begun and its base class subobjects are being initialized
([class.base.init]/15, /18); they are initialized and its members and body run; its initialization is
complete and it is within its lifetime ([basic.life]/2, [class.base.init]/11); its destructor's body
runs ([class.dtor]/13); its members are destroyed and its base class subobjects are being destroyed;
its destruction has completed. [I] A delegating constructor's body runs in the state after the
bases, the object being under construction until the delegating constructor returns ([class.cdtor]/4:
called from a constructor), though its lifetime began when the target constructor returned. -/
inductive CState where
  | unconstructed
  | started
  | basesConstructed
  | constructed
  | startedDestructing
  | destructingBases
  | destructed
  deriving DecidableEq, Repr, BEq

/-- The position of a state in the chain. -/
def CState.rank : CState → Nat
  | .unconstructed => 0
  | .started => 1
  | .basesConstructed => 2
  | .constructed => 3
  | .startedDestructing => 4
  | .destructingBases => 5
  | .destructed => 6

/-- Under construction or destruction ([class.cdtor]): a constructor or destructor of the object runs. -/
def CState.underway : CState → Bool
  | .started | .basesConstructed | .startedDestructing | .destructingBases => true
  | _ => false

/-- The state of destruction at the place of a state of construction in the reverse order: before
the body for after it, after the members for before them, after the bases for before them. -/
def CState.mirror : CState → CState
  | .started => .destructed
  | .basesConstructed => .destructingBases
  | .constructed => .startedDestructing
  | .startedDestructing => .constructed
  | .destructingBases => .basesConstructed
  | .destructed => .started
  | .unconstructed => .unconstructed

/-- The states a constructor's steps set, in order: at its start, after the base class subobjects'
initializations, after its body ([class.base.init]/15). -/
def constructionStates : List CState := [.started, .basesConstructed, .constructed]

/-- The states a plan of destruction sets, in order: before the body, after the members, at its end
([class.dtor]/13). -/
def destructionStates : List CState := [.startedDestructing, .destructingBases, .destructed]

/-- A virtual function call ([expr.call]/2): the class of the object expression as written, before
its conversion to the class of the selected function, and whether the call is written as a class
member access (`E.f()`, `E->f()`) rather than `f()` in a member function, which is `(*this).f()`
([class.mfct.non.static]/2): [class.cdtor]/4 makes the first undefined for an object expression of a
class derived from the one under construction or destruction. -/
structure VCall where
  cls : ClassId
  explicit : Bool
  deriving DecidableEq, Repr

/-- S78: a usual deallocation function [expr.delete]/9 selects ([basic.stc.dynamic.deallocation]/3), for a delete-expression
and for a non-placement new-expression's exception path ([expr.new]/29): its `FunId` where <new> declares it before the point
(`none` for its implicit declaration, [basic.stc.dynamic.general]/2, MODEL.md 3), and, if it has a parameter of type
`std::align_val_t` (preferred for a type with new-extended alignment, /9's second bullet), the alignment /10 passes: the
alignment of the type of the deleted object. For a placement deallocation function (/30, `Env.placementDealloc`) `align` is
`none`: it is passed the placement allocation function's own arguments ([expr.new]/30). -/
structure Dealloc where
  fn : Option Lookup.FunId := none
  align : Option Nat := none
  deriving DecidableEq, Repr

/-- S85 (MODEL.md 9.1's S85 [D]): what the mark `TExpr.padding` of the padding bits of a subobject says. `zero` (S83's `true`): they
are initialized to zero bits, a zero-initialization the draft performs ([dcl.init.general]/5: a value-initialization's, /8).
`maybeZero` (S83's `false`): the padding bits of a folded form whose constant evaluation does not say what became of them (the
result object's padding state not known, `Eval.foldedPads`): zero where they were zero before, else not known (`Eval.padMaybeZero`).
`fold rs`: the last step of a folded form (`Env.foldObject`): the padding states the initialization it stands for gave the
subobject's bytes in the constant mode (`Eval.constEvalObj`), as the ranges `[lo, hi)` by their offsets from the subobject, each
with its state; a byte in no range was not changed by the initialization and keeps its state ([basic.indet]/1: "until that value
is replaced"). Considered: a `Bool` and a second constructor beside `padding` (every walker would learn the new node), and a
`CVal` case per padding byte at the boundary (every consumer of a `CVal` would learn it). -/
inductive PadStep where
  | zero
  | maybeZero
  | fold : List (Nat × Nat × Repr.Pad) → PadStep
  deriving DecidableEq, Repr

/-- Typed expressions. Operands of arithmetic nodes are prvalues already converted to
the operation's type. The `Seq` of a node orders its unsequenced operands or its arguments. -/
inductive TExpr where
  | intLit : Basic → Int → TExpr
  /-- A floating-point literal of the type, by its encoding ([lex.fcon]). -/
  | floatLit : Basic → Nat → TExpr
  /-- A string literal object: element type and code units, [lex.string]/9. An lvalue. S54: with `some k`, the object of
  the evaluation `k` of a string-literal (`CRoot.str`), which semantic analysis writes where it folds a constant value
  (`Env.litOfVal`); `none`, an evaluation of the string-literal of its own (every one the parser gives). The run-time
  machine shares one object among equal string literals whatever the identity (MODEL.md 14). -/
  | strLit : Basic → List Nat → Option Nat → TExpr
  | nullPtr : TExpr
  /-- An lvalue naming the object of a variable or of a temporary a reference extends, and whether it
  has static storage duration. -/
  | var : Obj → Bool → TExpr
  /-- Lvalue-to-rvalue conversion, [conv.lval]. -/
  | load : Ty → TExpr → TExpr
  /-- S72, [basic.indet]/2: the lvalue-to-rvalue conversion (`load`) or the call it marks, of an unsigned ordinary character
  type (`ucharLike`), is evaluated where an indeterminate or erroneous value it produces is no undefined or erroneous
  behavior: the initialization expression of an object of that type, the right operand of a simple assignment to an lvalue
  of that type, a discarded-value expression, through the second and third operands of a conditional and the right operand
  of a comma that are themselves so evaluated, and through a cast to that type of an operand of that type (an identity
  conversion, no node of its own); semantic analysis writes it top-down from those uses (`carry`). Elsewhere the value is
  read as before. `std::byte` is outside the subset. -/
  | ucharValue : TExpr → TExpr
  /-- Array-to-pointer conversion, [conv.array], with the type of its operand, an array type (S73: the machine checks /1's
  "If the result of E (possibly converted) is an object whose type is similar to the type of E" against it, and implicit
  object creation's choice at the start of storage an allocation function call returned is made for it). -/
  | decay : Ty → TExpr → TExpr
  /-- Integral conversion or promotion to the given type, [conv.integral], [conv.prom], [conv.bool]. -/
  | intConv : Basic → TExpr → TExpr
  /-- Boolean conversion of a pointer, [conv.bool]. -/
  | ptrToBool : TExpr → TExpr
  /-- A conversion between arithmetic types of which at least one is floating, to the
  first from the second: [conv.fpprom], [conv.double], [conv.fpint], [conv.bool]. -/
  | floatConv : Basic → Basic → TExpr → TExpr
  /-- Floating-point negation, addition, subtraction, multiplication, division and
  comparison on operands of the type ([expr.unary.op]/8, [expr.add], [expr.mul], [expr.rel],
  [expr.eq]). -/
  | fneg : Basic → TExpr → TExpr
  | farith : FloatOp → Basic → TExpr → TExpr → Seq → TExpr
  | fcmp : CmpOp → Basic → TExpr → TExpr → Seq → TExpr
  | neg : Basic → TExpr → TExpr
  | bitNot : Basic → TExpr → TExpr
  | logNot : TExpr → TExpr
  | arith : IntOp → Basic → TExpr → TExpr → Seq → TExpr
  /-- Shift: left?, type of the result (promoted left operand), operands. [expr.shift] -/
  | shift : Bool → Basic → TExpr → TExpr → TExpr
  | cmp : CmpOp → Basic → TExpr → TExpr → Seq → TExpr
  /-- Pointer plus or minus integer: element type, subtract?, pointer, integer. [expr.add]/4 -/
  | ptrAdd : Ty → Bool → TExpr → TExpr → Seq → TExpr
  /-- The pointer of a subscript: as `ptrAdd`, but the first operand as written is
  sequenced before the second ([expr.sub]/1). Element type, integer written first?, pointer, integer. -/
  | index : Ty → Bool → TExpr → TExpr → TExpr
  | ptrDiff : TExpr → TExpr → Seq → TExpr
  | ptrCmp : CmpOp → TExpr → TExpr → Seq → TExpr
  /-- A pointer to data member value ([basic.compound]/3, MODEL.md 14): that of `&C::m`, the class of
  the member and the path of the subobject it selects in an object of the class, `[k]` for the member
  `k` and `[k, j]` for the member `j` of the anonymous union member `k` ([class.mem.general]/3), with
  no part (`MemPtrV`); or `none` for the null member pointer value ([conv.mem]/1). -/
  | memPtr : Option MemPtrV → TExpr
  /-- `==` (`ne` false) or `!=` of two pointers to data members of one type ([expr.eq]/5, `memPtrEq`):
  equal if both are null, unequal if one is, unspecified for members of two classes neither a base
  class of the other, and otherwise equal if their parts are and the first `n` steps of their paths,
  `n` being what semantic analysis decided from the class: 0 for a union, all of whose members
  compare equal, 1 for another class, where the members of one anonymous union member do. -/
  | memPtrCmp : Bool → Nat → TExpr → TExpr → Seq → TExpr
  | logAnd : TExpr → TExpr → TExpr
  | logOr : TExpr → TExpr → TExpr
  /-- Conditional: is the result an lvalue?, operands. [expr.cond] -/
  | cond : Bool → TExpr → TExpr → TExpr → TExpr
  /-- Simple assignment: type, lvalue, value. The result is the lvalue. [expr.assign] -/
  | assign : Ty → TExpr → TExpr → TExpr
  /-- Compound assignment and prefix increment: type, lvalue, right operand, and the new
  value in terms of `old` and `rhs`. [expr.assign]/6, [expr.pre.incr] -/
  | compound : Ty → TExpr → TExpr → TExpr → TExpr
  /-- Postfix increment: as `compound`, but the result is the old value. [expr.post.incr] -/
  | postIncr : Ty → TExpr → TExpr → TExpr
  | old : TExpr
  | rhs : TExpr
  /-- Indirection: an lvalue for the object a pointer points to. [expr.unary.op]/1; an indirection of the draft: unary
  `*`, a subscript ([expr.sub]/1: `*((E1)+(E2))`), `->` ([expr.ref]/1: `(*(E1)).E2`), `*this`, and the operand of
  `typeid(*p)` (S54). -/
  | deref : TExpr → TExpr
  /-- The glvalue a reference designates, from the pointer value that stands for the reference (S54): an id-expression or
  a member naming a reference ([expr.prim.id.unqual]/3, [expr.ref]/7), a call of a function returning an lvalue
  reference ([expr.call]/15), a reference parameter of an implicitly defined copy function, `dynamic_cast` and
  `static_cast` to reference types. No indirection: the object it designates can be outside its lifetime ([dcl.ref]/6's
  note), and the machine checks the object where it is accessed, not here (MODEL.md 9.1). -/
  | refGlv : TExpr → TExpr
  /-- Address of an lvalue. [expr.unary.op]/3 -/
  | addr : TExpr → TExpr
  /-- A call of the function with this ID (a function that is not a member, or a static member
  function), with the arguments; the `Seq` orders the initializations of the parameters
  ([expr.call]/8). -/
  | call : Lookup.FunId → List TExpr → Seq → TExpr
  /-- S92: the pointer to the function `f` ([basic.compound]/3), the value of `&f` ([expr.unary.op]/3) and of the
  function-to-pointer conversion of a function lvalue designating `f` ([conv.func]). A glvalue of function type is in the
  tree as the pointer to its function (MODEL.md 9.1's S92 [D]): an lvalue of function type designates a function, no object,
  so its evaluation gives that pointer; `*p` of a pointer to function, a reference to function and the call of a function
  returning one are that pointer's expression with the function type. -/
  | fnAddr : Lookup.FunId → TExpr
  /-- S92: a call whose postfix-expression is not a name of a function ([expr.call]/1, /3): of the function type `F`, through
  the prvalue pointer to function `p` (the function-to-pointer conversion of a function lvalue, a pointer's value), with the
  arguments converted to `F`'s parameter types (copy-initialization, [expr.call]/7; no default arguments, which are no part of
  the type, [dcl.fct.default]/1, /3), the parameters' initializations indeterminately sequenced (the sequencing step), the
  postfix-expression sequenced before each argument ([expr.call]/8). -/
  | callPtr : Ty → TExpr → List TExpr → Seq → TExpr
  | comma : TExpr → TExpr → TExpr
  /-- Conversion of an integer value to an enumeration ([expr.static.cast]/8): to the
  fixed underlying type, or unchanged if within the given range and undefined otherwise. -/
  | enumConv : Basic → Option (Int × Int) → TExpr → TExpr
  /-- Temporary materialization ([conv.rval]): an lvalue for a new object of the type
  holding the value, destroyed at the end of the full-expression ([class.temporary]/4). -/
  | temp : Ty → TExpr → TExpr
  /-- A temporary that is a const object ([basic.type.qualifier]/1): the glvalue `temp` of a prvalue of a
  const-qualified type, a class prvalue of type `const T` ([expr.type]/2) or the prvalue a reference to const
  binds, whose type [dcl.init.ref]/5 considers to be `cv1 T4`. Its allocation is a const object from the end of
  its initialization on ([dcl.type.cv]/4, `Alloc.const`, MODEL.md 9.1). -/
  | constObj : TExpr → TExpr
  /-- The temporary `tmp` a prvalue of type `ty` with the value or initialization `e` materializes, whose
  lifetime a reference extends ([class.temporary]/6; with static storage duration if `static`): an lvalue,
  created where the expression is evaluated, as `temp`, and destroyed with the reference instead of at the end of
  the full-expression (the declaration of the reference owns it; S43, MODEL.md 9.1); a const object if
  `Program.constObjs` has `Obj.temp tmp`. Only the evaluated operand's of a conditional expression exists. -/
  | extend : TempId → Bool → Ty → TExpr → TExpr
  /-- The member subobject with index `k` of an object of class `cls` ([expr.ref]/8). -/
  | member : ClassId → Nat → TExpr → TExpr
  /-- A prvalue of class type initialized by aggregate or value initialization: the object
  is zero-initialized, then the values are written to its scalars in order, each with the
  path of its subobject ([dcl.init.aggr]/8, [dcl.init.general]/8). -/
  | build : Ty → List (List Nat × TExpr) → TExpr
  /-- `static_cast` from a pointer to void to a pointer to the type ([expr.static.cast]/12). -/
  | fromVoid : Ty → TExpr → TExpr
  /-- `E1.*E2` for a pointer to data member of class `cls`: the subobject of the object that the
  member pointer value, its path, selects ([expr.mptr.oper]/2). -/
  | memAccess : ClassId → TExpr → TExpr → TExpr
  /-- The value of `this` in a member function, [expr.prim.this]. -/
  | thisPtr : TExpr
  /-- A call of the non-static member function with this ID, of class `cls`, for the object a
  glvalue designates ([expr.call]/7), with the arguments. With `argsFirst` the call is written
  in operator notation `x = y`, whose operands are sequenced as for the built-in operator: the
  argument before the object expression ([over.match.oper]/2, [expr.assign]/1). A virtual call
  (`VCall`) runs the final overrider of the function in the dynamic type of the object
  ([expr.call]/2), from the program's tables (`Program.vtables`). -/
  | mcall : ClassId → Lookup.FunId → TExpr → List TExpr → Bool → Seq → Option VCall → TExpr
  /-- In a list of initializations of an object: the records of the dynamic type of the object of
  polymorphic class `cls` at this path, one in each of its subobjects at these paths that has a
  virtual table pointer of its own (`Layouts.owners`), set to `cls` in this phase (`DynPhase`), each
  with its own path, by its constructor ([class.cdtor]/4). -/
  | setDynamic : ClassId → DynPhase → List (List Nat) → TExpr
  /-- In a list of initializations of an object: its subobjects at these paths from the object at
  this path (`[]` the object itself), by their canonical paths, enter this construction state
  (`CState`, MODEL.md 9.1), a step of a constructor (`withStates`, `TFun.finish`). -/
  | setState : CState → List (List Nat) → TExpr
  /-- In a list of initializations of an object: the expression, evaluated with `this`
  pointing to the subobject at this path of the object, whose default member initializer it
  comes from ([expr.prim.this]/5). -/
  | inThis : List Nat → TExpr → TExpr
  /-- The value of an object of the type with every scalar zero ([dcl.init.general]/5). -/
  | zero : Ty → TExpr
  /-- S57: in a list of initializations of an object: the union at this path has no active member, the lifetime of the
  member active before, if any, ended ([class.union.general]/2, [basic.life]/1), as when no initialization of the union
  begins one (a default-initialization by its trivial default constructor, a constructor that initializes none of its
  variant members, [class.base.init]/9): a step of the folded form of an object whose union the constant mode left so
  (`Env.foldLits`), after the `build` zero-initialized it. -/
  | endActive : TExpr
  /-- S65: in a list of initializations of an object: the subobject at this path, of this type, is initialized by a
  user-provided constructor (`Env.userInit`; the next step), so it is not zero-initialized: copy-initialized from an empty
  initializer list it is value-initialized ([dcl.init.aggr]/6.2, [dcl.init.list]/3.5), which for a class with a user-provided
  default constructor is default-initialization without zero-initialization ([dcl.init.general]/9.1), and initialized by an
  initializer-clause by such a constructor it is not value-initialized at all. No step of its own: the zero-initialization of
  the object before the list (its `zero` flag, a `zero` step, a `build`) leaves this subobject out (`uninitPaths`,
  `zeroOutside`, `Env.zeroSplit`), so its bytes keep the values the storage had ([basic.indet]/1). Before S65 the whole object
  was zeroed, so `S a[2] = {S()}; a[1].x` read 0, where it is erroneous. -/
  | uninit : Ty → TExpr
  /-- S83: in a list of initializations of an object: the padding bits of the subobject at this path. With `.zero` (S83's
  `true`), they are initialized to zero bits, the padding bits of a zero-initialization the draft performs ([dcl.init.general]/5:
  a value-initialization's, /8), as distinct from the zero steps that stand for the initialization of other subobjects (the
  machine's zero-initialization before an aggregate initialization, S65's split steps, a folded form's union steps), which
  leave them. With `.maybeZero` (S83's `false`), the first step of a folded form (`Env.foldObject`) whose padding the constant
  mode does not give: zero where they were zero before, else not known (MODEL.md 9.1's S83 [D]). S85: with `.fold rs`, the last
  step of a folded form, the padding states its initialization gave (`PadStep`). A mark beside the steps: removing it gives
  the tree without it (`Formal/PadZero.lean`, `Formal/FoldPad.lean`). -/
  | padding : PadStep → TExpr
  /-- A prvalue of class `cls` initialized by the constructor with this ID with the
  arguments: the constructor runs on the result object ([class.ctor.general]/5). The `Seq` orders
  the initializations of its parameters: open for a parenthesized expression-list ([expr.call]/8,
  [intro.execution]/14), as written for a braced-init-list ([dcl.init.list]/4). -/
  | ctor : ClassId → Lookup.FunId → List TExpr → Seq → TExpr
  /-- The left operand of an assignment that may begin the lifetime of union members
  ([class.union.general]/5): the lvalue, then, for each union member it nominates (at these
  distances from the end of its path) that is not active, an object of its type created without
  initialization, ending the lifetime of the member active before. -/
  | activate : List Nat → TExpr → TExpr
  /-- The direct base class subobject `k` (the base-specifier `k`, [class.derived.general]/2) of the
  object of class `cls` that the glvalue designates, which need not be within its lifetime
  ([dcl.init.ref]/5, [basic.life]/8): a glvalue. -/
  | base : ClassId → Nat → TExpr → TExpr
  /-- A pointer to an object of class `cls` converted to a pointer to its base class subobject at
  the path of base-specifiers `p` from it, the unique one semantic analysis found; the null pointer
  value to the null pointer value ([conv.ptr]/3). -/
  | upcast : ClassId → List Nat → TExpr → TExpr
  /-- `static_cast` of a pointer to a base class of class `cls`, at the path `p` from it, to a pointer
  to `cls`: to the object of class `cls` of which it points to the base class subobject at `p`, the
  null pointer value to the null pointer value ([expr.static.cast]/10). -/
  | downcast : ClassId → List Nat → TExpr → TExpr
  /-- `static_cast` of an lvalue of a base class of class `cls`, at the path `p` from it, to a reference to `cls`
  ([expr.static.cast]/2), on the address of the operand: evaluated exactly as `downcast` (the address of the
  enclosing object of class `cls`, undefined if there is none). A node of its own (S44) so that
  [class.temporary]/6's cast bullet can tell it from `*static_cast<D*>(&x)`, a `downcast` of a pointer, which
  extends nothing (`extendRoots`). -/
  | downcastRef : ClassId → List Nat → TExpr → TExpr
  /-- `dynamic_cast` of a pointer to the polymorphic class `cls` to a pointer to class `c` (`some c`) or
  to cv void (`none`) by the run-time check ([expr.dynamic.cast]/6 to /10): the null pointer value to the
  null pointer value; otherwise, by the record of the dynamic type of the object pointed to and the
  program's tables of the polymorphic classes (`Program.dynClasses`, `DynCast.cast`), the most derived
  object for `void`, else the result of the check or the null pointer value. -/
  | dynCast : ClassId → Option ClassId → TExpr → TExpr
  /-- `dynamic_cast` of an lvalue of the polymorphic class `cls` to an lvalue reference to class `c`
  ([expr.dynamic.cast]/2, /7 to /10), on the address of the operand: the address of the result of the
  run-time check `dynCast` makes on it, which is never the null pointer value; on failure the
  exception semantic analysis decided for the program (`Program.badCast`) is thrown (/10). -/
  | dynCastRef : ClassId → ClassId → TExpr → TExpr
  /-- S75: the operand of a `dynamic_cast` whose result is the operand or its implicit conversion ([expr.dynamic.cast]/3,
  /4): the prvalue `p` of type pointer to class `cls` (the operand, or for a cast to a reference type the address of the
  lvalue operand, `glv`), evaluated as `p`, then checked by the machine: the null pointer value, or a pointer to an object
  of class `cls` within its lifetime or its period of construction or destruction ([expr.dynamic.cast]/7, [basic.life]/7,
  /8's dynamic_cast bullets, [class.cdtor]/6, [class.base.init]/18); the implicit conversion is applied on top of it
  (`convertStd`, `bindRefWith`), so access, ambiguity and the `base`/`upcast` steps are as before. Every walker but the
  machine treats it as `p` (MODEL.md 9.1's S75 [D]). -/
  | dynCheck : ClassId → Bool → TExpr → TExpr
  /-- An lvalue designating the `type_info` object of the type, cv-unqualified and not a reference
  ([expr.typeid]/1, /5 to /7): the object of the program's table for it (`Program.typeInfos`), with static
  storage duration; nothing is evaluated. -/
  | typeInfo : Ty → TExpr
  /-- A call of an operator function in operator notation whose operands are unsequenced, as those of the
  built-in operator are ([over.match.oper]/2; `==` and `!=`, [intro.execution]/10): the call, a member
  function call (`mcall`) for the object of one operand with the other as its argument, the left operand
  being the argument if `rev` (a synthesized candidate with the order of its parameters reversed, /3.4);
  the `Seq` orders the operands as written. -/
  | opCall : Bool → TExpr → Seq → TExpr
  /-- `typeid` of a glvalue of the polymorphic class `cls` ([expr.typeid]/4): a pointer to the `type_info`
  object of the class of the most derived object the glvalue refers to, which the record of its dynamic
  type gives ([class.cdtor]/5 for an object under construction or destruction). With `star` the operand
  is a possibly-parenthesized `*e` and the expression is `e`, the pointer: its null pointer value throws
  the exception semantic analysis decided (`Program.badTypeid`, /3); otherwise the expression is the
  glvalue's address. -/
  | typeidDyn : ClassId → Bool → TExpr → TExpr
  /-- [conv.mem]/2: a pointer to member of a base class of class `cls`, at the path of base-specifiers
  `p` from it (the unique one, not through a virtual base class), converted to a pointer to member of
  `cls` (`MemPtr.toDerived`); the null member pointer value to the null member pointer value. -/
  | memPtrConv : ClassId → List Nat → TExpr → TExpr
  /-- [expr.static.cast]/11: a pointer to member of class `cls` converted to a pointer to member of its
  base class at the path of base-specifiers `p` from it (`MemPtr.toBase`); the null member pointer value
  to the null member pointer value. -/
  | memPtrCast : ClassId → List Nat → TExpr → TExpr
  /-- In a list of initializations: the initialization of a base class subobject of a class with a
  virtual base class, which has the non-virtual part of its class only: a constructor runs as the
  constructor of a base class subobject, which does not initialize the virtual base class subobjects
  ([class.base.init]/7, /15; the Itanium C++ ABI's base object constructor), and zero-initialization
  does not reach them ([dcl.init.general]/5). -/
  | asBase : TExpr → TExpr
  /-- In a delegating constructor's list of initializations: the initialization by its target
  constructor ([class.base.init]/6), which leaves the state after its body (`TFun.finish`) to the
  delegating constructor, whose body runs once the target returns. -/
  | target : TExpr → TExpr
  /-- A throw-expression with an operand ([expr.throw]/2, [except.throw]/3): an exception object of this
  type (the operand's after the array-to-pointer conversion, without top-level cv-qualifiers), an object
  with dynamic storage duration copy-initialized by the expression (its result object, for a prvalue of
  class type); then control passes to the nearest handler that matches (/2, `Catch.select`). A prvalue
  of type void. -/
  | throwE : Ty → TExpr → TExpr
  /-- A throw-expression without an operand ([expr.throw]/3): the currently handled exception is
  rethrown, or `std::terminate` is invoked if there is none. -/
  | rethrow : TExpr
  /-- In the initialization of a handler's variable ([except.handle]/15): an lvalue designating the
  exception object or, for a handler of a class that is a base class of its type, the corresponding
  base class subobject, by the path the match gives (`Catch.Conv.base`). -/
  | caught : TExpr
  /-- In the initialization of a handler's variable of a type that is not a class: the value of the
  exception object converted to the type by the match's conversion ([except.handle]/3, `Catch.Conv`). -/
  | caughtValue : Ty → TExpr
  /-- In a list of initializations of an object: its subobject at this path, of this type, whose
  initialization the list's initializations before it complete, is known to be initialized
  ([except.ctor]/3: by [class.base.init], [class.copy.ctor], [dcl.init.aggr] or [dcl.init.general] for
  an array's elements): if an exception terminates the initialization of the object, it is destroyed, in
  the reverse order of the completion of such initializations, as a complete object or, `false`, as a base
  class subobject of a class with a virtual base class, without its virtual base class subobjects. Only
  for a type with a destructor to run. Not an initialization of the subobject. -/
  | done : Ty → Bool → TExpr
  /-- A prvalue of class `cls` initialized by the inherited constructor with this ID, a constructor of a
  base class of `cls` ([namespace.udecl]/2, /13; [class.inhctor.init]/1): one function call, the
  constructor's parameters initialized with the arguments first (the `Seq` ordering them as for `.ctor`),
  before any part of the object; then the object initialized as by the first list, as if by its defaulted
  default constructor, the base class subobject of the constructor's class initialized by the constructor on
  those parameters (`.inherited`), and each base class subobject from which it was inherited as if by its
  defaulted default constructor. The second list initializes the object as a base class subobject
  (`.asBase`, without its virtual base class subobjects); with `omits` the constructor's base class
  subobject is within one of those, is not initialized as part of the object, and the invocation,
  including the evaluation of the arguments, is omitted. The parameters are destroyed as those of a call
  ([expr.call]/7). -/
  | inherit : ClassId → Lookup.FunId → List TExpr → Seq → Bool → List (List Nat × TExpr) → List (List Nat × TExpr) → TExpr
  /-- In the lists of an initialization by an inherited constructor (`.inherit`): the base class subobject
  of class `cls` initialized by that constructor, with this ID, on its parameters, already initialized
  ([class.inhctor.init]/1: no second copy). As the constructor of a base class subobject under `.asBase`. -/
  | inherited : ClassId → Lookup.FunId → TExpr
  /-- In a list of initializations: the start of a full-expression of its own ([intro.execution]/5), which
  the next `fullEnd` at the same depth ends; the initializations between them are its, and the temporaries
  they create are destroyed at its end ([class.temporary]/4), also when an exception leaves it. Semantic
  analysis writes the two around the initialization of a member by its default member initializer that a
  constructor performs, an implicitly defined or defaulted one performed in place (`dmiInits.members`), an
  inherited constructor's plan (`inheritInits`) or a user-provided one's list (`ctorInitsOf`): the
  default member initializer is "an expression that is not a subexpression of another expression and that
  is not otherwise part of a full-expression", lexically outside the full-expression that invokes the
  constructor; and around a mem-initializer whose initialization has several steps ("an init-declarator
  ... or a mem-initializer, including the constituent expressions of the initializer"; [class.base.init]/7,
  note), whose single steps the constructor runs each as one. Not around one that aggregate initialization
  uses, which is part of the enclosing full-expression (/5: "including evaluating default member
  initializers of an aggregate"; [dcl.init.aggr]/6). Not an initialization of the subobject at its path. -/
  | fullStart : TExpr
  /-- In a list of initializations: the end of the full-expression the matching `fullStart` began. -/
  | fullEnd : TExpr
  /-- S61: an explicit destructor call ([class.dtor]/16, [expr.call]/4): the class whose destructor the destructor name
  denotes and its destructor, the glvalue of the object (converted to that class, a base class subobject for a qualified
  call naming a base class), and for a virtual call ([expr.call]/2: an unqualified destructor name of a class whose destructor is virtual,
  [class.virtual]/16) the class of the object expression. A prvalue of type `void`. -/
  | dtorCall : ClassId → Lookup.FunId → TExpr → Option VCall → TExpr
  /-- S61: a function call whose postfix-expression names a pseudo-destructor ([expr.call]/4, [expr.prim.id.dtor]/2): the
  scalar type, whether the object expression is a glvalue, whose object of scalar type the call destroys ([basic.life]/2),
  and the object expression (a prvalue is evaluated and destroys nothing, [expr.prim.id.dtor]/3's `0 .T::~T()`). A prvalue
  of type `void`. -/
  | pseudoDtor : Ty → Bool → TExpr → TExpr
  /-- S62: a placement new-expression whose selected allocation function is the non-allocating form `operator new(std::size_t,
  void*)` ([expr.new]/19, /20, [new.delete.placement]/2): the allocated type with its top-level const ([expr.new]/1's note: the
  object created has a cv-qualified type), the placement argument converted to `void*`, whether the object is zero-initialized
  first, its initializations by the paths of its subobjects, with their construction states as a declaration's (`declSteps`;
  /24: default-initialization, or direct-initialization by the new-initializer), the allocation function, and the deallocation
  function /30 selects for it (`operator delete(void*, void*)`), which /27 calls when the initialization ends by an exception. A
  prvalue of type pointer to the allocated type (/11). -/
  | placementNew : Ty → Bool → TExpr → Bool → List (List Nat × TExpr) → Lookup.FunId → Option Lookup.FunId → TExpr
  /-- S63: a new-expression that is not a placement new-expression, whose selected allocation function is `operator
  new(std::size_t)` ([expr.new]/20, [new.delete.single]/1), creating one object with dynamic storage duration (/10): the
  allocated type with its top-level const (/1's note), whether the object is zero-initialized first, its initializations by
  the paths of its subobjects with their construction states as a declaration's (`declSteps`; /24), the allocation function
  (`none`: the implicit declaration of [basic.stc.dynamic.general]/2, which has no event without <new>, MODEL.md 3), and the
  deallocation function the exception path calls (/27, /29: [expr.delete]/9's selection, `operator delete(void*, std::size_t)`,
  `none` for its implicit declaration). Performed by the machine, the replaceable functions never replaced in the subset
  (DESIGN.md components 1 and 7). A prvalue of type pointer to the allocated type (/11). S65: also a placement new-expression
  whose allocation function is one of <new>'s other replaceable forms ([new.delete.single]/1, /5; replaceable by /4, /9, [replacement.functions]):
  then the alignment argument, copy-initialized to the parameter of type `std::align_val_t` (`operator new(std::size_t,
  std::align_val_t)`, and with the next, `operator new(std::size_t, std::align_val_t, const std::nothrow_t&)`), the
  argument the parameter of type `const std::nothrow_t&` binds to (`operator new(std::size_t, const std::nothrow_t&)`: a
  non-throwing exception specification, [expr.new]/8.2.1, /22), and the order of their initializations, indeterminately
  sequenced ([expr.call]/8; the sequencing step's, `unset` with fewer than two); `none none .unset` for `operator
  new(std::size_t)`, as before S65. The deallocation function is then the matching placement one /30 selects for a nothrow
  form, and [expr.delete]/9's for `operator new(std::size_t, std::align_val_t)` (MODEL.md 14's S65 [I]). S78: for a type
  with new-extended alignment ([basic.align]/3) the alignment argument of /20's first argument list,
  `std::align_val_t(alignof(T))`, synthesized as the literal of its value (`alignArgLit`), also for the implicit declaration of
  `operator new(std::size_t, std::align_val_t)` (`none`), and the deallocation function a `Dealloc` (/29: [expr.delete]/9's,
  with the alignment for such a type). -/
  | newObj : Ty → Bool → Bool → List (List Nat × TExpr) → Option Lookup.FunId → Dealloc → Option TExpr →
      Option TExpr → Seq → TExpr
  /-- S63: a single-object delete expression ([expr.delete]): the type of the object the operand points to as written (its
  static type, /3, cv-qualifiers dropped), the destructor of a class type it invokes for a non-null operand (/5: the class, its
  destructor, and for a virtual destructor the virtual call to the dynamic type's final overrider, [class.dtor]/16, /13), the
  operand, a prvalue of pointer to object type (/1), and the deallocation function selected (/8, /9: `operator delete(void*,
  std::size_t)`, `none` for its implicit declaration). A prvalue of type `void`. -/
  | deleteObj : Ty → Option (ClassId × Lookup.FunId × Option VCall) → TExpr → Dealloc → TExpr
  /-- S64: an array new-expression ([expr.new]/11: the allocated type "array of N T"), creating an array object with dynamic
  storage duration (/10): the element type `T`, whether the elements are const (/1's note), the placement argument converted
  to `void*` for an array placement new-expression whose allocation function is `operator new[](std::size_t, void*)`
  ([new.delete.placement]/5; `none` otherwise), the first bound's expression when it is not a core constant expression (a
  prvalue of an integral or unscoped enumeration type before /8's conversion to std::size_t, evaluated first; `none`: the
  constant bound `n`), `n` (the constant bound; 0 with a run-time bound), `k` (the number of elements the new-initializer
  provides initializers for, /8's fourth bullet, at most `n` with a constant bound), whether those first `k` elements are
  zero-initialized first, their
  initializations by the paths of their subobjects in the array with their construction states (`declSteps`; /24), whether
  each later element is zero-initialized first and its initialization relative to it (/9's hypothetical element: copy-
  initialized from an empty initializer list for a braced-init-list, value-initialized for `()`, default-initialized without
  a new-initializer), the allocation function (`none`: the implicit declaration of `operator new[](std::size_t)`, MODEL.md
  3) and the deallocation function of the exception path (/27, /29: [expr.delete]/9's selection). Performed by the machine
  (DESIGN.md components 1 and 7). A prvalue of type pointer to `T` (/11). S65: with the alignment argument, the
  `const std::nothrow_t&` argument and their order with the bound's evaluation ([expr.call]/8), as `newObj`'s, for <new>'s
  `operator new[]` forms with them ([new.delete.array]/1, /5); `none none .unset` for `operator new[](std::size_t)`. Last, for
  a bound of a floating-point type, that type, its value judged by `FloatArith.boundValue` (S65; `none` for an integral or
  unscoped enumeration type). S66: the placement argument is set for the non-allocating form, whose deallocation function is
  then `operator delete[](void*, void*)` ([expr.new]/30); its alignment and nothrow arguments `none`. -/
  | newArray : Ty → Bool → Option TExpr → Option TExpr → Nat → Nat → Bool → List (List Nat × TExpr) → Bool →
      List (List Nat × TExpr) → Option Lookup.FunId → Dealloc → Option TExpr → Option TExpr → Seq → Option Basic →
      TExpr
  /-- S64: an array delete expression ([expr.delete]): the type of the elements the operand points to as written (its static
  type, /3, cv-qualifiers dropped; an array type for a multidimensional array), the destructor of the class of the
  elements, or of their elements, invoked for each of them (/5; never virtual: /3 makes a dynamic type of the elements not
  similar to the static type undefined), the operand, and the deallocation function selected (/8, /9: `operator
  delete[](void*, std::size_t)` for a class with a non-trivial destructor, otherwise `operator delete[](void*)`, the policy's
  choice of the unspecified case, DESIGN.md component 1; `none` for its implicit declaration). A prvalue of type `void`. -/
  | deleteArray : Ty → Option (ClassId × Lookup.FunId) → TExpr → Dealloc → TExpr
  /-- S67: a function call ([expr.call], [over.call.func]) of a replaceable global allocation or deallocation function by its
  operator-function-id (`Expr.allocFn`): whether it is an allocation function (`operator new`, `operator new[]`) or a
  deallocation function, whether its name is the array form's (`operator new[]`, `operator delete[]`), the selected
  function's parameter-type-list (the size `std::size_t`, the pointer `void*`, the alignment `std::align_val_t` and the
  `const std::nothrow_t&` parameters, [new.delete.single], [new.delete.array]), its `FunId` (`none`: an implicit declaration
  of [basic.stc.dynamic.general]/2, which has no event without <new>, MODEL.md 3), the arguments copy-initialized to the
  parameters ([expr.call]/7), and the order of their initializations ([expr.call]/8, the sequencing step's, as `.call`'s).
  Performed by the machine (DESIGN.md components 1 and 7): an allocation function's prvalue of type `void*` points to storage
  that holds no object (MODEL.md 9.1's S67 [D]); a deallocation function's is a `void` prvalue. -/
  | allocCall : Bool → Bool → List Ty → Option Lookup.FunId → List TExpr → Seq → TExpr

mutual
inductive TStmt where
  | expr : Nat → TExpr → TStmt
  /-- Declaration of a variable, or of the temporary a reference variable declared after it binds
  ([class.temporary]/6): line, its object, type, whether the object is zeroed first, and the
  values written to its scalars in order, each with the path of its subobject. -/
  | decl : Nat → Obj → Ty → Bool → List (List Nat × TExpr) → TStmt
  | block : List TStmt → TStmt
  /-- Several statements in the enclosing scope (a declaration with several declarators). -/
  | group : List TStmt → TStmt
  | ifS : TExpr → TStmt → Option TStmt → TStmt
  /-- S79: the declaration of the condition's decision variable, if any ([stmt.pre]/5; its statements, empty without one),
  executed in a scope of its own before each evaluation of the condition and destroyed after each execution of the
  substatement and when the condition yields false ([stmt.while]/2 and its note; MODEL.md 9.1's S79 [D]); the condition;
  the substatement. -/
  | whileS : List TStmt → TExpr → TStmt → TStmt
  | doS : TStmt → TExpr → TStmt
  /-- The init-statement; S79: the condition's declaration as `whileS`'s, destroyed after the expression ([stmt.for]/1); the
  condition, the expression, the substatement. -/
  | forS : Option TStmt → List TStmt → Option TExpr → Option TExpr → TStmt → TStmt
  | ret : Nat → Option TExpr → TStmt
  | brk : TStmt
  | cont : TStmt
  | nop : TStmt
  /-- Switch: condition, the case constants, whether there is a default, body. [stmt.switch] -/
  | switchS : TExpr → List Int → Bool → TStmt → TStmt
  | caseL : Int → TStmt → TStmt
  | defaultL : TStmt → TStmt
  /-- The declaration of a block variable with static storage duration (`TGlobal.block`), whose object
  the program allocates: its dynamic initialization, the first time control passes through it
  ([stmt.dcl]/3). -/
  | staticInit : Nat → Obj → TStmt
  /-- A try-block ([except.pre]): its compound-statement, a block, and its handlers in order
  ([except.handle]/4). -/
  | tryS : List TStmt → List THandler → TStmt

/-- A handler ([except.pre]/1) as semantic analysis decides it: the type it matches, after the
adjustment of [except.handle]/2 (a reference type for a reference), `none` for `...`; its variable,
named or not, with the variable's type, a block variable of the handler's block scope; the variable's
initialization from the exception object ([except.handle]/15), in which `TExpr.caught` and
`TExpr.caughtValue` stand for it; for a reference to const of a pointer or pointer-to-member type, the
temporary of that type it binds to, holding the converted value, where the match converts
([dcl.init.ref]/5, `Catch.Conv.direct`); and its compound-statement. -/
structure THandler where
  ty : Option Ty
  var : Option (Obj × Ty) := none
  inits : List (List Nat × TExpr) := []
  temp : Option (Obj × Ty) := none
  body : List TStmt
end

/-- The definition of a function, the function with ID `fn` ([dcl.fct.def.general]). -/
structure TFun where
  fn : Lookup.FunId
  ret : Ty
  /-- Its parameters, variables ([basic.pre]/7), with their types. -/
  params : List (VarId × Ty)
  body : List TStmt
  line : Nat
  /-- A constructor's initializations of its object, before the body: by the mem-initializers,
  the default member initializers or default-initialization, in declaration order, each a
  full-expression ([class.base.init]/7, /9, /15). -/
  inits : List (List Nat × TExpr) := []
  /-- For each parameter, whether it is destroyed at the end of the full-expression containing the
  call rather than when the function exits ([expr.call]/7, implementation-defined): decided by the
  policy in the sequencing step. -/
  paramsAtEnd : List Bool := []
  /-- A constructor's initializations of the virtual base class subobjects, before `inits`, which it
  performs only as the constructor of the most derived object ([class.base.init]/7, /15). -/
  vinits : List (List Nat × TExpr) := []
  /-- A delegating constructor ([class.base.init]/6): its target constructor runs as it does, for a most
  derived object or for a base class subobject. -/
  delegates : Bool := false
  /-- An implicitly-defined assignment operator's assignments of the virtual base class subobjects,
  before `body`, which it performs only for the object assigned, not for a base class subobject of it
  (policy `VBaseAssign.once`, [class.copy.assign]/12). -/
  vbody : List TStmt := []
  /-- A constructor's steps after its body: its object's construction is complete
  ([class.base.init]/11, [basic.life]/2; `CState.constructed`), unless it runs as the target of a
  delegating constructor (`TExpr.target`), which takes them after its own body. -/
  finish : List (List Nat × TExpr) := []
  /-- Its exception specification ([except.spec]/1): `none` potentially-throwing; `some own`
  non-throwing, a destructor's ([except.spec]/4, /8; MODEL.md 14), where the search for a handler that
  leaves its body invokes `std::terminate` ([except.handle]/7) after the stack is unwound up to it, its
  own automatic objects included if `own` (the policy's `terminateUnwind`, [except.terminate]/2). -/
  nothrow : Option Bool := none

/-- A variable with static storage duration, or the temporary a reference with static storage duration
binds ([class.temporary]/6), with its initialization. -/
structure TGlobal where
  id : Obj
  ty : Ty
  inits : List (List Nat × TExpr)
  line : Nat
  /-- Its initialization is constant initialization ([basic.start.static]/2), which happens
  before every dynamic initialization. -/
  constant : Bool := false
  /-- The subobjects of its object, by their paths (`declUnconstructed`: the object itself, or the
  elements of an array and the members of an aggregate), that have not begun their construction from the
  program's start until its dynamic initialization reaches their constructors, which record their states
  (`TExpr.setState`; [basic.life]/7, its note: before the dynamic initialization of an object with static
  storage duration; [class.cdtor]/1; MODEL.md 9.1). -/
  unconstructed : List (List Nat) := []
  /-- A block variable declared `static` ([dcl.stc]/4): its dynamic initialization is not part of the
  program's start but performed the first time control passes through its declaration
  (`TStmt.staticInit`, [stmt.dcl]/3). -/
  block : Bool := false

/-- How an object of a class whose destructor is not trivial ([class.dtor]/8) is destroyed, as
semantic analysis decides it ([class.dtor]/13): the body of its user-provided destructor, the
function with that ID, if it has one; then its subobjects whose destructors are not trivial, each
by the plan of its class (path, class): the direct non-variant members in the reverse order of
their declaration, the elements of an array member in the reverse order of their construction,
then the base class subobject. A union's variant members are not destroyed. -/
structure DtorPlan where
  cls : ClassId
  body : Option Lookup.FunId
  parts : List (List Nat × ClassId)
  /-- The paths among `parts` of the base class subobjects of classes with a virtual base class, each
  destroyed as a base class subobject: without its virtual base class subobjects. -/
  subParts : List (List Nat) := []
  /-- The virtual base class subobjects (path, class), in the reverse order of their construction,
  destroyed after `parts` only by the destructor of the most derived object ([class.dtor]/13). -/
  vparts : List (List Nat × ClassId) := []
  /-- The records of the dynamic type in the virtual base class subobjects (`Layouts.ownersVirtual`),
  which the destruction records `cls` in too. -/
  vdynamic : List (List Nat) := []
  /-- For a polymorphic class, the paths of the records of the dynamic type of the object
  (`Layouts.owners`): its destruction records `cls` in each as the dynamic type before the body
  ([class.cdtor]/4, `DynPhase.destroying`), and its end, after the subobjects, ends the records
  ([basic.life]/1). Empty for a class that is not polymorphic. -/
  dynamic : List (List Nat) := []
  /-- How many of `parts` are members, destroyed before the base class subobjects; the destruction
  records the object's states (`destructionStates`): before the body, after the members, at the end
  ([class.dtor]/13, MODEL.md 9.1). -/
  members : Nat := 0

/-- The final overrider in a class `C` of one of the virtual functions `fn` of `C` and of its base
classes, for the subobject of `fn`'s class at the path `sub` from `C` ([class.virtual]/2: each base
class subobject has its own): the function a virtual call of `fn` runs for that subobject of an
object of dynamic type `C` ([expr.call]/2). Its `this` is the subobject of its class at the path
`this` from the object of `C`; `pure` when it is a pure virtual function, whose virtual call is
undefined ([class.abstract]/6); with a covariant return type, the result converted to `fn`'s return
type, the base class subobject at the path from the class `ret` ([class.virtual]/9). -/
structure FinalOverrider where
  fn : Lookup.FunId
  sub : List Nat := []
  final : Lookup.FunId
  this : List Nat := []
  pure : Bool := false
  ret : Option (ClassId × List Nat) := none

/-- The final overriders in class `cls`, one for each virtual function of it and of its base classes,
as semantic analysis decides them (`ClassInfo.virtuals`). -/
structure VTable where
  cls : ClassId
  entries : List FinalOverrider

/-- The subobjects at `path` of type `ty` to destroy, the last constructed first. -/
def DtorPlan.partsOf (hasDtor : ClassId → Bool) : Nat → List Nat → Ty → List (List Nat × ClassId)
  | 0, _, _ => []
  | _ + 1, path, .classT id => if hasDtor id then [(path, id)] else []
  | fuel + 1, path, .array _ e n =>
    (List.range n).reverse.flatMap fun i => DtorPlan.partsOf hasDtor fuel (path ++ [i]) e
  | _ + 1, _, _ => []

namespace Elab

/-! The values of constant evaluation (MODEL.md 9.2), before `Program`, whose tables for the evaluation at
termination have them (S58). -/

/-- Type identity is decidable, as the lawful `Ty.beq` decides it (`Ty.beq_iff`). -/
instance : DecidableEq Ty := instDecidableEqOfLawfulBEq

/-- The object a pointer scalar of a temporary created within a constant evaluation points into, to or past (S49): a
root (`CRoot`) that is not such a temporary: a variable or a temporary a reference extends, a string literal object, a
`type_info` object. -/
inductive CBase where
  | obj : Obj → Bool → CBase
  | str : Basic → List Nat → Option Nat → CBase
  | typeInfo : Ty → CBase
  deriving DecidableEq, Repr

/-- The value of a scalar of a temporary created within a constant evaluation (`CRoot.temp`, S48): an integer, `bool`,
enumeration or floating-point value (`CVal.int`), a pointer to data member value (`CVal.memPtr`), or (S49) a pointer
value whose object is not such a temporary (`CVal.ptr`: `none` the null pointer value, else the root, the path, the
element, the number of elements and `single` of `CPtr.elem`). A temporary with a pointer into another such temporary is
not represented (MODEL.md 9.2 [I]; its constant evaluation is not in the reference yet, `NotConstant.tempPtr`). -/
inductive CScalar where
  | int : Int → CScalar
  | memPtr : Option MemPtrV → CScalar
  | ptr : Option (CBase × List Nat × Nat × Nat × Bool) → CScalar
  deriving DecidableEq, Repr

/-- The object an address constant designates, points into or points past (MODEL.md 9.2): a variable or a
temporary a reference extends (`Obj`), with static storage duration if the flag says so; a string literal object,
by its element type and code units with the terminating null ([lex.string]/9: an array of them) and (S54) the evaluation
of the string-literal it is the object of ([basic.compound]/4: a pointer value is associated with it): `some k`, one
`Env.storeConst` recorded (`Env.nextStr`), so `q = p` is `p`'s; `none`, an evaluation within the constant evaluation
under way, another than any other (MODEL.md 9.2 [D]); or the `type_info` object of a type ([expr.typeid]/1). -/
inductive CRoot where
  | obj : Obj → Bool → CRoot
  | str : Basic → List Nat → Option Nat → CRoot
  | typeInfo : Ty → CRoot
  /-- A temporary object of class type created within the evaluation, by the temporary materialization conversion of
  a class prvalue that no reference extends (`TExpr.temp`; [conv.rval], [class.temporary]/1): its type and the values
  of its scalars by their paths, the last write first, as `Consts.vals` keeps a constant object's (S48). Its lifetime
  began within the evaluation ([expr.const.core]/2) and ends at the end of the full-expression ([class.temporary]/4).
  Each is an object of its own ([intro.object]/9), whatever its values: `cmpPtr` never takes two of them for one
  (MODEL.md 9.2 [I]). -/
  | temp : Ty → List (List Nat × CScalar) → CRoot
  deriving DecidableEq, Repr

/-- Whether the root's object has static storage duration: a string literal object ([lex.string]/9) and a
`type_info` object ([expr.typeid]/1) do; a temporary created within the evaluation does not count as having it
(its storage duration is not specified, [basic.stc.general]/2, CWG1634; MODEL.md 9.2 [I]): no pointer to it is
constexpr-representable at namespace scope, and no value pointing to it is kept. -/
def CRoot.static : CRoot → Bool
  | .obj _ g => g
  | .temp .. => false
  | _ => true

/-- The root of a pointer scalar's object (S49). -/
def CBase.root : CBase → CRoot
  | .obj o g => .obj o g
  | .str b us k => .str b us k
  | .typeInfo ty => .typeInfo ty

/-- The root as a pointer scalar's, if it is not a temporary created within the evaluation (S49). -/
def CRoot.base? : CRoot → Option CBase
  | .obj o g => some (.obj o g)
  | .str b us k => some (.str b us k)
  | .typeInfo ty => some (.typeInfo ty)
  | .temp .. => none

/-- Whether the root is a temporary created within the evaluation (S48). -/
def CRoot.isTemp : CRoot → Bool
  | .temp .. => true
  | _ => false

/-- A string literal object of an evaluation of a string-literal within the constant evaluation under way (S54: no
identity recorded yet), another than any other such root, whatever its units. -/
def CRoot.isFreshStr : CRoot → Bool
  | .str _ _ none => true
  | _ => false

/-- An object constant evaluation designates (a glvalue's result, [basic.lval]/1): the object of `root`, or its
subobject at `path`, outermost step first (the indices of array elements, and of subobjects among a class's
subobjects, base class subobjects first, as `Layouts` counts them). -/
structure CLoc where
  root : CRoot
  path : List Nat := []
  deriving DecidableEq, Repr

/-- A pointer value of constant evaluation ([basic.compound]/3): the null pointer value, or `elem a i n single`, a
pointer to the (possibly-hypothetical) element `i` of the array object at `a`, which has `n` elements, `i = n` being
the pointer past its last element; an object that is not an array element counts as the only element of a
single-element array (`single`: `a` is the object itself, `n = 1`; [expr.add]/4, its footnote). -/
inductive CPtr where
  | null : CPtr
  | elem : CLoc → Nat → Nat → Bool → CPtr
  /-- S92: a pointer to the function `f` ([basic.compound]/3), a permitted result of a constant expression ([expr.const.const]/2:
  a pointer value that points to a function), which the machine's `Val.fn` is; the null pointer value of a pointer to function
  type is `null`. -/
  | fn : Lookup.FunId → CPtr
  deriving DecidableEq, Repr

/-- The value of a scalar of a constant object (MODEL.md 9.2): an integer, `bool` or enumeration value, or a
floating-point value by its encoding (`int`, as `constEval` gives them); a pointer value; a pointer to data
member value (`none` the null member pointer value, [conv.mem]/1). A reference is kept as the pointer to the
object it refers to, as the machine keeps it. -/
inductive CVal where
  | int : Int → CVal
  | ptr : CPtr → CVal
  | memPtr : Option MemPtrV → CVal
  deriving DecidableEq, Repr

/-- A temporary's scalar as a constant value. -/
def CScalar.val : CScalar → CVal
  | .int v => .int v
  | .memPtr p => .memPtr p
  | .ptr none => .ptr .null
  | .ptr (some (b, path, i, n, single)) => .ptr (.elem { root := b.root, path := path } i n single)

/-- A constant value as a temporary's scalar: none for a pointer into a temporary created within the evaluation
(`CScalar`; S49, before none for every pointer). -/
def CVal.scalar? : CVal → Option CScalar
  | .int v => some (.int v)
  | .memPtr p => some (.memPtr p)
  | .ptr .null => some (.ptr none)
  | .ptr (.elem a i n single) => a.root.base?.map fun b => .ptr (some (b, a.path, i, n, single))
  -- S92: a pointer to function in a temporary created within the evaluation is not represented (a stop)
  | .ptr (.fn _) => none

/-- What constant evaluation knows of the program's objects (MODEL.md 9.2). `vals`: the objects usable in constant
expressions whose values it represents ([expr.const.init]/8: variables and the temporaries their references
extend), each with its type and the values of its scalars by their paths, the last write first (`constCell`; the
scalars no write reaches are zero). `types`: the types of the variables and temporaries declared so far, which
pointer arithmetic, comparisons and pointers to members need of the objects they point into; an object not in
either is one whose address constant evaluation does not form. -/
structure Consts where
  vals : List (Obj × Ty × List (List Nat × CVal)) := []
  types : List (Obj × Ty) := []
  /-- The temporaries a reference extends that are not potentially usable in constant expressions
  ([expr.const.init]/8: not of a const-qualified type; S43, before reads of their values were constant, a bug of
  S41). -/
  unusable : List Obj := []
  /-- The classes whose destruction invokes a function that is not constexpr: a user-provided destructor not declared
  `constexpr` ([class.dtor]/9: "A defaulted destructor is a constexpr destructor"; S51: a user-provided one is constexpr
  only if declared so), or the destructor of a base class or a non-variant member of such a class ([class.dtor]/13), so
  a temporary of one created within an evaluation, destroyed as the last step of its full-expression
  ([class.temporary]/4), makes the evaluation invoke a non-constexpr function ([expr.const.core]/2; S48). -/
  userDtors : List ClassId := []
  /-- The other classes whose destruction invokes a user-provided destructor, each declared `constexpr`: those
  destructors, whose constant evaluation is not in the reference yet ([expr.const.core]/2, `Env.callWhy`; S51). -/
  cxDtors : List (ClassId × List Lookup.FunId) := []
  /-- The tables of the polymorphic classes complete so far, each written at its class's closing brace by
  `Env.dynClassOf`, the function `Elab.finish` writes `Program.dynClasses` with: what the run-time check of
  `dynamic_cast` reads ([expr.dynamic.cast]/9, `DynCast.cast`), for its constant evaluation (S50). -/
  dyn : List DynCast.DynClass := []
  /-- The implementation's `std::type_info::operator==` ([type.info]: constexpr, "true if the two values describe the
  same type"), once its class is complete (S50). -/
  typeInfoEq : Option Lookup.FunId := none
  /-- The implementation's `std::type_info` once it is complete (S56): the class of the `type_info` objects the machine's
  constant mode makes for `typeid` (`Eval.constTypeInfo`). -/
  typeInfoCls : Option ClassId := none
  /-- Whether the implementation's `std::bad_cast` is defined so far: a definition of the exception type a failed
  `dynamic_cast` to a reference type throws is reachable ([expr.const.core]/2, [expr.dynamic.cast]/10; S50). -/
  badCast : Bool := false
  /-- S64: whether the implementation's `std::bad_array_new_length` is defined so far ([expr.const.core]/2, [expr.new]/8). -/
  badArrayNewLength : Bool := false

/-- Why the initialization of a constexpr variable that the subset's constant evaluation does not find constant
is not a constant expression ([dcl.constexpr]/6, [expr.const.init]/4): a rule of [expr.const.core]/2 the
evaluation meets, the representability of [expr.const.init]/3, or `unknown` where the subset cannot decide
(MODEL.md 9.2), which is not in the reference yet, never ill-formed. -/
inductive NotConstant where
  /-- [expr.const.core]/2: "an invocation of a non-constexpr function": one the program declares without `constexpr`
  (before S51, every function the program declares), a user-provided constructor, assignment operator or destructor
  among them. -/
  | call
  /-- "an lvalue-to-rvalue conversion unless it is applied to ... a non-volatile glvalue that refers to an
  object that is usable in constant expressions": a variable that is not ([expr.const.init]/7). -/
  | read
  /-- "a construction of an exception object, unless the exception object ... [is] destroyed within the
  evaluation of E", and "a throw-expression with no operand, unless there is a currently handled exception
  whose exception object was constructed within the evaluation of E". -/
  | exception
  /-- "a modification of an object ... unless it is applied to a non-volatile lvalue of literal type that
  refers to a non-volatile object whose lifetime began within the evaluation of E". -/
  | modification
  /-- "an operation that would have undefined or erroneous behavior", and an arithmetic expression whose
  operands are finite and whose result is not. -/
  | undefined
  /-- [expr.const.init]/4, /3: a variable with static storage duration is constexpr-representable at the
  nearest point of namespace scope after it, where an object with automatic storage duration is not
  constexpr-referenceable (/2). -/
  | automatic
  /-- "an lvalue-to-rvalue conversion that is applied to a glvalue that refers to a non-active member of a union
  or a subobject thereof". -/
  | inactive
  /-- "a three-way comparison, relational, or equality operator where the result is unspecified" ([expr.eq]/4.1,
  /5, [expr.rel]/5). -/
  | unspecified
  /-- [expr.const.core]/9: a reference that is not usable in constant expressions is treated as binding to an
  unspecified object; reading it, or a comparison or a result that depends on its address, is not constant
  ([expr.const.const]/5's note: a glvalue core constant expression that refers to or points to an unspecified
  object is not a constant expression). -/
  | unknownRef
  /-- The lvalue-to-rvalue conversion of a glvalue referring to a temporary a reference extends that is not
  potentially usable in constant expressions: not of a const-qualified type ([expr.const.init]/8, S43). -/
  | readTemp
  /-- "an operation that would have undefined ... behavior": a pointer converted to a pointer to a base class that does
  not point to an object of the derived class, a pointer past the end of an object among them ([conv.ptr]/3 defines
  the result for a pointer to an object only, [defns.undefined]; S46). -/
  | upcast
  /-- The same for a static_cast of a pointer or an lvalue of a base class to a pointer or reference to a derived class
  that does not point to or designate a base class subobject of an object of the derived class ([expr.static.cast]/10,
  /2; S46). -/
  | downcast
  /-- [I] (S48) The result of a constant initializer, a pointer, points into a temporary object created within the
  evaluation, whose lifetime ended at the end of the full-expression ([class.temporary]/4): whether that pointer value
  is invalid ([basic.compound]/3, [expr.const.const]/4) or points to an object that is not constexpr-referenceable
  ([expr.const.init]/2, /3) depends on the temporary's storage duration, which the draft does not specify
  ([basic.stc.general]/2; CWG1634). Not in the reference yet, as `unknown`. -/
  | tempResult
  /-- [I] (S49) A temporary object created within the evaluation holds a pointer into another such temporary, which
  constant evaluation does not represent (`CScalar`): not in the reference yet, as `unknown`. -/
  | tempPtr
  /-- [expr.const.core]/2: "a dynamic_cast or typeid expression on a glvalue that refers to an object whose dynamic type
  is constexpr-unknown": the glvalue is designated by an id-expression naming a variable not usable in constant
  expressions (with member, base class and constant subscript steps, `constPathVar`), whose dynamic type /9 makes
  constexpr-unknown (S50; /9's example accepts `typeid(dc)`, catalogue `typeid-constexpr-unknown-variable`). -/
  | dynUnknown
  /-- [I] (S50) A `dynamic_cast` or polymorphic `typeid` whose result depends on the dynamic type of an object not usable
  in constant expressions that the operand does not designate by such an id-expression: a pointer operand (`&d`, /2's
  bullet says "on a glvalue"; catalogue `constexpr-dynamic-cast-pointer-static-object`), or an object reached through a
  pointer value or a reference usable in constant expressions, which /9 does not name: read as constexpr-unknown too
  (candidate Core issue; MODEL.md 9.2). Not in the reference yet, as `unknown`. -/
  | dynUnknownVia
  /-- [expr.const.core]/2: "an invocation of a virtual function for an object whose dynamic type is constexpr-unknown": in the
  machine's constant mode, a virtual call for an object whose lifetime did not begin within the evaluation, not usable in
  constant expressions, that an id-expression of the evaluation names, or the unspecified object a reference not usable in
  constant expressions is treated as binding to (/9; S56). -/
  | virtualUnknown
  /-- [expr.const.core]/2: "an invocation of a destructor ... or a function call whose postfix-expression names a
  pseudo-destructor ..., in either case for an object whose lifetime did not begin within the evaluation of E": in the
  machine's constant mode, an explicit destructor call or a pseudo-destructor call for an object of an allocation it made
  for an object whose lifetime did not begin within the evaluation (S61). -/
  | destruction
  /-- [expr.const.core]/2: "a new-expression, unless ... the selected allocation function is a non-allocating form with an
  allocated type T, where the placement argument to the new-expression points to an object that is transparently replaceable
  by the object created by the new-expression ..., and the placement argument points to storage whose duration began within
  the evaluation of E": in the machine's constant mode, a placement new-expression whose placement argument points into an
  object whose lifetime did not begin within the evaluation, or to no object transparently replaceable by the new one
  ([basic.life]/9: another type, a base class subobject, a const complete object, a subobject of an object outside its
  lifetime, past the end of an object; S62). -/
  | placementNew
  /-- [expr.const.core]/2: "a conversion from a prvalue P of type "pointer to cv void" to a type "cv1 pointer to T", where T
  is not cv2 void, unless P is a null pointer value or points to an object whose type is similar to T": in the machine's
  constant mode, a `static_cast` from `void*` whose operand points past the end of an object, to no object, or to an object
  of a type not similar to the target's (S70; before S70 not checked, so an access through another type was evaluated). -/
  | voidPtr
  /-- [expr.const.init]/2, /3: the result of the constant mode points to or past an object with dynamic storage duration
  (S63), which is never constexpr-referenceable (/2 names static and automatic storage duration only); an object a
  new-expression of the evaluation created whose storage a delete-expression of the evaluation deallocated (one not
  deallocated is `newStorage` first), so the pointer value is not valid in the context of a later evaluation either
  ([basic.compound]/6; this draft has no invalid pointer value for it, [expr.const.const]/4 does not apply: MODEL.md 9.2). -/
  | dynamicResult
  /-- [expr.const.core]/2: "a new-expression, unless either the selected allocation function is a replaceable global
  allocation function ... and the allocated storage is deallocated within the evaluation of E, or ...": in the machine's
  constant mode, an object a non-placement new-expression created within the evaluation whose storage no delete-expression
  deallocated by its end (S63). -/
  | newStorage
  /-- [expr.const.core]/2: "a delete-expression, unless it deallocates a region of storage allocated within the evaluation of
  E": in the machine's constant mode, a delete-expression whose operand points to an object that no new-expression of the
  evaluation created, or (MODEL.md 9.2 [I], docs/UNCLEAR.md) is the null pointer value, which deallocates no region of storage
  (S63). -/
  | deleteStorage
  /-- [expr.dynamic.cast]/10: a failed cast to a reference type throws an exception of a type that would match a handler
  of type `std::bad_cast`: "a construction of an exception object, unless the exception object ... [is] destroyed
  within the evaluation of E" ([expr.const.core]/2), there being no handler within a constant evaluation of the
  subset (S50). -/
  | badCast
  /-- The same where no definition of `std::bad_cast` is reachable (the implementation's `<typeinfo>` not included
  before it): "a dynamic_cast ... expression ... that would throw an exception where no definition of the exception
  type is reachable" ([expr.const.core]/2; S50). -/
  | badCastUnreachable
  /-- S64: [expr.new]/8: an array new-expression whose bound's value is invalid (less than zero, over the maximum size of an
  allocated object, or fewer elements than the new-initializer provides for) and not a core constant expression throws an
  exception of a type that would match a handler of type `std::bad_array_new_length`: "a construction of an exception
  object" ([expr.const.core]/2), no handler being within a constant evaluation of the subset. -/
  | badArrayNewLength
  /-- The same where no definition of `std::bad_array_new_length` is reachable (the implementation's <new> not included
  before it): "a ... new-expression that would throw an exception where no definition of the exception type is reachable"
  ([expr.const.core]/2). -/
  | badArrayNewLengthUnreachable
  /-- [expr.typeid]/3: `typeid(*p)` of the null pointer value throws an exception of a type that would match a handler
  of type `std::bad_typeid`, constructing an exception object the evaluation does not destroy ([expr.const.core]/2); a
  definition of `std::bad_typeid` is reachable, the `<typeinfo>` [expr.typeid]/8 requires defining it (S50). -/
  | badTypeid
  /-- [expr.const.core]/2: "an invocation of an undefined constexpr function": a constexpr function no definition of
  which ends before the point where the expression is evaluated ([I], MODEL.md 9.2: "undefined" read at that point, in
  one translation unit, as [dcl.constexpr]/1's example reads it; S51). -/
  | undefinedConstexpr
  /-- An invocation of a constexpr function defined before the point (or a virtual call one of whose possible targets is
  constexpr, [I]): its constant evaluation, which [dcl.constexpr]/4 makes that of an invocation of an equivalent
  non-constexpr function, is not in the reference yet (S51). As `unknown`, never ill-formed. -/
  | constexprCall
  /-- [expr.const.core]/2: "a control flow that passes through a declaration of a block variable with static or thread
  storage duration, unless that variable is usable in constant expressions" (S52, met by the machine's constant mode in
  a body it evaluates). -/
  | staticVar
  /-- [expr.const.core]/2: "an expression that would exceed the implementation-defined limits (see [implimits])": the
  quantity of [implimits] the evaluation would exceed, a policy entry (`Policy.constexprDepth`, `constexprSteps`; S52). -/
  | limit : String → NotConstant
  /-- [expr.const.core]/2: "an operation that would have undefined or erroneous behavior as specified in [intro] through
  [cpp]", as the machine's constant mode meets it in a body it evaluates, with the machine's message (its rule) (S52). -/
  | operation : String → NotConstant
  /-- What the machine's constant mode does not evaluate yet, by the case and the slice of CLAUDE.md "Next" that lifts it
  (S52). As `unknown`, never ill-formed. -/
  | notYet : String → NotConstant
  /-- [expr.const.core]/2: "an equality operator comparing pointers to potentially non-unique objects, if the pointer
  values of the two operands are associated with different evaluations ([basic.compound]/4) and ... they can both point to
  the same offset within the same potentially non-unique object": two string literal objects of the machine's constant
  mode, each an evaluation of a string-literal ([lex.string]/9, [intro.object]/9; S53). -/
  | nonUnique
  /-- [expr.const.init]/2, /3: the result of the constant mode points to or past an object with automatic storage
  duration created within the evaluation, a variable or a parameter of a function it invoked (or a temporary a reference
  of such a function extends), which is not constexpr-referenceable from any point where the result is used: the
  function parameter scope of that function, the smallest scope enclosing its variable that is not a block scope, does
  not enclose the point (the function is undefined in its own body, [expr.const.core]/2; S53). Its storage duration has
  ended, so the pointer value is not valid in the context of a later evaluation ([basic.compound]/6). -/
  | localResult
  /-- [expr.const.const]/4: "A core constant expression is a constant expression unless it is a prvalue whose result object
  has a constituent value that ... is indeterminate or erroneous": the result object of a class prvalue the machine's
  constant mode evaluates (S55) has a scalar no initialization reached, other than an inactive union member's
  ([intro.object]/12, [basic.indet]/1). -/
  | erroneousResult
  | unknown
  deriving DecidableEq, Repr

end Elab

structure Program where
  /-- The definitions of the functions the machine runs. -/
  funs : List TFun
  globals : List TGlobal
  /-- The table of functions (`Entities.lean`), each by its key; a function has at most one
  definition in `funs`. -/
  functions : Lookup.Funs := #[]
  /-- The function `main` ([basic.start.main]/1). -/
  main : Option Lookup.FunId := none
  /-- The table of variables, each by its key (MODEL.md 3). -/
  vars : Lookup.Vars := #[]
  layouts : Layouts := {}
  /-- The classes whose destructor is not trivial, with the plan of destruction of each. -/
  dtors : List DtorPlan := []
  /-- The polymorphic classes, with the final overriders in each ([class.virtual]/2). -/
  vtables : List VTable := []
  /-- The polymorphic classes, each with its base class subobjects, their classes, canonical paths and
  whether each is public, for the run-time check of `dynamic_cast` ([expr.dynamic.cast]/9,
  `DynCast.cast`). -/
  dynClasses : List DynCast.DynClass := []
  /-- The classes with a constructor that is not trivial ([class.default.ctor]/3, [class.copy.ctor]/11;
  [class.cdtor]/1: "an object with a non-trivial constructor"), for the machine's messages. -/
  nontrivialCtors : List ClassId := []
  /-- The classes thrown as objects or through pointers, each with its unambiguous public base classes,
  for the match of handlers ([except.handle]/3, `Catch.matchConv`). -/
  excClasses : List Catch.ExcClass := []
  /-- Whether the stack is unwound before `std::terminate` when no handler is found, also for the
  initialization of a non-block variable ([except.handle]/8, [except.terminate]/2; the policy's
  `terminateUnwind`). -/
  unwindUncaught : Bool := false
  /-- The functions declared with the noexcept-specifier `noexcept`, which only the implementation's
  headers have (component 12): their exception specification is non-throwing ([except.spec]/1, /2). -/
  nothrowFns : List Lookup.FunId := []
  /-- The exception a failed `dynamic_cast` to a reference type throws ([expr.dynamic.cast]/10), if the
  program has such a cast: the throw-expression `throw std::bad_cast()` of the implementation's
  `std::bad_cast` (component 12), which semantic analysis elaborates at the end of translation
  (`Elab.finish`), its class, constructor and destructor decided there, not by the machine. -/
  badCast : Option TExpr := none
  /-- The exception a `typeid` of a possibly-parenthesized `*e` throws when `e` is the null pointer value
  ([expr.typeid]/3), if the program has such a `typeid` of a polymorphic glvalue: the throw-expression
  `throw std::bad_typeid()` of the implementation's `std::bad_typeid`, decided as `badCast` is. -/
  badTypeid : Option TExpr := none
  /-- S64: [expr.new]/8: an array new-expression whose bound's value is invalid at run time "terminates by throwing an
  exception of a type that would match a handler of type std::bad_array_new_length": if the program has an array
  new-expression with a bound that is not a core constant expression and the implementation's <new> defines the class, the
  throw-expression `throw std::bad_array_new_length()`, decided as `badCast` is (`none` otherwise: an invalid value then stops,
  DESIGN.md component 12). -/
  badArrayNewLength : Option TExpr := none
  /-- The `type_info` objects ([expr.typeid]/1), one for each cv-unqualified type a `typeid` names
  statically (/5, /6) and, if the program has a `typeid` of a polymorphic glvalue (/4), for each
  polymorphic class: the type and its name, `name()` (the Itanium C++ ABI's mangled name, `Mangle`; a
  policy entry of component 12). Entry `k` is the object `Obj.typeInfo k`, a global of `globals`. -/
  typeInfos : List (Ty × String) := []
  /-- The complete objects that are const objects ([basic.type.qualifier]/1), by their objects: the variables of
  a const-qualified type or of an array type of const elements, parameters and handlers' variables included, the
  temporaries a reference to const binds, which [dcl.init.ref]/5 materializes as `cv1 T4`, and the `type_info`
  objects ([expr.typeid]/1: `const std::type_info`); never the exception object ([except.throw]/3). The machine
  makes each a const object at the end of its initialization (`Alloc.const`, [dcl.type.cv]/4); the temporaries
  of full-expressions are `TExpr.constObj`, string literal objects const by their type ([lex.string]/1). -/
  constObjs : List Obj := []
  /-- S77: the variables whose alignment-specifiers give them an alignment ([dcl.align]/4), with it: the machine aligns their
  storage to the larger of it and their type's (`Alloc.declAlign`, `storageBaseAlign`; DESIGN.md component 1). -/
  objAligns : List (Obj × Nat) := []
  /-- S78: each class with a virtual destructor with its deallocation function (`ClassInfo.vdealloc`, [class.dtor]/15): a
  single-object delete expression through a class with a virtual destructor calls the dynamic type's ([expr.delete]/8), passed
  its alignment if it has a `std::align_val_t` parameter (/10). -/
  vdeallocs : List (ClassId × Dealloc) := []
  /-- The objects with static storage duration that have constant destruction and whose destruction invokes a
  user-provided constexpr destructor (`Env.constDestruction`, S55): destroyed at termination after every other object with
  static storage duration, in the reverse order of their deemed construction ([basic.start.term]/3). -/
  constDestruction : List Obj := []
  /-- S58 (MODEL.md 9.2's S58 [D]): the machine's constant mode's inputs at the end of translation, for
  [basic.start.term]/3's evaluation at termination of [expr.const.defns]/3's hypothetical destruction of an object with
  static storage duration not usable in constant expressions (`ConstQuery.ofProgram`): what constant evaluation knows of
  the program's objects then (`Env.consts`: their values and types, the classes whose destruction invokes user-provided
  destructors, the implementation's `type_info` and `bad_cast` facts); for each function of `functions`, by its index,
  what an invocation of it meets ([expr.const.core]/2: `Env.constCallWhy`, not virtual and virtual); the potentially-constant
  variables with whether each may be constant-initialized (`Env.potential`, which `Env.notUsable` reads); and the policy's
  limits ([implimits]). Semantic analysis writes them in `Elab.finish` (`Env.termTables`); the snapshots of the constant
  mode at points of analysis leave them empty, their queries carrying the point's (`Env.constQuery`). -/
  consts : Elab.Consts := {}
  callWhys : List (Elab.NotConstant × Elab.NotConstant) := []
  potential : List (VarId × Bool) := []
  constexprDepth : Nat := 512
  constexprSteps : Nat := 1048576

/-- The operands of a typed expression. -/
def _root_.Cxx.TExpr.kids : TExpr → List TExpr
  | .load _ a | .ucharValue a | .decay _ a | .intConv _ a | .ptrToBool a | .floatConv _ _ a | .fneg _ a | .neg _ a
  | .bitNot _ a | .logNot a | .deref a | .refGlv a | .addr a | .enumConv _ _ a | .temp _ a | .constObj a | .extend _ _ _ a
  | .member _ _ a | .fromVoid _ a | .inThis _ a | .activate _ a | .base _ _ a | .upcast _ _ a | .downcast _ _ a | .downcastRef _ _ a | .asBase a
  | .target a | .memPtrConv _ _ a | .memPtrCast _ _ a | .dynCast _ _ a | .dynCastRef _ _ a | .dynCheck _ _ a | .throwE _ a
  | .typeidDyn _ _ a | .opCall _ a _ | .dtorCall _ _ a _ | .pseudoDtor _ _ a => [a]
  | .farith _ _ a b _ | .fcmp _ _ a b _ | .arith _ _ a b _ | .shift _ _ a b | .cmp _ _ a b _ | .ptrAdd _ _ a b _
  | .index _ _ a b | .ptrDiff a b _ | .ptrCmp _ a b _ | .memPtrCmp _ _ a b _ | .logAnd a b | .logOr a b | .assign _ a b
  | .comma a b | .memAccess _ a b | .postIncr _ a b => [a, b]
  | .cond _ a b c | .compound _ a b c => [a, b, c]
  | .call _ args _ | .ctor _ _ args _ => args
  | .callPtr _ p args _ => p :: args
  | .mcall _ _ o args _ _ _ => o :: args
  | .build _ inits => inits.map (·.2)
  | .inherit _ _ args _ _ full sub => args ++ full.map (·.2) ++ sub.map (·.2)
  | .placementNew _ _ p _ inits _ _ => p :: inits.map (·.2)
  | .newObj _ _ _ inits _ _ al nt _ => al.toList ++ nt.toList ++ inits.map (·.2)
  | .deleteObj _ _ p _ => [p]
  | .newArray _ _ pl b _ _ _ inits _ rest _ _ al nt _ _ => pl.toList ++ b.toList ++ al.toList ++ nt.toList ++ inits.map (·.2) ++ rest.map (·.2)
  | .deleteArray _ _ p _ => [p]
  | .allocCall _ _ _ _ args _ => args
  | _ => []

/-- Every function a typed expression names in a call, a virtual call's included, a constructor's or an
inherited constructor's. -/
def _root_.Cxx.TExpr.callees : Nat → TExpr → List Lookup.FunId
  | 0, _ => []
  | fuel + 1, e =>
    (match e with
     | .call f _ _ | .mcall _ f _ _ _ _ _ | .ctor _ f _ _ | .inherited _ f | .inherit _ f _ _ _ _ _ => [f]
     | _ => []) ++ e.kids.flatMap (TExpr.callees fuel)

/-- Every variable a typed expression names. -/
def _root_.Cxx.TExpr.varsRead : Nat → TExpr → List VarId
  | 0, _ => []
  | fuel + 1, e =>
    (match e with
     | .var (.var id) _ => [id]
     | _ => []) ++ e.kids.flatMap (TExpr.varsRead fuel)

/-- The definition of function `f`, the one the machine runs when it calls `f`. -/
def Program.def? (prog : Program) (f : Lookup.FunId) : Option TFun := prog.funs.find? (·.fn == f)

namespace Elab

abbrev Err := String


structure VarInfo where
  /-- The variable the name denotes (MODEL.md 3), for a variable; for a member of an anonymous union
  variable, that variable. -/
  var : Option VarId := none
  const : Bool
  ty : Ty
  global : Bool
  /-- The name is an enumerator with this value, not a variable. -/
  enumerator : Option Int := none
  /-- The name is a type name for `ty`. -/
  isType : Bool := false
  /-- The name is a non-static member of this class: a data member of type `ty`, or a
  member function. -/
  memberOf : Option ClassId := none
  method : Bool := false
  /-- The function nesting level of a variable with automatic storage ([basic.def.odr]/10). -/
  level : Nat := 0
  /-- S91: the number of try-blocks whose compound-statements enclose its declaration (`Env.tryLevel` there), for
  [expr.prim.id.unqual]/15's throw-expressions. -/
  tryLevel : Nat := 0
  /-- A data member that is a bit-field of this width ([class.bit]/1). -/
  bit : Option Nat := none
  /-- A member of an anonymous union ([class.union.anon]/1): the union and the member's index in it;
  for a member of an anonymous union variable, `var` is that variable, and for a member of an
  anonymous union member, `field` says where that member is. -/
  anonOf : Option (ClassId × Nat) := none
  /-- A static member or an enumerator of a base class found in the scope of a class: that class,
the designating class, and the class that declares it, with its declared access, which is checked
where it is named ([class.access.base]/5). -/
  via : Option (ClassId × ClassId) := none
  access : Access := .pub
  /-- For a member, the class that declares it; a name lookup that finds it by a search in the
  scope of another class, a class derived from it, names it in that class (`via`). -/
  owner : Option ClassId := none
  /-- A non-static data member, from its point of declaration on ([basic.scope.pdecl]/1), so also in
  the member-specification of a class being defined: its index among the subobjects of the class,
  which `ClassInfo.members` has at the same index once the class is complete; for a member of an
  anonymous union member ([class.union.anon]/1), the index of that member and the member's index in
  the union. -/
  field : Option (Nat × Option Nat) := none
  deriving DecidableEq

/-- An enumeration ([dcl.enum]). `lo` and `hi` bound its values (/8). -/
structure EnumInfo where
  id : EnumId
  /-- The scope of its innermost enclosing namespace ([basic.lookup.argdep]/4, `Env.enumNs`). -/
  nsScope : Lookup.ScopeId := ⟨0⟩
  isScoped : Bool
  fixed : Bool
  underlying : Basic
  lo : Int
  hi : Int
  enumerators : List (String × Int)
  /-- The class it is a member of ([class.mem.general]/3), for an unnamed member enumeration's
  <unnamed-type-name> (`Env.unnamedIndex`). -/
  outer : Option ClassId := none
  /-- Its typedef name for linkage purposes ([dcl.typedef]/4, `EnumDef.linkName`), by which an unnamed one
  is named (`Env.mangleCtx`). -/
  linkName : Option String := none

/-- A non-static data member ([class.mem.general]); `const` also when it is an array of
const elements. -/
structure MemberInfo where
  name : String
  ty : Ty
  const : Bool
  access : Access
  /-- The member has a default member initializer ([class.mem.general]/12), and its
  initializations of the member's subobjects once elaborated (an expression in it without
  `inThis` is evaluated with `this` pointing to the object of the class). -/
  hasInit : Bool := false
  dmi : Option (List (List Nat × TExpr)) := none
  /-- The default member initializer binds a reference member to a temporary, which is
  ill-formed where it is used ([class.base.init]/13). -/
  dmiTemp : Bool := false
  /-- A bit-field, of this width ([class.bit]/1). -/
  width : Option Nat := none
  /-- An anonymous union member, named "" ([class.union.anon]/1). -/
  anon : Bool := false
  /-- A base class subobject, named "" ([class.derived.general]/2), with the access of its
  base-specifier. -/
  base : Bool := false
  /-- The place of a virtual base class among the bases ([class.mi]/4): not a subobject of the
  class's non-virtual part, but the step a conversion takes to the shared subobject (`Layouts.canon`). -/
  virt : Bool := false

/-- The class of a base class subobject among the members of a class definition. -/
def declBase (m : MemberDecl) : Option ClassId :=
  if m.base then match m.ty with | .classT b => some b | _ => none else none

/-- The class of a base class subobject. -/
def MemberInfo.baseCls (m : MemberInfo) : Option ClassId :=
  if m.base then match m.ty with | .classT b => some b | _ => none else none

/-- A non-static member function ([class.mfct]); `const` is its cv-qualifier-seq. -/
structure MethodInfo where
  name : String
  ret : Ty
  /-- Its return type is const-qualified (`FunDef.retConst`). -/
  retConst : Bool := false
  params : List Ty
  const : Bool
  access : Access
  /-- Defined as deleted ([dcl.fct.def.delete]). -/
  deleted : Bool := false
  /-- S89: the text of its deleted-function-body's unevaluated-string, for the diagnostics ([dcl.fct.def.delete]/2). -/
  deleteText : Option String := none
  /-- A static member function ([class.static.mfct]): it has no `this`. -/
  static : Bool := false
  /-- Its ref-qualifier: `some false` for `&`, `some true` for `&&` ([dcl.fct]/1). -/
  refQual : Option Bool := none
  /-- The function it is ([basic.link]/8). -/
  fn : Lookup.FunId := ⟨0⟩
  /-- The event of its member-declaration ([class.mem.general]/3), which class member lookup finds
  ([over.match.funcs.general]/1: the candidates are the functions of the lookup set). -/
  id : Option Nat := none
  /-- A virtual function ([class.virtual]/1): declared `virtual`, or overriding a virtual function of
  a base class; declared with a pure-specifier ([class.abstract]/2), and marked `final` (/4). -/
  virt : Bool := false
  pure : Bool := false
  final : Bool := false
  /-- Declared `constexpr` ([dcl.constexpr]/2): a constexpr function, as every declaration of it says (/1; S51). -/
  constexpr : Bool := false
  deriving DecidableEq

/-- A virtual function of a class or of one of its base classes ([class.virtual]/1), with what
overriding asks of its declaration (/2, /4, /7, /8, /17), and its final overrider in the class whose
record it is in (/2), with that function's class and return type and whether it is pure. A
destructor is named `~`, with no parameters. -/
structure Virtual where
  fn : Lookup.FunId
  cls : ClassId
  name : String
  params : List Ty
  const : Bool := false
  refQual : Option Bool := none
  ret : Ty
  /-- Its return type is const-qualified (`FunDef.retConst`). -/
  retConst : Bool := false
  deleted : Bool := false
  final : Bool := false
  pure : Bool := false
  over : Lookup.FunId
  overCls : ClassId
  overRet : Ty
  overPure : Bool := false
  /-- The subobject of `cls` this entry is for, by its canonical path in a most derived object of the
  class whose record this is (`Layouts.canon`, MODEL.md 14 [I]: the index of the virtual base class
  it is in after the class's members, if any, then the path of non-virtual base-specifiers; one entry
  for a shared virtual base class subobject however many paths reach it), and the canonical path of
  the final overrider's subobject, its `this`; for a covariant return type the conversion of its
  result to `ret`'s class (`FinalOverrider.sub`, `.this`, `.ret`), decided where the final overrider
  is (`ClassInfo.virtuals`). Without virtual base classes these are paths of base-specifiers. -/
  sub : List Nat := []
  this : List Nat := []
  retConv : Option (ClassId × List Nat) := none

/-- [class.virtual]/2: whether the virtual function `o` of a class overrides `v`, a virtual function
of a base class: both destructors, or neither and their declarations correspond ([basic.scope.scope]/4)
as `Fun.same` decides it for two declarations of one class ([I]: the object parameters `cv B&` and
`cv D&` compared without their classes). -/
def Virtual.overrides (o v : Virtual) : Bool :=
  if v.name == "~" then o.name == "~"
  else o.name != "~" && (Lookup.Fun.method v.cls o.name o.params o.const o.refQual false).same
    (.method v.cls v.name v.params v.const v.refQual false)

/-- The entries of the direct base classes' tables (`base`, each with its final overrider in its base
class, by the class's canonical paths), grouped by subobject and function: each group is the first
entry of a function for a subobject with all the entries for that function and subobject, one from each
direct base class that has the subobject (a shared virtual base class subobject is reached through
several, [class.mi]/6). Without virtual base classes every group has one entry. -/
def groupSubsN : Nat → List Virtual → List (Virtual × List Virtual)
  | 0, _ => []
  | _, [] => []
  | n + 1, v :: vs => (v, v :: vs.filter fun x => x.fn == v.fn && x.sub == v.sub) ::
      groupSubsN n (vs.filter fun x => !(x.fn == v.fn && x.sub == v.sub))

def groupSubs (base : List Virtual) : List (Virtual × List Virtual) := groupSubsN base.length base

/-- [class.virtual]/2: the final overriders of one virtual function of one subobject among those the
direct base classes give (`cands`, each the final overrider in its base class), [I] taken per subobject:
each function with the subobject of its `this` once, without those whose subobject is a base class
subobject of another's (`below a b`: the subobject at canonical path `a` is one of the subobject at `b`),
since that one's function, of a class derived from theirs, corresponds to the same virtual function and
so overrides theirs. So in the examples of [class.virtual]/2 `A::f` is the final overrider for B's `A` of
`D : B, C` though `C::f` overrides `A::f` for C's, and in /14 `VB1::f` and `VB2::f` are both final in
`Error`. -/
def finalOverriders (below : List Nat → List Nat → Bool) (cands : List Virtual) : List Virtual :=
  let same (x c : Virtual) : Bool := x.over == c.over && x.this == c.this
  let ds := cands.foldl (fun acc c => if acc.any (same · c) then acc else acc ++ [c]) []
  ds.filter fun c => !ds.any fun x => !same x c && below c.this x.this

/-- The entry for one group (`groupSubs`): the class's own function that overrides the virtual function
if `over` gives one, else the one final overrider of the candidates, with the subobject of its `this`
and the conversion of its result; a group with several is ill-formed (`overriderConflicts`). -/
def resolveEntry (over : Virtual → Option Virtual) (below : List Nat → List Nat → Bool) (g : Virtual × List Virtual) :
    Virtual :=
  match over g.1 with
  | some m => { g.1 with over := m.over, overCls := m.overCls, overRet := m.overRet, overPure := m.overPure }
  | none => match finalOverriders below g.2 with
    | [c] => { g.1 with over := c.over, overCls := c.overCls, overRet := c.overRet, overPure := c.overPure,
                        this := c.this, retConv := c.retConv }
    | _ => g.1

/-- The virtual functions of a class, each with its final overrider in the class ([class.virtual]/2):
those of its base class subobjects (`base`, each with its final overrider in its direct base class),
one entry for each function of each subobject (`groupSubs`), whose final overrider is the class's own
function that overrides it if `over` gives one, else the one final overrider the direct base classes
that have the subobject give (`resolveEntry`), and the virtual functions the class declares (`own`, each
its own final overrider). -/
def overriderTable (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) : List Virtual :=
  (groupSubs base).map (resolveEntry over below) ++ own

/-- [class.virtual]/2: the groups of the class's table whose function has more than one final overrider
for its subobject, which make the class ill-formed: those the class's own function does not override. -/
def overriderConflicts (base : List Virtual) (over : Virtual → Option Virtual) (below : List Nat → List Nat → Bool) :
    List (Virtual × List Virtual) :=
  (groupSubs base).filter fun g => (over g.1).isNone && (finalOverriders below g.2).length > 1

/-- The canonical path in a most derived object of a class (`Layouts.canon`) of the subobject at the
canonical path `p` in a most derived object of its direct base class `bl`, by the base-specifier `k`,
virtual if `virt`: the class has `mlen` members and the virtual base classes `vbases`, in the order of
its layout. A subobject in a virtual base class subobject of the base is in the class's subobject of
that virtual base class; the others are in the base class subobject, which for a virtual base class is
the class's subobject of it. -/
def liftSub (mlen : Nat) (vbases : List ClassId) (bl : ClassLayout) (k : Nat) (virt : Bool) (p : List Nat) : List Nat :=
  let vIdx (v : ClassId) : Nat := mlen + (vbases.idxOf? v).getD 0
  match p with
  | j :: rest =>
    if j ≥ bl.members.length then vIdx (bl.vbases.getD (j - bl.members.length) bl.id) :: rest
    else if virt then vIdx bl.id :: p else k :: p
  | [] => if virt then [vIdx bl.id] else [k]

/-- Whether the subobject at the canonical path `a` of a most derived object of a class (`mlen` members,
virtual base classes `vbases`, direct bases `bases`) is a base class subobject of the one at `b`, or is
it (`View.isBaseSub`, for canonical paths): both in the same virtual base class subobject, or both in
the non-virtual part, `b`'s path a prefix of `a`'s; or `a` in the subobject of a virtual base class of
`b`'s class ([class.mi]/6), which the class itself (`b` empty) has every one of. -/
def subBelow (L : Layouts) (mlen : Nat) (vbases bases : List ClassId) (a b : List Nat) : Bool :=
  let split (p : List Nat) : Option Nat × List Nat := match p with
    | j :: rest => if j ≥ mlen then (some (j - mlen), rest) else (none, p)
    | [] => (none, [])
  let (va, pa) := split a
  let (vb, pb) := split b
  let bcls : Option ClassId := match vb, pb with
    | some j, _ => (vbases[j]?).map (L.baseClassAt 1000 · pb)
    | none, k :: rest => (bases[k]?).map (L.baseClassAt 1000 · rest)
    | none, [] => none
  (va == vb && pb.isPrefixOf pa) || match va, bcls with
    | some j, some c => match vbases[j]? with
      | some v => ((L.cls? c).map (·.vbases.contains v)).getD false
      | none => false
    | some _, none => vb.isNone && pb.isEmpty
    | none, _ => false


/-- A static data member ([class.static.data]): one object with static storage duration,
the variable `id`, whose key is `member(class, name)`, not a subobject of the class. -/
structure StaticInfo where
  name : String
  ty : Ty
  const : Bool
  access : Access
  id : VarId
  /-- Declared `inline`: its declaration in the class is its definition (/3). -/
  inline : Bool := false
  /-- A const static data member of integral or enumeration type initialized in its class (/4). -/
  hasInit : Bool := false
  /-- Declared `constexpr` in its class ([dcl.constexpr]/1: implicitly inline), so it may be redeclared outside
  the class without an initializer ([basic.def]/2, [class.static.data]/4, [depr.static.constexpr]). -/
  constexpr : Bool := false
  /-- S77: its declaration in the class has alignment-specifiers, and the alignment they give (/4: none for `alignas(0)`
  alone), which its definition outside the class shall specify equivalently ([dcl.align]/6). -/
  aligned : Bool := false
  align : Option Nat := none

/-- How a class inherits a constructor of a base class ([namespace.udecl]/2, /13): the class `B` of the
constructor ([class.inhctor.init]/1), the ways it was inherited (each the base-specifiers from the class:
a direct base class whose constructors a using-declarator of the class names, then one of that class, ...,
the last naming `B`), the base class subobjects of class `B` these reach in a most derived object of the
class, by their paths (`inheritPath`; more than one is [class.inhctor.init]/2), whether the constructor is
excluded from the candidates for one argument ([over.match.funcs.general]/9), and its class for the
tie-breaker of [over.match.best.general]/2. -/
structure Inherited where
  origin : ClassId
  ways : List (List Nat)
  subs : List (List Nat)
  exclSingle : Bool := false
  tie : Overload.CtorOrigin
  /-- The initialization of an object of the class by it, decided at the class's closing brace, where its
  parts are known (`inheritInits`): the lists of `TExpr.inherit` for a most derived object and for a base
  class subobject, and whether the invocation is omitted for a base class subobject; or why the program
  that selects it is ill-formed ([class.inhctor.init]/2; a defaulted default constructor that would be
  deleted for the other parts, /1 with [class.default.ctor]/2). -/
  plan : Except String (List (List Nat × TExpr) × List (List Nat × TExpr) × Bool) := .error ""

/-- A constructor ([class.ctor]), declared by the program or implicitly. -/
structure CtorInfo where
  /-- S89: declared in the member-specification ([class.mem.general]/1), so a definition outside the class of one defaulted or
  deleted there is a redefinition (`Env.methodKey`). -/
  declared : Bool := false
  params : List Ty
  explicit : Bool := false
  deleted : Bool := false
  /-- S89: the text of its deleted-function-body's unevaluated-string, for the diagnostics ([dcl.fct.def.delete]/2). -/
  deleteText : Option String := none
  /-- The function it is ([basic.link]/8). -/
  fn : Lookup.FunId := ⟨0⟩
  /-- Performed without a definition, where it is used: a deleted one, or one implicitly declared
  or defaulted on its first declaration that is a default constructor, which initializes the
  members as `dmiInits` says, or a trivial copy constructor, which copies the cells
  ([class.default.ctor]/4, [class.copy.ctor]/11, /15). -/
  inlined : Bool := true
  access : Access := .pub
  /-- A copy constructor, [class.copy.ctor]/1. -/
  copy : Bool := false
  /-- S91: a move constructor, [class.copy.ctor]/2 (the subset's constructors have no default arguments: one parameter
  `X&&` or `const X&&`). -/
  move : Bool := false
  /-- S91: defaulted and not user-provided: implicitly declared or explicitly defaulted on its first declaration
  ([dcl.fct.def.default]/5), so that a move constructor of this kind defined as deleted is no candidate
  ([over.match.funcs.general]/9, [class.copy.ctor]/10's note). -/
  defaulted : Bool := false
  /-- User-provided ([dcl.fct.def.default]/5). -/
  user : Bool := false
  /-- A constructor of a base class that the class inherits ([namespace.udecl]/13: treated as one of the
  class's in looking up its constructors and forming candidates), with its own parameters, `explicit`,
  deletedness, access and ID; never inlined. -/
  inh : Option Inherited := none
  /-- Declared `constexpr` ([dcl.constexpr]/2; S51). -/
  constexpr : Bool := false

/-- An assignment operator of a class ([over.assign], [class.copy.assign]), declared by the
program or implicitly. -/
structure AssignInfo where
  /-- S89: declared in the member-specification ([class.mem.general]/1), so a definition outside the class of one defaulted or
  deleted there is a redefinition (`Env.methodKey`). -/
  declared : Bool := false
  /-- The type of its one non-object parameter; the implicitly declared move assignment operator's is `X&&`
  ([class.copy.assign]/5; before S91, `X` with `move`, the subset having no type for it). -/
  param : Ty
  ret : Ty
  /-- Its return type is const-qualified (`FunDef.retConst`). -/
  retConst : Bool := false
  /-- The cv-qualifier-seq and the ref-qualifier of the member function. -/
  const : Bool := false
  refQual : Option Bool := none
  access : Access := .pub
  deleted : Bool := false
  /-- S89: the text of its deleted-function-body's unevaluated-string, for the diagnostics ([dcl.fct.def.delete]/2). -/
  deleteText : Option String := none
  /-- A copy assignment operator ([class.copy.assign]/1). -/
  copy : Bool := false
  /-- A move assignment operator ([class.copy.assign]/3: one parameter `X&&` or `const X&&`; S91, before only the implicitly
  declared one, `X& operator=(X&&)`, /4, /5). -/
  move : Bool := false
  /-- S91: defaulted and not user-provided (`CtorInfo.defaulted`), for [over.match.funcs.general]/9. -/
  defaulted : Bool := false
  /-- User-provided ([dcl.fct.def.default]/5). -/
  user : Bool := false
  /-- The function it is ([basic.link]/8). -/
  fn : Lookup.FunId := ⟨0⟩
  /-- Performed without a definition: a deleted one, or a trivial one (/9), which the machine
  performs as a copy of the cells (/12). -/
  inlined : Bool := true
  /-- Declared `constexpr` ([dcl.constexpr]/2; S51). -/
  constexpr : Bool := false

/-- The key of the assignment operator `a` considered as a member of class `x` ([namespace.udecl]/11,
[basic.scope.scope]/3, /4): its parameter-type-list and object parameter, as the table of functions keys
an assignment operator (`Lookup.Fun.method`).
Two of them correspond in `x` when their keys are the same function's (`Lookup.Fun.same`), the rule
`correspondsIn` applies to the other member functions. -/
def AssignInfo.keyIn (x : ClassId) (a : AssignInfo) : Lookup.Fun :=
  .method x "operator=" [a.param] a.const a.refQual false

/-- A declaration the search for `operator=` in the scope of a class finds ([over.match.oper]/3,
[class.member.lookup]): an assignment operator, the class of which it is a direct member
([class.mem.general]/3), and as which member access control sees it in the class searched
([class.access.general]/4): one of the class's own, with its declared access, or one a using-declarator of
the class names (`via`), with the access of the using-declarator ([namespace.udecl]/16). -/
structure AssignCand where
  a : AssignInfo
  cls : ClassId
  access : Access
  via : Bool := false

/-- A complete class, with the properties the rules ask about. -/
structure ClassInfo where
  id : ClassId
  name : String
  members : List MemberInfo
  methods : List MethodInfo := []
  /-- Its constructors, those implicitly declared included ([class.default.ctor]/1,
  [class.copy.ctor]/6), then those it inherits ([namespace.udecl]/13, `CtorInfo.inh`). -/
  ctors : List CtorInfo := []
  /-- [class.default.ctor]/2: the potentially constructed subobjects that make a defaulted default
  constructor of the class deleted, by their indices among its members, and its virtual base classes that
  do; whether a destructor does (`dtorBlocked`). An inherited constructor initializes the parts but those
  as such a constructor would ([class.inhctor.init]/1, `inheritInits`). -/
  defaultBlocked : List Nat := []
  defaultBlockedV : List ClassId := []
  dtorBlocked : Bool := false
  /-- [class.dtor]/13, /14: a user-provided destructor's definition calls the destructor of a subobject that is deleted or
  inaccessible (the direct non-variant members other than anonymous unions and the base class subobjects), which makes the
  program ill-formed where the destructor is defined (S86; before, at the closing brace, also for a destructor never defined,
  a false ill-formed report). -/
  dtorDestroysUnusable : Bool := false
  /-- S86: what an explicitly-defaulted definition of a special member function the class declares in its
  member-specification would be, where it is explicitly defaulted after its first declaration ([dcl.fct.def.default]/5: it is
  implicitly defined there, and ill-formed if that definition is deleted): its default constructor deleted
  ([class.default.ctor]/2), its destructor deleted ([class.dtor]/7), its copy constructor deleted with a parameter `const X&`
  and with `X&` ([class.copy.ctor]/10; the latter computed only if the class declares a copy constructor taking `X&`), the
  implicitly declared copy constructor's parameter `const X&` (/7; `[dcl.fct.def.default]/2`'s last bullet), the implicitly
  declared copy assignment operator's too ([class.copy.assign]/2) and its copy assignment operator deleted with a parameter
  `const X&` and with `X&` (/7; each computed only where the class declares one). -/
  outDefaultDeleted : Bool := false
  outDtorDeleted : Bool := false
  outCopyDeleted : Bool × Bool := (false, false)
  copyConst : Bool := true
  assignConst : Bool := true
  outAssignDeleted : Bool × Bool := (false, false)
  /-- S91: the same for its move constructor ([class.copy.ctor]/10) and move assignment operator ([class.copy.assign]/7),
  each taking `X&&`. -/
  outMoveDeleted : Bool := false
  outMoveAssignDeleted : Bool := false
  /-- It has a user-declared constructor ([dcl.init.aggr]/1), and a user-provided default
  constructor, so value-initialization does not zero it ([dcl.init.general]/9). -/
  userCtors : Bool := false
  userDefault : Bool := false
  /-- Its copy constructor copies the cells: trivial ([class.copy.ctor]/11). -/
  trivialCopy : Bool := true
  /-- S91: a defaulted move constructor of the class would be trivial ([class.copy.ctor]/12): no virtual functions or virtual
  base classes, and the constructor overload resolution selects to move each subobject trivial. -/
  trivialMove : Bool := true
  /-- It has a user-provided destructor, and its destructor is trivial ([class.dtor]/8). -/
  userDtor : Bool := false
  /-- Its destructor is declared `constexpr` ([dcl.constexpr]/2; S51). -/
  dtorConstexpr : Bool := false
  trivialDtor : Bool := true
  /-- Its destructor, declared by the program or implicitly ([class.dtor]/2). -/
  dtor : Lookup.FunId := ⟨0⟩
  /-- Its destructor is deleted ([dcl.fct.def.delete], [class.dtor]/7), and the access of its
  declaration ([class.access.general]/1; public if implicitly declared, [class.dtor]/2). -/
  dtorDeleted : Bool := false
  /-- S89: the text of its deleted destructor's unevaluated-string ([dcl.fct.def.delete]/2). -/
  dtorDeleteText : Option String := none
  /-- S89: its member-specification declares its destructor (`Env.methodKey`). -/
  dtorDeclared : Bool := false
  dtorAccess : Access := .pub
  layout : ClassLayout
  /-- [dcl.init.aggr]/1: no private or protected direct non-static data members. -/
  aggregate : Bool
  /-- [class.default.ctor]/2: the defaulted default constructor is defined as deleted. -/
  defaultDeleted : Bool
  /-- [dcl.init.general]/7. -/
  constDefault : Bool
  /-- Its assignment operators, those implicitly declared included ([class.copy.assign]/2, /4). -/
  assigns : List AssignInfo := []
  /-- The assignment operators its using-declarators name ([namespace.udecl]/1, /11; `namedAssigns`), in the
  order of the using-declarators, each with the access of the one that names it: no assignment operator of
  the class ([class.mem.general]/4), so not in `assigns`. -/
  usingAssigns : List AssignCand := []
  /-- Its static data members ([class.static.data]). -/
  statics : List StaticInfo := []
  /-- The class it is a member of ([class.nest]). -/
  outer : Option ClassId := none
  /-- Its typedef name for linkage purposes ([dcl.typedef]/4, `ClassDef.linkName`), by which an unnamed
  class is named (`Env.mangleCtx`). -/
  linkName : Option String := none
  /-- The typedef name for linkage purposes, with the line of its declarator, of the unnamed class that
  [dcl.typedef]/5 restricts it as: its own, or that of a class it is a member class of, recursively
  (`Env.linkRoot`). -/
  linkRoot : Option (String × Nat) := none
  /-- S77: the alignment the alignment-specifiers of its class-head give it ([dcl.align]/4; none without them or for `alignas(0)`
  alone), which its layout's alignment covers and later declarations `class-key attribute-specifier-seq identifier ;` shall
  specify equivalently (/6). -/
  alignSpec : Option Nat := none
  /-- The scope of its innermost enclosing namespace ([basic.lookup.argdep]/4, `Env.classNs`). -/
  nsScope : Lookup.ScopeId := ⟨0⟩
  /-- A union ([class.union.general]/1). -/
  isUnion : Bool := false
  /-- Its default constructor is trivial and not deleted ([class.default.ctor]/3). -/
  trivialDefault : Bool := false
  /-- An object of the class can be copy-initialized from `{}` ([dcl.init.aggr]/6): by
  aggregate initialization, or by value-initialization with a default constructor that is
  not deleted ([dcl.init.list]/3). -/
  emptyListOk : Bool
  /-- Its direct base classes in the order of their base-specifiers, each with the access of its
  base-specifier ([class.derived.general]/1, [class.access.base]/2): its first subobjects, in that
  order (/2). -/
  bases : List (ClassId × Access) := []
  /-- It declares a non-static data member or a bit-field ([class.prop]/2). -/
  ownFields : Bool := false
  /-- Its destructor is virtual ([class.virtual]/1), pure ([class.abstract]/2). -/
  dtorVirtual : Bool := false
  /-- S78: for a class with a virtual destructor, the non-array deallocation function determined at the point of definition of
  the virtual destructor "as if for the expression `delete this` appearing in a non-virtual destructor of the destructor's
  class" ([class.dtor]/15, [expr.delete]/8, /9: `Env.usualDeallocWith` with the class's alignment), decided at the class's
  closing brace (MODEL.md 9.1's S78 [D]); the one a single-object delete expression calls for an object of this dynamic type
  through a class with a virtual destructor (/8's first bullet). -/
  vdealloc : Dealloc := {}
  dtorPure : Bool := false
  /-- The virtual functions of the class and of its base classes, one entry for each base class
  subobject that has them, each with its final overrider in the class for that subobject
  ([class.virtual]/2). A class with one is polymorphic (/1); one whose final overrider of one, for any
  subobject, is pure is abstract ([class.abstract]/4). -/
  virtuals : List Virtual := []
  /-- The paths of its subobjects that record the dynamic type, those with a virtual table pointer of
  their own (`Layouts.owners`), in its non-virtual part. -/
  owners : List (List Nat) := []
  /-- The indices of its base-specifiers that specify virtual base classes ([class.mi]/4). -/
  virtualBases : List Nat := []
  /-- Its virtual base classes in the order of their initialization ([class.base.init]/15: a
  depth-first left-to-right traversal of the graph of base classes, [I] each listed after its own
  virtual base classes). -/
  vinit : List ClassId := []
  /-- The paths of the records of the dynamic type in its virtual base class subobjects, from an
  object of the class (`Layouts.ownersVirtual`). -/
  vowners : List (List Nat) := []

/-- A function that is not a member ([dcl.fct]): its type, the function it is ([basic.link]/8), the
default arguments of its parameters supplied so far, each converted to the parameter's type where
it appears ([dcl.fct.default]/4, /5), and whether it has C language linkage ([dcl.link]). -/
structure FunSig where
  ret : Ty
  /-- Its return type is const-qualified (`FunDef.retConst`), part of its type ([dcl.fct]/1). -/
  retConst : Bool := false
  params : List Ty
  defined : Bool
  fn : Lookup.FunId := ⟨0⟩
  defaults : List (Option TExpr) := []
  cLinkage : Bool := false
  /-- The events of its declarations ([basic.scope.pdecl]/1), which name lookup finds. -/
  ids : List Nat := []
  /-- Its name has internal linkage ([basic.link]/3, /4): its first declaration is explicitly declared
  `static` or belongs to a namespace with internal linkage. Every later declaration gives it the same
  ([dcl.stc]/6; MODEL.md 14 [I]). -/
  internal : Bool := false
  /-- A declaration of it with internal linkage is in a linkage-specification of C language linkage, which
  gives it none ([dcl.link]/5): its <encoding> differs between Clang and GCC (`Env.mangleCtx`). -/
  cSpec : Bool := false
  /-- A declaration of it so far is declared `inline` ([dcl.inline]/2): an inline function. -/
  inline : Bool := false
  /-- Declared `constexpr` ([dcl.constexpr]/2): a constexpr function, as its first declaration says, and every
  declaration of it must (/1; S51). -/
  constexpr : Bool := false
  /-- S86: defined as deleted ([dcl.fct.def.delete]/1), which only its first declaration can be (/4): a construct that
  designates it, other than to declare it, is ill-formed (/2); kept by its redeclarations (`FunSig.redeclared`). -/
  deleted : Bool := false
  /-- S89: the text of its deleted-function-body's unevaluated-string, for the diagnostics ([dcl.fct.def.delete]/2). -/
  deleteText : Option String := none

/-- [dcl.link]/5: the language linkage a declaration in a linkage-specification (`inSpec`) gives a
function: C language linkage only if its name has external linkage (`internal` false). -/
def cLinkageGiven (inSpec internal : Bool) : Bool := inSpec && !internal

/-- [dcl.stc]/6: a redeclaration declared `static` gives the name internal linkage, so it agrees with the
earlier declarations only if they gave it internal linkage. -/
def FunSig.linkageOk (old : FunSig) (static : Bool) : Bool := !static || old.internal

/-- A redeclaration of the function (definition, default arguments, the events of its declarations): its
other properties, its linkage among them, are the first declaration's ([dcl.stc]/6, its note). -/
def FunSig.redeclared (old : FunSig) (defined : Bool) (defaults : List (Option TExpr)) (ids : List Nat) : FunSig :=
  { old with defined := defined, defaults := defaults, ids := ids }

/-- What a function's body declares that has a name relative to the function (<local-name>, Itanium C++
ABI 5.1.7; [class.local]/1, [stmt.dcl]/3): a class or an enumeration whose declaration inhabits one of
its block scopes, or a block variable with static storage duration, by the event of its declaration. -/
inductive LocalWhat where
  | cls (c : ClassId)
  | enm (e : EnumId)
  | var (ev : Nat)
  deriving DecidableEq, Repr


/-- The type of a root's object, if constant evaluation knows it (`Consts`): a string literal object is an array of
its code units ([lex.string]/9). -/
def Consts.rootTy (consts : Consts) : CRoot → Option Ty
  | .obj o _ => match consts.vals.lookup o with
    | some (ty, _) => some ty
    | none => consts.types.lookup o
  | .str b us _ => some (.array true (.basic b) us.length)
  | .typeInfo _ => none
  | .temp ty _ => some ty

/-- The zero of a scalar's type, the value of a scalar of a constant object that no write reaches. -/
def CVal.zeroOf : Ty → CVal
  | .ptr .. | .ref .. => .ptr .null
  | .memPtr .. => .memPtr none
  | _ => .int 0

/-- S57 (MODEL.md 9.2's S57 [D]): the record of the active member of a union among a constant object's values, at the
union's own path (where no scalar is): the index of its active member, `-1` for none, as the machine's first cell of a
union holds it (`Eval.setActive`; `none` there). -/
def CVal.unionRec : Option Nat → CVal
  | some k => .int (Int.ofNat k)
  | none => .int (-1)

/-- S57: the active member a union's record names (`CVal.unionRec`). -/
def CVal.unionMember : CVal → Option Nat
  | .int j => if j < 0 then none else some j.toNat
  | _ => none

/-- S57: the active member of the union at `pre` of a constant object whose values are `inits`, the last write first: that
of the last entry at or below it, a record at its own path (`CVal.unionRec`: an initialization of the union, or of a member
of it, [class.union.general]/2, [basic.life]/2) or a write below it through the member; its first member if there is none,
as zero-initialization makes it ([dcl.init.general]/5; S41's rule, also before S57 the only one). -/
def unionActive (inits : List (List Nat × CVal)) (pre : List Nat) : Option Nat :=
  match inits.find? (fun (p, _) => pre.isPrefixOf p) with
  | some (p, v) => if p.length ≤ pre.length then v.unionMember else p[pre.length]?
  | none => some 0

/-- S57: the records of the unions an initialization of the subobject at `p` of an object of type `ty` goes through, each
the member it initializes active, as the machine's initialization of a subobject begins the lifetime of each such member
([basic.life]/2, [dcl.init.aggr]/6; `Eval.initSub`'s `setActive`), in particular of a member without scalars, which no
write reaches. -/
def unionMarks (L : Layouts) (ty : Ty) (p : List Nat) : List (List Nat × CVal) :=
  (L.unionSteps ty [] p).map fun (pre, k) => (pre, CVal.unionRec (some k))

/-- S57: the record of the union at `p` of an object of type `ty` that a zero-initialization of it gives, its first member
active ([dcl.init.general]/5), none for a union without members; nothing if `p` is not a union. -/
def zeroMark (L : Layouts) (ty : Ty) (p : List Nat) : List (List Nat × CVal) :=
  match L.typeAt ty p with
  | .classT id => match L.cls? id with
    | some c => if c.isUnion then [(p, CVal.unionRec (if c.members.isEmpty then none else some 0))] else []
    | none => []
  | _ => []


/-- What the constant mode of the abstract machine needs to evaluate an expression at a point of semantic analysis
(S52, DESIGN.md component 7, MODEL.md 9.2): the program's snapshot there (the definitions that have ended,
`Env.bodies` and `Env.methods`, the layouts and tables; its open orders still `unset`, which the constant mode
evaluates in lexical order, [intro.execution]/16), what constant evaluation knows of the objects whose lifetime did not
begin within the evaluation (`Consts`), what an invocation of each function meets (`Env.callWhy`), which variables are
not usable in constant expressions (`Env.notUsable`), and the policy's limits ([implimits]). Its type does not mention
`Env`: the machine imports this module, so the evaluation is reached through `Env.constHook`, set by `Translate.lean`. -/
structure ConstQuery where
  target : Target
  prog : Program
  consts : Consts
  callWhy : Lookup.FunId → Bool → NotConstant
  notUsable : VarId → Bool
  depth : Nat
  steps : Nat

/-- A local entity: the function whose body declares it, by its `FunId`, its name (empty for an unnamed
class), and what it is. -/
structure LocalEnt where
  fn : Lookup.FunId
  name : String
  what : LocalWhat
  /-- An unnamed class or enumeration with a typedef name for linkage purposes ([dcl.typedef]/4), `name`. -/
  linked : Bool := false
  deriving Repr

structure Env where
  target : Target := {}
  dialect : Dialect := Dialect.standard
  /-- The policy (DESIGN.md, component 1), for the choices semantic analysis records in the tree. -/
  policy : Policy := {}
  /-- The member functions declared `noexcept` (`MethodDef.noexcept`: only in the implementation's
  headers), whose exception specification is non-throwing ([except.spec]/1, /2). -/
  nothrowFns : List Lookup.FunId := []
  /-- The classes defined in the implementation's headers (`ClassDef.impl`, component 12): their member
  functions are the library's (`Env.implFun`). -/
  implClasses : List ClassId := []
  /-- The entities the declarations of the log declare, by the IDs of their events, latest first:
  a name is bound to the declarations its lookup found (`Ref`, MODEL.md 14). -/
  decls : List (Nat × VarInfo) := []
  /-- The records of the member functions of the classes being defined, other than constructors,
  destructors and assignment operators, by the events that declare them, latest first: each bound
  at its point of declaration ([basic.scope.pdecl]/1), so a call in the member-specification of its
  class has its candidates before the class is complete (`Env.candidates`, MODEL.md 14). -/
  recs : List (Nat × MethodInfo) := []
  /-- The event log at the end of the top-level declaration being analyzed, and the point in it
  analysis has reached (MODEL.md 2.1), at which completeness is asked (`Lookup.isComplete`). -/
  log : Lookup.Log := []
  point : Nat := 0
  /-- The parser's tables of classes and enumerations at the end of the top-level declaration being
  analyzed (MODEL.md 3): the keys, so the target scopes, of the classes and enumerations. -/
  classKeys : Lookup.Classes := #[]
  enumKeys : Lookup.Enums := #[]
  /-- The parser's table of namespaces, keyed by their enclosing namespace's scope ([namespace.def.general]/2,
  [namespace.unnamed]/1). -/
  nsKeys : Lookup.Namespaces := #[]
  /-- The scope of the innermost namespace enclosing what is being analyzed: the namespace a
  declaration of namespace scope inhabits, or the target namespace of the function or of the class
  of the member function whose body it is ([basic.scope.namespace]/1). -/
  nsHere : Lookup.ScopeId := ⟨0⟩
  /-- The block nesting: one more in each block scope. -/
  depth : Nat := 0
  funs : List (String × FunSig) := []
  /-- The table of variables (MODEL.md 3): the variables declared so far, by their keys. -/
  vars : Lookup.Vars := #[]
  /-- The number of temporaries named so far, whose lifetime a reference extends: the next one's ID. -/
  nextTemp : Nat := 0
  /-- S54: the number of evaluations of string-literals whose string literal objects values kept in `consts` point into
  (`CRoot.str`, `Env.identify`): the next one's identity. -/
  nextStr : Nat := 0
  /-- Whether `extendRoots` marks a const object among the temporaries it extends in the tree (`TExpr.constObj` around
  its `TExpr.extend`) instead of leaving it to `Env.addExtended`: set for the owners whose initialization is part of
  an expression (a by-value parameter, the exception object; `ownedExtends`, S45), whose analysis returns no `Env`
  to record it in. -/
  extendsInTree : Bool := false
  retTy : Ty := .basic .void
  loops : Nat := 0
  /-- The depth of a block scope whose declarations must not conflict with those of its parent
  scope: the substatement of a `for` statement ([basic.scope.block]/2). -/
  guarded : Option Nat := none
  /-- What the message of a conflict with a declaration of that parent scope calls it: the init-statement's of a `for`
  statement, or (S79) the init-statement's or the condition's of a statement with a condition-declaration or of a selection
  statement with an init-statement. -/
  guardMsg : String := "of the init-statement"
  /-- Enclosing loops and switches, for `break`. -/
  breakable : Nat := 0
  /-- The promoted type of the innermost enclosing switch condition. -/
  switchTy : Option Basic := none
  /-- Initialized declarations in scope since the innermost switch began ([stmt.dcl]/2). -/
  initSinceSwitch : Nat := 0
  /-- What constant evaluation knows of the objects declared so far (`Consts`): the values of those usable in
  constant expressions it represents, and the types of the others. -/
  consts : Consts := {}
  /-- The potentially-constant variables declared so far with their initializers ([expr.const.init]/6:
  constexpr, or of non-volatile const-qualified integral or enumeration type), each with whether it may be
  constant-initialized (/5): false when a rule of [expr.const.core]/2 makes its initialization not a constant
  expression (`whyNot`). A variable not here is not usable in constant expressions (/7). -/
  potential : List (VarId × Bool) := []
  /-- The constexpr variables whose values the subset's constant evaluation does not represent (pointers,
  references, objects with such parts): usable in constant expressions in the draft, so an expression that
  reads one where a constant expression is needed is not in the reference yet (`Env.constImpl`). -/
  unread : List VarId := []
  /-- The constexpr variables, each constant-initialized ([dcl.constexpr]/6), so constant initialization
  ([basic.start.static]/2) for those with static storage duration (`Env.classify`). -/
  cxVars : List VarId := []
  /-- A variable whose array bound is not yet known, inside its own initializer. -/
  incomplete : Option VarId := none
  enums : List EnumInfo := []
  /-- The scoped enumeration type of the innermost switch condition, if it has one. -/
  switchEnum : Option EnumId := none
  /-- Complete classes, kept when their scope ends so that the program's layouts know them. -/
  classes : List ClassInfo := []
  /-- An unevaluated operand is being elaborated ([expr.context]/1). -/
  unevaluated : Bool := false
  /-- In a member function body: the class and whether `this` points to const
  ([expr.prim.this]/4); the class is the current class (/2). -/
  this? : Option (ClassId × Bool) := none
  /-- The classes whose private and protected members can be named here: the class of a
  member function, and of the member function a local class is in ([class.access.general]/2). -/
  access : List ClassId := []
  /-- Function nesting: 0 at namespace scope, one more in each function body. -/
  level : Nat := 0
  /-- S91: the number of try-blocks whose compound-statements enclose the point ([expr.prim.id.unqual]/15: a variable
  declared at a smaller number has the block scope of a try-block between it and a throw-expression here). -/
  tryLevel : Nat := 0
  /-- The function whose body is being analyzed, by its `FunId` (MODEL.md 3): the innermost one, a
  member function of a local class's body included. -/
  fnHere : Option Lookup.FunId := none
  /-- While a member class of an unnamed class with a typedef name for linkage purposes is analyzed, that
  name and the line of its declarator: [dcl.typedef]/5 applies to every member class, recursively. -/
  linkedBy : Option (String × Nat) := none
  /-- The local entities analyzed so far, in the order of their declarations (`LocalEnt`): for the
  <local-name> of the names of the `type_info` objects (`Env.mangleCtx`). -/
  locals : List LocalEnt := []
  /-- The member functions defined so far, and their bodies. -/
  methods : List TFun := []
  /-- The complete objects declared so far that are const objects (`Program.constObjs`). -/
  constObjs : List Obj := []
  /-- S77: the variables declared so far with an alignment their alignment-specifiers give (`Program.objAligns`). -/
  objAligns : List (Obj × Nat) := []
  /-- S77: the declarations `class-key attribute-specifier-seq identifier ;` met so far of classes not defined then, each with
  the alignment its alignment-specifiers give (never none: a declaration whose specifiers all have the value 0 counts as one without
  them, [I]) and its line, for [dcl.align]/6 at the
  definition. -/
  fwdAligns : List (ClassId × Option Nat × Nat) := []
  /-- The table of functions (`Entities.lean`): the functions declared so far, by their keys. -/
  fns : Lookup.Funs := #[]
  /-- The static data members a class definition defines in its member-specification, with their
  initializations, for the translation unit's list of variables ([class.static.data]/3). -/
  staticGlobals : List TGlobal := []
  /-- The member functions defined so far ([basic.def.odr]/2), and the static data members, by
  their variables. -/
  defined : List Lookup.FunId := []
  staticsDefined : List VarId := []
  line : Nat := 0
  /-- The object being initialized is the base class subobject of class `B` of an object of class
  `D`, by a constructor of `D`: `(B, D)`. [I] For [class.protected]/1 a constructor of `B` called
  there has an object expression of class `D`; any other constructor call one of the class it
  constructs. -/
  subobject : Option (ClassId × ClassId) := none
  /-- Forming an implicit conversion sequence by trying an initialization: narrowing does not
  affect the sequence, it makes the selected initialization ill-formed ([over.ics.list]/8, /10,
  examples; [dcl.init.list]/3.7). -/
  noNarrowing : Bool := false
  /-- A default argument is being elaborated, where a parameter is named only in an unevaluated
  operand ([dcl.fct.default]/9). -/
  inDefaultArg : Bool := false
  /-- In the compound-statement of a try block or of a handler of a statement of a switch statement
  outside it: a control-flow-limited statement ([except.pre]/3, [stmt.label]/3). -/
  limited : Bool := false
  /-- The definitions of the functions that are not members that have ended so far, the latest first, for the
  program's snapshot of the constant mode (`ConstQuery`, S52; member functions are `methods`). -/
  bodies : List TFun := []
  /-- The machine's constant mode (S52, DESIGN.md component 7): the value of a core constant expression whose
  evaluation invokes a defined constexpr function, as an evaluation in the abstract machine finds it, or the first rule
  of [expr.const.core]/2 that evaluation meets. Set by `translateWithLog` (`Eval.constEvalCall`); without it, every
  such evaluation is not in the reference yet, as before S52. -/
  constHook : ConstQuery → TExpr → Except NotConstant CVal := fun _ _ => .error .constexprCall
  /-- S55: the machine's constant mode on the initialization of an object of class type: the values of the scalars of the
  subobject at the path, of class type, of an object of the type (its constituent values, by their paths from the
  subobject), after the class prvalue initializes it as its result object, the object of the variable or temporary
  given if any (DESIGN.md component 7's S55 [D]). Set by `translateWithLog` (`Eval.constEvalObj`); without it, not in the
  reference yet, as before S55. S85: with the padding states the initialization gave the subobject's bytes, by their offsets
  from it (`Eval.foldedPads`: the bytes it changed; `none` where the machine does not know them; MODEL.md 9.2's S85 [D]). -/
  constObjHook : ConstQuery → Option (Obj × Bool) → Ty → List Nat → TExpr →
      Except NotConstant (List (List Nat × CVal) × Option (List (Nat × Nat × Repr.Pad))) :=
    fun _ _ _ _ _ => .error .constexprCall
  /-- S55: the machine's constant mode on the hypothetical expression of [expr.const.defns]/3 whose only effect is to
  destroy the object (with static storage duration if so) of the type, whose values `Consts.vals` has, its lifetime
  considered to start within the evaluation. Set by `translateWithLog` (`Eval.constEvalDestroy`); without it, not in the
  reference yet, as before S55. -/
  constDtorHook : ConstQuery → Obj → Bool → Ty → Except NotConstant Unit := fun _ _ _ _ => .error .constexprCall
  /-- S55: the objects with static storage duration that have constant destruction ([expr.const.defns]/3) and whose
  destruction invokes a user-provided constexpr destructor: the constexpr variables and the temporaries constexpr
  references are bound to, whose constant destruction [dcl.constexpr]/6 requires and analysis evaluated
  (`Env.constexprVar`), destroyed at termination after every other object with static storage duration
  ([basic.start.term]/3; `Program.constDestruction`). -/
  constDestruction : List Obj := []

/-- Whether scope `s` is a namespace scope, the global scope included, by the event that opened it. -/
def Env.isNsScope (env : Env) (s : Lookup.ScopeId) : Bool :=
  match env.log.lookup ⟨s.val⟩ with
  | some (.scope .ns _) | some (.scope (.namedNs _) _) => true
  | _ => false

/-- The scope of the innermost enclosing namespace of class `c` ([basic.lookup.argdep]/4): the
namespace scope its key names, through the classes it is a member of; for a class of a block scope
or an unnamed class, the namespace analysis was in when it defined the class (`ClassInfo.nsScope`),
or else the one it is in. -/
def Env.classNs (env : Env) : Nat → ClassId → Lookup.ScopeId
  | 0, _ => env.nsHere
  | fuel + 1, c =>
    let recorded := ((env.classes.find? (·.id == c)).map (·.nsScope)).getD env.nsHere
    match env.classKeys.get? c with
    | some (.member o _) => env.classNs fuel o
    | some (.named s _) => if env.isNsScope s then s else recorded
    | _ => recorded

/-- The same for enumeration `e`, by its key. -/
def Env.enumNs (env : Env) (e : EnumId) : Lookup.ScopeId :=
  let recorded := ((env.enums.find? (·.id == e)).map (·.nsScope)).getD env.nsHere
  match env.enumKeys.get? e with
  | some (.member o _) => env.classNs 1000 o
  | some (.named s _) => if env.isNsScope s then s else recorded
  | _ => recorded

/-- The function a declaration with key `k` declares ([basic.link]/8, `Funs.declare`). -/
def Env.declareFun (env : Env) (k : Lookup.Fun) : Env × Lookup.FunId :=
  let (t, f) := env.fns.declare k
  ({ env with fns := t }, f)

/-- The variable a declaration with key `k` declares ([basic.link]/8, `Vars.declare`). -/
def Env.declareVar (env : Env) (k : VarKey) : Env × VarId :=
  let (t, v) := env.vars.declare k
  ({ env with vars := t }, v)

/-- A new temporary for a reference to bind, whose lifetime the reference extends ([class.temporary]/6). -/
def Env.newTemp (env : Env) : Env × TempId := ({ env with nextTemp := env.nextTemp + 1 }, ⟨env.nextTemp⟩)

/-- The name of function `f` in a diagnostic: its name, a constructor's class's, or `~` and the
class's for the destructor. -/
def Env.funName (env : Env) (f : Lookup.FunId) : String :=
  let clsName (k : ClassId) : String := ((env.classes.find? (·.id == k)).map (·.name)).getD ""
  match env.fns.get? f with
  | some (.free n ..) | some (.method _ n ..) => n
  | some (.ctor k _) => clsName k
  | some (.dtor k) => "~" ++ clsName k
  | none => ""

/-- Whether `f` is a function of the implementation's library: a member function, implicitly declared or
not, of a class its headers define (`Env.implClasses`, component 12). -/
def Env.implFun (env : Env) (f : Lookup.FunId) : Bool :=
  match (env.fns.get? f).bind Lookup.Fun.cls? with
  | some c => env.implClasses.contains c
  | none => false

/-- Binds the declaration with event `id` to the entity `v`. -/
def Env.bind (env : Env) (id : Option Nat) (v : VarInfo) : Env :=
  match id with
  | some i => { env with decls := (i, v) :: env.decls }
  | none => env

def Env.bindAll (env : Env) (ids : List Nat) (v : VarInfo) : Env := ids.foldl (fun env i => env.bind (some i) v) env

/-- [class.union.anon]/1: the members of the anonymous union `u` named as variables, each bound by the
event that declares its name (`ids`, in the order of the members) to the anonymous union variable `id`,
with static storage duration if `global`. -/
def Env.bindAnon (env : Env) (u : ClassInfo) (ids : List Nat) (id : VarId) (global : Bool) : Env :=
  (u.members.zipIdx.zip ids).foldl (fun env ((um, j), i) =>
    env.bind (some i) { var := some id, const := um.const, ty := um.ty, global := global, level := env.level, tryLevel := env.tryLevel,
                        bit := um.width, anonOf := some (u.id, j) }) env

/-- The entity of the declaration with event `i`, if it declares one semantic analysis binds names
to: a variable, a parameter, an enumerator, an enumeration's name, or a member that is not a type. -/
def Env.entity (env : Env) (i : Nat) : Option VarInfo := env.decls.lookup i

/-- What a declaration of a name that declares neither a type nor a namespace denotes, as far as
[basic.scope.scope]/6 compares the declarations of one name: a variable (a parameter included), a
function with its parameter-type-list, or an enumerator of an enumeration, which the name and the
enumeration identify ([dcl.enum]/2: the enumerators of one enumeration have distinct names). -/
inductive Denot where
  | var (v : Option VarId)
  | fn (f : Lookup.FunId) (params : List Ty)
  | enumr (ty : Ty)
  /-- A member function, which only a member using-declarator names beside the class's members. -/
  | mfn

/-- What the declaration with event `i` denotes, if it is a variable, a function that is not a member or
an enumerator. -/
def Env.denot (env : Env) (i : Nat) : Option Denot :=
  match env.entity i with
  | some v => if v.isType then none else if v.method then some .mfn else match v.enumerator with
    | some _ => some (.enumr v.ty)
    | none => some (.var v.var)
  | none => (env.funs.find? fun (_, s) => s.ids.contains i).map fun (_, s) => .fn s.fn s.params

/-- [basic.scope.scope]/6: whether two declarations of one name potentially conflict: they correspond
(/4: two functions only when they have the same parameter-type-list) and denote different entities. -/
def Denot.conflicts : Denot → Denot → Bool
  | .fn f p, .fn g q => p == q && f != g
  -- a base member function a member using-declarator of `C` names and a member function of `C` do not
  -- correspond: both non-static, their object parameters are references to different classes (/3);
  -- otherwise, with the same parameter-type-list, the base one corresponds to `C`'s as a member of `C`
  -- and the using-declarator does not name it ([namespace.udecl]/11); two such base member functions
  -- are both functions ([namespace.udecl]/10)
  | .mfn, .mfn => false
  | .var x, .var y => x != y || x.isNone || y.isNone
  | .enumr t, .enumr u => t != u
  | _, _ => true

def Denot.isFn : Denot → Bool
  | .fn .. | .mfn => true
  | _ => false

/-- Whether two declarations denote one entity: one variable or one enumerator. -/
def Denot.same : Denot → Denot → Bool
  | .var (some x), .var (some y) => x == y
  | .enumr t, .enumr u => t == u
  | _, _ => false

/-- Whether the declarations of events `ds` all denote one variable or one enumerator
([basic.lookup.general]/1: then they are not ambiguous), as when a using-declarator names a declaration
that another search finds too. -/
def Env.oneEntity (env : Env) (ds : List Nat) : Bool :=
  match ds.map env.denot with
  | some a :: rest => rest.all fun d => match d with
    | some b => a.same b
    | none => false
  | _ => false

/-- Whether a declaration that denotes `d` potentially conflicts with one a using-declaration of its scope
names, of the events `via` ([namespace.udecl]/10: each is reachable from the other). -/
def Env.usingConflicts (env : Env) (via : List Nat) (d : Denot) : Bool :=
  via.any fun i => (env.denot i).any (·.conflicts d)

/-- The entity a name denotes: that of the declaration its lookup found ([basic.lookup]), the first
of the lookup set that declares one, as named in the naming class of a member found in the scope
of a class ([class.access.base]/5). -/
def Env.bound (env : Env) (r : Ref) : Option VarInfo :=
  (r.decls.findSome? env.entity).map fun v =>
    match r.naming, v.owner with
    | some n, some o => if n != o then { v with via := some (n, o) } else v
    -- an enumerator that is no class member, found in the scope of class `n` through a member
    -- using-declarator: access control is applied to the using-declarator ([class.access.general]/4,
    -- [namespace.udecl]/16), as which the homes see it (before S35 it was not applied)
    | some n, none => if r.homes.any (!·.2.isEmpty) then { v with via := some (n, n) } else v
    | _, _ => v

/-- The namespace whose scope is `s`, none for the global scope, by the event that opened it. -/
def Env.nsOfScope (env : Env) (s : Lookup.ScopeId) : Option Lookup.NsId :=
  match env.log.lookup ⟨s.val⟩ with
  | some (.scope (.namedNs n) _) => some n
  | _ => none

/-- The scope a declaration's event binds its name in. -/
def Env.declScopeOf (env : Env) (i : Nat) : Option Lookup.ScopeId :=
  match env.log.lookup ⟨i⟩ with
  | some (.decl sc _ _) => some sc
  | _ => none

/-- Whether the declaration of event `i` is an enumerator ([dcl.enum]/2): its entity says so, or, before analysis
has bound it, its event is a declaration in an enumeration scope ([basic.scope.enum]/1). The second is an
enumerator of a member enumeration of the class being defined, which a using-declarator of that class names
through its enumeration (`using E::a;`, `using enum E;`) and which analysis binds only when it reaches the
enumeration among the members; before S35 [namespace.udecl]/3's check called it not an enumerator. -/
def Env.namesEnumerator (env : Env) (i : Nat) : Bool :=
  ((env.entity i).bind (·.enumerator)).isSome ||
    (match env.declScopeOf i with
     | some s => match env.log.lookup ⟨s.val⟩ with
       | some (.scope .enm _) => true
       | _ => false
     | none => false)

/-- Whether namespace `ns` has internal linkage ([basic.link]/4): it is an unnamed namespace or one
declared, directly or indirectly, within one; the global namespace (none) does not. -/
def Env.internalNs (env : Env) : Nat → Option Lookup.NsId → Bool
  | 0, _ => false
  | _ + 1, none => false
  | fuel + 1, some ns => match env.nsKeys.get? ns with
    | some (.unnamed _) => true
    | some (.named p _) => env.internalNs fuel (env.nsOfScope p)
    | none => false

/-- The scopes of the inline namespaces of the namespace whose scope is `s`, by the directives of
inline namespaces inserted there ([namespace.def.general]/6, /7). -/
def Env.inlinesOf (env : Env) (s : Lookup.ScopeId) : List Lookup.ScopeId :=
  (Lookup.answer env.log (.directives s)).filterMap fun e => match e.2 with
    | .usingDirective _ _ t _ true => some t
    | _ => none

/-- For the scope of an inline namespace, the scope of the namespace enclosing it, where its first
definition inserted the directive that records it inline ([namespace.def.general]/4, /6). -/
def Env.inlineParent (env : Env) (s : Lookup.ScopeId) : Option Lookup.ScopeId :=
  match (env.nsOfScope s).bind env.nsKeys.get? with
  | some (.named p _) | some (.unnamed p) => if (env.inlinesOf p).contains s then some p else none
  | none => none

/-- [basic.lookup.general]/1 for the declarations neither of types nor of namespaces that a lookup found
by several searches (`Lookup.unite`), which only semantic analysis can tell apart: unless they all
denote functions (an overload set) or are one declaration found more than once, they are ambiguous.
Two declarations of which one declares a variable, an enumerator or a parameter (`Env.entity`) are not
of one entity: the subset declares each of those once. Not for a member found in a class scope. -/
def Env.ambiguousRef (env : Env) (r : Ref) : Bool :=
  r.naming.isNone && r.decls.length > 1 && (r.decls.any fun i => (env.entity i).isSome) && !env.oneEntity r.decls

/-- The message for it. -/
def ambiguousRefMessage (n : String) : String :=
  s!"'{n}' is ambiguous: lookup finds declarations of it that do not denote one entity and are not all of functions ([basic.lookup.general]/1)"

/-- What argument-dependent lookup reads of the program's classes and enumerations at the point
analysis has reached ([basic.lookup.argdep]/3, /4; `Adl.Tables`): the class each is a member of, as
the log declares it, the direct base classes of a complete class, and the namespaces enclosing
them. -/
def Env.adlTables (env : Env) : Adl.Tables :=
  { outer := fun c => (Lookup.clsAt env.log env.point c).bind (·.outer) <|> (env.classes.find? (·.id == c)).bind (·.outer)
    enumOuter := fun e => match env.enumKeys.get? e with
      | some (.member o _) => some o
      | _ => none
    bases := fun c => ((env.classes.find? (·.id == c)).map fun ci => ci.bases.map (·.1)).getD []
    classNs := env.classNs 1000
    enumNs := env.enumNs
    inlineParent := env.inlineParent
    inlines := env.inlinesOf }

/-- Whether the declaration of event `i` binds a name in a scope that is not a namespace scope: for a
function, a declaration at block scope ([basic.lookup.argdep]/1, [dcl.meaning.general]/3). -/
def Env.inBlockScope (env : Env) (i : Nat) : Bool :=
  match env.log.lookup ⟨i⟩ with
  | some (.decl sc _ _) => !env.isNsScope sc
  | _ => false

/-- [over.call.func]/3: the candidates of a call of a function that is not a member: the functions
of which `decls`, the declarations the lookups found, declare one ([basic.lookup.argdep]/1). -/
def callCandidates (funs : List (String × FunSig)) (decls : List Nat) : List FunSig :=
  (funs.filter fun (_, s) => s.ids.any decls.contains).map (·.2)

/-- Whether the lookup found a function that is not a member. -/
def Env.foundFunction (env : Env) (r : Ref) : Bool := env.funs.any fun (_, s) => s.ids.any r.decls.contains

inductive Cat where
  | lvalue | xvalue | prvalue
  deriving BEq

/-- A typed expression with its type and value category. `const` is the qualification of
an lvalue; `zeroLit` marks an integer literal with value zero ([conv.ptr]/1). -/
structure R where
  e : TExpr
  ty : Ty
  cat : Cat
  const : Bool := false
  zeroLit : Bool := false
  /-- A glvalue that is a bit-field of this width ([class.bit]), or the prvalue an
  lvalue-to-rvalue conversion read from one, a converted bit-field ([conv.prom]/1). -/
  bit : Option Nat := none
  /-- S92, [over.over]/1: an argument of a call that designates an overload set of at least two functions that are not members,
  `&` before it or not, by its name: resolved for each parameter type, the target, where an implicit conversion sequence is
  formed (`ovlSelect`) and where the argument is converted (`Env.resolveOvl`); `e` and `ty` are the first function's. -/
  ovl : Option (Bool × String × List FunSig) := none

def err {α : Type} (env : Env) (msg : String) : Except Err α := .error s!"line {env.line}: {msg}"

/-- S89, [dcl.fct.def.delete]/2's recommended practice ("The resulting diagnostic message should include the text of the
unevaluated-string"): the message for a selected or potentially invoked deleted function, with that text after it. -/
def withReason (msg : String) : Option String → String
  | some t => s!"{msg}: {t}"
  | none => msg

/-- S91: why an implicitly declared copy constructor or copy assignment operator is deleted where the class declares a move
constructor or move assignment operator ([class.copy.ctor]/6, [class.copy.assign]/2), appended as a deleted function's text
(`withReason`). -/
def implicitCopyCtorDeleted : String :=
  "the implicitly declared copy constructor of a class that declares a move constructor or move assignment operator is defined as deleted ([class.copy.ctor]/6)"
def implicitCopyAssignDeleted : String :=
  "the implicitly declared copy assignment operator of a class that declares a move constructor or move assignment operator is defined as deleted ([class.copy.assign]/2)"

/-- [expr.prim.id.unqual]/15 (S54): the (possibly parenthesized) operand of a return statement that is an id-expression
designating an implicitly movable entity, "a variable with automatic storage duration that is either a non-volatile
object or an rvalue reference to a non-volatile object type" (a local or a parameter of the function, `TExpr.var` without
static storage duration, or since S90 such a variable of rvalue reference type, `rvLocal`, whose glvalue is the
`refGlv` of its cell; the subset has no volatile, no lambdas or coroutines, so every intervening scope is a block scope),
is move-eligible: an xvalue.
Before S54 an lvalue, a bug: `int& f() { int x = 1; return x; }` was accepted (a non-const lvalue reference does not bind
to an xvalue, [dcl.init.ref]/5), and so was `S f() { S s; return s; }` for a class whose copy constructor takes `S&`.
S91: a throw-expression's operand too, where no try-block's block scope intervenes (`Env.throwMovable`). -/
def moveEligible (e : Expr) (r : R) (rvLocal : Bool := false) : R :=
  match e, r.e with
  | .ident .., .var (.var _) false => if r.cat == .lvalue then { r with cat := .xvalue } else r
  | .ident .., .refGlv (.load _ (.var (.var _) false)) => if rvLocal && r.cat == .lvalue then { r with cat := .xvalue } else r
  | _, _ => r

/-- S91, [expr.prim.id.unqual]/15 for a throw-expression: whether the operand is an id-expression naming a variable
declared with no try-block's compound-statement between its declaration and the throw-expression (`VarInfo.tryLevel`,
`Env.tryLevel`: the scopes of the subset are block scopes, and a handler's is not a try-block's); `moveEligible` checks the
rest. Until S91 a throw-expression's operand was never move-eligible, a bug S54 found and left (`throw s;` copied). -/
def Env.throwMovable (env : Env) (e : Expr) : Bool :=
  match e with
  | .ident _ ref => (env.bound ref).any fun v => !v.global && v.tryLevel == env.tryLevel
  | _ => false

/-- S90: whether the expression is an id-expression naming a variable of rvalue reference type (`moveEligible`). -/
def Env.namesRvalueRef (env : Env) (e : Expr) : Bool :=
  match e with
  | .ident _ ref => (env.bound ref).any fun v => match v.ty with | .ref _ _ true => true | _ => false
  | _ => false


/-- S86: [dcl.fct.def.delete]/2: a call that selects a deleted function that is not a member is ill-formed (in an unevaluated operand
too, its note); one that selects another is not affected, whatever else the overload set holds. -/
def Env.selectedOk (env : Env) (sig : FunSig) (n : String) : Except Err Unit :=
  if sig.deleted then err env (withReason s!"the function '{n}' is deleted" sig.deleteText) else pure ()

/-- [basic.start.main]/3: whether `f` is the function `main`, the function of the global namespace of the name. -/
def Env.isMain (env : Env) (f : Lookup.FunId) : Bool :=
  match env.fns.get? f with
  | some (.free n _ _ none) => n == "main"
  | _ => false

/-- [basic.start.main]/3: "The function main shall not be named by an expression": a call of it too (S92; accepted before, a
bug since the first commit), in an unevaluated operand too. -/
def Env.notMain (env : Env) (f : Lookup.FunId) : Except Err Unit :=
  if env.isMain f then err env "the function main shall not be named by an expression ([basic.start.main]/3)" else pure ()

/-! ### Functions named other than to call them (S92): function lvalues, pointers to functions, [over.over] -/

/-- S92: whether a type is a function type ([dcl.fct]). -/
def isFnTy : Ty → Bool
  | .func .. => true
  | _ => false

/-- S92: the function type of a function that is not a member ([dcl.fct]/1): its return type, its parameter-type-list, and the
language linkage of the linkage-specification of its first declaration ([dcl.link]/1, /5: also where its name has none, the
`f4` of /5's example: `cLinkage || cSpec`). -/
def FunSig.fnTy (sig : FunSig) : Ty := .func sig.ret sig.params (sig.cLinkage || sig.cSpec)

/-- S92, [expr.prim.id.unqual]/3, [expr.prim.id.qual]: an id-expression designating the function `sig` (named `n`): an lvalue
of its function type, in the tree as the pointer to it (`TExpr.fnAddr`, MODEL.md 9.1's S92 [D]). Ill-formed where it is
deleted ([dcl.fct.def.delete]/2, S89's text) or `main` ([basic.start.main]/3); a function with a const-qualified return type
([dcl.fct]/1) stops. The function is odr-used where the expression is potentially evaluated ([basic.def.odr]/4, /8;
`TExpr.odrFns`). -/
def Env.fnDesignator (env : Env) (sig : FunSig) (n : String) : Except Err R := do
  env.selectedOk sig n
  env.notMain sig.fn
  if sig.retConst then err env "a function type with a const-qualified return type is not in the reference yet" else
  pure { e := .fnAddr sig.fn, ty := sig.fnTy, cat := .lvalue }

/-- S92, [expr.unary.op]/3: `&` of a function lvalue: a prvalue pointer to the function ("a pointer to function"), the same
pointer in the tree. -/
def addrOfFn (r : R) : R := { e := r.e, ty := .ptr false r.ty, cat := .prvalue }

/-- S92: the functions that are not members an id-expression designates, in the order of the table of functions (`[]` where it
designates a variable, an enumerator or a member, or nothing). -/
def Env.fnsNamed (env : Env) (r : Ref) : List FunSig :=
  if (env.bound r).isSome then [] else callCandidates env.funs r.decls

/-- S92, [over.over]/1: an expression designating an overload set of at least two functions that are not members, possibly
preceded by `&` (redundant parentheses ignored, its note: `(f)` is the name with `Ref.paren`): whether `&` precedes it, the name
and the functions. One function is a function lvalue's or its address's expression as any. -/
def Env.overloadSetOf (env : Env) : Expr → Option (Bool × String × List FunSig)
  | .ident n r => let fs := env.fnsNamed r; if fs.length ≥ 2 && !env.ambiguousRef r then some (false, n, fs) else none
  | .unary "&" (.ident n r) => let fs := env.fnsNamed r; if fs.length ≥ 2 && !env.ambiguousRef r then some (true, n, fs) else none
  | _ => none

/-- S93: the functions of `sigs`, each once by its `FunId`, in their order. -/
def ovlDistinct (sigs : List FunSig) : List FunSig :=
  sigs.foldl (fun acc s => if acc.any (·.fn == s.fn) then acc else acc ++ [s]) []

/-- S92, [over.over]/2, /4: the function type of a target type, a pointer to function or a reference to function type
(functions that are not members match those), if it is one. -/
def targetFnTy : Ty → Option Ty
  | .ptr _ f@(.func ..) | .ref _ f@(.func ..) _ => some f
  | _ => none

/-- S92, [over.over]/2, /5: the functions of `sigs` selected for the target type `target`: those whose type is its function
type (the subset has no function pointer conversion, [conv.fctptr], and no templates), each function once by its `FunId` (two
declarations of one function are one function, [basic.link]/8; S93: before, the first of two functions of the type was taken,
a bug of S92, `ovlDistinct`). -/
def ovlSelected (target : Ty) (sigs : List FunSig) : List FunSig :=
  ovlDistinct (sigs.filter fun sig => some sig.fnTy == targetFnTy target)

/-- S92, [over.over]: the overload set `sigs` named `n` (`&` before it if `amp`) resolved for the target type `target`: the one
function selected (/5: "there shall remain exactly one selected function"; two declarations of one function are one function,
[basic.link]/8), as a function lvalue or, after `&`, its address; ill-formed where none is selected, and (S93) where two or more
functions are, of one type found through using-declarations (`using A::f; using B::f;`; before, the first was taken, a bug of
S92). -/
def Env.overOver (env : Env) (target : Ty) (amp : Bool) (n : String) (sigs : List FunSig) : Except Err R :=
  match ovlSelected target sigs with
  | [sig] => do
    let r ← env.fnDesignator sig n
    pure (if amp then addrOfFn r else r)
  | [] => err env s!"no function of the overload set '{n}' has the function type of the target type {target.describe} ([over.over]/2, /5)"
  | _ => err env s!"more than one function of the overload set '{n}' has the function type of the target type {target.describe} ([over.over]/2, /5)"

/-- S92, [over.over]/2, /5: the message for an overload set of two or more functions with no target. -/
def overloadNoTarget (n : String) : String :=
  s!"the overload set '{n}' is named with no target type, and more than one function is selected ([over.over]/2, /5)"

/-- S92: the argument `r` that designates an overload set (`R.ovl`) resolved for the parameter type `pt`, as an implicit
conversion sequence considers it ([over.best.ics.general]/1, [over.over]/1's "a parameter of a function"; docs/UNCLEAR.md's
[over.over]/1 entry): the function selected as the argument, with no check of its deletedness (diagnosed if the candidate is
selected, [over.best.ics.general]/2); none where no function or (S93) more than one is selected, which makes the candidate not
viable. An argument that designates no overload set is itself. -/
def ovlSelect (pt : Ty) (r : R) : Option R :=
  match r.ovl with
  | none => some r
  | some (amp, _, sigs) =>
    match ovlSelected pt sigs with
    | [sig] =>
      let f : R := { e := .fnAddr sig.fn, ty := sig.fnTy, cat := .lvalue }
      some (if amp then addrOfFn f else f)
    | _ => none

/-- S92: the argument `r` resolved for the parameter type `pt` where it is converted: the overload set's function selected
(`Env.overOver`, its checks included); any other argument itself. -/
def Env.resolveOvl (env : Env) (pt : Ty) (r : R) : Except Err R :=
  match r.ovl with
  | none => pure r
  | some (amp, n, sigs) => env.overOver pt amp n sigs

/-- [expr.type]/2: the const of a prvalue whose type is initially `const t` (`c`): kept for a class type,
dropped for the other types (non-class, non-array; the subset has no prvalue of array type). -/
def prvalueConst (c : Bool) (t : Ty) : Bool :=
  match t with
  | .classT _ => c
  | _ => false

/-- S92, [expr.type]/1: the glvalue a reference to `t` holding the pointer `p` designates: its referent, and for a reference to
function the function lvalue, in the tree as the pointer itself (MODEL.md 9.1's S92 [D]). -/
def refDesig (t : Ty) (p : TExpr) : TExpr :=
  match t with
  | .func .. => p
  | _ => .refGlv p

/-- [expr.call]/15, [expr.type]/2: the result of a call `call` of a function whose return type is `ret`,
`rc` its top-level const: an lvalue if `ret` is an lvalue reference type, an xvalue if it is an rvalue reference type
(to an object type, the subset having no function types there; S90), otherwise a prvalue, of type
`const ret` for a class type (a prvalue of class type keeps its cv-qualification) and of type `ret`
otherwise (the cv-qualification of a prvalue of non-class, non-array type is dropped). -/
def callResult (ret : Ty) (rc : Bool) (call : TExpr) : R :=
  match ret with
  -- S92, [expr.call]/15: a call returning a reference to function, lvalue or rvalue, is an lvalue of the function type, in the
  -- tree as the pointer the reference holds (MODEL.md 9.1's S92 [D])
  | .ref _ t@(.func ..) _ => { e := call, ty := t, cat := .lvalue }
  | .ref c t rv => { e := .refGlv call, ty := t, cat := if rv then .xvalue else .lvalue, const := c }
  | .classT _ => { e := call, ty := ret, cat := .prvalue, const := rc }
  | t => { e := call, ty := t, cat := .prvalue }

/-- [class.dtor]/9, /13: whether the destructor of the class, complete with `info`, invokes a function that is not
constexpr: it is user-provided (the subset has no constexpr destructor that is not defaulted), or it destroys a direct
base class subobject or a non-variant non-static data member (an array's elements too) of a class whose destruction
does (`Consts.userDtors`, S48). -/
def Env.dtorInvokesUser (env : Env) (info : ClassInfo) : Bool :=
  let rec bad : Ty → Bool
    | .array _ e _ => bad e
    | .classT id => env.consts.userDtors.contains id
    | _ => false
  (info.userDtor && !info.dtorConstexpr) || info.bases.any (fun (b, _) => env.consts.userDtors.contains b) ||
    (!info.isUnion && info.members.any fun m => !m.anon && bad m.ty)

/-- [class.dtor]/9, /13: the user-provided constexpr destructors the destruction of an object of the class, complete with
`info`, invokes: its own, if declared `constexpr`, and those of its direct base class subobjects and non-variant
non-static data members (an array's elements too), by `Consts.cxDtors` (S51). -/
def Env.dtorConstexprFns (env : Env) (info : ClassInfo) : List Lookup.FunId :=
  let rec of : Ty → List Lookup.FunId
    | .array _ e _ => of e
    | .classT id => ((env.consts.cxDtors.lookup id)).getD []
    | _ => []
  (if info.userDtor && info.dtorConstexpr then [info.dtor] else []) ++
    info.bases.flatMap (fun (b, _) => of (.classT b)) ++
    (if info.isUnion then [] else info.members.flatMap fun m => if m.anon then [] else of m.ty)

/-- Whether `e` calls a function of the implementation's library (`Env.implFun`), which the draft makes
constexpr ([exception], [bad.cast], [bad.typeid]) and the subset does not (component 12). -/
def Env.callsImpl (env : Env) (e : TExpr) : Bool :=
  -- [type.info]: `type_info::operator==`, whose constant evaluation is the reference's (`typeInfoSame`; S50)
  (e.callees 100000).any fun f => env.implFun f && env.consts.typeInfoEq != some f

/-- Where the subset finds that `e` is not a constant expression ([expr.const]): if it calls a function
of the implementation's library, the draft could find that it is one, and its constant evaluation is not
in the reference yet; otherwise nothing. -/
def Env.constImpl (env : Env) (e : TExpr) : Except Err Unit :=
  if env.callsImpl e then
    err env "the constant evaluation of a function of the implementation's library, constexpr in the draft ([exception], [bad.cast], [bad.typeid]), is not in the reference yet"
  -- a constexpr variable is usable in constant expressions ([expr.const.init]/7) whatever its type
  else if (e.varsRead 100000).any env.unread.contains then
    err env "the constant evaluation of a constexpr variable whose value the subset's constant evaluation does not represent (MODEL.md 9.2) is not in the reference yet"
  else pure ()

/-- A using-declarator at namespace or block scope ([namespace.udecl]), whose declarations the parser
bound its name to: what only semantic analysis can tell of them. /7: through a class, it names only
enumerators; [basic.lookup.general]/1: the declarations found are an overload set or one entity; /10: a
declaration it names that is neither of a type nor of a namespace potentially conflicts neither with a
declaration of the scope it inhabits (not a parameter, which it does not correspond to,
[basic.scope.scope]/4, [basic.scope.block]/2; MODEL.md 14 [I]) nor, unless both are functions, with one
an earlier using-declaration of the scope names (the parser compares the others by their kinds). It
introduces no entity (MODEL.md 3): the declarations it names keep theirs. -/
def Env.usingDecl (env : Env) (u : UsingDecl) : Except Err Env := do
  if u.member.isSome && u.named.any (fun i => match env.entity i with
      | some v => v.enumerator.isNone
      | none => true) then
    return ← err env (Lookup.usingMemberMessage u.name)
  if env.ambiguousRef u.found then return ← err env (ambiguousRefMessage u.name)
  let direct := if u.prior.parent then [] else u.prior.decls
  let named := u.named.filterMap env.denot
  if named.any fun a => direct.any fun j => (env.denot j).any a.conflicts then
    return ← err env (Lookup.usingNamesConflictMessage u.name)
  let earlier := u.prior.via.filter (!u.named.contains ·)
  if named.any fun a => earlier.any fun j => (env.denot j).any fun b => a.conflicts b && !(a.isFn && b.isFn) then
    return ← err env (Lookup.usingPairConflictMessage u.name)
  pure env

/-- The temporary a prvalue of type `t` with the value or initialization `e` materializes ([conv.rval]), a
const object if the prvalue's type is const-qualified (`c`: a class prvalue of type `const T`, [expr.type]/2, or
one a reference to const binds, [dcl.init.ref]/5; `TExpr.constObj`). -/
def tempOf (c : Bool) (t : Ty) (e : TExpr) : TExpr := if c then .constObj (.temp t e) else .temp t e

/-- S72: whether `t` is an unsigned ordinary character type ([basic.indet]/2; [basic.fundamental]/7 defines the ordinary
character types, not which are unsigned): `unsigned char`, and `char` where its underlying type is `unsigned char`
(`Target.charSigned` false; MODEL.md 9.1 [I], docs/UNCLEAR.md). `std::byte`, which /2 names beside them, is outside the
subset. -/
def ucharLike (tg : Target) : Ty → Bool
  | .basic .uchar => true
  | .basic .char => !tg.charSigned
  | _ => false

/-- S72, [basic.indet]/2: the expression `e`, of an unsigned ordinary character type, evaluated where an indeterminate or
erroneous value it produces is no undefined or erroneous behavior (the initialization expression of an object of that type,
the right operand of a simple assignment to an lvalue of that type, a discarded-value expression): its lvalue-to-rvalue
conversions and calls marked (`TExpr.ucharValue`), through the second and third operands of a prvalue conditional of the type
and the right operand of a prvalue comma, which /2 lets carry the value ("the result of the operation is an indeterminate
value or that erroneous value"); a cast to the type of an operand of the type is an identity conversion with no node, so
reached too. An operand converted from another type (`intConv`) is not: its value is not of such a type. -/
def carry : TExpr → TExpr
  | .load t x => .ucharValue (.load t x)
  | .ucharValue x => .ucharValue x
  | e@(.call ..) | e@(.mcall ..) => .ucharValue e
  | .cond false c a b => .cond false c (carry a) (carry b)
  | .comma a b => .comma a (carry b)
  | e => e

/-- `carry` where the type is an unsigned ordinary character type. -/
def carryIf (tg : Target) (ty : Ty) (e : TExpr) : TExpr := if ucharLike tg ty then carry e else e

/-- A discarded-value expression ([expr.context]/2): the lvalue-to-rvalue conversion is not applied
(the subset has no volatile glvalues), and a prvalue of class type is materialized: the temporary
materialization conversion creates the object it initializes, destroyed at the end of the
full-expression ([class.temporary]/2, /4). S72: a prvalue of an unsigned ordinary character type carries an
indeterminate or erroneous value ([basic.indet]/2's last case of its first bullet, `carry`). -/
def discard (tg : Target) (r : R) : TExpr :=
  match r.ty, r.cat with
  | .classT _, .prvalue => tempOf r.const r.ty r.e
  | t, .prvalue => carryIf tg t r.e
  | _, _ => r.e

/-- To a prvalue: lvalue-to-rvalue and array-to-pointer conversions ([conv.lval], [conv.array]).
For a class type the conversion copy-initializes the result ([conv.lval]/3). -/
def rvalue (r : R) : R :=
  match r.cat, r.ty with
  | .prvalue, _ => r
  | _, .array c t _ => { e := .decay r.ty r.e, ty := .ptr c t, cat := .prvalue }
  -- S92, [conv.func]: the function-to-pointer conversion of a function lvalue, "a pointer to the function", the expression the
  -- tree holds the lvalue as (`TExpr.fnAddr`)
  | _, .func .. => { e := r.e, ty := .ptr false r.ty, cat := .prvalue }
  | _, t => { e := .load t r.e, ty := t, cat := .prvalue, bit := r.bit }

def toInt (to from' : Basic) (e : TExpr) : TExpr := if to == from' then e else .intConv to e

/-- A prvalue of arithmetic type `from'` converted to the arithmetic type `to`. -/
def toArith (to from' : Basic) (e : TExpr) : TExpr :=
  if to == from' then e
  else if to.isFloating || from'.isFloating then .floatConv to from' e
  else .intConv to e

/-- The point advanced past the event `i`: analysis has reached a place after it. -/
def Env.past (env : Env) (i : Nat) : Env := { env with point := max env.point (i + 1) }

/-- Whether class `id` is complete at the point analysis has reached: whether its `complete` event
precedes it in the log ([class.mem.general]/8, MODEL.md 2.3). -/
def Env.classComplete (env : Env) (id : ClassId) : Bool := Lookup.isComplete env.log env.point id
def Env.enumComplete (env : Env) (id : EnumId) : Bool := Lookup.isEnumComplete env.log env.point id

/-- Whether the definition of class `id` has begun at the point and it is not complete there: the
point is in its definition, since analysis moves its point past a class's `define` event at its
class-head and past its `complete` event at its closing brace. -/
def Env.beingDefined (env : Env) (id : ClassId) : Bool :=
  ((Lookup.clsAt env.log env.point id).bind (·.defn)).isSome && !env.classComplete id

/-- [expr.eq]/5: how many leading steps of the paths of two pointers to data members of class `c`
that are not null decide their equality, with their parts (`TExpr.memPtrCmp`, `memPtrEq`). Pointers
to (possibly different) members of the same union compare equal: for a union, every member pointer
value of type `T c::*` selects a member of `c` ([conv.mem]/2 does not apply to unions, which have no
base class), so none; for another class, the first, the member of the class `MemPtrV.cls` itself
([class.mem.general]/3), since the members of one of its anonymous union members, paths `[k, j]`, are
members of the same union, and two members of the class that are not are distinct members of the
same most derived object. The class-key is the
log's, so this holds in the class's own definition too. -/
def Env.memPtrDepth (env : Env) (c : ClassId) : Nat :=
  if ((Lookup.clsAt env.log env.point c).map (·.isUnion)).getD false then 0 else 1

/-- An enumeration, if it is complete here ([dcl.enum]/6), with what analysis recorded of it. -/
def Env.enum? (env : Env) (id : EnumId) : Option EnumInfo :=
  if env.enumComplete id then env.enums.find? (·.id == id) else none
/-- S68: [class.prop]/8: "A class `S` is an implicit-lifetime class if it is an aggregate whose destructor is not
user-provided or it has at least one trivial eligible constructor and a trivial, non-deleted destructor." User-provided is
[dcl.fct.def.default]/5's (`userDtor`: not defaulted or deleted on its first declaration, so an aggregate whose destructor is
deleted is one, as Clang 21's and GCC 16's `__builtin_is_implicit_lifetime` say, against [ub:intro.object.implicit.pointer]'s
example; docs/UNCLEAR.md). The trivial eligible constructors ([special]/6: not deleted) of the subset: its default
constructor (`trivialDefault`, [class.default.ctor]/3) or its copy constructor ([class.copy.ctor]/11, `trivialCopy`, not
deleted, not inherited), or (S91) a trivial move constructor that is not deleted (implicitly declared or defaulted, trivial by
[class.copy.ctor]/12: `inlined` and not deleted). -/
def ClassInfo.implicitLifetime (ci : ClassInfo) : Bool :=
  (ci.aggregate && !ci.userDtor) ||
  ((ci.trivialDefault || (ci.trivialCopy && ci.ctors.any fun c => c.copy && !c.deleted && c.inh.isNone) ||
      ci.ctors.any fun c => c.move && c.inlined && !c.deleted && c.inh.isNone) &&
    ci.trivialDtor && !ci.dtorDeleted)

/-- The result of the search for `operator=` in the scope of the complete class `ci` ([over.match.oper]/3,
[class.member.lookup]/3, /4): its own assignment operators, those implicitly declared included, a copy
assignment operator at least ([class.copy.assign]/2), so the declaration set of its scope is never empty and
the search ends there, the base classes' hidden ([class.copy.assign]/8); with each using-declarator of the
class replaced by the declarations it names ([basic.lookup.general]/3, `ClassInfo.usingAssigns`). -/
def ClassInfo.assignSet (ci : ClassInfo) : List AssignCand :=
  ci.assigns.map (fun a => { a := a, cls := ci.id, access := a.access }) ++ ci.usingAssigns

/-- A class, if it is complete here ([class.mem.general]/8), with what analysis recorded of it. -/
def Env.cls? (env : Env) (id : ClassId) : Option ClassInfo :=
  if env.classComplete id then env.classes.find? (·.id == id) else none

/-- S89: the text of the deleted-function-body of the default constructor of the class of a type (or of its elements), if it
is deleted by one (`withReason`). -/
def Env.defaultText (env : Env) : Ty → Option String
  | .classT id => (env.cls? id).bind fun ci => (ci.ctors.find? fun c => c.params.isEmpty && c.deleted).bind (·.deleteText)
  | .array _ e _ => env.defaultText e
  | _ => none

/-- [expr.ref]/5: the class of an object expression is complete, unless the class member access
appears in the definition of that class (`Env.beingDefined`), which the definition of a class nested
in it is part of. Whether the access may be made, and the message if not. -/
def Env.accessOk (env : Env) (id : ClassId) : Bool := (env.cls? id).isSome || env.beingDefined id
def incompleteAccess : String := "member access into an incomplete class"

/-- The classes and the point of use as the access rules see them ([class.access.base]): the base
classes the log's `define` events before the point give (`Lookup.viewAt`), and `R` occurring in a
direct member of each class in `env.access`. -/
def Env.view (env : Env) : Access.View := Lookup.viewAt env.log env.point env.access

/-- Whether class `b` is class `d` or a base class of it ([class.derived.general]/2), ambiguous or
not. -/
def Env.reaches (env : Env) (d b : ClassId) : Bool := d == b || env.view.derived d b

/-- The path of base-specifiers from class `d` to its base class subobject of class `b`, `[]` for
`b = d`, if `b` is `d` or an unambiguous base class of `d` ([class.member.lookup]/10). -/
def Env.path? (env : Env) (d b : ClassId) : Option (List Nat) := env.view.path? d b

/-- The base classes of class `b`, by which [over.ics.rank]/4.4 compares conversions to it. -/
def Env.above (env : Env) (b : ClassId) : List ClassId := (env.view.closure b).drop 1

def ambiguousBase : String := "the base class is ambiguous"

/-- The path from class `d` to its base class subobject of class `b`: a conversion to an ambiguous
base class is ill-formed ([conv.ptr]/3, [dcl.init.ref]/5, [class.member.lookup]/10). -/
def Env.basePath (env : Env) (d b : ClassId) : Except Err (List Nat) :=
  -- a virtual base class reached by several paths is one subobject ([class.mi]/6): the first path
  match env.view.subs d b, env.view.paths 1000 d b with
  | [_], p :: _ => pure p
  | [], _ | _, [] => err env "internal: not a base class"
  | _, _ => err env ambiguousBase

/-- The classes and accesses as which access control sees the declaration of event `i`, of declared
access `acc`, that a search in the scope of a class found in the homes `hs` (`Lookup.Found.homes`): in
each, the access of the member using-declarator of that class that names it, applied to the
using-declarator and not to the declaration that replaces it ([class.access.general]/4,
[namespace.udecl]/16), or else, a member of that class, its own; with no homes, the class `x` that
declares it. -/
def Env.homesOf {α : Type} [BEq α] (hs : List (ClassId × List (α × Access))) (i : Option α) (x : ClassId) (acc : Access) :
    List (ClassId × Access) :=
  if hs.isEmpty then [(x, acc)]
  else hs.map fun (y, us) => (y, ((i.bind fun i => us.lookup i)).getD acc)

/-- The record of the member function whose member-declaration is the event `i`, with the class that
declares it (its entity's `owner`): what its complete class says of it (`ClassInfo.methods`), or, in the
definition of a class being defined, its record bound at its point of declaration (`Env.recs`). -/
def Env.methodOf (env : Env) (i : Nat) : Option (ClassId × MethodInfo) :=
  match (env.entity i).bind (fun v => if v.method then v.owner else none) with
  | some o =>
    match (env.classes.find? (·.id == o)).bind (fun ci => ci.methods.find? (·.id == some i)) with
    | some m => some (o, m)
    | none => (env.recs.lookup i).map (o, ·)
  | none => none

/-- [basic.scope.scope]/3, /4: whether the member functions `b` and `m`, considered as members of class
`x`, correspond: the same name and parameter-type-list and, if both are non-static, corresponding object
parameters, their keys in `x` being the same function's (`Lookup.Fun.same`). -/
def correspondsIn (x : ClassId) (b m : MethodInfo) : Bool :=
  (Lookup.Fun.method x b.name b.params b.const b.refQual b.static).same
    (.method x m.name m.params m.const m.refQual m.static)

/-- [namespace.udecl]/11: the declarations of `decls`, a lookup set found in the scopes of the classes of
`homes` (`Lookup.Found.homes`), without the base member functions a using-declarator of a home class `x`
names that, considered as members of `x`, correspond to a function `x` declares, which is in the set too
(the class's own members of the name, [class.member.lookup]/3). The set is the search's, from its point:
in a complete class every declaration of the class, so the hiding is that of the complete class; in a
class being defined those declared before the point, so it is that of the using-declarators there (MODEL.md
11, [I]). With no member using-declarator naming a function, nothing is left out. -/
def Env.hide (env : Env) (homes : List (ClassId × List (Nat × Access))) (decls : List Nat) : List Nat :=
  decls.filter fun i =>
    !(homes.any fun (x, us) => us.any (·.1 == i) &&
      match env.methodOf i with
      | some (_, b) => decls.any fun j => match env.methodOf j with
          | some (o, m) => o == x && correspondsIn x b m
          | none => false
      | none => false)

/-- A lookup set's homes with plain event numbers. -/
def homesNat (hs : List Lookup.Home) : List (ClassId × List (Nat × Access)) :=
  hs.map fun (x, us) => (x, us.map fun (i, a) => (i.val, a))

/-- The lookup set `f` of a search in the scope of a class without the declarations /11 leaves out
(`Env.hide`), its first declaration the first of those left. -/
def Env.hideFound (env : Env) (f : Lookup.Found) : Lookup.Found :=
  let kept := env.hide (homesNat f.homes) (f.decls.map (·.val))
  if kept.length == f.decls.length then f
  else let ds := f.decls.filter (kept.contains ·.val); { f with decls := ds, id := ds.head? }

/-- A candidate function of a call of a member function ([over.match.funcs.general]/1): its record; the
class of which it is a direct member, to whose subobject the object is converted when it is called
([expr.call]/7, [expr.ref]/9); the class of its implicit object parameter (/4: for a non-conversion implicit
object member function that a using-declaration in a derived class names, that class, [namespace.udecl]/12;
otherwise its own); whether a using-declarator named it; and as which members access control sees it
(`Env.homesOf`: the using-declarator, [class.access.general]/4). -/
structure Cand where
  m : MethodInfo
  cls : ClassId
  obj : ClassId
  via : Bool := false
  homes : List (ClassId × Access)

/-- The member functions of class `c` whose declarations are in `set`, in declaration order: what the
complete class says of them (`ClassInfo.methods`), or in the definition of a class being defined the
records bound at their points of declaration (`Env.recs`). `none` if the class is neither. -/
def Env.ofClass (env : Env) (set : List Nat) (c : ClassId) : Option (List MethodInfo) :=
  match env.cls? c with
  | some ci => some (ci.methods.filter fun m => m.id.any set.contains)
  | none =>
    if env.beingDefined c then
      some ((env.recs.reverse.filter fun (i, _) => set.contains i && ((env.methodOf i).map (·.1)) == some c).map (·.2))
    else none

/-- The candidate that the member function `m` of class `c` is, found in the classes of `homes`: as a
member of the class whose using-declarator names it, if one does ([namespace.udecl]/12). -/
def mkCand (homes : List (ClassId × List (Nat × Access))) (c : ClassId) (m : MethodInfo) : Cand :=
  let x := (homes.find? fun (_, us) => us.any fun (i, _) => m.id == some i).map (·.1)
  { m := m, cls := c, obj := if m.static then c else x.getD c, via := x.isSome,
    homes := Env.homesOf homes m.id c m.access }

/-- The candidate functions of a call of a member function whose lookup set holds the declarations `set`,
found in the classes of `homes` ([over.call.func]/2, /3, [over.match.funcs.general]/1): the member functions
whose declarations are in the set after /11's hiding (`Env.hide`), of each class that declares one, in
declaration order: those of a complete class are what the class says of them (`ClassInfo.methods`); in the
definition of a class being defined ([expr.ref]/5), they are the records bound at their points of
declaration (`Env.recs`), those the search from the point finds being declared before it
([class.member.lookup]/3). The functions a using-declarator of a class `x` names are candidates as members
of `x` ([namespace.udecl]/12). With no function in the set, those of class `cls`, none. `none` if a class is
neither complete nor being defined. -/
def Env.candidates (env : Env) (cls : ClassId) (set : List Nat) (homes : List (ClassId × List (Nat × Access))) :
    Option (List Cand) :=
  let set := env.hide homes set
  let owners := (set.filterMap fun i => (env.methodOf i).map (·.1)).eraseDups
  ((if owners.isEmpty then [cls] else owners).mapM fun c => (env.ofClass set c).map (·.map (mkCand homes c))).map
    List.flatten

/-- What class member lookup found for a name in a class `c` ([class.member.lookup]): the lookup
set (`Lookup.Found`: its declarations, latest first, and the naming class `c`), the class whose
scope declares them, the path from `c` to its base class subobject of that class if it is an
unambiguous base ([class.derived.general]/2; `none` if it is an ambiguous one, which only a
static member, a member type or an enumerator may be found through, [class.member.lookup]/8,
[expr.ref]/9), and the entity the name denotes: that of the first declaration of the set that
has one (`Env.bound`), none for a member type or an injected-class-name. -/
structure MemberFound where
  found : Lookup.Found
  /-- The class of which the member is a direct member ([class.mem.general]/3): the class its entity
  says declares it (`VarInfo.owner`), also when the search found it through a member using-declarator
  of another class, which designates the base class member ([namespace.udecl]/15, note); for a member
  type, an injected-class-name or an enumerator of an enumeration that is not a member, the class in
  whose scope the search found it (`Found.decl`). -/
  decl : ClassId
  path : Option (List Nat)
  ent : Option VarInfo
  /-- As which members access control sees it ([class.access.general]/4, [class.access.base]/5): for
  each class in whose scope the search found the lookup set (`Found.homes`), that class with the access
  of the using-declarator of the class that names the member, or else with the member's own declared
  access. -/
  homes : List (ClassId × Access) := []

/-- Qualified name lookup of `n` in class `c` from the point analysis has reached
([basic.lookup.qual.general]/3, [class.qual]/1, [class.member.lookup]/3 to /5): the parser's
classification query over the log up to the point (`Lookup.classifyAt`). The search in the scope
of `c` finds its own members and then its injected-class-name ([class.pre]/2), which is `.own c`,
before those of its base classes, which `.member c` adds. -/
def Env.lookupMember (env : Env) (c : ClassId) (n : String) : Option MemberFound :=
  let ask (l : Lookup.Lookup) := Lookup.classifyAt env.log env.point env.access l n
  let f := ask (.own c)
  -- [namespace.udecl]/11: the set a using-declarator names leaves out the base member functions that
  -- correspond to a function of its class
  let f := env.hideFound (if f.decl.isSome then f else ask (.member c))
  f.decl.map fun x =>
    let ent := env.bound { decls := f.decls.map (·.val), naming := f.naming }
    let owner := (ent.bind (·.owner)).getD x
    { found := f, decl := owner, path := env.path? c owner, ent := ent,
      homes := Env.homesOf f.homes (f.decls.find? fun i => (env.entity i.val).isSome)
                 x ((ent.map (·.access)).getD .pub) }

/-- The point immediately after the class-specifier of class `c`, the point of its `complete` event
past, if the log has it: a search in its scope from a complete-class context is made from there
([class.member.lookup]/3). -/
def Env.afterClass (env : Env) (c : ClassId) : Option Nat :=
  env.log.findSome? fun (i, e) => if e == .complete c then some (i.val + 1) else none

/-- Whether `mf`, found by the search for `n` in class `c` from the point, differs from what the search
from a complete-class context of `c` finds, `c` being defined ([class.member.lookup]/6). -/
def Env.differsFromComplete (env : Env) (c : ClassId) (n : String) (mf : Option MemberFound) : Bool :=
  match mf, (if env.beingDefined c then env.afterClass c else none) with
  | some f, some p => (({ env with point := p } : Env).lookupMember c n).map (·.found.decls) != some f.found.decls
  | none, some p =>
    -- an invalid declaration set found from the point, against what the complete class finds
    Lookup.classifyAt env.log env.point env.access (.member c) n != Lookup.classifyAt env.log p env.access (.member c) n &&
      ((Lookup.classifyAt env.log env.point env.access (.member c) n).ambiguous ||
       (Lookup.classifyAt env.log p env.access (.member c) n).ambiguous)
  | _, _ => false

/-- Class member lookup of `n` in class `c` from the point (`lookupMember`), for class member access,
`C::m` and `&C::m` ([basic.lookup.qual.general]/3). [class.member.lookup]/6: if `c` is being
defined, the program is ill-formed, no diagnostic required, when the declaration set found differs
from that of a search in `c` from a complete-class context of `c` (/3, from immediately after its
class-specifier). Analysis runs a top-level declaration once the parser has read all of it, so the
log already holds the definition of `c` and its completion: the reference diagnoses it (MODEL.md 14,
[I]). `none` if nothing is found. -/
def Env.memberLookup (env : Env) (c : ClassId) (n : String) : Except Err (Option MemberFound) :=
  let mf := env.lookupMember c n
  if env.differsFromComplete c n mf then
    err env s!"'{n}' found in the class here is not what the complete class finds; the program is ill-formed, no diagnostic required ([class.member.lookup]/6)"
  -- /6: the declaration set of the search is invalid
  else if mf.isNone && (Lookup.classifyAt env.log env.point env.access (.member c) n).ambiguous then
    err env (Lookup.ambiguousMessage n)
  else pure mf

/-- The message for a member `n` of class `c` that the search from the point does not find: in a class
being defined, only those declared before the point are found ([class.member.lookup]/3). -/
def Env.noMember (env : Env) (c : ClassId) (n : String) : String :=
  if env.beingDefined c then s!"no member named '{n}' is declared before this point" else s!"no member named '{n}'"

/-- The index among the subobjects of class `c` of the direct non-static data member a designator
`.n` designates in it ([dcl.init.aggr]/3.1, by the lookup set of `n` in `c`), if it is one that is
not a member of an anonymous union member. -/
def Env.designated (env : Env) (c : ClassId) (n : String) : Option Nat :=
  (env.lookupMember c n).bind fun mf =>
    if mf.decl != c then none
    else match mf.ent.bind (·.field) with
      | some (k, none) => some k
      | _ => none

/-- The base class subobject at the path of base-specifiers `p` from the object `e` of class `cls`:
the base class subobject `k` of a class is its subobject `k` ([class.derived.general]/2), the base
classes being those the log's `define` events give (`Env.view`), so also for a class being
defined. -/
def Env.toBase (env : Env) (cls : ClassId) : List Nat → TExpr → TExpr
  | [], e => e
  | k :: p, e => match (env.view.bases cls)[k]? with
    | some (b, _) => env.toBase b p (.member cls k e)
    | none => e

/-- The glvalue `e` of class `cls` as its base class subobject at the path `p` ([dcl.init.ref]/5). -/
def Env.toBaseL (env : Env) (cls : ClassId) : List Nat → TExpr → TExpr
  | [], e => e
  | k :: p, e => match (env.view.bases cls)[k]? with
    | some (b, _) => env.toBaseL b p (.base cls k e)
    | none => e

/-- The classes of types `d` and `b` if the class of `b` is a base class of the class of `d`,
ambiguous or not, and the class of `d` is complete: a pointer to `D` converts to a pointer to its base
class `B` only where `D` is a complete class type ([conv.ptr]/3), and so a reference to `B` is
reference-compatible with `D` only there ([dcl.init.ref]/4; in the definition of `D` it is not, as the
C++ implementation has always said). -/
def Env.baseSteps (env : Env) : Ty → Ty → Option (ClassId × ClassId)
  | .classT d, .classT b => if (env.cls? d).isSome && env.view.derived d b then some (d, b) else none
  | _, _ => none

/-- Whether the member declared in class `decl` with access `acc`, designated in class `n`, can be
named here ([class.access.base]/5); for a non-static member named with an object expression of
class `obj`, also whether the object converts to a pointer to the designating class (/6) and, for
a protected member, whether `obj` is a class through which access is granted ([class.protected]/1). -/
def Env.memberOk (env : Env) (decl : ClassId) (acc : Access) (n : ClassId) (obj : Option ClassId) : Bool :=
  let v := env.view
  v.memberAccessible decl acc 1000 n &&
  match obj with
  | some o => v.baseAccessible 1000 n o && v.protectedOk decl acc n o
  | none => true

/-- Whether a member that access control sees as the members `homes` (`MemberFound.homes`), designated
in class `n`, can be named here: as one of them ([class.access.base]/5; [class.paths]/1, the path that
gives most access), with the object expression's class `obj` for /6 and [class.protected]/1. -/
def Env.memberOkIn (env : Env) (homes : List (ClassId × Access)) (n : ClassId) (obj : Option ClassId) : Bool :=
  homes.any fun (x, a) => env.memberOk x a n obj

/-- Whether a constructor or assignment operator of class `cls` declared with access `acc` can be
called here ([class.access.base]/5, [class.protected]/1): designated in its class, for an object of
that class, or of the derived class whose special member function initializes or assigns it as a
base class subobject (`Env.subobject`). -/
def Env.specialOk (env : Env) (cls : ClassId) (acc : Access) : Bool :=
  let obj := match env.subobject with
    | some (b, d) => if b == cls then d else cls
    | none => cls
  env.memberOk cls acc cls (some obj)

/-- Whether the constructor `c` of class `ci`, which overload resolution selected, can be called here: one of
the class's as `specialOk` says; one it inherits ([namespace.udecl]/16) "if [it] would be accessible when used
to construct an object of the base class", [I] the base class subobject of the object of class `ci` being
initialized (MODEL.md 14): designated in its own class, with the object of class `ci` as the object for
[class.protected]/1, as for a base class subobject a constructor of class `ci` initializes; the access of
the using-declaration is ignored. -/
def Env.ctorAccessOk (env : Env) (ci : ClassInfo) (c : CtorInfo) : Bool :=
  match c.inh with
  | none => env.specialOk ci.id c.access
  | some h => env.view.memberAccessible h.origin c.access 1000 h.origin && env.view.protectedOk h.origin c.access h.origin ci.id

/-- The message for a selected constructor that cannot be called here (`ctorAccessOk`). -/
def ctorAccessMessage (c : CtorInfo) : String :=
  if c.inh.isSome then "the inherited constructor selected is not accessible as it would be in constructing an object of its class ([namespace.udecl]/16, [class.access.base]/5)"
  else "the selected constructor is private or protected"

/-- [class.dtor]/14: a destructor that is potentially invoked, that of an object of type `t` or of
its elements, is not deleted ([dcl.fct.def.delete]/2) and is accessible from the context of the
invocation, here ([class.access.base]/5, [class.protected]/1 as `specialOk`). Not while a conversion
sequence is formed by trying an initialization, since sequences ignore deletedness and access
([over.best.ics.general]/2). -/
def Env.dtorCheck (env : Env) (t : Ty) : Except Err Unit :=
  let rec elem : Ty → Ty
    | .array _ e _ => elem e
    | t => t
  match elem t with
  | .classT id =>
    match env.cls? id with
    | some ci =>
      if env.noNarrowing then pure ()
      else if ci.dtorDeleted then err env (withReason "the destructor of the class is deleted" ci.dtorDeleteText)
      else if !env.specialOk id ci.dtorAccess then err env "the destructor of the class is private or protected"
      else pure ()
    | none => pure ()
  | _ => pure ()

/-- Whether objects of the type have a destructor to run: a class whose destructor is not trivial, or an
array of them ([class.dtor]/8). -/
def Env.needsDestroy (env : Env) : Ty → Bool
  | .classT id => ((env.cls? id).map (!·.trivialDtor)).getD false
  | .array _ e _ => env.needsDestroy e
  | _ => false

/-- The step after the initializations of the subobject at `path`, of type `ty`, that records that it is
known to be initialized ([except.ctor]/3, `TExpr.done`), if it has a destructor to run. -/
def Env.doneAt (env : Env) (path : List Nat) (ty : Ty) (complete : Bool := true) : List (List Nat × TExpr) :=
  if env.needsDestroy ty then [(path, .done ty complete)] else []

/-- The same for the member `k` of the object of class `ci` at `path`, a base class subobject destroyed as
one if its class has a virtual base class; not for an anonymous union member or a union's variant member
([except.ctor]/3: "not an anonymous union member"; a union's destructor destroys no member), nor for the
place of a virtual base class. -/
def Env.memberDone (env : Env) (ci : ClassInfo) (path : List Nat) (k : Nat) : List (List Nat × TExpr) :=
  match ci.members[k]? with
  | some m =>
    if m.anon || m.virt || ci.isUnion then []
    else
      let viaVirtual := m.base && ((m.baseCls.bind env.cls?).map (!·.vinit.isEmpty)).getD false
      env.doneAt (path ++ [k]) m.ty !viaVirtual
  | none => []

/-- S60, [except.ctor]/3: for the anonymous union member `k` of the object of class `ci` at `path` that aggregate
initialization initialized by `inits`, the variant member they initialize (the first member of a path below the anonymous
union member's), known to be initialized ("its initialization is specified in [dcl.init.aggr]": designated, from its default
member initializer, or the first copy-initialized from `{}`, /5, /6), if it has a destructor to run. Nothing for another
member, nor where `inits` reach no member. -/
def Env.anonDone (env : Env) (ci : ClassInfo) (path : List Nat) (k : Nat) (inits : List (List Nat × TExpr)) :
    List (List Nat × TExpr) :=
  match ci.members[k]? with
  | some m =>
    if !m.anon then [] else
    match (inits.find? fun (p, _) => (path ++ [k]).isPrefixOf p && p.length > path.length + 1).bind (·.1[path.length + 1]?),
        m.ty with
    | some j, .classT u => match (env.cls? u).bind (·.members[j]?) with
      | some vm => env.doneAt (path ++ [k, j]) vm.ty
      | none => []
    | _, _ => []
  | none => []

/-- The access of the members of class `cls`, and of the classes it is nested in: `R` occurs in a
direct member of each, as in its implicitly defined special member functions ([class.access.base]/5). -/
def Env.memberCtx (env : Env) (cls : ClassId) : Env :=
  let rec chain : Nat → ClassId → List ClassId
    | 0, _ => []
    | fuel + 1, c => c :: (((env.cls? c).bind (·.outer)).map (chain fuel)).getD []
  { env with access := chain 1000 cls ++ env.access }

/-- [class.access.base]/4: the base class `b` of class `d` (or `d` itself) is accessible here. -/
def Env.baseOk (env : Env) (b d : ClassId) : Bool := env.view.baseAccessible 1000 b d

/-- An expression of class type converted to its base class `t` as a glvalue: the base class
subobject of the object it designates, a prvalue being materialized first ([dcl.init.ref]/5,
[conv.rval]); anything else unchanged. The base class is accessible ([dcl.init.ref]/4,
[class.access.base]/4) unless `anyAccess`, for a cast in C-style or functional notation
([expr.cast]/4). -/
def Env.asBase (env : Env) (t : Ty) (r : R) (anyAccess : Bool := false) : Except Err R :=
  match env.baseSteps r.ty t, r.ty, t with
  | some _, .classT d, .classT b => do
    let p ← env.basePath d b
    if !anyAccess && !env.baseOk b d then err env "the base class is inaccessible here"
    else do
      if r.cat == .prvalue then env.dtorCheck r.ty     -- [class.temporary]/1
      let (e, cat) := if r.cat == .prvalue then (tempOf r.const r.ty r.e, Cat.xvalue) else (r.e, r.cat)
      pure { r with e := env.toBaseL d p e, ty := t, cat := cat, zeroLit := false }
  | _, _, _ => pure r


/-- The layouts of the enumerations and complete classes elaborated so far. -/
def Env.layouts (env : Env) : Layouts :=
  { enums := env.enums.map fun i => (i.id, i.underlying), classes := env.classes.map (·.layout) }

/-- After a nested scope: its names end, the classes and enumerations it defined do not. -/
def Env.after (outer inner : Env) : Env :=
  { outer with vars := inner.vars, nextTemp := inner.nextTemp, nextStr := inner.nextStr, classes := inner.classes, enums := inner.enums,
               methods := inner.methods, bodies := inner.bodies, defined := inner.defined, staticsDefined := inner.staticsDefined,
               fns := inner.fns, decls := inner.decls, point := inner.point, staticGlobals := inner.staticGlobals,
               nothrowFns := inner.nothrowFns, implClasses := inner.implClasses, funs := inner.funs,
               locals := inner.locals, constObjs := inner.constObjs, constDestruction := inner.constDestruction,
               objAligns := inner.objAligns, fwdAligns := inner.fwdAligns,
               -- the classes whose destruction is not constexpr, kept with the complete classes (S48)
               consts := { outer.consts with userDtors := inner.consts.userDtors, cxDtors := inner.consts.cxDtors, dyn := inner.consts.dyn,
                                             typeInfoEq := inner.consts.typeInfoEq, typeInfoCls := inner.consts.typeInfoCls,
                                             badCast := inner.consts.badCast } }

/-- `e`, after a scope of `inner`, with what constant evaluation knows of the block variables with static storage duration
`inner` declared (`staticGlobals`: their values, types, usability), which the machine's constant mode reaches when a later
constant evaluation invokes the function whose body declares them ([expr.const.core]/2: control passing through the
declaration of one usable in constant expressions, and its reads; S52). No other lookup names them: their names are
those of a block scope. (S59) With them the temporaries they extend that their constant evaluation reaches (`temps`,
`Env.blockTemps`), whose values `Env.storeConst` kept, and whether those are usable (`Consts.unusable`); before S59 dropped
after the body, so a constexpr function reading a block reference bound to a temporary stopped (the C++ tool kept them). -/
def Env.keepStatics (inner e : Env) (temps : List Obj := []) : Env :=
  let objs := (inner.staticGlobals.filterMap fun g => if g.block then some g.id else none) ++ temps
  let ids := objs.filterMap fun o => match o with | .var v => some v | _ => none
  let newer {β : Type} (xs ys : List (Obj × β)) := xs.filter fun x => objs.contains x.1 && !ys.any (·.1 == x.1)
  let newerV {β : Type} (xs ys : List (VarId × β)) := xs.filter fun x => ids.contains x.1 && !ys.any (·.1 == x.1)
  { e with consts := { e.consts with vals := newer inner.consts.vals e.consts.vals ++ e.consts.vals,
                                     types := newer inner.consts.types e.consts.types ++ e.consts.types,
                                     unusable := inner.consts.unusable.filter (fun o => objs.contains o && !e.consts.unusable.contains o) ++
                                       e.consts.unusable },
           potential := newerV inner.potential e.potential ++ e.potential,
           unread := inner.unread.filter (fun v => ids.contains v && !e.unread.contains v) ++ e.unread,
           cxVars := inner.cxVars.filter (fun v => ids.contains v && !e.cxVars.contains v) ++ e.cxVars }

/-- `outer` with what the constant evaluation of `inner` knows of its variables (`consts`, `potential`,
`unread`, `cxVars`), where the declarations of a class or of its static data members, at namespace scope,
outlive the elaboration that made them. -/
def Env.withConstsOf (outer inner : Env) : Env :=
  { outer with consts := inner.consts, potential := inner.potential, unread := inner.unread, cxVars := inner.cxVars }

/-- A local entity declared here, in the body of the function being analyzed (`Env.fnHere`); nothing
outside a function body. -/
def Env.addLocal (env : Env) (name : String) (what : LocalWhat) (linked : Bool := false) : Env :=
  match env.fnHere with
  | some f => { env with locals := env.locals ++ [{ fn := f, name := name, what := what, linked := linked }] }
  | none => env

/-- Whether a type is complete here ([basic.types.general]/4, [class.mem.general]/11): a class or
an enumeration is complete once its completion precedes the point (`Env.cls?`, `Env.enum?`). -/
def Env.complete (env : Env) : Ty → Bool
  | .basic .void => false
  | .classT id => (env.cls? id).isSome
  -- [dcl.enum]/6: an enumeration is complete after its closing brace, or after its enum-base if
  -- its underlying type is fixed
  | .enumT id => (env.enum? id).isSome
  | .array _ e _ => env.complete e
  | .func .. => false
  | _ => true

/-- Whether the type is an abstract class ([class.abstract]/4: one of whose virtual functions the final
overrider is pure), or an array of them. -/
def Env.abstract (env : Env) : Ty → Bool
  | .classT id => ((env.cls? id).map (·.virtuals.any (·.overPure))).getD false
  | .array _ e _ => env.abstract e
  | _ => false

/-- [basic.lval]/9: a prvalue does not have an abstract class type (nor an array of one). -/
def Env.prvalueOk (env : Env) (t : Ty) : Except Err Unit :=
  if env.abstract t then err env "a prvalue of abstract class type" else pure ()

/-- [expr.sizeof]/2: the size of a reference type is that of the referenced type. -/
def Env.sizeOfTy (env : Env) : Ty → Nat
  | .ref _ t _ => (env.layouts.sizeAlign env.target t).1
  | t => (env.layouts.sizeAlign env.target t).1

/-- [expr.alignof]/3: a reference type has the alignment of the referenced type, an array
type that of its element type. -/
def Env.alignOfTy (env : Env) : Ty → Nat
  | .ref _ t _ => (env.layouts.sizeAlign env.target t).2
  | t => (env.layouts.sizeAlign env.target t).2

/-- The initialization of an object of class `ci` by the inherited constructor `c` with the arguments `vs`
(`TExpr.inherit`), by its plan, which says why it is ill-formed if it is. -/
def inheritExpr (env : Env) (ci : ClassInfo) (c : CtorInfo) (vs : List TExpr) (o : Seq) : Except Err TExpr :=
  match c.inh with
  | none => err env "internal: not an inherited constructor"
  | some h => match h.plan with
    | .ok (full, sub, omits) => pure (.inherit ci.id c.fn vs o omits full sub)
    | .error msg => err env msg

/-- The default constructor of a class: the one constructor without parameters, which must
not be deleted ([dcl.fct.def.delete]/2) and must be accessible ([class.access.general]/1). -/
def defaultCtor (env : Env) (ci : ClassInfo) : Except Err CtorInfo :=
  match ci.ctors.filter (·.params.isEmpty) with
  | [c] =>
    if c.deleted then err env (withReason "the default constructor of the class is deleted" c.deleteText)
    else if !env.ctorAccessOk ci c then
      err env (if c.inh.isSome then ctorAccessMessage c else "the default constructor of the class is private or protected")
    else pure c
  | [] => err env "the class has no default constructor"
  | _ => err env "the class has several default constructors"

/-- The initializations of the subobjects of an object of class `ci` at `path` by a constructor, a list
for each subobject in order, with the steps that record the object's dynamic type if `ci` is
polymorphic ([class.cdtor]/4, MODEL.md 14): its construction begun, before its base class subobject is
initialized ([class.base.init]/18), and the class itself, after that and before the members, so that a
virtual call from the members' initializers and the body runs the final overrider in `ci`. -/
def withDynamic (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr)) := none) : List (List Nat × TExpr) :=
  -- `vparts`: for a most derived object, the initializations of its virtual base class subobjects,
  -- which come first ([class.base.init]/15); `none` for a base class subobject, whose virtual base
  -- class subobjects the most derived object's constructor initializes. The records of the dynamic
  -- type in those subobjects record `ci` once its base class subobjects are initialized, as the
  -- object's own do.
  let vfirst := vparts.getD []
  let all := ci.owners ++ ci.vowners
  if !ci.layout.dynamic then vfirst ++ parts.flatten
  else if ci.bases.isEmpty then (path, .setDynamic ci.id .constructed all) :: vfirst ++ parts.flatten
  else
    [(path, .setDynamic ci.id .started (if vparts.isSome then all else ci.owners))] ++ vfirst ++
      (parts.take ci.bases.length).flatten ++
      [(path, .setDynamic ci.id .constructed all)] ++ (parts.drop ci.bases.length).flatten

/-- Whether the initialization `e` of the subobject at its path is by a constructor, which records the
subobject's own construction states: a call of a constructor, in either mode, or the start of an inline
default constructor's list (`withStates`), also from a default member initializer. -/
def _root_.Cxx.TExpr.byCtor : TExpr → Bool
  | .ctor .. | .setState .started _ | .inherit .. | .inherited .. => true
  | .asBase e | .inThis _ e | .target e => e.byCtor
  | _ => false

/-- The subobjects, by their paths from the object at `path`, that the list `inits` initializes by
constructors (`TExpr.byCtor`): their construction has not begun when the object's has
([class.cdtor]/1, MODEL.md 9.1). -/
def stateResets (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat) :=
  (inits.filterMap fun (q, e) =>
    if q.length > path.length && path.isPrefixOf q && e.byCtor then some (q.drop path.length) else none).eraseDups

/-- The subobjects of a declared object, by their paths, that its initializations `inits` initialize by
constructors (`TExpr.byCtor`) and that are not within another such subobject: the object itself when a
constructor initializes it as a whole (`S s(1);`), else each element of an array of class type and each
member of an aggregate that a constructor initializes ([dcl.init.aggr]/2, /8: in the element order).
Their construction has not begun when the object's storage is obtained, and begins with their
constructors ([basic.life]/2, /7; [class.cdtor]/1; MODEL.md 9.1); a subobject within one of them inherits
its state (`inheritState`). -/
def declUnconstructed (inits : List (List Nat × TExpr)) : List (List Nat) :=
  let ps := inits.filterMap fun (p, e) => if e.byCtor then some p else none
  ps.filter fun p => !ps.any fun q => q.length < p.length && q.isPrefixOf p

/-- A declaration's initializations with its construction states (MODEL.md 9.1): first the step that
records the subobjects constructors initialize unconstructed (`declUnconstructed`), when there are any;
the rest are unchanged. -/
def declSteps (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  match declUnconstructed inits with
  | [] => inits
  | ps => ([], .setState .unconstructed ps) :: inits

/-- The steps at the start of the construction of the object at `path` by a constructor: its
construction has begun (`CState.started`), and that of the subobjects the list `inits` initializes by
constructors has not. -/
def startSteps (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  (path, .setState .started [[]]) ::
    (match stateResets path inits with
     | [] => []
     | rs => [(path, .setState .unconstructed rs)])

/-- A constructor's list of initializations of the object of class `ci` at `path` (`withDynamic`) with
its construction states (MODEL.md 9.1): begun (`startSteps`) before the virtual base class subobjects'
and base class subobjects' initializations, the base class subobjects initialized
(`CState.basesConstructed`) after them and before the members' ([class.base.init]/15, /18). The state
after the body is `TFun.finish`'s, or for an inline default constructor its caller's last step. -/
def withStates (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr)) := none) : List (List Nat × TExpr) :=
  startSteps path (vparts.getD [] ++ parts.flatten) ++
    withDynamic ci path (parts.take ci.bases.length ++ [[(path, .setState .basesConstructed [[]])]] ++
      parts.drop ci.bases.length) vparts

/-- The steps after a constructor's body: its object's construction is complete. -/
def finishSteps : List (List Nat × TExpr) := [([], .setState .constructed [[]])]

/-- A list of initializations of an object without its last step, at the object's own path, that records
its construction complete. -/
def dropConstructed (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filter fun (q, e) => !(q == [] && match e with | .setState .constructed [[]] => true | _ => false)

/-- A delegating constructor's initialization of its object by its target constructor
([class.base.init]/6): the target leaves the state after its body to the delegating constructor
(`TExpr.target`; an inline target's last step dropped). -/
def targetInits (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filterMap fun (q, e) =>
    if q == [] then match e with
      | .setState .constructed [[]] => none
      | .ctor .. => some (q, .target e)
      -- an inherited constructor's: its last step, the object's construction complete
      -- ([class.inhctor.init]/3), is the delegating constructor's
      | .inherit d f args o omits full sub => some (q, .target (.inherit d f args o omits (dropConstructed full) (dropConstructed sub)))
      | _ => some (q, e)
    else some (q, e)

/-- The path of the virtual base class subobject of class `v` of a most derived object of class `ci`:
after its members, in the order of its layout's `vbases` (`Layouts.canon`). -/
def ClassInfo.vbasePath (ci : ClassInfo) (v : ClassId) : List Nat :=
  [ci.members.length + (ci.layout.vbases.idxOf? v).getD 0]

/-- [expr.dynamic.cast]/9: the table of the polymorphic class `ci`: its base class subobjects, each once, with its
class, its canonical path in a most derived object (through the index of a virtual base class after the members,
`ClassInfo.vbasePath`) and whether it is a public base class subobject, by the path that gives most access
([class.paths]/1, `View.subAccess`; MODEL.md 14 [I]). The one function `Elab.finish` writes `Program.dynClasses` with,
which the machine reads, and the class's closing brace `Consts.dyn` with, which constant evaluation reads (S50). -/
def Env.dynClassOf (env : Env) (ci : ClassInfo) : DynCast.DynClass :=
  let view := env.view
  { cls := ci.id, subs := ((view.closure ci.id).drop 1).flatMap fun b => (view.subs ci.id b).map fun sb =>
      { sub := sb, cls := b, pub := view.subAccess ci.id sb == some .pub,
        path := (match sb.virt with | some w => ci.vbasePath w | none => []) ++ sb.path } }

/-- Whether an object of the type is or has an object of class type (S83: moved from `Machine.lean`). -/
def _root_.Cxx.Ty.hasClass : Ty → Bool
  | .classT _ => true
  | .array _ e _ => e.hasClass
  | _ => false

/-- S83: the initialization `inits` of the subobject at `path` (of type `ty`) by a value-initialization ([dcl.init.general]/8),
with the mark of its zero-initialization's padding bits (`TExpr.padding .zero`, [dcl.init.general]/5: "its padding bits are
initialized to zero bits") before it where it begins with the zero-initialization of the subobject as a whole, at its path: not
where the constructor selected is user-provided (no zero-initialization, `dmiInits` giving its call) or S65's split steps zero
its parts (`Env.zeroOutside`). Only for a class or an array with elements of class type: a scalar has no padding bits. -/
def markZero (path : List Nat) (ty : Ty) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  match inits with
  | (p, .zero t) :: _ => if p == path && t == ty && ty.hasClass then (path, .padding .zero) :: inits else inits
  | (p, .asBase (.zero t)) :: _ => if p == path && t == ty && ty.hasClass then (path, .padding .zero) :: inits else inits
  | _ => inits

/-- The initialization at the subobject's own path of a base class subobject of a class with a virtual
base class runs as one of a base class subobject (`TExpr.asBase`). -/
def asBaseInits (ci : ClassInfo) (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  if ci.vinit.isEmpty then inits
  else inits.map fun (p, e) => if p == path then (p, match e with
      | .ctor .. | .zero _ | .inherit .. => .asBase e
      | e => e) else (p, e)

/-- The initialization of the object at `path` as a whole, if the list is that: by a constructor or a
copy, at the object's own path, and not a step of a constructor that records its dynamic type
(`withDynamic`), after which nothing need be initialized. -/
def wholeInit (path : List Nat) : List (List Nat × TExpr) → Option TExpr
  -- S83: not the mark of a value-initialization's zero-initialization's padding bits (`TExpr.padding`), whose list may be
  -- that mark alone
  | [(p, e)] => if p == path && !(match e with | .setDynamic .. | .padding _ => true | _ => false) then some e else none
  -- S65: a user-provided constructor's, after its mark (`TExpr.uninit`)
  | [(q, .uninit _), (p, e)] => if q == path && p == path then some e else none
  | _ => none

/-- S65: whether the initialization `e` of an object is by a user-provided constructor ([dcl.fct.def.default]/5): one the class
declares, or a base class's that it inherits ([namespace.udecl]/13). Such an initialization does not zero-initialize the
object ([dcl.init.general]/9.1; `TExpr.uninit`). -/
def Env.userInit (env : Env) : TExpr → Bool
  | .ctor id fn _ _ => ((env.cls? id).map fun ci => ci.ctors.any fun c => c.fn == fn && c.user).getD false
  | .inherit _ fn .. => env.classes.any fun ci => ci.ctors.any fun c => c.fn == fn && c.user && c.inh.isNone
  | .asBase e => env.userInit e
  | _ => false

/-- S65: the initialization `inits` of the subobject at `path` (of type `ty`), with the mark `TExpr.uninit` before it if it
is one step by a user-provided constructor (`Env.userInit`). -/
def Env.markUninit (env : Env) (ty : Ty) (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  match inits with
  | [(p, e)] => if p == path && env.userInit e then [(path, .uninit ty), (p, e)] else inits
  | _ => inits

/-- S65: the paths of the subobjects a list of initializations marks as not zero-initialized (`TExpr.uninit`), also within
the `build`s that initialize a subobject in place, relative to the list's object. -/
def uninitPaths : Nat → List (List Nat × TExpr) → List (List Nat)
  | 0, _ => []
  | _ + 1, [] => []
  | fuel + 1, (p, e) :: rest =>
    (match e with
      | .uninit _ => [p]
      | .build _ inits | .inThis _ (.build _ inits) => (uninitPaths fuel inits).map (p ++ ·)
      | _ => []) ++ uninitPaths fuel rest

/-- S65: the zero-initialization of the subobject at `path` (of type `ty`) but of the subobjects at the paths `ex`: the
`zero` steps of the largest subobjects that contain none of them ([dcl.init.general]/5's for each). A union containing one is
left to its member's initialization (its other members are not zero-initialized: /5 zeroes the first only). -/
def Env.zeroOutside (env : Env) : Nat → Ty → List Nat → List (List Nat) → List (List Nat × TExpr)
  | 0, _, _, _ => []
  | fuel + 1, ty, path, ex =>
    if ex.any (· == path) then []
    else if !ex.any (path.isPrefixOf ·) then [(path, .zero ty)]
    else match ty with
      | .array _ et n => (List.range n).flatMap fun i => env.zeroOutside fuel et (path ++ [i]) ex
      | .classT id => match env.cls? id with
        | some ci =>
          if ci.isUnion then []
          else ci.members.zipIdx.flatMap fun (m, k) =>
            if m.virt then []
            -- a base class subobject with virtual base classes of its own is zeroed as one (`asBaseInits`)
            else if m.base then match m.ty with
              | .classT b => match env.cls? b with
                | some bi => asBaseInits bi (path ++ [k]) (env.zeroOutside fuel m.ty (path ++ [k]) ex)
                | none => []
              | _ => []
            else env.zeroOutside fuel m.ty (path ++ [k]) ex
        | none => []
      | _ => [(path, .zero ty)]

/-- S65: an object of type `ty` zero-initialized first (`zero`) and then initialized by `inits`: unchanged, or, where `inits`
marks subobjects not zero-initialized (`uninitPaths`), not zeroed as a whole but by the `zero` steps of the rest
(`Env.zeroOutside`). -/
def Env.zeroSplit (env : Env) (ty : Ty) (zi : Bool × List (List Nat × TExpr)) : Bool × List (List Nat × TExpr) :=
  let (zero, inits) := zi
  if !zero then zi
  else match uninitPaths 1000 inits with
    | [] => zi
    | ex => (false, env.zeroOutside 1000 ty [] ex ++ inits)

/-- S65: the list of initializations of a `build` of type `ty`, whose object is zero-initialized first: unchanged, or, where
`inits` marks subobjects not zero-initialized (`uninitPaths`), with the `zero` steps of the rest first (`Env.zeroOutside`),
and the machine and constant evaluation do not zero the object as a whole (`buildZeroes`). -/
def Env.buildInits (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  match uninitPaths 1000 inits with
  | [] => inits
  | ex => env.zeroOutside 1000 ty [] ex ++ inits

/-- S65: whether a `build` with these initializations zero-initializes its object as a whole first: unless they mark
subobjects not zero-initialized (`Env.buildInits`, `uninitPaths`). -/
def buildZeroes (inits : List (List Nat × TExpr)) : Bool := (uninitPaths 1000 inits).isEmpty

/-- The initializations `inits` as one full-expression of their own (`TExpr.fullStart`, `TExpr.fullEnd`),
marked at the path of the object whose list they are part of. -/
def fullExpr (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  (path, .fullStart) :: inits ++ [(path, .fullEnd)]

/-- The initializations of a mem-initializer, a full-expression ([intro.execution]/5): marked as one when
they are several steps, which a constructor would run each as one (`fullExpr`). -/
def fullSteps (path : List Nat) (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  match inits with
  | [] | [_] => inits
  | _ => fullExpr path inits

/-- A list of initializations without the marks of full-expressions (`fullExpr`): what it was before S32. -/
def unmarkFull (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filter fun (_, e) => match e with
    | .fullStart | .fullEnd => false
    | _ => true

/-- The initializations the default member initializers make in default-initializing the
subobject at `path` (of type `ty`) of an object, in declaration order: those of its members
and, for members without one, of their own subobjects ([class.base.init]/9,
[class.default.ctor]/4). Scalars without one are left alone: indeterminate after
default-initialization, zero where the object was zero-initialized first. With `copyList`
the object is copy-initialized from `{}` ([dcl.init.aggr]/6), where an explicit default
constructor is ill-formed ([over.match.ctor]/1). -/
def dmiInits (env : Env) (fuel : Nat) (ty : Ty) (path : List Nat) (copyList : Bool := false) (sub : Bool := false) :
    Except Err (List (List Nat × TExpr)) :=
  match fuel with
  | 0 => err env "initializer nested too deeply"
  | fuel + 1 =>
    match ty with
    | .array _ et n => do
      let one ← dmiInits env fuel et (path ++ [0]) copyList
      if one.isEmpty then pure []
      -- [except.ctor]/3: each element, once initialized, is known to be initialized
      else (List.range n).flatMapM fun i => do
        pure ((← dmiInits env fuel et (path ++ [i]) copyList) ++ env.doneAt (path ++ [i]) et)
    | .classT id =>
      match env.cls? id with
      | none => pure []
      | some ci =>
        -- S83: copy-initialized from {} (`copyList`), a class that is not an aggregate is value-initialized
        -- ([dcl.init.list]/3.5), zero-initialized first unless its default constructor is user-provided
        -- ([dcl.init.general]/8): the mark of its padding bits (`TExpr.padding .zero`); the zero-initialization of its
        -- scalars is the one before the list (`zero`, `Env.zeroOutside`)
        let pad (is : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
          if copyList && !ci.aggregate && !ci.userDefault then (path, .padding .zero) :: is else is
        pad <$> (if ci.userCtors then do
          -- default-initialization calls the default constructor, selected by overload
          -- resolution with no arguments ([dcl.init.general]/7, [over.match.ctor]/1)
          let c ← defaultCtor env ci
          if copyList && c.explicit then err env "copy-list-initialization selects an explicit constructor"
          -- [namespace.udecl]/13: a default constructor the class inherits
          -- S65: copy-initialized from {} (`copyList`), value-initialized: by a user-provided default constructor,
          -- default-initialized without zero-initialization ([dcl.init.general]/9.1; `Env.markUninit`)
          let mark (one : List (List Nat × TExpr)) : List (List Nat × TExpr) := if copyList then env.markUninit ty path one else one
          if c.inh.isSome then do
            let one : List (List Nat × TExpr) := [(path, ← inheritExpr env ci c [] .unset)]
            pure (mark (if sub then asBaseInits ci path one else one))
          else if c.inlined then members env fuel ci path false sub
          else
            let one : List (List Nat × TExpr) := [(path, .ctor id c.fn [] .unset)]
            pure (mark (if sub then asBaseInits ci path one else one))
        -- an aggregate copy-initialized from {} copy-initializes its members from {}
        else do
          let r ← members env fuel ci path (copyList && ci.aggregate) sub
          -- [class.default.ctor]/2, [dcl.fct.def.delete]/2: the implicit default constructor of a base
          -- class subobject, which does not initialize its virtual base classes, may still be deleted
          -- by one of them
          if sub && ci.defaultDeleted then err env (withReason "the default constructor of the class is deleted" (env.defaultText (.classT ci.id))) else pure r)
    | _ => pure []
where
  /-- The members of the object of class `ci` at `path`, initialized by its implicitly
  declared or defaulted default constructor ([class.default.ctor]/4, [class.base.init]/9): for a most
  derived object its virtual base class subobjects first, not for a base class subobject (`sub`,
  [class.base.init]/7, /15). -/
  members (env : Env) (fuel : Nat) (ci : ClassInfo) (path : List Nat) (copyList : Bool := false) (sub : Bool := false) :
      Except Err (List (List Nat × TExpr)) :=
    -- the implicitly defined default constructor is a member of its class; aggregate
    -- initialization happens where it is ([dcl.init.aggr]/1, note)
    let env := if copyList then env else env.memberCtx ci.id
    -- [class.base.init]/9: a variant member without a default member initializer is not
    -- initialized; with `copyList`, a union whose members have none copy-initializes its first
    -- from `{}` ([dcl.init.aggr]/6)
    if ci.isUnion then
      match ci.members.zipIdx.find? (·.1.hasInit) with
      | some (_, k) => memberDefault env fuel ci path k copyList
      | none => if copyList && !ci.members.isEmpty then memberDefault env fuel ci path 0 copyList else pure []
    else do
    -- [except.ctor]/3: each subobject, once initialized, is known to be initialized
    let parts ← ci.members.zipIdx.mapM fun (_, k) => do
      pure ((← memberDefault env fuel ci path k copyList) ++ env.memberDone ci path k)
    -- [class.base.init]/15: the virtual base class subobjects first, each default-initialized as a
    -- base class subobject, which the class's constructor initializes ([class.protected]/1)
    let vparts ← if sub then pure none else do
      let vs ← ci.vinit.flatMapM fun v => do
        pure ((← dmiInits { env with subobject := some (v, ci.id) } fuel (.classT v) (path ++ ci.vbasePath v) false true) ++
          env.doneAt (path ++ ci.vbasePath v) (.classT v) false)
      pure (some vs)
    -- a default constructor that is not trivial records the object's construction states; aggregate
    -- initialization from `{}` (`copyList`) runs no constructor
    if !copyList && !ci.trivialDefault then pure (withStates ci path parts vparts ++ [(path, .setState .constructed [[]])])
    else pure (withDynamic ci path parts vparts)
  /-- Member `k` of the object of class `ci` at `path`, without an initializer of its own: from
  its default member initializer if it has one ([dcl.init.aggr]/6, [class.base.init]/9),
  else as `dmiInits` says. -/
  memberDefault (env : Env) (fuel : Nat) (ci : ClassInfo) (path : List Nat) (k : Nat) (copyList : Bool := false) :
      Except Err (List (List Nat × TExpr)) :=
    match ci.members[k]? with
    | none => pure []
    -- the place of a virtual base class: the most derived object's constructor initializes it
    | some m => if m.virt then pure [] else
      -- a constructor of the class initializes its base class subobject
      let env := if m.base && !copyList then { env with subobject := some ((m.baseCls.getD ci.id), ci.id) } else env
      if m.dmiTemp then err env "a default member initializer that binds a reference member to a temporary is used"
      else if m.hasInit then
        match m.dmi with
        -- [class.mem.general]/12: the default member initializers of a class are not used
        -- before the class has them all (policy for CWG 2335)
        | none => err env s!"the default member initializer of '{m.name}' is used before the end of its class"
        | some inits =>
          let mp := path ++ [k]
          let one := inits.map fun (q, e) =>
            (mp ++ q, match e with
              | .inThis p x => .inThis (mp ++ p) x
              | .fullStart => .fullStart
              | .fullEnd => .fullEnd
              -- S83: the marks beside the steps, no expressions: S65's (before S83 wrapped, so the reference's machine
              -- stopped on it, "a step of construction outside an initialization") and S83's
              | .uninit t => .uninit t
              | .padding z => .padding z
              | x => .inThis path x)
          -- [intro.execution]/5: used by a constructor, a full-expression of its own; by aggregate
          -- initialization (`copyList`), part of the enclosing one
          pure (if copyList then one else fullExpr path one)
      else dmiInits env fuel m.ty (path ++ [k]) copyList m.base

/-- Without the line of an error's message. -/
def stripLine (e : String) : String :=
  match e.splitOn ": " with
  | _ :: rest@(_ :: _) => ": ".intercalate rest
  | _ => e

/-- The paths, in a most derived object of class `d`, of the base class subobjects along the way `w` of an
inherited constructor (`Inherited.ways`): each step a base-specifier of the class reached, through a virtual
base class to the most derived object's subobject of it (`ClassInfo.vbasePath`, [class.mi]/4). The last is
the subobject of the constructor's class. -/
def Env.inheritPath (env : Env) (d : ClassInfo) (w : List Nat) : Option (List (List Nat)) :=
  go 1000 d [] w
where
  go : Nat → ClassInfo → List Nat → List Nat → Option (List (List Nat))
    | 0, _, _, _ => none
    | _, _, _, [] => some []
    | fuel + 1, x, p, j :: rest => do
      let (b, _) ← x.bases[j]?
      let bi ← env.cls? b
      let q := if x.virtualBases.contains j then d.vbasePath b else p ++ [j]
      pure (q :: (← go fuel bi q rest))

/-- The length of the longest chain of base classes below class `c`: greater than each base class's
(`Overload.CtorOrigin.height`). -/
def Env.height (env : Env) : Nat → ClassId → Nat
  | 0, _ => 0
  | fuel + 1, c => match env.cls? c with
    | some ci => (ci.bases.map fun (b, _) => env.height fuel b + 1).foldl max 0
    | none => 0

/-- [class.inhctor.init]/1: "initialization proceeds as if a defaulted default constructor were used to
initialize the `D` object and each base class subobject from which the constructor was inherited, except
that the `B` subobject is initialized by the inherited constructor if the base class subobject were to be
initialized as part of the `D` object": the initializations of the object of class `ci` at `path` in an
object of class `d` (`d` itself at `[]`), as `dmiInits.members` says, its construction states included,
except that the base class subobject at `tgt` is initialized by `call` (`TExpr.inherited`) and those at
`ways` as this says of them; a most derived object's virtual base class subobjects first, not a base class
subobject's (`sub`, [class.base.init]/7, /15). The defaulted default constructors are not deleted for the
parts they initialize so ([class.default.ctor]/2; the example's `D2 f(1.0)`: a member of a class without
a default constructor). -/
def inheritInits (env : Env) (fuel : Nat) (d ci : ClassInfo) (path : List Nat) (sub : Bool)
    (ways : List (List Nat)) (tgt : List Nat) (call : TExpr) : Except Err (List (List Nat × TExpr)) :=
  match fuel with
  | 0 => err env "initializer nested too deeply"
  | fuel + 1 => do
    -- the defaulted default constructor is a member of its class
    let env := env.memberCtx ci.id
    let exempt (q : List Nat) : Bool := q == tgt || ways.contains q
    if ci.dtorBlocked || ci.defaultBlocked.any (fun k => !exempt (path ++ [k])) ||
        ci.defaultBlockedV.any (fun v => !exempt (d.vbasePath v)) then
      err env s!"the inherited constructor initializes the other parts of '{ci.name}' as its defaulted default constructor would, which is deleted for them ([class.inhctor.init]/1, [class.default.ctor]/2)"
    else
    -- the subobject of class `b` at `p`: by the inherited constructor, as a base class subobject if `b`
    -- has virtual base classes; on a way, as this says; otherwise as the defaulted default constructor
    -- would, by `other`
    let special (env : Env) (b : ClassId) (p : List Nat) (other : Except Err (List (List Nat × TExpr))) :
        Except Err (List (List Nat × TExpr)) :=
      match env.cls? b with
      | none => err env "internal: the class of a base class subobject"
      | some bi =>
        if p == tgt then pure [(p, if bi.vinit.isEmpty then call else .asBase call)]
        else if ways.contains p then inheritInits env fuel d bi p true ways tgt call
        else other
    -- [except.ctor]/3: each subobject, once initialized, is known to be initialized
    let parts ← ci.members.zipIdx.mapM fun (m, k) => do
      let one ← match m.base, m.virt, m.baseCls with
        | true, false, some b =>
          special { env with subobject := some (b, ci.id) } b (path ++ [k]) (dmiInits.memberDefault env fuel ci path k)
        | _, _, _ => dmiInits.memberDefault env fuel ci path k
      pure (one ++ env.memberDone ci path k)
    let vparts ← if sub then pure none else do
      let vs ← ci.vinit.flatMapM fun v => do
        let p := path ++ ci.vbasePath v
        let venv := { env with subobject := some (v, ci.id) }
        pure ((← special venv v p (dmiInits venv fuel (.classT v) p false true)) ++ env.doneAt p (.classT v) false)
      pure (some vs)
    pure (withStates ci path parts vparts ++ [(path, .setState .constructed [[]])])

/-- [dcl.init.general]/7. -/
def Env.constDefault (env : Env) : Ty → Bool
  | .basic .nullptrT => true
  | .classT id => ((env.cls? id).map (·.constDefault)).getD false
  | .array _ e _ => env.constDefault e
  | _ => false

/-- Default-initialization of an object of the type calls a deleted constructor. -/
def Env.defaultDeleted (env : Env) : Ty → Bool
  | .classT id => ((env.cls? id).map (·.defaultDeleted)).getD false
  | .array _ e _ => env.defaultDeleted e
  | _ => false

/-- Whether an object of the type can be copy-initialized from `{}` ([dcl.init.aggr]/6). -/
def Env.emptyListOk (env : Env) : Ty → Bool
  | .ref .. => false
  | .classT id => ((env.cls? id).map (·.emptyListOk)).getD false
  | .array _ e _ => env.emptyListOk e
  | _ => true

/-- The type with every array level const-qualified: a member of a const object. -/
def constArray : Ty → Ty
  | .array _ e n => .array true (constArray e) n
  | t => t

def arrayConst : Ty → Bool
  | .array c _ _ => c
  | _ => false

/-- [basic.type.qualifier]/1, /3: whether an object declared with the top-level const `c` and the type `t` is a
const object: of a const-qualified type, or of an array type whose elements are const (the parser puts an
array's const in its elements, at every level); a reference is not an object ([dcl.ref]/1). -/
def constObject (c : Bool) : Ty → Bool
  | .ref .. => false
  | t@(.array ..) => arrayConst t
  | _ => c

/-- `env` with the complete object `o` recorded as a const object if `isConst` (`Program.constObjs`). -/
def Env.markConst (env : Env) (o : Obj) (isConst : Bool) : Env :=
  if isConst then { env with constObjs := o :: env.constObjs } else env

/-- The type an unscoped enumeration promotes to: [conv.prom]/3 when its underlying type
is not fixed, /4 when it is. -/
def enumPromoted (t : Target) (i : EnumInfo) : Basic :=
  if i.fixed then promote t i.underlying
  else ([Basic.int, .uint, .long, .ulong, .llong, .ullong].find? fun b =>
    b.represents t i.lo && b.represents t i.hi).getD .ullong

/-- A prvalue of unscoped enumeration type after integral promotion; anything else as is. -/
def promoteEnum (env : Env) (r : R) : R :=
  match r.ty with
  | .enumT id =>
    match env.enum? id with
    | some i =>
      if i.isScoped then r
      else
        let p := enumPromoted env.target i
        { e := toInt p i.underlying r.e, ty := .basic p, cat := .prvalue }
    | none => r
  | _ => r

/-- S82: the policy limit on the width of a bit-field (DESIGN.md component 1): from 128 bits on, the Itanium C++ ABI's T' would be
a 128-bit integer type, which Clang on x86-64 Linux does not take (alignment 8) and GCC and Clang on arm64 Darwin do (alignment
16); narrower bit-fields are laid out alike by both on both targets (probed by S82). -/
def wideLimit : Nat := 128

/-- [conv.prom]/5: a converted bit-field of integral type promotes to `int` if `int` can
represent all its values, else to `unsigned int` if that can; otherwise, and for one of
enumeration type (/4, note), it promotes as any value of its type. -/
def bitPromote (env : Env) (r : R) : R :=
  match r.bit, r.ty with
  | some w, .basic b =>
    if r.cat != .prvalue || !b.isInteger then r else
    let t := env.target
    -- S82: the values of a bit-field wider than its type are its type's ([class.bit]/1: the extra bits are padding bits), so
    -- they are counted by the width of its type (MODEL.md 14's S82 [I], docs/UNCLEAR.md)
    let w := min w (b.bits t)
    let signed := b.isSigned t
    let to : Option Basic :=
      if b == .bool || (signed && w ≤ Basic.int.bits t) || (!signed && w < Basic.int.bits t) then some .int
      else if !signed && w ≤ Basic.uint.bits t then some .uint else none
    match to with
    | some p => { e := toInt p b r.e, ty := .basic p, cat := .prvalue }
    | none => { r with bit := none }
  | _, _ => r

/-- Whether the dialect lets two different unscoped enumerations meet in an operator. -/
def mixedEnums (env : Env) (a b : EnumId) : Bool :=
  env.dialect.enumEnumConversion &&
  [a, b].all fun id => ((env.enum? id).map (!·.isScoped)).getD false

/-- The integer value of a prvalue of integer or enumeration type, with the type that
represents it. Scoped enumerations count only on request. -/
def intValue (env : Env) (r : R) (scopedToo : Bool := false) : Option (TExpr × Basic) :=
  match r.ty with
  | .basic b => if b.isInteger then some (r.e, b) else none
  | .enumT id =>
    match env.enum? id with
    | some i => if i.isScoped && !scopedToo then none else some (r.e, i.underlying)
    | none => none
  | _ => none

/-- The type with enumerations replaced by their underlying types ([dcl.enum]/6). -/
def Env.repr (env : Env) : Ty → Ty
  | .enumT id => .basic (((env.enum? id).map (·.underlying)).getD .int)
  | .array c t n => .array c (env.repr t) n
  | t => t

def asInt (env : Env) (r : R) : Except Err (TExpr × Basic) :=
  let r := promoteEnum env (bitPromote env (rvalue r))
  match r.ty with
  | .basic b => if b.isInteger then .ok (r.e, b) else err env s!"an integer is required, not {r.ty.describe}"
  | t => err env s!"an integer is required, not {t.describe}"

/-- An operand of arithmetic or unscoped enumeration type, the latter promoted. -/
def asArith (env : Env) (r : R) : Except Err (TExpr × Basic) :=
  let r := promoteEnum env (bitPromote env (rvalue r))
  match r.ty with
  | .basic b => if b.isArith then .ok (r.e, b) else err env s!"an arithmetic operand is required, not {r.ty.describe}"
  | t => err env s!"an arithmetic operand is required, not {t.describe}"

/-- [expr.arith.conv]/1: where the usual arithmetic conversions apply, an operand of
enumeration type and one of floating-point type make the expression ill-formed. -/
def enumAndFloat (env : Env) (a b : Ty) : Bool :=
  !env.dialect.enumFloatConversion &&
  match a, b with
  | .enumT _, .basic f | .basic f, .enumT _ => f.isFloating
  | _, _ => false


/-- Contextual conversion to bool, [conv.general]/4 with [conv.bool]. -/
def toBool (env : Env) (r : R) : Except Err TExpr :=
  let r := promoteEnum env (rvalue r)
  match r.ty with
  -- [dcl.init.general]/15: from std::nullptr_t in a direct-initialization, the value is false
  | .basic .nullptrT => .ok (.comma r.e (.intLit .bool 0))
  | .basic b =>
    if b.isInteger then .ok (toInt .bool b r.e)
    else if b.isFloating then .ok (.floatConv .bool b r.e)
    else err env "a condition must be convertible to bool"
  | .ptr _ _ => .ok (.ptrToBool r.e)
  -- [conv.bool]: the null member pointer value is false
  | .memPtr .. => .ok (.memPtrCmp true 0 r.e (.memPtr none) .unset)
  | _ => err env "a condition must be convertible to bool"

/-- Whether a pointer to `from` converts implicitly to a pointer to `to`: the same type
with at least the qualification ([conv.qual]), or to `void` ([conv.ptr]/2). -/
def ptrCompatible (toC : Bool) (to : Ty) (fromC : Bool) (from' : Ty) : Bool :=
  Overload.qualConv (.ptr fromC from') (.ptr toC to) ||
    -- [conv.ptr]/2: from a pointer to an object type only (S92: a pointer to function is none, [basic.compound]/3)
    ((toC || !fromC) && to == .basic .void && !(match from' with | .func .. => true | _ => false))

/-- An error that says the reference does not model a case is passed on; any other makes the
candidate not viable. -/
def viableOr {α : Type} (x : Except Err α) : Except Err (Option α) :=
  match x with
  | .ok v => .ok (some v)
  | .error e => if isNotYet e then .error e else .ok none

/-! Implicit conversion sequences of overload resolution ([over.best.ics]), formed from the types,
value categories and the classes; `Overload` compares them. They model the initialization of the
parameter ([over.best.ics.general]/1), but ignore what does not concern types: access, deletedness,
bit-fields bound to references ([over.best.ics.general]/2, [over.ics.ref]/4). The selected
function's arguments are then converted, which diagnoses those. Every overload resolution of the
subset goes through these and `Overload.best`: calls of functions and of member functions,
constructors, and assignment operators. -/

/-- [dcl.init.ref]/4: `t` is reference-related to `s`: similar ([conv.qual]/2) or a base class. -/
def Env.refRelated (env : Env) (t s : Ty) : Bool :=
  Overload.similar t s || (env.baseSteps s t).isSome

/-- [over.ics.scs]: the standard conversion of the expression `r`, after its Lvalue Transformation,
to the type `to`, not a class or a reference: its conversions in canonical order ([conv]), or none
if there is none ([over.best.ics.general]/11). As in copy-initialization, `std::nullptr_t` does not
convert to `bool` ([conv.bool]/1, [dcl.init.general]/15). -/
def stdSteps (env : Env) (to : Ty) (r : R) : Option (List Overload.Step) :=
  let src := (rvalue r).ty
  let t := env.target
  let one (c : Overload.Conv) : Option (List Overload.Step) := some [{ conv := c, src := src, dst := to }]
  -- [conv.prom]: the integral promotions of an integer; a converted bit-field promotes by /5, or
  -- by /6 if that does not apply, never by /2
  let intPromotes (b p : Basic) : Bool :=
    match r.bit with
    | some _ =>
      let pr := (bitPromote env (rvalue r)).ty
      if pr != src then pr == .basic p
      else [Basic.char8, .char16, .char32, .wchar].contains b && promote t b == p
    | none => promote t b == p
  if src == to then some [] else
  match to, src with
  | .basic .bool, .basic .nullptrT => none
  -- [conv.bool]: from arithmetic, unscoped enumeration, pointer and pointer to member types
  | .basic .bool, .basic b => if b.isArith then one (.boolConv false) else none
  | .basic .bool, .enumT id => if ((env.enum? id).map (·.isScoped)).getD true then none else one (.boolConv false)
  | .basic .bool, .ptr .. | .basic .bool, .memPtr .. => one (.boolConv true)
  | .basic p, .basic b =>
    if !(p.isArith && b.isArith) then none
    else if b.isInteger && intPromotes b p then one (.intProm .other)        -- [conv.prom]
    else if b == .float && p == .double then one .fpProm                     -- [conv.fpprom]
    else if p.isInteger && b.isInteger then one .intConv                     -- [conv.integral]
    else if p.isFloating && b.isFloating then one .fpConv                    -- [conv.double]
    else one .fpIntConv                                                      -- [conv.fpint]
  | .basic p, .enumT id =>
    match env.enum? id with
    | none => none
    | some i =>
      if i.isScoped || !p.isArith then none                                  -- [conv.integral]/1
      -- [conv.prom]/4: to the fixed underlying type, and to its promoted type
      else if i.fixed && p == i.underlying then one (.intProm .toUnderlying)
      else if i.fixed && p == promote t i.underlying then one (.intProm .toPromotedUnderlying)
      else if !i.fixed && p == enumPromoted t i then one (.intProm .other)   -- [conv.prom]/3
      else if p.isInteger then one .intConv else one .fpIntConv
  | .ptr tc tt, .ptr fc ft =>
    if Overload.qualConv src to then one .qual                               -- [conv.qual]
    else
      -- a pointer conversion keeping the qualification, then a qualification conversion
      let via (mid : Ty) (k : Overload.PtrConv) : Option (List Overload.Step) :=
        if !(tc || !fc) then none
        else some ({ conv := .ptrConv k, src := src, dst := mid } ::
          (if mid == to then [] else [{ conv := .qual, src := mid, dst := to }]))
      if tt == .basic .void && ft != .basic .void && !(match ft with | .func .. => true | _ => false) then
        via (.ptr fc (.basic .void)) .toVoid   -- [conv.ptr]/2 (S92: of an object pointer type only)
      else match ft, tt, env.baseSteps ft tt with
        | .classT d, .classT b, some _ => via (.ptr fc tt) (.toBase d b (env.above b))  -- [conv.ptr]/3
        | _, _, _ => none
  -- [conv.ptr]/1, [conv.mem]/1: a null pointer constant
  | .ptr .., .basic .nullptrT => one (.ptrConv .null)
  | .ptr .., _ => if r.zeroLit then one (.ptrConv .null) else none
  | .memPtr tcl _ _, .memPtr fcl fc ft =>
    if Overload.qualConv src to then one .qual
    -- [conv.mem]/2: to a pointer to member of a complete class derived from the class, of the same
    -- type, then a qualification conversion ([conv.qual])
    else if tcl != fcl && env.view.derived tcl fcl && (env.cls? tcl).isSome then
      let mid := Ty.memPtr tcl fc ft
      if Overload.qualConv mid to then
        some ({ conv := .memPtrConv (.toDerived fcl tcl (env.above tcl)), src := src, dst := mid } ::
          (if mid == to then [] else [{ conv := .qual, src := mid, dst := to }]))
      else none
    else none
  | .memPtr .., .basic .nullptrT => one (.memPtrConv .null)
  | .memPtr .., _ => if r.zeroLit then one (.memPtrConv .null) else none
  | _, _ => none

/-- The user-defined conversion sequences a context considers ([over.best.ics.general]/4): to the
class `x`, of `r`, binding `ref` if the parameter is a reference. -/
abbrev UserConvs := ClassId → R → Option Overload.Binding → Except Err (Option Overload.Ics)

/-- Where [over.best.ics.general]/4 or /8 allows no user-defined conversion sequence. -/
def noUser : UserConvs := fun _ _ _ => pure none

/-- [over.best.ics.general]/6, /7: the implicit conversion sequence of the expression `r` to a
parameter of type `pt`, not a reference: for a class, the identity from the class, a derived-to-base
Conversion from a class derived from it, or one of the user-defined conversions `user` considers,
from any other type, another class included ([over.ics.user]; the subset has no conversion
functions); otherwise a standard conversion sequence. -/
def icsValueWith (user : UserConvs) (env : Env) (pt : Ty) (r : R) (ref : Option Overload.Binding := none) :
    Except Err (Option Overload.Ics) :=
  -- S92, [over.over]/1: an argument designating an overload set, resolved for the parameter type
  match ovlSelect pt r with
  | none => pure none
  | some r =>
  let src := (rvalue r).ty
  match pt with
  | .classT x =>
    if src == pt then pure (some (.std { src := pt, ref := ref }))
    else match src, env.baseSteps src pt with
      | .classT d, some _ => pure (some (.std { src := src, steps := [{ conv := .derivedToBase d x (env.above x), src := src, dst := pt }], ref := ref }))
      | _, _ => user x r ref
  | _ => pure ((stdSteps env pt r).map fun st => .std { src := src, steps := st, ref := ref })

/-- [over.ics.ref]: the implicit conversion sequence of `r` to a parameter of type reference to
`c t`, an rvalue reference with `rv` ([dcl.init.ref]/5). Bound directly to a reference-compatible
expression: for an lvalue reference an lvalue, or an rvalue for a reference to const; for an rvalue
reference an rvalue: a derived-to-base Conversion, the identity, or a qualification conversion (/1).
An lvalue reference to non-const binds nothing else (/3), nor does an rvalue reference bind to an
expression of a reference-related type ([dcl.init.ref]/5.4.4, /5.4.3); otherwise the sequence
converts the expression to the referenced type, for a temporary (/2). A bit-field counts as an
lvalue of its type (/4). -/
def icsRefWith (user : UserConvs) (env : Env) (c : Bool) (t : Ty) (r : R) (rv : Bool := false) :
    Except Err (Option Overload.Ics) :=
  -- S92, [over.over]/1: an argument designating an overload set, resolved for the parameter type
  match ovlSelect (.ref c t rv) r with
  | none => pure none
  | some r =>
  let s := r.ty
  let bind (toRv : Bool) : Overload.Binding := { const := c, ty := t, rvalueRef := rv, toRvalue := toRv }
  -- S92, [dcl.init.ref]/5.1, /5.3.1: a function lvalue binds an lvalue reference and an rvalue reference to its type directly
  -- (an lvalue: [over.ics.rank]/3.2.4 tells them apart, `Overload.functionRule`)
  let fnLvalue := match s with | .func .. => r.cat == Cat.lvalue | _ => false
  let direct : Option (List Overload.Step) :=
    if Overload.qualConv (.ptr r.const s) (.ptr c t) then
      some (if s == t then [] else [{ conv := .qual, src := s, dst := t }])
    else match s, t, env.baseSteps s t with
      | .classT d, .classT b, some _ =>
        if c || !r.const then some [{ conv := .derivedToBase d b (env.above b), src := s, dst := t }] else none
      | _, _, _ => none
  match direct with
  | some steps =>
    if fnLvalue then pure (some (.std { src := s, steps := steps, ref := some (bind false) }))
    else if rv then
      if r.cat != .lvalue then pure (some (.std { src := s, steps := steps, ref := some (bind true) })) else pure none
    else if r.cat == .lvalue then pure (some (.std { src := s, steps := steps, ref := some (bind false) }))
    else if c then pure (some (.std { src := s, steps := steps, ref := some (bind true) }))
    else pure none
  | none =>
    if rv then (if env.refRelated t s then pure none else icsValueWith user env t r (some (bind true)))
    else if !c then pure none else icsValueWith user env t r (some (bind true))

/-- The implicit conversion sequence of `r` to a parameter of type `pt`, a reference or not. -/
def icsArgWith (user : UserConvs) (env : Env) (pt : Ty) (r : R) : Except Err (Option Overload.Ics) :=
  match pt with
  | .ref c t rv => icsRefWith user env c t r rv
  | _ => icsValueWith user env pt r

/-- How a class object is being initialized, for the constructors that are candidates. -/
inductive InitCtx where
  | direct | copy | default
  /-- list-initialization, direct or copy ([over.match.list]/1) -/
  | list : Bool → InitCtx
  deriving BEq

/-- The outcome of overload resolution ([over.match.general]/3): no viable function, the best one
(by its index), or viable functions none of which is better than all the others. -/
inductive Choice where
  | none
  | best (k : Nat)
  | ambiguous

/-- Overload resolution among `n` candidates given the implicit conversion sequences of each
viable one ([over.match.viable], [over.match.best.general]/2, /3): the tournament of `Overload`,
whose result `Formal/Overload.lean` proves to be the viable function better than every other. -/
def choose (viable : List (Nat × List Overload.Ics)) : Choice :=
  let icsOf (i : Nat) : List Overload.Ics := ((viable[i]?).map (·.2)).getD []
  match Overload.best (fun i j => Overload.betterFunction (icsOf i) (icsOf j)) (List.range viable.length) with
  | some i => match viable[i]? with
    | some (k, _) => .best k
    | none => .none
  | none => if viable.isEmpty then .none else .ambiguous

/-- The constructors of class `ci` that are candidates for `n` arguments ([over.match.ctor]/1,
[over.match.copy]/1, [over.match.list]/1): all of them, but only the non-explicit ones in a
copy-initialization; an implicitly deleted one is a candidate ([class.copy.ctor]/10, note); with
their indices, those with `n` parameters only, since the subset's constructors have no default
arguments ([over.match.viable]/2). The constructors the class inherits are among them ([namespace.udecl]/13),
but not, for one argument, one whose first parameter is a reference to a class related to its own class and
to the class constructed ([over.match.funcs.general]/9, `Inherited.exclSingle`). -/
def ctorCands (ci : ClassInfo) (n : Nat) (ctx : InitCtx) : List (CtorInfo × Nat) :=
  ci.ctors.zipIdx.filter fun (c, _) => c.params.length == n && (ctx != .copy || !c.explicit) &&
    !(n == 1 && (c.inh.map (·.exclSingle)).getD false) &&
    -- S91: a defaulted move constructor defined as deleted is excluded in all contexts ([over.match.funcs.general]/9)
    !(c.move && c.defaulted && c.deleted)

/-- [over.match.best.general]/3 among viable constructors: as `choose`, with the tie-breaker between a
constructor of a class and one of its base class (`Overload.betterCtor`), which only inherited
constructors carry a class for (`Inherited.tie`): one of the class's own constructors with the same
parameters as an inherited one corresponds to it and hides it ([namespace.udecl]/11), so the tie-breaker
can only decide between two inherited ones. -/
def chooseCtorOf (viable : List (Nat × List Overload.Ics × Option Overload.CtorOrigin)) : Choice :=
  let candOf (i : Nat) : List Overload.Ics × Option Overload.CtorOrigin := ((viable[i]?).map (·.2)).getD ([], none)
  match Overload.best (fun i j => Overload.betterCtor (candOf i) (candOf j)) (List.range viable.length) with
  | some i => match viable[i]? with
    | some (k, _) => .best k
    | none => .none
  | none => if viable.isEmpty then .none else .ambiguous

/-- [over.match.ctor], [over.match.copy], [over.match.list] (its second phase: the subset has no
initializer-list constructors): overload resolution among the constructors of class `ci` for `n`
arguments, `ics pt i` forming the implicit conversion sequence of argument `i` to a parameter of type
`pt` (none: the candidate is not viable, [over.match.viable]/4). Deletedness, access and an explicit
constructor chosen in copy-list-initialization do not affect the choice ([over.best.ics.general]/2,
note; [over.match.list]/1, note); `selectCtor` checks them. -/
def chooseCtor (ci : ClassInfo) (n : Nat) (ctx : InitCtx)
    (ics : Ty → Nat → Except Err (Option Overload.Ics)) : Except Err Choice := do
  let tried ← (ctorCands ci n ctx).mapM fun (c, k) => do
    let s ← c.params.zipIdx.mapM fun (pt, i) => ics pt i
    pure (k, s.mapM id, c.inh.map (·.tie))
  pure (chooseCtorOf (tried.filterMap fun (k, o, t) => o.map (k, ·, t)))

/-- [over.ics.user], [over.match.copy]: the user-defined conversion sequence of `r` to class `x` by a
converting constructor, its argument by standard conversions only ([over.best.ics.general]/4), with
the second standard conversion sequence the identity, binding `ref` if the parameter is a reference
([over.ics.user]/2); the ambiguous conversion sequence where no viable constructor is best
([over.best.ics.general]/12). -/
def userByCtor (env : Env) : UserConvs := fun x r ref =>
  match env.cls? x with
  | none => pure none
  | some ci => do
    match ← chooseCtor ci 1 .copy (fun pt _ => icsArgWith noUser env pt r) with
    | .best k => pure (some (.user (.ctor x k) { src := .classT x, ref := ref }))
    | .ambiguous => pure (some .ambiguous)
    | .none => pure none

def icsValue (env : Env) (pt : Ty) (r : R) (ref : Option Overload.Binding := none) : Except Err (Option Overload.Ics) :=
  icsValueWith (userByCtor env) env pt r ref

def icsRef (env : Env) (c : Bool) (t : Ty) (r : R) (rv : Bool := false) : Except Err (Option Overload.Ics) :=
  icsRefWith (userByCtor env) env c t r rv

def icsArg (env : Env) (pt : Ty) (r : R) : Except Err (Option Overload.Ics) :=
  icsArgWith (userByCtor env) env pt r

/-- The argument of the constructor selected to copy the glvalue `r` of class `X` or of a class
derived from it: a reference bound directly to it or to its base class subobject ([dcl.init.ref]/5).
[I] Another parameter, which only a constructor by a user-defined conversion of the object or one
taking a base class by value would have, is not in the reference yet. -/
def copyArg (env : Env) (pt : Ty) (r : R) : Except Err TExpr :=
  match pt with
  | .ref c t _ =>
    if r.bit.isNone && (c || !r.const) && (r.ty == t || (env.baseSteps r.ty t).isSome) then do
      pure (.addr (← env.asBase t r).e)
    else err env "a copy by a constructor whose parameter does not bind to the object is not in the reference yet"
  | _ => err env "a copy by a constructor whose parameter does not bind to the object is not in the reference yet"

/-- The initialization of an object of class `id` from the glvalue or prvalue `r` of class `id` or of a
class derived from it ([dcl.init.general]/16.6): a prvalue of the class initializes the object itself
(/16.6.1); otherwise overload resolution among the constructors with `r` as the argument, the
explicit ones only in a direct-initialization ([over.match.ctor]/1, /16.6.2.1), and the selected one
must be usable ([over.match.general]/4); a trivial copy constructor copies the cells
([class.copy.ctor]/11). A prvalue of a derived class is materialized first ([conv.rval]). -/
def copyFrom (env : Env) (id : ClassId) (r : R) (direct : Bool) : Except Err TExpr :=
  match env.cls? id with
  | none => err env "the class is incomplete here"     -- [conv.lval]/1
  | some ci =>
    if r.cat == .prvalue && r.ty == .classT id then .ok r.e
    else do
      let r := if r.cat == .prvalue then { r with e := tempOf r.const r.ty r.e, cat := .xvalue } else r
      match ← chooseCtor ci 1 (if direct then .direct else .copy) (fun pt _ => icsArg env pt r) with
      | .none => err env "no constructor of the class can copy this object"
      | .ambiguous => err env "the choice of constructor is ambiguous"                 -- [over.match.best.general]/3
      | .best k =>
        let some c := ci.ctors[k]? | err env "internal: the selected constructor"
        if c.deleted then err env (withReason "the selected constructor is deleted" c.deleteText)               -- [dcl.fct.def.delete]/2
        else if !env.ctorAccessOk ci c then err env (ctorAccessMessage c)
        else match c.params with
          | [pt] =>
            if c.inh.isSome then do inheritExpr env ci c [← copyArg env pt r] .unset
            else if c.inlined then do pure (.load (.classT id) (← env.asBase (.classT id) r).e)
            else do pure (.ctor id c.fn [← copyArg env pt r] .unset)
          | _ => err env "internal: a copy by a constructor"

/-- S91: the constructor overload resolution selects to initialize an object of class `ci` from the glvalue `r` of the class,
in a direct-initialization ([over.match.ctor]/1), as `copyFrom` selects it, if one is best: for [class.copy.ctor]/10's and
/12's "the constructor selected to copy/move" a subobject. -/
def selectedCtor (env : Env) (ci : ClassInfo) (r : R) : Except Err (Option CtorInfo) := do
  match ← chooseCtor ci 1 .direct (fun pt _ => icsArg env pt r) with
  | .best k => pure ci.ctors[k]?
  | _ => pure none


/-- [conv.mem]/2: the pointer to member `e` of class `b` converted to a pointer to member of the class
`d` derived from it, which is complete, along the path of base-specifiers from `d` to its base class
subobject of class `b`: ill-formed if `b` is a transitively virtual ([class.mi]/4), an ambiguous or,
unless `anyAccess` (a cast in C-style or functional notation, [expr.cast]/4), an inaccessible base class
of `d` ([class.access.base]/4). The order of the checks is that of `static_cast` to a pointer to a
derived class ([expr.static.cast]/10). -/
def Env.memPtrToDerived (env : Env) (d b : ClassId) (e : TExpr) (anyAccess : Bool := false) : Except Err TExpr :=
  if (env.cls? d).isNone then err env "the class is incomplete here"
  else if env.view.transitivelyVirtual d b then
    err env "a conversion of a pointer to member to a derived class from a virtual base class or a base class of one"
  else do
    let p ← env.basePath d b
    if !anyAccess && !env.baseOk b d then err env "the base class is inaccessible here"
    else pure (.memPtrConv d p e)

/-- Whether two classes are one a base class of the other, between which the subset does not
convert yet. -/
def Env.related (env : Env) : Ty → Ty → Bool
  | .classT a, .classT b => a != b && (env.reaches a b || env.reaches b a)
  | .ptr _ a, .ptr _ b => env.related a b
  | _, _ => false

/-- Standard conversion of an expression to a type, as in copy-initialization
([dcl.init.general]/15, [conv]); for a class only the copy of an object of the class. -/
def convertStd (env : Env) (to : Ty) (r : R) : Except Err TExpr :=
  -- S92, [over.over]/1: an argument designating an overload set, resolved for the target type
  match env.resolveOvl to r with
  | .error e => .error e
  | .ok r =>
  let r' := rvalue r
  match to, r'.ty with
  -- [dcl.init.general]/15: std::nullptr_t becomes bool only in a direct-initialization
  | .basic .bool, .basic .nullptrT => err env "std::nullptr_t converts to bool only in a direct-initialization"
  | .basic .bool, _ => toBool env r
  | .basic tb, .basic fb =>
    -- [conv.integral], [conv.fpprom], [conv.double], [conv.fpint]
    if tb.isArith && fb.isArith then .ok (toArith tb fb r'.e)
    else if tb == .nullptrT && fb == .nullptrT then .ok r'.e
    else err env s!"cannot convert {r'.ty.describe} to {to.describe}"
  | .ptr tc tt, .ptr fc ft =>
    if ptrCompatible tc tt fc ft then .ok r'.e
    else match env.baseSteps ft tt, ft, tt with
      -- [conv.ptr]/3: to a pointer to an accessible base class, with the qualification ([conv.qual])
      | some _, .classT d, .classT b =>
        if !(tc || !fc) then err env s!"cannot convert {r'.ty.describe} to {to.describe}"
        else do
          let p ← env.basePath d b
          if !env.baseOk b d then err env "the base class is inaccessible here"
          else .ok (.upcast d p r'.e)
      | _, _, _ => err env s!"cannot convert {r'.ty.describe} to {to.describe}"
  | .ptr _ _, .basic .nullptrT => .ok .nullPtr                      -- [conv.ptr]/1
  -- [conv.qual] for a pointer to member; [conv.mem]/1: a null pointer constant
  | .memPtr tcl tc tt, .memPtr fcl fc ft =>
    if tcl == fcl && tt == ft && (tc || !fc) then .ok r'.e
    -- [conv.mem]/2: to a pointer to member of a class derived from the class, then [conv.qual]
    else if tcl != fcl && env.view.derived tcl fcl && tt == ft && (tc || !fc) then env.memPtrToDerived tcl fcl r'.e
    else err env s!"cannot convert {r'.ty.describe} to {to.describe}"
  | .memPtr .., .basic .nullptrT => .ok (.memPtr none)
  | .memPtr .., .basic _ =>
    if r.zeroLit then .ok (.memPtr none)
    else err env s!"cannot convert {r'.ty.describe} to {to.describe}"
  | .ptr _ _, .basic _ =>
    if r.zeroLit then .ok .nullPtr                                  -- [conv.ptr]/1
    else err env s!"cannot convert {r'.ty.describe} to {to.describe}"
  | .classT a, .classT b =>
    -- copy-initialization from an object of the same class or of a derived class: the constructors,
    -- with the object as the argument ([dcl.init.general]/16.6.2.1, [over.match.ctor])
    if a == b || (env.baseSteps r'.ty to).isSome then copyFrom env a r false
    else err env "cannot convert between different classes"
  | .enumT a, .enumT b =>
    if a == b then .ok r'.e else err env "cannot convert between different enumeration types"
  -- [conv.integral]/1: only an unscoped enumeration converts to an integer type
  | .basic tb, .enumT _ =>
    match intValue env r' with
    | some (e, u) => if tb.isArith then .ok (toArith tb u e) else err env "cannot convert an enumeration to this type"
    | none => err env "a scoped enumeration does not convert implicitly"
  | _, _ => err env s!"cannot convert {r'.ty.describe} to {to.describe}"


/-- Whether class `id` is polymorphic ([class.virtual]/1: it declares or inherits a virtual function),
which its table of final overriders says. -/
def Env.polymorphic (env : Env) (id : ClassId) : Bool := ((env.cls? id).map (!·.virtuals.isEmpty)).getD false

/-- `dynamic_cast<T>(v)` for a pointer type `T` ([expr.dynamic.cast]), `v` analyzed as `r`: `T` is a
pointer to a complete class type or to cv void (/1); `v`, converted to a prvalue ([basic.lval]/6), a
pointer to a complete class type (/2); the cast does not cast away constness (/1, [expr.const.cast]/6).
To the same class (/3) or to a base class (/4: "equivalent to `B* bp = dp;`"), the implicit conversion
([conv.qual], [conv.ptr]/3), ill-formed for an ambiguous or an inaccessible base class; otherwise the
operand's class is polymorphic (/5) and the run-time check is the machine's (`TExpr.dynCast`, /6 to /10). -/
def dynCast (env : Env) (to : Ty) (r : R) : Except Err R :=
  let pr := rvalue r
  let badT : Except Err R :=
    err env "the type of a dynamic_cast is not a pointer or reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)"
  let badV : Except Err R :=
    err env "the operand of a dynamic_cast to a pointer type is not a prvalue of a pointer to a complete class type ([expr.dynamic.cast]/2)"
  let notPoly : Except Err R :=
    err env "the operand of a dynamic_cast is not a pointer to a polymorphic class ([expr.dynamic.cast]/5)"
  match to with
  | .ptr tc tt =>
    if !(match tt with
        | .classT _ => env.complete tt
        | .basic .void => true
        | _ => false) then badT
    else match pr.ty with
      | .ptr fc (.classT d) =>
        if !env.complete (.classT d) then badV
        else if fc && !tc then err env "a dynamic_cast cannot cast away constness ([expr.dynamic.cast]/1)"
        else match tt with
          | .classT c =>
            -- /3, /4: the implicit conversion of `B* bp = dp;`, on the operand the machine checks (S75, `TExpr.dynCheck`:
            -- [expr.dynamic.cast]/7, [basic.life]/7's dynamic_cast bullet)
            if c == d || (env.baseSteps (.classT d) tt).isSome then do
              let e ← convertStd env to { pr with e := .dynCheck d false pr.e }
              pure { e := e, ty := to, cat := .prvalue }
            else if !env.polymorphic d then notPoly
            else pure { e := .dynCast d (some c) pr.e, ty := to, cat := .prvalue }
          | _ => if !env.polymorphic d then notPoly else pure { e := .dynCast d none pr.e, ty := to, cat := .prvalue }
      | _ => badV
  | _ => badT

/-- The type of the innermost elements of an array type, or the type itself. -/
def scalarOf : Ty → Ty
  | .array _ t _ => scalarOf t
  | t => t

/-- S64: an array delete expression's static type of the elements without their cv-qualifiers ([expr.delete]/10's note; the
subset puts an array's const in its elements, at every level). -/
def unqualElem : Ty → Ty
  | .array _ t n => .array false (unqualElem t) n
  | t => t

/-- [dcl.array]/1: an array bound is greater than zero. [dcl.ref]/5: no references to

references, arrays of references or pointers to references; /1: no reference to void. -/
def checkTy (env : Env) : Ty → Except Err Unit
  | .array _ t n =>
    if n == 0 && !env.dialect.zeroLengthArray then err env "an array bound must be greater than zero"
    else match t with
      | .ref .. => err env "an array of references"
      -- S93: reachable through a typedef-name of function type (`F a[2];`)
      | .func .. => err env "the element type of an array shall not be a function type ([dcl.array]/4)"
      | _ => checkTy env t
  | .ptr _ (.ref ..) => err env "a pointer to a reference"
  | .ptr _ t => checkTy env t
  | .ref _ (.ref ..) _ => err env "a reference to a reference"
  | .ref _ (.basic .void) _ => err env "a reference to void"
  | .ref _ t _ => checkTy env t
  -- [dcl.mptr]/4: not to a member of reference type or to void
  | .memPtr _ _ (.ref ..) => err env "a pointer to a member of reference type"
  | .memPtr _ _ (.basic .void) => err env "a pointer to member of type void"
  | .memPtr _ _ t => checkTy env t
  | _ => pure ()

/-- S93: the message for a cast to a function type, which none of the casts converts to: [expr.static.cast]/6 ("No other
conversion can be performed using static_cast"; /4's `T t(E);` declares no variable of a function type), [expr.dynamic.cast]/1,
[expr.const.cast]/1, and for the cast notation, and the functional notation with one expression ([expr.type.conv]/2), none of
the conversions [expr.cast]/4 lists. -/
def funcCastMsg : CastKind → String
  | .static => "a static_cast to a function type, which no conversion of [expr.static.cast] gives ([expr.static.cast]/6)"
  | .dynamic => "a dynamic_cast to a function type, which is no pointer or reference to a complete class type or pointer to cv void ([expr.dynamic.cast]/1)"
  | .const => "a const_cast to a function type, which no conversion of [expr.const.cast] gives ([expr.const.cast]/1)"
  | .cstyle | .functional =>
    "an explicit type conversion to a function type, which none of the conversions of [expr.cast]/4 gives ([expr.type.conv]/2 for the functional notation)"

/-- S93, [dcl.array]/1: no parameter declared of an array type with a zero bound (`Param.zeroBound`, recorded before
[dcl.fct]/5 adjusted it to a pointer), unless the dialect accepts zero-length arrays, as `checkTy` for other arrays. -/
def checkZeroBound (env : Env) (ps : List Param) : Except Err Unit :=
  if !env.dialect.zeroLengthArray && ps.any (·.zeroBound) then err env "an array bound must be greater than zero" else pure ()

/-- [expr.cond]/5: whether the second and third operands `ra` and `rb` (of class type if `cls`), after /4's
conversions, are "glvalues of the same value category and the same type" that give a glvalue of that category
here: two lvalues, or two xvalues of a non-class type (S43; before, a prvalue, a bug); the const of either combines
(/4.1, /4.2). Two class xvalues are the case before it, which asks for the same const. -/
def condGlvalue (cls : Bool) (ra rb : R) : Bool :=
  ra.cat == rb.cat && ra.cat != .prvalue && (ra.cat == .lvalue || !cls) && ra.ty == rb.ty

/-- What [class.temporary]/6 makes of a glvalue a reference binds (`extendRoots`): no temporary whose lifetime the
reference extends, or the glvalue with each temporary it extends replaced by `TExpr.extend`, and those temporaries
(ID, type, value or initialization, whether a const object), in the order the expression names them. Before S44 a
third answer, `unsure`, was given for a static_cast to a reference to a derived class, whose typed tree was that of
`*static_cast<D*>(&x)` too; `TExpr.downcastRef` tells them apart. -/
inductive Extended where
  | none
  | found : Env → TExpr → List (TempId × Ty × TExpr × Bool) → Extended

def Extended.map (f : TExpr → TExpr) : Extended → Extended
  | .found env e ts => .found env (f e) ts
  | r => r

/-- What becomes of the value or initialization of a temporary a reference extends: unchanged (`extendRoots`'s
default), or with the temporaries its reference members bind extended too (`extendObject`, [class.temporary]/6's
second note: "lifetime extension applies recursively to such a member's initializer"; S44). -/
abbrev ExtendSub := Env → Ty → TExpr → Env × TExpr × List (TempId × Ty × TExpr × Bool)

/-- The value of a temporary a reference extends left unchanged (as before S44). -/
def ExtendSub.keep : ExtendSub := fun env _ v => (env, v, [])

/-- [class.temporary]/6: the temporaries whose lifetime a reference with static storage duration if `g` extends
when it binds the glvalue `e`: the temporary of a temporary materialization conversion (`TExpr.temp`, a const object
if `TExpr.constObj`: a const class prvalue's, or one a reference to const binds, [dcl.init.ref]/5), reached through
the forms of the list, "one of these expressions": a class member access with `.` naming a non-static data member
or a base class subobject (`member`, `base`; a reference member is a `deref`), a subscript of an array operand,
`.*` with a pointer to data member (`memAccess`; the subset has no pointer to a member of reference type,
[dcl.mptr]/4), the right operand of a comma, either operand of a glvalue conditional expression (each a temporary
of its own, only the evaluated one created, `TExpr.extend`), and the casts converting a glvalue operand without a
user-defined conversion to a glvalue referring to its object, its complete object or a subobject: a static_cast
or const_cast leaves the operand's glvalue (with `base` for a derived-to-base conversion, `downcastRef` for a
static_cast to a reference to a derived class, [expr.static.cast]/2: "the result refers to the enclosing object",
S44), a `dynamic_cast` to a base class gives its `base`s and to another class `TExpr.dynCastRef`; a cast or a
functional notation with a braced-init-list that materializes a temporary of its own gives `temp` (`staticCast`,
`braceCast`; [I] MODEL.md 14: "obtained through a temporary materialization conversion", the example's
`static_cast<const int&>(0)`, also after a conversion). `( expression )` leaves no node. Not through `*` and `&`
(`deref (addr _)`), nor through a pointer's downcast (`deref (downcast _ _ (addr _))`, `*static_cast<D*>(&x)`).
Each temporary's value is given to `sub` (S44: its reference members' temporaries extended too, `extendObject`). -/
def extendRoots (g : Bool) (env : Env) (sub : ExtendSub) : TExpr → Extended
  | .temp ty v =>
    let (env, tmp) := env.newTemp
    let (env, v, ts) := sub env ty v
    .found env (.extend tmp g ty v) ((tmp, ty, v, false) :: ts)
  | .constObj (.temp ty v) =>
    let mark := env.extendsInTree
    let (env, tmp) := env.newTemp
    let (env, v, ts) := sub env ty v
    .found env (if mark then .constObj (.extend tmp g ty v) else .extend tmp g ty v) ((tmp, ty, v, true) :: ts)
  | .member c k e => (extendRoots g env sub e).map (.member c k)
  | .base c k e => (extendRoots g env sub e).map (.base c k)
  | .deref (.index et f (.decay aty e) i) => (extendRoots g env sub e).map fun x => .deref (.index et f (.decay aty x) i)
  | .memAccess y e m => (extendRoots g env sub e).map fun x => .memAccess y x m
  | .comma a b => (extendRoots g env sub b).map (.comma a)
  | .cond true c a b =>
    match extendRoots g env sub a with
    | .none => (extendRoots g env sub b).map (.cond true c a)
    | .found env1 a' ts1 =>
      match extendRoots g env1 sub b with
      | .none => .found env1 (.cond true c a' b) ts1
      | .found env2 b' ts2 => .found env2 (.cond true c a' b') (ts1 ++ ts2)
  | .refGlv (.dynCastRef d c (.addr e)) => (extendRoots g env sub e).map fun x => .refGlv (.dynCastRef d c (.addr x))
  -- S75: a dynamic_cast whose result is the operand (/3, /4), its check on the operand's address (`TExpr.dynCheck`)
  | .refGlv (.dynCheck d gl (.addr e)) => (extendRoots g env sub e).map fun x => .refGlv (.dynCheck d gl (.addr x))
  | .refGlv (.downcastRef d n (.addr e)) => (extendRoots g env sub e).map fun x => .refGlv (.downcastRef d n (.addr x))
  | _ => .none

/-- Whether a reference bound to the glvalue `e` binds a temporary of [class.temporary]/6's list or a subobject of
one (a "temporary expression" of [stmt.return]/6, [class.base.init]/8, /13, MODEL.md 14 [I]). Before S44 `none`
where the typed tree did not tell (a static_cast to a reference to a derived class). -/
def boundTemp (e : TExpr) : Bool :=
  match extendRoots false {} .keep e with
  | .none => false
  | .found .. => true

/-- [dcl.init.ref]/5.3: a class prvalue a reference to const binds, its type considered `cv1 T4`: the temporary it
materializes, also where it is converted to a base class first, is a const object (before S43 only when of the
referenced type, a bug of S42). -/
def refPrvalue (c : Bool) (r : R) : R :=
  match r.ty with
  | .classT _ => if c && r.cat == .prvalue then { r with const := true } else r
  | _ => r

/-- How a reference is being initialized, for the lifetime of a temporary it binds to. -/
inductive RefUse where
  | variable | argument | returned
  /-- A reference member in aggregate initialization: a temporary it binds is materialized as for `cast` (a
  full-expression's, a const object), and the owner of the aggregate object decides its lifetime (S44,
  `extendObject`): the variable or the temporary a reference extends that the aggregate is, recursively, or the
  full-expression. -/
  | member
  /-- A reference member by a mem-initializer ([class.base.init]/8). -/
  | memInit
  /-- The invented variable `t` of a cast to a reference type ([expr.static.cast]/5, [expr.type.conv]/2): a
  temporary it binds is the result's object, a full-expression's ([class.temporary]/4) unless a reference binding
  the result extends it (/6, `extendRoots`). -/
  | cast
  deriving BEq

/-- The operand of a reference binding ([dcl.init.ref]/5): a class prvalue a reference to const binds considered
`cv1 T4` (`refPrvalue`), then converted to the base class subobject the reference binds. An lvalue an rvalue reference
(`rv`, S90) is to bind is left as it is: it binds no lvalue of a reference-related type (/5.4, `bindRefOf`). -/
def refOperand (env : Env) (c : Bool) (t : Ty) (rv : Bool) (r0 : R) : Except Err R :=
  let r0 := refPrvalue c r0
  if rv && r0.cat == .lvalue then pure r0
  -- a class reference-compatible with its derived classes binds to the base class subobject
  else if r0.bit.isNone && (c || !r0.const || r0.cat == .prvalue) then env.asBase t r0 else pure r0

/-- S90, [dcl.init.ref]/5.4: "Otherwise, T1 shall not be reference-related to T2": the message for an rvalue reference to
`t` (`compatible` with the expression's type or not) that /5.3 does not bind directly to `r`, or none where it binds a
temporary (`r` not of a reference-related type; [I] an rvalue that is a bit-field, as for a reference to const,
[class.bit]/3's note, docs/UNCLEAR.md). -/
def rvalueRefBlocked (env : Env) (t : Ty) (compatible : Bool) (r : R) : Option String :=
  if !env.refRelated t r.ty then none
  else if r.cat == .lvalue then
    some "an rvalue reference cannot bind to an lvalue of a reference-related type ([dcl.init.ref]/5.4)"
  else if r.bit.isNone && !compatible then
    some "an rvalue reference to a type reference-related to the initializer's but not reference-compatible with it cannot bind to it ([dcl.init.ref]/5.4)"
  else none

/-- `bindRefWith` after its operand's conversion to a base class (`refOperand`); `rv` for an rvalue reference (S90). -/
def bindRefOf (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (rv : Bool) (r : R) (use : RefUse) :
    Except Err (TExpr × Option TExpr) := do
  -- reference-compatible ([dcl.init.ref]/4): a pointer to the type converts to a pointer to the
  -- referenced type by a qualification conversion ([conv.qual]), the same type with at least the
  -- qualification included; [dcl.init.ref]/5.1, /5.3.1: a bit-field is not bound directly, so a
  -- reference to non-const does not bind to one ([class.bit]/3), and one to const binds to a
  -- temporary holding its value
  let compatible := Overload.qualConv (.ptr r.const r.ty) (.ptr c t) && r.bit.isNone
  -- [stmt.return]/6: a returned reference bound to a temporary (a constituent reference of a returned object: the
  -- return statement's `bindsTemp`, S44); [class.base.init]/8: a reference member by a mem-initializer
  let temporary : Except Err (TExpr × Option TExpr) :=
    if use == .returned then err env "a return statement binds a reference to a temporary"
    else err env "a mem-initializer binds a reference member to a temporary"
  let ownRule := use == .returned || use == .memInit
  -- [dcl.init.ref]/5.1: an lvalue reference binds an lvalue directly
  if !rv && r.cat == .lvalue && compatible then
    -- a cast's lvalue that designates a temporary (S43) binds it as an xvalue of it would
    if ownRule && boundTemp r.e then temporary else pure (.addr r.e, none)
  -- /5.2
  else if !rv && !c then err env "a reference to a non-const type cannot bind to this expression"
  -- [dcl.init.ref]/5.3: an xvalue binds directly; it designates a subobject of a temporary, or (S54) a move-eligible
  -- variable (`moveEligible`), which is not one
  else if r.cat == .xvalue && compatible then
    if ownRule && boundTemp r.e then temporary else pure (.addr r.e, none)
  else match (if rv then rvalueRefBlocked env t compatible r else none) with
  | some msg => err env msg
  | none => do
    -- the expression is converted to a prvalue of the referenced type, which is materialized
    let v ← conv t r
    match use with
    | .variable => do env.dtorCheck t; pure (.intLit .int 0, some v)
    -- [dcl.init.ref]/5: the prvalue's type considered `cv1 T4`, the reference's: a const object for a reference to
    -- const (every lvalue reference here), not for an rvalue reference to non-const (S90)
    | .argument | .cast | .member => do
      env.dtorCheck t; pure (.addr (if c then .constObj (.temp t v) else .temp t v), none)
    | .returned | .memInit => temporary

/-- Initialization of a reference to `c t`, an rvalue reference with `rv` (S90), by an expression ([dcl.init.ref]/5),
converting a prvalue for a temporary with `conv` (`bindRefOf` on `refOperand`). Returns the pointer to the referent and,
when the reference binds to a temporary that must live as long as a variable ([class.temporary]/6), the value of that
temporary instead. -/
def bindRefWith (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (rv : Bool) (r0 : R) (use : RefUse) :
    Except Err (TExpr × Option TExpr) := do
  -- S92, [over.over]/1: an overload set resolved for the reference type
  let r0 ← env.resolveOvl (.ref c t rv) r0
  match t with
  -- S92, [dcl.init.ref]/5.1, /5.3.1: a reference to a function type binds a function lvalue of that type directly, lvalue and
  -- rvalue references alike; the reference holds the pointer to the function (the lvalue's expression); nothing else binds it
  -- (/5.2, /5.4: no temporary of a function type)
  | .func .. =>
    if r0.cat == .lvalue && r0.ty == t then pure (r0.e, none)
    else err env s!"a reference to {t.describe} binds only a function lvalue of that type ([dcl.init.ref]/5)"
  | _ =>
  bindRefOf conv env c t rv (← refOperand env c t rv r0) use



/-- The temporaries a declaration extends (`extendRoots`, `extendInits`): a const object if the reference binding
it is to const ([dcl.init.ref]/5's `cv1 T4`) or it is a const class prvalue's, and its type for constant
evaluation. -/
def Env.addExtended (env : Env) (ts : List (TempId × Ty × TExpr × Bool)) : Env :=
  ts.foldl (fun (e : Env) (tmp, tt, _, tc) =>
    let e := e.markConst (.temp tmp) tc
    { e with consts := { e.consts with types := (.temp tmp, tt) :: e.consts.types } }) env

/-- One initialization `(p, e)` of `extendInits` for the object of type `ty`, `obj` the walk of a subobject's value
(`extendObject` with less fuel): the address of a reference member's glvalue (`extendRoots`, its temporaries' values
walked by `obj`), or the value of another subobject (`obj`). -/
def extendStep (g : Bool) (ty : Ty) (obj : ExtendSub)
    (acc : Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool)) (pe : List Nat × TExpr) :
    Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool) :=
  let (env, out, ts) := acc
  let (p, e) := pe
  match env.layouts.typeAt ty p, e with
  | .ref .., .addr gl =>
    match extendRoots g env obj gl with
    | .found env gl' ts' => (env, out ++ [(p, .addr gl')], ts ++ ts')
    | .none => (env, out ++ [(p, e)], ts)
  | sty, _ =>
    let (env, e', ts') := obj env sty e
    (env, out ++ [(p, e')], ts ++ ts')

mutual
/-- [class.temporary]/6 for the object of type `ty` that the initializations `inits` initialize (paths from it; S44):
"the temporary object to which the reference is bound ... persists for the lifetime of the reference", so a
reference member of the object, or of a subobject the initializations reach, persists with the object, and the
temporaries it binds (`RefUse.member`: `addr` of a glvalue `extendRoots` finds them in) with it, each replaced by
`TExpr.extend` with an ID of its own (static storage duration if `g`), and recursively those of their own reference
members (the note: "lifetime extension applies recursively to such a member's initializer"). Only the object's own
reference members: the walk enters the class prvalues that initialize a subobject in place (`extendObject`), never a
constructor's arguments, a default member initializer's full-expression (`inThis`) or another expression. -/
def extendInits (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) :
    Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool) :=
  match fuel with
  | 0 => (env, inits, [])
  | fuel + 1 =>
    inits.foldl (extendStep g ty fun env t v => extendObject fuel g env t v) (env, [], [])
/-- `extendInits` for the value or initialization `v` of an object of type `ty`: a class prvalue initialized by
aggregate or value initialization (`build`, its initializations), either operand of a prvalue conditional
expression and the right operand of a comma, which initialize the object in place ([expr.cond]/7, [expr.comma]/1,
[dcl.init.general]/16.6.1); anything else unchanged. -/
def extendObject (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (v : TExpr) :
    Env × TExpr × List (TempId × Ty × TExpr × Bool) :=
  match fuel with
  | 0 => (env, v, [])
  | fuel + 1 =>
    match v with
    | .build t inits =>
      let (env, inits, ts) := extendInits fuel g env t inits
      (env, .build t inits, ts)
    | .cond false c a b =>
      let (env, a, ts1) := extendObject fuel g env ty a
      let (env, b, ts2) := extendObject fuel g env ty b
      (env, .cond false c a b, ts1 ++ ts2)
    | .comma a b =>
      let (env, b, ts) := extendObject fuel g env ty b
      (env, .comma a b, ts)
    | _ => (env, v, [])
end

/-- Whether the initializations `inits` of an object of type `ty` bind a reference member of it to a temporary
expression (`extendInits` finds one): a constituent reference of a returned object ([stmt.return]/6), a reference
member bound in a mem-initializer or from a default member initializer ([class.base.init]/8, /13) (S44; until S45
also a by-value parameter's and the exception object's, which stopped). -/
def initsBindTemp (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) : Bool :=
  !(extendInits 1000 false env ty inits).2.2.isEmpty

/-- `initsBindTemp` for the value or initialization `v` of an object of type `ty`. -/
def bindsTemp (env : Env) (ty : Ty) (v : TExpr) : Bool :=
  !(extendObject 1000 false env ty v).2.2.isEmpty

/-- The constructor of class `ci` that overload resolution selects (`chooseCtor`), which must be
usable ([over.match.general]/4), and its arguments, converted by `conv`. Without a viable
constructor, the conversion of the arguments of the only candidate says why it is not viable; S91: a move constructor
that is not user-provided does not count (the implicitly declared one beside the copy constructor fails for the reason the
copy constructor does, and the message stays the one it was before the implicit move constructor was modelled). -/
def selectCtor (env : Env) (ci : ClassInfo) (n : Nat) (ctx : InitCtx)
    (ics : Ty → Nat → Except Err (Option Overload.Ics)) (conv : Ty → Nat → Except Err TExpr) :
    Except Err (CtorInfo × List TExpr) := do
  match ← chooseCtor ci n ctx ics with
  | .ambiguous => err env "the choice of constructor is ambiguous"                          -- [over.match.best.general]/3
  | .none =>
    match (ctorCands ci n ctx).filter (fun (c, _) => !(c.move && c.defaulted)) with
    | [(c, _)] => do
      let _ ← c.params.zipIdx.mapM fun (pt, i) => conv pt i
      err env "no constructor of the class can be called with these arguments"
    | _ => err env "no constructor of the class can be called with these arguments"
  | .best k =>
    let some c := ci.ctors[k]? | err env "internal: the selected constructor"
    let vs ← c.params.zipIdx.mapM fun (pt, i) => conv pt i
    if c.deleted then err env (withReason "the selected constructor is deleted" c.deleteText)                         -- [dcl.fct.def.delete]/2
    else if !env.ctorAccessOk ci c then err env (ctorAccessMessage c)                       -- [class.access.base]/5
    else if ctx == .list false && c.explicit then
      err env "copy-list-initialization selects an explicit constructor"                    -- [over.match.list]/1
    else pure (c, vs)

/-- The initializations of the object of class `ci` at `path` by the constructor `c` with
the arguments `vs`, the initializer-clauses of a braced-init-list if `braced`: those are evaluated
in the order written ([dcl.init.list]/4); the others are the arguments of a call, whose order the
draft leaves open ([expr.call]/8, [intro.execution]/14). -/
def ctorInits (env : Env) (ci : ClassInfo) (c : CtorInfo) (vs : List TExpr) (path : List Nat)
    (braced : Bool := false) : Except Err (List (List Nat × TExpr)) :=
  if c.inh.isSome then do pure [(path, ← inheritExpr env ci c vs (if braced then .written else .unset))]
  else if !c.inlined then pure [(path, .ctor ci.id c.fn vs (if braced then .written else .unset))]
  else match vs with
    | [] => dmiInits.members env 1000 ci path
    | [v] => pure [(path, .load (.classT ci.id) (.refGlv v))]
    | _ => err env "internal: an inline constructor with arguments"

/-- [class.temporary]/6 for an object whose initialization `v` is part of an expression, a by-value parameter
([expr.call]/7) or the exception object ([except.throw]/3) (S45; before, both stopped): the temporaries its reference
members, and those of its subobjects, bind, recursively, persist for its lifetime, each replaced by `TExpr.extend`
(`extendObject` with automatic storage duration), a const object marked in the tree (`Env.extendsInTree`: the
analysis of an expression returns no `Env` to record it in). The machine gives them to the parameter or the exception
object whose initialization creates them, destroyed just after it ([class.temporary]/11). Their IDs, drawn here from
the `Env` of the expression, are replaced by fresh ones at the end of translation (`numberExtends`), so they are
distinct from every other temporary's. -/
def ownedExtends (env : Env) (ty : Ty) (v : TExpr) : TExpr :=
  (extendObject 1000 false { env with extendsInTree := true } ty v).2.1

/-- The initialization `v` of a parameter of type `pt` ([expr.call]/7), with the temporaries its reference members
bind owned by the parameter (`ownedExtends`; S45, before a stop): by [class.temporary]/6 they persist for its
lifetime, which ends when the function exits or at the end of the full-expression, as the policy decides after
semantic analysis (`paramAtEnd`). The first exception of /6, "a temporary object bound to a reference parameter in a
function call", is not this case: the reference bound is a member of the parameter, not the parameter. -/
def Env.paramValue (env : Env) (pt : Ty) (v : TExpr) : Except Err TExpr :=
  pure (ownedExtends env pt v)

/-- The argument `r` for a parameter of type `pt`, by standard conversions only. -/
def argStd (env : Env) (pt : Ty) (r : R) : Except Err TExpr :=
  match pt with
  | .ref c t rv => do pure (← bindRefWith (convertStd env) env c t rv r .argument).1
  -- S72: the parameter is an object of the type initialized by the argument ([expr.call]/7, [basic.indet]/2)
  | _ => do env.paramValue pt (carryIf env.target pt (← convertStd env pt r))

/-- Implicit conversion of an expression to a type, as in copy-initialization
([dcl.init.general]/16, [conv]): for a class from another type, by a converting constructor
([dcl.init.general]/16.6.3, [over.match.copy]), whose argument converts by standard conversions
only ([over.best.ics.general]/4). S72: unless `carried` is false (a cast, whose position decides), the conversion
initializes an object of the type, assigns to one or returns ([stmt.return]/2; MODEL.md 9.1 [I]), so a value of an unsigned
ordinary character type converted to that type carries an indeterminate or erroneous value ([basic.indet]/2, `carry`). -/
def convertTo (env : Env) (to : Ty) (r : R) (carried : Bool := true) : Except Err TExpr :=
  let viaCtor (a : ClassId) : Except Err TExpr :=
    match env.cls? a with
    | none => err env "the class is incomplete here"
    | some ci => do
      -- [basic.lval]/9: the converting constructor's result is a prvalue of the class
      env.prvalueOk (.classT a)
      let (c, vs) ← selectCtor env ci 1 .copy (fun pt _ => icsArgWith noUser env pt r) fun pt _ => argStd env pt r
      match ← ctorInits env ci c vs [] with
      | [([], e)] => pure e
      | _ => err env "internal: a converting constructor"
  match to, (rvalue r).ty with
  | .classT a, .classT b => if a == b || (env.baseSteps (.classT b) to).isSome then convertStd env to r else viaCtor a
  | .classT a, _ => viaCtor a
  | _, _ => do
    let v ← convertStd env to r
    pure (if carried then carryIf env.target to v else v)

def bindRef (env : Env) (c : Bool) (t : Ty) (rv : Bool) (r : R) (use : RefUse) : Except Err (TExpr × Option TExpr) :=
  bindRefWith (convertTo env) env c t rv r use

/-- `dynamic_cast<T>(v)` for `T` a reference to `tc tt`, an rvalue reference with `rv` (S90), `r` the operand
([expr.dynamic.cast]): /1, `T` is a reference to a complete class type and the cast does not cast away constness
(checked after /2, as for pointers); /2, `v` is an lvalue of a complete class type for an lvalue reference, a glvalue
of one for an rvalue reference, the result an lvalue or an xvalue; /3 and /4, the operand converted as by the implicit
conversion of the reference binding `B& b = d;` (`bindRefWith` with `convertStd` on the operand as an lvalue: the same
node, the access checked at the point of the cast, an ambiguous or inaccessible base ill-formed); otherwise /5, the
operand's class is polymorphic, and the cast is `TExpr.dynCastRef` on its address, a glvalue of the target class. -/
def dynCastRef (env : Env) (tc : Bool) (tt : Ty) (rv : Bool) (r : R) : Except Err R :=
  let cat : Cat := if rv then .xvalue else .lvalue
  let notGl := if rv then "the operand of a dynamic_cast to an rvalue reference type is not a glvalue of a complete class type ([expr.dynamic.cast]/2)"
    else "the operand of a dynamic_cast to an lvalue reference type is not an lvalue of a complete class type ([expr.dynamic.cast]/2)"
  match tt with
  | .classT c =>
    if !env.complete tt then
      err env "the type of a dynamic_cast is not a pointer or reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)"
    else match r.ty with
      | .classT d => do
        -- [basic.lval]/7: a prvalue operand is materialized, an xvalue (S90: a glvalue for an rvalue reference `T`), its
        -- destructor potentially invoked ([class.temporary]/1)
        let r ← if rv && r.cat == .prvalue && env.complete r.ty then do
            env.dtorCheck r.ty; pure { r with e := tempOf r.const r.ty r.e, cat := .xvalue }
          else pure r
        if (if rv then r.cat == .prvalue else r.cat != .lvalue) || !env.complete r.ty then err env notGl
        else if r.const && !tc then err env "a dynamic_cast cannot cast away constness ([expr.dynamic.cast]/1)"
        -- /3, /4: the implicit conversion of `B& b = d;`
        -- S75: on the operand the machine checks (`TExpr.dynCheck` on its address: [expr.dynamic.cast]/7, [basic.life]/8's
        -- dynamic_cast bullet)
        else if c == d || (env.baseSteps (.classT d) tt).isSome then do
          let (p, _) ← bindRefWith (convertStd env) env tc tt false { r with e := .refGlv (.dynCheck d true (.addr r.e)), cat := .lvalue } .argument
          -- the operand's glvalue converted (its `base`s), not `*&` of it ([class.temporary]/6, `extendRoots`)
          let e := match p with | .addr x => x | p => .refGlv p
          pure { e := e, ty := tt, cat := cat, const := tc }
        else if !env.polymorphic d then
          err env "the operand of a dynamic_cast is not a glvalue of a polymorphic class type ([expr.dynamic.cast]/5)"
        else pure { e := .refGlv (.dynCastRef d c (.addr r.e)), ty := tt, cat := cat, const := tc }
      | _ => err env notGl
  | _ => err env "the type of a dynamic_cast is not a pointer or reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)"

/-- The argument `r` for a parameter of type `pt` ([expr.call]/7, [dcl.init.general]/15). -/
def argConv (env : Env) (pt : Ty) (r : R) : Except Err TExpr :=
  match pt with
  | .ref c t rv => do pure (← bindRef env c t rv r .argument).1
  | _ => do env.paramValue pt (← convertTo env pt r)

/-- Direct-initialization from one expression ([dcl.init.general]/16): for a class, the
constructors, explicit ones included ([over.match.ctor]/1). -/
def convertDirect (env : Env) (to : Ty) (r : R) (carried : Bool := true) : Except Err TExpr :=
  match to, (rvalue r).ty with
  | .basic .bool, .basic .nullptrT => toBool env r
  | .classT a, s =>
    -- from the class or a class derived from it, the constructors with the object as the argument
    -- (/16.6.2.1); from another type too, the explicit ones included
    if s == to || (env.baseSteps s to).isSome then copyFrom env a r true else
    match env.cls? a with
    | none => err env "the class is incomplete here"
    | some ci => do
      let (c, vs) ← selectCtor env ci 1 .direct (fun pt _ => icsArg env pt r) fun pt _ => argConv env pt r
      match ← ctorInits env ci c vs [] with
      | [([], e)] => pure e
      | _ => err env "internal: a constructor"
  | _, _ => convertTo env to r carried



/-- Whether an object of the type can be created by an assignment to a union member
([class.union.general]/5): not of class or array type, of a class type with a trivial default
constructor that is not deleted, or an array of such. -/
def Env.unionCreatable (env : Env) : Ty → Bool
  | .array _ e _ => env.unionCreatable e
  | .classT id => ((env.cls? id).map (·.trivialDefault)).getD false
  | _ => true

/-- [class.union.general]/5: the union members `S(E)` contains for the lvalue `e`, as distances
from the end of the path of the object it designates: a member access `A.B` adds `A.B` if `B`
is a union member whose type allows it, and `S(A)`; a built-in subscript of an array `A` gives
`S(A)`; any other expression nothing. -/
def unionChain (env : Env) : Nat → TExpr → Nat → List Nat
  | 0, _, _ => []
  | fuel + 1, .member cls k a, d =>
    let here := match env.cls? cls with
      | some ci => if ci.isUnion && ((ci.members[k]?.map fun m => env.unionCreatable m.ty).getD false) then [d] else []
      | none => []
    here ++ unionChain env fuel a (d + 1)
  | fuel + 1, .deref (.index _ _ (.decay _ a) _), d => unionChain env fuel a (d + 1)
  | _, _, _ => []

/-- The left operand of a built-in or trivial assignment, with the union members it may create. -/
def activateL (env : Env) (e : TExpr) : TExpr :=
  match unionChain env 1000 e 0 with
  | [] => e
  | ds => .activate ds e


/-- [over.match.funcs.general]/4, /5: the implicit conversion sequence of the implied object argument
`obj`, of class `x` or of a class derived from it, to the implicit object parameter of a non-static
member function of class `x` with the cv-qualifier-seq `c` and the ref-qualifier `rq` (`some false`
for `&`, `some true` for `&&`): a reference to `c X`, an lvalue reference unless `rq` is `&&`. Only
a standard conversion sequence binds it ([over.best.ics.general]/9): the identity or a derived-to-base
Conversion ([over.ics.ref]/1), which needs at least the object's qualification. Without a
ref-qualifier an rvalue binds even to a reference to non-const (/5); with `&` only as
[dcl.init.ref]/5 allows, and with `&&` only an rvalue. -/
def icsObject (env : Env) (x : ClassId) (c : Bool) (rq : Option Bool) (obj : R) : Option Overload.Ics :=
  match obj.ty with
  | .classT d =>
    let steps : Option (List Overload.Step) :=
      -- [dcl.init.ref]/4, [conv.ptr]/3: a derived-to-base Conversion of an object of a complete class
      if d == x then some [] else if (env.cls? d).isSome && env.view.derived d x then some [{ conv := .derivedToBase d x (env.above x), src := obj.ty, dst := .classT x }] else none
    let rv := obj.cat != .lvalue
    let binds := match rq with
      | none => true
      | some false => !rv || c
      | some true => rv
    match steps with
    | some steps =>
      if (obj.const && !c) || !binds then none
      else some (.std { src := obj.ty, steps := steps,
                        ref := some { const := c, ty := .classT x, rvalueRef := rq == some true, toRvalue := rv,
                                      implicitObject := rq.isNone } })
    | none => none
  | _ => none

/-- An argument of a call as overload resolution uses it: its implicit conversion sequence to a
parameter of a type (`rv`: an rvalue reference to that type), and its conversion to that parameter
once the function is selected. -/
structure Arg where
  ics : Ty → Bool → Except Err (Option Overload.Ics)
  conv : Ty → Bool → Except Err TExpr

/-- The argument that is the expression `r`. -/
def Arg.ofR (env : Env) (r : R) : Arg :=
  { ics := fun pt rv => match pt with
      | .ref c t rv' => icsRef env c t r (rv || rv')
      | _ => icsValue env pt r
    -- `rv` (the implicit move assignment operator's parameter, S30) bound as a reference to const did before S90; since S91
    -- every caller passes false, the parameter's type deciding
    conv := fun pt rv => match pt with
      | .ref c t rv' => do pure (← bindRef env (c || rv) t rv' r .argument).1
      | _ => do env.paramValue pt (← convertTo env pt r) }

/-- [expr.ref]/9, [namespace.udecl]/15: the message for a function a using-declarator named whose class is
an ambiguous base class of the class it is named in. -/
def usingSubobjectAmbiguous (n : String) : String :=
  s!"'{n}' is selected through a using-declarator, which designates a base class member and not a subobject, and its class is an ambiguous base class of the class it is named in ([expr.ref]/9, [namespace.udecl]/15)"

/-- The candidates of an assignment to an object of class `ci`, with their places in `ClassInfo.assignSet`: the
result of the search for `operator=` in its scope without a defaulted move assignment operator defined as
deleted ([over.match.funcs.general]/9). -/
def assignCands (ci : ClassInfo) : List (AssignCand × Nat) :=
  ci.assignSet.zipIdx.filter fun (c, _) => !(c.a.move && c.a.defaulted && c.a.deleted)

/-- Overload resolution for `x = y` with `x` of class type, which is `x.operator=(y)`
([over.match.oper]/2, /3; [over.assign]/1, note): the member candidates are the result of the search for
`operator=` in the scope of the class (`ClassInfo.assignSet`: its assignment operators and those its
using-declarators name), a defaulted move assignment operator defined as deleted excepted
([over.match.funcs.general]/9, in all contexts, so also one a using-declarator names); the non-member
candidates are none for `=` (/3.2) and no built-in candidate is viable, since only standard conversions
convert the left operand ([over.best.ics.general]/9) and the subset has no conversion functions. The
argument list is the implied object argument `x`, converted to the implicit object parameter (`icsObject`),
a reference to the class also for a function a using-declarator names ([namespace.udecl]/12,
[over.match.funcs.general]/4), and `y`; the best viable function by the tournament ([over.match.best]).
Access is checked for the selected one only, as which member the search found it: through the
using-declarator for one it names ([class.access.general]/4). The object is converted to the class of which
the selected operator is a direct member along the unique path ([expr.ref]/9; ambiguous: [namespace.udecl]/15)
and the call is of that operator, its result its return type's ([expr.call]/15). Returns the selected
candidate and the call, the inner error making the program ill-formed (no viable or best candidate, a
deleted or inaccessible one, an ambiguous base class); the outer one says that the reference does not
model a case. -/
def selectAssign (env : Env) (ci : ClassInfo) (obj : R) (arg : Arg) : Except Err (Except Err (AssignCand × R)) := do
  let xt : Ty := .classT ci.id
  let set := ci.assignSet
  let cands := assignCands ci
  let pt (c : AssignCand) : Ty := c.a.param
  let tried ← cands.mapM fun (c, k) => do
    match icsObject env ci.id c.a.const c.a.refQual obj with
    | none => pure none
    -- S91: the parameter's own type decides its binding (`X&&` for a move assignment operator); before S91 the implicitly
    -- declared one's `X&&` bound as a reference to const did (`rv`), which made a prvalue's temporary a const object
    | some o => do pure ((← arg.ics (pt c) false).map fun s => (k, [o, s]))
  match choose (tried.filterMap id) with
  | .none => pure (.error "no assignment operator of the class can assign this operand")    -- [over.match.viable]
  | .ambiguous => pure (.error "the assignment is ambiguous")                               -- [over.match.best.general]/3
  | .best k =>
    let some c := set[k]? | err env "internal: the selected assignment operator"
    let a := c.a
    if a.deleted then return .error (withReason "the selected assignment operator is deleted" a.deleteText)           -- [dcl.fct.def.delete]/2
    -- [class.access.base]/5, [class.protected]/1: the object of an assignment of a base class
    -- subobject by an implicitly defined assignment operator is `*this`, of the derived class ([I]);
    -- [class.access.general]/4: for one a using-declarator names, the using-declarator's access
    if !env.specialOk ci.id c.access then
      return .error (if c.via then "the selected assignment operator is named through a using-declarator that is not accessible here ([class.access.general]/4, [namespace.udecl]/16)"
        else "the selected assignment operator is private or protected")
    let v ← match arg.conv (pt c) false with
      | .ok v => pure v
      | .error e => if isNotYet e then .error e else return .error e
    let oe := if obj.cat == .prvalue then tempOf obj.const xt obj.e else obj.e
    -- [expr.call]/7, [expr.ref]/9: the object converted to the class of which the operator is a direct
    -- member; [namespace.udecl]/15: a using-declarator designates a base class member, not a subobject
    let oe ← if c.cls == ci.id then pure oe else match env.path? ci.id c.cls with
      | some p => pure (env.toBase ci.id p oe)
      | none => return .error (usingSubobjectAmbiguous "operator=")
    let ct : Ty := .classT c.cls
    if a.inlined then
      -- trivial ([class.copy.assign]/9): the machine copies the cells of the argument, those of the
      -- subobject of the operator's class; it may begin the lifetime of union members
      -- ([class.union.general]/5)
      pure (.ok (c, { e := .assign ct (activateL env oe) (.load ct (.refGlv v)), ty := ct, cat := .lvalue }))
    else
      let call := TExpr.mcall c.cls a.fn oe [v] true .unset none
      pure (.ok (c, callResult a.ret a.retConst call))



def intOp (s : String) : Option IntOp :=
  match s with
  | "+" => some .add | "-" => some .sub | "*" => some .mul | "/" => some .div | "%" => some .rem
  | "&" => some .band | "|" => some .bor | "^" => some .bxor | _ => none

def cmpOp (s : String) : Option CmpOp :=
  match s with
  | "<" => some .lt | ">" => some .gt | "<=" => some .le | ">=" => some .ge | "==" => some .eq
  | "!=" => some .ne | _ => none

def prInt (b : Basic) (e : TExpr) : R := { e := e, ty := .basic b, cat := .prvalue }

def floatOp (s : String) : Option FloatOp :=
  match s with
  | "+" => some .add | "-" => some .sub | "*" => some .mul | "/" => some .div | _ => none

/-- Whether `t` is a class that has a member function `operator==` of its own or of a base class, which
only the implementation's `type_info` declares (`Parse.declarator`, component 12). -/
def Env.hasOperatorEq (env : Env) (t : Ty) : Bool :=
  match t with
  | .classT c => (env.view.closure c).any fun k => ((env.cls? k).map (·.methods.any (·.name == "operator=="))).getD false
  | _ => false

/-- A binary operator applied to two prvalue operands ([expr.mul] to [expr.eq]). -/
def binaryOp (env : Env) (op : String) (l r : R) : Except Err R := do
  let t := env.target
  let l := rvalue l
  let r := rvalue r
  -- [expr.arith.conv]/1: operands of two different enumeration types are ill-formed where
  -- the usual arithmetic conversions apply; a scoped enumeration is not converted
  match l.ty, r.ty with
  | .enumT a, .enumT b =>
    if a != b && op != "<<" && op != ">>" && !mixedEnums env a b then
      return ← err env s!"operands of different enumeration types to '{op}'"
    match env.enum? a, cmpOp op with
    | some i, some o => if i.isScoped then return prInt .bool (.cmp o i.underlying l.e r.e .unset)
    | _, _ => pure ()
  | _, _ => pure ()
  if enumAndFloat env l.ty r.ty then
    return ← err env s!"operands of enumeration and floating-point type to '{op}'"
  let l := promoteEnum env (bitPromote env l)
  let r := promoteEnum env (bitPromote env r)
  let ptrdiff : Basic := t.sizeT.toSigned |> fun
    | .long => Basic.long | .llong => .llong | _ => .int
  -- [expr.eq]/5: pointers to members of one type, or of a class and a class derived from it ([dcl.init.ref]/4:
  -- reference-related), converted to their composite pointer type, the derived class's
  -- ([expr.type]/3: by [conv.mem]/2 and the qualification conversions), or one and a null pointer
  -- constant ([conv.mem]/1); there is no relational comparison of pointers to members ([expr.rel]/2).
  -- Which comparison applies is decided here, from the class (`Env.memPtrDepth`)
  let memNull (x : R) : Bool := x.ty == .basic .nullptrT || x.zeroLit
  let ne := op == "!="
  match l.ty, r.ty with
  | .memPtr lc _ lt, .memPtr rc _ rt =>
    if !(op == "==" || op == "!=") then return ← err env s!"invalid operands to '{op}'"
    else if lt != rt then
      if Overload.similar lt rt then
        return ← err env "the composite pointer type of similar pointer to member types is not in the reference yet"
      else return ← err env s!"invalid operands to '{op}'"
    else if lc == rc then return prInt .bool (.memPtrCmp ne (env.memPtrDepth lc) l.e r.e .unset)
    else if env.view.derived rc lc then
      return prInt .bool (.memPtrCmp ne (env.memPtrDepth rc) (← env.memPtrToDerived rc lc l.e) r.e .unset)
    else if env.view.derived lc rc then
      return prInt .bool (.memPtrCmp ne (env.memPtrDepth lc) l.e (← env.memPtrToDerived lc rc r.e) .unset)
    else return ← err env s!"invalid operands to '{op}'"
  | .memPtr lc .., _ =>
    if memNull r && (op == "==" || op == "!=") then
      return prInt .bool (.memPtrCmp ne (env.memPtrDepth lc) l.e (.memPtr none) .unset)
    else return ← err env s!"invalid operands to '{op}'"
  | _, .memPtr rc .. =>
    if memNull l && (op == "==" || op == "!=") then
      return prInt .bool (.memPtrCmp ne (env.memPtrDepth rc) (.memPtr none) r.e .unset)
    else return ← err env s!"invalid operands to '{op}'"
  | _, _ => pure ()
  -- S92, [expr.add]/1, /2: no arithmetic on a pointer to function, which is no pointer to a completely-defined object type
  let fnPtr (x : R) : Bool := match x.ty with | .ptr _ (.func ..) => true | _ => false
  if (op == "+" || op == "-") && (fnPtr l || fnPtr r) then
    return ← err env "a pointer to function is no pointer to a completely-defined object type, the operand of additive arithmetic ([expr.add]/1, /2)"
  match l.ty, r.ty with
  | .ptr c pt, .basic ib =>
    if (op == "+" || op == "-") && ib.isInteger && pt != .basic .void then
      pure { e := .ptrAdd pt (op == "-") l.e (toInt (promote t ib) ib r.e) .unset, ty := .ptr c pt, cat := .prvalue }
    else if (cmpOp op).isSome && (r.zeroLit || ib == .nullptrT) then
      pure (prInt .bool (.ptrCmp ((cmpOp op).getD .eq) l.e .nullPtr .unset))
    else err env s!"invalid operands to '{op}'"
  | .basic ib, .ptr c pt =>
    if op == "+" && ib.isInteger && pt != .basic .void then
      pure { e := .ptrAdd pt false r.e (toInt (promote t ib) ib l.e) .unset, ty := .ptr c pt, cat := .prvalue }
    else if (cmpOp op).isSome && (l.zeroLit || ib == .nullptrT) then
      pure (prInt .bool (.ptrCmp ((cmpOp op).getD .eq) .nullPtr r.e .unset))
    else err env s!"invalid operands to '{op}'"
  | .ptr _ lt, .ptr _ rt =>
    -- [expr.type]/4: for pointers to a class and to a class derived from it, the composite pointer
    -- type points to the base class ([conv.ptr]/3)
    match env.baseSteps rt lt, env.baseSteps lt rt, cmpOp op with
    | some _, _, some c => match rt, lt with
      | .classT d, .classT b => do
        let n ← env.basePath d b
        if env.baseOk b d then pure (prInt .bool (.ptrCmp c l.e (.upcast d n r.e) .unset))
        else err env "the base class is inaccessible here"
      | _, _ => err env s!"invalid operands to '{op}'"
    | _, some _, some c => match lt, rt with
      | .classT d, .classT b => do
        let n ← env.basePath d b
        if env.baseOk b d then pure (prInt .bool (.ptrCmp c (.upcast d n l.e) r.e .unset))
        else err env "the base class is inaccessible here"
      | _, _ => err env s!"invalid operands to '{op}'"
    | _, _, _ =>
    -- [expr.type]/3: with a pointer to void the composite pointer type is a pointer to void, the other a pointer to an object
    -- type or void (S92: a pointer to function and a pointer to void have none)
    if lt != rt && (lt == .basic .void || rt == .basic .void) && (cmpOp op).isSome && !fnPtr l && !fnPtr r then
      pure (prInt .bool (.ptrCmp ((cmpOp op).getD .eq) l.e r.e .unset))
    -- [expr.type]/4.6: similar pointer types have a composite pointer type, cv-combined ([conv.qual]/3)
    else if lt != rt && Overload.similar lt rt && (cmpOp op).isSome then
      err env "the composite pointer type of similar pointer types is not in the reference yet"
    else if lt != rt then err env s!"invalid operands to '{op}': different pointer types"
    else if op == "-" then pure (prInt ptrdiff (.ptrDiff l.e r.e .unset))               -- [expr.add]/5
    else match cmpOp op with
      | some c => pure (prInt .bool (.ptrCmp c l.e r.e .unset))
      | none => err env s!"invalid operands to '{op}'"
  | .basic lb, .basic rb =>
    if !(lb.isArith && rb.isArith) then err env s!"invalid operands to '{op}'"
    else if lb.isFloating || rb.isFloating then
      let c := usualArithAll t lb rb
      let x := toArith c lb l.e
      let y := toArith c rb r.e
      match floatOp op, cmpOp op with
      | some o, _ => pure (prInt c (.farith o c x y .unset))
      | _, some o => pure (prInt .bool (.fcmp o c x y .unset))
      -- [expr.mul]/2, [expr.shift]/1, [expr.bit.and]/1, [expr.xor]/1, [expr.or]/1
      | _, _ => err env s!"the operands of '{op}' must be integral"
    else if op == "<<" || op == ">>" then
      -- [expr.shift]/1: integral promotions on each operand; the type is the promoted left operand
      let pl := promote t lb
      let pr := promote t rb
      pure (prInt pl (.shift (op == "<<") pl (toInt pl lb l.e) (toInt pr rb r.e)))
    else
      let c := usualArith t lb rb
      match intOp op, cmpOp op with
      | some o, _ => pure (prInt c (.arith o c (toInt c lb l.e) (toInt c rb r.e) .unset))
      | _, some o => pure (prInt .bool (.cmp o c (toInt c lb l.e) (toInt c rb r.e) .unset))
      | _, _ => err env s!"operator '{op}' is not in the reference yet"
  | _, _ => err env s!"invalid operands to '{op}'"

/-- [expr.reinterpret.cast]: whether a reinterpret_cast, or one followed by a const_cast, converts the prvalue
of the operand (/1: after the lvalue-to-rvalue and array-to-pointer conversions) to the type `to`, the
qualifications aside, for the conversions [expr.cast]/4 reaches when no static_cast performs the conversion:
between pointers (/6, /7; /8 between function and object pointers, conditionally-supported, which Clang and GCC
support), between pointers to data members (/10), from a pointer or a `std::nullptr_t` to an integral type
large enough to hold a pointer (/4: implementation-defined, the target's pointer size), from an integral or
enumeration type to a pointer (/5). A cast to a reference type that is no static_cast is not in the reference
yet before this is asked (`staticCast`). -/
def reinterpretable (env : Env) (to : Ty) (r : R) : Bool :=
  let large (b : Basic) : Bool := b.isInteger && env.sizeOfTy (.basic b) ≥ env.sizeOfTy (.ptr false (.basic .void))
  match to, (rvalue r).ty with
  | .ptr .., .ptr .. | .memPtr .., .memPtr .. => true
  | .basic b, .ptr .. | .basic b, .basic .nullptrT => large b
  | .ptr .., .basic b => b.isInteger
  | .ptr .., .enumT _ => true
  | _, _ => false

/-- S90, [expr.const.cast]/4's second and third bullets: the operand of a const_cast to an rvalue reference (`rv`): a glvalue,
or a class prvalue materialized ([conv.rval]; the subset has no array prvalue). -/
def isClassTy : Ty → Bool
  | .classT _ => true
  | _ => false

def constCastOperand (rv : Bool) (r : R) : R :=
  if rv && r.cat == .prvalue && isClassTy r.ty then
    { r with e := tempOf r.const r.ty r.e, cat := .xvalue } else r

/-- [expr.const.cast]: `const_cast<to>(v)` of the operand `r`. /1: to an lvalue reference type, an lvalue;
otherwise a prvalue, the lvalue-to-rvalue, array-to-pointer and function-to-pointer conversions performed on
`v`; "no other conversion shall be performed explicitly using const_cast" than those of /3 and /4. /3: between
similar object pointer or pointer to data member types with the same levels (`Overload.constCastable`), the
result pointing to the same object or member, a null value to a null value: the operand's value, unchanged.
/4: an lvalue of type `T1` to an lvalue of type `T2` by `const_cast<T2&>` if a pointer to `T1` converts to a
pointer to `T2` so, the result referring to the same object: the operand's glvalue, with the target's const;
(S90) a glvalue, or a class prvalue materialized (`constCastOperand`), to an xvalue by `const_cast<T2&&>`. -/

def constCast (env : Env) (to : Ty) (r : R) : Except Err R :=
  match to with
  | .ref tc t rv =>
    -- the result an xvalue for an rvalue reference ([expr.const.cast]/1)
    let r := constCastOperand rv r
    if rv && r.cat == .prvalue then
      err env "a const_cast to an rvalue reference type of a prvalue that is not of a class or array type ([expr.const.cast]/4)"
    else if !rv && r.cat != .lvalue then
      err env "a const_cast to an lvalue reference type of an operand that is not an lvalue ([expr.const.cast]/4)"
    else if !Overload.constCastable (.ptr r.const r.ty) (.ptr tc t) then
      err env "a const_cast to a reference type from an lvalue whose type a const_cast of pointers does not convert to it ([expr.const.cast]/1, /3, /4)"
    -- [I] /4 lets an lvalue that is a bit-field be converted, and neither says whether the result is a
    -- bit-field nor what [class.bit]/3 makes of a reference to non-const naming it; Clang and GCC reject it
    -- (MODEL.md 14, candidate Core issue)
    else if r.bit.isSome then err env "a const_cast of a bit-field is not in the reference yet"
    else pure { e := r.e, ty := t, cat := if rv then .xvalue else .lvalue, const := tc }
  | .ptr .. | .memPtr .. =>
    let pr := rvalue r
    if Overload.constCastable pr.ty to then pure { e := pr.e, ty := to, cat := .prvalue }
    else err env "a const_cast between types that are not similar object pointer or pointer to data member types with the same levels ([expr.const.cast]/1, /3)"
  | _ => err env "a const_cast to a type that is not a pointer, a pointer to data member or an lvalue reference ([expr.const.cast]/1: no other conversion shall be performed explicitly using const_cast)"

/-- [expr.cast]/4: whether the const_cast interpretation of a cast in C-style or functional notation applies,
`constCast`'s conditions being met. -/
def constCastApplies (to : Ty) (r : R) : Bool :=
  match to with
  | .ref tc t rv =>
    (r.cat == .lvalue || (rv && (r.cat == .xvalue || (match r.ty with | .classT _ => true | _ => false)))) &&
      Overload.constCastable (.ptr r.const r.ty) (.ptr tc t)
  | .ptr .. | .memPtr .. => Overload.constCastable (rvalue r).ty to
  | _ => false

/-- [expr.const.cast]/6, /7: whether the conversion of `r` to `to` casts away constness: for a reference type,
as a conversion of a pointer to the operand's type to a pointer to the referenced type does. -/
def castAway (to : Ty) (r : R) : Bool :=
  match to with
  | .ref tc t _ => Overload.castsAwayConst (.ptr r.const r.ty) (.ptr tc t)
  | _ => Overload.castsAwayConst (rvalue r).ty to

/-- [expr.static.cast], and [expr.cast]/4, [expr.type.conv]/2 for a static_cast in C-style or functional
notation (`kind`), with its additional conversions to and from inaccessible base classes: `static_cast<to>`
of `r`, the conversions that are also implicit, plus those of /2, /7, /8, /10 to /12; `c` the top-level const
of the target, which a prvalue of class type keeps ([expr.type]/2). In C-style or functional notation a
conversion no static_cast performs is a reinterpret_cast where one converts so (`reinterpretable`). -/
def staticCast (env : Env) (kind : CastKind) (c : Bool) (to : Ty) (r : R) : Except Err R :=
  -- [expr.cast]/4: a cast in C-style or functional notation may convert to or from an
  -- inaccessible base class
  let anyAcc := kind != .static
  -- [expr.static.cast], [expr.cast], [expr.type.conv] for conversions that are also implicit,
  -- plus the conversion from void* ([expr.static.cast]/12)
  let pr := rvalue r
  let byDirect : Except Err R :=
    -- S72: the cast's own value is carried by the use it is the operand of (`carry`), not here
    match convertDirect env to r false with
    -- [expr.static.cast]/4, [expr.type]/2: a prvalue of type `const T` for a class `T`
    | .ok v => pure { e := v, ty := to, cat := .prvalue, const := prvalueConst c to }
    | .error e =>
      -- [expr.cast]/4: in C-style or functional notation, a conversion no static_cast performs may be
      -- a reinterpret_cast
      if kind != .static && !isNotYet e && reinterpretable env to r then
        err env "a cast in C-style or functional notation that is a reinterpret_cast ([expr.cast]/4, [expr.reinterpret.cast]) is not in the reference yet"
      else .error e
  match to, pr.ty with
  -- [expr.static.cast]/4: the operand is a discarded-value expression
  | .basic .void, _ => pure { e := .comma (discard env.target r) (.intLit .int 0), ty := .basic .void, cat := .prvalue }
  | .ptr tc tt, .ptr fc (.basic .void) =>
    if tc || !fc then pure { e := if tt == .basic .void then pr.e else .fromVoid tt pr.e, ty := to, cat := .prvalue }
    else err env "a cast cannot remove const here"
  | .ptr tc tt, .ptr fc ft =>
    match env.baseSteps tt ft, env.baseSteps ft tt, tt, ft with
    -- [expr.static.cast]/10: to a pointer to a derived class, with at least the qualification;
    -- ill-formed without a valid conversion from a pointer to the derived class to a pointer to
    -- the base class ([conv.ptr]/3: an ambiguous or an inaccessible base)
    | some _, _, .classT d, .classT b =>
      if !(tc || !fc) then err env "a cast cannot remove const here"
      -- /10: not from a virtual base class or a base class of one; in C-style notation too
      -- ([expr.cast]/4 converts only from a non-virtual base class)
      else if env.view.transitivelyVirtual d b then err env "a cast to a derived class from a virtual base class or a base class of one"
      else do
        let n ← env.basePath d b
        if !anyAcc && !env.baseOk b d then err env "the base class is inaccessible here"
        else pure { e := .downcast d n pr.e, ty := to, cat := .prvalue }
    -- [conv.ptr]/3: to a pointer to a base class
    | _, some _, .classT b, .classT d =>
      if !(tc || !fc) then err env "a cast cannot remove const here"
      else do
        let n ← env.basePath d b
        if !anyAcc && !env.baseOk b d then err env "the base class is inaccessible here"
        else pure { e := .upcast d n pr.e, ty := to, cat := .prvalue }
    | _, _, _, _ => byDirect
  | .memPtr tc tq tt, .memPtr fc fq ft =>
    if tt != ft || tc == fc then byDirect
    -- [expr.static.cast]/11: to a pointer to member of a base class, with at least the
    -- qualification; ill-formed without a valid conversion back ([conv.mem]/2: an ambiguous, a
    -- transitively virtual or an inaccessible base, the access aside in C-style or functional
    -- notation, [expr.cast]/4)
    else if env.view.derived fc tc then
      if !(tq || !fq) then err env "a cast cannot remove const here"
      else do
        let _ ← env.memPtrToDerived fc tc pr.e anyAcc
        let p ← env.basePath fc tc
        pure { e := .memPtrCast fc p pr.e, ty := to, cat := .prvalue }
    -- [expr.static.cast]/4: as `T t(E)`, [conv.mem]/2; [expr.cast]/4: also from an inaccessible
    -- base class
    else if env.view.derived tc fc then
      if !(tq || !fq) then err env "a cast cannot remove const here"
      else do pure { e := ← env.memPtrToDerived tc fc pr.e anyAcc, ty := to, cat := .prvalue }
    else byDirect
  | .ref c t rv, _ =>
    -- [expr.static.cast]/1: the result is an lvalue for an lvalue reference type, an xvalue for an rvalue reference to an
    -- object type (S90)
    let cat : Cat := if rv then .xvalue else .lvalue
    -- [expr.static.cast]/5: otherwise as `T t(E);` for an invented variable `t`, the result `t`: an lvalue
    -- designating the object the reference binds, a temporary materialized there (`RefUse.cast`: the
    -- full-expression's, a const object, [dcl.init.ref]/5) unless it binds directly; user-defined conversions as
    -- [dcl.init.ref]/5.4.1 (`bindRef`'s `convertTo`). [expr.cast]/4: a cast in C-style or functional notation to a
    -- reference to a non-const type that no static_cast performs: the static_cast to a reference to const followed
    -- by a const_cast, where that binds a temporary or an rvalue, stops ([I] CWG 2878, open, questions that model
    -- for C-style casts to reference types, MODEL.md 14); otherwise for a glvalue a reinterpret_cast
    -- ([expr.reinterpret.cast]/11), which stops
    let reinterp := "a cast in C-style or functional notation that is a reinterpret_cast ([expr.cast]/4, [expr.reinterpret.cast]) is not in the reference yet"
    let viaTemp (x : R) : Except Err R := do
      if kind != .static && !c && !rv then
        match bindRef env true t false x .cast with
        | .ok _ => err env "a cast in C-style or functional notation to a reference to a non-const type, as a static_cast to a reference to const followed by a const_cast, of an rvalue or binding a temporary ([expr.cast]/4; CWG 2878) is not in the reference yet"
        | .error e => if !isNotYet e && x.cat != .prvalue then err env reinterp else pure ()
      match bindRef env c t rv x .cast with
      | .ok (.addr e, _) => pure { e := e, ty := t, cat := cat, const := c }
      | .ok _ => err env "internal: a cast to a reference type"
      | .error e => if kind != .static && !isNotYet e && x.cat != .prvalue then err env reinterp else .error e
    match env.baseSteps t r.ty, t, r.ty with
    -- [expr.static.cast]/2: an lvalue of a base class to a reference to a derived class, and (S90) an xvalue of one to an
    -- rvalue reference to it; a prvalue is not one (/5's `T t(E)`, a user-defined conversion), nor an xvalue to an
    -- lvalue reference
    | some _, .classT d, .classT b => do
      -- [basic.lval]/7: a class prvalue operand is materialized, an xvalue (S90: observable for an rvalue reference), its
      -- destructor potentially invoked ([class.temporary]/1)
      let r ← if rv && r.cat == .prvalue then do
          env.dtorCheck r.ty; pure { r with e := tempOf r.const r.ty r.e, cat := .xvalue }
        else pure r
      if r.cat == .prvalue || (r.cat == .xvalue && !rv) then viaTemp r
      else if r.const && !c then err env "a cast cannot remove const here"
      -- /2: not from a virtual base class or a base class of one
      else if env.view.transitivelyVirtual d b then err env "a cast to a derived class from a virtual base class or a base class of one"
      else do
        let n ← env.basePath d b
        if !anyAcc && !env.baseOk b d then err env "the base class is inaccessible here"
        else pure { e := .refGlv (.downcastRef d n (.addr r.e)), ty := t, cat := cat, const := c }
    | _, _, _ => do
      -- [expr.static.cast]/5: as `T t(E)`, for a reference bound directly to an lvalue of the type or of a class derived
      -- from it; /3 (S90): an lvalue to an rvalue reference to a type reference-compatible with its type, the result
      -- referring to the object or its base class subobject, a bit-field's value materialized (`viaTemp`); an xvalue
      -- binds an rvalue reference directly by /5
      let r' ← env.asBase t (refPrvalue c r) anyAcc
      if (r'.cat == .lvalue || (rv && r'.cat == .xvalue)) && r'.ty == t && (c || !r'.const) && r'.bit.isNone then
        pure { e := r'.e, ty := t, cat := cat, const := c }
      else if rv && r'.cat == .lvalue && r'.bit.isSome then viaTemp { rvalue r' with bit := none }
      else viaTemp r'
  | .enumT id, _ =>
    -- [expr.static.cast]/8
    let range := fun (i : EnumInfo) => if i.fixed then none else some (i.lo, i.hi)
    match env.enum? id, intValue env pr true, pr.ty with
    | some i, some (v, _), _ =>
      pure { e := .enumConv i.underlying (range i) v, ty := to, cat := .prvalue }
    | some i, none, .basic fb =>
      -- from a floating-point type: to the underlying type ([conv.fpint]), then to the enumeration
      if fb.isFloating then
        pure { e := .enumConv i.underlying (range i) (.floatConv i.underlying fb pr.e), ty := to, cat := .prvalue }
      else err env "cannot cast this to an enumeration"
    | _, _, _ => err env "cannot cast this to an enumeration"
  | .basic b, .enumT _ =>
    -- [expr.static.cast]/7: also from a scoped enumeration, to an integral or a
    -- floating-point type
    match intValue env pr true with
    | some (v, u) =>
      if b.isArith then pure { e := toArith b u v, ty := to, cat := .prvalue }
      else err env "cannot cast an enumeration to this type"
    | none => err env "cannot cast an enumeration to this type"
  | _, _ => byDirect

/-- [expr.cast]/4, [expr.type.conv]/2: a cast in C-style or functional notation (`kind`), the operand `r`, the
target `to`: "the interpretation that appears first in the list is used, even if a cast resulting from that
interpretation is ill-formed". One that casts away no constness (`castAway`) is a static_cast if one performs it
(the const_cast interpretation, which applies to some, gives what the static_cast gives: the same pointer value
or object), else a reinterpret_cast or not a cast (`staticCast`). One that casts away constness: a const_cast if
it applies; never a static_cast ([expr.static.cast]/1); a static_cast followed by a const_cast, the static_cast
to the target with the operand's qualifications added at each level (`Overload.addConstOf`; [I] the only
intermediate type the subset can write: the example's two ways need conversion functions), the const_cast
leaving its value or object unchanged; else a reinterpret_cast followed by a const_cast, not in the reference
yet (`staticCast`). -/
def castExpr (env : Env) (kind : CastKind) (c : Bool) (to : Ty) (r : R) : Except Err R :=
  if kind == .static || !castAway to r then staticCast env kind c to r
  else if constCastApplies to r then constCast env to r
  else match to with
    | .ref tc t rv => do
      let s ← staticCast env kind c (.ref (tc || r.const) (Overload.addConstOf t r.ty) rv) r
      -- the static_cast binds a temporary of its own or an rvalue: [I] CWG 2878 (`staticCast`)
      let own := match s.e with | .constObj (.temp ..) => true | _ => false
      if !tc && (r.cat != .lvalue || own) then
        err env "a cast in C-style or functional notation to a reference to a non-const type, as a static_cast to a reference to const followed by a const_cast, of an rvalue or binding a temporary ([expr.cast]/4; CWG 2878) is not in the reference yet"
      else pure { s with ty := t, const := tc }
    | _ => do
      let s ← staticCast env kind c (Overload.addConstOf to (rvalue r).ty) r
      pure { s with ty := to }

/-- An lvalue that can be assigned to ([expr.assign]/1: a modifiable lvalue). -/
def modifiable (env : Env) (r : R) : Except Err Unit :=
  if r.cat != .lvalue then err env "the left operand is not an lvalue"
  else if r.const then err env "assignment to a const object"
  else match r.ty with
    | .array .. => err env "an array is not assignable"
    -- S92, [basic.lval]/10: a function lvalue is no modifiable lvalue ([expr.assign]/2, [expr.pre.incr]/1)
    | .func .. => err env "a function lvalue is not a modifiable lvalue ([basic.lval]/10)"
    | _ => pure ()

abbrev Inits := List (List Nat × TExpr)

/-- The value of the scalar at `path` in a constant object, if the path is in bounds: through the
elements of arrays and the subobjects of classes (`L`), a union's only if it is its active member (`unionActive`: since
S57 the one its record names, none if it has none; before, the one the object's values write to, or its first if they
write to none, [class.union.general]/2, [dcl.init.general]/5);
a bit-field's the value its writes hold, reduced by `bitValue` where they are kept (`bitVals`; S49, before none: the
machine decided a bit-field's value alone, MODEL.md 14). A scalar no write reaches is zero. -/
def constCell (L : Layouts) : Ty → List (List Nat × CVal) → List Nat → List Nat → Option CVal
  | .array _ et n, inits, i :: rest, done =>
    if i < n then constCell L et inits rest (i :: done) else none
  | .array .., _, [], _ => none
  | .classT c, inits, k :: rest, done =>
    match L.cls? c with
    | some cl =>
      if cl.isUnion && unionActive inits done.reverse != some k then none
      -- (S56) after a class's members, a virtual base class subobject of a most derived object by its index
      -- (`ClassLayout.vbases`, `Layouts.typeAt`), the canonical path `constPath` gives
      else match cl.members[k]? <|> (cl.vbases[k - cl.members.length]?).map Ty.classT with
        | some mt => constCell L mt inits rest (k :: done)
        | none => none
    | none => none
  | .classT _, _, [], _ => none
  | t, inits, [], done => some ((inits.lookup done.reverse).getD (CVal.zeroOf t))
  | _, _, _ :: _, _ => none

/-- [class.bit]/4, [expr.assign]/4, [dcl.init.general]/15.9: the writes `vals` to the scalars of an object of type `ty`,
by their paths in it, as the object holds them: a write to a bit-field reduced by `bitValue` at the bit-field's width
and type (`Layouts.bitFieldAt`), as the machine's stores reduce it (MODEL.md 14 [I]); every other write unchanged
(S49). Constant evaluation keeps an object's values only through it (`Env.storeConst`, `CRoot.temp`, `Env.foldInit`),
so a copy (`Consts.copyOf`) copies the values held. -/
def bitVals (t : Target) (L : Layouts) (ty : Ty) (vals : List (List Nat × CVal)) : List (List Nat × CVal) :=
  vals.map fun (p, v) => match v, L.bitFieldAt ty p with
    | .int x, some (w, bt) => (p, .int (bitValue t L bt w x))
    | v, _ => (p, v)

/-- The value of the scalar a constant glvalue designates, read by the lvalue-to-rvalue conversion: of an object
usable in constant expressions whose values constant evaluation represents (`Consts.vals`), or of an element of a
string literal object ([expr.const.init]/8), the code unit as a value of its element type; none otherwise. -/
def constRead (t : Target) (L : Layouts) (consts : Consts) (loc : CLoc) : Option CVal :=
  match loc.root with
  | .obj o _ => do
    let (ty, vals) ← consts.vals.lookup o
    constCell L ty vals loc.path []
  | .str b us _ => match loc.path with
    | [i] => us[i]?.map fun u => .int (convertInt t b (Int.ofNat u))
    | _ => none
  | .typeInfo _ => none
  -- a temporary created within the evaluation: its values (S48)
  | .temp ty vals => constCell L ty (vals.map fun (p, v) => (p, v.val)) loc.path []

/-- The pointer to the object a constant glvalue designates ([expr.unary.op]/3): to its element of the array it is
an element of, or to it as the element of a single-element array ([expr.add]/4, footnote); none where constant
evaluation does not know the type of its root's object. -/
def Consts.ptrTo (consts : Consts) (L : Layouts) (loc : CLoc) : Option CPtr :=
  match loc.path.getLast? with
  | none => some (.elem loc 0 1 true)
  | some i => do
    let rt ← consts.rootTy loc.root
    let arr := { loc with path := loc.path.dropLast }
    match L.typeAt rt arr.path with
    | .array _ _ n => some (.elem arr i n false)
    | _ => some (.elem loc 0 1 true)

/-- The array-to-pointer conversion of a constant glvalue designating an array ([conv.array]): the pointer to its
first element. -/
def Consts.decayOf (consts : Consts) (L : Layouts) (loc : CLoc) : Option CPtr := do
  let rt ← consts.rootTy loc.root
  match L.typeAt rt loc.path with
  | .array _ _ n => some (.elem loc 0 n false)
  | _ => none

/-- The object a pointer value points to ([expr.unary.op]/1): none for the null pointer value and a pointer past the
end of an array. -/
def CPtr.target : CPtr → Option CLoc
  | .null => none
  | .elem a i n single => if i < n then some (if single then a else { a with path := a.path ++ [i] }) else none
  -- S92: a function is no object
  | .fn _ => none

/-- [expr.add]/4: a pointer value plus `j`: the null pointer value plus 0 is the null pointer value; a pointer to
element `i` of an array of `n` elements points to element `i + j` if `0 ≤ i + j ≤ n`; none (undefined) otherwise. -/
def CPtr.add (p : CPtr) (j : Int) : Option CPtr :=
  match p with
  | .null => if j == 0 then some .null else none
  | .elem a i n s =>
    let k := Int.ofNat i + j
    if 0 ≤ k && k ≤ Int.ofNat n then some (.elem a k.toNat n s) else none
  -- S92: no arithmetic on a pointer to function (ill-formed, [expr.add]/1)
  | .fn _ => none

/-- [expr.add]/5: the difference of two pointer values: 0 for two null pointer values, `i - j` for elements `i` and
`j` of one array object; none (undefined) otherwise. -/
def CPtr.diff : CPtr → CPtr → Option Int
  | .null, .null => some 0
  -- two temporaries created within the evaluation are two array objects, whatever their values (S48)
  -- S54: and two string literal objects of evaluations within the evaluation under way (`CRoot.str _ _ none`) are two
  -- evaluations, whose objects can be two ([lex.string]/9): undefined if they are, so not a core constant expression
  | .elem a i n s, .elem b j m s' =>
    if a == b && !a.root.isTemp && !a.root.isFreshStr && n == m && s == s' then some (Int.ofNat i - Int.ofNat j) else none
  | _, _ => none

/-- The offset in bytes, within its root's object, of the address a pointer value represents
([basic.compound]/3), and the size of the root's object (`Layouts.offsetOf`, `sizeAlign`); none for the null pointer
value and where constant evaluation does not know the root's type. -/
def CPtr.offset (t : Target) (L : Layouts) (consts : Consts) : CPtr → Option (Nat × Nat)
  | .null => none
  | .fn _ => none
  | .elem a i _ single => do
    let rt ← consts.rootTy a.root
    let base := Layouts.offsetOf t L rt a.path
    let et := if single then L.typeAt rt a.path else L.typeAt rt (a.path ++ [0])
    some (base + i * (L.sizeAlign t et).1, (L.sizeAlign t rt).1)

/-- How two constant pointer values compare ([expr.eq]/4, [expr.rel]/4, /5): `lt`, `eq`, `gt`; `ne`, unequal and
neither required to compare greater than the other; `unspec`, the equality comparison's result unspecified
([expr.eq]/4.1); `unknown`, where the subset cannot decide. -/
inductive PtrOrd where
  | lt | eq | gt | ne | unspec | unknown
  /-- S54: an equality comparison of pointers to two string literal objects of different evaluations of string-literals
  that could be one object with both at one offset (`couldOverlap`): [expr.const.core]/2's bullet on potentially
  non-unique objects, not a core constant expression. -/
  | nonUnique
  deriving DecidableEq, Repr

/-- [expr.rel]/4: the order of two pointers into one object at different addresses, by the paths of the
(possibly-hypothetical) elements or objects they point to (`a` and `b`, of type `ty`): at the first step where they
differ, the higher subscript of an array compares greater, and the later declared of two non-static data members of
a class that is not a union; otherwise neither (`ne`: base class subobjects, union members, an object and its
subobject). The subset has no subobject of zero size. -/
def ptrOrder (L : Layouts) : Ty → List Nat → List Nat → PtrOrd
  | .array _ e _, x :: xs, y :: ys =>
    if x == y then ptrOrder L e xs ys else if x < y then .lt else .gt
  | .classT c, x :: xs, y :: ys =>
    match L.cls? c with
    | some cl =>
      if x == y then ptrOrder L (cl.members.getD x (.basic .void)) xs ys
      else if cl.isUnion || x < cl.bases || y < cl.bases || x ≥ cl.members.length || y ≥ cl.members.length then .ne
      else if x < y then .lt else .gt
    | none => .unknown
  | _, _, _ => .ne

/-- Whether a string literal object holding the code units `xs` at some offset and the code units `ys` at another could be
one object in which the element `i` of the first and the element `j` of the second are at one offset ([lex.string]/9:
"string literal objects are potentially non-unique", [intro.object]/9; S53, moved here from the machine by S54, so the
pure evaluators' `cmpPtr` and the machine's `nonUnique` decide it by one function): the two sequences agree wherever they overlap
when the first is placed `j - i` units before the second, or after it. -/
def couldOverlap (xs ys : List Nat) (i j : Nat) : Bool :=
  -- the offset of the second's first unit in the first's coordinates: d = i - j
  (List.range xs.length).all fun k =>
    let m := Int.ofNat k - (Int.ofNat i - Int.ofNat j)
    if 0 ≤ m && m < Int.ofNat ys.length then xs[k]? == ys[m.toNat]? else true

/-- [expr.eq]/4, [expr.rel]/4, /5 on constant pointer values: null pointer values are equal, and unequal to a
pointer to or past an object; pointers into two different objects are unequal, unless one represents the address of
a complete object and the other the address past the end of another ([expr.eq]/4.1: unspecified); pointers into one
object compare by their addresses, and if these differ by `ptrOrder`. Pointers to `type_info` objects are `unknown`; to
string literal objects (S54), by the evaluations of string-literals they are associated with ([basic.compound]/4). -/
def cmpPtr (t : Target) (L : Layouts) (consts : Consts) (p q : CPtr) : PtrOrd :=
  match p, q with
  | .null, .null => .eq
  | .null, .elem .. | .elem .., .null => .ne
  -- S92, [expr.eq]/4: pointers to functions compare equal iff both point to the same function, or both are null; [expr.rel]/5:
  -- unequal ones are ordered by no rule (its note: unspecified)
  | .fn f, .fn g => if f == g then .eq else .ne
  | .fn _, _ | _, .fn _ => .ne
  | .elem a i _ sa, .elem b j _ sb =>
    -- the comparison of two pointers into objects constant evaluation knows as such
    let generic : PtrOrd :=
      match p.offset t L consts, q.offset t L consts, consts.rootTy a.root with
      | some (x, sx), some (y, sy), some rt =>
        -- two temporaries created within the evaluation are two objects, whatever their values ([intro.object]/9; S48)
        if a.root != b.root || a.root.isTemp then
          if (x == 0 && y == sy) || (y == 0 && x == sx) then .unspec else .ne
        else if x == y then .eq
        else
          -- the path of the (possibly-hypothetical) element pointed to; a pointer past an object that is not an
          -- array element is ordered only against a pointer to that object
          match sa, sb with
          | true, true => if a == b then (if i < j then .lt else .gt) else
              if i == 0 && j == 0 then ptrOrder L rt a.path b.path else .ne
          | true, false => if i == 0 then ptrOrder L rt a.path (b.path ++ [j]) else .ne
          | false, true => if j == 0 then ptrOrder L rt (a.path ++ [i]) b.path else .ne
          | false, false => ptrOrder L rt (a.path ++ [i]) (b.path ++ [j])
      | _, _, _ => .unknown
    match a.root, b.root with
    -- S54: two string literal objects of one evaluation of a string-literal are one, compared as any object (the draft's
    -- `b3`, `p == p`); of two evaluations, the bullet on potentially non-unique objects where `couldOverlap` holds, two
    -- objects otherwise (`b5`, `b6`); of different element types, which may share an address ([intro.object]/9),
    -- unknown (before S54 every comparison of two was unknown, S41's [I])
    | .str b1 u1 k1, .str b2 u2 k2 =>
      if b1 != b2 then .unknown
      else if k1.isSome && k1 == k2 && u1 == u2 then generic
      else if couldOverlap u1 u2 i j then .nonUnique
      else .ne
    | .typeInfo _, _ | _, .typeInfo _ => .unknown
    | _, _ => generic

/-- The result of a pointer comparison by `op`, if specified ([expr.eq]/4, [expr.rel]/5). -/
def ptrCmpResult (op : CmpOp) (o : PtrOrd) : Option Bool :=
  match op, o with
  | .eq, .eq | .ne, .lt | .ne, .gt | .ne, .ne => some true
  | .ne, .eq | .eq, .lt | .eq, .gt | .eq, .ne => some false
  | .lt, .lt | .gt, .gt | .le, .lt | .le, .eq | .ge, .gt | .ge, .eq => some true
  | .lt, .gt | .lt, .eq | .gt, .lt | .gt, .eq | .le, .gt | .ge, .lt => some false
  | _, _ => none

/-- The path, in an object of type `rt`, of the base class subobject at the path of base-specifiers `n` from the
subobject at `path`, of class `cls`: as the machine's `stepsTo` steps (`upcastPtr`, `TExpr.base`), a step through a
virtual base class to its subobject in the most derived object containing it (`Layouts.canon`), every other step
appended (S46). -/
def upcastPath (L : Layouts) (rt : Ty) : Lookup.ClassId → List Nat → List Nat → List Nat
  | _, path, [] => path
  | cls, path, k :: rest =>
    let path' := match L.cls? cls with
      | some c => if c.isVirtualSlot k || k ≥ c.members.length then
          (if L.anyVirtual then L.canon rt (path ++ [k]) else path ++ [k])
        else path ++ [k]
      | none => path ++ [k]
    match (L.cls? cls).bind (·.members[k]?) with
    | some (.classT b) => upcastPath L rt b path' rest
    | _ => path'

/-- [conv.ptr]/3 on a constant pointer value: the null pointer value to the null pointer value; a pointer to an object
of class `cls` to its base class subobject at the path `n` (`upcastPath`, through the most derived object for a virtual
base class: S46, [expr.const.core]/2 lists no conversion to a base class, and an object whose lifetime did not begin
within the evaluation is within its lifetime throughout it, /9); none where it is undefined, a pointer past the end or
to an object of another type ([defns.undefined]), or constant evaluation does not know the root's type. -/
def Consts.upcast (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) : CPtr → Option CPtr
  | .null => some .null
  | p => do
    let loc ← p.target
    let rt ← consts.rootTy loc.root
    if L.typeAt rt loc.path != .classT cls then none
    else consts.ptrTo L { loc with path := upcastPath L rt cls loc.path n }

/-- [expr.static.cast]/10, /2 on a constant pointer value: the null pointer value to the null pointer value; a pointer
to the base class subobject at the path `n` of an object of class `cls` to that object, as the machine's `.downcast`
finds it (the path ends with `n`); none where it is undefined (another object, past the end) or constant evaluation
does not know the root's type (S46). -/
def Consts.downcast (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) : CPtr → Option CPtr
  | .null => some .null
  | p => do
    let loc ← p.target
    let rt ← consts.rootTy loc.root
    let pre := loc.path.take (loc.path.length - n.length)
    if loc.path.length < n.length || loc.path.drop pre.length != n || L.typeAt rt pre != .classT cls then none
    else consts.ptrTo L { loc with path := pre }

/-- The values of the scalars of the constant object a glvalue designates, by their paths in it, in the order of the
writes: those a copy by a trivial copy constructor writes ([class.copy.ctor]/12, /15), from an object usable in constant
expressions whose values constant evaluation represents (`Consts.vals`) or a temporary created within the evaluation
(`CRoot.temp`); none otherwise. -/
def Consts.copyOf (consts : Consts) (L : Layouts) (loc : CLoc) : Option (List (List Nat × CVal)) := do
  -- S65: a copy of an object without scalars (an empty class's, `std::nothrow`) reads no scalar, so it applies no
  -- lvalue-to-rvalue conversion ([class.copy.ctor]/15: a memberwise copy of no member), whether or not the object is usable
  -- in constant expressions ([expr.const.core]/2; before S65 such a copy of one that is not was not constant)
  if ((consts.rootTy loc.root).map fun rt => L.cellCount (L.typeAt rt loc.path)) == some 0 then return []
  let (rt, vs) ← (match loc.root with
    | .obj o _ => consts.vals.lookup o
    | .temp ty vals => some (ty, vals.map fun (q, v) => (q, v.val))
    | _ => none)
  let pre := loc.path
  -- S57: the copy's reads ([class.copy.ctor]/15) are of objects within their lifetime: the subobject copied is within the
  -- active member of each union on its path, else it reads a non-active member ([expr.const.core]/2; before S57 such a copy
  -- read zeros)
  if (L.unionSteps rt [] pre).any fun (u, k) => unionActive vs u != some k then none
  some (vs.reverse.filterMap fun (q, v) => if pre.isPrefixOf q then some (q.drop pre.length, v) else none)

/-- A constant scalar value at a path, as a list of writes. -/
def scalarWrite (p : List Nat) (i : Option Int) (q : Option CPtr) (m : Option (Option MemPtrV)) :
    Option (List (List Nat × CVal)) :=
  match i, q, m with
  | some v, _, _ => some [(p, .int v)]
  | none, some v, _ => some [(p, .ptr v)]
  | none, none, some v => some [(p, .memPtr v)]
  | none, none, none => none


/-- The object whose dynamic type a `dynamic_cast` or polymorphic `typeid` reads, as constant evaluation finds it (S50):
the type of the root's object, the path of the most derived object containing the subobject the operand points to
(`Layouts.latticeRoot`, as the machine's record holds it, [intro.object]/6), the canonical path of that subobject in it,
and the class of the most derived object, which is its dynamic type. -/
structure DynObj where
  rt : Ty
  md : List Nat
  sub : List Nat
  cls : ClassId
  deriving Repr

/-- [I] (MODEL.md 9.2, S50) Whether constant evaluation knows the dynamic type of the objects of a root: a temporary
created within the evaluation ([expr.const.core]/2), and an object usable in constant expressions whose values constant
evaluation represents (`Consts.vals`: a constexpr variable, a temporary of a const-qualified type a reference usable in
constant expressions extends, [expr.const.init]/8), and their subobjects. No object is under construction or destruction
within a constant evaluation of the subset, which has no constexpr constructor or destructor that is user-provided, so
the class of such a most derived object ([intro.object]/6) is its dynamic type ([defns.dynamic.type]): a variable is
in `Consts.vals` only after its initialization, so one used in its own initializer is not known. Every other object's
dynamic type is constexpr-unknown ([expr.const.core]/9), however designated: a variable not usable in constant
expressions, the object a reference not usable in constant expressions binds (which constant evaluation never
designates), a temporary that is not usable, a `type_info` object (whose dynamic type is implementation-defined,
[expr.typeid]/1), a string literal object. -/
def Consts.dynKnown (consts : Consts) : CRoot → Bool
  | .obj o _ => (consts.vals.lookup o).isSome && !consts.unusable.contains o
  | .temp .. => true
  | _ => false

/-- The table of a polymorphic class, of those complete so far (`Consts.dyn`). -/
def Consts.dynTable (consts : Consts) (c : ClassId) : Option DynCast.DynClass := consts.dyn.find? (·.cls == c)

/-- The object a constant pointer to an object of the polymorphic class `cls` points to, for its dynamic type (`DynObj`):
undefined if it points to no object ([expr.unary.op]/1: the null pointer value, past the end) or to one whose type is
not `cls` ([expr.dynamic.cast]/7, [expr.typeid]/4: the machine's `otherType`); `dynUnknownVia` if constant evaluation
does not know its dynamic type (`Consts.dynKnown`; `whyNot` tells the operands /2's bullet names, `NotConstant.dynUnknown`);
`unknown` where it does not know its root's type. Every object constant evaluation designates is within its lifetime
([expr.const.core]/9, /2), as /7 requires (S50). -/
def Consts.dynObj (consts : Consts) (L : Layouts) (cls : ClassId) (p : CPtr) : Except NotConstant DynObj :=
  match p.target with
  | none => .error .undefined
  | some loc =>
    if !consts.dynKnown loc.root then .error .dynUnknownVia
    else match consts.rootTy loc.root with
    | none => .error .unknown
    | some rt =>
      if L.typeAt rt loc.path != .classT cls then .error .undefined
      else
        let md := L.latticeRoot rt loc.path
        match L.typeAt rt md with
        | .classT m => .ok { rt := rt, md := md, sub := loc.path.drop md.length, cls := m }
        | _ => .error .unknown

/-- [expr.dynamic.cast]/6 to /10 on a constant pointer value to an object of the polymorphic class `cls`, cast to a pointer
to class `c` (`some c`) or to cv void (`none`), as the machine's `dynCastPtr` casts it: the null pointer value to the null
pointer value (/6); a pointer to the most derived object for `void` (/8); else the run-time check `DynCast.cast` on the
table of the most derived object's class (/9), the result formed through the most derived object (`Layouts.canon`), or the
null pointer value when it fails (/10). The reasons of `Consts.dynObj` otherwise (S50). -/
def Consts.dynCastPtr (consts : Consts) (L : Layouts) (cls : ClassId) (tgt : Option ClassId) (p : CPtr) :
    Except NotConstant CPtr :=
  match p with
  | .null => .ok .null
  | p => do
    let d ← consts.dynObj L cls p
    let root := (p.target.map (·.root)).getD (.obj (.var ⟨0⟩) false)
    let ptrAt (path : List Nat) : Except NotConstant CPtr :=
      match consts.ptrTo L { root := root, path := path } with
      | some q => .ok q
      | none => .error .unknown
    match tgt with
    | none => ptrAt d.md
    | some c =>
      match consts.dynTable d.cls with
      | none => .error .unknown
      | some m => match DynCast.cast consts.dynTable m d.sub c with
        | some rp => ptrAt (L.canon d.rt (d.md ++ rp))
        | none => .ok .null

/-- [expr.dynamic.cast]/10 for a glvalue operand at the constant address `p`, cast to an lvalue reference to class `c`: the
address of the result of `Consts.dynCastPtr`'s check; its failure throws an exception of a type that would match a
handler of type `std::bad_cast`, not a core constant expression ([expr.const.core]/2: `badCast`, or `badCastUnreachable`
where no definition of `std::bad_cast` is reachable, `Consts.badCast`); a glvalue's address is never the null pointer
value ([expr.unary.op]/1: undefined, as the machine's `dynCastRef` says) (S50). -/
def Consts.dynCastRefPtr (consts : Consts) (L : Layouts) (cls c : ClassId) (p : CPtr) : Except NotConstant CPtr :=
  match p with
  | .null => .error .undefined
  | p => do
    match ← consts.dynCastPtr L cls (some c) p with
    | .null => .error (if consts.badCast then .badCast else .badCastUnreachable)
    | q => .ok q

/-- [expr.typeid]/4 on the constant pointer `p` to a glvalue of the polymorphic class `cls` (with `star`, the operand is
`*p`): a pointer to the `type_info` object of the class of the most derived object (`CRoot.typeInfo`, the object the
machine's `typeInfoLoc` gives, `Program.typeInfos` having one for every polymorphic class when a polymorphic `typeid`
exists); /3: the null pointer value as the operand of `*` throws (`badTypeid`); otherwise the null pointer value is an
indirection through it, undefined ([expr.unary.op]/1). The reasons of `Consts.dynObj` otherwise (S50). -/
def Consts.typeidPtr (consts : Consts) (L : Layouts) (cls : ClassId) (star : Bool) (p : CPtr) : Except NotConstant CPtr :=
  match p with
  | .null => .error (if star then .badTypeid else .undefined)
  | p => do
    let d ← consts.dynObj L cls p
    pure (.elem { root := .typeInfo (.classT d.cls) } 0 1 true)

/-- [type.info]: `operator==` of the implementation's `std::type_info` (`Consts.typeInfoEq`) on two constant glvalues that
designate `type_info` objects: whether they describe the same type, by the types (`typeidTy` normalized them), never by
the objects' addresses (one object per type is a policy entry of component 12, not the draft's); none otherwise (S50). -/
def typeInfoSame (x y : CLoc) : Option Bool :=
  match x.root, x.path, y.root, y.path with
  | .typeInfo u, [], .typeInfo v, [] => some (u == v)
  | _, _, _, _ => none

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
  | .ucharValue a => constEval t L consts a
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
  -- [type.info]: the implementation's `type_info::operator==`, constexpr, in operator notation (`!=` is `!(x == y)`,
  -- [over.match.oper]/10); its argument a reference, the address of the glvalue (S50)
  | .opCall _ (.mcall _ f o [a] _ _ _) _ =>
    if consts.typeInfoEq != some f then none else do
    let x ← constPath t L consts o
    let y ← (← constPtr t L consts a).target
    let r ← typeInfoSame x y
    pure (if r then 1 else 0)
  | _ => none
/-- The value of a constant expression of pointer type ([basic.compound]/3): the null pointer value, the address of
an object a constant glvalue designates, the array-to-pointer conversion of one, a pointer read from an object
usable in constant expressions, and pointer arithmetic within an array object ([expr.add]/4), none where it is
undefined. -/
def constPtr (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option CPtr
  | .nullPtr => some .null
  -- S92: the pointer to a function, a constant ([expr.const.const]/2)
  | .fnAddr f => some (.fn f)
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
  -- [conv.ptr]/3, [expr.static.cast]/10, /2 (S46)
  | .upcast cls n p => do consts.upcast L cls n (← constPtr t L consts p)
  | .downcast cls n p | .downcastRef cls n p => do consts.downcast L cls n (← constPtr t L consts p)
  -- [expr.dynamic.cast]/6 to /10, [expr.typeid]/3, /4, where the dynamic type is known (S50)
  | .dynCast cls tgt p => do (consts.dynCastPtr L cls tgt (← constPtr t L consts p)).toOption
  | .dynCastRef cls c p => do (consts.dynCastRefPtr L cls c (← constPtr t L consts p)).toOption
  -- S75: the machine's check of a dynamic_cast whose result is its operand (/3, /4): the operand (MODEL.md 9.1's S75 [D])
  | .dynCheck _ _ p => constPtr t L consts p
  | .typeidDyn cls star p => do (consts.typeidPtr L cls star (← constPtr t L consts p)).toOption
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
  -- [expr.const.core]/2: a temporary of class type whose lifetime begins within the evaluation, by the temporary
  -- materialization conversion of a class prvalue ([conv.rval]; [expr.ref]/2, [expr.mptr.oper], [class.temporary]/2's
  -- note), a const object or not: its values those its prvalue's initialization gives (`tempVals`); none if its
  -- destruction, the last step of the full-expression ([class.temporary]/4), invokes a non-constexpr function, or a
  -- value is a pointer into another such temporary (`CScalar`; S48, before none; S49 a pointer into any root)
  | .temp (.classT c) v | .constObj (.temp (.classT c) v) =>
    -- or a user-provided constexpr destructor, whose constant evaluation is not in the reference yet (S51)
    if consts.userDtors.contains c || (consts.cxDtors.lookup c).isSome then none else do
    -- its bit-fields hold their writes reduced (`bitVals`, S49)
    let vals := bitVals t L (.classT c) (← tempVals t L consts v)
    let sc ← vals.mapM fun (p, x) => x.scalar?.map (p, ·)
    some { root := .temp (.classT c) sc.reverse }
  -- a temporary a reference extends, its values those `reachedExtends` finds (S43)
  | .extend tmp g _ _ => some { root := .obj (.temp tmp) g }
  | .strLit b us k => some { root := .str b us k }
  | .typeInfo ty => some { root := .typeInfo ty }
  | .comma (.var ..) b => constPath t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then constPath t L consts b else none
  | .deref p | .refGlv p => do (← constPtr t L consts p).target
  -- a member subobject or a base class subobject, by its index among the subobjects ([expr.ref]/8); (S56) a base class
  -- subobject through the place of a virtual base class among the bases (`Env.toBase`'s member accesses of base class
  -- subobjects) its subobject in the most derived object, as for `.base` below and the machine's `memberStep` (before, the
  -- path through the place, which no value is written at: `constexpr D d; static_assert(d.v == 7);` read 0)
  | .member c k a => do
    let l ← constPath t L consts a
    if (L.cls? c).any (·.isVirtualSlot k) then
      let rt ← consts.rootTy l.root
      if L.typeAt rt l.path != .classT c then none
      else some { l with path := upcastPath L rt c l.path [k] }
    else some { l with path := l.path ++ [k] }
  -- through a virtual base class, its subobject in the most derived object (`upcastPath`, as the machine's `stepTo`;
  -- S46, before none)
  | .base c k a => do
    let l ← constPath t L consts a
    if (L.cls? c).any (·.isVirtualSlot k) then
      let rt ← consts.rootTy l.root
      if L.typeAt rt l.path != .classT c then none
      else some { l with path := upcastPath L rt c l.path [k] }
    else some { l with path := l.path ++ [k] }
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
/-- The values a class prvalue's initialization writes to the scalars of its result object, by their paths, in the
order of the writes, where constant evaluation represents them (S48): aggregate initialization and
value-initialization (`build`, `zero`: zero-initialization first, [dcl.init.general]/8, [dcl.init.aggr]), a copy of a
constant object by a trivial copy constructor (`load`, `Consts.copyOf`), the operand a constant condition selects of a
prvalue conditional ([expr.cond]/7), a comma's right operand ([expr.comma]/1); none otherwise (a constructor that is
not trivial, a call). -/
def tempVals (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option (List (List Nat × CVal))
  -- S57: with the records of its unions' active members, as `constVals` gives them
  | .build ty inits => do pure ((if buildZeroes inits then zeroMark L ty [] else []) ++ (← tempValsL t L consts ty inits))
  | .zero ty => some (zeroMark L ty [])
  | .load (.classT _) lv => do consts.copyOf L (← constPath t L consts lv)
  | .cond false c a b => do
    let x ← constEval t L consts c
    if x != 0 then tempVals t L consts a else tempVals t L consts b
  | .comma (.var ..) b => tempVals t L consts b
  | .comma a b =>
    if (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome ||
      (constPath t L consts a).isSome then tempVals t L consts b else none
  | _ => none
/-- `tempVals` of a list of initializations, each at its path: `constVals`'s writes (the steps that record
construction states and dynamic types write none; a default member initializer's expression, [class.mem.general];
a subobject's aggregate initialization by its parts; a scalar by `constEval`, `constPtr`, `constMemPtr`). -/
def tempValsL (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) : List (List Nat × TExpr) → Option (List (List Nat × CVal))
  | [] => some []
  | (p, e) :: rest => do
    let here ← (match e with
      | .setState .. | .done .. | .fullStart | .fullEnd => some []
      | .setDynamic .. => some (unionMarks L ty p)
      | .zero _ | .inThis _ (.zero _) => some (unionMarks L ty p ++ zeroMark L ty p)
      | .endActive => some (unionMarks L ty p ++ [(p, CVal.unionRec none)])
      | .uninit _ | .padding _ => some []
      | .build _ inits => (tempValsL t L consts (L.typeAt ty p) inits).map fun vs =>
        unionMarks L ty p ++ (if buildZeroes inits then zeroMark L ty p else []) ++ vs.map fun (q, v) => (p ++ q, v)
      | .inThis _ (.build _ inits) => (tempValsL t L consts (L.typeAt ty p) inits).map fun vs =>
        unionMarks L ty p ++ (if buildZeroes inits then zeroMark L ty p else []) ++ vs.map fun (q, v) => (p ++ q, v)
      -- a class prvalue conditional or comma that initializes the subobject itself ([dcl.init.general]/15.6.1,
      -- [expr.cond]/7, [expr.comma]/1), also as a default member initializer: the values `tempVals` gives (S49);
      -- `tempVals` gives none for a scalar
      | .inThis _ x => (match tempVals t L consts x with
        | some vs => some (vs.map fun (q, v) => (p ++ q, v))
        | none => scalarWrite p (constEval t L consts x) (constPtr t L consts x) (constMemPtr t L consts x) :
          Option (List (List Nat × CVal))).map (unionMarks L ty p ++ ·)
      | .load (.classT _) lv => do
        let vs ← consts.copyOf L (← constPath t L consts lv)
        some (unionMarks L ty p ++ vs.map fun (q, v) => (p ++ q, v))
      | e => (match tempVals t L consts e with
        | some vs => some (vs.map fun (q, v) => (p ++ q, v))
        | none => scalarWrite p (constEval t L consts e) (constPtr t L consts e) (constMemPtr t L consts e) :
          Option (List (List Nat × CVal))).map (unionMarks L ty p ++ ·) :
      Option (List (List Nat × CVal)))
    let more ← tempValsL t L consts ty rest
    pure (here ++ more)
end

/-- The temporaries a reference extends (`TExpr.extend`: ID, type, value or initialization) that the constant
glvalue `e` designates or goes through, by the choices of `constPath`: a glvalue conditional's operand its constant
condition selects (none if it is not constant), a comma's right operand; an unevaluated operand's do not exist. In a
value (an extended temporary's, or the initializations of a variable: `build`, `addr` of a reference member's
glvalue), those its reference members extend (S44). -/
def reachedExtends (t : Target) (L : Layouts) (consts : Consts) : Nat → TExpr → List (TempId × Ty × TExpr)
  | 0, _ => []
  | fuel + 1, e =>
    match e with
    -- and those its value reaches: its reference members' (S44, [class.temporary]/6's second note)
    | .extend tmp _ ty v => (tmp, ty, v) :: reachedExtends t L consts fuel v
    | .build _ inits => inits.flatMap fun (_, x) => reachedExtends t L consts fuel x
    | .addr x | .member _ _ x | .base _ _ x | .deref (.index _ _ (.decay _ x) _) | .memAccess _ x _ | .comma _ x
    | .refGlv (.dynCastRef _ _ (.addr x)) | .refGlv (.downcastRef _ _ (.addr x)) | .refGlv (.dynCheck _ _ (.addr x)) =>
      reachedExtends t L consts fuel x
    | .cond true c a b =>
      match constEval t L consts c with
      | some x => reachedExtends t L consts fuel (if x != 0 then a else b)
      | none => []
    | _ => []

/-- S59: the temporaries the block variables with static storage duration of `env` (`staticGlobals`) extend and their
constant evaluation reaches (`reachedExtends`, as `Env.storeConst` keeps their values), for `Env.keepStatics`. -/
def Env.blockTemps (env : Env) : List Obj :=
  env.staticGlobals.flatMap fun g => if !g.block then [] else
    (g.inits.flatMap fun (_, e) => reachedExtends env.target env.layouts env.consts 1000 e).map fun (tid, _, _) => Obj.temp tid

/-- The variable and the path (innermost index first) of a subobject named by a variable and subscripts with
constant indices, member and base class subobjects, and a comma's right operand: S40's `constPath`, whose
variable `whyNot` asks about first (so a read of a variable not usable in constant expressions is named before the
bounds of its subscripts). -/
def constPathVar (t : Target) (L : Layouts) (consts : Consts) : TExpr → Option (VarId × List Nat)
  | .var (.var id) _ => some (id, [])
  | .comma (.var ..) b => constPathVar t L consts b
  | .comma a b => do
    let _ ← constEval t L consts a
    constPathVar t L consts b
  | .deref (.index _ _ (.decay _ a) i) => do
    let (id, path) ← constPathVar t L consts a
    let iv ← constEval t L consts i
    if iv < 0 then none else some (id, iv.toNat :: path)
  | .member _ k a | .base _ k a => do
    let (id, path) ← constPathVar t L consts a
    some (id, k :: path)
  | _ => none

/-- Whether a string literal of kind `k` may initialize an array of `b` ([dcl.init.string]/1). -/
def strInitOk (b : Basic) (k : Lex.CharKind) : Bool :=
  match k with
  | .ordinary => b == .char || b == .schar || b == .uchar
  | .utf8 => b == .char8 || b == .char || b == .uchar
  | .utf16 => b == .char16
  | .utf32 => b == .char32
  | .wide => b == .wchar

def strKindBasic (k : Lex.CharKind) : Basic :=
  match k with
  | .ordinary => .char | .wide => .wchar | .utf8 => .char8 | .utf16 => .char16 | .utf32 => .char32

/-- The string literal that initializes an array of `et` as a whole, if `c` is one. -/
def strFor (et : Ty) (c : Init) : Option Lex.StrLit :=
  match et, c with
  | .basic b, .expr (.string s) => if strInitOk b s.kind then some s else none
  | _, _ => none

/-- Whether the initialization of a variable with static storage duration is constant
initialization ([basic.start.static]/2, [expr.const.init]): every value it writes is a constant
expression. The subset recognizes literals, integral and floating-point constant expressions,
null pointer values, the addresses of objects with static storage duration (and their
subobjects) and of string literals, and aggregates of these. -/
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
      -- S92, [expr.const.init]/2: "a pointer to a non-immediate function" is permitted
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
    -- S57: the step of a folded initialization that leaves a union without an active member (`Env.foldLits`)
    | .endActive | .uninit _ | .padding _ => true
    | .addr x | .decay _ x => match constPtr t L consts e with
      | some p => staticPtr p
      | none => constAddr fuel x && (rootOf fuel x).all fun r => (consts.rootTy r).isNone
    | .build _ inits => inits.all (constInit t L consts fuel ·.2)
    | .inThis _ x => constInit t L consts fuel x
    | e => (constEval t L consts e).isSome || (constMemPtr t L consts e).isSome || (constPtr t L consts e).any staticPtr ||
      -- a copy by a trivial copy constructor of a constant object, or of a temporary created within the evaluation
      -- (`Consts.copyOf`; [class.copy.ctor]/12, /15, and /13: "The implicitly-defined constructor is constexpr"; S48,
      -- before S48 dynamic initialization)
      (match e with
        | .load (.classT _) lv => (constPath t L consts lv).any fun loc => (consts.copyOf L loc).isSome
        -- a class prvalue conditional or comma that initializes the object itself ([dcl.init.general]/15.6.1): the
        -- operand a constant condition selects ([expr.cond]/7), the right operand ([expr.comma]/1), its values those
        -- `tempVals` gives, each pointer constexpr-representable (S49; before, dynamic initialization, or a stop for a
        -- comma whose left operand is a temporary of class type)
        | .cond false .. | .comma .. => (tempVals t L consts e).any (·.all fun (_, v) => match v with
          | .ptr p => staticPtr p
          | _ => true)
        | _ => false)


/-- The rule a `NotConstant` names, for the message. -/
def NotConstant.message : NotConstant → String
  | .call => "it invokes a non-constexpr function ([expr.const.core]/2)"
  | .read => "it applies the lvalue-to-rvalue conversion to a variable that is not usable in constant expressions ([expr.const.core]/2, [expr.const.init]/7)"
  | .exception => "it constructs an exception object that its evaluation does not destroy, or rethrows ([expr.const.core]/2)"
  | .modification => "it modifies an object whose lifetime did not begin within its evaluation ([expr.const.core]/2)"
  | .undefined => "an operation it evaluates has undefined behavior, or a finite arithmetic operation gives a result that is not ([expr.const.core]/2)"
  | .automatic => "the address of an object with automatic storage duration is not constexpr-representable at namespace scope ([expr.const.init]/2, /3, /4)"
  | .inactive => "it applies the lvalue-to-rvalue conversion to a non-active member of a union ([expr.const.core]/2)"
  | .unspecified => "the result of an equality or relational operator it evaluates is unspecified ([expr.const.core]/2, [expr.eq]/4, /5, [expr.rel]/5)"
  | .unknownRef => "it uses a reference that is not usable in constant expressions, which is treated as binding to an unspecified object ([expr.const.core]/9, [expr.const.init]/7)"
  | .readTemp => "it applies the lvalue-to-rvalue conversion to a temporary object that is not usable in constant expressions, not being of a const-qualified type ([expr.const.core]/2, [expr.const.init]/8)"
  | .upcast => "it converts a pointer that does not point to an object of the derived class, such as a pointer past the end of an object, to a pointer to a base class, which has undefined behavior ([expr.const.core]/2, [conv.ptr]/3, [defns.undefined])"
  | .downcast => "it casts a pointer or an lvalue of a base class that does not point to or designate a base class subobject of an object of the derived class to the derived class, which has undefined behavior ([expr.const.core]/2, [expr.static.cast]/10, /2)"
  | .tempResult => "its result points into a temporary object whose lifetime ended at the end of the full-expression, and the draft does not specify that temporary's storage duration (CWG1634)"
  | .tempPtr => "a temporary object created within it holds a pointer into another such temporary, which the subset's constant evaluation does not represent (MODEL.md 9.2)"
  | .dynUnknown => "it applies a dynamic_cast or typeid to a glvalue that refers to an object whose dynamic type is constexpr-unknown, a variable that is not usable in constant expressions ([expr.const.core]/2, /9)"
  | .dynUnknownVia => "a dynamic_cast or typeid it evaluates depends on the dynamic type of an object that is not usable in constant expressions, which the subset reads as constexpr-unknown ([expr.const.core]/2, /9; MODEL.md 9.2 [I])"
  | .virtualUnknown => "it invokes a virtual function for an object whose dynamic type is constexpr-unknown, an object that is not usable in constant expressions ([expr.const.core]/2, /9)"
  | .destruction => "it invokes a destructor, or calls a pseudo-destructor, for an object whose lifetime did not begin within its evaluation ([expr.const.core]/2)"
  | .placementNew => "it evaluates a placement new-expression whose placement argument does not point to an object transparently replaceable by the object the new-expression creates ([basic.life]/9) in storage whose duration began within its evaluation ([expr.const.core]/2)"
  | .voidPtr => "it converts a pointer to void that is not a null pointer value and does not point to an object whose type is similar to the target type ([expr.const.core]/2, [expr.static.cast]/12)"
  | .newStorage => "it evaluates a new-expression whose allocated storage is not deallocated within its evaluation ([expr.const.core]/2)"
  | .deleteStorage => "it evaluates a delete-expression that does not deallocate a region of storage allocated within its evaluation ([expr.const.core]/2)"
  | .dynamicResult => "its result points to or past an object with dynamic storage duration, which is not constexpr-referenceable where the result is used ([expr.const.init]/2, /3, [basic.compound]/6)"
  | .badCast => "a dynamic_cast to a reference type it evaluates fails and throws an exception of a type that would match a handler of type std::bad_cast, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.dynamic.cast]/10)"
  | .badArrayNewLength => "it evaluates an array new-expression whose bound's value is invalid, which throws an exception of a type that would match a handler of type std::bad_array_new_length, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.new]/8)"
  | .badArrayNewLengthUnreachable => "it evaluates an array new-expression whose bound's value is invalid, which would throw an exception of a type that would match a handler of type std::bad_array_new_length, where no definition of the exception type is reachable ([expr.const.core]/2, [expr.new]/8)"
  | .badCastUnreachable => "a dynamic_cast to a reference type it evaluates fails and would throw an exception of type std::bad_cast, where no definition of the exception type is reachable ([expr.const.core]/2, [expr.dynamic.cast]/10)"
  | .badTypeid => "a typeid it evaluates applies to the null pointer value as the operand of '*' and throws an exception of a type that would match a handler of type std::bad_typeid, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.typeid]/3)"
  | .undefinedConstexpr => "it invokes a constexpr function no definition of which precedes the point where it is evaluated, an undefined constexpr function ([expr.const.core]/2; MODEL.md 9.2 [I])"
  | .constexprCall => "it invokes a constexpr function, and the constant evaluation of a call of a constexpr function is not in the reference yet (MODEL.md 9.2)"
  | .staticVar => "control passes through a declaration of a block variable with static storage duration that is not usable in constant expressions ([expr.const.core]/2)"
  | .limit q => s!"it would exceed an implementation-defined limit, {q} ([expr.const.core]/2, [implimits])"
  | .operation m => s!"an operation it evaluates would have undefined or erroneous behavior ([expr.const.core]/2): {m}"
  | .notYet m => s!"its constant evaluation reaches {m}, which is not in the reference yet"
  | .nonUnique => "it compares for equality pointers into two string literal objects, potentially non-unique objects associated with different evaluations of string-literals, that could both point to the same offset within one such object ([expr.const.core]/2, [basic.compound]/4, [lex.string]/9)"
  | .localResult => "its result points to or past an object with automatic storage duration created within its evaluation, which is not constexpr-referenceable where the result is used ([expr.const.init]/2, /3, [basic.compound]/6)"
  | .erroneousResult => "its result object has a constituent value that is erroneous: a scalar its initialization does not initialize ([expr.const.const]/4, [intro.object]/12, [basic.indet]/1)"
  | .unknown => "the subset cannot decide"

/-- Whether a verdict is one the machine's constant mode decides, at the point (`Env.constCall`): the invocation of a
defined constexpr function (S52), or a temporary created within the evaluation that holds a pointer into another one,
which the machine represents as it represents every object (S53: before, `tempPtr` stopped). -/
def NotConstant.machine : NotConstant → Bool
  | .constexprCall | .tempPtr => true
  | _ => false

/-- Whether a verdict leaves the constant evaluation not in the reference yet rather than the program ill-formed. -/
def NotConstant.stops : NotConstant → Bool
  | .unknown | .tempResult | .tempPtr | .dynUnknownVia | .constexprCall | .notYet _ => true
  | _ => false

/-- Why `constCell` finds no value at a path of a constant object: an index out of the bounds of its array,
whose subscript has undefined behavior ([expr.sub]/1, [expr.add]/4), or a non-active member of a union;
`unknown` otherwise (before S49 also a bit-field). -/
def cellWhy (L : Layouts) : Ty → List (List Nat × CVal) → List Nat → List Nat → NotConstant
  | .array _ et n, inits, i :: rest, done =>
    if i < n then cellWhy L et inits rest (i :: done) else .undefined
  | .classT c, inits, k :: rest, done =>
    match L.cls? c with
    | some cl =>
      -- (S57) a union without an active member too
      if cl.isUnion && unionActive inits done.reverse != some k then .inactive
      else match cl.members[k]? with
        | some mt => cellWhy L mt inits rest (k :: done)
        | none => .unknown
    | none => .unknown
  | _, _, _, _ => .unknown

mutual
/-- The first rule `NotConstant` names that the evaluation of `e` meets, in the order of the evaluation
`constEval` follows, for an expression it does not find constant: an operand it does not find constant
first, then the node itself. `notUsable` says that a variable is not usable in constant expressions
([expr.const.init]/7), `callWhy` what the invocation of a function meets, virtual or not (`Env.callWhy`); `unknown`
wherever the subset does not know. -/
def whyNot (t : Target) (L : Layouts) (consts : Consts) (notUsable : VarId → Bool) (callWhy : Lookup.FunId → Bool → NotConstant) :
    Nat → TExpr → NotConstant
  | 0, _ => .unknown
  | fuel + 1, e =>
    let isConst (a : TExpr) : Bool :=
      (constEval t L consts a).isSome || (constPtr t L consts a).isSome || (constMemPtr t L consts a).isSome
    let first (xs : List TExpr) (own : NotConstant) : NotConstant :=
      match xs.find? fun a => !isConst a with
      | some a => whyNot t L consts notUsable callWhy fuel a
      | none => own
    -- a variable that is not usable in constant expressions: a reference is treated as binding to an unspecified
    -- object ([expr.const.core]/9), an object's value is not read ([expr.const.core]/2)
    let unusable (id : VarId) : NotConstant :=
      match consts.types.lookup (.var id) with
      | some (.ref ..) => .unknownRef
      | _ => .read
    -- [expr.const.core]/2, /9: the glvalue operand `&x` of a dynamic_cast or typeid is designated by an id-expression
    -- naming a variable not usable in constant expressions, whose dynamic type is constexpr-unknown (S50)
    let direct (p : TExpr) (r : NotConstant) : NotConstant :=
      match r, p with
      | .dynUnknownVia, .addr x => match constPathVar t L consts x with
        | some (id, _) => if notUsable id then .dynUnknown else r
        | none => r
      | _, _ => r
    -- why the scalar a constant glvalue designates has no value constant evaluation represents
    let readWhy (loc : CLoc) : NotConstant :=
      match loc.root with
      | .obj (.var id) _ =>
        if notUsable id then unusable id
        else match consts.vals.lookup (.var id) with
          | some (ty, vals) => cellWhy L ty vals loc.path []
          | none => .unknown
      | .obj o _ =>
        if consts.unusable.contains o then .readTemp
        else match consts.vals.lookup o with
          | some (ty, vals) => cellWhy L ty vals loc.path []
          | none => .unknown
      -- a temporary created within the evaluation: a non-active union member (S48; a bit-field too before S49)
      | .temp ty vals => cellWhy L ty (vals.map fun (p, v) => (p, v.val)) loc.path []
      | _ => .unknown
    match e with
    -- [expr.const.core]/2: the invocation of a function (`Env.callWhy`: a non-constexpr one, an undefined constexpr one,
    -- or one whose constant evaluation is not in the reference yet; S51), a virtual call by its possible targets
    | .call f _ _ | .ctor _ f _ _ | .inherit _ f _ _ _ _ _ => callWhy f false
    -- S92: a call through a pointer, whose function the machine's constant mode finds and checks ([expr.const.core]/2's
    -- invocation bullets, `constInvoke`), a null one undefined there
    | .callPtr .. => .constexprCall
    | .mcall _ f _ _ _ _ v => callWhy f v.isSome
    -- S61: an explicit destructor call and a pseudo-destructor call: [expr.const.core]/2's bullet for an object whose
    -- lifetime did not begin within the evaluation, the invocation of the destructor, the plan of destruction and the
    -- lifetimes they end are the machine's constant mode's (`NotConstant.destruction`, `constDtor`)
    | .dtorCall .. | .pseudoDtor .. => .constexprCall
    -- S62: a placement new-expression: [expr.const.core]/2's new-expression bullet, which needs the objects and storage
    -- durations only the machine's constant mode knows (`NotConstant.placementNew`)
    | .placementNew .. => .constexprCall
    -- S63: a non-placement new-expression and a delete-expression: [expr.const.core]/2's new-expression and
    -- delete-expression bullets, which ask whether storage allocated within the evaluation is deallocated within it, decided
    -- by the machine's constant mode (`NotConstant.newStorage`, `NotConstant.deleteStorage`)
    | .newObj .. | .deleteObj .. | .newArray .. | .deleteArray .. => .constexprCall
    -- S67: a call of a replaceable global allocation or deallocation function by its operator-function-id: an invocation of
    -- a function that is not constexpr ([new.delete.single], [new.delete.array] declare none of them `constexpr`)
    -- S70: but the non-allocating forms are constexpr ([new.syn]) and defined in <new>: the invocation's rules
    -- (`Env.callWhy`), the call's own value in the machine's constant mode ([intro.object]/16 creates nothing there)
    | .allocCall true _ [.basic .ulong, .ptr false (.basic .void)] (some f) _ _ => callWhy f false
    | .allocCall .. => .call
    | .throwE .. | .rethrow => .exception
    | .assign .. | .compound .. | .postIncr .. => .modification
    | .load _ lv =>
      let rest := match constPath t L consts lv with
        | some loc => readWhy loc
        | none => whyNotL t L consts notUsable callWhy fuel lv
      -- a variable named with constant subscripts: whether it is usable first
      match constPathVar t L consts lv with
      | some (id, _) => if notUsable id then unusable id else rest
      | none => rest
    -- S72: the read or call it marks
    | .ucharValue a => whyNot t L consts notUsable callWhy fuel a
    | .intConv _ a | .bitNot _ a | .logNot a | .floatConv _ _ a | .ptrToBool a => first [a] .unknown
    | .neg _ a | .fneg _ a | .enumConv _ _ a => first [a] .undefined
    | .arith _ _ a b _ | .shift _ _ a b | .farith _ _ a b _ => first [a, b] .undefined
    | .cmp _ _ a b _ | .fcmp _ _ a b _ => first [a, b] .unknown
    -- [expr.add]/4, /5: out of the array object, or two pointers into different array objects
    | .ptrAdd _ _ p i _ | .index _ _ p i => first [p, i] .undefined
    | .ptrDiff a b _ => first [a, b] .undefined
    -- [expr.eq]/4, /5, [expr.rel]/5: a result that is unspecified
    | .ptrCmp _ a b _ => first [a, b] (match constPtr t L consts a, constPtr t L consts b with
      | some x, some y => match cmpPtr t L consts x y with
        | .unknown => .unknown
        -- S54: [expr.const.core]/2's bullet on potentially non-unique objects, for an equality operator
        | .nonUnique => if (match e with | .ptrCmp .eq .. | .ptrCmp .ne .. => true | _ => false) then .nonUnique else .unspecified
        | _ => .unspecified
      | _, _ => .unknown)
    | .memPtrCmp _ n a b _ => first [a, b] (match constMemPtr t L consts a, constMemPtr t L consts b with
      | some x, some y => if (memPtrEq L n x y).isNone then .unspecified else .unknown
      | _, _ => .unknown)
    | .memPtrConv _ _ a | .memPtrCast _ _ a => first [a] .undefined
    -- [conv.ptr]/3, [expr.static.cast]/10, /2: a pointer to or past an object whose type constant evaluation knows
    -- that the conversion does not apply to (S46)
    | .upcast _ _ p => first [p] (match constPtr t L consts p with
      | some (.elem a _ _ _) => if (consts.rootTy a.root).isSome then .upcast else .unknown
      | _ => .unknown)
    | .downcast _ _ p | .downcastRef _ _ p => first [p] (match constPtr t L consts p with
      | some (.elem a _ _ _) => if (consts.rootTy a.root).isSome then .downcast else .unknown
      | _ => .unknown)
    -- [expr.dynamic.cast]/6 to /10, [expr.typeid]/3, /4: the operand first, then the dynamic type (S50)
    | .dynCast cls tgt p => first [p] (match constPtr t L consts p with
      | some q => match consts.dynCastPtr L cls tgt q with | .error r => r | .ok _ => .unknown
      | none => .unknown)
    | .dynCastRef cls c p => first [p] (match constPtr t L consts p with
      | some q => match consts.dynCastRefPtr L cls c q with | .error r => direct p r | .ok _ => .unknown
      | none => .unknown)
    -- S75: the operand of a dynamic_cast whose result is the operand (/3, /4), as the operand
    | .dynCheck _ _ p => whyNot t L consts notUsable callWhy fuel p
    | .typeidDyn cls star p => first [p] (match constPtr t L consts p with
      | some q => match consts.typeidPtr L cls star q with | .error r => if star then r else direct p r | .ok _ => .unknown
      | none => .unknown)
    -- [type.info]: `type_info::operator==`, its operands first (S50)
    | .opCall _ (.mcall _ f o [a] _ _ _) _ =>
      if consts.typeInfoEq != some f then .unknown
      else if (constPath t L consts o).isNone then whyNotL t L consts notUsable callWhy fuel o
      else first [a] .unknown
    | .logAnd a b | .logOr a b => first [a] (whyNot t L consts notUsable callWhy fuel b)
    | .cond false c a b =>
      match constEval t L consts c with
      | none => whyNot t L consts notUsable callWhy fuel c
      | some x => whyNot t L consts notUsable callWhy fuel (if x != 0 then a else b)
    | .comma (.var ..) b => whyNot t L consts notUsable callWhy fuel b
    | .comma a b =>
      if isConst a || (constPath t L consts a).isSome then whyNot t L consts notUsable callWhy fuel b
      else first [a] (whyNot t L consts notUsable callWhy fuel b)
    -- a temporary of class type created within the evaluation: its initialization first, then its destruction at
    -- the end of the full-expression ([class.temporary]/4), which invokes a non-constexpr function if
    -- `Consts.userDtors` has its class ([expr.const.core]/2; S48)
    | .temp (.classT c) v | .constObj (.temp (.classT c) v) =>
      match whyNot t L consts notUsable callWhy fuel v with
      | .unknown =>
        if consts.userDtors.contains c then .call
        -- or user-provided constexpr destructors: one undefined at the point, or their constant evaluation (S51)
        else if let some fs := consts.cxDtors.lookup c then
          if fs.any (callWhy · false == .undefinedConstexpr) then .undefinedConstexpr else .constexprCall
        -- a pointer into another such temporary (`CScalar`, S49)
        else if (tempVals t L consts v).any (·.any fun (_, x) => x.scalar?.isNone) then .tempPtr
        else .unknown
      | r => r
    | .addr x | .decay _ x | .temp _ x | .constObj x | .inThis _ x => whyNotL t L consts notUsable callWhy fuel x
    | .build _ inits =>
      match inits.find? fun (_, x) => !(constInit t L consts 1000 x) with
      | some (_, x) => whyNot t L consts notUsable callWhy fuel x
      | none => .unknown
    | _ => .unknown
/-- `whyNot` for a glvalue: its subscripts first; indirection through a constant pointer that points to no object
([expr.unary.op]/1: the null pointer value, or past the end of an array) and through the null member pointer value
([expr.mptr.oper]/6) is undefined. -/
def whyNotL (t : Target) (L : Layouts) (consts : Consts) (notUsable : VarId → Bool) (callWhy : Lookup.FunId → Bool → NotConstant) :
    Nat → TExpr → NotConstant
  | 0, _ => .unknown
  | fuel + 1, e =>
    match e with
    | .deref (.index _ _ (.decay aty a) i) =>
      if (constEval t L consts i).isNone then whyNot t L consts notUsable callWhy fuel i
      else if (constPtr t L consts (.decay aty a)).isNone then whyNotL t L consts notUsable callWhy fuel a
      else .undefined
    | .deref p | .refGlv p =>
      if (constPtr t L consts p).isNone then whyNot t L consts notUsable callWhy fuel p else .undefined
    | .member _ _ a | .base _ _ a => whyNotL t L consts notUsable callWhy fuel a
    | .memAccess _ x m =>
      if (constPath t L consts x).isNone then whyNotL t L consts notUsable callWhy fuel x
      else match constMemPtr t L consts m with
        | none => whyNot t L consts notUsable callWhy fuel m
        | some none => .undefined
        | some (some _) => .unknown
    | .cond true c a b =>
      match constEval t L consts c with
      | none => whyNot t L consts notUsable callWhy fuel c
      | some x => whyNotL t L consts notUsable callWhy fuel (if x != 0 then a else b)
    | .var .. | .strLit .. | .typeInfo _ => .unknown
    | e => whyNot t L consts notUsable callWhy fuel e
end

/-- Whether the function is one the program declares: a function that is not a member, a member function, or a
user-provided constructor, assignment operator or destructor (before S51 none of them constexpr, the rule's name). -/
def Env.userFn (env : Env) (f : Lookup.FunId) : Bool :=
  env.funs.any (·.2.fn == f) || env.recs.any (·.2.fn == f) ||
    env.classes.any fun ci => ci.methods.any (·.fn == f) || ci.ctors.any (fun c => c.fn == f && c.user && c.inh.isNone) ||
      ci.assigns.any (fun a => a.fn == f && a.user) || (ci.userDtor && ci.dtor == f)

/-- Whether the function is one the program declares `constexpr` ([dcl.constexpr]/2; S51): a function that is not a
member, a member function, or a user-provided constructor, assignment operator or destructor so declared. The
implicitly declared and defaulted special members, constexpr by [class.default.ctor]/4, [class.copy.ctor]/13,
[class.copy.assign]/10, [class.dtor]/9 and [dcl.fct.def.default]/3, are performed without a definition as before. -/
def Env.constexprFn (env : Env) (f : Lookup.FunId) : Bool :=
  env.funs.any (fun (_, s) => s.fn == f && s.constexpr) || env.recs.any (fun (_, m) => m.fn == f && m.constexpr) ||
    env.classes.any fun ci => ci.methods.any (fun m => m.fn == f && m.constexpr) ||
      ci.ctors.any (fun c => c.fn == f && c.user && c.inh.isNone && c.constexpr) ||
      ci.assigns.any (fun a => a.fn == f && a.user && a.constexpr) || (ci.userDtor && ci.dtorConstexpr && ci.dtor == f)

/-- The final overriders of the virtual function `f` in the complete classes ([class.virtual]/2: their tables,
`ClassInfo.virtuals`): the functions a virtual call of `f` may invoke, the dynamic type being of one of them. -/
def Env.overriders (env : Env) (f : Lookup.FunId) : List Lookup.FunId :=
  env.classes.flatMap fun ci => (ci.virtuals.filter (·.fn == f)).map (·.over)

/-- [expr.const.core]/2: what an invocation of the function `f` meets, a virtual call (`virt`) by the functions it may
invoke (S51): "an invocation of a non-constexpr function" (`call`) if none of them is constexpr and `f` is the program's
(`Env.userFn`); for a constexpr function that is not virtual, "an invocation of an undefined constexpr function"
(`undefinedConstexpr`) unless a definition of it ended before the point (`Env.defined`: [I] "undefined" read at the
point where the expression is evaluated, MODEL.md 9.2), otherwise the evaluation of its call, not in the reference yet
(`constexprCall`); [I] a virtual call one of whose possible targets is constexpr is `constexprCall` too, the target
depending on the dynamic type; `unknown` for the others (implicitly defined special members, the implementation's
library). -/
def Env.callWhy (env : Env) (f : Lookup.FunId) (virt : Bool) : NotConstant :=
  let targets := if virt then f :: env.overriders f else [f]
  if targets.any env.constexprFn then
    if !virt && !env.defined.contains f then .undefinedConstexpr else .constexprCall
  else if env.userFn f then .call else .unknown

/-- [expr.const.init]/7: a variable is not usable in constant expressions here unless it is potentially-constant
and declared with an initializer that may make it constant-initialized (`Env.potential`). -/
def Env.notUsable (env : Env) (id : VarId) : Bool :=
  match env.potential.lookup id with
  | some ok => !ok
  | none => true

/-- [class.dtor]/13: the plan of destruction of the class complete with `ci`, whose destructor is not trivial, as the
classes and layouts complete so far give it: the body of its user-provided destructor, then its subobjects whose
destructors are not trivial, each by the plan of its class (the direct non-variant members in the reverse order of their
declaration, an array member's elements in the reverse order of their construction, then the base class subobjects),
and the virtual base class subobjects last, by the most derived object's destructor. A function of the state at the
point (S55, DESIGN.md component 7, (a)): the classes it reads are complete before `ci`, so the plan is the same at every
later point, `Elab.finish`'s included. -/
def Env.dtorPlanOf (env : Env) (ci : ClassInfo) : DtorPlan :=
  let hasDtor (id : ClassId) : Bool := env.classes.any fun ci => ci.id == id && !ci.trivialDtor
  let hasVirtualBase (id : ClassId) : Bool := env.classes.any fun ci => ci.id == id && !ci.vinit.isEmpty
  let parts := match env.layouts.cls? ci.id with
    | some c => if c.isUnion then [] else
      c.members.zipIdx.reverse.flatMap fun (t, k) =>
        if c.isVirtualSlot k then [] else DtorPlan.partsOf hasDtor 1000 [k] t
    | none => []
  -- the base class subobjects of classes with a virtual base class are destroyed as such, and
  -- the virtual base class subobjects last, in the reverse order of their construction, by
  -- the most derived object's destructor ([class.dtor]/13)
  let subParts := parts.filterMap fun (p, b) => match p with
    | [k] => if k < ci.bases.length && hasVirtualBase b then some p else none
    | _ => none
  let vparts := (ci.vinit.reverse.filter hasDtor).map fun v => (ci.vbasePath v, v)
  { cls := ci.id, body := if ci.userDtor then some ci.dtor else none,
    parts := parts, subParts := subParts, vparts := vparts,
    dynamic := if ci.layout.dynamic then ci.owners else [],
    vdynamic := if ci.layout.dynamic then ci.vowners else [],
    -- the members first, then the base class subobjects ([class.dtor]/13)
    members := (parts.filter fun (p, _) => p.headD 0 ≥ ci.bases.length).length }

/-- The plans of destruction of the classes complete so far whose destructors are not trivial (`Program.dtors`; S55: the
snapshot's at the point, and `Elab.finish`'s at the end). -/
def Env.dtorPlans (env : Env) : List DtorPlan :=
  (env.classes.filter (!·.trivialDtor)).map env.dtorPlanOf

/-- [class.cdtor]/1: the classes complete so far of objects with a non-trivial constructor (`Program.nontrivialCtors`, for
the machine's messages; S55: the snapshot's too). -/
def Env.nontrivialCtors (env : Env) : List ClassId :=
  (env.classes.filter fun ci => ci.ctors.any (fun c => c.user || c.inh.isSome || (c.move && !c.inlined && !c.deleted)) ||
    !ci.trivialDefault || !ci.trivialCopy).map (·.id)

/-- [class.virtual]/2: the tables of final overriders of the polymorphic classes complete so far, for the machine's virtual
calls ([expr.call]/2; `Program.vtables`): for each virtual function of each base class subobject, its final overrider, how far
up the final overrider's object is from the object of the virtual function's class, and, for a covariant return type, the
conversion of its result to the virtual function's return type ([class.virtual]/9, [expr.call]/5). A function of the state
at the point (S56, DESIGN.md component 7, (a)): each class's table is decided at its closing brace (`ClassInfo.virtuals`),
so it is the same at every later point, `Elab.finish`'s included. -/
def Env.vtables (env : Env) : List VTable :=
  (env.classes.filter (!·.virtuals.isEmpty)).map fun ci =>
    ({ cls := ci.id, entries := ci.virtuals.map fun v =>
        { fn := v.fn, sub := v.sub, final := v.over, this := v.this, pure := v.overPure, ret := v.retConv } } : VTable)

/-- [expr.dynamic.cast]/9: the base class subobjects of each polymorphic class complete so far (`Program.dynClasses`,
`Env.dynClassOf`, which `Consts.dyn` also has at each class's closing brace); a function of the state at the point as
`Env.vtables` is (S56). -/
def Env.dynTables (env : Env) : List DynCast.DynClass :=
  (env.classes.filter (!·.virtuals.isEmpty)).map env.dynClassOf

/-- S78: the classes complete at the point with a virtual destructor, with their deallocation functions (`ClassInfo.vdealloc`,
`Program.vdeallocs`). -/
def Env.vdeallocs (env : Env) : List (ClassId × Dealloc) :=
  env.classes.filterMap fun ci => if ci.dtorVirtual then some (ci.id, ci.vdealloc) else none

/-- The program's snapshot at the point analysis has reached, for the machine's constant mode (S52, `ConstQuery`): the
definitions that have ended (`Env.bodies`, `Env.methods`: a function is defined from the end of its definition, a member
function defined in its class from the class's closing brace, as `Env.defined` says), the tables of functions and
variables, the layouts, the const objects, and (S55) the plans of destruction and the classes with a non-trivial
constructor of the classes complete there (`Env.dtorPlans`, `Env.nontrivialCtors`, as `Elab.finish` gives them at the end).
Its open orders are still `unset` (the sequencing step runs at the end of
translation): the constant mode evaluates them in lexical order ([intro.execution]/16). -/
def Env.snapshot (env : Env) : Program :=
  { funs := env.bodies ++ env.methods, globals := [], functions := env.fns, vars := env.vars, layouts := env.layouts,
    constObjs := env.constObjs, nothrowFns := env.nothrowFns,
    -- S55: the plans of destruction of the classes complete at the point, and the classes with a non-trivial constructor
    dtors := env.dtorPlans, nontrivialCtors := env.nontrivialCtors,
    -- S56: the tables of final overriders and of base class subobjects of the polymorphic classes complete at the point
    vtables := env.vtables, dynClasses := env.dynTables,
    -- S78: the deallocation functions of the classes with a virtual destructor ([expr.delete]/8)
    vdeallocs := env.vdeallocs }

/-- What the machine's constant mode is told an invocation of `f` meets (S55): `Env.callWhy`, but a member function of the
implementation's library (`Env.implFun`, constexpr in the draft, [support.exception], component 12) is not in the reference
yet, so that the implicitly defined special members, `unknown` by `Env.callWhy`, are the only functions the constant mode
invokes without a definition's `constexpr` (`constCtor`, `constDtor`; `constInvoke`'s message unchanged). -/
def Env.constCallWhy (env : Env) (f : Lookup.FunId) (virt : Bool) : NotConstant :=
  if env.implFun f then .notYet "an invocation of a function of the implementation's library" else env.callWhy f virt

/-- The query of the machine's constant mode at the point (S52; S55 shared by `Env.constCall` and `Env.constObjCall`). -/
def Env.constQuery (env : Env) : ConstQuery :=
  { target := env.target, prog := env.snapshot, consts := env.consts, callWhy := env.constCallWhy,
    notUsable := env.notUsable, depth := env.policy.constexprDepth, steps := env.policy.constexprSteps }

/-- S58 (MODEL.md 9.2's S58 [D]): the program with the machine's constant mode's inputs at the end of translation
(`Program.consts`, `callWhys`, `potential`, the limits), which `Elab.finish` writes, so that the machine can evaluate
[expr.const.defns]/3's hypothetical destruction at termination without semantic analysis (`ConstQuery.ofProgram`): what an
invocation of each function of the table of functions meets, by its index, not virtual and virtual (`Env.constCallWhy`). -/
def Env.termTables (env : Env) (prog : Program) : Program :=
  { prog with consts := env.consts,
              callWhys := (List.range env.fns.size).map fun i => (env.constCallWhy ⟨i⟩ false, env.constCallWhy ⟨i⟩ true),
              potential := env.potential,
              constexprDepth := env.policy.constexprDepth, constexprSteps := env.policy.constexprSteps }

/-- S58: the query of the machine's constant mode at termination ([basic.start.term]/3), answered from the program's tables
(`Env.termTables`): the program as it is executed (its open orders and the points of destruction of its parameters the
policy's, as the destruction it predicts runs; MODEL.md 9.2's S58 [D]), what constant evaluation knows at the end of
translation, `Env.constCallWhy` by the table (`unknown` for an index outside it, which names no function), and
`Env.notUsable` by `potential`. -/
def ConstQuery.ofProgram (t : Target) (prog : Program) : ConstQuery :=
  { target := t, prog := prog, consts := prog.consts,
    callWhy := fun f virt => match prog.callWhys[f.val]? with
      | some (a, b) => if virt then b else a
      | none => .unknown,
    notUsable := fun id => match prog.potential.lookup id with
      | some ok => !ok
      | none => true,
    depth := prog.constexprDepth, steps := prog.constexprSteps }

/-- The machine's constant mode on `e` at the point (S52, DESIGN.md component 7): the evaluation of a core constant
expression that invokes a defined constexpr function ([dcl.constexpr]/4: the result of an equivalent non-constexpr
function), through `Env.constHook`. -/
def Env.constCall (env : Env) (e : TExpr) : Except NotConstant CVal :=
  env.constHook env.constQuery e

/-- S55: the machine's constant mode on the initialization by the class prvalue `e` of the subobject at `p`, of class
type, of an object of type `ty` that is the object `obj` if given (a variable or a temporary a reference extends, with
static storage duration if so): the constituent values of the subobject by their paths from it, with the padding states its
initialization gave (S85; `Env.constObjHook`). -/
def Env.constObjCall (env : Env) (obj : Option (Obj × Bool)) (ty : Ty) (p : List Nat) (e : TExpr) :
    Except NotConstant (List (List Nat × CVal) × Option (List (Nat × Nat × Repr.Pad))) :=
  env.constObjHook env.constQuery obj ty p e

/-- S55: [expr.const.defns]/3's hypothetical expression destroying the object `o` of type `ty`, its values those
`Env.consts` has (`Env.constDtorHook`). -/
def Env.constDestroy (env : Env) (o : Obj) (static : Bool) (ty : Ty) : Except NotConstant Unit :=
  env.constDtorHook env.constQuery o static ty

/-- The constant value of `e` at the point (S52): today's pure evaluators' (`constEval`, `constPtr`, `constMemPtr`)
where one gives a value; otherwise, only where the first rule `whyNot` meets is the invocation of a defined constexpr
function (`NotConstant.constexprCall`) or (S53) a temporary holding a pointer into another (`NotConstant.tempPtr`), the
machine's constant mode's (`NotConstant.machine`); otherwise that rule. A glvalue's result crosses the boundary as the
pointer to its object: a reference's initializer is the address of its glvalue (`TExpr.addr`), as `Consts` keeps a
reference (S53). -/
def Env.constValue (env : Env) (e : TExpr) : Except NotConstant CVal :=
  let t := env.target
  let L := env.layouts
  match constEval t L env.consts e with
  | some v => .ok (.int v)
  | none => match constPtr t L env.consts e with
    | some p => .ok (.ptr p)
    | none => match constMemPtr t L env.consts e with
      | some m => .ok (.memPtr m)
      | none =>
        let r := whyNot t L env.consts env.notUsable env.callWhy 1000 e
        if r.machine then env.constCall e else .error r

/-- The integer (or floating-point encoding) value of `e` at the point, as `Env.constValue` gives it (S52): `constEval`'s
where it gives one, otherwise the constant mode's where `whyNot` finds a call of a defined constexpr function. -/
def Env.constInt (env : Env) (e : TExpr) : Option Int :=
  match constEval env.target env.layouts env.consts e with
  | some v => some v
  | none => match env.constValue e with
    | .ok (.int v) => some v
    | _ => none

/-- Whether a typed expression has a temporary object of class type that the temporary materialization conversion
creates (S48). -/
def _root_.Cxx.TExpr.classTemps : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e => (match e with
    | .temp (.classT _) _ => true
    | _ => false) || e.kids.any (TExpr.classTemps fuel)

/-- Where a constant expression is required and the subset's constant evaluation finds none (enumerators, bit-field
widths, case labels, and the constant sources that would not narrow, [dcl.init.list]/7): not in the reference yet
where the draft could find one through the implementation's library or a constexpr variable whose value it does not
represent (`Env.constImpl`), or where the expression has a temporary of class type created within it and `whyNot`
finds no rule that makes it not constant (S48: before, such an expression was called ill-formed); otherwise nothing,
and the caller's rule makes the program ill-formed. -/
def Env.constStop (env : Env) (e : TExpr) (required : Bool := true) : Except Err Unit := do
  env.constImpl e
  let t := env.target
  -- [I] where a constant expression is required (not a variable's initialization, `Env.classify`, which is dynamic
  -- then): a dynamic_cast or typeid on an object the subset reads as of a constexpr-unknown dynamic type
  -- (`NotConstant.dynUnknownVia`, S50)
  if required && (constEval t env.layouts env.consts e).isNone && (constPtr t env.layouts env.consts e).isNone &&
      whyNot t env.layouts env.consts env.notUsable env.callWhy 1000 e == .dynUnknownVia then
    return ← err env s!"the constant evaluation of the expression is not in the reference yet: {NotConstant.dynUnknownVia.message}"
  -- the invocation of a constexpr function defined before the point, whose constant evaluation is not in the reference
  -- yet: the draft could find a constant expression, here and in a variable's initialization, which could then be
  -- constant initialization ([basic.start.static]/2; S51)
  if (constEval t env.layouts env.consts e).isNone && (constPtr t env.layouts env.consts e).isNone &&
      (constMemPtr t env.layouts env.consts e).isNone &&
      (whyNot t env.layouts env.consts env.notUsable env.callWhy 1000 e).machine then
    -- S52: the machine's constant mode evaluates it (`Env.constCall`); the caller evaluated it with `Env.constInt` and
    -- found no value: a rule the evaluation meets makes the expression not a constant expression, ill-formed with the
    -- rule named where one is required (otherwise the caller's choice: dynamic initialization); a stop stays one
    match env.constCall e with
    | .ok _ => return ()
    | .error r =>
      if r.stops then return ← err env s!"the constant evaluation of a call of a constexpr function is not in the reference yet: {r.message}"
      else if required then return ← err env s!"the expression is not a constant expression: {r.message}"
      else return ()
  -- where a constant expression is required, the invocation of an undefined constexpr function makes it none, the rule
  -- named (S51)
  if required && (constEval t env.layouts env.consts e).isNone && (constPtr t env.layouts env.consts e).isNone &&
      whyNot t env.layouts env.consts env.notUsable env.callWhy 1000 e == .undefinedConstexpr then
    return ← err env s!"the expression is not a constant expression: {NotConstant.undefinedConstexpr.message}"
  if !e.classTemps 100000 || (constEval t env.layouts env.consts e).isSome then pure ()
  -- a pointer into a temporary created within the evaluation, whose lifetime ended ([I], `NotConstant.tempResult`)
  else if (constPtr t env.layouts env.consts e).any (fun p => match p with | .elem a .. => a.root.isTemp | .null | .fn _ => false) then
    err env s!"the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet: {NotConstant.tempResult.message}"
  else match whyNot t env.layouts env.consts env.notUsable env.callWhy 1000 e with
  | .unknown => err env "the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet (MODEL.md 9.2)"
  | r => if r.stops then err env s!"the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet: {r.message}" else pure ()

/-- S55: `Env.constStop` for the initialization `e` of the subobject at `p` of the variable with static storage duration
`g` whose initialization is dynamic: of a subobject of class type by a constructor or a class result, the machine's
constant mode evaluates the initialization of an object (`Env.constObjCall`, as `Env.foldValue` does); a stop stays one,
a rule leaves the dynamic initialization (`erroneousResult` among them, [expr.const.const]/4: `S s(5);` whose constexpr
constructor leaves a member uninitialized). -/
def Env.constStopInit (env : Env) (g : TGlobal) (p : List Nat) (e : TExpr) : Except Err Unit := do
  match env.layouts.typeAt g.ty p with
  | .classT _ =>
    if (whyNot env.target env.layouts env.consts env.notUsable env.callWhy 1000 e).machine then
      env.constImpl e
      match env.constObjCall (some (g.id, true)) g.ty p e with
      | .ok _ => pure ()
      | .error r =>
        if r.stops then err env s!"the constant evaluation of a call of a constexpr function is not in the reference yet: {r.message}"
        else pure ()
    else env.constStop e false
  | _ => env.constStop e false

/-- Whether converting `r` to `to` is a narrowing conversion ([dcl.init.list]/7). A source
that is not a constant expression narrows unless every value of its type converts
exactly. -/
def narrowing (env : Env) (to : Ty) (r : R) : Bool :=
  if env.noNarrowing then false else
  let r' := rvalue r
  let t := env.target
  let nonConstant := !env.dialect.narrowingNonConstant
  match to, r'.ty with
  | .basic .bool, .ptr .. => nonConstant
  | .basic tb, .basic fb =>
    if fb.isFloating then
      -- from a floating-point type to an integer type, even from a constant
      if tb.isInteger then (env.constInt r'.e).isSome || nonConstant
      -- to a floating-point type of lower rank, unless the result of the conversion is
      -- a constant expression whose value is finite, or the values before and after are
      -- both not finite: with rounding to nearest, unless a finite value becomes infinite
      else if tb.isFloating && tb.floatRank < fb.floatRank then
        match env.constInt r'.e with
        | some v =>
          FloatArith.isFinite (fb.format t) v.toNat &&
            !FloatArith.isFinite (tb.format t) (FloatArith.convert (fb.format t) (tb.format t) v.toNat)
        | none => nonConstant
      else false
    else intNarrowing env tb r'
  | .basic tb, .enumT _ => intNarrowing env tb r'
  | _, _ => false
where
  /-- From an integer type or an unscoped enumeration type. -/
  intNarrowing (env : Env) (tb : Basic) (r' : R) : Bool :=
    let t := env.target
    match intValue env r' with
    | some (e, fb) =>
      if tb.isFloating then
        -- to a floating-point type, unless the source is a constant expression whose value
        -- the conversion keeps (every integer is in the range, [basic.fundamental]/13)
        match env.constInt e with
        | some v =>
          FloatArith.truncate (tb.format t) (FloatArith.ofInt (tb.format t) v) != some v
        | none => !env.dialect.narrowingNonConstant
      else if !tb.isInteger then false
      else if tb.minVal t ≤ fb.minVal t && fb.maxVal t ≤ tb.maxVal t then false
      -- [dcl.init.list]/7.4: nor from a bit-field narrower than its type whose values the
      -- target type can all represent
      else if (match r'.bit with
          | some w =>
            w < fb.bits t &&
              (if fb.isSigned t then tb.minVal t ≤ -(2 ^ (w - 1) : Int) && (2 ^ (w - 1) : Int) - 1 ≤ tb.maxVal t
               else (2 ^ w : Int) - 1 ≤ tb.maxVal t)
          | none => false) then false
      else match env.constInt e with
        | some v => !tb.represents t v
        | none => !env.dialect.narrowingNonConstant
    | none => false

/-- [dcl.init.string]: successive characters initialize the elements; there shall not be
more initializers than elements (/2); the rest is zero (/3). -/
def initString (env : Env) (b : Basic) (n : Nat) (path : List Nat) (s : Lex.StrLit) : Except Err Inits :=
  if s.units.length > n then err env "the string literal is longer than the array"
  else
    let t := env.target
    let from' := strKindBasic s.kind
    pure (s.units.zipIdx.map fun (u, i) =>
      (path ++ [i], TExpr.intLit b (convertInt t b (convertInt t from' (Int.ofNat u)))))

/-- The zero value of a scalar type ([dcl.init.general]/5). -/
def zeroValue (env : Env) : Ty → TExpr
  | .basic b => if b.isFloating then .floatLit b 0 else if b == .nullptrT then .nullPtr else .intLit b 0
  | .enumT id => .intLit (((env.enum? id).map (·.underlying)).getD .int) 0
  | .memPtr .. => .memPtr none
  | _ => .nullPtr

def isDesig : Init → Bool
  | .desig .. => true
  | _ => false

/-- The lvalue a static data member designates: the variable ([class.static.data]/1), or for a
reference, its referent ([expr.type]/1). -/
def staticVar (s : StaticInfo) : R :=
  match s.ty with
  | .ref c t _ => { e := refDesig t (.load (.ptr c t) (.var (.var s.id) true)), ty := t, cat := .lvalue, const := c }
  | t => { e := .var (.var s.id) true, ty := t, cat := .lvalue, const := s.const }

/-- S92, [expr.prim.id.qual]/5, [expr.unary.op]/3: `C::f` designating member functions, not called: for one static member
function, an lvalue of its function type (a static member function's type has C++ language linkage, [dcl.link]/5), its
access checked as for a call ([class.access.base]/5), ill-formed if it is deleted ([dcl.fct.def.delete]/2); a non-static one
(a pointer to member function with `&`) and an overload set of member functions stop; none for a name of no member
function. -/
def Env.staticFnDesig (env : Env) (mf : MemberFound) (desig : ClassId) (m : String) : Option (Except Err R) :=
  if !(mf.ent.any (·.method)) then none else some do
  match env.candidates mf.decl (mf.found.decls.map (·.val)) (homesNat mf.found.homes) with
  | some [c] =>
    if !c.m.static then err env "a pointer to member function, or a non-static member function named without an object other than to call it, is not in the reference yet"
    else if !env.memberOkIn c.homes desig none then err env s!"'{m}' is a private or protected member"
    else if c.m.deleted then err env (withReason s!"the member function '{m}' is deleted" c.m.deleteText)
    else if c.m.retConst then err env "a function type with a const-qualified return type is not in the reference yet"
    else pure { e := .fnAddr c.m.fn, ty := .func c.m.ret c.m.params false, cat := .lvalue }
  | some _ => err env "the address of an overload set of member functions is not in the reference yet"
  | none => err env "the class is incomplete here"

/-- A static member named by `C::m` or `E.m`, as class member lookup found it (`mf`: declared in
class `mf.decl`, designated in the naming class `desig`), with its access checked
([class.access.base]/5): a static data member, the variable it is ([class.static.general]/1); also
an enumerator of a member enumeration, a prvalue of its type ([expr.prim.id.qual]/9, [expr.ref]/8). -/
def staticMember (env : Env) (mf : MemberFound) (desig : ClassId) (m : String) : Except Err (Option R) :=
  match mf.ent with
  | some v =>
    if v.global then
      if !env.memberOkIn mf.homes desig none then err env s!"'{m}' is a private or protected member"
      else match v.var with
        | some id => pure (some (staticVar { name := m, ty := v.ty, const := v.const, access := v.access, id := id }))
        | none => err env "internal: a static data member without its variable"
    else match v.enumerator with
      | some val =>
        if !env.memberOkIn mf.homes desig none then err env s!"'{m}' is a private or protected member"
        else match v.ty with
          | .enumT id =>
            pure (some { e := .intLit (((env.enum? id).map (·.underlying)).getD .int) val, ty := v.ty, cat := .prvalue })
          | .basic b => pure (some { e := .intLit b val, ty := v.ty, cat := .prvalue })
          | _ => pure none
      | none => pure none
  | none => pure none

/-- [expr.ref]/9: the class of which a non-static member is a direct member is an ambiguous base of
its designating class. -/
def memberAmbiguous (n : String) : String := s!"'{n}' is a member of an ambiguous base class of the class it is named in"

/-- [class.access.base]/6: the object expression of a member access does not convert to a pointer to
the designating class, an ambiguous base of its class. -/
def designatingAmbiguous (n : String) : String := s!"the class '{n}' is named in is an ambiguous base class of the object's class"

/-- S61: the type the type-name `n` of a member-qualified destructor name denotes by the search in the scope of the class
`c` ([basic.lookup.qual.general]/3, /4: types only, at the point of analysis, as `E.m`'s search; discarded where it finds
nothing or is ambiguous), and whether it is accessible ([class.access.general]/4). -/
def Env.dtorClassLookup (env : Env) (c : ClassId) (n : String) : Option (Ty × Bool) :=
  -- the class's own scope, its injected-class-name included ([class.pre]/2), which `.memberTypes` leaves to `.own`
  if (Lookup.classifyAt env.log env.point env.access (.own c) n).injected then some (.classT c, true) else
  let f := Lookup.classifyAt env.log env.point env.access (.memberTypes c) n
  match f.kind with
  | .type t _ _ => if f.ambiguous then none else some (t, Lookup.memberTypeAccessibleAt env.log env.point env.access c n)
  | _ => none

/-- S61: a scalar type, whose destructor name names a pseudo-destructor ([expr.prim.id.dtor]/1, /2; [basic.types.general]/9:
arithmetic, enumeration, pointer, pointer-to-member and `std::nullptr_t` types). -/
def scalarTy : Ty → Bool
  | .basic .void => false
  | .basic _ | .enumT _ | .ptr .. | .memPtr .. => true
  | _ => false

/-- S61: whether an explicit destructor call is a virtual call ([expr.call]/2): the destructor is virtual and the destructor
name has no nested-name-specifier `q` ([class.virtual]/16: "Explicit qualification with the scope operator suppresses the virtual
call mechanism"), with the class `oc` of the object expression as written. -/
def dtorVCall (virt : Bool) (q : Option Ty) (oc : ClassId) : Option VCall :=
  if virt && q.isNone then some { cls := oc, explicit := true } else none

/-- S61: a function call with no arguments whose postfix-expression is the class member access `obj.N::~T` (`q` the type
`N` nominates; `found` what the parser's lookups of `T` found, `mq` whether `T` is member-qualified; `Expr.dtorName`).
[basic.lookup.qual.general]/4: the member-qualified `T` is also searched for in the object expression's class, and the
type-name shall denote its lookup context (`N`'s type, else the object expression's), ignoring cv-qualification, under at
least one of the lookups. [expr.ref]/4: for an object expression of scalar type, the pseudo-destructor of that same type,
[expr.call]/4's call destroying its object ([basic.life]/2), `TExpr.pseudoDtor`; /5: otherwise one of complete class type,
whose destructor ([class.dtor]/16: the type-name denotes the destructor's class) is that of the class or, by a qualified
name, of a base class of it ([class.access.base]/6, [class.member.lookup]), potentially invoked ([class.dtor]/14: not deleted,
accessible from the context of the call, the naming class the destructor's, [class.protected]/1 by the object expression's
class); a prvalue is materialized ([class.temporary]/2) and its own destructor checked ([class.temporary]/1). A call of a
virtual destructor by an unqualified name is a virtual call ([expr.call]/2, [class.virtual]/16), `TExpr.dtorCall`. -/
def Env.dtorCallOf (env : Env) (obj : R) (q : Option Ty) (n : String) (found : Option Ty) (mq : Bool) : Except Err R := do
  let ty := obj.ty
  let ctx := q.getD ty
  let inClass ← match mq, ty with
    | true, .classT c =>
      if !env.accessOk c then err env incompleteAccess   -- [expr.ref]/5
      else match env.dtorClassLookup c n with
        | some (t, true) => pure (some t)
        | some (_, false) => err env s!"'{n}' is a private or protected member"
        | none => pure none
    | _, _ => pure none
  let named := [found, inClass].filterMap id
  if named.isEmpty then
    return ← err env s!"no type named '{n}' is found for the destructor name '~{n}' ([basic.lookup.qual.general]/4)"
  if !named.contains ctx then
    return ← err env s!"the type-name '{n}' after '~' does not denote the type of its lookup context, the object expression's or the one the nested-name-specifier nominates ([basic.lookup.qual.general]/4)"
  let void (e : TExpr) : R := { e := e, ty := .basic .void, cat := .prvalue }
  match ty with
  | .classT oc =>
    if !env.accessOk oc then return ← err env incompleteAccess   -- [expr.ref]/5
    let .classT dc := ctx
      | err env s!"the destructor name '~{n}' names the pseudo-destructor of a scalar type, which is not a member of the object expression's class ([expr.ref]/5)"
    if !env.reaches oc dc then return ← err env s!"'~{n}' is not a member of the object's class ([class.dtor]/16, [class.access.base]/6)"
    let some ci := env.cls? dc | err env "the destructor of an incomplete class is called"
    if ci.dtorDeleted then return ← err env (withReason "the destructor called is deleted ([class.dtor]/14, [dcl.fct.def.delete]/2)" ci.dtorDeleteText)
    if !env.memberOk dc ci.dtorAccess dc (some oc) then
      return ← err env "the destructor called is private or protected ([class.dtor]/14, [class.access.base]/5, [class.protected]/1)"
    if obj.cat == .prvalue then env.dtorCheck obj.ty        -- [class.temporary]/1
    let oe := match obj.cat with
      | .prvalue => tempOf obj.const obj.ty obj.e
      | _ => obj.e
    let some p := env.path? oc dc | err env (designatingAmbiguous ("~" ++ n))
    let vc := dtorVCall ci.dtorVirtual q oc
    pure (void (.dtorCall dc ci.dtor (env.toBase oc p oe) vc))
  | t =>
    if !scalarTy t then
      return ← err env s!"the object expression of the destructor name '~{n}' is neither of scalar nor of class type ([expr.ref]/4, /5)"
    if ctx != t then
      return ← err env s!"'~{n}' does not name the pseudo-destructor of the object expression's type ([expr.ref]/4)"
    pure (void (.pseudoDtor t (obj.cat != .prvalue) obj.e))

/-- S65: the overload resolution of [expr.new]/20 among the allocation functions `cands` a search found, for the argument list
`as` (the size requested, of type std::size_t, then the new-placement's initializer-clauses): [over.match.viable]/2, /4 (as many
parameters as arguments: no allocation function of <new> has a default argument, an implicit conversion sequence for each),
[over.match.best.general]/2, /3. /20's second resolution, with an argument of type std::align_val_t after the first, never finds
one where the first found none among <new>'s functions: those whose second parameter is std::align_val_t take after it what
another takes after its first (S62's, factored out of `.newE`). S78: `none` where no function is viable (`Env.selectAllocNew`
then tries /20's other argument list), an error where the call is ambiguous. -/
def Env.allocResolve (env : Env) (cands : List FunSig) (as : List R) : Except Err (Option FunSig) := do
  let m := as.length
  let tried ← cands.mapM fun sig => do
    if sig.params.length != m then pure (sig, none)
    else do
      let icss ← (sig.params.zip as).mapM fun (pt, r) => match pt with
        | .ref c t rv => icsRef env c t r rv
        | _ => icsValue env pt r
      pure (sig, icss.mapM id)
  let viable := tried.filterMap fun (sig, o) => o.map (sig, ·)
  let icsOf (i : Nat) : List Overload.Ics := ((viable[i]?).map (·.2)).getD []
  if viable.isEmpty then return none
  let some sig := (Overload.best (fun i j => Overload.betterFunction (icsOf i) (icsOf j)) (List.range viable.length)).bind
      fun i => (viable[i]?).map (·.1)
    | err env "the call of the allocation function of the new-expression is ambiguous ([expr.new]/20, [over.match.best.general]/3)"
  pure (some sig)

/-- S65: `Env.allocResolve` with "no viable function" an error (S77's `Env.selectAlloc`). -/
def Env.selectAlloc (env : Env) (cands : List FunSig) (as : List R) : Except Err FunSig := do
  match ← env.allocResolve cands as with
  | some sig => pure sig
  | none => err env "no allocation function is viable for the arguments of the new-expression ([expr.new]/20, [over.match.viable])"

/-- S78: [expr.new]/20's argument lists and two resolutions (`Env.allocResolve`): the size `size`; for an allocated type (for an
array, its element type) with new-extended alignment (`ext`, [basic.align]/3) the type's alignment `al`, of type
`std::align_val_t` (`alignArgR`); then the new-placement's initializer-clauses `rs`. "If no matching function is found" (none is
viable: an ambiguous call is ill-formed, [over.match.best.general]/3), the alignment argument is removed for such a type, added
immediately after the size otherwise, and overload resolution is performed again. With `al` `none` (no declaration of
`std::align_val_t` among the candidates' parameter types) only the lists without it. The function selected and whether the
alignment argument is the second argument of the list it was selected for. For a type without new-extended alignment whose
first list matches a function this is `Env.selectAlloc`'s (`Formal/NewExtended.lean`); its second list never matches one of
<new>'s functions where the first matched none (`Env.selectAlloc`'s comment), but is performed as the draft says. -/
def Env.selectAllocNew (env : Env) (cands : List FunSig) (size : R) (al : Option R) (ext : Bool) (rs : List R) :
    Except Err (FunSig × Bool) := do
  let withAl : List R := match al with
    | some a => size :: a :: rs
    | none => size :: rs
  let first := if ext then withAl else size :: rs
  match ← env.allocResolve cands first with
  | some sig => pure (sig, ext && al.isSome)
  | none =>
    let second := if ext then size :: rs else withAl
    match ← env.allocResolve cands second with
    | some sig => pure (sig, !ext && al.isSome)
    | none => err env "no allocation function is viable for the arguments of the new-expression ([expr.new]/20, [over.match.viable])"

/-- S78: the alignment argument of [expr.new]/20 for an alignment `a`, `std::align_val_t(alignof(T))`: a prvalue of the scoped
enumeration `std::align_val_t` whose underlying type is `std::size_t` ([new.syn]) holding `a`, recorded as the literal of its
value (the tree has no literal of an enumeration type, and nothing reads its type: the machine and the constant evaluators
read the value; MODEL.md 3's S78 [D]). -/
def alignArgLit (a : Nat) : TExpr := .intLit .ulong a

/-- S78: the type `std::align_val_t` among the parameter types of the allocation functions `cands` (<new>'s, the only ones a
program of the subset declares, DESIGN.md component 12): the scoped enumeration of the alignment parameter of `operator
new(std::size_t, std::align_val_t)`; `none` without <new>, where no declaration of it precedes the point
([basic.stc.dynamic.general]/2's note). -/
def alignValTy (cands : List FunSig) : Option Ty :=
  cands.findSome? fun sig => sig.params.find? fun t => match t with | .enumT _ => true | _ => false

/-- S78: the alignment argument for an alignment `a` as an argument of /20's overload resolution, of the type `std::align_val_t`
the candidates declare (`alignValTy`), `none` where none does. -/
def alignArgR (cands : List FunSig) (a : Nat) : Option R :=
  (alignValTy cands).map fun t => { e := alignArgLit a, ty := t, cat := .prvalue }

/-- S67: the parameter-type-lists of the global allocation and deallocation functions named `n` (`Expr.allocFn`) that
[basic.stc.dynamic.general]/2 declares implicitly in global scope in every translation unit, where no declaration of the name
precedes the point (<new> not included): `operator new(std::size_t)`, `operator delete(void*)`, `operator delete(void*,
std::size_t)` and the array forms' counterparts. Those with a parameter of type `std::align_val_t` are left out: no argument
converts to it where nothing declares it before the point (the implicit declarations do not introduce the name, /2's note; a
scoped enumeration, [conv.integral]/1, [conv.prom]), so they are never viable (MODEL.md 3's S67 [D]). -/
def implicitAllocParams (n : String) : List (List Ty) :=
  let sz : Ty := .basic .ulong
  let vp : Ty := .ptr false (.basic .void)
  if n == "operator new" || n == "operator new[]" then [[sz]]
  else if n == "operator delete" || n == "operator delete[]" then [[vp], [vp, sz]]
  else []

/-- S67: the overload resolution of a call of the allocation or deallocation function named `n` by its operator-function-id
([over.call.func]/3: the candidates the lookup of the name finds, here the global scope's, `cands` by their parameter-type-lists
and `FunId`s, `none` for an implicit declaration), for the argument list `as`: [over.match.viable]/2, /4 (as many parameters as
arguments: none of these functions has a default argument), [over.match.best.general]/2, /3; `Env.selectAlloc`'s for a call. -/
def Env.selectAllocFn (env : Env) (n : String) (cands : List (List Ty × Option Lookup.FunId)) (as : List R) :
    Except Err (List Ty × Option Lookup.FunId) := do
  let m := as.length
  let tried ← cands.mapM fun (ps, f) => do
    if ps.length != m then pure ((ps, f), none)
    else do
      let icss ← (ps.zip as).mapM fun (pt, r) => match pt with
        | .ref c t rv => icsRef env c t r rv
        | _ => icsValue env pt r
      pure ((ps, f), icss.mapM id)
  let viable := tried.filterMap fun (x, o) => o.map (x, ·)
  let icsOf (i : Nat) : List Overload.Ics := ((viable[i]?).map (·.2)).getD []
  let some x := (Overload.best (fun i j => Overload.betterFunction (icsOf i) (icsOf j)) (List.range viable.length)).bind
      fun i => (viable[i]?).map (·.1)
    | if viable.isEmpty then err env s!"no function named '{n}' is viable for the arguments of the call ([over.match.viable], [over.call.func]/3; the global allocation and deallocation functions, [basic.stc.dynamic.general]/2, [new.syn])"
      else err env s!"the call of '{n}' is ambiguous ([over.match.best.general]/3)"
  pure x

/-- S65: which of <new>'s replaceable allocating forms with parameters after the size ([new.delete.single]/1, /5,
[new.delete.array]/1, /5) a parameter-type-list is, by whether it has the alignment parameter (`std::align_val_t`, a scoped
enumeration) and the `const std::nothrow_t&` one: `operator new(std::size_t, std::align_val_t)`, `operator
new(std::size_t, const std::nothrow_t&)` and `operator new(std::size_t, std::align_val_t, const std::nothrow_t&)` (and their
`operator new[]` counterparts); `none` for any other. Only <new> declares allocation functions in the subset (their
operator-function-ids are accepted by origin only, DESIGN.md component 12), so the shapes are these functions. -/
def replaceableForm : List Ty → Option (Bool × Bool)
  | [.basic .ulong, .enumT _] => some (true, false)
  | [.basic .ulong, .ref true (.classT _) _] => some (false, true)
  | [.basic .ulong, .enumT _, .ref true (.classT _) _] => some (true, true)
  | _ => none

/-- S62: the parameter-type-list of the non-allocating form `operator new(std::size_t, void*)` ([new.delete.placement]),
`std::size_t` the target's `unsigned long` (the implementation's <new>, DESIGN.md component 12). -/
def placementParams : List Ty := [.basic .ulong, .ptr false (.basic .void)]

/-- S62: the functions a search for `n` in the global scope finds at point `p` ([expr.new]/13, /28: a single search,
[basic.lookup.general]/3; the search in the scope of a class first finds nothing in the subset, no class of which can
declare an allocation or deallocation function, MODEL.md 14), by their signatures. -/
def Env.globalFns (env : Env) (p : Nat) (n : String) : List FunSig :=
  callCandidates env.funs ((Lookup.classifyAt env.log p [] (.fnsIn ⟨0⟩) n).decls.map (·.val))

/-- S65: the matching deallocation function of a placement allocation function with these parameters, /30's selection among
the functions named `n` a global search finds at `p` ([expr.new]/28: the class-scope search finds nothing, MODEL.md 14): the one
whose parameter-type-list after its first parameter is the allocation function's, `none` unless exactly one remains. For <new>'s
nothrow forms `operator delete(void*, const std::nothrow_t&)` and `operator delete(void*, std::align_val_t, const
std::nothrow_t&)` (and the `operator delete[]` ones), no usual deallocation function ([basic.stc.dynamic.deallocation]/3: a
parameter of type `const std::nothrow_t&`), so not /30's ill-formed case. -/
def Env.placementDealloc (env : Env) (p : Nat) (n : String) (params : List Ty) : Option Lookup.FunId :=
  match (env.globalFns p n).filter (·.params.drop 1 == params.drop 1) with
  | [d] => some d.fn
  | _ => none

/-- S78: the alignment argument of [expr.new]/20 and [expr.delete]/10 for a type of alignment `a`: `some a` if `a` is a
new-extended alignment ([basic.align]/3: greater than the policy's default new alignment, DESIGN.md component 1), `none`
otherwise (no such argument is passed in /20's first argument list, and [expr.delete]/9 prefers the deallocation functions
without a `std::align_val_t` parameter). -/
def alignArg (a : Nat) : Option Nat := if newExtended a then some a else none

/-- S78: whether a parameter-type-list of a deallocation function has a parameter of type `std::align_val_t` (a scoped
enumeration, the only one <new>'s deallocation functions have, [new.syn]). -/
def hasAlignParam (ps : List Ty) : Bool := ps.any fun t => match t with | .enumT _ => true | _ => false

/-- S78: [expr.delete]/9's selection among the usual deallocation functions named `n` the global search finds at point `p`
(/8: the class-scope search finds nothing in the subset, MODEL.md 14; with <new> not included, the implicit declarations of
[basic.stc.dynamic.general]/2, which <new> redeclares: every form below is declared either way), for a type with the
alignment argument `al` (`alignArg`) and whether the sized form is selected (`sized`): no destroying operator delete; for
new-extended alignment the functions with a `std::align_val_t` parameter preferred, otherwise those without (both kinds are
always found, so the others are eliminated); two remain, of no class scope, so /9's last two bullets choose by `sized`. The
function is the one with that parameter-type-list, by its `FunId` where <new> declares it before the point, `none` for its
implicit declaration (MODEL.md 3); the alignment passed (/10) `al`. -/
def Env.usualDeallocWith (env : Env) (p : Nat) (n : String) (al : Option Nat) (sized : Bool) : Dealloc :=
  let shape (ps : List Ty) : Bool := match ps with
    | .ptr false (.basic .void) :: rest =>
      hasAlignParam rest == al.isSome && (rest.any (· == .basic .ulong)) == sized &&
        rest.length == (if al.isSome then 1 else 0) + (if sized then 1 else 0)
    | _ => false
  { fn := ((env.globalFns p n).find? (shape ·.params)).map (·.fn), align := al }

/-- S63: the deallocation function [expr.delete]/8, /9 select for a single-object delete expression of an object of complete
type `t`, and for a non-placement new-expression's exception path ([expr.new]/29): /8's search in the scope of a class finds
nothing in the subset (MODEL.md 14), the global search finds the usual deallocation functions of
[basic.stc.dynamic.general]/2 (the implicit declarations, or <new>'s redeclarations of them); /9: no destroying operator
delete; S78: for a type with new-extended alignment the functions with a parameter of type `std::align_val_t` preferred,
otherwise those without (`Env.usualDeallocWith`); two remain, they belong to no class scope, and the type is complete, so "the
function with a parameter of type `std::size_t` is selected": `operator delete(void*, std::size_t)`, or for new-extended
alignment `operator delete(void*, std::size_t, std::align_val_t)` passed the type's alignment (/10). -/
def Env.usualDealloc (env : Env) (p : Nat) (t : Ty) : Dealloc :=
  env.usualDeallocWith p "operator delete" (alignArg (env.alignOfTy t)) true

/-- S64: the deallocation function [expr.delete]/8, /9 select for an array delete expression whose operand points to elements
of type `t` (an array type for a multidimensional array), and for an array new-expression's exception path ([expr.new]/29):
the global search finds the usual deallocation functions (/8: the class-scope search finds nothing in the subset); /9: no
destroying operator delete; S78: the functions with a `std::align_val_t` parameter preferred for elements with new-extended
alignment, otherwise those without; two remain, of no class scope; "if the type is complete and ... the operand is a pointer
to a class type with a non-trivial destructor or a (possibly multidimensional) array thereof, the function with a parameter of
type std::size_t is selected"; "otherwise, it is unspecified": the policy's unsized one, `operator delete[](void*)` or
`operator delete[](void*, std::align_val_t)`, as Clang and GCC call them (DESIGN.md component 1). By its `FunId` where <new>
declares it before the point, `none` for its implicit declaration (MODEL.md 3). -/
def Env.usualDeallocArray (env : Env) (p : Nat) (t : Ty) : Dealloc :=
  let sized : Bool := match scalarOf t with
    | .classT id => ((env.cls? id).map (!·.trivialDtor)).getD false
    | _ => false
  env.usualDeallocWith p "operator delete[]" (alignArg (env.alignOfTy t)) sized

/-- S62: a parameter type of a global allocation or deallocation function, as [new.syn] writes it. -/
def allocParamName : Ty → String
  | .basic .ulong => "std::size_t"
  | .ptr false (.basic .void) => "void*"
  | .enumT _ => "std::align_val_t"
  | .ref true (.classT _) _ => "const std::nothrow_t&"
  | _ => "?"

/-- S62: [expr.new]/1: the allocated type is a complete object type, not an abstract class type (nor an array of one); the
message where it is none, if any. -/
def Env.allocatedTypeError (env : Env) (ty : Ty) : Option String :=
  match ty with
  | .basic .void => some "the allocated type of a new-expression shall be a complete object type, and void is none ([expr.new]/1, [basic.types.general]/5)"
  | .ref .. => some "the allocated type of a new-expression shall be a complete object type: references are not objects, and cannot be created by new-expressions ([expr.new]/1 and its note)"
  | .func .. => some "the allocated type of a new-expression shall be a complete object type, and a function type is none ([expr.new]/1)"
  | _ =>
    if !env.complete ty then some "the allocated type of a new-expression shall be a complete object type, and it is incomplete ([expr.new]/1)"
    else if env.abstract ty then some "the allocated type of a new-expression shall not be an abstract class type ([expr.new]/1, [class.abstract]/3)"
    else none

/-- Class member access to a data member ([expr.ref]): the object `obj`, of class `cls`, and the
member `n` looked up in class `desig`, which is `cls` or, named by a nested-name-specifier, a base
class of it ([class.member.lookup]). The class is complete, or the access appears in its definition
(/5), where the search from the point finds the members declared before it (/3); either way the
member is its entity, bound at its point of declaration (`dataEntity`, `anonEntity`): its index among
the subobjects, its type, qualification and width. The member is reached through the base class
subobjects ([class.derived.general]/2) the log gives (`Env.toBase`); its access is checked as
designated in `desig`, with the object's class for [class.access.base]/6 and [class.protected]/1. -/
def memberAccess (env : Env) (obj : R) (cls desig : ClassId) (n : String) : Except Err R := do
  if !env.accessOk cls then return ← err env incompleteAccess   -- [expr.ref]/5
  -- [basic.lookup.qual.general]/2, /3: the lookup context is the class of `E`, or the class the
  -- nested-name-specifier nominates; the member is the entity of the lookup set
  let some mf ← env.memberLookup desig n | err env (env.noMember desig n)
  -- [class.static.general]/1: a static member named by member access; the object expression is
  -- evaluated, its value discarded
  match ← staticMember env mf desig n with
  | some sr => pure { sr with e := .comma (discard env.target obj) sr.e }
  | none =>
  -- [expr.ref]/2: the object expression is a glvalue; a prvalue is materialized, also in an
  -- unevaluated operand ([class.temporary]/1)
  if obj.cat == .prvalue then env.dtorCheck obj.ty
  let (oe, cat) := match obj.cat with
    | .prvalue => (tempOf obj.const obj.ty obj.e, Cat.xvalue)
    | c => (obj.e, c)
  -- the object converted to the class of which the member is a direct member: through the designating
  -- class, an unambiguous base of the object's class ([class.access.base]/6), and from it to the
  -- member's class, an unambiguous base of the designating class ([expr.ref]/9)
  let toMember : Except Err TExpr := do
    let some p1 := env.path? cls desig | err env (designatingAmbiguous n)
    let some p2 := mf.path | err env (memberAmbiguous n)
    pure (env.toBase cls (p1 ++ p2) oe)
  -- the member `j` of class `cid` of the object `oe`, of type `ty`, `mc` its own qualification and
  -- `w` its width, seen by access control as the members `hs` (`MemberFound.homes`: declared with its
  -- access in class `cid`, or named by a using-declarator) and designated in class `d` for an object of
  -- class `o`
  let access (oe : TExpr) (const : Bool) (cid : ClassId) (j : Nat) (ty : Ty) (mc : Bool) (w : Option Nat)
      (hs : List (ClassId × Access)) (d o : ClassId) : Except Err R :=
    if !env.memberOkIn hs d (some o) then err env s!"'{n}' is a private or protected member"
    else match ty with
      -- [expr.ref]/8: a reference member designates the object it is bound to
      | .ref c t _ => pure { e := refDesig t (.load (.ptr c t) (.member cid j oe)), ty := t, cat := .lvalue, const := c }
      | t =>
        -- the qualification is the union of the object's and the member's
        let c := const || mc
        match t with
        | .array .. => pure { e := .member cid j oe, ty := if c then constArray t else t, cat := cat }
        -- [expr.ref]/7: `E1.E2` is a bit-field if `E2` designates one
        | _ => pure { e := .member cid j oe, ty := t, cat := cat, const := c, bit := w }
  match mf.ent with
  | some v => match v.field, v.anonOf with
    | some (j, none), _ => do access (← toMember) obj.const mf.decl j v.ty v.const v.bit mf.homes desig cls
    | some (j, some _), some (u, jj) => do
      -- [class.union.anon]/1: a member of an anonymous union member, named as a member: the
      -- anonymous union member, with its access, then its member, public in the union
      let r ← access (← toMember) obj.const mf.decl j (.classT u) false none mf.homes desig cls
      access r.e r.const u jj v.ty v.const v.bit [(u, .pub)] u u
    | _, _ =>
      -- S92, [expr.ref]/7: `E1.E2` naming a static member function is an lvalue of its function type, the object expression
      -- evaluated ([expr.ref]/2) and discarded
      if v.method && (match env.staticFnDesig mf desig n with | some (.ok _) => true | _ => false) &&
          ((env.candidates mf.decl (mf.found.decls.map (·.val)) (homesNat mf.found.homes)).any fun cs => cs.all (·.m.static)) then
        match env.staticFnDesig mf desig n with
        | some x => do let r ← x; pure { r with e := .comma (discard env.target obj) r.e }
        | none => err env "internal: a static member function"
      -- [expr.ref]/8: a member function is only the left operand of a call
      else if v.method then err env s!"the member function '{n}' is not called"
      else if mf.found.kind.isType || v.isType then err env s!"'{n}' names a type"
      else err env s!"no member named '{n}'"
  | none =>
    -- a nested type is not named by member access
    if mf.found.kind.isType then err env s!"'{n}' names a type"
    else err env s!"no member named '{n}'"

/-- [expr.cond]/4: the attempt to form an implicit conversion sequence from the operand `e1` to a
type related to the other operand `e2`, at least one of them of class type: none if none can be
formed; else whether it is the ambiguous conversion sequence, and the conversion, which may still be
ill-formed (/4, note). To "lvalue reference to T2" for an lvalue `e2`, or "rvalue reference to T2"
for an xvalue, only binding directly to a glvalue (/4.1, /4.2: an identity, qualification or
derived-to-base binding, [dcl.init.ref]/5); otherwise, or for a prvalue `e2` (/4.3): for the same
class, to `T2` if it is at least as cv-qualified as `T1` (/4.3.1); to `cv1 T2` for a base class `T2`
of `T1` (/4.3.2); else to the type of `e2` after the lvalue-to-rvalue, array-to-pointer and
function-to-pointer conversions (/4.3.3). A class prvalue's qualification is its `const`. -/
def condConv (env : Env) (e1 e2 : R) : Except Err (Option (Bool × Except Err R)) := do
  let t1 := e1.ty
  let t2 := e2.ty
  let compatible := Overload.qualConv (.ptr e1.const t1) (.ptr e2.const t2) ||
    ((env.baseSteps t1 t2).isSome && (e2.const || !e1.const))
  let direct := e1.cat != .prvalue && e2.cat != .prvalue && compatible &&
    (if e2.cat == .lvalue then e1.cat == .lvalue || e2.const else e1.cat == .xvalue)
  if direct then
    pure (some (false, do
      let r ← env.asBase t2 e1
      pure { r with ty := t2, const := e2.const, cat := e2.cat }))
  else
    let copyTo (target : Ty) (c : Bool) : Except Err R := do
      pure { e := ← convertTo env target e1, ty := target, cat := .prvalue, const := c }
    match t1, t2 with
    | .classT x, .classT y =>
      if x == y then
        pure (if e2.const || !e1.const then some (false, copyTo t2 e2.const) else none)
      else if (env.baseSteps t1 t2).isSome then pure (some (false, copyTo t2 e1.const))
      else match ← icsValue env t2 e1 with
        | none => pure none
        | some .ambiguous => pure (some (true, copyTo t2 e2.const))
        | some _ => pure (some (false, copyTo t2 e2.const))
    | _, _ =>
      let target := match t2 with
        | .classT _ => t2
        | _ => (rvalue e2).ty
      let c := match t2 with
        | .classT _ => e2.const
        | _ => false
      match ← icsValue env target e1 with
      | none => pure none
      | some .ambiguous => pure (some (true, copyTo target c))
      | some _ => pure (some (false, copyTo target c))

/-- The type is class `x` or a reference to it ([over.best.ics.general]/4). -/
def ofClass (x : ClassId) : Ty → Bool
  | .classT y | .ref _ (.classT y) _ => x == y
  | _ => false

/-- `x == y` and `x != y` where an operand has a class type with a member `operator==`
([over.match.oper]/3, /7, /8, /10; [expr.eq]): overload resolution among the member candidates, a search
for `operator@` in the scope of the class of `x` (complete or being defined), the non-member candidates,
which unqualified lookup of `operator@` and argument-dependent lookup cannot find in the subset (MODEL.md
14 [I]: no program declares an operator function other than `operator=`, and the implementation's headers
declare only members), the built-in candidates, to which an operand of a class type without a conversion
function converts to none ([over.built]), and the rewritten candidates of /3.4: for `!=`, the member
candidates of `x == y` that are rewrite targets with first operand `x` (/4), and for both, the synthesized
candidates with reversed parameters of the members of `y == x` that are rewrite targets with first operand
`y`; best by `Overload.betterOperator`. The selected candidate is a call in operator notation, its operands
unsequenced (/2, `TExpr.opCall`); a rewritten one returns cv bool (/10), and for `!=` it is `!(x == y)` or
`!(y == x)`. -/
def eqOperator (env : Env) (op : String) (x y : R) : Except Err R := do
  -- a search for `n` in the scope of the class of `o`, its member functions
  let members (o : R) (n : String) : Except Err (List Cand) :=
    match o.ty with
    | .classT c =>
      if (env.cls? c).isNone && !env.beingDefined c then pure [] else
      match env.lookupMember c n with
      | none => pure []
      | some mf => match env.candidates mf.decl (mf.found.decls.map (·.val)) (homesNat mf.found.homes) with
        | some cs => pure cs
        | none => err env incompleteAccess
    | _ => pure []
  -- /4: a member operator== is a rewrite target with first operand `o` unless the search for operator!=
  -- in the scope of the class of `o` finds a function that would correspond to it ([basic.scope.scope]/4:
  -- the same parameter-type-list and object parameter)
  let target (o : R) (c : Cand) : Except Err Bool := do
    let ne ← members o "operator!="
    pure !(ne.any fun d => d.m.params == c.m.params && d.m.const == c.m.const && d.m.refQual == c.m.refQual && d.m.static == c.m.static)
  let direct ← members x s!"operator{op}"
  let eqX ← if op == "!=" then (do (← members x "operator==").filterM (target x)) else pure []
  let eqY ← (do (← members y "operator==").filterM (target y))
  -- each candidate with its object, its argument, and what /3 makes of it
  let cands : List (Cand × R × R × Overload.Rewrite) :=
    direct.map (·, x, y, { rewritten := false, reversed := false }) ++
    eqX.map (·, x, y, { rewritten := true, reversed := false }) ++
    eqY.map (·, y, x, { rewritten := true, reversed := true })
  -- [over.match.viable]: one parameter besides the object parameter, and an implicit conversion sequence for
  -- each; the sequences in the order of the operands, the reversed candidate's parameters reversed
  let anyObj (c : Cand) : Overload.Ics := .std { src := .classT c.obj, anyObject := true }
  let tried ← cands.zipIdx.mapM fun ((c, o, a, rw), k) => do
    match c.m.params with
    | [pt] => do
      let ai ← match pt with
        | .ref q t rv => icsRef env q t a rv
        | _ => icsValue env pt a
      let oi := if c.m.static then some (anyObj c) else icsObject env c.obj c.m.const c.m.refQual o
      pure (k, do let oi ← oi; let ai ← ai; pure ((if rw.reversed then [ai, oi] else [oi, ai]), rw))
    | _ => pure (k, none)
  let viable := tried.filterMap fun (k, x) => x.map (k, ·)
  let icsOf (i : Nat) : List Overload.Ics × Overload.Rewrite :=
    ((viable[i]?).map (·.2)).getD ([], { rewritten := false, reversed := false })
  match viable with
  | [] => err env s!"no operator function is viable for the operands of '{op}' ([over.match.oper]/8)"
  | _ =>
  match Overload.best (fun i j => Overload.betterOperator (icsOf i) (icsOf j)) (List.range viable.length) with
  | none => err env s!"'{op}' is ambiguous: no candidate is better than all the others ([over.match.best.general]/3)"
  | some i =>
    let some k := (viable[i]?).map (·.1) | err env "internal: the selected operator function"
    let some (c, o, a, rw) := cands[k]? | err env "internal: the selected operator function"
    let m := c.m
    let n := s!"operator{if rw.rewritten then "==" else op}"
    let oc := match o.ty with | .classT k => k | _ => c.obj
    if !env.memberOkIn c.homes oc (if m.static then none else some oc) then
      return ← err env s!"'{n}' is a private or protected member"
    if m.deleted then return ← err env (withReason s!"the member function '{n}' is deleted" m.deleteText)          -- [dcl.fct.def.delete]/2
    -- /10: a rewritten operator== returns cv bool
    if rw.rewritten && !(match m.ret with | .basic .bool => true | _ => false) then
      return ← err env "a rewritten operator== candidate selected for this operator does not return bool ([over.match.oper]/10)"
    if m.static then return ← err env "a static operator function is not in the reference yet"
    if m.params.any env.abstract then return ← err env s!"'{n}' is called with a parameter of abstract class type"
    env.prvalueOk m.ret
    -- [expr.call]/7: the implicit object parameter is initialized with the object, a prvalue materialized,
    -- converted to the member function's class along the unique path
    if o.cat == .prvalue then env.dtorCheck o.ty        -- [class.temporary]/1
    let oe := match o.cat with
      | .prvalue => tempOf o.const o.ty o.e
      | _ => o.e
    let some p := env.path? oc c.cls | return ← err env (memberAmbiguous n)
    let oe := env.toBase oc p oe
    let some pt := m.params.head? | err env "internal: the operator function's parameter"
    let ae ← (Arg.ofR env a).conv pt false
    let call := TExpr.mcall c.cls m.fn oe [ae] false .unset (if m.virt then some { cls := oc, explicit := true } else none)
    let call := TExpr.opCall rw.reversed call .unset
    let r : R := callResult m.ret m.retConst call
    -- /10: `!=` by a rewritten candidate is `!(x == y)` or `!(y == x)`
    if op == "!=" && rw.rewritten then pure { e := .logNot (rvalue r).e, ty := .basic .bool, cat := .prvalue } else pure r

/-- The class `n` of the namespace `std` of the global namespace of the implementation's headers
(component 12), if the translation unit has it, by its keys: the namespace `std` of the global
namespace (`NsKey.named`, the scope its first definition opened, which its `decl` event records) and the
class `n` of that scope (`ClassKey.named`); a program cannot declare either (`Parse.stdStop`). -/
def Env.stdImplClass (env : Env) (n : String) : Option ClassId := do
  let ns ← env.nsKeys.find? (.named ⟨0⟩ "std")
  let sc ← env.log.findSome? fun (_, ev) => match ev with
    | .decl s m (.nspace ns' sc) => if s == ⟨0⟩ && m == "std" && ns' == ns then some sc else none
    | _ => none
  let c ← env.classKeys.find? (.named sc n)
  if env.implClasses.contains c then some c else none

/-- [expr.typeid]/8: `std::type_info` is not predefined; the class of the implementation's `<typeinfo>`
(`Env.stdImplClass`), complete at analysis's point, which its declaration in the header, the only
standard library declaration of it, precedes ([basic.lookup.general]/2: the log up to the point); else the
program is ill-formed. -/
def typeInfoClass (env : Env) : Except Err ClassId :=
  match env.stdImplClass "type_info" with
  | some c => if env.classComplete c then pure c else err env typeInfoMissing
  | none => err env typeInfoMissing
where typeInfoMissing := "a typeid expression without a standard library declaration of std::type_info before it ([expr.typeid]/8: include <typeinfo>)"

/-- [expr.typeid]/6, /7: the type a `type_info` object represents for the type of a type-id or an
expression: a reference's referenced type, cv-unqualified (an array's qualification is its elements',
[basic.type.qualifier]/3; `Ty` carries no top-level qualification). -/
def typeidTy (t : Ty) : Ty :=
  let rec unq : Nat → Ty → Ty
    | 0, t => t
    | fuel + 1, .array _ e n => .array false (unq fuel e) n
    | _, t => t
  match t with
  | .ref _ u _ => unq 1000 u
  | u => unq 1000 u

def isScalarTy : Ty → Bool
  | .array .. | .classT _ => false
  | _ => true

mutual
/-- An expression ([expr]). A prvalue of class type, where it is evaluated, initializes an object
whose destructor is potentially invoked here ([class.dtor]/14): a variable, a temporary, a
parameter, a result object or a subobject, destroyed in the context of its construction. In an
unevaluated operand a temporary that is materialized counts too ([class.temporary]/1), one that is
not does not exist. -/
def elabExpr (fuel : Nat) (env : Env) (e : Expr) : Except Err R :=
  match fuel with
  | 0 => err env "expression too deeply nested"
  | fuel + 1 => do
    let r ← elabExprCore fuel env e
    match r.ty, r.cat with
    | .classT _, .prvalue => if env.unevaluated then pure r else do env.dtorCheck r.ty; pure r
    | _, _ => pure r

/-- S92, [over.over]/1: the expression `e` in a context whose target type is `target` (an object or reference being
initialized, the left side of an assignment, a parameter, a return value, an explicit type conversion): one designating an
overload set is resolved to the function the target selects (`Env.overOver`); any other is `elabExpr`'s. -/
def elabFor (fuel : Nat) (env : Env) (target : Ty) (e : Expr) : Except Err R :=
  match fuel with
  | 0 => err env "expression too deeply nested"
  | fuel + 1 =>
    match env.overloadSetOf e with
    | some (amp, n, sigs) => env.overOver target amp n sigs
    | none => elabExpr fuel env e

/-- S92: an argument of a call, before overload resolution: one designating an overload set is kept as the set (`R.ovl`),
which each candidate's parameter type resolves ([over.over]/1: "a parameter of a function"); any other is `elabExpr`'s. -/
def elabArgR (fuel : Nat) (env : Env) (e : Expr) : Except Err R :=
  match fuel with
  | 0 => err env "expression too deeply nested"
  | fuel + 1 =>
    match env.overloadSetOf e with
    | some (amp, n, sig :: sigs) =>
      let f : R := { e := .fnAddr sig.fn, ty := sig.fnTy, cat := .lvalue, ovl := some (amp, n, sig :: sigs) }
      pure (if amp then { addrOfFn f with ovl := f.ovl } else f)
    | _ => elabExpr fuel env e

def elabExprCore (fuel : Nat) (env : Env) : Expr → Except Err R
  | e =>
  match fuel with
  | 0 => err env "expression too deeply nested"
  | fuel + 1 =>
    -- an expression initializes no base class subobject
    let env := { env with subobject := none }
    let t := env.target
    match e with
    | .int l =>
      let b : Basic := match l.type with
        | .int => .int | .uint => .uint | .long => .long | .ulong => .ulong | .llong => .llong
        | .ullong => .ullong | .int128 => .llong
      if l.type == .int128 then err env "128-bit literals are not in the reference yet"
      else .ok { e := .intLit b (convertInt t b l.value), ty := .basic b, cat := .prvalue, zeroLit := l.value == 0 }
    | .bool b => .ok (prInt .bool (.intLit .bool (if b then 1 else 0)))
    | .char c =>
      let b : Basic := match c.kind with
        | none => .int | some .ordinary => .char | some .wide => .wchar | some .utf8 => .char8
        | some .utf16 => .char16 | some .utf32 => .char32
      .ok (prInt b (.intLit b c.value))
    | .nullptr => .ok { e := .nullPtr, ty := .basic .nullptrT, cat := .prvalue }
    | .float l =>
      let b : Basic := match l.kind with | .float => .float | .double => .double | .longDouble => .longDouble
      let f := b.format t
      -- [lex.fcon]/4: the value rounded to nearest, ties to even (MODEL.md section 13); a
      -- value out of range reaches here only in a dialect that makes it an infinity
      let bits := match Lex.roundFloat f l.num l.den with
        | some (q, ulp) => Lex.floatBits f q ulp
        | none => f.infBits
      .ok (prInt b (.floatLit b bits))
    | .string s =>
      -- [expr.prim.literal]/1: a string-literal is an lvalue; [lex.string]/1: array of n const T
      let b : Basic := match s.kind with
        | .ordinary => .char | .wide => .wchar | .utf8 => .char8 | .utf16 => .char16 | .utf32 => .char32
      .ok { e := .strLit b s.units none, ty := .array true (.basic b) s.units.length, cat := .lvalue, const := true }
    | .this =>
      -- [expr.prim.this]/4: in a member function of X, a prvalue of type "pointer to cv X";
      -- /6: nowhere else
      match env.this? with
      | some (id, c) => .ok { e := .thisPtr, ty := .ptr c (.classT id), cat := .prvalue }
      | none => err env "'this' outside a member function"
    | .ident n r =>
      if env.ambiguousRef r then err env (ambiguousRefMessage n) else
      -- bound to the declaration lookup found (MODEL.md 14)
      match env.bound r with
      | some v =>
        if v.isType then err env s!"'{n}' names a type" else
        -- a static member or an enumerator of a base class, designated in the class in whose
        -- scope it was found ([class.access.base]/5)
        if (match v.via with
            | some (d, decl) => v.memberOf.isNone &&
                !env.memberOkIn (Env.homesOf r.homes (r.decls.find? fun i => (env.entity i).isSome) decl v.access) d none
            | none => false) then
          err env s!"'{n}' is a private or protected member" else
        match v.memberOf with
        | some cls =>
          -- [expr.prim.id.general]/2: a non-static member of a class C named where the current
          -- class is C or a class derived from it is transformed into the member access (*this).n
          if (env.this?.any fun (x, _) => env.reaches x cls) then
            if v.method then err env s!"the member function '{n}' is not called"     -- [expr.ref]/8
            else elabExpr fuel env (.member (.unary "*" .this) n false)
          -- /4: otherwise only a data member in an unevaluated operand, where only its type counts
          else if v.method || !env.unevaluated then err env s!"the non-static member '{n}' is named without an object"
          else match v.ty with
            | .ref c t _ => pure { e := .intLit .int 0, ty := t, cat := .lvalue, const := c }
            | t => pure { e := .intLit .int 0, ty := t, cat := .lvalue, const := v.const, bit := v.bit }
        | none =>
        -- [basic.def.odr]/10: a variable of an enclosing function is not odr-usable in a member
        -- function of a local class
        if !v.global && v.enumerator.isNone && v.level != env.level && !env.unevaluated then
          if env.consts.vals.any (fun x => some x.1 == v.var.map Obj.var) then
            err env s!"naming the constant '{n}' of an enclosing function is not in the reference yet"
          -- [dcl.fct.default]/9: a parameter appears in a default argument only unevaluated
          else if env.inDefaultArg then err env s!"the parameter '{n}' is named in a default argument"
          else err env s!"'{n}', a local variable of an enclosing function, is not odr-usable here"
        else
        match v.enumerator, v.ty with
        | some val, .enumT id =>
          .ok { e := .intLit (((env.enum? id).map (·.underlying)).getD .int) val, ty := v.ty, cat := .prvalue }
        | some val, .basic b => .ok { e := .intLit b val, ty := v.ty, cat := .prvalue }
        | _, _ =>
        match v.var with
        | none => err env s!"internal: '{n}' names no variable"
        | some id =>
        match v.anonOf with
        -- a member of an anonymous union variable ([class.union.anon]/1)
        | some (uid, j) => .ok { e := .member uid j (.var (.var id) v.global), ty := v.ty, cat := .lvalue, const := v.const, bit := v.bit }
        | none =>
        match v.ty with
        -- [expr.type]/1: the expression has the referenced type and designates the referent
        | .ref c t _ => .ok { e := refDesig t (.load (.ptr c t) (.var (.var id) v.global)), ty := t, cat := .lvalue, const := c }
        | _ => .ok { e := .var (.var id) v.global, ty := v.ty, cat := .lvalue, const := v.const }
      | none =>
        -- S92, [expr.prim.id.unqual]/3: a name of a function that is not a member, an lvalue of its function type; of an
        -- overload set of two or more, selected with no target, ill-formed ([over.over]/2, /5; a target resolves it first,
        -- `elabFor`)
        if env.foundFunction r then
          match env.fnsNamed r with
          | [sig] => env.fnDesignator sig n
          | [] => err env s!"'{n}' was not declared"
          | _ => err env (overloadNoTarget n)
        else err env s!"'{n}' was not declared"
    | .qual id m =>
      -- [expr.prim.id.qual]: an enumerator named through its enumeration
      match env.enum? id with
      | some i =>
        match i.enumerators.lookup m with
        | some val => .ok { e := .intLit i.underlying val, ty := .enumT id, cat := .prvalue }
        | none => err env s!"the enumeration has no enumerator '{m}'"
      | none => err env "the enumeration is not complete here"
    -- [expr.throw]/3: rethrow the currently handled exception
    | .throw none => .ok { e := .rethrow, ty := .basic .void, cat := .prvalue }
    | .throw (some a) => do
      -- S91, [expr.prim.id.unqual]/15: an operand that is an id-expression designating an implicitly movable entity,
      -- with no try-block's block scope between its declaration and the throw-expression, is move-eligible, an xvalue
      let r ← elabExpr fuel env a
      let r := if env.throwMovable a then moveEligible a r (env.namesRvalueRef a) else r
      -- [expr.throw]/2: the array-to-pointer conversion of the operand (the subset has no
      -- function-to-pointer conversion); the type of the exception object, without top-level
      -- cv-qualifiers, which `Ty` does not carry at the top
      -- S92: and the function-to-pointer conversion
      let r := match r.ty with
        | .array .. | .func .. => rvalue r
        | _ => r
      let ety := r.ty
      if (match ety with | .func .. => true | _ => false) then
        return ← err env "a throw-expression whose operand is a function is not in the reference yet"
      -- [except.throw]/3
      if !env.complete ety then return ← err env "the exception object would have an incomplete type ([except.throw]/3)"
      if env.abstract ety then return ← err env "the exception object would have an abstract class type ([except.throw]/3)"
      if (match ety with | .ptr _ (.func ..) => false | .ptr _ x => x != .basic .void && !env.complete x | _ => false : Bool) then
        return ← err env "the exception object would be a pointer to an incomplete type ([except.throw]/3)"
      -- [except.throw]/5: copy-initialization of the exception object's class from an lvalue of the
      -- class, const, in a context unrelated to it is well-formed; and its destructor is potentially
      -- invoked, [I] in the context of the throw-expression ([class.dtor]/14), where it is neither
      -- deleted nor inaccessible
      match ety with
      | .classT x =>
        let u : Env := { env with access := [], subobject := none }
        match copyFrom u x { e := .caught, ty := ety, cat := .lvalue, const := true } false with
        | .error e =>
          if isNotYet e then return ← .error e
          else return ← err env "the exception object's class cannot be copy-initialized from an lvalue of its type, const ([except.throw]/5)"
        | .ok _ => pure ()
        if (match env.dtorCheck ety with | .ok _ => false | .error _ => true) then
          return ← err env "the destructor of the exception object's class is deleted or not accessible here ([except.throw]/5)"
      | _ => pure ()
      -- /2: the exception object is copy-initialized from the operand
      -- [class.temporary]/6: a temporary a reference member of the exception object binds persists for the exception
      -- object's lifetime, which ends at its last point of potential destruction ([except.throw]/4): the exception
      -- object owns it (S45, `ownedExtends`; before, a stop; Clang and GCC destroy it before the handler, catalogue
      -- `exception-object-reference-member-temporary`)
      let init := ownedExtends env ety (← convertTo env ety r)
      pure { e := .throwE ety init, ty := .basic .void, cat := .prvalue }
    -- [expr.typeid]/6, /7: the type-id's type, a reference's referenced type, cv-unqualified
    | .typeidType ty => do
      let ti ← typeInfoClass env
      checkTy env ty
      let t := typeidTy ty
      -- /2: a class type, or a reference to one, is completely defined
      if (match t with | .classT _ => !env.complete t | _ => false) then
        err env "typeid of an incomplete class type ([expr.typeid]/2)"
      else pure { e := .typeInfo t, ty := .classT ti, cat := .lvalue, const := true }
    | .typeidExpr a => do
      let ti ← typeInfoClass env
      -- /5: an unevaluated operand, unless /4 finds it a glvalue of a polymorphic class type
      let ru ← elabExpr fuel { env with unevaluated := true } a
      let t := typeidTy ru.ty
      if (match t with | .classT _ => !env.complete t | _ => false) then
        return ← err env "typeid of an expression of an incomplete class type ([expr.typeid]/2)"
      match ru.ty with
      | .classT c =>
        if ru.cat != .prvalue && env.polymorphic c then do
          -- /4: the most derived object's type, the operand evaluated; /3: a possibly-parenthesized
          -- `*e`, its operand the pointer
          let r ← elabExpr fuel env a
          let (star, pe) := match a, r.e with
            | .unary "*" _, .deref p => (true, p)
            | _, e => (false, .addr e)
          return { e := .deref (.typeidDyn c star pe), ty := .classT ti, cat := .lvalue, const := true }
        -- /5: a prvalue is materialized, a temporary whose destructor is potentially invoked though its
        -- creation is unevaluated ([class.temporary]/1)
        else if ru.cat == .prvalue then env.dtorCheck ru.ty
      | _ => pure ()
      pure { e := .typeInfo t, ty := .classT ti, cat := .lvalue, const := true }
    | .comma a b => do
      let ra ← elabExpr fuel env a
      let rb ← elabExpr fuel env b
      -- [expr.comma]/1: the left expression is a discarded-value expression
      pure { rb with e := .comma (discard env.target ra) rb.e, zeroLit := false }
    | .unary "&" (.memberName id m false) => do
      -- [expr.unary.op]/3: `&C::m` is a pointer to member of the class of which m is a member, of
      -- the member's type; it asks for no complete class, so it is formed also in the definition of
      -- `C`, from the member's entity, bound at its point of declaration
      if !env.accessOk id then return ← err env "the class is incomplete here"
      let some mf ← env.memberLookup id m | err env (env.noMember id m)
      -- for a static member it is a pointer to the variable
      if mf.ent.any (·.global) then elabExpr fuel env (.unary "&" (.memberName id m true)) else
      -- S92: for a static member function, a pointer to the function ([expr.unary.op]/3)
      if let some x := env.staticFnDesig mf id m then do return addrOfFn (← x) else
      match mf.ent.bind (·.field) with
      | none =>
        if mf.ent.any (·.method) then err env "a pointer to member function is not in the reference yet"
        else err env s!"no member named '{m}'"
      -- a member of an anonymous union member `k` is a direct member of the class
      -- ([class.mem.general]/3), its member `j`, with the access of that member's
      -- member-declaration ([class.union.anon]/1): the value selects the path `[k, j]`
      | some (k, j) =>
        let some v := mf.ent | err env "internal: the member"
        -- [class.access.base]/5; [class.protected]/1: for a protected member the
        -- nested-name-specifier designates a class through which access is granted
        if !env.memberOkIn mf.homes id (some id) then err env s!"'{m}' is a private or protected member"
        else if v.bit.isSome then err env "a pointer to a bit-field member"   -- [expr.unary.op]/3
        else match v.ty with
          | .ref .. => err env "a pointer to a member of reference type"           -- [dcl.mptr]/4
          | t =>
            let c := match t with | .array .. => false | _ => v.const
            pure { e := .memPtr (some { cls := mf.decl, member := k :: j.toList }), ty := .memPtr mf.decl c t, cat := .prvalue }
    | .memberName id m _ => do
      -- [class.qual]/1: lookup in the class the nested-name-specifier nominates, from the point where
      -- the name appears ([basic.lookup.qual.general]/3): in a class not complete there, a search
      -- among the members declared before it ([class.member.lookup]/3)
      let some mf ← env.memberLookup id m
        | err env (if (env.cls? id).isSome then s!"no member named '{m}'"
                   else if env.beingDefined id then s!"no member named '{m}' is declared before this point"
                   else "the class is incomplete here")
      match ← staticMember env mf id m with
      | some r => pure r
      | none =>
      -- S92: static member functions not called: an lvalue of the one function's type (`Env.staticFnDesig`)
      let cands := env.candidates mf.decl (mf.found.decls.map (·.val)) (homesNat mf.found.homes)
      if mf.ent.any (·.method) && (cands.any fun cs => !cs.isEmpty && cs.all (·.m.static)) then
        if let some x := env.staticFnDesig mf id m then return ← x
      -- [expr.prim.id.general]/2: in a member function of X, with C X or a base class of X,
      -- `C::m` is (*this).C::m
      if (env.this?.any fun (x, _) => env.reaches x id) then
        if mf.ent.any (·.method) then err env s!"the member function '{m}' is not called"   -- [expr.ref]/8
        else elabExpr fuel env (.memberQ (.unary "*" .this) id m false)
      -- [expr.prim.id.general]/4: a non-static data member is named without an object only
      -- to form a pointer to member or in an unevaluated operand, where only its type counts
      else if !env.unevaluated then err env s!"the non-static member '{m}' is named without an object"
      else
        -- its type, qualification and width, from its entity, bound at its point of declaration,
        -- whether the class is complete or not, a member of an anonymous union member included
        -- ([class.union.anon]/1)
        match mf.ent.bind fun v => if v.field.isSome then some (v.ty, v.const, v.bit) else none with
        | some (ty, c, w) =>
          match ty with
          | .ref c t _ => pure { e := .intLit .int 0, ty := t, cat := .lvalue, const := c }
          | t => pure { e := .intLit .int 0, ty := t, cat := .lvalue, const := c, bit := w }
        | none => err env s!"no member named '{m}'"
    | .unary op a => do
      let r ← elabExpr fuel env a
      match op with
      -- [expr.unary.op]/7: the operand of unary + may be a prvalue of pointer type, after the array-to-pointer
      -- conversion, and the result is its value (S53: before, called ill-formed)
      | "+" | "-" =>
        if let (true, .ptr ..) := (op == "+", (rvalue r).ty) then return rvalue r
        -- [expr.unary.op]/7, /8: integral promotion of an integral or enumeration operand
        let (v, b) ← asArith env r
        if b.isFloating then pure (prInt b (if op == "-" then .fneg b v else v))
        else
          let p := promote t b
          let v := toInt p b v
          pure (prInt p (if op == "-" then .neg p v else v))
      | "~" =>
        let (v, b) ← asInt env r
        let p := promote t b
        pure (prInt p (.bitNot p (toInt p b v)))
      | "!" => do
        let c ← toBool env r
        pure (prInt .bool (.logNot c))
      | "*" =>
        let r := rvalue r
        match r.ty with
        -- S92, [expr.unary.op]/1: through a pointer to function, an lvalue referring to the function, in the tree as the
        -- pointer (MODEL.md 9.1's S92 [D]); the machine calls what the pointer points to
        | .ptr _ pt@(.func ..) => pure { e := r.e, ty := pt, cat := .lvalue }
        | .ptr c pt =>
          if pt == .basic .void then err env "cannot dereference a pointer to void"
          else pure { e := .deref r.e, ty := pt, cat := .lvalue, const := c }
        | _ => err env "indirection requires a pointer"
      | "&" =>
        -- S92, [expr.unary.op]/3: of a function lvalue, a pointer to the function
        if (match r.ty with | .func .. => r.cat == Cat.lvalue | _ => false) then pure (addrOfFn r)
        else if r.cat == .xvalue then err env "cannot take the address of an xvalue ([expr.unary.op]/3: the operand of '&' shall be an lvalue)"
        else if r.cat != .lvalue then err env "cannot take the address of a prvalue"
        else if r.bit.isSome then err env "the address of a bit-field"     -- [expr.unary.op]/3, [class.bit]/3
        else pure { e := .addr r.e, ty := .ptr r.const r.ty, cat := .prvalue }
      | "++" | "--" => do
        modifiable env r
        let one : R := prInt .int (.intLit .int 1)
        -- the old value of a bit-field is a converted bit-field ([expr.pre.incr]/1, [expr.assign]/6)
        let oldR : R := { e := .old, ty := r.ty, cat := .prvalue, bit := r.bit }
        if r.ty == .basic .bool then err env "bool cannot be incremented or decremented"   -- [expr.pre.incr]/1
        else
          let nv ← binaryOp env (if op == "++" then "+" else "-") oldR one
          let nv ← convertTo env r.ty nv
          -- the result is a bit-field if the operand is one
          pure { e := .compound r.ty r.e (.intLit .int 1) nv, ty := r.ty, cat := .lvalue, const := r.const, bit := r.bit }
      | _ => err env s!"operator '{op}' is not in the reference yet"
    | .postfix op a => do
      let r ← elabExpr fuel env a
      modifiable env r
      if r.ty == .basic .bool then err env "bool cannot be incremented or decremented"     -- [expr.post.incr]/1
      else
        let one : R := prInt .int (.intLit .int 1)
        -- [expr.post.incr]/1: modified as by prefix ++; the result is a prvalue, not a bit-field
        let oldR : R := { e := .old, ty := r.ty, cat := .prvalue, bit := r.bit }
        let nv ← binaryOp env (if op == "++" then "+" else "-") oldR one
        let nv ← convertTo env r.ty nv
        pure { e := .postIncr r.ty r.e nv, ty := r.ty, cat := .prvalue }
    | .binary op a b =>
      if op == ".*" || op == "->*" then do
        let ra ← elabExpr fuel env a
        let rb := rvalue (← elabExpr fuel env b)
        -- [expr.mptr.oper]/3: E1->*E2 is (*(E1)).*E2
        let obj ← (if op == "->*" then
            let p := rvalue ra
            match p.ty with
            | .ptr c pt => pure { e := .deref p.e, ty := pt, cat := .lvalue, const := c }
            | _ => err env "the left operand of '->*' is not a pointer"
          else pure ra : Except Err R)
        match obj.ty, rb.ty with
        | .classT x, .memPtr y mc mt =>
          -- [expr.mptr.oper]/2, /3: the object is of class y or of a class of which y is an
          -- unambiguous and accessible base class
          match (if (env.cls? x).isNone then none else if env.reaches x y then some () else none) with
          | none => if (env.cls? x).isNone then err env "the class is incomplete here"
                    else err env "the pointer to member is of another class"
          | some _ =>
          let some k := env.path? x y | err env "the class of the pointer to member is an ambiguous base class"
          if !env.baseOk y x then err env "the class of the pointer to member is an inaccessible base class"
          else
            -- [expr.mptr.oper]/2, /6: the object expression is a glvalue, a prvalue being
            -- materialized; the result is an lvalue if it is one and an xvalue otherwise
            let (oe, cat) := match obj.cat with
              | .prvalue => (tempOf obj.const obj.ty obj.e, Cat.xvalue)
              | c => (obj.e, c)
            let oe := env.toBase x k oe
            -- [expr.mptr.oper]/5: the qualifications combine as for E1.E2
            let c := obj.const || mc
            match mt with
            | .array .. => pure { e := .memAccess y oe rb.e, ty := if c then constArray mt else mt, cat := cat }
            | _ => pure { e := .memAccess y oe rb.e, ty := mt, cat := cat, const := c }
        | _, _ => err env s!"invalid operands to '{op}'"
      else do
      let ra ← elabExpr fuel env a
      let rb ← elabExpr fuel env b
      if op == "&&" || op == "||" then
        let ca ← toBool env ra
        let cb ← toBool env rb
        pure (prInt .bool (if op == "&&" then .logAnd ca cb else .logOr ca cb))
      else if op == "<=>" then err env "'<=>' is not in the reference yet"
      -- [expr.eq]/1, /2, [expr.rel]/1, /2 (S54): the array-to-pointer conversion is performed on an operand only if the
      -- other is a pointer (or, for equality, a null pointer constant), so two operands of array type stay arrays, which
      -- are not scalar (before S54 both were converted, a bug: `"foo" == "foo"`, `a == b` accepted)
      else if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") &&
          (match ra.ty, rb.ty with | .array .., .array .. => true | _, _ => false) then
        err env (if op == "==" || op == "!=" then "two operands of array type to an equality operator are not converted to pointers, and arrays are not scalar ([expr.eq]/1, /2)"
          else "two operands of array type to a relational operator are not converted to pointers, and arrays are not scalar ([expr.rel]/1, /2)")
      -- [over.match.oper]/3: `x == y` and `x != y` have the member candidates `operator==` of either
      -- operand's class, reversed or rewritten (/3.4); only the implementation's `type_info` declares one
      -- (component 12)
      else if (op == "==" || op == "!=") && (env.hasOperatorEq ra.ty || env.hasOperatorEq rb.ty) then
        eqOperator env op ra rb
      else binaryOp env op ra rb
    | .assign op a b => do
      let l ← elabExpr fuel env a
      match l.ty with
      | .classT id =>
        -- [over.match.oper]/2, [over.assign]: for an operand of class type `x = y` is
        -- `x.operator=(y)`, and there is no compound assignment operator in the subset
        if op != "=" then return ← err env s!"invalid operands to '{op}'"
        -- [over.match.oper]/3: in the definition of the class, a class currently being defined, the
        -- member candidates are those a search in its scope finds; assignment operators have no
        -- records before the closing brace (MODEL.md 14, [I])
        if env.beingDefined id then
          return ← err env "an assignment to an object of a class in its definition is not in the reference yet"
        let some ci := env.cls? id | return ← err env "the class is incomplete here"
        let arg : Arg ← match b with
          | .braced cs =>
            -- [expr.assign]/8: the list initializes the parameter of the operator function, its
            -- sequence a list-initialization sequence ([over.ics.list])
            pure { ics := fun pt rv => icsList fuel env pt cs rv
                   conv := fun pt rv => elabArg fuel env (match pt with | .ref c t k => .ref (c || rv) t k | t => t) (.braced cs) }
          | _ => do pure (Arg.ofR env (← elabExpr fuel env b))
        match ← selectAssign env ci l arg with
        | .ok (_, r) => pure r
        | .error e => err env e
      | _ =>
      modifiable env l
      match b with
      | .braced cs =>
        -- [expr.assign]/8: `x = {v}` is `x = t` with `T t = {v}` for a scalar; for a class the
        -- list initializes the parameter of the copy assignment operator
        if op != "=" then err env "a braced-init-list after a compound assignment is not in the reference yet"
        else do
          let v ← listValue fuel env l.ty cs (env.dialect.assignListDirect && isScalarTy l.ty)
          pure { e := .assign l.ty (activateL env l.e) v, ty := l.ty, cat := .lvalue, const := l.const, bit := l.bit }
      | _ =>
      -- S92: the left side is the target of a right operand designating an overload set ([over.over]/1)
      let r ← if op == "=" then elabFor fuel env l.ty b else elabExpr fuel env b
      if op == "=" then
        let v ← convertTo env l.ty r
        -- [expr.assign]/1: the result is a bit-field if the left operand is one
        pure { e := .assign l.ty (activateL env l.e) v, ty := l.ty, cat := .lvalue, const := l.const, bit := l.bit }
      else
        -- [expr.assign]/6: E1 op= E2 is E1 = E1 op E2, with E1 evaluated once
        let oldR : R := { e := .old, ty := l.ty, cat := .prvalue, bit := l.bit }
        let rr := rvalue r
        let rhsR : R := { e := .rhs, ty := rr.ty, cat := .prvalue }
        let nv ← binaryOp env (op.dropEnd 1).toString oldR rhsR
        let nv ← convertTo env l.ty nv
        pure { e := .compound l.ty l.e rr.e nv, ty := l.ty, cat := .lvalue, const := l.const, bit := l.bit }
    | .cond c a b => do
      let cc ← toBool env (← elabExpr fuel env c)
      let ra ← elabExpr fuel env a
      let rb ← elabExpr fuel env b
      -- [expr.cond]/2: an operand of type void: the other is a throw-expression (possibly
      -- parenthesized; the parser keeps no parentheses), and the result has the type and value
      -- category of the other, and is a bit-field if it is one; or both have type void, which gives
      -- a prvalue of type void, both throw-expressions included (its note)
      let isThrow (x : Expr) : Bool := match x with | .throw _ => true | _ => false
      if ra.ty == .basic .void || rb.ty == .basic .void then
        match isThrow a, isThrow b with
        | true, true => return { e := .cond false cc ra.e rb.e, ty := .basic .void, cat := .prvalue }
        -- S92: a function lvalue is the pointer in the tree, evaluated as a prvalue
        | true, false => return { rb with e := .cond (rb.cat != .prvalue && !isFnTy rb.ty) cc ra.e rb.e, zeroLit := false }
        | false, true => return { ra with e := .cond (ra.cat != .prvalue && !isFnTy ra.ty) cc ra.e rb.e, zeroLit := false }
        | false, false =>
          -- [I] two operands of type void neither of which is a throw-expression (MODEL.md 14)
          if ra.ty == .basic .void && rb.ty == .basic .void then
            return ← err env "a conditional expression of type void is not in the reference yet"
          else return ← err env "one operand of '?:' has type void"
      -- [expr.cond]/4: operands of different types, one of class type, are converted to each
      -- other's type where exactly one implicit conversion sequence can be formed
      let isClass (r : R) : Bool := match r.ty with | .classT _ => true | _ => false
      let (ra, rb) ← if (isClass ra || isClass rb) && (ra.ty != rb.ty || ra.const != rb.const) then do
          match ← condConv env ra rb, ← condConv env rb ra with
          | some _, some _ => err env "each operand of '?:' converts to the type of the other"
          | some (true, _), none | none, some (true, _) =>
            err env "the conversion of an operand of '?:' is ambiguous"   -- [over.best.ics.general]/12
          | some (_, c), none => do pure (← c, rb)
          | none, some (_, c) => do pure (ra, ← c)
          | none, none => pure (ra, rb)
        else pure (ra, rb)
      -- [expr.cond]/5: xvalues of the same class type give an xvalue
      if ra.cat == .xvalue && rb.cat == .xvalue && isClass ra && ra.ty == rb.ty && ra.const == rb.const then
        return { e := .cond true cc ra.e rb.e, ty := ra.ty, cat := .xvalue, const := ra.const }
      -- [expr.cond]/5: lvalues of the same type give an lvalue, and xvalues of the same non-class type an
      -- xvalue ("glvalues of the same value category and the same type", before S43 a prvalue, a bug); /4.1,
      -- /4.2: when only one is const, only the other converts to a reference to it (an rvalue reference for an
      -- xvalue, bound directly)
      -- S92, [expr.cond]/5: two function lvalues of one function type give a function lvalue of it, in the tree as the pointer
      -- the operand evaluated gives (MODEL.md 9.1's S92 [D])
      if (match ra.ty with | .func .. => ra.cat == Cat.lvalue && rb.cat == Cat.lvalue && ra.ty == rb.ty | _ => false) then
        pure { e := .cond false cc ra.e rb.e, ty := ra.ty, cat := .lvalue }
      else if condGlvalue (isClass ra) ra rb then
        -- [expr.cond]/5: the result is a bit-field if an operand is one. [I] For the promotion
        -- of the value read from it ([conv.prom]/5) its width is the larger, an operand that is
        -- not a bit-field counting with the width of its type
        let full (r : R) : Nat := match r.ty with
          | .basic b => b.bits t
          | .enumT id => ((env.enum? id).map (·.underlying.bits t)).getD 0
          | _ => 0
        let bit := if ra.bit.isNone && rb.bit.isNone then none
          else some (max (ra.bit.getD (full ra)) (rb.bit.getD (full rb)))
        pure { e := .cond true cc ra.e rb.e, ty := ra.ty, cat := ra.cat, const := ra.const || rb.const, bit := bit }
      else
        let pa := rvalue ra
        let pb := rvalue rb
        -- [expr.cond]/6: a prvalue; operands of different types, one of class type, would need
        -- overload resolution among built-in candidates, of which none takes a class ([over.built]);
        -- /7: operands of the same class type give a prvalue of that type
        match pa.ty, pb.ty with
        | .classT x, .classT y =>
          if x == y && ra.const == rb.const then do
            -- the result object is copy-initialized from the operand evaluated, a glvalue by the
            -- constructor overload resolution selects ([dcl.init.general]/16.6)
            let ea ← copyFrom env x ra false
            let eb ← copyFrom env x rb false
            return { e := .cond false cc ea eb, ty := pa.ty, cat := .prvalue, const := ra.const }
          else return ← err env "incompatible operands to '?:'"
        | .classT _, _ | _, .classT _ => return ← err env "incompatible operands to '?:'"
        | _, _ => pure ()
        -- operands of the same enumeration type give that type; otherwise the usual
        -- arithmetic conversions, which reject two different enumerations ([expr.cond]/7)
        match pa.ty, pb.ty with
        | .enumT x, .enumT y =>
          if x == y then return { e := .cond false cc pa.e pb.e, ty := pa.ty, cat := .prvalue }
          else if !mixedEnums env x y then return ← err env "operands of different enumeration types to '?:'"
        | _, _ => pure ()
        if enumAndFloat env pa.ty pb.ty then
          return ← err env "operands of enumeration and floating-point type to '?:'"
        -- [expr.cond]/7.1: operands of the same arithmetic type give a prvalue of that type, copy-initialized from
        -- the operand selected (S72; before, /7.2's usual arithmetic conversions promoted two operands of a type
        -- that promotes: `b ? c : (unsigned char)1` was an int)
        match pa.ty, pb.ty with
        | .basic x, .basic y =>
          if x == y && x.isArith then return { e := .cond false cc pa.e pb.e, ty := pa.ty, cat := .prvalue }
        | _, _ => pure ()
        let pa := promoteEnum env (bitPromote env pa)
        let pb := promoteEnum env (bitPromote env pb)
        match pa.ty, pb.ty with
        | .basic x, .basic y =>
          if x.isArith && y.isArith then
            -- [expr.cond]/7: the usual arithmetic conversions
            let ct := usualArithAll t x y
            pure (prInt ct (.cond false cc (toArith ct x pa.e) (toArith ct y pb.e)))
          else if x == .nullptrT && y == .nullptrT then
            pure { e := .cond false cc pa.e pb.e, ty := pa.ty, cat := .prvalue }
          else err env "incompatible operands to '?:'"
        | .ptr c1 t1, .ptr c2 t2 =>
          if t1 == t2 then pure { e := .cond false cc pa.e pb.e, ty := .ptr (c1 || c2) t1, cat := .prvalue }
          -- [expr.cond]/7.3, [expr.type]/4: the composite pointer type of pointers to a class and
          -- to a class derived from it points to the base class
          else match env.baseSteps t1 t2, env.baseSteps t2 t1, t1, t2 with
            | some _, _, .classT d, .classT b => do
              let n ← env.basePath d b
              if env.baseOk b d then pure { e := .cond false cc (.upcast d n pa.e) pb.e, ty := .ptr (c1 || c2) t2, cat := .prvalue }
              else err env "the base class is inaccessible here"
            | _, some _, .classT b, .classT d => do
              let n ← env.basePath d b
              if env.baseOk b d then pure { e := .cond false cc pa.e (.upcast d n pb.e), ty := .ptr (c1 || c2) t1, cat := .prvalue }
              else err env "the base class is inaccessible here"
            | _, _, _, _ =>
              -- [expr.type]/4.6: similar pointer types have a composite pointer type, cv-combined
              if Overload.similar t1 t2 then
                err env "the composite pointer type of similar pointer types is not in the reference yet"
              else err env "incompatible operands to '?:'"
        | .memPtr c1 q1 t1, .memPtr c2 q2 t2 =>
          if pa.ty == pb.ty then pure { e := .cond false cc pa.e pb.e, ty := pa.ty, cat := .prvalue }
          else if t1 != t2 then
            if Overload.similar t1 t2 then
              err env "the composite pointer type of similar pointer to member types is not in the reference yet"
            else err env "incompatible operands to '?:'"
          -- [expr.cond]/7.4, [expr.type]/3: the composite pointer type of pointers to members of a class
          -- and of a class derived from it is the derived class's ([conv.mem]/2), qualification-combined
          -- ([conv.qual]/3)
          else if c1 == c2 then pure { e := .cond false cc pa.e pb.e, ty := .memPtr c1 (q1 || q2) t1, cat := .prvalue }
          else if env.view.derived c2 c1 then do
            let va ← env.memPtrToDerived c2 c1 pa.e
            pure { e := .cond false cc va pb.e, ty := .memPtr c2 (q1 || q2) t1, cat := .prvalue }
          else if env.view.derived c1 c2 then do
            let vb ← env.memPtrToDerived c1 c2 pb.e
            pure { e := .cond false cc pa.e vb, ty := .memPtr c1 (q1 || q2) t1, cat := .prvalue }
          else err env "incompatible operands to '?:'"
        | .memPtr .., _ => do
          let vb ← convertTo env pa.ty rb
          pure { e := .cond false cc pa.e vb, ty := pa.ty, cat := .prvalue }
        | _, .memPtr .. => do
          let va ← convertTo env pb.ty ra
          pure { e := .cond false cc va pb.e, ty := pb.ty, cat := .prvalue }
        | .ptr _ _, _ => do
          let vb ← convertTo env pa.ty rb
          pure { e := .cond false cc pa.e vb, ty := pa.ty, cat := .prvalue }
        | _, .ptr _ _ => do
          let va ← convertTo env pb.ty ra
          pure { e := .cond false cc va pb.e, ty := pb.ty, cat := .prvalue }
        | _, _ => err env "incompatible operands to '?:'"
    | .index a i => do
      -- [expr.sub]/2: E1[E2] is *((E1)+(E2))
      let ra ← elabExpr fuel env a
      let ri ← elabExpr fuel env i
      let sum ← binaryOp env "+" ra ri
      let intFirst := !(rvalue ra).ty.isPtr
      -- [expr.sub]/2: an xvalue array operand gives an xvalue
      let isArr (r : R) : Bool := match r.ty with | .array .. => r.cat == .xvalue | _ => false
      let cat := if isArr ra || isArr ri then Cat.xvalue else .lvalue
      match sum.ty, sum.e with
      | .ptr c pt, .ptrAdd et false p i _ =>
        pure { e := .deref (.index et intFirst p i), ty := pt, cat := cat, const := c }
      | _, _ => err env "subscript requires a pointer or array and an integer"
    -- S61: a call whose postfix-expression is a destructor name ([expr.call]/4, [expr.prim.id.dtor]); a destructor has no
    -- parameters ([class.dtor]/1), the pseudo-destructor is a "function of () returning void" ([expr.ref]/4)
    | .call (.dtorName a arrow q n found mq) args => do
      if !args.isEmpty then return ← err env s!"the destructor or pseudo-destructor '~{n}' is called with arguments ([class.dtor]/1, [expr.ref]/4)"
      let r ← elabExpr fuel env a
      -- [expr.ref]/2: E1->E2 is (*(E1)).E2
      let obj ← (if arrow then
          let p := rvalue r
          match p.ty with
          | .ptr c pt => pure { e := .deref p.e, ty := pt, cat := .lvalue, const := c }
          | _ => err env "the operand of '->' is not a pointer"
        else pure r : Except Err R)
      env.dtorCallOf obj q n found mq
    | .dtorName _ _ _ n _ _ =>
      err env s!"the destructor name or pseudo-destructor '~{n}' is not the postfix-expression of a function call ([expr.prim.id.dtor]/2, [expr.ref]/4, /8.3)"
    -- S67: a function call whose postfix-expression is the operator-function-id of a global allocation or deallocation
    -- function ([over.call.func]/1, /3: an ordinary call of the functions the name's lookup finds, the global scope's:
    -- <new>'s declarations before the point, or the implicit declarations of [basic.stc.dynamic.general]/2)
    | .call (.allocFn n point) args => do
      if args.any (fun a => match a with | .braced _ => true | _ => false) then
        return ← err env s!"a braced-init-list as an argument of a call of '{n}' is not in the reference yet"
      let rs ← args.mapM (elabExpr fuel env)
      let found := env.globalFns point n
      let cands : List (List Ty × Option Lookup.FunId) :=
        if found.isEmpty then (implicitAllocParams n).map (·, none) else found.map fun sig => (sig.params, some sig.fn)
      let (ps, fn) ← env.selectAllocFn n cands rs
      let isNew := n == "operator new" || n == "operator new[]"
      let isArr := n == "operator new[]" || n == "operator delete[]"
      -- S70: the non-allocating forms ([new.delete.placement]/2, /5) are `.allocCall` too, <new>'s constexpr definitions,
      -- performed by the machine: their invocation "implicitly creates objects in the returned region of storage"
      -- ([intro.object]/16), chosen at the first operation whose definedness depends on them (MODEL.md 9.1's S70 [D]); before
      -- S70 a stop
      -- [expr.call]/7: each argument copy-initializes its parameter
      let es ← (ps.zip args).mapM fun (pt, a) => elabArg fuel env pt a
      -- `operator delete(void*, void*)` and `operator delete[](void*, void*)`: <new>'s definitions, which do nothing
      -- ([new.delete.placement]/7, /10), called as any function
      if !isNew && ps == [.ptr false (.basic .void), .ptr false (.basic .void)] then
        match fn with
        | some f => return { e := .call f es .unset, ty := .basic .void, cat := .prvalue }
        | none => return ← err env "internal: a non-allocating deallocation function without a declaration"
      -- the replaceable ones ([new.delete.single], [new.delete.array]), performed by the machine (DESIGN.md component 7)
      pure { e := .allocCall isNew isArr ps fn es .unset, ty := if isNew then .ptr false (.basic .void) else .basic .void,
             cat := .prvalue }
    | .allocFn n _ =>
      err env s!"a use of '{n}' other than as the postfix-expression of a function call (its address, a reference to it) is not in the reference yet"
    -- S62: a new-expression ([expr.new])
    | .newE _ place c ty init paren point => do
      checkTy env ty
      -- [expr.new]/1: the allocated type
      if let some m := env.allocatedTypeError ty then return ← err env m
      -- /20: the argument list of the allocation function's call: the amount of space requested, of type std::size_t (/17:
      -- for an object that is not an array, its size), then the initializer-clauses of the new-placement
      let args := place.getD []
      if args.any (fun a => match a with | .braced _ => true | _ => false) then
        return ← err env "a braced-init-list in the new-placement of a new-expression is not in the reference yet"
      let rs ← args.mapM (elabExpr fuel env)
      let size : R := prInt .ulong (.intLit .ulong (env.sizeOfTy ty))
      -- S78: /20: "If the type of the allocated object has new-extended alignment, the next argument is the type's alignment,
      -- and has type std::align_val_t" ([basic.align]/3; `alignArg`), synthesized (`alignArgLit`)
      let tyAlign := env.alignOfTy ty
      let ext := newExtended tyAlign
      -- /13: the allocation function's name searched for in the global scope (the search in the class's scope finds
      -- nothing: no class of the subset declares one, MODEL.md 14); with none declared there, only the implicit declarations
      -- of [basic.stc.dynamic.general]/2, `operator new(std::size_t)` and `operator new(std::size_t, std::align_val_t)`,
      -- which the implementation's <new> redeclares: no placement argument converts to std::align_val_t (a scoped
      -- enumeration, [conv.integral]/1) when nothing declares it before the point
      -- S63: a new-expression that is not a placement new-expression, whose allocation function is `operator new(std::size_t)`
      -- (the implicit declaration `none`, or <new>'s redeclaration of it), creating one object with dynamic storage duration
      -- (/10); /24's initialization as a placement new-expression's; /26: a non-array new-expression potentially invokes no
      -- destructor; /27, /29: the deallocation function of the exception path is the one [expr.delete]/9 selects; S78: or, for
      -- a type with new-extended alignment, `operator new(std::size_t, std::align_val_t)` with the synthesized alignment
      -- argument (the implicit declaration `none` without <new>: its note makes the new-expression well-formed although no
      -- declaration of std::align_val_t precedes it, MODEL.md 3's S78 [D])
      let newObj (fn : Option Lookup.FunId) (al : Option TExpr) : Except Err R := do
        let (zero, inits) ← newInits fuel env ty c init paren
        pure { e := .newObj ty c zero (declSteps inits) fn (env.usualDealloc point ty) al none .unset, ty := .ptr c ty, cat := .prvalue }
      let cands := env.globalFns point "operator new"
      if cands.isEmpty then
        if rs.isEmpty then return ← newObj none (if ext then some (alignArgLit tyAlign) else none)
        else return ← err env "no allocation function is viable for the placement new-expression ([expr.new]/20, [over.match.viable]): the global allocation functions implicitly declared in every translation unit, operator new(std::size_t) and operator new(std::size_t, std::align_val_t) ([basic.stc.dynamic.general]/2), take no such placement arguments, and no other is declared before it (the non-allocating form operator new(std::size_t, void*) is declared by <new>, [new.syn])"
      -- /20: overload resolution ([over.match.viable], [over.match.best.general]; `Env.selectAllocNew`: S78's two argument lists)
      let (sig, synth) ← env.selectAllocNew cands size (alignArgR cands tyAlign) ext rs
      if rs.isEmpty && !synth && sig.params == [.basic .ulong] then return ← newObj (some sig.fn) none
      -- S65: <new>'s other replaceable forms, with the alignment argument, the `const std::nothrow_t&` argument or both
      -- ([new.delete.single]/1, /5): an allocating form creating one object with dynamic storage duration as `operator
      -- new(std::size_t)`'s, its arguments copy-initialized to their parameters ([expr.call]/7), indeterminately sequenced
      -- (/8; the sequencing step); /29, /30: a nothrow form's matching deallocation function is the placement one whose
      -- parameters after the first are its; `operator new(std::size_t, std::align_val_t)`, the "corresponding non-placement
      -- function" of [new.delete.single]/6, gets [expr.delete]/9's (the normal deallocation function lookup, /29; MODEL.md 14's
      -- S65 [I], docs/UNCLEAR.md, CWG2592); S78: the alignment argument the synthesized one where /20's list has it (`synth`),
      -- the placement arguments then after it
      if let some (hasAl, hasNt) := replaceableForm sig.params then
        let ps := if synth then sig.params.drop 2 else sig.params.drop 1
        let es ← (ps.zip args).mapM fun (pt, a) => elabArg fuel env pt a
        let al := if synth then some (alignArgLit tyAlign) else if hasAl then es.head? else none
        let nt := if hasNt then es.getLast? else none
        let (zero, inits) ← newInits fuel env ty c init paren
        let dealloc : Dealloc :=
          if hasNt then { fn := env.placementDealloc point "operator delete" sig.params } else env.usualDealloc point ty
        return { e := .newObj ty c zero (declSteps inits) (some sig.fn) dealloc al nt .unset, ty := .ptr c ty, cat := .prvalue }
      if sig.params != placementParams || synth then
        let ps := ", ".intercalate (sig.params.map allocParamName)
        return ← err env s!"a new-expression whose selected allocation function is operator new({ps}), an allocating form ([new.delete.single]) creating an object with dynamic storage duration, is not in the reference yet"
      -- the placement argument, copy-initialized to the parameter of type void* ([expr.call]/7)
      let pe ← (match args with
        | [a] => elabArg fuel env (.ptr false (.basic .void)) a
        | _ => err env "internal: the placement argument" : Except Err TExpr)
      -- /24: the initialization of the object created
      let (zero, inits) ← newInits fuel env ty c init paren
      -- /28 to /30: the deallocation function for a placement allocation function, searched for as the allocation function
      -- is: the one candidate whose parameter-type-list after its first parameter is the allocation function's, operator
      -- delete(void*, void*) of <new> ([new.delete.placement]/8), which is not deleted, accessible and no usual
      -- deallocation function ([basic.stc.dynamic.deallocation]/5)
      let dealloc := env.placementDealloc point "operator delete" sig.params
      -- /11: a prvalue of type pointer to the allocated type
      pure { e := .placementNew ty c pe zero (declSteps inits) sig.fn dealloc, ty := .ptr c ty, cat := .prvalue }
    -- S64: an array new-expression ([expr.new]/11)
    | .newArr _ place c t bound typeIdForm init paren point => do
      checkTy env t
      -- [expr.new]/1: the allocated type "array of N T" a complete object type, not an array of an abstract class type
      if let some m := env.allocatedTypeError t then return ← err env m
      if env.unevaluated then
        return ← err env "an array new-expression in an unevaluated operand is not in the reference yet"
      -- S78: /20 for elements with new-extended alignment ([basic.align]/3), as for a single object: the alignment argument after
      -- the size in the first argument list (`Env.selectAllocNew`), synthesized (`alignArgLit`)
      let tyAlign := env.alignOfTy t
      let ext := newExtended tyAlign
      -- S65: a new-placement whose overload resolution selects one of <new>'s replaceable forms of `operator new[]` with an
      -- alignment parameter, a `const std::nothrow_t&` one or both ([new.delete.array]/1, /5; `replaceableForm`); S66: or the
      -- non-allocating form `operator new[](std::size_t, void*)` ([new.delete.placement]/5), its placement argument
      -- copy-initialized to the parameter of type `void*` ([expr.call]/7); every other one an array placement new-expression
      -- that stops
      let placed ← (match place with
        | none => pure none
        | some args => do
          let stopPlaced {α : Type} : Except Err α := err env "an array placement new-expression is not in the reference yet"
          if args.any (fun a => match a with | .braced _ => true | _ => false) then return ← stopPlaced
          let cands := env.globalFns point "operator new[]"
          if cands.isEmpty then return ← stopPlaced
          let rs ← args.mapM (elabExpr fuel env)
          let size : R := prInt .ulong (.intLit .ulong 0)
          match env.selectAllocNew cands size (alignArgR cands tyAlign) ext rs with
          | .error _ => stopPlaced
          | .ok (sig, synth) => match replaceableForm sig.params with
            | none =>
              if sig.params != placementParams || synth then stopPlaced
              else match args with
                | [a] => do pure (some (sig, none, none, false, some (← elabArg fuel env (.ptr false (.basic .void)) a)))
                | _ => stopPlaced
            | some (hasAl, hasNt) => do
              let ps := if synth then sig.params.drop 2 else sig.params.drop 1
              let es ← (ps.zip args).mapM fun (pt, a) => elabArg fuel env pt a
              let al := if synth then some (alignArgLit tyAlign) else if hasAl then es.head? else none
              pure (some (sig, al, (if hasNt then es.getLast? else none), hasNt, none))
        : Except Err (Option (FunSig × Option TExpr × Option TExpr × Bool × Option TExpr)))
      let ut := unqualElem t
      -- /26: "If the new-expression creates an array of objects of class type, the destructor is potentially invoked"
      -- ([class.dtor]/14: ill-formed if deleted or not accessible from the context of the invocation)
      match scalarOf t with
      | .classT id =>
        match env.cls? id with
        | some ci =>
          if ci.dtorDeleted then
            return ← err env "an array new-expression creating an array of objects of class type potentially invokes the destructor ([expr.new]/26), which is deleted ([class.dtor]/14, [dcl.fct.def.delete]/2)"
          if !env.specialOk id ci.dtorAccess then
            return ← err env "an array new-expression creating an array of objects of class type potentially invokes the destructor ([expr.new]/26), which is not accessible from the point where it appears ([class.dtor]/14, [class.access.base]/5)"
        | none => pure ()
      | _ => pure ()
      -- the number of elements the new-initializer provides initializers for (/7, /8's fourth bullet): the clauses'
      -- elements with brace elision ([dcl.init.aggr]/11, `countInit`), the units of a string-literal with its terminating
      -- '\0' ([dcl.init.string]/1)
      let provided ← (match init with
        | some (.list cs) =>
          if paren then
            if cs.isEmpty then pure 0
            else err env "a parenthesized aggregate initialization is not in the reference yet"
          else match cs with
            | [cl] => match strFor t cl with
              | some s => pure s.units.length
              | none => countElems fuel env t cs 0
            | _ => countElems fuel env t cs 0
        | some _ => err env "internal: a new-initializer"
        | none => pure 0 : Except Err Nat)
      let sizeLimit : Nat := 9223372036854775807
      let elemSize := env.sizeOfTy t
      -- the first bound: a constant `N`, or the expression evaluated at run time
      -- S65: the floating-point type of the bound, if it has one (`FloatArith.boundValue`)
      let boundFloat : Option Basic ← (match bound with
        | some be => do
          let r := rvalue (← elabExpr fuel env be)
          pure (match r.ty with
            | .basic b => if b.isFloating then some b else none
            | _ => none)
        | none => pure none : Except Err (Option Basic))
      let (constN, dyn) ← (match bound with
        | none =>
          -- /7: an array of unknown bound: the new-initializer not omitted, `n` its number of initial elements
          match init with
          | none => err env "the new-initializer of a new-expression whose type-id denotes an array of unknown bound shall not be omitted ([expr.new]/7)"
          -- S65: `()` supplies no initial element, so n is 0 (/7: "the number of initial elements supplied in the
          -- new-initializer", here zero; MODEL.md 9.1's S65 [I], docs/UNCLEAR.md): an array of no elements, which `()`
          -- value-initializes by initializing none ([dcl.init.general]/9.2)
          | some (.list []) => pure (some provided, none)
          | _ => pure (some provided, none)
        | some be => do
          let r ← elabExpr fuel env be
          let r := rvalue r
          -- /8: "it is implicitly converted to std::size_t": from an integral or unscoped enumeration type
          -- ([conv.integral]/1, [conv.prom]/3, /4); no implicit conversion sequence converts a scoped enumeration, a
          -- pointer, a pointer to member, std::nullptr_t, void or a class without conversion functions (the subset declares
          -- none) to std::size_t
          let notConv (what : String) : Except Err Unit :=
            err env s!"the expression of a noptr-new-declarator is implicitly converted to std::size_t ([expr.new]/8), and {what} does not implicitly convert to it"
          match r.ty with
          | .basic b =>
            -- S65: a floating-point type converts ([conv.fpint]/1), its value judged before the conversion
            -- (`FloatArith.boundValue`)
            if b.isFloating then pure ()
            else if !b.isInteger then notConv "an expression of that type"
            else pure ()
          | .enumT e =>
            if ((env.enums.find? (·.id == e)).map (·.isScoped)).getD false then notConv "an expression of a scoped enumeration type"
            else pure ()
          | .classT _ => notConv "an expression of class type, whose class declares no conversion function,"
          | _ => notConv "an expression of that type"
          -- /8: whether the expression is a potentially evaluated core constant expression: its invalid values make the
          -- program ill-formed, and /9's hypothetical element is not checked
          if typeIdForm then
            match constEval env.target env.layouts env.consts r.e with
            | some v => pure (some v.toNat, none)
            | none => err env "internal: the bound of an array type-id"
          else
          let fb : Option Basic := match r.ty with
            | .basic b => if b.isFloating then some b else none
            | _ => none
          match env.constValue r.e with
          | .ok (.int v0) =>
            -- S65: a floating-point value judged before its conversion (/8's first and third bullets, `FloatArith.boundValue`)
            let v? := match fb with
              | some b => FloatArith.boundValue (b.format env.target) v0.toNat
              | none => some v0
            match v? with
            | none => err env "an array new-expression whose bound is a floating-point constant without a truncated value (a NaN, [conv.fpint]/1) is not in the reference yet"
            | some v =>
            if v < 0 then
              err env "the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: less than zero before its conversion to std::size_t ([expr.new]/8)"
            else pure (some v.toNat, none)
          | .ok _ => err env "internal: the value of an array bound"
          | .error why =>
            if why.stops then err env s!"whether the bound of the array new-expression is a core constant expression is not in the reference yet: {why.message}"
            else pure (none, some r.e) : Except Err (Option Nat × Option TExpr))
      if let some n := constN then
        -- /8's third bullet: the size of the allocated object over the implementation-defined maximum ([implimits]; DESIGN.md
        -- component 1: 2^63 - 1 bytes, the largest object size whose pointer differences are representable)
        if n * elemSize > sizeLimit then
          return ← err env s!"the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: the size of the allocated object would exceed the implementation-defined maximum of {sizeLimit} bytes ([expr.new]/8, [implimits])"
        -- the fourth bullet: more initializers than elements
        if provided > n then
          if typeIdForm then return ← err env "too many initializers for the array ([dcl.init.aggr]/15)"
          return ← err env "the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: the new-initializer provides initializers for more array elements than there are ([expr.new]/8)"
        -- [dcl.array]/1: the bound of the type-id's array type greater than zero (the noptr-new-declarator's expression may be
        -- zero, /6's `new float[0]`)
        if typeIdForm then checkTy env (.array c t n)
      let cq := c || arrayConst t
      -- the initializations: the first `k` elements by the new-initializer (/24: direct-initialization), the others as /9's
      -- hypothetical element, which a constant bound needs only for the elements the new-initializer does not provide for
      let k := match constN with
        | some n => min provided n
        | none => provided
      let (zero, inits) ← (if k == 0 then pure (false, []) else newInits fuel env (.array cq t k) cq init paren)
      let needRest := match constN with
        | some n => n > k
        | none => true
      let (rz, rest) ← (if !needRest then pure (false, []) else newRestInits fuel env t cq init paren)
      -- /20: the allocation function, `operator new[]` searched for in the global scope (/13; the class-scope search finds
      -- nothing, MODEL.md 14) and selected by overload resolution with the argument list `(std::size_t)` (/21's `operator
      -- new[](sizeof(T) * 5 + x)`); with none declared, the implicit declarations of [basic.stc.dynamic.general]/2
      -- S78: for elements with new-extended alignment the argument list `(std::size_t, std::align_val_t)` first
      -- (`Env.selectAllocNew`), `operator new[](std::size_t, std::align_val_t)` with the synthesized alignment argument; without
      -- <new> its implicit declaration (`none`, MODEL.md 3's S78 [D])
      let cands := env.globalFns point "operator new[]"
      let (fn, synthAl) ← (if let some (sig, _) := placed then pure (some sig.fn, none) else if cands.isEmpty then
          pure (none, if ext then some (alignArgLit tyAlign) else none) else do
        let size : R := prInt .ulong (.intLit .ulong 0)
        let (sig, synth) ← env.selectAllocNew cands size (alignArgR cands tyAlign) ext []
        if sig.params == [.basic .ulong] && !synth then pure (some sig.fn, none)
        else if synth && replaceableForm sig.params == some (true, false) then pure (some sig.fn, some (alignArgLit tyAlign))
        else
          let ps := ", ".intercalate (sig.params.map allocParamName)
          err env s!"an array new-expression whose selected allocation function is operator new[]({ps}) is not in the reference yet"
        : Except Err (Option Lookup.FunId × Option TExpr))
      -- /27, /29: the deallocation function of the exception path, [expr.delete]/9's selection; S65: for a nothrow form /30's
      -- matching placement deallocation function (`Env.placementDealloc`), for the aligned one [expr.delete]/9's (MODEL.md 14's
      -- S65 [I])
      -- S66: for the non-allocating form /30's matching placement deallocation function, `operator delete[](void*, void*)` of
      -- <new> ([new.delete.placement]/9, /10: no action)
      -- S78: [expr.delete]/9's preference for elements with new-extended alignment (`Env.usualDeallocArray`)
      let (al, nt, pl, dealloc) : Option TExpr × Option TExpr × Option TExpr × Dealloc := match placed with
        | some (sig, _, _, _, some pl) => (none, none, some pl, { fn := env.placementDealloc point "operator delete[]" sig.params })
        | some (sig, al, nt, true, none) => (al, nt, none, { fn := env.placementDealloc point "operator delete[]" sig.params })
        | some (_, al, nt, false, none) => (al, nt, none, env.usualDeallocArray point ut)
        | none => (synthAl, none, none, env.usualDeallocArray point ut)
      pure { e := .newArray t cq pl dyn (constN.getD 0) k zero (declSteps inits) rz rest fn dealloc al nt .unset
               (if dyn.isSome then boundFloat else none),
             ty := .ptr cq t, cat := .prvalue }
    -- S63: a single-object delete expression ([expr.delete])
    | .deleteE _ op point => do
      let r ← elabExpr fuel env op
      -- /1: "If the operand is of class type, it is contextually implicitly converted to a pointer to object type": by a
      -- conversion function, which no class of the subset declares
      if (match r.ty with | .classT _ => true | _ => false) then
        return ← err env "the operand of a delete-expression of class type is contextually implicitly converted to a pointer to object type ([expr.delete]/1, [conv.general]/5), and the class has no conversion function"
      -- "Otherwise, it shall be a prvalue of pointer to object type": a glvalue converted by [basic.lval]/6's lvalue-to-rvalue
      -- and array-to-pointer conversions (a function's function-to-pointer conversion would give a pointer to function)
      let p := match r.ty with
        | .func .. => r
        | _ => rvalue r
      let notObjPtr := "the operand of a delete-expression shall be a prvalue of pointer to object type ([expr.delete]/1)"
      let .ptr _ t := p.ty | err env s!"{notObjPtr}, and its type is no pointer type"
      match t with
      | .basic .void => err env s!"{notObjPtr}, and void is no object type ([basic.types.general]/8)"
      | .func .. => err env s!"{notObjPtr}, and a pointer to function is none"
      | .array .. => err env "a delete-expression whose operand is a pointer to an array type is not in the reference yet"
      | _ => do
        -- /4: "If the object being deleted has incomplete class type at the point of deletion, the program is ill-formed"
        if !env.complete t then
          return ← err env "the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)"
        -- /5: the destructor of a class type invoked for a non-null operand, potentially invoked ([class.dtor]/14): not
        -- deleted, accessible from the point where the delete-expression appears; virtual for a class whose destructor is
        -- virtual, the final overrider of the dynamic type's (/10: the deleted object the most derived one, [class.dtor]/13)
        let dt ← match t with
          | .classT id =>
            match env.cls? id with
            | some ci =>
              if ci.dtorDeleted then err env (withReason "the destructor the delete-expression invokes is deleted ([expr.delete]/5, [class.dtor]/14, [dcl.fct.def.delete]/2)" ci.dtorDeleteText)
              else if !env.specialOk id ci.dtorAccess then
                err env "the destructor the delete-expression invokes is not accessible from the point where it appears ([expr.delete]/5, [class.dtor]/14, [class.access.base]/5)"
              else pure (some (id, ci.dtor, if ci.dtorVirtual then some { cls := id, explicit := false } else none))
            | none => err env "the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)"
          | _ => pure none
        -- S78: /9's selection for the static type, its new-extended alignment preferring a std::align_val_t parameter
        -- (`Env.usualDealloc`); for a class with a virtual destructor the one selected at the point of definition of the
        -- dynamic type's virtual destructor (/8's first bullet, [class.dtor]/15: `ClassInfo.vdealloc`, `Program.vdeallocs`),
        -- which the machine takes by the most derived object's class
        pure { e := .deleteObj t dt p.e (env.usualDealloc point t), ty := .basic .void, cat := .prvalue }
    -- S64: an array delete expression ([expr.delete])
    | .deleteArr _ op point => do
      let r ← elabExpr fuel env op
      -- /1: an operand of class type is contextually implicitly converted by a conversion function, which no class of the
      -- subset declares
      if (match r.ty with | .classT _ => true | _ => false) then
        return ← err env "the operand of a delete-expression of class type is contextually implicitly converted to a pointer to object type ([expr.delete]/1, [conv.general]/5), and the class has no conversion function"
      let p := match r.ty with
        | .func .. => r
        | _ => rvalue r
      let notObjPtr := "the operand of a delete-expression shall be a prvalue of pointer to object type ([expr.delete]/1)"
      let .ptr _ t := p.ty | err env s!"{notObjPtr}, and its type is no pointer type"
      match t with
      | .basic .void => err env s!"{notObjPtr}, and void is no object type ([basic.types.general]/8)"
      | .func .. => err env s!"{notObjPtr}, and a pointer to function is none"
      | _ => do
        -- /4: the object being deleted, the array, of incomplete class type: its elements' class (for a pointer to an array
        -- type, a multidimensional array's, /8) incomplete at the point of deletion
        if !env.complete t then
          return ← err env "the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)"
        let ut := unqualElem t
        -- /5: the destructor invoked for each element of class type, potentially invoked ([class.dtor]/14): not deleted and
        -- accessible from the point where the delete-expression appears; /3 makes a dynamic type of the elements not
        -- similar to the static type undefined, so the destructor called is the static type's, never a virtual call
        let dt ← match scalarOf t with
          | .classT id =>
            match env.cls? id with
            | some ci =>
              if ci.dtorDeleted then err env (withReason "the destructor the delete-expression invokes is deleted ([expr.delete]/5, [class.dtor]/14, [dcl.fct.def.delete]/2)" ci.dtorDeleteText)
              else if !env.specialOk id ci.dtorAccess then
                err env "the destructor the delete-expression invokes is not accessible from the point where it appears ([expr.delete]/5, [class.dtor]/14, [class.access.base]/5)"
              else pure (some (id, ci.dtor))
            | none => err env "the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)"
          | _ => pure none
        pure { e := .deleteArray ut dt p.e (env.usualDeallocArray point ut), ty := .basic .void, cat := .prvalue }
    | .call f args => do
      -- [expr.prim.id.general]/2: a member function named without an object expression, where
      -- the current class is the designating class or derived from it, is called for (*this);
      -- the class that declares it, the designating class, its name, and the lookup set
      let member? ← (match f with
        | .ident n r => pure ((env.bound r).bind fun v =>
            if v.method then v.memberOf.map fun c => (c, (v.via.map (·.1)).getD c, n, r.decls, r.homes) else none)
        | .memberName id m _ =>
          if env.beingDefined id then do
            -- `C::f()` in the definition of `C` ([expr.ref]/5): the search from the point finds the
            -- members declared before it ([class.member.lookup]/3), and one whose result differs from
            -- the complete class's is diagnosed (/6, `Env.memberLookup`)
            match ← env.memberLookup id m with
            | some mf => pure (if mf.ent.any (·.method) then some (mf.decl, id, m, mf.found.decls.map (·.val), homesNat mf.found.homes) else none)
            | none => err env (env.noMember id m)
          else pure (match env.cls? id, env.lookupMember id m with
            | some _, some mf => if mf.ent.any (·.method) then some (mf.decl, id, m, mf.found.decls.map (·.val), homesNat mf.found.homes) else none
            | _, _ => none)
        | _ => pure none : Except Err (Option (ClassId × ClassId × String × List Nat × List (ClassId × List (Nat × Access)))))
      -- [over.call.func]/2, /3: overload resolution among the candidates `cs` (`Env.candidates`), the
      -- member functions of the lookup set ([class.member.lookup]) of the name `n` in the designating
      -- class `desig` ([over.match.funcs.general]/1), for the arguments and the implied object argument
      -- `obj`, an expression of class `oc` (`none`: a contrived object). `pre`: the object expression of a
      -- member access, evaluated also for a static member function ([class.static.general]/1).
      let memberCall (cs : List Cand) (desig : ClassId) (n : String) (obj : Option (R × ClassId)) (pre : Bool) : Except Err R := do
        let ms := cs.map (·.m)
        if ms.isEmpty then return ← err env s!"the member '{n}' is not a function"
        let as ← args.mapM fun a => match a with
          | .braced cs => pure (Sum.inr cs)
          | e => do pure (Sum.inl (← elabArgR fuel env e))
        -- [over.match.funcs.general]/4: the implicit object parameter of a static member function,
        -- and the contrived object argument, match any object ([over.best.ics.general]/8)
        -- [namespace.udecl]/12: the implicit object parameter of a function a using-declarator of a
        -- derived class names refers to that class (`Cand.obj`)
        let anyObj (c : Cand) : Overload.Ics := .std { src := .classT c.obj, anyObject := true }
        let objIcs (c : Cand) : Option Overload.Ics :=
          if c.m.static then some (anyObj c)
          else match obj with
            | some (r, _) => icsObject env c.obj c.m.const c.m.refQual r
            | none => some (anyObj c)
        -- [over.match.viable]/2: as many parameters as arguments (no default arguments for member
        -- functions in the subset); /4: an implicit conversion sequence for each argument
        let tried ← cs.zipIdx.mapM fun (c, k) => do
          let m := c.m
          if m.params.length != args.length then pure (k, none) else do
          let icss ← (m.params.zip as).mapM fun (pt, a) => match a, pt with
            | .inl r, .ref c t rv => icsRef env c t r rv
            | .inl r, _ => icsValue env pt r
            | .inr cs, _ => icsList fuel env pt cs
          pure (k, do let o ← objIcs c; let s ← icss.mapM id; pure (o :: s))
        match choose (tried.filterMap fun (k, x) => x.map (k, ·)) with
        | .ambiguous => err env s!"the call of '{n}' is ambiguous"                        -- [over.match.best.general]/3
        | .none =>
          match cs with
          | [c] =>
            let m := c.m
            if args.length != m.params.length then
              err env s!"'{n}' takes {m.params.length} argument(s), {args.length} given"
            else if (objIcs c).isNone then
              match obj with
              | some (r, _) =>
                -- [dcl.init.ref]/4, [conv.ptr]/3: an object of a class not complete here, in its
                -- definition, does not convert to its base class
                if (match r.ty with | .classT x => x != c.obj && (env.cls? x).isNone | _ => false) then
                  err env s!"the object expression of '{n}' does not convert to the base class that declares it, its class being incomplete here"
                else if r.const && !m.const then err env s!"the non-const member function '{n}' is called for a const object"
                else err env s!"the ref-qualifier of '{n}' does not admit this object expression"
              | none => err env "internal: a contrived object"
            else do
              -- the conversion of an argument says why the one candidate is not viable
              let _ ← (args.zip m.params).mapM fun (a, pt) => elabArg fuel env pt a
              err env s!"no implicit conversion sequence converts the arguments of '{n}'"
          | _ => err env s!"no member function '{n}' is viable for the arguments"          -- [over.match.viable]
        | .best k =>
          let some c := cs[k]? | err env "internal: the selected member function"
          let m := c.m
          let cls := c.cls
          -- the access of the selected function ([class.access.general]/4, [class.access.base]/5, /6),
          -- applied to the using-declarator if one named it
          if !env.memberOkIn c.homes desig (if m.static then none else obj.map (·.2)) then
            return ← err env s!"'{n}' is a private or protected member"
          if m.deleted then return ← err env (withReason s!"the member function '{n}' is deleted" m.deleteText)        -- [dcl.fct.def.delete]/2
          if !(match m.ret with | .classT _ => env.complete m.ret | _ => true) then
            return ← err env s!"'{n}' returns an incomplete class type"                     -- [expr.call]/15
          -- [expr.call]/7: no parameter of abstract class type; [basic.lval]/9: nor a prvalue result
          if m.params.any env.abstract then return ← err env s!"'{n}' is called with a parameter of abstract class type"
          env.prvalueOk m.ret
          let result (call : TExpr) : R := callResult m.ret m.retConst call
          if m.static then
            -- [class.static.mfct]: no object; the object expression is evaluated and discarded
            let vs ← (args.zip m.params).mapM fun (a, pt) => elabArg fuel env pt a
            let r := result (.call m.fn vs .unset)
            pure (match obj, pre with
              | some (o, _), true => { r with e := .comma (discard env.target o) r.e }
              | _, _ => r)
          else match obj with
            -- [over.call.func]/3: a non-static member function selected for a contrived object
            | none => err env s!"the member function '{n}' is called without an object"   -- [expr.prim.id.general]/4
            | some (o, oc) => do
              -- [expr.call]/7: the implicit object parameter is initialized with the object
              -- expression, a glvalue, a prvalue being materialized, converted to the class of the
              -- member function; [over.match.funcs.general]/5: an rvalue binds to it even for a
              -- function that is not const
              if o.cat == .prvalue then env.dtorCheck o.ty        -- [class.temporary]/1
              let oe := match o.cat with
                | .prvalue => tempOf o.const o.ty o.e
                | _ => o.e
              -- [class.access.base]/6, [expr.ref]/9: through the designating class, an unambiguous base
              -- of the object's class, to the member function's class, an unambiguous base of it
              let some p1 := env.path? oc desig | return ← err env (designatingAmbiguous n)
              -- [namespace.udecl]/15: a using-declarator designates a base class member, not a subobject
              let some p2 := env.path? desig cls | return ← err env (if c.via then usingSubobjectAmbiguous n else memberAmbiguous n)
              let oe := env.toBase oc (p1 ++ p2) oe
              let vs ← (args.zip m.params).mapM fun (a, pt) => elabArg fuel env pt a
              -- [expr.call]/2: a call of a virtual function is a virtual call unless the id-expression
              -- is a qualified-id ([class.virtual]/16), `E.C::f()` or `C::f()`, the latter `(*this).C::f()`
              -- in a member function ([class.mfct.non.static]/2)
              let qualified := match f with | .memberName .. | .memberQ .. => true | _ => false
              let vc : Option VCall := if m.virt && !qualified then some { cls := oc, explicit := pre } else none
              pure (result (.mcall cls m.fn oe vs false .unset vc))
      -- S92, [expr.call]/1: a call whose postfix-expression is an lvalue referring to a function (the function-to-pointer
      -- conversion suppressed; the tree holds the same pointer) or a prvalue of function pointer type, not a name of a
      -- function: its arguments copy-initialize the parameters of its function type ([expr.call]/7), as many as there are
      -- (default arguments are no part of the type, [dcl.fct.default]/3; [over.match.viable]/2 needs a function), each
      -- parameter the target of an argument designating an overload set ([over.over]/1)
      let callThrough (rf : R) : Except Err R := do
        match (rvalue rf).ty with
        | .ptr _ ft@(.func ret ps _) =>
          if args.length != ps.length then
            err env s!"a call through an expression of type {(rvalue rf).ty.describe} takes {ps.length} argument(s), {args.length} given ([expr.call]/7, [dcl.fct.default]/3)"
          -- [expr.call]/15: a prvalue result has a complete type; /7: no parameter of abstract class type
          else if !(match ret with | .classT _ => env.complete ret | _ => true) then err env "the call returns an incomplete class type"
          else if ps.any env.abstract then err env "a call with a parameter of abstract class type"
          else if env.abstract ret then err env "a prvalue of abstract class type"
          else do
            let vs ← (args.zip ps).mapM fun (a, pt) => elabArg fuel env pt a
            pure (callResult ret false (.callPtr ft (rvalue rf).e vs .unset))
        | _ => err env "the postfix-expression of a call has neither function type nor function pointer type ([expr.call]/1)"
      -- S92, [over.match.call.general]/2: the address of an overload set as the postfix-expression: overload resolution
      -- with that set; with one function and as many arguments as parameters that is the call through the pointer, otherwise
      -- (default arguments, several functions) it stops (docs/UNCLEAR.md: Clang 21 applies them, GCC 16 does not)
      let addrSet : Option (String × List FunSig) := match f with
        | .unary "&" (.ident n r) => if (env.fnsNamed r).isEmpty then none else some (n, env.fnsNamed r)
        | _ => none
      if let some (n, sigs) := addrSet then
        match sigs with
        | [sig] =>
          if sig.params.length == args.length then return ← callThrough (addrOfFn (← env.fnDesignator sig n))
          else return ← err env "a call of the address of a function with default arguments for the missing arguments ([over.match.call.general]/2) is not in the reference yet"
        | _ => return ← err env "a call of the address of an overload set ([over.match.call.general]/2) is not in the reference yet"
      match member? with
      | some (cls, desig, n, set, homes) =>
        match env.candidates cls set homes with
        | none => err env incompleteAccess   -- [expr.ref]/5
        | some ms =>
          -- [over.call.func]/3: the implied object argument is (*this) where the current class is the
          -- designating class or derived from it, else a contrived object (in the member-specification
          -- outside a complete-class context there is no `this`, [expr.prim.this]/4, /6)
          let self : Option (R × ClassId) := env.this?.bind fun (x, c) =>
            if env.reaches x desig then some ({ e := .deref .thisPtr, ty := .classT x, cat := .lvalue, const := c }, x) else none
          memberCall ms desig n self false
      | none =>
      match f with
      | .member a n arrow | .memberQ a _ n arrow => do
        let r ← elabExpr fuel env a
        -- [expr.ref]/2: E1->E2 is (*(E1)).E2
        let obj ← (if arrow then
            let p := rvalue r
            match p.ty with
            | .ptr c pt => pure { e := .deref p.e, ty := pt, cat := .lvalue, const := c }
            | _ => err env "the operand of '->' is not a pointer"
          else pure r : Except Err R)
        match obj.ty with
        | .classT id =>
          -- [expr.ref]/5: the class is complete, or the call appears in its definition
          if !env.accessOk id then return ← err env incompleteAccess
          let desig := match f with | .memberQ _ q _ _ => q | _ => id
          if !env.reaches id desig then return ← err env s!"'{n}' is not a member of the object's class"
          match ← env.memberLookup desig n with
          | none => err env (env.noMember desig n)
          | some mf =>
            -- S92: a data member (static or not) of pointer to function or reference to function type, called through
            if (mf.ent.any fun v => !v.method && (match v.ty with | .ptr _ (.func ..) | .ref _ (.func ..) _ => true | _ => false)) then
              callThrough (← memberAccess env obj id desig n)
            else
            match env.candidates mf.decl (mf.found.decls.map (·.val)) (homesNat mf.found.homes) with
            | none => err env s!"no member named '{n}'"
            | some ms => memberCall ms desig n (some (obj, id)) true
        | _ => err env s!"the operand of '{if arrow then "->" else "."}' does not have class type"
      | .ident n r =>
        if env.ambiguousRef r then err env (ambiguousRefMessage n) else
        match env.bound r with
        | some v =>
          -- S92: a variable (a parameter, a member) of pointer to function or reference to function type
          if (match v.ty with | .ptr _ (.func ..) | .ref _ (.func ..) _ => true | _ => false) then callThrough (← elabExpr fuel env f)
          else err env s!"'{n}' is not a function"
        | none =>
        -- [over.call.func]/3: the candidates are the functions lookup finds, those of namespace
        -- scopes declared before the call ([basic.lookup.general]); the subset declares functions
        -- only there, and a variable of the namespace scope with the name conflicts with them
        let elabArgs : Except Err (List (Sum R (List Init))) := args.mapM fun a => match a with
          | .braced cs => pure (Sum.inr cs)
          | e => do pure (Sum.inl (← elabArgR fuel env e))
        -- the arguments are analyzed before the candidates are complete, which argument-dependent
        -- lookup adds; with no function found by ordinary lookup, an argument that is ill-formed
        -- leaves the name undeclared
        let as ← (if r.decls.isEmpty then
            match elabArgs with
            | .ok as => pure as
            | .error _ => err env s!"'{n}' was not declared"
          else elabArgs)
        -- [basic.lookup.argdep]/1: an unqualified-id that is not parenthesized, whose ordinary lookup
        -- finds no declaration of a class member, of a function at block scope
        -- or of anything other than a function (`env.bound`), also looks the name up in the
        -- associated namespaces of the arguments' types, from the point of the call (/3, /4,
        -- `Adl.lean`); those functions are candidates too ([over.call.func]/3)
        let adl := !r.qualified && !r.paren && r.naming.isNone && !r.decls.any env.inBlockScope
        let argTys := as.filterMap fun a => match a with | .inl x => some x.ty | .inr _ => none
        let nss := if adl then Adl.namespaces env.adlTables argTys else []
        let decls := r.decls ++ Adl.found (fun sc => (Lookup.classifyAt env.log r.point [] (.fnsIn sc) n).decls.map (·.val)) nss
        let cands := callCandidates env.funs decls
        if cands.isEmpty then err env s!"'{n}' was not declared" else do
        let m := args.length
        -- [over.match.viable]/2: as many parameters as arguments, or more with default arguments
        -- for the rest (the declarations of the subset's functions all have the namespace scope as
        -- their host scope); /4: an implicit conversion sequence for each argument
        let tried ← cands.mapM fun sig => do
          if sig.params.length < m || (sig.defaults.drop m).any (·.isNone) then pure (sig, none)
          else do
            let icss ← (sig.params.zip as).mapM fun (pt, a) => match a, pt with
              | .inl r, .ref c t rv => icsRef env c t r rv
              | .inl r, _ => icsValue env pt r
              | .inr cs, _ => icsList fuel env pt cs
            pure (sig, icss.mapM id)
        let viable := tried.filterMap fun (sig, o) => o.map (sig, ·)
        let icsOf (i : Nat) : List Overload.Ics := ((viable[i]?).map (·.2)).getD []
        -- [over.match.best.general]/2, /3: the one viable function better than every other
        match Overload.best (fun i j => Overload.betterFunction (icsOf i) (icsOf j)) (List.range viable.length) with
        | none =>
          if !viable.isEmpty then err env s!"the call of '{n}' is ambiguous"
          else match cands with
            | [sig] =>
              if m > sig.params.length || (sig.defaults.drop m).any (·.isNone) then
                err env s!"'{n}' takes {sig.params.length} argument(s), {m} given"
              else do
                -- the conversion of an argument says why the one candidate is not viable
                let _ ← (args.zip sig.params).mapM fun (a, pt) => elabArg fuel env pt a
                err env s!"no implicit conversion sequence converts the arguments of '{n}'"
            | _ => err env s!"no function '{n}' is viable for the arguments"     -- [over.match.viable]
        | some i =>
          match viable[i]? with
          | none => err env "internal: the selected function"
          | some (sig, _) => do
          -- [dcl.fct.def.delete]/2: the function selected is deleted (S86; in an unevaluated operand too, its note)
          env.selectedOk sig n
          env.notMain sig.fn
          -- [expr.call]/15: a prvalue result has a complete type
          if !(match sig.ret with | .classT _ => env.complete sig.ret | _ => true) then
            err env s!"'{n}' returns an incomplete class type"
          -- [expr.call]/7: no parameter of abstract class type; [basic.lval]/9: nor a prvalue result
          else if sig.params.any env.abstract then err env s!"'{n}' is called with a parameter of abstract class type"
          else if env.abstract sig.ret then err env "a prvalue of abstract class type"
          else do
            -- [expr.call]/7: each parameter is copy-initialized with its argument, the parameters
            -- for which there is none with their default arguments ([dcl.fct.default]/1, /9)
            let vs ← (args.zip sig.params).mapM fun (a, pt) => elabArg fuel env pt a
            let vs := vs ++ (sig.defaults.drop m).filterMap id
            -- [expr.call]/15: a call is an lvalue if the result type is an lvalue reference
            pure (callResult sig.ret sig.retConst (.call sig.fn vs .unset))
      -- S92: any other postfix-expression, of function type or function pointer type ([expr.call]/1)
      | _ => do
        let rf ← elabExpr fuel env f
        match (rvalue rf).ty with
        | .ptr _ (.func ..) => callThrough rf
        | _ => err env "a call of something other than a named function or a pointer to function is not in the reference yet"
    -- S93: no cast converts to a function type (reachable through a typedef-name, `(F)g`, `F(g)`, and by the type-id of a named
    -- cast, `static_cast<int(int)>(g)`)
    | .cast kind _ (.func ..) _ => err env (funcCastMsg kind)
    -- [expr.dynamic.cast]: to an lvalue reference type, throwing on failure (/10)
    | .cast .dynamic _ (.ref c t rv) a => do
      checkTy env (.ref c t rv)
      dynCastRef env c t rv (← elabExpr fuel env a)
    | .cast .dynamic _ to a => do
      checkTy env to
      dynCast env to (← elabExpr fuel env a)
    -- [expr.const.cast]
    | .cast .const _ to a => do
      checkTy env to
      constCast env to (← elabExpr fuel env a)
    | .cast kind c to a => do
      checkTy env to
      -- [basic.lval]/9: the result of a cast to a class type is a prvalue of it
      env.prvalueOk to
      -- S92: the explicit type conversion is the target of an operand designating an overload set ([over.over]/1)
      let r ← elabFor fuel env to a
      -- [expr.cast]/4, [expr.type.conv]/2: in C-style or functional notation, a conversion that casts away
      -- constness is not a static_cast ([expr.static.cast]/1) but one of the other interpretations; one that
      -- does not is elaborated as a static_cast is (`castExpr_not_away`)
      castExpr env kind c to r
    | .sizeofType ty => do
      checkTy env ty
      -- [expr.sizeof]/1: not an incomplete type
      let ty' := match ty with | .ref _ r _ => r | r => r
      -- nor a function type
      if (match ty' with | .func .. => true | _ => false) then err env "sizeof applied to a function type ([expr.sizeof]/1)"
      else if !env.complete ty' then err env "sizeof applied to an incomplete type"
      else pure (prInt .ulong (.intLit .ulong (env.sizeOfTy ty)))     -- [expr.sizeof]
    | .alignofType ty => do
      checkTy env ty
      -- [expr.alignof]/1: a complete object type, an array thereof or a reference to one
      let ty' := match ty with | .ref _ r _ => r | r => r
      -- S93: a function type is no object type (reachable through a typedef-name, `alignof(F)`)
      if (match ty' with | .func .. => true | _ => false) then err env "alignof applied to a function type ([expr.alignof]/1)"
      else if !env.complete ty' then err env "alignof applied to an incomplete type"
      else pure (prInt .ulong (.intLit .ulong (env.alignOfTy ty)))
    | .member a n arrow | .memberQ a _ n arrow => do
      let r ← elabExpr fuel env a
      -- [expr.ref]/2: E1->E2 is (*(E1)).E2
      let obj ← (if arrow then
          let p := rvalue r
          match p.ty with
          | .ptr c pt => pure { e := .deref p.e, ty := pt, cat := .lvalue, const := c }
          | _ => err env "the operand of '->' is not a pointer"
        else pure r : Except Err R)
      match obj.ty, e with
      | .classT id, .memberQ _ q _ _ =>
        -- the nested-name-specifier designates the class or a base class of it
        if !env.reaches id q then err env s!"'{n}' is not a member of the object's class"
        else memberAccess env obj id q n
      | .classT id, _ => memberAccess env obj id id n
      | _, _ => err env s!"the operand of '{if arrow then "->" else "."}' does not have class type"
    | .braceCast _ (.ref rc t rv) cs => do
      -- [expr.type.conv]/2: a reference type, "direct-initializing an invented variable `t` of type `T` from the
      -- initializer and then using `t` as the result", an lvalue for an lvalue reference, an xvalue for an rvalue
      -- reference (S90, [expr.type]/1): [dcl.init.list]/3.9 from the one element if the referenced type is
      -- reference-related to its type, without narrowing; otherwise /3.10, a prvalue of the referenced type
      -- copy-list-initialized from the list and bound (`RefUse.cast`)
      checkTy env (.ref rc t rv)
      let cat : Cat := if rv then .xvalue else .lvalue
      let listRef (cs : List Init) : Except Err R :=
        if !rc && !rv then err env "a reference to a non-const type cannot bind to a temporary"
        else do
          env.dtorCheck t
          let v ← listValue fuel env t cs false
          pure { e := if rc then .constObj (.temp t v) else .temp t v, ty := t, cat := cat, const := rc }
      match cs with
      | [.expr e] => do
        let r ← elabExpr fuel env e
        if env.refRelated t r.ty then
          match ← bindRef env rc t rv r .cast with
          | (.addr x, _) =>
            let own := match x with | .constObj (.temp ..) | .temp .. => true | _ => false
            if own && narrowing env t r then do env.constStop (rvalue r).e; err env "narrowing conversion in a braced initializer"
            else pure { e := x, ty := t, cat := cat, const := rc }
          | _ => err env "internal: a reference initialized by a braced-init-list"
        else listRef cs
      | _ => listRef cs
    | .braceCast c ty cs => do
      -- [expr.type.conv]/2: direct-list-initialization of the result object
      checkTy env ty
      env.prvalueOk ty   -- [basic.lval]/9
      if !env.complete ty then err env "the type is incomplete"
      else
        let v ← listValue fuel env ty cs true
        pure { e := v, ty := ty, cat := .prvalue, const := prvalueConst c ty }
    | .valueInit c ty => do
      -- [expr.type.conv]/2: T() value-initializes; [dcl.init.general]/8: zero-initialization,
      -- then the default constructor, which must not be deleted
      checkTy env ty
      env.prvalueOk ty   -- [basic.lval]/9
      if !env.complete ty then err env "the type is incomplete"
      else if env.defaultDeleted ty then err env (withReason "the default constructor of the class is deleted" (env.defaultText ty))
      else match ty with
        | .classT id =>
          match env.cls? id with
          -- [dcl.init.general]/9: with a user-provided default constructor, default-initialization
          | some ci =>
            if ci.userDefault then do
              let dc ← defaultCtor env ci
              let e ← if dc.inh.isSome then inheritExpr env ci dc [] .unset else pure (.ctor id dc.fn [] .unset)
              pure { e := e, ty := ty, cat := .prvalue, const := prvalueConst c ty }
            -- otherwise zero-initialization, then default-initialization; S81: the zero-initialization of the object as a whole
            -- first in the list, which zeroes its padding bits ([dcl.init.general]/5), as distinct from the machine's
            -- zero-initialization before an aggregate initialization, which [dcl.init.aggr] does not perform; S83: marked so
            -- (`markZero`, `TExpr.padding .zero`)
            else do pure { e := .build ty (markZero [] ty (([], .zero ty) :: (← dmiInits env 1000 ty []))), ty := ty,
                           cat := .prvalue, const := prvalueConst c ty }
          | none => err env "the type is incomplete"
        | .basic .void => err env "void() is not in the reference yet"
        | _ => pure { e := zeroValue env ty, ty := ty, cat := .prvalue }
    | .braced _ => err env "a braced-init-list is not an expression here"
    | .ctorCall c ty args => do
      -- [expr.type.conv]/2: a direct-initialization of the result object
      checkTy env ty
      env.prvalueOk ty   -- [basic.lval]/9
      match ty with
      | .classT id =>
        match env.cls? id with
        | none => err env "the type is incomplete"
        | some ci =>
          if !ci.userCtors && ci.aggregate then err env "a parenthesized aggregate initialization is not in the reference yet"
          else do
            match ← classArgs fuel env ci args .direct [] with
            | [([], e)] => pure { e := e, ty := ty, cat := .prvalue, const := prvalueConst c ty }
            | _ => err env "internal: a constructor call"
      | _ => err env "a type conversion of several expressions to a type that is not a class"
    | .sizeofExpr a => do
      let r ← elabExpr fuel { env with unevaluated := true } a
      -- [expr.sizeof]/1: not an incomplete type; an array of unknown bound is incomplete
      -- until the end of its initializer ([dcl.array])
      match r.e, env.incomplete with
      | .var (.var id) _, some inc =>
        if id == inc then err env "sizeof applied to an array whose bound is not known yet" else pure ()
      | _, _ => pure ()
      let ty' := match r.ty with | .ref _ x _ => x | x => x
      -- S92, [expr.sizeof]/1: not to an expression of function type
      if (match ty' with | .func .. => true | _ => false) then err env "sizeof applied to an expression of function type ([expr.sizeof]/1)"
      else if !env.complete ty' then err env "sizeof applied to an incomplete type"
      -- [expr.sizeof]/1: nor to a glvalue that designates a bit-field
      else if r.cat != .prvalue && r.bit.isSome then err env "sizeof applied to a bit-field"
      else pure (prInt .ulong (.intLit .ulong (env.sizeOfTy r.ty)))


/-- The object of class `ci` at `path` initialized by the constructor overload resolution
selects for the initializer-clauses `args` ([over.match.ctor], [over.match.list]); in a
list-initialization an argument that needs a narrowing conversion is ill-formed
([dcl.init.list]/3.7). -/
def classArgs (fuel : Nat) (env : Env) (ci : ClassInfo) (args : List Init) (ctx : InitCtx) (path : List Nat) :
    Except Err Inits :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 => do
    let isList := match ctx with | .list _ => true | _ => false
    let ics (pt : Ty) (i : Nat) : Except Err (Option Overload.Ics) :=
      match args[i]? with
      | some (.expr e) => do icsArg env pt (← elabExpr fuel env e)
      -- [over.best.ics.general]/4: in the second phase of [over.match.list], one element that is
      -- itself a list, for the first parameter of a constructor of X, converts to X or a reference
      -- to X without user-defined conversion sequences
      | some (.list cs) => icsList fuel env pt cs (user := !(isList && args.length == 1 && ofClass ci.id pt))
      | _ => err env "a designated initializer is not allowed here"
    let conv (pt : Ty) (i : Nat) : Except Err TExpr :=
      match args[i]? with
      | some (.expr e) => do argConv env pt (← elabExpr fuel env e)
      | some (.list cs) => elabArg fuel env pt (.braced cs)
      | _ => err env "a designated initializer is not allowed here"
    let (c, vs) ← selectCtor env ci args.length ctx ics conv
    -- narrowing does not decide the overload resolution; it makes the selected call ill-formed
    for (a, pt) in args.zip c.params do
      match a with
      | .expr e =>
        let target := match pt with | .ref _ t _ => t | t => t
        let re ← elabExpr fuel env e
        if isList && narrowing env target re then
          env.constStop (rvalue re).e   -- a constant source would not narrow
          return ← err env "narrowing conversion in a braced initializer"
      | _ => pure ()
    ctorInits env ci c vs path isList

/-- An argument for a parameter of type `pt`, which it copy-initializes ([expr.call]/7). -/
def elabArg (fuel : Nat) (env : Env) (pt : Ty) (a : Expr) : Except Err TExpr :=
  match fuel with
  | 0 => err env "expression too deeply nested"
  | fuel + 1 => do
    -- [expr.call]/7: a parameter is destroyed in the context of the calling function ([class.dtor]/14)
    match pt with
    | .classT _ => env.dtorCheck pt
    | _ => pure ()
    let related : Except Err (Option R) := match a, pt with
      | .braced [.expr e], .ref _ t _ => do
        let r ← elabExpr fuel env e
        pure (if env.refRelated t r.ty then some r else none)
      | _, _ => pure none
    match ← related with
    | some r => do
      -- [dcl.init.list]/3.9: a reference to a type reference-related to that of the one element is
      -- initialized from it, without narrowing
      let (c, t, rv) := match pt with | .ref c t rv => (c, t, rv) | t => (false, t, false)
      let (p, _) ← bindRef env c t rv r .argument
      match p with
      | .addr (.constObj (.temp ..)) | .addr (.temp ..) => if narrowing env t r then do env.constStop (rvalue r).e; err env "narrowing conversion in a braced initializer" else pure p
      | _ => pure p
    | none =>
    match a, pt with
    | .braced cs, .ref c t rv =>
      -- [dcl.init.list]/3.10: a prvalue of the referenced type, copy-list-initialized (S90: for an rvalue reference to
      -- non-const too, no const object)
      if !c && !rv then err env "a reference to a non-const type cannot bind to a temporary"
      else do
        env.dtorCheck t
        let v ← listValue fuel env t cs false
        pure (.addr (if c then .constObj (.temp t v) else .temp t v))
    | .braced cs, _ => do env.paramValue pt (← listValue fuel env pt cs false)
    -- S92: the parameter is the target of an argument designating an overload set ([over.over]/1)
    | _, .ref c t rv => do pure (← bindRef env c t rv (← elabFor fuel env pt a) .argument).1
    | _, _ => do env.paramValue pt (← convertTo env pt (← elabFor fuel env pt a))

/-- [over.ics.list]: the implicit conversion sequence of the braced-init-list `cs` to a parameter of
type `pt` (`rv`: an rvalue reference to `pt`'s referenced type). Whether a list can initialize an
aggregate is decided by trying the initialization with narrowing ignored ([over.ics.list]/8,
example). Without `user` the user-defined conversion sequences are not considered
([over.best.ics.general]/4). -/
def icsList (fuel : Nat) (env : Env) (pt : Ty) (cs : List Init) (rv : Bool := false) (user : Bool := true) :
    Except Err (Option Overload.Ics) :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    let trial := { env with noNarrowing := true }
    let tries (x : Except Err TExpr) : Except Err Bool := do pure (← viableOr x).isSome
    let aggregate (x : ClassId) (cs : List Init) : Except Err (Option Overload.Ics) := do
      if !user then pure none
      else if ← tries (do pure (.build pt (← initBraced fuel trial pt [] cs))) then pure (some (.user (.aggregate x) { src := pt }))
      else pure none
    match pt with
    | .ref c t rv' =>
      -- S90: an rvalue reference parameter by its type, or by `rv` (the implicit move assignment operator's, S30)
      let rv := rv || rv'
      -- /9, [dcl.init.list]/3.9: one element to whose type the referenced type is reference-related
      -- binds the reference ([over.ics.ref]); otherwise the reference binds a temporary
      -- copy-list-initialized from the list (/3.10), which an lvalue reference to non-const cannot
      let temp : Except Err (Option Overload.Ics) :=
        if !c && !rv then pure none else do
          let b : Overload.Binding := { const := c, ty := t, rvalueRef := rv, toRvalue := true }
          match ← icsList fuel env t cs (user := user) with
          | some (.std s) => pure (some (.std { s with ref := some b }))
          | some (.user u s) => pure (some (.user u { s with ref := some b }))
          | some .ambiguous => pure (some .ambiguous)
          | none => pure none
      match cs with
      | [.expr e] => do
        let r ← elabExpr fuel env e
        if env.refRelated t r.ty then icsRef env c t r rv else temp
      | _ => temp
    | .classT x =>
      match env.cls? x with
      | none => pure none
      | some ci =>
        -- /2: a designated-initializer-list converts only to an aggregate it can initialize; the
        -- order of the designators does not matter (/2, note), so where each names a member they are
        -- tried in declaration order
        if cs.any isDesig then
          let key (c : Init) : Option Nat := match c with
            | .desig n _ => env.designated x n
            | _ => none
          let sorted := if cs.all (fun c => (key c).isSome) then cs.mergeSort fun a b => (key a).getD 0 ≤ (key b).getD 0 else cs
          if ci.aggregate then aggregate x sorted else pure none
        else do
          let single ← (match cs with
            | [.expr e] => do
              let r ← elabExpr fuel env e
              let u := (rvalue r).ty
              pure (if u == pt || (env.baseSteps u pt).isSome then some r else none)
            | _ => pure none : Except Err (Option R))
          -- /3: an aggregate from one element of its class or of a class derived from it
          if ci.aggregate then
            match single with
            | some r => icsValue env pt r
            | none => aggregate x cs                                                -- /8
          else
            -- /7: the constructor that [over.match.list] chooses, with the elements as arguments
            -- (user-defined conversions allowed for them as [over.best.ics.general]/4 says); several
            -- viable, none best, give the ambiguous conversion sequence
            let ics (p : Ty) (i : Nat) : Except Err (Option Overload.Ics) :=
              match cs[i]? with
              | some (.expr e) => do icsArg trial p (← elabExpr fuel trial e)
              | some (.list l) => icsList fuel trial p l (user := !(cs.length == 1 && ofClass x p))
              | _ => pure none
            match ← chooseCtor ci cs.length (.list false) ics with
            | .none => pure none
            | .ambiguous => pure (if user then some .ambiguous else none)
            | .best k =>
              -- one element of the class or of a derived class: Exact Match or Conversion rank,
              -- the subset having no initializer-list constructors
              match single with
              | some r => icsValue env pt r
              | none => pure (if user then some (.user (.ctor x k) { src := pt }) else none)
    | _ =>
      -- /10: a type that is not a class, from one element that is not a list, or from `{}`
      if cs.any isDesig then pure none
      else match cs with
        | [.expr e] => do icsValue env pt (← elabExpr fuel env e)
        | [] => pure (some (.std { src := pt }))
        | _ => pure none

/-- A scalar initialized from one expression of a braced list; `direct` for `T x{e}`. -/
def initScalar (fuel : Nat) (env : Env) (ty : Ty) (path : List Nat) (e : Expr) (direct : Bool) :
    Except Err Inits :=
  match fuel with
  | 0 => err env "initializer nested too deeply"
  | fuel + 1 => do
  -- S92: the object is the target of an initializer designating an overload set ([over.over]/1)
  let r ← elabFor fuel env ty e
  -- [dcl.init.list]/3: an enumeration with a fixed underlying type is direct-list-initialized
  -- from one integer that converts to that type without narrowing
  match ty, (rvalue r).ty with
  | .enumT id, .basic b =>
    match env.enum? id with
    | some i =>
      if direct && i.fixed && b.isInteger then
        if narrowing env (.basic i.underlying) r then
          env.constStop (rvalue r).e
          return ← err env "narrowing conversion in a braced initializer"
        else return [(path, .enumConv i.underlying none (rvalue r).e)]
    | none => pure ()
  | _, _ => pure ()
  let v ← if direct then convertDirect env ty r else convertTo env ty r
  -- [dcl.init.list]/3; for an element of an aggregate see MODEL.md section 14
  if narrowing env ty r then do env.constStop (rvalue r).e; err env "narrowing conversion in a braced initializer"
  else pure [(path, v)]

/-- Initialize the object at `path` from the front of a clause list in which braces may be
elided, returning the clauses left over ([dcl.init.aggr]/15). -/
def initElided (fuel : Nat) (env : Env) (ty : Ty) (path : List Nat) (cs : List Init) :
    Except Err (Inits × List Init) :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    match ty, cs with
    | _, [] => pure ([], [])
    | _, .desig .. :: _ => err env "a designated initializer is not allowed here"
    | .array _ et n, c :: rest =>
      match c, strFor et c with
      | _, some s =>
        match et with
        | .basic b => do pure (← initString env b n path s, rest)
        | _ => err env "internal: string for a non-character array"
      | .list sub, none => do pure (← initBraced fuel env ty path sub, rest)
      | _, none => initElems fuel env et n path 0 cs
    | .ref c t rv, cl :: rest => do
      -- a reference member is copy-initialized from an expression ([dcl.init.ref]/5, `RefUse.member`: a temporary
      -- it binds is the full-expression's until the owner of the aggregate extends it, `extendInits`; S44), without
      -- a narrowing conversion to the temporary's type (a braced list, [dcl.init.list]/3.4's example `S2 s22 { 1.0,
      -- 2, 3 }`); from a braced-init-list by [dcl.init.list]/3.9 (one element of a type the referenced type is
      -- reference-related to) or /3.10 (a prvalue of the referenced type copy-list-initialized, to which it is
      -- bound; before S44 always from the one element, and `{}` called ill-formed, a bug)
      let one (r : R) : Except Err Inits := do
        let (p, _) ← bindRef env c t rv r .member
        match p with
        | .addr (.constObj (.temp ..)) | .addr (.temp ..) =>
          if narrowing env t r then do env.constStop (rvalue r).e; err env "narrowing conversion in a braced initializer"
          else pure [(path, p)]
        | _ => pure [(path, p)]
      -- S90: a temporary an rvalue reference to non-const binds is no const object
      let tempOfRef (v : TExpr) : TExpr := if c then .constObj (.temp t v) else .temp t v
      let listRef (cs : List Init) : Except Err Inits :=
        if !c && !rv then err env "a reference to a non-const type cannot bind to a temporary"
        else match t, cs with
          | .classT _, _ => do
            env.dtorCheck t
            pure [(path, .addr (tempOfRef (← listValue fuel env t cs false)))]
          | _, [] => pure [(path, .addr (tempOfRef (zeroValue env t)))]
          | _, [.expr e] => do one (← elabExpr fuel env e)
          | _, _ => err env "a reference is initialized from one expression"
      match cl with
      | .expr e => do pure (← one (← elabExpr fuel env e), rest)
      | .list [.expr e] => do
        let r ← elabExpr fuel env e
        if env.refRelated t r.ty then pure (← one r, rest) else pure (← listRef [.expr e], rest)
      | .list cs => do pure (← listRef cs, rest)
      | .desig .. => err env "a designated initializer is not allowed here"
    | .classT id, c :: rest =>
      match env.cls? id, c with
      | none, _ => err env "the class is incomplete here"
      | some _, .list sub => do pure (env.markUninit ty path (← initBraced fuel env ty path sub), rest)
      | some ci, .expr e => do
        -- [dcl.init.aggr]/15: the clause appertains to the element if the element is not an
        -- aggregate or has no elements, or if the expression converts to its type; otherwise
        -- the braces are elided and the clause starts the element's own elements
        let r ← elabExpr fuel env e
        if !ci.aggregate || ci.members.isEmpty || (rvalue r).ty == ty || (env.baseSteps (rvalue r).ty ty).isSome then
          pure (env.markUninit ty path [(path, ← convertTo env ty r)], rest)
        else initMembers fuel env ci path 0 cs
      | some _, .desig .. => err env "a designated initializer is not allowed here"
    | _, .expr e :: rest => do pure (← initScalar fuel env ty path e false, rest)
    | _, .list sub :: rest => do pure (← initBraced fuel env ty path sub, rest)
/-- Elements `i` and up of an array, in order ([dcl.init.aggr]/8, /14); those without a
clause are copy-initialized from `{}` (/6). -/
def initElems (fuel : Nat) (env : Env) (et : Ty) (n : Nat) (path : List Nat) (i : Nat) (cs : List Init) :
    Except Err (Inits × List Init) :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    if i ≥ n then pure ([], cs)
    else if cs.isEmpty then
      if env.emptyListOk et then do
        -- copy-initialized from {}: value-initialized, so zero, then default member initializers
        let one ← dmiInits env 1000 et (path ++ [i]) true
        if one.isEmpty then pure ([], cs)
        else do pure ((← (List.range (n - i)).flatMapM fun j => do
          pure ((← dmiInits env 1000 et (path ++ [i + j]) true) ++ env.doneAt (path ++ [i + j]) et)), cs)
      else err env "an element without an initializer cannot be initialized from {}"
    else do
      let (a, cs) ← initElided fuel env et (path ++ [i]) cs
      let (b, cs) ← initElems fuel env et n path (i + 1) cs
      -- [except.ctor]/3: the element, once initialized, is known to be initialized
      pure (a ++ env.doneAt (path ++ [i]) et ++ b, cs)
/-- Members `k` and up of a class aggregate, in declaration order ([dcl.init.aggr]/2, /8);
those without a clause are initialized from their default member initializer, else
copy-initialized from `{}`, which a reference cannot be (/6). -/
def initMembers (fuel : Nat) (env : Env) (ci : ClassInfo) (path : List Nat) (k : Nat) (cs : List Init) :
    Except Err (Inits × List Init) :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    -- [dcl.init.aggr]/21: a union has at most one explicitly initialized element, its first
    -- member when there is no designator; with no clause, /6: the member with a default member
    -- initializer, else the first, copy-initialized from `{}`
    if ci.isUnion then
      match ci.members.head?, cs with
      | none, _ => pure ([], cs)
      | some _, [] => do pure (← dmiInits.members env 1000 ci path true, cs)
      | some m, _ => initElided fuel env m.ty (path ++ [0]) cs
    else
    match ci.members.drop k with
    | [] => pure ([], cs)
    | m :: _ =>
      if cs.isEmpty then
        if (ci.members.drop k).all (fun m => m.hasInit || env.emptyListOk m.ty) then do
          pure ((← (List.range (ci.members.length - k)).flatMapM fun j => do
            let a ← dmiInits.memberDefault env 1000 ci path (k + j) true
            pure (a ++ env.memberDone ci path (k + j) ++ env.anonDone ci path (k + j) a)), cs)
        else err env "a member without an initializer cannot be initialized from {}"
      else do
        let (a, cs) ← initElided fuel env m.ty (path ++ [k]) cs
        let (b, cs) ← initMembers fuel env ci path (k + 1) cs
        -- [except.ctor]/3: the member, once initialized, is known to be initialized (S60: an anonymous union member's
        -- variant member initialized, `Env.anonDone`)
        pure (a ++ env.memberDone ci path k ++ env.anonDone ci path k a ++ b, cs)
/-- The clauses of a designated-initializer-list ([dcl.init.aggr]/4, /5). The subset has no
base classes, so a clause without a designator appertains to nothing. `next` is the first
member a designator may still name. -/
def initDesig (fuel : Nat) (env : Env) (ci : ClassInfo) (path : List Nat) (next : Nat) (cs : List Init) :
    Except Err Inits :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    let omittedOk (upto : Nat) : Bool :=
      ((ci.members.drop next).take (upto - next)).all fun m => m.hasInit || env.emptyListOk m.ty
    -- the members a designator skips, from their default member initializers or from {}
    let omitted (upto : Nat) : Except Err Inits :=
      (List.range (upto - next)).flatMapM fun j => do
        let a ← dmiInits.memberDefault env 1000 ci path (next + j) true
        pure (a ++ env.memberDone ci path (next + j) ++ env.anonDone ci path (next + j) a)
    match cs with
    | [] =>
      -- a union's members other than the one designated are not initialized ([dcl.init.aggr]/6)
      if ci.isUnion then pure []
      else if omittedOk ci.members.length then omitted ci.members.length
      else err env "a member without an initializer cannot be initialized from {}"
    | .desig n i :: rest =>
      -- [dcl.init.aggr]/21: at most one explicitly initialized element of a union
      if ci.isUnion && next > 0 then err env "a union is initialized by more than one designator" else
      -- [dcl.init.aggr]/3.1: the lookup set of the identifier in the class
      let found := (env.lookupMember ci.id n).bind fun mf => if mf.decl == ci.id then mf.ent.bind (·.field) else none
      match found.bind (fun (k, j) => if j.isNone then (ci.members[k]?).map (·, k) else none) with
      | none =>
        -- [dcl.init.aggr]/5: a member of an anonymous union member makes that member the
        -- explicitly initialized element, initialized by the designated-initializer-list `{D}`
        match found.bind (fun (k, j) => if j.isSome then (ci.members[k]?).map (k, ·) else none) with
        | some (k, am) =>
          if k < next then err env s!"the designator '.{n}' is out of order or repeated"
          else if !omittedOk k then err env "a member without an initializer cannot be initialized from {}"
          else do
            let skipped ← omitted k
            let a ← initBraced fuel env am.ty (path ++ [k]) [.desig n i]
            let b ← initDesig fuel env ci path (k + 1) rest
            -- [except.ctor]/3: the variant member designated, once initialized, is known to be initialized (S60)
            pure (skipped ++ a ++ env.anonDone ci path k a ++ b)
        | none => err env s!"no member named '{n}'"
      | some (m, k) =>
        -- [dcl.init.list]/3.1: designators in non-decreasing element order;
        -- [dcl.init.general]/20: no identifier twice
        if k < next then err env s!"the designator '.{n}' is out of order or repeated"
        else if !ci.isUnion && !omittedOk k then err env "a member without an initializer cannot be initialized from {}"
        else do
          let skipped ← if ci.isUnion then pure [] else omitted k
          -- a member of a union other than the first is not zeroed with the union
          -- ([dcl.init.general]/5), so what its clause leaves is value-initialized here
          let a ← initDesignated fuel env m.ty (path ++ [k]) i
          -- S65: but of its subobjects a user-provided constructor initializes (`Env.zeroOutside`)
          let skipped := if ci.isUnion && k > 0 && !isScalarTy m.ty then
              env.zeroOutside 1000 m.ty (path ++ [k]) (uninitPaths 1000 a) else skipped
          let b ← initDesig fuel env ci path (k + 1) rest
          pure (skipped ++ a ++ env.memberDone ci path k ++ b)
    | _ :: _ => err env "an initializer-clause without a designator appertains to no base class"
/-- A designated-initializer-list for the aggregate class `ci` ([dcl.init.aggr]/4): the
initializer-clauses of its initializer-list, before the designated ones, each appertain to a base
class subobject, in order, so the subset allows one for each base class itself; a designator names a
non-static data member of the class, or of a base class through aggregate bases, by a lookup set
with one subobject, whose associated element is the direct base class subobject on its path
([dcl.init.aggr]/3). Each base class subobject is then initialized from its clause, or
copy-initialized from the designated-initializer-list of the designators associated with it (/5),
not from both; the associated elements are in non-decreasing element order ([dcl.init.list]/3.1). -/
def initDesigList (fuel : Nat) (env : Env) (ci : ClassInfo) (path : List Nat) (cs : List Init) : Except Err Inits :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 => do
    let pre := cs.takeWhile (!isDesig ·)
    let rest := cs.drop pre.length
    -- [dcl.init.general]/1: designated-initializer-list
    if rest.any (!isDesig ·) then return ← err env "an initializer-clause without a designator follows a designator"
    let nb := ci.bases.length
    if nb == 0 then
      if !pre.isEmpty then err env "an initializer-clause without a designator appertains to no base class"
      else initDesig fuel env ci path 0 rest
    else
      -- [dcl.init.aggr]/3.1, /4: a designator whose lookup set in the class is not in the class's own
      -- scope names a member of a base class ([class.member.lookup]/5), with one subobject, whose
      -- associated element is the direct base class subobject on its path; one the lookup does not
      -- find is left to the first base class to diagnose
      let assoc (c : Init) : Except Err (Option Nat) := match c with
        | .desig n _ => match env.lookupMember ci.id n with
          | some mf =>
            if mf.decl == ci.id then pure none
            else match mf.path with
              | some (j :: _) => pure (some j)
              | _ => err env s!"the designator '.{n}' names a member of more than one base class subobject"
          | none =>
            if (Lookup.classifyAt env.log env.point env.access (.member ci.id) n).ambiguous then err env (Lookup.ambiguousMessage n)
            else pure (some 0)
        | _ => pure none
      let as ← rest.mapM assoc
      let nbcs := (as.takeWhile (·.isSome)).length
      let bcs := rest.zip (as.take nbcs |>.map (·.getD 0))
      let own := rest.drop nbcs
      if (as.drop nbcs).any (·.isSome) then return ← err env "a designator of a member of the base class follows one of a member of the class"
      -- [dcl.init.list]/3.1: the associated elements in non-decreasing order
      let rec ordered : List (Init × Nat) → Except Err Unit
        | (_, j) :: rest@((.desig n _, k) :: _) =>
          if k < j then err env s!"the designator '.{n}' is out of order or repeated" else ordered rest
        | _ => pure ()
      ordered bcs
      if pre.length > nb then return ← err env "more initializer-clauses without a designator than base classes"
      let baseInits ← (List.range nb).flatMapM fun j => do
        let some (b, _) := ci.bases[j]? | err env "internal: the base class"
        -- [except.ctor]/3: the base class subobject, once initialized, is known to be initialized
        let done := env.memberDone ci path j
        let some bi := env.cls? b | err env "internal: the base class"
        let bt : Ty := .classT b
        let mine := (bcs.filter (·.2 == j)).map (·.1)
        (· ++ done) <$> match pre[j]?, mine with
        | none, [] => dmiInits.memberDefault env 1000 ci path j true
        | none, _ => initBraced fuel env bt (path ++ [j]) mine
        | some c, [] => do
          -- the clause appertains to the base class subobject itself (/15)
          match c with
          | .expr e =>
            let r ← elabExpr fuel env e
            if bi.aggregate && !bi.members.isEmpty && (rvalue r).ty != bt && (env.baseSteps (rvalue r).ty bt).isNone then
              return ← err env "the initializer-clause appertains to a member of the base class, not to a base class subobject"
          | _ => pure ()
          pure (← initElided fuel env bt (path ++ [j]) [c]).1
        | some _, _ => err env "the base class subobject is initialized both by an initializer-clause and by designators"
      pure (baseInits ++ (← initDesig fuel env ci path nb own))
/-- A member named by a designator, initialized with its brace-or-equal-initializer
([dcl.init.aggr]/5): `= e` copy-initializes it, with no brace elision, and narrowing is
ill-formed; a braced list list-initializes it. -/
def initDesignated (fuel : Nat) (env : Env) (ty : Ty) (path : List Nat) (i : Init) : Except Err Inits :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    let elided : Except Err Inits := do pure (← initElided fuel env ty path [i]).1
    match i, ty with
    | .list _, .ref .. => elided
    | .list sub, _ => do pure (env.markUninit ty path (← initBraced fuel env ty path sub))
    | .expr _, .array _ et n =>
      match strFor et i, et with
      | some s, .basic b => initString env b n path s
      | _, _ =>
        if env.dialect.designatedElision then elided
        else err env "an array member is initialized by a braced list or a string literal"
    | .expr e, .classT _ => do
      let r ← elabExpr fuel env e
      if env.dialect.designatedElision && (rvalue r).ty != ty then elided
      else pure (env.markUninit ty path [(path, ← convertTo env ty r)])
    | .expr _, _ => elided
    | .desig .., _ => err env "a designator names a direct member only"
/-- The object at `path` list-initialized from the clauses of a braced-init-list
([dcl.init.list]/3). What the clauses do not initialize is value-initialized, which the
zeroing of the object provides ([dcl.init.aggr]/6, [dcl.init.general]/8). -/
def initBraced (fuel : Nat) (env : Env) (ty : Ty) (path : List Nat) (cs : List Init) (direct : Bool := false) :
    Except Err Inits :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    match ty, cs with
    | .classT id, _ =>
      match env.cls? id with
      | none => err env "the class is incomplete here"
      | some ci =>
        if cs.any isDesig then
          -- [dcl.init.list]/3.1
          if ci.aggregate then do
            -- [dcl.init.aggr]/10: the destructor of each element, from here
            ci.members.forM fun m => if m.anon then pure () else env.dtorCheck m.ty
            initDesigList fuel env ci path cs
          else err env "designated initializers need an aggregate class"
        else do
          let single ← (match cs with
            | [.expr e] => do
              let r ← elabExpr fuel env e
              -- [dcl.init.list]/3.2: an element of the same class, or for an aggregate of a
              -- derived class, initializes the object; for a class that is not an aggregate this
              -- is its copy constructor (/3.7)
              if (rvalue r).ty == ty || (ci.aggregate && (env.baseSteps (rvalue r).ty ty).isSome) then
                pure (some [(path, ← if direct then convertDirect env ty r else convertTo env ty r)])
              else pure none
            | _ => pure none : Except Err (Option Inits))
          match single with
          | some inits => pure inits
          | none =>
            if ci.aggregate then do
              -- [dcl.init.list]/3.4; [dcl.init.aggr]/10: the destructor of each element, from here
              ci.members.forM fun m => if m.anon then pure () else env.dtorCheck m.ty
              let (inits, rest) ← initMembers fuel env ci path 0 cs
              -- [dcl.init.aggr]/15: every clause must appertain to an element
              if rest.isEmpty then pure inits else err env "too many initializers for the class"
            else if cs.isEmpty && !ci.defaultDeleted then do
              -- [dcl.init.list]/3.5: value-initialization ([dcl.init.general]/8); S83: its zero-initialization's padding bits
              -- marked (`TExpr.padding .zero`), here for a direct-list-initialization, by `dmiInits` for a copy-list-initialization
              let is ← dmiInits env 1000 ty path !direct
              pure (if direct && !ci.userDefault then (path, .padding .zero) :: is else is)
            -- [dcl.init.list]/3.7: the constructors, with the elements as arguments
            else classArgs fuel env ci cs (.list direct) path
    | _, _ =>
    if cs.any isDesig then err env "designated initializers need an aggregate class"   -- [dcl.init.list]/3.1
    else
    match ty, cs with
    | .array _ et n, _ =>
      match cs, cs.head?.bind (strFor et) with
      | [_], some s =>
        match et with
        | .basic b => initString env b n path s
        | _ => err env "internal: string for a non-character array"
      | _, _ => do
        let (inits, rest) ← initElems fuel env et n path 0 cs
        -- [dcl.init.aggr]/15: every clause must appertain to an element
        if rest.isEmpty then pure inits else err env "too many initializers for the array"
    | _, [] => pure []
    | _, [.expr e] => initScalar fuel env ty path e false
    | _, [.list sub] =>
      if env.dialect.scalarBraces then initBraced fuel env ty path sub
      else err env "braces around the initializer of a scalar are nested"
    | _, _ => err env "too many initializers for a scalar"
/-- The value of a prvalue of type `ty` list-initialized from `cs`: copy-list-initialization,
or direct with `direct` ([dcl.init.list]/3). -/
def listValue (fuel : Nat) (env : Env) (ty : Ty) (cs : List Init) (direct : Bool) : Except Err TExpr :=
  match fuel with
  | 0 => err env "initializer too long"
  | fuel + 1 =>
    match ty, cs with
    | .classT _, _ => do
      let inits ← initBraced fuel env ty [] cs direct
      -- a constructor or a copy initializes the object itself
      match wholeInit [] inits with
      | some e => pure e
      | none => pure (.build ty (env.buildInits ty inits))
    | .array .., _ | .ref .., _ | .basic .void, _ | .func .., _ =>
      err env "this list-initialization is not in the reference yet"
    | _, [.expr e] => do
      match ← initScalar fuel env ty [] e direct with
      | [(_, v)] => pure v
      | _ => err env "internal: a scalar initializer"
    | _, _ => do
      match ← initBraced fuel env ty [] cs with
      | [] => pure (zeroValue env ty)
      | [(_, v)] => pure v
      | _ => err env "internal: a scalar initializer"

/-- S62: the initialization of the object of type `ty` (with top-level const `c`) a new-expression creates ([expr.new]/24): by
the rules of [dcl.init] a declaration of that type with that initializer follows (`initFor`, `parenInit`, a default-initialization's
default member initializers, `elabVar`), as writes to its subobjects, and whether it is zero-initialized first: omitted, a
default-initialization ([dcl.init.general]/7: of a const object, a const-default-constructible type); otherwise a
direct-initialization by the new-initializer, `()` a value-initialization (/16.4), a parenthesized expression-list /16.6, a
braced-init-list a direct-list-initialization ([dcl.init.list]/1). The temporaries of the new-initializer are the
full-expression's: a reference member bound to one does not extend it ([class.temporary]/6: "persists until the completion of
the full-expression containing the new-initializer"). -/
def newInits (fuel : Nat) (env : Env) (ty : Ty) (c : Bool) (init : Option Init) (paren : Bool) : Except Err (Bool × Inits) :=
  match fuel with
  | 0 => err env "initializer too deeply nested"
  | fuel + 1 =>
    let isArray := match ty with | .array .. => true | _ => false
    let wholeOrZeroed (inits : Inits) : Except Err (Bool × Inits) :=
      match wholeInit [] inits with
      | some _ => pure (false, inits)
      -- S65: but of the subobjects a user-provided constructor initializes (`Env.zeroSplit`)
      | none => pure (env.zeroSplit ty (true, inits))
    match init with
    | none =>
      -- [dcl.init.general]/7: default-initialization calls the default constructor ([class.default.ctor]/2: not deleted)
      if env.defaultDeleted ty then err env (withReason "the default constructor of the allocated type of the new-expression is deleted ([dcl.init.general]/7, [class.default.ctor]/2)" (env.defaultText ty))
      else if c && !env.constDefault ty then
        err env "a new-expression default-initializes a const object whose type is not const-default-constructible ([dcl.init.general]/7)"
      else do pure (false, ← dmiInits env 1000 ty [])
    | some (.list []) =>
      if paren then do
        -- [dcl.init.general]/16.4: `()`, value-initialization (as `T()`, [expr.type.conv]/2)
        let r ← elabExpr fuel env (.valueInit c ty)
        pure (false, [([], r.e)])
      else do wholeOrZeroed (← initBraced fuel env ty [] [] true)
    | some (.list args) =>
      if paren then
        match ty with
        | .classT id =>
          match env.cls? id with
          | none => err env "the class is incomplete here"
          | some ci => do
            let same ← (match args with
              | [.expr e] => do
                let r ← elabExpr fuel env e
                if (rvalue r).ty == ty then pure (some (← copyFrom env id r true))
                else if (env.baseSteps (rvalue r).ty ty).isSome then pure (some (← convertDirect env ty r))
                else pure none
              | _ => pure none : Except Err (Option TExpr))
            match same with
            | some v => pure (false, [([], v)])
            | none =>
              -- /16.6.2.2: a parenthesized aggregate initialization
              if ci.aggregate then err env "a parenthesized aggregate initialization is not in the reference yet"
              else do pure (false, ← classArgs fuel env ci args .direct [])
        | .array .. => err env "a parenthesized aggregate initialization is not in the reference yet"
        | _ => match args with
          | [.expr e] => do pure (false, [([], ← convertDirect env ty (← elabExpr fuel env e))])
          | _ => err env "a scalar is initialized from one expression"
      else match args, isArray with
        | [.expr e], false =>
          if isScalarTy ty then do pure (true, ← initScalar fuel env ty [] e true)
          else do wholeOrZeroed (← initBraced fuel env ty [] [.expr e] true)
        | cs, _ => do wholeOrZeroed (← initBraced fuel env ty [] cs true)
    | some _ => err env "internal: a new-initializer"

/-- S64: the initialization of an element of an array new-expression's array object of elements of type `t` (const `c`)
that its new-initializer provides no initializer for, relative to the element, and whether it is zero-initialized first:
/9's hypothetical element, "copy-initialized from an empty initializer list" for a braced-init-list (as aggregate
initialization initializes an element without a clause, [dcl.init.aggr]/6.2: `initElems`'s, then its default member
initializers), default-initialized without a new-initializer and value-initialized for `()` (/24: [dcl.init.general]/6.2,
/8.2: each element of the array so initialized), each followed by the step that records it known to be initialized
([except.ctor]/3). -/
def newRestInits (fuel : Nat) (env : Env) (t : Ty) (c : Bool) (init : Option Init) (paren : Bool) : Except Err (Bool × Inits) :=
  match fuel with
  | 0 => err env "initializer too deeply nested"
  | fuel + 1 =>
    match init with
    | some (.list _) =>
      if paren then
        match t with
        | .array .. => err env "a value-initialized array new-expression of an array of arrays is not in the reference yet"
        | _ => do
          let (z, is) ← newInits fuel env t c (some (.list [])) true
          pure (z, is ++ env.doneAt [] t)
      else if env.emptyListOk t then do
        -- S65: not zero-initialized where a user-provided constructor initializes it or its subobjects (`Env.zeroSplit`)
        let is ← dmiInits env 1000 t [] true
        let (z, is) := match wholeInit [] is with
          | some _ => (false, is)
          | none => env.zeroSplit t (true, is)
        pure (z, is ++ env.doneAt [] t)
      else err env "an element of the array the new-expression creates that its new-initializer provides no initializer for, or the hypothetical element of /9, cannot be copy-initialized from an empty initializer list ([expr.new]/9, [dcl.init.aggr]/6.2)"
    | none => do
      let (z, is) ← newInits fuel env t c none false
      pure (z, is ++ env.doneAt [] t)
    | some _ => err env "internal: a new-initializer"

/-- S64: `countInit` within the elaboration's mutual block, its fuel decreasing (`initElided`'s too). -/
def countElems (fuel : Nat) (env : Env) (et : Ty) (cs : List Init) (k : Nat) : Except Err Nat :=
  match fuel with
  | 0 => pure k
  | fuel + 1 =>
    if cs.isEmpty then pure k
    else do
      let (_, rest) ← initElided fuel env et [] cs
      if rest.length == cs.length then pure k else countElems fuel env et rest (k + 1)
end

/-- The number of elements the clauses initialize in an array of `et`, which depends on the
types of expressions where an element is of class type ([dcl.init.aggr]/11, /15). -/
def countInit (fuel : Nat) (env : Env) (et : Ty) (cs : List Init) (k : Nat) : Except Err Nat :=
  match fuel with
  | 0 => pure k
  | fuel + 1 =>
    if cs.isEmpty then pure k
    else do
      let (_, rest) ← initElided 1000000 env et [] cs
      -- an element that uses no clause (an array of no elements) ends the count
      if rest.length == cs.length then pure k else countInit fuel env et rest (k + 1)


/-- The case and default labels of a switch body, not entering nested switches
([stmt.switch]/4). -/
def labels : Stmt → List Expr × Nat
  | .caseS _ e s => let (cs, d) := labels s; (e :: cs, d)
  | .defaultS _ s => let (cs, d) := labels s; (cs, d + 1)
  | .block ss => ss.attach.foldl (fun (acc : List Expr × Nat) ⟨s, _⟩ =>
      let (cs, d) := labels s; (acc.1 ++ cs, acc.2 + d)) ([], 0)
  | .ifS _ _ _ t e =>
    let (c1, d1) := labels t
    match e with
    | some e => let (c2, d2) := labels e; (c1 ++ c2, d1 + d2)
    | none => (c1, d1)
  | .whileS _ _ b => labels b
  | .doS _ b _ => labels b
  | .forS _ _ _ _ b => labels b
  | _ => ([], 0)

/-- Declares a variable or a parameter, the declaration with event `id` and key `key`: the variable
of the table whose key it has, or else a new one (MODEL.md 3), decided before its ID is stored. `prior`
is what the innermost lookup found of its name before it. -/
def declare (env : Env) (id : Option Nat) (prior : Ref) (name : String) (c : Bool) (ty : Ty) (global : Bool)
    (key : VarKey) : Except Err (Env × VarId) :=
  -- [basic.scope.scope]/4: a second declaration of a name in a scope conflicts, except that a
  -- variable may hide an enumeration's name (/2)
  let conflicts := prior.decls.any fun i => match env.entity i with
    | some v => !v.isType
    | none => false
  -- [basic.scope.block]/2: nor with a declaration of the parent scope of the substatement of a
  -- `for` statement, its init-statement's, or of a function body, the parameters
  if conflicts && prior.parent && env.guarded == some env.depth then
    err env s!"redeclaration of '{name}' {env.guardMsg}"
  else if conflicts then err env s!"redeclaration of '{name}'"
  else
    let (env, x) := env.declareVar key
    -- [namespace.udecl]/10
    if env.usingConflicts prior.via (.var (some x)) then err env (Lookup.usingConflictMessage name) else
    let v : VarInfo := { var := some x, const := c, ty := ty, global := global, level := env.level, tryLevel := env.tryLevel }
    -- its type, for constant evaluation of addresses into it (`Consts.types`)
    let env := { env with consts := { env.consts with types := (.var x, ty) :: env.consts.types } }
    .ok (env.bind id v, x)


/-- The type of a variable declared with an omitted array bound, from its initializer. -/
def completeBound (env : Env) (d : VarDecl) : Except Err Ty :=
  match d.ty, d.init with
  | .array c et _, some i =>
    let str := match i with
      | .list [c] => strFor et c
      | c => strFor et c
    match str, i with
    | some s, _ => pure (.array c et s.units.length)                 -- [dcl.init.string]/1
    -- [dcl.init.aggr]/11: not an empty braced-init-list
    | none, .list [] =>
      if env.dialect.zeroLengthArray then pure (.array c et 0)
      else err env "an array without a bound cannot be initialized with {}"
    | none, .list cs => do pure (.array c et (← countInit 1000000 env et cs 0))
    | none, .expr _ => err env "an array needs a braced initializer or a string literal"
    | none, .desig .. => err env "internal: a designator"
  -- [basic.def]/5: an object shall not be defined with an incomplete type
  | _, _ => err env s!"the array '{d.name}' needs a bound or an initializer"

/-- The initialization of an object of type `ty` (not a reference) by an initializer, as
writes to its subobjects, and whether it is zero-initialized first: by a braced list or a
string literal ([dcl.init.aggr]/6, [dcl.init.string]/3). `direct` for `T x{...}`. -/
def initFor (env : Env) (ty : Ty) (i : Init) (direct : Bool) : Except Err (Bool × Inits) :=
  let isArray := match ty with | .array .. => true | _ => false
  -- an object initialized as a whole by a constructor or a copy is not zeroed first
  -- ([dcl.init.general]/9: value-initialization with a user-provided default constructor)
  let wholeOrZeroed (inits : Inits) : Except Err (Bool × Inits) :=
    match wholeInit [] inits with
    | some _ => pure (false, inits)
    -- S65: but of the subobjects a user-provided constructor initializes (`Env.zeroSplit`)
    | none => pure (env.zeroSplit ty (true, inits))
  match i, isArray with
  | .expr (.string _), true => do pure (true, ← initBraced 1000000 env ty [] [i])
  | .expr _, true => err env "an array needs a braced initializer or a string literal"
  | .expr e, false => do
    -- S92: the object is the target of an initializer designating an overload set ([over.over]/1)
    let r ← elabFor 100000 env ty e
    pure (false, [([], ← convertTo env ty r)])
  | .list [.expr e], false =>
    if isScalarTy ty then do pure (true, ← initScalar 1000000 env ty [] e direct)
    else do wholeOrZeroed (← initBraced 1000000 env ty [] [.expr e] direct)
  | .list cs, _ => do wholeOrZeroed (← initBraced 1000000 env ty [] cs direct)
  | .desig .., _ => err env "internal: a designator"

/-- Direct-initialization by a parenthesized expression-list ([dcl.init.general]/16): a
class by a constructor, or by copying an object of the class; a scalar from one expression
(/16.9). -/
def parenInit (env : Env) (ty : Ty) (i : Init) : Except Err (Bool × Inits) :=
  match ty, i with
  | .classT id, .list args =>
    match env.cls? id with
    | none => err env "the class is incomplete here"
    | some ci => do
      let same ← (match args with
        | [.expr e] => do
          let r ← elabExpr 100000 env e
          if (rvalue r).ty == ty then pure (some (← copyFrom env id r true))
          -- /16.6.2.1: from a derived class, the constructors
          else if (env.baseSteps (rvalue r).ty ty).isSome then pure (some (← convertDirect env ty r))
          else pure none
        | _ => pure none : Except Err (Option TExpr))
      match same with
      | some v => pure (false, [([], v)])
      | none =>
        -- /16.6.2.2: a parenthesized aggregate initialization
        if ci.aggregate then err env "a parenthesized aggregate initialization is not in the reference yet"
        else do pure (false, ← classArgs 1000000 env ci args .direct [])
  | .array .., _ => err env "a parenthesized aggregate initialization is not in the reference yet"
  | _, .list [.expr e] => do pure (false, [([], ← convertDirect env ty (← elabFor 100000 env ty e))])
  | _, _ => err env "a scalar is initialized from one expression"


/-- `constInit` for a constexpr variable, as far as the subset's constant evaluation finds: also a copy of an
object of a constant variable whose values it represents (by its cells, a constexpr variable's implicitly
defined copy constructor being constexpr, [class.copy.ctor]/12), and for a variable with automatic storage
duration (`auto`) the address of an object with automatic storage duration, constexpr-representable
immediately after its declaration, the smallest enclosing scopes of both that are not block scopes being one
function parameter scope ([expr.const.init]/2, /3; the subset has no lambdas and no requires-expressions). -/
def constInitCx (t : Target) (L : Layouts) (consts : Consts) (auto : Bool) : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e =>
    let rec autoAddr : Nat → TExpr → Bool
      | 0, _ => false
      | fuel + 1, x => match x with
        | .var .. | .strLit .. | .typeInfo _ | .extend .. => true
        | .member _ _ a => autoAddr fuel a
        | .deref (.index _ _ (.decay _ a) i) => autoAddr fuel a && (constEval t L consts i).isSome
        | _ => false
    constInit t L consts (fuel + 1) e ||
    -- for automatic storage duration, every pointer value constant evaluation finds that does not point into a temporary
    -- created within the evaluation: the objects it can point to are constexpr-referenceable from the point after the
    -- declaration ([expr.const.init]/2, /3), within the one function; pointer arithmetic and conversions to base and
    -- derived classes and dynamic_cast among them (S50; before, only `&x` forms, so `constexpr const int* p = a + 1;` and
    -- `constexpr const B* p = &d;` for automatic `a` and `d` were called ill-formed, bugs of S41 and S46)
    (auto && (constPtr t L consts e).any fun p => match p with
      | .elem a .. => !a.root.isTemp
      | .null | .fn _ => true) || match e with
      | .addr x | .decay _ x => auto && autoAddr fuel x
      | .build _ inits => inits.all (constInitCx t L consts auto fuel ·.2)
      | .inThis _ x => constInitCx t L consts auto fuel x
      -- a copy of a constant object, or of a temporary created within the evaluation (S48)
      | .load (.classT _) lv => match constPath t L consts lv with
        | some loc => (consts.copyOf L loc).isSome
        | none => false
      -- a class prvalue conditional or comma that initializes the object itself, for automatic storage duration with
      -- the addresses of objects with automatic storage duration too (S49)
      | .cond false .. | .comma .. => auto && (tempVals t L consts e).any (·.all fun (_, v) => match v with
        | .ptr (.elem a ..) => !a.root.isTemp
        | _ => true)
      | _ => false

/-- Whether the glvalue designates an object with automatic storage duration or a subobject of one. -/
def autoRoot : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, x => match x with
    | .var _ g | .extend _ g _ _ => !g
    | .member _ _ a | .base _ _ a | .deref (.index _ _ (.decay _ a) _) => autoRoot fuel a
    | _ => false

/-- Whether an expression of an initialization takes the address of an object with automatic storage duration. -/
def autoAddrOf : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e => (match e with
    | .addr x | .decay _ x => autoRoot 1000 x
    | _ => false) || e.kids.any (autoAddrOf fuel)

/-- [dcl.constexpr]/6, [expr.const.init]/4: the verdict on the initialization `inits` of a constexpr variable,
with static storage duration if `static`: `none` if it is constant-initializable as far as the subset's
constant evaluation finds (`constInit`, or `constInitAuto` for automatic storage duration), otherwise the
first rule that makes one of its expressions not a constant expression, or `unknown`. -/
def constexprVerdict (t : Target) (L : Layouts) (consts : Consts) (notUsable : VarId → Bool) (callWhy : Lookup.FunId → Bool → NotConstant)
    (static : Bool) (inits : Inits) : Option NotConstant :=
  inits.findSome? fun (_, e) =>
    if constInit t L consts 1000 e then none
    else if constInitCx t L consts (!static) 1000 e then none
    -- a pointer into a temporary created within the evaluation (S48)
    else if (constPtr t L consts e).any (fun p => match p with | .elem a .. => a.root.isTemp | .null | .fn _ => false) then
      some .tempResult
    else some (match whyNot t L consts notUsable callWhy 1000 e with
      | .unknown => if static && autoAddrOf 1000 e then .automatic else .unknown
      | r => r)

/-- The values a constant initialization writes to the scalars of an object of type `ty`, by their paths, in the order of
the writes: a scalar's by `constEval`, a prvalue of class type built by aggregate or value initialization by its
parts, a copy of an object of a constant variable by its cells; the steps that record construction states
and dynamic types write none. S57: with the records of the active members of its unions (`CVal.unionRec`): each
initialization of a subobject makes the members of the unions it goes through active (`unionMarks`), a zero-initialization
or a `build` of a union its first member (`zeroMark`), `TExpr.endActive` none. `none` if a value is not one the subset's
constant evaluation represents (`constEval`, `constPtr`, `constMemPtr`). -/
def constVals (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) : Nat → Inits → Option (List (List Nat × CVal))
  | 0, _ => none
  | _ + 1, [] => some []
  | fuel + 1, (p, e) :: rest => do
    let here ← (match e with
      | .setState .. | .done .. | .fullStart | .fullEnd => some []
      | .inThis _ x => constVals t L consts ty fuel [(p, x)]
      | e => do
        let own ← (match e with
      | .setDynamic .. => some []
      | .zero _ => some (zeroMark L ty p)
      | .endActive => some [(p, CVal.unionRec none)]
      | .uninit _ | .padding _ => some []
      | .build _ inits =>
        (constVals t L consts (L.typeAt ty p) fuel inits).map fun vs =>
          (if buildZeroes inits then zeroMark L ty p else []) ++ vs.map fun (q, v) => (p ++ q, v)
      -- a copy of a constant object's subobject, or of a temporary's created within the evaluation (S48)
      | .load (.classT _) lv => do
        let vs ← consts.copyOf L (← constPath t L consts lv)
        some (vs.map fun (q, v) => (p ++ q, v))
      | e =>
        let scalar : Option (List (List Nat × CVal)) := match constEval t L consts e with
          | some v => some [(p, .int v)]
          | none => match constPtr t L consts e with
            | some v => some [(p, .ptr v)]
            | none => (constMemPtr t L consts e).map fun v => [(p, .memPtr v)]
        -- a class prvalue conditional or comma that initializes the subobject itself ([dcl.init.general]/15.6.1,
        -- [expr.cond]/7, [expr.comma]/1): the values `tempVals` gives (S49)
        match e with
        | .cond false .. | .comma .. => match tempVals t L consts e with
          | some vs => some (vs.map fun (q, v) => (p ++ q, v))
          | none => scalar
        | _ => scalar : Option (List (List Nat × CVal)))
        pure (unionMarks L ty p ++ own) : Option (List (List Nat × CVal)))
    let more ← constVals t L consts ty fuel rest
    pure (here ++ more)

/-- [dcl.constexpr]/6: the rule a constexpr variable's type breaks, if any: [basic.types.general]/9, a literal
type, with the subset's constructors and destructors: an implicitly declared or defaulted one is constexpr
when defined ([class.default.ctor]/4, [class.copy.ctor]/13, [class.dtor]/9: "A defaulted destructor is a
constexpr destructor"; [dcl.fct.def.default]/3), a user-provided one when declared `constexpr` ([dcl.constexpr]/2;
S51, before never), an inherited one when its base class's is. -/
def Env.literal (env : Env) : Nat → Ty → Bool
  | 0, _ => false
  | fuel + 1, ty => match ty with
    | .array _ e _ => env.literal fuel e
    | .classT id => match env.cls? id with
      | none => false
      | some ci =>
        -- [basic.types.general]/9: a constexpr constructor that is not a copy or move constructor (S91: the move)
        let constexprCtor (c : CtorInfo) : Bool :=
          !c.deleted && !c.copy && !c.move && match c.inh with
            | none => !c.user || c.constexpr
            | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' => c'.fn == c.fn && (!c'.user || c'.constexpr) && c'.inh.isNone
        -- an aggregate union type: no variant members, or one of non-volatile literal type
        let unionOk (u : ClassInfo) : Bool := u.members.isEmpty || u.members.any (env.literal fuel ·.ty)
        let memberOk (m : MemberInfo) : Bool :=
          if m.anon then match m.ty with
            | .classT u => (env.cls? u).any unionOk
            | _ => false
          else env.literal fuel m.ty
        -- a constexpr destructor (a user-provided one declared `constexpr`, S51)
        (!ci.userDtor || ci.dtorConstexpr) && !ci.dtorDeleted &&
          (if ci.isUnion then (ci.aggregate && unionOk ci) || ci.ctors.any constexprCtor
           else ci.members.all memberOk && (ci.aggregate || ci.ctors.any constexprCtor))
    | _ => true

/-- Whether a constant value points to or past an object with automatic storage duration: constant evaluation does
not keep such a value (MODEL.md 9.2 [I]), since where it is constexpr-representable ([expr.const.init]/3) depends on
the point of its use. -/
def CVal.automatic : CVal → Bool
  | .ptr (.elem a ..) => !a.root.static
  | _ => false

/-- The initializations of the temporaries a reference's initialization `inits` extends that its constant
evaluation reaches (`reachedExtends`), part of its constant initialization ([dcl.constexpr]/6,
[expr.const.init]/4). -/
def extendedInits (t : Target) (L : Layouts) (consts : Consts) (inits : Inits) : Inits :=
  inits.flatMap fun (_, e) => (reachedExtends t L consts 1000 e).map fun (_, _, v) => ([], v)

/-- S54: one value of `Env.identify`: a pointer into a string literal object of an evaluation of a string-literal within the
constant evaluation just done (`CRoot.str _ _ none`) with the identity `env.nextStr` ([basic.compound]/4: the evaluation
it is associated with; each such scalar a value of its own evaluation, the pure evaluators evaluating each
string-literal of an expression once), the counter advanced; any other value as it is. -/
def Env.identifyStep (acc : Env × List (List Nat × CVal)) (pv : List Nat × CVal) : Env × List (List Nat × CVal) :=
  let (env, out) := acc
  match pv with
  | (p, .ptr (.elem { root := .str b us none, path := lp } i n s)) =>
    ({ env with nextStr := env.nextStr + 1 }, out ++ [(p, .ptr (.elem { root := .str b us (some env.nextStr), path := lp } i n s))])
  | pv => (env, out ++ [pv])

/-- S54: the values `vals` kept in `Env.consts` with an identity for each evaluation of a string-literal they point into,
so a later constant evaluation compares two values of one evaluation as one object (`cmpPtr`, the machine's `valOfC`):
`q = p`'s value is `p`'s. -/
def Env.identify (env : Env) (vals : List (List Nat × CVal)) : Env × List (List Nat × CVal) :=
  vals.foldl Env.identifyStep (env, [])

/-- The values of a constant-initialized variable `id` usable in constant expressions, of type `ty`, initialized by
`inits` (a reference by the pointer to what it refers to), into `Env.consts` where constant evaluation represents
them (`constVals`), the last write first, which `constCell` reads; with the temporary a reference binds to and
extends (`tmp`), whose values are kept too ([expr.const.init]/8: a temporary object of const-qualified literal type
whose lifetime is extended to that of a variable usable in constant expressions is potentially usable). Otherwise,
and for values that point to an object with automatic storage duration (`CVal.automatic`), the variable is in
`Env.unread`. -/
def Env.storeConst (env : Env) (id : VarId) (ty : Ty) (inits : Inits) : Env :=
  let L := env.layouts
  -- its bit-fields hold their writes reduced (`bitVals`, S49); (S54) each pointer into a string literal object of an
  -- evaluation of a string-literal within the constant evaluation given its identity (`Env.identify`)
  let keep (env : Env) (o : Obj) (t : Ty) (vals : List (List Nat × CVal)) : Env :=
    let (env, vals) := env.identify vals
    { env with consts := { env.consts with vals := (o, t, (bitVals env.target L t vals).reverse) :: env.consts.vals } }
  -- the values of the temporaries the reference extends (S43: those its constant evaluation reaches)
  -- ([expr.const.init]/8: of a const-qualified type; S43, before also the others, a bug of S41)
  let env := (inits.flatMap fun (_, e) => reachedExtends env.target L env.consts 1000 e).foldl (fun env (tid, tt, v) =>
    if !env.constObjs.contains (.temp tid) then { env with consts := { env.consts with unusable := .temp tid :: env.consts.unusable } }
    else match constVals env.target L env.consts tt 1000 [([], v)] with
    | some vs => if vs.any (·.2.automatic) then env else keep env (.temp tid) tt vs
    | none => env) env
  match constVals env.target L env.consts ty 1000 inits with
  | some vals => if vals.any (·.2.automatic) then { env with unread := id :: env.unread } else keep env (.var id) ty vals
  | none => { env with unread := id :: env.unread }

/-- The class an object of the type is or whose elements are, whose destructor destroying the object invokes. -/
def destroyedClass : Ty → Option ClassId
  | .array _ e _ => destroyedClass e
  | .classT c => some c
  | _ => none

/-- [dcl.constexpr]/6: the constexpr variable named `n` whose initialization meets the rule `r`: ill-formed with the rule in
the message, not in the reference yet where the subset cannot decide. -/
def Env.constexprError {α : Type} (env : Env) (n : String) (r : NotConstant) : Except Err α :=
  if r == .unknown then err env s!"the constant evaluation of the initializer of the constexpr variable '{n}' is not in the reference yet"
  else if r.stops then err env s!"the constant evaluation of the initializer of the constexpr variable '{n}' is not in the reference yet: {r.message}"
  else err env s!"the constexpr variable '{n}' is not constant-initializable: {r.message} ([dcl.constexpr]/6)"

/-- [dcl.constexpr]/6, [expr.const.init]: the constexpr variable `id`, named `n`, of type `ty`, with static storage
duration if `static`, initialized by `inits` in `env'` (from `env`): ill-formed with the rule in the message where
one of [expr.const.core]/2 or [expr.const.init]/4 makes the initialization not constant, not in the reference yet
where the subset cannot decide (`constexprVerdict`); otherwise constant-initialized and usable in constant
expressions (/5, /7: `Env.potential`, `Env.cxVars`), with its values in `Env.consts` if the subset's constant
evaluation represents them (`constVals`), else `Env.unread`. A literal type has constant destruction in the
subset: its destructor and those of its subobjects are defaulted, and destroy nothing a constant expression
cannot. -/
def Env.constexprVar (env env' : Env) (n : String) (id : VarId) (ty : Ty) (static : Bool) (inits : Inits) :
    Except Err Env := do
  let L := env'.layouts
  let all := extendedInits env'.target L env'.consts inits ++ inits
  match constexprVerdict env'.target L env'.consts env'.notUsable env'.callWhy static all with
  | some r =>
    for (_, e) in all do env.constImpl e
    env.constexprError n r
  | none =>
    let env' := { env' with potential := (id, true) :: env'.potential, cxVars := id :: env'.cxVars }
    let env' := if env'.consts.vals.any (·.1 == .var id) then env' else env'.storeConst id ty inits
    -- [dcl.constexpr]/6: "A constexpr variable that is an object, as well as any temporary to which a constexpr reference
    -- is bound, shall have constant destruction" ([expr.const.defns]/3): where its destruction invokes a user-provided
    -- constexpr destructor (`Consts.cxDtors`; a destruction that invokes none has no effect, S40's [I]), the hypothetical
    -- expression that destroys it, its lifetime considered to start within it, evaluated in the machine's constant mode
    -- (S55, `Env.constDestroy`; S51 to S54 stopped here); such an object is destroyed at termination after the others
    -- ([basic.start.term]/3, `Env.constDestruction`)
    let objs := (match ty with | .ref .. => [] | _ => [(Obj.var id, ty)]) ++
      ((inits.flatMap fun (_, e) => reachedExtends env'.target L env'.consts 1000 e).map fun (tid, tt, _) => (Obj.temp tid, tt))
    objs.foldlM (fun env' (o, t) => do
      if ((destroyedClass t).bind fun c => env'.consts.cxDtors.lookup c).isNone then return env'
      match env'.constDestroy o static t with
      | .ok () => pure (if static then { env' with constDestruction := o :: env'.constDestruction } else env')
      | .error r =>
        if r.stops then err env s!"the constant destruction of the constexpr variable '{n}' is not in the reference yet: {r.message}"
        else err env s!"the constexpr variable '{n}' does not have constant destruction: {r.message} ([dcl.constexpr]/6, [expr.const.defns]/3)") env'

/-- [expr.const.init]/6, /7: a reference is potentially-constant, so one declared with an initializer is usable in
constant expressions if it is constant-initialized (/4, /5): its initialization (`inits`, and the temporary `tmp` it
binds to and extends) a constant expression whose result is constexpr-representable, at namespace scope for static
storage duration (`static`; `constexprVerdict`, as for a constexpr variable). Whether it may be (`Env.potential`):
not where a rule of [expr.const.core]/2 or [expr.const.init]/4 makes its initialization not constant; where the
subset cannot decide, its uses in constant expressions are not in the reference yet (`Env.unread`). -/
def Env.potentialRef (env : Env) (id : VarId) (ty : Ty) (static : Bool) (inits : Inits) : Env :=
  let all := extendedInits env.target env.layouts env.consts inits ++ inits
  match constexprVerdict env.target env.layouts env.consts env.notUsable env.callWhy static all with
  | none => { env with potential := (id, true) :: env.potential }.storeConst id ty inits
  | some .unknown | some .tempResult | some .tempPtr | some .dynUnknownVia | some .constexprCall => { env with potential := (id, true) :: env.potential, unread := id :: env.unread }
  | some _ => { env with potential := (id, false) :: env.potential }

/-- [dcl.pre]/13: the verdict on the condition `e` of a static_assert-declaration, contextually converted to `bool`
([conv.general]/4): whether it is true, if the subset's constant evaluation finds it a constant expression
(`constEval`), otherwise the first rule of `NotConstant` its evaluation meets (`whyNot`), `unknown` where the subset
cannot decide (MODEL.md 9.2), which is not in the reference yet, never ill-formed. -/
def staticAssertVerdict (t : Target) (L : Layouts) (consts : Consts) (notUsable : VarId → Bool)
    (callWhy : Lookup.FunId → Bool → NotConstant) (e : TExpr) : Except NotConstant Bool :=
  match constEval t L consts e with
  | some v => .ok (v != 0)
  | none => .error (whyNot t L consts notUsable callWhy 1000 e)

/-- S52: the verdict of a static_assert-declaration's condition `b` at the point: `staticAssertVerdict`'s, except where it
finds the invocation of a defined constexpr function (`NotConstant.constexprCall`), where the machine's constant mode
evaluates the condition (`Env.constCall`). -/
def Env.assertVerdict (env : Env) (b : TExpr) : Except NotConstant Bool :=
  match staticAssertVerdict env.target env.layouts env.consts env.notUsable env.callWhy b with
  | .error r0 => if !r0.machine then .error r0 else match env.constCall b with
    | .ok (.int v) => .ok (v != 0)
    | .ok _ => .error .unknown
    | .error r => .error r
  | v => v

/-- [dcl.pre]/13: a static_assert-declaration at the point analysis has reached: its constant-expression,
contextually converted to `bool`, is a constant expression (`staticAssertVerdict`); if its value is false the
declaration fails and the program is ill-formed, the diagnostic including the text of the static_assert-message
(/14). The expression is a manifestly constant-evaluated one ([expr.const.defns]), not evaluated at run time: nothing
of it is kept (MODEL.md 14 [I]: the variables it names are not counted as odr-used, `Program` holding no expression
of it). -/
def Env.staticAssert (env : Env) (a : StaticAssert) : Except Err Unit := do
  let env := { env with line := a.line }
  let b ← toBool env (← elabExpr 100000 env a.cond)
  -- S52: an evaluation that invokes a defined constexpr function is the machine's constant mode's (`Env.constCall`)
  match env.assertVerdict b with
  | .ok true => pure ()
  | .ok false => err env (match a.msg with
      | some m => s!"static assertion failed: {m} ([dcl.pre]/13)"
      | none => "static assertion failed ([dcl.pre]/13)")
  | .error .unknown => do
    env.constImpl b
    err env "the constant evaluation of the condition of a static_assert-declaration is not in the reference yet"
  | .error r@(.tempPtr) | .error r@(.dynUnknownVia) | .error r@(.constexprCall) | .error r@(.notYet _) => err env s!"the constant evaluation of the condition of a static_assert-declaration is not in the reference yet: {r.message}"
  | .error r => err env s!"the condition of the static_assert-declaration is not a constant expression: {r.message} ([dcl.pre]/13)"

/-- The type of the subobject at `path` of an object of type `ty`. -/
def cellTy (L : Layouts) : Ty → List Nat → Option Ty
  | .array _ et _, _ :: rest => cellTy L et rest
  | .classT c, k :: rest => do
    let cl ← L.cls? c
    -- S56: after a class's members, the index of a virtual base class subobject of a most derived object
    -- (`ClassLayout.vbases`, as `Layouts.typeAt` reads it)
    let mt ← cl.members[k]? <|> (cl.vbases[k - cl.members.length]?).map Ty.classT
    cellTy L mt rest
  | t, [] => some t
  | _, _ :: _ => none

/-- Whether an expression names an object with automatic storage duration. -/
def autoRead : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e => (match e with
    | .var _ g | .extend _ g _ _ => !g
    | _ => false) || e.kids.any (autoRead fuel)

/-- A literal of the scalar type with the value the constant evaluation gives it (`constEval`): its bits for a
floating-point type, the underlying type's value for an enumeration. -/
def Env.litOf (env : Env) (t : Ty) (v : Int) : Option TExpr :=
  match t with
  | .basic b => some (if b.isFloating then .floatLit b v.toNat else .intLit b v)
  | .enumT id => some (.intLit (((env.enum? id).map (·.underlying)).getD .int) v)
  | _ => none

/-- The base-specifiers, by their indices among each class's bases, from an object of class `c` to its virtual base
class subobject of class `v` ([class.mi]/4, /6): direct base classes, the last step through the place of `v` among a
class's bases where it is a virtual base class; the first base that has it, in declaration order. -/
def vbaseSteps (L : Layouts) : Nat → Lookup.ClassId → Lookup.ClassId → Option (List Nat)
  | 0, _, _ => none
  | fuel + 1, c, v => do
    let cl ← L.cls? c
    (List.range cl.bases).findSome? fun k =>
      match (cl.members[k]? : Option Ty) with
      | some (.classT b) =>
        if cl.isVirtualSlot k && b == v then some [k]
        else if (L.cls? b).any (·.vbases.contains v) then (vbaseSteps L fuel b v).map (k :: ·)
        else none
      | _ => none

/-- `TExpr.base` along the base-specifiers `steps` from the glvalue `x` of class `c` ([conv.ptr]/3's glvalue form,
[dcl.init.ref]/5). -/
def baseChain (L : Layouts) : Lookup.ClassId → List Nat → TExpr → TExpr
  | _, [], x => x
  | c, k :: rest, x => match ((L.cls? c).bind (·.members[k]?) : Option Ty) with
    | some (.classT b) => baseChain L b rest (.base c k x)
    | _ => .base c k x

/-- The glvalue designating the subobject at `path` of an object of type `ty` that `x` designates: array elements by
subscripts, base class subobjects and members by their indices, as `Env.toBase` and member access name them
([expr.sub]/1, [expr.ref]/8). -/
def glvAt (L : Layouts) : Ty → List Nat → TExpr → Option TExpr
  | _, [], x => some x
  | .array c et n, k :: rest, x => glvAt L et rest (.deref (.index et false (.decay (.array c et n) x) (.intLit .long (Int.ofNat k))))
  | .classT c, k :: rest, x => do
    let cl ← L.cls? c
    match cl.members[k]? with
    | some mt => glvAt L mt rest (.member c k x)
    | none =>
      -- the virtual base class subobject of the most derived object of class `c` at the index of its virtual base
      -- class after its members (`Layouts.canon`): `TExpr.base` along base-specifiers to it (`vbaseSteps`), which
      -- `constPath` (S46) and the machine take to that subobject (S47; before, none, and the declaration stopped)
      let v ← cl.vbases[k - cl.members.length]?
      let steps ← vbaseSteps L 64 c v
      glvAt L (.classT v) rest (baseChain L c steps x)
  | _, _ :: _, _ => none

/-- An expression whose value is the constant value `v` of a scalar of type `t`: a literal (`Env.litOf`), the null
pointer value, the address of a variable's or a temporary's object or subobject, or of its element of an array, a
member pointer value; (S53) a pointer to or past an element of a string literal object, by an evaluation of a
string-literal of its code units, which the run-time policy makes the same object as every evaluation of such a
string-literal ([lex.string]/9; MODEL.md 9.2 [I]: the value the constant mode gives, from the evaluation of a
string-literal within it, could be another object only where that is unspecified; before S53 none, as no constant value
pointing into one was folded); none for a `type_info` object but by its address. -/
def Env.litOfVal (env : Env) (t : Ty) (v : CVal) : Option TExpr :=
  match v with
  | .int x => env.litOf t x
  | .memPtr none => some (.memPtr none)
  | .memPtr (some m) => if m.up.isEmpty && m.down.isEmpty then some (.memPtr (some m)) else none
  | .ptr .null => some .nullPtr
  -- S92: a pointer to a function
  | .ptr (.fn f) => some (.fnAddr f)
  -- the address of a `type_info` object, as a polymorphic `typeid`'s constant evaluation gives it (S50)
  | .ptr (.elem { root := .typeInfo ty, path := [] } 0 1 true) => some (.addr (.typeInfo ty))
  | .ptr (.elem { root := .str b us k, path := [] } i n false) =>
    if n == us.length then some (.index (.basic b) false (.decay (.array true (.basic b) us.length) (.strLit b us k)) (.intLit .long (Int.ofNat i))) else none
  | .ptr (.elem a i _ single) => do
    let rt ← env.consts.rootTy a.root
    let (o, g) ← (match a.root with | .obj o g => some (o, g) | _ => none)
    let glv ← glvAt env.layouts rt a.path (.var o g)
    -- a subscript's pointer, sequenced as written ([expr.sub]/1), to the element or past the end
    if single then
      if i == 0 then some (.addr glv) else some (.index (env.layouts.typeAt rt a.path) false (.addr glv) (.intLit .long 1))
    else some (.index (env.layouts.typeAt rt (a.path ++ [0])) false (.decay (env.layouts.typeAt rt a.path) glv) (.intLit .long (Int.ofNat i)))

/-- S56 (MODEL.md 9.2's S56 [D]): the steps of the folded form of an object of class `c` whose construction the constant mode
ran to completion that record the dynamic type of each most derived object of a dynamic class within it
(`Layouts.dynObjs`: the object itself, its members and array elements, its virtual base class subobjects' members), its
class, constructed, at each of its subobjects with a record of its own (`Layouts.ownersComplete`), as the last
`.setDynamic` step of its constructor gives them (`withDynamic`): a record of the dynamic type is no constituent value
([intro.object]/12), so the boundary does not carry it (`Eval.objVals`), and after a completed construction it is a
function of the type. None for a class without dynamic subobjects, so S55's folded form is unchanged
(`Formal/ConstDyn.lean`). S60: within a union, those of its active member only, by the union records of the constituent
values `vals` (`CVal.unionRec`, S57, through `unionActive`; `Layouts.dynObjsActive`), after every value; none within an
inactive member or a union without an active member (before S60 a dynamic object within a union stopped here, unreachable
while S13's union members of classes with non-trivial copy constructors stopped). -/
def Env.foldRecords (env : Env) (c : ClassId) (vals : List (List Nat × CVal)) : List (List Nat × TExpr) :=
  let L := env.layouts
  (L.dynObjsActive (unionActive vals) (.classT c)).map fun (p, k) => (p, .setDynamic k .constructed (L.ownersComplete k))

/-- S57 (MODEL.md 9.2's S57 [D]): the step of a folded initialization of an object of type `ty` (`Env.foldLits`,
`Env.foldInit`) that gives the union at `q` the active member its record `v` names (`CVal.unionRec`), at the record's place,
before the writes below it: the member `k` zero-initialized, which begins its lifetime ([dcl.init.general]/5, as the
machine's initialization of a subobject does, `Eval.initSub`), the writes after it overwriting its scalars; no member,
`TExpr.endActive`, the member the `build`'s zero-initialization made active no longer within its lifetime. `none` for a
record naming no member. -/
def unionFold (L : Layouts) (ty : Ty) (q : List Nat) (v : CVal) : Option (List (List Nat × TExpr)) :=
  match v.unionMember with
  | none => some [(q, .endActive)]
  | some k => match L.typeAt ty q with
    | .classT u => do
      let c ← L.cls? u
      let mt ← c.members[k]?
      pure [(q ++ [k], .zero mt)]
    | _ => none

/-- S55: the folded form of the initialization of an object of class `c` whose constituent values are `vals` (by their paths
from it): `TExpr.build` of the literals of its scalars (`Env.litOfVal` of each scalar's type), which zero-initializes the
object and writes them, each write through a union making the member it goes through active ([dcl.init.aggr]/8 as the
machine performs a `build`), so its constant initialization ([basic.start.static]/2), `Env.storeConst` and the machine's
constant phase invoke no function, and a run-time initialization writes the values without invoking one either
([dcl.constexpr]/4: the result an equivalent non-constexpr invocation would give). It records no construction state: an
object no constructor initializes is within its lifetime ([basic.life]/1), as after its constructor (MODEL.md 9.2 [D]).
S57: each union's record of its active member (`Eval.objVals`) by the step `unionFold` gives (before S57 the boundary stopped
on a union without an active member, and an active member without scalars after the first was not made active). -/
def Env.foldLits (env : Env) (c : ClassId) (vals : List (List Nat × CVal)) : Except NotConstant (List (List Nat × TExpr)) :=
  (vals.mapM fun (q, v) =>
    -- S57: a union's record (`Eval.objVals`) by the step that gives it its active member, or none
    if env.layouts.isUnionAt (.classT c) q then match unionFold env.layouts (.classT c) q v with
      | some xs => Except.ok xs
      | none => Except.error (NotConstant.notYet "a record of a union's active member that names no member")
    else match (cellTy env.layouts (.classT c) q).bind (env.litOfVal · v) with
    | some x => Except.ok [(q, x)]
    | none => Except.error (NotConstant.notYet "a value of a scalar of an object of class type that the folded initialization does not write")).map List.flatten

def Env.foldObject (env : Env) (c : ClassId) (vals : List (List Nat × CVal)) (pads : Option (List (Nat × Nat × Repr.Pad)) := none) :
    Except NotConstant TExpr := do
  let lits ← env.foldLits c vals
  match pads with
  -- S83: its padding bits, where the constant mode does not give them, first (`TExpr.padding .maybeZero`, `Eval.padMark`)
  | none => pure (.build (.classT c) (([], .padding .maybeZero) :: lits ++ env.foldRecords c vals))
  -- S85 (MODEL.md 9.1's S85 [D]): the padding states the initialization gave (`Eval.foldedPads`), last, so that they supersede
  -- the padding of the form's own steps, which stand for no step of the initialization (`Eval.evalInto`'s `.build`)
  | some rs => pure (.build (.classT c) (lits ++ env.foldRecords c vals ++ [([], .padding (.fold rs))]))

/-- S52 (`Env.foldStep` before S54): an expression of the initialization of an object of type `ty` at path `p` whose
constant evaluation invokes a defined constexpr function, replaced by the literal of the value the machine's constant mode
gives at the point (`Env.constCall`, `Env.litOfVal` of the scalar's type at its path); the first rule the evaluation
meets otherwise; any other expression unchanged. S55: a subobject of class type (a constructor's or a class result's
initialization) by the values of its scalars the constant mode gives (`Env.constObjCall`, the object `obj` its result
object's complete object if given), folded by `Env.foldObject`. -/
def Env.foldValue (env : Env) (ty : Ty) (pe : List Nat × TExpr) (obj : Option (Obj × Bool) := none) :
    Except NotConstant (List Nat × TExpr) :=
  let t := env.target
  let L := env.layouts
  let (p, e) := pe
  if (constEval t L env.consts e).isSome || (constPtr t L env.consts e).isSome || (constMemPtr t L env.consts e).isSome then
    .ok (p, e)
  else if !(whyNot t L env.consts env.notUsable env.callWhy 1000 e).machine then .ok (p, e)
  else match L.typeAt ty p with
    | .classT c => do
      let (vals, pads) ← env.constObjCall obj ty p e
      pure (p, ← env.foldObject c vals pads)
    | _ => do
      let v ← env.constCall e
      match (cellTy L ty p).bind (env.litOfVal · v) with
      | some x => .ok (p, x)
      | none => .error (.notYet "a value that is not a scalar of the object it initializes")

/-- S54: `e` with the initializer of each temporary a reference extends that its constant evaluation reaches, by the
choices of `reachedExtends` (a glvalue conditional's operand its constant condition selects, a comma's right operand, the
casts' operands; in a value, the temporaries its reference members extend), folded as `Env.foldValue` folds an
initialization of an object of the temporary's type: a scalar's initializer to the literal of its value, an aggregate's
(`build`) one scalar at a time. The `extend` keeps its temporary's ID, storage duration and type ([class.temporary]/6: the
temporary is the reference's, not the evaluation's), so `constInit`, `constInitCx`, `Env.storeConst` and
`extendedInits` judge `const int& r = f();` as they judge `const int& r = 4;` (MODEL.md 9.2 [D]); a class temporary whose
initializer is a call stays the constant mode's stop on class results (slice 3). -/
def Env.foldExtends (env : Env) : Nat → TExpr → Except NotConstant TExpr
  | 0, e => .ok e
  | fuel + 1, e =>
    match e with
    | .extend tmp g ty (.build t inits) => do
      let inits ← inits.mapM fun (p, x) => do env.foldValue ty (p, ← env.foldExtends fuel x) (some (.temp tmp, g))
      pure (.extend tmp g ty (.build t inits))
    | .extend tmp g ty v => do
      let (_, v) ← env.foldValue ty ([], ← env.foldExtends fuel v) (some (.temp tmp, g))
      pure (.extend tmp g ty v)
    | .constObj x => do pure (.constObj (← env.foldExtends fuel x))
    | .build t inits => do pure (.build t (← inits.mapM fun (p, x) => do pure (p, ← env.foldExtends fuel x)))
    | .addr x => do pure (.addr (← env.foldExtends fuel x))
    | .member c k x => do pure (.member c k (← env.foldExtends fuel x))
    | .base c k x => do pure (.base c k (← env.foldExtends fuel x))
    | .deref (.index et f (.decay aty x) i) => do pure (.deref (.index et f (.decay aty (← env.foldExtends fuel x)) i))
    | .memAccess y x m => do pure (.memAccess y (← env.foldExtends fuel x) m)
    | .comma a b => do pure (.comma a (← env.foldExtends fuel b))
    | .refGlv (.dynCastRef d c (.addr x)) => do pure (.refGlv (.dynCastRef d c (.addr (← env.foldExtends fuel x))))
    | .refGlv (.dynCheck d gl (.addr x)) => do pure (.refGlv (.dynCheck d gl (.addr (← env.foldExtends fuel x))))
    | .refGlv (.downcastRef d n (.addr x)) => do pure (.refGlv (.downcastRef d n (.addr (← env.foldExtends fuel x))))
    | .cond true c a b =>
      match constEval env.target env.layouts env.consts c with
      | some v => if v != 0 then do pure (.cond true c (← env.foldExtends fuel a) b)
                  else do pure (.cond true c a (← env.foldExtends fuel b))
      | none => .ok e
    | e => .ok e

/-- S52: the expressions of the initialization `inits` of an object of type `ty` whose constant evaluation invokes a
defined constexpr function (`whyNot` finds `NotConstant.constexprCall`), each replaced by the literal of the value the
machine's constant mode gives at the point (`Env.constCall`, `Env.litOfVal` of the scalar's type at its path), so the
variable's constant initialization, its values in `Env.consts` and the machine's constant phase never invoke the
function; the first rule an evaluation meets otherwise. The other expressions are unchanged. S54: the initializers of the
temporaries a reference extends that the evaluation reaches are folded first (`Env.foldExtends`, which leaves an expression
without such a temporary, or with one whose initializer needs no call, unchanged), and the expression is judged: where no call is left, it is kept with its folded temporaries (`const int& r = f();`; before, the constant
mode's result pointed into a temporary a reference extends within the evaluation, a stop). -/
def Env.foldStep (env : Env) (ty : Ty) (pe : List Nat × TExpr) (obj : Option (Obj × Bool) := none) :
    Except NotConstant (List Nat × TExpr) :=
  let t := env.target
  let L := env.layouts
  let (p, e) := pe
  do
    -- the address of a temporary a reference extends is constant whatever its initializer (`constPath` of `extend`)
    let e ← env.foldExtends 1000 e
    if (constEval t L env.consts e).isSome || (constPtr t L env.consts e).isSome || (constMemPtr t L env.consts e).isSome then
      .ok (p, e)
    else if !(whyNot t L env.consts env.notUsable env.callWhy 1000 e).machine then .ok (p, e)
    else env.foldValue ty (p, e) obj

/-- The initialization `inits` with every expression folded by `Env.foldStep` (S52), the first rule met otherwise. -/
def Env.foldCalls (env : Env) (ty : Ty) (inits : Inits) (obj : Option (Obj × Bool) := none) : Except NotConstant Inits :=
  inits.mapM (env.foldStep ty · obj)

/-- S77: the alignment the alignment-specifiers `specs` of a declaration require ([dcl.align]/2 to /4): each constant-expression an
integral constant expression ([expr.const.core]; `Env.constInt`, the constant mode included, as a bit-field's width), its value 0 or
an alignment value of the implementation (`alignmentValue`: a power of two up to the policy's `maxAlignment`, [basic.align]/4, /9),
the type-id form `alignof`'s ([dcl.align]/3, `Expr.alignofType`, with [expr.alignof]'s rules); the strictest nonzero one, none if
there is none (/4: then they have no effect). -/
def Env.alignOfSpecs (env : Env) (specs : List AlignSpec) : Except Err (Option Nat) := do
  let mut best : Nat := 0
  for sp in specs do
    let senv := { env with line := sp.line }
    let r := rvalue (← elabExpr 100000 senv sp.e)
    let v ← match intValue senv r with
      | none => do senv.constStop r.e; err senv "the constant-expression of an alignment-specifier shall be an integral constant expression ([dcl.align]/2)"
      | some (ev, _) => match senv.constInt ev with
        | none => do senv.constStop ev; err senv "the constant-expression of an alignment-specifier shall be an integral constant expression ([dcl.align]/2)"
        | some v => pure v
    if v != 0 then
      if !alignmentValue v then
        if v > 0 && (v.toNat &&& (v.toNat - 1)) == 0 then
          return ← err senv s!"the alignment-specifier requests the extended alignment {v}, which the implementation does not support ([dcl.align]/2, [basic.align]/9; the policy's strictest alignment is {maxAlignment})"
        return ← err senv s!"the constant expression of an alignment-specifier evaluates to {v}, which is not an alignment value ([dcl.align]/2, [basic.align]/4: a power of two)"
      best := max best v.toNat
  pure (if best == 0 then none else some best)

/-- S77: [dcl.align]/5: the alignment `a` the alignment-specifiers of a declaration of an entity of type `ty` specify is not less
strict than the type's ([expr.alignof]/3: a reference's is its referenced type's). -/
def Env.alignNotWeaker (env : Env) (what : String) (ty : Ty) (a : Option Nat) : Except Err Unit :=
  match a with
  | some a =>
    if a < env.alignOfTy ty then
      err env s!"the alignment-specifiers of {what} specify the alignment {a}, less strict than the alignment {env.alignOfTy ty} it would have without them ([dcl.align]/5)"
    else pure ()
  | none => pure ()

/-- S77: the alignment-specifiers of the declaration `d` of the variable `id` of type `ty` ([dcl.align]/1 to /6): their alignment,
not less strict than the type's (/5), recorded for the machine (`Program.objAligns`); a static data member's definition outside
its class specifies the alignment its declaration in the class specifies, if that has alignment-specifiers (/6: "if any
declaration of an entity has an alignment-specifier, every defining declaration of that entity shall specify an equivalent
alignment"; a definition with them and a declaration without them is allowed, /6's first sentence). [I] On a reference, which is
a variable ([basic.pre]/5) whose alignment requirement [basic.align] does not give: not in the reference yet (docs/UNCLEAR.md). -/
def Env.alignVar (env : Env) (d : VarDecl) (ty : Ty) (id : VarId) : Except Err Env := do
  let decl : Option StaticInfo := d.member.bind fun c => (env.cls? c).bind (·.statics.find? (·.id == id))
  if d.aligns.isEmpty && !(decl.any (·.aligned)) then return env
  if (match ty with | .ref .. => true | _ => false) && !d.aligns.isEmpty then
    return ← err env "an alignment-specifier applied to a variable of reference type is not in the reference yet"
  let a ← env.alignOfSpecs d.aligns
  env.alignNotWeaker s!"'{d.name}'" ty a
  if let some si := decl then
    if si.aligned && si.align != a then
      return ← err env s!"the definition of the static data member '{d.name}' does not specify the alignment its declaration in the class specifies ([dcl.align]/6)"
  match a with
  | some n => pure { env with objAligns := (.var id, n) :: env.objAligns }
  | none => pure env

/-- S77: [dcl.align]/6 for a declaration of the static data member `si` outside its class that `elabVar` does not elaborate: the
definition of one initialized in its class (`defining`: if the declaration in the class has alignment-specifiers, it specifies the
same alignment, and its own alignment is the variable's), and a redeclaration of a constexpr one, whose declaration in the class is
the definition (with alignment-specifiers, it specifies the alignment the definition specifies). /5 for its own. -/
def Env.alignStaticRedecl (env : Env) (d : VarDecl) (si : StaticInfo) (defining : Bool) : Except Err Env := do
  if d.aligns.isEmpty && !si.aligned then return env
  if (match d.ty with | .ref .. => true | _ => false) && !d.aligns.isEmpty then
    return ← err env "an alignment-specifier applied to a variable of reference type is not in the reference yet"
  let a ← env.alignOfSpecs d.aligns
  env.alignNotWeaker s!"'{d.name}'" d.ty a
  if defining && si.aligned && si.align != a then
    return ← err env s!"the definition of the static data member '{d.name}' does not specify the alignment its declaration in the class specifies ([dcl.align]/6)"
  if !defining && a.isSome && si.align != a then
    return ← err env s!"the redeclaration of the static data member '{d.name}' does not specify the alignment its definition in the class specifies ([dcl.align]/6)"
  match a with
  | some n => if defining then pure { env with objAligns := (.var si.id, n) :: env.objAligns } else pure env
  | none => pure env

/-- S77: [dcl.align]/6 for a declaration `class-key attribute-specifier-seq identifier ;` of the class `c` with the
alignment-specifiers `specs` (none: no constraint): it specifies an alignment equivalent to that of the definition, if the class is
defined (/6's first sentence, and its second for the definition), else recorded for the definition to specify (`fwdAligns`). [I]
The alignment specified is /4's: none for `alignas(0)` alone, and such a declaration counts as one without alignment-specifiers for /6. -/
def Env.alignFwd (env : Env) (c : ClassId) (specs : List AlignSpec) : Except Err Env := do
  if specs.isEmpty then return env
  let a ← env.alignOfSpecs specs
  -- [I] alignment-specifiers that all have the value 0 have no effect (/4): the declaration counts as one without them
  if a.isNone then return env
  match env.cls? c with
  | some ci =>
    if ci.alignSpec != a then
      err env "the declaration of the class specifies an alignment that is not equivalent to the one its definition specifies ([dcl.align]/6)"
    else pure env
  | none => pure { env with fwdAligns := (c, a, env.line) :: env.fwdAligns }

/-- A declared variable, of key `key`: its variable, completed type, whether it is zeroed first, and the
values written to it. A reference bound to a temporary comes with that temporary, an object with an
ID of its own declared first, which persists for the lifetime of the reference ([class.temporary]/6). -/
def elabVar (env : Env) (d : VarDecl) (global : Bool) (key : VarKey) :
    Except Err (Env × VarId × Ty × Bool × Inits) := do
  match d.ty with
  | .basic .void => err env s!"'{d.name}' has type void"
  | .func .. => err env "function types are not objects"
  | _ => pure ()
  let ty ← if d.unknownBound then completeBound env d else pure d.ty
  checkTy env ty
  -- [basic.def]/5: an object is not defined with an incomplete type
  match ty with
  | .ref .. => pure ()
  | _ =>
    if !env.complete ty then return ← err env s!"'{d.name}' has an incomplete type"
    -- [basic.def]/5: nor with an abstract class type, nor an array of one
    if env.abstract ty then return ← err env s!"'{d.name}' has an abstract class type"
    -- [class.dtor]/14: the variable's destructor is invoked at the exit of its block, or at
    -- termination for static storage duration, in the context of its construction
    env.dtorCheck ty
  -- [dcl.constexpr]/6: a constexpr variable is initialized, and of literal type
  -- without an initializer, a class type (or an array of one) whose default-initialization initializes every
  -- subobject: const-default-constructible ([dcl.init.general]/7; constant-initialized, [expr.const.init]/5)
  let rec ofClass : Ty → Bool
    | .classT _ => true
    | .array _ e _ => ofClass e
    | _ => false
  if d.constexpr && d.init.isNone && !(ofClass ty && env.constDefault ty) then
    -- S57: a class type (or an array of one) is default-initialized, a const object ([dcl.constexpr]/6: "declares the
    -- object as const") of a type that is not const-default-constructible, which [dcl.init.general]/7 forbids (before
    -- S57 the message cited "shall be initialized"; [intro.object]/12's example calls `constexpr A v1;` OK, against
    -- /7: MODEL.md 14, candidate Core issue)
    if ofClass ty then
      return ← err env s!"the constexpr variable '{d.name}', a const object ([dcl.constexpr]/6), is default-initialized and its type is not const-default-constructible ([dcl.init.general]/7)"
    return ← err env s!"the constexpr variable '{d.name}' is not initialized ([dcl.constexpr]/6: it shall be initialized)"
  if d.constexpr && !env.literal 1000 ty then
    return ← err env s!"the constexpr variable '{d.name}' does not have a literal type ([dcl.constexpr]/6, [basic.types.general]/9)"
  -- [basic.scope.pdecl]/1: the name is in scope in its own initializer
  let (env', id) ← declare (match d.id with | some i => env.past i | none => env) d.id d.prior d.name d.const ty global key
  -- [basic.type.qualifier]/1: a const object, from the end of its initialization ([dcl.type.cv]/4)
  let env' := env'.markConst (.var id) (constObject d.const ty)
  -- S77: the alignment its alignment-specifiers require ([dcl.align]), for the machine
  let env' ← env'.alignVar d ty id
  match ty with
  | .ref c t rv =>
    -- [class.temporary]/6: the glvalue the reference binds, each temporary whose lifetime it extends replaced by
    -- `TExpr.extend` with an ID of its own (`extendRoots`), created where the initializer evaluates it, so in the
    -- initializer's order and within its full-expression (before S43 declared first, a full-expression of its own:
    -- the destruction of the initializer's other temporaries came before what is evaluated after the temporary,
    -- a bug), and those temporaries, whether const objects
    -- (S44: and the temporaries its reference members bind, recursively, `extendObject`)
    let sub : ExtendSub := fun env tt v => extendObject 1000 global env tt v
    -- the temporary of the referenced type, `cv1 T4` ([dcl.init.ref]/5): a const object for a reference to const, not
    -- for an rvalue reference to non-const (S90)
    let fresh (env : Env) (tt : Ty) (v : TExpr) : Env × TExpr × List (TempId × Ty × TExpr × Bool) :=
      let (env, tmp) := env.newTemp
      let (env, v, ts) := sub env tt v
      (env, .extend tmp global tt v, (tmp, tt, v, c) :: ts)
    let bind (r0 : R) (list : Bool) : Except Err (Env × TExpr × List (TempId × Ty × TExpr × Bool)) := do
      -- [dcl.init.ref]/5: to the base class subobject, of a temporary materialized from a prvalue (`refOperand`)
      let r ← refOperand env' c t rv r0
      match ← bindRef env' c t rv r .variable with
      | (_, some v) =>
        if list && narrowing env' t r then do env.constStop (rvalue r).e; err env "narrowing conversion in a braced initializer"
        -- [dcl.init.ref]/5.3, /5.4: a temporary of the referenced type, `cv1 T4`
        else let (env'', x, ts) := fresh env' t v; pure (env'', .addr x, ts)
      | (p, none) =>
        match extendRoots global env' sub r.e with
        | .found env'' e ts => pure (env'', .addr e, ts)
        -- S90: an xvalue that designates no temporary of [class.temporary]/6's list (a cast to an rvalue reference of a
        -- variable, a call returning one) extends nothing; before S90 every xvalue designated such a temporary or a
        -- move-eligible variable (S54, a return statement's), and this was a stop
        | .none => pure (env', p, [])
    -- [dcl.init.ref]/3: a reference needs an initializer; [dcl.init.list]/3 for braces
    let listPr (cs : List Init) : Except Err (Env × TExpr × List (TempId × Ty × TExpr × Bool)) :=
      -- [dcl.init.list]/3.10: a prvalue, copy-list-initialized, to which the reference binds (S90: an rvalue reference
      -- to non-const too)
      if !c && !rv then err env "a reference to a non-const type cannot bind to a temporary"
      else match t with
        | .classT _ => do
          env'.dtorCheck t
          let v ← listValue 1000000 env' t cs false
          let (env'', x, ts) := fresh env' t v
          pure (env'', .addr x, ts)
        | _ =>
          if cs.isEmpty then let (env'', x, ts) := fresh env' t (zeroValue env' t); pure (env'', .addr x, ts)
          else match cs with
            | [.expr e] => do
              -- of a type not reference-related to the element's: copy-initialized from it, without narrowing
              let r ← elabExpr 100000 env' e
              bind r true
            | _ => err env "a reference is initialized from one expression"
    let bound ← (match d.init with
      | none => err env s!"the reference '{d.name}' needs an initializer"
      -- S92: the reference is the target of an initializer designating an overload set ([over.over]/1)
      | some (.expr e) => do bind (← elabFor 100000 env' ty e) false
      | some (.list [.expr e]) =>
        if d.paren then do bind (← elabFor 100000 env' ty e) false
        else do
          -- [dcl.init.list]/3.9: from the one element if the referenced type is reference-related to its type,
          -- otherwise /3.10 (before S43 always from the element, `const S& r{1};` for an aggregate `S` called
          -- ill-formed, a bug)
          let r ← elabExpr 100000 env' e
          if env'.refRelated t r.ty then bind r true else listPr [.expr e]
      | some (.list cs) =>
        if d.paren then err env "a reference is initialized from one expression" else listPr cs
      | some (.desig ..) => err env "internal: a designator"
      : Except Err (Env × TExpr × List (TempId × Ty × TExpr × Bool)))
    let (env', p, ts) := bound
    -- [dcl.init.ref]/5: a temporary the reference to const binds, of type `cv1 T4`, or the temporary of a const
    -- class prvalue of which it binds a subobject: a const object
    let env' := env'.addExtended ts
    let inits := [([], p)]
    -- S53: a reference is potentially-constant ([expr.const.init]/6), its initializer manifestly constant-evaluated
    -- ([expr.const.defns]/1): where its constant evaluation is the machine's constant mode's (`Env.foldCalls`), the
    -- address of the object the glvalue designates is written as the expression of it (`Env.litOfVal`); a rule that
    -- evaluation meets makes a constexpr reference ill-formed ([dcl.constexpr]/6) and another not usable in constant
    -- expressions (initialized at run time); a stop stays one
    let folded := env'.foldCalls ty inits
    if d.constexpr then
      if let .error r := folded then return ← env.constexprError d.name r
    let (inits, notConst) := match folded with
      | .ok is => (is, false)
      | .error r => (inits, !r.stops)
    -- [dcl.constexpr]/6: the temporaries a constexpr reference is bound to are part of its constant initialization
    let env' ← if d.constexpr then env.constexprVar env' d.name id ty global inits
      else if notConst then pure { env' with potential := (id, false) :: env'.potential }
      else pure (env'.potentialRef id ty global inits)
    return (env', id, ty, false, inits)
  | _ => pure ()
  -- [expr.const.init]/6: potentially-constant, of const-qualified integral type
  let constObj := match ty with
    | .basic b => d.const && b.isInteger
    | _ => false
  match d.init with
  | some i => do
    let ienv := { env' with incomplete := if d.unknownBound then some id else none }
    let (zero, inits) ← if d.paren then parenInit ienv ty i else initFor ienv ty i d.direct
    -- [class.temporary]/6: the temporaries its reference members, and those of its subobjects, bind persist with it
    -- (S44, `extendInits`; before, a stop), owned by its declaration as a reference's are
    let (env', inits, ts) := extendInits 1000 global env' ty inits
    let env' := env'.addExtended ts
    -- [expr.const.init]/6: potentially-constant, of const-qualified integral or enumeration type; it may be
    -- constant-initialized unless a rule of [expr.const.core]/2 makes its initialization not constant
    let potential := match ty with
      | .basic b => d.const && b.isInteger
      | .enumT _ => d.const
      | _ => false
    -- S52: [expr.const.defns]/1: the initializer of a variable usable in constant expressions or with constant
    -- initialization is manifestly constant-evaluated. Where its constant evaluation invokes a defined constexpr
    -- function, the machine's constant mode evaluates it at the point (`Env.foldCalls`) and its value is written as a
    -- literal, for a constexpr variable, a potentially-constant one and one with static storage duration; a rule that
    -- evaluation meets makes a constexpr variable ill-formed ([dcl.constexpr]/6), and the others are not usable in
    -- constant expressions and initialized at run time (dynamic initialization for static storage duration,
    -- [basic.start.static]/2); a stop stays one
    -- S55: an initialization of a subobject of class type by a constructor or a class result folded too, the variable's
    -- object its result object's complete object
    let folded := if d.constexpr || global || potential then env'.foldCalls ty inits (some (.var id, global)) else .ok inits
    if d.constexpr then
      if let .error r := folded then return ← env.constexprError d.name r
    let (inits, notConst) := match folded with
      | .ok is => (is, false)
      | .error r => (inits, !r.stops)
    -- a const integer variable or array with constant initializers is usable in constant
    -- expressions ([expr.const])
    let vals := inits.filterMap fun (p, e) => (constEval env'.target env'.layouts env'.consts e).map (p, ·)
    -- the draft could make it usable in constant expressions through the implementation's library
    if constObj && vals.length != inits.length then
      for (_, e) in inits do env.constImpl e
    let env' := if constObj && vals.length == inits.length
      then { env' with consts := { env'.consts with vals := (.var id, ty, vals.map fun (p, v) => (p, CVal.int v)) :: env'.consts.vals } }
      else env'
    let env' := if potential && !d.constexpr then
        let why (e : TExpr) := whyNot env'.target env'.layouts env'.consts env'.notUsable env'.callWhy 1000 e
        -- not where the constant mode found a rule (S52)
        let ok := !notConst && inits.all fun (_, e) => (constEval env'.target env'.layouts env'.consts e).isSome || (why e).stops
        let env' := { env' with potential := (id, ok) :: env'.potential }
        -- a call of a constexpr function whose constant evaluation is not in the reference yet: its reads in constant
        -- expressions stop (`Env.unread`; S51)
        if ok && inits.any (fun (_, e) => (constEval env'.target env'.layouts env'.consts e).isNone && (why e).machine)
        then { env' with unread := id :: env'.unread } else env'
      else env'
    let env' ← if d.constexpr then env.constexprVar env' d.name id ty global inits else pure env'
    pure (env', id, ty, zero, inits)
  | none =>
    -- [dcl.init.general]/6: default-initialization of a class calls its default constructor,
    -- which must not be deleted ([class.default.ctor]/2)
    if env.defaultDeleted ty then err env (withReason s!"the default constructor for '{d.name}' is deleted" (env.defaultText ty))
    else
      -- [dcl.init.general]/7: a const object needs a const-default-constructible type
      let constElem := match ty with | .array c _ _ => c | _ => d.const
      if constElem && !env.constDefault ty then err env s!"const variable '{d.name}' needs an initializer"
      -- the default member initializers of its members and of theirs ([class.base.init]/9)
      else do
        let inits ← dmiInits env 1000 ty []
        -- S55: a default-initialization by a constructor folded as an initializer is (`Env.foldCalls`), for a constexpr
        -- variable and one with static storage duration: its constant initialization invokes no function either
        let folded := if d.constexpr || global then env'.foldCalls ty inits (some (.var id, global)) else .ok inits
        if d.constexpr then
          if let .error r := folded then return ← env.constexprError d.name r
        let inits := match folded with
          | .ok is => is
          | .error _ => inits
        let env' ← if d.constexpr then env.constexprVar env' d.name id ty global inits else pure env'
        pure (env', id, ty, false, inits)

/-- [basic.start.static]/2: constant initialization if every initialization is a constant initializer, those of
the temporaries a reference extends and its evaluation reaches included (`extendedInits`; before S43 each such
temporary a variable of its own, classified on its own, with the same order of initialization). -/
def _root_.Cxx.TGlobal.classify (t : Target) (L : Layouts) (consts : Consts) (g : TGlobal) : TGlobal :=
  { g with constant := (extendedInits t L consts g.inits ++ g.inits).all (constInit t L consts 1000 ·.2) }

/-- [basic.start.static]/2: a constant initialization of a variable with static storage duration happens at the
program's start, so one that reads an object with automatic storage duration usable in constant expressions (of
a block variable declared before it, [expr.const.init]/7), which does not exist then, writes its values as
literals; `none` if the subset's constant evaluation does not represent them. -/
def Env.foldInit (env : Env) (ty : Ty) (pe : List Nat × TExpr) : Option (List (List Nat × TExpr)) :=
  if !autoRead 100000 pe.2 then some [pe] else do
    -- a bit-field's literal the value it holds (`bitVals`, S49; the machine's store would reduce it alike)
    let vals := bitVals env.target env.layouts ty (← constVals env.target env.layouts env.consts ty 1000 [pe])
    -- S57: a union's record by the step that gives it its active member (`unionFold`)
    (vals.mapM fun (q, v) => do
      if env.layouts.isUnionAt ty q then unionFold env.layouts ty q v
      else
        let t ← cellTy env.layouts ty q
        let x ← env.litOfVal t v
        pure [(q, x)]).map List.flatten

/-- `TGlobal.classify` in the environment: a variable whose initialization the subset finds dynamic and
which calls a function of the implementation's library, constexpr in the draft, could be
constant-initialized ([basic.start.static]/2), which is not in the reference yet (`Env.constImpl`). -/
def Env.classify (env : Env) (g : TGlobal) : Except Err TGlobal := do
  let g := g.classify env.target env.layouts env.consts
  -- [dcl.constexpr]/6: a constexpr variable is constant-initialized ([expr.const.init]/5), so its
  -- initialization is constant initialization ([basic.start.static]/2) where the subset's `constInit` does not
  -- find it constant: a copy of a constant object's cells, or the temporary of a constexpr reference
  let g := match g.id with
    | .var id => if env.cxVars.contains id then { g with constant := true } else g
    | _ => g
  let g ← if g.constant && g.inits.any (fun (_, e) => autoRead 100000 e) then
      match g.inits.mapM (env.foldInit g.ty) with
      | some is => pure { g with inits := is.flatten }
      | none => err env "a constant initialization of a variable with static storage duration that reads an object with automatic storage duration whose value the subset's constant evaluation does not represent is not in the reference yet"
    else pure g
  if !g.constant then
    for (p, e) in g.inits do env.constStopInit g p e
  pure g

/-- [class.union.anon]/1: the anonymous union variable `d` declares, its members named as variables, bound
to it by the events that declare their names, and its default-initialization ([class.base.init]/9): with
static storage duration (`global`) when it belongs to a namespace scope or is declared `static` in a block
([basic.stc.static]/1), and then zero-initialized first ([basic.start.static]/2). -/
def elabAnon (env : Env) (d : VarDecl) (global : Bool) : Except Err (Env × VarId × List (List Nat × TExpr)) := do
  let some u := (match d.ty with | .classT uid => env.cls? uid | _ => none) | err env "internal: an anonymous union"
  -- the unnamed object the anonymous union defines, a variable whose key is its union's
  let (env, id) := env.declareVar (.anon u.id)
  -- the parser has checked that they do not conflict with the scope's declarations
  let env := env.bindAnon u d.anonIds id global
  let inits ← dmiInits env 1000 d.ty []
  pure (env, id, inits)

def elabVars (env : Env) (line : Nat) : List VarDecl → List TStmt → Except Err (Env × List TStmt)
  | [], acc => .ok (env, acc.reverse)
  | d :: ds, acc => do
    if d.anon then
      -- [class.union.anon]/1: an anonymous union variable, its members named as variables;
      -- default-initialized ([class.base.init]/9)
      let (env, id, inits) ← elabAnon env d d.static
      if d.static then
        -- [class.union.anon]/2: declared static, an object of the program, zero- or constant-initialized at
        -- its start and dynamically initialized the first time control passes through its declaration
        -- ([stmt.dcl]/3), as a block variable declared static
        let g : TGlobal ← env.classify ({ id := .var id, ty := d.ty, inits := inits, line := line, block := true } : TGlobal)
        elabVars { env with staticGlobals := g :: env.staticGlobals } line ds (.staticInit line (.var id) :: acc)
      else
      elabVars env line ds (.decl line (.var id) d.ty false inits :: acc)
    else
    -- [basic.link]/7: a variable of block scope has no linkage; its key is its declaration
    let some ev := d.id | err env "internal: a variable without the event of its declaration"
    if d.static then
      -- [dcl.stc]/4: a block variable with static storage duration, an object of the program
      -- ([basic.stc.static]/1), zero- or constant-initialized at its start ([basic.start.static]/2)
      -- and dynamically initialized the first time control passes through its declaration
      -- ([stmt.dcl]/3); (S59) one of reference type too, as a reference at namespace scope (`elabVar`'s reference path with
      -- static storage duration): potentially-constant ([expr.const.init]/6, `Env.potentialRef`; [dcl.constexpr]/6 for a
      -- constexpr one), the temporaries it extends with static storage duration ([class.temporary]/6, `TExpr.extend`)
      -- and owned by it (`State.extendedBy`); before S59 a stop
      let (env, id, ty, _, inits) ← elabVar (env.addLocal d.name (.var ev)) d true (.local ⟨ev⟩)
      -- [basic.start.static]/2: constant initialization if its initializer is constant here
      let g : TGlobal ← env.classify ({ id := .var id, ty := ty, inits := inits, line := line, block := true } : TGlobal)
      elabVars { env with staticGlobals := g :: env.staticGlobals } line ds (.staticInit line (.var id) :: acc)
    else
    let (env, id, ty, zero, inits) ← elabVar env d false (.local ⟨ev⟩)
    -- MODEL.md 9.1: what constructors initialize has not begun its construction until they do
    -- ([basic.life]/7: its storage is obtained when the declaration runs, [basic.stc.auto]/1)
    elabVars env line ds (.decl line (.var id) ty zero (declSteps inits) :: acc)

def bitsFor (n : Nat) : Nat := if n == 0 then 0 else Nat.log2 n + 1

/-- An enum-specifier ([dcl.enum]): the values of the enumerators, the underlying type,
the range of values, and the names it declares. -/
def elabEnum (env : Env) (d : EnumDef) : Except Err Env := do
  let t := env.target
  let env := { env with line := d.line }
  -- [dcl.enum]/2: the enum-base names an integral type
  let base ← (match d.base with
    | none => pure none
    | some (.basic b) =>
      if b.isInteger then pure (some b) else err env "the underlying type of an enumeration must be integral"
    | some _ => err env "the underlying type of an enumeration must be integral" : Except Err (Option Basic))
  -- [dcl.enum]/5: fixed if given, or if the enumeration is scoped (then `int`)
  let fixed := d.isScoped || base.isSome
  let u0 : Basic := base.getD .int
  let fit (v : Int) : Except Err (Int × Basic) :=
    if u0.represents t v then pure (v, u0)
    else err env "the enumerator value does not fit the underlying type"
  let wider : List Basic := [.int, .uint, .long, .ulong, .llong, .ullong]
  -- Each enumerator's value and its type before the closing brace (/2, /5); earlier
  -- enumerators are in scope with that type.
  let rec go (env : Env) (prev : Option (Int × Basic)) (acc : List (String × Int)) :
      List ((String × Option Expr) × Option Nat) → Except Err (List (String × Int))
    | [] => pure acc.reverse
    | ((n, init), eid) :: rest => do
      if (acc.lookup n).isSome then return ← err env s!"duplicate enumerator '{n}'"
      let (v, ty) ← (match init with
        | some e => do
          let r := rvalue (← elabExpr 100000 env e)
          match intValue env r with
          | none => do env.constStop r.e; err env "an enumerator value must be an integral constant expression"
          | some (ev, b) =>
            -- S52: a call of a constexpr function evaluated by the machine's constant mode (`Env.constInt`)
            match env.constInt ev with
            | none => do env.constStop ev; err env "an enumerator value must be an integral constant expression"
            | some v => if fixed then fit v else pure (v, b)
        | none =>
          match prev with
          | none => if fixed then pure (0, u0) else pure (0, .int)
          | some (pv, pb) =>
            if fixed then fit (pv + 1)
            else if pb.represents t (pv + 1) then pure (pv + 1, pb)
            -- an unspecified type that can hold the value: here the first of `wider`, or
            -- in the Clang dialect the type of twice the width and the same signedness,
            -- with the value wrapping when there is none
            else if env.dialect.enumDoubleWidth then
              let s := pb.isSigned t
              let next : Option Basic := match pb.bits t with
                | 8 => some (if s then .short else .ushort)
                | 16 => some (if s then .int else .uint)
                | 32 => some (if s then .long else .ulong)
                | _ => none
              match next with
              | some b => pure (pv + 1, b)
              | none => pure (convertInt t pb (pv + 1), pb)
            else match wider.find? (·.represents t (pv + 1)) with
              | some b => pure (pv + 1, b)
              | none => err env "no integral type can represent the enumerator"
        : Except Err (Int × Basic))
      let info : VarInfo := { const := true, ty := .basic ty, global := false, enumerator := some v }
      let env := match eid with
        | some i => (env.past i).bind (some i) info
        | none => env
      go env (some (v, ty)) ((n, v) :: acc) rest
  -- [dcl.enum]/6: in its enumerator-list an enumeration whose underlying type is fixed is complete,
  -- one whose underlying type is not fixed incomplete: the log has its completion before the list
  -- or after it
  let provisional : List EnumInfo :=
    if fixed then [{ id := d.id, isScoped := d.isScoped, fixed := true, underlying := u0, lo := u0.minVal t,
                     hi := u0.maxVal t, enumerators := [] }] else []
  let lenv := if fixed then env.past d.done else env
  let vals ← go { lenv with enums := provisional ++ env.enums } none []
    (d.enumerators.zip ((d.ids.map some) ++ List.replicate d.enumerators.length none))
  -- /7 and /8: an empty list is as a single enumerator with value 0
  let values := if vals.isEmpty then [0] else vals.map (·.2)
  let mn := values.foldl min (values.headD 0)
  let mx := values.foldl max (values.headD 0)
  -- /7: implementation-defined; as Clang and GCC, the first of these that holds every value
  let underlying ← (
    if fixed then pure u0
    else match (if mn < 0 then [Basic.int, .long, .llong] else [.uint, .ulong, .ullong]).find? fun b =>
        b.represents t mn && b.represents t mx with
      | some b => pure b
      | none => err env "no integral type can represent all the enumerator values" : Except Err Basic)
  -- /8: the values of the underlying type if fixed; else those of the narrowest bit-field
  -- that holds every enumerator
  let (lo, hi) : Int × Int :=
    if fixed then (u0.minVal t, u0.maxVal t)
    else if mn ≥ 0 then (0, 2 ^ (max 1 (bitsFor mx.toNat)) - 1)
    else
      let m := max (bitsFor mx.toNat) (bitsFor (-mn - 1).toNat)
      (-(2 ^ m), 2 ^ m - 1)
  let info : EnumInfo := { id := d.id, nsScope := env.enumNs d.id, isScoped := d.isScoped, fixed := fixed, underlying := underlying,
                           lo := lo, hi := hi, enumerators := vals, linkName := d.linkName }
  let env := { env with enums := info :: env.enums }.past d.done
  -- /5: after the closing brace each enumerator has the type of its enumeration, for a using-declarator
  -- that names it through the enumeration ([namespace.udecl]/1), by its declaration in the enumeration's
  -- scope
  let ety : Ty := .enumT d.id
  let env := (vals.zip d.ids).foldl (fun env ((_, v), i) =>
    env.bind (some i) { const := true, ty := ety, global := false, enumerator := some v }) env
  -- [basic.scope.scope]/4: an enumerator conflicts with a variable or an enumerator, and an enumeration's
  -- name with an enumeration's name, that the innermost lookup found before it; an enumeration and a
  -- variable, a data member or an enumerator of its name do not correspond (`enum E { E };`)
  let bind (env : Env) (n : String) (id : Option Nat) (prior : Ref) (v : VarInfo) : Except Err Env :=
    if prior.decls.any (fun i => ((env.entity i).map (·.isType == v.isType)).getD false) then err env s!"redeclaration of '{n}'"
    -- [namespace.udecl]/10
    else if v.enumerator.isSome && env.usingConflicts prior.via (.enumr v.ty) then err env (Lookup.usingConflictMessage n)
    else pure (env.bind id v)
  let env ← (if d.name == "" then pure env
    else bind env d.name d.nameId d.namePrior { const := false, ty := ety, global := false, isType := true })
  -- /12: unscoped enumerators are also declared in the enclosing scope
  if d.isScoped then pure env
  else ((vals.zip d.outerIds).zip (d.outerPriors ++ List.replicate vals.length {})).foldlM (fun env (((n, v), i), prior) =>
    bind env n (some i) prior { const := true, ty := ety, global := false, enumerator := some v }) env

/-- The entity of the non-static data member `m` of class `cls` ([class.mem.general]), bound at its
point of declaration ([basic.scope.pdecl]/1): the subobject `k` of the class, a bit-field of width
`w` ([class.bit]/1); `const` also for an array of const elements. -/
def dataEntity (cls : ClassId) (m : MemberDecl) (k : Nat) (w : Option Nat) : VarInfo :=
  { const := m.const || arrayConst m.ty, ty := m.ty, global := false, memberOf := some cls, bit := w,
    access := m.access, owner := some cls, field := some (k, none) }

/-- The entity of the member `um`, at index `j`, of the union `u` of the anonymous union member `am` of
class `cls`, the subobject `k` of the class ([class.union.anon]/1): named as a member of `cls`, with
the access of `am` there, bound at the point of declaration of `am`, the union being complete at its
own closing brace. -/
def anonEntity (cls : ClassId) (am : MemberDecl) (k : Nat) (u : ClassId) (um : MemberInfo) (j : Nat) : VarInfo :=
  { const := um.const, ty := um.ty, global := false, memberOf := some cls, bit := um.width,
    access := am.access, owner := some cls, field := some (k, some j), anonOf := some (u, j) }

/-- The entity of the member function `m` of class `cls`, bound at its point of declaration
([basic.scope.pdecl]/1, `Env.declareMethod`): a name in the member-specification denotes a member
declared before it ([class.member.lookup]/3), which lookup at the point decides. -/
def methodEntity (cls : ClassId) (m : MethodDef) : VarInfo :=
  { const := false, ty := m.ret, global := false, memberOf := some cls, method := true, owner := some cls }

/-- The key of the member function `m` of class `cls` ([basic.link]/8, MODEL.md 3). -/
def methodKey (cls : ClassId) (m : MethodDef) : Lookup.Fun :=
  if m.ctor then .ctor cls (m.params.map (·.ty))
  else if m.dtor then .dtor cls
  else .method cls m.name (m.params.map (·.ty)) m.const m.refQual m.static

/-- [namespace.udecl]/11: whether the base member function of the event `i` is left out of the set every
using-declarator of the class of definition `d` names, at its closing brace: considered as a member of the
class, it corresponds to a member function the class declares ([basic.scope.scope]/3, /4). -/
def usingHidden (env : Env) (d : ClassDef) (i : Nat) : Bool :=
  match env.methodOf i with
  | some (_, b) => d.methods.any fun m => !m.ctor && !m.dtor &&
      (methodKey d.id m).same (.method d.id b.name b.params b.const b.refQual b.static)
  | none => false

/-- [namespace.udecl]/8 for member functions, at the class's closing brace, after /11's hiding (S32): "If a
declaration is named by two using-declarators that inhabit the same class scope, the program is
ill-formed". A base member function the class's own hides (`usingHidden`) is named by neither, so two
using-declarators that would name it do not make the program ill-formed; any other named by two does, at
the second (`seen`: the member functions the earlier ones name). Other declarations the parser checks
(`State.memberFns`), `operator=` `checkAssignUsings`. -/
def checkUsingDuplicates (env : Env) (d : ClassDef) : List MemberUsing → List Nat → Except Err Unit
  | [], _ => pure ()
  | u :: us, seen =>
    let fns := u.named.filter fun i => (env.methodOf i).isSome && !usingHidden env d i
    if fns.any seen.contains then err { env with line := u.line } (Lookup.memberUsingDuplicate u.name)
    else checkUsingDuplicates env d us (seen ++ fns)

/-- [class.virtual]/2: a member function `m` that corresponds to a virtual function `v` of a base class
([basic.scope.scope]/4) overrides it, whether or not `v` is visible (/3); [I] the object parameters,
`cv B&` and `cv D&`, are compared as `Fun.same` compares those of two declarations in one class,
without their classes, since read strictly /3 would never find them the same. -/
def overridesVirtual (m : MethodInfo) (v : Virtual) : Bool :=
  v.name != "~" && (Lookup.Fun.method v.cls m.name m.params m.const m.refQual m.static).same
    (.method v.cls v.name v.params v.const v.refQual false)

/-- The record of the member function `m`, the function `f`, as its declaration gives it: its name,
return and parameter types, cv- and ref-qualifiers, `static`, access, `deleted` and event, and whether
it is declared `virtual`. -/
def methodRecord (m : MethodDef) (f : Lookup.FunId) : MethodInfo :=
  { name := m.name, ret := m.ret, retConst := m.retConst, params := m.params.map (·.ty), const := m.const, access := m.access,
    deleted := m.deleted, deleteText := m.deleteText, static := m.static, refQual := m.refQual, fn := f, id := m.id, virt := m.virt,
    constexpr := m.constexpr }

/-- The virtual functions of the direct base classes of class `d` that are complete at the point `p` of the
log (`Env.cls?`): their tables, the bases being complete at the base-clause ([class.derived.general]/2). -/
def baseVirtualsAt (log : Lookup.Log) (p : Nat) (classes : List ClassInfo) (d : ClassDef) : List Virtual :=
  d.bases.flatMap fun (b, _) =>
    ((if Lookup.isComplete log p b then classes.find? (·.id == b) else none).map (·.virtuals)).getD []

/-- The member function `m` of class `d` at its point of declaration ([basic.scope.pdecl]/1): the
function of its key, decided before any ID naming it is stored (MODEL.md 3, `Funs.declare`); for one
that lookup finds by name, its entity, and analysis's point past its event, so a search from there
finds it ([class.member.lookup]/3); and for one that is not a constructor, a destructor or an
assignment operator, its record (`Env.recs`), virtual if declared `virtual` or if it overrides a
virtual function of a base class ([class.virtual]/1, /2), the base classes being complete at the
base-clause ([class.derived.general]/2). Whether it is pure or `final`, and the class's table of final
overriders, are decided at the closing brace. -/
def Env.declareMethod (env : Env) (d : ClassDef) (m : MethodDef) : Env × Lookup.FunId :=
  let (env, f) := env.declareFun (methodKey d.id m)
  if m.ctor || m.dtor then (env, f) else
  match m.id with
  | none => (env, f)
  | some i =>
    let env := env.bind (some i) (methodEntity d.id m)
    if m.name == "operator=" then (env.past i, f) else
    let bases := baseVirtualsAt env.log env.point env.classes d
    let r := methodRecord m f
    ({ env with recs := (i, { r with virt := m.virt || bases.any (overridesVirtual r) }) :: env.recs }.past i, f)

/-- The member functions `ms` of class `d` declared in order (`Env.declareMethod`), each with its
function appended to `fns`. -/
def Env.declareMethods (env : Env) (d : ClassDef) (ms : List MethodDef) (fns : List (MethodDef × Lookup.FunId)) :
    Env × List (MethodDef × Lookup.FunId) :=
  ms.foldl (fun (env, fns) m => let (env, f) := env.declareMethod d m; (env, fns ++ [(m, f)])) (env, fns)

/-- The entities of the members of class `d` as names denote them ([class.member.lookup]/3), by the
events that declare them, as the complete class `ci` says of them: its data members and the members
of its anonymous union members ([class.union.anon]/1), with their places among the subobjects, and its
member functions. `d.members` are the subobjects of the class, as `ci.members` is: the member at index
`k` of one is that of the other, and likewise the members of an anonymous union and their events.
These are bound earlier, each data member and member function at its point of declaration
(`elabItems`, `Env.declareMethod`); at its closing brace `elabClass` checks that the entities bound are
these, so a member has one entity from its declaration on (`Formal/Binding.lean`,
`entities_checked`). Its static data members, as the variables they are ([class.static.general]/1,
`staticEntity`), and the enumerators of its member enumerations ([class.mem.general]/5) are bound as
they are declared. `anon u` gives the members of the anonymous union `u`. -/
def classEntities (ci : ClassInfo) (d : ClassDef) (anon : ClassId → List MemberInfo) : List (Nat × VarInfo) :=
  d.members.zipIdx.flatMap (fun (m, k) =>
    if m.anon then
      match m.ty with
      | .classT u => (m.anonIds.zip (anon u).zipIdx).map fun (i, (um, j)) => (i, anonEntity ci.id m k u um j)
      | _ => []
    else match m.id, ci.members[k]? with
      | some i, some mi => [(i, dataEntity ci.id m k mi.width)]
      | _, _ => []) ++
  d.methods.filterMap (fun m => m.id.map fun i => (i, methodEntity ci.id m))

/-- Whether the entities bound to the events of `es` are those it gives. -/
def Env.boundAre (env : Env) (es : List (Nat × VarInfo)) : Bool := es.all fun (i, v) => env.entity i == some v

/-- Whether the records bound to the events of the member functions `ms` of a complete class, at their
points of declaration (`Env.declareMethod`), are what the complete class says of them, but for what
is decided at its closing brace: whether each is pure or `final`. -/
def Env.recordsAre (env : Env) (ms : List MethodInfo) : Bool :=
  ms.all fun m => m.id.all fun i => env.recs.lookup i == some { m with pure := false, final := false }

/-- The access of the portion of a declaration after a declarator-id naming a member of class `cls`
([basic.scope.class]/1): the private members of the class and of the classes it is nested in can
be named ([class.access.nest]/1). Its names are bound to what the parser's lookup found, in those
classes' scopes. -/
def Env.inClass (env : Env) (cls : ClassId) : Env :=
  let rec chain : Nat → ClassId → List ClassInfo
    | 0, _ => []
    | fuel + 1, c => match env.cls? c with
      | some ci => ci :: ((ci.outer.map (chain fuel)).getD [])
      | none => []
  let cs := chain 1000 cls
  { env with access := cs.map (·.id) ++ env.access }

/-- After a class nested in another: what `Env.after` keeps, and the static data members and
constants it defined. -/
def Env.afterNested (outer inner : Env) : Env :=
  { (outer.after inner).withConstsOf inner with staticGlobals := inner.staticGlobals }

/-- The members of a class in declaration order, with its nested classes and enumerations among
them: each nested definition after as many data members as were declared before it. -/
def classItems : List MemberDecl → List (Nat × NestedDef) → Nat → List (MemberDecl ⊕ NestedDef)
  | ms, (p, n) :: ns, k =>
    if p ≤ k then .inr n :: classItems ms ns k
    else match ms with
      | m :: ms' => .inl m :: classItems ms' ((p, n) :: ns) (k + 1)
      | [] => .inr n :: classItems [] ns k
  | ms, [], _ => ms.map .inl
termination_by ms ns => ms.length + ns.length


/-- [namespace.udecl]/2, /11, /13: the constructors of each direct base class a using-declarator of the class
`d` names, the base class's own and those it inherits ([class.qual]/1 with /13), without those that correspond
to one of the class's own constructors `own`, each with the class whose constructor it is and the ways it was
inherited through that base class. -/
def inheritedRaw (env : Env) (d : ClassDef) (own : List CtorInfo) : List (CtorInfo × ClassId × List (List Nat)) :=
  d.inherits.flatMap fun u =>
    match d.bases.findIdx? (·.1 == u.base), env.cls? u.base with
    | some j, some bi => bi.ctors.filterMap fun c =>
        if own.any (·.params == c.params) then none
        else some (c, (match c.inh with | some h => h.origin | none => u.base),
                   (match c.inh with | some h => h.ways | none => [[]]).map (j :: ·))
    | _, _ => []

/-- [namespace.udecl]/1, /11: the assignment operators each using-declarator of `us`, which inhabit class `x`,
names, `own` being the class's own assignment operators, those implicitly declared included: the result of
the search for `operator=` in its base class (`ClassInfo.assignSet`, complete: a base class is,
[class.derived.general]/2), so also those that class's using-declarators name, without those that,
considered as members of `x`, correspond to one of `own` (`AssignInfo.keyIn`, [basic.scope.scope]/3, /4). The
implicitly declared ones are declarations of functions in `x` ([special]/1), so a base class's operator with
`x`'s parameter-type-list and object parameter is hidden by them; a base class's copy or move assignment
operator keeps its parameter, which is not `x`'s, and stays named ([class.copy.assign]/8, note). Each named
one as the search in the base class found it: its class, and its access there (its own, or that of the base
class's using-declarator, [class.access.general]/4), which /14 checks. -/
def namedAssigns (env : Env) (x : ClassId) (own : List AssignInfo) (us : List AssignUsing) :
    List (AssignUsing × List AssignCand) :=
  us.map fun u => (u, ((((env.cls? u.base).map (·.assignSet)).getD []).filter fun c =>
    !own.any fun o => (c.a.keyIn x).same (o.keyIn x)))

/-- The checks of the using-declarators naming `operator=` of the class `x` (`named`, by `namedAssigns`), at
its closing brace, where the sets they name are known, `seen` the functions earlier ones name:
[namespace.udecl]/14, every declaration named is accessible at the using-declarator, as a member of its base
class (the naming class, [class.access.base]/5), from the class's member-specification; /8, no declaration is
named by two of them. The hidden ones (/11) are not named, so neither is asked of them. -/
def assignUsingsOk (env : Env) (x : ClassId) : List (AssignUsing × List AssignCand) → List Lookup.FunId → Except Err Unit
  | [], _ => pure ()
  | (u, cs) :: rest, seen =>
    let aenv := { env with access := x :: env.access }
    if cs.any fun c => !aenv.memberOk u.base c.access u.base none then
      err { env with line := u.line } (Lookup.usingInaccessibleMessage "operator=")
    else if cs.any fun c => seen.contains c.a.fn then
      err { env with line := u.line } (Lookup.memberUsingDuplicate "operator=")
    else assignUsingsOk env x rest (seen ++ cs.map (·.a.fn))

/-- The assignment operators the using-declarators of `named` name, each with the access of the one that names
it (/16, [class.access.general]/4). -/
def namedCands (named : List (AssignUsing × List AssignCand)) : List AssignCand :=
  named.flatMap fun (u, cs) => cs.map fun c => { c with access := u.access, via := true }

/-- The using-declarators naming `operator=` of class `x`, checked (`assignUsingsOk`), and the assignment
operators they name (`ClassInfo.usingAssigns`). -/
def checkAssignUsings (env : Env) (x : ClassId) (named : List (AssignUsing × List AssignCand)) :
    Except Err (List AssignCand) :=
  match assignUsingsOk env x named [] with
  | .ok () => .ok (namedCands named)
  | .error e => .error e

/-- The constructors the class inherits (`inheritCtors`), each once, from `inheritedRaw`. -/
def inheritedOf (env : Env) (d : ClassDef) (info : ClassInfo) (own : List CtorInfo) : List CtorInfo :=
  let raw := inheritedRaw env d own
  -- T1 is reference-related to T2 ([dcl.init.ref]/4)
  let refRel (t1 t2 : ClassId) : Bool := t1 == t2 || env.view.derived t2 t1
  (raw.map (·.1.fn)).eraseDups.filterMap fun f =>
    let occ := raw.filter (·.1.fn == f)
    occ.head?.map fun (c, origin, _) =>
      let ways := (occ.flatMap (·.2.2)).eraseDups
      let paths := ways.filterMap (env.inheritPath info)
      let subs := (paths.filterMap (·.getLast?)).eraseDups
      let exclSingle := match c.params.head? with
        | some (.ref _ (.classT p) _) => refRel origin p && refRel p d.id
        | _ => false
      let tie : Overload.CtorOrigin :=
        { cls := origin.val, bases := ((env.view.closure origin).filter (· != origin)).map (·.val),
          height := env.height 1000 origin, params := c.params }
      let plan : Except String (List (List Nat × TExpr) × List (List Nat × TExpr) × Bool) :=
        match subs with
        | [tgt] =>
          let mids := (paths.flatMap (·.dropLast)).eraseDups
          let call := TExpr.inherited origin c.fn
          match inheritInits env 1000 info info [] false mids tgt call, inheritInits env 1000 info info [] true mids tgt call with
          | .ok full, .ok sub => Except.ok (full, sub, tgt.head?.any (· ≥ info.members.length))
          | .error e, _ => Except.error (stripLine e)
          | _, .error e => Except.error (stripLine e)
        | _ =>
          let n := ((env.cls? origin).map (·.name)).getD ""
          .error s!"the constructor of '{n}' is inherited from several base class subobjects of that class ([class.inhctor.init]/2)"
      { c with inlined := false, user := false, copy := false, move := false, defaulted := false,
               inh := some { origin := origin, ways := ways, subs := subs, exclSingle := exclSingle, tie := tie, plan := plan } }

/-- [namespace.udecl]/2, /13: the constructors the class `info` of the definition `d` inherits, at its
closing brace, its own constructors `own` (declared and implicitly declared) being known: those of each
direct base class a using-declarator of it names, the base class's own and those it inherits, without
those that, considered as members of the class, correspond to one of its own constructors (/11; a
constructor corresponds to one with the same parameter-type-list, [basic.scope.scope]/4, the implicitly
declared ones included, so the implicit default constructor hides `B()`, while `B(const B&)` keeps a
parameter that is not the class's, [class.copy.ctor]/11, note). Each once, by its function, with every way
it was inherited (/1: the set of declarations named), its base class subobjects (/2), the exclusion of
[over.match.funcs.general]/9 (`C`, the class whose constructor it is, reference-related to `P`, and `P` to
the class), its class for [over.match.best.general]/2 and its plan (`inheritInits`). No function is added
to the table (MODEL.md 3): the machine runs the base class's constructor. The class's default constructor
is an inherited one where it declares none ([class.default.ctor]/1: it has user-declared constructors);
then value-initialization default-initializes ([dcl.init.general]/9: no default constructor of its own),
and it is not const-default-constructible by it (/7). The class goes into the environment with them. -/
def inheritCtors (env : Env) (d : ClassDef) (info : ClassInfo) (own : List CtorInfo) : Except Err Env :=
  if d.inherits.isEmpty then pure env else do
  let inh := inheritedOf env d info own
  let ctors := info.ctors ++ inh
  -- where the class has no default constructor of its own, an inherited one is its default constructor
  let info := if own.any (·.params.isEmpty) then { info with ctors := ctors }
    else match inh.filter (·.params.isEmpty) with
      | [] => { info with ctors := ctors }
      | [c] =>
        let deleted := c.deleted || (match c.inh.map (·.plan) with | some (Except.ok _) => false | _ => true)
        { info with ctors := ctors, userDefault := true, trivialDefault := false, defaultDeleted := deleted,
                    emptyListOk := !deleted }
      | _ => { info with ctors := ctors, userDefault := true, trivialDefault := false, defaultDeleted := true, emptyListOk := false }
  pure { env with classes := env.classes.map fun ci => if ci.id == info.id then info else ci }

/-- [dcl.typedef]/5: what the definition of class `d` declares or has that the paragraph forbids an unnamed
class with a typedef name for linkage purposes and its member classes, if anything: members other than
non-static data members, member enumerations and member classes ([class.mem.general]/3, /5: member
functions, static data members, type aliases), base classes and default member initializers. A
using-declaration declares no member ([class.mem.general]/4), nor does an unnamed bit-field; an anonymous
union is a member class and the unnamed object a non-static data member (/6); [I] the enumerators of an
unscoped member enumeration, members of the class (/5), are part of declaring the member enumeration
(MODEL.md 14). -/
def linkageViolation (d : ClassDef) : Option String :=
  if !d.methods.isEmpty then some "declares a member function"
  else if d.members.any (·.static) then some "declares a static data member"
  else if !d.typeAliases.isEmpty then some "declares a type alias"
  else if !d.bases.isEmpty then some "has a base class"
  else if d.members.any fun m => !m.static && m.init.isSome then some "has a default member initializer"
  else none

/-- [dcl.typedef]/5's diagnostic for class `d`, restricted as the unnamed class with the typedef name for
linkage purposes `root` (`Env.linkRoot`), if its definition breaks the paragraph: the line of that
typedef-name's declarator and the message, which names the rule. -/
def linkageError (root : Option (String × Nat)) (d : ClassDef) : Option (Nat × String) :=
  match root, linkageViolation d with
  | some (t, l), some what => some (l, if d.linkName.isSome
      then s!"the unnamed class with the typedef name for linkage purposes '{t}' {what} ([dcl.typedef]/5)"
      else s!"a member class of the unnamed class with the typedef name for linkage purposes '{t}' {what} ([dcl.typedef]/5, recursively)")
  | _, _ => none

/-- The typedef name for linkage purposes, with its line, of the unnamed class that [dcl.typedef]/5
restricts class `d` as: its own; else, for a member class, its enclosing class's, given while that class
is analyzed (`Env.linkedBy`) or recorded (`ClassInfo.linkRoot`) for one defined outside it. -/
def Env.linkRoot (env : Env) (d : ClassDef) : Option (String × Nat) :=
  d.linkName <|> env.linkedBy <|> (d.outer.bind fun o => (env.classes.find? (·.id == o)).bind (·.linkRoot))

/-- S60, [class.dtor]/8: the members' part of whether a destructor that is not user-provided nor virtual is trivial: unless the
class is a union (`isUnion`), each non-variant non-static data member of class type (or array thereof) and each direct base
class subobject has a trivial destructor (an anonymous union member's always is). -/
def Env.membersTrivialDtor (env : Env) (isUnion : Bool) (ms : List MemberDecl) : Bool :=
  ms.all fun m => (isUnion && !m.base) || match scalarOf m.ty with
    | .classT id => ((env.cls? id).map (·.trivialDtor)).getD true
    | _ => true

/-- S60, [class.dtor]/7's second rule for unions (P3074R7): a defaulted destructor of a union is deleted if a variant member
with a default member initializer is of a class type whose destructor is not trivial, or an array of one (`Env.needsDestroy`),
also through an anonymous union member, whose variant members are the union's ([class.union.anon]/4) and whose own destructor
is deleted exactly then; never for a class that is not a union (whose /7 rule is the first bullet's). -/
def Env.unionDtorDeleted (env : Env) (isUnion : Bool) (ms : List MemberInfo) : Bool :=
  isUnion && ms.any fun m => (m.hasInit && env.needsDestroy m.ty) || (m.anon && match scalarOf m.ty with
    | .classT id => ((env.cls? id).map (·.dtorDeleted)).getD false
    | _ => false)

/-- S60, [class.copy.ctor]/10: "in the case of a variant member, selects a non-trivial function": a union with a variant member
of a class type (or array thereof) whose copy constructor is not trivial, so that its defaulted copy constructor is deleted. -/
def Env.variantCopyNontrivial (env : Env) (isUnion : Bool) (ms : List MemberInfo) : Bool :=
  isUnion && ms.any fun m => !m.anon && match scalarOf m.ty with
    | .classT id => !(((env.cls? id).map (·.trivialCopy)).getD true)
    | _ => false

/-- S91, [class.copy.ctor]/1: the parameter-type-list of a copy constructor of the class type `cty` (the subset's
constructors have no default arguments): one parameter `X&` or `const X&`. -/
def copyCtorParams (cty : Ty) : List Ty → Bool
  | [.ref _ t false] => t == cty
  | _ => false

/-- S91, [class.copy.ctor]/2: that of a move constructor: one parameter `X&&` or `const X&&`. -/
def moveCtorParams (cty : Ty) : List Ty → Bool
  | [.ref _ t true] => t == cty
  | _ => false

/-- S91, [class.copy.assign]/3: the parameter of a move assignment operator, `X&&` or `const X&&`. -/
def moveAssignParam (cty : Ty) : Ty → Bool
  | .ref _ t true => t == cty
  | _ => false

/-- S91, [class.copy.ctor]/8, [class.copy.assign]/4: the move constructor, and the move assignment operator, are implicitly
declared exactly where the class declares none of a copy constructor, a move constructor, a copy assignment operator, a move
assignment operator and a destructor (the two paragraphs list the same five). -/
def implicitMoveDeclared (userCopy userMove userCopyAssign userMoveAssign userDtor : Bool) : Bool :=
  !(userCopy || userMove || userCopyAssign || userMoveAssign || userDtor)

/-- A copy constructor that is not trivial and not deleted, implicitly declared or defaulted, copies member by member
([class.copy.ctor]/15): the definition of `c` of the complete class `info`, whose subobjects are copied in the contexts `senv`
gives; S86: out of `elabClass`, for a copy constructor defaulted outside its class too ([dcl.fct.def.default]/5: implicitly
defined at the point where it is explicitly defaulted). -/
def copyCtorDef (senv : MemberInfo → ClassId → Env) (info : ClassInfo) (abstract : Bool) (line : Nat) (env : Env) (c : CtorInfo) :
    Except Err Env := do
  let cty : Ty := .classT info.id
  let vinit := info.vinit
  let layout := info.layout
  -- the parameter, `X&` or `const X&`, names the object copied from ([class.copy.ctor]/15): a
  -- variable no event declares, keyed by its function and position; S91: for the move constructor, `X&&`, each
  -- subobject is initialized from an xvalue ("an xvalue referring to the parameter")
  let (env, pid) := env.declareVar (.param c.fn 0)
  let pc := match c.params with | [Ty.ref k _ _] => k | _ => true
  let mv := c.move
  let src : TExpr := .refGlv (.load (.ptr pc cty) (.var (.var pid) false))
  -- `sc`: the subobject of the parameter's object is const, for a parameter `const X&` or a const member
  -- ([basic.type.qualifier]/1), so that its overload resolution is for a const glvalue
  let rec copyElem (cenv : Env) (fuel : Nat) (t : Ty) (sc : Bool) (x : TExpr) (path : List Nat) : Except Err Inits :=
    match fuel with
    | 0 => err env "objects nested too deeply"
    | fuel + 1 =>
      match t with
      | .ref c rt _ => pure [(path, .load (.ptr c rt) x)]
      | .classT m => do pure [(path, ← copyFrom cenv m { e := x, ty := t, cat := if mv then .xvalue else .lvalue, const := sc } true)]
      | .array _ et n => (List.range n).flatMapM fun i => do
          -- [except.ctor]/3: each element, once copied, is known to be initialized
          pure ((← copyElem cenv fuel et sc (.deref (.index et false (.decay t x) (.intLit .long (Int.ofNat i)))) (path ++ [i])) ++
            env.doneAt (path ++ [i]) et)
      -- S72: an unsigned char member is initialized by the value ([basic.indet]/2)
      | t => pure [(path, carryIf env.target t (.load t x))]
  -- in the context of the class, which copies its base class subobject; a base class subobject as
  -- one, without its virtual base class subobjects
  let parts ← info.members.zipIdx.mapM fun (m, k) =>
    if m.virt then pure [] else do
    let is ← copyElem (senv m (match scalarOf m.ty with | .classT id => id | _ => info.id)) 100 m.ty (pc || m.const) (.member info.id k src) [k]
    -- [except.ctor]/3: each subobject, once copied, is known to be initialized
    pure ((match m.baseCls.bind env.cls? with
      | some bci => if m.base then asBaseInits bci [k] is else is
      | none => is) ++ env.memberDone info [] k)
  -- /15: the virtual base class subobjects first, once, each from the corresponding one of the
  -- parameter, which only the most derived object's constructor initializes ([class.base.init]/7),
  -- never an abstract class's ([special]/7)
  let vparts ← (if abstract then [] else vinit).flatMapM fun v => do
    let some vci := env.cls? v | err env "internal: a virtual base class"
    let some p := env.view.virtualPath? info.id v | err env "internal: the path to a virtual base class"
    let is ← copyElem (senv { name := "", ty := .classT v, const := false, access := .pub, base := true } v) 100
      (.classT v) pc (env.toBase info.id p src) (info.vbasePath v)
    pure (asBaseInits vci (info.vbasePath v) is ++ env.doneAt (info.vbasePath v) (.classT v) false)
  let vinits := if layout.dynamic && !vinit.isEmpty then
      ([], TExpr.setDynamic info.id .started (info.owners ++ info.vowners)) :: vparts
    else vparts
  let vinits := if vinit.isEmpty then vinits else startSteps [] vparts ++ vinits
  let inits := withStates info [] parts
  let tf : TFun := { fn := c.fn, ret := .basic .void, params := [(pid, .ref pc cty mv)],
                     body := [], line := line, inits := inits, vinits := vinits, finish := finishSteps }
  pure { env with methods := tf :: env.methods, defined := tf.fn :: env.defined }

/-- A copy or move assignment operator that is not trivial and not deleted, implicitly declared or defaulted, assigns member by
member in declaration order, each subobject as its type does: by the member's selected operator for a class, element by element
for an array, by the built-in operator for a scalar; it returns `*this` ([class.copy.assign]/12, /13): the definition of `a` of
the complete class `info`, in the context of the class (`acc`: the access of the classes it is nested in too); S86: out of
`elabClass`, for one defaulted outside its class too ([dcl.fct.def.default]/5). -/
def assignDef (acc : List ClassId) (info : ClassInfo) (line : Nat) (env : Env) (a : AssignInfo) : Except Err Env := do
  let cty : Ty := .classT info.id
  let vinit := info.vinit
  -- its parameter, keyed by its function and position ([class.copy.assign]/12)
  let (env, pid) := env.declareVar (.param a.fn 0)
  let pc := match a.param with | .ref c _ _ => c | _ => false
  let src : TExpr := .refGlv (.load (.ptr pc cty) (.var (.var pid) false))
  let self : TExpr := .deref .thisPtr
  let rec elemAssign (aenv : Env) (fuel : Nat) (t : Ty) (dst sx : TExpr) (dc sc : Bool) : Except Err (List TExpr) :=
    match fuel with
    | 0 => err env "objects nested too deeply"
    | fuel + 1 =>
      match t with
      | .classT mid => match env.cls? mid with
        | none => err env "internal: the class of a member"
        | some mci => do
          match ← selectAssign aenv mci { e := dst, ty := t, cat := .lvalue, const := dc }
              (Arg.ofR aenv { e := sx, ty := t, cat := if a.move then .xvalue else .lvalue, const := sc }) with
          | .ok (_, r) => pure [r.e]
          | .error e => err env e
      | .array _ et n => (List.range n).flatMapM fun i =>
          let atI (x : TExpr) := TExpr.deref (.index et false (.decay t x) (.intLit .long (Int.ofNat i)))
          elemAssign aenv fuel et (atI dst) (atI sx) dc sc
      -- S72: assigned the value ([basic.indet]/2)
      | t => pure [.assign t dst (carryIf env.target t (.load t sx))]
  -- policy ([class.copy.assign]/12, unspecified; `VBaseAssign`): with `once`, a class with a virtual
  -- base class assigns its virtual base class subobjects once, first, for the object assigned only,
  -- and its direct non-virtual base class subobjects as base class subobjects, which do not
  let once := env.policy.vbaseAssign == .once && !vinit.isEmpty
  let asSub (b : Option ClassId) (es : List TExpr) : List TExpr :=
    if once && (b.bind env.cls?).any (!·.vinit.isEmpty) then es.map fun e => match e with
      | .refGlv c@(.mcall ..) => .refGlv (.asBase c)
      | e => .asBase e
    else es
  -- in the context of the class, which assigns its base class subobject
  let es ← info.members.zipIdx.flatMapM fun (m, k) =>
    if once && m.virt then pure [] else do
    let mc := m.const
    let aenv := { env with access := info.id :: acc, this? := some (info.id, false),
                           subobject := m.baseCls.map (·, info.id) }
    pure (asSub m.baseCls (← elemAssign aenv 100 m.ty (.member info.id k self) (.member info.id k src) mc (mc || pc)))
  let ves ← if !once then pure [] else vinit.flatMapM fun v => do
    let some p := env.view.virtualPath? info.id v | err env "internal: the path to a virtual base class"
    let aenv := { env with access := info.id :: acc, this? := some (info.id, false), subobject := some (v, info.id) }
    pure (asSub (some v) (← elemAssign aenv 100 (.classT v) (env.toBase info.id p self) (env.toBase info.id p src) false pc))
  let tf : TFun := { fn := a.fn, ret := .ref false cty false, params := [(pid, .ref pc cty a.move)],
                     body := es.map (TStmt.expr line ·) ++ [.ret line (some .thisPtr)], line := line,
                     vbody := ves.map (TStmt.expr line ·) }
  pure { env with methods := tf :: env.methods, defined := tf.fn :: env.defined }

mutual
/-- A class-specifier ([class.pre], [class.mem.general]) up to its closing brace: the members,
its nested classes and enumerations, the layout, and the properties of the class that later
rules ask about. Its default member initializers and member function bodies are complete-class
contexts, elaborated by `elabDmis` and `elabClassMethods` once the outermost class enclosing it
is complete ([class.mem.general]/10). -/
def elabClass (fuel : Nat) (env : Env) (d : ClassDef) : Except Err Env :=
  match fuel with
  | 0 => err env "classes nested too deeply"
  | fuel + 1 => do
  let env := { env with line := d.line }
  -- [basic.def.odr]/2: one definition in a translation unit
  if (env.cls? d.id).isSome then return ← err env s!"redefinition of '{d.name}'"
  let env := if d.impl then { env with implClasses := d.id :: env.implClasses } else env
  -- [class.mem.general]/8: a member is not declared twice, static or not
  let rec dupData (seen : List String) : List MemberDecl → Except Err Unit
    | [] => pure ()
    | m :: ms => if m.name != "" && seen.contains m.name then err { env with line := m.line } s!"duplicate member '{m.name}'"
                 else dupData (m.name :: seen) ms
  dupData [] d.members
  let allData := d.members
  -- [class.static.data]/2: not in a local or unnamed class
  if allData.any (·.static) && (env.level > 0 || d.name == "") then
    return ← err env "a local or unnamed class cannot have a static data member"
  -- [dcl.typedef]/5: an unnamed class with a typedef name for linkage purposes, and its member classes
  -- recursively, declare only non-static data members, member enumerations and member classes, and have
  -- no base class or default member initializer
  match linkageError (env.linkRoot d) d with
  | some (l, m) => return ← err { env with line := l } m
  | none => pure ()
  -- [class.derived.general]/2: each base class is a complete class
  for (b, _) in d.bases do
    if (env.cls? b).isNone then return ← err env "the base class is incomplete here"
  -- S77: the alignment the alignment-specifiers of its class-head require ([class.pre]/2, [dcl.align]/2 to /4), evaluated where
  -- the class-head is; every earlier declaration `class-key attribute-specifier-seq identifier ;` of it with alignment-specifiers
  -- specifies the same ([dcl.align]/6: "every defining declaration of that entity shall specify an equivalent alignment")
  let calign ← env.alignOfSpecs d.aligns
  for (c, a, _) in env.fwdAligns do
    if c == d.id && a != calign then
      return ← err env s!"the definition of '{d.name}' does not specify the alignment a declaration of it specifies ([dcl.align]/6)"
  -- its member using-declarators ([namespace.udecl]/3): what only semantic analysis tells of the
  -- declarations each names
  -- /8 for the member functions they name, after /11's hiding
  checkUsingDuplicates env d d.usings []
  for u in d.usings do
    let uenv := { env with line := u.line }
    -- /14: every declaration it names is accessible at its point; /11: it does not name the base member
    -- functions that, considered as members of the class, correspond to a function the class declares
    if u.inaccessible.any (!usingHidden env d ·) then return ← err uenv (Lookup.usingInaccessibleMessage u.name)
    if env.ambiguousRef u.found then return ← err uenv (ambiguousRefMessage u.name)
    -- /3: through a nested-name-specifier that names no base class, only enumerators
    if !u.base && u.named.any (!env.namesEnumerator ·) then
      return ← err uenv (Lookup.memberUsingNotBase u.name)
  -- the members in declaration order, with the nested classes and enumerations among them; a name
  -- in the member-specification denotes a member declared before it ([class.member.lookup]/3), its
  -- member functions among them
  -- analysis has reached the class-head: the start of the definition, which gives the base class
  -- (`Env.view`), precedes the point ([class.derived.general]/2)
  let ienv := match (Lookup.ClassRec.ofEvents d.id (Lookup.answer env.log (.cls d.id))).bind (·.defn) with
    | some i => env.past i.val
    | none => env
  -- each member function is declared at its point of declaration among them (`Env.declareMethod`)
  let (env, others, staticInfos, fields, withFn) ←
    elabItems fuel ienv d d.methods [] (0, 0) [] [] [] (classItems d.members d.nested 0)
  -- [except.spec]/1, /2: `noexcept` makes the exception specification of its functions non-throwing
  let env := { env with nothrowFns := (withFn.filter (·.1.noexcept)).map (·.2) ++ env.nothrowFns }
  -- the members: an unnamed bit-field is none ([class.bit]/2); an anonymous union member is one
  let d := { d with members := d.members.filter fun m => !m.static && (m.name != "" || m.anon) }
  -- [class.union.anon]/1: the members of an anonymous union member are named as members, so
  -- [class.mem.general]/8 counts them
  let anonNames : List (String × Ty × Bool) := d.members.flatMap fun m =>
    if !m.anon then [] else match m.ty with
      | .classT uid => ((env.cls? uid).map fun u => u.members.map fun um => (um.name, um.ty, um.const)).getD []
      | _ => []
  let rec dupAnon (seen : List String) : List String → Except Err Unit
    | [] => pure ()
    | n :: ns => if seen.contains n then err env s!"duplicate member '{n}'" else dupAnon (n :: seen) ns
  dupAnon (allData.filterMap (fun m => if m.name == "" then none else some m.name) ++ d.methods.map (·.name) ++
    others.map (·.1)) (anonNames.map (·.1))
  -- the base class subobjects are the first subobjects, in the order of the base-specifiers
  -- ([class.derived.general]/2)
  let d := { d with members := d.bases.zipIdx.map (fun ((b, a), k) =>
      ({ name := "", const := false, ty := .classT b, access := a, line := d.line, base := true,
         virt := d.virtualBases.contains k } : MemberDecl)) ++ d.members }
  -- [class.mi]/4, [class.base.init]/15: its virtual base classes, direct and indirect, in the order of
  -- their initialization: a depth-first left-to-right traversal of the graph of base classes, [I] a
  -- virtual base class listed once the traversal has left it, after its own (as Clang and GCC
  -- initialize them; read as the order in which the traversal finishes them)
  let vinit : List ClassId := (d.bases.zipIdx.flatMap fun ((b, _), k) =>
    (((env.cls? b).map (·.vinit)).getD []) ++ (if d.virtualBases.contains k then [b] else [])).eraseDups
  let widths := d.bases.map (fun _ => none) ++ (fields.filter (·.named)).map (·.width)
  if d.isUnion then
    -- [class.union.general]/4: no member of reference type
    if d.members.any (fun m => match m.ty with | .ref .. => true | _ => false) then
      return ← err env "a union with a member of reference type"
    -- [class.union.anon]/4: at most one variant member with a default member initializer
    if (d.members.filter (·.init.isSome)).length > 1 then
      return ← err env "more than one member of the union has a default member initializer"
    -- S60: a member of class type whose copy constructor, assignment operator or destructor is not trivial, or
    -- whose destructor is deleted or not public, makes the union's special member functions what [class.default.ctor]/2,
    -- [class.copy.ctor]/10, [class.copy.assign]/7 and [class.dtor]/7 say of variant members (below); S13's stop is gone
    pure ()
  -- [basic.link]/8: each member function the class declares is a function of the table, decided
  -- from its key at its point of declaration, before any ID naming it is stored (MODEL.md 3,
  -- `elabItems`); the implicitly declared ones follow (below)
  -- member functions: [class.mem.general]/8, a member is not declared twice;
  -- [basic.scope.scope]/6, a function does not share its name with a data member
  -- [basic.scope.scope]/3, /4: two member functions of one name with the same parameter-type-list
  -- correspond, and so declare the member twice ([class.mem.general]/8), unless both are non-static
  -- and their object parameters do not correspond: their cv-qualifications differ, or both have
  -- ref-qualifiers and these differ. Other declarations of the name are overloads.
  let rec checkM (seen : List MethodInfo) : List (MethodDef × Lookup.FunId) → Except Err (List MethodInfo)
    | [] => pure seen.reverse
    | (m, f) :: ms => do
      let env := { env with line := m.line }
      if allData.any (·.name == m.name) then return ← err env s!"duplicate member '{m.name}'"
      -- [class.static.mfct]/2 (note), [dcl.fct]/11: a static member function has no cv-qualifier
      -- and no ref-qualifier
      if m.static && m.const then return ← err env "a static member function cannot be const"
      if m.static && m.refQual.isSome then return ← err env "a static member function cannot have a ref-qualifier"
      if seen.any fun o => o.name == m.name && o.params == m.params.map (·.ty) &&
          (o.static || m.static || (o.const == m.const && (o.refQual == m.refQual || o.refQual.isNone || m.refQual.isNone))) then
        return ← err env s!"duplicate member '{m.name}'"
      checkTy env m.ret
      checkZeroBound env m.params
      m.params.forM fun p => checkTy env p.ty
      match m.ret with
      | .array .. | .func .. => return ← err env "a function cannot return an array or a function"   -- [dcl.fct]/11
      | _ => pure ()
      if m.params.any (·.ty == .basic .void) then return ← err env "a parameter cannot have type void"
      -- [dcl.fct.def.default]/1: only a special member function is explicitly defaulted
      if m.defaulted then return ← err env s!"'{m.name}' is not a special member function and cannot be defaulted"
      checkM ({ name := m.name, ret := m.ret, retConst := m.retConst, params := m.params.map (·.ty), const := m.const, access := m.access,
                deleted := m.deleted, deleteText := m.deleteText, static := m.static, refQual := m.refQual, fn := f, id := m.id,
                virt := m.virt, pure := m.pure, final := m.final, constexpr := m.constexpr } :: seen) ms
  let methodDefs := (withFn.filter fun (m, _) => !m.ctor && !m.dtor && m.name != "operator=").map (·.1)
  let methods ← checkM [] (withFn.filter fun (m, _) => !m.ctor && !m.dtor && m.name != "operator=")
  -- [class.virtual]/2: the virtual functions of the base class subobjects, each entry with its final
  -- overrider in its base class, for its subobject of the base, now by its canonical path in a most
  -- derived object of this class (`liftSub`; MODEL.md 14 [I]), so a shared virtual base class
  -- subobject has the entries of each direct base class that has it
  let mlen := d.members.length
  let vbaseOrder := env.layouts.vbasesOf (d.bases.map (·.1)) d.virtualBases
  let baseVirtuals : List Virtual := d.bases.zipIdx.flatMap fun ((b, _), k) =>
    match env.cls? b with
    | some bci =>
      let lift := liftSub mlen vbaseOrder bci.layout k (d.virtualBases.contains k)
      bci.virtuals.map fun v => { v with sub := lift v.sub, this := lift v.this }
    | none => []
  -- whether one subobject is a base class subobject of another, by their canonical paths
  let below := subBelow env.layouts mlen vbaseOrder (d.bases.map (·.1))
  -- [class.virtual]/2: a member function that corresponds to a virtual function of a base class
  -- overrides it (`overridesVirtual`)
  let corresponds := overridesVirtual
  -- (a static member function is not virtual, so `Virtual.overrides` of the table does not meet one)
  -- /8: the return type of an overrider is the overridden function's, or covariant with it: pointers
  -- or lvalue references to classes (the subset has no other cv-qualification of them), the
  -- overridden function's class the overrider's or an unambiguous base class of it accessible in the
  -- overrider's class, no more cv-qualified than the overridden function's; /9: a class other than
  -- the overridden function's complete at the locus of the overriding declaration or the class itself
  let retOk (m : MethodInfo) (v : Virtual) : Except Err Unit := do
    if m.ret == v.ret && m.retConst == v.retConst then return ()
    -- the return types differ in their top-level const ([dcl.fct]/1)
    if m.ret == v.ret then return ← err env s!"the return type of '{m.name}' differs from that of the function it overrides"
    let cov : Option (Bool × ClassId × Bool × ClassId) := match m.ret, v.ret with
      | .ptr dc (.classT x), .ptr bc (.classT y) | .ref dc (.classT x) _, .ref bc (.classT y) _ => some (dc, x, bc, y)
      | _, _ => none
    let some (dc, x, bc, y) := cov | return ← err env s!"the return type of '{m.name}' differs from that of the function it overrides"
    if dc && !bc then return ← err env s!"the return type of '{m.name}' is more cv-qualified than that of the function it overrides"
    let mpoint := (m.id.map (· + 1)).getD env.point
    if x != d.id && !Lookup.isComplete env.log mpoint x then
      return ← err env s!"the class in the return type of '{m.name}' is incomplete at its declaration"
    let cenv := env.memberCtx d.id
    if !cenv.reaches x y then err env s!"the return type of '{m.name}' is not covariant with that of the function it overrides"
    else if (cenv.path? x y).isNone then err env s!"the class in the return type of the function '{m.name}' overrides is an ambiguous base class"
    else if cenv.baseOk y x then pure ()
    else err env s!"the class in the return type of the function '{m.name}' overrides is an inaccessible base class"
  -- which virtual functions of the base classes each member function overrides, and the checks
  -- overriding makes; a function that overrides one is virtual (/1)
  let methods ← (methods.zip methodDefs).mapM fun (m, md) => do
    let env := { env with line := md.line }
    let os := baseVirtuals.filter (corresponds m)
    let virt := md.virt || !os.isEmpty
    -- [I] [class.virtual]/1 makes only a non-static member function virtual, as its notes /11 and
    -- [class.static.mfct]/2 say, so a static one that would override a virtual function is ill-formed
    if m.static && !os.isEmpty then return ← err env s!"the static member function '{m.name}' overrides a virtual function"
    if d.isUnion && virt then return ← err env "a union has no virtual functions"   -- [class.union.general]/4
    if md.pure && !virt then return ← err env "a pure-specifier on a function that is not virtual"   -- [class.mem.general]/17
    if (md.override || md.final) && !virt then
      return ← err env s!"a virt-specifier on '{m.name}', which is not virtual"   -- [class.mem.general]/19
    if md.override && os.isEmpty then
      return ← err env s!"'{m.name}' is marked override and overrides no member function of a base class"   -- [class.virtual]/5
    -- [except.spec]/5: an overrider of a virtual function with a non-throwing exception specification has
    -- one too, unless it is deleted. Only `noexcept` gives a member function other than a destructor one
    -- (/4: it is not defaulted on its first declaration, being an overrider), which a program cannot write
    -- yet, so a program's overrider without it is potentially-throwing: ill-formed, exactly
    if !md.noexcept && !md.deleted && os.any (env.nothrowFns.contains ·.fn) then
      return ← err env s!"'{m.name}' has a potentially-throwing exception specification and overrides a virtual function with a non-throwing one ([except.spec]/4, /5)"
    for v in os do
      if v.final then return ← err env s!"'{m.name}' overrides a function marked final"   -- /4
      if v.refQual != m.refQual then return ← err env s!"the ref-qualifier of '{m.name}' differs from that of the function it overrides"   -- /7
      if v.deleted != m.deleted then return ← err env s!"'{m.name}' and the function it overrides are not both deleted"   -- /17
      retOk m v
    pure { m with virt := virt }
  -- [class.dtor]/4: one destructor; /2: else one implicitly declared
  let dtorDefs := d.methods.filter (·.dtor)
  if dtorDefs.length > 1 then return ← err env "a destructor is declared twice"   -- [class.mem.general]/8
  -- [class.virtual]/2: the destructor, declared or implicitly declared, corresponds to the
  -- destructor of a base class ([basic.scope.scope]/4) and so overrides it if that is virtual
  let baseDtorV := baseVirtuals.find? (·.name == "~")
  let dtorVirtual := dtorDefs.any (·.virt) || baseDtorV.isSome
  let dtorPure := dtorDefs.any (·.pure)
  for md in dtorDefs do
    let env := { env with line := md.line }
    if md.pure && !dtorVirtual then return ← err env "a pure-specifier on a destructor that is not virtual"   -- [class.mem.general]/17
    if (md.override || md.final) && !dtorVirtual then return ← err env "a virt-specifier on a destructor that is not virtual"   -- /19
    if md.override && baseDtorV.isNone then
      return ← err env "the destructor is marked override and overrides no destructor of a base class"   -- [class.virtual]/5
  if (baseVirtuals.filter (·.name == "~")).any (·.final) then
    return ← err env "the destructor overrides a destructor marked final"   -- [class.virtual]/4
  if d.isUnion && dtorVirtual then return ← err env "a union has no virtual functions"   -- [class.union.general]/4
  -- [class.virtual]/1: a polymorphic class, which has a virtual function, its own or a base class's
  let poly := !baseVirtuals.isEmpty || methods.any (·.virt) || dtorVirtual
  -- the virtual functions the class declares, each its own final overrider, the destructor's by its
  -- function `dtorFn` (declared below, after the implicitly declared constructors)
  let ownVirtuals (dtorFn : Lookup.FunId) : List Virtual := (methods.filter (·.virt)).map (fun m => ({
      fn := m.fn, cls := d.id, name := m.name, params := m.params, const := m.const, refQual := m.refQual,
        ret := m.ret, retConst := m.retConst, deleted := m.deleted, final := m.final, pure := m.pure, over := m.fn, overCls := d.id,
        overRet := m.ret, overPure := m.pure } : Virtual)) ++
    (if dtorVirtual then
      [{ fn := dtorFn, cls := d.id, name := "~", params := [], ret := .basic .void, deleted := dtorDefs.any (·.deleted),
         final := dtorDefs.any (·.final), pure := dtorPure, over := dtorFn, overCls := d.id, overRet := .basic .void,
         overPure := dtorPure }]
     else [])
  -- [class.virtual]/2: a virtual function of a base class subobject with more than one final overrider,
  -- which only a shared virtual base class subobject can have, makes the class ill-formed, unless the
  -- class's own function overrides it (the examples of /14: `Error`, `Okay`)
  let own0 := ownVirtuals ⟨0⟩
  let over0 : Virtual → Option Virtual := fun v => own0.find? (·.overrides v)
  match overriderConflicts baseVirtuals over0 below with
  | (v, _) :: _ =>
    return ← err env (if v.name == "~" then "a virtual destructor of a base class subobject has more than one final overrider in the class"
      else s!"the virtual function '{v.name}' of a base class subobject has more than one final overrider in the class")
  | [] => pure ()
  -- [class.abstract]/4: abstract if the final overrider of a virtual function, for some subobject, is pure
  let abstract := (overriderTable baseVirtuals own0 over0 below).any (·.overPure)
  -- user-provided: not defaulted or deleted on its first declaration ([dcl.fct.def.default]/5)
  let userDtor := dtorDefs.any fun m => !m.defaulted && !m.deleted
  let dtorAccess := (dtorDefs.head?.map (·.access)).getD .pub
  -- [class.dtor]/8: trivial if not user-provided and not virtual, and the direct base classes' and, unless the class is a
  -- union, the non-variant non-static data members' of class type are (an anonymous union member's always is, S60)
  let trivialDtor := !userDtor && !dtorVirtual && env.membersTrivialDtor d.isUnion d.members
  -- constructors ([class.ctor]): those the class declares, each identified by its position
  let cty : Ty := .classT d.id
  let isCopyParams := copyCtorParams cty
  -- S91, [class.copy.ctor]/2: `X&&` or `const X&&` (the subset has no volatile and no default arguments of constructors)
  let isMoveParams := moveCtorParams cty
  let userDefs := d.methods.filter (·.ctor)
  let rec checkC (seen : List (List Ty)) : List MethodDef → Except Err Unit
    | [] => pure ()
    | m :: ms => do
      let env := { env with line := m.line }
      let ps := m.params.map (·.ty)
      checkZeroBound env m.params
      ps.forM (checkTy env ·)
      if ps.any (· == .basic .void) then return ← err env "a parameter cannot have type void"
      -- [class.mem.general]/8: a member is not declared twice
      if seen.contains ps then return ← err env "a constructor is declared twice"
      -- [class.copy.ctor]/5: a constructor whose only parameter is of its class type
      if ps == [cty] then return ← err env "a constructor cannot take its own class by value"
      -- [dcl.fct.def.default]/1: only a special member function is defaulted: of the constructors, a default, copy or move
      -- constructor (S91: the move constructor, [class.copy.ctor]/2)
      if m.defaulted && !ps.isEmpty && !isCopyParams ps && !isMoveParams ps then
        return ← err env "only a default, copy or move constructor can be defaulted ([dcl.fct.def.default]/1)"
      -- S91, [dcl.fct.def.default]/2: a defaulted move constructor has the type of the implicitly declared one, `X(X&&)`
      -- (/9); none of /2's differences is about a move constructor's parameter
      if m.defaulted && isMoveParams ps && ps != [.ref false cty true] then
        return ← err env s!"a defaulted move constructor takes 'const {d.name}&&', where the implicitly declared one would take '{d.name}&&' ([dcl.fct.def.default]/2)"
      checkC (ps :: seen) ms
  checkC [] userDefs
  let userCtors := !userDefs.isEmpty
  let ms : List MemberInfo := (d.members.zip widths).map fun (m, w) =>
    { name := m.name, ty := m.ty, const := m.const || arrayConst m.ty, access := m.access, hasInit := m.init.isSome,
      width := w, anon := m.anon, base := m.base, virt := m.virt }
  -- [special]/7: its potentially constructed subobjects: its direct non-static data members, its
  -- non-virtual direct base classes and, if the class is not abstract, its virtual base classes
  let pcs : List MemberInfo := ms.filter (!·.virt) ++
    if abstract then [] else vinit.map fun v => { name := "", ty := .classT v, const := false, access := .pub, base := true }
  let isRef (t : Ty) : Bool := match t with | .ref .. => true | _ => false
  let elemCls (t : Ty) : Option ClassInfo := match scalarOf t with
    | .classT id => env.cls? id
    | _ => none
  -- [class.prop]/2: the same access for every non-static data member, no reference member,
  -- members of class type and base classes that are standard-layout, the non-static data members
  -- and bit-fields of the class and its base classes all declared in one class, and no base class
  -- of a type of the set M of the class
  let own := ms.filter (!·.base)
  let sameAccess := match own with
    | [] => true
    | m :: _ => own.all (·.access == m.access)
  let baseInfos := (d.bases.flatMap fun (b, _) => env.view.closure b).eraseDups.filterMap env.cls?
  -- the classes of its base class subobjects, one for each ([class.mi]/4)
  let baseSubs := d.bases.flatMap fun (b, _) => env.view.lattice 1000 b
  let rec mset (fuel : Nat) (t : Ty) : List Ty :=
    match fuel with
    | 0 => []
    | fuel + 1 =>
      match t with
      | .array _ e _ => e :: mset fuel e
      | .classT id => match env.cls? id with
        | some c =>
          if c.isUnion then c.members.flatMap fun m => m.ty :: mset fuel m.ty
          else match c.members.find? (!·.base) with
            | some m => m.ty :: mset fuel m.ty
            | none => []
        | none => []
      | _ => []
  let mOfS := match own.head? with
    | some m => m.ty :: mset 100 m.ty
    | none => []
  -- [class.prop]/2: no virtual functions and no virtual base classes either
  let standard := !poly && vinit.isEmpty && sameAccess && ms.all (fun m =>
    !isRef m.ty && ((elemCls m.ty).map (·.layout.standardLayout)).getD true) &&
    ((if fields.isEmpty then 0 else 1) + (baseInfos.filter (·.ownFields)).length ≤ 1) &&
    -- at most one base class subobject of any given type
    baseSubs.length == baseSubs.eraseDups.length &&
    !baseInfos.any (fun bi => mOfS.contains (.classT bi.id))
  -- [dcl.init.aggr]/1: no user-declared or inherited constructors, and no virtual functions
  let aggregate := !userCtors && d.inherits.isEmpty && !poly && vinit.isEmpty && ms.all (·.access == .pub)
  -- [class.default.ctor]/2: members with a default member initializer do not count; for a union, only its anonymous union
  -- members, which are not variant members ([class.union.anon]/4), and variant members with a default member initializer
  -- whose destructor is deleted or inaccessible do (/2.1's reference members [class.union.general]/4 excludes, /2.2 is for
  -- a non-union class only)
  -- the context of the class's implicitly defined special member functions, for the subobject
  -- `m` of class `mid`: `R` occurs in a member of the class, which initializes or assigns its base
  -- class subobject ([class.access.base]/5, [class.protected]/1)
  let senv (m : MemberInfo) (mid : ClassId) : Env :=
    { env with access := d.id :: env.access, subobject := if m.base then some (mid, d.id) else none }
  -- a subobject of class type whose default constructor overload resolution finds no usable
  -- candidate for: none, deleted, or inaccessible from the defaulted constructor ([class.default.ctor]/2)
  let defaultUnusable (m : MemberInfo) : Bool := match scalarOf m.ty with
    | .classT id => match env.cls? id with
      | some mci => mci.userCtors && match defaultCtor (senv m id) mci with
        | .ok _ => false
        | .error _ => true
      | none => false
    | _ => false
  -- a subobject of class type whose destructor is deleted or inaccessible from the class's special
  -- member functions ([class.default.ctor]/2, [class.copy.ctor]/10, [class.dtor]/7); S60: an anonymous union member's
  -- too, which /7 can make deleted
  let dtorUnusable (m : MemberInfo) : Bool := match scalarOf m.ty with
    | .classT id => match (senv m id).dtorCheck m.ty with
      | .ok _ => false
      | .error _ => true
    | _ => false
  -- [class.dtor]/7: for a non-union class, a non-variant potentially constructed subobject, an anonymous union member
  -- included; a union's variant members do not count
  let subDtorUnusable := !d.isUnion && pcs.any dtorUnusable
  -- [class.dtor]/13, /14: those a user-provided destructor destroys, the direct non-variant members other than anonymous
  -- unions and the base class subobjects
  let destroyedUnusable := !d.isUnion && pcs.any fun m => !m.anon && dtorUnusable m
  -- [class.copy.ctor]/10: any potentially constructed subobject, variant members included
  let copyDtorUnusable := pcs.any dtorUnusable
  -- [class.default.ctor]/2.4: a potentially constructed subobject that is non-variant or has a default member initializer
  let defaultDtorUnusable := pcs.any fun m => (!d.isUnion || m.anon || m.hasInit) && dtorUnusable m
  let blocks (m : MemberInfo) : Bool :=
    !m.hasInit && (isRef m.ty || (m.const && !env.constDefault m.ty) || env.defaultDeleted m.ty || defaultUnusable m)
  -- /2.3: in a union, only its anonymous union members are non-variant subobjects
  let implicitDefaultDeleted := defaultDtorUnusable || pcs.any fun m => (!d.isUnion || m.anon) && blocks m
  -- the subobjects that make it deleted, for the constructors a class derived from it inherits
  -- ([class.inhctor.init]/1): by their indices, the virtual base classes by their classes
  let defaultBlocked := (ms.zipIdx.filter fun (m, _) => !m.virt && blocks m).map (·.2)
  let defaultBlockedV := (pcs.drop (ms.filter (!·.virt)).length).filterMap fun m =>
    if blocks m then match m.ty with | .classT v => some v | _ => none else none
  -- [class.copy.ctor]/11: trivial if the members' copy constructors are; /10: a defaulted copy
  -- constructor is deleted if a subobject cannot be copied from an lvalue of its type, const if the
  -- constructor's parameter refers to const (`pc`): no usable copy constructor, deleted or
  -- inaccessible from the defaulted constructor
  let memberTrivial (t : Ty) : Bool := match scalarOf t with
    | .classT id => ((env.cls? id).map (·.trivialCopy)).getD true
    | _ => true
  let copyOkFor (pc : Bool) : Except Err Bool := do
    let oks ← pcs.mapM fun m => match scalarOf m.ty with
      | .classT id => do
        -- the subobject of the source: a const member is const whatever the parameter ([basic.type.qualifier]/1)
        match copyFrom (senv m id) id { e := .intLit .int 0, ty := .classT id, cat := .lvalue, const := pc || m.const } true with
        | .ok _ => pure true
        | .error e => if isNotYet e then .error e else pure false
      | _ => pure true
    -- /10: in the case of a variant member, the selected constructor not trivial (S60)
    pure (oks.all id && !copyDtorUnusable && !env.variantCopyNontrivial d.isUnion pcs)
  let membersCopyOk ← copyOkFor true
  -- S90, /10: "for the copy constructor, a non-static data member of rvalue reference type"
  let rvMember := ms.any fun m => !m.base && match m.ty with | .ref _ _ true => true | _ => false
  -- S91, /10 for a defaulted move constructor: each potentially constructed subobject of class type M has a usable
  -- candidate for its move, from an xvalue of M (const for a const member; "an xvalue referring to the parameter", /15),
  -- a defaulted move constructor of M defined as deleted being no candidate, so M's copy constructor may be selected
  -- ([over.match.funcs.general]/9); no deleted or inaccessible destructor; and, in the case of a variant member, the
  -- selected constructor trivial. A non-static data member of rvalue reference type does not delete it (/10's last
  -- bullet is for the copy constructor).
  let xvalueOf (m : MemberInfo) (id : ClassId) : R := { e := .intLit .int 0, ty := .classT id, cat := .xvalue, const := m.const }
  let moveOk : Except Err Bool := do
    let oks ← pcs.mapM fun m => match scalarOf m.ty with
      | .classT id =>
        -- an anonymous union member's members are direct members of the class ([class.mem.general]/4), and its variant
        -- members ([class.union.general]/2): they are moved as the anonymous union's own move constructor moves them, whose
        -- /10 is theirs; it is deleted exactly where one of them deletes the class's (not by the fallback to the union's
        -- copy constructor that [over.match.funcs.general]/9 gives overload resolution)
        if m.anon then pure (((env.cls? id).bind fun u => u.ctors.find? (·.move)).any (!·.deleted)) else do
        match copyFrom (senv m id) id (xvalueOf m id) true with
        | .ok _ => pure true
        | .error e => if isNotYet e then .error e else pure false
      | _ => pure true
    let variantOk ← if !d.isUnion then pure true else (ms.filter (!·.anon)).allM fun m => match scalarOf m.ty with
      | .classT id => match env.cls? id with
        | some mci => do pure ((← selectedCtor (senv m id) mci (xvalueOf m id)).any fun c => c.inlined && !c.deleted)
        | none => pure true
      | _ => pure true
    pure (oks.all id && !copyDtorUnusable && variantOk)
  let moveCtorDeleted := !(← moveOk)
  -- /12: trivial if, with no virtual functions or virtual base classes, the constructor selected to move each direct base
  -- class subobject and each non-static data member of class type (or array thereof) is trivial (a direct member of the
  -- base class: an inherited constructor is no candidate for one argument, [over.match.funcs.general]/9)
  let membersMoveTrivial ← ms.allM fun m => match scalarOf m.ty with
    | .classT id => match env.cls? id with
      | some mci => do pure ((← selectedCtor (senv m id) mci (xvalueOf m id)).all (·.inlined))
      | none => pure true
    | _ => pure true
  -- /7: the implicitly declared copy constructor takes `const X&` if each potentially constructed
  -- subobject of a class type M (or array thereof) has a copy constructor whose first parameter is
  -- of type `const M&`, else `X&`
  let copyConst := pcs.all fun m => match scalarOf m.ty with
    | .classT id => ((env.cls? id).map fun c => c.ctors.any fun k => k.copy && k.params == [.ref true (.classT id) false]).getD true
    | _ => true
  -- [class.dtor]/7: a defaulted destructor (implicitly declared or `= default`) is deleted by such a
  -- subobject; /13, /14: a user-provided one calls the subobjects' destructors, which must be usable.
  -- [I] Policy for CWG2999 and CWG3189: the first rule of /7 for unions added by P3074R7 (deleted where the
  -- default constructor is not trivial) is not applied; S60: its second is, a variant member with a default member
  -- initializer of a class type whose destructor is not trivial (or an array of one), and through an anonymous union
  -- member, whose own variant members are the union's ([class.union.anon]/4), that member's deleted destructor
  let dtorDeleted := (dtorDefs.any (·.deleted)) || (!userDtor && (subDtorUnusable || env.unionDtorDeleted d.isUnion ms))
  -- [class.virtual]/17: a deleted destructor does not override one that is not, nor the reverse
  if (baseVirtuals.filter (·.name == "~")).any (·.deleted != dtorDeleted) then
    return ← err env "the destructor and the destructor it overrides are not both deleted"
  let membersTrivial := ms.all (memberTrivial ·.ty)
  let userCopy := userDefs.find? fun m => isCopyParams (m.params.map (·.ty))
  -- S86: for an explicitly-defaulted definition outside the class of a copy constructor the class declares taking `X&`:
  -- deleted ([class.copy.ctor]/10), computed only where the class declares one
  let outCopyN ← if userDefs.any (fun m => !m.defaulted && !m.deleted && m.params.map (·.ty) == [.ref false cty false]) then
      (!·) <$> copyOkFor false else pure false
  -- [class.copy.ctor]/12: and no virtual functions or virtual base classes
  let trivialCopy := !poly && vinit.isEmpty && membersTrivial && (userCopy.map (·.defaulted)).getD true
  -- S91: the user-declared move constructor, if any; /12, as for the copy constructor
  let userMove := userDefs.find? fun m => isMoveParams (m.params.map (·.ty))
  let trivialMove := !poly && vinit.isEmpty && membersMoveTrivial && (userMove.map (·.defaulted)).getD true
  -- assignment operators ([over.assign], [class.copy.assign]): those the class declares
  let asgDefs := d.methods.filter (·.name == "operator=")
  let isCopyParam (t : Ty) : Bool := match t with
    | .ref _ t false => t == cty
    | .ref .. => false
    | t => t == cty
  let rec checkA (seen : List (Ty × Bool × Option Bool)) : List MethodDef → Except Err Unit
    | [] => pure ()
    | m :: ms => do
      let env := { env with line := m.line }
      match m.params with
      | [p] => do
        checkZeroBound env m.params
        checkTy env p.ty
        checkTy env m.ret
        match m.ret with
        | .array .. | .func .. => return ← err env "a function cannot return an array or a function"   -- [dcl.fct]/11
        | _ => pure ()
        if p.ty == .basic .void then return ← err env "a parameter cannot have type void"
        -- [basic.scope.scope]/3, /4, [class.mem.general]/8, as for the other member functions
        if seen.any fun (t, c, rq) => t == p.ty && c == m.const && (rq == m.refQual || rq.isNone || m.refQual.isNone) then
          return ← err env "an assignment operator is declared twice"
        -- [dcl.fct.def.default]/2: an explicitly defaulted assignment operator may have the `&` ref-qualifier, not `&&` (S89)
        if m.defaulted && m.refQual == some true then
          return ← err env "a defaulted assignment operator has the ref-qualifier '&&', which the implicitly declared one does not have ([dcl.fct.def.default]/2: it may have '&')"
        -- [dcl.fct.def.default]/2: a defaulted copy assignment operator has the type of the
        -- implicit one, `X& (const X&)`, but for a parameter `X&`; S91: a defaulted move assignment operator `X& (X&&)` (/5)
        if m.defaulted && !(m.ret == .ref false cty false && !m.const &&
            (p.ty == .ref true cty false || p.ty == .ref false cty false || p.ty == .ref false cty true)) then
          return ← err env "a defaulted assignment operator does not have the type of the implicitly declared one"
        checkA ((p.ty, m.const, m.refQual) :: seen) ms
      -- [over.assign]/1: a non-static member function with exactly one non-object parameter
      | _ => err env "an assignment operator takes exactly one parameter"
  checkA [] asgDefs
  let userCopyAssign := asgDefs.any fun m => match m.params with | [p] => isCopyParam p.ty | _ => false
  -- S91, [class.copy.assign]/3: a move assignment operator takes `X&&` or `const X&&`
  let isMoveParam := moveAssignParam cty
  let userMoveAssign := asgDefs.any fun m => match m.params with | [p] => isMoveParam p.ty | _ => false
  -- [class.copy.ctor]/6, [class.copy.assign]/2: a class that declares a move constructor or move assignment operator has its
  -- implicitly declared copy constructor and copy assignment operator defined as deleted
  let declaresMove := userMove.isSome || userMoveAssign
  -- [class.copy.assign]/2: the implicitly declared copy assignment operator takes `const X&` if
  -- each member of class type M (or array thereof) has a copy assignment operator taking
  -- `const M&` or `M`, else `X&`
  let constForm := d.members.all fun m => match scalarOf m.ty with
    | .classT id => ((env.cls? id).map fun c => c.assigns.any fun a =>
        a.copy && (a.param == .ref true (.classT id) false || a.param == .classT id)).getD true
    | _ => true
  -- /7, /9: a defaulted copy (`pc`: its parameter refers to const) or move assignment operator
  -- is deleted for a reference member, a const member of non-class type, or a member of class
  -- type that overload resolution, from the function's context, finds no usable operator for;
  -- it is trivial if every member's selected operator is
  let memberAssign (move pc : Bool) (m : MemberDecl) : Except Err (Option Bool) :=
    let aenv := { env with access := d.id :: env.access,
                           subobject := (declBase m).map (·, d.id) }
    let mc := m.const || arrayConst m.ty
    match m.ty with
    | .ref .. => pure none
    | t => match scalarOf t with
      | .classT mid => match env.cls? mid with
        | none => pure none
        -- S91: an anonymous union member's members are direct members of the class ([class.mem.general]/4), variant
        -- members: moved as the anonymous union's own move assignment operator moves them, whose /7 is theirs
        | some mci => if move && m.anon then pure ((mci.assigns.find? (·.move)).bind fun a => if a.deleted then none else some a.inlined) else do
          let mt : Ty := .classT mid
          let objR : R := { e := .intLit .int 0, ty := mt, cat := .lvalue, const := mc }
          let argR : R := { e := .intLit .int 0, ty := mt, cat := if move then .xvalue else .lvalue,
                            const := mc || (pc && !move) }
          -- /9: for a base class subobject, the operator selected is a direct member of the base class;
          -- [I] for a member too, though /9 does not ask it there: one a using-declarator of the member's
          -- class names assigns only its own subobject of the member (/12), not all its cells
          -- (MODEL.md 14)
          match ← selectAssign aenv mci objR (Arg.ofR aenv argR) with
          | .ok (c, _) => pure (some (c.a.inlined && c.cls == mid))
          | .error _ => pure none
      | _ => pure (if mc then none else some true)
  let defaultedOp (move pc : Bool) : Except Err (Bool × Bool) := do
    let rs ← d.members.mapM (memberAssign move pc)
    -- [class.copy.assign]/9: trivial only without virtual functions and virtual base classes; /7: deleted also, in the case
    -- of a variant member, where the selected operator is not trivial (S60; an anonymous union member's is trivial unless
    -- deleted)
    pure (rs.any (·.isNone) || (d.isUnion && rs.any (· == some false)), !poly && vinit.isEmpty && rs.all (· == some true))
  let (copyDel, copyTriv) ← defaultedOp false constForm
  let (moveDel, moveTriv) ← defaultedOp true false
  -- S86: for an explicitly-defaulted definition outside the class of a copy assignment operator the class declares, taking
  -- `const X&` (`true`) or `X&` (`false`): deleted ([class.copy.assign]/7); computed only where the class declares one
  let declaresAssign (pc : Bool) : Bool := asgDefs.any fun m => !m.defaulted && !m.deleted && match m.params with
    | [p] => p.ty == .ref pc cty false
    | _ => false
  -- (taking `const X&` where the implicit one takes `X&` is ill-formed by [dcl.fct.def.default]/2 first)
  let outAssignC := constForm && copyDel
  let outAssignN ← if !constForm then pure copyDel else if declaresAssign false then (·.1) <$> defaultedOp false false else pure false
  let userAssigns ← (withFn.filter (·.1.name == "operator=")).mapM fun (m, f) => do
    let pt := (m.params.head?.map (·.ty)).getD cty
    if m.defaulted && isMoveParam pt then do
      -- S91: a defaulted move assignment operator ([class.copy.assign]/7, /9), its type `X& (X&&)` (checked above)
      let (del, triv) ← defaultedOp true false
      pure ({ param := pt, ret := m.ret, retConst := m.retConst, refQual := m.refQual, access := m.access, move := true,
              defaulted := true, deleted := del, fn := f, inlined := triv, constexpr := m.constexpr, declared := true } : AssignInfo)
    else if m.defaulted then do
      -- [dcl.fct.def.default]/2: `const X&` where the implicit one takes `X&` defines it as deleted
      let pc := pt == .ref true cty false
      let (del, triv) ← defaultedOp false pc
      -- S89: with its `&` ref-qualifier, which its implicit object parameter has ([over.match.funcs.general]/5)
      pure ({ param := pt, ret := m.ret, retConst := m.retConst, refQual := m.refQual, access := m.access, copy := true,
              defaulted := true, deleted := del || (pc && !constForm), fn := f, inlined := triv, constexpr := m.constexpr,
              declared := true } : AssignInfo)
    else pure { param := pt, ret := m.ret, retConst := m.retConst, const := m.const, refQual := m.refQual, access := m.access, deleted := m.deleted,
                deleteText := m.deleteText, declared := true,
                copy := isCopyParam pt, move := isMoveParam pt, user := !m.deleted, fn := f, inlined := m.deleted, constexpr := m.constexpr }
  -- /2: implicitly declared if the class declares no copy assignment operator, defined as deleted if it declares a move
  -- constructor or move assignment operator; /4: the move assignment operator if it declares no copy constructor, move
  -- constructor (S91), copy or move assignment operator or destructor
  let implicitCopyA : List AssignInfo := if userCopyAssign then [] else
    [{ param := .ref constForm cty false, ret := .ref false cty false, copy := true, defaulted := true, deleted := copyDel || declaresMove,
       deleteText := if declaresMove then some implicitCopyAssignDeleted else none, inlined := copyTriv }]
  let implicitMoveA : List AssignInfo :=
    if !implicitMoveDeclared userCopy.isSome userMove.isSome userCopyAssign userMoveAssign !dtorDefs.isEmpty then []
    else [{ param := .ref false cty true, ret := .ref false cty false, move := true, defaulted := true, deleted := moveDel, inlined := moveTriv }]
  -- a defaulted copy constructor taking `const X&` where the implicit one takes `X&` is deleted
  -- ([dcl.fct.def.default]/2); otherwise as /10 says for its parameter
  let copyDeleted (pc : Bool) : Except Err Bool :=
    if pc then pure (rvMember || !copyConst || !membersCopyOk) else do pure (rvMember || !(← copyOkFor false))
  let userInfos : List CtorInfo ← (withFn.filter (·.1.ctor)).mapM fun (m, f) => do
    let ps := m.params.map (·.ty)
    let del ← if !m.defaulted then pure false else if ps.isEmpty then pure implicitDefaultDeleted
      else if isMoveParams ps then pure moveCtorDeleted
      else copyDeleted (match ps with | [Ty.ref c _ _] => c | _ => true)
    pure { params := ps, explicit := m.explicit, access := m.access, copy := isCopyParams ps, move := isMoveParams ps,
           defaulted := m.defaulted, deleted := m.deleted || del, deleteText := m.deleteText, declared := true,
           fn := f, inlined := if m.defaulted then ps.isEmpty || (if isMoveParams ps then trivialMove else trivialCopy) else m.deleted
           user := !m.defaulted && !m.deleted, constexpr := m.constexpr }
  -- [class.default.ctor]/1, [class.copy.ctor]/6, /7: the implicitly declared ones; /6: the copy constructor defined as
  -- deleted if the class declares a move constructor or move assignment operator (S91)
  let implicitDefault : List CtorInfo := if userCtors then [] else [{ params := [], defaulted := true, deleted := implicitDefaultDeleted }]
  let implicitCopy : List CtorInfo ← if userCopy.isSome then pure [] else do
    pure [{ params := [.ref copyConst cty false], copy := true, defaulted := true, inlined := trivialCopy,
            deleted := declaresMove || (← copyDeleted copyConst),
            deleteText := if declaresMove then some implicitCopyCtorDeleted else none }]
  -- S91, /8, /9: the move constructor `X(X&&)`, implicitly declared as defaulted if the class declares no copy or move
  -- constructor, copy or move assignment operator or destructor; deleted by /10 (`moveCtorDeleted`), trivial by /12
  let implicitMove : List CtorInfo :=
    if !implicitMoveDeclared userCopy.isSome userMove.isSome userCopyAssign userMoveAssign !dtorDefs.isEmpty then []
    else [{ params := [.ref false cty true], move := true, defaulted := true, inlined := trivialMove, deleted := moveCtorDeleted }]
  -- [basic.link]/8: the implicitly declared ones are functions of the table too, after those the
  -- class declares: the default, copy and move constructors (S91: the move constructor after the copy constructor,
  -- MODEL.md 3), the copy and move assignment operators and the destructor
  let declareAll {α : Type} (env : Env) (xs : List α) (key : α → Lookup.Fun) (set : α → Lookup.FunId → α) : Env × List α :=
    xs.foldl (fun (acc : Env × List α) x => let (e, f) := acc.1.declareFun (key x); (e, acc.2 ++ [set x f])) (env, [])
  let (env, implicitDefault) := declareAll env implicitDefault (fun c => .ctor d.id c.params) fun c f => { c with fn := f }
  let (env, implicitCopy) := declareAll env implicitCopy (fun c => .ctor d.id c.params) fun c f => { c with fn := f }
  let (env, implicitMove) := declareAll env implicitMove (fun c => .ctor d.id c.params) fun c f => { c with fn := f }
  let akey (a : AssignInfo) : Lookup.Fun := .method d.id "operator=" [a.param] false none false
  let (env, implicitCopyA) := declareAll env implicitCopyA akey fun a f => { a with fn := f }
  let (env, implicitMoveA) := declareAll env implicitMoveA akey fun a f => { a with fn := f }
  let (env, dtorFn) := match (withFn.find? (·.1.dtor)) with
    | some (_, f) => (env, f)
    | none => env.declareFun (.dtor d.id)
  let assigns := userAssigns ++ implicitCopyA ++ implicitMoveA
  -- [namespace.udecl]/1, /8, /11, /14: the assignment operators its using-declarators name, not its own
  let usingAssigns ← checkAssignUsings env d.id (namedAssigns env d.id assigns d.assignUsings)
  let ctors := userInfos ++ implicitDefault ++ implicitCopy ++ implicitMove
  let defaultCtor? := ctors.find? (·.params.isEmpty)
  let defaultDeleted := match defaultCtor? with
    | some c => c.deleted
    | none => true
  let userDefault := (defaultCtor?.map (·.user)).getD false
  -- [I] POD for the purpose of layout (Itanium C++ ABI), as on arm64 Darwin: no base class, no
  -- user-provided constructor, copy assignment operator or destructor, no default member
  -- initializer, no member of reference type or of a class type that is not POD for layout, and
  -- non-static data members of one access. A class that is not POD lends its tail padding to the
  -- members of a class derived from it (`classLayout`)
  -- a dynamic class is not POD (Itanium C++ ABI 1.1)
  let pod := !poly && d.bases.isEmpty && !userInfos.any (·.user) && !userAssigns.any (fun a => a.copy && a.user) && !userDtor &&
    !ms.any (·.hasInit) && sameAccess && ms.all fun m => !isRef m.ty && ((elemCls m.ty).map (·.layout.pod)).getD true
  let layoutWith (ca : Nat) : ClassLayout :=
    if d.isUnion then { unionLayout env.target env.layouts d.id fields standard ca with pod := pod }
    else classLayout env.target env.layouts d.id fields standard (d.bases.map (·.1)) pod poly d.virtualBases ca
  -- S77: [dcl.align]/5: not less strict than the alignment the class would have without its alignment-specifiers
  if let some ca := calign then
    if ca < (layoutWith 0).align then
      return ← err env s!"the alignment-specifiers of '{d.name}' specify the alignment {ca}, less strict than the alignment {(layoutWith 0).align} it would have without them ([dcl.align]/5)"
  let layout := layoutWith (calign.getD 0)
  -- [basic.type.qualifier]/1: the members of a const-qualified type, or of an array type of const elements, are
  -- const objects in every object of the class (`ClassLayout.constMembers`, [dcl.type.cv]/4)
  let layout := { layout with constMembers := (ms.zipIdx.filter fun (m, _) => m.const && !m.base && !isRef m.ty).map (·.2) }
  let info : ClassInfo :=
    { id := d.id, name := d.name, members := ms, methods := methods, ctors := ctors, statics := staticInfos
      outer := d.outer, nsScope := env.classNs 1000 d.id, linkName := d.linkName.map (·.1), linkRoot := env.linkRoot d
      alignSpec := calign
      userCtors := userCtors, userDefault := userDefault, trivialCopy := trivialCopy
      userDtor := userDtor, trivialDtor := trivialDtor, dtorDeleted := dtorDeleted,
      dtorDeleteText := (dtorDefs.find? (·.deleted)).bind (·.deleteText), dtorDeclared := !dtorDefs.isEmpty, dtorAccess := dtorAccess, dtor := dtorFn
      dtorConstexpr := dtorDefs.any (·.constexpr)
      layout := layout, bases := d.bases, ownFields := !fields.isEmpty
      owners := if layout.dynamic then Layouts.owners { env.layouts with classes := env.layouts.classes ++ [layout] } 1000 d.id else []
      vowners := if layout.dynamic then Layouts.ownersVirtual { env.layouts with classes := env.layouts.classes ++ [layout] } d.id else []
      virtualBases := d.virtualBases, vinit := vinit
      dtorVirtual := dtorVirtual, dtorPure := dtorPure
      vdealloc := if dtorVirtual then env.usualDeallocWith env.point "operator delete" (alignArg layout.align) true else {}
      -- [class.virtual]/2: the final overrider in the class of each virtual function of a base class
      -- is the class's own function that overrides it, if one does, else its final overrider in the
      -- base class; each virtual function the class declares is its own final overrider
      virtuals :=
        let own : List Virtual := (ownVirtuals dtorFn).map fun v => if v.name == "~" then { v with deleted := dtorDeleted } else v
        -- for the entries whose final overrider is the class's own: how far up the virtual function's
        -- class is, and the conversion of a covariant result ([class.virtual]/9)
        let retClass : Ty → Option ClassId
          | .ptr _ (.classT c) | .ref _ (.classT c) _ => some c
          | _ => none
        (overriderTable baseVirtuals own (fun v => own.find? (·.overrides v)) below).map fun v =>
          if v.overCls != d.id then v
          else { v with this := []
                        retConv := match retClass v.overRet, retClass v.ret with
                          | some x, some y => if x == y then none else (env.path? x y).map (x, ·)
                          | _, _ => none }
      aggregate := aggregate
      defaultBlocked := defaultBlocked
      defaultBlockedV := defaultBlockedV
      dtorBlocked := subDtorUnusable
      dtorDestroysUnusable := destroyedUnusable
      outDefaultDeleted := implicitDefaultDeleted
      outDtorDeleted := subDtorUnusable || env.unionDtorDeleted d.isUnion ms
      outCopyDeleted := (rvMember || !membersCopyOk, rvMember || outCopyN)
      outMoveDeleted := moveCtorDeleted
      outMoveAssignDeleted := moveDel
      trivialMove := trivialMove
      copyConst := copyConst
      assignConst := constForm
      outAssignDeleted := (outAssignC, outAssignN)
      defaultDeleted := defaultDeleted
      -- [dcl.init.general]/7: default-initialization calls a user-provided constructor, or
      -- each member has a default member initializer or a const-default-constructible type;
      -- for a union with members, exactly one has a default member initializer
      constDefault := userDefault ||
        (if d.isUnion then ms.isEmpty || (ms.filter (·.hasInit)).length == 1
         else ms.all fun m => m.hasInit || env.constDefault m.ty)
      isUnion := d.isUnion
      -- [class.default.ctor]/3: not user-provided nor deleted, no virtual functions, no default member
      -- initializer, and the members' trivial: unless the class is a union, its non-variant members' (S60: "either `X` is
      -- a union or"; an anonymous union member counted for its members' default member initializers, which are the class's
      -- non-static data members', [class.mem.general]/3)
      trivialDefault := !userDefault && !defaultDeleted && !poly && vinit.isEmpty && (defaultCtor?.map (·.inlined)).getD false &&
        ms.all fun m => !m.hasInit && ((d.isUnion && !m.anon) || match scalarOf m.ty with
          | .classT id => ((env.cls? id).map (·.trivialDefault)).getD false
          | _ => true)
      assigns := assigns
      usingAssigns := usingAssigns
      -- [dcl.init.aggr]/6: for a union, only the member with a default member initializer or the first
      emptyListOk := if aggregate then
          (if d.isUnion then (match ms.find? (·.hasInit), ms.head? with
            | some _, _ => true
            | none, some m => env.emptyListOk m.ty
            | none, none => true)
           else ms.all (fun m => m.hasInit || env.emptyListOk m.ty))
        else !defaultDeleted }
  -- [namespace.udecl]/10 in the class scope, where each declaration is reachable from the other: a
  -- declaration a member using-declarator names potentially conflicts neither with a member of the
  -- class of its name ([basic.scope.scope]/4, /6: they correspond and denote different entities), in
  -- either order, nor with one another member using-declarator of the class names, unless both are
  -- functions (`Denot.conflicts`: a member function it names conflicts with no member function, /11
  -- leaving out those that correspond to one of the class's; the parser compares types by their kinds)
  for (u, k) in d.usings.zipIdx do
    let uenv := { env with line := u.line }
    let own := (Lookup.answer env.log (.member d.id u.name)).filterMap fun (i, e) => match e with
      | .member .. => some i.val
      | _ => none
    let named := u.named.filterMap env.denot
    if named.any fun a => own.any fun j => (env.denot j).any a.conflicts then
      return ← err uenv (Lookup.usingNamesConflictMessage u.name)
    let rest := (d.usings.zipIdx.filter fun (v, k') => k' != k && v.name == u.name).flatMap (·.1.named)
    if named.any fun a => (rest.filter (!u.named.contains ·)).any fun j => (env.denot j).any fun b => a.conflicts b && !(a.isFn && b.isFn) then
      return ← err uenv (Lookup.usingPairConflictMessage u.name)
  -- complete at its closing brace ([class.mem.general]/11); its members have had their entities
  -- from their points of declaration, and those are what the complete class says of them
  let env := { env with classes := info :: env.classes }.past d.done
  -- [expr.const.core]/2, [class.dtor]/9, /13: whether destroying an object of the class invokes a non-constexpr
  -- function (`Consts.userDtors`, S48)
  let env := if env.dtorInvokesUser info then { env with consts := { env.consts with userDtors := info.id :: env.consts.userDtors } }
    -- or a user-provided constexpr destructor (`Consts.cxDtors`, S51)
    else match env.dtorConstexprFns info with
      | [] => env
      | fs => { env with consts := { env.consts with cxDtors := (info.id, fs) :: env.consts.cxDtors } }
  -- [expr.dynamic.cast]/9: the table of a polymorphic class, for the constant evaluation of `dynamic_cast` (`Consts.dyn`,
  -- `Env.dynClassOf`); the implementation's `type_info::operator==` ([type.info]) and `std::bad_cast` ([expr.const.core]/2)
  -- (S50)
  let env := if info.virtuals.isEmpty then env else { env with consts := { env.consts with dyn := env.dynClassOf info :: env.consts.dyn } }
  let env := if env.stdImplClass "type_info" != some info.id then env else
    { env with consts := { env.consts with typeInfoEq := (info.methods.find? (·.name == "operator==")).map (·.fn),
                                           typeInfoCls := some info.id } }
  let env := if env.stdImplClass "bad_cast" != some info.id then env else { env with consts := { env.consts with badCast := true } }
  let env := if env.stdImplClass "bad_array_new_length" != some info.id then env else
    { env with consts := { env.consts with badArrayNewLength := true } }
  if !env.boundAre (classEntities info d fun u => ((env.cls? u).map (·.members)).getD []) then
    return ← err env "internal: a member's entity differs from what the complete class says of it"
  -- the records of its member functions, bound at their points of declaration, are what the complete
  -- class says of them
  if !env.recordsAre methods then
    return ← err env "internal: a member function's record differs from what the complete class says of it"
  -- [namespace.udecl]/2, /13: the constructors it inherits
  let env ← inheritCtors env d info ctors
  -- S68: whether it is an implicit-lifetime class ([class.prop]/8), its constructors inherited or not, for the machine's
  -- implicit object creation (`ClassLayout.implicitLifetime`); S81: and whether it is an aggregate (`ClassLayout.aggregate`)
  let env := { env with classes := env.classes.map fun ci =>
    if ci.id == info.id then { ci with layout := { ci.layout with implicitLifetime := ci.implicitLifetime, aggregate := ci.aggregate } } else ci }
  -- a copy constructor that is not trivial and not deleted, implicitly declared or defaulted,
  -- copies member by member ([class.copy.ctor]/15): each such function has a definition of its own
  let copyDef := copyCtorDef senv info abstract d.line
  let env ← (ctors.filter fun c => !c.user && !c.inlined && !c.deleted).foldlM copyDef env
  -- a copy or move assignment operator that is not trivial and not deleted, implicitly
  -- declared or defaulted, assigns member by member in declaration order, each subobject as its
  -- type does: by the member's selected operator for a class, element by element for an
  -- array, by the built-in operator for a scalar; it returns `*this` ([class.copy.assign]/12, /13)
  let synth := assignDef env.access info d.line
  (assigns.filter fun a => !a.user && !a.deleted && !a.inlined).foldlM synth env

/-- A static data member as names denote it: the variable it is ([class.static.general]/1). -/
def staticEntity (si : StaticInfo) (cls : ClassId) : VarInfo :=
  { var := some si.id, const := si.const, ty := si.ty, global := true, access := si.access, owner := some cls }

/-- The events of the member using-declarator `u` of class `c`, one `memberUsing` event for each declaration
it names ([namespace.udecl]/1), and the point advanced past those of the using-declarators `us`: analysis
has reached their loci ([basic.scope.pdecl]/4), so a search from there finds them
([class.member.lookup]/3). -/
def Env.usingEvents (env : Env) (c : ClassId) (u : MemberUsing) : List Nat :=
  env.log.filterMap fun (i, e) => match e with
    | .memberUsing c' _ n _ t => if c' == c && n == u.name && u.named.contains t.val then some i.val else none
    | _ => none
def Env.pastUsings (env : Env) (c : ClassId) (us : List MemberUsing) : Env :=
  us.foldl (fun env u => (env.usingEvents c u).foldl Env.past env) env

/-- The static_assert-declarations of the member-specification of `d` at `place` (`ClassDef.asserts`), checked
in the class scope as declared so far, with the access of a member ([class.access.general]/2). -/
def Env.classAsserts (env : Env) (d : ClassDef) (place : Nat × Nat) : Except Err Unit :=
  (d.asserts.filter (·.1 == place)).forM fun (_, a) => { env with access := d.id :: env.access }.staticAssert a

/-- S79: the member class declarations `class-key attribute-specifier-seq identifier ;` of class `d` at `place` (`ClassDef.fwds`):
their alignment-specifiers, evaluated where they are, against the member class's definition if it is complete, else recorded for it
([dcl.align]/6, `Env.alignFwd`, as S77's of namespace and block scope). -/
def Env.classFwds (env : Env) (d : ClassDef) (place : Nat × Nat) : Except Err Env :=
  (d.fwds.filter (·.1 == place)).foldlM (fun env (_, c, l, al) => do
    let env' ← { env with line := l, access := d.id :: env.access }.alignFwd c al
    pure { env with fwdAligns := env'.fwdAligns }) env

/-- The members of class `d` in declaration order, with the nested classes and enumerations it
defines among them ([class.mem.general]): a non-static data member has a complete type (/20); a
static data member's initializer is elaborated where it is ([class.static.data]); a nested class
is complete at its closing brace (/11), its members having the access of members of this class
([class.access.nest]/1); the enumerators of a member enumeration are members (/5). `scope` is the
members are bound as they are declared, so that the initializers of static data members and of
enumerators, which are not complete-class contexts, and the widths of bit-fields, find those before
them ([class.member.lookup]/3). Returns the enumerators and the static data members. -/
def elabItems (fuel : Nat) (env : Env) (d : ClassDef)
    (pend : List MethodDef) (fns : List (MethodDef × Lookup.FunId)) (place : Nat × Nat)
    (others : List (String × VarInfo × Access)) (acc : List StaticInfo) (fields : List Field) :
    List (MemberDecl ⊕ NestedDef) →
      Except Err (Env × List (String × VarInfo × Access) × List StaticInfo × List Field × List (MethodDef × Lookup.FunId))
  | [] => do
    let (env, fns) := env.declareMethods d pend fns
    let env := env.pastUsings d.id d.usings
    -- the static_assert-declarations after the last member ([class.mem.general]/1)
    env.classAsserts d place
    let env ← env.classFwds d place
    pure (env, others.reverse, acc.reverse, fields.reverse, fns)
  | item :: rest => do
  -- the member functions declared before the item, after `place`'s data members and nested
  -- definitions (`MethodDef.place`), at their points of declaration ([basic.scope.pdecl]/1), and the
  -- member using-declarators before it at their loci (/4)
  let (now, pend) := pend.span fun m => m.place.1 ≤ place.1 && m.place.2 ≤ place.2
  let (env, fns) := env.declareMethods d now fns
  let env := env.pastUsings d.id (d.usings.filter fun u => u.place.1 ≤ place.1 && u.place.2 ≤ place.2)
  -- the static_assert-declarations before the item, where the class is incomplete and only the members
  -- declared before them are bound ([class.mem.general]/8: not a complete-class context)
  env.classAsserts d place
  -- S79: the member class declarations with alignment-specifiers before the item
  let env ← env.classFwds d place
  let place := match item with
    | .inl _ => (place.1 + 1, place.2)
    | .inr _ => (place.1, place.2 + 1)
  match fuel with
  | 0 => err env "class too long"
  | fuel + 1 =>
  match item with
  | .inr (.cls nd) => do
    let nenv ← elabClass fuel { env with access := d.id :: env.access, linkedBy := env.linkRoot d } nd
    elabItems fuel (env.afterNested nenv) d pend fns place others acc fields rest
  | .inr (.enm ed a) => do
    let eenv ← elabEnum { env with access := d.id :: env.access } ed
    -- the class it is a member of, for an unnamed one's name (`Env.unnamedIndex`)
    let eenv := { eenv with enums := eenv.enums.map fun i => if i.id == ed.id then { i with outer := some d.id } else i }
    let new : List (String × VarInfo) := if ed.isScoped then [] else
      (((eenv.enums.find? (·.id == ed.id)).map (·.enumerators)).getD []).map fun (n, v) =>
        (n, { const := true, ty := .enumT ed.id, global := false, enumerator := some v })
    -- [class.mem.general]/8: a member is not declared twice
    match new.find? fun (n, _) => d.members.any (·.name == n) || d.methods.any (·.name == n) || others.any (·.1 == n) with
    | some (n, _) => err env s!"duplicate member '{n}'"
    | none =>
      let eenv := (new.zip ed.outerIds).foldl (fun env ((_, v), i) => env.bind (some i) { v with access := a, owner := some d.id }) eenv
      elabItems fuel ((env.after eenv).withConstsOf eenv) d pend fns place
        ((new.map fun (n, v) => (n, v, a)).reverse ++ others) acc fields rest
  | .inl m =>
    if !m.static then do
      let env := { env with line := m.line }
      checkTy env m.ty
      -- [class.mem.general]/20: a non-static data member does not have an incomplete type
      match m.ty with
      | .ref .. => pure ()
      | t =>
        if !env.complete t then return ← err env s!"the member '{m.name}' has an incomplete type"
        -- nor an abstract class type, nor an array of one
        if env.abstract t then return ← err env s!"the member '{m.name}' has an abstract class type"
      -- its entity from its point of declaration on ([basic.scope.pdecl]/1), with its place among
      -- the subobjects of the class: after the base class subobjects, the first
      -- ([class.derived.general]/2), and the members declared before it that are subobjects, which
      -- are the named fields so far (an unnamed bit-field is none, [class.bit]/2); analysis reaches
      -- the point past its event, so a search from there finds it ([class.member.lookup]/3)
      let k := d.bases.length + (fields.filter (·.named)).length
      let declared (env : Env) (w : Option Nat) : Env :=
        match m.id with
        | some i => (env.bind (some i) (dataEntity d.id m k w)).past i
        | none => env
      match m.width with
      | none =>
        -- [class.union.anon]/1: the names of the members of an anonymous union member are bound in
        -- the class scope, at the anonymous union member's declaration; the union is complete at
        -- its closing brace ([class.mem.general]/11)
        -- S77: the alignment its alignment-specifiers require ([dcl.align]/2 to /5), in its field (`Field.align`)
        let fa ← (if m.aligns.isEmpty then pure none else do
          if (match m.ty with | .ref .. => true | _ => false) then
            return ← err env "an alignment-specifier applied to a data member of reference type is not in the reference yet"
          let fa ← { env with access := d.id :: env.access }.alignOfSpecs m.aligns
          env.alignNotWeaker s!"the member '{m.name}'" m.ty fa
          pure fa : Except Err (Option Nat))
        let env := if !m.anon then declared env none else match m.ty with
          | .classT u =>
            let ums := ((env.cls? u).map (·.members)).getD []
            (m.anonIds.zip ums.zipIdx).foldl (fun env (i, (um, j)) =>
              (env.bind (some i) (anonEntity d.id m k u um j)).past i) env
          | _ => env
        elabItems fuel env d pend fns place others acc ({ ty := m.ty, align := fa.getD 0 } :: fields) rest
      | some we => do
        -- [class.bit]/1: of integral or enumeration type, its width an integral constant
        -- expression, evaluated in the class scope as declared so far
        let underlying : Option Basic := match m.ty with
          | .basic b => if b.isInteger then some b else none
          | .enumT id => (env.enum? id).map (·.underlying)
          | _ => none
        let some ub := underlying | return ← err env s!"the bit-field '{m.name}' has a type that is not integral or an enumeration"
        let wenv := { env with access := d.id :: env.access }
        let r := rvalue (← elabExpr 100000 wenv we)
        let w ← match intValue wenv r with
          | none => do env.constStop r.e; err env "the width of a bit-field must be an integral constant expression"
          | some (ev, _) => match env.constInt ev with   -- S52: and calls of constexpr functions
            | none => do env.constStop ev; err env "the width of a bit-field must be an integral constant expression"
            | some v => pure v
        if w < 0 then return ← err env "the width of a bit-field is negative"
        -- /2: only an unnamed bit-field may have width zero, and it is not cv-qualified
        if w == 0 && m.name != "" then return ← err env s!"the bit-field '{m.name}' has width zero"
        if m.name == "" && m.const then return ← err env "an unnamed bit-field with a const-qualified type"
        -- S82: a bit-field wider than its type is well-formed, its extra bits padding bits ([class.bit]/1); the layout of one whose
        -- T' (Itanium C++ ABI 2.4 II) would be a 128-bit integer type differs between the implementations (Clang on x86-64 Linux
        -- `long`, Clang on arm64 Darwin and GCC `__int128`), a policy limit (`wideLimit`, DESIGN.md component 1)
        if w.toNat ≥ wideLimit then
          return ← err env s!"a bit-field of width {wideLimit} or more, whose layout the implementations give differently (a 128-bit integer type as the ABI's T'), is not in the reference yet"
        elabItems fuel (declared env (some w.toNat)) d pend fns place others acc ({ ty := m.ty, width := some w.toNat, named := m.name != "" } :: fields) rest
    else do
      -- /3: a declaration that is not inline is not a definition and may have an incomplete type;
      -- /4: a const one of integral or enumeration type may have an initializer whose clauses are
      -- constant expressions; an inline one is a definition and may have one. Initializers are
      -- elaborated here, in the class scope as declared so far, with the class incomplete.
      let senv := { env with line := m.line, access := d.id :: env.access, incomplete := none }
      checkTy senv m.ty
      if m.ty == .basic .void then return ← err senv s!"'{m.name}' has type void"
      let integral := match m.ty with
        | .basic b => b.isInteger
        | .enumT _ => true
        | _ => false
      let vd : VarDecl := { name := m.name, const := m.const, ty := m.ty, init := m.init, direct := m.direct, id := m.id,
                            constexpr := m.constexpr, aligns := m.aligns }
      -- S77: the alignment its declaration in the class specifies ([dcl.align]/4, /5), for /6 at its definition
      let sal ← senv.alignOfSpecs m.aligns
      if m.inline || m.init.isSome then
        if !m.inline && !(m.const && integral) then
          return ← err senv s!"the static data member '{m.name}' is initialized in its class but is neither inline nor a const integral"
        -- [basic.link]/5, /8: a static data member is the variable of its class and name
        let (senv', id, ty, zero, inits) ← elabVar senv vd true (.member d.id m.name)
        if !m.inline && !(senv'.consts.vals.any (·.1 == .var id)) then
          for (_, e) in inits do senv.constStop e
          return ← err senv s!"the initializer of '{m.name}' is not a constant expression"   -- /4
        let _ := zero   -- a variable with static storage duration is zero-initialized anyway
        let g : TGlobal := { id := .var id, ty := ty, line := m.line, inits := inits }
        let gs := [g]
        let si : StaticInfo := { name := m.name, ty := ty, const := m.const || arrayConst ty, access := m.access, id := id,
                                 inline := m.inline, hasInit := !m.inline, constexpr := m.constexpr,
                                 aligned := sal.isSome, align := sal }
        let env := { (env.after senv').withConstsOf senv' with staticGlobals := gs ++ env.staticGlobals }
        elabItems fuel (env.bind m.id (staticEntity si d.id)) d pend fns place others (si :: acc) fields rest
      else
        -- a declaration only: the variable of its key, which its definition declares again
        -- ([class.static.data]/3, [basic.link]/8)
        let (env, id) := env.declareVar (.member d.id m.name)
        let env := { env with consts := { env.consts with types := (.var id, m.ty) :: env.consts.types } }
        if (match m.ty with | .ref .. => true | _ => false) && !m.aligns.isEmpty then
          return ← err senv "an alignment-specifier applied to a variable of reference type is not in the reference yet"
        senv.alignNotWeaker s!"'{m.name}'" m.ty sal
        let si : StaticInfo := { name := m.name, ty := m.ty, const := m.const || arrayConst m.ty, access := m.access, id := id,
                                 aligned := sal.isSome, align := sal }
        elabItems fuel (env.bind m.id (staticEntity si d.id)) d pend fns place others (si :: acc) fields rest

end

/-- The default member initializers of class `d` and of the classes nested in it, in declaration
order with a nested class's at its place among the members: complete-class contexts of every
class enclosing them ([class.mem.general]/10), elaborated once the outermost is complete, in the
class scope with those of the enclosing classes, with `this` pointing to the object being
initialized ([expr.prim.this]/5). A default member initializer used before it is elaborated is
ill-formed (`dmiInits`, policy for CWG 2335). `env` is the environment outside the outermost class. -/
def elabDmis (fuel : Nat) (env : Env) (d : ClassDef) : Except Err Env :=
  match fuel with
  | 0 => err env "classes nested too deeply"
  | fuel + 1 => do
  let rec go (env : Env) (k : Nat) : List (MemberDecl ⊕ NestedDef) → Except Err Env
    | [] => pure env
    | .inr (.cls nd) :: rest => do go (← elabDmis fuel env nd) k rest
    | .inr (.enm ..) :: rest => go env k rest
    | .inl m :: rest =>
      if m.static || (m.name == "" && !m.anon) then go env k rest else
      match m.init with
      | none => go env (k + 1) rest
      | some i => do
        let some ci := env.cls? d.id | err env "internal: the class"
        let cenv := env.inClass d.id
        let denv := { env with point := m.initPoint, this? := some (d.id, false),
                               access := cenv.access, level := env.level + 1, line := m.line,
                               unevaluated := false, incomplete := none }
        let inits ← match m.ty with
          | .ref c t rv => do
            let e ← (match i with
              | .expr e => pure e
              | .list [.expr e] => pure e
              | _ => err denv "a reference is initialized from one expression" : Except Err Expr)
            -- [class.base.init]/13: binding to a temporary, or to a subobject of one, is
            -- ill-formed where the initializer is used
            let r ← elabExpr 100000 denv e
            match ← bindRef denv c t rv r .variable with
            | (p, none) =>
              -- through a cast's lvalue that designates a temporary too (S43, `boundTemp`); since S90 an xvalue need not
              -- designate one (a cast to an rvalue reference, a call returning one), before every xvalue did
              if boundTemp r.e then pure none else pure (some [([], p)])
            | (_, some _) => pure none
          | t => do
            let (zero, inits) ← initFor denv t i m.direct
            -- [class.base.init]/13 for a reference member of the member, or of a subobject of it, that its
            -- initialization binds to a temporary expression (S44, `initsBindTemp`; MODEL.md 14 [I])
            if initsBindTemp denv t inits then pure none
            else pure (some (if zero then ([], TExpr.zero t) :: inits else inits))
        let ci' := { ci with members := ci.members.zipIdx.map fun (mi, j) =>
          if j == k then { mi with dmi := some (inits.getD []), dmiTemp := inits.isNone } else mi }
        go { env with classes := env.classes.map fun c => if c.id == d.id then ci' else c } (k + 1) rest
  -- the base class subobjects are the first members
  let env ← go env d.bases.length (classItems d.members d.nested 0)
  -- the plans of the constructors it inherits, which initialize its members as its defaulted default
  -- constructor would, by their default member initializers ([class.inhctor.init]/1)
  match env.cls? d.id with
  | some ci =>
    if d.inherits.isEmpty then pure env
    else let own := ci.ctors.filter (·.inh.isNone); inheritCtors env d { ci with ctors := own } own
  | none => pure env

/-- The value of a case label: a converted constant expression of the adjusted type of
the switch condition ([stmt.switch]/2), so it must fit that type. -/
def caseValue (env : Env) (p : Basic) (e : Expr) : Except Err Int := do
  let r ← elabExpr 100000 env e
  -- for a condition of scoped enumeration type the constant has that type, unconverted
  let (ev, _) ← (match env.switchEnum with
    | some id => if (rvalue r).ty == .enumT id then pure ((rvalue r).e, p)
                 else err env "the case value does not have the type of the switch condition"
    | none => asInt env r : Except Err (TExpr × Basic))
  -- S52: a call of a constexpr function evaluated by the machine's constant mode (`Env.constInt`)
  match env.constInt ev with
  | none => do env.constStop ev; err env "a case label must be a constant expression"
  | some v =>
    if p.represents env.target v then pure v
    else err env "the case value does not fit the type of the switch condition"

/-- [dcl.init.general]/8: the value-initialization of the subobject at `path` of type `ty`, not a base class subobject, that a
mem-initializer with an empty expression-list performs ([class.base.init]/7): for a class, zero-initialization first unless the
constructor selected to default-initialize it is user-provided (`dmiInits` then gives that constructor's call, the
initialization as a whole), then its default-initialization; for an array, each element value-initialized ("the semantic
constraints of value-initializing a hypothetical element shall be met"), each followed by the step that records it known to be
initialized ([except.ctor]/3); otherwise zero-initialization. An array none of whose elements needs more than its zeros is zeroed
in one step, as before S83, which zeroed every array so and initialized no element of class type by its constructor or default
member initializers (a bug since the first commit). -/
def Env.valueInitSub (env : Env) : Nat → Ty → List Nat → Except Err Inits
  | 0, _, _ => err env "initializer nested too deeply"
  | fuel + 1, ty, path =>
    match ty with
    | .classT id =>
      match env.cls? id with
      | none => err env "the class is incomplete here"
      | some ci =>
        if ci.defaultDeleted then err env (withReason "the default constructor of the class is deleted" (env.defaultText (.classT ci.id)))
        else do
          let inits ← dmiInits env 1000 ty path false false
          match wholeInit path inits with
          | some _ => pure inits
          | none => pure (markZero path ty (env.zeroOutside 1000 ty path (uninitPaths 1000 inits) ++ inits))
    | .array _ et n => do
      let each ← (List.range n).mapM fun i => do
        pure ((← env.valueInitSub fuel et (path ++ [i])) ++ env.doneAt (path ++ [i]) et)
      if each.all (fun is => match is with
          | [(_, .zero _)] | [(_, .padding .zero), (_, .zero _)] => true
          | _ => false) then pure (markZero path ty [(path, .zero ty)])
      else pure each.flatten
    | _ => pure [(path, .zero ty)]

/-- The subobject at `path` of the object, of type `ty`, direct-initialized by a mem-initializer
([class.base.init]/7) with an expression-list (`paren`) or a braced-init-list: a member `[k]`, or the
member `j` of the anonymous union member `k`, `[k, j]`, whose lifetime that initialization begins
([basic.life]/2). The object is not zeroed first, so a value-initialization writes its zeros. -/
def memberInit (env : Env) (path : List Nat) (ty : Ty) (args : List Init) (paren : Bool) (sub : Bool := false) : Except Err Inits :=
  let zeroed (inits : Inits) : Inits :=
    match wholeInit path inits with
    | some _ => inits
    -- S65: but of the subobjects a user-provided constructor initializes (`Env.zeroOutside`)
    | none => env.zeroOutside 1000 ty path (uninitPaths 1000 inits) ++ inits
  -- [class.base.init]/8 for a reference member of the subobject, or of a subobject of it, that its initialization
  -- binds to a temporary expression (S44, `initsBindTemp`; MODEL.md 14 [I])
  let own (is : Inits) : Except Err Inits :=
    let rel := is.filterMap fun (q, e) => if q.take path.length == path then some (q.drop path.length, e) else none
    if initsBindTemp env ty rel then err env "a mem-initializer binds a reference member to a temporary" else pure is
  match ty with
  | .ref c t rv =>
    match args with
    | [.expr e] | [.list [.expr e]] => do
      let (p, _) ← bindRef env c t rv (← elabExpr 100000 env e) .memInit
      pure [(path, p)]
    | _ => err env "a reference is initialized from one expression"
  | .classT id =>
    match env.cls? id with
    | none => err env "the class is incomplete here"
    | some ci =>
      -- a base class subobject (`sub`) of a class with a virtual base class is initialized as one
      let asSub (is : Inits) : Inits := if sub then asBaseInits ci path is else is
      if !paren then do pure (asSub (zeroed (← own (← initBraced 1000000 env ty path args true))))
      else match args with
        | [] =>
          -- [dcl.init.general]/9: value-initialization
          if ci.defaultDeleted then err env (withReason "the default constructor of the class is deleted" (env.defaultText (.classT ci.id)))
          -- S83: its zero-initialization marked (`markZero`)
          else do pure (asSub (markZero path ty (zeroed (← dmiInits env 1000 ty path false sub))))
        | _ => do
          let (zero, inits) ← parenInit env ty (.list args)
          pure (asSub ((if zero then [(path, .zero ty)] else []) ++ (← own (inits.map fun (q, e) => (path ++ q, e)))))
  | .array .. =>
    if !paren then do
      let is ← own (← initBraced 1000000 env ty path args true)
      -- S65: but of the subobjects a user-provided constructor initializes (`Env.zeroOutside`)
      pure (env.zeroOutside 1000 ty path (uninitPaths 1000 is) ++ is)
    -- [dcl.init.general]/8: each element value-initialized (S83; before, zeroed only)
    else if args.isEmpty then env.valueInitSub 1000 ty path
    else err env "a parenthesized aggregate initialization is not in the reference yet"
  | _ =>
    if !paren then do
      match ← initBraced 1000000 env ty path args true with
      | [] => pure [(path, zeroValue env ty)]
      | inits => pure inits
    else match args with
      | [] => pure [(path, zeroValue env ty)]
      | [.expr e] => do pure [(path, ← convertDirect env ty (← elabExpr 100000 env e))]
      | _ => err env "a scalar is initialized from one expression"

/-- [class.base.init]/10: whether the members `a` and `b` a ctor-initializer of a class designates
(`(k, none)` the member `k`, `(k, some j)` the member `j` of the anonymous union member `k`) are two
different non-static data members of one union: of the class itself if it is a union (`isUnion`),
or of one of its anonymous union members. -/
def oneUnion (isUnion : Bool) (a b : Nat × Option Nat) : Bool :=
  a != b && (isUnion || (a.1 == b.1 && a.2.isSome))

/-- S60, [except.ctor]/3 and its note: the variant members of the class of `ci` that a non-delegating constructor's
initialization knows to be initialized, by their paths and types, given the members its mem-initializers designate
(`designated`, as `oneUnion` takes them): in a union, the member designated, else the one with a default member initializer;
for each anonymous union member `k` of a class that is not a union, its member `j` designated (`(k, some j)`), else the one
with a default member initializer; through an anonymous union member, recursively, the member with a default member
initializer ([class.base.init]/9; at most one variant member of a union has one, [class.union.anon]/4). Never an anonymous
union member itself. -/
def Env.knownVariants (env : Env) (ci : ClassInfo) (designated : List (Nat × Option Nat)) : List (List Nat × Ty) :=
  let rec dmi (fuel : Nat) (u : ClassInfo) (path : List Nat) : List (List Nat × Ty) :=
    match fuel with
    | 0 => []
    | fuel + 1 => u.members.zipIdx.flatMap fun (m, j) =>
      if m.hasInit then [(path ++ [j], m.ty)]
      else if m.anon then match m.ty with
        | .classT a => ((env.cls? a).map (dmi fuel · (path ++ [j]))).getD []
        | _ => []
      else []
  let memberTy (k : Nat) (j : Option Nat) : Option Ty := do
    let m ← ci.members[k]?
    match j, m.ty with
    | none, t => some t
    | some j, .classT a => ((env.cls? a).bind (·.members[j]?)).map (·.ty)
    | some _, _ => none
  let one (k : Nat) (j : Option Nat) : List (List Nat × Ty) := match memberTy k j with
    | some t => [(k :: j.toList, t)]
    | none => []
  if ci.isUnion then
    match designated.head? with
    | some (k, j) => one k j
    | none => dmi 100 ci []
  else ci.members.zipIdx.flatMap fun (m, k) =>
    if !m.anon then [] else
    match designated.find? (·.1 == k) with
    | some (_, some j) => one k (some j)
    | _ => match m.ty with
      | .classT a => ((env.cls? a).map (dmi 100 · [k])).getD []
      | _ => []

/-- A constructor's initializations of its object before its body ([class.base.init]): by a
target constructor if it delegates (/6), else member by member in declaration order (/15),
by its mem-initializer, else its default member initializer, else default-initialization
(/9). The initializations of the virtual base class subobjects, which come first and which only the
constructor of the most derived object performs (/7, /15), the others, and whether it delegates. -/
def ctorInitsOf (env : Env) (ci : ClassInfo) (mis : List MemInit) : Except Err (Inits × Inits × Bool) := do
  -- [class.base.init]/2, /6: a mem-initializer-id that names a type names the class itself, for a
  -- delegating constructor, or its direct base class
  let named (mi : MemInit) : Bool := mi.ty == some (.classT ci.id)
  -- /2, /3: a mem-initializer-id that names a type names a direct base class by any
  -- class-or-decltype that denotes it, also one that is an indirect base class as well
  -- ([class.mi]/3, note): the index of its base-specifier, which is that of its subobject
  let baseOf (mi : MemInit) : Option Nat := match mi.ty with
    | some t => ci.bases.findIdx? fun (b, _) => t == .classT b
    | none => none
  -- /2: or a virtual base class, direct or indirect
  let vbaseOf (mi : MemInit) : Option ClassId := match mi.ty with
    | some (.classT v) => if ci.vinit.contains v then some v else none
    | _ => none
  -- the subobject it designates: the direct non-virtual base class subobject `k` (`.inl k`), or the
  -- virtual base class subobject of class `v` (`.inr v`)
  let target (mi : MemInit) : Option (Nat ⊕ ClassId) :=
    match baseOf mi, vbaseOf mi with
    | some k, some v => if ci.virtualBases.contains k then some (.inr v) else some (.inl k)
    | some k, none => some (.inl k)
    | none, some v => some (.inr v)
    | none, none => none
  let isBase (mi : MemInit) : Bool := (target mi).isSome
  -- /2: a mem-initializer-id that is not a type names the entity of the declarations its lookup
  -- found (`MemInit.ref`): a non-static data member of the class itself, its index among the
  -- subobjects, and for a member of an anonymous union member, a variant member of the class
  -- ([class.union.anon]/1, /4; [class.mem.general]/3), its index in that union too
  let fieldOf (mi : MemInit) : Option (Nat × Option Nat) :=
    if mi.ty.isSome then none
    else (env.bound mi.ref).bind fun v => if v.memberOf == some ci.id then v.field else none
  match mis with
  | [mi] =>
    if named mi then
      let env := { env with line := mi.line }
      -- the target constructor, by overload resolution: a direct-initialization
      if mi.paren then return ([], targetInits (← classArgs 1000000 env ci mi.init .direct []), true)
      else return ([], targetInits (← initBraced 1000000 env (.classT ci.id) [] mi.init true), true)
  | _ => pure ()
  -- [class.base.init]/14: a non-delegating constructor potentially invokes the destructor of each
  -- subobject of class type (the base class subobject's for `*this`, [class.protected]/1), the
  -- virtual base class subobjects included; [I] (S60) of a variant member only where the initialization knows it to be
  -- initialized ([except.ctor]/3; `Env.knownVariants`, below), and never of an anonymous union member (MODEL.md 14)
  for m in ci.members do
    if !m.anon && !m.virt && !ci.isUnion then
      let senv : Env := { env with subobject := m.baseCls.map (·, ci.id) }
      senv.dtorCheck m.ty
  for v in ci.vinit do
    ({ env with subobject := some (v, ci.id) } : Env).dtorCheck (.classT v)
  for mi in mis do
    let env := { env with line := mi.line }
    -- /6: a delegating mem-initializer is the only one
    if named mi then return ← err env "a delegating constructor has no other mem-initializer"
    -- /2: it names a direct non-static data member, a direct base class or a virtual base class; /5: once
    match mi.ty with
    | some _ =>
      if !isBase mi then
        return ← err env (if ci.vinit.isEmpty then s!"'{mi.name}' is not a direct base class of the class"
          else s!"'{mi.name}' is not a direct or virtual base class of the class")
      -- /4: a direct non-virtual base class that is also an indirect virtual base class
      if (match baseOf mi, vbaseOf mi with
          | some k, some _ => !ci.virtualBases.contains k
          | _, _ => false) then
        return ← err env s!"'{mi.name}' designates both a direct non-virtual base class and an indirect virtual base class"
      if (mis.filter fun o => target o == target mi).length > 1 then return ← err env "the base class is initialized twice"
    | none =>
      let some f := fieldOf mi | return ← err env s!"'{mi.name}' is not a member of the class"
      if (mis.filter fun o => o.ty.isNone && o.name == mi.name).length > 1 then
        return ← err env s!"the member '{mi.name}' is initialized twice"
      if mis.any (fun o => (fieldOf o).any (oneUnion ci.isUnion f)) then
        return ← err env "more than one member of the union is initialized"
  let designated := mis.filterMap fieldOf
  let known := env.knownVariants ci designated
  for (_, t) in known do env.dtorCheck t
  let parts ← ci.members.zipIdx.mapM fun (m, k) =>
    -- the subobject a mem-initializer designates: the base class subobject, the member `k`, or the
    -- member `j` of the anonymous union member `k`, which /15 initializes at the place of `k`
    let found : Option (MemInit × List Nat) :=
      if m.base then (mis.find? (target · == some (.inl k))).map (·, [k])
      else mis.findSome? fun mi => (fieldOf mi).bind fun (k', j) => if k' == k then some (mi, k :: j.toList) else none
    -- the place of a virtual base class: initialized with the virtual base class subobjects
    if m.virt then pure [] else
    match found with
    | some (mi, path) => do
      -- the base class subobject is initialized by this constructor of the derived class
      let sub := m.baseCls.map (·, ci.id)
      let ty ← match path, m.ty with
        | [_, j], .classT u => match (env.cls? u).bind (·.members[j]?) with
          | some um => pure um.ty
          | none => err env "internal: the member of the anonymous union"
        | _, _ => pure m.ty
      -- [intro.execution]/5: the mem-initializer is a full-expression; with several steps, marked as one
      fullSteps [] <$> memberInit { env with line := mi.line, subobject := sub } path ty mi.init mi.paren m.base
    | none =>
      -- /9: a variant member of a union, or an anonymous union member of it, is initialized from a
      -- default member initializer only if no variant member of the union is designated; otherwise
      -- no initialization is performed (the anonymous union member's own members as
      -- `dmiInits.members` says)
      if ci.isUnion then
        if designated.isEmpty && (m.hasInit || m.anon) then dmiInits.memberDefault env 1000 ci [] k else pure []
      else
      -- [dcl.init.general]/9: not a reference; /7: a const object of a type that is
      -- const-default-constructible. An anonymous union member none of whose members is designated
      -- is initialized as `dmiInits.members` says: its member with a default member initializer if
      -- it has one (/9), else not at all
      match m.ty with
      | .ref .. => if m.hasInit then dmiInits.memberDefault env 1000 ci [] k
                   else err env s!"the reference member '{m.name}' is not initialized"
      | _ =>
        if !m.hasInit && m.const && !env.constDefault m.ty then err env s!"the const member '{m.name}' is not initialized"
        else dmiInits.memberDefault env 1000 ci [] k
  -- /15: the virtual base class subobjects first, in the order of a depth-first left-to-right
  -- traversal ([I] each after its own virtual base classes), each by its mem-initializer, else
  -- default-initialized (/9), as a base class subobject; /7: only the most derived object's
  -- constructor performs them, and an abstract class's never does (/9, note; [special]/7): its
  -- mem-initializers of virtual base classes are checked, and it may omits them, the virtual base classes
  -- not being potentially constructed subobjects of it
  let abstract := env.abstract (.classT ci.id)
  -- [except.ctor]/3: each subobject, once initialized by the constructor, is known to be initialized, the variant members
  -- `known` names too (S60)
  let parts := parts.zipIdx.map fun (p, k) =>
    p ++ env.memberDone ci [] k ++ (known.filter (·.1.head? == some k)).flatMap fun (path, t) => env.doneAt path t
  let vparts ← ci.vinit.flatMapM fun v => do
    let senv : Env := { env with subobject := some (v, ci.id) }
    let path := ci.vbasePath v
    (· ++ env.doneAt path (.classT v) false) <$> match mis.find? (target · == some (.inr v)) with
    | some mi => fullSteps [] <$> memberInit { senv with line := mi.line } path (.classT v) mi.init mi.paren true
    | none => if abstract then pure [] else dmiInits senv 1000 (.classT v) path false true
  let vparts := if abstract then [] else vparts
  let vinits := if ci.layout.dynamic && !ci.vinit.isEmpty then
      ([], TExpr.setDynamic ci.id .started (ci.owners ++ ci.vowners)) :: vparts
    else vparts
  -- the construction states (MODEL.md 9.1): the most derived object's construction begins before
  -- its virtual base class subobjects' initializations
  let vinits := if ci.vinit.isEmpty then vinits else startSteps [] vparts ++ vinits
  pure (vinits, withStates ci [] parts, false)

/-- The parameters of a function declaration, from position `k`, declared in its function parameter
scope ([basic.scope.param]): for the definition of function `fn`, all of them, variables
([basic.pre]/7), a named one keyed by the event of its declaration, an unnamed one by `fn` and its
position ([dcl.fct]/20: it is still a parameter of the definition); for another declaration
(`fn` none), the named ones, which a default argument may name in an unevaluated operand. -/
def bindParams (e : Env) (fn : Option Lookup.FunId) (k : Nat) (acc : List (VarId × Ty)) :
    List Param → Except Err (Env × List (VarId × Ty))
  | [] => .ok (e, acc.reverse)
  | p :: ps => do
    if p.ty == .basic .void then err e "a parameter cannot have type void"
    -- [basic.scope.scope]/4: two parameters of one clause do not have one name
    if p.name != "" && ps.any (·.name == p.name) then err e s!"redeclaration of '{p.name}'"
    if p.name == "" then
      -- an unnamed parameter is an object without a name in the scope
      match fn with
      | some f =>
        let (e, id) := e.declareVar (.param f k)
        bindParams (e.markConst (.var id) (constObject p.const p.ty)) fn (k + 1) ((id, p.ty) :: acc) ps
      | none => bindParams e fn (k + 1) acc ps
    else
      let some ev := p.id | err e "internal: a parameter without the event of its declaration"
      let (e, id) ← declare e p.id {} p.name p.const p.ty false (.local ⟨ev⟩)
      -- [basic.type.qualifier]/1: a parameter of a definition of a const-qualified type is a const object
      let e := if fn.isSome then e.markConst (.var id) (constObject p.const p.ty) else e
      bindParams e fn (k + 1) ((id, p.ty) :: acc) ps

/-- [stmt.dcl]/2: whether a jump may not pass the statement of a declaration of a variable ([basic.life]/2): one with
automatic storage duration with an initializer, or a default-initialization that does something; (S59) never a block
variable with static storage duration, which is not active ([stmt.dcl]/2 is about automatic variables only; before S59
`static int r = 1;` before a case label was called ill-formed, a bug since the first commit; the C++ tool passed it). -/
def _root_.Cxx.TStmt.nonVacuous : TStmt → Bool
  | .decl _ _ _ zero inits => zero || !inits.isEmpty
  | .staticInit .. => false
  | _ => true

/-- S79: [basic.scope.block]/2's message for a declaration in the outermost block of a substatement that conflicts with a
declaration of the init-statement or the condition. -/
def condGuardMsg : String := "of the init-statement or the condition, whose scope is the parent of the substatement's ([basic.scope.block]/2)"

/-- S79: the declaration of a condition's decision variable ([stmt.pre]/5), at `line`: a block variable with automatic storage
duration of the statement's block scope (key `local(event)`), declared as any other declaration of one variable (`elabVars`: its
type, copy-initialization for `=` and direct-list-initialization for a braced-init-list, [dcl.init.general]/15, [dcl.init.list]/1;
[class.temporary]/6 for a reference, owned by the variable; [dcl.constexpr]/6), counted for [stmt.dcl]/2 (a condition always has
an initializer, never vacuous initialization, [basic.life]/1). -/
def Env.condDecl (env : Env) (line : Nat) (d : VarDecl) : Except Err (Env × TStmt) := do
  let (env, ss) ← elabVars { env with line := line } line [d] []
  let inits := (ss.filter TStmt.nonVacuous).length
  pure ({ env with initSinceSwitch := env.initSinceSwitch + inits }, match ss with | [s] => s | ss => .group ss)

/-- The condition of an `if`, `while` or `for` statement ([stmt.pre]/6): an expression contextually converted to bool (`toBool`);
S79: a condition-declaration's decision variable so converted, "If that conversion is ill-formed, the program is ill-formed", with
the statements of its declaration (`Env.condDecl`), the environment after them. -/
def Env.condValue (env : Env) : Cond → Except Err (Env × List TStmt × TExpr)
  | .expr e => do pure (env, [], ← toBool env (← elabExpr 100000 env e))
  | .decl d x => do
    let (env, s) ← env.condDecl env.line d
    let r ← elabExpr 100000 env x
    match toBool env r with
    | .ok c => pure (env, [s], c)
    | .error e =>
      if isNotYet e then .error e
      else err env "the decision variable of the condition is not contextually converted to bool ([stmt.pre]/6)"

/-- S89, [basic.def.odr]/1: the message for a definition outside its class of a special member function defaulted or deleted on its
first declaration in the class, a definition ([dcl.fct.def.general]/1): a second definition, also where it is deleted
([dcl.fct.def.delete]/4: a deleted definition is the function's first declaration). -/
def redefinedInClass (n : String) : String :=
  s!"redefinition of '{n}': its first declaration in the class defines it as defaulted or deleted ([basic.def.odr]/1, [dcl.fct.def.delete]/4)"

/-- The function an out-of-class definition `m` of a member function of the complete class `ci` defines: the one the class
declares with its key ([dcl.meaning.general]/3, [basic.link]/8), with whether its declaration in the class is declared `constexpr`.
S86: factored out of `elabMethod`; it reads neither `m.defaulted` nor `m.deleted`, so an explicitly-defaulted or deleted definition
names the function a `{}` definition names (`Formal/OutDefault.lean`'s `methodKey_body`). -/
def Env.methodKey (env : Env) (ci : ClassInfo) (m : MethodDef) : Except Err (Lookup.FunId × Bool) :=
  if m.dtor then
    if ci.userDtor then pure (ci.dtor, ci.dtorConstexpr)
    -- S89: [basic.def.odr]/1: one defaulted or deleted on its first declaration in the class is defined there
    else if ci.dtorDeclared then err env (redefinedInClass s!"~{ci.name}")
    else err env "no destructor is declared in the class"                              -- [dcl.meaning.general]/3
  else if m.ctor then
    match ci.ctors.find? (fun c => c.params == m.params.map (·.ty) && c.user) with
    | some c => pure (c.fn, c.constexpr)
    | none =>
      if ci.ctors.any (fun c => c.params == m.params.map (·.ty) && c.declared) then err env (redefinedInClass ci.name)
      else err env "no constructor with these parameters is declared in the class"   -- [dcl.meaning.general]/3
  else if m.name == "operator=" then
    match ci.assigns.find? (fun a => a.user && [a.param] == m.params.map (·.ty) && a.const == m.const && a.refQual == m.refQual) with
    | some a =>
      if a.ret == m.ret && a.retConst == m.retConst then pure (a.fn, a.constexpr)
      else err env "the definition of 'operator=' does not match its declaration"
    | none =>
      if ci.assigns.any (fun a => a.declared && [a.param] == m.params.map (·.ty) && a.const == m.const && a.refQual == m.refQual) then
        err env (redefinedInClass "operator=")
      else err env "no assignment operator with these parameters is declared in the class"   -- [dcl.meaning.general]/3
  else
    -- [basic.scope.scope]/4: the overload with this parameter-type-list and these qualifiers
    match ci.methods.find? (fun o => o.name == m.name && o.params == m.params.map (·.ty) && o.const == m.const &&
        o.refQual == m.refQual && o.static == m.static) with
    | some o => pure (o.fn, o.constexpr)
    | none => err env s!"no member function '{m.name}' with these parameters is declared in the class"   -- [dcl.meaning.general]/3

mutual
def elabStmt (fuel : Nat) (env : Env) : Stmt → Except Err (Env × TStmt)
  | s =>
  match fuel with
  | 0 => err env "statements too deeply nested"
  | fuel + 1 =>
    match s with
    | .expr _ none => .ok (env, .nop)
    | .expr line (some e) => do
      let env := { env with line := line }
      let r ← elabExpr 100000 env e
      pure (env, .expr line (discard env.target r))
    | .decl line ds => do
      let (env, ss) ← elabVars { env with line := line } line ds []
      -- [stmt.dcl]/2: a jump does not pass a declaration whose initialization is not vacuous (`TStmt.nonVacuous`)
      let inits := (ss.filter TStmt.nonVacuous).length
      pure ({ env with initSinceSwitch := env.initSinceSwitch + inits },
            match ss with | [s] => s | ss => .group ss)
    | .enumS _ d => do pure (← elabEnum (env.addLocal (d.linkName.getD d.name) (.enm d.id) d.linkName.isSome) d, .nop)
    | .classS _ d => do
      let env ← elabClass 100000 (env.addLocal ((d.linkName.map (·.1)).getD d.name) (.cls d.id) d.linkName.isSome) d
      let env ← elabDmis 100000 env d
      pure (← elabClassMethods fuel env d, .nop)
    | .classFwd l n c al => do
      let env ← { env with line := l }.alignFwd c al
      pure (env.addLocal n (.cls c), .nop)
    | .alias _ => pure (env, .nop)
    | .staticAssert a => do env.staticAssert a; pure (env, .nop)
    | .usingD line u => do pure (← { env with line := line }.usingDecl u, .nop)
    | .funDecl line rc ret n ps id prior ns cx => do
      let env := { env with line := line }
      -- [basic.scope.scope]/4, /6: a function corresponds to a variable or an enumerator of the block
      -- scope, a different entity, not to an enumeration
      if prior.decls.any (fun i => ((env.entity i).map (!·.isType)).getD false) then return ← err env s!"'{n}' redeclared as a function"
      checkTy env ret
      checkZeroBound env ps
      ps.forM fun p => checkTy env p.ty
      match ret with
      | .array .. => err env "a function cannot return an array"           -- [dcl.fct]
      -- S93, [dcl.fct]/16: reachable through a typedef-name of function type (`F g();`)
      | .func .. => err env "a function shall not have a return type of type function ([dcl.fct]/16)"
      | _ => pure ()
      -- the named parameters are variables of the table, as those of a declaration of namespace scope
      let (penv, _) ← bindParams { env with depth := env.depth + 1, level := env.level + 1 } none 0 [] ps
      let env := { env with vars := penv.vars }
      let pts := ps.map (·.ty)
      -- [dcl.meaning.general]/3: its target scope is the innermost enclosing namespace scope, so it
      -- declares the function of that namespace with its key ([basic.link]/8; its language linkage
      -- that of an earlier declaration, [dcl.link]/6)
      let (env, fid) := env.declareFun (.free n pts false ns)
      -- [namespace.udecl]/10
      if env.usingConflicts prior.via (.fn fid pts) then return ← err env (Lookup.usingConflictMessage n)
      match env.funs.find? fun (_, s) => s.fn == fid with
      | some (_, old) =>
        -- [basic.link]/11
        if old.ret != ret || old.retConst != rc then err env s!"'{n}' is redeclared with another return type"
        else if old.params != pts then err env s!"'{n}' with C language linkage is redeclared with another type"
        -- [dcl.constexpr]/1 (S51)
        else if old.constexpr != cx then err env s!"every declaration of '{n}' contains the constexpr specifier if one does ([dcl.constexpr]/1)"
        else pure ({ env with funs := (n, { old with ids := id :: old.ids }) :: env.funs.filter fun (_, s) => s.fn != fid }, .nop)
      | none =>
        pure ({ env with funs := (n, { ret := ret, retConst := rc, params := pts, defined := false, fn := fid,
                                       defaults := pts.map fun _ => none, ids := [id],
                                       internal := env.internalNs 1000 ns, inline := cx, constexpr := cx }) :: env.funs }, .nop)
    | .seq ss => do
      let (env, ts) ← elabBlock fuel env ss []
      pure (env, .group ts)
    | .block ss => do
      let inner := { env with depth := env.depth + 1 }
      let (inner, ts) ← elabBlock fuel inner ss []
      pure ((env.after inner), .block ts)
    | .ifS line none (.expr c) th el => do
      let env := { env with line := line }
      let cc ← toBool env (← elabExpr 100000 env c)
      let (e1, thenS) ← elabStmt fuel { env with depth := env.depth + 1 } th
      let env := (env.after e1)
      match el with
      | some el => do
        let (e2, te) ← elabStmt fuel { env with depth := env.depth + 1 } el
        pure ((env.after e2), .ifS cc thenS (some te))
      | none => pure (env, .ifS cc thenS none)
    | .ifS line init c th el => do
      -- S79: an if statement with an init-statement or a condition-declaration: its own block scope holds them
      -- ([basic.scope.block]/1), each substatement's scope guarded by it (/2); elaborated as [stmt.if]/3's equivalence, the block
      -- `{ init-statement if (condition) ... }`, with the condition's declaration in it before the if statement, so the variable is
      -- destroyed when the if statement ends, after the substatement executed (MODEL.md 9.1's S79 [D])
      let env := { env with line := line }
      let inner := { env with depth := env.depth + 1, guardMsg := condGuardMsg }
      let (inner, ti) ← match init with
        | some i => do
          let (e, t) ← elabStmt fuel inner i
          pure (e, [t])
        | none => pure (inner, [])
      let (inner, td, cc) ← inner.condValue c
      let body := { inner with depth := inner.depth + 1, guarded := some (inner.depth + 1) }
      let (e1, thenS) ← match th with
        | .block ss => do
          let (e1, ts) ← elabBlock fuel body ss []
          pure (e1, TStmt.block ts)
        | th => elabStmt fuel body th
      let inner := inner.after e1
      let body := { inner with depth := inner.depth + 1, guarded := some (inner.depth + 1) }
      match el with
      | some el => do
        let (e2, te) ← match el with
          | .block ss => do
            let (e2, ts) ← elabBlock fuel body ss []
            pure (e2, TStmt.block ts)
          | el => elabStmt fuel body el
        pure (env.after e2, .block (ti ++ td ++ [.ifS cc thenS (some te)]))
      | none => pure (env.after inner, .block (ti ++ td ++ [.ifS cc thenS none]))
    | .whileS line (.expr c) b => do
      let env := { env with line := line }
      let cc ← toBool env (← elabExpr 100000 env c)
      let (e1, tb) ← elabStmt fuel { env with depth := env.depth + 1, loops := env.loops + 1, breakable := env.breakable + 1 } b
      pure ((env.after e1), .whileS [] cc tb)
    | .whileS line c b => do
      -- S79: a while statement with a condition-declaration: its own block scope holds the decision variable, the
      -- substatement's scope guarded by it ([basic.scope.block]/1, /2); the declaration recorded on the loop, executed in a scope
      -- of each iteration ([stmt.while]/2's note)
      let env := { env with line := line }
      let inner := { env with depth := env.depth + 1, guardMsg := condGuardMsg }
      let (inner, td, cc) ← inner.condValue c
      let body := { inner with depth := inner.depth + 1, loops := inner.loops + 1, breakable := inner.breakable + 1,
                               guarded := some (inner.depth + 1) }
      let (e1, tb) ← match b with
        | .block ss => do
          let (e1, ts) ← elabBlock fuel body ss []
          pure (e1, TStmt.block ts)
        | b => elabStmt fuel body b
      pure (env.after e1, .whileS td cc tb)
    | .doS line b c => do
      let env := { env with line := line }
      let (e1, tb) ← elabStmt fuel { env with depth := env.depth + 1, loops := env.loops + 1, breakable := env.breakable + 1 } b
      let env := (env.after e1)
      let cc ← toBool env (← elabExpr 100000 env c)
      pure (env, .doS tb cc)
    | .forS line init c it b => do
      -- [stmt.for]: the init-statement's names are in a scope enclosing the loop
      let inner := { env with depth := env.depth + 1, line := line }
      let (inner, ti) ← match init with
        | some i => do
          let (e, t) ← elabStmt fuel inner i
          pure (e, some t)
        | none => pure (inner, none)
      -- S79: a condition-declaration in the for statement's block scope, the init-statement's ([stmt.for]/1)
      let (inner, td, tc) ← match c with
        | some c => do
          let (inner, td, cc) ← inner.condValue c
          pure (inner, td, some cc)
        | none => pure (inner, [], none)
      let tit ← match it with
        | some e => do
          let r ← elabExpr 100000 inner e
          pure (some (discard env.target r))
        | none => pure none
      -- the substatement's scope, whose declarations must not conflict with the init-statement's
      -- ([basic.scope.block]/2); a substatement that is a block has only that scope (/1, note)
      let body := { inner with depth := inner.depth + 1, loops := inner.loops + 1, breakable := inner.breakable + 1,
                               guarded := some (inner.depth + 1), guardMsg := if td.isEmpty then inner.guardMsg else condGuardMsg }
      let (e1, tb) ← match b with
        | .block ss => do
          let (e1, ts) ← elabBlock fuel body ss []
          pure (e1, TStmt.block ts)
        | b => elabStmt fuel body b
      pure ((env.after e1), .block [.forS ti td tc tit tb])
    | .ret line e => do
      let env := { env with line := line }
      match e, env.retTy with
      | none, .basic .void => pure (env, .ret line none)
      | none, _ => err env "a value must be returned"                    -- [stmt.return]/2
      | some _, .basic .void => err env "a void function cannot return a value"
      | some (.braced cs), .ref c t rv =>
        match cs with
        | [.expr e] => do
          let (p, _) ← bindRef env c t rv (← elabExpr 100000 env e) .returned
          pure (env, .ret line (some p))
        | _ => err env "a return statement binds the returned reference to a temporary"   -- [stmt.return]/6
      | some (.braced cs), rt => do
        -- [stmt.return]/3: the destructor of the result object is potentially invoked
        env.dtorCheck rt
        -- [stmt.return]/2: copy-list-initialization of the returned object
        let v ← listValue 1000000 env rt cs false
        -- [stmt.return]/6: a constituent reference of the returned object bound to a temporary expression (S44:
        -- by the walk of its own reference members, `bindsTemp`; before, any reference member bound to a temporary
        -- in the operand, a bug)
        if bindsTemp env rt v then err env "a return statement binds a reference to a temporary"
        else pure (env, .ret line (some v))
      -- S92: the return value is the target of an operand designating an overload set ([over.over]/1)
      | some e, .ref c t rv => do
        let r := moveEligible e (← elabFor 100000 env (.ref c t rv) e) (env.namesRvalueRef e)
        let (p, _) ← bindRef env c t rv r .returned
        pure (env, .ret line (some p))
      | some e, rt => do
        let r := moveEligible e (← elabFor 100000 env rt e) (env.namesRvalueRef e)
        env.dtorCheck rt                                      -- [stmt.return]/3
        let v ← convertTo env rt r
        if bindsTemp env rt v then err env "a return statement binds a reference to a temporary"   -- [stmt.return]/6
        else pure (env, .ret line (some v))
    | .brk line =>
      -- [stmt.break]/1: in an iteration statement or a switch
      if env.breakable == 0 then err { env with line := line } "'break' outside a loop or switch"
      else pure (env, .brk)
    | .switchS line init c body => do
      let env := { env with line := line }
      -- S79: with an init-statement or a condition-declaration, its own block scope holds them ([basic.scope.block]/1), the
      -- substatement's scope guarded by it (/2), elaborated as [stmt.switch]/7's equivalence, the block `{ init-statement switch
      -- (condition) ... }` with the condition's declaration before the switch statement
      let own := init.isSome || (match c with | .decl .. => true | .expr _ => false)
      let inner := if own then { env with depth := env.depth + 1, guardMsg := condGuardMsg } else env
      let (inner, ti) ← match init with
        | some i => do
          let (e, t) ← elabStmt fuel inner i
          pure (e, [t])
        | none => pure (inner, [])
      -- [stmt.switch]/2: the value of the expression, or of the decision variable
      let (inner, td, ce) ← match c with
        | .expr e => pure (inner, [], e)
        | .decl d x => do
          let (inner, s) ← inner.condDecl line d
          pure (inner, [s], x)
      -- [stmt.switch]/2: an integral or enumeration condition, converted to its promoted
      -- type if it has one; a scoped enumeration is not promoted
      let cr := rvalue (← elabExpr 100000 inner ce)
      let scopedEnum := match cr.ty with
        | .enumT id => (inner.enum? id).bind fun i => if i.isScoped then some i else none
        | _ => none
      let (cv, cb) ← (match scopedEnum with
        | some i => pure (cr.e, i.underlying)
        | none => asInt inner cr : Except Err (TExpr × Basic))
      let p := if scopedEnum.isSome then cb else promote inner.target cb
      let cond := toInt p cb cv
      let (caseExprs, defaults) := labels body
      if defaults > 1 then err inner "more than one default label"                 -- [stmt.switch]/3
      else
        let senv := { inner with depth := inner.depth + 1, switchTy := some p, breakable := inner.breakable + 1,
                                 initSinceSwitch := 0, switchEnum := scopedEnum.map (·.id),
                                 guarded := if own then some (inner.depth + 1) else inner.guarded }
        let vals ← caseExprs.mapM (caseValue senv p)
        if vals.eraseDups.length != vals.length then err inner "duplicate case value"   -- [stmt.switch]/2
        else
          let (e1, tb) ← match own, body with
            | true, .block ss => do
              let (e1, ts) ← elabBlock fuel senv ss []
              pure (e1, TStmt.block ts)
            | _, body => elabStmt fuel senv body
          if own then pure ((env.after e1), .block (ti ++ td ++ [.switchS cond vals (defaults == 1) tb]))
          else pure ((env.after e1), .switchS cond vals (defaults == 1) tb)
    | .caseS line e s => do
      let env := { env with line := line }
      match env.switchTy with
      | none =>
        -- [except.pre]/3, [stmt.label]/3: in a try block or a handler, a label of a switch statement
        -- outside it
        if env.limited then err env "a case or default label in a try block or handler is not associated with a switch statement within it ([except.pre]/3, [stmt.label]/3)"
        else err env "'case' outside a switch"
      | some p =>
        -- [stmt.dcl]/2: the jump to a label must not bypass an initialization
        if env.initSinceSwitch > 0 then err env "the jump to this label bypasses an initialization"
        else
          let v ← caseValue env p e
          let (env, ts) ← elabStmt fuel env s
          pure (env, .caseL v ts)
    | .defaultS line s => do
      let env := { env with line := line }
      if env.switchTy.isNone then
        if env.limited then err env "a case or default label in a try block or handler is not associated with a switch statement within it ([except.pre]/3, [stmt.label]/3)"
        else err env "'default' outside a switch"
      else if env.initSinceSwitch > 0 then err env "the jump to this label bypasses an initialization"
      else
        let (env, ts) ← elabStmt fuel env s
        pure (env, .defaultL ts)
    | .cont line =>
      if env.loops == 0 then err { env with line := line } "'continue' outside a loop"
      else pure (env, .cont)
    | .tryS line body hs => do
      let env := { env with line := line }
      -- [except.pre]/3: the compound-statements of a try block and of its handlers are
      -- control-flow-limited ([stmt.label]/3): a case or default label in them is associated with a
      -- switch statement in them; `break`, `continue` and `return` may leave them
      let limit (e : Env) : Env := { e with depth := env.depth + 1, switchTy := none, switchEnum := none,
                                            limited := env.limited || env.switchTy.isSome }
      -- S91: its compound-statement is the block scope of a try-block ([expr.prim.id.unqual]/15)
      let (e1, tb) ← elabBlock fuel { limit env with tryLevel := env.tryLevel + 1 } body []
      let env := env.after e1
      -- [except.handle]/5: a `...` handler is the last of its try block
      if hs.dropLast.any (·.decl.isNone) then
        return ← err env "a handler with '...' is not the last handler of its try block ([except.handle]/5)"
      let mut env := env
      let mut ths : List THandler := []
      for h in hs do
        let henv := limit { env with line := h.line }
        match h.decl with
        | none =>
          let (e1, b) ← elabBlock fuel henv h.body []
          env := env.after e1
          ths := ths ++ [{ ty := none, body := b }]
        | some p =>
          -- [except.handle]/2: a handler of array type or function type `T` is adjusted to "pointer to T" (S93: the function
          -- type too, reachable through a typedef-name; [dcl.fct]/5's adjustment, `Ty.adjustParam`)
          let t := Ty.adjustParam p.ty
          checkTy henv t
          -- [except.handle]/1
          let referred := match t with
            | .ref _ x _ => x
            | x => x
          if !henv.complete referred then
            return ← err henv (match t with
              | .ref .. => "the exception-declaration of a handler denotes a reference to an incomplete type ([except.handle]/1)"
              | _ => "the exception-declaration of a handler denotes an incomplete type ([except.handle]/1)")
          if henv.abstract t then
            return ← err henv "the exception-declaration of a handler denotes an abstract class type ([except.handle]/1)"
          -- S92: a pointer to function is no pointer to an incomplete type
          if (match t with | .ptr _ (.func ..) => false | .ptr _ x => x != .basic .void && !henv.complete x | _ => false : Bool) then
            return ← err henv "the exception-declaration of a handler denotes a pointer to an incomplete type ([except.handle]/1)"
          -- its variable, a block variable of the handler's block scope: one that a declaration names,
          -- or an unnamed object ([except.handle]/15, MODEL.md 3)
          let (henv, x) ← match p.id with
            | some ev => declare henv p.id {} p.name p.const t false (.local ⟨ev⟩)
            | none => pure (henv.declareVar (.handler ⟨h.scope⟩))
          -- [basic.type.qualifier]/1: a handler's variable of a const-qualified type is a const object; the
          -- exception object a reference names is not one ([except.throw]/3)
          let henv := henv.markConst (.var x) (constObject p.const t)
          -- [except.handle]/15: copy-initialized from an lvalue designating the exception object or its
          -- base class subobject (`TExpr.caught`); [class.dtor]/14: its destructor is potentially invoked
          let (henv, inits, temp) ← match t with
            | .classT k => do
              henv.dtorCheck t
              let e ← copyFrom henv k { e := .caught, ty := t, cat := .lvalue } false
              pure (henv, [(([] : List Nat), e)], none)
            | .ref c u _ =>
              -- a reference to const of a pointer or pointer-to-member type binds to a temporary
              -- holding the converted value where the match converts ([dcl.init.ref]/5)
              match u with
              | .ptr .. | .memPtr .. =>
                if c then
                  let (henv, tid) := henv.newTemp
                  -- [dcl.init.ref]/5: of type `cv1 T4`, a const object
                  pure (henv.markConst (.temp tid) true, [([], .addr .caught)], some (Obj.temp tid, u))
                else pure (henv, [([], .addr .caught)], none)
              | _ => pure (henv, [([], .addr .caught)], none)
            -- S72: a handler's variable of an unsigned ordinary character type is initialized by the exception object's
            -- value ([basic.indet]/2, `TExpr.ucharValue`)
            | _ => pure (henv, [([], if ucharLike env.target t then .ucharValue (.caughtValue t) else .caughtValue t)], none)
          let (e1, b) ← elabBlock fuel henv h.body []
          env := env.after e1
          ths := ths ++ [{ ty := some t, var := some (.var x, t), inits := inits, temp := temp, body := b }]
      pure (env, .tryS tb ths)

def elabBlock (fuel : Nat) (env : Env) (ss : List Stmt) (acc : List TStmt) : Except Err (Env × List TStmt) :=
  match fuel with
  | 0 => err env "statements too deeply nested"
  | fuel + 1 =>
    match ss with
    | [] => .ok (env, acc.reverse)
    | s :: rest => do
      let (env, t) ← elabStmt fuel env s
      elabBlock fuel env rest (t :: acc)

/-- The body of the member function `m` of the complete class `cls`, in the class scope
([class.member.lookup]/3), with `this` ([expr.prim.this]/4), and with access to the class's
members ([class.access.general]/1). -/
def elabMethod (fuel : Nat) (env : Env) (cls : ClassId) (m : MethodDef) (body : List Stmt) : Except Err Env :=
  match fuel with
  | 0 => err env "statements too deeply nested"
  | fuel + 1 => do
    let env := { env with line := m.line }
    let some ci := env.cls? cls | err env "internal: the class of a member function"
    -- [basic.scope.namespace]/1: the body is in the scope of the class's namespace; the namespace
    -- of what follows the body is the one before it
    let outerNs := env.nsHere
    let env := { env with nsHere := ci.nsScope }
    -- [dcl.fct.def.general]/2: within the body the parameter and return types are complete
    let incompleteClass (t : Ty) : Bool := match t with | .classT _ => !env.complete t | _ => false
    if incompleteClass m.ret || m.params.any (incompleteClass ·.ty) then
      return ← err env s!"'{m.name}' is defined with an incomplete parameter or return type"
    -- [dcl.fct.def.general]/2: nor abstract
    if env.abstract m.ret || m.params.any (env.abstract ·.ty) then
      return ← err env s!"'{m.name}' is defined with a parameter or return type of abstract class type"
    -- the function it defines: the one the class declares with its key ([dcl.meaning.general]/3,
    -- [basic.link]/8), with whether its declaration in the class is declared `constexpr` (`Env.methodKey`)
    let (key, cx) ← env.methodKey ci m
    -- [basic.def.odr]/2: one definition
    if env.defined.contains key then return ← err env s!"redefinition of '{m.name}'"
    -- [dcl.constexpr]/1: a definition outside the class contains `constexpr` if and only if the declaration in it does
    -- (S51)
    if cx != m.constexpr then return ← err env s!"every declaration of '{m.name}' contains the constexpr specifier if one does ([dcl.constexpr]/1)"
    let cenv := env.inClass cls
    -- S86: a deleted definition outside the class is not the first declaration of the member function, which is in the class
    -- ([class.mem.general]/9)
    if m.deleted then
      return ← err env s!"the deleted definition of '{m.name}' is not the first declaration of the function ([dcl.fct.def.delete]/4)"
    -- S86: explicitly defaulted after its first declaration, so user-provided (decided by the declaration in the class,
    -- [dcl.fct.def.default]/5) and implicitly defined here, ill-formed if that definition is deleted; a default constructor and
    -- a destructor as user-written ones with empty bodies ([class.default.ctor]/4, [class.dtor]/13), below; a copy constructor
    -- and a copy assignment operator by the definitions implicitly declared ones have (`copyCtorDef`, `assignDef`)
    let cty : Ty := .classT cls
    let notSpecial := s!"'{m.name}' is not a special member function and cannot be explicitly defaulted ([dcl.fct.def.default]/1)"
    let asDeleted (what rule : String) : String :=
      s!"the {what} of '{ci.name}' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, {rule})"
    let constMismatch (what : String) : String :=
      s!"the {what} of '{ci.name}' explicitly defaulted after its first declaration takes 'const {ci.name}&' where the implicitly declared one would take '{ci.name}&' ([dcl.fct.def.default]/2)"
    if m.defaulted then
      if m.dtor then
        if ci.outDtorDeleted then return ← err env (asDeleted "destructor" "[class.dtor]/7")
      else if m.ctor then
        match m.params.map (·.ty) with
        | [] => if ci.outDefaultDeleted then return ← err env (asDeleted "default constructor" "[class.default.ctor]/2")
        | [Ty.ref pc t rv] =>
          if t != cty then return ← err env notSpecial
          if rv then
            -- S91: a move constructor ([class.copy.ctor]/2): `X(X&&)` (/9, [dcl.fct.def.default]/2), deleted by /10
            if pc then
              return ← err env s!"a defaulted move constructor takes 'const {ci.name}&&', where the implicitly declared one would take '{ci.name}&&' ([dcl.fct.def.default]/2)"
            if ci.outMoveDeleted then return ← err env (asDeleted "move constructor" "[class.copy.ctor]/10")
          else
            if pc && !ci.copyConst then return ← err env (constMismatch "copy constructor")
            if (if pc then ci.outCopyDeleted.1 else ci.outCopyDeleted.2) then return ← err env (asDeleted "copy constructor" "[class.copy.ctor]/10")
          let some c := ci.ctors.find? (·.fn == key) | return ← err env "internal: the copy constructor defaulted outside its class"
          -- in the context of the class, which copies its base class subobject ([class.access.base]/5)
          let senv (mi : MemberInfo) (mid : ClassId) : Env :=
            { env with access := cenv.access, subobject := if mi.base then some (mid, cls) else none }
          let env' ← copyCtorDef senv ci (env.abstract cty) m.line env c
          return { env' with nsHere := outerNs }
        | _ => return ← err env notSpecial
      else if m.name == "operator=" then
        match m.params.map (·.ty) with
        | [p] =>
          if !(p == cty || p == .ref true cty false || p == .ref false cty false || p == .ref true cty true || p == .ref false cty true) then
            return ← err env notSpecial
          -- [dcl.fct.def.default]/2: it may have the `&` ref-qualifier, not `&&` (S89)
          if m.refQual == some true then
            return ← err env "a defaulted assignment operator has the ref-qualifier '&&', which the implicitly declared one does not have ([dcl.fct.def.default]/2: it may have '&')"
          -- S91: a move assignment operator `X& (X&&)` ([class.copy.assign]/5)
          if !(m.ret == .ref false cty false && !m.const && (p == .ref true cty false || p == .ref false cty false || p == .ref false cty true)) then
            return ← err env "a defaulted assignment operator does not have the type of the implicitly declared one ([dcl.fct.def.default]/2)"
          let pc := p == .ref true cty false
          if p == .ref false cty true then
            if ci.outMoveAssignDeleted then return ← err env (asDeleted "move assignment operator" "[class.copy.assign]/7")
          else
            if pc && !ci.assignConst then return ← err env (constMismatch "copy assignment operator")
            if (if pc then ci.outAssignDeleted.1 else ci.outAssignDeleted.2) then
              return ← err env (asDeleted "copy assignment operator" "[class.copy.assign]/7")
          let some a := ci.assigns.find? (·.fn == key) | return ← err env "internal: the assignment operator defaulted outside its class"
          let env' ← assignDef (cenv.access.drop 1) ci m.line env a
          return { env' with nsHere := outerNs }
        | _ => return ← err env notSpecial
      else return ← err env notSpecial
    -- [class.dtor]/13, /14: the definition of a user-provided destructor invokes the destructors of the subobjects it destroys
    -- (S86: checked here, where it is defined)
    if m.dtor && ci.dtorDestroysUnusable then
      return ← err env "the destructor of the class destroys a subobject whose destructor is deleted or inaccessible"
    -- a body parsed once the class is complete is analyzed at the point where it was parsed
    -- (MODEL.md 2.4); one defined outside the class where it is
    let fenv := { env with depth := env.depth + 1, retTy := m.ret, loops := 0, breakable := 0,
                           point := if m.bodyPoint == 0 then env.point else m.bodyPoint,
                           switchTy := none, initSinceSwitch := 0, switchEnum := none,
                           -- [expr.prim.this]/4: in a constructor or destructor, `this` points to
                           -- non-const ([class.dtor]/5)
                           this? := if m.static then none else some (cls, m.const && !m.ctor && !m.dtor),
                           access := cenv.access, level := env.level + 1,
                           unevaluated := false, incomplete := none, fnHere := some key }
    let (fenv, ps) ← bindParams fenv (some key) 0 [] m.params
    let (vinits, inits, delegates) ← if m.ctor then ctorInitsOf fenv ci m.memInits else pure ([], [], false)
    let (fenv, ts) ← elabBlock fuel fenv body []
    let tf : TFun := { fn := key, ret := m.ret, params := ps, body := ts, line := m.line, inits := inits,
                       vinits := vinits, delegates := delegates, finish := if m.ctor then finishSteps else [] }
    pure { fenv.keepStatics (env.after fenv) fenv.blockTemps with methods := tf :: fenv.methods, defined := key :: fenv.defined, nsHere := outerNs }

/-- The member functions a class defines in its member-specification, elaborated at its
closing brace, where the class is complete ([class.mem.general]/11). -/
def elabMethods (fuel : Nat) (env : Env) (cls : ClassId) : List MethodDef → Except Err Env
  | [] => pure env
  | m :: ms =>
    match fuel with
    | 0 => err env "too many member functions"
    | fuel + 1 => do
      let env ← match m.body with
        | some body => elabMethod fuel env cls m body
        | none => pure env
      elabMethods fuel env cls ms

/-- The member functions class `d` and the classes nested in it define in their
member-specifications, elaborated once the outermost class is complete ([class.mem.general]/10). -/
def elabClassMethods (fuel : Nat) (env : Env) (d : ClassDef) : Except Err Env :=
  match fuel with
  | 0 => err env "classes nested too deeply"
  | fuel + 1 => do
    let env ← elabMethods fuel env d.id d.methods
    elabNestedMethods fuel env d.nested

def elabNestedMethods (fuel : Nat) (env : Env) : List (Nat × NestedDef) → Except Err Env
  | [] => pure env
  | (_, nd) :: rest =>
    match fuel with
    | 0 => err env "classes nested too deeply"
    | fuel + 1 => do
      let env ← match nd with
        | .cls c => elabClassMethods fuel env c
        | .enm .. => pure env
      elabNestedMethods fuel env rest
end

/-- The definition of a static data member at namespace scope ([class.static.data]/3, /4): of
a member declared in its class and not inline, once, with the declared type. Its initializer
is in the scope of the class, with its access. -/
def staticDef (env : Env) (d : VarDecl) (cls : ClassId) (line : Nat) : Except Err (Env × List TGlobal) := do
  let some ci := env.cls? cls | err env "the class is incomplete here"
  -- [dcl.meaning.general]/3, [class.static.data]/3: it defines the variable its class declared with
  -- its key, `member(cls, name)` ([basic.link]/8), which must be in the table already
  let some vid := env.vars.find? (.member cls d.name)
    | err env s!"no static data member '{d.name}' is declared in the class"
  let some si := ci.statics.find? (·.id == vid)
    | err env s!"no static data member '{d.name}' is declared in the class"
  -- [basic.def]/2: a declaration outside the class of one defined in it with `constexpr` is not a definition
  -- (deprecated, [depr.static.constexpr]); [class.static.data]/4: without an initializer
  if si.constexpr && d.init.isNone then
    if d.ty != si.ty || (d.const || arrayConst d.ty) != si.const then
      return ← err env s!"the redeclaration of '{d.name}' does not have the type of its declaration"   -- [basic.link]/11
    return (← env.alignStaticRedecl d si false, [])
  -- [basic.def.odr]/2: one definition; an inline one is defined in its class
  if si.inline || env.staticsDefined.contains si.id then return ← err env s!"redefinition of '{d.name}'"
  if d.ty != si.ty || (d.const || arrayConst d.ty) != si.const then
    return ← err env s!"the definition of '{d.name}' does not have the type of its declaration"   -- [basic.link]/11
  let env := { env with staticsDefined := si.id :: env.staticsDefined }
  if si.hasInit then
    -- /4: initialized in its class, it is defined without an initializer
    if d.init.isSome then err env s!"'{d.name}' is initialized in its class and in its definition"
    else pure (← env.alignStaticRedecl d si true, [])
  else do
    -- the variable of its key, the one declared in the class: the declaration adds no entry
    let cenv := env.inClass cls
    let denv := { env with access := cenv.access }
    let (denv', id, ty, _, inits) ← elabVar denv d true (.member cls d.name)
    let gs := [({ id := .var id, ty := ty, line := line, inits := inits } : TGlobal)]
    pure ((env.after denv').withConstsOf denv', gs)

/-- Semantic analysis of one top-level declaration, as soon as it is parsed (DESIGN.md, component
3): a class at its closing brace, after the parser has read its complete-class contexts; the
functions and globals of `prog` are in reverse order until `finish`. -/
def elabDecl1 (env : Env) (prog : Program) : TopDecl → Except Err (Env × Program)
  | .usingD line u => do pure (← { env with line := line }.usingDecl u, prog)
  | .staticAssert a => do env.staticAssert a; pure (env, prog)
  | .classFwd line c al => do pure (← { env with line := line }.alignFwd c al, prog)
  | .enumD _ d => do
    let env ← elabEnum env d
    pure (env, prog)
  | .classD _ d => do
    -- a nested class defined outside the class it is a member of is in that class's scope
    -- ([basic.scope.class]/1), with its access ([class.access.nest]/1)
    let cenv := match d.outer with
      | some o => env.inClass o
      | none => env
    let env := env.afterNested (← elabClass 100000 { cenv with staticGlobals := [] } d)
    let env ← elabDmis 100000 env d
    let env ← elabClassMethods 100000 env d
    -- the static data members it defined; a block variable of a member function's body is classified
    -- where it is declared
    let gs ← env.staticGlobals.mapM fun g => if g.block then pure g else env.classify g
    pure ({ env with staticGlobals := [] }, { prog with globals := gs ++ prog.globals })
  | .vars line ds => do
    let env := { env with line := line }
    let rec go (env : Env) (prog : Program) : List VarDecl → Except Err (Env × Program)
      | [] => .ok (env, prog)
      | d :: ds => do
        match d.member with
        | some cls => do
          let (env, gs) ← staticDef env d cls line
          go env { prog with globals := (← gs.mapM env.classify) ++ prog.globals } ds
        | none =>
        if d.anon then do
          -- [class.union.anon]/1, /2: a namespace-scope anonymous union variable, with static storage
          -- duration ([basic.stc.static]/1): a global of the program, initialized in the order of the
          -- definitions with the others ([basic.start.static]/2, [basic.start.dynamic]/3)
          let (env, id, inits) ← elabAnon env d true
          go env { prog with globals := (← env.classify ({ id := .var id, ty := d.ty, inits := inits, line := line } : TGlobal)) :: prog.globals } ds
        else
        -- [basic.scope.scope]/4, /6: a variable and a function of namespace scope with one name
        -- correspond and denote different entities
        if env.foundFunction d.prior then return ← err env s!"'{d.name}' redeclared as a variable"
        -- [basic.link]/3, /4: a variable of namespace scope has linkage; its key is its target scope
        -- and name
        let key ← match d.id.bind fun i => (env.log.lookup ⟨i⟩) with
          | some (.decl sc n _) => pure (VarKey.named sc n)
          | _ => err env "internal: a variable without the event of its declaration"
        -- [dcl.link]/7: a variable that belongs to the global scope and a function with C language
        -- linkage of its name, in any namespace, declare the same entity
        if key == .named ⟨0⟩ d.name && env.funs.any (fun (m, sg) => m == d.name && sg.cLinkage) then
          return ← err env s!"'{d.name}' is declared as a variable of the global scope and as a function with C language linkage ([dcl.link]/7)"
        let (env, id, ty, _, inits) ← elabVar env d true key
        go env { prog with globals := (← env.classify ({ id := .var id, ty := ty, inits := inits, line := line } : TGlobal)) :: prog.globals } ds
    let (env, prog) ← go env prog ds
    pure (env, prog)
  | .func f => do
    let env := { env with line := f.line }
    checkZeroBound env f.params
    match f.member with
    | some cls =>
      -- [class.mfct]/2: the definition of a member function declared in its class
      match env.cls? cls with
      | none => err env "a member function of an incomplete class"
      | some ci =>
        if f.dtor then do
          let md : MethodDef := { name := f.name, ret := .basic .void, params := [], const := false,
                                  access := .pub, body := none, line := f.line, dtor := true, constexpr := f.constexpr,
                                  defaulted := f.defaulted, deleted := f.deleted }
          let env ← elabMethod 100000 env cls md (f.body.getD [])
          pure (env, prog)
        else if f.ctor then do
          let md : MethodDef := { name := ci.name, ret := .basic .void, params := f.params, const := false,
                                  access := .pub, body := none, line := f.line, ctor := true, memInits := f.memInits,
                                  constexpr := f.constexpr, defaulted := f.defaulted, deleted := f.deleted }
          let env ← elabMethod 100000 env cls md (f.body.getD [])
          pure (env, prog)
        else if f.name == "operator=" then do
          let md : MethodDef := { name := f.name, ret := f.ret, retConst := f.retConst, params := f.params, const := f.const,
                                  access := .pub, body := none, line := f.line, refQual := f.refQual, constexpr := f.constexpr,
                                  defaulted := f.defaulted, deleted := f.deleted }
          let env ← elabMethod 100000 env cls md (f.body.getD [])
          pure (env, prog)
        else
        -- [dcl.meaning.general]/3: the member it defines is the overload whose parameter-type-list
        -- and qualifiers it has ([basic.scope.scope]/4)
        match ci.methods.find? (fun m => m.name == f.name && m.params == f.params.map (·.ty) &&
            (m.static || (m.const == f.const && m.refQual == f.refQual))) with
        | none =>
          if ci.methods.any (·.name == f.name) then err env s!"the definition of '{f.name}' does not match its declaration"
          else err env s!"no member function '{f.name}' is declared in the class"
        | some m =>
          if m.ret != f.ret || m.retConst != f.retConst || m.const != f.const || m.refQual != f.refQual then
            err env s!"the definition of '{f.name}' does not match its declaration"
          else do
            let md : MethodDef := { name := f.name, ret := f.ret, retConst := f.retConst, params := f.params, const := f.const,
                                    access := m.access, body := none, line := f.line, static := m.static, refQual := f.refQual,
                                    constexpr := f.constexpr, defaulted := f.defaulted, deleted := f.deleted }
            let env ← elabMethod 100000 env cls md (f.body.getD [])
            pure (env, prog)
    | none => do
      -- [basic.start.main]/3: a program that declares main static is ill-formed
      if f.static && f.name == "main" && f.ns.isNone then
        return ← err env "'main' is declared static ([basic.start.main]/3)"
      -- and one that declares main inline
      if f.inline && f.name == "main" && f.ns.isNone then
        return ← err env "'main' is declared inline ([basic.start.main]/3)"
      -- [basic.link]/4: a function of a namespace with internal linkage has internal linkage, and so has
      -- one explicitly declared static (/3), in this declaration or an earlier one of the function
      -- ([dcl.stc]/6, its note and example; MODEL.md 14 [I]); so a linkage-specification gives it no
      -- language linkage ([dcl.link]/5: only to functions and variables whose names have external
      -- linkage), and [dcl.link]/7 makes it one entity with no other declaration
      let staticBefore := env.funs.any fun (_, sg) =>
        sg.internal && (env.fns.get? sg.fn).any (·.same (.free f.name (f.params.map (·.ty)) false f.ns))
      let inCSpec := f.cLinkage
      let f := { f with cLinkage := cLinkageGiven f.cLinkage (env.internalNs 1000 f.ns || f.static || staticBefore) }
      -- [basic.start.main]/3: a program that declares an entity named main with C language linkage, in
      -- any namespace, is ill-formed (and the main function is declared with no linkage-specification
      -- other than "C++")
      if f.name == "main" && f.cLinkage then
        return ← err env "an entity named 'main' is declared with C language linkage ([basic.start.main]/3)"
      -- A function with C language linkage that the machine models counts as defined
      -- (DESIGN.md, component 10).
      let modelled := f.cLinkage && f.name == "putchar" && f.ret == .basic .int &&
        f.params.map (·.ty) == [.basic .int]
      -- [over.assign]/1: an assignment operator is a non-static member function
      if f.name == "operator=" then return ← err env "an assignment operator is declared outside a class"
      checkTy env f.ret
      f.params.forM fun p => checkTy env p.ty
      let ps := f.params.map (·.ty)
      -- [basic.scope.scope]/4, /6: a function corresponds to a variable or enumerator of the scope, not
      -- to an enumeration
      if f.prior.decls.any (fun i => ((env.entity i).map (!·.isType)).getD false) then err env s!"'{f.name}' redeclared as a function" else
      match f.ret with
      | .array .. => err env "a function cannot return an array"           -- [dcl.fct]
      -- S93, [dcl.fct]/16: reachable through a typedef-name of function type (`F g();`)
      | .func .. => err env "a function shall not have a return type of type function ([dcl.fct]/16)"
      | _ => pure ()
      -- [dcl.fct.default]/5: each default argument is checked as the copy-initialization of a
      -- variable of the parameter's type, where it appears, with the parameters before it and the
      -- parameter itself in scope ([basic.scope.param]; [basic.scope.pdecl]/1: its locus is after
      -- its declarator, before the default argument), each of which it names only in an
      -- unevaluated operand (/9)
      -- the variables of the named parameters stay in the table, so no ID a default argument
      -- stores is given again
      let rec defaults (penv : Env) (acc : List (Option TExpr)) : List Param → Except Err (Lookup.Vars × List (Option TExpr))
        | [] => pure (penv.vars, acc.reverse)
        | p :: rest => do
          let (penv, _) ← bindParams penv none 0 [] [p]
          let d ← match p.dflt with
            | none => pure none
            | some e => do
              pure (some (← elabArg 100000 { penv with level := env.level, inDefaultArg := true } p.ty e))
          defaults penv (d :: acc) rest
      if let some p := f.params.find? fun p => p.name != "" && (f.params.filter (·.name == p.name)).length > 1 then
        return ← err env s!"redeclaration of '{p.name}'"
      let (vars, ds) ← defaults { env with depth := env.depth + 1, level := env.level + 1 } [] f.params
      let env := { env with vars := vars }
      -- [basic.scope.scope]/4: two declarations of functions with the name correspond if they have
      -- the same parameter-type-list ([dcl.fct]/5: the types of the parameters without top-level
      -- qualification); in one scope they declare the same function ([basic.link]/8), as do two
      -- declarations of the name with C language linkage ([dcl.link]/7); otherwise they declare
      -- overloads. The function is decided from the declaration's key (`Fun.same`, MODEL.md 3).
      -- [dcl.meaning.general]/3: a qualified declarator-id corresponds to declarations nominable in the
      -- namespace it nominates (`f.prior`: declared before it, not inhabiting a block scope, of its
      -- scope or of an element of its inline namespace set, [basic.scope.scope]/7), all of one target
      -- scope, the declaration's
      let f ← if !f.qualified then pure f else do
        let nss := (f.prior.decls.filterMap fun i => (env.declScopeOf i).map fun s => (env.nsOfScope s, s)).foldl
          (fun l x => if l.any (·.1 == x.1) then l else l ++ [x]) []
        let hits := nss.filter fun (ns, _) => env.funs.any fun (_, sg) =>
          ((env.fns.get? sg.fn).any (·.same (.free f.name ps f.cLinkage ns))) && sg.ids.any f.prior.decls.contains
        match hits with
        | [] => err env s!"no function '{f.name}' of this type is declared in the namespace before its definition by a qualified name ([dcl.meaning.general]/3)"
        | [(ns, s)] => pure { f with ns := ns, nsScope := s }
        | _ => err env s!"the definition of '{f.name}' by a qualified name corresponds to declarations of more than one namespace ([dcl.meaning.general]/3: they shall have the same target scope)"
      let key : Lookup.Fun := .free f.name ps f.cLinkage f.ns
      -- [dcl.link]/7: a function with C language linkage and a variable that belongs to the global
      -- scope, of one name, declare the same entity
      if f.cLinkage && f.ns.isSome && (env.vars.find? (.named ⟨0⟩ f.name)).isSome then
        return ← err env s!"'{f.name}' is declared as a variable of the global scope and as a function with C language linkage ([dcl.link]/7)"
      let (env, fid) := env.declareFun key
      -- [namespace.udecl]/10
      if env.usingConflicts f.prior.via (.fn fid ps) then return ← err env (Lookup.usingConflictMessage f.name)
      -- the other functions of that name are those the innermost lookup found
      let found (s : FunSig) : Bool := s.ids.any f.prior.decls.contains
      let same := (env.funs.find? fun (_, s) => s.fn == fid).map (·.2)
      let others := env.funs.filter fun (_, s) => found s && s.fn != fid
      let env ← match same with
        | some old =>
          -- [basic.link]/11: the declarations of a function give it the same type, so overloads
          -- may not differ only in their return types
          if old.ret != f.ret || old.retConst != f.retConst then err env s!"'{f.name}' is redeclared with another return type"
          else if old.params != ps then err env s!"'{f.name}' with C language linkage is redeclared with another type"
          -- [dcl.link]/6: the declarations of a function do not give it different language linkages
          else if f.cLinkage && !old.cLinkage then err env s!"'{f.name}' is redeclared with C language linkage"
          -- [dcl.stc]/6: a declaration with static gives the name internal linkage, which an earlier
          -- declaration did not
          else if !old.linkageOk f.static then
            err env s!"'{f.name}' is declared static after a declaration that gives its name external linkage ([dcl.stc]/6)"
          else if old.defined && (f.body.isSome || modelled) then err env s!"redefinition of '{f.name}'"   -- [basic.def.odr]/2
          -- [dcl.fct.def.delete]/4: a deleted definition is the first declaration of the function (S86)
          else if f.deleted then
            err env s!"the deleted definition of '{f.name}' is not the first declaration of the function ([dcl.fct.def.delete]/4)"
          -- [dcl.constexpr]/1: all its declarations contain `constexpr` if any does (S51; /5's example `bar` is a
          -- redefinition first)
          else if old.constexpr != f.constexpr then err env s!"every declaration of '{f.name}' contains the constexpr specifier if one does ([dcl.constexpr]/1)"
          -- [dcl.inline]/4: no definition is reachable at the first declaration as inline
          else if f.inline && !old.inline && old.defined then
            err env s!"the first declaration of '{f.name}' as inline follows its definition ([dcl.inline]/4)"
          else do
            -- [dcl.fct.default]/4: later declarations add default arguments, and none is supplied
            -- twice ([basic.def.odr]/2: a default argument is a definable item)
            let merged ← (old.defaults.zip ds).mapM fun (a, b) => match a, b with
              | some _, some _ => err env s!"a default argument of '{f.name}' is supplied again"
              | a, b => pure (a <|> b)
            let sig := old.redeclared (old.defined || f.body.isSome || modelled) merged (f.id.toList ++ old.ids)
            let sig := { sig with cSpec := sig.cSpec || (inCSpec && sig.internal), inline := sig.inline || f.inline }
            pure { env with funs := (f.name, sig) :: env.funs.filter fun (_, s) => s.fn != fid }
        | none =>
          if !others.isEmpty && (f.cLinkage || others.any (·.2.cLinkage)) then
            err env s!"overloading the function '{f.name}' with C language linkage is not in the reference yet"
          else if !others.isEmpty && f.name == "main" && f.ns.isNone then
            err env "overloading 'main' is not in the reference yet"
          else
            -- [except.spec]/2: `noexcept` (only the implementation's <new> has it on a function that is not a member, S62)
            -- makes the exception specification non-throwing
            let nx := if f.noexcept then fid :: env.nothrowFns else env.nothrowFns
            pure { env with nothrowFns := nx,
                            funs := (f.name, { ret := f.ret, retConst := f.retConst, params := ps, defined := f.body.isSome || modelled,
                                               fn := fid, defaults := ds, cLinkage := f.cLinkage, ids := f.id.toList,
                                               internal := f.static || env.internalNs 1000 f.ns,
                                               cSpec := inCSpec && (f.static || env.internalNs 1000 f.ns),
                                               -- [dcl.constexpr]/1: declared constexpr on its first declaration, it
                                               -- is implicitly inline (S51); [dcl.fct.def.delete]/4: a deleted function too (S86)
                                               inline := f.inline || f.constexpr || f.deleted, constexpr := f.constexpr,
                                               deleted := f.deleted, deleteText := f.deleteText }) :: env.funs }
      -- [dcl.fct.default]/4: in a declaration, each parameter after one with a default argument has
      -- one, supplied by it or an earlier declaration
      let sig := ((env.funs.find? fun (_, s) => s.fn == fid).map (·.2)).getD
        { ret := f.ret, params := ps, defined := false }
      if (sig.defaults.dropWhile (·.isNone)).any (·.isNone) then
        return ← err env s!"a parameter of '{f.name}' after one with a default argument has none"
      match f.body with
      | none => pure (env, prog)
      -- S86: a deleted definition has no body to run; [dcl.fct.def.general]/2's complete and non-abstract types do not
      -- apply to it
      | some _ => if f.deleted then pure (env, prog) else
      match f.body with
      | none => pure (env, prog)
      | some body => do
        -- [basic.start.main]/2
        if f.name == "main" && f.ns.isNone && (f.ret != .basic .int || f.retConst || !f.params.isEmpty) then
          err env "a 'main' other than 'int main()' is not in the reference yet"
        -- [dcl.fct.def.general]/2: the parameter and return types of a definition are complete
        let incompleteClass (t : Ty) : Bool := match t with | .classT _ => !env.complete t | _ => false
        if incompleteClass f.ret || f.params.any (incompleteClass ·.ty) then
          return ← err env s!"'{f.name}' is defined with an incomplete parameter or return type"
        -- [dcl.fct.def.general]/2: nor abstract
        if env.abstract f.ret || f.params.any (env.abstract ·.ty) then
          return ← err env s!"'{f.name}' is defined with a parameter or return type of abstract class type"
        -- the parameters, bound to their declarations in the function parameter scope ([basic.scope.param])
        let fenv := { env with depth := env.depth + 1, retTy := f.ret, loops := 0, breakable := 0, nsHere := f.nsScope,
                               switchTy := none, initSinceSwitch := 0, switchEnum := none, level := env.level + 1,
                               fnHere := some sig.fn }
        let (fenv, pids) ← bindParams fenv (some sig.fn) 0 [] f.params
        let (fenv, ts) ← elabBlock 100000 fenv body []
        -- [basic.start.main]/5: flowing off the end of main is a return with operand 0
        let ts := if f.name == "main" && f.ns.isNone then ts ++ [.ret f.line (some (.intLit .int 0))] else ts
        let tf : TFun := { fn := sig.fn, ret := f.ret, params := pids, body := ts, line := f.line }
        -- its definition ends here: a constexpr one is defined from here on ([expr.const.core]/2, `Env.callWhy`; S51)
        pure ({ fenv.keepStatics (env.after fenv) fenv.blockTemps with defined := sig.fn :: fenv.defined, bodies := tf :: fenv.bodies }, { prog with funs := tf :: prog.funs })

/-- Semantic analysis of one top-level declaration, with the log at its end: the point starts
where the previous declaration ended and advances past the events of the declarations analysis
reaches; after it, past all its events. -/
def elabDecl (env : Env) (prog : Program) (d : TopDecl) (st : Lookup.State) : Except Err (Env × Program) := do
  let log := st.log
  let (env, prog) ← elabDecl1 { env with log := log, classKeys := st.classes, enumKeys := st.enums, nsKeys := st.namespaces,
                                          nsHere := st.innermostNs.id } prog d
  -- the block variables with static storage duration its function bodies declared, globals of the
  -- program ([basic.stc.static]/1)
  let prog := { prog with globals := env.staticGlobals ++ prog.globals }
  let env := { env with staticGlobals := [] }
  pure ({ env with point := max env.point (match log with | (i, _) :: _ => i.val + 1 | [] => 0) }, prog)

/-- The functions a typed expression calls: those it odr-uses, since unevaluated operands
leave nothing behind ([basic.def.odr]/8). -/
def _root_.Cxx.TExpr.calls : Nat → TExpr → List Lookup.FunId
  | 0, _ => []
  | fuel + 1, e =>
    (match e with
     | .call f _ _ | .mcall _ f _ _ _ _ none | .ctor _ f _ _ | .inherited _ f => [f]
     -- [basic.def.odr]/4, /8: a virtual call names the function it selects, which it odr-uses
     -- unless it is pure; the others are all odr-used, as every virtual function that is not pure
     -- is (checked in `finish`)
     | _ => []) ++ e.kids.flatMap (TExpr.calls fuel)

def _root_.Cxx.TStmt.calls : Nat → TStmt → List Lookup.FunId
  | 0, _ => []
  | fuel + 1, s =>
    let ex (e : TExpr) := e.calls 1000000
    let opt (o : Option TExpr) := (o.map ex).getD []
    let st (o : Option TStmt) := (o.map (TStmt.calls fuel)).getD []
    match s with
    | .expr _ e => ex e
    | .decl _ _ _ _ inits => inits.flatMap (ex ·.2)
    | .block ss | .group ss => ss.flatMap (TStmt.calls fuel)
    | .ifS c t e => ex c ++ TStmt.calls fuel t ++ st e
    | .whileS ds c b => ds.flatMap (TStmt.calls fuel) ++ ex c ++ TStmt.calls fuel b
    | .doS b c => TStmt.calls fuel b ++ ex c
    | .forS i ds c it b => st i ++ ds.flatMap (TStmt.calls fuel) ++ opt c ++ opt it ++ TStmt.calls fuel b
    | .ret _ e => opt e
    | .switchS c _ _ b => ex c ++ TStmt.calls fuel b
    | .caseL _ b | .defaultL b => TStmt.calls fuel b
    -- a block variable's initializations are its global's (`Program.globals`)
    | .brk | .cont | .nop | .staticInit .. => []
    | .tryS b hs => b.flatMap (TStmt.calls fuel) ++
      hs.flatMap fun h => h.inits.flatMap (ex ·.2) ++ h.body.flatMap (TStmt.calls fuel)

/-- S89, [basic.def.odr]/9, [class.dtor]/8: the destructor that the destruction of an object of type `t` invokes, of its class
or of the class of its elements, where it is not trivial (a trivial destructor is implicitly defined, and invokes only trivial
destructors). -/
def Env.dtorOf (env : Env) : Ty → List Lookup.FunId
  | .classT id => match env.classes.find? (·.id == id) with
    | some ci => if ci.trivialDtor then [] else [ci.dtor]
    | none => []
  | .array _ e _ => env.dtorOf e
  | _ => []

/-- S89: the parameter types of the function `f`, by its key in the table of functions. -/
def Env.paramTysOf (env : Env) (f : Lookup.FunId) : List Ty :=
  match env.fns.get? f with
  | some (.free _ ps _ _) | some (.method _ _ ps _ _ _) | some (.ctor _ ps) => ps
  | _ => []

/-- S89, [basic.def.odr]/8, /9: the functions a typed expression odr-uses, in the order it names them: those it names in a call
(`TExpr.calls`: a virtual call's final overriders are odr-used as virtual functions, /8), and the destructors it potentially
invokes ([class.dtor]/14): of each temporary it materializes or a reference extends ([class.temporary]/4, /6), of each parameter
of class type of a function it calls, whose destruction is in the context of the call ([expr.call]/7), of the exception object
([except.throw]/5), of the elements of an array new-expression ([expr.new]/26), the one a delete-expression or an explicit
destructor call invokes ([expr.delete]/6, [class.dtor]/16), and of each subobject an initialization knows to be initialized
(`TExpr.done`: the elements of an aggregate, [dcl.init.aggr]/10, and a non-delegating constructor's subobjects,
[class.base.init]/14). Unevaluated operands leave nothing in the tree (MODEL.md 14's S89 [I]). -/
def _root_.Cxx.TExpr.odrFns (env : Env) : Nat → TExpr → List Lookup.FunId
  | 0, _ => []
  | fuel + 1, e =>
    (match e with
     | .call f _ _ | .mcall _ f _ _ _ _ none | .ctor _ f _ _ | .inherited _ f => f :: (env.paramTysOf f).flatMap env.dtorOf
     | .mcall _ f _ _ _ _ (some _) | .inherit _ f _ _ _ _ _ => (env.paramTysOf f).flatMap env.dtorOf
     -- S92: a function named other than to call it is odr-used ([basic.def.odr]/4, /8: its name is a potentially evaluated
     -- expression, not of a virtual function); a call through a pointer potentially invokes the destructors of its parameters,
     -- of the function type's parameter types ([expr.call]/7)
     | .fnAddr f => [f]
     | .callPtr (.func _ ps _) _ _ _ => ps.flatMap env.dtorOf
     | .temp t _ | .extend _ _ t _ | .throwE t _ | .done t _ => env.dtorOf t
     | .newArray t .. => env.dtorOf t
     | .deleteObj _ (some (_, d, _)) _ _ | .deleteArray _ (some (_, d)) _ _ | .dtorCall _ d _ _ => [d]
     | _ => []) ++ e.kids.flatMap (TExpr.odrFns env fuel)

/-- S89: the same for a statement of a function whose return type is `ret`: the destructor of each variable it declares with
automatic storage duration ([class.dtor]/14, [stmt.dcl]/2), of a handler's variable, and of the result object of each return
statement with an operand ([stmt.return]/3: "potentially invoked", even where the copy is elided). -/
def _root_.Cxx.TStmt.odrFns (env : Env) (ret : Ty) : Nat → TStmt → List Lookup.FunId
  | 0, _ => []
  | fuel + 1, s =>
    let ex (e : TExpr) := e.odrFns env 1000000
    let opt (o : Option TExpr) := (o.map ex).getD []
    let st (o : Option TStmt) := (o.map (TStmt.odrFns env ret fuel)).getD []
    match s with
    | .expr _ e => ex e
    | .decl _ _ t _ inits => inits.flatMap (ex ·.2) ++ env.dtorOf t
    | .block ss | .group ss => ss.flatMap (TStmt.odrFns env ret fuel)
    | .ifS c t e => ex c ++ TStmt.odrFns env ret fuel t ++ st e
    | .whileS ds c b => ds.flatMap (TStmt.odrFns env ret fuel) ++ ex c ++ TStmt.odrFns env ret fuel b
    | .doS b c => TStmt.odrFns env ret fuel b ++ ex c
    | .forS i ds c it b => st i ++ ds.flatMap (TStmt.odrFns env ret fuel) ++ opt c ++ opt it ++ TStmt.odrFns env ret fuel b
    | .ret _ e => opt e ++ (if e.isSome then env.dtorOf ret else [])
    | .switchS c _ _ b => ex c ++ TStmt.odrFns env ret fuel b
    | .caseL _ b | .defaultL b => TStmt.odrFns env ret fuel b
    -- a block variable's initializations and destruction are its global's (`Program.globals`)
    | .brk | .cont | .nop | .staticInit .. => []
    | .tryS b hs => b.flatMap (TStmt.odrFns env ret fuel) ++
      hs.flatMap fun h => h.inits.flatMap (ex ·.2) ++ ((h.var.toList ++ h.temp.toList).flatMap (env.dtorOf ·.2)) ++
        h.body.flatMap (TStmt.odrFns env ret fuel)

/-- S89: the functions a definition odr-uses: its body's, an implicitly-defined assignment operator's assignments of virtual
base class subobjects, and a constructor's initializations (`TFun.inits`, `vinits`, `finish`, with their `TExpr.done` steps,
[class.base.init]/14). -/
def _root_.Cxx.TFun.odrFns (env : Env) (f : TFun) : List Lookup.FunId :=
  (f.vinits ++ f.inits ++ f.finish).flatMap (·.2.odrFns env 1000000) ++
    (f.vbody ++ f.body).flatMap (TStmt.odrFns env f.ret 1000000)

/-- S89: the same for a variable with static storage duration: its initialization, and its destructor, invoked at termination
([class.dtor]/14, [basic.start.term]/1). -/
def _root_.Cxx.TGlobal.odrFns (env : Env) (g : TGlobal) : List Lookup.FunId :=
  g.inits.flatMap (·.2.odrFns env 1000000) ++ env.dtorOf g.ty

/-- S89: a special member function that is implicitly defined where it is odr-used ([class.default.ctor]/4, [class.copy.ctor]/12,
[class.copy.assign]/10, [class.dtor]/11): implicitly declared or defaulted on its first declaration, so not user-provided
([dcl.fct.def.default]/5); one defaulted after its first declaration is user-provided, and defined there. An inherited
constructor is its base class's constructor. -/
def Env.implicitDef (env : Env) (f : Lookup.FunId) : Bool :=
  env.classes.any fun ci => ci.ctors.any (fun c => c.fn == f && !c.user && c.inh.isNone) ||
    ci.assigns.any (fun a => a.fn == f && !a.user) || (ci.dtor == f && !ci.userDtor)

/-- S89: what the implicit definition of `f` odr-uses, if `f` is implicitly defined: the functions its definition
(`Env.methods`: a copy constructor's or an assignment operator's, [basic.def.odr]/9's first sentence) names, and for a
destructor those of the subobjects it destroys ([class.dtor]/13, the plan's parts). A default constructor performed in place
(`CtorInfo.inlined`) has no definition of its own: its initializations are in the tree where it is used. -/
def Env.implicitUses (env : Env) (f : Lookup.FunId) : List Lookup.FunId :=
  if !env.implicitDef f then [] else
  let defs := (env.methods.filter (·.fn == f)).flatMap (TFun.odrFns env)
  let dtors := (env.classes.filter fun ci => ci.dtor == f && !ci.trivialDtor).flatMap fun ci =>
    let p := env.dtorPlanOf ci
    (p.parts.map (·.2) ++ p.vparts.map (·.2)).flatMap fun c => env.dtorOf (.classT c)
  defs ++ dtors

/-- S89, [basic.def.odr]/8, /9, /12: the functions odr-used in the program, from `roots` (what its definitions and
initializations name, and its virtual functions that are not pure), closed under the implicit definitions of the odr-used
special member functions that are implicitly defined (`Env.implicitUses`), in the order they are found, each once. -/
def odrClosure (uses : Lookup.FunId → List Lookup.FunId) : Nat → List Lookup.FunId → List Lookup.FunId → List Lookup.FunId
  | 0, _, seen => seen.reverse
  | _ + 1, [], seen => seen.reverse
  | fuel + 1, f :: todo, seen =>
    if seen.contains f then odrClosure uses fuel todo seen
    else odrClosure uses fuel (todo ++ uses f) (f :: seen)

/-- The types of the exception objects the throw-expressions in a typed expression throw ([expr.throw]/2). -/
def _root_.Cxx.TExpr.throws : Nat → TExpr → List Ty
  | 0, _ => []
  | fuel + 1, e =>
    (match e with
     | .throwE t _ => [t]
     | _ => []) ++ e.kids.flatMap (TExpr.throws fuel)

/-- The expressions of a statement and of the statements in it. -/
def _root_.Cxx.TStmt.exprs : Nat → TStmt → List TExpr
  | 0, _ => []
  | fuel + 1, s =>
    let opt (o : Option TExpr) := o.toList
    let st (o : Option TStmt) := (o.map (TStmt.exprs fuel)).getD []
    match s with
    | .expr _ e => [e]
    | .decl _ _ _ _ inits => inits.map (·.2)
    | .block ss | .group ss => ss.flatMap (TStmt.exprs fuel)
    | .ifS c t e => c :: TStmt.exprs fuel t ++ st e
    | .whileS ds c b => ds.flatMap (TStmt.exprs fuel) ++ c :: TStmt.exprs fuel b
    | .doS b c => TStmt.exprs fuel b ++ [c]
    | .forS i ds c it b => st i ++ ds.flatMap (TStmt.exprs fuel) ++ opt c ++ opt it ++ TStmt.exprs fuel b
    | .ret _ e => opt e
    | .switchS c _ _ b => c :: TStmt.exprs fuel b
    | .caseL _ b | .defaultL b => TStmt.exprs fuel b
    | .brk | .cont | .nop | .staticInit .. => []
    | .tryS b hs => b.flatMap (TStmt.exprs fuel) ++
      hs.flatMap fun h => h.inits.map (·.2) ++ h.body.flatMap (TStmt.exprs fuel)

/-- The variables a typed expression odr-uses ([basic.def.odr]/5): each it names, unless the
name is a potential result (/3: through a subscript of an array, a member access, the operands
of a glvalue conditional and the right operand of a comma) of a discarded-value expression to
which the lvalue-to-rvalue conversion is not applied (`mode` 2), or of an expression to which
it is applied (`mode` 1) when the variable is usable in constant expressions (`usable`). -/
def _root_.Cxx.TExpr.odrUses (usable : VarId → Bool) : Nat → Nat → TExpr → List VarId
  | 0, _, _ => []
  | fuel + 1, mode, e =>
    let go := TExpr.odrUses usable fuel
    match e with
    | .var (.var id) _ => if mode == 2 || (mode == 1 && usable id) then [] else [id]
    | .var (.temp _) _ => []
    | .load _ x => go 1 x
    | .ucharValue a => go mode a
    -- S75: the operand of a dynamic_cast whose result is the operand (/3, /4), as the operand (`TExpr.dynCheck`)
    | .dynCheck _ _ a => go mode a
    | .refGlv (.dynCheck _ _ (.addr x)) => go mode x
    | .member _ _ a => go mode a
    | .deref (.index _ _ (.decay _ a) i) => go mode a ++ go 0 i
    | .cond true c a b => go 0 c ++ go mode a ++ go mode b
    | .comma a b => go 2 a ++ go mode b
    | e => e.kids.flatMap (go 0)

def _root_.Cxx.TStmt.odrUses (usable : VarId → Bool) : Nat → TStmt → List VarId
  | 0, _ => []
  | fuel + 1, s =>
    let ex (e : TExpr) := e.odrUses usable 1000000 0
    let opt (o : Option TExpr) := (o.map ex).getD []
    let st (o : Option TStmt) := (o.map (TStmt.odrUses usable fuel)).getD []
    match s with
    | .expr _ e => e.odrUses usable 1000000 2      -- [stmt.expr]/1: a discarded-value expression
    | .decl _ _ _ _ inits => inits.flatMap (ex ·.2)
    | .block ss | .group ss => ss.flatMap (TStmt.odrUses usable fuel)
    | .ifS c t e => ex c ++ TStmt.odrUses usable fuel t ++ st e
    | .whileS ds c b => ds.flatMap (TStmt.odrUses usable fuel) ++ ex c ++ TStmt.odrUses usable fuel b
    | .doS b c => TStmt.odrUses usable fuel b ++ ex c
    | .forS i ds c it b => st i ++ ds.flatMap (TStmt.odrUses usable fuel) ++ opt c ++ opt it ++ TStmt.odrUses usable fuel b
    | .ret _ e => opt e
    | .switchS c _ _ b => ex c ++ TStmt.odrUses usable fuel b
    | .caseL _ b | .defaultL b => TStmt.odrUses usable fuel b
    | .brk | .cont | .nop | .staticInit .. => []
    | .tryS b hs => b.flatMap (TStmt.odrUses usable fuel) ++
      hs.flatMap fun h => h.inits.flatMap (ex ·.2) ++ h.body.flatMap (TStmt.odrUses usable fuel)

/-- The state semantic analysis starts a translation unit with. -/
def start (t : Target) (dialect : Dialect) (policy : Policy := {}) : Env × Program :=
  ({ target := t, dialect := dialect, policy := policy }, { funs := [], globals := [] })

/-- Whether a typed expression has a `dynamic_cast` to a reference type that is a run-time check
(`TExpr.dynCastRef`), which may throw ([expr.dynamic.cast]/10). -/
def _root_.Cxx.TExpr.refCasts : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e => (match e with | .dynCastRef .. => true | _ => false) || e.kids.any (TExpr.refCasts fuel)

/-- S64: whether a typed expression has an array new-expression whose bound is evaluated at run time ([expr.new]/8). -/
def _root_.Cxx.TExpr.runtimeBounds : Nat → TExpr → Bool
  | 0, _ => false
  | fuel + 1, e => (match e with | .newArray _ _ _ (some _) .. => true | _ => false) || e.kids.any (TExpr.runtimeBounds fuel)

/-- The expressions of the functions `funs` and of the initializations of `globals`. -/
def programExprs (funs : List TFun) (globals : List TGlobal) : List TExpr :=
  (funs.flatMap fun f => (f.vbody ++ f.body).flatMap (TStmt.exprs 1000000) ++ (f.vinits ++ f.inits ++ f.finish).map (·.2)) ++
    globals.flatMap fun g => g.inits.map (·.2)

/-- `numberExtends` on a list of expressions, each by `g` from the counter its predecessor leaves. -/
def numberAll (g : Nat → TExpr → Nat × TExpr) (n : Nat) : List TExpr → Nat × List TExpr
  | [] => (n, [])
  | e :: es => let (n, e) := g n e; let (n, es) := numberAll g n es; (n, e :: es)

/-- `numberAll` on the expressions of a list of initializations. -/
def numberInits (g : Nat → TExpr → Nat × TExpr) (n : Nat) : List (List Nat × TExpr) → Nat × List (List Nat × TExpr)
  | [] => (n, [])
  | (p, e) :: is => let (n, e) := g n e; let (n, is) := numberInits g n is; (n, (p, e) :: is)

/-- The fresh IDs of the temporaries whose owner is not a declaration (S45, `ownedExtends`): every `TExpr.extend`
below an argument of a call (`call`, `mcall`, `ctor`, `inherit`: a parameter's initialization) or below the operand of
a throw-expression (the exception object's) gets the ID `n`, `n + 1`, ... in the order of the tree (`own`: below one;
an expression contains no declaration, so every `extend` there is an owner's, and a declaration's is never below
one); the others, a declaration's (`extendRoots`, `extendInits`), keep the ID semantic analysis recorded with its
const object and type. The counter after the expression too. -/
def _root_.Cxx.TExpr.numberExt (own : Bool) : Nat → Nat → TExpr → Nat × TExpr
  | 0, n, e => (n, e)
  | f + 1, n, e =>
    let go := TExpr.numberExt own f
    let arg := TExpr.numberExt true f
    let one (k : TExpr → TExpr) (a : TExpr) : Nat × TExpr := let (n, a) := go n a; (n, k a)
    let two (k : TExpr → TExpr → TExpr) (a b : TExpr) : Nat × TExpr :=
      let (n, a) := go n a; let (n, b) := go n b; (n, k a b)
    let three (k : TExpr → TExpr → TExpr → TExpr) (a b c : TExpr) : Nat × TExpr :=
      let (n, a) := go n a; let (n, b) := go n b; let (n, c) := go n c; (n, k a b c)
    match e with
    | .intLit .. | .floatLit .. | .strLit .. | .nullPtr | .memPtr _ | .var .. | .old | .rhs | .thisPtr | .zero _
    | .setDynamic .. | .setState .. | .done .. | .inherited .. | .typeInfo _ | .rethrow | .caught | .caughtValue _
    | .fullStart | .fullEnd | .endActive | .uninit _ | .padding _ | .fnAddr _ => (n, e)
    | .extend tmp g t a =>
      if own then let (n', a) := go (n + 1) a; (n', .extend ⟨n⟩ g t a)
      else one (.extend tmp g t) a
    | .load t a => one (.load t) a
    | .ucharValue a => one .ucharValue a
    | .decay ty a => one (.decay ty) a
    | .dtorCall c f a v => one (fun a => .dtorCall c f a v) a
    | .pseudoDtor t g a => one (.pseudoDtor t g) a
    | .intConv b a => one (.intConv b) a
    | .ptrToBool a => one .ptrToBool a
    | .floatConv b b' a => one (.floatConv b b') a
    | .fneg b a => one (.fneg b) a
    | .farith op b x y s => two (fun x y => .farith op b x y s) x y
    | .fcmp op b x y s => two (fun x y => .fcmp op b x y s) x y
    | .arith op b x y s => two (fun x y => .arith op b x y s) x y
    | .cmp op b x y s => two (fun x y => .cmp op b x y s) x y
    | .ptrAdd t sub x y s => two (fun x y => .ptrAdd t sub x y s) x y
    | .ptrDiff x y s => two (fun x y => .ptrDiff x y s) x y
    | .ptrCmp op x y s => two (fun x y => .ptrCmp op x y s) x y
    | .memPtrCmp ne k x y s => two (fun x y => .memPtrCmp ne k x y s) x y
    | .neg b a => one (.neg b) a
    | .bitNot b a => one (.bitNot b) a
    | .logNot a => one .logNot a
    | .shift l b x y => two (.shift l b) x y
    | .index t first x y => two (.index t first) x y
    | .logAnd x y => two .logAnd x y
    | .logOr x y => two .logOr x y
    | .cond l c x y => three (.cond l) c x y
    | .assign t l r => two (.assign t) l r
    | .compound t l r nv => three (.compound t) l r nv
    | .postIncr t l nv => two (.postIncr t) l nv
    | .deref a => one .deref a
    | .refGlv a => one .refGlv a
    | .addr a => one .addr a
    -- [expr.call]/7: each argument initializes a parameter
    | .call fn args s => let (n, args) := numberAll arg n args; (n, .call fn args s)
    | .callPtr t p args s =>
      let (n, p) := go n p
      let (n, args) := numberAll arg n args
      (n, .callPtr t p args s)
    | .mcall c fn obj args first s v =>
      let (n, obj) := go n obj
      let (n, args) := numberAll arg n args
      (n, .mcall c fn obj args first s v)
    | .ctor c k args s => let (n, args) := numberAll arg n args; (n, .ctor c k args s)
    | .inherit c k args s omits full sub =>
      let (n, args) := numberAll arg n args
      let (n, full) := numberInits go n full
      let (n, sub) := numberInits go n sub
      (n, .inherit c k args s omits full sub)
    | .comma x y => two .comma x y
    | .enumConv b r a => one (.enumConv b r) a
    | .temp t a => one (.temp t) a
    | .constObj a => one .constObj a
    | .member c k a => one (.member c k) a
    | .build t inits => let (n, inits) := numberInits go n inits; (n, .build t inits)
    | .placementNew t c p z inits f d =>
      let (n, p) := go n p
      let (n, inits) := numberInits go n inits
      (n, .placementNew t c p z inits f d)
    | .newObj t c z inits f d al nt o =>
      let (n, al) := match al with
        | some x => let (n, x) := go n x; (n, some x)
        | none => (n, none)
      let (n, nt) := match nt with
        | some x => let (n, x) := go n x; (n, some x)
        | none => (n, none)
      let (n, inits) := numberInits go n inits
      (n, .newObj t c z inits f d al nt o)
    | .deleteObj t dt p d => one (fun p => .deleteObj t dt p d) p
    | .newArray t c pl b m k z inits rz rest f d al nt o fb =>
      let (n, pl) := match pl with
        | some p => let (n, p) := go n p; (n, some p)
        | none => (n, none)
      let (n, b) := match b with
        | some x => let (n, x) := go n x; (n, some x)
        | none => (n, none)
      let (n, al) := match al with
        | some x => let (n, x) := go n x; (n, some x)
        | none => (n, none)
      let (n, nt) := match nt with
        | some x => let (n, x) := go n x; (n, some x)
        | none => (n, none)
      let (n, inits) := numberInits go n inits
      let (n, rest) := numberInits go n rest
      (n, .newArray t c pl b m k z inits rz rest f d al nt o fb)
    | .deleteArray t dt p d => one (fun p => .deleteArray t dt p d) p
    -- S67: as a call's, each argument initializes a parameter
    | .allocCall nw ar ps fn args s => let (n, args) := numberAll arg n args; (n, .allocCall nw ar ps fn args s)
    | .fromVoid t a => one (.fromVoid t) a
    | .memAccess c x y => two (.memAccess c) x y
    | .inThis p a => one (.inThis p) a
    | .activate ds a => one (.activate ds) a
    | .base c k a => one (.base c k) a
    | .upcast c k a => one (.upcast c k) a
    | .downcast c k a => one (.downcast c k) a
    | .downcastRef c k a => one (.downcastRef c k) a
    | .dynCast c t a => one (.dynCast c t) a
    | .dynCastRef c t a => one (.dynCastRef c t) a
    | .dynCheck c g a => one (.dynCheck c g) a
    | .typeidDyn c star a => one (.typeidDyn c star) a
    | .opCall rev a s => one (fun a => .opCall rev a s) a
    | .memPtrConv c k a => one (.memPtrConv c k) a
    | .memPtrCast c k a => one (.memPtrCast c k) a
    | .asBase a => one .asBase a
    | .target a => one .target a
    -- [except.throw]/3: the operand initializes the exception object
    | .throwE t a => let (n, a) := arg n a; (n, .throwE t a)

/-- `TExpr.numberExt` on the expressions of a statement and of the statements in it, in their order. -/
def _root_.Cxx.TStmt.numberExt : Nat → Nat → TStmt → Nat × TStmt
  | 0, n, s => (n, s)
  | f + 1, n, s =>
    let ex := TExpr.numberExt false 1000000
    let go := TStmt.numberExt f
    let stmts (n : Nat) (ss : List TStmt) : Nat × List TStmt :=
      ss.foldl (fun (n, out) s => let (n, s) := go n s; (n, out ++ [s])) (n, [])
    let opt (n : Nat) (o : Option TExpr) : Nat × Option TExpr :=
      match o with
      | some e => let (n, e) := ex n e; (n, some e)
      | none => (n, none)
    let optS (n : Nat) (o : Option TStmt) : Nat × Option TStmt :=
      match o with
      | some s => let (n, s) := go n s; (n, some s)
      | none => (n, none)
    match s with
    | .expr l e => let (n, e) := ex n e; (n, .expr l e)
    | .decl l id ty z is => let (n, is) := numberInits ex n is; (n, .decl l id ty z is)
    | .block ss => let (n, ss) := stmts n ss; (n, .block ss)
    | .group ss => let (n, ss) := stmts n ss; (n, .group ss)
    | .ifS c t e => let (n, c) := ex n c; let (n, t) := go n t; let (n, e) := optS n e; (n, .ifS c t e)
    | .whileS ds c b => let (n, ds) := stmts n ds; let (n, c) := ex n c; let (n, b) := go n b; (n, .whileS ds c b)
    | .doS b c => let (n, b) := go n b; let (n, c) := ex n c; (n, .doS b c)
    | .forS i ds c it b =>
      let (n, i) := optS n i; let (n, ds) := stmts n ds; let (n, c) := opt n c; let (n, it) := opt n it; let (n, b) := go n b
      (n, .forS i ds c it b)
    | .ret l e => let (n, e) := opt n e; (n, .ret l e)
    | .switchS c vs d b => let (n, c) := ex n c; let (n, b) := go n b; (n, .switchS c vs d b)
    | .caseL v b => let (n, b) := go n b; (n, .caseL v b)
    | .defaultL b => let (n, b) := go n b; (n, .defaultL b)
    | .brk | .cont | .nop | .staticInit .. => (n, s)
    | .tryS b hs =>
      let (n, b) := stmts n b
      let (n, hs) := hs.foldl (fun (n, out) h =>
        let (n, is) := numberInits ex n h.inits
        let (n, body) := stmts n h.body
        (n, out ++ [{ h with inits := is, body := body }])) (n, [])
      (n, .tryS b hs)

/-- S45: the temporaries of the program whose owner is a by-value parameter or the exception object (`ownedExtends`)
numbered from `n`, the number of temporaries semantic analysis named (`Env.nextTemp`), so that their IDs are
distinct from each other and from every declaration's: the analysis of an expression returns no `Env`, so it cannot
draw them from `Env.nextTemp` itself. No other ID changes, and a program without such a temporary is unchanged. -/
def numberExtends (n : Nat) (funs : List TFun) (globals : List TGlobal) : List TFun × List TGlobal :=
  let stmts (n : Nat) (ss : List TStmt) : Nat × List TStmt :=
    ss.foldl (fun (n, out) s => let (n, s) := TStmt.numberExt 1000000 n s; (n, out ++ [s])) (n, [])
  let ex := TExpr.numberExt false 1000000
  let (n, funs) := funs.foldl (fun (n, out) f =>
    let (n, vbody) := stmts n f.vbody
    let (n, body) := stmts n f.body
    let (n, vinits) := numberInits ex n f.vinits
    let (n, inits) := numberInits ex n f.inits
    let (n, finish) := numberInits ex n f.finish
    (n, out ++ [{ f with vbody := vbody, body := body, vinits := vinits, inits := inits, finish := finish }])) (n, [])
  let (_, globals) := globals.foldl (fun (n, out) g =>
    let (n, inits) := numberInits ex n g.inits
    (n, out ++ [{ g with inits := inits }])) (n, [])
  (funs, globals)

/-- The types of the `type_info` objects a typed expression names statically ([expr.typeid]/5, /6), in
the order they appear. -/
def _root_.Cxx.TExpr.typeInfoTys : Nat → TExpr → List Ty
  | 0, _ => []
  | fuel + 1, e => (match e with | .typeInfo t => [t] | _ => []) ++ e.kids.flatMap (TExpr.typeInfoTys fuel)

/-- For each `typeid` of a polymorphic glvalue in a typed expression ([expr.typeid]/4), whether its
operand is a possibly-parenthesized `*e` (/3). -/
def _root_.Cxx.TExpr.typeidDyns : Nat → TExpr → List Bool
  | 0, _ => []
  | fuel + 1, e => (match e with | .typeidDyn _ star _ => [star] | _ => []) ++ e.kids.flatMap (TExpr.typeidDyns fuel)

/-- The function whose body declares the local entity `w` (`Env.locals`). -/
def Env.localFnOf (env : Env) (w : LocalWhat) : Option Lookup.FunId :=
  (env.locals.find? (·.what == w)).map (·.fn)

/-- The distinct local entities of function `f` named `n`: the classes, enumerations and block variables
with static storage duration its body declares with that name, each once. -/
def Env.localsNamed (env : Env) (f : Lookup.FunId) (n : String) : List LocalWhat :=
  ((env.locals.filter fun l => l.fn == f && l.name == n).map (·.what)).eraseDups

/-- Whether class `c` is local ([class.local]/1): its declaration inhabits a block scope, or it is a
nested class of a local class; an unnamed class by the class its `classDecl` names as `outer`, or else by
the function body that declares it. -/
def Env.isLocalClass (env : Env) : Nat → ClassId → Bool
  | 0, _ => false
  | fuel + 1, c => match env.classKeys.get? c with
    | some (.named sc _) => sc != ⟨0⟩ && (env.nsOfScope sc).isNone
    | some (.member o _) => env.isLocalClass fuel o
    | some (.unnamed ev) => match env.log.lookup ev with
      | some (.classDecl _ _ _ (some o)) => env.isLocalClass fuel o
      | _ => (env.localFnOf (.cls c)).isSome
    | none => false

/-- The typedef name for linkage purposes of class `c` ([dcl.typedef]/4, `ClassInfo.linkName`). -/
def Env.classLink (env : Env) (c : ClassId) : Option String :=
  (env.classes.find? (·.id == c)).bind (·.linkName)

/-- The typedef name for linkage purposes of enumeration `e` ([dcl.typedef]/4, `EnumInfo.linkName`). -/
def Env.enumLink (env : Env) (e : EnumId) : Option String :=
  (env.enums.find? (·.id == e)).bind (·.linkName)

/-- The events of the first declarations of the unnamed classes and enumerations that are members of
class `o`: the `classDecl` events of unnamed classes whose `outer` is `o`, anonymous unions among them, and
the first events of the unnamed enumerations analysis met as members of `o` (`EnumInfo.outer`); without
those that have a typedef name for linkage purposes ([dcl.typedef]/4), which are named by it, as Clang
and GCC leave them out of the numbering (`struct S { struct { } m; typedef struct { } N; struct { } k; };`:
`N1SUt_E`, `N1S1NE`, `N1SUt0_E`). -/
def Env.unnamedOf (env : Env) (o : ClassId) : List Nat :=
  env.log.filterMap (fun (i, e) => match e with
    | .classDecl c n _ (some o') => if n == "" && o' == o && (env.classLink c).isNone then some i.val else none
    | _ => none) ++
  env.enums.filterMap fun ei =>
    if ei.outer == some o && ei.linkName.isNone then match env.enumKeys.get? ei.id with | some (.unnamed f) => some f.val | _ => none
    else none

/-- The number of the unnamed class or enumeration whose first declaration is the event `ev` among the
unnamed members of class `o` in lexical order (<unnamed-type-name>, Itanium C++ ABI 5.1.5.5: "n-2 for the
nth unnamed type (in lexical order)"; anonymous unions counted, as Clang and GCC count them): how many of
them are declared before it, by the events of the log, so it does not depend on the order of analysis. -/
def Env.unnamedIndex (env : Env) (o : ClassId) (ev : Nat) : Nat :=
  ((env.unnamedOf o).filter (· < ev)).length

/-- What the mangling of the names of the `type_info` objects knows of the program (`Mangle.Ctx`): each
class and enumeration by its key, each namespace by its key, `std` the namespace of the global namespace
of that name; a local class or enumeration by the function whose body declares it (`Env.locals`), its
encoding from that function's key in the table of functions (<local-name>, Itanium C++ ABI 5.1.7), an
unnamed member class or enumeration by its number in its class (<unnamed-type-name>, 5.1.5.5). The forms on
which Clang and GCC differ fail with the reason (MODEL.md 14): a local entity that shares its name with
another of its function (the <discriminator>: Clang numbers the entities in the order it mangles them,
counting block variables with static storage duration, GCC in lexical order, counting only types), the
local entities of a constructor or destructor (`C1`/`D1` against `C4`/`D4`), of a function of an unnamed
namespace (GCC's `L`) and of a function with internal linkage declared in a linkage-specification
(GCC's C language linkage), and an unnamed class or enumeration of a namespace or a block or within a
local class or a class of an unnamed namespace (Clang's `$_<n>`). -/
def Env.mangleCtx (env : Env) : Mangle.Ctx :=
  let parentOf (sc : Lookup.ScopeId) (what : String) : Except String Mangle.Parent :=
    if sc == ⟨0⟩ then pure .global else
    match env.nsOfScope sc with
    | some n => pure (.ns n)
    | none => .error s!"internal: a {what} of a block scope"
  -- [class.local]/1: a class or an enumeration of a block scope is named relative to its function
  let localParent (n : String) (w : LocalWhat) (what : String) : Except String Mangle.Parent :=
    match env.localFnOf w with
    | none => .error s!"internal: a local {what} without its function"
    | some f =>
      if (env.localsNamed f n).length == 1 then pure (.fn f)
      else .error s!"a local {what} whose function declares another local entity of its name (the discriminator, which Clang and GCC number differently)"
  let named (sc : Lookup.ScopeId) (n : String) (w : LocalWhat) (what : String) : Except String Mangle.Parent :=
    if sc == ⟨0⟩ || (env.nsOfScope sc).isSome then parentOf sc what else localParent n w what
  -- [dcl.typedef]/4: an unnamed class or enumeration with a typedef name for linkage purposes is named by
  -- it, at namespace scope by the scope of its innermost enclosing namespace, which it inhabits; a local
  -- one relative to its function, alone of the function's unnamed classes and enumerations with one
  -- (Clang numbers those together, in the order it mangles them, GCC by name)
  let linked (n : String) (w : LocalWhat) (sc : Lookup.ScopeId) (what : String) : Except String Mangle.Ent :=
    match env.localFnOf w with
    | some f =>
      if ((env.locals.filter fun l => l.fn == f && l.linked).map (·.what)).eraseDups.length != 1 then
        .error s!"a local unnamed {what} with a typedef name for linkage purposes whose function declares another unnamed class or enumeration with one (the discriminator: Clang numbers them together in the order it mangles them, GCC by name)"
      else do pure { name := n, parent := ← localParent n w what }
    | none => do pure { name := n, parent := ← parentOf sc what }
  let member (o : ClassId) (ev : Nat) (what : String) : Except String Mangle.Ent :=
    if env.isLocalClass 1000 o then .error s!"an unnamed {what} of a local class (Clang's `$_<n>` against GCC's `Ut_`)"
    -- [basic.link]/4: a class of an unnamed namespace has internal linkage
    else if env.internalNs 1000 (env.nsOfScope (env.classNs 1000 o)) then
      .error s!"an unnamed {what} of a class of an unnamed namespace (Clang's `$_<n>` against GCC's `Ut_`)"
    else pure { name := "", parent := .cls o, unnamed := some (env.unnamedIndex o ev) }
  { cls := fun c => match env.classKeys.get? c with
      | some (.named sc n) => do pure { name := n, parent := ← named sc n (.cls c) "class" }
      | some (.member o n) => pure { name := n, parent := .cls o }
      | some (.unnamed ev) => match env.log.lookup ev, env.classLink c with
        -- [dcl.typedef]/4: a member by its typedef name for linkage purposes, also of a local class or a
        -- class of an unnamed namespace (both compilers: `Z1fvEN1L1AE`, `N12_GLOBAL__N_11X1ME`)
        | some (.classDecl _ _ _ (some o)), some t => pure { name := t, parent := .cls o }
        | some (.classDecl _ _ _ (some o)), none => member o ev.val "class"
        | _, some t => linked t (.cls c) (((env.classes.find? (·.id == c)).map (·.nsScope)).getD ⟨0⟩) "class"
        | _, none => if (env.localFnOf (.cls c)).isSome then .error "an unnamed local class (Clang's `$_<n>` against GCC's `Ut_`)"
               else .error "an unnamed class of a namespace (Clang's `$_<n>` against GCC's `._anon_<n>`)"
      | none => .error "internal: a class without a key"
    enm := fun e => match env.enumKeys.get? e with
      | some (.named sc n) => do pure { name := n, parent := ← named sc n (.enm e) "enumeration" }
      | some (.member o n) => pure { name := n, parent := .cls o }
      | some (.unnamed ev) => match (env.enums.find? (·.id == e)).bind (·.outer), env.enumLink e with
        | some o, some t => pure { name := t, parent := .cls o }
        | some o, none => member o ev.val "enumeration"
        | none, some t => linked t (.enm e) (((env.enums.find? (·.id == e)).map (·.nsScope)).getD ⟨0⟩) "enumeration"
        | none, none => if (env.localFnOf (.enm e)).isSome then .error "an unnamed local enumeration (Clang's `$_<n>` against GCC's `Ut_`)"
                  else .error "an unnamed enumeration of a namespace (Clang's `$_<n>` against GCC's `Ue`)"
      | none => .error "internal: an enumeration without a key"
    ns := fun n => match env.nsKeys.get? n with
      | some (.named sc m) => do pure (some m, ← parentOf sc "namespace")
      | some (.unnamed sc) => do pure (none, ← parentOf sc "namespace")
      | none => .error "internal: a namespace without a key"
    isStd := fun n => env.nsKeys.get? n == some (.named ⟨0⟩ "std")
    -- the encoding of a function whose body declares a local entity (<encoding>, 5.1.2), from its key
    fn := fun f => match env.fns.get? f with
      | some (.free n ps cl ns) =>
        let sig := (env.funs.find? (·.2.fn == f)).map (·.2)
        let internal := (sig.map (·.internal)).getD false
        -- [basic.link]/4: a function of an unnamed namespace has internal linkage
        if internal && env.internalNs 1000 ns then
          .error "a local entity of a function of an unnamed namespace (GCC's encoding has `L`, Clang's not)"
        -- [dcl.link]/5: no language linkage for a function with internal linkage
        else if (sig.map (·.cSpec)).getD false then
          .error "a local entity of a function with internal linkage declared in a linkage-specification (Clang's encoding has `L` and the parameter types, GCC's neither)"
        -- a function with C language linkage ([dcl.link]/1) is not mangled (Itanium C++ ABI 5.1.2), its
        -- encoding its name alone, without a namespace or parameter types; `main`'s has no parameter types,
        -- as both compilers give them
        else if cl then pure { name := n, parent := .global, params := none }
        else pure { name := n, parent := (match ns with | some m => .ns m | none => .global),
                    params := if n == "main" && ns.isNone then none else some ps, internal := internal }
      | some (.method c n ps k rq _) => pure { name := n, parent := .cls c, params := some ps, isConst := k, refQual := rq }
      | some (.ctor ..) => .error "a local entity of a constructor (Clang's encoding has `C1`, GCC's `C4`)"
      | some (.dtor ..) => .error "a local entity of a destructor (Clang's encoding has `D1`, GCC's `D4`)"
      | none => .error "internal: a function without a key" }

/-- Whether the program analyzed so far has a `dynamic_cast` to a reference type that may throw
`std::bad_cast` ([expr.dynamic.cast]/10). -/
def needsBadCast (env : Env) (prog : Program) : Bool :=
  (programExprs (prog.funs ++ env.methods) prog.globals).any (TExpr.refCasts 1000000)

/-- The class `std::bad_cast` of the implementation's `<typeinfo>` (component 12), if the translation
unit has it, by its keys: the namespace `std` of the global namespace (`NsKey.named`, the scope its first
definition opened, which its `decl` event records) and the class `bad_cast` of that scope
(`ClassKey.named`); a program cannot declare either (`Parse.stdStop`). -/
def Env.badCastClass (env : Env) : Option ClassId := env.stdImplClass "bad_cast"

/-- The same for `std::bad_typeid` ([expr.typeid]/3). -/
def Env.badTypeidClass (env : Env) : Option ClassId := env.stdImplClass "bad_typeid"

/-- What is checked once the translation unit is complete, and the program it makes. -/
def finish (env : Env) (prog : Program) : Except Err Program := do
  let prog := { prog with funs := prog.funs.reverse, globals := prog.globals.reverse }
  let funs := prog.funs ++ env.methods.reverse
  -- [basic.start.main]/1: the program defines `main`, a function of the global namespace
  -- [basic.start.main]/3: main is the function of the global namespace; the name is not otherwise
  -- reserved
  let main := (env.funs.find? fun (n, sg) => n == "main" &&
    (match env.fns.get? sg.fn with | some (.free _ _ _ none) => true | _ => false)).map (·.2.fn)
  if !(main.any fun m => funs.any (·.fn == m)) then .error "no definition of 'main'"
  else
    -- [basic.def.odr]/12: every function that is odr-used is defined (no diagnostic is required; the reference gives one).
    -- S89: the functions odr-used are those named by the potentially evaluated expressions and conversions of the program's
    -- definitions, every one of them whether or not it is called, and of its variables' initializations, the destructors
    -- they potentially invoke (/9), and, closed under them, what the implicit definitions of the odr-used special members
    -- that are implicitly defined odr-use (`odrClosure`, MODEL.md 14's S89 [D]); before S89, every function named in any
    -- function body, implicit definitions included, and every user-provided destructor (false ill-formed reports)
    let explicitDefs := funs.filter fun f => !env.implicitDef f.fn
    -- the default arguments of functions that are not members ([dcl.fct.default]/9: potentially evaluated expressions, whether or
    -- not a call uses them) and the default member initializers ([class.mem.general]/15), whether or not a constructor uses them
    let defaults := env.funs.reverse.flatMap fun (_, sg) => sg.defaults.flatMap fun d => (d.map (·.odrFns env 1000000)).getD []
    let dmis := env.classes.reverse.flatMap fun ci => ci.members.flatMap fun m =>
      (m.dmi.map (·.flatMap (·.2.odrFns env 1000000))).getD []
    let roots := explicitDefs.flatMap (TFun.odrFns env) ++ prog.globals.flatMap (TGlobal.odrFns env) ++ defaults ++ dmis
    let used := odrClosure env.implicitUses 1000000 roots []
    let isDefined (f : Lookup.FunId) : Bool := match env.funs.find? (·.2.fn == f) with
      | some (_, s) => s.defined
      | none => env.defined.contains f || env.implicitDef f
    let isDtor (f : Lookup.FunId) : Bool := match env.fns.get? f with
      | some (.dtor _) => true
      | _ => false
    -- [dcl.constexpr]/1: a constexpr function is inline, a member function too (S51)
    let isInline (f : Lookup.FunId) : Bool := env.funs.any (fun (_, s) => s.fn == f && s.inline) || env.constexprFn f
    match (used.filter fun f => !isDefined f && !isDtor f).partition (!env.implFun ·) with
    -- [basic.def.odr]/13: a definition of an inline function odr-used is reachable from the end of the
    -- definition domain (a diagnostic is required)
    | (f :: _, _) =>
      if isInline f then .error s!"the inline function '{env.funName f}' is odr-used but not defined in the translation unit ([basic.def.odr]/13)"
      else .error s!"'{env.funName f}' is called but not defined"
    -- a function the implementation's headers declare and do not define (component 12): `type_info`'s
    -- members, which need the built-in hooks of `typeid`
    | ([], f :: _) =>
      let cls := (((env.fns.get? f).bind Lookup.Fun.cls?).bind fun k => (env.classes.find? (·.id == k)).map (·.name)).getD ""
      .error s!"a call of 'std::{cls}::{env.funName f}', a function of the implementation's library its headers do not define (it needs the built-in hooks of typeid), is not in the reference yet"
    | ([], []) =>
      -- [basic.def.odr]/8, /9: a destructor is odr-used where it is potentially invoked, and a virtual one that is not pure
      -- always ([class.dtor]/14: a pure virtual one through the destructors of the classes derived from it, MODEL.md 14's
      -- S89 [I]); only those need a definition (S89; before, every user-provided destructor)
      let vdtors := (env.classes.filter fun ci => ci.dtorVirtual && !ci.dtorPure).map (·.dtor)
      let used := odrClosure env.implicitUses 1000000 (used ++ vdtors) []
      match env.classes.find? fun ci => ci.userDtor && !env.defined.contains ci.dtor && used.contains ci.dtor with
      | some ci => .error s!"the destructor of '{ci.name}' is odr-used but not defined ([basic.def.odr]/9, /12)"
      | none =>
      -- [basic.def.odr]/8: a virtual member function is odr-used if it is not pure, so /12 needs its
      -- definition ([class.virtual]/12; no diagnostic is required, the reference gives one)
      match env.classes.findSome? fun ci => (ci.methods.find? fun m => m.virt && !m.pure && !env.defined.contains m.fn).map (ci, ·) with
      | some (ci, m) => .error s!"the virtual function '{ci.name}::{m.name}' is not pure and not defined"
      | none =>
      -- [basic.def.odr]/12: a static data member that is odr-used is defined (no diagnostic
      -- required; the reference gives one). One that is not has no object; the machine still
      -- gets a variable for it, which nothing observes.
      let undefined := env.classes.flatMap fun ci => (ci.statics.filter fun si =>
        !si.inline && !env.staticsDefined.contains si.id).map (ci, ·)
      -- [expr.const.init]/7: a constexpr variable is usable in constant expressions whatever its type
      let usable (id : VarId) : Bool := env.consts.vals.any (·.1 == .var id) || env.cxVars.contains id
      let odr := (funs.flatMap fun f => (f.vbody ++ f.body).flatMap (TStmt.odrUses usable 1000000) ++
          (f.vinits ++ f.inits).flatMap (·.2.odrUses usable 1000000 0)) ++
        prog.globals.flatMap fun g => g.inits.flatMap (·.2.odrUses usable 1000000 0)
      match undefined.find? fun (_, si) => odr.contains si.id with
      | some (ci, si) => .error s!"'{ci.name}::{si.name}' is odr-used but not defined"
      | none =>
        let prog := { prog with globals := prog.globals ++ (undefined.filter fun (p : ClassInfo × StaticInfo) => !p.2.hasInit).map fun (p : ClassInfo × StaticInfo) =>
          ({ id := .var p.2.id, ty := p.2.ty, inits := [], line := 0, constant := true } : TGlobal) }
        -- [class.dtor]/13: the plan of destruction of each class whose destructor is not trivial (`Env.dtorPlans`, S55:
        -- also the snapshot's at each point)
        let dtors := env.dtorPlans
        -- [class.virtual]/2: the final overriders in each polymorphic class, for the machine's
        -- virtual calls ([expr.call]/2): how far up the final overrider's object is from the object
        -- of the virtual function's class, and, for a covariant return type, the conversion of its
        -- result to the virtual function's return type ([class.virtual]/9, [expr.call]/5)
        -- (`Env.vtables`, S56: also the snapshot's at each point)
        let vtables := env.vtables
        -- [expr.dynamic.cast]/9: the base class subobjects of each polymorphic class, each once, with its
        -- class, its canonical path in a most derived object (through the index of a virtual base class
        -- after the members, `ClassInfo.vbasePath`) and whether it is a public base class subobject, by
        -- the path that gives most access ([class.paths]/1, `View.subAccess`; MODEL.md 14 [I])
        -- (`Env.dynClassOf`, which `Consts.dyn` also has at each class's closing brace)
        let view := env.view
        let dynClasses := env.dynTables
        -- [except.handle]/3: each class thrown, as an object or through a pointer, with its unambiguous
        -- public base classes: of each a single subobject ([class.member.lookup]/10), public by the path
        -- that gives most access ([class.paths]/1, `View.subAccess`), with a path of base-specifiers to it
        -- [expr.dynamic.cast]/10: a failed cast to a reference type throws an exception of a type that
        -- would match a handler of type std::bad_cast: the implementation throws a std::bad_cast,
        -- default-initialized (component 12), whose class its keys give, the implementation's <typeinfo>
        -- being in the translation unit by then (`translateWithLog`); its initialization, constructor and
        -- destructor are decided here, as for `throw std::bad_cast()` where nothing is accessible
        let badCast ← if !(programExprs funs prog.globals).any (TExpr.refCasts 1000000) then pure none else
          match env.badCastClass with
          | none => .error "internal: a dynamic_cast to a reference type without the implementation's std::bad_cast"
          | some bc => do
            let r ← elabExpr 1000 { env with access := [], subobject := none, line := 0 } (.throw (some (.valueInit false (.classT bc))))
            pure (some r.e)
        -- [expr.typeid]/3: the null pointer value as the operand of `*` in a `typeid` of a polymorphic
        -- glvalue throws an exception of a type that would match a handler of type std::bad_typeid: the
        -- implementation throws a std::bad_typeid, default-initialized, of its <typeinfo>, which /8 asks to
        -- be included before the typeid, decided as badCast is
        let dyns := (programExprs funs prog.globals).flatMap (TExpr.typeidDyns 1000000)
        let badTypeid ← if !dyns.any id then pure none else
          match env.badTypeidClass with
          | none => .error "internal: a typeid without the implementation's std::bad_typeid"
          | some bt => do
            let r ← elabExpr 1000 { env with access := [], subobject := none, line := 0 } (.throw (some (.valueInit false (.classT bt))))
            pure (some r.e)
        -- S64: [expr.new]/8: an array new-expression whose bound is not a core constant expression throws, for an invalid
        -- value, an exception of a type that would match a handler of type std::bad_array_new_length: the implementation
        -- throws a std::bad_array_new_length, value-initialized, of its <new> (component 12), decided as badCast is; without
        -- <new> nothing is thrown and an invalid value stops (DESIGN.md component 12)
        let badLength ← if !(programExprs funs prog.globals).any (TExpr.runtimeBounds 1000000) then pure none else
          match env.stdImplClass "bad_array_new_length" with
          | none => pure none
          | some bl => do
            let r ← elabExpr 1000 { env with access := [], subobject := none, line := 0 } (.throw (some (.valueInit false (.classT bl))))
            pure (some r.e)
        let exprs := programExprs funs prog.globals ++ badCast.toList ++ badTypeid.toList ++ badLength.toList
        let thrown := ((exprs.flatMap (TExpr.throws 1000000)).filterMap fun t => match t with
          | .classT k | .ptr _ (.classT k) => some k
          | _ => none).eraseDups
        let excClasses := thrown.map fun d =>
          ({ cls := d, bases := ((view.closure d).drop 1).filterMap fun b =>
              match view.subs d b with
              | [sb] => if view.subAccess d sb == some .pub then (view.path? d b).map (b, ·) else none
              | _ => none } : Catch.ExcClass)
        -- MODEL.md 9.1: an object with static storage duration that a constructor initializes
        -- dynamically, or an element of an array or a member of an aggregate that one does, has not begun
        -- its construction until then ([basic.life]/7, its note: before the dynamic initialization;
        -- [class.cdtor]/1), the constructor recording its states; [I] one initialized otherwise, or
        -- constant-initialized, is within its lifetime from the program's start, as
        -- [basic.start.static]/3's example reads a zero-initialized object before its dynamic
        -- initialization
        let globals := prog.globals.map fun g =>
          { g with unconstructed := if g.constant then [] else declUnconstructed g.inits }
        -- [expr.typeid]/1: the type_info objects, one for each cv-unqualified type a typeid names
        -- statically, and, with a typeid of a polymorphic glvalue, one for each polymorphic class; each
        -- with static storage duration, initialized before any other initialization (static
        -- initialization, [basic.start.static]/2), its name `name()` the Itanium C++ ABI's mangled name of
        -- the type (component 12), its record of the dynamic type std::type_info itself's (/1 allows a
        -- class derived from it, MODEL.md 14 [I]); never destroyed (/1: unspecified)
        let polys := if dyns.isEmpty then [] else (env.classes.filter (!·.virtuals.isEmpty)).map fun ci => Ty.classT ci.id
        let tys := ((programExprs funs prog.globals).flatMap (TExpr.typeInfoTys 1000000) ++ polys).eraseDups
        let typeInfos ← tys.mapM fun t => match Mangle.mangle env.mangleCtx t with
          | .ok n => pure (t, n)
          | .error why => .error s!"the name of the type_info object of a type with {why} is not in the reference yet"
        let tiGlobals ← if typeInfos.isEmpty then pure [] else
          match (env.stdImplClass "type_info").bind fun c => (env.classes.find? (·.id == c)).map (c, ·) with
          | none => .error "internal: a typeid without the implementation's std::type_info"
          | some (ti, ci) =>
            match ci.members.findIdx? (·.name == "__name") with
            | none => .error "internal: std::type_info without its name"
            | some k => pure (typeInfos.zipIdx.map fun ((_, n), i) =>
                ({ id := .typeInfo i, ty := .classT ti, line := 0, constant := true,
                   inits := [([], .setDynamic ti .constructed ci.owners),
                             ([k], .decay (.array true (.basic .char) (n.toUTF8.toList.length + 1)) (.strLit .char (n.toUTF8.toList.map (·.toNat) ++ [0]) none))] } : TGlobal))
        let globals := tiGlobals ++ globals
        -- [class.cdtor]/1: the classes of objects with a non-trivial constructor
        let nontrivialCtors := env.nontrivialCtors
        -- S45: fresh IDs for the temporaries parameters and exception objects own
        let (funs, globals) := numberExtends env.nextTemp funs globals
        -- S58: the constant mode's inputs at the end of translation, for [basic.start.term]/3 (`Env.termTables`)
        let done : Program :=
             { prog with funs := funs, layouts := env.layouts, dtors := dtors, functions := env.fns, main := main,
                         vars := env.vars, vtables := vtables, dynClasses := dynClasses, globals := globals,
                         nontrivialCtors := nontrivialCtors, excClasses := excClasses, nothrowFns := env.nothrowFns,
                         badCast := badCast, badTypeid := badTypeid, badArrayNewLength := badLength, typeInfos := typeInfos,
                         constDestruction := env.constDestruction, objAligns := env.objAligns,
                         vdeallocs := env.vdeallocs,
                         -- [expr.typeid]/1: a `type_info` object is an lvalue of type `const std::type_info`
                         constObjs := env.constObjs ++ typeInfos.zipIdx.map fun (_, i) => Obj.typeInfo i }
        pure (env.termTables done)

end Elab
end Cxx
