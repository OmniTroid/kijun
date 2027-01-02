import Cxx.Sema.Elab
/-! The abstract machine for the subset, in reference-execution mode (MODEL.md section 9).
Every operation the draft makes undefined stops the execution with the rule it violates. -/
namespace Cxx.Eval
open Elab (NotConstant Consts ConstQuery CVal couldOverlap buildZeroes)

/-- Pointer values, [basic.compound]/3. An object that is not an array element counts as
an array of one ([basic.compound]/3 with [expr.add]/4, note). -/
inductive Ptr where
  | null
  /-- Element `idx` (or one past the end if `idx = bound`) of the array at `path` in an allocation. -/
  | elem : Nat → List Nat → Nat → Nat → Ptr
  /-- The object at `path`, which is not an array element; `past` for one past it. -/
  | whole : Nat → List Nat → Bool → Ptr
  deriving BEq, Repr

/-- A scalar value: an integer by its value, a floating-point value by its encoding
(`FloatArith`), a pointer, or nothing. -/
inductive Val where
  | int : Int → Val
  | ptr : Ptr → Val
  | void : Val
  /-- A prvalue of class type: the values of its cells in order, `none` where an unsigned
  char member carries an erroneous value ([basic.indet]/2); S72: `some (.unset true)` where an unsigned char member or a
  union's member carries an indeterminate value (`copyCells`). -/
  /- S88 (MODEL.md 9.1's S88 [D]): and the padding states of the bytes of each union subobject of the value (the outermost ones,
  `unionRanges`), by their offsets from the value's first byte, as the object it was read from had them (`unionPads`: a union's
  implicit copy copies its object representation, [class.copy.ctor]/16, [class.copy.assign]/13); `none` where the producer has no
  source object (the machine's zero steps) or the unions' bytes are too many, and `storeVal` then makes the destination's whole
  range not known as before S88. -/
  | obj : List (Option Val) → Option (List (Nat × Nat × Repr.Pad)) → Val
  /-- S72 (MODEL.md 9.1's S72 [D]): a prvalue of an unsigned ordinary character type whose value is indeterminate (`true`)
  or erroneous (`false`), [basic.indet]/2: produced only where semantic analysis marked the evaluation (`TExpr.ucharValue`:
  `readCarry`, a call so marked), passed on by the conditionals and commas it marked too, and stored by an initialization
  or assignment as a cell without a value, marked indeterminate in `Alloc.indet` or not (`storeVal`). Every other use
  of it is undefined or erroneous (`unsetStop`). -/
  | unset : Bool → Val
  /-- A pointer to data member value: the class of its member, the path of the subobject it selects in
  an object of that class and the parts that relate the class to that of its type (`MemPtrV`), or
  `none`, the null member pointer value (`TExpr.memPtr`, MODEL.md 14). -/
  | memPtr : Option MemPtrV → Val
  /-- The record of the dynamic type of a subobject with a virtual table pointer of its own, in its
  first cell (`ClassLayout.vptr`): the class and the phase of its construction or destruction that
  the last step of a constructor or destructor recorded (`TExpr.setDynamic`, `DtorPlan.dynamic`),
  the path to this subobject from an object of that class, the canonical path in a most derived object
  of the class (through the index of a virtual base class after its members, `Layouts.ownersComplete`),
  and the path in the allocation of the object of that class whose constructor or destructor set it
  (MODEL.md 14 [I]: for one run as a base class subobject's, its subobject of the most derived object,
  as the Itanium construction virtual tables give a virtual base class subobject's way to it). A cell
  without a value records that the object is outside its lifetime and not under construction or
  destruction (MODEL.md 14). -/
  | dyn : Lookup.ClassId → DynPhase → List Nat → List Nat → Val
  /-- S92 (MODEL.md 9.1's S92 [D]): a pointer to function that points to the function `f` ([basic.compound]/3); the null
  pointer value of a pointer to function type is `ptr .null`, shared with object pointers (zero-initialization,
  [conv.ptr]/1, `nullptr` and the comparisons with it are theirs). No object: its bytes are opaque (the policy's S80 entry). -/
  | fn : Lookup.FunId → Val

/-- An lvalue: an object, by allocation and path. -/
structure Loc where
  alloc : Nat
  path : List Nat

structure Alloc where
  ty : Ty
  live : Bool
  /-- One cell per scalar; `none` is an uninitialized (erroneous) value, [basic.indet]/1. -/
  cells : Array (Option Val)
  /-- The object map's construction states (MODEL.md 9.1): the subobjects, by their canonical paths
  (`Layouts.canon`: one entry for a shared virtual base class subobject), whose state a step of semantic
  analysis set (`TExpr.setState`, `TFun.finish`, `DtorPlan`), the latest first. A subobject without
  one has the state its enclosing object's gives it (`stateOf`); none at all, the allocation's
  lifetime. Not a cell: layouts, `cellIndex` and the records of the dynamic type do not see it. -/
  states : List (List Nat × CState) := []
  /-- Its complete object is a const object whose initialization is complete ([basic.type.qualifier]/1,
  [dcl.type.cv]/4): one semantic analysis recorded as one (`Program.constObjs`, `TExpr.constObj`), set at the
  end of its initialization (`markConst`), or a string literal object ([lex.string]/1). -/
  const : Bool := false
  /-- S61: the subobjects, by their canonical paths, whose lifetime an explicit destructor call ([class.dtor]/16, /18) or a
  pseudo-destructor call ([expr.call]/4) ended while the allocation lives on (MODEL.md 9.1): an access through a glvalue to
  one or to a subobject of one is undefined ([basic.life]/8, `checkEnded`), a member function call for one too ([basic.life]/7),
  and so is a later destruction of one of class type ([class.dtor]/18, [basic.life]/11; `checkDestroyEnded`). A member of a
  union that was its active member gets none: its union has no active member instead (`endLifetime`, `endActive`). -/
  ended : List (List Nat) := []
  /-- S62: the places among `ended`, by their canonical paths, where a placement new-expression reused the storage and its
  initialization ended by an exception ([expr.new]/27): no object occupies them (MODEL.md 9.1), which the messages of
  `checkEnded` and `checkDestroyEnded` say ([basic.life]/11: "another object of the original type does not occupy that same
  storage location"). -/
  vacant : List (List Nat) := []
  /-- S62: the cells of objects a placement new-expression created, by their indices, that no initialization has written:
  the new object has dynamic storage duration ([expr.new]/10), so its bytes have indeterminate values ([basic.indet]/1;
  MODEL.md 9.1 [I], docs/UNCLEAR.md), whose reading is undefined ([basic.indet]/2). A cell not among them without a value has
  an erroneous value. -/
  indet : List Nat := []
  /-- S62: the complete object is a const object a placement new-expression created ([expr.new]/1's note), of dynamic storage
  duration ([expr.new]/10), not one of static or automatic storage duration ([basic.life]/12). -/
  constNew : Bool := false
  /-- S63: the allocation is the storage a non-placement new-expression obtained from the replaceable global allocation function
  `operator new(std::size_t)`, which the machine performs (DESIGN.md components 1 and 7): its object has dynamic storage
  duration ([expr.new]/10), is never destroyed implicitly ([basic.stc.dynamic.general]/1: by delete-expressions only; block
  exit, full-expressions and termination do not know the allocation), and its storage ends when a delete-expression
  deallocates it (`live` false, [basic.stc.dynamic.deallocation]/5), an allocation never reused (MODEL.md 9.1's S63 [D]). -/
  dynamic : Bool := false
  /-- S64: the allocation is the storage an array new-expression that is not an array placement new-expression obtained from
  `operator new[](std::size_t)` ([new.delete.array]/1, performed by the machine): its object is the array object of type
  "array of N T", N the bound's value at run time (`ty`, 0 for an array of no elements: no type of the language, an object
  only an array new-expression creates, [dcl.array]/1, [expr.new]/8; MODEL.md 9.1), which an array delete expression
  deletes and a single-object delete expression does not ([expr.delete]/2). -/
  arrayNew : Bool := false
  /-- S75: for an array new-expression's storage (`arrayNew`), the array allocation overhead the policy puts before its array
  object, `arrayCookie` of its element type when it was allocated (DESIGN.md component 1: the Itanium C++ ABI's array cookie,
  none unless the elements have a non-trivial destructor); 0 for every other allocation. The address of the array object's
  start is the allocation function's result plus it (`storageBaseAlign`). -/
  cookie : Nat := 0
  /-- S65: the storage an allocation function with an alignment parameter returned (`operator new(std::size_t,
  std::align_val_t)`, `operator new[](std::size_t, std::align_val_t)` and their nothrow forms, [new.delete.single]/1, /5), with
  the alignment value passed: a deallocation function without an alignment parameter, which every delete-expression of the
  subset selects ([expr.delete]/9: no type of the subset has new-extended alignment), is undefined for it ([new.delete.single]/11,
  [new.delete.array]/10, [structure.specifications]/3.4). -/
  align : Option Nat := none
  /-- S67: the storage a call of a replaceable allocation function by its operator-function-id returned (`TExpr.allocCall`,
  performed by the machine, DESIGN.md components 1 and 7; [new.delete.single]/1 to /3, [new.delete.array]/1 to /3): the size
  argument passed, and whether the function is `operator new[]`, so that a deallocation function of the other family is
  undefined for it ([new.delete.single]/10, [new.delete.array]/9). Objects created in it by placement new-expressions have
  dynamic storage duration ([expr.new]/10) and are never destroyed implicitly; its duration ends when a deallocation function
  deallocates it ([basic.stc.dynamic.deallocation]/5), and with it their lifetimes ([basic.life]/1.4). MODEL.md 9.1's S67 [D]. -/
  call : Option (Nat × Bool) := none
  /-- S67: the storage holds no object (`ty` is `void`, no cells): an allocation function call's until a placement
  new-expression creates its first object at its start, and again when that object's initialization ends by an exception.
  Which objects implicit object creation created in it ([intro.object]/13, /14, /16) is not chosen: every operation whose
  definedness depends on them stops (MODEL.md 9.4's S67 [I]). -/
  noObj : Bool := false
  /-- S67: a deallocation function called by its operator-function-id deallocated the storage (`live` false), not a
  delete-expression, for the messages of later uses ([basic.compound]/6). -/
  callFreed : Bool := false
  /-- S68: the objects in the storage of an allocation function call (`call`) are those implicit object creation created
  there ([intro.object]/13, /16), chosen at the first operation whose definedness depended on them (`implicitChoose`,
  MODEL.md 9.1's S68 [D], 9.4's S68 [I]): `ty` is "array of m T", the maximal array of the type of that operation that fits,
  its elements within their lifetime from the call on with indeterminate values ([basic.indet]/1). A placement
  new-expression of an element's type at the storage's start makes its object that element ([intro.object]/2). -/
  implicit : Bool := false
  /-- S68: the storage of this allocation function call's allocation holds, from a placement new-expression that created an
  object of another type at its start after the lifetime of the object there ended, the objects of the allocation `reusedBy`
  ([basic.life]/1.5: reused by an object not nested within it); this allocation's objects are outside their lifetime, and a
  pointer into them other than to the storage's start points to the object whose lifetime ended ([basic.life]/10: not
  transparently replaceable, /9). The pointer to the start designates what the later allocation holds there (`curAlloc`). -/
  reusedBy : Option Nat := none
  /-- S68: the allocation whose storage this one's object reused (`reusedBy`'s inverse): the same region of storage, for
  comparisons of pointers ([expr.eq]/4: the same address) and deallocation. -/
  reuses : Option Nat := none
  /-- S69: the allocation is the object a placement new-expression created in a region of the storage of another allocation, the
  storage root (an allocation that is no region itself), at a byte offset (MODEL.md 9.1's S69 [D]): an object of another type
  than the objects there, or at an offset no object of its type has, which transparently replaces none ([basic.life]/9). Its
  storage is that region, its size the object's; its storage duration dynamic ([expr.new]/10), ending when the root's storage is
  released ([basic.life]/2), no destructor run. Addresses are the root's: a pointer into it represents the address of the root's
  start plus the offset plus its offset in the object (`storageRoot`, `regionBase`, `ptrCmp`). -/
  region : Option (Nat × Nat) := none
  /-- S69: of a storage root, its region allocations (`region`), the latest first; they are released with it (`kill`). -/
  regions : List Nat := []
  /-- S69: the places among `ended`, by their canonical paths, whose lifetime ended because a placement new-expression's object
  reused their storage and is not nested within them ([basic.life]/2: "is reused by an object that is not nested within o",
  [intro.object]/3, /4): an access through a glvalue to one, or to an object within one, is undefined ([basic.life]/8;
  `checkEnded`), and so is an implicit destruction of one of class type ([basic.life]/11, [class.dtor]/18). -/
  reused : List (List Nat) := []
  /-- S69: those among `reused` whose storage was only partly reused: a subobject within its lifetime does not overlap the new
  object. Whether that subobject is still within its lifetime, its own storage not reused, is unclear (MODEL.md 9.1's S69 [I],
  docs/UNCLEAR.md): an access to it stops (`endedCase`). -/
  partly : List (List Nat) := []
  /-- S70: the allocation a call of the non-allocating `operator new(std::size_t, void*)` or `operator new[](std::size_t, void*)`
  by its operator-function-id returns a pointer to the start of (MODEL.md 9.1's S70 [D]), standing for the region of storage of
  its size argument at its pointer argument `p` (with `region`, `call` and `noObj` set: S69's region of a storage root, S68's
  storage whose objects implicit object creation chooses at the first operation whose definedness depends on them,
  [intro.object]/13, /14, /16): `(p, false)` before that choice; `(p, true)` once it chose the empty set, the pointer to its start
  then `p` ([new.delete.placement]/2: "Returns: ptr"; `canonStart`). Once it chose objects of a type, `none`, and the allocation
  is a region allocation holding them, as S69's. -/
  viewOf : Option (Ptr × Bool) := none
  /-- S76: the cells, by their indices, of objects implicit object creation by a call of a non-allocating form created over bytes
  whose values it does not know (MODEL.md 9.1's S76 [D], [I]): bytes with values, from which the created objects' values would
  come by one reading of [intro.object]/13 (their object representations, build order step 4) and be indeterminate by another
  (docs/UNCLEAR.md). Such a cell is also in `indet` and has no value; one that is not in `indet` too is no such cell, so every write
  that ends a cell's indeterminate value ends this mark as well, and one that makes a cell's value indeterminate again removes the
  mark (`storeVal`, `reusedAlloc`). A read of such a cell stops (`readAt`, `readCarry`, `reprStop`). -/
  repr : List Nat := []
  /-- S84: of the cells in `repr`, those whose bytes held the extra bits of a bit-field wider than its type after a store to it
  (`Repr.Pad.wideStore`) when implicit object creation created them (`createdWide`), so that a read of one names the case
  (`reprStop`); every write ends the mark (`writeRepr`). -/
  reprWide : List Nat := []
  /-- S71: the places among `ended`, by their canonical paths, of the subobjects of objects implicit object creation created
  that are not of implicit-lifetime types ([intro.object]/13's note: "Such operations do not start the lifetimes of subobjects of
  such objects that are not themselves of implicit-lifetime types"; MODEL.md 9.1's S71 [D]): their lifetime has not begun (no
  object of such a type is ever created implicitly, so under every choice of implicitly created objects), and until a placement
  new-expression creates an object there ([intro.object]/2, which removes the entry with `ended`'s), an access to one or to an
  object within one is undefined ([basic.life]/8), a member function call for one too ([basic.life]/7), and so is a destructor
  call. The outermost such subobjects only: those within them are outside their lifetime by `ended`'s prefix rule. -/
  unbegun : List (List Nat) := []
  /-- S71: pointer arithmetic, or a pointer into an element other than by the storage's start, used the array implicit object
  creation created here (`Alloc.implicit`; `markArith`): a pointer value other than the pointer to the storage's start may
  designate an element of the array, so the choice can no longer be revised (`implicitRevise`). -/
  arith : Bool := false
  /-- S71: the first element of the array implicit object creation created here (`Alloc.implicit`) is the object a placement
  new-expression created at the storage's start ([intro.object]/2: its corresponding direct subobject), for [expr.delete]/2
  (`implicitDeletePath`). -/
  placedFirst : Bool := false
  /-- S71: of the allocation function call's storage whose object of class type a placement new-expression created at its start,
  the allocation of the array that object is the first element of ([intro.object]/2, /13, /16), chosen at pointer arithmetic
  from it (`classAround`, MODEL.md 9.1's S71 [D]): its elements other than the first are that allocation's, the first is this
  allocation's object, so every pointer into it keeps its value. -/
  around : Option Nat := none
  /-- S71: the inverse of `around`: this allocation is the array whose first element is the object of that allocation, its own
  first element's cells unused (a pointer to it is that allocation's start, `aroundPtr`). -/
  aroundOf : Option Nat := none
  /-- S73: of the array implicit object creation created here (`Alloc.implicit`), how many of its elements the operations so far
  needed, through the pointers into it at its own level (`.elem a [] i m`): `j` for a pointer arithmetic result to element `j` or
  past the end ([expr.add]/4), `i + 1` for an indirection through a pointer to element `i` ([expr.unary.op]/1) (`markNeed`); for
  `kEmpty`'s answer on a later operation through another type (MODEL.md 9.4's S73 [I]). -/
  need : Nat := 0
  /-- S77: the alignment the alignment-specifiers of the variable whose storage this is give it (`Program.objAligns`), 0 for none:
  the policy aligns its start to the larger of it and its type's (`storageBaseAlign`, DESIGN.md component 1), as [dcl.align]/4
  requires and nothing more. Set with its other properties at the end of its initialization (`markConst`). -/
  declAlign : Nat := 0
  /-- S81: the state of the padding bits of its storage when it was obtained (MODEL.md 9.1's S81 [D]): zero for static storage
  duration ([basic.start.static]/2: zero-initialized, [dcl.init.general]/5: "its padding bits are initialized to zero bits"),
  erroneous for a variable or parameter with automatic storage duration and indeterminate for storage of dynamic storage duration
  a new-expression or an allocation function call obtained ([basic.indet]/1: "the bytes comprising the storage for the object have
  the following initial value"); not known (opaque) for every other allocation (temporaries, whose storage duration CWG1634 leaves
  open, the exception object, region allocations, the constant mode's; S85: but the result object of `Eval.constEvalObj`, which begins
with the state of the storage of the variable it stands for, `resultPad`). Padding retains it "until that value is replaced"
  ([basic.indet]/1) except where `pads` says otherwise. -/
  pad : Repr.Pad := .opaque
  /-- S81: the byte ranges `[lo, hi)` of its storage whose padding state changed since it was obtained, the latest first: zeroed
  by a zero-initialization (`padZero`), or not known where the machine cannot tell what replaced it (a union's active member
  changing, a copy of a union, which copies the object representation, [class.copy.ctor]/16, a placement new-expression reusing
  storage, a zero step of the machine that may or may not be a zero-initialization; `padUnknown`). -/
  pads : List (Nat × Nat × Repr.Pad) := []

/-- S67: the alignment the storage an allocation function without an alignment parameter returns has
([basic.stc.dynamic.allocation]/3: at least that of every object without new-extended alignment of the requested size, or no
larger for `operator new[]`): `__STDCPP_DEFAULT_NEW_ALIGNMENT__` ([cpp.predefined]), 16 on Clang's and GCC's x86-64 and
arm64 targets, a policy entry of DESIGN.md component 1; an allocation function with one gives at least that alignment
(`align`, the alignment argument, and never less than this). -/
def defaultNewAlignment : Nat := 16

/-- S67: the alignment the storage of an allocation function call guarantees: the default new alignment, or the alignment
argument if larger. -/
def Alloc.storageAlign (a : Alloc) : Nat := max defaultNewAlignment (a.align.getD 0)

/-- S65: whether a delete-expression of the subset may release the storage of the allocation: its deallocation function has no
alignment parameter ([expr.delete]/9), so the storage was returned by an allocation function without one
([new.delete.single]/11, [new.delete.array]/10). -/
def Alloc.deletable (a : Alloc) : Bool := a.align.isNone

/-- S65's message for a new-expression's exception path whose deallocation function has no alignment parameter on storage an
allocation function with one returned. -/
def excPathMissing : String :=
  "the deallocation function of the new-expression's exception path, which has no alignment parameter ([expr.new]/29, [expr.delete]/9), called for storage an allocation function with an alignment parameter returned"

/-- S78: [new.delete.single]/11's and [new.delete.array]/10's alignment precondition for a deallocation function a
delete-expression or a new-expression's exception path calls ([expr.delete]/9, /10; [expr.new]/29), passed the alignment
argument `passed` (`none`: the function has no alignment parameter), for storage an allocation function returned that was
passed the alignment argument `st` (`Alloc.align`): "If the alignment parameter is not present, ptr was returned by an
allocation function without an alignment parameter. If present, the alignment argument is equal to the alignment argument
passed to the allocation function that returned ptr" ([structure.specifications]/3.4: undefined where it fails). `none` where
it holds, else the message: `missing` for a function without one on storage with one (S65's messages, kept), otherwise of
`subject`. -/
def deallocAlignWhy (missing subject : String) : Option Nat → Option Nat → Option String
  | none, some _ => some missing
  | some x, none => some s!"{subject} is passed the alignment argument {x} ([expr.delete]/9, /10: the type has new-extended alignment), for storage an allocation function without an alignment parameter returned"
  | some x, some y => if x == y then none else
      some s!"{subject} is passed the alignment argument {x} ([expr.delete]/10: the alignment of the type of the deleted object), not the alignment argument {y} passed to the allocation function that returned the storage"
  | none, none => none

/-- S65: whether an alignment argument passed to one of <new>'s allocation functions is a valid alignment value
([new.delete.general]/1, [basic.align]/4: "Every alignment value shall be a non-negative integral power of two"; the valid
alignments the fundamental types' and an implementation-defined set: the policy's every power of two that std::size_t
represents, DESIGN.md component 1). -/
def validAlignment (x : Int) : Bool :=
  x > 0 && x < 2 ^ 64 && (x.toNat &&& (x.toNat - 1)) == 0

/-- An exception in flight ([except.throw]): where the search for a handler ended, at the throw
(`raise`), and how far the stack is unwound on the way there ([except.ctor]). `guard` is the guard that
receives it (`Guard`), `none` for the program itself, where no handler was found; the objects of the
frames at call depth `depth` and deeper are destroyed on the way (`unwinds`); `term` is the situation in
which the guard invokes `std::terminate` instead of a handler getting control. -/
structure Unwind where
  guard : Option Nat
  depth : Nat
  term : Option String

/-- Why an execution stopped, or an exception in flight. -/
inductive Stop where
  | undefined : String → Stop        -- an operation with undefined behavior
  | erroneous : String → Stop        -- an operation with erroneous behavior ([intro.abstract]/6: may terminate)
  | unspecified : String → Stop      -- a result the draft leaves unspecified that the executor does not choose
  | limit : String → Stop            -- a policy limit
  | internal : String → Stop
  /-- An exception thrown and not yet handled: the allocation of its exception object ([except.throw]/3)
  and where it goes. Not an error: the cleanup points destroy objects on its way ([except.ctor]) and the
  try block of the handler the search found gives it control ([except.handle]). -/
  | thrown : Nat → Unwind → Stop
  /-- `std::terminate` invoked ([except.terminate]), in the situation the message names. -/
  | terminate : String → Stop
  /-- An execution that reaches what the reference does not model yet. -/
  | notYet : String → Stop
  /-- In the constant mode (S52): the evaluation is not a core constant expression, by the rule of [expr.const.core]/2
  it meets (`NotConstant`), or not in the reference yet (`NotConstant.stops`). -/
  | notConst : NotConstant → Stop

/-- What ends the search for a handler ([except.handle]), newest first in `State.guards`, each with an
identity (its position from the bottom of the stack): a try block whose compound-statement control is
in, with the types of its handlers ([except.throw]/2: the most recently entered and not yet exited);
the body of a function with a non-throwing exception specification at a call depth, and whether its own
objects are destroyed before `std::terminate` (/7, `TFun.nothrow`); the initialization of a non-block
variable ([basic.start.dynamic]/8); the initialization of a handler's variable, which the exception
handling mechanism invokes ([except.throw]/9), at a call depth. -/
inductive Guard where
  | tryB : Nat → List (Option Ty) → Guard
  | nothrow : Nat → Nat → Bool → Guard
  | init : Nat → Guard
  | mechanism : Nat → Nat → Guard

/-- The machine's constant mode (S52, DESIGN.md component 7, MODEL.md 9.2): an evaluation as a core constant expression
at a point of semantic analysis (`constEvalCall`), where each bullet of [expr.const.core]/2 is a check at the step that
meets it. What it knows of the objects whose lifetime did not begin within the evaluation (`Consts`), what an invocation
of each function meets (`Env.callWhy`), which variables are not usable in constant expressions, and the policy's limits:
the depth of constexpr invocations and the full-expressions evaluated ([implimits]). -/
structure ConstMode where
  consts : Consts
  callWhy : Lookup.FunId → Bool → NotConstant
  notUsable : Lookup.VarId → Bool
  depth : Nat
  steps : Nat

/-- In the constant mode (S52, S53): an object whose lifetime did not begin within the evaluation, the evaluation's
allocation for it, whether it is usable in constant expressions, and whether it has static storage duration (for the
boundary, `CRoot.obj`). -/
structure OutsideObj where
  obj : Obj
  alloc : Nat
  usable : Bool
  static : Bool
  /-- S56: an id-expression of the evaluation named it (`outsideVar` from a name, not from a pointer value's root): one not
  usable in constant expressions then has a constexpr-unknown dynamic type by /9's letter; one reached only through a
  pointer value or a reference usable in constant expressions is read as such too (S50's [I], `dynUnknownVia`). -/
  named : Bool := false

/-- In the constant mode (S53): a string literal object of the evaluation ([lex.string]/9), its allocation, element type
and code units, and whether a pointer value from outside the evaluation designates it (`CRoot.str`, whose evaluation of
the string-literal constant evaluation does not record: MODEL.md 9.2 [I]), or an evaluation of a string-literal within
the evaluation created it, one object per evaluation (`outside` false). -/
structure ConstStr where
  alloc : Nat
  basic : Basic
  units : List Nat
  outside : Bool
  /-- S54: the evaluation of a string-literal it is the object of, as `CRoot.str` records it (`some k`: one allocation per
  identity in an evaluation, `constStr`); `none` for one evaluated within the evaluation. -/
  ev : Option Nat := none

structure State where
  allocs : Array Alloc := #[]
  /-- The object of each variable with static storage duration and of each temporary bound to a
  reference with static storage duration: one allocation for the program. -/
  globals : List (Obj × Nat) := []
  steps : Nat := 0
  stepLimit : Nat := 50000000
  /-- String literal objects created so far: element type, code units, allocation. -/
  strings : List (Basic × List Nat × Nat) := []
  /-- Bytes written by the program, newest first. -/
  output : List UInt8 := []
  /-- While jumping to a label of a switch: the case value sought, or `none` for default. -/
  seek : Option (Option Int) := none
  /-- Scalars read and written by the evaluations in progress, by (allocation, cell),
  for [intro.execution]/10. -/
  reads : List (Nat × Nat) := []
  writes : List (Nat × Nat) := []
  /-- Temporaries of the full-expression being evaluated. -/
  temps : List Nat := []
  /-- The temporaries a reference extends whose declaration's initialization is under way (`TExpr.extend`),
  newest first, which that declaration owns ([class.temporary]/6, /11). -/
  extended : List Nat := []
  /-- Those of each variable with static storage duration, by the time of its initialization, for the order of
  their destruction (newest first, [class.temporary]/11, [basic.start.term]/4). -/
  extendedBy : List (Obj × List Nat) := []
  /-- S57: the allocation of each temporary with static storage duration a reference extends, by its object
  (`Obj.temp`), for [basic.start.term]/3 (`Program.constDestruction`). -/
  staticTemps : List (Obj × Nat) := []
  /-- The temporaries a reference member of an object that is not a variable extends, by the object's allocation,
  newest first (S45, [class.temporary]/6): a parameter whose lifetime ends when its function exits (each such
  parameter has an entry, in the order of their construction, newest first; [expr.call]/7) and an exception object
  ([except.throw]/3), destroyed just after their owner ([class.temporary]/11). A parameter destroyed at the end of
  the full-expression has its temporaries just after it among the full-expression's instead (`temps`). -/
  ownedBy : List (Nat × List Nat) := []
  /-- For each parameter whose lifetime ends when its function exits, the number of the full-expression's temporaries
  (`temps`) when its initialization completed (S46): an exception that ends it gives it to the full-expression there,
  so that the stack unwinding destroys it with them "in the reverse order of the completion of their construction"
  ([except.ctor]/2; `unwindParams`). -/
  paramPos : List (Nat × Nat) := []
  /-- The block variables with static storage duration (`TGlobal.block`) whose initialization is under
  way, those initialized, and those whose destruction has begun ([stmt.dcl]/3, /4,
  [basic.start.term]/5). -/
  staticBusy : List Obj := []
  staticDone : List Obj := []
  staticGone : List Obj := []
  /-- The objects with static storage duration in the order of their deemed construction, newest first:
  the program's in the order of their definitions, a block variable when its initialization completes,
  destroyed in the reverse order ([basic.start.term]/4); and whether that destruction has begun. -/
  constructed : List Nat := []
  terminating : Bool := false
  /-- S58, S59: the allocations of the objects with static storage duration found to have constant destruction
  ([basic.start.term]/3, [expr.const.defns]/3) outside `Program.constDestruction`: those constructed before termination,
  decided at its start (`termFound`), and (S59) those whose construction completed during it, each decided when its
  initialization completes (MODEL.md 9.2's S59 [I]). -/
  termFoundL : List Nat := []
  /-- The machine is performing the constant initializations ([basic.start.static]/2) at the program's start: their
  values are those of constant expressions, whose evaluation treats every object whose lifetime did not begin within
  it as within its lifetime ([expr.const.core]/9: "a specific instance of that object ... whose lifetime and that of
  all subobjects ... includes the entire constant evaluation"), so the checks of the construction states and records
  of the dynamic type ([class.cdtor]/1, /3, [conv.ptr]/3, [basic.life]/7, /8), which describe the program's
  execution, are not made (S46; before, `const B& r = d;` or `int* q = &d.m;` for a `d` with a non-trivial
  constructor was called undefined). Semantic analysis classifies an initialization as constant only if constant
  evaluation finds no undefined operation in it. -/
  constPhase : Bool := false
  layouts : Layouts := {}
  target : Target := {}
  /-- The guards of the search for a handler, newest first (`Guard`). -/
  guards : List Guard := []
  /-- The exception objects of the active handlers, the most recently activated first: the first is
  the currently handled exception ([except.handle]/9, /10). -/
  caught : List Nat := []
  /-- For each initialization of an object by a list in progress, newest first: its subobjects known to
  be initialized whose initialization completed (`TExpr.done`), the last completed first, with their
  types and whether each is destroyed as a complete object ([except.ctor]/3). -/
  known : List (List (Loc × Ty × Bool)) := []
  /-- The constant mode, if the machine runs in it (S52). -/
  cmode : Option ConstMode := none
  /-- In the constant mode: the full-expressions evaluated so far ([implimits]). -/
  cexprs : Nat := 0
  /-- In the constant mode: the objects whose lifetime did not begin within the evaluation that it names (variables, and
  temporaries references extend), each an allocation made the first time ([expr.const.core]/9: "a specific instance of
  that object ... whose lifetime ... includes the entire constant evaluation"), and whether it is usable in constant
  expressions, its values then those `Consts.vals` has (S52). -/
  outside : List OutsideObj := []
  /-- In the constant mode: the string literal objects of the evaluation (S53, `ConstStr`). -/
  cstrs : List ConstStr := []
  /-- In the constant mode: the allocations of the temporaries the temporary materialization conversion created within
  the evaluation (`TExpr.temp`), and of those a reference extends (`TExpr.extend`), for the boundary (S53). -/
  ctemps : List Nat := []
  cextends : List Nat := []
  /-- In the constant mode (S55): the result object of the class prvalue evaluated (`constEvalObj`), when it is a variable's
  object or a temporary's a reference extends, whose initialization this is: the object, whether it has static storage
  duration, and the allocation the evaluation made for it, whose lifetime begins within the evaluation. A name of the
  object in its own initializer designates it (`outsideVarF`), and the boundary gives a pointer into it as one into that
  object (`resultAt`). -/
  cresult : Option (Obj × Bool × Nat) := none
  /-- In the constant mode (S56, MODEL.md 9.2's S56 [D]): the `type_info` objects `typeid` designates, one per type, each an
  allocation made the first time ([expr.typeid]/1: an object with static storage duration, whose lifetime did not begin
  within the evaluation), which the boundary gives as `CRoot.typeInfo` of its type. -/
  ctinfos : List (Ty × Nat) := []
  /-- In the constant mode (S56): for each reference not usable in constant expressions whose lifetime did not begin within
  the evaluation, the unspecified object of the referenced type it is treated as binding to ([expr.const.core]/9: "whose
  lifetime and that of all subobjects includes the entire constant evaluation and whose dynamic type is constexpr-unknown"),
  an allocation made the first time the reference is read (`unspecObj`); its reads, modifications and address comparisons,
  and results pointing into it, are `NotConstant.unknownRef`, as constant evaluation says of the reference (S41). -/
  cunspec : List (Obj × Nat) := []

/-- The machine's monad. A stop keeps the state reached, so the output written before it
survives ([intro.abstract]/8: the observable behavior up to that point). -/
abbrev M := EStateM Stop State

def stop {α : Type} (s : Stop) : M α := throw s

/-- The outcome of `m`: its value, or why it stopped, with the state it reached. -/
def attempt {α : Type} (m : M α) : M (Except Stop α) :=
  tryCatch (do pure (.ok (← m))) (fun e => pure (.error e))

/-- Whether an execution that stopped with `e` destroys the objects of a frame at call depth `d` on its
way: an exception in flight whose unwinding reaches that frame ([except.ctor]/1, /2). -/
def unwinds (d : Nat) : Stop → Bool
  | .thrown _ u => d ≥ u.depth
  | _ => false

/-- Runs `m` with the guard `mk g` on top of the stack, `g` its identity: the outcome of `m`, the guard
removed whatever it is. -/
def guarded {α : Type} (mk : Nat → Guard) (m : M α) : M (Nat × Except Stop α) := do
  let saved := (← get).guards
  let g := saved.length
  modify fun s => { s with guards := mk g :: saved }
  let r ← attempt m
  modify fun s => { s with guards := saved }
  pure (g, r)
def ub {α : Type} (rule msg : String) : M α := stop (.undefined s!"{msg} {rule}")

/-- In the constant mode: the evaluation is not a core constant expression, by the rule `r` (S52). -/
def notConst {α : Type} (r : NotConstant) : M α := stop (.notConst r)

/-- Whether the machine runs in the constant mode (S52). -/
def inConst : M Bool := do pure (← get).cmode.isSome

/-- In the constant mode, whether the allocation is that of an object whose lifetime did not begin within the
evaluation, and if so whether it is usable in constant expressions (S52). -/
def outsideOf (a : Nat) : M (Option (Obj × Bool)) := do
  pure (((← get).outside.find? (·.alloc == a)).map fun x => (x.obj, x.usable))

/-- In the constant mode (S56), whether the dynamic type of the object in allocation `a` is constexpr-unknown
([expr.const.core]/9): an object whose lifetime did not begin within the evaluation that is not usable in constant
expressions, or the unspecified object a reference not usable is treated as binding to; `some true` where /9's letter
makes it so (an id-expression of the evaluation named the object, or the reference), `some false` for an object reached
only through a pointer value or a reference usable in constant expressions (S50's [I], read as constexpr-unknown too). -/
def dynUnknownAt (a : Nat) : M (Option Bool) := do
  let s ← get
  if s.cunspec.any (·.2 == a) then return some true
  match s.outside.find? (·.alloc == a) with
  | some x => pure (if x.usable then none else some x.named)
  | none => pure none

/-- [expr.const.core]/2 (S52): "an lvalue-to-rvalue conversion unless it is applied to ... a non-volatile glvalue that
refers to an object that is usable in constant expressions, or a non-volatile glvalue of literal type that refers to a
non-volatile object whose lifetime began within the evaluation of E": in the constant mode, a read of an object whose
lifetime did not begin within the evaluation and that is not usable in constant expressions; a reference that is not is
treated as binding to an unspecified object (/9), a temporary not usable is not of a const-qualified type
([expr.const.init]/8). -/
def checkConstRead (l : Loc) (refTy : Bool) : M Unit := do
  -- S56: the unspecified object a reference not usable is treated as binding to
  if (← get).cunspec.any (·.2 == l.alloc) then notConst .unknownRef
  match ← outsideOf l.alloc with
  | some (o, false) => notConst (if refTy then .unknownRef else match o with
    | .temp _ => .readTemp
    | _ => .read)
  | _ => pure ()

def tick : M Unit := do
  let s ← get
  if s.steps ≥ s.stepLimit then stop (.limit "step limit exceeded")
  else set { s with steps := s.steps + 1, reads := [], writes := [] }

def zeroOf : Ty → Val
  | .ptr .. | .ref .. => .ptr .null
  | .memPtr .. => .memPtr none    -- the null member pointer value ([dcl.init.general]/5)
  | .basic .nullptrT => .ptr .null
  | _ => .int 0

/-- The cells of a zero-initialized object ([dcl.init.general]/5): every scalar zero; in a union
the first member zero-initialized and active, the others without a value (the record of the
active member is the union's first cell). -/
def zeroListS (L : Layouts) : Nat → Bool → Ty → List (Option Val)
  | 0, _, _ => []
  | fuel + 1, _, .array _ e n => (List.replicate n (zeroListS L fuel false e)).flatten
  | fuel + 1, nv, .classT id => match L.cls? id with
    | some c =>
      if c.isUnion then
        match c.members with
        | [] => [none]
        | m :: ms => some (.int 0) :: zeroListS L fuel false m ++ (ms.flatMap (L.cellTypes ·)).map fun _ => none
      -- zero-initialization does not begin the lifetime of an object: no dynamic type yet; a base
      -- class subobject's non-virtual part, and a most derived object's virtual base class
      -- subobjects too ([dcl.init.general]/5)
      else (if c.vptr then [none] else []) ++ (c.members.zipIdx.flatMap fun (t, k) =>
          if k < c.bases then (if c.isVirtualSlot k then [] else zeroListS L fuel true t) else zeroListS L fuel false t) ++
        (if nv then [] else c.vbases.flatMap fun v => zeroListS L fuel true (.classT v))
    | none => []
  | _ + 1, _, t => [some (zeroOf t)]

/-- The cells of a zero-initialized object that is a most derived object. -/
def zeroList (L : Layouts) (fuel : Nat) (t : Ty) : List (Option Val) := zeroListS L fuel false t

/-- The cells of a zero-initialized object, and of one not initialized. -/
def zeroCells (L : Layouts) (ty : Ty) : Array (Option Val) := (zeroList L 1000 ty).toArray
def noCells (L : Layouts) (ty : Ty) : Array (Option Val) := Array.replicate (L.cellCount ty) none

/-- The cells starting at `i` replaced by a value. -/
def place (cells : Array (Option Val)) (i : Nat) : Val → Array (Option Val)
  | .obj cs _ => cs.zipIdx.foldl (fun a (x, k) => a.set! (i + k) (cellOf x)) cells
  -- S72: an indeterminate or erroneous value is a cell without one (`storeVal` keeps the mark)
  | .unset _ => cells.set! i none
  | v => cells.set! i (some v)
where
  /-- S72: an indeterminate value carried by a copy (`some (.unset true)`) is a cell without a value. -/
  cellOf : Option Val → Option Val
    | some (.unset _) => none
    | x => x

def allocRaw (ty : Ty) (cells : Array (Option Val)) : M Nat := do
  let s ← get
  let a : Alloc := { ty := ty, live := true, cells := cells }
  set { s with allocs := s.allocs.push a }
  pure s.allocs.size

/-- A new object. In the constant mode an object of class type created within the evaluation is an allocation as any other
(S53; before, its creation stopped here, S52): what its initialization and destruction invoke is checked where the machine
meets it, a constructor (`ctorInto`, `inheritInto`, `inheritedInto`), the record of a dynamic type (`.setDynamic`), a
destructor that is not trivial (`destroyAll`), each not in the reference yet (slice 3 of CLAUDE.md "Next"). -/
def alloc (ty : Ty) (cells : Array (Option Val)) : M Nat := allocRaw ty cells

/-- In the constant mode (S56): the unspecified object of type `t` the reference `o`, not usable in constant expressions
and whose lifetime did not begin within the evaluation, is treated as binding to ([expr.const.core]/9), one per reference
(`State.cunspec`); not in the reference yet for a class with a virtual base class, whose virtual base class subobjects'
places depend on the dynamic type, which is constexpr-unknown. -/
def unspecObj (o : Obj) (t : Ty) : M Nat := do
  match (← get).cunspec.lookup o with
  | some a => pure a
  | none =>
    let L := (← get).layouts
    let vb : Bool := match t with
      | .classT k => (L.cls? k).any (!·.vbases.isEmpty)
      | _ => false
    if vb then
      notConst (.notYet "the unspecified object of a class with a virtual base class that a reference not usable in constant expressions is treated as binding to")
    let a ← allocRaw t (noCells L t)
    modify fun s => { s with cunspec := (o, a) :: s.cunspec }
    pure a

/-- A new object holding a value. -/
def allocVal (ty : Ty) (v : Val) : M Nat := do
  let L := (← get).layouts
  alloc ty (place (noCells L ty) 0 v)

/-- S69: a region allocation's storage ends with its storage root's (`killOne`). -/
def killRegion (arr : Array Alloc) (j : Nat) : Array Alloc :=
  match arr[j]? with
  | some b => arr.set! j { b with live := false }
  | none => arr

def killOne (arr : Array Alloc) (i : Nat) : Array Alloc :=
  match arr[i]? with
  | some a =>
    -- S69: the region allocations of a storage root end with its storage ([basic.life]/2, `Alloc.regions`)
    let arr' := a.regions.foldl killRegion (arr.set! i { a with live := false })
    -- S71: the array an object at the start of an allocation function call's storage is the first element of (`Alloc.around`)
    match a.around with
    | some b => killRegion arr' b
    | none => arr'
  | none => arr

def kill (ids : List Nat) : M Unit :=
  modify fun s => { s with allocs := ids.foldl killOne s.allocs }

/-- Runs a full-expression and returns its value with the temporaries it created, newest
first, which the caller destroys ([class.temporary]/4). -/
def withTemps {α : Type} (m : M α) : M (α × List Nat) := do
  let outer := (← get).temps
  modify fun s => { s with temps := [] }
  let r ← m
  let made := (← get).temps
  modify fun s => { s with temps := outer }
  pure (r, made)

def getAlloc (i : Nat) : M Alloc := do
  match (← get).allocs[i]? with
  | some a => pure a
  | none => stop (.internal "bad allocation")

/-- S81: whether the machine knows the padding state of allocation `a`'s storage (`Alloc.pad`, `Alloc.pads`; MODEL.md 9.1's S81 [D]):
not where an object in it ended its lifetime (`Alloc.ended`: a destructor or pseudo-destructor call, a reuse, an exception leaving a
placement new-expression's initialization, a subobject implicit object creation did not begin), whose storage's bytes the draft
does not settle (S80's ended-storage question, docs/UNCLEAR.md), nor where a part of it is vacant (`Alloc.vacant`) or reused
(`Alloc.reused`, `Alloc.partly`), nor for the allocations of S68, S70 and S71 that stand for storage of others: an allocation function
call's storage a placement new-expression reused at its start (`Alloc.reuses`, `Alloc.reusedBy`), a non-allocating call's region
until implicit object creation chose objects there (`Alloc.viewOf`, which then holds none or is the created objects' allocation),
S71's array around an object at such storage's start and that object (`Alloc.around`, `Alloc.aroundOf`, whose bytes are one
allocation's cells seen as two). A storage root's region allocations (`Alloc.regions`) leave it known: one whose object overlaps
an object of the root ended it (S69's `endOverlapping`), one within an array of unsigned char providing storage ended its elements
(S80's [I]), and one a non-allocating call's region stands for changes no byte until implicit object creation chooses (S70).
S84: a region allocation (`Alloc.region`; before S84 never known) has a padding state of its own, by its own offsets: not known when
it is made (`Alloc.pad` opaque), known per range from then on where the machine sets it (`setPads`: a value-initialization's zero
padding, `padMark`; the padding implicit object creation gives the objects it creates, `viewChoose`). -/
def padKnown (a : Alloc) : Bool :=
  a.ended.isEmpty && a.vacant.isEmpty && a.reused.isEmpty && a.partly.isEmpty && a.unbegun.isEmpty &&
    a.reuses.isNone && a.reusedBy.isNone && a.viewOf.isNone && a.around.isNone && a.aroundOf.isNone

/-- S81: the padding state of byte `x` of allocation `a`'s storage: the latest range of `Alloc.pads` holding it, else the state the
storage had when obtained (`Alloc.pad`); opaque where the machine does not know it (`padKnown`). -/
def padAt (a : Alloc) (x : Nat) : Repr.Pad :=
  if !padKnown a then .opaque
  else match a.pads.find? (fun (lo, hi, _) => lo ≤ x && x < hi) with
    | some (_, _, p) => p
    | none => a.pad

/-- S84: the padding state of byte `x` (an offset in the storage root's storage) of the storage root `root` whose family of
allocations (`rootFamily`, with their indices) is `fam`, from the allocation of the family that holds it: the newest region allocation
whose storage holds the byte and whose padding state is known (`padKnown`, its storage not ended), by its own offsets; else the
root's (`padAt`). A region allocation whose object ended its lifetime (by a later creation, a destructor or pseudo-destructor call)
is passed over, and so is the root where an object of it ended: their bytes' states are not known, or another allocation of the
family holds them. Without region allocations the root's `padAt` (`Formal/CreatedPad.lean`'s `familyPadAt_root`). -/
def familyPadAt (t : Target) (L : Layouts) (root : Alloc) (fam : List (Nat × Alloc)) (x : Nat) : Repr.Pad :=
  let holds : List (Nat × Alloc × Nat) := fam.filterMap fun (i, b) => match b.region with
    | some (_, o) => if b.live && padKnown b && o ≤ x && x < o + (L.sizeAlign t b.ty).1 then some (i, b, x - o) else none
    | none => none
  match holds.foldl (fun (acc : Option (Nat × Alloc × Nat)) h => match acc with
      | some a => if a.1 < h.1 then some h else some a
      | none => some h) none with
  | some (_, b, y) => padAt b y
  | none => padAt root x

/-- S81: the padding state of the bytes `[lo, hi)` of allocation `i`'s storage becomes `p`. -/
def setPads (i lo hi : Nat) (p : Repr.Pad) : M Unit := do
  if hi ≤ lo then return
  let al ← getAlloc i
  modify fun s => { s with allocs := s.allocs.set! i { al with pads := (lo, hi, p) :: al.pads } }

/-- S81: whether every byte of `[lo, hi)` of `a`'s storage has zero padding bits (`padAt`; beyond 65536 bytes a sufficient test:
the storage's when obtained, and every later range overlapping them, zero). -/
def padAllZero (a : Alloc) (lo hi : Nat) : Bool :=
  if hi - lo ≤ 65536 then (List.range (hi - lo)).all fun k => padAt a (lo + k) == .zero
  else padKnown a && a.pad == .zero && a.pads.all fun (l, h, p) => p == .zero || h ≤ lo || hi ≤ l

/-- S81: the padding state after a step of the machine over the bytes `[lo, hi)` of allocation `i` that may or may not be a
zero-initialization ([dcl.init.general]/5: "its padding bits are initialized to zero bits"): padding that was zero stays zero, any
other becomes not known. S83 (MODEL.md 9.1's S83 [D]): since semantic analysis marks every zero-initialization the draft performs
(`TExpr.padding true`), only the machine's own steps whose padding the draft's initialization does not settle remained here. S87
(MODEL.md 9.1's S87 [D]): the union steps are gone from it (the zero-initialization before an aggregate initialization, whose union
members' initialization from `{}`, [dcl.init.aggr]/6, performs no zero-initialization of the union, S81's `trickPad`; the member the
machine's zero step made active, replaced in an initialization, `setActive`'s `init`; a folded form's union without an active member,
`endActive`'s `fold`: each now keeps the padding state), so it remains only for a folded form's padding bits where the constant mode
does not give them (`PadStep.maybeZero`, `padMark`). -/
def padMaybeZero (i lo hi : Nat) : M Unit := do
  let al ← getAlloc i
  if padAllZero al lo hi then return
  setPads i lo hi .opaque

/-- The complete object of allocation `a` is a const object from now on, its initialization complete
([dcl.type.cv]/4; [class.ctor.general]/4: after the constructor of the most derived object ends). -/
def setConst (a : Nat) : M Unit := do
  let al ← getAlloc a
  modify fun s => { s with allocs := s.allocs.set! a { al with const := true } }

/-- `setConst` for the object `o` if semantic analysis recorded it as a const object (`Program.constObjs`); S77: and the alignment
its alignment-specifiers give it (`Program.objAligns`, `Alloc.declAlign`). -/
def markConst (prog : Program) (o : Obj) (a : Nat) : M Unit := do
  if let some n := prog.objAligns.lookup o then
    let al ← getAlloc a
    modify fun s => { s with allocs := s.allocs.set! a { al with declAlign := n } }
  if prog.constObjs.contains o then setConst a else pure ()

/-- S64: the machine's capacity for an array new-expression's array object, in scalars (cells): a larger one is a limit of
the executor, never attempted (DESIGN.md component 1), though its size is within the implementation-defined maximum of
[implimits]. -/
def newArrayCellLimit : Nat := 1048576

/-- S64: the implementation-defined maximum size of an allocated object ([expr.new]/8, [implimits]; DESIGN.md component 1): the
largest `std::ptrdiff_t` (LP64), so that every difference of pointers into one array object is representable
([expr.add]/5). -/
def maxObjectSize : Nat := 9223372036854775807

/-- S65, S66: whether an array new-expression whose bound's value is invalid has the null pointer value, no allocation function
being called ([expr.new]/8.2.1): its allocation function has a non-throwing exception specification, a nothrow form (the
argument of `const std::nothrow_t&`, `ntE`) or the non-allocating form `operator new[](std::size_t, void*)` (the placement
argument, `pl`; [new.delete.placement]/5's `noexcept`); otherwise it throws std::bad_array_new_length. -/
def nullOnInvalid {α : Type} (ntE pl : Option α) : Bool := ntE.isSome || pl.isSome

/-- S64: whether the value `x` of an array new-expression's bound evaluated at run time, before its conversion to
std::size_t, is valid for elements of `size` bytes and a new-initializer providing for `k` elements ([expr.new]/8): not less
than zero, the size of the allocated object not over the implementation-defined maximum (`maxObjectSize`), no more
initializers than elements. -/
def newArrayValid (x : Int) (size k : Nat) : Bool :=
  !(x < 0 || x.toNat * size > maxObjectSize || k > x.toNat)

/-- S68: the allocation that holds what is now at the start of the storage of allocation `a` (`Alloc.reusedBy`, followed). -/
def curAlloc (a : Nat) : M Nat := do
  let rec go : Nat → Nat → M Nat
    | 0, a => pure a
    | f + 1, a => do
      match (← getAlloc a).reusedBy with
      | some b => go f b
      | none => pure a
  go 1000 a

/-- S69: the storage root of allocation `a` and the byte offset of `a`'s storage in it (`Alloc.region`); an allocation that is
no region is its own root, at offset 0. -/
def regionBase (a : Nat) : M (Nat × Nat) := do
  match (← getAlloc a).region with
  | some (r, off) => pure (r, off)
  | none => pure (a, 0)

/-- S68: the first allocation of the storage of allocation `a` (`Alloc.reuses`, followed back): two allocations with one are
one region of storage. -/
def storageRoot (a : Nat) : M Nat := do
  let rec go : Nat → Nat → M Nat
    | 0, a => pure a
    | f + 1, a => do
      match (← getAlloc a).reuses with
      | some b => go f b
      | none => pure a
  -- S69: a region allocation's storage root (`Alloc.region`)
  match (← getAlloc a).region with
  | some (r, _) => pure r
  | none => go 1000 a

/-- S67: the stop for an operation on storage an allocation function call returned that holds no object (`Alloc.noObj`): which
objects the call implicitly created there, and which of them its pointer points to, is chosen only if that gives the program
defined behavior ([intro.object]/13, /14, /16), which the machine does not decide (MODEL.md 9.4's S67 [I]): never undefined. -/
def noObjStop {α : Type} : M α :=
  stop (.notYet "an access to, or a conversion or arithmetic of a pointer into, storage an allocation function returned that holds no object a new-expression created, whose objects implicit object creation chooses ([intro.object]/13, /14, /16), is not in the reference yet")

/-- [basic.life]/7, [basic.compound]/6: access outside the lifetime is undefined. -/
def liveAlloc (i : Nat) : M Alloc := do
  let a0 ← getAlloc i
  -- S69: a region allocation (`Alloc.region`) ends with its storage root's storage, whose kind the message names
  let a ← match a0.region, a0.live with
    | some (r, _), false => do pure { (← getAlloc r) with live := false, reusedBy := none }
    | _, _ => pure a0
  -- S71: the array whose first element an allocation function call's object is (`Alloc.aroundOf`) ends with that storage
  let a ← match a.aroundOf, a.live with
    | some r, false => do pure { (← getAlloc r) with live := false, reusedBy := none }
    | _, _ => pure a
  -- S67: storage an allocation function call returned that holds no object (`Alloc.noObj`): what an access finds there
  -- depends on implicit object creation's choice
  if a.live then (if a.noObj then noObjStop else pure a)
  -- S68: storage a placement new-expression reused for an object of another type after the lifetime of the object there ended
  -- (`Alloc.reusedBy`): a pointer or glvalue to that object, or to one of its subobjects, does not refer to the new object
  -- ([basic.life]/10: not transparently replaceable); unless the storage has been deallocated since
  else if a.reusedBy.isSome && !(← getAlloc (← curAlloc i)).callFreed then
    ub "[basic.life]/7, /8" "use of an object whose storage a placement new-expression reused for an object of another type after its lifetime ended: a pointer or glvalue to it does not refer to the new object, which does not transparently replace it ([basic.life]/9, /10)"
  else if a.reusedBy.isSome then
    ub "[basic.compound]/6, [basic.life]/8" "use of an object whose storage a call of a deallocation function deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation"
  -- S63: storage a delete-expression deallocated: a pointer value into it is not valid in the context of a later evaluation,
  -- an indirection through it undefined ([basic.compound]/6), and the object's lifetime has ended ([basic.life]/1.4)
  -- S67: storage a deallocation function called by its operator-function-id deallocated
  else if a.callFreed then
    ub "[basic.compound]/6, [basic.life]/8" "use of an object whose storage a call of a deallocation function deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation"
  else if a.dynamic then
    ub "[basic.compound]/6, [basic.life]/8" "use of an object whose storage a delete-expression deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation"
  else ub "[basic.life]" "use of an object outside its lifetime"

/-- The type without its cv-qualifications, for similarity ([conv.qual]/2). -/
def unqual : Ty → Ty
  | .ptr _ t => .ptr false (unqual t)
  | .array _ t n => .array false (unqual t) n
  | .ref _ t rv => .ref false (unqual t) rv
  | t => t

/-- The subobjects of a standard-layout class object that are pointer-interconvertible with it
([basic.compound]/7): each of its base class subobjects and its first non-static data member,
unless that is a bit-field, which has no address ([class.bit]/3). -/
def interKids (c : ClassLayout) : List Nat :=
  let first := c.bases
  List.range c.bases ++
  (if first < c.members.length && (c.widths.getD first none).isNone then [first] else [])

/-- The objects pointer-interconvertible with the one at `path` ([basic.compound]/4): a union
object and each of its members; a standard-layout class object, its base class subobject and its
first non-static data member; transitively. A bit-field has no address ([class.bit]/3). -/
def interconvertible (L : Layouts) (root : Ty) (path : List Nat) : List (List Nat) :=
  let rec up : Nat → List Nat → List Nat
    | 0, p => p
    | f + 1, p =>
      match p.reverse with
      | k :: pre =>
        match L.typeAt root pre.reverse with
        | .classT id => match L.cls? id with
          | some c => if c.isUnion || (c.standardLayout && (interKids c).contains k) then up f pre.reverse else p
          | none => p
        | _ => p
      | _ => p
  let rec down : Nat → List Nat → List (List Nat)
    | 0, p => [p]
    | f + 1, p =>
      match L.typeAt root p with
      | .classT id =>
        match L.cls? id with
        | some c =>
          if c.isUnion then
            p :: ((List.range c.members.length).filter (fun k => (c.widths.getD k none).isNone)).flatMap fun k => down f (p ++ [k])
          else if c.standardLayout then p :: (interKids c).flatMap fun k => down f (p ++ [k])
          else [p]
        | none => [p]
      | _ => [p]
  down 1000 (up path.length path)

/-- S73: the paths, in an object of type `root`, of the objects at its start a pointer to its start can point to (MODEL.md 9.1's
S73 [D]): the object itself, the objects pointer-interconvertible with one of these ([basic.compound]/7), and the first element of
an array among them, which is not pointer-interconvertible with the array but has its address ([basic.compound]/3; [intro.object]/14's
"suitable created object" may be such a subobject, MODEL.md 9.4's S71 [I]), transitively, in that order. For the
objects implicit object creation created at the start of an allocation function call's storage (S68's `resolveAt0`, `fromVoid`,
`startForArith`, S71's `implicitRevise`): before S73 only the object, the first element of an array object and the objects
pointer-interconvertible with that, which this list begins with (`Formal/ImplicitRest.lean`'s `startObjs_find_old`). A path may
occur twice; only the first occurrence is ever found (`find?`). -/
def startObjs (L : Layouts) (root : Ty) : List (List Nat) :=
  let rec go : Nat → List Nat → List (List Nat)
    | 0, _ => []
    | f + 1, p =>
      -- `p` is the object or an array's first element, which no object it is a subobject of is pointer-interconvertible with,
      -- so its interconvertible objects are those within it, `p` first
      let here := interconvertible L root p
      here ++ here.flatMap fun q => match L.typeAt root q with
        | .array .. => go f (q ++ [0])
        | _ => []
  go 8 []

/-- S84: whether the object at `q` of allocation `al` lies within the active member of every union on its path (`unionSteps`: the
union's record, its first cell, holds the member's index and is not indeterminate, [class.union.general]/2). A member of a union that
is not its active member, or of a union implicit object creation created, which begins no member's lifetime (MODEL.md 9.4's S69
[I]), is no object a pointer converted from `void*` points to ([expr.static.cast]/12: "an object b ... that is
pointer-interconvertible with a"; [intro.object]/1: such a member is created when it becomes active), so the finds of the objects at
the start of an allocation function call's storage (`resolveAt0`, `fromVoid`) pass over it, and the pointer keeps pointing to the
object it pointed to (before S84 such a member was found, and a read through `char` or `unsigned char` of the enclosing object called
undefined by `implicitActive`). -/
def activeAlong (L : Layouts) (al : Alloc) (q : List Nat) : Bool :=
  (L.unionSteps al.ty [] q).all fun (u, j) =>
    let ci := L.cellIndex al.ty u
    !al.indet.contains ci && (match al.cells[ci]? with | some (some (.int v)) => v == Int.ofNat j | _ => false)

/-- S70: the types [basic.lval]/11 lets a glvalue of access an object of any type through: `char` and `unsigned char` (its
third bullet; `std::byte` is outside the subset). Not `signed char` ([basic.fundamental]/1 makes it a signed integer type, which
the bullet does not name; before S70 `isCharTy` included it). -/
def accessChar : Ty → Bool
  | .basic .char | .basic .uchar => true
  | _ => false

/-- S70: the narrow character types ([basic.fundamental]/7: `char`, `signed char`, `unsigned char`, `char8_t`), whose object
representation is their value representation, one byte in which each bit pattern represents a distinct value: the value an
access through `char` or `unsigned char` reads of such an object is the value of that type whose representation is the
object's ([basic.fundamental]/3, /6, /7, /9), so no object representation needs to be modelled for it. -/
def narrowCharB : Basic → Bool
  | .char | .schar | .uchar | .char8 => true
  | _ => false

/-- S70: [basic.fundamental]/2: the signed or unsigned integer type corresponding to a standard integer type (`char`, which is
neither, [basic.fundamental]/7, corresponds to none: MODEL.md 9.1's S70 [I], docs/UNCLEAR.md). -/
def correspondingB : Basic → Option Basic
  | .schar => some .uchar | .uchar => some .schar | .short => some .ushort | .ushort => some .short
  | .int => some .uint | .uint => some .int | .long => some .ulong | .ulong => some .long
  | .llong => some .ullong | .ullong => some .llong
  | _ => none

/-- S70: how an access through a glvalue of the scalar type `tref` to an object of the scalar type `tobj` stands by
[basic.lval]/11 ([defns.access]: a read or a modification). -/
inductive TypeAccess where
  /-- `tref` similar to `tobj` ([conv.qual]/2): the object's value, unchanged. -/
  | same
  /-- `tref` the signed or unsigned type corresponding to `tobj`, or `char` or `unsigned char` with `tobj` a narrow character
  type: type-accessible, and the value read is the one of `tref` with the object's representation, the value written the one
  of `tobj` with the glvalue's value's representation (`accessValue`). -/
  | value
  /-- `tref` `char` or `unsigned char` and `tobj` another type: type-accessible, an access to the object representation, which
  the machine does not model (build order step 4): a stop. -/
  | repr
  /-- Not type-accessible: undefined. -/
  | bad
  deriving DecidableEq, Repr

/-- S70: [basic.lval]/11 for an access through a glvalue of the scalar type `tref` to an object of the scalar type `tobj`:
"An object of dynamic type T_obj is type-accessible through a glvalue of type T_ref if T_ref is similar ([conv.qual]) to: T_obj,
a type that is the signed or unsigned type corresponding to T_obj, or a char, unsigned char, or std::byte type". -/
def typeAccess (tref tobj : Ty) : TypeAccess :=
  if Overload.similar (unqual tref) (unqual tobj) then .same
  else match unqual tref, unqual tobj with
    | .basic r, .basic o =>
      if correspondingB o == some r then .value
      else if accessChar (.basic r) then (if narrowCharB o then .value else .repr)
      else .bad
    | r, _ => if accessChar r then .repr else .bad

/-- S70: the value of type `to` with the representation the value `v` of type `fr` has, for `typeAccess`'s `.value` cases: by
[basic.fundamental]/3 (a value of a signed integer type and the value of the corresponding unsigned type congruent to it modulo
2^N have the same representation, N the width both have, /2) and /6, /7, /9 (`char` and `char8_t` represent each value as their
underlying types do, and every type involved has width 8): the value of `to` congruent to `v` modulo 2^N (`convertInt`). Every
other value unchanged. -/
def accessValue (t : Target) (fr to : Ty) (v : Val) : Val :=
  match unqual fr, unqual to, v with
  | .basic f, .basic o, .int x => if f == o then v else .int (convertInt t o x)
  | _, _, v => v

/-! S68: implicit object creation in the storage an allocation function call returned ([intro.object]/13, /14, /16), chosen at
the first operation whose definedness depends on the objects created (MODEL.md 9.1's S68 [D], 9.4's S68 [I]). -/

/-- S68: whether implicit object creation creating an object of type `ty` ([intro.object]/13) starts the lifetime of it and of
each of its subobjects, so that the machine's object, all of whose subobjects are within their lifetime, is the one created: an
implicit-lifetime type ([basic.types.general]/8: a scalar type, an array type, an implicit-lifetime class, [class.prop]/8,
`ClassLayout.implicitLifetime`) whose subobjects are all of such types (/13's note: "Such operations do not start the lifetimes
of subobjects of such objects that are not themselves of implicit-lifetime types"), without a reference member (not an object,
[dcl.ref]/1, which no initialization binds) and without a record of the dynamic type (an implicit-lifetime class is neither
polymorphic nor has a virtual base class: its default and copy constructors and its destructor would not be trivial,
[class.default.ctor]/3, [class.copy.ctor]/11, and it would not be an aggregate, [dcl.init.aggr]/1; checked, `dynamic`). -/
def createsAlive (L : Layouts) : Nat → Ty → Bool
  | 0, _ => false
  | f + 1, .array _ e _ => createsAlive L f e
  | f + 1, .classT id => match L.cls? id with
    | some c => c.implicitLifetime && !c.dynamic && c.members.all (createsAlive L f)
    | none => false
  | _, .ref .. | _, .basic .void | _, .func .. => false
  | _, _ => true

/-- S71: whether `ty` is an implicit-lifetime type ([basic.types.general]/8: "Scalar types, implicit-lifetime class types,
array types, and cv-qualified versions of these types"; [class.prop]/8, `ClassLayout.implicitLifetime`). -/
def implicitLifetimeTy (L : Layouts) (ty : Ty) : Bool :=
  match unqual ty with
  | .array .. => true
  | .classT id => ((L.cls? id).map (·.implicitLifetime)).getD false
  | .ref .. | .basic .void | .func .. => false
  | _ => true

/-- S71: implicit object creation creating an object of the implicit-lifetime type `ty` ([intro.object]/13) as the machine
represents it (MODEL.md 9.1's S71 [D]): `some ps`, the paths relative to it of its outermost subobjects that are not of
implicit-lifetime types, whose lifetimes the creation does not start (/13's note), and of its reference members, which are no
objects and whose lifetimes begin only when their initialization completes ([basic.life]/3), which none performs; every other
subobject's lifetime started; not below a union (whose members' lifetimes implicit object creation does not begin, MODEL.md
9.4's S69 [I]). `none` where the machine cannot represent the object: a class with a record of the dynamic type (an
implicit-lifetime class is not dynamic, checked), a class without a layout, `void` or a function type. -/
def unbegunPaths (L : Layouts) : Nat → Ty → Option (List (List Nat))
  | 0, _ => none
  | f + 1, .array _ e n =>
    if implicitLifetimeTy L e then
      match unbegunPaths L f e with
      | some [] => some []
      | some ps => some ((List.range n).flatMap fun j => ps.map (j :: ·))
      | none => none
    else some ((List.range n).map fun j => [j])
  | f + 1, .classT id => match L.cls? id with
    | some c =>
      if !c.implicitLifetime || c.dynamic then none
      else if c.isUnion then some []
      else
        Option.map List.flatten (((List.range c.members.length).zip c.members).mapM (fun (k, t) =>
          if implicitLifetimeTy L t then (unbegunPaths L f t).map (·.map (k :: ·)) else some [[k]]))
    | none => none
  | _, .ref .. | _, .basic .void | _, .func .. => none
  | _, _ => some []

/-- S71: the canonical paths, in an array of `m` elements whose element type has the subobjects `ps` whose lifetimes implicit
object creation does not start (`unbegunPaths`), of those subobjects of the elements from `from` on. -/
def unbegunIn (ps : List (List Nat)) (lo m : Nat) : List (List Nat) :=
  (List.range' lo (m - lo)).flatMap fun j => ps.map (j :: ·)

/-- S71: the per-element paths `unbegunPaths` gives the elements of an array of `ty` that implicit object creation creates
(MODEL.md 9.1's S71 [D]): for an implicit-lifetime type its own; for a class that is not an implicit-lifetime class, the element
itself, its lifetime not begun ([basic.types.general]/8: an array type is an implicit-lifetime type whatever its element type);
`none` where neither (a reference member, or no object type). -/
def elemUnbegun (L : Layouts) (ty : Ty) : Option (List (List Nat)) :=
  if implicitLifetimeTy L ty then unbegunPaths L 1000 (unqual ty)
  else match unqual ty with
    | .classT _ => some [[]]
    | _ => none

/-- S68: the pointer to the start of the storage of an allocation function call whose object a placement new-expression of
another type replaced (`Alloc.reusedBy`) as a pointer to the start of what is there now: the address, which the object's
type at use decides (`resolveAt`). Every other pointer unchanged. -/
def canonStart (p : Ptr) : M Ptr := do
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    -- S70: the start of the region of a call of a non-allocating form whose implicit object creation chose the empty set:
    -- its pointer argument ([new.delete.placement]/2)
    if let some (q, true) := al.viewOf then return q
    if al.reusedBy.isSome then pure (.whole (← curAlloc a) [] false) else pure p
  | _ => pure p

/-- S68: the types of an object of type `ty` and of its subobjects, without cv-qualification, each integer type as its signed
counterpart ([basic.lval]/11: an object is type-accessible through the signed or unsigned type corresponding to its type). -/
def subTypes (L : Layouts) : Nat → Ty → List Ty
  | 0, _ => []
  | f + 1, ty =>
    let norm : Ty → Ty
      | .basic .uint => .basic .int | .basic .ushort => .basic .short | .basic .ulong => .basic .long
      | .basic .ullong => .basic .llong | .basic .uchar => .basic .schar | t => unqual t
    norm ty :: match ty with
      | .array _ e _ => subTypes L f e
      | .classT id => match L.cls? id with
        | some c => c.members.flatMap (subTypes L f)
        | none => []
      | _ => []

/-- S68: an object of type `here` at the start of storage an allocation function call returned, within its lifetime, and an
access through a glvalue of type `ty` there, are such that no object of a type `ty` is type-accessible through is within its
lifetime at that address, whatever objects implicit object creation created ([intro.object]/13): two objects with overlapping
lifetimes have one address only if one is nested within the other or one is a subobject of zero size ([intro.object]/9), so an
object of such a type would be `here`, one of its subobjects or one it is nested within, of which none is of a type related to
`ty` (neither type is that of a subobject of the other, nor its signed or unsigned counterpart, [basic.lval]/11) and none of
zero size (no empty class), and `ty` is not `char` or `unsigned char`, through which an object's representation is accessed
([basic.lval]/11), nor `here` `unsigned char`, an array of which may provide storage for an object nested within it
([intro.object]/3; S70: before, any character type for both). -/
def unrelatedAt (L : Layouts) (here ty : Ty) : Bool :=
  let empty (t : Ty) : Bool := (subTypes L 1000 t).any fun x => match x with
    | .classT id => ((L.cls? id).map (·.empty)).getD true
    | _ => false
  !accessChar (unqual ty) && unqual here != .basic .uchar && !empty here && !empty ty &&
    !(subTypes L 1000 here).contains ((subTypes L 1000 ty).headD ty) &&
    !(subTypes L 1000 ty).contains ((subTypes L 1000 here).headD here)

/-- S73: a type without its cv-qualification, an integer type as its signed counterpart (`subTypes`' normalization): two
types an object is type-accessible through by its value compare equal ([basic.lval]/11). -/
def normAccess (ty : Ty) : Ty :=
  match ty with
  | .basic .uint => .basic .int | .basic .ushort => .basic .short | .basic .ulong => .basic .long
  | .basic .ullong => .basic .llong | .basic .uchar => .basic .schar | t => unqual t

/-- S73: the types, cv-unqualified, of the objects at the start of an object of type `ty`, which share its address
([basic.compound]/3): itself, an array's first element, and a class's subobjects at offset 0 (base class subobjects and
members, of a union every member; not a bit-field, which has no address, [class.bit]/3), transitively. -/
def startChain (L : Layouts) : Nat → Ty → List Ty
  | 0, _ => []
  | f + 1, ty =>
    unqual ty :: match unqual ty with
      | .array _ e n => if n == 0 then [] else startChain L f e
      | .classT id => match L.cls? id with
        | some c => (c.members.zipIdx.filter fun (_, k) => c.offsets.getD k 1 == 0 && (c.widths.getD k none).isNone).flatMap
            fun (m, _) => startChain L f m
        | none => []
      | _ => []

/-- S73: whether no set of objects implicit object creation could have created at the start of an allocation function call's
storage makes an operation through type `T` there defined, given what the earlier operations required (MODEL.md 9.4's S73 [I]):
an object of type `H` at the start, used by pointer arithmetic or indirection as an element of an array of at least `need`
elements of `H` (none beyond one object for `need` ≤ 1), while the operation needs an object of a type `nT`-equal to `T` there.
Two objects within their lifetimes at one address are nested one within the other ([intro.object]/10: the subobjects of zero
size, potentially non-unique objects and the arrays of unsigned char providing storage, [intro.object]/3, excluded by giving no
answer), so the objects at the start are a chain each nested within the next: either an object of `T` is at the start of the
object of `H` (`startChain`), or one of `H`, or an array of `H` of at least `need` elements whose first element it is, is at the
start of the object of `T` (`nH`-equal to `H`: an object created for an access through `H` may be of its signed or unsigned
counterpart). `false` (no answer) where a type of either chain is a character type or an array of one, an empty class, or a
dynamic class. -/
def kEmpty (L : Layouts) (nT nH : Ty → Ty) (H : Ty) (need : Nat) (T : Ty) : Bool :=
  let ch := startChain L 1000 H
  let ct := startChain L 1000 T
  let risky (x : Ty) : Bool := match x with
    | .classT id => ((L.cls? id).map fun c => c.empty || c.dynamic || !c.vbases.isEmpty).getD true
    | .array _ e _ => accessChar (unqual e)
    | x => accessChar x
  let c1 := ch.any (nT · == nT T)
  let c2 := if need ≤ 1 then ct.any (nH · == nH H)
    else ct.any fun x => match x with
      | .array _ e k => nH e == nH H && k ≥ need
      | _ => false
  !(ch ++ ct).any risky && !c1 && !c2

/-- S68: implicit object creation's choice in the storage `a` of an allocation function call that holds no object
(`Alloc.noObj`), at the first operation whose definedness depends on the objects created there, an access, a member access or
a member function call through a glvalue of type `ty` designating its start, or (`arith`) pointer arithmetic on a pointer of
type "pointer to `ty`" to its start (MODEL.md 9.1's S68 [D], 9.4's S68 [I]). [intro.object]/13: the call "implicitly creates and
starts the lifetime of zero or more objects of implicit-lifetime types ... if doing so would result in the program having
defined behavior", and /14 produces "a pointer to a suitable created object" at the storage's start: for the operation to be
defined, an object of type `ty` at the start ([basic.lval]/11, [expr.ref]/10, [expr.add]/4, /6), which the choice creates as
the first element of the maximal array of `ty` that fits (`n / sizeof(ty)` elements, [I]: the array gives every pointer
arithmetic on such pointers that any choice makes defined, and an element is what an object of `ty` there can be), its
elements' values indeterminate ([basic.indet]/1: dynamic storage duration), within their lifetime, without construction states
and records of the dynamic type; S71: the outermost subobjects not of implicit-lifetime types and the reference members not begun
(`unbegunPaths`, `Alloc.unbegun`; /13's note, [basic.life]/3), and for pointer arithmetic on a class that is not an
implicit-lifetime class the maximal array of it, no element within its lifetime (`elemUnbegun`; an array type is an
implicit-lifetime type, [basic.types.general]/8). Undefined where no choice makes the operation defined: the storage of a
request for zero size ([basic.stc.dynamic.allocation]/2), storage too small for an object of the type, a class that is not
an implicit-lifetime class for an access (no object of it can be created, [intro.object]/13, so none is within its lifetime
there, [basic.life]/8). -/
def implicitChoose (a : Nat) (ty : Ty) (arith : Bool) : M Unit := do
  let al ← getAlloc a
  let L := (← get).layouts
  let t := (← get).target
  let T := unqual ty
  let n := (al.call.map (·.1)).getD 0
  let (sz, algn) := L.sizeAlign t T
  if n == 0 then
    if arith then
      ub "[expr.add]/4, [intro.object]/13" "pointer arithmetic on the pointer a request for zero size returned, which points to no array element: no object fits in its storage ([basic.stc.dynamic.allocation]/2)"
    ub "[basic.stc.dynamic.allocation]/2" "indirection through a pointer returned from a request for zero size"
  if sz > n then
    if arith then
      ub "[expr.add]/4, [intro.object]/13" s!"pointer arithmetic on a pointer to the storage an allocation function returned for {n} bytes, in which implicit object creation creates no object of the pointer's type ({sz} bytes): it points to no array element"
    ub "[intro.object]/13, /14" s!"an access through a glvalue of a type of {sz} bytes to the storage an allocation function returned for {n} bytes, in which implicit object creation creates no object of that type: no set of implicitly created objects gives the program defined behavior"
  -- S71: the subobjects whose lifetimes the creation does not start ([intro.object]/13's note; `unbegunPaths`), for arithmetic
  -- an array of a class that is not an implicit-lifetime class too, its elements' lifetimes not begun (`elemUnbegun`)
  let ps? : Option (List (List Nat)) :=
    if arith then elemUnbegun L T else if implicitLifetimeTy L T then unbegunPaths L 1000 T else none
  if ps?.isNone then
    match T with
    | .classT id =>
      if !arith && !(((L.cls? id).map fun c => c.implicitLifetime && !c.dynamic).getD false) then
        ub "[intro.object]/13, [basic.life]/8" "an access, member access or member function call through a glvalue of a class that is not an implicit-lifetime class ([class.prop]/8) to storage an allocation function returned holding no object a new-expression created: implicit object creation creates no object of the class there, so none is within its lifetime"
    | _ => pure ()
    stop (.notYet "implicit object creation of an object of a type the machine does not represent so created (a class with a record of the dynamic type), in storage an allocation function returned, is not in the reference yet")
  let ps := ps?.getD []
  if algn > al.storageAlign then
    stop (.notYet "implicit object creation of an object more aligned than the storage an allocation function returned is not in the reference yet")
  let m := n / sz
  let aty := Ty.array false T m
  if L.cellCount aty > newArrayCellLimit || m * ps.length > newArrayCellLimit then
    stop (.limit "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity")
  let cells := noCells L aty
  let es := unbegunIn ps 0 m
  modify fun s => { s with allocs := s.allocs.set! a { al with ty := aty, cells := cells, noObj := false, implicit := true,
                                                                indet := List.range cells.size, states := [], ended := es,
                                                                unbegun := es, vacant := [], const := false,
                                                                constNew := false, arith := arith } }

/-- A pointer to the subobject at `path`: an array element or another object. -/
def ptrTo (L : Layouts) (root : Ty) (a : Nat) (path : List Nat) : Ptr :=
  match path.reverse with
  | i :: pre =>
    match L.typeAt root pre.reverse with
    | .array _ _ n => .elem a pre.reverse i n
    | _ => .whole a path false
  | [] => .whole a [] false

def allocOf : Ptr → Option Nat
  | .elem a _ _ _ => some a
  | .whole a _ _ => some a
  | .null => none

/-- The path of the object a pointer points to, if it points to one. -/
def objectPath : Ptr → Option (List Nat)
  | .elem _ path i n => if i < n then some (path ++ [i]) else none
  | .whole _ path past => if past then none else some path
  | .null => none

/-- S69: the alignment the policy guarantees the address of the start of a storage root to have (DESIGN.md component 1's S69
entry): an allocation function call's storage, and that of a single-object non-placement new-expression, the default new
alignment or the alignment argument (`Alloc.storageAlign`; [basic.stc.dynamic.allocation]/3); any other object's, the alignment
of its type ([basic.align]/1: "an object type imposes an alignment requirement on every object of that type", and nothing more:
where an implementation places it beyond that is unspecified), an array new-expression's array object's too (its elements may
follow the array allocation overhead). -/
def storageBaseAlign (t : Target) (L : Layouts) (al : Alloc) : Nat :=
  if al.call.isSome || (al.dynamic && !al.arrayNew) then al.storageAlign
  -- S75: an array new-expression's array object: the allocation function's result (the default new alignment or the alignment
  -- argument, `Alloc.storageAlign`) plus the policy's array allocation overhead (`Alloc.cookie`), aligned to the greatest power
  -- of two dividing both; for arrays of char and unsigned char at least the draft's guarantee ([expr.new]'s amount-of-space
  -- paragraph, `draftCharArrayAlign`, `Formal/CastLife.lean`: `draftCharArrayAlign_dvd`, `alignCase_draft`)
  else if al.dynamic && al.arrayNew then (if al.cookie == 0 then al.storageAlign else Nat.gcd al.storageAlign al.cookie)
  -- S77: a variable with alignment-specifiers, aligned to the alignment they give (`Alloc.declAlign`) if stricter
  else max (L.sizeAlign t al.ty).2 al.declAlign

/-- S75: the largest power of two no greater than `n` (1 for `n` < 2). -/
def pow2Floor : Nat → Nat
  | 0 => 1
  | 1 => 1
  | n + 2 => 2 * pow2Floor ((n + 2) / 2)
decreasing_by omega

/-- S75: what the draft guarantees of the alignment of the start of an array of `char` or `unsigned char` of `n` bytes an array
new-expression creates (not a placement one), for an implementation whose strictest fundamental alignment is `mf`
(`alignof(std::max_align_t)`, [basic.align]/2): the allocation function's result is aligned for every object without
new-extended alignment of that size or less ([basic.stc.dynamic.allocation]/3: "if the allocation function is named operator new[],
the storage is aligned for any object that does not have new-extended alignment and is no larger than the requested size"), and
[expr.new]'s amount-of-space paragraph: "For arrays of char, unsigned char, and std::byte, the difference between the result of the
new-expression and the address returned by the allocation function shall be an integral multiple of the strictest fundamental
alignment requirement of any object type whose size is no greater than the size of the array being created". An object type's size
is a multiple of its alignment, and every fundamental alignment `a` is that of an object type of size `a` (a class with an
alignment-specifier), so that strictest alignment is the largest power of two no greater than both `mf` and `n` (1 for an array of
no elements: none is required). The policy's `storageBaseAlign` is never less (`Formal/CastLife.lean`). -/
def draftCharArrayAlign (mf n : Nat) : Nat := if n == 0 then 1 else min (pow2Floor mf) (pow2Floor n)

/-- S69: [basic.align]/1 for an object of alignment `algn` at offset `s` of storage whose start the policy aligns to `base` bytes
(`storageBaseAlign`): `0` aligned whatever the start's address, `1` misaligned whatever it is (undefined), `2` depending on it (a
stop). -/
def alignCase (base algn s : Nat) : Nat :=
  let g := min base algn
  if g != 0 && s % g != 0 then 1
  else if algn > base then 2
  else 0

/-! S76: definitions moved before S70's implicit object creation by a call of a non-allocating form, whose choice
(`viewChoose`) creates objects over the objects of a storage root's storage as S69's placement does (unchanged). -/

/-- The unions an access to the object at `path` of an object of type `root` goes through (`Layouts.unionSteps`, S57). -/
abbrev unionSteps (L : Layouts) (root : Ty) (pre : List Nat) (path : List Nat) : List (List Nat × Nat) :=
  L.unionSteps root pre path

/-- S61: an entry of `Alloc.ended` at or above the canonical path `p`: the object there, or one it is a subobject of, is
outside the lifetime an explicit destructor call or a pseudo-destructor call ended. -/
def endedAlong (a : Alloc) (p : List Nat) : Bool := a.ended.any (·.isPrefixOf p)

/-- Whether step `k` from the object at `pre` goes to a base class subobject: by a base-specifier, or to
the place after the members of a virtual base class subobject of a most derived object (its canonical
path, `Layouts.canon`). -/
def baseStep (L : Layouts) (root : Ty) (pre : List Nat) (k : Nat) : Bool := L.baseStepAt root pre k

/-- The state of a subobject without an entry of its own, from that of the object it is a direct
subobject of (MODEL.md 9.1 [I]): not begun with it, and a member or element not before its bases are
initialized ([class.base.init]/15); destroyed with it; otherwise within its lifetime, which a
subobject not initialized by a constructor need not track (a base class subobject's or a member's
initialization under way, its destruction after the members). -/
def inheritState (base : Bool) : CState → CState
  | .unconstructed => .unconstructed
  | .started => if base then .constructed else .unconstructed
  | .destructed => .destructed
  | _ => .constructed

/-- The construction state of the subobject at the canonical path `p` of the allocation: its entry, else
the one its enclosing object's gives it (`inheritState`); `none` where neither it nor an object
containing it has one, its lifetime being the allocation's. -/
def stateOf (L : Layouts) (a : Alloc) (p : List Nat) : Option CState :=
  let rec go : List Nat → List Nat → Option CState → Option CState
    | _, [], s => s
    | pre, k :: rest, s =>
      go (pre ++ [k]) rest (match a.states.lookup (pre ++ [k]) with
        | some s' => some s'
        | none => s.map (inheritState (baseStep L a.ty pre k)))
  go [] p (a.states.lookup [])

/-- S76: `Alloc.repr` after a write of the `n` cells from `i` (`storeVal`, `reusedAlloc`): their marks gone. -/
def writeRepr (repr : List Nat) (i n : Nat) : List Nat :=
  if repr.isEmpty then repr else repr.filter fun j => !(i ≤ j && j < i + n)

/-- S62: `reuseAt`'s allocation after the reuse of the `n` cells from `i` of the object at path `p` (S66: factored out of it,
unchanged): the cells without values and marked indeterminate, the construction states, ends of lifetimes and vacant places at
or below `p` gone, a complete object no longer const; every other field, `dynamic` and `arrayNew` among them, as it was. -/
def reusedAlloc (a : Alloc) (p : List Nat) (i n : Nat) : Alloc :=
  let cells := (List.range n).foldl (fun cs j => cs.set! (i + j) none) a.cells
  let below (q : List Nat) : Bool := p.isPrefixOf q
  let indet := (List.range n).map (i + ·) ++ a.indet.filter fun j => !(i ≤ j && j < i + n)
  { a with cells := cells, states := a.states.filter (!below ·.1), ended := a.ended.filter (!below ·),
           vacant := a.vacant.filter (!below ·), indet := indet, repr := writeRepr a.repr i n, reprWide := writeRepr a.reprWide i n,
           reused := a.reused.filter (!below ·), partly := a.partly.filter (!below ·),
           unbegun := a.unbegun.filter (!below ·),
           const := if p == [] then false else a.const, constNew := if p == [] then false else a.constNew }

/-! S69: placement new-expressions reusing a region of an object's storage for an object of another type or at an offset
(MODEL.md 9.1's S69 [D], DESIGN.md component 7). -/

/-- S69: the size of the storage of a storage root: an allocation function call's size argument, otherwise its object's. -/
def storageSize (t : Target) (L : Layouts) (al : Alloc) : Nat :=
  match al.call with
  | some (n, _) => n
  | none => (L.sizeAlign t al.ty).1

/-- S69: an object within its lifetime of an allocation whose storage overlaps a region of the storage root: its path, its
offset in the root's storage, its size and type, and whether a subobject of it within its lifetime lies outside the region
(`Alloc.partly`). -/
structure RegionObj where
  path : List Nat
  off : Nat
  size : Nat
  ty : Ty
  partly : Bool

/-- S74: how a walk of an object's storage (`overlapObjs`, `exactObjs`) reaches a subobject: a complete object, a member subobject
or an array element (`obj`, a most derived object, its size its type's, [intro.object]/6); a base class subobject (`base`, the
non-virtual part of its class: its size the class's non-virtual size, Itanium's nvsize (`ClassLayout.dsize`), not its type's,
which a derived class's members may lie within, [class.derived.general]/5's unspecified layout read by the policy (DESIGN.md
component 1, `Types.lean`); zero for an empty class, which an Itanium base class subobject of it occupies no byte of, [intro.object]/8;
its virtual base classes in the most derived object only, [class.mi]/6); a bit-field of width `w` from bit `sh` of the byte at its
offset (`bits`; [intro.memory]/3, [intro.object]/8: it occupies those bytes in part, and has no address, [class.bit]/3). -/
inductive Part where
  | obj
  | base
  | bits (sh w : Nat)
deriving DecidableEq, Inhabited, Repr

/-- S74: the number of bytes of storage of the subobject `Part` says, of type `ty` (`Part`). -/
def partSize (t : Target) (L : Layouts) : Part → Ty → Nat
  | .obj, ty => (L.sizeAlign t ty).1
  | .base, .classT id => match L.cls? id with
    | some c => if c.empty then 0 else c.dsize
    | none => 0
  | .base, ty => (L.sizeAlign t ty).1
  | .bits sh w, _ => (sh + w + 7) / 8

/-- S81: the bytes `[lo, hi)` of allocation `i`'s storage, of the subobject at `path`: its offset, and its size, a base class
subobject's its class's non-virtual size (`partSize`'s `base`, S74's [I]: it does not occupy its tail padding). -/
def subRange (t : Target) (L : Layouts) (root : Ty) (path : List Nat) : Nat × Nat :=
  let lo := L.offsetOf t root path
  let ty := L.typeAt root path
  let isBase := match path.getLast? with
    | some k => L.baseStepAt root path.dropLast k
    | none => false
  (lo, lo + partSize t L (if isBase then .base else .obj) ty)

/-- S74: the subobjects of an object of class `c` at path `path` and offset `off` of the storage root, which is `nv` a base class
subobject (its non-virtual part), for the storage walks: its base class subobjects but the places of its virtual base classes
(`ClassLayout.isVirtualSlot`: no storage of their own in the object), at their offsets (`base`); its non-static data members, a
bit-field as `bits`; and, where it is a most derived object (not `nv`), its virtual base class subobjects, one each, at their
canonical paths (`Layouts.canon`: index `members.length + j`) and offsets (`ClassLayout.vbaseOffsets`). -/
def classKids (c : ClassLayout) (nv : Bool) (path : List Nat) (off : Nat) : List (List Nat × Ty × Nat × Part) :=
  (c.members.zipIdx.filterMap fun (mt, k) =>
    if c.isVirtualSlot k then none
    else if k < c.bases then some (path ++ [k], mt, off + c.offsets.getD k 0, .base)
    else match c.widths.getD k none with
      | some w => some (path ++ [k], mt, off + c.offsets.getD k 0, .bits (c.bitShifts.getD k 0) w)
      | none => some (path ++ [k], mt, off + c.offsets.getD k 0, .obj)) ++
  (if nv then [] else c.vbases.zipIdx.map fun (v, j) =>
    (path ++ [c.members.length + j], .classT v, off + c.vbaseOffsets.getD j 0, .base))

/-- S74: member `k` of a union of class `c` (its active member) at path `path` and offset `off`, for `overlapObjs`: `bits` for a
bit-field. -/
def unionKid (c : ClassLayout) (k : Nat) (mt : Ty) (path : List Nat) (off : Nat) : List Nat × Ty × Nat × Part :=
  (path ++ [k], mt, off + c.offsets.getD k 0,
    match c.widths.getD k none with
    | some w => .bits (c.bitShifts.getD k 0) w
    | none => .obj)

/-- S81: the paths of the items of a list of initializations that initialize a subobject (or the object) as a whole or are
S65's mark of one a user-provided constructor initializes; not the steps of construction, full-expression marks and records. -/
def itemPaths (inits : List (List Nat × TExpr)) : List (List Nat) :=
  (inits.filter fun (_, e) => match e with
    | .fullStart | .fullEnd | .done .. | .setState .. | .setDynamic .. | .endActive | .padding _ => false
    | _ => true).map (·.1)

/-- S85: the ranges `rs` of a folded form's padding step (`PadStep.fold`), by their offsets from the byte `lo` of the subobject's
storage, set over the bytes `[lo, hi)` of allocation `i` (each clipped to them), in their order. -/
def setFoldPads (i lo hi : Nat) : List (Nat × Nat × Repr.Pad) → M Unit
  | [] => pure ()
  | (l, h, p) :: rs => do
    setPads i (lo + l) (min hi (lo + h)) p
    setFoldPads i lo hi rs

/-- S83: the padding state after the mark `TExpr.padding s` of the padding bits of the object at `loc`: with `.zero`, those of a
zero-initialization the draft performs ([dcl.init.general]/5: "its padding bits are initialized to zero bits"; a
value-initialization's, /8, which semantic analysis marks, `Elab.markZero`), zero over the object's bytes (`subRange`: a base class
subobject's non-virtual part); with `.maybeZero`, the first step of a folded form (`Env.foldObject`) whose initialization the fold
does not record: `padMaybeZero`'s (MODEL.md 9.1's S83 [D]); S85: with `.fold rs`, the last step of a folded form, the states the
initialization gave the bytes of `rs`'s ranges, by their offsets from the object (`setFoldPads`; MODEL.md 9.1's S85 [D]). -/
def padMark (loc : Loc) (s : PadStep) : M Unit := do
  let a ← getAlloc loc.alloc
  let (lo, hi) := subRange (← get).target (← get).layouts a.ty loc.path
  match s with
  | .zero => setPads loc.alloc lo hi .zero
  | .maybeZero => padMaybeZero loc.alloc lo hi
  | .fold rs => setFoldPads loc.alloc lo hi rs

/-- S85: a folded form's list of initializations whose last step is its padding step (`PadStep.fold`, `Env.foldObject`): the
steps before it and the step's ranges; `none` for any other list. -/
def foldLast (inits : List (List Nat × TExpr)) : Option (List (List Nat × TExpr) × List (Nat × Nat × Repr.Pad)) :=
  match inits.getLast? with
  | some ([], .padding (.fold rs)) => some (inits.dropLast, rs)
  | _ => none

/-- S69: the objects within their lifetime of allocation `al` that overlap the bytes from `s` to `e` of its storage root, from
the object at `path` of type `ty` at offset `off` of the root's storage, with whether a subobject within its lifetime of that
object lies outside them: not those an explicit destructor call, a pseudo-destructor call or a reuse ended (`endedAlong`), of a
union its active member only ([class.union.general]/2). S74: reached as `part` says (`Part`): base class subobjects
([intro.object]/2: potentially-overlapping, /7) and bit-fields walked too (`classKids`, `unionKid`; before, an error each), a base
class subobject of zero size occupying no byte of the storage, so no reuse ends its lifetime ([basic.life]/2: "the storage which the
object occupies ... is reused"; MODEL.md 9.1's S74 [I], docs/UNCLEAR.md) and it counts as a subobject outside the region (its
containing object `Alloc.partly`); a bit-field overlapping where one of its bits lies in the region's bytes. An error names what the
walk does not model: an incomplete class, objects nested too deeply. -/
def overlapObjs (t : Target) (L : Layouts) (al : Alloc) (s e : Nat) :
    Nat → List Nat → Ty → Nat → Part → Except String (List RegionObj × Bool)
  | 0, _, _, _, _ => .error "objects nested too deeply"
  | f + 1, path, ty, off, part =>
    let sz := partSize t L part ty
    if endedAlong al path then .ok ([], false)
    else if part == .base && sz == 0 then .ok ([], true)
    else if off + sz ≤ s || e ≤ off then .ok ([], true)
    else do
      let kids : List (List Nat × Ty × Nat × Part) × Bool ← match ty with
        | .array _ et n =>
          let es := (L.sizeAlign t et).1
          if es == 0 then pure ([], false) else
          let lo := if s > off then (s - off) / es else 0
          let hi := min n ((e - off + es - 1) / es)
          let inside := (List.range' lo (hi - lo)).map fun i => (path ++ [i], et, off + i * es, Part.obj)
          -- the elements outside the region: within their lifetime unless each has an entry of its own
          let outsideN := n - (hi - lo)
          let endedOut := (al.ended.filter fun q => q.length == path.length + 1 && path.isPrefixOf q &&
            (match q.getLast? with | some i => i < lo || i ≥ hi | none => false)).eraseDups.length
          pure (inside, outsideN > endedOut)
        | .classT id =>
          match L.cls? id with
          | none => .error "an object of an incomplete class"
          | some c =>
            if c.isUnion then
              match al.cells[L.cellIndex al.ty path]? with
              | some (some (.int v)) =>
                let k := v.toNat
                match c.members[k]? with
                | some mt => pure ([unionKid c k mt path off], false)
                | none => pure ([], false)
              | _ => pure ([], false)
            else pure (classKids c (part == .base) path off, false)
        | _ => pure ([], false)
      let rs ← kids.1.mapM fun (q, kt, ko, kp) => overlapObjs t L al s e f q kt ko kp
      let outside := kids.2 || rs.any (·.2)
      pure ({ path := path, off := off, size := sz, ty := ty, partly := outside } :: (rs.map (·.1)).flatten, outside)

/-- S74: the subobjects `exactObjs` walks into from the object at `path` of type `ty` at offset `off`, reached as `part` says: an
array's element containing the region's start, a class's `classKids` (a union's members, inactive ones included). -/
def exactKids (t : Target) (L : Layouts) (s : Nat) (path : List Nat) (ty : Ty) (off : Nat) (part : Part) :
    Except String (List (List Nat × Ty × Nat × Part)) :=
  match ty with
  | .array _ et n =>
    let es := (L.sizeAlign t et).1
    if es == 0 then pure [] else
    let i := (s - off) / es
    pure (if i < n then [(path ++ [i], et, off + i * es, Part.obj)] else [])
  | .classT id =>
    match L.cls? id with
    | none => .error "an object of an incomplete class"
    | some c => pure (classKids c (part == .base) path off)
  | _ => pure []

/-- S69: the paths of the objects of allocation `al`, within their lifetime or not, inactive members of unions included
([intro.object]/2: "which may or may not be within its lifetime"), of the type `T` (`same`) whose storage is exactly the bytes
from `s` to `e` of the storage root, from the object at `path` of type `ty` at offset `off`. S74: reached as `part` says (`Part`):
the walk goes through base class subobjects and their members (`classKids`), but a base class subobject is never one: it is
potentially-overlapping ([intro.object]/7), so an object created in its storage is no subobject of its containing object
([intro.object]/2) nor transparently replaces it ([basic.life]/9: not a complete object, and no corresponding direct subobject);
nor is a bit-field, which has no address ([class.bit]/3). -/
def exactObjs (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) :
    Nat → List Nat → Ty → Nat → Part → Except String (List (List Nat))
  | 0, _, _, _, _ => .error "objects nested too deeply"
  | f + 1, path, ty, off, part =>
    let sz := partSize t L part ty
    if !(off ≤ s && e ≤ off + sz) then .ok [] else do
      let me := if part == .obj && off == s && sz == e - s && same ty then [path] else []
      -- the subobjects the region may lie within: an array's element there, a class's (`classKids`)
      let kids ← exactKids t L s path ty off part
      let rs ← kids.mapM fun (q, kt, ko, kp) => exactObjs t L s e same f q kt ko kp
      pure (me ++ rs.flatten)

/-- S69: the allocations whose storage is the storage root `r`'s: `r` and its live region allocations (`Alloc.regions`). -/
def rootFamily (r : Nat) : M (List Nat) := do
  let al ← getAlloc r
  -- S70: not the allocation of a non-allocating call's region before implicit object creation chose objects there, nor after
  -- it chose none (`Alloc.viewOf`), which holds no object
  let rs ← al.regions.filterM fun b => do let bl ← getAlloc b; pure (bl.live && bl.viewOf.isNone)
  -- S73: the array an allocation function call's object of class type is the first element of (`Alloc.around`), whose storage
  -- is the call's, its first element that object (`familyObjs` leaves the array's own first element out)
  match al.around with
  | some b => pure (r :: rs ++ [b])
  | none => pure (r :: rs)

/-- S73: the storage root and offset of the storage of allocation `a` for a placement new-expression in it (`placeRegion`,
`endOthers`): the array an allocation function call's object of class type is the first element of (`Alloc.aroundOf`) is at the
start of that call's storage, its root; any other allocation's is `regionBase`'s. -/
def placeBase (a : Nat) : M (Nat × Nat) := do
  match (← getAlloc a).aroundOf with
  | some r => pure (r, 0)
  | none => regionBase a

/-- S73: the paths `xs` an object walk (`overlapObjs`, `exactObjs`) found in allocation `x` of a storage root's family, without
those within the first element of the array an allocation function call's object of class type is the first element of
(`Alloc.aroundOf`), which is that object, the call's allocation's, its own cells unused. -/
def familyPaths (x : Alloc) (path : α → List Nat) (xs : List α) : List α :=
  if x.aroundOf.isSome then xs.filter fun o => (path o).head? != some 0 else xs

/-- S69: the stop naming an object of another type or at an offset in an object's storage the machine does not model. -/
def regionNope {α : Type} (what : String) : M α :=
  stop (.notYet s!"a placement new-expression creating an object in the storage of another object, where {what}, is not in the reference yet")

/-- S69: whether the object at path `q` of allocation `x` keeps its lifetime when a new object reuses storage it overlaps
(`endOverlapping`): the new object is nested within it ([intro.object]/4), as a subobject of an object at or above `keep`'s path
(the new object's own place, where it is a corresponding direct subobject, [intro.object]/2, or the place it replaces, at or
below it, which the reuse there renews), or within an array of unsigned char providing storage for it (`providers`,
[intro.object]/3) or an object that array is a subobject of. -/
def regionSurvives (providers : List (Nat × List Nat)) (keep : Option Loc) (x : Nat) (q : List Nat) : Bool :=
  providers.any (fun (y, p) => y == x && q.isPrefixOf p) ||
  keep.any (fun k => k.alloc == x && (q.isPrefixOf k.path || k.path.isPrefixOf q))

/-- S69: whether an object of `size` bytes at offset `s` of a storage root's storage of `total` bytes fits within it. -/
def regionFits (total s size : Nat) : Bool := s + size ≤ total

/-- S69: [basic.life]/2: the storage of the bytes from `s` to `e` of storage root `r` is reused by the object a placement
new-expression creates there (after the allocation function returns, before the new-initializer): every object within its
lifetime in an allocation of the root whose storage overlaps it ends its lifetime, no destructor run ([basic.life]/6), unless
the new object is nested within it ([intro.object]/4): `keep`, the new object's allocation and path where it is a subobject
of an object there ([intro.object]/2: within the objects on its path), and the arrays of unsigned char within their lifetime
that contain the bytes from `ns` to `ne`, the storage of the complete object the new object is or is a subobject of
(`nest`, none for a subobject of the root's object), which provide storage for it ([intro.object]/3), with the objects they are
subobjects of; their elements in the region end. Each ending gets entries in `Alloc.ended` and `Alloc.reused`, and in
`Alloc.partly` where a subobject within its lifetime lies outside the region (MODEL.md 9.1's S69 [D]). -/
def endOverlapping (r s e : Nat) (keep : Option Loc) (nest : Option (Nat × Nat)) : M Unit := do
  let t := (← get).target
  let L := (← get).layouts
  let fam ← rootFamily r
  let objs ← fam.mapM fun x => do
    let al ← getAlloc x
    let base := (al.region.map (·.2)).getD 0
    match overlapObjs t L al s e 1000 [] al.ty base .obj with
    | .ok (os, _) => pure (x, familyPaths al (·.path) os)
    | .error what => regionNope what
  -- the arrays of unsigned char providing storage, by allocation and path
  let providers : List (Nat × List Nat) := match nest with
    | none => []
    | some (ns, ne) => objs.flatMap fun (x, os) => (os.filter fun o =>
        (match unqual o.ty with | .array _ (.basic .uchar) _ => true | _ => false) &&
        o.off ≤ ns && ne ≤ o.off + o.size &&
        (keep.all fun k => k.alloc != x)).map fun o => (x, o.path)
  for (x, os) in objs do
    let ends := os.filter fun o => !regionSurvives providers keep x o.path
    if ends.isEmpty then continue
    -- [basic.life]/12 is checked before; a construction or destruction under way stops (`placeAt`'s case)
    let al ← getAlloc x
    for o in ends do
      match stateOf L al o.path with
      | some .started | some .basesConstructed | some .startedDestructing | some .destructingBases =>
        regionNope "an object under construction or destruction occupies part of that storage"
      | _ => pure ()
    let add (l : List (List Nat)) (q : List Nat) : List (List Nat) := if l.contains q then l else q :: l
    let ended := ends.foldl (fun l o => add l o.path) al.ended
    let reused := ends.foldl (fun l o => add l o.path) al.reused
    let partly := (ends.filter (·.partly)).foldl (fun l o => add l o.path) al.partly
    modify fun st => { st with allocs := st.allocs.set! x { al with ended := ended, reused := reused, partly := partly } }

/-- S69: how the entries of `Alloc.ended` at or above the canonical path `p` bear on the object there: `none`, none there;
`some false`, the object there or one it is within ended its lifetime; `some true`, only objects it is within whose storage a
placement new-expression partly reused (`Alloc.partly`), its own storage not reused: whether it is within its lifetime is unclear
([basic.life]/2 ends the lifetime of the objects whose storage is reused, and says nothing of a subobject of such an object whose
storage is not; MODEL.md 9.1's S69 [I], docs/UNCLEAR.md). Without `Alloc.partly` entries, `endedAlong` (`endedCase_old`). -/
def endedCase (a : Alloc) (p : List Nat) : Option Bool :=
  let es := a.ended.filter (·.isPrefixOf p)
  if es.isEmpty then none
  else if es.any (fun e => e == p || !a.partly.contains e) then some false
  else some true

/-- S70: the stop for a region of a non-allocating call implicit object creation cannot be modelled in. -/
def viewNope {α : Type} (what : String) : M α :=
  stop (.notYet s!"implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where {what}, is not in the reference yet")

/-! S70: implicit object creation by a call of the non-allocating `operator new(std::size_t, void*)` or `operator
new[](std::size_t, void*)` by its operator-function-id ([intro.object]/13, /14, /16, [new.delete.placement]/2, /5; MODEL.md 9.1's
S70 [D], 9.4's S70 [I]). The call returns a pointer to the start of an allocation standing for the region (`Alloc.viewOf`), whose
objects are chosen at the first operation whose definedness depends on them, as S68 chooses an allocation function call's. -/

/-- S76: whether the object at the canonical path `path` of allocation `al`, which the empty set's answer designates (`viewTarget`),
is within its lifetime ([basic.life]/1): `none` within it; `some false` outside it: an explicit destructor call, a pseudo-destructor
call or a reuse ended its lifetime or that of an object it is within (`endedCase`), a placement new-expression left the place without
an object (`Alloc.vacant`), a union it is within has another active member or none ([class.union.general]/2), or a construction state
that is not constructed; `some true` undecided (S69's partly reused object it is a subobject of, `endedCase`). -/
def viewLife (L : Layouts) (al : Alloc) (path : List Nat) : Option Bool :=
  match endedCase al path with
  | some b => some b
  | none =>
    if al.vacant.any (·.isPrefixOf path) then some false
    else if (unionSteps L al.ty [] path).any (fun (pre, k) => match al.cells[L.cellIndex al.ty pre]? with
        | some (some (.int v)) => v != Int.ofNat k
        | _ => true) then some false
    else match stateOf L al path with
      | none | some .constructed => none
      | _ => some false

/-- S70: the empty set's answer for an operation through type `T` (`arith`: pointer arithmetic on a pointer to `T`) on the pointer
`p` a non-allocating call returned with no object created ([new.delete.placement]/2: "Returns: ptr"): `p`, or a pointer to an
object of type `T` pointer-interconvertible with what `p` points to ([basic.compound]/5, as [expr.static.cast]/12 gives), where the
operation is defined on it: the object `p` points to type-accessible through `T` ([basic.lval]/11: similar, or by its value,
`typeAccess`), or for arithmetic of an array element or object type similar to `T` ([expr.add]/6), or the start of storage an
allocation function call returned holding no object, which S68 resolves; storage whose duration ended too (no object can be
created there, so the operation is undefined under every choice, as the access says). `none` where the empty set leaves the
operation undefined. S76: the object within its lifetime (`viewLife`); at the start of storage an
allocation function call returned holding objects, those S68 reads it as (`startObjs`). -/
def viewTarget (p : Ptr) (T : Ty) (arith : Bool) : M (Option Ptr) := do
  let L := (← get).layouts
  match allocOf p, objectPath p with
  | some b, some path =>
    let bl ← getAlloc b
    if !bl.live || (bl.call.isSome && bl.noObj && path == []) then return some p
    let here := L.typeAt bl.ty path
    let et : Ty := match p with
      | .elem _ q _ _ => (match L.typeAt bl.ty q with | .array _ e _ => e | e => e)
      | _ => here
    if arith then
      return (if Overload.similar (unqual T) (unqual et) then some p else none)
    let scalar : Ty → Bool := fun u => match u with | .classT _ | .array .. => false | _ => true
    -- S76: the object found within its lifetime: the empty set leaves an access to, or a member function call for, an object
    -- outside its lifetime undefined ([basic.life]/7, /8), while an object implicit object creation creates there of the type may
    -- give it defined behavior (it becomes the object or transparently replaces it, [intro.object]/2, [basic.life]/9, /10;
    -- `viewChoose`); before S76 the empty set was chosen whatever the object's lifetime, a false report of undefined behavior
    let alive (q : List Nat) : M Bool := do
      match viewLife L bl q with
      | none => pure true
      | some false => pure false
      | some true => viewNope "the pointer argument points to a subobject, whose storage was not reused, of an object part of whose storage a placement new-expression reused, which may or may not be within its lifetime ([basic.life]/2)"
    -- S76: the start of storage an allocation function call returned holding objects, which S68 reads by each use's type
    -- (`startObjs`, `resolveAt0`): the empty set where an object there within its lifetime is type-accessible through `T`
    if bl.call.isSome && path == [] then
      let qs := startObjs L bl.ty
      match qs.find? (fun q => unqual (L.typeAt bl.ty q) == T) <|>
          qs.find? (fun q => scalar (L.typeAt bl.ty q) && scalar T && typeAccess T (L.typeAt bl.ty q) == .value) with
      | some q => return (if ← alive q then some p else none)
      | none => return none
    if unqual here == unqual T || (scalar here && scalar T && typeAccess T here == .value) then
      return (if ← alive path then some p else none)
    match (interconvertible L bl.ty path).find? (fun q => unqual (L.typeAt bl.ty q) == unqual T) with
    | some q => return (if ← alive q then some (ptrTo L bl.ty b q) else none)
    | none => return none
  | _, _ => return none

/-- S75: storage an allocation function call returned whose object is the array of unsigned char a placement new-expression
created at its start (S68's `placeFirst`; no implicit object creation's choice, no S68 reuse): an array that can provide storage
([intro.object]/3) for a non-allocating call's region (`viewChoose`, `nonAllocAt`). -/
def callUCharArray (bl : Alloc) : Bool :=
  bl.call.isSome && !bl.noObj && !bl.implicit && bl.reuses.isNone && bl.reusedBy.isNone &&
    (match unqual bl.ty with | .array _ (.basic .uchar) _ => true | _ => false)

/-- S75: an array of unsigned char `viewChoose` creates no objects in: not within its lifetime, const, in storage an allocation
function call returned holding other objects than an array a placement new-expression created at its start (`callUCharArray`), or
in one of S68's reuse chains. Before S75 also an array new-expression's array (`Alloc.dynamic`) and every array in an allocation
function call's storage (`Formal/CastLife.lean`: `viewArrayBad_old`). -/
def viewArrayBad (bl : Alloc) : Bool :=
  !bl.live || bl.const || (bl.call.isSome && !callUCharArray bl) || bl.reuses.isSome || bl.reusedBy.isSome

/-- S76: whether the object at `path` of an object of type `root` is a bit-field ([class.bit]). -/
def isBitFieldAt (L : Layouts) (root : Ty) (path : List Nat) : Bool :=
  match path.getLast? with
  | none => false
  | some k => match L.typeAt root path.dropLast with
    | .classT id => ((L.cls? id).map fun c => (c.widths.getD k none).isSome).getD false
    | _ => false

/-- S81: the bit within its first byte at which the bit-field at `path` of an object of type `root` starts, and its width
(`ClassLayout.bitShifts`, `widths`); none for an object that is no bit-field (`isBitFieldAt`). -/
def bitFieldOf (L : Layouts) (root : Ty) (path : List Nat) : Option (Nat × Nat) :=
  match path.getLast? with
  | none => none
  | some k => match L.typeAt root path.dropLast with
    | .classT id => match L.cls? id with
      | some c => (c.widths.getD k none).map fun w => (c.bitShifts.getD k 0, w)
      | none => none
    | _ => none

/-- S76: what the bytes from `s` to `e` of a storage root's storage hold, from the objects within their lifetime that overlap them
(`objs`, by allocation, as `overlapObjs` gives them): `0`, every byte is one of a scalar object, no bit-field or reference, whose
value is indeterminate (`Alloc.indet`, [basic.indet]/1); `1`, every one is one of such an object whose value is erroneous (a cell
without a value); `2` otherwise: bytes with values, or whose values would come from an object representation (`Alloc.repr`), of a
bit-field, of no scalar object within its lifetime (padding, the storage of objects whose lifetime ended), or of both kinds. The
created objects' values are indeterminate, erroneous or not known (`Alloc.repr`) accordingly (MODEL.md 9.1's S76 [I]). For a
region within an array of unsigned char whose elements are within their lifetime, S70's test of the elements (`0` and `1` its two
cases, `2` its stop). -/
def bytesState (L : Layouts) (objs : List (Alloc × List RegionObj)) (s e : Nat) : Nat :=
  let leaves := objs.flatMap fun (al, os) => (os.filter fun o => match o.ty with
    | .classT _ | .array .. => false
    | _ => true).map fun o => (al, o)
  let plain := leaves.all fun (al, o) => !isBitFieldAt L al.ty o.path && (match o.ty with | .ref .. => false | _ => true)
  let ivs := leaves.map fun (_, o) => (max s o.off, min e (o.off + o.size))
  let covered := ivs.foldl (fun acc (lo, hi) => acc + (hi - lo)) 0 == e - s &&
    ivs.all fun (lo, hi) => (ivs.filter fun (lo2, hi2) => lo2 < hi && lo < hi2).length == 1
  let st : Alloc × RegionObj → Nat := fun (al, o) =>
    let ci := L.cellIndex al.ty o.path
    if al.indet.contains ci then (if al.repr.contains ci then 2 else 0)
    else match al.cells[ci]? with
      | some none => 1
      | _ => 2
  if !(plain && covered) then 2
  else if leaves.all (st · == 0) then 0
  else if leaves.all (st · == 1) then 1
  else 2

/-- S76: the objects within their lifetime overlapping the bytes from `s` to `e` of the storage root whose allocations are `fam`
(`rootFamily`), by allocation, as `endOverlapping` walks them (`overlapObjs`, `familyPaths`); a stop naming what the walk does not
model. -/
def familyOverlap (fam : List Nat) (s e : Nat) : M (List (Nat × List RegionObj)) := do
  let t := (← get).target
  let L := (← get).layouts
  fam.mapM fun x => do
    let al ← getAlloc x
    let base := (al.region.map (·.2)).getD 0
    match overlapObjs t L al s e 1000 [] al.ty base .obj with
    | .ok (os, _) => pure (x, familyPaths al (·.path) os)
    | .error what => viewNope what

/-- S80: the state of the cell `ci` of allocation `al` for `Repr.encode`, and why the machine does not know its bytes if it does
not: a value implicit object creation did not know (`Alloc.repr`), or a value whose representation is not modelled. -/
def cellScalar (al : Alloc) (ci : Nat) : Repr.Scalar × String :=
  if al.indet.contains ci then
    (if al.repr.contains ci then (.opaque, "bytes implicit object creation created an object over") else (.indet, ""))
  else match al.cells[ci]? with
    | some (some (.int v)) => (.int v, "")
    | some none => (.err, "")
    | _ => (.opaque, "the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance")

/-- S85 (a bug since S81): the records of the dynamic type among the objects `os` a storage walk found (`overlapObjs`): of each class
object whose class has a record of its own (`ClassLayout.vptr`: a dynamic class without a primary base, whose record is where the
Itanium virtual table pointer is, its first 8 bytes), a leaf whose bytes are opaque (`plain` false), as DESIGN.md component 1's
S80 entry makes them (a pointer's bytes, which need provenance). Before, those bytes were no leaf's and read as padding (`padAt`):
erroneous in an automatic object, zero in a static one. -/
def recordLeaves (L : Layouts) (os : List RegionObj) : List Repr.Leaf :=
  os.filterMap fun o => match o.ty with
    | .classT id => if ((L.cls? id).map (·.vptr)).getD false then
        some { off := o.off, ty := .basic .ulong, val := .opaque, plain := false } else none
    | _ => none

/-- S80: the scalar objects within their lifetime overlapping a region (`familyOverlap`'s objects, by allocation), for
`Repr.regionBytes`: each with its offset in the storage root's storage, its type, its cell's state (`cellScalar`) and whether its
bytes are its object representation (not a bit-field nor a reference). -/
def regionLeaves (L : Layouts) (objs : List (Alloc × List RegionObj)) : List Repr.Leaf :=
  objs.flatMap (fun (al, os) => (os.filter fun o => match o.ty with | .classT _ | .array .. => false | _ => true).map (leafOf L al)) ++
    objs.flatMap fun (_, os) => recordLeaves L os
where
  /-- S81: the leaf of the scalar object `o` of allocation `al`, a bit-field's with its bits (`bitFieldOf`, `Leaf.field`). -/
  leafOf (L : Layouts) (al : Alloc) (o : RegionObj) : Repr.Leaf :=
    let fld := bitFieldOf L al.ty o.path
    { off := o.off, ty := o.ty, val := (cellScalar al (L.cellIndex al.ty o.path)).1,
      plain := fld.isNone && (match o.ty with | .ref .. => false | _ => true), field := fld }

/-- S80: the cells of `cnt` objects of the scalar type `T` implicit object creation creates over the bytes `bytes` (MODEL.md 9.1's
and 9.4's S80 [I], docs/UNCLEAR.md: reading (a), the values `bit_cast` would give, as [obj.lifetime]/5 says of
`start_lifetime_as`): for each, its cell, whether its value is indeterminate (`Alloc.indet`) and whether the machine does not know
it (`Alloc.repr`, S76's mark): `Repr.decode` of its `sizeof(T)` bytes, a value; a `bool` whose byte is no value representation of
`bool` the byte's value (`invalidBool`: undefined when read, [conv.lval]/3.3); indeterminate, erroneous; not known where a byte is
opaque (padding, a pointer's, a bit-field's, storage no object within its lifetime occupies) or the bytes mix those states. -/
def createdCells (t : Target) (L : Layouts) (T : Ty) (bytes : List Repr.Byte) (cnt : Nat) : List (Option Val × Bool × Bool) :=
  let sz := Repr.size t L T
  (List.range cnt).map fun k =>
    match Repr.decode t L T ((bytes.drop (k * sz)).take sz) with
    | .val v => (some (.int v), false, false)
    | .invalid x => (some (.int x), false, false)
    | .indet => (none, true, false)
    | .err => (none, false, false)
    | .opaque => (none, true, true)

/-- S80: whether `viewChoose` gives the objects it creates of type `T` the values of the bytes they are created over
(`createdCells`): where `bytesState` says the bytes are not all indeterminate nor all erroneous (`2`; those two cases are S76's),
for a scalar type whose representation the policy models. -/
def decodesAt (L : Layouts) (st : Nat) (T : Ty) : Bool :=
  st == 2 && ((Repr.reprBasic L T).isSome || (match T with | .classT _ => true | _ => false))

/-- S81: the scalar subobjects of an object of type `ty` at `q` (paths from the created object) and byte offset `off`, for
`createdObjCells`: each with its type, its offset and, for a bit-field, its bits (`Part.bits`); none within a union (implicit
object creation begins no union member's lifetime, MODEL.md 9.4's S69 [I]) or a reference (S71: not begun). Base class
subobjects are walked as members (an implicit-lifetime class has no virtual base class). -/
def scalarParts (t : Target) (L : Layouts) : Nat → List Nat → Ty → Nat → List (List Nat × Ty × Nat × Option (Nat × Nat))
  | 0, _, _, _ => []
  | f + 1, q, ty, off => match ty with
    | .array _ et n =>
      let es := (L.sizeAlign t et).1
      (List.range n).flatMap fun k => scalarParts t L f (q ++ [k]) et (off + k * es)
    | .classT id => match L.cls? id with
      | some c =>
        if c.isUnion then []
        else (classKids c false q off).flatMap fun (kq, kt, ko, kp) => match kp with
          | .bits sh w => [(kq, kt, ko, some (sh, w))]
          | _ => scalarParts t L f kq kt ko
      | none => []
    | .ref .. => []
    | _ => [(q, ty, off, none)]

/-- S81: the cell of a scalar implicit object creation creates with the value `d` (`Repr.decode`, `Repr.decodeField`), as
`createdCells` makes it. -/
def cellOfDecoded : Repr.Decoded → Option Val × Bool × Bool
  | .val v => (some (.int v), false, false)
  | .invalid x => (some (.int x), false, false)
  | .indet => (none, true, false)
  | .err => (none, false, false)
  | .opaque => (none, true, true)

/-- S81: the cells of `cnt` objects of the class type `T` implicit object creation creates over the bytes from `s` (of the storage
root) on, which the scalar objects `leaves` occupy with the padding state `pad` (MODEL.md 9.4's S81 [I]: reading (a), [obj.lifetime]/5's
"the contents of the storage", padding and bit-field bits of the old objects included, docs/UNCLEAR.md): each scalar subobject's
`Repr.decode` of its bytes, a bit-field's `Repr.decodeField` of its bits; a union's cells and the others not known (S76's mark). -/
def createdObjCells (t : Target) (L : Layouts) (T : Ty) (leaves : List Repr.Leaf) (pad : Nat → Repr.Pad) (s cnt : Nat) :
    List (Option Val × Bool × Bool) :=
  let sz := Repr.size t L T
  let parts := scalarParts t L 1000 [] T 0
  (List.range cnt).flatMap fun k =>
    let base := s + k * sz
    let one := parts.foldl (fun (acc : Array (Option Val × Bool × Bool)) x =>
      acc.set! (L.cellIndex T x.1) (cellOfDecoded (partDecoded t L leaves pad base x))) (Array.replicate (L.cellCount T) (none, true, true))
    one.toList
where
  /-- The value of the scalar subobject `x` (`scalarParts`) of the object at byte `base`: `Repr.decode` of its bytes, a
  bit-field's `Repr.decodeField` of its bits. -/
  partDecoded (t : Target) (L : Layouts) (leaves : List Repr.Leaf) (pad : Nat → Repr.Pad) (base : Nat)
      (x : List Nat × Ty × Nat × Option (Nat × Nat)) : Repr.Decoded :=
    let (_, ty, off, fld) := x
    match fld with
    | none => Repr.decode t L ty (Repr.regionBytesP t L leaves pad (base + off) (base + off + Repr.size t L ty))
    -- S82: of a bit-field wider than its type its value bits (`Layouts.valueWidth`), the extra bits padding bits
    | some (sh, w) =>
      let vw := L.valueWidth t ty w
      Repr.decodeField t L ty vw (Repr.regionBits t L leaves pad (8 * (base + off) + sh) vw)

/-- S80: allocation `al` with its cells from `base` on given by `cs` (`createdCells`), their marks of indeterminate and not known
values replaced. -/
def applyCreated (al : Alloc) (base : Nat) (cs : List (Option Val × Bool × Bool)) : Alloc :=
  let rng := (List.range cs.length).map (base + ·)
  let cells := cs.zipIdx.foldl (fun acc (c, k) => acc.set! (base + k) c.1) al.cells
  let ind := (cs.zipIdx.filter fun (c, _) => c.2.1).map fun (_, k) => base + k
  let rep := (cs.zipIdx.filter fun (c, _) => c.2.2).map fun (_, k) => base + k
  { al with cells := cells, indet := ind ++ al.indet.filter (!rng.contains ·), repr := rep ++ al.repr.filter (!rng.contains ·) }

/-- S84: the bit ranges `[lo, hi)`, from the start of an object of type `T` implicit object creation creates, of the value
representations of its scalar subobjects (`scalarParts`): a scalar's bytes, a bit-field's value bits (`Layouts.valueWidth`). Every
other bit of it is a padding bit ([basic.types.general]/2): padding, the bytes of a union, no member of which implicit object creation
makes active (MODEL.md 9.4's S69 [I]), an empty class's byte, the extra bits of a bit-field wider than its type ([class.bit]/1). -/
def valueBits (t : Target) (L : Layouts) (T : Ty) : List (Nat × Nat) :=
  (scalarParts t L 1000 [] T 0).map fun (_, ty, off, fld) => match fld with
    | none => (8 * off, 8 * (off + Repr.size t L ty))
    | some (sh, w) => (8 * off + sh, 8 * off + sh + L.valueWidth t ty w)

/-- S84: the padding state of the padding bits of one byte of a created object, from the states the storage's bits had before the
creation (`bs`, the byte's eight bits the least significant first: `some b` for a padding bit, whose state was `b`, `none` for a value
bit): none without a padding bit; else by [basic.indet]/1's order (as `Repr.bitsState`: an indeterminate bit first, then one the
machine does not know, then an erroneous one), else their values (`Repr.Pad.ofByte`: `zero` where all are 0). Exact for every read of
the byte (`Repr.ofBits` of the byte's bits takes the same order: `Formal/CreatedPad.lean`). -/
def padOfBits (bs : List (Option Repr.Bit)) : Option Repr.Pad :=
  let ps := bs.filterMap id
  if ps.isEmpty then none
  else if ps.any (· == .indet) then some .indet
  else if ps.any (· == .opaque) then some .opaque
  else if ps.any (· == .err) then some .err
  else some (Repr.Pad.ofByte ((bs.zipIdx.filter fun (b, _) => b == some (.val true)).foldl (fun acc (_, j) => acc + 2 ^ j) 0))

/-- S84: byte ranges `(lo, hi, p)` with one padding state, from a list of bytes with their states in increasing order: consecutive
bytes with the same state joined. -/
def coalescePads : List (Nat × Repr.Pad) → List (Nat × Nat × Repr.Pad)
  | [] => []
  | (x, p) :: rest => match coalescePads rest with
    | (lo, hi, q) :: more => if lo == x + 1 && q == p then (x, hi, p) :: more else (x, x + 1, p) :: (lo, hi, q) :: more
    | [] => [(x, x + 1, p)]

/-- S88: the bytes `[lo, hi)`, from the first byte of an object of type `ty` at byte `off`, of each union subobject of it that is not
within another union subobject (the union itself where `ty` is one): through arrays' elements, classes' base class subobjects (the
class's of a copy has no virtual base class: semantic analysis copies a polymorphic class memberwise, never by its cells) and
non-static data members, a bit-field none (`classKids`). -/
def unionRanges (t : Target) (L : Layouts) : Nat → Ty → Nat → List (Nat × Nat)
  | 0, _, _ => []
  | f + 1, ty, off => match ty with
    | .array _ et n =>
      let es := (L.sizeAlign t et).1
      (List.range n).flatMap fun k => unionRanges t L f et (off + k * es)
    | .classT id => match L.cls? id with
      | some c =>
        if c.isUnion then [(off, off + (L.sizeAlign t ty).1)]
        else (classKids c false [] off).flatMap fun (_, kt, ko, kp) => match kp with
          | .bits .. => []
          | _ => unionRanges t L f kt ko
      | none => []
    | _ => []

/-- S88 (MODEL.md 9.1's S88 [D]): the padding states a class value read from the object of type `ty` at byte `lo` of allocation `a`
carries (`Val.obj`): over the bytes of each of its outermost union subobjects (`unionRanges`), each byte's padding state in `a`
(`padAt`: opaque where the machine does not know it, `padKnown`), by offsets from the object's first byte, in ranges
(`coalescePads`); `none` beyond 65536 such bytes. A union's copy copies its object representation ([class.copy.ctor]/16,
[class.copy.assign]/13), of which the cells carry the value representation of the active member. -/
def unionPads (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (lo : Nat) : Option (List (Nat × Nat × Repr.Pad)) :=
  let us := unionRanges t L 1000 ty 0
  if us.foldl (fun n (l, h) => n + (h - l)) 0 > 65536 then none
  else some (us.flatMap fun (ul, uh) => coalescePads ((List.range (uh - ul)).map fun k => (ul + k, padAt a (lo + ul + k))))

/-- S84: the padding states of the padding bytes of `cnt` objects of type `T` implicit object creation creates from byte `s` of the
storage root on, by their own offsets from `off0` (MODEL.md 9.4's S84 [I]: [obj.lifetime]/5's "The object representation of a is the
contents of the storage prior to the call", reading (a) extended to the created objects' padding bits): each byte with a padding bit
(`valueBits`), by `padOfBits` of the bits the storage held before the creation (`bitAt`, the region's bits as `Repr.regionBits`
gives them, the old objects' value bits and their padding states, `familyPadAt`), in ranges (`coalescePads`). -/
def createdPads (t : Target) (L : Layouts) (T : Ty) (bitAt : Nat → Repr.Bit) (s off0 cnt : Nat) : List (Nat × Nat × Repr.Pad) :=
  let sz := Repr.size t L T
  let vb := valueBits t L T
  let masks : List (List Bool) := (List.range sz).map fun b =>
    (List.range 8).map fun j => !(vb.any fun (lo, hi) => lo ≤ 8 * b + j && 8 * b + j < hi)
  coalescePads ((List.range cnt).flatMap fun k => masks.zipIdx.filterMap fun (m, b) =>
    if m.any id then
      (padOfBits (m.zipIdx.map fun (isPad, j) => if isPad then some (bitAt (8 * (s + k * sz + b) + j)) else none)).map
        fun p => (off0 + k * sz + b, p)
    else none)

/-- S84: of the cells of `cnt` objects of type `T` implicit object creation creates from byte `s` on (indexed as `createdObjCells`
and `createdCells` give them), those whose scalar's bytes hold a byte whose padding state is `Repr.Pad.wideStore` (the extra bits of a
bit-field wider than its type after a store to it), for `reprStop`'s message (`Alloc.reprWide`). -/
def createdWide (t : Target) (L : Layouts) (T : Ty) (pad : Nat → Repr.Pad) (s cnt : Nat) : List Nat :=
  let sz := Repr.size t L T
  let wideIn (lo hi : Nat) : Bool := (List.range (hi - lo)).any fun k => pad (lo + k) == .wideStore
  match T with
  | .classT _ =>
    let parts := scalarParts t L 1000 [] T 0
    let n := L.cellCount T
    (List.range cnt).flatMap fun k =>
      let base := s + k * sz
      (parts.filter fun (_, ty, off, fld) => match fld with
        | none => wideIn (base + off) (base + off + Repr.size t L ty)
        | some (sh, w) =>
          let st := 8 * (base + off) + sh
          wideIn (st / 8) ((st + L.valueWidth t ty w + 7) / 8)).map fun (q, _, _, _) => k * n + L.cellIndex T q
  | _ => (List.range cnt).filter fun k => wideIn (s + k * sz) (s + (k + 1) * sz)

/-- S84: allocation `al` with the marks `Alloc.reprWide` of its `n` cells from `base` on given by `ws` (indices among them). -/
def markWide (al : Alloc) (base n : Nat) (ws : List Nat) : Alloc :=
  let rng := (List.range n).map (base + ·)
  { al with reprWide := ws.map (base + ·) ++ al.reprWide.filter (!rng.contains ·) }

/-- S70: implicit object creation's choice in the region of a non-allocating call (`Alloc.viewOf`, the allocation `a`), at the
first operation through type `ty` (`arith`: pointer arithmetic on a pointer to `ty`) on the pointer to its start (MODEL.md 9.1's
S70 and S76 [D]s, 9.4's S70 and S76 [I]s). The empty set where it gives the operation defined behavior (`viewTarget`): the pointer
argument, or the object of the type pointer-interconvertible with what it points to, within its lifetime (S76), which later uses of
the result read as the argument (`canonStart`); no lifetime ends. Otherwise the objects /13 creates for the operation to be
defined, an array of `ty` at the region's start, can be created only as implicit-lifetime objects that fit (`createsAlive`, the
region's size, [basic.align]/1), else undefined under every choice (as S68's `implicitChoose`), and not within the storage of a const
complete object with static or automatic storage duration ([basic.life]/12, undefined). S76: in the storage of any object of the
region's storage root (before S76 only an array of unsigned char that was the pointer argument's allocation holding no object a
placement new-expression created, every byte of the region indeterminate or every one erroneous; a stop otherwise). An array of
unsigned char within its lifetime the first object fits in provides storage for them ([intro.object]/3), the innermost bounding the
array of created objects, and it and the objects it is within keep their lifetimes (nested, [intro.object]/4), its elements in the
region ending theirs (S70's case, the conditions on the array kept); every other object within its lifetime whose storage the
created objects overlap ends its lifetime ([basic.life]/2, `endOverlapping`, `Alloc.partly` where a subobject lies outside). An
object of the type whose storage is exactly the first created object's, a complete object or a subobject whose containing object
is within its lifetime, is what that object becomes or transparently replaces ([intro.object]/2, [basic.life]/9, /10: the call
"creates" one object of the type there, which the result then points to; S62's reuse at its place, `reusedAlloc`), within its
lifetime or not; otherwise the maximal array of `ty` is a region allocation of the root as S69's (`a` itself). The created
objects' values are those `bytesState` gives: indeterminate, erroneous, or not known (`Alloc.repr`, their reads stopping: MODEL.md
9.1's S76 [I], docs/UNCLEAR.md). Stops: the array of unsigned char within a union, under construction or destruction, or with
elements a destructor or pseudo-destructor call ended, or in storage S70 does not create objects in (`viewArrayBad`); an object
under construction or destruction, a union or an object within one among those ending; an object the maximal array would end that
lies outside its first element's storage and is no element of the array providing storage (a set of fewer objects keeps it, MODEL.md
9.4's S76 [I]); two objects the first could become, or one with more objects after it; the alignment depending on the root's
address. `none` once objects were created in `a`, a pointer to the object an exact one became otherwise. -/
def viewChoose (a : Nat) (ty : Ty) (arith : Bool) : M (Option Ptr) := do
  let al ← getAlloc a
  let some (p, _) := al.viewOf | return none
  let T := unqual ty
  if let some q ← viewTarget p T arith then
    modify fun st => { st with allocs := st.allocs.set! a { al with viewOf := some (p, true) } }
    return some q
  let t := (← get).target
  let L := (← get).layouts
  let n := (al.call.map (·.1)).getD 0
  let (sz, algn) := L.sizeAlign t T
  if sz == 0 || sz > n then
    ub "[intro.object]/13, /14" s!"an operation through a type of {sz} bytes on the pointer a call of a non-allocating form returned for a region of {n} bytes, in which implicit object creation creates no object of that type, while the object the pointer argument points to does not give the operation defined behavior: no set of implicitly created objects gives the program defined behavior"
  if !createsAlive L 1000 T then
    match T with
    | .classT id =>
      if !arith && !(((L.cls? id).map fun c => c.implicitLifetime && !c.dynamic).getD false) then
        ub "[intro.object]/13, [basic.lval]/11" "an access, member access or member function call through a glvalue of a class that is not an implicit-lifetime class on the pointer a call of a non-allocating form returned, where the object its pointer argument points to is not of that class: implicit object creation creates no object of the class there"
    | _ => pure ()
    viewNope "an object some of whose subobjects are not of implicit-lifetime types, or an array of a class that is not an implicit-lifetime class for pointer arithmetic, is wanted"
  -- S76: the region of the storage root `r` from offset `s` (MODEL.md 9.1's S76 [D])
  let (r, s) := al.region.getD (a, 0)
  let rl ← getAlloc r
  if rl.reuses.isSome || rl.reusedBy.isSome then
    viewNope "the storage is that of an allocation function call a placement new-expression reused at its start (S68)"
  -- [basic.life]/12: every set of objects giving the operation defined behavior creates objects within that storage
  if rl.const && !rl.constNew then
    ub "[basic.life]/12, [intro.object]/13" "implicit object creation by a call of a non-allocating form within the storage of a const complete object with static or automatic storage duration, where the object the pointer argument points to does not give the operation defined behavior"
  if rl.const then viewNope "the storage is that of a const object a placement new-expression created"
  let fam ← rootFamily r
  for x in fam do
    if (← getAlloc x).const then viewNope "part of the storage is that of a const object a placement new-expression created"
  -- the arrays of unsigned char within their lifetime the first created object fits in ([intro.object]/3: they provide storage)
  let uchar : Ty → Bool := fun u => match unqual u with | .array _ (.basic .uchar) _ => true | _ => false
  let firstObjs ← familyOverlap fam s (s + sz)
  let provs := firstObjs.flatMap fun (x, os) => (os.filter fun o => uchar o.ty && o.off ≤ s && s + sz ≤ o.off + o.size).map (x, ·)
  for (x, o) in provs do
    let xl ← getAlloc x
    if viewArrayBad xl then
      viewNope "the array of unsigned char is not an object within its lifetime that is not const, or is in storage an allocation function returned holding other objects"
    -- S76: elements whose lifetime a reuse ended (`Alloc.reused`: the objects over them are among those the choice considers) no
    -- longer stop; those a destructor or pseudo-destructor call ended do
    if !(L.unionSteps xl.ty [] o.path).isEmpty || xl.ended.any (fun q => o.path.isPrefixOf q && !xl.reused.contains q) ||
        !(xl.states.all fun (q, st) => !q.isPrefixOf o.path || st == .constructed) then
      viewNope "the array of unsigned char is within a union, under construction or destruction, or some of its elements ended their lifetimes"
  let cnt : Nat := match (provs.map fun (_, o) => o.off + o.size : List Nat).min? with
    | some hi => min n (hi - s) / sz
    | none => n / sz
  let ac := alignCase (storageBaseAlign t L rl) algn s
  if ac == 1 then
    ub "[basic.align]/1, [intro.object]/13" s!"an operation through a type whose alignment requirement ({algn} bytes) the start of the region of a non-allocating call does not meet (at offset {s} of storage aligned to {storageBaseAlign t L rl} bytes): no object of the type can be created there"
  if ac == 2 then
    viewNope s!"the region's start meets the alignment requirement of the type ({algn} bytes) only if the complete object is placed at an address the policy does not guarantee"
  -- [intro.object]/2, [basic.life]/9: an object of the type whose storage is exactly the first created object's
  let cands ← (·.flatten) <$> fam.mapM fun x => do
    let xl ← getAlloc x
    let xb := (xl.region.map (·.2)).getD 0
    match exactObjs t L s (s + sz) (fun u => unqual u == T) 1000 [] xl.ty xb .obj with
    | .error what => viewNope what
    | .ok qs0 =>
      let qs := familyPaths xl id qs0
      pure ((qs.filter fun q => q == [] || (
          let pre := q.dropLast
          !endedAlong xl pre &&
          (unionSteps L xl.ty [] q).all (fun (u, j) => (u ++ [j]).length == q.length ||
            (match xl.cells[L.cellIndex xl.ty u]? with | some (some (.int v)) => v == Int.ofNat j | _ => false)) &&
          (match stateOf L xl pre with | none | some .constructed => true | _ => false))).map fun q => (x, q))
  let keep : Option Loc := match cands with
    | [(x, q)] => some { alloc := x, path := q }
    | _ => none
  if cands.length > 1 then
    viewNope "two objects of the type, whose storage is exactly that of the object created at the region's start, could each be the one it becomes or transparently replaces"
  if keep.isSome && Nat.blt 1 cnt then
    viewNope "an object of the type whose storage is exactly that of the object created at the region's start, which it would become or transparently replace ([intro.object]/2, [basic.life]/9), is there, with room for more created objects after it"
  if let some kl := keep then
    if !(L.unionSteps (← getAlloc kl.alloc).ty [] kl.path).isEmpty then
      viewNope "a member of a union of the type, whose storage is exactly that of the object created at the region's start, is there, which it would become, making it active (implicit object creation begins no union member's lifetime, MODEL.md 9.4's S69 [I])"
  let e := s + cnt * sz
  let nest : Option (Nat × Nat) ← match keep with
    | some kl => do
      let xl ← getAlloc kl.alloc
      pure (match xl.region with
        | some (_, xo) => some (xo, xo + (L.sizeAlign t xl.ty).1)
        | none => if kl.path == [] then some (s, e) else none)
    | none => pure (some (s, e))
  let objs ← familyOverlap fam s e
  let provsE : List (Nat × List Nat) := match nest with
    | none => []
    | some (ns, ne) => objs.flatMap fun (x, os) => (os.filter fun o => uchar o.ty && o.off ≤ ns && ne ≤ o.off + o.size &&
        keep.all fun kl => kl.alloc != x).map fun o => (x, o.path)
  -- the objects whose lifetime the created objects end ([basic.life]/2)
  for (x, os) in objs do
    let xl ← getAlloc x
    for o in os do
      if regionSurvives provsE keep x o.path then continue
      match stateOf L xl o.path with
      | some .started | some .basesConstructed | some .startedDestructing | some .destructingBases =>
        viewNope "an object under construction or destruction occupies part of the region"
      | _ => pure ()
      if (match o.ty with | .classT id => ((L.cls? id).map (·.isUnion)).getD false | _ => false) ||
          !(L.unionSteps xl.ty [] o.path).isEmpty then
        viewNope "the created objects would end the lifetime of a union or of an object within one"
      if o.off ≥ s + sz && !(provsE.any fun (y, pp) => y == x && o.path.length == pp.length + 1 && pp.isPrefixOf o.path) then
        viewNope "the maximal array of the type would end the lifetime of an object outside the storage of its first element that a set of fewer implicitly created objects keeps"
  let objsA ← objs.mapM fun (x, os) => do pure (← getAlloc x, os)
  let st := bytesState L objsA s e
  -- S80: the region's bytes before the reuse, from which the created objects of a scalar type get their values (`createdCells`;
  -- before S80 `Alloc.repr` for every case `2` of `bytesState`)
  -- S81: with the bits of bit-fields and the padding state of the root's storage (`padAt`, before the reuse), and for an object of
  -- a class type each scalar subobject's (`createdObjCells`; before S81 regionBytes, padding and bit-fields opaque, and a class's
  -- cells S76's mark)
  let leaves := regionLeaves L objsA
  -- S84: each byte's padding state from the allocation of the root's family that holds it (`familyPadAt`; before S84 the root's
  -- `padAt` alone)
  let famA ← fam.mapM fun x => do pure (x, ← getAlloc x)
  let pad : Nat → Repr.Pad := familyPadAt t L rl famA
  let bytes := Repr.regionBytesP t L leaves pad s e
  let created (k : Nat) : List (Option Val × Bool × Bool) := match T with
    | .classT _ => createdObjCells t L T leaves pad s k
    | _ => createdCells t L T bytes k
  let decodes := decodesAt L st T
  -- S84: the created objects' padding states from the storage's bits before the creation (`createdPads`; before S84 not known), and
  -- the cells over the extra bits of a wide bit-field after a store (`createdWide`, `Alloc.reprWide`)
  let bitAt : Nat → Repr.Bit := fun i => (Repr.regionBits t L leaves pad i 1).headD .opaque
  let anyWide := famA.any fun (_, b) => b.pads.any fun (_, _, p) => p == .wideStore
  let wideOf (cs : List (Option Val × Bool × Bool)) (k : Nat) : List Nat :=
    if anyWide then (createdWide t L T pad s k).filter fun j => (cs.getD j (none, false, false)).2.2 else []
  endOverlapping r s e keep nest
  match keep with
  | some kl =>
    -- the object the call creates there becomes or transparently replaces the one there (S62's reuse at its place)
    let xl ← getAlloc kl.alloc
    let i := L.cellIndex xl.ty kl.path
    let m := L.cellCount T
    let rng := (List.range m).map (i + ·)
    let xl' := reusedAlloc xl kl.path i m
    let xl'' : Alloc := if st == 1 then { xl' with indet := xl'.indet.filter (!rng.contains ·) }
      else if decodes then (let cs := created 1; markWide (applyCreated xl' i cs) i cs.length (wideOf cs 1))
      else if st == 2 then { xl' with repr := rng ++ xl'.repr.filter (!rng.contains ·) } else xl'
    let q := ptrTo L xl.ty kl.alloc kl.path
    modify fun st => { st with allocs := st.allocs.set! kl.alloc xl'' }
    -- S81: the created object's padding, its storage's contents (reading (a)), which the machine does not keep: not known; S84:
    -- each padding byte's state from the storage's bits before the creation (`createdPads`), the others not known
    let (plo, phi) := subRange t L xl.ty kl.path
    setPads kl.alloc plo phi .opaque
    for (lo, hi, pp) in createdPads t L T bitAt s plo 1 do setPads kl.alloc lo hi pp
    let al ← getAlloc a
    modify fun st => { st with allocs := st.allocs.set! a { al with viewOf := some (q, true) } }
    return some q
  | none =>
    let aty := Ty.array false T cnt
    let cells := noCells L aty
    let all := List.range cells.size
    let al ← getAlloc a
    let al' : Alloc := { al with ty := aty, cells := cells, noObj := false, implicit := true, viewOf := none,
                                 indet := if st == 1 then [] else all, repr := if st == 2 then all else [] }
    let al' := if decodes then (let cs := created cnt; markWide (applyCreated al' 0 cs) 0 cs.length (wideOf cs cnt)) else al'
    modify fun st => { st with allocs := st.allocs.set! a al' }
    -- S84: the created objects' padding states, by `a`'s own offsets (a region allocation's, `padKnown`; before S84 not known)
    for (lo, hi, pp) in createdPads t L T bitAt s 0 cnt do setPads a lo hi pp
    return none

/-- S70: a location `l` whose allocation is a non-allocating call's region (`Alloc.viewOf`), for an operation through `ty`: where
implicit object creation chose (or now chooses) the empty set, the location of what the pointer argument points to, as S68
resolves it (`resolveAt0`); where it chose objects, `l` in the region allocation holding them. Every other location unchanged. -/
def viewLoc (l : Loc) (ty : Ty) : M (Option Loc) := do
  if l.path != [] then return none
  let al ← getAlloc l.alloc
  let some (q, done) := al.viewOf | return none
  if !al.live then return none
  let q? ← if done then pure (some q) else viewChoose l.alloc ty false
  match q? with
  | some q =>
    match allocOf q, objectPath q with
    | some b, some path => return some { alloc := b, path := path }
    | _, _ => return none
  | none => return none

/-- S71: a pointer value other than the storage's start designates an element of the array implicit object creation created in
allocation `a`, or arithmetic used it (`Alloc.arith`): from now on its choice is not revised (`implicitRevise`). -/
def markArith (a : Nat) : M Unit := do
  let al ← getAlloc a
  if al.implicit && !al.arith then
    modify fun st => { st with allocs := st.allocs.set! a { al with arith := true } }

/-- S73: an operation needed `k` elements of the array implicit object creation created in allocation `a` (`Alloc.need`). -/
def markNeed (a k : Nat) : M Unit := do
  let al ← getAlloc a
  if al.implicit && al.call.isSome && k > al.need then
    modify fun st => { st with allocs := st.allocs.set! a { al with need := k } }

/-- S71: implicit object creation's choice in the storage `a` of an allocation function call revised for an operation through
type `ty` (`arith`: pointer arithmetic on a pointer to `ty`) at its start that the array chosen first gives no defined behavior
(MODEL.md 9.1's S71 [D], 9.4's S71 [I]): `K` restricted by the operations so far still holds a member with an object of `ty` at the
start where every earlier operation keeps its meaning, which the machine moves to when what those operations constrained is
carried over: the array chosen first is of a scalar type `E` and no pointer value but the storage's start ever designated one of its
elements or did arithmetic on it (`Alloc.arith`), so only its first element was used, through the start; no placement
new-expression created that element (`Alloc.placedFirst`), no construction state, region, reuse or other object is there. The new
choice is the maximal array of `ty` that fits, as S68 chooses, provided an object of type `E` pointer-interconvertible with its
first element ([basic.compound]/5) is there whose lifetime the creation begins, not within a union: that object takes the first
element's value, its indeterminate mark and the end of its lifetime (a pseudo-destructor call's), every other cell indeterminate.
`true` once revised; `false`, nothing changed, otherwise. -/
def implicitRevise (a : Nat) (ty : Ty) (arith : Bool) : M Bool := do
  let al ← getAlloc a
  let L := (← get).layouts
  let t := (← get).target
  let T := unqual ty
  let some (n, _) := al.call | return false
  let .array _ E _ := al.ty | return false
  let scalar : Ty → Bool := fun u => match u with | .classT _ | .array .. => false | _ => true
  if !al.implicit || !al.live || al.arith || al.placedFirst || al.viewOf.isSome || al.region.isSome || al.reuses.isSome ||
      al.reusedBy.isSome || !al.regions.isEmpty || al.around.isSome || al.const || !al.states.isEmpty ||
      !al.vacant.isEmpty || !scalar (unqual E) || al.ended.any (· != [0]) || !al.repr.isEmpty then return false
  let (sz, algn) := L.sizeAlign t T
  if sz == 0 || sz > n || algn > al.storageAlign then return false
  let ps? := if arith then elemUnbegun L T else if implicitLifetimeTy L T then unbegunPaths L 1000 T else none
  let some ps := ps? | return false
  let m := n / sz
  let nty := Ty.array false T m
  if m * ps.length > newArrayCellLimit || L.cellCount nty > newArrayCellLimit then return false
  let es := unbegunIn ps 0 m
  -- the object there of type `E`, or one type-accessible through `E` by its value ([basic.lval]/11: the corresponding signed or
  -- unsigned type, `typeAccess`), whose value has the first element's representation ([basic.fundamental]/3, `accessValue`)
  -- S73: among the objects at the start (`startObjs`), so also the first element of an array there (an array of arrays of `E`
  -- for an array-to-pointer conversion, a class's array member); before S73 among those pointer-interconvertible with the new
  -- first element
  let qs := startObjs L nty
  match qs.find? (fun q => unqual (L.typeAt nty q) == unqual E) <|>
      qs.find? (fun q => scalar (L.typeAt nty q) && typeAccess E (L.typeAt nty q) == .value) with
  | none => return false
  | some q =>
    if !(L.unionSteps nty [] q).isEmpty || es.any (·.isPrefixOf q) then return false
    let ci := L.cellIndex nty q
    let v := (al.cells[0]?.getD none).map (accessValue t E (L.typeAt nty q))
    let cells := (noCells L nty).set! ci v
    let indet := (List.range cells.size).filter fun j => j != ci || al.indet.contains 0
    let ended := es ++ (if al.ended.contains [0] then [q] else [])
    let al' : Alloc := { al with ty := nty, cells := cells, indet := indet, ended := ended, unbegun := es, arith := arith }
    modify fun st => { st with allocs := st.allocs.set! a al' }
    return true

/-- S73: why implicit object creation's choice at the start of the storage `al` of an allocation function call, an array of `E`,
is not revised for an operation through another type where some set of implicitly created objects could give it defined behavior
(MODEL.md 9.1's S73 [D]): arithmetic or a pointer to an element used the array (`Alloc.arith`), so pointers into it would have to
designate the new objects' subobjects; or `E` is a class or array type, whose subobjects' locations an evaluation in progress may
hold (a member function call's object expression, evaluated before its arguments). The rest of a stop's message, or none. -/
def reviseCase (al : Alloc) (E : Ty) : Option String :=
  if !al.implicit then none
  else if al.arith then some "after pointer arithmetic or a pointer to an element used them, which would need the choice revised where pointers into the old objects exist (a revision after arithmetic), is not in the reference yet"
  else match unqual E with
    | .classT _ | .array .. => some "of a class or array type, which would need the choice revised where locations within the old objects may be held by an evaluation in progress (a revision of a class or array chosen first), is not in the reference yet"
    | _ => none

/-- S73: what the earlier operations at the start of the storage `al` of an allocation function call required, for `kEmpty`: the
object at the start they used, of type `H` (an array implicit object creation created: its element type, `here`; otherwise the
object a placement new-expression created, its type), the number of elements of an array of `H` they needed (`Alloc.need`; one
object otherwise), and how `H` compares (an object implicit object creation created for an access through `H` may be of its
signed or unsigned counterpart, `normAccess`; once arithmetic used it, or a new-expression created it, of `H` itself). -/
def startUse (al : Alloc) (here : Ty) : Ty × Nat × (Ty → Ty) :=
  if al.implicit then (here, al.need, if al.arith then unqual else normAccess) else (al.ty, 1, unqual)

/-- S68: the object an operation through a glvalue of type `ty` designates where its location `l` is the start of the storage
of an allocation function call (path `[]`), which a pointer to the start formed before an object was there, or of another
type, designates (MODEL.md 9.1's S68 [D]): holding no object, implicit object creation's choice for `ty` (`implicitChoose`),
the first element of the array chosen; then the object at the start of that type ([basic.lval]/11) or pointer-interconvertible
with it ([basic.compound]/5: [expr.static.cast]/12 gives such a pointer, [intro.object]/14 a pointer to a suitable created
object), an implicitly created array's first element first; otherwise undefined where no object of a type `ty` is
type-accessible through can be within its lifetime there (`unrelatedAt`), else a stop. Every other location unchanged. -/
def resolveAt0 (l : Loc) (ty : Ty) : M Loc := do
  if l.path != [] then return l
  let al0 ← getAlloc l.alloc
  if al0.call.isNone then return l
  let a ← curAlloc l.alloc
  let al ← getAlloc a
  if !al.live then return { l with alloc := a }
  let L := (← get).layouts
  let T := unqual ty
  if al.noObj then
    implicitChoose a ty false
    return { alloc := a, path := [0] }
  -- the object at the start, an array's first element, and the objects pointer-interconvertible with that; S73: the objects at
  -- the start a pointer to it can point to (`startObjs`, which begins with these)
  let first : List Nat := match L.typeAt al.ty [] with
    | .array .. => [0]
    | _ => []
  -- S84: only objects within the active members of the unions on their paths (`activeAlong`)
  let starts : List (List Nat) := (startObjs L al.ty).filter (activeAlong L al)
  -- S70: else a scalar object there that is type-accessible through the glvalue by its value ([basic.lval]/11: the signed or
  -- unsigned type corresponding to it, char or unsigned char on a narrow character type; `typeAccess`)
  match starts.find? (fun q => unqual (L.typeAt al.ty q) == T) <|>
      starts.find? (fun q => typeAccess T (L.typeAt al.ty q) == .value) with
  | some q => pure { alloc := a, path := q }
  | none =>
    let here := L.typeAt al.ty first
    if unrelatedAt L here T then
      ub "[basic.lval]/11, [basic.life]/8" "an access, member access or member function call through a glvalue of a type that no object at the start of the storage an allocation function returned is type-accessible through: whatever objects implicit object creation created there, none of such a type is within its lifetime at that address ([intro.object]/9, /13)"
    -- S71: the choice revised to an object of the type at the start where every earlier operation keeps its meaning
    if ← implicitRevise a ty false then return { alloc := a, path := [0] }
    -- S73: undefined where no set of implicitly created objects with an object type-accessible through the glvalue at the start
    -- keeps the earlier operations defined (`kEmpty`; MODEL.md 9.4's S73 [I])
    let (H, need, nH) := startUse al here
    if kEmpty L normAccess nH H need T then
      ub "[intro.object]/10, /13, [basic.lval]/11, [expr.add]/4" "an access through a glvalue of a type no object at the start of the storage an allocation function returned can be type-accessible through, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used"
    -- S80: through char or unsigned char, the object at the start, whose representation's byte 0 a read reads (`reprRead`; a
    -- modification stops, `reprWriteStop`): whichever object at the start the pointer points to, it is the storage's first byte
    -- (before S80 a stop)
    if accessChar T then return { alloc := a, path := first }
    if let some w := reviseCase al here then
      stop (.notYet s!"an access through a glvalue of another type than the objects implicit object creation created at the start of the storage an allocation function returned, {w}")
    stop (.notYet "an access through a glvalue of another type than the object at the start of the storage an allocation function returned, which implicit object creation or a placement new-expression created there, where an object of that type may be within its lifetime there ([intro.object]/13, [basic.lval]/11), is not in the reference yet")

/-- S70: the placement argument of a placement new-expression that points to the start of a non-allocating call's region before
implicit object creation chose (`Alloc.viewOf`): the empty set, the call's pointer argument, which the new-expression's own
invocation of the non-allocating form receives ([new.delete.placement]/2; the objects it creates reuse that storage, S62's and
S69's placement); every other pointer unchanged. -/
def commitView (p : Ptr) : M Ptr := do
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    match al.viewOf with
    | some (q, _) =>
      modify fun st => { st with allocs := st.allocs.set! a { al with viewOf := some (q, true) } }
      pure q
    | none => pure p
  | _ => pure p

/-- `resolveAt0`, after S70's region of a non-allocating call (`viewLoc`). -/
def resolveAt (l : Loc) (ty : Ty) : M Loc := do
  match ← viewLoc l ty with
  | some l' => resolveAt0 l' ty
  | none => resolveAt0 l ty

/-- S80: a modification through a glvalue of type `char` or `unsigned char` of an object of another type than a narrow character
type (MODEL.md 9.1's S80 [I], docs/UNCLEAR.md): [expr.assign]/2 (CWG2901) replaces the object's value with "the value congruent to
V" if the object is of integer type, and with V otherwise, where implementations replace byte 0 of its object representation (the
direction CWG2901 leaves to P1839, which the draft does not have): the two readings give different values, so a stop. -/
def reprWriteStop {α : Type} : M α :=
  stop (.notYet "a modification through a glvalue of type char or unsigned char of an object of another type than a narrow character type, whose value [expr.assign]/2 (CWG2901) replaces with the value congruent to the value written while implementations replace one byte of its object representation, is not in the reference yet")

/-- [basic.lval]/11: an object is type-accessible through a glvalue of its own type. A scalar glvalue for a class or array
object accesses its object representation; with `char` or `unsigned char` that is allowed (S70: not `signed char`, which /11
does not name), otherwise undefined. S70: a scalar object through a scalar glvalue by `typeAccess` (before S70 every such access
was accepted, its value read and written unconverted: a bug since the first commit, MODEL.md 9.1's S70 entry): similar types, and
the corresponding signed or unsigned type and `char` or `unsigned char` on a narrow character type, whose values `accessValue`
converts; `char` or `unsigned char` on another type reads the object representation (S80, `reprRead`; before, a stop), a
modification through it a stop (`write`, `reprWriteStop`); every other type undefined. -/
def checkAccess (a : Alloc) (l : Loc) (ty : Ty) (write : Bool := false) : M Unit := do
  let L := (← get).layouts
  let bad : M Unit := ub "[basic.lval]/11" "access to an object through a glvalue of an unrelated type"
  match ty, L.typeAt a.ty l.path with
  | .classT x, .classT y => if x == y then pure () else bad
  | .classT _, _ => bad
  | _, .classT _ | _, .array .. =>
    -- S80: a read through char or unsigned char reads byte 0 of the object's representation (`reprRead`); a modification stops
    -- (before S80 both a limit)
    if accessChar (unqual ty) then (if write then reprWriteStop else pure ()) else bad
  -- a reference, which is not an object ([dcl.ref]/1): the machine reads the cell holding what it refers to
  | _, .ref .. => pure ()
  | _, here =>
    match typeAccess ty here with
    | .same | .value => pure ()
    -- S80: a read, `reprRead` (before S80 a stop); a modification still a stop
    | .repr => if write then reprWriteStop else pure ()
    | .bad => ub "[basic.lval]/11" "access to an object of a scalar type through a glvalue of a scalar type through which it is not type-accessible: not similar to the object's type, to the signed or unsigned type corresponding to it, or to char or unsigned char"

/-- S80: a cell of type `bool` holding a value other than `false` (0) and `true` (1): the byte implicit object creation created the
`bool` over (`createdCells`), whose value representation is no value of `bool` (the policy's: only the bytes 0 and 1 are). -/
def invalidBool (ty : Ty) : Val → Bool
  | .int x => unqual ty == .basic .bool && (x < 0 || x > 1)
  | _ => false

/-- S80: [conv.lval]/3.3: "if the bits in the value representation of the object to which the glvalue refers are not valid for
the object's type, the behavior is undefined" (CWG2899's example: a `bool` given the byte 42 by `memcpy`). -/
def invalidBoolRead : Stop :=
  .undefined "read of a bool whose object representation (a byte implicit object creation created it over) is no value representation of bool, whose only values are false (byte 0) and true (byte 1) [conv.lval]/3"

/-- The cells of a class object being copied. [class.copy.ctor]/15, [class.copy.assign]/12:
the copy of a non-union class is memberwise, so each scalar is read; an erroneous value is erroneous behavior
([basic.indet]/2) except in an unsigned ordinary character type, which carries it, and a std::nullptr_t is
not read ([conv.lval]/3). S72: so is an indeterminate value (`indet`, `Alloc.indet`), carried as `some (.unset true)`,
undefined in a scalar of another type ([basic.indet]/2; MODEL.md 9.1's S72 [I], docs/UNCLEAR.md, CWG2264). The copy of a
union copies its object representation ([class.copy.ctor]/16, [class.copy.assign]/13): its cells as they are, the marks of
indeterminate values with them. -/
def copyCells (tg : Target) (cells : Array (Option Val)) (indet : List Nat) (i : Nat) :
    List (Ty × Bool) → Nat → List (Option Val) → Except Stop (List (Option Val))
  | [], _, acc => .ok acc.reverse
  | (t, variant) :: ts, k, acc =>
    if indet.contains (i + k) then
      if t == .basic .nullptrT then copyCells tg cells indet i ts (k + 1) (some (.ptr .null) :: acc)
      else if Elab.ucharLike tg t || variant then copyCells tg cells indet i ts (k + 1) (some (.unset true) :: acc)
      else .error (.undefined "a copy of an object of class type reads a member with an indeterminate value, memberwise ([class.copy.ctor]/15, [class.copy.assign]/12) [basic.indet]/2")
    else
    match cells[i + k]? with
    | some (some v) =>
      -- S80: a bool with an invalid value representation, read memberwise ([conv.lval]/3.3)
      if invalidBool t v && !variant then .error invalidBoolRead
      else copyCells tg cells indet i ts (k + 1) (some v :: acc)
    | some none =>
      if t == .basic .nullptrT then copyCells tg cells indet i ts (k + 1) (some (.ptr .null) :: acc)
      -- the copy of a union copies its object representation ([class.copy.ctor]/16,
      -- [class.copy.assign]/13): a member that is not active carries no value
      else if Elab.ucharLike tg t || variant then copyCells tg cells indet i ts (k + 1) (none :: acc)
      else .error (.erroneous "read of an uninitialized object [basic.indet]/2")
    | none => .error (.internal "bad cell")

/-- The memory location of cell `i` of an object of type `ty`, for [intro.execution]/10: the cell
itself, or for a bit-field the cell standing for its run of adjacent bit-fields of nonzero width
([intro.memory]/3). -/
def location (L : Layouts) (ty : Ty) (i : Nat) : Nat :=
  match (L.cellBits ty)[i]? with
  | some (some (_, r)) => r
  | _ => i

/-- S71: an entry of `Alloc.unbegun` at or above the canonical path `p`: the object there, or one it is a subobject of, is a
subobject of an object implicit object creation created whose lifetime it did not begin ([intro.object]/13's note). -/
def unbegunAlong (a : Alloc) (p : List Nat) : Bool := a.unbegun.any (·.isPrefixOf p)

/-- S69: the stop for an operation on a subobject, whose own storage was not reused, of an object whose storage a placement
new-expression partly reused (`endedCase`). -/
def partlyStop {α : Type} : M α :=
  stop (.notYet "an access to, or a member function call for, a subobject whose storage was not reused, of an object whose lifetime ended because a placement new-expression reused part of its storage for an object not nested within it, which may or may not be within its lifetime ([basic.life]/2, [intro.object]/2), is not in the reference yet")

/-- S61: [basic.life]/8: an access through a glvalue to an object whose lifetime an explicit destructor call or a
pseudo-destructor call ended, or to a subobject of one (`Alloc.ended`), "the glvalue is used to access the object". -/
def checkEnded (a : Alloc) (l : Loc) : M Unit := do
  match endedCase a l.path with
  | none => pure ()
  | some true => partlyStop
  | some false =>
    -- S71: a subobject whose lifetime implicit object creation did not begin (`Alloc.unbegun`)
    if unbegunAlong a l.path then
      ub "[basic.life]/8" "access to a subobject, or an object within one, of an object implicit object creation created, which is not of an implicit-lifetime type, or a reference member, and whose lifetime implicit object creation did not begin ([intro.object]/13's note, [basic.life]/3), no placement new-expression having created it"
    -- S62: a place a placement new-expression left without an object (`Alloc.vacant`)
    else if a.vacant.any (·.isPrefixOf l.path) then
      ub "[basic.life]/8" "access to an object whose storage a placement new-expression reused, its initialization having ended by an exception"
    -- S69: storage a placement new-expression's object not nested within it reused (`Alloc.reused`)
    -- S80: also through a glvalue of a character type (before S80 a stop: "which may access that object's representation"): an
    -- element of an array of unsigned char providing storage for the new object ends its lifetime, the new object not nested
    -- within the element ([basic.life]/2, [intro.object]/3, /4); MODEL.md 9.1's S80 [I], docs/UNCLEAR.md
    else if a.reused.any (·.isPrefixOf l.path) then
      ub "[basic.life]/2, /8" "access to an object whose storage a placement new-expression reused for an object not nested within it: its lifetime has ended, and the glvalue does not refer to the new object, which does not transparently replace it ([basic.life]/9, /10)"
    else ub "[basic.life]/8" "access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime"

/-- S61: the first object of class type at or below (`strict`: below) the canonical path `p`, in the order of `Alloc.ended`,
whose lifetime an explicit destructor call ended and which the destruction of the object at `p` destroys: not one within a
member of a union, which no destructor destroys ([class.dtor]/13, S60); `none` if there is none. S74: the object at `p` itself first
where it has an entry (not `strict`), so that the rule cited is its destructor's ([basic.life]/11 for a non-trivial one) when a reuse
ended it and its subobjects of class type too (before S74 the latest entry, a base class subobject's then). -/
def endedWithin (L : Layouts) (a : Alloc) (p : List Nat) (strict : Bool) : Option (List Nat) :=
  if !strict && a.ended.contains p && (match L.typeAt a.ty p with | .classT _ => true | _ => false) then some p else
  a.ended.find? fun q => p.isPrefixOf q && (!strict || q.length > p.length) &&
    (match L.typeAt a.ty q with | .classT _ => true | _ => false) && (unionSteps L a.ty p (q.drop p.length)).isEmpty

/-- S61 (MODEL.md 9.1 [I]): the destruction of the object at `l` (at block exit, at the end of a full-expression, at
termination, by the destructor of an object it is a subobject of, or by an explicit call) destroys an object of class type
whose lifetime an explicit destructor call ended: undefined by [class.dtor]/18 ("if the destructor is invoked for an object
whose lifetime has ended"), and for a class with a non-trivial destructor by [basic.life]/11 too ("This is true even if the
block is exited with an exception"); [I] for a trivial destructor as well, which [class.dtor]/14 invokes implicitly too, as
[expr.prim.id.dtor]/3's `C().C::~C()` and [class.dtor]/18's example have it (docs/UNCLEAR.md). `strict`: below `l` only. -/
def checkDestroyEnded (prog : Program) (l : Loc) (strict : Bool := false) : M Unit := do
  let a ← getAlloc l.alloc
  if a.ended.isEmpty then return
  let L := (← get).layouts
  match endedWithin L a l.path strict with
  | some q =>
    let nontrivial : Bool := match L.typeAt a.ty q with | .classT id => (prog.dtors.find? (·.cls == id)).isSome | _ => false
    -- S62: a place a placement new-expression left without an object (`Alloc.vacant`): [basic.life]/11, "another object of
    -- the original type does not occupy that same storage location when the implicit destructor call takes place"; for a
    -- trivial destructor [class.dtor]/18 read as for an explicit destructor call's (MODEL.md 9.1 [I])
    -- S71: a subobject whose lifetime implicit object creation did not begin (`Alloc.unbegun`): its destructor, a member
    -- function, called for an object outside its lifetime ([basic.life]/7)
    if a.unbegun.contains q then
      ub "[basic.life]/7" "the destruction of an object destroys a subobject, not of an implicit-lifetime type, whose lifetime implicit object creation did not begin ([intro.object]/13's note): its destructor is called for an object outside its lifetime"
    else if a.vacant.contains q then
      if nontrivial then
        ub "[basic.life]/11" "an object of a class with a non-trivial destructor is destroyed where no object of its type occupies the storage, a placement new-expression's initialization there having ended by an exception"
      else
        ub "[class.dtor]/18" "an object is destroyed where no object of its type occupies the storage, a placement new-expression's initialization there having ended by an exception, its trivial destructor invoked (MODEL.md 9.1 [I])"
    -- S69: storage a placement new-expression's object not nested within it reused (`Alloc.reused`): [basic.life]/11, no
    -- object of the original type occupying it; for a trivial destructor [class.dtor]/18 as S61's (MODEL.md 9.1 [I])
    else if a.reused.contains q then
      if nontrivial then
        ub "[basic.life]/11" "an object of a class with a non-trivial destructor is destroyed where no object of its type occupies the storage, a placement new-expression having reused it for an object not nested within it"
      else
        ub "[class.dtor]/18" "an object is destroyed whose lifetime ended when a placement new-expression reused its storage for an object not nested within it ([basic.life]/2), its trivial destructor invoked (MODEL.md 9.1 [I])"
    else
    if nontrivial then
      ub "[class.dtor]/18, [basic.life]/11" "an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again"
    else
      ub "[class.dtor]/18" "an object whose lifetime an explicit destructor call ended is destroyed again, its trivial destructor invoked (MODEL.md 9.1 [I])"
  | none => pure ()

/-- S68: an access (`read`: an lvalue-to-rvalue conversion; otherwise a modification) or a member function call at `l` through
a member of a union in storage whose objects implicit object creation created (`Alloc.implicit`), where no assignment, placement
new-expression or initialization has made a member of that union active yet (its record indeterminate). Whether implicit object
creation can create a union with an active member is unclear ([intro.object]/13 creates objects of implicit-lifetime types, a
union's member among them, while [basic.life]/2 begins a union member's lifetime only "if that union member is the initialized
member in the union, or as described in [class.union], [class.copy.ctor], [class.copy.assign], and [obj.lifetime]"; MODEL.md
9.4's S68 [I], docs/UNCLEAR.md): a read of a scalar other than unsigned char is undefined under both readings (no member active,
or the member's value indeterminate, [basic.indet]/2); S69 decided the reading (MODEL.md 9.4's S69 [I]): implicit object creation
begins the lifetime of no union member, so anything else is undefined too. Every other union unchanged. -/
def implicitActive (l : Loc) (read : Bool) : M Unit := do
  let a ← getAlloc l.alloc
  if !a.implicit then return
  let L := (← get).layouts
  for (pre, _) in unionSteps L a.ty [] l.path do
    if a.indet.contains (L.cellIndex a.ty pre) then
      let t := unqual (L.typeAt a.ty l.path)
      let scalar := match t with | .classT _ | .array .. => false | _ => true
      if read && scalar && t != .basic .uchar then
        ub "[basic.life]/8, [basic.indet]/2" "a read of a member of a union implicit object creation created before an assignment made one of its members active: none is active ([basic.life]/2), or the member read has an indeterminate value ([intro.object]/13, [basic.indet]/1)"
      -- S69 (MODEL.md 9.4's S69 [I], docs/UNCLEAR.md, decided): implicit object creation begins the lifetime of no member of a
      -- union, [basic.life]/2 listing the ways a union member's lifetime begins ([class.union], [class.copy.ctor],
      -- [class.copy.assign], [obj.lifetime]: std::start_lifetime_as, an implicit object creation of its own, is listed, the
      -- others are not), so none is active
      ub "[basic.life]/2, /7, /8" "an access to, or a member function call for, a member of a union implicit object creation created, before an assignment or a placement new-expression made one of its members active: implicit object creation begins the lifetime of no union member ([basic.life]/2; [intro.object]/13), so none is within its lifetime"

/-- [class.union.general]/2: an access to a member of a union is to an object within its lifetime
only if the member is active ([basic.life]/8); reading the union's record of it is part of the
value computation. -/
def checkActive (l : Loc) (read : Bool := true) : M Unit := do
  implicitActive l read
  let a ← liveAlloc l.alloc
  let L := (← get).layouts
  -- [class.mem.general]/30: reading the common initial sequence of a struct member of a
  -- standard-layout union through another struct member is allowed; not modelled, so such a read
  -- stops at a limit rather than being reported as undefined
  let structMember (u : Ty) (j : Nat) : Bool := match L.typeAt u [j] with
    | .classT id => ((L.cls? id).map fun c => !c.isUnion && c.standardLayout).getD false
    | _ => false
  for (pre, k) in unionSteps L a.ty [] l.path do
    let ti := L.cellIndex a.ty pre
    let u := L.typeAt a.ty pre
    let std := match u with | .classT id => ((L.cls? id).map (·.standardLayout)).getD false | _ => false
    modify fun s => { s with reads := (l.alloc, location L a.ty ti) :: s.reads }
    match a.cells[ti]? with
    | some (some (.int v)) =>
      if v == Int.ofNat k then pure ()
      else if read && std && structMember u k && structMember u v.toNat && l.path.length > pre.length + 1 then
        stop (.limit "a read of the common initial sequence of union members is not modelled [class.mem.general]/30")
      else ub "[basic.life]/8" "access to a member of a union that is not its active member"
    | _ => ub "[basic.life]/8" "access to a member of a union that has no active member"

/-- S87: the padding states of the padding bytes of member `k` of the union at `pre` of allocation `a` (before the switch) that
[class.union.general]/5 implicitly creates there while another member is active, by `a`'s own offsets (MODEL.md 9.4's S87 [I]:
"no initialization is performed", so its object representation is the contents of the storage before its creation, S84's reading (a)
of [obj.lifetime]/5 extended): each byte with a padding bit of the new member (`valueBits`), by `padOfBits` of the storage's bits
there (`createdPads`): a bit of the old member's value representation its value (`Repr.regionBits` of the old member's scalar leaves,
`Repr.Pad.byte`), an opaque one opaque, a padding bit of the old member or a bit outside it its padding state (`padAt`). None where the
storage walk fails (`overlapObjs`). -/
def memberPads (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k : Nat) : List (Nat × Nat × Repr.Pad) :=
  let base := (a.region.map (·.2)).getD 0
  let lo := (subRange t L a.ty pre).1
  let sz := (L.sizeAlign t (L.typeAt a.ty pre)).1
  match overlapObjs t L a (base + lo) (base + lo + sz) 1000 [] a.ty base .obj with
  | .error _ => []
  | .ok (os, _) =>
    let scal := os.filter fun o => match o.ty with | .classT _ | .array .. => false | _ => true
    let leaves := scal.map (regionLeaves.leafOf L a) ++ recordLeaves L os
    let pad : Nat → Repr.Pad := fun x => padAt a (x - base)
    let bitAt : Nat → Repr.Bit := fun i => (Repr.regionBits t L leaves pad i 1).headD .opaque
    createdPads t L (L.typeAt a.ty (pre ++ [k])) bitAt (base + lo) lo 1

/-- S87: the padding ranges `setActive` writes, in order (the latest last), when member `k` of the union at `pre` of allocation `a`
(before the switch) becomes active: where another member, `old`, was active (`switched`) and the switch is no initialization's
(`init`, MODEL.md 9.1's S87 [D]: there the member before is the one the machine's zero step made active, and the union's bytes keep
their padding state), the old member's bytes not known (the storage of an object whose lifetime ended, docs/UNCLEAR.md's ended-storage
entry, not decided), then the new member's padding bytes (`memberPads`); a byte of the union outside both members keeps its state.
Before S87 the whole union's bytes not known, or `padMaybeZero`'s for an initialization. -/
def switchPads (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k old : Nat) (switched init : Bool) :
    List (Nat × Nat × Repr.Pad) :=
  if switched && !init then
    let (olo, ohi) := subRange t L a.ty (pre ++ [old])
    (olo, ohi, .opaque) :: memberPads t L a pre k
  else []

/-- S87: the padding ranges `endActive` writes for the union at `pre` of allocation `a`: not known over the union's bytes, the
storage of an object whose lifetime ended (S81), but none as a step of a folded initialization (`fold`, MODEL.md 9.1's S87 [D]: the
member the machine's zero step made active, no object of the draft's; before S87 `padMaybeZero`'s). -/
def endPads (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (fold : Bool) : List (Nat × Nat × Repr.Pad) :=
  if fold then [] else
    let (lo, hi) := subRange t L a.ty pre
    [(lo, hi, .opaque)]

/-- S87: the ranges `rs` set over allocation `i`'s storage in order (`setPads`), the latest last. -/
def setPadsAll (i : Nat) : List (Nat × Nat × Repr.Pad) → M Unit
  | [] => pure ()
  | (l, h, p) :: rs => do
    setPads i l h p
    setPadsAll i rs

/-- Begin the lifetime of member `k` of the union object at `pre`, if it is not active: its
storage holds an object of the member's type without a value, and the member active before, if
any, is no longer within its lifetime ([basic.life]/2, [class.union.general]/5). -/
def setActive (alloc : Nat) (pre : List Nat) (k : Nat) (init : Bool := false) : M Unit := do
  let a ← liveAlloc alloc
  let L := (← get).layouts
  let ti := L.cellIndex a.ty pre
  match a.cells[ti]? with
  | some (some (.int v)) => if v == Int.ofNat k then return
  | _ => pure ()
  -- S81: another member was active: the union's bytes beyond the new one held the old member's representation, the storage of
  -- an object whose lifetime ended (S80's question): their padding state is not known; S87: the new member's padding bytes, from
  -- the storage before the switch (`memberPads`, computed from `a`, the allocation before it)
  let switched := match a.cells[ti]? with
    | some (some (.int _)) => true
    | _ => false
  let old := match a.cells[ti]? with
    | some (some (.int v)) => v.toNat
    | _ => 0
  let n := L.cellCount (L.typeAt a.ty pre)
  let cells := (List.range n).foldl (fun cs j => if j == 0 then cs.set! ti (some (.int (Int.ofNat k))) else cs.set! (ti + j) none) a.cells
  -- a new object: the construction states of the members' objects before are gone (MODEL.md 9.1), and so are the ends of
  -- lifetimes explicit calls gave them (S61)
  let states := a.states.filter fun (q, _) => !(pre.isPrefixOf q && q.length > pre.length)
  let ended := a.ended.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  -- S62: and the places a placement new-expression left without an object, and its cells' indeterminate values
  let vacant := a.vacant.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  let indet := a.indet.filter fun j => !(ti ≤ j && j < ti + n)
  -- S69: and their ends by reuse
  let reused := a.reused.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  let partly := a.partly.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  modify fun s => { s with allocs := s.allocs.set! alloc { a with cells := cells, states := states, ended := ended, vacant := vacant, indet := indet,
                                                                  reused := reused, partly := partly },
                           writes := (alloc, location L a.ty ti) :: s.writes }
  -- S87: in an initialization (`init`, `initSub`) the member before is the one the machine's zero step made active, no object of
  -- the draft's: the initialization of the new member by [dcl.init.aggr]/5, /6 performs no zero-initialization of the union, so its
  -- bytes keep their padding state ([basic.indet]/1: "until that value is replaced"; MODEL.md 9.1's S87 [D]; before, `padMaybeZero`)
  -- otherwise the old member's bytes not known (the ended-storage question, not decided), then, S87 ([class.union.general]/5: "an
  -- object of the type of X is implicitly created in the nominated storage; no initialization is performed"; MODEL.md 9.4's S87
  -- [I], reading (a) of [obj.lifetime]/5 extended), the new member's padding bits the storage's bits there before its creation
  -- (`switchPads`, `memberPads`); a byte of the union outside both members keeps its state
  setPadsAll alloc (switchPads (← get).target L a pre k old switched init)

/-- S57: end the lifetime of the active member of the union object at `pre`, if any: its record of the active member and
its storage without a value ([class.union.general]/2: no member active, [basic.life]/1), the construction states of the
objects within it gone, as `setActive` leaves those of the member before (`TExpr.endActive`). -/
def endActive (alloc : Nat) (pre : List Nat) (fold : Bool := false) : M Unit := do
  let a ← liveAlloc alloc
  let L := (← get).layouts
  let ti := L.cellIndex a.ty pre
  let n := L.cellCount (L.typeAt a.ty pre)
  let cells := (List.range n).foldl (fun cs j => cs.set! (ti + j) none) a.cells
  let states := a.states.filter fun (q, _) => !(pre.isPrefixOf q && q.length > pre.length)
  let ended := a.ended.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  -- S62: and the places a placement new-expression left without an object, and its cells' indeterminate values
  let vacant := a.vacant.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  let indet := a.indet.filter fun j => !(ti ≤ j && j < ti + n)
  -- S69: and their ends by reuse
  let reused := a.reused.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  let partly := a.partly.filter fun q => !(pre.isPrefixOf q && q.length > pre.length)
  modify fun s => { s with allocs := s.allocs.set! alloc { a with cells := cells, states := states, ended := ended, vacant := vacant, indet := indet,
                                                                  reused := reused, partly := partly },
                           writes := (alloc, location L a.ty ti) :: s.writes }
  -- S81: the member's storage, an ended object's (S80's question): its padding state not known; as a step of a folded
  -- initialization (`fold`), the member the machine's zero step made active, no object of the draft's: S87, the padding state kept
  -- (MODEL.md 9.1's S87 [D]; before, `padMaybeZero`)
  setPadsAll alloc (endPads (← get).target L a pre fold)

/-- The record of the dynamic type of the object at `l` of a polymorphic class (`Val.dyn`), in the
first cell of the subobject down its primary bases that has a virtual table pointer of its own,
whose record it shares (`Layouts.recordPath`, `ClassLayout.vptr`): the class, the phase, and the path
from the object of that class to the record's subobject, and that object's path (`Val.dyn`); `none`
outside its lifetime when no construction or destruction is under way. -/
def readDyn (l : Loc) : M (Option (Lookup.ClassId × DynPhase × List Nat × List Nat)) := do
  let a ← getAlloc l.alloc
  let L := (← get).layouts
  let r := match L.typeAt a.ty l.path with
    | .classT id => L.recordPath 1000 id
    | _ => []
  let i := L.cellIndex a.ty (l.path ++ r)
  match a.cells[i]? with
  | some (some (.dyn c ph q o)) => pure (some (c, ph, q, o))
  | some _ => pure none
  | none => stop (.internal "bad cell")

/-- Record `v` as the dynamic type of the object at `l` of a polymorphic class, or end the record
(`none`): a step of a constructor's or destructor's plan, not an access of the object. -/
def setDyn (l : Loc) (v : Option Val) : M Unit := do
  let a ← getAlloc l.alloc
  let i := (← get).layouts.cellIndex a.ty l.path
  modify fun s => { s with allocs := s.allocs.set! l.alloc { a with cells := a.cells.set! i v } }

/-- The location of the subobject at `path` from the one at `l`, by its canonical path (`Layouts.canon`):
a step through a virtual base class goes to the subobject of the most derived object. -/
def subLoc (l : Loc) (path : List Nat) : M Loc := do
  let L := (← get).layouts
  if !L.anyVirtual then pure { l with path := l.path ++ path }
  else do
    let a ← getAlloc l.alloc
    pure { l with path := L.canon a.ty (l.path ++ path) }

/-- Whether class `d` is class `b` or derived from it, by the base classes of the layouts. -/
def derivesFrom (L : Layouts) : Nat → Lookup.ClassId → Lookup.ClassId → Bool
  | 0, _, _ => false
  | fuel + 1, d, b =>
    d == b || match L.cls? d with
      | some c => (c.members.take c.bases).any fun t => match t with
          | .classT x => derivesFrom L fuel x b
          | _ => false
      | none => false

/-- A conversion of a pointer (`ptr`) or a glvalue designating the object at `l` of class `cls` to a
virtual base class of `cls`, or a base class of one: undefined unless the object is within its lifetime
or its period of construction or destruction ([conv.ptr]/3, [basic.life]/7, /8), which the record of
its dynamic type says (a class with a virtual base class is dynamic): none outside them; one that
records the construction of a class derived from `cls` begun, before `cls`'s constructor has begun
([class.cdtor]/3). -/
def checkVirtual (l : Loc) (cls : Lookup.ClassId) (ptr : Bool) : M Unit := do
  if (← get).constPhase then return
  let L := (← get).layouts
  let a ← getAlloc l.alloc
  let live := a.live
  -- S74: an object a reuse of its storage ended, or one within one (`endedCase`, [basic.life]/7, /8), as outside its lifetime
  -- (before S74 its record read; no class with a virtual base class was in reused storage before S74); a subobject of a partly
  -- reused one a stop
  if live && endedCase a l.path == some true then partlyStop
  let r ← if live && endedCase a l.path != some false then readDyn l else pure none
  match r with
  | none =>
    if ptr then ub "[conv.ptr]/3, [basic.life]/7" "a pointer to an object outside its lifetime converted to a pointer to a virtual base class or a base class of one"
    else ub "[basic.life]/8" "a glvalue for an object outside its lifetime converted to a virtual base class or a base class of one"
  | some (d, .started, _, _) =>
    if d != cls && derivesFrom L 1000 d cls then
      ub "[class.cdtor]/3" "a conversion to a virtual base class through a base class subobject whose construction has not started"
    else pure ()
  | some _ => pure ()

/-- The subobject reached from the one at `l`, of class `cls`, by its member or base class subobject
`k`: through the place of a virtual base class, its subobject in the most derived object (`subLoc`),
for an object within its lifetime or its period of construction or destruction (`checkVirtual`). -/
def stepTo (l : Loc) (cls : Lookup.ClassId) (k : Nat) (ptr : Bool) : M Loc := do
  let L := (← get).layouts
  match L.cls? cls with
  | some c =>
    if c.isVirtualSlot k || k ≥ c.members.length then do
      checkVirtual l cls ptr
      subLoc l [k]
    else pure { l with path := l.path ++ [k] }
  | none => pure { l with path := l.path ++ [k] }

/-- The base class subobjects of the object at `l` of class `cls`, with their classes: those of its
non-virtual part, depth first, then its virtual base class subobjects and theirs. -/
def baseSubobjects (l : Loc) (cls : Lookup.ClassId) : M (List (Loc × Lookup.ClassId)) := do
  let L := (← get).layouts
  let rec nv : Nat → List Nat → Lookup.ClassId → List (List Nat × Lookup.ClassId)
    | 0, _, _ => []
    | f + 1, p, c => match L.cls? c with
      | some cl => (cl.members.take cl.bases).zipIdx.flatMap fun (t, k) => match t with
          | .classT b => if cl.isVirtualSlot k then [] else (p ++ [k], b) :: nv f (p ++ [k]) b
          | _ => []
      | none => []
  let vs := match L.cls? cls with
    | some cl => cl.vbases.zipIdx.flatMap fun (v, j) => ([cl.members.length + j], v) :: nv 100 [cl.members.length + j] v
    | none => []
  (nv 100 [] cls ++ vs).mapM fun (p, c) => do pure (← subLoc l p, c)

/-- [class.cdtor]/3: a conversion of a pointer to the object at `l` of class `cls` to a pointer to a
virtual base class `b` of it, or a base class of one: the construction of `cls` and of each of its base
classes derived from `b` has begun and their destruction has not ended, as their records say
(`checkVirtual`). -/
def checkVirtualAll (l : Loc) (cls b : Lookup.ClassId) : M Unit := do
  let L := (← get).layouts
  checkVirtual l cls true
  for (s, c) in ← baseSubobjects l cls do
    if c != b && derivesFrom L 1000 c b && ((L.cls? c).map (·.dynamic)).getD false then checkVirtual s c true

/-- The object at the path `q` of an allocation of type `root` extended along the path `rest` through the
elements of arrays: the most derived object ([intro.object]/6) the subobject at `q ++ rest` is in, of the
array object or other object at `q`. -/
def mostDerivedAt (L : Layouts) (root : Ty) (q : List Nat) : List Nat → List Nat
  | [] => q
  | k :: rest => match L.typeAt root q with
    | .array .. => mostDerivedAt L root (q ++ [k]) rest
    | _ => q

/-- Whether the const semantics of the const object at the path `q` are in effect for its subobject at the path
`p` (`constInEffect`): the most derived object of it containing that subobject is constructed, or has no state. -/
def constSettled (L : Layouts) (a : Alloc) (p q : List Nat) : Bool :=
  match stateOf L a (mostDerivedAt L a.ty q (p.drop q.length)) with
  | none | some .constructed => true
  | some _ => false

/-- Member `k` of the object at `pre` of an allocation of type `root` is of a const-qualified type
(`ClassLayout.constMembers`). -/
def constMemberAt (L : Layouts) (root : Ty) (pre : List Nat) (k : Nat) : Bool :=
  match L.typeAt root pre with
  | .classT id => ((L.cls? id).map (·.constMembers.contains k)).getD false
  | _ => false

/-- Some step of the path `p` goes to a member of a const-qualified type whose const semantics are in effect. -/
def constMemberAlong (L : Layouts) (a : Alloc) (p : List Nat) : Bool :=
  (List.range p.length).any fun n => match p[n]? with
    | some k => constMemberAt L a.ty (p.take n) k && constSettled L a p (p.take (n + 1))
    | none => false

/-- [dcl.type.cv]/4, [basic.type.qualifier]/1: whether the subobject at the canonical path `p` of the allocation is
part of a const object whose const semantics are in effect: of its complete object, if that is a const object
(`Alloc.const`, from the end of its initialization), or of a member of a const-qualified type on the path
(`ClassLayout.constMembers`, MODEL.md 9.1 [I]: in effect within its lifetime, whatever the state of the object it is
a member of), every subobject of a const object being one; the subset has no `mutable`. [class.ctor.general]/4,
[class.dtor]/5: not while the most derived object of the const object containing it (an element of an array of
class type being one, `mostDerivedAt`) is under construction or destruction, by its construction state (`stateOf`:
in effect where it is constructed, or where no state is tracked). -/
def constInEffect (L : Layouts) (a : Alloc) (p : List Nat) : Bool :=
  (a.const && constSettled L a p []) || constMemberAlong L a p
/-- The subobject at `l`, by its canonical path, enters state `st`: a step of semantic analysis's. -/
def setStateAt (l : Loc) (st : CState) : M Unit := do
  let a ← getAlloc l.alloc
  modify fun s => { s with allocs := s.allocs.set! l.alloc { a with states := (l.path, st) :: a.states.filter (·.1 != l.path) } }

/-- The object of which the subobject at `p` is a base class subobject and which is not one itself: a
complete object or a member subobject, whose base class subobjects form the lattice `p` is in. -/
def latticeRoot (L : Layouts) (root : Ty) (p : List Nat) : List Nat := L.latticeRoot root p

/-- The object at `l` and its base class subobjects, with their classes. -/
def withBases (l : Loc) : M (List (Loc × Lookup.ClassId)) := do
  let a ← getAlloc l.alloc
  match (← get).layouts.typeAt a.ty l.path with
  | .classT c => do pure ((l, c) :: (← baseSubobjects l c))
  | _ => pure []

/-- Whether the object at `o` is the one at `s`, of class `c`, or one of its base class subobjects. -/
def isBaseOrSelf (s : Loc) (c : Lookup.ClassId) (o : Loc) : M Bool := do
  if s.path == o.path then pure true
  else pure ((← baseSubobjects s c).any (·.1.path == o.path))

/-- [I] The object under construction or destruction among `cands` whose constructor or destructor runs
innermost (MODEL.md 9.1): constructors and destructors of one lattice run nested, each object's inside
those of the objects it is a base class subobject of, so it is the one with the fewest base class
subobjects. -/
def innermost (L : Layouts) (a : Alloc) (cands : List (Loc × Lookup.ClassId)) : M (Option (Loc × Lookup.ClassId × CState)) := do
  let mut best : Option (Loc × Lookup.ClassId × CState × Nat) := none
  for (s, c) in cands do
    match stateOf L a s.path with
    | some st =>
      if st.underway then
        let n := (← baseSubobjects s c).length
        match best with
        | some (_, _, _, m) => if n < m then best := some (s, c, st, n)
        | none => best := some (s, c, st, n)
    | none => pure ()
  pure (best.map fun (s, c, st, _) => (s, c, st))

/-- [class.base.init]/18 (MODEL.md 9.1 [I]): a member function called for the object at `l` that the
object expression refers to, under construction and before the mem-initializers for its base classes
have completed: during its ctor-initializer, or in a function called from it. -/
def checkBaseInit (l : Loc) : M Unit := do
  let a ← getAlloc l.alloc
  match stateOf (← get).layouts a l.path with
  | some .started => ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
  | _ => pure ()

/-- [basic.life]/7, /8: a member function called for an object outside its lifetime that is not under
construction or destruction: before its construction began or after its destruction completed. -/
def checkLifetimeCall (l : Loc) : M Unit := do
  implicitActive l false
  let a ← getAlloc l.alloc
  -- S60: an object within a member of a union that is not its active member is not within its lifetime
  -- ([class.union.general]/2, [basic.life]/1), whatever its construction states, which `setActive` removed; not a read
  -- of the union's record (`checkActive`), the call accessing no member of it
  let L := (← get).layouts
  for (pre, k) in unionSteps L a.ty [] l.path do
    match a.cells[L.cellIndex a.ty pre]? with
    | some (some (.int v)) =>
      if v != Int.ofNat k then ub "[basic.life]/7" "a member function called for a member of a union that is not its active member"
    | _ => ub "[basic.life]/7" "a member function called for a member of a union that has no active member"
  match stateOf (← get).layouts a l.path with
  | some .unconstructed | some .destructed => ub "[basic.life]/7" "a member function called for an object outside its lifetime"
  | _ => pure ()
  -- S61: one whose lifetime an explicit destructor call ended, or within one (`Alloc.ended`); S69: a reuse (`endedCase`)
  match endedCase a l.path with
  | none => pure ()
  | some true => partlyStop
  | some false =>
    -- S71: one whose lifetime implicit object creation did not begin (`Alloc.unbegun`)
    if unbegunAlong a l.path then
      ub "[basic.life]/7" "a member function called for an object whose lifetime has not begun: a subobject, not of an implicit-lifetime type, of an object implicit object creation created ([intro.object]/13's note), or an object within one"
    if a.reused.any (·.isPrefixOf l.path) then
      ub "[basic.life]/7, /8" "a member function called for an object whose storage a placement new-expression reused for an object not nested within it, whose lifetime has ended ([basic.life]/2)"
    ub "[basic.life]/7" "a member function called for an object outside its lifetime"

/-- [class.cdtor]/3: a conversion of a pointer or glvalue designating the object at `l` of class `cls` to
its base class `b`: the construction of each base class subobject of a class derived from `b` has begun
and its destruction has not completed. -/
def checkDerivedBases (l : Loc) (cls b : Lookup.ClassId) : M Unit := do
  if (← get).constPhase then return
  let a ← getAlloc l.alloc
  if a.states.isEmpty then return
  let L := (← get).layouts
  for (s, c) in ← baseSubobjects l cls do
    if c != b && derivesFrom L 1000 c b then
      match stateOf L a s.path with
      | some .unconstructed => ub "[class.cdtor]/3" "a conversion to a base class through a base class subobject whose construction has not started"
      | some .destructed => ub "[class.cdtor]/3" "a conversion to a base class through a base class subobject whose destruction has completed"
      | _ => pure ()

/-- [class.cdtor]/1, /3: an expression refers to the member or base class subobject `k` of the object at
`l` of class `cls` (`base`: converts it to that base class): the object's construction has begun and its
destruction has not completed; for an object with a non-trivial constructor or destructor, /1. -/
def checkStarted (prog : Program) (l : Loc) (cls : Lookup.ClassId) (base : Bool) : M Unit := do
  if (← get).constPhase then return
  let a ← getAlloc l.alloc
  if a.states.isEmpty then return
  match stateOf (← get).layouts a l.path with
  | some .unconstructed =>
    if prog.nontrivialCtors.contains cls then
      ub "[class.cdtor]/1" (if base then "a base class of an object referred to before its constructor begins"
        else "a non-static member of an object referred to before its constructor begins")
    else ub "[class.cdtor]/3" (if base then "a conversion to a base class of an object whose construction has not started"
      else "a pointer to or the value of a non-static member of an object whose construction has not started")
  | some .destructed =>
    if prog.dtors.any (·.cls == cls) then
      ub "[class.cdtor]/1" (if base then "a base class of an object referred to after its destructor finished"
        else "a non-static member of an object referred to after its destructor finished")
    else ub "[class.cdtor]/3" (if base then "a conversion to a base class of an object whose destruction has completed"
      else "a pointer to or the value of a non-static member of an object whose destruction has completed")
  | _ => pure ()

/-- The member or base class subobject `k` of the object at `l`, of class `cls`, that an expression
refers to (`TExpr.member`, `TExpr.base`): through the place of a virtual base class its subobject in the
most derived object (`stepTo`), for an object whose construction has begun and whose destruction has not
completed ([class.cdtor]/1, /3), and for a conversion to a virtual base class, also its base class
subobjects derived from it. -/
def stepChecked (prog : Program) (l : Loc) (cls : Lookup.ClassId) (k : Nat) : M Loc := do
  let l' ← stepTo l cls k false
  let L := (← get).layouts
  match L.cls? cls with
  | some c =>
    let base := k < c.bases || k ≥ c.members.length
    checkStarted prog l cls base
    if c.isVirtualSlot k || k ≥ c.members.length then
      match L.typeAt (← getAlloc l.alloc).ty l'.path with
      | .classT b => checkDerivedBases l cls b
      | _ => pure ()
  | none => pure ()
  pure l'

/-- [class.cdtor]/4 (MODEL.md 9.1 [I]): a virtual call through an explicit class member access whose
object expression refers to the object at `o`: undefined if it is in the lattice of an object under
construction or destruction `x`, the innermost (`innermost`), but is not `x` or one of its base class
subobjects. -/
def checkSibling (o : Loc) : M Unit := do
  let a ← getAlloc o.alloc
  if !a.states.any (·.2.underway) then return
  let L := (← get).layouts
  let root := latticeRoot L a.ty o.path
  match ← innermost L a (← withBases { o with path := root }) with
  | some (x, xc, _) =>
    if !(← isBaseOrSelf x xc o) then
      if o.path == root then
        ub "[class.cdtor]/4" "a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it"
      else
        ub "[class.cdtor]/4" "a virtual function called through an object expression that refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it"
  | none => pure ()

/-- [class.cdtor]/1, /3 (MODEL.md 14 [I]) for `E1.*E2`: each step of the subobject a pointer to member
selects, from the object at `l` of class `cls` (`MemPtr.origin`) through the base class subobjects of
its `down` part to the member (`member`), is checked as the member accesses `E1.B::m` are
(`stepChecked`): a base class of an object and then a non-static member of one referred to. -/
def checkMemPtrPath (prog : Program) (l : Loc) (cls : Lookup.ClassId) : List Nat → M Unit
  | [] => pure ()
  | k :: ks => do
    let l' ← stepChecked prog l cls k
    match (← get).layouts.typeAt (← getAlloc l.alloc).ty l'.path with
    | .classT c' => checkMemPtrPath prog l' c' ks
    | _ => pure ()

/-- The member or base class subobject `k` of the object of class `cls` that the glvalue designating the
object at `loc` refers to (`TExpr.member`). -/
def memberStep (prog : Program) (loc : Loc) (cls : Lookup.ClassId) (k : Nat) : M Loc := do
  -- S68: the object at the start of storage an allocation function call returned, by the class of the object expression
  let loc ← resolveAt loc (.classT cls)
  let a ← liveAlloc loc.alloc
  -- [expr.ref]/10: the object expression designates an object of its class
  if (← get).layouts.typeAt a.ty loc.path != .classT cls then
    ub "[expr.ref]/10" "member access through a glvalue that does not designate an object of the class"
  else stepChecked prog loc cls k

/-- The object expression of a member function call without the conversions to base class subobjects
semantic analysis applied to it for the call (`Env.toBase`: the only member accesses of base class
subobjects, by their base-specifiers), and those conversions: the object the object expression refers
to ([class.base.init]/18, [class.cdtor]/4). -/
def peelBases (L : Layouts) : Nat → TExpr → TExpr × List (Lookup.ClassId × Nat)
  | f + 1, .member cls k e =>
    if (match L.cls? cls with | some c => decide (k < c.bases) | none => false) then
      let (o, steps) := peelBases L f e
      (o, steps ++ [(cls, k)])
    else (.member cls k e, [])
  | _, e => (e, [])

/-- The path of base-specifiers `p` from class `cls` passes through a virtual one. -/
def crossesVirtual (L : Layouts) : Lookup.ClassId → List Nat → Bool
  | _, [] => false
  | cls, k :: p => match L.cls? cls with
    | some c => c.isVirtualSlot k || match c.members[k]? with
      | some (.classT b) => crossesVirtual L b p
      | _ => false
    | none => false

/-- Where the subobject a virtual call is for stands to the object of the class a record of the dynamic
type holds (MODEL.md 14 [I]), from `q`, the record's path from that object, and `r`, the path from the
subobject called on to its record (`Layouts.recordPath` of its class): `.inl sub` when the subobject is
the recorded object's subobject at `sub` (`q` is `sub` then `r`: the record holds the subobject's class
or a class derived from it); `.inr rel` when the subobject contains the recorded object, at `rel` from it
(`r` is `rel` then `q`: the record, shared down the primary base classes, holds a base class whose
constructor or destructor set it last); `none` otherwise. -/
def recordSub (q r : List Nat) : Option (List Nat ⊕ List Nat) :=
  if q.drop (q.length - r.length) == r then some (.inl (q.take (q.length - r.length)))
  else if r.drop (r.length - q.length) == q then some (.inr (r.take (r.length - q.length)))
  else none

/-- [I] (MODEL.md 14) The entry a virtual call of `f0` finds in the table `dt` of the class whose
destructor set the record shared by the subobject called on, which contains that class's object: the
entry, for a subobject along the primary base classes from that object down to the record (at a prefix
of the record's path `q`), of a function `f0` overrides, as the table `ct` of `f0`'s class says (its
final overrider there is `f0`): the final overrider in the class being destroyed of the function the
call names ([class.cdtor]/4's first sentence). -/
def overriddenEntry (dt : List FinalOverrider) (ct : List FinalOverrider) (f0 : Lookup.FunId) (q : List Nat) :
    Option FinalOverrider :=
  dt.find? fun e => e.sub.isPrefixOf q && ct.any fun c => c.fn == e.fn && c.final == f0

/-- The subobject reached from the one at `l`, of class `cls`, by the path of base-specifiers `p`
(`stepTo` at each). -/
def stepsTo (l : Loc) (cls : Lookup.ClassId) (ptr : Bool) : List Nat → M Loc
  | [] => pure l
  | k :: p => do
    let l' ← stepTo l cls k ptr
    let L := (← get).layouts
    match (L.cls? cls).bind (·.members[k]?) with
    | some (.classT b) => stepsTo l' b ptr p
    | _ => pure l'

/-- S72: an unmarked read (`readAt`) of an indeterminate value of an unsigned ordinary character type: none of the uses
[basic.indet]/2 allows, which semantic analysis marks (`TExpr.ucharValue`, `readCarry`). -/
def indetUCharRead : Stop :=
  .undefined "read of an indeterminate value of unsigned char type where it is none of the uses that may produce one (the initialization of or assignment to an object of that type, an operand of a conditional, comma or cast to that type the use carries, a discarded-value expression): an integral promotion, another conversion, an operand of a built-in operator or a condition [basic.indet]/2"

/-- S76: `reprStop`'s message; S84: `wide`, where the bytes held the extra bits of a bit-field wider than its type after a store to it
(`Alloc.reprWide`, MODEL.md 9.1's S82 [I]), naming that case. -/
def reprStopMsg (copy wide : Bool) : String :=
  let what := if copy then "an object of class type with a subobject" else "an object"
  if wide then s!"a read of {what} that implicit object creation by a call of a non-allocating form created over the extra bits of a bit-field wider than its type after a store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them), with no value written since, is not in the reference yet"
  else s!"a read of {what} that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet"

/-- S76: a read of a value from a cell of an object implicit object creation by a call of a non-allocating form created over bytes
whose values it does not know (`Alloc.repr`; MODEL.md 9.1's S76 [I], docs/UNCLEAR.md): `copy`, by a copy of an object of class
type containing it. S80: since the created objects of scalar types get the values of the bytes they are created over
(`createdCells`), only where some byte is opaque (padding, a pointer's, a bit-field's, storage no object within its lifetime
occupies, an object of a class type created) or the bytes mix values, indeterminate and erroneous ones. -/
def reprStop {α : Type} (copy : Bool) (wide : Bool := false) : M α :=
  stop (.notYet (reprStopMsg copy wide))

/-- S76: whether cell `i` of allocation `a` holds a value implicit object creation did not know (`Alloc.repr`, within `Alloc.indet`). -/
def reprCell (a : Alloc) (i : Nat) : Bool := a.indet.contains i && a.repr.contains i

/-- S80: whether an access through a glvalue of type `ty` to an object of type `here` reads the object's representation: `ty` is
`char` or `unsigned char` and the object is of a class or array type, or a scalar type other than a narrow character type
(`typeAccess`'s `.repr`). -/
def reprWanted (ty here : Ty) : Bool :=
  accessChar (unqual ty) && (match here with
    | .classT _ | .array .. => true
    | .ref .. => false
    | h => typeAccess ty h == .repr)

/-- S80: byte 0 of the object representation of the object at `path` of allocation `al` (MODEL.md 9.1's S80 [D]: computed from
the cells): the scalar object within its lifetime whose storage holds it (`overlapObjs`), its byte by `Repr.encode`; opaque, with
the reason, for a bit-field, padding, a record of the dynamic type and the representations `cellScalar` does not know. With the
cell read, for the detection of unsequenced accesses. -/
def byteAt (al : Alloc) (path : List Nat) : M (Repr.Byte × Option Nat × String) := do
  let t := (← get).target
  let L := (← get).layouts
  let base := (al.region.map (·.2)).getD 0
  let s := base + L.offsetOf t al.ty path
  match overlapObjs t L al s (s + 1) 1000 [] al.ty base .obj with
  | .error what => return (.opaque, none, what)
  | .ok (os, _) =>
    let scal := os.filter fun o => match o.ty with | .classT _ | .array .. => false | _ => true
    -- S81: a byte of a bit-field, or of padding, as its bits (`Repr.regionBytesP`): the bit-fields' from their cells, the others
    -- the padding state's (`padAt`); before S81 both opaque; S84: a region allocation's its own, by its own offsets (before S84 not
    -- known)
    let pad : Nat → Repr.Pad := fun x => padAt al (x - base)
    -- S85: a record of the dynamic type's bytes opaque (`recordLeaves`; before, read as padding)
    let recs := recordLeaves L os
    let b := (Repr.regionBytesP t L (scal.map (regionLeaves.leafOf L al) ++ recs) pad s (s + 1)).headD .opaque
    match scal.find? (fun o => o.off ≤ s && s < o.off + o.size) with
    | none =>
      if recs.any (fun lf => lf.off ≤ s && s < lf.off + 8) then
        return (b, none, "the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance")
      else return (b, none, "padding, or a byte no scalar object within its lifetime occupies")
    | some o =>
      match o.ty with
      | .ref .. => return (b, none, "a byte of a reference")
      | _ =>
        let ci := L.cellIndex al.ty o.path
        let why := (cellScalar al ci).2
        -- S82: a byte holding extra bits of a bit-field wider than its type
        let wide : Bool := match bitFieldOf L al.ty o.path with
          | some (_, w) => decide (L.valueWidth t o.ty w < w)
          | none => false
        return (b, some ci, if wide then "the padding bits of a bit-field wider than its type, not known after a store to it, to which the draft gives no value (Clang writes zero bits, GCC keeps them), or where the machine does not know the padding"
          else if why == "" then "padding, or a byte no scalar object within its lifetime occupies" else why)

/-- S80: the lvalue-to-rvalue conversion of a glvalue of type `char` or `unsigned char` designating the object at `l` of another
type than a narrow character type ([expr.static.cast]/12: the pointer value is unchanged; [basic.lval]/11: type-accessible). By
[conv.lval]/3.4 (CWG2901) the result is "the value of type T congruent to V" for V the value contained in the object, which for an
object of an integer or enumeration type is the value of byte 0 of its object representation under the policy's byte order
(`Formal/ObjRepr.lean`'s `encode_byte0`, `byteValue_congruent`); for a `bool`, a floating-point or class or array object, where
congruence is not defined, MODEL.md 9.1's S80 [I] (docs/UNCLEAR.md): the value of byte 0 of its object representation (`byteAt`).
An indeterminate byte gives an indeterminate value: carried as S72's `Val.unset` where semantic analysis marked the read (`carry`),
undefined otherwise ([basic.indet]/2: through `char`, which is signed, always); an erroneous byte an erroneous value; a byte the
machine does not know a stop naming why. -/
def reprRead (a : Alloc) (l : Loc) (ty : Ty) (carry : Bool) : M Val := do
  let L := (← get).layouts
  let t := (← get).target
  let (b, ci, why) ← byteAt a l.path
  if let some c := ci then modify fun s => { s with reads := (l.alloc, location L a.ty c) :: s.reads }
  let to := match unqual ty with | .basic x => x | _ => .uchar
  match Repr.byteValue t to b with
  | .val v => pure (.int v)
  | .indet =>
    if carry then pure (.unset true)
    else if Elab.ucharLike t (unqual ty) then stop indetUCharRead
    else ub "[basic.indet]/2" "read through a glvalue of type char, which is not an unsigned ordinary character type, of a byte of the object representation of an object whose value is indeterminate ([basic.indet]/1)"
  | .err => if carry then pure (.unset false) else stop (.erroneous "read of an uninitialized object [basic.indet]/2")
  | _ => stop (.notYet s!"a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know ({why}) is not in the reference yet")

/-- Lvalue-to-rvalue conversion of the object at `l`, of type `ty` ([conv.lval]/3). -/
def readAt (l : Loc) (ty : Ty) : M Val := do
  -- S68: the object at the start of storage an allocation function call returned, by the type of the glvalue
  let l ← resolveAt l ty
  let a ← liveAlloc l.alloc
  -- [expr.const.core]/9 (S56): a reference not usable in constant expressions whose lifetime did not begin within the
  -- evaluation is treated as binding to an unspecified object (`unspecObj`); its value is that object's address, so naming,
  -- binding and passing the reference on are constant, and an access of the object, or a comparison of its address, is not
  -- (`NotConstant.unknownRef`, as before S56 every read of the reference was)
  if let some (o, false) ← outsideOf l.alloc then
    match a.ty, l.path with
    | .ref _ t _, [] => return .ptr (.whole (← unspecObj o t) [] false)
    | _, _ => pure ()
  -- [expr.const.core]/2: except a glvalue of type std::nullptr_t (S52); S65: and a copy of an object of class type without
  -- scalars, which reads none (`Consts.copyOf`)
  let L := (← get).layouts
  if ty != .basic .nullptrT && !((match ty with | .classT _ => true | _ => false) && L.cellCount ty == 0) then
    checkConstRead l (match a.ty, l.path with | .ref .., [] => true | _, _ => false)
  checkAccess a l ty
  checkActive l
  checkEnded a l
  -- S80: through char or unsigned char, an object of another type's representation (`reprRead`)
  if reprWanted ty (L.typeAt a.ty l.path) then return ← reprRead a l ty false
  let i := L.cellIndex a.ty l.path
  match ty with
  | .basic .nullptrT => pure (.ptr .null)     -- the result is a null pointer constant
  | .classT id =>
    -- semantic analysis copies an object of a polymorphic class member by member, never by its cells
    if ((L.cls? id).map (·.dynamic)).getD false then stop (.internal "a copy of the cells of an object of a polymorphic class") else
    let tys := L.cellTypes ty
    -- S71: a copy of an object with a subobject with scalars whose lifetime implicit object creation did not begin
    -- (`Alloc.unbegun`): the copy reads them, accessing objects outside their lifetime ([basic.life]/8)
    if a.unbegun.any fun q => l.path.isPrefixOf q && q.length > l.path.length && L.cellCount (L.typeAt a.ty q) > 0 then
      ub "[basic.life]/8" "a copy of an object of class type reads a subobject, not of an implicit-lifetime type, whose lifetime implicit object creation did not begin ([intro.object]/13's note)"
    -- S69: a copy of an object part of whose storage another object reused (`Alloc.reused` below it): the copy reads the
    -- subobjects there, whose storage holds the other object's representation
    if a.reused.any fun q => l.path.isPrefixOf q && q.length > l.path.length then
      stop (.notYet "a copy of an object of class type part of whose storage a placement new-expression reused for another object is not in the reference yet")
    -- S76: a member whose value implicit object creation did not know (`Alloc.repr`)
    if (List.range tys.length).any fun k => reprCell a (i + k) then
      reprStop true ((List.range tys.length).any fun k => reprCell a (i + k) && a.reprWide.contains (i + k))
    -- S72: indeterminate values (`Alloc.indet`) are copied memberwise too (`copyCells`; S62 to S71 stopped here)
    modify fun s => { s with reads := (List.range tys.length).map (fun k => (l.alloc, location L a.ty (i + k))) ++ s.reads }
    match copyCells (← get).target a.cells a.indet i (tys.zip (L.cellVariant 1000 ty)) 0 [] with
    -- S88: with the padding states of its unions' bytes (`unionPads`), which `storeVal` gives the destination
    | .ok cs => pure (.obj cs (unionPads (← get).target L a ty (L.offsetOf (← get).target a.ty l.path)))
    | .error e => stop e
  | _ =>
    modify fun s => { s with reads := (l.alloc, location L a.ty i) :: s.reads }
    -- S62: an indeterminate value of an object a placement new-expression created (`Alloc.indet`), also where a
    -- zero-initialization before its initialization wrote the cell
    -- S72: of an unsigned ordinary character type too: the uses [basic.indet]/2 allows are marked (`TExpr.ucharValue`,
    -- `readCarry`), so this one is none of them (S71 stopped here for unsigned char)
    -- S76: a value implicit object creation did not know (`Alloc.repr`)
    if reprCell a i then return ← reprStop false (a.reprWide.contains i)
    if a.indet.contains i then
      if Elab.ucharLike (← get).target (unqual ty) then return ← stop indetUCharRead
      -- S68: an object implicit object creation created ([basic.indet]/1: dynamic storage duration)
      if a.implicit then
        return ← ub "[basic.indet]/2" "read of an indeterminate value: an object implicit object creation created in storage an allocation function returned ([intro.object]/13, [basic.indet]/1: dynamic storage duration) whose value no initialization or assignment wrote"
      if a.dynamic then
        return ← ub "[basic.indet]/2" "read of an indeterminate value: an object with dynamic storage duration a new-expression created ([expr.new]/10, [basic.indet]/1) whose initialization wrote no value"
      return ← ub "[basic.indet]/2" "read of an indeterminate value: an object a placement new-expression created ([expr.new]/10, [basic.indet]/1; MODEL.md 9.1 [I]) whose initialization wrote no value, or read before its initialization ([basic.life]/2)"
    match a.cells[i]? with
    -- S70: through the corresponding signed or unsigned type, or char or unsigned char on a narrow character type
    -- ([basic.lval]/11, `typeAccess`), the value of the glvalue's type with the object's representation
    | some (some v) =>
      -- S80: [conv.lval]/3.3: a bool whose byte implicit object creation gave a value no bool has (`viewChoose`, `createdCells`)
      if invalidBool (L.typeAt a.ty l.path) v then return ← stop invalidBoolRead
      pure (accessValue (← get).target (L.typeAt a.ty l.path) ty v)
    | some none =>
      match a.ty, l.path with
      -- a reference variable named in its own initializer, before its lifetime begins ([basic.life]/3, /5;
      -- before S43 found by the declaration of the temporary it binds running first, MODEL.md 9.1)
      | .ref .., [] => ub "[basic.life]/3, /5" "a reference used before its initialization is complete"
      | _, _ => stop (.erroneous "read of an uninitialized object [basic.indet]/2")
    | none => stop (.internal "bad cell")

/-- S72: the value `readCarry` gives for a cell: an indeterminate one (`Alloc.indet`, [basic.indet]/1: dynamic storage
duration; also where a zero-initialization before its initialization wrote the cell) `.unset true`, a value by `conv` (S70's
`accessValue`, as `readAt`), a cell without one `.unset false` (an erroneous value, [basic.indet]/1: automatic storage
duration) unless it is a reference's named before its initialization is complete ([basic.life]/3, /5). -/
def carryCell (indet : Bool) (cell : Option (Option Val)) (refRoot : Bool) (conv : Val → Val) : Except Stop Val :=
  if indet then .ok (.unset true) else
  match cell with
  | some (some v) => .ok (conv v)
  | some none =>
    if refRoot then .error (.undefined "a reference used before its initialization is complete [basic.life]/3, /5")
    else .ok (.unset false)
  | none => .error (.internal "bad cell")

/-- S72: lvalue-to-rvalue conversion of the object at `l` through a glvalue of the unsigned ordinary character type `ty`,
where semantic analysis marked it (`TExpr.ucharValue`): an indeterminate or erroneous value is no undefined or erroneous
behavior there ([basic.indet]/2) and is carried as `Val.unset` (before S72 `readUChar`, for the right operand of a simple
assignment only, an erroneous value as `.obj [none]` and an indeterminate one a stop). The checks are `readAt`'s. -/
def readCarry (l : Loc) (ty : Ty) : M Val := do
  let l ← resolveAt l ty
  let a ← liveAlloc l.alloc
  checkConstRead l false
  checkAccess a l ty
  checkActive l
  checkEnded a l
  let L := (← get).layouts
  -- S80: as `readAt`
  if reprWanted ty (L.typeAt a.ty l.path) then return ← reprRead a l ty true
  let i := L.cellIndex a.ty l.path
  modify fun s => { s with reads := (l.alloc, location L a.ty i) :: s.reads }
  -- S76: a value implicit object creation did not know (`Alloc.repr`)
  if reprCell a i then reprStop false (a.reprWide.contains i)
  let tg := (← get).target
  match carryCell (a.indet.contains i) a.cells[i]? (match a.ty, l.path with | .ref .., [] => true | _, _ => false)
      (accessValue tg (L.typeAt a.ty l.path) ty) with
  | .ok v => pure v
  | .error e => stop e

/-- S72: the cells a value stored from cell `i` on gives an indeterminate value: an indeterminate prvalue's, and those of a
class prvalue whose copy carried one (`copyCells`). -/
def indetCells (i : Nat) : Val → List Nat
  | .unset true => [i]
  | .obj cs _ => (cs.zipIdx.filter fun (x, _) => match x with | some (.unset true) => true | _ => false).map (i + ·.2)
  | _ => []

/-- Store a value in the object at `l`, which an initialization or assignment designates (S81: without `storeVal`'s change of the
padding state, for the machine's zero steps). -/
def storeValRaw (l : Loc) (v : Val) : M Unit := do
  let a ← liveAlloc l.alloc
  let s0 ← get
  let L := s0.layouts
  let i := L.cellIndex a.ty l.path
  let n := match v with | .obj cs _ => cs.length | _ => 1
  -- a bit-field holds the value as its width gives it
  let v := match v, (L.cellBits a.ty)[i]? with
    | .int x, some (some (w, _)) => Val.int (bitValue s0.target L ((L.cellTypes a.ty).getD i (.basic .int)) w x)
    | v, _ => v
  -- S62: the cells written no longer have indeterminate values (`Alloc.indet`); S72: but those an indeterminate value is
  -- stored in have ([basic.indet]/2: the object "is initialized to an indeterminate value", or the value replaces its own)
  let indet := (if a.indet.isEmpty then a.indet else a.indet.filter fun j => !(i ≤ j && j < i + n)) ++ indetCells i v
  -- S76: and those an indeterminate value is stored in hold no value implicit object creation did not know (`Alloc.repr`)
  let repr := writeRepr a.repr i n
  modify fun s => { s with allocs := s.allocs.set! l.alloc { a with cells := place a.cells i v, indet := indet, repr := repr,
                                                                     reprWide := writeRepr a.reprWide i n },
                           writes := (List.range n).map (fun k => (l.alloc, location L a.ty (i + k))) ++ s.writes }

/-- S82: whether an object of type `ty` has a bit-field wider than its type among its subobjects (`Layouts.cellBits`, by cell). -/
def hasWideField (t : Target) (L : Layouts) (ty : Ty) : Bool :=
  ((L.cellBits ty).zip (L.cellTypes ty)).any fun (b, ct) => match b with
    | some (w, _) => decide (L.valueWidth t ct w < w)
    | none => false

/-- S88: whether the subobject `rest` steps below an object of type `ty` is strictly below a union subobject of it (or of the object
itself, if it is a union). -/
def belowUnion (L : Layouts) : Ty → List Nat → Bool
  | _, [] => false
  | ty, k :: rest =>
    (match ty with | .classT id => ((L.cls? id).map (·.isUnion)).getD false | _ => false) || belowUnion L (L.typeAt ty [k]) rest

/-- S88: the allocation `a` after a class value is stored in the object of type `ty` at `p`: the construction states, the ends of
lifetimes (`Alloc.ended`, `reused`, `partly`, `unbegun`) and the vacant places of the objects strictly below each of its union
subobjects gone ([class.copy.ctor]/16: "For each object nested within the object that is the source of the copy, a corresponding object
o nested within the destination is identified (if the object is a subobject) or created (otherwise), and the lifetime of o begins before
the copy is performed"; [class.copy.assign]/13 the same, "created", unless source and destination are the same object): the union's
objects after the copy are the source's, as `setActive` leaves those of a new member. Before S88 a member within the active member whose
lifetime a pseudo-destructor or explicit destructor call had ended stayed so after an assignment of the union (a false [basic.life]/8
report, since S61). A non-union class's own subobjects are copied memberwise ([class.copy.ctor]/15, [class.copy.assign]/12): an
assignment to one whose lifetime ended is undefined ([basic.life]/8), so their entries stay. -/
def beginNested (L : Layouts) (a : Alloc) (p : List Nat) (ty : Ty) : Alloc :=
  let gone (q : List Nat) : Bool := p.isPrefixOf q && belowUnion L ty (q.drop p.length)
  { a with states := a.states.filter (!gone ·.1), ended := a.ended.filter (!gone ·), vacant := a.vacant.filter (!gone ·),
           reused := a.reused.filter (!gone ·), partly := a.partly.filter (!gone ·), unbegun := a.unbegun.filter (!gone ·) }

/-- S88: the padding ranges `rs`, by offsets from an object's first byte, by offsets from the byte `lo` of its allocation. -/
def shiftPads (lo : Nat) (rs : List (Nat × Nat × Repr.Pad)) : List (Nat × Nat × Repr.Pad) :=
  rs.map fun (x, y, p) => (lo + x, lo + y, p)

/-- The padding state of the bytes of the object at `l` after a value is stored in it (`storeVal`). S81: a class value with a union
(`Layouts.cellVariant`) is a copy or a class prvalue's result, and the copy of a union copies its object representation
([class.copy.ctor]/16, [class.copy.assign]/13), the padding of the source's bytes beyond its active member included, which the
cells do not carry: the padding state of the object stored was not known (MODEL.md 9.1's S81 [D]). S88: a value read from an
object carries it (`Val.obj`'s second field, `unionPads`), and the destination's unions' bytes take it; without it (`none`) the
padding state of the object stored is not known as before. The copy of a non-union class is memberwise ([class.copy.ctor]/15,
[class.copy.assign]/12), its padding the destination's own (S88: also where it has a union member, whose bytes only are the
source's). -/
def storePads (l : Loc) (v : Val) : M Unit := do
  let a ← getAlloc l.alloc
  let t := (← get).target
  let L := (← get).layouts
  match v with
  | .obj _ ps =>
    let ty := L.typeAt a.ty l.path
    -- S82: and a copy of a class with a bit-field wider than its type, whose extra bits a store may or may not write; S84: those
    -- extra bits `Repr.Pad.wideStore`, so that a read of an object created over them names the case
    let variant := (L.cellVariant 1000 ty).any id
    if variant || hasWideField t L ty then
      let (lo, hi) := subRange t L a.ty l.path
      -- S88 (MODEL.md 9.1's S88 [D]): a value read from an object carries the padding states of its unions' bytes (`unionPads`),
      -- which the destination's unions' bytes take, byte by byte (a union's copy copies its object representation); the class's
      -- own padding outside them keeps the destination's state (the copy of a non-union class is memberwise, S81's [I]), but the
      -- extra bits of its wide bit-fields (S82's [I]); a value without them (`none`) as before S88
      match ps with
      | some rs => setPadsAll l.alloc (shiftPads lo rs)
      | none => setPads l.alloc lo hi .opaque
      if ps.isSome || !variant then
        for (_, pt, off, fld) in scalarParts t L 1000 [] ty lo do
          if let some (sh, w) := fld then
            let vw := L.valueWidth t pt w
            if vw < w then
              let st := 8 * off + sh
              setPads l.alloc ((st + vw) / 8) ((st + w + 7) / 8) .wideStore
  | _ =>
    -- S82: the extra bits of a bit-field wider than its type, padding bits ([class.bit]/1), after a store to it: not known
    -- (MODEL.md 9.1's S82 [I]: the draft gives them no value, and Clang writes zero bits where GCC keeps them)
    match bitFieldOf L a.ty l.path with
    | some (sh, w) =>
      let vw := L.valueWidth t (L.typeAt a.ty l.path) w
      if vw < w then
        let st := 8 * L.offsetOf t a.ty l.path + sh
        -- S84: `wideStore`, not known, naming the case (before S84 `opaque`)
        setPads l.alloc ((st + vw) / 8) ((st + w + 7) / 8) .wideStore
    | none => pure ()

/-- S88: the objects nested within the union subobjects of a class value stored at `l` begin their lifetimes (`beginNested`). -/
def beginNestedAt (l : Loc) (v : Val) : M Unit :=
  match v with
  | .obj _ _ => modify fun s => { s with allocs := match s.allocs[l.alloc]? with
      | some a => s.allocs.set! l.alloc (beginNested s.layouts a l.path (s.layouts.typeAt a.ty l.path))
      | none => s.allocs }
  | _ => pure ()

/-- Store a value in the object at `l`, which an initialization or assignment designates: its cells (`storeValRaw`), the lifetimes of
the objects nested within its unions (`beginNestedAt`), then the padding state of its bytes (`storePads`). -/
def storeVal (l : Loc) (v : Val) : M Unit := do
  storeValRaw l v
  beginNestedAt l v
  storePads l v

/-- Assignment to the object at `l` through a glvalue of type `ty`. -/
def writeAt (l : Loc) (ty : Ty) (v : Val) : M Unit := do
  -- S68: as `readAt`
  let l ← resolveAt l ty
  let a ← liveAlloc l.alloc
  -- [expr.const.core]/2: "a modification of an object ... unless it is applied to a non-volatile lvalue of literal type
  -- that refers to a non-volatile object whose lifetime began within the evaluation of E" (S52, the constant mode)
  if (← outsideOf l.alloc).isSome then notConst .modification
  -- S56: the unspecified object a reference not usable is treated as binding to (S41's reading of the reference)
  if (← get).cunspec.any (·.2 == l.alloc) then notConst .unknownRef
  checkAccess a l ty (write := true)
  checkActive l false
  checkEnded a l
  -- [dcl.type.cv]/4: a modification of a const object during its lifetime ([expr.assign], [expr.post.incr],
  -- [expr.pre.incr]); initialization is not one (`storeVal`)
  if constInEffect (← get).layouts a l.path then
    ub "[dcl.type.cv]/4" "modification of a const object during its lifetime"
  -- S70: through the corresponding signed or unsigned type, or char or unsigned char on a narrow character type
  -- ([basic.lval]/11, `typeAccess`), the value of the object's type with the representation of the value written
  storeVal l (accessValue (← get).target ty ((← get).layouts.typeAt a.ty l.path) v)

/-- An order of evaluation that semantic analysis did not decide (`Sequencing.lean`). -/
def undecided {α : Type} : M α := stop (.internal "an order of evaluation that semantic analysis did not decide")

/-- Evaluate two operands that are unsequenced relative to each other, the first one first.
[intro.execution]/10: a side effect on a scalar that is unsequenced relative to another side
effect on it, or to a value computation using it, is undefined. The check does not depend on
which is evaluated first. -/
def unsequencedPair {α β : Type} (ma : M α) (mb : M β) : M (α × β) := do
  let s0 ← get
  set { s0 with reads := [], writes := [] }
  let a ← ma
  let s1 ← get
  set { s1 with reads := [], writes := [] }
  let b ← mb
  let s2 ← get
  let conflict := s1.writes.any (fun l => s2.reads.contains l || s2.writes.contains l) ||
    s2.writes.any (fun l => s1.reads.contains l)
  if conflict then ub "[intro.execution]/10" "unsequenced modification and access of an object"
  else do
    set { s2 with reads := s0.reads ++ s1.reads ++ s2.reads, writes := s0.writes ++ s1.writes ++ s2.writes }
    pure (a, b)

/-- Evaluate two unsequenced operands in the order semantic analysis recorded. -/
def unsequenced {α β : Type} (o : Seq) (ma : M α) (mb : M β) : M (α × β) :=
  match o with
  | .written => unsequencedPair ma mb
  | .reversed => do
    let (b, a) ← unsequencedPair mb ma
    pure (a, b)
  -- [intro.execution]/16: in an evaluation as a core constant expression, lexical order (S52: the constant mode runs
  -- the program's snapshot before the sequencing step, whose `unset` orders it reads as `written`, which
  -- `Sequencing.fix .written` would write; MODEL.md 14)
  | .unset => do if ← inConst then unsequencedPair ma mb else undecided

/-- The items in the order semantic analysis recorded for their evaluation. -/
def inOrder {α : Type} (o : Seq) (xs : List α) : M (List α) :=
  match o with
  | .written => pure xs
  | .reversed => pure xs.reverse
  | .unset => do if ← inConst then pure xs else undecided   -- [intro.execution]/16 (S52)

/-- A class prvalue reached as a value: semantic analysis gives every evaluated class prvalue its
result object, an object it initializes or a temporary it materializes ([class.temporary]/2,
[expr.context]/2), so the machine never creates one itself. -/
def noResult {α : Type} : M α := do
  -- in the constant mode, the value of a class prvalue the evaluation gives as its result (S52)
  if ← inConst then
    notConst (.notYet "a result of class type (slice 3 of the constant evaluation of calls, CLAUDE.md \"Next\")")
  stop (.internal "a class prvalue without a result object")

/-- Indirection, [expr.unary.op]/1: the pointer must point to an object. -/
def derefPtr (p : Ptr) : M Loc := do
  -- S68: the start of storage whose object a placement new-expression of another type replaced designates what is there now
  let p ← canonStart p
  match p with
  | .null => ub "[expr.unary.op]/1" "indirection through a null pointer"
  | .elem a path i n =>
    if i < n then do
      let _ ← liveAlloc a
      -- S73: the elements of an implicitly created array the indirection needed (`Alloc.need`)
      if path == [] then markNeed a (i + 1)
      pure { alloc := a, path := path ++ [i] }
    else ub "[expr.unary.op]/1" "indirection through a past-the-end pointer"
  | .whole a path past =>
    if past then ub "[expr.unary.op]/1" "indirection through a past-the-end pointer"
    else do
      -- S68: the start of storage an allocation function call returned that holds no object: the lvalue designates what
      -- implicit object creation chooses for the operation that uses it (`resolveAt`), except that "the effect of indirecting
      -- through a pointer returned from a request for zero size is undefined" ([basic.stc.dynamic.allocation]/2)
      if path == [] then
        let al ← getAlloc a
        if al.live && al.noObj && al.call.isSome then
          if al.call.any (·.1 == 0) then
            return ← ub "[basic.stc.dynamic.allocation]/2" "indirection through a pointer returned from a request for zero size"
          return { alloc := a, path := [] }
      let _ ← liveAlloc a
      pure { alloc := a, path := path }

/-- The object a reference designates (`TExpr.refGlv`, S54), from the pointer value that stands for the reference: no
check of its storage or its lifetime. [dcl.ref]/6's note: "The object designated by such a glvalue can be outside its
lifetime"; binding a reference ([dcl.init.ref]/5), naming it, returning it ([stmt.return]/6) and passing it on perform no
indirection ([expr.unary.op]/1), and the draft makes none of them undefined where the object's storage has ended
(MODEL.md 9.1 [I]); the accesses check it ([basic.life]/7, /8: `readAt`, `writeAt`, `memberStep`, member function calls,
`memAccess`). A reference never refers to the null pointer value or past the end of an object ([dcl.ref]/6's note: binding
one is an indirection, `derefPtr`); those keep `derefPtr`'s messages. -/
def refLoc (p : Ptr) : M Loc := do
  -- S68: as `derefPtr`
  let p ← canonStart p
  match p with
  | .null => ub "[expr.unary.op]/1" "indirection through a null pointer"
  | .elem a path i n =>
    if i < n then pure { alloc := a, path := path ++ [i] }
    else ub "[expr.unary.op]/1" "indirection through a past-the-end pointer"
  | .whole a path past =>
    if past then ub "[expr.unary.op]/1" "indirection through a past-the-end pointer"
    else pure { alloc := a, path := path }

def arrayLen : Ty → Nat
  | .array _ _ n => n
  | _ => 1

/-- Address of an object, [expr.unary.op]/3. -/
def addrOf (l : Loc) : M Ptr := do
  let a ← getAlloc l.alloc
  pure (ptrTo (← get).layouts a.ty l.alloc l.path)

/-- The offset in its allocation of the address a pointer represents ([basic.compound]/3). -/
def ptrOffset (t : Target) (L : Layouts) (root : Ty) : Ptr → Nat
  | .elem _ path i _ =>
    let et := match L.typeAt root path with | .array _ e _ => e | e => e
    L.offsetOf t root path + i * (L.sizeAlign t et).1
  | .whole _ path past =>
    L.offsetOf t root path + (if past then (L.sizeAlign t (L.typeAt root path)).1 else 0)
  | .null => 0

/-- S70: [expr.const.core]/2's conversion bullet for a pointer to void `p` converted to a pointer to `to`: "P is a null pointer
value or points to an object whose type is similar to T" ([conv.qual]/2); a pointer past the end of an object, or into
storage whose duration ended, points to no object. -/
def voidPtrOk (to : Ty) (p : Ptr) : M Bool := do
  match allocOf p, objectPath p with
  | none, _ => pure true
  | some _, none => pure false
  | some ai, some path =>
    let a ← getAlloc ai
    pure (a.live && Overload.similar (unqual ((← get).layouts.typeAt a.ty path)) (unqual to))

/-- `static_cast` from a pointer to void to a pointer to `to`, [expr.static.cast]/12. -/
def fromVoid (t : Target) (to : Ty) (p : Ptr) : M Ptr := do
  -- S68: the start of storage reused for an object of another type is the start of what is there now
  let p ← canonStart p
  -- S70: in the constant mode, [expr.const.core]/2's bullet: the null pointer value or a pointer to an object whose type is
  -- similar to the target's (`NotConstant.voidPtr`; before S70 not checked)
  if ← inConst then
    if !(← voidPtrOk to p) then notConst .voidPtr
  match allocOf p with
  | none => pure p
  | some ai =>
    let L := (← get).layouts
    let a ← getAlloc ai
    let al := (L.sizeAlign t to).2
    -- S67: storage an allocation function call returned ([expr.static.cast]/12): holding the object a placement
    -- new-expression created at its start, the result is a pointer to an object of the target type pointer-interconvertible
    -- with it ([basic.compound]/5), the address aligned as the storage is (`Alloc.storageAlign`), and for any other target
    -- type a stop (an object of that type implicit object creation could have created there)
    -- S68: holding no object, the pointer points to "a suitable created object" implicit object creation chooses
    -- ([intro.object]/14, /16) at the first operation whose definedness depends on it (MODEL.md 9.1's S68 [D]): the pointer to
    -- the storage's start, which designates what is chosen there for the type of that operation (`resolveAt`,
    -- `startForArith`); holding objects implicit object creation created, the object of the target type at its start, an
    -- array's first element, or pointer-interconvertible with it; the pointer to the start, which a use resolves, if none
    if a.call.isSome then
      -- S70: the region of a non-allocating call (`Alloc.viewOf`) before implicit object creation chose: its start's alignment,
      -- the storage root's start's as the policy guarantees it plus the region's offset (`alignCase`)
      if a.live && a.viewOf.isSome then
        let (r, s) := a.region.getD (ai, 0)
        if alignCase (storageBaseAlign t L (← getAlloc r)) al s != 0 then
          stop (.unspecified "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12")
        return p
      if a.live && a.noObj then
        if a.storageAlign < al then
          stop (.unspecified "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12")
        return p
      -- S70: a non-allocating call's region holding the objects implicit object creation chose: aligned as its start is
      let regionMis : Bool ← match a.region with
        | some (r, s) => do pure (alignCase (storageBaseAlign t L (← getAlloc r)) al (s + ptrOffset t L a.ty p) != 0)
        | none => pure (ptrOffset t L a.ty p % al != 0 || a.storageAlign < al)
      if regionMis then
        stop (.unspecified "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12")
      if a.live && p == .whole ai [] false then
        let first : List Nat := match L.typeAt a.ty [] with
          | .array .. => [0]
          | _ => []
        -- S73: the objects at the start a pointer to it can point to (`startObjs`, which begins with the former list)
        -- S84: only objects within the active members of the unions on their paths (`activeAlong`)
        let starts : List (List Nat) := (startObjs L a.ty).filter (activeAlong L a)
        match starts.find? (fun q => unqual (L.typeAt a.ty q) == unqual to) with
          | some q =>
            -- S71: a pointer into an implicitly created array other than its start (`markArith`)
            if q != [] then markArith ai
            return ptrTo L a.ty ai q
          | none => return p
      match objectPath p with
      | none => return p
      | some path =>
        -- S84: only objects within the active members of the unions on their paths (`activeAlong`)
        match ((interconvertible L a.ty path).filter (activeAlong L a)).find? (fun q => unqual (L.typeAt a.ty q) == unqual to) with
        | some q => return ptrTo L a.ty ai q
        | none => return ← stop (.notYet "a pointer converted from void* to a type of which no object pointer-interconvertible with the object it points to exists, in storage an allocation function returned, where implicit object creation could have created one ([intro.object]/14, /16), is not in the reference yet")
    -- an address that does not satisfy the alignment of the type gives an unspecified
    -- pointer value; that of an allocation with a weaker alignment depends on where it is
    -- S75: an array new-expression's array object's start aligned as the policy guarantees it (`storageBaseAlign`: for arrays of
    -- char and unsigned char at least as [expr.new] does)
    let mis := if a.dynamic && a.arrayNew then alignCase (storageBaseAlign t L a) al (ptrOffset t L a.ty p) != 0
      else ptrOffset t L a.ty p % al != 0 || (L.sizeAlign t a.ty).2 < al
    if mis then
      stop (.unspecified "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12")
    else
      match objectPath p with
      | none => pure p
      | some path =>
        -- S84: only objects within the active members of the unions on their paths (`activeAlong`): a member of a union that is not
        -- active is no object b ([expr.static.cast]/12; MODEL.md 14's S84 [I]), so the pointer value is unchanged
        match ((interconvertible L a.ty path).filter (activeAlong L a)).find? (fun q => unqual (L.typeAt a.ty q) == unqual to) with
        | some q => pure (ptrTo L a.ty ai q)
        | none => pure p

/-- S67: whether pointer arithmetic from the object at `path` of allocation `a` that is not an array element could, by implicit
object creation, be within an array: the complete object a placement new-expression created at the start of storage an
allocation function call returned (`Alloc.call`), which may have become an element of an array object implicitly created there
([intro.object]/2, /13, /16), so that the arithmetic's definedness depends on that choice (MODEL.md 9.4's S67 [I]). -/
def inCallStorage (a : Nat) (path : List Nat) : M Bool := do
  -- S73: not after a reuse (`Alloc.reuses`): the object a placement new-expression created anew there is a complete object, no
  -- element of an array implicit object creation created, whose lifetime the first object's creation ended ([basic.life]/2)
  let al ← getAlloc a
  pure (path == [] && al.call.isSome && al.reuses.isNone)

/-- S68: a pointer `p` to the start of storage an allocation function call returned, as a pointer of type "pointer to `ty`"
for a conversion whose definedness depends on the object it points to (a derived-to-base conversion, [conv.ptr]/3; a
static_cast to a derived class, [expr.static.cast]/11): the object of that type there (`resolveAt`, with implicit object
creation's choice where the storage holds no object, if `choose`; there a stop otherwise, the choice of an object of the derived
class being needed). Every other pointer unchanged. -/
def startPtrAs (p : Ptr) (ty : Ty) (derived : Option Ty) : M Ptr := do
  let p ← canonStart p
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    if al.call.isNone || !al.live then return p
    -- S71: a static_cast to the derived class `D` of a pointer to its base class there ([expr.static.cast]/11): defined only if
    -- the pointer points to a base class subobject of an object of `D`, so implicit object creation's choice for `D`, as an
    -- access through it would make it (`implicitChoose`); undefined under every choice for a class that is not an
    -- implicit-lifetime class (no object of it is created implicitly, [intro.object]/13)
    if al.noObj && al.viewOf.isSome && derived.isSome then
      stop (.notYet "a static_cast to a derived class of a pointer to the start of storage an allocation function returned holding no object, whose objects implicit object creation chooses, is not in the reference yet")
    if al.noObj && al.viewOf.isNone then
      if let some d := derived then
        let L := (← get).layouts
        match unqual d with
        | .classT id =>
          if !(((L.cls? id).map fun c => c.implicitLifetime && !c.dynamic).getD false) then
            ub "[expr.static.cast]/11, [intro.object]/13" "a static_cast to a derived class that is not an implicit-lifetime class ([class.prop]/8) of a pointer to the start of storage an allocation function returned holding no object a new-expression created: implicit object creation creates no object of the derived class there, so the pointer does not point to a base class subobject of one"
        | _ => pure ()
        implicitChoose a d false
    let l ← resolveAt { alloc := a, path := [] } ty
    pure (ptrTo (← get).layouts (← getAlloc a).ty a l.path)
  | _ => pure p

/-- S68: the scalar object a placement new-expression created first at the start of storage an allocation function call
returned (`placeFirst`), on pointer arithmetic from it: implicit object creation at the call ([intro.object]/16) may have
created the maximal array of its type that fits, whose first element the new object became ([intro.object]/2: the array's
lifetime begun, the storage exactly overlaying the element's, of its type), as the arithmetic needs ([expr.add]/4, /6), which
is the choice (MODEL.md 9.1's S68 [D]): the allocation becomes that array, the object its first element, its value, end of
lifetime as they were, the other elements' values indeterminate ([basic.indet]/1). Only for a scalar within its lifetime
(no `Alloc.ended`, `states`, `vacant` entry), whose pointers all point to its start: a pointer into an object of class type
would have to become one into the array's first element. -/
def implicitAround (a : Nat) : M Unit := do
  let al ← getAlloc a
  let L := (← get).layouts
  let t := (← get).target
  let U := unqual al.ty
  let n := (al.call.map (·.1)).getD 0
  let sz := (L.sizeAlign t U).1
  let k := L.cellCount U
  let aty := Ty.array false U (n / sz)
  let total := L.cellCount aty
  if total > newArrayCellLimit then
    stop (.limit "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity")
  modify fun s => { s with allocs := s.allocs.set! a { al with ty := aty, cells := al.cells ++ Array.replicate (total - al.cells.size) none,
                                                                implicit := true, arith := true, placedFirst := true,
                                                                indet := al.indet ++ (List.range (total - k)).map (k + ·) } }

/-- S71: the object of class type a placement new-expression created first at the start of storage an allocation function call
returned (`placeFirst`), on pointer arithmetic from a pointer to it of its type (MODEL.md 9.1's S71 [D]): implicit object creation
at the call ([intro.object]/16) may have created the maximal array of its class that fits, whose first element the new object
became ([intro.object]/2), as the arithmetic needs ([expr.add]/4), which is the choice, as `implicitAround`'s for a scalar: the
array is an allocation of its own (`Alloc.aroundOf`), its first element this allocation's object, which keeps its cells,
construction states, records and every pointer into it, the others the new allocation's, with indeterminate values
([basic.indet]/1), the lifetimes of those not of implicit-lifetime types and of their subobjects that are not ([intro.object]/13's
note) not begun (`Alloc.unbegun`). The allocation and its first element and later elements, `(b, m)`; `none`, a stop, for an
object whose lifetime ended, under construction or destruction, const, a class with a reference member, or storage another
object reused. -/
def classAround (a : Nat) : M (Option (Nat × Nat)) := do
  let al ← getAlloc a
  if let some b := al.around then return some (b, arrayLen (← getAlloc b).ty)
  let L := (← get).layouts
  let t := (← get).target
  let some (n, _) := al.call | return none
  let .classT _ := unqual al.ty | return none
  if !al.live || al.noObj || al.implicit || al.const || al.constNew || al.reuses.isSome || al.reusedBy.isSome ||
      !al.regions.isEmpty || al.region.isSome || al.viewOf.isSome || !al.ended.isEmpty || !al.vacant.isEmpty then return none
  match stateOf L al [] with
  | none | some .constructed => pure ()
  | _ => return none
  let U := unqual al.ty
  let some ps := elemUnbegun L U | return none
  let sz := (L.sizeAlign t U).1
  if sz == 0 then return none
  let m := n / sz
  let aty := Ty.array false U m
  if L.cellCount aty > newArrayCellLimit || m * ps.length > newArrayCellLimit then
    stop (.limit "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity")
  let cells := noCells L aty
  let es := unbegunIn ps 1 m
  let st ← get
  let b := st.allocs.size
  let nb : Alloc := { ty := aty, live := true, cells := cells, indet := List.range cells.size, ended := es, unbegun := es,
                      implicit := true, arith := true, placedFirst := true, aroundOf := some a }
  set { st with allocs := (st.allocs.set! a { al with around := some b }).push nb }
  return some (b, m)

/-- S71: a pointer to the first element of the array an allocation function call's object is the first element of
(`Alloc.aroundOf`) as the pointer to that object, the start of the storage; every other pointer unchanged. -/
def aroundPtr (p : Ptr) : M Ptr := do
  match p with
  | .elem b [] 0 _ =>
    match (← getAlloc b).aroundOf with
    | some a => pure (.whole a [] false)
    | none => pure p
  | _ => pure p

/-- S71: a pointer into the object of an allocation function call that is the first element of an array (`Alloc.around`), for
subtraction and comparison, as a pointer into that element of the array's allocation, the start as the pointer to the element;
every other pointer unchanged. -/
def aroundNorm (p : Ptr) : M Ptr := do
  match allocOf p with
  | none => pure p
  | some a =>
    match (← getAlloc a).around with
    | none => pure p
    | some b =>
      let m := arrayLen (← getAlloc b).ty
      match p with
      | .whole _ [] past => pure (.elem b [] (if past then 1 else 0) m)
      | .whole _ path past => pure (.whole b (0 :: path) past)
      | .elem _ path i n => pure (.elem b (0 :: path) i n)
      | .null => pure p

/-- S73: pointer arithmetic on a pointer of type "pointer to `T`" to the start of the storage `al` of an allocation function call,
where no object of a type similar to `T` is at the start (`startForArith`): undefined where no set of implicitly created objects
gives one there with the earlier operations defined ([expr.add]/4, /6, [intro.object]/10, /13; `kEmpty`, MODEL.md 9.4's S73 [I]),
the object there being of type `here` (an implicitly created array's element type, or the object a placement new-expression
created); otherwise a stop. -/
def arithNone (al : Alloc) (here T : Ty) : M Ptr := do
  let L := (← get).layouts
  let (H, need, nH) := startUse al here
  if kEmpty L unqual nH H need T then
    ub "[expr.add]/4, /6, [intro.object]/10" "pointer arithmetic on a pointer to the start of the storage an allocation function returned, of a type no object there can be similar to, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used"
  if let some w := reviseCase al here then
    stop (.notYet s!"pointer arithmetic on a pointer to the start of storage an allocation function returned, of another type than the objects implicit object creation created there, {w}")
  stop (.notYet "pointer arithmetic on a pointer to the start of storage an allocation function returned, of another type than the objects implicit object creation created there, is not in the reference yet")

/-- S68: the pointer `p` of type "pointer to `ety`" for arithmetic adding `k` ≠ 0 where it points to the start of storage an
allocation function call returned: holding no object, implicit object creation's choice for `ety` (`implicitChoose`) and the
first element of the array chosen; holding an array implicit object creation created, its first element if of type `ety`, or
an object of that type pointer-interconvertible with it ([expr.static.cast]/12), else a stop; holding the scalar object of
type `ety` a placement new-expression created first, the array it may be the first element of (`implicitAround`). Every other
pointer unchanged (S67's stop for arithmetic from an object of class type a placement new-expression created there). -/
def startForArith (p : Ptr) (ety : Ty) (k : Int) : M Ptr := do
  match p with
  | .whole a [] false =>
    if k == 0 then return p
    let al ← getAlloc a
    if al.call.isNone || !al.live then return p
    -- S70: the region of a non-allocating call: the empty set's pointer argument, or the array chosen there (`viewChoose`)
    if al.viewOf.isSome then
      if let some q ← viewChoose a ety true then return q
    let al ← getAlloc a
    let L := (← get).layouts
    let T := unqual ety
    if al.noObj then
      implicitChoose a ety true
      return .elem a [] 0 (arrayLen (← getAlloc a).ty)
    match L.typeAt al.ty [] with
    | .array _ e m =>
      if !al.implicit then return p
      -- S71: the array's elements are used by arithmetic from now on (`markArith`)
      if unqual e == T then
        markArith a
        return .elem a [] 0 m
      -- S73: among the objects at the start (`startObjs`; before S73 those pointer-interconvertible with the first element)
      match ((startObjs L al.ty).filter (· != [])).find? (fun q => unqual (L.typeAt al.ty q) == T) with
      | some q =>
        markArith a
        return ptrTo L al.ty a q
      | none =>
        -- S71: the choice revised to the maximal array of the pointer's type (`implicitRevise`)
        if ← implicitRevise a ety true then return .elem a [] 0 (arrayLen (← getAlloc a).ty)
        arithNone al (unqual e) T
    | .classT _ =>
      -- S71: an object of class type a placement new-expression created first there, the array it may be the first element of
      if unqual al.ty == T then
        if let some (b, m) ← classAround a then return .elem b [] 0 m
        return p
      -- S73: an object of the pointer's type at the start of that object (its first member, `startObjs`), the object the pointer
      -- points to under every choice: no array of that type there can contain it, the object a placement new-expression created
      -- containing it ([intro.object]/10)
      match ((startObjs L al.ty).filter (· != [])).find? (fun q => unqual (L.typeAt al.ty q) == T) with
      | some q => return ptrTo L al.ty a q
      | none => arithNone al (unqual al.ty) T
    | U =>
      -- S73: not after a reuse (`Alloc.reuses`): the object a placement new-expression created anew there is no element of an
      -- array implicit object creation created, whose lifetime the first object's creation ended ([basic.life]/2, [intro.object]/2;
      -- since S68 made one)
      if unqual U == T && !al.const && !al.constNew && al.states.isEmpty && al.ended.isEmpty && al.vacant.isEmpty &&
          al.reuses.isNone then
        implicitAround a
        return .elem a [] 0 (arrayLen (← getAlloc a).ty)
      else if unqual U == T then return p
      else arithNone al (unqual U) T
  | _ => pure p

/-- S70: [expr.add]/6: "For addition or subtraction, if the expressions P or Q have type "pointer to cv T", where T and the
array element type are not similar, the behavior is undefined": the array element type of the array `p` points into or past,
or the type of the object it points to or past that is not an array element ([basic.compound]/3: such an object is considered
the element of an array of one element), against the pointer's type `ety`; with `ety` `char` or `unsigned char` a stop (the
object representation's bytes, which [expr.add]/6 makes undefined by its letter, the machine not modelling them: build order
step 4); the null pointer value nothing. Before S70 not checked (with S70's counterpart reads, the draft's example would have
run). -/
def addSimilar (p : Ptr) (ety : Ty) : M Unit := do
  let L := (← get).layouts
  let et? : Option Ty ← match p with
    | .null => pure none
    | .elem a path _ _ => do
      match L.typeAt (← getAlloc a).ty path with
      | .array _ e _ => pure (some e)
      | e => pure (some e)
    | .whole a path _ => do
      let al ← getAlloc a
      -- the start of storage an allocation function call returned, which each use reads by its type (S68's `resolveAt`,
      -- `startForArith`)
      if path == [] && al.call.isSome then pure none else pure (some (L.typeAt al.ty path))
  match et? with
  | none => pure ()
  | some et =>
    if !Overload.similar (unqual ety) (unqual et) then
      if accessChar (unqual ety) then
        stop (.notYet "pointer arithmetic on a pointer to char or unsigned char into or past an object of another type, which steps through its object representation ([expr.add]/6, [basic.lval]/11), is not in the reference yet")
      ub "[expr.add]/6" "pointer arithmetic on a pointer to a type not similar to the type of the array element, or the object, it points to or past"

/-- Pointer arithmetic, [expr.add]/4, on a pointer of type "pointer to `ety`" (S68: for implicit object creation's choice,
`startForArith`; S70: [expr.add]/6, `addSimilar`). -/
def ptrAdd (p : Ptr) (k : Int) (ety : Ty) : M Ptr := do
  let p ← startForArith (← canonStart p) ety k
  addSimilar p ety
  match p with
  | .null => if k == 0 then pure .null else ub "[expr.add]/4" "arithmetic on a null pointer"
  | .elem a path i n =>
    let j := Int.ofNat i + k
    if 0 ≤ j && j ≤ Int.ofNat n then do
      -- S73: the elements of an implicitly created array the arithmetic needed (`Alloc.need`)
      if path == [] then markNeed a j.toNat
      aroundPtr (.elem a path j.toNat n)
    else ub "[expr.add]/4" "pointer arithmetic outside the array"
  | .whole a path past =>
    let j := (if past then 1 else 0) + k
    if j == 0 then pure (.whole a path false)
    else do
      -- S67: the object at the start of an allocation function's storage, perhaps an element of an implicitly created array
      if ← inCallStorage a path then
        stop (.notYet "pointer arithmetic from the object a placement new-expression created at the start of storage an allocation function returned, which implicit object creation may have made an element of an array object ([intro.object]/2, /13, /16), is not in the reference yet")
      if j == 1 then pure (.whole a path true)
      else ub "[expr.add]/4" "pointer arithmetic outside the object"

/-- S68: a pointer to the start of storage an allocation function call returned, for subtraction and comparison: where an
array implicit object creation created is there, as the pointer to its first element (the same address, [basic.compound]/3);
where the storage was reused for an object of another type, as the start of what is there (`canonStart`). -/
def normStart (p : Ptr) : M Ptr := do
  let p ← canonStart p
  -- S71: into an object that is an array's first element (`aroundNorm`)
  let p ← aroundNorm p
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    match al.implicit, al.ty with
    | true, .array _ _ m => pure (.elem a [] 0 m)
    | _, _ => pure p
  | _ => pure p

/-- S74: the array-to-pointer conversion ([conv.array]/1) of a glvalue of the array type `T` (cv-unqualified) designating the start of
the region of a call of a non-allocating form (`Alloc.viewOf` of allocation `a`; MODEL.md 9.1's S74 [D], 9.4's S74 [I]; before S74 a
stop): `.inl` the conversion's result, or `.inr b` the allocation whose start `decayStart` reads as S73 does. The empty set
([new.delete.placement]/2: "Returns: ptr"): the glvalue designates the object the pointer argument points to or an object of a type
similar to `T` pointer-interconvertible with it ([expr.static.cast]/12, the conversion from `void*` that formed the glvalue's pointer;
`interconvertible`, as `viewTarget`), which the conversion's result points to the first element of; not an array's first element,
which is not pointer-interconvertible with the array ([basic.compound]/5); storage whose duration ended as `decayAt`'s former
treatment; the start of an allocation function call's storage, which S73 resolves (`.inr`, as `viewTarget` leaves it to S68). The
empty set's choice is then made (`Alloc.viewOf`'s flag). Already made for an earlier operation, and none such: undefined where
`kEmpty` holds of the argument's object (the earlier operations used it or one at its start; [intro.object]/10's chain, MODEL.md 9.4's
S73 [I]), else a stop. Not made: implicit object creation's choice for `T` (`viewChoose`): the maximal array of `T` in the array of
unsigned char providing storage, undefined where no object of `T` can be created there, S70's stops otherwise; `.inr a`, `a` holding
the objects, whose start `decayStart` reads by `startObjs` (S73's case (b): the first element of its first element). -/
def viewDecay (a : Nat) (T : Ty) : M (Ptr ⊕ Nat) := do
  let al ← getAlloc a
  let some (p, done) := al.viewOf | return .inr a
  let L := (← get).layouts
  let markDone : M Unit := do
    let al ← getAlloc a
    if let some (q, false) := al.viewOf then
      modify fun st => { st with allocs := st.allocs.set! a { al with viewOf := some (q, true) } }
  match allocOf p, objectPath p with
  | some b, some path =>
    let bl ← getAlloc b
    if bl.live && bl.call.isSome && path == [] then
      markDone
      return .inr b
    let sub := L.typeAt bl.ty path
    if !bl.live then
      markDone
      return .inl (.elem b path 0 (arrayLen sub))
    match (interconvertible L bl.ty path).find? (fun q => Overload.similar (unqual (L.typeAt bl.ty q)) T) with
    | some q =>
      markDone
      return .inl (.elem b q 0 (arrayLen (L.typeAt bl.ty q)))
    | none =>
      if done then
        if kEmpty L unqual normAccess sub 1 T then
          ub "[conv.array]/1, [expr.static.cast]/12, [intro.object]/10" "an array-to-pointer conversion of a glvalue at the start of the region of a call of a non-allocating form, implicit object creation having created no object there for an earlier operation, where no object of a type similar to its type is or can be: the object the pointer argument points to is neither nested within such an object nor contains it"
        stop (.notYet "an array-to-pointer conversion of a glvalue designating the start of the region of a call of a non-allocating form, of an array type no object the pointer argument points to or is pointer-interconvertible with has, after implicit object creation chose to create no object there for an earlier operation, is not in the reference yet")
      match ← viewChoose a T false with
      | some q =>
        match allocOf q, objectPath q with
        | some c, some qp => return .inl (.elem c qp 0 (arrayLen (L.typeAt (← getAlloc c).ty qp)))
        | _, _ => stop (.internal "the empty set's pointer for an array-to-pointer conversion")
      | none => return .inr a
  | _, _ => stop (.internal "the pointer argument of a non-allocating call's region")

/-- S73: `decayStart`'s case (a): implicit object creation's choice for the array type `T` of `sz` bytes in the storage `a` of an
allocation function call for `size` bytes holding no object, the maximal array of `T` (`implicitChoose`); the result the pointer to
the first element of its first element, a pointer other than the start (`markArith`). Undefined where no object of `T` fits. -/
def decayChoose (a : Nat) (T : Ty) (sz size : Nat) : M Ptr :=
  if sz > size then
    ub "[conv.array]/1, [intro.object]/13" s!"an array-to-pointer conversion of a glvalue of an array type of {sz} bytes designating the start of the storage an allocation function returned for {size} bytes: implicit object creation creates no object of that type there, so the result of the glvalue is no object of a type similar to its type"
  else do
    implicitChoose a T false
    markArith a
    pure (.elem a [0] 0 (arrayLen T))

/-- S73: [conv.array]/1, "If the result of E (possibly converted) is an object whose type is similar to the type of E, the result
is a pointer to the first element of the array; otherwise, the behavior is undefined", for a glvalue of the array type `ty`
designating the start of the storage of an allocation function call (MODEL.md 9.1's S73 [D], 9.4's S73 [I]; S68 to S72 stopped):
(a) holding no object (`Alloc.noObj`), implicit object creation's choice for `ty` (`implicitChoose`): the maximal array of `ty`,
an array of arrays, the pointer to the first element of its first element; undefined where no object of `ty` fits; (b) holding
objects, implicit object creation's or a placement new-expression's, the object of a type similar to `ty` at the start
(`startObjs`); none there, the choice revised (`implicitRevise`) or, for the scalar a placement new-expression created first whose
maximal array is of `ty`, that array (`implicitAround`); otherwise undefined where no set of implicitly created objects gives one
with the earlier operations defined (`kEmpty`), else a stop; (c) reused by a placement new-expression of another type
(`Alloc.reusedBy`), the same for the object there now (`curAlloc`, `a`; `a0` the call's own allocation), whose lifetime the earlier
objects' ended. -/
def decayStartAt (a0 a : Nat) (T : Ty) : M Ptr := do
  let al ← getAlloc a
  let L := (← get).layouts
  let t := (← get).target
  let n := arrayLen T
  let size := ((← getAlloc a0).call.map (·.1)).getD 0
  let sz := (L.sizeAlign t T).1
  if al.noObj then return ← decayChoose a T sz size
  match (startObjs L al.ty).find? (fun q => Overload.similar (unqual (L.typeAt al.ty q)) T) with
  | some q =>
    markArith a
    return .elem a q 0 (arrayLen (L.typeAt al.ty q))
  | none =>
    if al.implicit then
      -- S71's revision, to the maximal array of `ty`, the object used at the start the first element of its first element
      if ← implicitRevise a T false then
        markArith a
        return .elem a [0] 0 n
    let et := match T with
      | .array _ e _ => e
      | e => e
    -- S68's `implicitAround` for the scalar a placement new-expression created first, where the maximal array of its type is `ty`
    if !al.implicit && al.reuses.isNone && unqual al.ty == unqual et && !al.const && !al.constNew && al.states.isEmpty &&
        al.ended.isEmpty && al.vacant.isEmpty && (match unqual al.ty with | .classT _ | .array .. => false | _ => true) &&
        (L.sizeAlign t et).1 > 0 && size / (L.sizeAlign t et).1 == n then
      implicitAround a
      return .elem a [] 0 n
    -- S71's `classAround` for the object of class type a placement new-expression created first, where the maximal array of its
    -- class is `ty`: the pointer to its first element, that object (`aroundPtr`)
    if !al.implicit && (match unqual al.ty with | .classT _ => true | _ => false) && unqual al.ty == unqual et then
      if let some (_, m) ← classAround a then
        if m == n then return .whole a [] false
    let first : List Nat := match L.typeAt al.ty [] with
      | .array .. => [0]
      | _ => []
    let (H, need, nH) := startUse al (L.typeAt al.ty first)
    if kEmpty L unqual nH H need T then
      ub "[conv.array]/1, [intro.object]/10, /13, [expr.add]/4" "an array-to-pointer conversion of a glvalue at the start of the storage an allocation function returned, where no object of a type similar to its type can be, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used"
    if let some w := reviseCase al (L.typeAt al.ty first) then
      stop (.notYet s!"an array-to-pointer conversion of a glvalue designating the start of storage an allocation function returned, of another array type than the objects implicit object creation created there, {w}")
    stop (.notYet "an array-to-pointer conversion of a glvalue designating the start of storage an allocation function returned, of another array type than the objects created there, of which implicit object creation may have created one containing them ([intro.object]/2, /13), is not in the reference yet")

/-- S73's `decayStart` (its cases in `decayStartAt`), S74: the region of a call of a non-allocating form (`Alloc.viewOf`) by `viewDecay`
first (before S74 a stop); every other allocation as before (`Formal/ReuseBases.lean`'s `decayStart_noView`). -/
def decayStart (a0 : Nat) (ty : Ty) : M Ptr := do
  let T := unqual ty
  let a ← curAlloc a0
  if (← getAlloc a).viewOf.isSome then
    match ← viewDecay a T with
    | .inl r => pure r
    | .inr b => decayStartAt b (← curAlloc b) T
  else decayStartAt a0 a T

/-- S73: the array-to-pointer conversion ([conv.array]/1) of a glvalue of the array type `ty` designating `loc`: at the start of
the storage of an allocation function call within its duration, `decayStart`; otherwise the pointer to the first element of the
array object there, undefined where the object there is not of a type similar to `ty` (before S73 not checked: a glvalue of type
`int[2]` designating an `int`, from `static_cast<A*>(static_cast<void*>(&x))`, gave a pointer into an array of one element, a bug
since the first commit). Storage whose duration ended keeps the former treatment (no check; an indirection through such a
pointer is undefined, [basic.compound]/6). -/
def decayAt (loc : Loc) (ty : Ty) : M Ptr := do
  let a ← getAlloc loc.alloc
  if loc.path == [] && a.call.isSome && a.live then
    decayStart loc.alloc ty
  else
    let here := (← get).layouts.typeAt a.ty loc.path
    if a.live && !Overload.similar (unqual here) (unqual ty) then
      ub "[conv.array]/1" "an array-to-pointer conversion of a glvalue whose result is not an object of a type similar to its type"
    pure (.elem loc.alloc loc.path 0 (arrayLen here))

/-- Pointer subtraction, [expr.add]/5. -/
def ptrDiff (p q : Ptr) : M Int := do
  let p ← normStart p
  let q ← normStart q
  match p, q with
  | .null, .null => pure 0
  | .elem a pa i _, .elem b pb j _ =>
    if a == b && pa == pb then pure (Int.ofNat i - Int.ofNat j)
    else ub "[expr.add]/5" "subtraction of pointers into different arrays"
  | .whole a pa x, .whole b pb y =>
    if a == b && pa == pb then pure ((if x then 1 else 0) - (if y then 1 else 0))
    else ub "[expr.add]/5" "subtraction of pointers to different objects"
  | _, _ => ub "[expr.add]/5" "subtraction of pointers to different objects"

def cmpInt (op : CmpOp) (a b : Int) : Bool := IntArith.cmp op a b

/-- The first difference of two paths: whether the first is the smaller there. -/
def firstLess : List Nat → List Nat → Option Bool
  | a :: as, b :: bs => if a == b then firstLess as bs else some (a < b)
  | _, _ => none

/-- [expr.rel]/4: for unequal pointers into one allocation, whether `p` is required to
compare less than `q`: elements of one array (a past-the-end pointer being element `n`)
by subscript, and different members of one object, or subobjects of them, by declaration
order. `none` where neither is required to compare greater. -/
def ptrOrder (L : Layouts) (root : Ty) (p q : Ptr) : Option Bool :=
  let rec common : List Nat → List Nat → List Nat
    | a :: as, b :: bs => if a == b then a :: common as bs else []
    | _, _ => []
  let general : Option Bool := match objectPath p, objectPath q with
    | some a, some b =>
      -- not where the members are of a union, nor between a base class subobject, which is not
      -- a member, and a member (a virtual base class subobject neither, after the members)
      let pos := (common a b).length
      match L.typeAt root (common a b) with
      | .classT id =>
        match L.cls? id with
        | some c =>
          let notMember (k : Nat) : Bool := k < c.bases || k ≥ c.members.length
          if c.isUnion || notMember (a.getD pos c.bases) || notMember (b.getD pos c.bases) then none else firstLess a b
        | none => firstLess a b
      | _ => firstLess a b
    | _, _ => none
  match p, q with
  | .elem _ pa i _, .elem _ pb j _ => if pa == pb then some (i < j) else general
  | .whole _ pa x, .whole _ pb y => if pa == pb then some (!x && y) else general
  | _, _ => general

/-- The index of the element a pointer into a string literal object points to or past (`Ptr.elem` of the array, or the
object itself for `whole`). -/
def ptrIndex : Ptr → Nat
  | .elem _ _ i _ => i
  | .whole _ _ past => if past then 1 else 0
  | .null => 0

/-- [expr.const.core]/2: "an equality operator comparing pointers to potentially non-unique objects, if the pointer values
of the two operands are associated with different evaluations ([basic.compound]/4) and ... they can both point to the same
offset within the same potentially non-unique object" (S53), for pointers to or past the elements `i` and `j` of two string
literal objects of the constant mode (`ConstStr`), each an evaluation of its own: the evaluation is not a core constant
expression where `couldOverlap` holds; otherwise the comparison is that of two objects. Two allocations are two
evaluations: one evaluation is one allocation (S54, `constStr`), also for a value from outside the evaluation, whose
evaluation `CRoot.str` records (`Env.identify`; S53's [I] that it was not recorded is lifted). One from outside without
an identity, which `Consts` never holds, is not in the reference yet where it matters. -/
def nonUnique (x y : ConstStr) (i j : Nat) : M Unit := do
  -- [intro.object]/9: two potentially non-unique objects may have the same address whatever their types
  if x.basic != y.basic then
    notConst (.notYet "an equality comparison of pointers into string literal objects of different element types, which may have the same address ([intro.object]/9)")
  if couldOverlap x.units y.units i j then
    if (x.outside && x.ev.isNone) || (y.outside && y.ev.isNone) then
      notConst (.notYet "an equality comparison of pointers into string literal objects whose values come from outside the evaluation, which constant evaluation does not know to be associated with one evaluation of a string-literal ([basic.compound]/4)")
    else notConst .nonUnique

/-- Pointer comparison, [expr.eq]/4 and [expr.rel]/4, /5. -/
def ptrCmp (t : Target) (op : CmpOp) (p q : Ptr) : M Bool := do
  -- S68: the start of storage whose objects implicit object creation created, or reused for an object of another type
  let p ← normStart p
  let q ← normStart q
  -- S56: in the constant mode, the addresses of `type_info` objects compare as constant evaluation compares them (S41's
  -- [I], `cmpPtr`): whether two `typeid` expressions of one type designate one object is the implementation's choice
  -- (component 12's policy), not the draft's
  let ti := (← get).ctinfos.map (·.2)
  if (allocOf p).any ti.contains || (allocOf q).any ti.contains then
    notConst (.notYet "a comparison of the addresses of type_info objects (one object per type is the implementation's policy, component 12)")
  -- S56: the address of the unspecified object a reference not usable is treated as binding to (S41's reading)
  let us := (← get).cunspec.map (·.2)
  if (allocOf p).any us.contains || (allocOf q).any us.contains then notConst .unknownRef
  let pastEnd : Ptr → Bool
    | .elem _ _ i n => i == n
    | .whole _ _ past => past
    | .null => false
  let L := (← get).layouts
  let same : M Bool :=
    if p == q then pure true
    else match allocOf p, allocOf q with
      | some a, some b =>
        if a == b then do
          -- [expr.eq]/4: pointers that represent the same address compare equal
          let root := (← getAlloc a).ty
          pure (ptrOffset t L root p == ptrOffset t L root q)
        else do
          -- S68: one region of storage an allocation function call returned, reused for an object of another type
          -- (`Alloc.reuses`): the same address if the same offset
          -- S69: or a region of the storage of a storage root (`Alloc.region`): the offsets in the root's storage
          if (← storageRoot a) == (← storageRoot b) then
            return (← regionBase a).2 + ptrOffset t L (← getAlloc a).ty p == (← regionBase b).2 + ptrOffset t L (← getAlloc b).ty q
          -- [expr.const.core]/2 in the constant mode (S53): two string literal objects of the evaluation
          let cs := (← get).cstrs
          match cs.find? (·.alloc == a), cs.find? (·.alloc == b) with
          | some x, some y => if op == .eq || op == .ne then nonUnique x y (ptrIndex p) (ptrIndex q)
          | _, _ => pure ()
          -- [expr.eq]/4.1: one pointer represents the address of a complete object, the other the address past the
          -- end of another complete object (an object that is not an array element counts as an array of one): the
          -- result is unspecified (S53: before, any past-the-end pointer against a pointer into another object, which
          -- [expr.eq]/4.3 makes unequal unless it represents the address of that complete object)
          let ra := (← getAlloc a).ty
          let rb := (← getAlloc b).ty
          let x := ptrOffset t L ra p
          let y := ptrOffset t L rb q
          if (x == 0 && pastEnd q && y == (L.sizeAlign t rb).1) || (y == 0 && pastEnd p && x == (L.sizeAlign t ra).1) then
            stop (.unspecified "comparison of a pointer past the end of a complete object with the address of another complete object [expr.eq]/4")
          else pure false
      | _, _ => pure false
  let s ← same
  if op == .eq || op == .ne then pure (if op == .eq then s else !s)
  -- [expr.rel]/5: pointers that compare equal
  else if s then pure (op == .le || op == .ge)
  else
    match allocOf p, allocOf q with
    | some a, some b =>
      if a != b then stop (.unspecified "relational comparison of pointers to different objects [expr.rel]/4")
      else match ptrOrder L (← getAlloc a).ty p q with
        | some lt => pure (if lt then op == .lt || op == .le else op == .gt || op == .ge)
        | none => stop (.unspecified "relational comparison of pointers not ordered by [expr.rel]/4")
    | _, _ => stop (.unspecified "relational comparison of unrelated pointers [expr.rel]/4")

/-- Lift the shared integer arithmetic: an undefined operation stops the machine. -/
def liftArith (r : Except Undefined Int) : M Int :=
  match r with
  | .ok v => pure v
  | .error u => ub u.rule u.what

/-- S72: a use of an indeterminate or erroneous value of an unsigned ordinary character type that [basic.indet]/2 does not
allow: undefined for an indeterminate one, erroneous behavior for an erroneous one (which [intro.abstract]/6 lets the machine
stop at). Semantic analysis marks only the uses /2 allows (`TExpr.ucharValue`), so this is reached through a marked call's
value used elsewhere, or a value a mark lets through and an unmarked use then meets. -/
def unsetStop {α : Type} (indet : Bool) : M α :=
  if indet then
    ub "[basic.indet]/2" "use of an indeterminate value of unsigned char type other than to initialize or assign an object of that type, as the second or third operand of a conditional, the right operand of a comma, the operand of a cast to that type or a discarded-value expression"
  else stop (.erroneous "use of an erroneous value of unsigned char type [basic.indet]/2")

/-- S72: the value of a call no `TExpr.ucharValue` marks: an indeterminate or erroneous one is a use /2 does not allow. -/
def noUnset (v : Val) : M Val :=
  match v with
  | .unset b => unsetStop b
  | v => pure v

def asInt (v : Val) : M Int :=
  match v with
  | .int i => pure i
  | .unset b => unsetStop b
  | _ => stop (.internal "integer expected")

def asMemPtr (v : Val) : M (Option MemPtrV) :=
  match v with
  | .memPtr p => pure p
  | _ => stop (.internal "pointer to member expected")

def asPtr (v : Val) : M Ptr :=
  match v with
  | .ptr p => pure p
  | _ => stop (.internal "pointer expected")

inductive Flow where
  | normal | brk | cont
  | ret : Val → Flow

/-- An invocation of a function: the objects of its parameters and of the variables with automatic
storage duration of the blocks it is executing, and of the temporaries bound to references there,
newest first. Each execution of a declaration, in each call, gives its variable a new allocation
([basic.stc.auto]/1, [stmt.dcl]/2), found by the variable's ID, which names the latest. -/
structure Frame where
  locals : List (Obj × Nat) := []

/-- Whether a typed expression is an lvalue. -/
def isLvalue : TExpr → Bool
  | .var .. | .deref .. | .refGlv .. | .assign .. | .compound .. | .strLit .. | .temp .. | .constObj .. | .extend .. | .member .. | .memAccess .. | .activate ..
  | .base .. | .caught | .typeInfo _ => true
  | .cond l .. => l
  | .comma _ b => isLvalue b
  | _ => false

structure Ctx where
  target : Target
  prog : Program
  frame : Frame
  old : Val := .void
  rhs : Val := .void
  /-- The value of `this` in a member function ([expr.prim.this]/1). -/
  this : Val := .void
  /-- In a function returning a class: the object its return statement initializes, the
  result object of the call ([dcl.init.general]/16, [stmt.return]/2). -/
  result : Option Loc := none
  /-- The depth of calls: 0 at the program's start, one more in each function called. -/
  depth : Nat := 0
  /-- In the initialization of a handler's variable: the exception object and how the handler matched
  it (`TExpr.caught`, `TExpr.caughtValue`; [except.handle]/15). -/
  caught : Option (Nat × Catch.Conv) := none
  /-- In the lists of an initialization by an inherited constructor (`TExpr.inherit`): that constructor's
  definition and its parameters, already initialized ([class.inhctor.init]/1). -/
  inherited : Option (TFun × List Nat) := none
  /-- S59: during termination, [expr.const.defns]/3's hypothetical destruction of an object with static storage duration (its
  `Obj` and allocation) on the state when its initialization completes (`constEvalDestroyCells` on the query of the end of
  translation, set by `run`), for a block variable first initialized during the destruction of the objects with static
  storage duration and the temporaries it extends. -/
  termEval : Option (State → Obj → Nat → Except NotConstant Unit) := none

/-- Whether objects of the type have a destructor to run: a class whose destructor is not
trivial, or an array of them ([class.dtor]/8). -/
def needsDtor (p : Program) : Ty → Bool
  | .classT id => (p.dtors.find? (·.cls == id)).isSome
  | .array _ et _ => needsDtor p et
  | _ => false

/-- S67: the array allocation overhead of the storage an array new-expression obtained for elements of type `et` (an array type
for a multidimensional array) from `operator new[]` ([expr.new]/16, /17: unspecified; DESIGN.md component 1's policy, the
Itanium C++ ABI's array cookie, 2.7, as Clang and GCC: none unless the element type, through nested arrays, has a non-trivial
destructor, then `max(sizeof(std::size_t), alignof(T))` bytes before the elements). Observable only through a call of a
deallocation function by its operator-function-id, whose pointer argument is then not the address of the block
([new.delete.array]/9), and its size argument ([new.delete.array]/10). -/
def arrayCookie (prog : Program) (L : Layouts) (t : Target) (et : Ty) : Nat :=
  if needsDtor prog et then max 8 (L.sizeAlign t et).2 else 0

/-- S67: a call of a replaceable global deallocation function by its operator-function-id (`TExpr.allocCall`), performed by the
machine (DESIGN.md component 7): `operator delete` (`arr` false) or `operator delete[]`, with the pointer argument `p`, the size
argument and the alignment argument if the function has those parameters, and whether it has the `const std::nothrow_t&`
one. The null pointer value: no effect ([basic.stc.dynamic.deallocation]/4, [new.delete.single]/15). Otherwise the
preconditions ([new.delete.single]/10, /11, /17, /18, [new.delete.array]/9, /10, /15, /16; [structure.specifications]/3.4:
undefined when one does not hold), each with its rule in the message: `p` represents the address of a block of memory an
earlier call of an allocation function of its family allocated (`operator new` for `operator delete`, `operator new[]` for
`operator delete[]`, a call by its operator-function-id, `Alloc.call`, or a new-expression's, `Alloc.dynamic`, the allocation
functions it calls never omitted, DESIGN.md component 1), not invalidated by an intervening deallocation; the address is the
start of the block (an array new-expression's elements follow the policy's array allocation overhead, `arrayCookie`); without
an alignment parameter, storage an allocation function without one returned, with one, the same alignment argument; with a
size parameter, the size argument the allocation function was passed. Then the storage is deallocated
([basic.stc.dynamic.deallocation]/5: its duration ends, `kill`) and with it the lifetimes of the objects in it, no destructor
called ([basic.life]/1.4, /5). -/
def deallocCall (prog : Program) (arr : Bool) (p : Ptr) (size align : Option Nat) (nothrow : Bool) : M Unit := do
  if p == .null then return
  -- S68: the start of storage reused for an object of another type: the storage, with what is there now
  let p ← canonStart p
  let t := (← get).target
  let L := (← get).layouts
  let fam := if arr then "operator new[]" else "operator new"
  let pre := if arr then (if nothrow then "[new.delete.array]/15" else "[new.delete.array]/9")
    else (if nothrow then "[new.delete.single]/17" else "[new.delete.single]/10")
  let pre2 := if arr then (if nothrow then "[new.delete.array]/16" else "[new.delete.array]/10")
    else (if nothrow then "[new.delete.single]/18" else "[new.delete.single]/11")
  let rule (r : String) : String := s!"{r}, [structure.specifications]/3.4"
  -- S69: a pointer into a region allocation (`Alloc.region`) represents an address of its storage root's storage
  let a0 := (allocOf p).getD 0
  let al0 ← getAlloc a0
  let (a, base) ← regionBase a0
  let al ← getAlloc a
  if al.call.isNone && !al.dynamic then
    ub (rule pre) s!"a deallocation function called with a pointer value that does not represent the address of a block of memory an earlier call of {fam} allocated (it points into an object with static or automatic storage duration, a temporary, or storage a non-allocating form provided)"
  if !al.live then
    ub (rule pre) "a deallocation function called with a pointer value into storage an intervening call of a deallocation function deallocated"
  let arrStorage := match al.call with
    | some (_, b) => b
    | none => al.arrayNew
  if arrStorage != arr then
    if arr then ub (rule pre) "operator delete[] called for a block of memory operator new, not operator new[], allocated"
    else ub (rule pre) "operator delete called for a block of memory operator new[], not operator new, allocated"
  let cookie := match al.call, al.ty with
    | none, .array _ et _ => if al.arrayNew then arrayCookie prog L t et else 0
    | _, _ => 0
  if cookie != 0 then
    ub (rule pre) "a deallocation function called with the address of the first element of an array new-expression's array object, which the array allocation overhead (DESIGN.md component 1's policy, the Itanium C++ ABI's array cookie for elements with a non-trivial destructor) separates from the address of the block operator new[] allocated"
  let off := if al.noObj then 0 else base + ptrOffset t L al0.ty p
  if off != 0 then
    ub (rule pre) "a deallocation function called with a pointer value that does not represent the address of the start of the block of memory an allocation function allocated"
  match align, al.align with
  | none, some _ =>
    ub (rule pre2) "a deallocation function without an alignment parameter called for storage an allocation function with an alignment parameter returned"
  | some x, none =>
    ub (rule pre2) s!"a deallocation function with an alignment parameter (the argument {x}) called for storage an allocation function without one returned"
  | some x, some y =>
    if y != x then
      ub (rule pre2) s!"a deallocation function whose alignment argument {x} is not the alignment argument {y} passed to the allocation function that returned the storage"
  | none, none => pure ()
  match size with
  | some sz =>
    let asked := match al.call, al.ty with
      | some (n, _), _ => n
      | none, .array _ et n => if al.arrayNew then n * (L.sizeAlign t et).1 + cookie else (L.sizeAlign t al.ty).1
      | none, ty => (L.sizeAlign t ty).1
    if sz != asked then
      ub (rule pre2) s!"a deallocation function whose size argument {sz} is not the size argument {asked} passed to the allocation function that returned the storage"
  | none => pure ()
  kill [a]
  let al ← getAlloc a
  modify fun s => { s with allocs := s.allocs.set! a { al with callFreed := true } }

/-- S67: the storage of a call of a replaceable allocation function by its operator-function-id: a new allocation of `n` bytes
(`operator new[]` for `arr`), with the alignment argument `align` if the function has that parameter, live, holding no object
(`Alloc.noObj`: `ty` void, no cells), disjoint from every other ([basic.stc.dynamic.allocation]/2); its index. -/
def allocStorage (n : Nat) (arr : Bool) (align : Option Nat) : M Nat := do
  let s ← get
  set { s with allocs := s.allocs.push { ty := .basic .void, live := true, cells := #[], call := some (n, arr), noObj := true,
                                         align := align, pad := .indet } }
  pure s.allocs.size

/-- The table of the classes thrown (`Program.excClasses`), for the match ([except.handle]/3). -/
def excTables (p : Program) (k : Lookup.ClassId) : Option Catch.ExcClass := p.excClasses.find? (·.cls == k)

/-- Whether a guard ends the search for a handler of an exception object of type `e`: a try block with
a handler that matches ([except.handle]/3, /6), anything else that the search does not pass. -/
def Guard.ends (p : Program) (e : Ty) : Guard → Bool
  | .tryB _ hs => (Catch.select (excTables p) hs e).isSome
  | _ => true

/-- The situations of `std::terminate` the search for a handler ends in ([except.terminate]/1). -/
def termNoHandler : String := "no handler matches the exception ([except.handle]/8)"
def termNothrow : String :=
  "the search for a handler leaves the body of a function with a non-throwing exception specification ([except.handle]/7)"
def termInit : String :=
  "the initialization of a non-block variable with static storage duration exits via an exception ([basic.start.dynamic]/8)"
def termMechanism : String :=
  "the initialization of a handler's variable, which the exception handling mechanism invokes, exits via an exception ([except.throw]/9)"

/-- Throwing the exception object at allocation `a` ([except.throw]/2): the search for the nearest handler
that matches, among the guards, newest first, decides where control goes and how far the stack is
unwound on the way: to a try block's handler, every object since its compound-statement was entered
([except.ctor]/2); to a function with a non-throwing exception specification, `std::terminate` after the
objects of the functions it called and, as the policy recorded (`TFun.nothrow`), its own
([except.handle]/7, [except.terminate]/2); to the initialization of a handler's variable,
`std::terminate` after the functions that initialization called ([except.throw]/9: they exit via the
exception); no handler (/8), also for the initialization of a non-block variable, `std::terminate`, the
stack unwound first or not as the policy recorded (`Program.unwindUncaught`). -/
def raise {α : Type} (p : Program) (a : Nat) : M α := do
  let st ← get
  let al ← getAlloc a
  match st.guards.find? (·.ends p al.ty) with
  | some (.tryB g _) => throw (.thrown a { guard := some g, depth := 0, term := none })
  | some (.nothrow g d own) => throw (.thrown a { guard := some g, depth := if own then d else d + 1, term := some termNothrow })
  | some (.mechanism g d) => throw (.thrown a { guard := some g, depth := d + 1, term := some termMechanism })
  | some (.init g) =>
    if p.unwindUncaught then throw (.thrown a { guard := some g, depth := 0, term := some termInit })
    else stop (.terminate termInit)
  | none =>
    if p.unwindUncaught then throw (.thrown a { guard := none, depth := 0, term := some termNoHandler })
    else stop (.terminate termNoHandler)

/-- The guard `g` received what `r` gives: an exception for which it invokes `std::terminate` does so;
anything else goes on. -/
def terminateAt {α : Type} (g : Nat) (r : Except Stop α) : M α :=
  match r with
  | .ok v => pure v
  | .error (.thrown a u) =>
    if u.guard == some g then
      match u.term with
      | some m => stop (.terminate m)
      | none => stop (.internal "an exception for a handler at a guard that has none")
    else throw (.thrown a u)
  | .error e => throw e

/-- The initializations of a list up to the `TExpr.fullEnd` that ends the full-expression a `TExpr.fullStart`
before them began (at depth `d` of the full-expressions begun since), and those after it. -/
def splitFull : Nat → List (List Nat × TExpr) → List (List Nat × TExpr) × List (List Nat × TExpr)
  | _, [] => ([], [])
  | d, x :: xs =>
    match x.2, d with
    | .fullEnd, 0 => ([], xs)
    | .fullEnd, d + 1 => let (a, b) := splitFull d xs; (x :: a, b)
    | .fullStart, d => let (a, b) := splitFull (d + 1) xs; (x :: a, b)
    | _, d => let (a, b) := splitFull d xs; (x :: a, b)

/-- The items of a list of initializations, each run as one: an initialization, or a full-expression of its
own with its marks (`TExpr.fullStart` to its `TExpr.fullEnd`, [intro.execution]/5). -/
def fullItems : Nat → List (List Nat × TExpr) → List (List (List Nat × TExpr))
  | 0, l => [l]
  | _ + 1, [] => []
  | fuel + 1, x :: xs =>
    match x.2 with
    | .fullStart => let (a, b) := splitFull 0 xs; (x :: a ++ [(x.1, .fullEnd)]) :: fullItems fuel b
    | _ => [x] :: fullItems fuel xs

/-- [except.ctor]/3: the subobject at `l`, of type `ty`, of the object the innermost list of
initializations in progress initializes, is known to be initialized and its initialization complete
(`TExpr.done`); those within it are destroyed with it, by its destruction. -/
def knownDone (l : Loc) (ty : Ty) (complete : Bool) : M Unit :=
  modify fun s => match s.known with
    | f :: rest =>
      let inner (x : Loc × Ty × Bool) : Bool := x.1.alloc == l.alloc && l.path.isPrefixOf x.1.path && x.1.path != l.path
      { s with known := ((l, ty, complete) :: f.filter (!inner ·)) :: rest }
    | [] => s

/-- For each parameter of `f`, whether it is destroyed at the end of the full-expression containing the call
([expr.call]/7), as the sequencing step decided it. In the constant mode the program's snapshot is not sequenced, but
(S55) its points of destruction of parameters are the policy's (`Sequencing.withParamEnds`, which `translateWithLog` gives
the constant mode's query): a parameter the constant mode creates ends where it would at run time, so [dcl.constexpr]/4's
equivalence holds under either choice of `--param-end` (MODEL.md 9.2 [D]). A function without them (a snapshot not so
given) has every parameter end when it exits, S52's reading, which `Sequencing.paramAtEnd` gives a type that is not a
class under either choice. -/
def paramEnds (f : TFun) : M (List Bool) := do
  if f.paramsAtEnd.length == f.params.length then pure f.paramsAtEnd
  else if ← inConst then pure (f.params.map fun _ => false)
  else stop (.internal "when the parameters are destroyed, semantic analysis did not decide")

/-- Whether an object of the type is a pointer, a reference or a pointer to member. -/
def indirect : Ty → Bool
  | .ptr .. | .ref .. | .memPtr .. => true
  | _ => false

/-- In the constant mode (S52), [expr.const.core]/2 for the invocation of the function `f` that is not a member function
or is a static one: "an invocation of a non-constexpr function" and "an invocation of an undefined constexpr function"
by `Env.callWhy`, as semantic analysis says them at the point; the implementation's library not in the reference yet
(before S55 also results of class type). -/
def constInvoke (c : Ctx) (f : Lookup.FunId) : M Unit := do
  if let some cm := (← get).cmode then
    match cm.callWhy f false with
    | .constexprCall => pure ()
    | .unknown => notConst (.notYet "an invocation of a function of the implementation's library")
    | r => notConst r
    match c.prog.def? f with
    -- S53: parameters and results of pointer, reference and pointer to member type are passed and returned as the
    -- machine passes them (a reference parameter binds an outside object, an object created within the evaluation or
    -- the temporary its argument materializes, [dcl.init.ref]/5, destroyed at the end of the full-expression containing
    -- the call, [class.temporary]/6); parameters of class type are objects created within the evaluation (`alloc`); S55:
    -- a result of class type initializes its result object in place, an object created within the evaluation (a
    -- temporary, a local, a member of one) or the object `constEvalObj` evaluates the initialization of (before, a stop)
    | some _ => pure ()
    | none => notConst (.notYet "an invocation of a constexpr function without its definition in the program's snapshot")

/-- In the constant mode (S52): a throw-expression constructs an exception object, or rethrows, which no handler within
the evaluation destroys ([expr.const.core]/2: "a construction of an exception object, unless the exception object ... [is]
destroyed within the evaluation of E", "a throw-expression with no operand, unless there is a currently handled exception
whose exception object was constructed within the evaluation"); within a try block of the evaluation, not in the
reference yet (slice 4). -/
def constThrow : M Unit := do
  if ← inConst then
    if (← get).guards.any (fun g => match g with | .tryB .. => true | _ => false) then
      notConst (.notYet "a throw-expression within a try block of the evaluation (slice 4 of the constant evaluation of calls, CLAUDE.md \"Next\")")
    else notConst .exception

/-- Whether an object of the type is or has a subobject of a dynamic class, a polymorphic class or a class with a virtual
base class, whose cells hold records of the dynamic type (`ClassLayout.dynamic`). -/
def hasDynamic (L : Layouts) : Nat → Ty → Bool
  | 0, _ => true
  | fuel + 1, .array _ e _ => hasDynamic L fuel e
  | fuel + 1, .classT c => match L.cls? c with
    | some cl => cl.dynamic || cl.members.any (hasDynamic L fuel)
    | none => true
  | _ + 1, _ => false

/-- The records of the dynamic type of the object of type `ty` at `loc` after its construction completed, which the constant
mode writes for an object whose construction it did not run (S56; an outside object usable in constant expressions,
`outsideVarF`): in each most derived object of a dynamic class within it (`Layouts.dynObjs`), at each of its subobjects that
has a record of its own (`Layouts.ownersComplete`), the object's class, constructed, as the last `.setDynamic` step of its
constructor (`withDynamic`) records it. S60: within a union, in its active member only, by the union's record of it in its
first cell (`Layouts.dynObjsActive`; none for a union without an active member). -/
def dynRecords (loc : Loc) (ty : Ty) : M Unit := do
  let st ← get
  let L := st.layouts
  let act (q : List Nat) : Option Nat := match st.allocs[loc.alloc]? with
    | some a => match a.cells[L.cellIndex a.ty (loc.path ++ q)]? with
      | some (some (.int v)) => if v < 0 then none else some v.toNat
      | _ => none
    | none => none
  (L.dynObjsActive act ty).forM fun (p, cls) => do
    let o := loc.path ++ p
    (L.ownersComplete cls).forM fun q => do setDyn (← subLoc { loc with path := o } q) (some (.dyn cls .constructed q o))

/-- In the constant mode (S55), [expr.const.core]/2 for the invocation of the constructor `f` that initializes the object at
`loc`, before any step of it: "an invocation of a non-constexpr function" and "an invocation of an undefined constexpr
function" by `Env.callWhy` at the point (`call` for a user-provided constructor not declared `constexpr`,
`undefinedConstexpr` for one no definition of which has ended there; the implicitly defined and defaulted ones are
constexpr, [class.default.ctor]/4, [class.copy.ctor]/13, `unknown`, and invoked; the implementation's library a stop)
(before S55 every such invocation stopped, S53; S56: also that of a constructor of a polymorphic class or of a class with a
virtual base class, whose records of the dynamic type the constructor's steps now set, `.setDynamic`). The invocation is
counted in the depth of constexpr invocations by `call`, as a function's. -/
def constCtor (f : Lookup.FunId) (_loc : Loc) : M Unit := do
  if let some cm := (← get).cmode then
    match cm.callWhy f false with
    | .constexprCall | .unknown => pure ()
    | r => notConst r

/-- In the constant mode (S56, MODEL.md 9.2's S56 [D]): the `type_info` object of type `t` ([expr.typeid]/1), an allocation
of the implementation's `std::type_info` (`Consts.typeInfoCls`) made the first time the evaluation designates it, a const
object ([expr.typeid]/1: an lvalue of type `const std::type_info`) whose record of the dynamic type is its class's after its
construction (`dynRecords`); its other members are read only by the library's functions, which the constant mode does not
invoke (`Env.constCallWhy`). The program's objects (`Program.typeInfos`) are decided at the end of translation, so the
snapshot has none; the boundary gives a pointer to this one as `CRoot.typeInfo t` (`Eval.resultAt`), the identity constant
evaluation gives the object of the type. -/
def constTypeInfo (t : Ty) : M Loc := do
  match (← get).ctinfos.lookup t with
  | some a => pure { alloc := a, path := [] }
  | none =>
    let some cm := (← get).cmode | stop (.internal "a type_info object of the constant mode outside it")
    let some ti := cm.consts.typeInfoCls | stop (.internal "a typeid without the implementation's std::type_info")
    let L := (← get).layouts
    let a ← allocRaw (.classT ti) (noCells L (.classT ti))
    let al ← getAlloc a
    modify fun s => { s with allocs := s.allocs.set! a { al with const := true }, ctinfos := (t, a) :: s.ctinfos }
    dynRecords { alloc := a, path := [] } (.classT ti)
    pure { alloc := a, path := [] }

/-- In the constant mode (S56), [expr.const.core]/2 for the invocation of the non-static member function `f` a member call
invokes, for a virtual call the final overrider the machine found in the dynamic type ([expr.call]/2, [class.virtual]/2):
"an invocation of a non-constexpr function" and "an invocation of an undefined constexpr function" by `Env.callWhy` at the
point on that function (so S51's [I], a virtual call `constexprCall` if any of its targets is constexpr, is semantic
analysis's verdict only); an implicitly defined assignment operator (`unknown`) is constexpr ([class.copy.assign]/10) and
invoked; the implementation's library a stop. Counted in the depth of constexpr invocations by `call`. `this` in its body is
[expr.const.core]/2's exception "in a constexpr function that is being evaluated as part of E". -/
def constMember (f : Lookup.FunId) : M Unit := do
  if let some cm := (← get).cmode then
    match cm.callWhy f false with
    | .constexprCall | .unknown => pure ()
    | r => notConst r

/-- In the constant mode (S55), [expr.const.core]/2 for the invocation of the user-provided destructor `f` a plan of
destruction runs ([class.dtor]/13): by `Env.callWhy` at the point, as for a constructor (`constCtor`); a defaulted one
invokes no function of its own ([class.dtor]/9: constexpr), its subobjects' destructors checked as each runs. (Before S55
the destruction of an object whose destructor is not trivial stopped, `ConstMode.nontrivialDtor`.) -/
def constDtor (f : Lookup.FunId) : M Unit := do
  if let some cm := (← get).cmode then
    match cm.callWhy f false with
    | .constexprCall | .unknown => pure ()
    | r => notConst r

/-- The cells of an object of type `ty` with member `k` of the union at `pre` its active member, as `setActive` makes
it, the member's scalars zero, as constant evaluation reads those no write reaches (`constCell`, S53). -/
def activeCells (L : Layouts) (ty : Ty) (cells : Array (Option Val)) (pre : List Nat) (k : Nat) : Array (Option Val) :=
  let ti := L.cellIndex ty pre
  match cells[ti]? with
  | some (some (.int v)) => if v == Int.ofNat k then cells else switch ti
  | _ => switch ti
where
  switch (ti : Nat) : Array (Option Val) :=
    let n := L.cellCount (L.typeAt ty pre)
    let cs := (List.range n).foldl (fun cs j => if j == 0 then cs.set! ti (some (.int (Int.ofNat k))) else cs.set! (ti + j) none) cells
    let mi := L.cellIndex ty (pre ++ [k])
    (zeroListS L 1000 false (L.typeAt ty (pre ++ [k]))).zipIdx.foldl (fun cs (x, j) => cs.set! (mi + j) x) cs

/-- The cells of an object of type `ty` with the union at `pre` without an active member, as `endActive` makes it (S57). -/
def inactiveCells (L : Layouts) (ty : Ty) (cells : Array (Option Val)) (pre : List Nat) : Array (Option Val) :=
  let ti := L.cellIndex ty pre
  (List.range (L.cellCount (L.typeAt ty pre))).foldl (fun cs j => cs.set! (ti + j) none) cells

/-- The cells of an outside object of type `ty` with the values of its scalars by their paths, the oldest write first
(S53): each write after the unions on its way are made to have the member it goes through active (`activeCells`), so the
active member of each union is the one of the last write below it, as `constCell` reads it. S57: a union's record of its
active member (`Elab.CVal.unionRec`, at the union's own path) makes that member active, or none (`inactiveCells`). -/
def outsideCells (L : Layouts) (ty : Ty) (vals : List (List Nat × Val)) : Array (Option Val) :=
  vals.foldl (fun cells (p, v) =>
    let cells := (unionSteps L ty [] p).foldl (fun cs (pre, k) => activeCells L ty cs pre k) cells
    if L.isUnionAt ty p then match v with
      | .int j => if j < 0 then inactiveCells L ty cells p else activeCells L ty cells p j.toNat
      | _ => cells
    else cells.set! (L.cellIndex ty p) (some v)) (zeroCells L ty)

/-- In the constant mode (S53): the allocation of a string literal object a constant value designates (`CRoot.str`) or a
folded string-literal names (`TExpr.strLit` with an identity): (S54) one per identity of an evaluation of a
string-literal (`ev`), so `p` and `q = p` are one object; or of one an evaluation of a string-literal within the
evaluation creates (`ev` none), a new one for each evaluation ([lex.string]/9: whether two evaluations give one object is
unspecified, [expr.const.core]/2's bullet on potentially non-unique objects). -/
def constStr (t : Target) (b : Basic) (units : List Nat) (outside : Bool) (ev : Option Nat := none) : M Nat := do
  if ev.isSome then
    if let some x := (← get).cstrs.find? (fun x => x.ev == ev && x.basic == b && x.units == units) then return x.alloc
  let a ← allocRaw (.array true (.basic b) units.length) (units.map fun u => some (Val.int (convertInt t b (Int.ofNat u)))).toArray
  let al ← getAlloc a
  modify fun s => { s with allocs := s.allocs.set! a { al with const := true },
                           cstrs := { alloc := a, basic := b, units := units, outside := outside, ev := ev } :: s.cstrs }
  pure a

/-- The machine's pointer into allocation `a` for `CPtr.elem` at `path` (S53): to or past the element `i` of the array of
`n` elements there, or (`single`) to or past the object there, which is not an array element. -/
def Ptr.ofC (a : Nat) (path : List Nat) (i n : Nat) (single : Bool) : Ptr :=
  if single then .whole a path (i == 1) else .elem a path i n

/-- A constant value as the machine's value (S53), the inverse of the boundary's conversion (`Eval.resultVal`): an
integer, a pointer to member, the null pointer value as they are; a pointer to or past an element of an array object
or an object (`CPtr.elem`, `single`) as the machine's pointer into the allocation of its root: an object whose lifetime
did not begin within the evaluation by `obj` (`outsideVar`: one allocation per evaluation, so `&a == &a`), a string
literal object by `constStr`; the `type_info` object of a type is not in the program's snapshot (`Program.typeInfos` is
decided at the end), not in the reference yet. -/
def valOfC (t : Target) (obj : Obj → Bool → M Nat) : CVal → M Val
  | .int x => pure (.int x)
  | .memPtr m => pure (.memPtr m)
  | .ptr .null => pure (.ptr .null)
  -- S92: a pointer to a function
  | .ptr (.fn f) => pure (.fn f)
  | .ptr (.elem loc i n single) => do
    let a ← match loc.root with
      | .obj o g => obj o g
      | .str b us k => constStr t b us true k
      -- S56: the constant mode's `type_info` object of the type (before, a stop: the snapshot has no `Program.typeInfos`)
      | .typeInfo t => do pure (← constTypeInfo t).alloc
      | .temp .. => stop (.internal "a constant value pointing into a temporary created within another evaluation")
    pure (.ptr (Ptr.ofC a loc.path i n single))

/-- In the constant mode (S52, [expr.const.core]/9): the object of a variable, or of a temporary a reference extends,
whose lifetime did not begin within the evaluation, "a specific instance of that object ... whose lifetime and that of all
subobjects ... includes the entire constant evaluation": an allocation made the first time the evaluation names it (with
static storage duration if `g` says so, for the boundary), with the values `Consts.vals` has if it is usable in constant
expressions (the scalars no write reaches zero), none otherwise, its reads and modifications then not constant
(`checkConstRead`, `writeAt`). S53: of class type too, its values by the paths of its scalars (`outsideCells`: members, base
class subobjects, array elements, a union's active member, as `constCell` reads them), and with values of pointer and
pointer to member type (`valOfC`; the objects they point into made outside objects in turn, each registered before its
values are converted, so a value pointing into its own object finds it); an object of a dynamic class, whose records of
the dynamic type the snapshot does not give, is not in the reference yet (slice 3). -/
def outsideVarF (fuel : Nat) (id : Obj) (g : Bool) (named : Bool := false) : M Loc := do
  let s ← get
  let some cm := s.cmode | stop (.internal "an object outside the constant evaluation")
  -- S55: the object whose initialization is evaluated, named in its own initializer
  if let some (o, _, a) := s.cresult then
    if o == id then return { alloc := a, path := [] }
  match s.outside.find? (·.obj == id), fuel with
  | some x, _ => do
    -- S56: named by an id-expression of the evaluation now, if not before
    if named && !x.named then
      modify fun s => { s with outside := s.outside.map fun y => if y.obj == id then { y with named := true } else y }
    pure { alloc := x.alloc, path := [] }
  | none, 0 => notConst (.notYet "a chain of pointer values of objects whose lifetime did not begin within the evaluation too long for the constant mode")
  | none, fuel + 1 =>
    let usable := match id with
      | .var v => !cm.notUsable v
      | o => (cm.consts.vals.lookup o).isSome && !cm.consts.unusable.contains o
    let L := s.layouts
    let ty ← match ((cm.consts.vals.lookup id).map (·.1)).orElse fun _ => cm.consts.types.lookup id with
      | some t => pure t
      | none => notConst (.notYet "an object whose lifetime did not begin within the evaluation, of a type the subset's constant evaluation does not know")
    -- S56: an object of a polymorphic class or of a class with a virtual base class usable in constant expressions, whose
    -- dynamic type constant evaluation knows (`Consts.dynKnown`), gets the records of its completed construction
    -- (`dynRecords`) after its cells; one not usable has none, its dynamic type constexpr-unknown (/9), which the virtual
    -- calls, dynamic_casts and typeids on it meet (`dynUnknownAt`); S60: within a union, its active member's (before S60
    -- such an object stopped here)
    let a ← allocRaw ty (noCells L ty)
    modify fun s => { s with outside := { obj := id, alloc := a, usable := usable, static := g, named := named } :: s.outside }
    if usable then
      match cm.consts.vals.lookup id with
      | some (_, vals) =>
        let vs ← vals.reverse.mapM fun (p, v) => do pure (p, ← valOfC s.target (fun o g => do pure (← outsideVarF fuel o g).alloc) v)
        let al ← getAlloc a
        modify fun s => { s with allocs := s.allocs.set! a { al with cells := outsideCells L ty vs } }
        dynRecords { alloc := a, path := [] } ty
      | none => notConst (.notYet "the value of a variable usable in constant expressions that the subset's constant evaluation does not represent")
    pure { alloc := a, path := [] }

/-- [basic.start.term]/3: whether the allocation `a` at termination is of an object with static storage duration that has
constant destruction, destroyed after every other one: a variable or (S57) a temporary a reference extends that
`Program.constDestruction` names (S55; before S57 the temporaries were destroyed just after their reference). -/
def destroyedLast (prog : Program) (st : State) (a : Nat) : Bool :=
  (st.globals.find? (·.2 == a)).any (fun (id, _) => prog.constDestruction.contains id) ||
    (st.staticTemps.find? (·.2 == a)).any fun (o, _) => prog.constDestruction.contains o

/-- S58: the object of the run-time allocation `a` with static storage duration: a variable's or a temporary's a reference
extends. -/
def termObj (st : State) (a : Nat) : Option Obj :=
  match st.globals.find? (·.2 == a) with
  | some (o, _) => some o
  | none => (st.staticTemps.find? (·.2 == a)).map (·.1)

/-- S58: whether destroying an object of the type invokes a function that is not constexpr ([class.dtor]/9, /13:
`Consts.userDtors`), so that it has no constant destruction ([expr.const.defns]/3: `E` would invoke it, [expr.const.core]/2). -/
def destroysUser (consts : Consts) (ty : Ty) : Bool :=
  match Elab.destroyedClass ty with
  | some c => consts.userDtors.contains c
  | none => false

/-- S58: whether the run-time allocation `a` with static storage duration is a candidate for [basic.start.term]/3 beside
`Program.constDestruction` (`termCandidates`), with its object: within its lifetime, its destruction not trivial and invoking
no function that is not constexpr. -/
def termCandidate (prog : Program) (st : State) (a : Nat) : Option Obj :=
  if destroyedLast prog st a then none else
  match st.allocs[a]?, termObj st a with
  | some al, some o => if al.live && needsDtor prog al.ty && !destroysUser prog.consts al.ty then some o else none
  | _, _ => none

/-- The stop of an evaluation of [basic.start.term]/3's hypothetical destruction at termination that is not in the reference
yet (S58), naming the case. -/
def termStop {α : Type} (r : NotConstant) : M α :=
  stop (.notYet s!"the constant destruction at termination of an object with static storage duration ([basic.start.term]/3, [expr.const.defns]/3): {r.message}")

/-- S59 (MODEL.md 9.2's S59 [I]): the objects `xs` whose construction completed during termination (a block variable with
static storage duration first initialized during the destruction of the objects with static storage duration, [stmt.dcl]/3,
and the temporaries it extends), each candidate (`termCandidate`) decided to have constant destruction or not when its
initialization completes, by [expr.const.defns]/3's hypothetical destruction on a copy of its cells (`Ctx.termEval`), as
`termFound` decides those constructed before at the start of termination: found ones in `State.termFoundL`; a rule it meets
means none; a stop is not in the reference yet. -/
def termDecide (c : Ctx) (xs : List Nat) : M Unit := do
  let some f := c.termEval | return
  for x in xs do
    let st ← get
    match termCandidate c.prog st x with
    | none => pure ()
    | some o =>
      match f st o x with
      | .ok () => modify fun s => { s with termFoundL := x :: s.termFoundL }
      | .error r => if r.stops then termStop r else pure ()

/-- `outsideVarF` with fuel for the chains of pointer values through outside objects (S53). -/
def outsideVar (id : Obj) (g : Bool) (named : Bool := false) : M Loc := outsideVarF 1000 id g named


/-- S61: the end of the lifetime of the object at `l` that an explicit destructor call gives once the destructor completes
([basic.life]/2: it ended when the call started; [class.dtor]/18) and a pseudo-destructor call gives ([expr.call]/4): a member
of a union that is its active member leaves the union without an active member (`endActive`; an assignment can then make a
member active, [class.union.general]/5), and one that is not active is no object to end ([basic.life]/2); any other object
gets its entry in `Alloc.ended` (MODEL.md 9.1). -/
def endLifetime (l : Loc) : M Unit := do
  let a ← getAlloc l.alloc
  let L := (← get).layouts
  match (unionSteps L a.ty [] l.path).getLast? with
  | some (pre, k) =>
    if pre ++ [k] == l.path then
      match a.cells[L.cellIndex a.ty pre]? with
      | some (some (.int v)) => if v == Int.ofNat k then endActive l.alloc pre
      | _ => pure ()
    else markEnded a
  | none => markEnded a
where
  markEnded (a : Alloc) : M Unit :=
    if a.ended.contains l.path then pure ()
    else modify fun s => { s with allocs := s.allocs.set! l.alloc { a with ended := l.path :: a.ended } }

/-- S62: the stop, or in the constant mode the bullet, of a placement argument that `placeAt` cannot take. -/
def placeNope {α : Type} (what : String) : M α := do
  if ← inConst then notConst .placementNew
  else stop (.notYet s!"a placement new-expression whose placement argument {what} is not in the reference yet")

/-- S67: the storage `al` of an allocation function call for `n` bytes, holding no object, once the first object, of type `ty`,
is created at its start (`placeFirst`): its type and cells (indeterminate, [basic.indet]/1), holding an object; or why the
object does not fit, the size or the alignment. -/
def firstObj (L : Layouts) (t : Target) (al : Alloc) (n : Nat) (ty : Ty) : Except String Alloc :=
  let size := (L.sizeAlign t ty).1
  let align := (L.sizeAlign t ty).2
  if size > n then .error s!"points to storage an allocation function returned for {n} bytes, too small for the object created ({size} bytes)"
  else if align > al.storageAlign then
    .error s!"points to storage an allocation function returned aligned to {al.storageAlign} bytes, less than the alignment of the object created ({align})"
  else
    let cells := noCells L ty
    .ok { al with ty := ty, cells := cells, noObj := false, indet := List.range cells.size, states := [], ended := [],
                  vacant := [], const := false, constNew := false }

/-- S67: a placement new-expression's placement argument `p` pointing to the start of storage an allocation function call
returned that holds no object (`Alloc.noObj`): the new object of type `ty`, a complete object with dynamic storage duration
([expr.new]/10), is created there, the first in that storage, when it fits: its size at most the size requested
([basic.stc.dynamic.allocation]/2: a block "at least as large as the requested size"; the bytes beyond it are not the
program's), its alignment at most the storage's (`Alloc.storageAlign`, /3 and the policy's default new alignment); otherwise
a stop naming the case (an object larger than the storage, or more aligned than it guarantees). Its cells have
indeterminate values ([basic.indet]/1) until its initialization writes them. `none` where `p` points to anything else
(S62's and S66's `placeTarget`, `placeArrayTarget`). Which objects the allocation function call implicitly created in the
storage ([intro.object]/16) is not chosen: the new object reuses their storage ([basic.life]/1.5), and every operation whose
definedness depends on them stops (MODEL.md 9.4's S67 [I]). -/
def placeFirst (p : Ptr) (ty : Ty) : M (Option Loc) := do
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    match al.call with
    | some (n, _) =>
      if !al.noObj || !al.live then return none
      match firstObj (← get).layouts (← get).target al n ty with
      | .error what => placeNope what
      | .ok al' =>
        modify fun s => { s with allocs := s.allocs.set! a al' }
        pure (some { alloc := a, path := [] })
    | none => pure none
  | _ => pure none

/-- S68: a placement new-expression's placement argument `p` pointing to the start of storage an allocation function call
returned that holds an array implicit object creation created (`Alloc.implicit`), for an object of the array's element type
`ty` (ignoring cv): its first element, whose storage the new object exactly overlays, so that the new object is that element
([intro.object]/2: the array within its lifetime, the element not potentially-overlapping, of its type), transparently
replacing it ([basic.life]/9, /10: the corresponding direct subobjects). Every other argument unchanged. -/
def implicitPlaceArg (p : Ptr) (ty : Ty) : M Ptr := do
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    match al.implicit && al.live, al.ty with
    | true, .array _ e m =>
      if unqual e == unqual ty then
        -- S71: its first element the object the placement new-expression creates (`Alloc.placedFirst`, [expr.delete]/2)
        modify fun st => { st with allocs := st.allocs.set! a { al with placedFirst := true } }
        pure (.elem a [] 0 m)
      else pure p
    | _, _ => pure p
  | _ => pure p

/-- S68: a placement new-expression's placement argument `p` pointing to the start of storage an allocation function call
returned whose object there, of another type than the allocated type `ty`, a placement new-expression created and whose
lifetime ended (an explicit destructor call or a pseudo-destructor call, `Alloc.ended`; or an exception, `Alloc.vacant`): the
storage holds no object within its lifetime that the new object would be nested within, and the new object, created there as
the first object anew when it fits (`firstObj`), reuses it ([basic.life]/1.5); the old objects are not transparently
replaceable by it ([basic.life]/9: not of its type), so pointers into them keep pointing to them (/10): the new objects are an
allocation of their own (`Alloc.reuses`), the old one's lifetime over (`Alloc.reusedBy`), the start of the storage the new
one's (`canonStart`). `none` for every other argument. -/
def reuseAnew (p : Ptr) (ty : Ty) : M (Option Loc) := do
  match p with
  | .whole a [] false =>
    let al ← getAlloc a
    match al.call with
    | some (n, _) =>
      if !al.live || al.noObj || al.implicit || !al.ended.contains [] || !al.regions.isEmpty || !al.reused.isEmpty ||
          al.around.isSome then return none
      let L := (← get).layouts
      if unqual (L.typeAt al.ty []) == unqual ty then return none
      match firstObj L (← get).target al n ty with
      | .error what => placeNope what
      | .ok al' =>
        let s ← get
        let b := s.allocs.size
        set { s with allocs := (s.allocs.set! a { al with live := false, reusedBy := some b }).push
                                 { al' with reuses := some a, reusedBy := none, implicit := false } }
        pure (some { alloc := b, path := [] })
    | none => pure none
  | _ => pure none

/-- S67: the object a placement new-expression created first in storage an allocation function call returned (`placeFirst`),
its initialization having ended by an exception ([expr.new]/27: the deallocation function `operator delete(void*, void*)` or
`operator delete[](void*, void*)` performs no action): the storage holds no object again, as before the new-expression. -/
def emptyAgain (a : Nat) : M Unit := do
  let al ← getAlloc a
  modify fun s => { s with allocs := s.allocs.set! a { al with ty := .basic .void, cells := #[], noObj := true, indet := [], repr := [],
                                                                reprWide := [], states := [], ended := [], vacant := [], const := false,
                                                                constNew := false } }

/-- S62: why a placement new-expression's placement argument `p` does not point to an object of the allocated type `ty`
(ignoring cv) that the new object can replace in the subset (MODEL.md 9.1), if it does not: a complete object, or a subobject
that is not potentially-overlapping whose containing object is within its lifetime ([intro.object]/2), so that names,
pointers and references to it designate the new object ([basic.life]/10: transparently replaceable, /9), and is not under
construction or destruction. In the constant mode each of these is [expr.const.core]/2's bullet (`NotConstant.placementNew`);
at run time a stop, naming its case, except a const complete object with static or automatic storage duration, or a
subobject of one, in whose storage creating an object is undefined ([basic.life]/12).
S66: factored out of `placeTarget` for `placeArrayTarget`: the object at `path` in allocation `a`; `sameTy` says whether the
type there is the allocated type (ignoring cv), `other` names the case where it is not. -/
def placeAt (a : Nat) (path : List Nat) (sameTy : Ty → Bool) (other : String) : M Loc := do
  let cm ← inConst
  let nope {α : Type} (what : String) : M α := placeNope what
  let al ← getAlloc a
  -- [basic.compound]/6: storage whose duration has ended
  if !al.live then nope "points to storage whose duration has ended"
  -- [expr.const.core]/2: storage whose duration did not begin within the evaluation
  if cm && ((← outsideOf a).isSome || (← get).cunspec.any (·.2 == a)) then notConst .placementNew
  let L := (← get).layouts
  let path := L.canon al.ty path
  -- [basic.life]/12: within the storage a const complete object with static, thread or automatic storage duration occupies,
  -- or used to occupy (every allocation but one a placement new-expression made const, `Alloc.constNew`)
  if al.const && !al.constNew then
    if cm then notConst .placementNew
    else ub "[basic.life]/12" "an object created within the storage that a const complete object with static or automatic storage duration occupies"
  -- [basic.life]/9: a const complete object a placement new-expression created is not transparently replaceable
  if al.const then nope "points into a const object that a placement new-expression created"
  match path.getLast? with
  | none => pure ()
  | some k =>
    let pre := path.dropLast
    -- [intro.object]/2: a base class subobject is potentially-overlapping ([intro.object]/7)
    if baseStep L al.ty pre k then nope "points to a base class subobject, a potentially-overlapping subobject"
  if !sameTy (L.typeAt al.ty path) then nope other
  if path != [] then
    let pre := path.dropLast
    -- [intro.object]/2: "the lifetime of e's containing object has begun and not ended"
    let withinLife : Bool :=
      !endedAlong al pre &&
      (unionSteps L al.ty [] path).all (fun (q, k) => (q ++ [k]).length == path.length ||
        (match al.cells[L.cellIndex al.ty q]? with | some (some (.int v)) => v == Int.ofNat k | _ => false)) &&
      (match stateOf L al pre with | none | some .constructed => true | _ => false)
    if !withinLife then nope "points to a subobject of an object outside its lifetime"
  match stateOf L al path with
  | some .started | some .basesConstructed | some .startedDestructing | some .destructingBases =>
    nope "points to an object under construction or destruction"
  | _ => pure ()
  pure { alloc := a, path := path }

/-- S62: why a placement new-expression's placement argument `p` does not point to an object of the allocated type `ty`
(ignoring cv) that the new object can replace in the subset (`placeAt`'s checks). -/
def placeTarget (p : Ptr) (ty : Ty) : M Loc := do
  let (a, path) ← match p with
    | .whole a q false => pure (a, q)
    | .elem a q i n => if i < n then pure (a, q ++ [i]) else placeNope "points past the end of an object"
    | .whole .. => placeNope "points past the end of an object"
    | .null => stop (.internal "a null placement argument")
  -- S68: in storage whose objects implicit object creation created, an object of another type in an object's storage
  let other := if (← getAlloc a).implicit then
      "points into storage an allocation function returned, to an object of another type than the allocated type that implicit object creation created there (an object of another type in an object's storage)"
    else "points to an object of another type than the allocated type"
  placeAt a path (· == ty) other

/-- S66: the array object an array placement new-expression whose allocation function is `operator new[](std::size_t, void*)`
creates its array object of `n` elements of type `et` in place of: the placement argument `p` points to the first element of
an array object of type "array of n et" (ignoring cv, [basic.life]/9: transparently replaceable, the storage exactly
overlaid; [expr.const.core]/2's "if T is an array type, to the first element of such an object"), or to that array object
itself ([expr.const.core]/2's first alternative, "points to an object that is transparently replaceable by the object
created"), with `placeAt`'s checks on that array object. Any other placement argument (into the middle of an array, an array of another bound or element type, an object that is not
an array) needs an object of another type in an object's storage (byte-level memory): a stop naming its case, in the
constant mode the bullet. -/
def placeArrayTarget (p : Ptr) (et : Ty) (n : Nat) : M Loc := do
  let (a, q) ← match p with
    | .elem a q 0 _ => pure (a, q)
    | .elem _ _ i m => if i < m then placeNope "points to an element of an array other than its first" else placeNope "points past the end of an object"
    | .whole a q false => pure (a, q)
    | .whole .. => placeNope "points past the end of an object"
    | .null => stop (.internal "a null placement argument")
  placeAt a q (fun t => Elab.unqualElem t == Elab.unqualElem (.array false et n))
    "does not point to the first element of an array object of the array new-expression's allocated type (an object of another type in an object's storage)"

/-- S62: [basic.life]/2: the storage of the object at `l`, of type `ty`, is reused by the object a placement new-expression
creates there, after the allocation function returns and before the new-initializer's evaluation: the lifetime of the object
there ends, its destructor not run (/6), and of every object nested within it. For a member of a union, the member becomes
active ([class.union.general]/6), the member active before ending ([basic.life]/1, `setActive`). The new object's cells have
indeterminate values (`Alloc.indet`, [basic.indet]/1) until its initialization writes them; the construction states, ends of
lifetimes and vacant places at or below it are gone (the initialization records its own, `declSteps`). -/
def reuseAt (l : Loc) (ty : Ty) : M Unit := do
  let L := (← get).layouts
  let a0 ← getAlloc l.alloc
  match (unionSteps L a0.ty [] l.path).getLast? with
  | some (pre, k) => if pre ++ [k] == l.path then setActive l.alloc pre k
  | none => pure ()
  let a ← getAlloc l.alloc
  let i := L.cellIndex a.ty l.path
  let n := L.cellCount ty
  let a' := reusedAlloc a l.path i n
  let ws := (List.range n).map fun j => (l.alloc, location L a.ty (i + j))
  modify fun s => { s with allocs := s.allocs.set! l.alloc a', writes := ws ++ s.writes }
  -- S81: the padding of the storage the new object reuses, which no initialization replaces and which is not storage obtained
  -- ([basic.indet]/1), as S80's ended storage: not known (MODEL.md 9.1's S81 [I], docs/UNCLEAR.md)
  let (lo, hi) := subRange (← get).target L a.ty l.path
  setPads l.alloc lo hi .opaque

/-- S62: [expr.new]/27: the initialization of the object a placement new-expression created at `l` ended by an exception,
the deallocation function `operator delete(void*, void*)` called ([new.delete.placement]/7: no action): the storage holds no
object (MODEL.md 9.1). A member of a union leaves its union without an active member (`endLifetime`); any other place gets
its entries in `Alloc.ended` and `Alloc.vacant`, so that an access to it or a destruction of an object of class type there is
undefined ([basic.life]/8, /11). -/
def vacate (l : Loc) : M Unit := do
  endLifetime l
  let a ← getAlloc l.alloc
  if a.ended.contains l.path && !a.vacant.contains l.path then
    modify fun s => { s with allocs := s.allocs.set! l.alloc { a with vacant := l.path :: a.vacant } }

/-- S66: the paths, relative to an object of type `t`, of its innermost elements if it is an array (the objects of a class or
scalar type its elements and their elements are), `[[]]` otherwise. -/
def leafPaths : Ty → List (List Nat)
  | .array _ t n => (List.range n).flatMap fun j => (leafPaths t).map (j :: ·)
  | _ => [[]]

/-- S66: `vacate` for the array object of type `ty` an array placement new-expression created at `l`: the array object's entry,
and, unless it is a union member left without an active member, one in `Alloc.ended` and `Alloc.vacant` for each of its
innermost elements, so that the implicit destruction of an element of class type there is undefined as an object's is
([basic.life]/11, `checkDestroyEnded`, which looks for entries at or below the object destroyed), and an access to one
too ([basic.life]/8). -/
def vacateArray (l : Loc) (ty : Ty) : M Unit := do
  vacate l
  let a ← getAlloc l.alloc
  if !a.ended.contains l.path then return
  let qs := (leafPaths ty).map (l.path ++ ·)
  let ended := qs.foldl (fun es q => if es.contains q then es else q :: es) a.ended
  let vacant := qs.foldl (fun vs q => if vs.contains q then vs else q :: vs) a.vacant
  modify fun s => { s with allocs := s.allocs.set! l.alloc { a with ended := ended, vacant := vacant } }

/-- S74: the place a placement argument `p` points to, for `regionWanted` (`arr`: an array placement new-expression's, which
points to an array object or to its first element): `none` past the end of an object or at an element other than an array's first
(an array). -/
def placePath (p : Ptr) (arr : Bool) : Option (List Nat) :=
  match p with
  | .whole _ q false => some q
  | .elem _ q i n => if i < n then (if arr && i != 0 then none else some (if arr then q else q ++ [i])) else none
  | _ => none

/-- S74: whether the canonical path `path` of allocation `al`'s object ends with a step to a base class subobject. -/
def baseLast (L : Layouts) (al : Alloc) (path : List Nat) : Bool :=
  match path.getLast? with
  | some k => baseStep L al.ty path.dropLast k
  | none => false

/-- S69's `regionWanted` on allocation `al` of the placement argument `p` (S74: a pure function of its own, the base class case
`true`; `Formal/ReuseBases.lean`'s `regionWantedAt_old`). -/
def regionWantedAt (L : Layouts) (al : Alloc) (p : Ptr) (ty : Ty) (arr : Bool) : Bool :=
  if !al.live || al.noObj || al.reuses.isSome || al.reusedBy.isSome || al.const then false else
  match placePath p arr with
  | none => true
  | some path =>
    let path := L.canon al.ty path
    -- S74: a base class subobject is potentially-overlapping ([intro.object]/7), so the new object is no subobject of its
    -- containing object ([intro.object]/2) and transparently replaces it in no way ([basic.life]/9): an object in a region of the
    -- derived object's storage (before S74, S62's stop)
    if baseLast L al path then true else
    let here := L.typeAt al.ty path
    let same := if arr then Elab.unqualElem here == Elab.unqualElem ty else here == ty
    if !same then true
    else if path == [] then false
    else al.reused.any (·.isPrefixOf path.dropLast)

/-- S69: whether a placement new-expression whose placement argument is `p` and whose allocated type is `ty` (`arr`: an array
type, of an array placement new-expression) creates an object in a region of an object's storage (`placeRegion`) rather than
in place of the object there (S62's `placeTarget`, S66's `placeArrayTarget`, unchanged): at run time, in an allocation that is
no part of S68's reuse of an allocation function call's storage (`Alloc.reuses`, `Alloc.reusedBy`), live, not const, where
`p` points past the end of an object, to an element other than an array's first (an array), to an object of another type, or
to a subobject of an object whose lifetime a reuse ended (`Alloc.reused`, [intro.object]/2's first condition then false), or (S74)
to a base class subobject, single object or array (before S74 S62's stop). Every other argument keeps its old treatment, and so
does the constant mode. -/
def regionWanted (p : Ptr) (ty : Ty) (arr : Bool) : M Bool := do
  if ← inConst then return false
  let some a := allocOf p | return false
  let al ← getAlloc a
  pure (regionWantedAt (← get).layouts al p ty arr)

/-- S69: the object of type `ty` a placement new-expression whose placement argument `p` points into an object's storage
creates there where `regionWanted` holds (MODEL.md 9.1's S69 [D]). The region is the bytes of the storage root (`regionBase`)
from the address `p` represents, the new object's size: beyond the root's storage a stop (as S67's object larger than the
storage); [basic.align]/1: "Attempting to create an object in storage that does not meet the alignment requirements of the
object's type is undefined behavior", where the address is misaligned whatever the root's address, a stop where that depends
on the root's address, which the policy guarantees no further (`storageBaseAlign`); [basic.life]/12 for a const complete object
with static or automatic storage duration. An object of its type whose storage is exactly the region, a complete object or a
subobject whose containing object is within its lifetime ([intro.object]/2: "which may or may not be within its lifetime"),
is transparently replaced by it ([basic.life]/9, /10): the new object is that object, S62's or S66's reuse there, the objects in
the other allocations of the root ending (`endOverlapping`); two such a stop. Otherwise the new object is a complete object of
dynamic storage duration ([expr.new]/10), an allocation of its own whose storage is the region (`Alloc.region`), every object
it is not nested within whose storage overlaps it ending its lifetime (`endOverlapping`; [basic.life]/2, [intro.object]/3). -/
def placeRegion (p : Ptr) (ty : Ty) (arr : Bool) : M Loc := do
  let t := (← get).target
  let L := (← get).layouts
  let a := (allocOf p).getD 0
  let al ← getAlloc a
  -- S73: the array an allocation function call's object of class type is the first element of is in that call's storage
  -- (`placeBase`; before S73 a stop, the root's family now holding it, `rootFamily`)
  let (r, base) ← placeBase a
  let ral ← getAlloc r
  if !ral.live then placeNope "points to storage whose duration has ended"
  if ral.reuses.isSome || ral.reusedBy.isSome then
    regionNope "the storage is that of an allocation function call a placement new-expression reused at its start (S68)"
  let s := base + ptrOffset t L al.ty p
  let (sz, algn) := L.sizeAlign t ty
  let e := s + sz
  let total := storageSize t L ral
  if !regionFits total s sz then
    regionNope s!"the object ({sz} bytes at offset {s}) extends beyond the storage of the complete object ({total} bytes)"
  -- [basic.life]/12: within the storage a const complete object with static, thread or automatic storage duration occupies
  if ral.const && !ral.constNew then
    ub "[basic.life]/12" "an object created within the storage that a const complete object with static or automatic storage duration occupies"
  if ral.const then regionNope "the storage is that of a const object a placement new-expression created"
  let fam ← rootFamily r
  for x in fam do
    if (← getAlloc x).const then regionNope "part of the storage is that of a const object a placement new-expression created"
  -- [intro.object]/2, [basic.life]/9: the objects of its type exactly at the region
  let same : Ty → Bool := fun u => if arr then Elab.unqualElem u == Elab.unqualElem ty else unqual u == unqual ty
  let cands ← (·.flatten) <$> fam.mapM fun x => do
    let xl ← getAlloc x
    let xb := (xl.region.map (·.2)).getD 0
    match exactObjs t L s e same 1000 [] xl.ty xb .obj with
    | .error what => regionNope what
    | .ok qs0 =>
      let qs := familyPaths xl id qs0
      -- a subobject whose containing object is within its lifetime ([intro.object]/2's first condition)
      pure ((qs.filter fun q => q == [] || (
          let pre := q.dropLast
          !endedAlong xl pre &&
          (unionSteps L xl.ty [] q).all (fun (u, k) => (u ++ [k]).length == q.length ||
            (match xl.cells[L.cellIndex xl.ty u]? with | some (some (.int v)) => v == Int.ofNat k | _ => false)) &&
          (match stateOf L xl pre with | none | some .constructed => true | _ => false))).map fun q => (x, q))
  match cands with
  | [(x, q)] =>
    let loc ← placeAt x q (fun _ => true) ""
    let xl ← getAlloc x
    let nest := match xl.region with
      | some (_, xo) => some (xo, xo + (L.sizeAlign t xl.ty).1)
      | none => if q == [] then some (s, e) else none
    endOverlapping r s e (some loc) (if q == [] then some (s, e) else nest)
    pure loc
  | _ :: _ :: _ => regionNope "two objects of its type, whose storage is exactly the new object's, could each be the one it replaces"
  | [] =>
    -- [basic.align]/1: the address the root's start plus the offset, the root's start aligned as the policy guarantees
    let ac := alignCase (storageBaseAlign t L ral) algn s
    if ac == 1 then
      ub "[basic.align]/1" s!"an object created in storage that does not meet the alignment requirement of its type ({algn} bytes): at offset {s} of storage aligned to {storageBaseAlign t L ral} bytes"
    if ac == 2 then
      regionNope s!"the address meets the alignment requirement of its type ({algn} bytes) only if the complete object is placed at an address the policy does not guarantee (its storage aligned to {storageBaseAlign t L ral} bytes)"
    endOverlapping r s e none (some (s, e))
    let cells := noCells L ty
    let st ← get
    let b := st.allocs.size
    let ral ← getAlloc r
    let nb : Alloc := { ty := ty, live := true, cells := cells, indet := List.range cells.size, region := some (r, s) }
    set { st with allocs := (st.allocs.set! r { ral with regions := b :: ral.regions }).push nb }
    pure { alloc := b, path := [] }

/-- S69: after S62's or S66's reuse in place of the object at `l` of type `ty`, the objects of the other allocations of its
storage root whose storage overlaps the new object's end their lifetimes as `endOverlapping` says; nothing where the root has no
region allocation, as before S69. -/
def endOthers (l : Loc) (ty : Ty) : M Unit := do
  -- S73: in the array an allocation function call's object of class type is the first element of, that call's storage (`placeBase`)
  let (r, base) ← placeBase l.alloc
  if (← getAlloc r).regions.isEmpty then return
  let t := (← get).target
  let L := (← get).layouts
  let al ← getAlloc l.alloc
  let s := base + L.offsetOf t al.ty l.path
  let e := s + (L.sizeAlign t ty).1
  let nest := match al.region with
    | some (_, xo) => some (xo, xo + (L.sizeAlign t al.ty).1)
    | none => if l.path == [] then some (s, e) else none
  endOverlapping r s e (some l) nest

/-- S69: an array delete expression whose operand points into a region allocation (`Alloc.region`) or into an array new-expression's
array object part of whose storage a reuse took (`Alloc.reused`): an array in a region of an array new-expression's storage, a
stop (whether its pointer value is the one that new-expression resulted in is S66's question for an array of another type); in
a region of any other storage, `true` for /2's undefined case under either reading; the array object or its first element
whose storage a placement new-expression's object reused, [basic.life]/7's delete-expression bullet; a stop where only part of
it was reused. -/
def deleteArrayReuse (a : Nat) (al : Alloc) : M Bool := do
  if al.region.isSome then
    if (← getAlloc (← regionBase a).1).arrayNew then
      stop (.notYet "an array delete expression of an array a placement new-expression created in a region of an array new-expression's storage is not in the reference yet")
    return true
  -- S75: an array of unsigned char that provided storage ([intro.object]/3) for the objects a reuse created, nested within it
  -- ([intro.object]/4): its elements whose storage they occupy ended their lifetimes ([basic.life]/2, /3's note), the array is
  -- within its lifetime, and the operand, a pointer to its first element, is the pointer value its new-expression resulted in
  -- (/2's footnote); the elements have no destructor ([expr.delete]/6), and the objects created in it end with its storage
  -- ([basic.life]/1.4; `kill`'s regions). MODEL.md 9.1's S75 [I], docs/UNCLEAR.md.
  -- So also an array whose elements are within their lifetimes, the objects ended by reuses all within them (an array of unsigned
  -- char member providing the storage): the elements' destruction checks what is ended within them (`destroyObj`).
  let uchar := match unqual al.ty with | .array _ (.basic .uchar) _ => true | _ => false
  if endedCase al [] == none && al.ended.all (fun q => uchar || q.length ≥ 2) then
    return false
  if (al.reused.contains [] && !al.partly.contains []) || al.reused.contains [0] then
    ub "[basic.life]/7" "a pointer to an object whose storage a placement new-expression reused for an object not nested within it, its lifetime ended ([basic.life]/2), used as the operand of a delete-expression"
  stop (.notYet "an array delete expression of an array part of whose storage a placement new-expression reused for an object not nested within it is not in the reference yet")

/-- S69: a single-object delete expression of an object a placement new-expression created in a region of the storage of the
storage root `rl` (`Alloc.region`): the root decides, a single-object new-expression's or an operator new call's storage as
S67's placement (MODEL.md 9.1's S67 [I], reading (a) of docs/UNCLEAR.md's [expr.delete]/2 entry), the deallocation function's
preconditions on the root's block after the destructor (`deleteSize`); `true` for /2's undefined case under either reading
(automatic, static or temporary storage). -/
def deleteRegion (rl : Alloc) : M Bool := do
  if !rl.live then
    if rl.callFreed then
      ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a call of a deallocation function already deallocated"
    if rl.dynamic then
      ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a delete-expression already deallocated"
  if rl.arrayNew || rl.call.any (·.2) then
    stop (.notYet "a single-object delete expression of an object a placement new-expression created in a region of the storage of an array new-expression or of operator new[] is not in the reference yet")
  pure (!rl.dynamic && rl.call.isNone)

/-- S69: [basic.life]/7: after the lifetime of an object ended, "the pointer is used as the operand of a delete-expression": an
object at `path` of `al` whose storage a placement new-expression's object not nested within it reused (`Alloc.reused`); a stop
for a subobject of one whose storage was partly reused (`endedCase`). -/
def deleteReused (al : Alloc) (path : List Nat) : M Unit := do
  match endedCase al path with
  | some true => partlyStop
  | some false =>
    if al.reused.any (·.isPrefixOf path) then
      ub "[basic.life]/7" "a pointer to an object whose storage a placement new-expression reused for an object not nested within it, its lifetime ended ([basic.life]/2), used as the operand of a delete-expression"
  | none => pure ()

/-- S67, S69: the preconditions of [new.delete.single]/10, /11 for the deallocation function `operator delete(void*, std::size_t)`
a single-object delete expression of the object of allocation `al` calls ([expr.delete]/9, /10): the storage root `rl`'s block
(`al` itself, or for a region allocation its root, at offset `rbase`), at its address, of the size the allocation function was
passed: an allocation function call's size argument, or for an object of another type in the storage a single-object
new-expression obtained, the size of that new-expression's object. -/
def deleteSize (al rl : Alloc) (rbase : Nat) : M Unit := do
  let t := (← get).target
  let L := (← get).layouts
  if rbase != 0 then
    ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose deallocation function is called with the address of an object a placement new-expression created inside a block of memory operator new allocated, not the address of the block"
  match rl.call with
  | some (n, arr) =>
    if arr then
      ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose deallocation function operator delete is called for a block of memory operator new[], not operator new, allocated"
    let sz := (L.sizeAlign t al.ty).1
    if sz != n then
      ub "[new.delete.single]/11, [structure.specifications]/3.4" s!"a delete-expression whose deallocation function's size argument, the size {sz} of the deleted object ([expr.delete]/10), is not the size argument {n} passed to the allocation function that returned the storage"
  | none =>
    if al.region.isSome then
      let sz := (L.sizeAlign t al.ty).1
      let n := (L.sizeAlign t rl.ty).1
      if sz != n then
        ub "[new.delete.single]/11, [structure.specifications]/3.4" s!"a delete-expression whose deallocation function's size argument, the size {sz} of the deleted object ([expr.delete]/10), is not the size argument {n} passed to the allocation function that returned the storage"

/-- S69: the place of the object a placement new-expression of type `ty` (`arr`: an array type) with the placement argument `pv`
creates: in a region of an object's storage where `regionWanted` holds (`placeRegion`), otherwise S62's or S66's target (`old`),
the objects of the other allocations of its storage root whose storage it reuses ending (`endOthers`). -/
def placeOrRegion (pv : Ptr) (ty : Ty) (arr : Bool) (old : M Loc) : M Loc := do
  if ← regionWanted pv ty arr then placeRegion pv ty arr
  else do
    let l ← old
    endOthers l ty
    pure l

/-- The final overrider a virtual call of `f0` for the subobject at `loc` of class `cls` runs ([expr.call]/2, [class.virtual]/2),
from the record of the dynamic type of that subobject (`readDyn`: the class `d`, its phase, the record's path `q` from the
object of class `d` and that object's path `o`), with [class.cdtor]/4's and [class.base.init]/18's checks: the function, the
canonical path of its `this`, and the conversion of a covariant result (S61: factored out of `.mcall`'s evaluation, which an
explicit call of a virtual destructor shares). -/
def virtualFinal (prog : Program) (L : Layouts) (a : Alloc) (loc : Loc) (cls : Lookup.ClassId) (f0 : Lookup.FunId) (v : VCall)
    (d : Lookup.ClassId) (ph : DynPhase) (q o : List Nat) : M (Lookup.FunId × List Nat × Option (Lookup.ClassId × List Nat)) := do
    -- [class.cdtor]/4: during the construction or destruction of the object of class `d`, a
    -- virtual call through an explicit class member access whose object expression refers to
    -- an object of a class derived from `d` is undefined; through `(*this)`, [I] it calls
    -- the final overrider in `d` if `d` has one
    if v.explicit && !derivesFrom L 1000 d v.cls then
      ub "[class.cdtor]/4" "a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it"
    -- [class.base.init]/18: the record, shared with a base class subobject, holds that base
    -- class constructed: the object's own constructor has not completed its base class
    -- subobjects' initializations
    else if ph == .constructed && d != cls && derivesFrom L 1000 cls d then
      ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
    else
      -- the subobject of the function's class called on, by its canonical path `sub` in a
      -- most derived object of the recorded class (MODEL.md 14 [I]): the record's path
      -- without the way down the primary bases from that subobject to the record; the
      -- recorded class's object is at the record's `o`, and the subobject called on is its
      -- subobject at `sub`, through a virtual base class the most derived object's
      let table (k : Lookup.ClassId) : List FinalOverrider :=
        ((prog.vtables.find? (·.cls == k)).map (·.entries)).getD []
      let found ← match recordSub q (L.recordPath 1000 cls) with
        | some (.inl sub) =>
          if L.canon a.ty (o ++ sub) != loc.path then
            stop (.internal "a record of the dynamic type that does not belong to the object")
          else pure (((table d).find? fun e => e.fn == f0 && e.sub == sub).map (·, true))
        -- [I] (MODEL.md 14) the record, shared down the primary base classes, holds a base
        -- class whose destructor runs, reached through a call of a member function of the
        -- class called on (`f()` in it, not an explicit class member access, which /4 makes
        -- undefined above): the final overrider in that base class of the function `f0`
        -- overrides there ([class.cdtor]/4's first sentence)
        | some (.inr rel) =>
          if d == cls || !derivesFrom L 1000 cls d || L.canon a.ty (loc.path ++ rel) != L.canon a.ty o then
            stop (.internal "a record of the dynamic type that does not belong to the object")
          else match overriddenEntry (table d) (table cls) f0 q with
            | some e =>
              if (prog.def? e.final).map (·.ret) != (prog.def? f0).map (·.ret) then
                stop (.limit "a virtual call during destruction whose final overrider in the class under destruction has another return type is not modelled")
              else pure (some (e, false))
            | none => pure none
        | none => stop (.internal "a record of the dynamic type that does not belong to the object")
      match found with
      | some (e, conv) =>
        -- [class.abstract]/6: a virtual call of a pure virtual function, from a
        -- constructor or destructor of an abstract class
        if e.pure then ub "[class.abstract]/6" "a virtual call of a pure virtual function"
        -- `this`: the final overrider's subobject of the recorded class's object, through a
        -- virtual base class the most derived object's (the Itanium `this` adjustment by the
        -- virtual base offset)
        else pure (e.final, L.canon a.ty (o ++ e.this), if conv then e.ret else none)
      | none => ub "[class.cdtor]/4" "a virtual call during destruction of a function that the class under destruction does not have"


/-- S77: the path whose objects' construction states `nonAllocRest` checks for the pointer argument `p`: the object it points to
(`objectPath`), or for a pointer past the end of an object ([basic.compound]/3), the objects that contain the bytes after it: for the
past-the-end pointer of an array, the array; of any other object, the object containing it. -/
def nonAllocPath : Ptr → List Nat
  | .elem _ q i m => if i < m then q ++ [i] else q
  | .whole _ q past => if past then q.dropLast else q
  | .null => []

/-- S77: the part of `nonAllocAt` after its checks of the storage, for the path `path` (`nonAllocPath`): the construction states
along it, the region within the storage root's storage, the view's allocation. -/
def nonAllocRest (n : Nat) (p : Ptr) (b : Nat) (arr : Bool) (bl : Alloc) (path : List Nat) : M Ptr := do
  let t := (← get).target
  let L := (← get).layouts
  -- S76: a base class subobject too (before S76 a stop): the region is the size argument's bytes at its address (MODEL.md 9.1's
  -- S70 [I], `regionBase`, `ptrOffset`), its tail padding among them when the size argument covers it; an object under construction
  -- or destruction stops
  if (List.range (path.length + 1)).any (fun k => match stateOf L bl (path.take k) with
      | none | some .constructed => false
      | _ => true) then
    viewNope "the pointer argument points to an object under construction or destruction, or into one"
  let (r, base) ← regionBase b
  let rl ← getAlloc r
  let s := base + ptrOffset t L bl.ty p
  if s + n > storageSize t L rl then
    viewNope s!"the region ({n} bytes at offset {s}) extends beyond the storage of the complete object ({storageSize t L rl} bytes)"
  let st ← get
  let pa := st.allocs.size
  let nb : Alloc := { ty := .basic .void, live := true, cells := #[], call := some (n, arr), noObj := true, region := some (r, s),
                      viewOf := some (p, false) }
  set { st with allocs := (st.allocs.set! r { rl with regions := pa :: rl.regions }).push nb }
  pure (.whole pa [] false)

/-- S70: a call of the non-allocating `operator new(std::size_t, void*)` or `operator new[](std::size_t, void*)` (`arr`) by its
operator-function-id with the size argument `n` and the pointer argument `p` ([new.delete.placement]/2, /5: "Returns: ptr",
"Intentionally performs no other action"). In the constant mode the header's constexpr definition, which creates nothing
([intro.object]/16: "Except during constant evaluation"): `p`. At run time the invocation "implicitly creates objects in the
returned region of storage and returns a pointer to a suitable created object" (/16, /13, /14), whose objects are chosen at the
first operation whose definedness depends on them (MODEL.md 9.1's S70 [D], 9.4's S70 [I]); no lifetime ends at the call: [I]
the null pointer value gives itself, no region and no object (docs/UNCLEAR.md); the start of storage an allocation function call
returned holding no object, the region within it, S68's lazy choice unchanged: `p`; the region of `n` bytes at an object within
its lifetime (MODEL.md 9.1's S70 [I], docs/UNCLEAR.md: "the returned region of storage" is those bytes), within its storage root's
storage: a pointer to the start of a new allocation standing for it (`Alloc.viewOf`, `Alloc.region`, `noObj`, `call` with the
size), resolved by `viewChoose`; S76: the object a base class subobject (virtual ones included), or in storage an allocation function
call returned holding objects (but S71's and S73's arrays around an object of class type), too (MODEL.md 9.1's S76 [D]); S77: a
pointer past the end of an object too (`nonAllocPath`, MODEL.md 9.1's S77 [I]); every other argument a stop naming the case. -/
def nonAllocAt (n : Nat) (p : Ptr) (b : Nat) (arr : Bool) : M Ptr := do
  let t := (← get).target
  let L := (← get).layouts
  let bl ← getAlloc b
  if !bl.live then viewNope "the pointer argument points into storage whose duration has ended"
  -- the start of storage an allocation function call returned holding no object (S68's storage, a non-allocating call's region
  -- before the choice among them)
  if p == .whole b [] false && bl.call.isSome && bl.noObj then
    if n ≤ storageSize t L bl then return p
    viewNope s!"the region ({n} bytes) extends beyond the storage an allocation function returned"
  -- S75: but the array of unsigned char a placement new-expression created at its start (`callUCharArray`), whose region `viewChoose`
  -- chooses in; S76: and any other objects implicit object creation or a placement new-expression created there, but S71's and S73's
  -- array around an object of class type at its start (`Alloc.around`, `Alloc.aroundOf`)
  if (bl.call.isSome && bl.around.isSome) || bl.aroundOf.isSome then
    viewNope "the pointer argument points into storage an allocation function returned holding objects implicit object creation or a placement new-expression created"
  if bl.reuses.isSome || bl.reusedBy.isSome then
    viewNope "the storage is that of an allocation function call a placement new-expression reused at its start (S68)"
  -- S77: a pointer past the end of an object too (before S77 a stop): the region is S70's, the size argument's bytes at the
  -- address the pointer represents ([basic.compound]/3), within the storage root's storage; it points to no object, so the empty
  -- set never gives an operation defined behavior through it (`viewTarget`) and the choice is `viewChoose`'s in the region: an
  -- object of the type whose storage is exactly the first created object's, the next member or element, is what it becomes or
  -- transparently replaces (MODEL.md 9.1's S77 [I], S69's past-the-end [I] extended; docs/UNCLEAR.md)
  nonAllocRest n p b arr bl (nonAllocPath p)

/-- S70: `nonAllocAt` on the pointer argument as `canonStart` gives it, outside the constant mode; the null pointer value gives
itself. -/
def nonAllocCall (n : Nat) (p0 : Ptr) (arr : Bool) : M Ptr := do
  if ← inConst then return p0
  let p ← canonStart p0
  match allocOf p with
  | none => pure p
  | some b => nonAllocAt n p b arr

/-- S75: what `dynOperand` finds of the object at the canonical path `path` of the allocation `a`, for a pointer or glvalue of
class `cls`: `ok`, within its lifetime and no construction state recorded in the allocation; `underway`, within its lifetime or
its period of construction or destruction by its own state, the innermost object under construction or destruction of its
lattice to be checked; `outside`, its storage ended, its lifetime not begun (a construction that has not begun, a union member
that is not active) or ended (`Alloc.ended`, `Alloc.vacant`, the construction states); `otherType`, no object of the class
there; `partly`, a subobject of an object whose storage was partly reused (S69's undecided case). -/
inductive DynLife where
  | ok | underway | outside | otherType | partly
  deriving DecidableEq

def dynLife (L : Layouts) (a : Alloc) (path : List Nat) (cls : Lookup.ClassId) : DynLife :=
  if !a.live then .outside
  else if a.noObj then .otherType
  else if unqual (L.typeAt a.ty path) != .classT cls then .otherType
  else match endedCase a path with
    | some true => .partly
    | some false => .outside
    | none =>
      if a.vacant.any (·.isPrefixOf path) then .outside
      -- [class.union.general]/2: a member of a union that is not its active member is not within its lifetime
      else if (unionSteps L a.ty [] path).any (fun (pre, k) => match a.cells[L.cellIndex a.ty pre]? with
          | some (some (.int v)) => v != Int.ofNat k
          | _ => true) then .outside
      else match stateOf L a path with
        | some .unconstructed | some .destructed => .outside
        | _ => if a.states.isEmpty then .ok else .underway

/-- S75: the check of the operand of a `dynamic_cast` whose result is the operand or its implicit conversion
([expr.dynamic.cast]/3, /4; `TExpr.dynCheck`), the pointer `p0` to class `cls` (`glv`: the address of the glvalue operand of a
cast to a reference type; it selects the messages only). The null pointer value: no object is designated, the result is the null
pointer value (/4, /6). Otherwise the pointer points to an object whose type is `cls` within its lifetime or its period of
construction or destruction: [expr.dynamic.cast]/7 ([I] MODEL.md 9.1's S75 entry: /7 applies to every dynamic_cast, not only to
those /5's "Otherwise" introduces), [basic.life]/7's "used as the operand of a dynamic_cast" and /8's "used as the operand of a
dynamic_cast"; undefined, with its rule, where the storage has ended (deallocation, the end of its duration), the object is of
another type, its lifetime has not begun (its construction not begun, a union member that is not active, a subobject implicit
object creation did not begin) or has ended (a destructor or pseudo-destructor call, a reuse of its storage, an exception that
left the storage without an object: `endedCase`, `Alloc.vacant`, the construction states). Under construction or destruction,
[class.cdtor]/6 and [class.base.init]/18 for the innermost object of its lattice, as `dynCastPtr` checks them (the static type of
the operand is `cls`, so the constructor's or destructor's class is `cls` or derived from it). At the start of storage an
allocation function call returned, the object implicit object creation chose there for `cls` (`startPtrAs`; MODEL.md 9.4's S75
[I]: the operation's definedness depends on the created objects, [intro.object]/13), undefined for a class that is not an
implicit-lifetime class where the storage holds no object. During the constant initializations at the program's start
(`State.constPhase`) nothing is checked, as for the conversions ([expr.const.core]/9's specific instance). The result is `p0`, or
the pointer implicit object creation's choice gives. -/
def dynOperand (cls : Lookup.ClassId) (p0 : Ptr) (glv : Bool) : M Ptr := do
  if p0 == .null then return .null
  if (← get).constPhase then return p0
  let outside : M Ptr :=
    if glv then ub "[expr.dynamic.cast]/7, [basic.life]/8" "the operand of a dynamic_cast refers to an object outside its lifetime that is not under construction or destruction"
    else ub "[expr.dynamic.cast]/7, [basic.life]/7" "the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction"
  let otherType : M Ptr :=
    if glv then ub "[expr.dynamic.cast]/7" "the operand of a dynamic_cast does not refer to an object of its type"
    else ub "[expr.dynamic.cast]/7" "the operand of a dynamic_cast does not point to an object of its type"
  let L := (← get).layouts
  -- the start of storage an allocation function call returned holding no object: implicit object creation creates no object of a
  -- class that is not an implicit-lifetime class ([class.prop]/8, [intro.object]/13)
  match ← canonStart p0 with
  | .whole a [] false =>
    let al ← getAlloc a
    if al.call.isSome && al.live && al.noObj && al.viewOf.isNone &&
        !(((L.cls? cls).map fun c => c.implicitLifetime && !c.dynamic).getD false) then
      ub "[expr.dynamic.cast]/7, [intro.object]/13" "the operand of a dynamic_cast designates the start of storage an allocation function returned holding no object a new-expression created, and its class is not an implicit-lifetime class ([class.prop]/8): implicit object creation creates no object of the class there, so none is within its lifetime"
  | _ => pure ()
  let p ← startPtrAs p0 (.classT cls) none
  match allocOf p, objectPath p with
  | some ai, some path => do
    let a ← getAlloc ai
    match dynLife L a path cls with
    | .ok => pure p
    | .outside => outside
    | .otherType => otherType
    | .partly => partlyStop
    | .underway =>
    let l : Loc := { alloc := ai, path := path }
    let root := latticeRoot L a.ty path
    match ← innermost L a (← withBases { l with path := root }) with
    | some (x, xc, st) =>
      if st == .started then
        ub "[class.base.init]/18" "a dynamic_cast performed before the mem-initializers for base classes have completed"
      else if !derivesFrom L 1000 xc cls then
        if glv then ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not the constructor's or destructor's own class or one of its bases"
        else ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases"
      else if !(← isBaseOrSelf x xc l) then
        ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it"
      else pure p
    | none => pure p
  | _, _ => otherType

mutual

/-- Runs a full-expression: the temporaries it creates are destroyed as its last step, in the
reverse order of their construction, and their lifetimes end ([class.temporary]/4, /8); also when an
exception leaves it, those constructed then, on the way of the exception ([except.ctor]/2). -/
def fullExprD {α : Type} (fuel : Nat) (c : Ctx) (m : M α) : M α :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    -- [expr.const.core]/2, [implimits]: in the constant mode, the full-expressions evaluated (S52)
    if let some cm := (← get).cmode then
      if (← get).cexprs ≥ cm.steps then
        notConst (.limit s!"full-expressions evaluated within a core constant expression [{cm.steps}]")
      modify fun s => { s with cexprs := s.cexprs + 1 }
    let outer := (← get).temps
    modify fun s => { s with temps := [] }
    let r ← attempt m
    let made := (← get).temps
    modify fun s => { s with temps := outer }
    match r with
    | .ok r => do
      destroyAll fuel c made
      pure r
    | .error e => do
      if unwinds c.depth e then destroyAll fuel c made
      throw e

/-- Destroy the objects of the allocations, in order, and end their lifetimes. In the constant mode an object created
within the evaluation is destroyed by its class's plan as at run time (S55: the snapshot has the plans of the classes
complete at the point, `Env.dtorPlans`; each user-provided destructor's invocation checked, `constDtor`); before S55 one
whose destructor is not trivial stopped here (S53). -/
def destroyAll (fuel : Nat) (c : Ctx) (allocs : List Nat) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    for a in allocs do
      let al ← getAlloc a
      if al.live && needsDtor c.prog al.ty then destroyObj fuel c { alloc := a, path := [] } al.ty
      -- S61: a trivial destructor invoked for an object an explicit destructor call destroyed (MODEL.md 9.1 [I])
      else if al.live then checkDestroyEnded c.prog { alloc := a, path := [] }
    kill allocs

/-- The end of the parameters `ps` whose lifetime ends when their function exits ([expr.call]/7; `paramAtEnd`
false), in the reverse order of their construction (`State.ownedBy`'s, where `initParams` records each), each
destroyed ([class.dtor]/13) just before the temporaries its initialization extended ([class.temporary]/6, /11; S45).
Under `ParamEnd.itanium` their destructors are trivial; under `ParamEnd.atExit` (S46) a parameter of a class with a
destructor that is not trivial is destroyed here (before S46 its lifetime ended without its destructor, a bug the
default policy never reached). -/
def endParams (fuel : Nat) (c : Ctx) (ps : List Nat) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let order := ((← get).ownedBy.map (·.1)).filter (ps.contains ·)
    for p in order do
      let ext := ((← get).ownedBy.lookup p).getD []
      destroyAll fuel c [p]
      modify fun s => { s with ownedBy := s.ownedBy.filter (·.1 != p), paramPos := s.paramPos.filter (·.1 != p) }
      if !ext.isEmpty then destroyAll fuel c ext
    kill ps

/-- [expr.call]/7, [except.ctor]/2: the parameters `ps` whose lifetime ends when their function exits, when an exception
ends the call (the body, or the initialization of a later parameter): each with the temporaries its initialization
extended rejoins the full-expression's temporaries where its initialization completed (`State.paramPos`), so that
the stack unwinding destroys every object "in the reverse order of the completion of their construction"
(S46): a temporary of a later argument before the parameter. Under `ParamEnd.itanium` their destructors are trivial
and they own no temporaries; under `ParamEnd.atExit` this is the policy's "when the function exits" for an exit by
an exception ([I] MODEL.md 14). -/
def unwindParams (ps : List Nat) : M Unit := do
  let order := ((← get).ownedBy.map (·.1)).filter (ps.contains ·)
  for p in order do
    let s ← get
    let ext := (s.ownedBy.lookup p).getD []
    let k := s.temps.length - (s.paramPos.lookup p).getD 0
    set { s with temps := s.temps.take k ++ (p :: ext) ++ s.temps.drop k, ownedBy := s.ownedBy.filter (·.1 != p),
                 paramPos := s.paramPos.filter (·.1 != p) }
  kill (ps.filter (!order.contains ·))

/-- Destruction of the object at `loc` of type `ty`. A class object by the plan semantic analysis
made for its class ([class.dtor]/13, `DtorPlan`): its destructor's body with `this` pointing to
it, then the subobjects the plan lists, in its order. A complete object of array type: its
elements in the reverse order of their construction ([class.dtor]/13). -/
def destroyObj (fuel : Nat) (c : Ctx) (loc : Loc) (ty : Ty) (complete : Bool := true) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    -- S61: an object, or a subobject it destroys, whose lifetime an explicit destructor call ended ([class.dtor]/18,
    -- [basic.life]/11; MODEL.md 9.1 [I] for a trivial destructor)
    if (match ty with | .array .. | .classT _ => true | _ => false) then checkDestroyEnded c.prog loc
    match ty with
    | .array _ et n =>
      if needsDtor c.prog et then
        (List.range n).reverse.forM fun i => destroyObj fuel c { loc with path := loc.path ++ [i] } et
      else pure ()
    | .classT id =>
      match c.prog.dtors.find? (·.cls == id) with
      | none => pure ()
      | some plan => do
        -- [class.cdtor]/4: during its destruction the object's dynamic type is its class, also in its
        -- virtual base class subobjects
        (plan.dynamic ++ plan.vdynamic).forM fun q => do setDyn (← subLoc loc q) (some (.dyn id .destroying q loc.path))
        -- its construction states ([class.dtor]/13, MODEL.md 9.1: `destructionStates`): its destructor's
        -- body runs, then its members are destroyed, then its base class subobjects
        setStateAt loc .startedDestructing
        match plan.body with
        | some f => do
          -- in the constant mode, [expr.const.core]/2 for the invocation of the destructor (S55)
          constDtor f
          match c.prog.def? f with
          | some f => do
            let self ← addrOf loc
            let before ← get
            let _ ← call fuel c f [] (.ptr self) none
            modify fun s => { s with reads := before.reads, writes := before.writes }
          | none => stop (.internal "no definition of the destructor")
        | none => pure ()
        -- S61: a subobject its body destroyed by an explicit call, which the destructor destroys again
        checkDestroyEnded c.prog loc true
        let part (pc : List Nat × Lookup.ClassId) : M Unit :=
          destroyObj fuel c { loc with path := loc.path ++ pc.1 } (.classT pc.2) (!plan.subParts.contains pc.1)
        (plan.parts.take plan.members).forM part
        setStateAt loc .destructingBases
        (plan.parts.drop plan.members).forM part
        -- [class.dtor]/13: the virtual base class subobjects last, by the most derived object's destructor
        if complete then plan.vparts.forM fun (p, cls) => do destroyObj fuel c (← subLoc loc p) (.classT cls) false
        -- its destruction is over, and with it the record of its dynamic type ([basic.life]/1)
        (plan.dynamic ++ (if complete then plan.vdynamic else [])).forM fun q => do setDyn (← subLoc loc q) none
        setStateAt loc .destructed
    | _ => pure ()

/-- [conv.ptr]/3: a pointer to class `cls` converted to a pointer to its base class at the path of
base-specifiers `n`: the null pointer value stays null; a pointer to an object of the class points to
its base class subobject, through a virtual base class the subobject of the most derived object, for an
object within its lifetime or its period of construction or destruction whose bases derived from the
target have begun their construction ([class.cdtor]/3, `checkVirtualAll`). For the result of a final
overrider with a covariant reference return type (`ptr` false), the base class subobject of the glvalue
([dcl.init.ref]/5, [basic.life]/8: `checkVirtual` at each step through a virtual base class). -/
def upcastPtr (prog : Program) (cls : Lookup.ClassId) (n : List Nat) (p : Ptr) (ptr : Bool := true) : M Ptr := do
  match p, allocOf p, objectPath p with
  | .null, _, _ => pure .null
  | _, some ai, some path => do
    let a ← getAlloc ai
    let L := (← get).layouts
    if L.typeAt a.ty path != .classT cls then
      ub "[conv.ptr]/3, [defns.undefined]" "a pointer that does not point to an object of the derived class converted to a base class"
    else do
      -- to a virtual base class or a base class of one: [conv.ptr]/3, [class.cdtor]/3
      if ptr then
        let tgt := L.typeAt a.ty (L.canon a.ty (path ++ n))
        match tgt with
        | .classT b => if crossesVirtual L cls n then checkVirtualAll { alloc := ai, path := path } cls b else pure ()
        | _ => pure ()
      let l ← stepsTo { alloc := ai, path := path } cls ptr n
      -- [class.cdtor]/1, /3: the object's construction has begun and its destruction has not
      -- completed, and so for its base class subobjects derived from the target (MODEL.md 9.1)
      if !n.isEmpty then
        checkStarted prog { alloc := ai, path := path } cls true
        match L.typeAt a.ty l.path with
        | .classT b => checkDerivedBases { alloc := ai, path := path } cls b
        | _ => pure ()
      pure (ptrTo L a.ty ai l.path)
  -- a pointer past the end of an object: [conv.ptr]/3 defines the result for a pointer to an object of the derived class
  -- only ([defns.undefined]; S46, before a limit)
  | _, _, _ => ub "[conv.ptr]/3, [defns.undefined]" "a pointer past the end of an object converted to a pointer to a base class"

/-- `dynamic_cast` of the pointer `p` to the polymorphic class `cls` to a pointer to class `tgt`, or to cv
void (`none`), by the run-time check ([expr.dynamic.cast]/6 to /10). The null pointer value gives the
null pointer value (/6). Otherwise the pointer points to an object of class `cls` within its lifetime or
its period of construction or destruction (/7, [basic.life]/7), which the record of its dynamic type says
(`readDyn`) and the construction states (MODEL.md 9.1). If the object is in the lattice of an object under
construction or destruction, the innermost (`innermost`), that object is considered the most derived
object, of its constructor's or destructor's class ([class.cdtor]/6), which is what the record holds
(checked); undefined if that object has not completed its mem-initializers for base classes
([class.base.init]/18), if `cls` is not its class or a base class of it ([class.cdtor]/6), or [I] if the
object pointed to is not it or one of its base class subobjects. The record gives the most derived
object and the canonical path of the object pointed to in it (`recordSub`): for `void`, a pointer to
that object (/8); else the result of the run-time check (`DynCast.cast`, /9), formed through the most
derived object (`Layouts.canon`, as `upcastPtr` does), or the null pointer value (/10). -/
def dynCastPtr (prog : Program) (cls : Lookup.ClassId) (tgt : Option Lookup.ClassId) (p : Ptr) (glv : Bool := false) : M Ptr := do
  -- `glv`: the operand is a glvalue, `p` its address (`dynCastRef`); it selects the messages only
  let outside : M Ptr :=
    if glv then ub "[expr.dynamic.cast]/7, [basic.life]/8" "the operand of a dynamic_cast refers to an object outside its lifetime that is not under construction or destruction"
    else ub "[expr.dynamic.cast]/7, [basic.life]/7" "the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction"
  let otherType : M Ptr :=
    if glv then ub "[expr.dynamic.cast]/7" "the operand of a dynamic_cast does not refer to an object of its type"
    else ub "[expr.dynamic.cast]/7" "the operand of a dynamic_cast does not point to an object of its type"
  match p, allocOf p, objectPath p with
  | .null, _, _ => pure .null
  | _, some ai, some path => do
    let a ← getAlloc ai
    let L := (← get).layouts
    if !a.live then outside
    else if L.typeAt a.ty path != .classT cls then otherType
    else
    -- in the constant mode (S56), [expr.const.core]/2: "a dynamic_cast ... on a glvalue that refers to an object whose
    -- dynamic type is constexpr-unknown" (/9; a pointer operand, or an object reached only through a usable pointer value
    -- or reference, S50's [I] `dynUnknownVia`, a stop)
    if let some named ← dynUnknownAt ai then notConst (if glv && named then .dynUnknown else .dynUnknownVia)
    let l : Loc := { alloc := ai, path := path }
    -- S74: an object whose lifetime a reuse of its storage, an explicit destructor call or a placement new-expression's exception
    -- ended (`Alloc.ended`; [basic.life]/7, /8: "used as the operand of a dynamic_cast"), or a subobject of a partly reused one
    -- (`partlyStop`); before S74 only the construction states were read, so after a reuse (S69) the cast read the old record
    match endedCase a path with
    | some true => partlyStop
    | some false => outside
    | none =>
    match stateOf L a path with
    | some .unconstructed | some .destructed => outside
    | _ =>
    match ← readDyn l with
    | none => outside
    | some (d, _, q, o) => do
      let root := latticeRoot L a.ty path
      match ← innermost L a (← withBases { l with path := root }) with
      | some (x, xc, st) =>
        if st == .started then
          ub "[class.base.init]/18" "a dynamic_cast performed before the mem-initializers for base classes have completed"
        else if !derivesFrom L 1000 xc cls then
          if glv then ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not the constructor's or destructor's own class or one of its bases"
          else ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases"
        else if !(← isBaseOrSelf x xc l) then
          ub "[class.cdtor]/6" "the operand of a dynamic_cast refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it"
        else if d != xc || o != x.path then
          stop (.internal "a record of the dynamic type that does not hold the object under construction or destruction")
        else pure ()
      | none =>
        if o != root then stop (.internal "a record of the dynamic type that does not hold the most derived object")
        else pure ()
      match recordSub q (L.recordPath 1000 cls) with
      | some (.inl sub) =>
        if L.canon a.ty (o ++ sub) != path then
          stop (.internal "a record of the dynamic type that does not belong to the object")
        else match tgt with
          | none => pure (ptrTo L a.ty ai o)
          | some c =>
            let tables (k : Lookup.ClassId) : Option DynCast.DynClass := prog.dynClasses.find? (·.cls == k)
            match tables d with
            | some m => match DynCast.cast tables m sub c with
              | some rp => pure (ptrTo L a.ty ai (L.canon a.ty (o ++ rp)))
              | none => pure .null
            | none => stop (.internal "no table of a polymorphic class")
      | _ => stop (.internal "a record of the dynamic type that does not belong to the object")
  | _, _, _ => otherType

/-- [expr.dynamic.cast]/7 to /10 for a glvalue operand, at its address `p`: the run-time check of
`dynCastPtr` on it (`Formal/DynCast.lean`: `dynCastRef_ptr`), `none` for its failure, the null pointer value,
which a glvalue's address never is ([expr.unary.op]/1: an indirection through the null pointer value is
undefined). -/
def dynCastRef (prog : Program) (cls tgt : Lookup.ClassId) (p : Ptr) : M (Option Ptr) :=
  match p with
  | .null => ub "[expr.unary.op]/1, [expr.dynamic.cast]/7" "the operand of a dynamic_cast does not refer to an object"
  | _ => do
    let q ← dynCastPtr prog cls (some tgt) p true
    pure (match q with | .null => none | _ => some q)

/-- The `type_info` object of type `t` ([expr.typeid]/1): the object of the program's table that semantic
analysis decided for it (`Program.typeInfos`, `Obj.typeInfo`), allocated at the program's start. -/
def typeInfoLoc (prog : Program) (t : Ty) : M Loc := do
  -- S56: in the constant mode, the evaluation's object of the type (`constTypeInfo`)
  if ← inConst then return ← constTypeInfo t
  match prog.typeInfos.findIdx? (·.1 == t) with
  | some k => match (← get).globals.lookup (.typeInfo k) with
    | some a => pure { alloc := a, path := [] }
    | none => stop (.internal "a type_info object without its allocation")
  | none => stop (.internal "no type_info object of the type")

/-- `typeid` of a glvalue of the polymorphic class `cls` at the address `p` ([expr.typeid]/4): the class of
the most derived object the glvalue refers to, which the record of its dynamic type gives (`readDyn`). As
for `dynamic_cast` (`dynCastPtr`): the glvalue refers to an object of its class ([expr.typeid]/4: "the
most derived object to which the glvalue refers"; undefined otherwise) within its lifetime or its period
of construction or destruction ([basic.life]/8's bullet "the operand of typeid"); in the lattice of an
object under construction or destruction, the innermost (`innermost`), the constructor's or destructor's
class, which the record holds (checked; [class.cdtor]/5), undefined if that object has not completed its
mem-initializers for base classes ([class.base.init]/18), if `cls` is neither its class nor one of its
bases ([class.cdtor]/5), or [I] if the object referred to is not it or one of its base class subobjects
(MODEL.md 9.1, as S22's /6). -/
def typeidClass (cls : Lookup.ClassId) (p : Ptr) : M Lookup.ClassId := do
  let outside : M Lookup.ClassId :=
    ub "[expr.typeid]/4, [basic.life]/8" "the operand of typeid refers to an object outside its lifetime that is not under construction or destruction"
  let otherType : M Lookup.ClassId :=
    ub "[expr.typeid]/4" "the operand of typeid does not refer to an object of its type"
  match p, allocOf p, objectPath p with
  | .null, _, _ => ub "[expr.unary.op]/1" "the operand of typeid does not refer to an object"
  | _, some ai, some path => do
    let a ← getAlloc ai
    let L := (← get).layouts
    if !a.live then outside
    else if L.typeAt a.ty path != .classT cls then otherType
    else
    -- in the constant mode (S56), [expr.const.core]/2: "a ... typeid expression on a glvalue that refers to an object whose
    -- dynamic type is constexpr-unknown" (as for `dynCastPtr`)
    if let some named ← dynUnknownAt ai then notConst (if named then .dynUnknown else .dynUnknownVia)
    let l : Loc := { alloc := ai, path := path }
    -- S74: as `dynCastPtr` ([basic.life]/8: "the operand of typeid")
    match endedCase a path with
    | some true => partlyStop
    | some false => outside
    | none =>
    match stateOf L a path with
    | some .unconstructed | some .destructed => outside
    | _ =>
    match ← readDyn l with
    | none => outside
    | some (d, _, _, o) => do
      let root := latticeRoot L a.ty path
      match ← innermost L a (← withBases { l with path := root }) with
      | some (x, xc, st) =>
        if st == .started then
          ub "[class.base.init]/18" "a typeid performed before the mem-initializers for base classes have completed"
        else if !derivesFrom L 1000 xc cls then
          ub "[class.cdtor]/5" "the operand of typeid refers to the object under construction or destruction and its static type is neither the constructor's or destructor's class nor one of its bases"
        else if !(← isBaseOrSelf x xc l) then
          ub "[class.cdtor]/5" "the operand of typeid refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it"
        else if d != xc || o != x.path then
          stop (.internal "a record of the dynamic type that does not hold the object under construction or destruction")
        else pure d
      | none =>
        if o != root then stop (.internal "a record of the dynamic type that does not hold the most derived object")
        else pure d
  | _, _, _ => otherType

def evalL (fuel : Nat) (c : Ctx) (e : TExpr) : M Loc :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    match e with
    | .var id global => do
      if global then
        match (← get).globals.lookup id with
        | some a => pure { alloc := a, path := [] }
        | none => if ← inConst then outsideVar id true true else stop (.internal "unknown global")
      else
        match c.frame.locals.lookup id with
        | some a => pure { alloc := a, path := [] }
        -- in the constant mode, a variable of the block whose expression is evaluated, outside the evaluation (S52);
        -- otherwise only a reference whose declaration has not run yet: named in the initializer of the
        -- temporary it binds, which runs first ([class.temporary]/6), before its own lifetime begins
        -- ([basic.life]/3, /5; MODEL.md 9.1)
        | none => if ← inConst then outsideVar id false true else ub "[basic.life]/3, /5" "a reference used before its initialization is complete"
    -- [expr.typeid]/1, /5 to /7: the object semantic analysis decided for the type
    | .typeInfo t => typeInfoLoc c.prog t
    | .strLit b units k => do
      -- [lex.string]/9: in the constant mode, each evaluation of the string-literal its own object (S53, `constStr`):
      -- whether two evaluations give one is what [expr.const.core]/2's bullet on potentially non-unique objects is about;
      -- (S54) a folded one of a recorded evaluation `k` is that evaluation's object
      if ← inConst then return { alloc := ← constStr c.target b units false k, path := [] }
      -- [lex.string]/9: a string literal object has static storage duration; whether equal
      -- literals share an object is unspecified. Policy: they do.
      match (← get).strings.find? (fun (b', u, _) => b' == b && u == units) with
      | some (_, _, a) => pure { alloc := a, path := [] }
      | none => do
        let a ← alloc (.array true (.basic b) units.length) (Array.replicate units.length none)
        let al ← getAlloc a
        let cells := (units.map fun u => some (Val.int (convertInt c.target b (Int.ofNat u)))).toArray
        -- [lex.string]/1: an array of const elements, a const object ([dcl.type.cv]/4)
        modify fun s => { s with allocs := s.allocs.set! a { al with cells := cells, const := true },
                                 strings := (b, units, a) :: s.strings }
        pure { alloc := a, path := [] }
    | .deref p => do
      let v ← evalR fuel c p
      derefPtr (← asPtr v)
    | .refGlv p => do
      -- [dcl.ref]/6's note (S54): no indirection, so no check of the object's storage (`refLoc`); before S54 `derefPtr`,
      -- which called a reference to an object whose storage had ended undefined where nothing accessed it
      let v ← evalR fuel c p
      refLoc (← asPtr v)
    | .temp ty e => do
      -- [conv.rval]: the prvalue initializes the temporary, its result object
      let a ← alloc ty (noCells (← get).layouts ty)
      -- one whose initialization an exception leaves is not constructed, and is not destroyed
      match ← attempt (initSub fuel c { alloc := a, path := [] } e) with
      | .ok _ => pure ()
      | .error x => do
        if unwinds c.depth x then kill [a]
        throw x
      -- [class.temporary]/11: temporaries are destroyed in the reverse order of their
      -- initialization, so one is listed once its initialization is complete
      modify fun s => { s with temps := a :: s.temps, ctemps := if s.cmode.isSome then a :: s.ctemps else s.ctemps }
      pure { alloc := a, path := [] }
    | .extend tmp g ty e => do
      -- [class.temporary]/6: the temporary a reference extends, created here as `temp` (zero-initialized first with
      -- static storage duration, as the variable of its own it was before S43), owned by the declaration of the
      -- reference instead of the full-expression (`State.extended`)
      let L := (← get).layouts
      let a ← alloc ty (if g then zeroCells L ty else noCells L ty)
      match ← attempt (initSub fuel c { alloc := a, path := [] } e) with
      | .ok _ => pure ()
      | .error x => do
        if unwinds c.depth x then kill [a]
        throw x
      -- [dcl.type.cv]/4: a const object from the end of its initialization
      markConst c.prog (.temp tmp) a
      modify fun s => { s with extended := a :: s.extended, cextends := if s.cmode.isSome then a :: s.cextends else s.cextends,
                               staticTemps := if g then (.temp tmp, a) :: s.staticTemps else s.staticTemps }
      pure { alloc := a, path := [] }
    | .constObj e => do
      -- [dcl.type.cv]/4: a temporary that is a const object, from the end of its initialization
      let l ← evalL fuel c e
      setConst l.alloc
      pure l
    | .activate ds x => do
      -- [class.union.general]/5: after the value computation of the operands and before the
      -- assignment, the union members the left operand nominates are created where they are
      -- not active, the outermost first
      let loc ← evalL fuel c x
      let n := loc.path.length
      for d in ds.reverse do
        if d < n then setActive loc.alloc (loc.path.take (n - 1 - d)) (loc.path.getD (n - 1 - d) 0)
      pure loc
    | .member cls k obj => do
      let loc ← evalL fuel c obj
      memberStep c.prog loc cls k
    | .base cls k obj => do
      -- [dcl.init.ref]/5: the base class subobject of the object, which need not be within its
      -- lifetime ([basic.life]/8)
      let loc ← resolveAt (← evalL fuel c obj) (.classT cls)
      let a ← getAlloc loc.alloc
      if (← get).layouts.typeAt a.ty loc.path != .classT cls then
        ub "[dcl.init.ref]/5, [defns.undefined]" "the base class subobject of a glvalue that does not designate an object of the derived class"
      else stepChecked c.prog loc cls k
    | .memAccess cls obj mp => do
      -- [expr.mptr.oper]/4: E1 is sequenced before E2
      let loc ← evalL fuel c obj
      let mp ← asMemPtr (← evalR fuel c mp)
      let loc ← resolveAt loc (.classT cls)
      let a ← liveAlloc loc.alloc
      -- /4: an object of another type; /6: the null member pointer value
      if (← get).layouts.typeAt a.ty loc.path != .classT cls then
        ub "[expr.mptr.oper]/4" "a pointer to member applied to an object of another type"
      else match mp with
        | none => ub "[expr.mptr.oper]/6" "a pointer to member that is the null member pointer value"
        -- the subobject the value selects (`MemPtr.apply`): for a member of an anonymous union member,
        -- through that union, whose active member an access checks as for `E1.E2`
        | some v => match MemPtr.apply (← get).layouts a.ty loc.path v, MemPtr.origin (← get).layouts a.ty loc.path v with
          | some path, some o => do
            -- [class.cdtor]/1, /3 (MODEL.md 14 [I]): the steps from the object the value applies to,
            -- checked as `E1.B::m`'s; the subobject is `apply`'s (`apply_origin`)
            checkMemPtrPath c.prog { loc with path := o } (if v.up.isEmpty then cls else v.cls) (v.down ++ v.member)
            pure { loc with path := path }
          -- /4: after a cast to a base class, an object that is not that base class subobject of an
          -- object of the member's class
          | _, _ => ub "[expr.mptr.oper]/4" "a pointer to member applied to an object whose most derived object does not contain the member"
    | .assign ty l r => do
      -- [expr.assign]/1: the right operand is sequenced before the left operand
      -- S72: an indeterminate or erroneous value of an unsigned ordinary character type replaces the left operand's where
      -- semantic analysis marked the right operand ([basic.indet]/2, `TExpr.ucharValue`)
      let v ← evalR fuel c r
      let loc ← evalL fuel c l
      writeAt loc ty v
      pure loc
    | .compound ty l r nv => do
      let rv ← evalR fuel c r
      let loc ← evalL fuel c l
      let old ← readAt loc ty
      let v ← evalR fuel { c with old := old, rhs := rv } nv
      writeAt loc ty v
      pure loc
    | .cond _ cnd a b => do
      let cv ← asInt (← evalR fuel c cnd)
      evalL fuel c (if cv != 0 then a else b)
    | .comma a b => do
      evalDiscard fuel c a
      evalL fuel c b
    -- [except.handle]/15: the exception object, or its base class subobject the handler is of
    | .caught =>
      match c.caught with
      | some (a, .base n) => do
        match (← getAlloc a).ty with
        | .classT d => derefPtr (← upcastPtr c.prog d n (← addrOf { alloc := a, path := [] }))
        | _ => stop (.internal "a base class subobject of an exception object not of class type")
      | some (a, _) => pure { alloc := a, path := [] }
      | none => stop (.internal "the exception object outside the initialization of a handler's variable")
    -- an operand of `?:` that is a throw-expression ([expr.cond]/2): it does not complete
    | .throwE .. | .rethrow => do
      let _ ← evalR fuel c e
      stop (.internal "a throw-expression that completed")
    | _ => stop (.internal "not an lvalue")

def evalDiscard (fuel : Nat) (c : Ctx) (e : TExpr) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    if isLvalue e then do
      let _ ← evalL fuel c e
    else do
      let _ ← evalR fuel c e

/-- The parameters of a call, each a new object initialized with its argument ([expr.call]/7),
in the order of `items`; the objects in that order. -/
def initParams (fuel : Nat) (c : Ctx) (items : List ((Ty × Bool) × TExpr)) (acc : List Nat) : M (List Nat) :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    match items with
    | ((ty, atEnd), a) :: items => do
      let p ← alloc ty (noCells (← get).layouts ty)
      -- S81: a function parameter has automatic storage duration ([basic.stc.auto]/1): erroneous bytes ([basic.indet]/1)
      let pl ← getAlloc p
      modify fun s => { s with allocs := s.allocs.set! p { pl with pad := .err } }
      -- [class.temporary]/6: the temporaries its initialization extends (`TExpr.extend`, its reference members',
      -- S45) are the parameter's, newest first
      let outer := (← get).extended
      modify fun s => { s with extended := [] }
      let r ← attempt (initSub fuel c { alloc := p, path := [] } a)
      let ext := (← get).extended
      modify fun s => { s with extended := outer }
      -- a parameter whose initialization an exception leaves is not constructed, and the temporaries its
      -- initialization extended are destroyed, as a reference variable's are ([except.ctor]/3); those before it
      -- that the function would destroy when it exits end now, each with its own ([expr.call]/7)
      match r with
      | .ok _ => pure ()
      | .error x => do
        -- (those destroyed at the end of the full-expression are its temporaries already, with theirs)
        if unwinds c.depth x then do
          let ts := (← get).temps
          kill [p]
          if !ext.isEmpty then destroyAll fuel c ext
          unwindParams (acc.filter (!ts.contains ·))
        throw x
      -- [expr.call]/7, implementation-defined, decided by semantic analysis (`paramAtEnd`): a
      -- parameter destroyed at the end of the full-expression of the call is one of its
      -- temporaries; the others end when the function exits. Either way in the reverse order of
      -- construction, each just before the temporaries its initialization extended ([class.temporary]/11:
      -- created before it, its initialization completing after theirs)
      if atEnd then modify fun s => { s with temps := p :: ext ++ s.temps }
      else modify fun s => { s with ownedBy := (p, ext) :: s.ownedBy, paramPos := (p, s.temps.length) :: s.paramPos }
      initParams fuel c items (p :: acc)
    | [] => pure acc.reverse

/-- The parameters of a call of `f` initialized with the arguments, in the order semantic analysis
recorded: [expr.call]/8, the initializations are indeterminately sequenced. The objects in the
order of the parameters. -/
def evalParams (fuel : Nat) (c : Ctx) (o : Seq) (f : TFun) (args : List TExpr) : M (List Nat) :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let made ← initParams fuel c (← inOrder o (((f.params.map (·.2)).zip (← paramEnds f)).zip args)) []
    inOrder o made

/-- The values of the arguments of a call of an external function, in the order semantic analysis
recorded ([expr.call]/8); the values in the order of the arguments. -/
def evalArgs (fuel : Nat) (c : Ctx) (o : Seq) (args : List TExpr) : M (List Val) :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let vs ← (← inOrder o args).mapM (evalR fuel c)
    inOrder o vs

def evalR (fuel : Nat) (c : Ctx) (e : TExpr) : M Val :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    let t := c.target
    match e with
    | .intLit _ v => pure (.int v)
    | .floatLit _ v => pure (.int (Int.ofNat v))
    | .nullPtr => pure (.ptr .null)
    | .memPtr p => pure (.memPtr p)
    -- [expr.eq]/5: the comparison semantic analysis chose (`memPtrEq`)
    | .memPtrCmp ne n a b o => do
      let (x, y) ← unsequenced o (do asMemPtr (← evalR fuel c a)) (do asMemPtr (← evalR fuel c b))
      match memPtrEq (← get).layouts n x y with
      | some r => pure (.int (if r != ne then 1 else 0))
      | none => stop (.unspecified "comparison of pointers to members of two classes neither of which is a base class of the other [expr.eq]/5")
    -- [conv.mem]/2: to a pointer to member of a derived class; the null member pointer value stays null
    | .memPtrConv d p e => do
      match ← asMemPtr (← evalR fuel c e) with
      | none => pure (.memPtr none)
      | some v => match MemPtr.toDerived (← get).layouts d p v with
        | some v => pure (.memPtr (some v))
        | none => ub "[conv.mem]/2" "a pointer to member converted to a class that neither contains its member nor is a base class of the class containing it, per subobject"
    -- [expr.static.cast]/11: to a pointer to member of a base class
    | .memPtrCast _ p e => do
      match ← asMemPtr (← evalR fuel c e) with
      | none => pure (.memPtr none)
      | some v => match MemPtr.toBase p v with
        | some v => pure (.memPtr (some v))
        | none => ub "[expr.static.cast]/11" "a pointer to member cast to a base class that neither contains its member nor is a base class of the class containing it, per subobject"
    | .old => pure c.old
    | .rhs => pure c.rhs
    | .load ty l => do
      let loc ← evalL fuel c l
      readAt loc ty
    -- S72: an evaluation where [basic.indet]/2 lets an indeterminate or erroneous value of an unsigned ordinary character
    -- type be produced: a read (`readCarry`), a call (`invoke`, whose value is not checked as an unmarked call's is), the
    -- handler's initialization from the exception object
    | .ucharValue e =>
      match e with
      | .load ty l => do readCarry (← evalL fuel c l) ty
      | .call .. | .mcall .. | .callPtr .. => invoke fuel c e none
      | .caughtValue ty => evalCaught fuel c ty true
      | e => evalR fuel c e
    -- S73: [conv.array]/1 against the operand's array type (`decayAt`)
    | .decay ty l => do pure (.ptr (← decayAt (← evalL fuel c l) ty))
    | .build .. | .ctor .. | .inherit .. => noResult
    -- S62: a placement new-expression whose allocation function is operator new(std::size_t, void*) ([expr.new]/19)
    | .placementNew ty cq pl zero inits _ _ => do
      -- [expr.call]/8: the placement argument is evaluated before the allocation function is invoked; /25: the invocation
      -- before the new-initializer's evaluations. [new.delete.placement]/2, /3: it returns its argument and performs no other
      -- action, performed by the machine itself (/1: the non-allocating forms are not displaced; DESIGN.md component 7)
      let pv ← asPtr (← evalR fuel c pl)
      -- [expr.new]/22: "If the allocation function is a non-allocating form that returns null, the behavior is undefined"
      if pv == .null then
        return ← ub "[expr.new]/22" "the non-allocating form operator new(std::size_t, void*) returns the null pointer value it is given"
      -- S68: the start of storage reused for an object of another type; an implicitly created array's first element
      -- S70: the start of a non-allocating call's region before the choice, the empty set (`commitView`)
      let pv ← implicitPlaceArg (← commitView (← canonStart pv)) ty
      -- S67: the first object in storage an allocation function call returned that holds none (`placeFirst`); S68: or anew,
      -- the object there of another type having ended its lifetime (`reuseAnew`)
      let first ← placeFirst pv ty
      let first ← if first.isSome then pure first else reuseAnew pv ty
      let loc ← match first with
        | some l => pure l
        -- S69: an object of another type or at an offset in an object's storage (`placeRegion`); otherwise S62's target, the
        -- objects of the other allocations of its storage root whose storage it reuses ending (`endOthers`)
        | none => placeOrRegion pv ty false (placeTarget pv ty)
      -- a const object as a subobject: whether the member's object is then a const object ([basic.type.qualifier]/1) is
      -- not modelled
      if cq && loc.path != [] then
        return ← stop (.notYet "a placement new-expression creating a const object in the storage of a subobject is not in the reference yet")
      -- [basic.life]/2: the storage is reused before the new-initializer is evaluated
      reuseAt loc ty
      let before ← get
      -- /24: the initialization, its subobjects known to be initialized destroyed if it ends by an exception
      -- ([except.ctor]/3), each of its full-expressions of its own as a declaration's (`fullItems`)
      -- zero-initialization first ([dcl.init.general]/9) keeps the cells' marks (`Alloc.indet`): until the initialization
      -- writes a cell, a read of it reads the old object, whose lifetime has ended, or the new one before its lifetime
      -- begins ([basic.life]/2's example `new(&x) S(x.m)`, /10: "once the lifetime of the new object has started"), which
      -- is undefined; the marks of the cells it does not write go once it is complete
      let r ← attempt (initKnown fuel c (do
        if zero then
          let a ← getAlloc loc.alloc
          let L := (← get).layouts
          let a' := { a with cells := place a.cells (L.cellIndex a.ty loc.path) (.obj (zeroList L 1000 ty) none) }
          modify fun s => { s with allocs := s.allocs.set! loc.alloc a' }
        (fullItems 1000000 inits).forM fun item => do
          initList fuel c loc item
          modify fun s => { s with reads := before.reads, writes := before.writes }))
      match r with
      | .ok _ => pure ()
      | .error x => do
        -- /27: the deallocation function called (no action), the storage without an object; S67: storage an allocation
        -- function call returned that held none before holds none again
        if unwinds c.depth x then
          if first.isSome then emptyAgain loc.alloc else vacate loc
        throw x
      -- the new object's writes: its cells, a side effect of the new-expression ([intro.execution]/10)
      let L := (← get).layouts
      let a ← getAlloc loc.alloc
      let i := L.cellIndex a.ty loc.path
      if zero then
        let n := L.cellCount ty
        modify fun s => { s with allocs := s.allocs.set! loc.alloc { a with indet := a.indet.filter fun j => !(i ≤ j && j < i + n) } }
      modify fun s => { s with reads := before.reads,
                               writes := (List.range (L.cellCount ty)).map (fun j => (loc.alloc, location L a.ty (i + j))) ++ before.writes }
      -- [expr.new]/1's note: a const complete object, from the end of its initialization ([dcl.type.cv]/4); a const
      -- subobject stops in `placeTarget`'s caller (semantic analysis gives none)
      if cq then
        if loc.path == [] then
          let a ← getAlloc loc.alloc
          modify fun s => { s with allocs := s.allocs.set! loc.alloc { a with const := true, constNew := true } }
      -- /11: a pointer to the object created
      pure (.ptr (← addrOf loc))
    -- S67: a call of a replaceable global allocation or deallocation function by its operator-function-id ([expr.call],
    -- [over.call.func]), performed by the machine (DESIGN.md components 1 and 7)
    | .allocCall isNew isArr ps _ args o => do
      -- S70: the non-allocating forms, constexpr ([new.syn]); a call of one of them is not a placement new-expression's
      -- invocation (S62's `.placementNew`), but one by its operator-function-id
      let nonAlloc := isNew && ps == Elab.placementParams
      -- [expr.const.core]/2: "an invocation of a non-constexpr function" ([new.delete.single], [new.delete.array])
      if !nonAlloc then
        if ← inConst then notConst .call
      -- [expr.call]/8: the parameters' initializations, indeterminately sequenced, in the order recorded
      let parts := ps.zip args
      let ordered ← if parts.length ≥ 2 then inOrder o parts else pure parts
      let vals : List (Ty × Val) ← ordered.mapM fun (pt, x) => do pure (pt, ← evalR fuel c x)
      let sizeV : Option Nat := (vals.find? (·.1 == .basic .ulong)).bind fun (_, v) => match v with
        | .int x => some x.toNat
        | _ => none
      let alignV ← match vals.find? (fun (pt, _) => match pt with | .enumT _ => true | _ => false) with
        | some (_, .int x) => pure (some x)
        | some _ => stop (.internal "the alignment argument of an allocation or deallocation function")
        | none => pure none
      let nothrow := ps.any fun pt => match pt with | .ref .. => true | _ => false
      if nonAlloc then
        let p ← match vals.find? (·.1 == .ptr false (.basic .void)) with
          | some (_, v) => asPtr v
          | none => stop (.internal "the pointer argument of a non-allocating allocation function")
        return .ptr (← nonAllocCall (sizeV.getD 0) p isArr)
      if isNew then
        -- [new.delete.general]/1: an alignment argument that is not a valid alignment value (DESIGN.md component 1)
        if let some x := alignV then
          if !validAlignment x then
            ub "[new.delete.general]/1" "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)"
        let n := sizeV.getD 0
        if n > maxObjectSize then
          stop (.limit s!"a call of {if isArr then "operator new[]" else "operator new"} requesting {n} bytes, beyond the implementation-defined maximum size of an object (DESIGN.md component 1: allocation never fails within the machine's capacity)")
        -- [new.delete.single]/1 to /3, /5 to /7, [new.delete.array]/1 to /7: storage of a new allocation of `n` bytes, disjoint
        -- from every other object's ([basic.stc.dynamic.allocation]/2: a value different from every one returned before, also
        -- for a request for zero size), aligned as the policy says (/3, `Alloc.storageAlign`), never failing (DESIGN.md
        -- component 1), holding no object (`Alloc.noObj`); its pointer to "a suitable created object" ([intro.object]/16) is
        -- the allocation's start, whose objects are not chosen (MODEL.md 9.1's S67 [D], 9.4)
        let a ← allocStorage n isArr (alignV.map Int.toNat)
        pure (.ptr (.whole a [] false))
      else
        let p ← match vals.find? (·.1 == .ptr false (.basic .void)) with
          | some (_, v) => asPtr v
          | none => stop (.internal "the pointer argument of a deallocation function")
        deallocCall c.prog isArr p sizeV (alignV.map Int.toNat) nothrow
        pure .void
    -- S63: a non-placement new-expression whose allocation function is operator new(std::size_t) ([expr.new]/20)
    | .newObj ty cq zero inits _ da alE ntE o => do
      -- S65: the arguments of a replaceable form with a new-placement, in the order recorded ([expr.call]/8): the alignment
      -- value, valid or undefined ([new.delete.general]/1), and the argument of `const std::nothrow_t&`
      let parts := alE.toList.map (true, ·) ++ ntE.toList.map (false, ·)
      let vals : List (Bool × Val) ← (← if parts.length ≥ 2 then inOrder o parts else pure parts).mapM fun (isAl, x) => do
        pure (isAl, ← evalR fuel c x)
      let alignV ← match vals.find? (·.1) with
        | some (_, .int x) =>
          if !validAlignment x then
            ub "[new.delete.general]/1" "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)"
          pure (some x.toNat)
        | some _ => stop (.internal "the alignment argument of an allocation function")
        | none => pure none
      -- /25: the invocation of the allocation function before the new-initializer's evaluations. [new.delete.single]/1 to
      -- /3, performed by the machine (DESIGN.md components 1 and 7: never replaced in the subset, never omitted or combined,
      -- /14, /16, never failing, so std::bad_alloc is never thrown, and a nothrow form, S65, never returns null, so /22's
      -- null result is never reached here): storage of a new allocation, disjoint from every other object's
      -- ([basic.stc.dynamic.allocation]/2), never reused; its bytes indeterminate ([basic.indet]/1: storage for an object
      -- with dynamic storage duration obtained), until the initialization writes them (`Alloc.indet`)
      let L := (← get).layouts
      let n := L.cellCount ty
      let a ← allocRaw ty (noCells L ty)
      let al ← getAlloc a
      -- S81: and its padding bits ([basic.indet]/1)
      modify fun s => { s with allocs := s.allocs.set! a { al with dynamic := true, indet := if zero then [] else List.range n,
                                                                      align := alignV, pad := .indet } }
      let loc : Loc := { alloc := a, path := [] }
      let before ← get
      -- /24: the initialization, its subobjects known to be initialized destroyed if it ends by an exception
      -- ([except.ctor]/3), each of its full-expressions of its own as a declaration's (`fullItems`); a zero-initialization
      -- first ([dcl.init.general]/9) writes every cell of the new storage
      let r ← attempt (initKnown fuel c (do
        if zero then
          let a' ← getAlloc a
          modify fun s => { s with allocs := s.allocs.set! a { a' with cells := place a'.cells 0 (.obj (zeroList L 1000 ty) none) } }
          -- S81: the machine's zero-initialization before an aggregate initialization, which changes no padding state (S87:
          -- before, `trickPad`'s union case, `padMaybeZero`)
        (fullItems 1000000 inits).forM fun item => do
          initList fuel c loc item
          modify fun s => { s with reads := before.reads, writes := before.writes }))
      match r with
      | .ok _ => pure ()
      | .error x => do
        -- /27: the deallocation function /29 selects called ([expr.delete]/9: operator delete(void*, std::size_t)), which
        -- deallocates the storage ([basic.stc.dynamic.deallocation]/5), then the exception goes on; S65: a nothrow form's
        -- matching placement deallocation function /30 ([new.delete.single]/19) likewise; for `operator new(std::size_t,
        -- std::align_val_t)` [expr.delete]/9's has no alignment parameter, so its precondition fails (MODEL.md 14's [I]); S78: for
        -- a type with new-extended alignment [expr.delete]/9's prefers one with an alignment parameter, passed the type's
        -- alignment (/10), whose precondition fails only for an alignment argument the new-placement gave (`deallocAlignWhy`)
        if unwinds c.depth x then
          if ntE.isNone then
            if let some m := deallocAlignWhy excPathMissing "the deallocation function of the new-expression's exception path" da.align alignV then
              ub "[new.delete.single]/11, [structure.specifications]/3.4" m
          kill [a]
        throw x
      -- the cells the initialization did not write keep their indeterminate values
      modify fun s => { s with reads := before.reads,
                               writes := (List.range n).map (fun j => (a, location L ty j)) ++ before.writes }
      -- /1's note: a const object, from the end of its initialization ([dcl.type.cv]/4)
      if cq then setConst a
      -- /11: a pointer to the object created
      pure (.ptr (← addrOf loc))
    -- S64: an array new-expression whose allocation function is operator new[](std::size_t) ([expr.new]/11, /20); S65: or
    -- one of <new>'s other replaceable forms; S66: or the non-allocating form operator new[](std::size_t, void*)
    | .newArray et cq pl bnd m k zero inits rz rest _ da alE ntE o fb => do
      let L := (← get).layouts
      -- S65: the bound and the arguments of a replaceable form with a new-placement, evaluated in the order recorded
      -- ([expr.call]/8): the size argument's bound (0), the alignment value (1), the argument of `const std::nothrow_t&` (2);
      -- S66: the placement argument of the non-allocating form (3)
      let parts := bnd.toList.map (0, ·) ++ alE.toList.map (1, ·) ++ ntE.toList.map (2, ·) ++ pl.toList.map (3, ·)
      let vals : List (Nat × Val) ← (← if parts.length ≥ 2 then inOrder o parts else pure parts).mapM fun (j, x) => do
        pure (j, ← evalR fuel c x)
      -- /8: the bound's value, the allocation function's argument, evaluated before its invocation ([expr.call]/8); invalid
      -- when less than zero before its conversion to std::size_t, when the size of the allocated object would exceed the
      -- implementation-defined maximum ([implimits]; `maxObjectSize`) or when the new-initializer provides initializers
      -- for more elements: no allocation function is called, and the new-expression throws an exception of a type that
      -- would match a handler of type std::bad_array_new_length (`Program.badArrayNewLength`; the allocation function
      -- not non-throwing)
      let n? ← match bnd with
        | none => pure (some m)
        | some _ => do
          let x ← match vals.find? (·.1 == 0), fb with
            | some (_, .int x), none => pure x
            -- S65: a floating-point value judged before its conversion to std::size_t (`FloatArith.boundValue`); a NaN's
            -- conversion is undefined ([conv.fpint]/1)
            | some (_, .int v), some b => match FloatArith.boundValue (b.format c.target) v.toNat with
              | some x => pure x
              | none => ub "[conv.fpint]/1" "the conversion of an array new-expression's bound of a floating-point type whose value is a NaN to std::size_t"
            | _, _ => stop (.internal "the bound of an array new-expression")
          if !newArrayValid x (L.sizeAlign (← get).target et).1 k then
            -- S65: "if the allocation function that would have been called has a non-throwing exception specification, the
            -- value of the new-expression is the null pointer value of the required result type" (/8.2.1): a nothrow form's,
            -- also in the constant mode (no exception: a value, MODEL.md 9.2); S66: the non-allocating form's too, whose
            -- exception specification is non-throwing ([new.delete.placement]/5's `noexcept`; MODEL.md 9.1's S66 [D])
            if nullOnInvalid ntE pl then return .ptr .null
            -- in the constant mode, [expr.const.core]/2: where no definition of std::bad_array_new_length is reachable, "a
            -- ... new-expression that would throw an exception where no definition of the exception type is reachable";
            -- otherwise "a construction of an exception object, unless [it is] destroyed within the evaluation", which a
            -- handler of the evaluation could do (MODEL.md 9.2): within a try block of the evaluation not in the reference
            -- yet, as a throw-expression there (`constThrow`)
            if let some cm := (← get).cmode then
              if !cm.consts.badArrayNewLength then notConst .badArrayNewLengthUnreachable
              if (← get).guards.any (fun g => match g with | .tryB .. => true | _ => false) then
                notConst (.notYet "an array new-expression whose bound is invalid within a try block of the evaluation (slice 4 of the constant evaluation of calls, CLAUDE.md \"Next\")")
              notConst .badArrayNewLength
            match c.prog.badArrayNewLength with
            | some t => do
              let _ ← evalR fuel c t
              stop (.internal "a throw-expression that completed")
            | none => stop (.notYet "the std::bad_array_new_length an array new-expression throws for an invalid bound without the implementation's <new> is not in the reference yet")
          pure (some x.toNat)
      let n := n?.getD m
      -- S65: the alignment value, at the call of the allocation function: valid, or undefined ([new.delete.general]/1)
      let alignV ← match vals.find? (·.1 == 1) with
        | some (_, .int x) =>
          if !validAlignment x then
            ub "[new.delete.general]/1" "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)"
          pure (some x.toNat)
        | some _ => stop (.internal "the alignment argument of an allocation function")
        | none => pure none
      let per := L.cellCount et
      let ty := Ty.array cq et n
      -- S66: the non-allocating form ([new.delete.placement]/5, /6: it returns its placement argument and performs no other
      -- action, performed by the machine itself as S62's): no allocation, no array allocation overhead (/21's example: "except
      -- when referencing the library function operator new[](std::size_t, void*)"; /17), the array object created in place
      -- of the array object whose first element the placement argument points to (`placeArrayTarget`)
      let placed : Option Ptr ← match vals.find? (·.1 == 3) with
        | some (_, v) => do pure (some (← asPtr v))
        | none => pure none
      let (a, bp, first) ← match placed with
        | some pv => do
          -- [expr.new]/22: "If the allocation function is a non-allocating form that returns null, the behavior is undefined"
          if pv == .null then
            return ← ub "[expr.new]/22" "the non-allocating form operator new[](std::size_t, void*) returns the null pointer value it is given"
          -- S68: the start of storage reused for an object of another type; S70: of a non-allocating call's region (`commitView`)
          let pv ← commitView (← canonStart pv)
          -- an array of no elements occupies no storage, so it reuses none ([basic.life]/2) and ends no lifetime: the value
          -- of the new-expression is the placement argument (MODEL.md 9.1's S66 [I], docs/UNCLEAR.md); in the constant mode no
          -- object is transparently replaceable by it, so the placement argument cannot point to the first element of one
          -- ([expr.const.core]/2)
          if n == 0 then
            if ← inConst then notConst .placementNew
            let a0 := (allocOf pv).getD 0
            let al0 ← getAlloc a0
            if !al0.live then
              return ← stop (.notYet "an array placement new-expression of no elements whose placement argument points to storage whose duration has ended is not in the reference yet")
            let pt := match pv with
              | .elem _ q _ _ => (match L.typeAt al0.ty q with | .array _ e _ => e | e => e)
              | .whole _ q _ => L.typeAt al0.ty q
              | .null => .basic .void
            if Elab.unqualElem pt != Elab.unqualElem et then
              return ← stop (.notYet "an array placement new-expression of no elements whose placement argument does not point to an object of its element type or into an array of them is not in the reference yet")
            return .ptr pv
          -- S67: the first object in storage an allocation function call returned that holds none (`placeFirst`)
          let firstL ← placeFirst pv ty
          let loc ← match firstL with
            | some l => pure l
            -- S69: as the single-object form's
            | none => placeOrRegion pv ty true (placeArrayTarget pv et n)
          -- as S62's: whether the array object in a subobject's storage is then a const object is not modelled
          if cq && loc.path != [] then
            return ← stop (.notYet "an array placement new-expression creating an array of const elements in the storage of a subobject is not in the reference yet")
          -- [basic.life]/2: the storage is reused before the new-initializer is evaluated: the old array object's elements'
          -- lifetimes end, their destructors not run (/6); a union's array member becomes active ([class.union.general]/6)
          reuseAt loc ty
          pure (loc.alloc, loc.path, firstL.isSome)
        | none => do
          if n * per > newArrayCellLimit then
            stop (.limit s!"an array new-expression's array object of {n} elements, {n * per} scalars, exceeds the machine's capacity of {newArrayCellLimit} (DESIGN.md component 1)")
          -- [new.delete.array]/1 to /3 as [new.delete.single]'s (S63), performed by the machine: storage of a new allocation,
          -- never reused, for the array object "array of n T" ([expr.new]/11), without array allocation overhead (/21's x,
          -- not observable in the subset: DESIGN.md component 1); its bytes indeterminate until the initialization writes them
          let a ← allocRaw ty (noCells L ty)
          let al ← getAlloc a
          -- S75: the policy's array allocation overhead before the array object (`Alloc.cookie`, `storageBaseAlign`)
          let ck := arrayCookie c.prog L (← get).target et
          modify fun s => { s with allocs := s.allocs.set! a { al with dynamic := true, arrayNew := true, indet := List.range (n * per),
                                                                          align := alignV, cookie := ck, pad := .indet } }
          pure (a, [], false)
      let aty := (← getAlloc a).ty
      -- the cell of the array object's first scalar (0 for an allocation of its own)
      let i0 := L.cellIndex aty bp
      let loc : Loc := { alloc := a, path := bp }
      let before ← get
      -- the cells of the elements from `i` to `j`, zero-initialized ([dcl.init.general]/5)
      let zeroElems (i j : Nat) : M Unit := do
        let a' ← getAlloc a
        let z := (zeroList L 1000 (.array cq et (j - i)))
        let ind := a'.indet.filter fun x => !(i0 + i * per ≤ x && x < i0 + j * per)
        modify fun s => { s with allocs := s.allocs.set! a { a' with cells := place a'.cells (i0 + i * per) (.obj z none), indet := ind } }
        -- S81: a zero step of the machine; S83: it stands for the elements' aggregate initialization, a value-initialization's
        -- zero-initialization being marked (`TExpr.padding true`), so it changes no padding state (S87: before, `trickPad`'s
        -- union case, `padMaybeZero`)
      -- /24: the initialization; the elements the new-initializer provides for first, then each other one as /9's hypothetical
      -- element, each known to be initialized once complete, the completed ones destroyed in the reverse order of their
      -- construction if it ends by an exception ([except.ctor]/3)
      let r ← attempt (initKnown fuel c (do
        if zero then zeroElems 0 k
        (fullItems 1000000 inits).forM fun item => do
          initList fuel c loc item
          modify fun s => { s with reads := before.reads, writes := before.writes }
        -- the later elements, whose construction by constructors has not begun until theirs ([class.cdtor]/1, MODEL.md 9.1)
        let ru := Elab.declUnconstructed rest
        if !ru.isEmpty then
          for j in List.range' k (n - k) do
            ru.forM fun q => do setStateAt (← subLoc { alloc := a, path := bp ++ [j] } q) .unconstructed
        for j in List.range' k (n - k) do
          if rz then zeroElems j (j + 1)
          (fullItems 1000000 rest).forM fun item => do
            initList fuel c { alloc := a, path := bp ++ [j] } item
            modify fun s => { s with reads := before.reads, writes := before.writes }))
      match r with
      | .ok _ => pure ()
      | .error x => do
        -- /27: the deallocation function /29 selects called, which deallocates the storage, then the exception goes on; S65:
        -- a nothrow form's matching placement one ([new.delete.array]/17), and for `operator new[](std::size_t,
        -- std::align_val_t)` [expr.delete]/9's, without an alignment parameter, whose precondition fails (MODEL.md 14's [I])
        -- S66: for the non-allocating form operator delete[](void*, void*), which performs no action
        -- ([new.delete.placement]/9, /10): the storage holds no object (S62's `vacate`, for the array's elements too:
        -- `vacateArray`, MODEL.md 9.1)
        if unwinds c.depth x then
          -- S67: storage an allocation function call returned that held no object before holds none again
          if first then emptyAgain a
          else if placed.isSome then vacateArray loc ty
          else
            -- S78: as the single-object form's (`deallocAlignWhy`)
            if ntE.isNone then
              if let some m := deallocAlignWhy excPathMissing "the deallocation function of the new-expression's exception path" da.align alignV then
                ub "[new.delete.array]/10, [structure.specifications]/3.4" m
            kill [a]
        throw x
      modify fun s => { s with reads := before.reads,
                               writes := (List.range (n * per)).map (fun j => (a, location L aty (i0 + j))) ++ before.writes }
      -- /1's note: an array of const elements a const object from the end of its initialization ([dcl.type.cv]/4); S66: a
      -- complete one a placement new-expression created as S62's (`Alloc.constNew`)
      if cq then
        if placed.isSome then
          let a' ← getAlloc a
          modify fun s => { s with allocs := s.allocs.set! a { a' with const := true, constNew := true } }
        else setConst a
      -- /11: a pointer to the initial element, or for no element past the end of the array object ([basic.compound]/3)
      pure (.ptr (.elem a bp 0 n))
    -- S64: an array delete expression ([expr.delete])
    | .deleteArray sty _ op da => do
      let p ← asPtr (← evalR fuel c op)
      let cm ← inConst
      -- /5, /6: for the null pointer value no destructor and, by the policy, no deallocation function; in the constant mode
      -- [expr.const.core]/2's bullet (S63's [I], MODEL.md 9.2)
      if p == .null then
        if cm then notConst .deleteStorage
        return .void
      -- /2: "a pointer value that resulted from a previous array new-expression whose allocation function was not a
      -- non-allocating form. If not, the behavior is undefined"; in the constant mode an operand pointing into storage no
      -- new-expression of the evaluation allocated is [expr.const.core]/2's bullet first
      let mismatch {α : Type} : M α :=
        ub "[expr.delete]/2" "an array delete expression whose operand is neither the null pointer value nor the pointer value a previous array new-expression whose allocation function was not a non-allocating form resulted in"
      let a := (allocOf p).getD 0
      let al ← getAlloc a
      -- S69: an array in a region of an object's storage, or one whose storage a reuse took (`deleteArrayReuse`)
      if al.region.isSome || !al.reused.isEmpty then
        if ← deleteArrayReuse a al then mismatch
      if !al.dynamic then
        if cm then notConst .deleteStorage
        mismatch
      -- [new.delete.array]/9: the deallocation function's precondition, as [new.delete.single]/10's
      if !al.live then
        if al.callFreed then
          ub "[new.delete.array]/9, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a call of a deallocation function already deallocated"
        ub "[new.delete.array]/9, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a delete-expression already deallocated"
      if !al.arrayNew then mismatch
      let L := (← get).layouts
      match al.ty, p with
      | .array _ dt n, .elem _ [] 0 m =>
        if m != n then mismatch
        -- /3: "In an array delete expression, if the dynamic type of the object to be deleted is not similar to its static
        -- type, the behavior is undefined": the elements' types
        if unqual dt != unqual sty then
          ub "[expr.delete]/3" "an array delete expression whose static type of the elements is not similar to their dynamic type"
        -- /5: the destructor of each element, "in order of decreasing address (that is, in reverse order of the completion
        -- of their constructor)", with S61's checks ([class.dtor]/18)
        if needsDtor c.prog dt then destroyObj fuel c { alloc := a, path := [] } al.ty
        else checkDestroyEnded c.prog { alloc := a, path := [] }
      | .array _ dt _, .whole _ (0 :: q) false =>
        -- a pointer to a base class subobject of the first element: the static type a base class of the elements' (/3)
        let rec baseChain : List Nat → List Nat → Bool
          | _, [] => true
          | pre, k :: rest => baseStep L dt pre k && baseChain (pre ++ [k]) rest
        if !q.isEmpty && baseChain [] (L.canon dt q) then
          ub "[expr.delete]/3" "an array delete expression whose static type of the elements is not similar to their dynamic type"
        mismatch
      | _, _ => mismatch
      -- S65: [new.delete.array]/10's precondition: the deallocation function [expr.delete]/9 selects has no alignment parameter,
      -- so the storage was returned by an allocation function without one; its size parameter, if any, is passed the size the
      -- allocation function was (/10's other sentence: the array without allocation overhead, DESIGN.md component 1)
      -- S78: [expr.delete]/9's for elements with new-extended alignment has one, passed their alignment (/10; `deallocAlignWhy`)
      if let some msg := deallocAlignWhy "an array delete expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned" "the deallocation function of the array delete expression" da.align al.align then
        ub "[new.delete.array]/10, [structure.specifications]/3.4" msg
      -- /6, /7: operator delete[] called with the value operator new[] returned ([expr.delete]/10), [new.delete.array]/11, /13:
      -- the storage's duration ends ([basic.stc.dynamic.deallocation]/5), and with it the lifetimes of the elements
      kill [a]
      pure .void
    -- S63: a single-object delete expression ([expr.delete])
    | .deleteObj sty dt op d => do
      -- S68: the start of storage reused for an object of another type is the start of what is there now
      let p ← canonStart (← asPtr (← evalR fuel c op))
      let cm ← inConst
      -- /5, /6: for the null pointer value no destructor and, by the policy (DESIGN.md component 1, as Clang and GCC), no
      -- deallocation function; in the constant mode [expr.const.core]/2's bullet: a delete-expression that deallocates no
      -- region of storage ([I], MODEL.md 9.2, docs/UNCLEAR.md)
      if p == .null then
        if cm then notConst .deleteStorage
        return .void
      -- /2: "a pointer value that resulted from a previous non-array new-expression, or a pointer to a base class subobject of
      -- an object created by such a new-expression. If not, the behavior is undefined"; in the constant mode, an operand
      -- pointing into storage no new-expression of the evaluation allocated is [expr.const.core]/2's delete-expression bullet
      -- first (MODEL.md 9.2's S63 [D])
      let mismatch {α : Type} : M α :=
        ub "[expr.delete]/2" "a single-object delete expression whose operand is neither the null pointer value nor a pointer to an object a non-array new-expression created or to a base class subobject of one"
      let a := (allocOf p).getD 0
      let al ← getAlloc a
      -- S69: an object in a region of an object's storage: its storage root decides (`deleteRegion`)
      let rb ← regionBase a
      let rl ← getAlloc rb.1
      if al.region.isSome then
        if ← deleteRegion rl then mismatch
      -- S67: or storage an allocation function call returned (`Alloc.call`) with the object a placement new-expression
      -- created at its start, a pointer value that resulted from a non-array new-expression (MODEL.md 9.1's S67 [I],
      -- docs/UNCLEAR.md); holding no object, whether one is there depends on implicit object creation (a stop)
      if al.region.isNone && !al.dynamic && al.call.isNone then
        if cm then notConst .deleteStorage
        mismatch
      -- S68: holding no object, or the objects implicit object creation created there and no placement new-expression's:
      -- whatever objects implicit object creation created, none is one a new-expression created ([intro.object]/16: the
      -- call's, not a new-expression's); holding an array implicit object creation created, its first element may be the
      -- object a placement new-expression created, whether the array was needed implicit object creation's choice (a stop)
      if al.noObj && al.live then
        ub "[expr.delete]/2" "a single-object delete expression whose operand points into storage an allocation function call returned, to no object a new-expression created: whatever objects implicit object creation created there ([intro.object]/13, /16), the pointer value did not result from a new-expression"
      -- S71 (MODEL.md 9.4's S71 [I]): holding an array implicit object creation created, the operand pointing to its first element
      -- (the storage's start) that a placement new-expression created (`Alloc.placedFirst`): the object that new-expression created,
      -- under every member of `K` (the new object is that element, [intro.object]/2, or transparently replaces the single object
      -- created there, [basic.life]/9, /10), and every member gives the same destructor call and deallocation (the block's start,
      -- the deleted object's size), so it is deleted as S67's object at the start (`viaElem`); the first element implicit object
      -- creation created, or a pointer elsewhere in the storage, under every member undefined ([expr.delete]/2: no new-expression
      -- gave the value; or [new.delete.single]/10: not the block's start)
      let viaElem : Bool ← if al.implicit && al.live then do
          let first := match p with
            | .whole _ [] false => true
            | .elem _ [] 0 _ => true
            | _ => false
          if !first then
            ub "[expr.delete]/2, [new.delete.single]/10" "a single-object delete expression whose operand points into storage an allocation function call returned, not to its start, where implicit object creation created objects: whatever objects it created, the operand is not a pointer value a new-expression resulted in, or the deallocation function is not passed the start of the block"
          if !al.placedFirst then
            ub "[expr.delete]/2" "a single-object delete expression whose operand points to the object implicit object creation created at the start of storage an allocation function call returned: whatever objects it created there ([intro.object]/13, /16), none is one a new-expression created"
          let et := match al.ty with | .array _ e _ => e | e => e
          if unqual et != unqual sty then
            stop (.notYet "a delete-expression whose static type is not the type of the object a placement new-expression created at the start of storage whose objects implicit object creation created is not in the reference yet")
          pure true
        else pure false
      -- [new.delete.single]/10: the deallocation function's precondition, a block of memory allocated by operator
      -- new(std::size_t) "which has not been invalidated by an intervening call to operator delete" ([structure.specifications]/3.4)
      if !al.live then
        if al.callFreed then
          ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a call of a deallocation function already deallocated"
        ub "[new.delete.single]/10, [structure.specifications]/3.4" "a delete-expression whose operand points into storage a delete-expression already deallocated"
      -- S64: the array object or an element of one an array new-expression created
      if al.arrayNew then
        ub "[expr.delete]/2" "a single-object delete expression whose operand is a pointer value that resulted from an array new-expression, not from a non-array new-expression"
      let L := (← get).layouts
      let path ← if viaElem then pure [0] else match p with
        | .whole _ q false => pure (L.canon al.ty q)
        | _ => mismatch
      -- the object pointed to: the object created, or one of its base class subobjects (a path of base-specifiers)
      let rec bases : List Nat → List Nat → Bool
        | _, [] => true
        | pre, k :: rest => baseStep L al.ty pre k && bases (pre ++ [k]) rest
      if !viaElem && !bases [] path then mismatch
      -- S69: [basic.life]/7's delete-expression bullet for an object whose storage a reuse took (`deleteReused`)
      deleteReused al path
      -- /3: "if the static type of the object to be deleted is not similar to its dynamic type ..., the static type shall be a
      -- base class of the dynamic type of the object to be deleted and the static type shall have a virtual destructor or the
      -- behavior is undefined"; the object at the path is of the static type (`fromVoid` keeps no other in the subset, else a stop)
      if unqual (L.typeAt al.ty path) != unqual sty then
        stop (.notYet "a delete-expression whose operand points to an object of another type than its static type is not in the reference yet")
      let virt := match dt with | some (_, _, some _) => true | _ => false
      if path != [] && !viaElem && !virt then
        ub "[expr.delete]/3" "a single-object delete expression whose static type is not similar to the dynamic type of the object to be deleted, and has no virtual destructor"
      let loc : Loc := { alloc := a, path := path }
      -- /5: the destructor invoked, [class.dtor]/16's call: for a virtual destructor the final overrider of the dynamic type's
      -- (/10: the deleted object the most derived one), with the member-call checks ([class.dtor]/18, [basic.life]/7)
      match dt with
      | none => pure ()
      | some (cls, f0, vc) =>
        if endedAlong al path || (match stateOf L al path with
            | some .startedDestructing | some .destructingBases | some .destructed => true
            | _ => false) then
          ub "[class.dtor]/18" "a destructor invoked for an object whose lifetime has ended"
        checkLifetimeCall loc
        let tl ← match vc with
          | none => pure loc
          | some v => do
            match ← readDyn loc with
            | none => ub "[basic.life]/7" "a member function called for an object outside its lifetime"
            | some (_, .started, _, _) =>
              ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
            | some (d, ph, q, o) => do
              let (_, thisPath, _) ← virtualFinal c.prog L al loc cls f0 v d ph q o
              pure { loc with path := thisPath }
        match L.typeAt al.ty tl.path with
        | .classT k => destroyObj fuel c tl (.classT k) (latticeRoot L al.ty tl.path == tl.path)
        | _ => stop (.internal "the final overrider of a destructor for an object that is not of a class type")
      -- S65: [new.delete.single]/11's precondition: the deallocation function [expr.delete]/9 selects has no alignment
      -- parameter, so the storage was returned by an allocation function without one; its size parameter is passed the size
      -- of the deleted object, the object the allocation function's size was requested for (/3: the most derived one)
      -- S78: for a virtual destructor the deallocation function selected at the point of definition of the dynamic type's
      -- virtual destructor ([expr.delete]/8, [class.dtor]/15: `Program.vdeallocs`), the dynamic type the most derived object's
      -- class (/10: the deleted object); its alignment argument the alignment of that type if it has a std::align_val_t
      -- parameter (`deallocAlignWhy`)
      let da := if virt then
          match L.typeAt al.ty (if viaElem then [0] else []) with
          | .classT k => ((c.prog.vdeallocs.find? (·.1 == k)).map (·.2)).getD d
          | _ => d
        else d
      if let some msg := deallocAlignWhy "a delete-expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned" "the deallocation function of the delete-expression" da.align rl.align then
        ub "[new.delete.single]/11, [structure.specifications]/3.4" msg
      -- S67: storage an allocation function call returned: /6's deallocation function, [expr.delete]/9's operator
      -- delete(void*, std::size_t), called with the value the placement new-expression's allocation function returned (the
      -- block's start, where the deleted object is) and the size of the deleted object ([expr.delete]/10), for which
      -- [new.delete.single]/10, /11's preconditions hold only for storage operator new allocated for that size
      -- S71: the deleted object the implicitly created array's first element (`viaElem`), of the element's size
      deleteSize (if viaElem then { al with ty := L.typeAt al.ty [0] } else al) rl rb.2
      -- /6: the deallocation function called with the value the allocation function returned ([expr.delete]/10: the address
      -- of the deleted object), [new.delete.single]/15: "reclaims the storage allocated by the earlier call to operator new":
      -- the storage's duration ends ([basic.stc.dynamic.deallocation]/5), and with it the lifetime of the object (S69: of the
      -- storage root, with every object in it)
      kill [rb.1]
      pure .void
    | .fromVoid to e => do
      let p ← asPtr (← evalR fuel c e)
      pure (.ptr (← fromVoid t to p))
    | .upcast cls n e => do
      -- S68: the object of the derived class at the start of storage an allocation function call returned
      let p ← startPtrAs (← asPtr (← evalR fuel c e)) (.classT cls) none
      pure (.ptr (← upcastPtr c.prog cls n p))
    | .dynCast cls tgt e => do
      let p ← asPtr (← evalR fuel c e)
      pure (.ptr (← dynCastPtr c.prog cls tgt p))
    -- S75: the operand of a dynamic_cast whose result is the operand, checked (`dynOperand`)
    | .dynCheck cls glv e => do
      let p ← asPtr (← evalR fuel c e)
      pure (.ptr (← dynOperand cls p glv))
    -- [expr.typeid]/4: the type_info object of the dynamic type; /3: the null pointer value as the operand
    -- of `*` throws the exception semantic analysis decided (`Program.badTypeid`)
    | .typeidDyn cls star e => do
      let p ← asPtr (← evalR fuel c e)
      match p, star with
      | .null, true =>
        -- S56: in the constant mode, [expr.const.core]/2's "a construction of an exception object", which no handler
        -- within the evaluation destroys (S50's `NotConstant.badTypeid`; [expr.typeid]/8 makes std::bad_typeid defined)
        if ← inConst then notConst .badTypeid
        match c.prog.badTypeid with
        | some t => do
          let _ ← evalR fuel c t
          stop (.internal "a throw-expression that completed")
        | none => stop (.internal "a typeid of the null pointer value without the exception it throws")
      | _, _ => do
        let d ← typeidClass cls p
        pure (.ptr (← addrOf (← typeInfoLoc c.prog (.classT d))))
    | .dynCastRef cls tgt e => do
      let p ← asPtr (← evalR fuel c e)
      match ← dynCastRef c.prog cls tgt p with
      | some q => pure (.ptr q)
      -- [expr.dynamic.cast]/10: a failed cast to a reference type throws the exception semantic analysis
      -- decided (`Program.badCast`)
      | none => do
        -- S56: in the constant mode, [expr.const.core]/2: "a construction of an exception object" (S50's
        -- `NotConstant.badCast`), or, where no definition of std::bad_cast is reachable, "a dynamic_cast ... that would throw
        -- an exception where no definition of the exception type is reachable" (`badCastUnreachable`)
        if let some cm := (← get).cmode then
          notConst (if cm.consts.badCast then .badCast else .badCastUnreachable)
        match c.prog.badCast with
        | some t => do
          let _ ← evalR fuel c t
          stop (.internal "a throw-expression that completed")
        | none => stop (.internal "a failed dynamic_cast to a reference type without the exception it throws")
    | .downcast cls n e => do
      -- [expr.static.cast]/10: to the object of the derived class whose base class subobject at the
      -- path semantic analysis recorded the pointer points to; the null pointer value stays null;
      -- otherwise undefined (another subobject of the base class, of another object)
      -- S68: the object of the base class at the start of storage an allocation function call returned
      let p ← startPtrAs (← asPtr (← evalR fuel c e)) ((← get).layouts.typeAt (.classT cls) n) (some (.classT cls))
      -- S56: the unspecified object a reference not usable is treated as binding to may be a base class subobject of an
      -- object of the derived class or not, by its constexpr-unknown dynamic type ([expr.const.core]/9)
      if let some a := allocOf p then
        if (← get).cunspec.any (·.2 == a) then
          notConst (.notYet "a static_cast to a derived class of the unspecified object a reference not usable in constant expressions is treated as binding to")
      let bad : M Val := ub "[expr.static.cast]/10" "a pointer to a base class that does not point to a base class subobject of an object of the derived class"
      match p, allocOf p, objectPath p with
      | .null, _, _ => pure (.ptr .null)
      | _, some ai, some path => do
        let a ← getAlloc ai
        let L := (← get).layouts
        let pre := path.take (path.length - n.length)
        if path.length < n.length || path.drop pre.length != n || L.typeAt a.ty pre != .classT cls then bad
        else pure (.ptr (ptrTo L a.ty ai pre))
      | _, _, _ => bad
    -- [expr.static.cast]/2: a static_cast to a reference to a derived class, on the operand's address, evaluated as the
    -- pointer's downcast (S44: a node of its own for [class.temporary]/6)
    | .downcastRef cls n e => evalR fuel c (.downcast cls n e)
    | .intConv to a => do
      let v ← asInt (← evalR fuel c a)
      pure (.int (convertInt t to v))
    | .floatConv to from' a => do
      let v ← asInt (← evalR fuel c a)
      pure (.int (← liftArith (FloatArith.conv t to from' v)))
    | .fneg ty a => do
      let v ← asInt (← evalR fuel c a)
      let r := FloatArith.neg (ty.format t) v.toNat
      -- [expr.const.core]/2's arithmetic bullet, in the constant mode (S52), as `constEval` checks it
      if (← inConst) && !FloatArith.constantOk (ty.format t) [v.toNat] r then notConst .undefined
      pure (.int (Int.ofNat r))
    | .farith op ty a b o => do
      let (x, y) ← unsequenced o (do asInt (← evalR fuel c a)) (do asInt (← evalR fuel c b))
      let r ← liftArith ((FloatArith.arith (ty.format t) op x.toNat y.toNat).map Int.ofNat)
      -- [expr.const.core]/2: "an arithmetic expression where all operands are finite and the result is not finite, any
      -- operand is a signaling NaN, or no operand is NaN and the result is NaN", in the constant mode (S52)
      if (← inConst) && !FloatArith.constantOk (ty.format t) [x.toNat, y.toNat] r.toNat then notConst .undefined
      pure (.int r)
    | .fcmp op ty a b o => do
      let (x, y) ← unsequenced o (do asInt (← evalR fuel c a)) (do asInt (← evalR fuel c b))
      pure (.int (if FloatArith.cmp (ty.format t) op x.toNat y.toNat then 1 else 0))
    | .ptrToBool a => do
      match ← evalR fuel c a with
      -- S92, [conv.bool]: a pointer to function is never null
      | .fn _ => pure (.int 1)
      | v =>
        let p ← asPtr v
        pure (.int (if p == .null then 0 else 1))
    | .neg ty a => do
      let v ← asInt (← evalR fuel c a)
      pure (.int (← liftArith (IntArith.neg t ty v)))
    | .bitNot ty a => do
      let v ← asInt (← evalR fuel c a)
      pure (.int (convertInt t ty (-v - 1)))
    | .logNot a => do
      let v ← asInt (← evalR fuel c a)
      pure (.int (if v == 0 then 1 else 0))
    | .arith op ty a b o => do
      let (x, y) ← unsequenced o (do asInt (← evalR fuel c a)) (do asInt (← evalR fuel c b))
      pure (.int (← liftArith (IntArith.arith t op ty x y)))
    | .shift left ty a b => do
      -- [expr.shift]/4: E1 is sequenced before E2
      let x ← asInt (← evalR fuel c a)
      let y ← asInt (← evalR fuel c b)
      pure (.int (← liftArith (IntArith.shift t left ty x y)))
    | .cmp op _ a b o => do
      let (x, y) ← unsequenced o (do asInt (← evalR fuel c a)) (do asInt (← evalR fuel c b))
      pure (.int (if cmpInt op x y then 1 else 0))
    | .ptrAdd ety sub p i o => do
      let (pv, iv) ← unsequenced o (do asPtr (← evalR fuel c p)) (do asInt (← evalR fuel c i))
      pure (.ptr (← ptrAdd pv (if sub then -iv else iv) ety))
    | .index ety intFirst p i => do
      -- [expr.sub]/1: the first expression as written is sequenced before the second
      if intFirst then
        let iv ← asInt (← evalR fuel c i)
        let pv ← asPtr (← evalR fuel c p)
        pure (.ptr (← ptrAdd pv iv ety))
      else
        let pv ← asPtr (← evalR fuel c p)
        let iv ← asInt (← evalR fuel c i)
        pure (.ptr (← ptrAdd pv iv ety))
    | .ptrDiff a b o => do
      let (p, q) ← unsequenced o (do asPtr (← evalR fuel c a)) (do asPtr (← evalR fuel c b))
      pure (.int (← ptrDiff p q))
    | .ptrCmp op a b o => do
      let (x, y) ← unsequenced o (evalR fuel c a) (evalR fuel c b)
      match x, y with
      -- S92, [expr.eq]/4: pointers to functions compare equal iff both are null or both point to the same function; [expr.rel]/5:
      -- a relational comparison of two that compare equal is `<=`, `>=`, of two unequal ones unspecified (its note)
      | .fn _, _ | _, .fn _ =>
        let eq := match x, y with
          | .fn f, .fn g => f == g
          | _, _ => false
        if op == .eq || op == .ne then pure (.int (if eq == (op == .eq) then 1 else 0))
        else if eq then pure (.int (if op == .le || op == .ge then 1 else 0))
        else stop (.unspecified "relational comparison of unequal pointers to functions [expr.rel]/5")
      | _, _ =>
        let p ← asPtr x
        let q ← asPtr y
        pure (.int (if (← ptrCmp t op p q) then 1 else 0))
    | .logAnd a b => do
      let x ← asInt (← evalR fuel c a)
      if x == 0 then pure (.int 0) else evalR fuel c b
    | .logOr a b => do
      let x ← asInt (← evalR fuel c a)
      if x != 0 then pure (.int 1) else evalR fuel c b
    | .cond lv cnd a b => do
      if lv then stop (.internal "lvalue conditional as a prvalue") else
      let cv ← asInt (← evalR fuel c cnd)
      evalR fuel c (if cv != 0 then a else b)
    | .postIncr ty l nv => do
      let loc ← evalL fuel c l
      let old ← readAt loc ty
      let v ← evalR fuel { c with old := old, rhs := .int 1 } nv
      writeAt loc ty v
      pure old
    | .addr l => do
      let loc ← evalL fuel c l
      pure (.ptr (← addrOf loc))
    -- S92: the pointer to a function, the value of a function lvalue and of `&f` (`TExpr.fnAddr`)
    | .fnAddr f => pure (.fn f)
    | .comma a b => do
      evalDiscard fuel c a
      evalR fuel c b
    | .enumConv u range a => do
      let v ← asInt (← evalR fuel c a)
      match range with
      -- [expr.static.cast]/8
      | some (lo, hi) =>
        if lo ≤ v && v ≤ hi then pure (.int v)
        else ub "[expr.static.cast]/8" "value outside the range of the enumeration"
      | none => pure (.int (convertInt t u v))
    -- S92: a call through a pointer, of the function its pointer points to (`invoke`); its result's type is its function
    -- type's return type
    | .callPtr (.func (.classT _) _ _ _) _ _ _ => noResult
    | .callPtr .. => do noUnset (← invoke fuel c e none)
    | .call f _ _ | .mcall _ f _ _ _ _ _ =>
      match ((c.prog.def? f).map (·.ret) : Option Ty) with
      | some (Ty.classT _) => noResult
      -- S72: a call semantic analysis did not mark (`TExpr.ucharValue`) whose value is indeterminate or erroneous, of an
      -- unsigned ordinary character type its return statement carried ([basic.indet]/2; MODEL.md 9.1's S72 [I])
      | _ => do noUnset (← invoke fuel c e none)
    -- [over.match.oper]/2: an operator function called in operator notation, its operands unsequenced as
    -- the built-in operator's: the object expression first if it is the operand evaluated first
    | .opCall rev (.mcall cls f obj args _ o vc) s =>
      evalR fuel c (.mcall cls f obj args ((s == .reversed) != rev) o vc)
    | .opCall .. => stop (.internal "an operator call that is not a member function call")
    -- S61: an explicit destructor call ([class.dtor]/16, [expr.call]/4)
    | .dtorCall cls f0 obj vc => do
      -- the object the object expression refers to, then its conversions to the destructor's class, as for a member
      -- function call (`.mcall`)
      let (oe, steps) := peelBases (← get).layouts 1000 obj
      -- S68: the object at the start of storage an allocation function call returned, by the object expression's class
      let oloc ← resolveAt (← evalL fuel c oe) (.classT ((steps.head?.map (·.1)).getD cls))
      let loc ← steps.foldlM (fun l (cls, k) => memberStep c.prog l cls k) oloc
      let a ← liveAlloc loc.alloc
      let L := (← get).layouts
      -- [class.dtor]/16: "if the object is not of the destructor's class type and not of a class derived from the
      -- destructor's class type ..., the program has undefined behavior" (through a null pointer value, indirection's,
      -- [expr.unary.op]/1)
      if L.typeAt a.ty loc.path != .classT cls then
        ub "[class.dtor]/16" "a destructor invoked for an object that is not of its class or of a class derived from it"
      -- in the constant mode, [expr.const.core]/2: "an invocation of a destructor ... for an object whose lifetime did not
      -- begin within the evaluation of E"
      if (← outsideOf loc.alloc).isSome || (← get).cunspec.any (·.2 == loc.alloc) then notConst .destruction
      -- S71: [basic.life]/7, /8: a destructor, a member function, called for an object whose lifetime has not begun, a
      -- subobject of an object implicit object creation created that is not of an implicit-lifetime type (`Alloc.unbegun`)
      if unbegunAlong a loc.path then
        ub "[basic.life]/7" "a destructor invoked for an object whose lifetime has not begun: a subobject, not of an implicit-lifetime type, of an object implicit object creation created ([intro.object]/13's note), or an object within one"
      -- [class.dtor]/18: "the behavior is undefined if the destructor is invoked for an object whose lifetime has ended":
      -- by an explicit call, or by the destructor call that started ([basic.life]/2), its destruction under way or done
      if endedAlong a loc.path || (match stateOf L a loc.path with
          | some .startedDestructing | some .destructingBases | some .destructed => true
          | _ => false) then
        ub "[class.dtor]/18" "a destructor invoked for an object whose lifetime has ended"
      -- "subject to the usual rules for member functions" ([class.dtor]/16): [class.base.init]/18, [basic.life]/7 (a
      -- member of a union that is not active, or an object whose construction has not begun)
      checkBaseInit oloc
      checkLifetimeCall loc
      -- the object destroyed: for a virtual call ([expr.call]/2) the final overrider's, the most derived object of the
      -- class the record of the dynamic type holds ([class.cdtor]/4 during construction or destruction)
      let tl ← match vc with
        | none => pure loc
        | some v => do
          match ← readDyn loc with
          | none => ub "[basic.life]/7" "a member function called for an object outside its lifetime"
          | some (_, .started, _, _) =>
            ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
          | some (d, ph, q, o) => do
            let (_, thisPath, _) ← virtualFinal c.prog L a loc cls f0 v d ph q o
            checkSibling oloc
            pure { loc with path := thisPath }
      match L.typeAt a.ty tl.path with
      | .classT k =>
        -- [class.dtor]/13: the virtual base class subobjects destroyed only if `k` is the most derived class, the object
        -- not a base class subobject (`latticeRoot`)
        destroyObj fuel c tl (.classT k) (latticeRoot L a.ty tl.path == tl.path)
        endLifetime tl
        pure .void
      | _ => stop (.internal "the final overrider of a destructor for an object that is not of a class type")
    -- S61: a pseudo-destructor call ([expr.call]/4): it destroys the object of scalar type the object expression denotes
    -- ([basic.life]/2); a prvalue's is evaluated, with no effect ([expr.prim.id.dtor]/3: `0 .T::~T()`)
    | .pseudoDtor pty glv obj => do
      if !glv then
        let _ ← evalR fuel c obj
        return .void
      -- S68: the object at the start of storage an allocation function call returned, by its type
      let loc ← resolveAt (← evalL fuel c obj) pty
      let _ ← liveAlloc loc.alloc
      -- in the constant mode, [expr.const.core]/2: "a function call whose postfix-expression names a pseudo-destructor
      -- ..., for an object whose lifetime did not begin within the evaluation of E"
      if (← outsideOf loc.alloc).isSome || (← get).cunspec.any (·.2 == loc.alloc) then notConst .destruction
      endLifetime loc
      pure .void
    | .throwE ty init => do
      constThrow
      -- [except.throw]/3: the exception object, an object with dynamic storage duration, copy-initialized
      -- from the operand ([expr.throw]/2); /6: uncaught once its initialization is complete. One whose
      -- initialization an exception leaves is not constructed: that exception goes on
      let a ← alloc ty (noCells (← get).layouts ty)
      -- [class.temporary]/6: the temporaries its initialization extends (its reference members', S45) are the
      -- exception object's, destroyed just after it (`State.ownedBy`, `handle`), and just after it is not
      -- constructed when an exception leaves its initialization ([except.ctor]/3, as a reference variable's)
      let outer := (← get).extended
      modify fun s => { s with extended := [] }
      let r ← attempt (initSub fuel c { alloc := a, path := [] } init)
      let ext := (← get).extended
      modify fun s => { s with extended := outer }
      match r with
      | .ok _ => do
        if !ext.isEmpty then modify fun s => { s with ownedBy := (a, ext) :: s.ownedBy }
        raise c.prog a
      | .error x => do
        if unwinds c.depth x then do
          kill [a]
          if !ext.isEmpty then destroyAll fuel c ext
        throw x
    | .rethrow => do
      constThrow
      -- [expr.throw]/3: the currently handled exception ([except.handle]/10) is rethrown, with its
      -- exception object, and is uncaught again ([except.throw]/7)
      match (← get).caught with
      | a :: _ => raise c.prog a
      | [] => stop (.terminate "a throw-expression with no operand is evaluated when no exception is being handled ([expr.throw]/3)")
    | .caughtValue ty => evalCaught fuel c ty false
    | .thisPtr => pure c.this
    | .zero ty =>
      match ty with
      | .array .. | .classT _ => do pure (.obj (zeroList (← get).layouts 1000 ty) none)
      | t => pure (zeroOf t)
    | .inThis .. => stop (.internal "a default member initializer outside an initialization")
    | .setDynamic .. | .setState .. | .done .. | .endActive | .uninit _ | .padding _ => stop (.internal "a step of construction outside an initialization")
    | .fullStart | .fullEnd => stop (.internal "the mark of a full-expression outside a list of initializations")
    | .target .. => stop (.internal "the initialization by a target constructor outside an initialization")
    | .inherited .. => stop (.internal "an inherited constructor outside its initialization")
    -- the assignment of a base class subobject by an implicitly-defined assignment operator, which
    -- does not assign its virtual base class subobjects (`TFun.vbody`, policy `VBaseAssign.once`)
    | .asBase (e@(.mcall ..)) => invoke fuel c e none false
    | .asBase .. => stop (.internal "the initialization of a base class subobject outside an initialization")
    | .var .. | .deref .. | .refGlv .. | .assign .. | .compound .. | .strLit .. | .typeInfo _ | .temp .. | .constObj .. | .extend .. | .member .. | .memAccess .. | .activate ..
    | .base .. | .caught =>
      stop (.internal "lvalue used as a prvalue")

/-- Initialize the object at `loc` with the prvalue `e` of class type: the object is the
result object of `e` ([dcl.init.general]/16, [basic.lval]/5). -/
def evalInto (fuel : Nat) (c : Ctx) (e : TExpr) (loc : Loc) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    match e with
    | .build ty inits => do
      match foldLast inits with
      | some (body, rs) => do
        -- S85 (MODEL.md 9.1's S85 [D]): a folded form whose last step gives the padding states its initialization gave: its
        -- other steps (the literals, the union steps, the records) stand for no step of that initialization, so the padding
        -- ranges they set (a wide bit-field's store; S87: the union steps set none now) are dropped,
        -- the storage's padding state as before the form, then the step's ranges written (`padMark`); a byte in none keeps its
        -- state ([basic.indet]/1: "until that value is replaced")
        let before := (← getAlloc loc.alloc).pads
        evalInto fuel c (.build ty body) loc
        let al ← getAlloc loc.alloc
        modify fun s => { s with allocs := s.allocs.set! loc.alloc { al with pads := before } }
        padMark loc (.fold rs)
      | none => do
        -- zero-initialized, then the values written in element order ([dcl.init.aggr]/8); S65: unless a subobject is not
        -- zero-initialized (`buildZeroes`), the rest then zeroed by the list's own `zero` steps (`Env.buildInits`)
        if buildZeroes inits then storeValRaw loc (.obj (zeroList (← get).layouts 1000 ty) none)
        -- S81: the padding: the machine's zero-initialization before an aggregate initialization changes no padding state (S87:
        -- before, `trickPad`'s union case, `padMaybeZero`); S83: a value-initialization's zero-initialization is a step of the list,
        -- its mark (`TExpr.padding .zero`, `padMark`), and so is a folded form's (`TExpr.padding .maybeZero`, S85's `.fold`; before
        -- S83 both were decided here, `zeroInitMarked`, `foldMarked`)
        initKnown fuel c (initList fuel c loc inits)
    | .cond _ cnd a b => do
      let cv ← asInt (← evalR fuel c cnd)
      evalInto fuel c (if cv != 0 then a else b) loc
    | .comma a b => do
      evalDiscard fuel c a
      evalInto fuel c b loc
    | .call .. | .mcall .. | .callPtr .. => do
      let _ ← invoke fuel c e (some loc)
    -- a step of a constructor: the object's dynamic type is now its class, in this phase
    -- (S56: also in the constant mode, for an object created within the evaluation; S53 to S55 stopped here)
    | .setDynamic cls ph qs => do
      qs.forM fun q => do setDyn (← subLoc loc q) (some (.dyn cls ph q loc.path))
    | .ctor _ f args o => ctorInto fuel c f args o loc true
    -- [class.inhctor.init]/1: an initialization by an inherited constructor, a single call; as a base
    -- class subobject whose constructor's base class subobject is within a virtual base class subobject,
    -- the invocation and the evaluation of the arguments are omitted
    | .inherit _ f args o _ full _ => inheritInto fuel c f args o full loc
    | .asBase (.inherit _ f args o omits _ sub) =>
      if omits then initKnown fuel c (initList fuel { c with inherited := none } loc sub)
      else inheritInto fuel c f args o sub loc
    -- the base class subobject that the inherited constructor initializes, on its parameters
    | .inherited _ f => inheritedInto fuel c f loc true
    | .asBase (.inherited _ f) => inheritedInto fuel c f loc false
    -- the initialization of a base class subobject of a class with a virtual base class: its
    -- constructor runs as that of a base class subobject, and zero-initialization reaches its
    -- non-virtual part ([class.base.init]/7, [dcl.init.general]/5)
    | .asBase (.ctor _ f args o) => ctorInto fuel c f args o loc false
    -- a delegating constructor's target constructor, which leaves the state after its body to the
    -- delegating constructor ([class.base.init]/6, `TFun.finish`)
    | .target (.ctor _ f args o) => ctorInto fuel c f args o loc true false
    | .asBase (.target (.ctor _ f args o)) => ctorInto fuel c f args o loc false false
    | .target e => evalInto fuel c e loc
    | .asBase (.target e) => evalInto fuel c (.asBase e) loc
    | .setState st qs => qs.forM fun q => do setStateAt (← subLoc loc q) st
    -- S57: a step of a folded initialization: the union has no active member
    | .endActive => endActive loc.alloc loc.path true
    | .asBase (.zero ty) => do
      storeValRaw loc (.obj (zeroListS (← get).layouts 1000 true ty) none)
      -- S81: a zero step of the machine; S83: a zero-initialization the draft performs is marked (`TExpr.padding true`), so
      -- this one stands for an aggregate initialization's, which changes no padding state (S87: before, `trickPad`'s union case)
    | .asBase e => evalInto fuel c e loc
    | .zero ty => do
      storeValRaw loc (← evalR fuel c e)
      -- S81: a zero step of the machine; S83: as `.asBase (.zero ty)`'s, no change of the padding state (S87)
    | _ => do storeVal loc (← evalR fuel c e)

/-- [class.ctor.general]/5: the constructor `f` initializes the object at `loc`, `this` pointing to it,
as the constructor of a most derived object (`complete`) or of a base class subobject. -/
def ctorInto (fuel : Nat) (c : Ctx) (f : Lookup.FunId) (args : List TExpr) (o : Seq) (loc : Loc) (complete : Bool)
    (finish : Bool := true) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    -- in the constant mode, [expr.const.core]/2 for the invocation (S55; S53 stopped here)
    constCtor f loc
    match c.prog.def? f with
    | none => stop (.internal "no definition of the constructor")
    | some f => do
      let ps ← evalParams fuel c o f args
      let self ← addrOf loc
      let before ← get
      let _ ← call fuel c f ps (.ptr self) none (some loc) complete finish
      modify fun s => { s with reads := before.reads, writes := before.writes }

/-- [class.inhctor.init]/1: the object at `loc` initialized by the inherited constructor `f` with the
arguments, by the list `inits`: "the complete initialization is considered to be a single function call";
the initialization of the constructor's parameters is sequenced before the initialization of any part of
the object, and they are destroyed as a call's ([expr.call]/7: at the end of the full-expression, or when
the initialization, the function call, ends); [except.ctor]/3 for the subobjects known to be initialized. -/
def inheritInto (fuel : Nat) (c : Ctx) (f : Lookup.FunId) (args : List TExpr) (o : Seq) (inits : List (List Nat × TExpr))
    (loc : Loc) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    -- in the constant mode, [expr.const.core]/2 for the invocation of the inherited constructor, its `FunId` the base
    -- class's constructor's (S55; S53 stopped here)
    constCtor f loc
    match c.prog.def? f with
    | none => stop (.internal "no definition of the inherited constructor")
    | some fd => do
      let ps ← evalParams fuel c o fd args
      let own := (fd.paramsAtEnd.zip ps).filterMap fun (atEnd, p) => if atEnd then none else some p
      match ← attempt (initKnown fuel c (initList fuel { c with inherited := some (fd, ps) } loc inits)) with
      | .ok _ => endParams fuel c own
      | .error x => do
        if unwinds (c.depth + 1) x then unwindParams own
        throw x

/-- The base class subobject at `loc` initialized by the inherited constructor `f` of the enclosing
initialization (`inheritInto`), on the parameters initialized there, as the constructor of a most derived
object (`complete`) or of a base class subobject. -/
def inheritedInto (fuel : Nat) (c : Ctx) (f : Lookup.FunId) (loc : Loc) (complete : Bool) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    -- the constructor's invocation was checked by `inheritInto` (S55; S53 stopped here)
    match c.inherited with
    | some (fd, ps) =>
      if fd.fn != f then stop (.internal "an inherited constructor outside its initialization")
      else do
        let self ← addrOf loc
        let before ← get
        let _ ← call fuel { c with inherited := none } fd ps (.ptr self) none (some loc) complete true true
        modify fun s => { s with reads := before.reads, writes := before.writes }
    | none => stop (.internal "an inherited constructor outside its initialization")

/-- The initializations of the subobjects of the object at `loc`, in order. -/
def initList (fuel : Nat) (c : Ctx) (loc : Loc) : List (List Nat × TExpr) → M Unit
  | [] => pure ()
  | (path, e) :: rest =>
    match fuel with
    | 0 => stop (.limit "evaluation nested too deeply")
    | fuel + 1 => do
      let target ← subLoc loc path
      match e with
      -- a step that records construction states: not an initialization of the subobject
      | .setState st qs => qs.forM fun q => do setStateAt (← subLoc target q) st
      -- [except.ctor]/3: the subobject is known to be initialized
      | .done ty complete => knownDone target ty complete
      | .inThis p x => do
        -- [expr.prim.this]/5: in a default member initializer, `this` points to the object
        -- whose member it initializes
        let self ← addrOf (← subLoc loc p)
        initSub fuel { c with this := .ptr self } target x
      -- [intro.execution]/5: a full-expression of its own, which semantic analysis marked: its temporaries
      -- are destroyed at its end ([class.temporary]/4), before the next initialization
      | .fullStart => do
        let (seg, after) := splitFull 0 rest
        fullExprD fuel c (initList fuel c loc seg)
        return ← initList fuel c loc after
      | .fullEnd => stop (.internal "the end of a full-expression that did not begin")
      -- S65: the mark of a subobject not zero-initialized, which the zero-initialization before the list left out
      | .uninit _ => pure ()
      -- S83: the mark of the padding bits of a zero-initialization the draft performs, or of a folded form (`padMark`)
      | .padding z => padMark target z
      | _ => initSub fuel c target e
      initList fuel c loc rest

/-- Initialize the object at `loc` from `e`: in place for a class, else with its value. -/
def initSub (fuel : Nat) (c : Ctx) (loc : Loc) (e : TExpr) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let a ← getAlloc loc.alloc
    let L := (← get).layouts
    -- initializing a member of a union begins its lifetime ([basic.life]/2, [dcl.init.aggr]/6)
    for (pre, k) in unionSteps L a.ty [] loc.path do setActive loc.alloc pre k true
    match L.typeAt a.ty loc.path with
    | .classT _ => evalInto fuel c e loc
    | ty =>
      match e with
      | .zero _ =>
        storeValRaw loc (← evalR fuel c e)
        -- S81: a zero step of the machine over an array of class objects; S83: as `evalInto`'s `.zero`, no change of the padding
        -- state (S87: before, `trickPad`'s union case)
      | _ => storeVal loc (← evalR fuel c e)

/-- In the constant mode (S56): [type.info]'s `operator==` of the implementation's `std::type_info` (`Consts.typeInfoEq`) for
the object `obj` designates and its argument, "true if the two values describe the same type": each a `type_info` object
of the constant mode (`State.ctinfos`), compared by the types they describe, as constant evaluation compares them
(`Consts.typeInfoEq`, S50); the operands evaluated as a member call's ([expr.call]/8, the argument first in a reversed
operator notation, `argsFirst`). The header's definition (identity, `this == &rhs`) is not constexpr there, and gives the
same result under the policy of one object per type. -/
def constTypeInfoEq (fuel : Nat) (c : Ctx) (f : Lookup.FunId) (obj : TExpr) (args : List TExpr) (argsFirst : Bool)
    (o : Seq) : M Val :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    match c.prog.def? f with
    | none => stop (.internal "no definition of type_info::operator==")
    | some fd => do
      let early ← if argsFirst then evalParams fuel c o fd args else pure []
      let l ← evalL fuel c obj
      let ps ← if argsFirst then pure early else evalParams fuel c o fd args
      match ps with
      | [p] => do
        let r ← getAlloc p
        kill ps
        match r.cells[0]? with
        | some (some (Val.ptr q)) =>
          let ti := (← get).ctinfos
          match ti.find? (·.2 == l.alloc), (allocOf q).bind fun b => ti.find? (·.2 == b) with
          | some (t1, _), some (t2, _) => pure (.int (if t1 == t2 then 1 else 0))
          | _, _ => notConst (.notYet "an operator== of type_info on an object that is not a type_info object of the evaluation")
        | _ => stop (.internal "the argument of type_info::operator== without its reference")
      | _ => stop (.internal "type_info::operator== without its parameter")

/-- [except.handle]/15: the value of the exception object, converted by the match ([except.handle]/3), for the
initialization of a handler's variable of type `ty`; S72: with `carried` (`TExpr.ucharValue`), one of an unsigned ordinary
character type read by `readCarry` ([basic.indet]/2: the handler's variable is initialized by the value). -/
def evalCaught (fuel : Nat) (c : Ctx) (ty : Ty) (carried : Bool) : M Val :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | _ + 1 =>
      match c.caught with
      | some (a, conv) => do
        let al ← getAlloc a
        let v ← if carried then readCarry { alloc := a, path := [] } al.ty else readAt { alloc := a, path := [] } al.ty
        match conv, ty with
        | .ptrBase d n, _ => pure (.ptr (← upcastPtr c.prog d n (← asPtr v)))
        | .null, .memPtr .. => pure (.memPtr none)
        | .null, _ => pure (.ptr .null)
        | _, _ => pure v
      | none => stop (.internal "the exception object outside the initialization of a handler's variable")

/-- A call, [expr.call]: of a function, or of a member function for the object a glvalue
designates; a function returning a class initializes `result`. -/
def invoke (fuel : Nat) (c : Ctx) (e : TExpr) (result : Option Loc) (complete : Bool := true) : M Val :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    match e with
    -- S92, [expr.call]/1, /8: a call through a pointer: the postfix-expression first, sequenced before each argument; then the
    -- call of the function it points to, as a call of it by name ([expr.call]/2: "that function is called"); a null pointer
    -- value points to no function
    | .callPtr _ p args o => do
      match ← evalR fuel c p with
      | .fn f => invoke fuel c (.call f args o) result complete
      | .ptr .null => ub "[expr.call]/1" "a call through the null pointer value of a pointer to function, which points to no function"
      | _ => stop (.internal "a call through a value that is no pointer to function")
    | .call f args o => do
      constInvoke c f
      match c.prog.def? f with
      | none => do
        -- the one external function the machine models, by its name with C language linkage
        -- ([dcl.link]/7): C's putchar writes the argument converted to unsigned char and returns it
        let vs ← evalArgs fuel c o args
        match c.prog.functions.get? f, vs with
        | some (.free "putchar" _ true _), [.int v] => do
          tick
          let b := (v.emod 256).toNat
          modify fun s => { s with output := UInt8.ofNat b :: s.output }
          pure (.int b)
        | _, _ => stop (.internal s!"no definition of function {f.val}")
      | some f => do
        let ps ← evalParams fuel c o f args
        -- [intro.execution]/12: the body of a called function does not interleave with the
        -- caller's other evaluations, so its accesses do not count here
        let before ← get
        let r ← call fuel c f ps .void result
        modify fun s => { s with reads := before.reads, writes := before.writes }
        pure r
    | .mcall cls f0 obj args argsFirst o vc => do
        -- S56: in the constant mode, [type.info]'s `operator==` of the implementation's `std::type_info` ("true if the two
        -- values describe the same type"), constexpr in the draft, which the header defines by identity
        -- (`constTypeInfoEq`, as constant evaluation's `Consts.typeInfoEq`); every other member function is invoked as at
        -- run time, the invocation checked below (before S56, a stop)
        if let some cm := (← get).cmode then
          if cm.consts.typeInfoEq == some f0 then
            return ← constTypeInfoEq fuel c f0 obj args argsFirst o
        -- [expr.call]/8: the postfix-expression, with its object expression, is sequenced
        -- before the arguments; in operator notation the operands are sequenced as for the
        -- built-in operator, for `=` the right one first ([over.match.oper]/2, [expr.assign]/1)
        let early ← if argsFirst then
            match c.prog.def? f0 with
            | some f => evalParams fuel c o f args
            | none => stop (.internal s!"no definition of function {f0.val}")
          else pure []
        -- the object the object expression refers to, then its conversions to the class of the selected
        -- function ([class.base.init]/18, [class.cdtor]/4)
        let (oe, steps) := peelBases (← get).layouts 1000 obj
        -- S68: the object at the start of storage an allocation function call returned, by the object expression's class
        let oloc ← resolveAt (← evalL fuel c oe) (.classT ((steps.head?.map (·.1)).getD cls))
        let loc ← steps.foldlM (fun l (cls, k) => memberStep c.prog l cls k) oloc
        -- [basic.life]/7, /8: a member function is not called for an object outside its lifetime
        let a ← liveAlloc loc.alloc
        let L := (← get).layouts
        -- [expr.ref]/10: the object expression designates an object of its class
        if L.typeAt a.ty loc.path != .classT cls then
          ub "[expr.ref]/10" "a member function called through a glvalue that does not designate an object of the class"
        else do
          -- in the constant mode (S56), [expr.const.core]/2: "an invocation of a virtual function for an object whose dynamic
          -- type is constexpr-unknown" (/9: an object not usable in constant expressions whose lifetime did not begin within
          -- the evaluation, which has no records; one reached only through a pointer value or a reference usable in constant
          -- expressions read as such too, S50's [I], a stop); a non-virtual call on it is invoked, its lifetime including the
          -- evaluation (/9)
          let unk ← dynUnknownAt loc.alloc
          if let some named := unk then
            if vc.isSome then
              notConst (if named then .virtualUnknown else .notYet "a virtual call for an object not usable in constant expressions reached through a pointer value or a reference usable in constant expressions, whose dynamic type the subset reads as constexpr-unknown ([expr.const.core]/2, /9; MODEL.md 9.2 [I])")
          -- an object of a polymorphic class records its dynamic type, or that it has none
          let dyn ← if unk.isNone && ((L.cls? cls).map (·.dynamic)).getD false then do pure (some (← readDyn loc)) else pure none
          match dyn with
          -- [basic.life]/7: outside its lifetime, and not under construction or destruction
          | some none => ub "[basic.life]/7" "a member function called for an object outside its lifetime"
          -- [class.base.init]/18: during a ctor-initializer, before the base class subobject is initialized
          | some (some (_, .started, _)) =>
            ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
          | _ => pure ()
          -- the function called: the one selected, or for a virtual call its final overrider in the
          -- dynamic type ([expr.call]/2), from semantic analysis's table, for the base class
          -- subobject called on, with the path of its object from the object of the recorded
          -- class and the conversion of its result
          let (fid, thisPath, adj) ← match vc, dyn with
            | none, some (some (d, .constructed, _)) =>
              -- [class.base.init]/18: a class whose constructor has not yet initialized its base
              -- class subobject (its dynamic type is still a base class's)
              if derivesFrom L 1000 d cls then pure (f0, loc.path, none)
              else ub "[class.base.init]/18" "a member function called before the mem-initializers for base classes have completed"
            | none, _ => pure (f0, loc.path, none)
            | some v, some (some (d, ph, q, o)) => virtualFinal c.prog L a loc cls f0 v d ph q o
            | some _, _ => stop (.internal "a virtual call for an object of a class that is not polymorphic")
          -- the construction states (MODEL.md 9.1), for every class: [class.base.init]/18 for the object the
          -- object expression refers to, [basic.life]/7 for the one called on, and [class.cdtor]/4 for a
          -- virtual call through a sibling of the object under construction or destruction
          checkBaseInit oloc
          checkLifetimeCall loc
          if (vc.map (·.explicit)).getD false then checkSibling oloc
          -- in the constant mode, [expr.const.core]/2 for the invocation of the function called, for a virtual call its
          -- final overrider (S56, `constMember`)
          constMember fid
          match c.prog.def? fid with
          | none => stop (.internal s!"no definition of function {fid.val}")
          | some f => do
            -- [expr.call]/7: the implicit object parameter refers to the object; `this` points to
            -- it, for the final overrider to its object of the final overrider's class
            let p ← addrOf { loc with path := thisPath }
            let ps ← if argsFirst then pure early else evalParams fuel c o f args
            let before ← get
            let r ← call fuel c f ps (.ptr p) result none complete
            modify fun s => { s with reads := before.reads, writes := before.writes }
            -- [class.virtual]/9: a covariant result converted to the return type of the function
            -- selected, a pointer (or a reference) to its base class at the path `n`, by the
            -- conversion [conv.ptr]/3 (or [dcl.init.ref]/5) makes, through a virtual base class by the
            -- record of the result's object
            match adj, r with
            | some (x, n), .ptr q =>
              let isRef := match (c.prog.def? f0).map (·.ret) with
                | some (.ref ..) => true
                | _ => false
              pure (.ptr (← upcastPtr c.prog x n q !isRef))
            | _, _ => pure r
    | _ => stop (.internal "not a call")

/-- Function call, [expr.call]: the body runs with the parameters, already initialized. -/
def call (fuel : Nat) (c : Ctx) (f : TFun) (params : List Nat) (this : Val) (result : Option Loc)
    (obj : Option Loc := none) (complete : Bool := true) (finish : Bool := true) (keep : Bool := false) : M Val :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    tick
    -- [expr.const.core]/2, [implimits]: in the constant mode, recursive constexpr function invocations (S52; every
    -- function the constant mode invokes is constexpr, `invoke`)
    if let some cm := (← get).cmode then
      if c.depth ≥ cm.depth then notConst (.limit s!"recursive constexpr function invocations [{cm.depth}]")
    let locals := (f.params.map (Obj.var ·.1)).zip params
    -- [dcl.type.cv]/4: a const parameter is a const object, initialized before the body runs
    locals.forM fun (o, p) => markConst c.prog o p
    let c' := { c with frame := { locals := locals.reverse }, this := this, result := result, depth := c.depth + 1,
                       caught := none }
    -- [expr.call]/7: the parameters semantic analysis did not give to the full-expression, whose lifetime
    -- ends when the function exits, also via an exception
    -- an inherited constructor's parameters end with the initialization by it (`keep`, `inheritInto`)
    let ends ← paramEnds f
    let own := if keep then [] else (ends.zip params).filterMap fun (atEnd, p) => if atEnd then none else some p
    let run : M Flow := do
      let ty ← match obj with
        | some o => do pure ((← get).layouts.typeAt (← getAlloc o.alloc).ty o.path)
        | none => pure (Ty.basic .void)
      -- [except.ctor]/3: the initialization of the object by the constructor, its list and its body, an
      -- exception terminating it destroying the subobjects known to be initialized (`initKnown`)
      let known : M Flow → M Flow := if obj.isSome then initKnown fuel c' else id
      let flow ← known do
        -- a constructor first initializes its object, each initialization a full-expression
        -- ([class.base.init]/7, /15)
        match obj with
        | some o => do
          -- [class.base.init]/7, /15: the virtual base class subobjects first, by the constructor of the
          -- most derived object only; a delegating constructor's target runs as it does
          if complete then (fullItems 1000000 f.vinits).forM fun i => fullExprD fuel c' (initList fuel c' o i)
          let inits := if f.delegates && !complete then f.inits.map fun (p, e) => (p, match e with
              | .fullStart | .fullEnd => e
              | e => TExpr.asBase e) else f.inits
          (fullItems 1000000 inits).forM fun i => fullExprD fuel c' (initList fuel c' o i)
        | none => pure ()
        -- an implicit assignment's virtual base class subobjects, for the object assigned only
        -- (`TFun.vbody`)
        match ← attempt (execBlock fuel c' (if complete then f.vbody ++ f.body else f.body)) with
        | .ok (flow, _) => pure flow
        | .error x => do
          match obj with
          | some o =>
            -- [except.ctor]/4: the compound-statement of a delegating constructor exits via an
            -- exception: the object's destructor is invoked
            if unwinds c'.depth x && f.delegates then destroyObj fuel c' o ty complete
          | none => pure ()
          throw x
      -- a constructor's steps after its body: its object's construction is complete, unless it runs as a
      -- delegating constructor's target (MODEL.md 9.1)
      match obj with
      | some o => if finish then f.finish.forM fun i => initList fuel c' o [i]
      | none => pure ()
      pure flow
    -- [except.handle]/7: the search for a handler that leaves the body of a function with a
    -- non-throwing exception specification ends there, in `std::terminate`
    let r ← match f.nothrow with
      | none => attempt run
      | some ownObjs => do
        let (g, r) ← guarded (fun g => .nothrow g c'.depth ownObjs) run
        attempt (terminateAt g r)
    match r with
    | .error x => do
      if unwinds c'.depth x then unwindParams own
      throw x
    | .ok flow => do
    endParams fuel c own
    match flow with
    | .ret v => pure v
    | _ =>
      if f.ret == .basic .void then pure .void
      else ub "[stmt.return]/4" "flowing off the end of a function that returns a value"

/-- Initialize the scalars of an object in order. Each element's initialization is
sequenced before the next ([dcl.init.aggr]/8, [dcl.init.list]/4). -/
def initObject (fuel : Nat) (c : Ctx) (a : Nat) (inits : List (List Nat × TExpr)) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => initKnown fuel c (initItems fuel c a inits)

/-- The initializations of `initObject`, each sequenced before the next. -/
def initItems (fuel : Nat) (c : Ctx) (a : Nat) (inits : List (List Nat × TExpr)) : M Unit :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    -- an item is one initialization, or a full-expression of its own (`fullItems`)
    (fullItems 1000000 inits).forM fun item => do
      initList fuel c { alloc := a, path := [] } item
      modify fun s => { s with reads := [], writes := [] }

/-- An initialization of an object by a list: the subobjects it records as known to be initialized are
destroyed, the last completed first, when an exception terminates it ([except.ctor]/3; the
initializations of an object by a delegating constructor's target are the target's). -/
def initKnown {α : Type} (fuel : Nat) (c : Ctx) (m : M α) : M α :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    modify fun s => { s with known := [] :: s.known }
    let r ← attempt m
    let frame := (← get).known.headD []
    modify fun s => { s with known := s.known.drop 1 }
    match r with
    | .ok v => pure v
    | .error x => do
      if unwinds c.depth x then frame.forM fun (l, ty, complete) => destroyObj fuel c l ty complete
      throw x
/-- Statements of a block; returns the flow and the frame. Variables declared in the block
die at its end ([basic.stc.auto]/1). -/
def execBlock (fuel : Nat) (c : Ctx) (ss : List TStmt) : M (Flow × Frame) :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let (flow, c', made) ← execSeq fuel c ss []
    -- [stmt.dcl]/2: the block's variables are destroyed in the reverse order of their
    -- construction when control leaves it
    destroyAll fuel c made
    pure (flow, c'.frame)

/-- `passed` (S79): a declaration whose initialization is not vacuous was passed over while jumping to a label of the enclosing
switch, so the label cannot follow it in the block: [stmt.dcl]/2 makes that jump ill-formed, which semantic analysis rejects
(`Env.initSinceSwitch`), so it is an internal error, never a silent path. -/
def execSeq (fuel : Nat) (c : Ctx) (ss : List TStmt) (made : List Nat) (passed : Bool := false) : M (Flow × Ctx × List Nat) :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 =>
    match ss with
    | [] => pure (.normal, c, made)
    | .decl _ id ty zero inits :: rest => do
      tick
      -- a jump past the declaration leaves the object uninitialized ([stmt.dcl]/2)
      let seeking := (← get).seek.isSome
      -- automatic storage: the object starts with an erroneous value ([basic.indet]/1),
      -- unless its initializer is a list, which value-initializes what it does not name
      let L := (← get).layouts
      let a ← alloc ty (if zero && !seeking then zeroCells L ty else noCells L ty)
      -- S81: automatic storage duration: the bytes of the storage erroneous ([basic.indet]/1), its padding bits so until replaced;
      -- the zero-initialization before an aggregate initialization is the machine's, which changes no padding state (S87: before,
      -- `trickPad`'s union case, `padMaybeZero`)
      let al ← getAlloc a
      modify fun s => { s with allocs := s.allocs.set! a { al with pad := .err } }
      let c := { c with frame := { locals := (id, a) :: c.frame.locals } }
      -- [class.temporary]/6: the temporaries its initialization extends are destroyed with the reference, before
      -- the objects of the block constructed before them ([class.temporary]/11)
      let ext ← if seeking then pure [] else do
        let outer := (← get).extended
        modify fun s => { s with extended := [] }
        let r ← attempt (fullExprD fuel c (initObject fuel c a inits))
        let ext := (← get).extended
        modify fun s => { s with extended := outer }
        match r with
        -- [dcl.type.cv]/4: a const object from the end of its initialization
        | .ok _ => do markConst c.prog id a; pure ext
        | .error x => do
          if unwinds c.depth x then
            -- the variable is not constructed and is not destroyed (its subobjects known to be
            -- initialized are, [except.ctor]/3, `initObject`); [except.ctor]/2: those of the block
            -- constructed before it are, in the reverse order, after the temporaries it extended
            kill [a]
            destroyAll fuel c (ext ++ made)
          throw x
      execSeq fuel c rest (a :: ext ++ made) (passed || (seeking && TStmt.nonVacuous (.decl 0 id ty zero inits)))
    | .group ss :: rest => execSeq fuel c (ss ++ rest) made passed
    | s :: rest => do
      let wasSeeking := (← get).seek.isSome
      let r ← attempt (exec fuel c s)
      if passed && wasSeeking && (← get).seek.isNone then
        stop (.internal "a jump to a label past a declaration whose initialization is not vacuous ([stmt.dcl]/2)")
      match r with
      | .ok .normal => execSeq fuel c rest made passed
      | .ok f => pure (f, c, made)
      | .error x => do
        -- [except.ctor]/2: an exception leaving the block destroys its variables constructed and not yet
        -- destroyed, in the reverse order of the completion of their construction
        if unwinds c.depth x then destroyAll fuel c made
        throw x

def exec (fuel : Nat) (c : Ctx) (s : TStmt) : M Flow :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    match (← get).seek with
    | some target =>
      -- Jumping to a label of the enclosing switch ([stmt.switch]/5): statements are
      -- passed over until the label is reached, entering nested statements but not
      -- nested switches ([stmt.switch]/4).
      let found : M Bool := do pure (← get).seek.isNone
      match s with
      | .caseL v inner =>
        if target == some v then do
          modify fun st => { st with seek := none }
          exec fuel c inner
        else exec fuel c inner
      | .defaultL inner =>
        if target == none then do
          modify fun st => { st with seek := none }
          exec fuel c inner
        else exec fuel c inner
      | .block ss => do
        let (flow, _) ← execBlock fuel c ss
        pure flow
      | .decl .. | .group .. => do
        let (flow, _) ← execBlock fuel c [s]
        pure flow
      | .ifS _ th el => do
        let f ← exec fuel c th
        if ← found then pure f
        else match el with
          | some e => exec fuel c e
          | none => pure .normal
      | .whileS ds cnd body => do
        let f ← exec fuel c body
        if !(← found) then pure .normal
        -- S79: a label in the substatement of a statement whose condition declares a variable, which [stmt.dcl]/2 makes
        -- unreachable by a jump from outside it (semantic analysis rejects it)
        else if !ds.isEmpty then stop (.internal "a jump into a statement whose condition declares a variable ([stmt.dcl]/2)")
        else match f with
          | .brk => pure .normal
          | .ret v => pure (.ret v)
          | _ => loop fuel c (some cnd) none body true
      | .doS body cnd => do
        let f ← exec fuel c body
        if !(← found) then pure .normal
        else match f with
          | .brk => pure .normal
          | .ret v => pure (.ret v)
          | _ => loop fuel c (some cnd) none body true
      | .forS _ ds cnd it body => do
        let f ← exec fuel c body
        if !(← found) then pure .normal
        else if !ds.isEmpty then stop (.internal "a jump into a statement whose condition declares a variable ([stmt.dcl]/2)")
        else match f with
          | .brk => pure .normal
          | .ret v => pure (.ret v)
          | _ => do
            match it with
            | some e => fullExprD fuel c (evalDiscard fuel c e)
            | none => pure ()
            loop fuel c cnd it body true
      | _ => pure .normal
    | none =>
    match s with
    | .nop => pure .normal
    | .staticInit _ id => do
      tick
      -- [expr.const.core]/2: "a control flow that passes through a declaration of a block variable with static or
      -- thread storage duration, unless that variable is usable in constant expressions", in the constant mode, where
      -- such a variable is an object whose lifetime did not begin within the evaluation (S52)
      if let some cm := (← get).cmode then
        match id with
        | .var v => if cm.notUsable v then notConst .staticVar else return .normal
        | _ => return .normal
      let st ← get
      -- [basic.start.term]/5: control passes through the definition of a block variable destroyed
      if st.staticGone.contains id then
        ub "[basic.start.term]/5" "control passes through the definition of a block variable with static storage duration that has been destroyed"
      -- [stmt.dcl]/3: initialized the first time control passes through its declaration, once
      else if st.staticDone.contains id then pure .normal
      else if st.staticBusy.contains id then
        ub "[stmt.dcl]/3" "control re-enters the declaration of a block variable with static storage duration recursively while it is being initialized"
      else match c.prog.globals.find? (·.id == id), st.globals.lookup id with
        | some g, some a => do
          modify fun s => { s with staticBusy := id :: s.staticBusy }
          -- its dynamic initialization, in the context of its declaration ([basic.start.static]/2:
          -- a constant-initialized one was initialized at the program's start)
          -- [class.temporary]/6: the temporaries its initialization extends (S44: its reference members'), recorded
          -- with it and destroyed just after it at termination ([class.temporary]/11, [basic.start.term]/4)
          let outer := (← get).extended
          modify fun s => { s with extended := [] }
          if !g.constant then
            match ← attempt (fullExprD fuel c (initObject fuel c a g.inits)) with
            | .ok _ => markConst c.prog id a
            | .error x => do
              -- the temporaries it extended are destroyed, the variable not being constructed ([except.ctor]/2)
              let ext := (← get).extended
              modify fun s => { s with extended := outer }
              if unwinds c.depth x then destroyAll fuel c ext
              if unwinds c.depth x then do
                -- [stmt.dcl]/3: an initialization that exits via an exception is not complete, and is
                -- tried again the next time control enters the declaration: the object has not begun its
                -- construction (MODEL.md 9.1)
                modify fun s => { s with staticBusy := s.staticBusy.erase id }
                g.unconstructed.forM fun p => setStateAt { alloc := a, path := p } .unconstructed
              throw x
          -- [I] it is constructed, for the order of destruction ([basic.start.term]/4), when its
          -- initialization completes, or for a constant-initialized one as if dynamically initialized
          let ext := ((← get).extendedBy.lookup id).getD (← get).extended
          modify fun s => { s with staticBusy := s.staticBusy.erase id, staticDone := id :: s.staticDone,
                                   constructed := a :: ext ++ s.constructed, extended := outer }
          -- S59: first initialized during the destruction of the objects with static storage duration (before, a limit of
          -- the machine): constructed then, destroyed by the termination pass's worklist (`termPass`), its constant
          -- destruction and its temporaries' decided now (`termDecide`; MODEL.md 9.2's S59 [I])
          if (← get).terminating then termDecide c (a :: ext)
          pure .normal
        | _, _ => stop (.internal "a block variable with static storage duration without its object")
    | .caseL _ inner | .defaultL inner => exec fuel c inner       -- [stmt.switch]/6
    | .switchS cnd vals hasDefault body => do
      tick
      let v ← fullExprD fuel c (do asInt (← evalR fuel c cnd))
      -- [stmt.switch]/5
      if vals.contains v then modify fun st => { st with seek := some (some v) }
      else if hasDefault then modify fun st => { st with seek := some none }
      else return .normal
      let f ← exec fuel c body
      modify fun st => { st with seek := none }
      match f with
      | .brk => pure .normal
      | f => pure f
    | .expr _ e => do
      tick
      fullExprD fuel c (evalDiscard fuel c e)
      pure .normal
    | .decl .. | .group .. => do
      let (flow, _) ← execBlock fuel c [s]
      pure flow
    | .block ss => do
      let (flow, _) ← execBlock fuel c ss
      pure flow
    | .ifS cnd th el => do
      tick
      let cv ← fullExprD fuel c (do asInt (← evalR fuel c cnd))
      if cv != 0 then exec fuel c th
      else match el with
        | some e => exec fuel c e
        | none => pure .normal
    | .whileS [] cnd body => loop fuel c (some cnd) none body true
    -- S79: a condition-declaration, in a scope of each iteration
    | .whileS ds cnd body => loopDecl fuel c ds cnd none body
    | .doS body cnd => loop fuel c (some cnd) none body false
    | .forS init ds cnd it body =>
      let rest : M Flow := match ds, cnd with
        | [], _ => loop fuel c cnd it body true
        | ds, some e => loopDecl fuel c ds e it body
        | _, none => stop (.internal "a condition-declaration without its condition")
      match init with
      | some (.decl l id ty z i) => do
        -- the declaration's scope is the whole loop ([stmt.for])
        let (flow, _) ← execBlock fuel c [.decl l id ty z i, .forS none ds cnd it body]
        pure flow
      -- a simple-declaration with several declarators, or one that defines a class or an enumeration
      | some (.group ss) => do
        let (flow, _) ← execBlock fuel c (ss ++ [.forS none ds cnd it body])
        pure flow
      | some i => do
        let f ← exec fuel c i
        match f with
        | .normal => rest
        | f => pure f
      | none => rest
    | .ret _ e =>
      match e, c.result with
      -- [stmt.return]/2: the operand initializes the result object of the call
      | some e, some loc => do
        fullExprD fuel c (evalInto fuel c e loc)
        pure (.ret .void)
      | some e, none => do
        let v ← fullExprD fuel c (evalR fuel c e)
        pure (.ret v)
      | none, _ => pure (.ret .void)
    | .brk => pure .brk
    | .cont => pure .cont
    | .tryS body hs => do
      -- [except.throw]/2: the try block is the nearest while control is in its compound-statement
      let (g, r) ← guarded (fun g => .tryB g (hs.map (·.ty))) do
        let (flow, _) ← execBlock fuel c body
        pure flow
      match r with
      | .ok flow => pure flow
      | .error (.thrown a u) =>
        if u.guard != some g then throw (.thrown a u)
        else
          -- [except.handle]/4: its first handler that matches
          match Catch.select (excTables c.prog) (hs.map (·.ty)) (← getAlloc a).ty with
          | some (k, conv) => match hs[k]? with
            | some h => handle fuel c a conv h
            | none => stop (.internal "the handler the search found")
          | none => stop (.internal "a try block that the search found without a handler that matches")
      | .error e => throw e

/-- The handler `h` of a try block gets control for the exception object at `a`, which it matches by
`conv` ([except.handle]/3): its variable, a block variable of its scope, is initialized from the
exception object ([except.handle]/15) by the exception handling mechanism ([except.throw]/9); the
handler is then active and the exception the currently handled one (/9, /10) until the handler exits,
when its variable is destroyed after the objects of its compound-statement, and then, unless the handler
exits by rethrowing and while no other active handler is for it, the exception object
([except.throw]/4). -/
def handle (fuel : Nat) (c : Ctx) (a : Nat) (conv : Catch.Conv) (h : THandler) : M Flow :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    let (c', made) ← match h.var with
      | none => pure (c, [])
      | some (o, vty) => do
        let L := (← get).layouts
        let v ← alloc vty (noCells L vty)
        -- S81: a handler's variable, a block variable with automatic storage duration ([basic.indet]/1)
        let vl ← getAlloc v
        modify fun s => { s with allocs := s.allocs.set! v { vl with pad := .err } }
        let cv := { c with frame := { locals := (o, v) :: c.frame.locals }, caught := some (a, conv) }
        modify fun s => { s with reads := [], writes := [] }
        let (g, r) ← guarded (fun g => .mechanism g c.depth) do
          match h.temp with
          | some (t, tty) =>
            if conv.direct then do fullExprD fuel cv (initObject fuel cv v h.inits); pure []
            else do
              -- [dcl.init.ref]/5: a temporary holding the converted value, which the reference binds to
              let tmp ← alloc tty (noCells L tty)
              storeVal { alloc := tmp, path := [] } (← evalR fuel cv (.caughtValue tty))
              markConst c.prog t tmp
              storeVal { alloc := v, path := [] } (.ptr (← addrOf { alloc := tmp, path := [] }))
              pure [(t, tmp)]
          | none => do
            fullExprD fuel cv (initObject fuel cv v h.inits)
            -- [dcl.type.cv]/4: a handler's const variable is a const object
            markConst c.prog o v
            pure []
        let temps ← terminateAt g r
        -- destroyed when the handler exits: the variable, then the temporary it binds
        pure ({ c with frame := { locals := temps ++ (o, v) :: c.frame.locals } }, v :: temps.map (·.2))
    -- [except.handle]/9: the handler is active
    modify fun s => { s with caught := a :: s.caught }
    let r ← attempt do
      let (flow, _) ← execBlock fuel c' h.body
      pure flow
    -- /15: the variable's lifetime ends when the handler exits, after the objects of the handler
    let exits := match r with
      | .ok _ => true
      | .error x => unwinds c.depth x
    if exits then destroyAll fuel c made
    modify fun s => { s with caught := s.caught.erase a }
    -- [except.throw]/4: a point of potential destruction of the exception object, unless the handler
    -- exits by rethrowing; the last of them destroys it
    let rethrown := match r with
      | .error (.thrown b _) => b == a
      | _ => false
    if exits && !rethrown && !(← get).caught.contains a then do
      -- with the temporaries its reference members extended, just after it (S45, `State.ownedBy`)
      let ext := ((← get).ownedBy.lookup a).getD []
      modify fun s => { s with ownedBy := s.ownedBy.filter (·.1 != a) }
      destroyAll fuel c (a :: ext)
    match r with
    | .ok flow => pure flow
    | .error x => throw x

/-- Iteration, [stmt.while], [stmt.do], [stmt.for]. `test` says whether the condition is
checked before the next body. -/
def loop (fuel : Nat) (c : Ctx) (cnd it : Option TExpr) (body : TStmt) (test : Bool) : M Flow :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    tick
    let go ← (if test then
      match cnd with
      | some e => do
        let cv ← fullExprD fuel c (do asInt (← evalR fuel c e))
        pure (cv != 0)
      | none => pure true
      else pure true : M Bool)
    if !go then pure .normal
    else do
      let flow ← exec fuel c body
      match flow with
      | .brk => pure .normal
      | .ret v => pure (.ret v)
      | _ => do
        match it with
        | some e => fullExprD fuel c (evalDiscard fuel c e)
        | none => pure ()
        loop fuel c cnd it body true

/-- S79: iteration whose condition declares a variable ([stmt.while]/2, [stmt.for]/1): each iteration a scope of its own, in
which the declaration's statements `ds` create the decision variable before the condition is evaluated, the substatement and
then (for a `for` statement, also after `continue`, [stmt.for]/1) the expression are executed, and which ends, destroying the
variable in the reverse order of construction ([stmt.dcl]/2, [stmt.jump.general]/2), after them, when the condition yields false,
and on `break`, `return` and an exception leaving it (the note of [stmt.while]/2: "destroyed and created with each iteration"). -/
def loopDecl (fuel : Nat) (c : Ctx) (ds : List TStmt) (cnd : TExpr) (it : Option TExpr) (body : TStmt) : M Flow :=
  match fuel with
  | 0 => stop (.limit "evaluation nested too deeply")
  | fuel + 1 => do
    tick
    let (_, c', made) ← execSeq fuel c ds []
    let r ← attempt (do
      let cv ← fullExprD fuel c' (do asInt (← evalR fuel c' cnd))
      if cv == 0 then pure (some Flow.normal)
      else
        match ← exec fuel c' body with
        | .brk => pure (some Flow.normal)
        | .ret v => pure (some (Flow.ret v))
        | _ => do
          match it with
          | some e => fullExprD fuel c' (evalDiscard fuel c' e)
          | none => pure ()
          pure none : M (Option Flow))
    match r with
    | .error x => do
      if unwinds c.depth x then destroyAll fuel c made
      throw x
    | .ok res => do
      destroyAll fuel c made
      match res with
      | some f => pure f
      | none => loopDecl fuel c ds cnd it body

end

/-- The outcome of running a program: `std::terminate` ends it ([except.terminate], [support.start.term]:
`std::abort`), in the situation its message names. -/
inductive Outcome where
  | exit : Int → Outcome
  | stopped : Stop → Outcome
  | terminate : String → Outcome

/-- The outcome and the bytes the program wrote before it. -/
structure Result where
  outcome : Outcome
  output : List UInt8

/-! S58: moved from `Const.lean`, for the evaluation at termination (`constEvalDestroyCells`). -/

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

/-- The machine's fuel in the constant mode: larger than any depth the policy's limits allow, so they decide
(DESIGN.md "Termination"). -/
def constFuel : Nat := 100000000

/-- S58: the outside object of `o`, with static storage duration, the run-time allocation `x`, for a pointer value at
termination (`termTarget`): `outsideVar`'s where constant evaluation knows its type (`Consts.vals`, `Consts.types`); one whose
type it does not know (an anonymous union variable of a namespace, whose members' addresses constant evaluation forms
through them) is not usable in constant expressions (those are in `Consts.vals`), an allocation of its run-time type
without values, so its reads and modifications are [expr.const.core]/2's as for any such object. -/
def termOutside (rt : State) (o : Obj) (x : Nat) : M Nat := do
  let some cm := (← get).cmode | stop (.internal "an object outside the constant evaluation")
  if (cm.consts.vals.lookup o).isSome || (cm.consts.types.lookup o).isSome then return (← outsideVar o true).alloc
  match (← get).outside.find? (·.obj == o) with
  | some y => pure y.alloc
  | none =>
    let ty := ((rt.allocs[x]?).map (·.ty)).getD (.basic .int)
    let a ← allocRaw ty (noCells (← get).layouts ty)
    modify fun s => { s with outside := { obj := o, alloc := a, usable := false, static := true } :: s.outside }
    pure a

/-- S58 (MODEL.md 9.2's S58 [D]): the allocation of the machine's constant mode at termination for the run-time allocation `x`
that a pointer value of the object being copied (the run-time allocation `self`, copied into `b`) points into, to or past:
the copy itself for `self`; an object with static storage duration, a variable's (`State.globals`) or a temporary's a
reference extends (`State.staticTemps`), as the outside object of its `Obj` (`outsideVar`: usable in constant expressions
or not by the end of translation's tables, its values `Consts.vals`' if it is), so a destructor that reads, writes or
names it meets [expr.const.core]/2 as for any object whose lifetime did not begin within the evaluation; a `type_info`
object as the constant mode's of its type (`constTypeInfo`); a string literal object as one of the constant mode's
(`constStr`), one per run-time object; [I] any other allocation, whose storage has ended (at termination every other
object's has), as an allocation of its type without values whose storage has ended too, a pointer no evaluation may follow
([basic.compound]/6: not valid in later evaluations; an indirection through it is undefined, `derefPtr`, so not constant). -/
def termTarget (prog : Program) (rt : State) (self b x : Nat) : M Nat := do
  if x == self then return b
  match rt.globals.find? (·.2 == x) with
  | some (.typeInfo k, _) =>
    match prog.typeInfos[k]? with
    | some (t, _) => pure (← constTypeInfo t).alloc
    | none => stop (.internal "a type_info object without its entry")
  | some (o, _) => termOutside rt o x
  | none =>
    match rt.staticTemps.find? (·.2 == x) with
    | some (o, _) => termOutside rt o x
    | none =>
      match rt.strings.find? (·.2.2 == x) with
      | some (bs, us, _) => constStr rt.target bs us true
      | none => do
        -- S63: an object with dynamic storage duration still allocated at termination, which the constant mode does not
        -- represent as an object whose lifetime did not begin within the evaluation (MODEL.md 9.2)
        if ((rt.allocs[x]?).map fun al => al.dynamic && al.live).getD false then
          stop (.notYet "a pointer value into an object with dynamic storage duration in an object whose constant destruction is decided at termination")
        let ty := ((rt.allocs[x]?).map (·.ty)).getD (.basic .int)
        let a ← allocRaw ty (noCells (← get).layouts ty)
        kill [a]
        pure a

/-- The allocation a pointer value points into, to or past. -/
def Ptr.alloc? : Ptr → Option Nat
  | .null => none
  | .elem a .. => some a
  | .whole a .. => some a

/-- The pointer value with its allocation mapped by `f`. -/
def Ptr.mapAlloc (f : Nat → Nat) : Ptr → Ptr
  | .null => .null
  | .elem a p i n => .elem (f a) p i n
  | .whole a p past => .whole (f a) p past

/-- S58: a run-time cell as the copy's (`termCopy`): a pointer value into the allocation `f` maps its allocation to, every
other value as it is (integers, floating-point encodings, pointers to members, the records of the dynamic type, whose paths
are within the object, a union's record of its active member, and a cell without a value). -/
def termCell (f : Nat → Nat) : Option Val → Option Val
  | some (.ptr p) => some (.ptr (p.mapAlloc f))
  | v => v

/-- S58: the allocations the pointer values among `cells` point into, to or past, each once. -/
def cellTargets (cells : Array (Option Val)) : List Nat :=
  (cells.toList.filterMap fun
    | some (.ptr p) => p.alloc?
    | _ => none).eraseDups

/-- S58 (MODEL.md 9.2's S58 [D]): the object `o` with static storage duration, the run-time allocation `self` (`al`), as an
allocation of the constant mode created within the evaluation ([expr.const.defns]/3: "if the lifetime of `a` and its
non-mutable subobjects ... were considered to start within `E`"; the subset has no mutable member): its cells with their
values (bit-fields' as stored, unions' records of their active members, the records of the dynamic type), each pointer
value converted by `termTarget`, its construction states and whether it is a const object, as at the start of termination;
a name of `o` in the evaluation designates it (`State.cresult`, as for an object whose initialization is evaluated). -/
def termCopy (prog : Program) (rt : State) (o : Obj) (self : Nat) (al : Alloc) : M Nat := do
  let b ← allocRaw al.ty (noCells (← get).layouts al.ty)
  modify fun s => { s with cresult := some (o, true, b) }
  let m ← (cellTargets al.cells).mapM fun x => do pure (x, ← termTarget prog rt self b x)
  let bl ← getAlloc b
  modify fun s => { s with allocs := s.allocs.set! b { bl with cells := al.cells.map (termCell fun x => (m.lookup x).getD x),
                                                               states := al.states, const := al.const, ended := al.ended,
                                                               vacant := al.vacant, indet := al.indet, repr := al.repr,
                                                               reprWide := al.reprWide,
                                                               constNew := al.constNew,
                                                               -- S81: the padding state, where the machine knows it (S82:
                                                               -- its changed ranges too, `padKnown`; the constant mode reads
                                                               -- no byte, so before S82 copying them was harmless)
                                                               pad := if padKnown al then al.pad else .opaque,
                                                               pads := if padKnown al then al.pads else [],
                                                               implicit := al.implicit, reused := al.reused, partly := al.partly } }
  pure b

/-- S63: [expr.const.core]/2's new-expression bullet at the end of an evaluation in the constant mode: an object a
non-placement new-expression created within it whose storage no delete-expression deallocated ("unless ... the allocated
storage is deallocated within the evaluation of E"). -/
def leaked (s : State) : Bool := s.allocs.any fun a => a.dynamic && a.live

/-- S58: [expr.const.defns]/3's hypothetical expression `E` "whose only effect is to destroy" the object `o` with static
storage duration, the run-time allocation `a` of the state `rt` at the start of termination, evaluated as a core constant
expression in the machine's constant mode on a copy of its cells (`termCopy`; MODEL.md 9.2's S58 [I]: decided once, at the
start of termination, on its values then), as `Eval.constEvalDestroy` evaluates it on `Consts.vals` at a constexpr
variable's declaration: a fresh state from the query of the end of translation (`ConstQuery.ofProgram`), the copy destroyed
by its class's plan (`destroyObj`) in one full-expression; `ok` if it is a core constant expression, else the rule it meets
(`stopWhy`). The run-time state is not changed: the real destruction is the machine's later. -/
def constEvalDestroyCells (q : ConstQuery) (rt : State) (o : Obj) (a : Nat) : Except NotConstant Unit :=
  match rt.allocs[a]? with
  | none => .error (.notYet "an internal stop of the abstract machine (the allocation of an object at termination)")
  | some al =>
    let c : Ctx := { target := q.target, prog := q.prog, frame := {} }
    let go : M Unit := do
      let b ← termCopy q.prog rt o a al
      fullExprD constFuel c (destroyObj constFuel c { alloc := b, path := [] } al.ty)
    let s0 : State := { layouts := q.prog.layouts, target := q.target, stepLimit := 64 * q.steps + 1000000,
                        cmode := some { consts := q.consts, callWhy := q.callWhy, notUsable := q.notUsable,
                                        depth := q.depth, steps := q.steps } }
    match go.run s0 with
    | .ok () s => if leaked s then .error .newStorage else .ok ()
    | .error x _ => .error (stopWhy x)

/-- S58: the candidates at the start of termination for [basic.start.term]/3 beside `Program.constDestruction` (MODEL.md 9.2's
S58 [D]): each constructed complete object with static storage duration (`State.constructed`: variables, static data
members, block variables whose initialization completed, [stmt.dcl]/4, and the temporaries references extend to static
storage duration), within its lifetime, whose destructor is not trivial (`needsDtor`) and whose destruction invokes no
function that is not constexpr (`destroysUser`): one of class type, or an array of them, whose class has a constexpr
destructor ([class.dtor]/9: a defaulted one is; S51: a user-provided one if declared so), with its allocation and object.
An object of a type whose destruction is trivial has constant destruction too, and none of these sequencing rules matter
to it: the machine ends its lifetime after every destruction (`kill`), as before. -/
def termCandidates (prog : Program) (st : State) : List (Nat × Obj) :=
  st.constructed.filterMap fun a =>
    if destroyedLast prog st a then none else
    match st.allocs[a]?, termObj st a with
    | some al, some o => if al.live && needsDtor prog al.ty && !destroysUser prog.consts al.ty then some (a, o) else none
    | _, _ => none

/-- S58: whether the object is usable in constant expressions at the end of translation, as `outsideVarF` decides it. -/
def termUsable (q : ConstQuery) : Obj → Bool
  | .var v => !q.notUsable v
  | o => (q.consts.vals.lookup o).isSome && !q.consts.unusable.contains o

/-- S58: the candidates (`termCandidates`) found to have constant destruction at the start of termination, by
[expr.const.defns]/3's hypothetical destruction on a copy of each one's cells (`constEvalDestroyCells`, the query `q` of the end
of translation): a rule it meets, [implimits]' policy limits included, means it has none; a stop of the evaluation is not in
the reference yet, naming the case (MODEL.md 9.2's S58 [D]). -/
def termFound (prog : Program) (q : ConstQuery) (st : State) : M (List Nat) :=
  (termCandidates prog st).filterMapM fun (a, o) =>
    match constEvalDestroyCells q st o a with
    | .ok () => pure (some a)
    | .error r =>
      if r.stops then stop (.notYet s!"the constant destruction at termination of an object with static storage duration ([basic.start.term]/3, [expr.const.defns]/3): {r.message}")
      else pure none

/-- S58: [basic.start.term]/3, /4: the order in which the termination pass destroys the constructed objects with static
storage duration `cs` (newest first, the reverse order of their deemed construction): those without constant destruction
first, in /4's order; then those found to have it at the start of termination (`found`) that are not usable in constant
expressions; then those usable in constant expressions, `Program.constDestruction`'s (`cd`, S55, S57) with those found to
have it: each group in the reverse order of deemed construction (MODEL.md 9.2's S58 [I]: /3 sequences each after every
other, which two such objects cannot both be; a destructor of one not usable reads only objects usable in constant
expressions, and one's of a usable object only usable objects constructed before it). -/
def termOrder (cs : List Nat) (cd : Nat → Bool) (found : List Nat) (usable : Nat → Bool) : List Nat :=
  cs.filter (fun a => !cd a && !found.contains a) ++ cs.filter (fun a => found.contains a && !usable a) ++
    cs.filter (fun a => cd a || (found.contains a && usable a))

/-- S59: the group of the termination pass (`termOrder`'s) of the constructed object with static storage duration of the
allocation `a`: 0 without constant destruction, destroyed in /4's order; 1 found to have it (`State.termFoundL`) and not usable
in constant expressions; 2 `Program.constDestruction`'s (`destroyedLast`) or found to have it and usable. -/
def termGroup (prog : Program) (q : ConstQuery) (st : State) (a : Nat) : Nat :=
  if destroyedLast prog st a then 2
  else if st.termFoundL.contains a then (if (termObj st a).any (termUsable q) then 2 else 1)
  else 0

/-- S59 (MODEL.md 14's S59 [I]): the termination pass's worklist `rest` (allocations with their groups, `termGroup`, in
`termOrder`'s order: groups ascending) after a destruction during which the objects `fresh` were constructed (newest first, each
block variable before the temporaries it extends): [basic.start.term]/4 applied to the objects whose destruction has not begun,
each fresh one destroyed before every one of its group or a later group not yet begun ([basic.start.term]/3 keeping those
with constant destruction after the others), so in the reverse order of deemed construction within each group; one of a group
already passed (constructed during the destruction of an object with constant destruction) is destroyed next. -/
def termMerge (fresh rest : List (Nat × Nat)) : List (Nat × Nat) :=
  if fresh.isEmpty then rest else
  (fresh.filter (·.2 == 0) ++ rest.filter (·.2 == 0)) ++ (fresh.filter (·.2 == 1) ++ rest.filter (·.2 == 1)) ++
    (fresh.filter (·.2 ≥ 2) ++ rest.filter (·.2 ≥ 2))

/-- S59: the termination pass ([basic.start.term]/1, /3, /4), a worklist: each object destroyed in turn (a block variable's
destruction marked begun, [basic.start.term]/5), then the objects whose construction completed during that destruction (block
variables with static storage duration first initialized then, [stmt.dcl]/3, with the temporaries they extend) merged into the
rest (`termMerge`); `fuel` bounds the number of destructions. -/
def termPass (c : Ctx) (q : ConstQuery) (depth : Nat) : Nat → List (Nat × Nat) → M Unit
  | _, [] => pure ()
  | 0, _ => stop (.limit "too many objects with static storage duration destroyed at termination")
  | fuel + 1, (a, _) :: rest => do
    let blockVar := ((← get).globals.find? (·.2 == a)).bind fun (id, _) =>
      if (c.prog.globals.find? (·.id == id)).any (·.block) then some id else none
    match blockVar with
    | some id => modify fun s => { s with staticGone := id :: s.staticGone }
    | none => pure ()
    let n0 := (← get).constructed.length
    let al ← getAlloc a
    if al.live && needsDtor c.prog al.ty then destroyObj depth c { alloc := a, path := [] } al.ty
    -- S61: a trivial destructor invoked for an object an explicit destructor call destroyed (MODEL.md 9.1 [I])
    else if al.live then checkDestroyEnded c.prog { alloc := a, path := [] }
    let st ← get
    let fresh := st.constructed.take (st.constructed.length - n0)
    termPass c q depth fuel (termMerge (fresh.map fun x => (x, termGroup c.prog q st x)) rest)

/-- [basic.start]: static storage is zero-initialized, then initialized in order of
definition, then `main` is called. -/
def run (t : Target) (prog : Program) (depth : Nat := 200000) : Result :=
  let go : M Val := do
    for g in prog.globals do
      let a ← alloc g.ty (zeroCells prog.layouts g.ty)
      -- S81: static storage duration, zero-initialized, its padding bits too ([basic.start.static]/2, [dcl.init.general]/5)
      let al ← getAlloc a
      modify fun s => { s with globals := (g.id, a) :: s.globals, allocs := s.allocs.set! a { al with pad := .zero } }
      -- MODEL.md 9.1: outside its lifetime until its dynamic initialization ([basic.life]/7, its note)
      g.unconstructed.forM fun p => setStateAt { alloc := a, path := p } .unconstructed
    let c : Ctx := { target := t, prog := prog, frame := {} }
    -- [basic.start.static]/2: zero-initialization (the allocation) and constant initialization
    -- strongly happen before any dynamic initialization; [basic.start.dynamic]/3: the ordered
    -- dynamic initializations of one translation unit happen in the order of the definitions,
    -- here all before `main` ([basic.start.dynamic]/5, implementation-defined)
    -- [stmt.dcl]/3: a block variable's dynamic initialization is not one of these
    -- [class.temporary]/6: the temporaries a variable's initialization extends, recorded with it
    let owning (id : Obj) (m : M Unit) : M Unit := do
      let outer := (← get).extended
      modify fun s => { s with extended := [] }
      m
      modify fun s => { s with extendedBy := (id, s.extended) :: s.extendedBy, extended := outer }
    -- [expr.const.core]/9: the constant initializations' values are constant expressions' (`State.constPhase`)
    modify fun s => { s with constPhase := true }
    for g in prog.globals.filter (·.constant) do
      match (← get).globals.lookup g.id with
      | some a => do
        owning g.id (fullExprD depth c (initObject depth c a g.inits))
        markConst prog g.id a
      | none => pure ()
    modify fun s => { s with constPhase := false }
    for g in prog.globals.filter (!·.block) do
      match (← get).globals.lookup g.id with
      | some a => do
        if !g.constant then do
          -- [basic.start.dynamic]/8: an initialization that exits via an exception invokes std::terminate
          let (gd, r) ← guarded (fun gd => .init gd) (owning g.id (fullExprD depth c (initObject depth c a g.inits)))
          terminateAt gd r
          markConst prog g.id a
        -- [basic.start.term]/4: in the order of the definitions, a statically initialized object as
        -- if dynamically initialized, the temporaries it extends just before it ([class.temporary]/11); a
        -- type_info object is never destroyed ([expr.typeid]/1: unspecified, as the Itanium C++ ABI's)
        let ext := ((← get).extendedBy.lookup g.id).getD []
        match g.id with
        | .typeInfo _ => pure ()
        | _ => modify fun s => { s with constructed := a :: ext ++ s.constructed }
      | none => pure ()
    match prog.main.bind prog.def? with
    | some f => do
      let r ← call depth c f [] .void none
      -- [basic.start.term]/1, /4: returning from main destroys the constructed objects with static
      -- storage duration, in the reverse order of their deemed construction; [stmt.dcl]/4: a block
      -- variable only if it was constructed
      modify fun s => { s with terminating := true }
      -- [basic.start.term]/3: an object with constant destruction after every other one (S55: those whose destruction
      -- invokes a user-provided constexpr destructor, `Program.constDestruction`; (S57) the temporaries of constexpr
      -- references among them, before destroyed just after their reference); (S58) the others whose destruction is not
      -- trivial and invokes no function that is not constexpr (`termCandidates`), each found to have it or not at the start
      -- of termination ([basic.start.term]/1: after main returns, before any destruction; MODEL.md 9.2's S58 [I]) by
      -- [expr.const.defns]/3's hypothetical destruction on a copy of its cells (`constEvalDestroyCells`), a stop of it not in
      -- the reference yet; the order of `termOrder`
      -- (S59) a worklist (`termPass`): an object first constructed during termination (a block variable with static
      -- storage duration, [stmt.dcl]/3; before, a limit of the machine), its constant destruction decided when its
      -- initialization completes (`Ctx.termEval`, `termDecide`), destroyed after the destruction in progress and before
      -- every object whose destruction has not begun, by groups (`termMerge`; MODEL.md 14's S59 [I])
      let st ← get
      let cd (a : Nat) : Bool := destroyedLast prog st a
      let q := Elab.ConstQuery.ofProgram t prog
      let found ← termFound prog q st
      modify fun s => { s with termFoundL := found }
      let order := termOrder st.constructed cd found (fun a => (termObj st a).any (termUsable q))
      let st ← get
      termPass { c with termEval := some (constEvalDestroyCells q) } q depth depth (order.map fun a => (a, termGroup prog q st a))
      kill ((← get).globals.map (·.2))
      pure r
    | none => stop (.internal "no main")
  -- the state is kept when the machine stops, so that the output written so far survives
  match go.run { layouts := prog.layouts, target := t } with
  | .ok (.int v) s => { outcome := .exit v, output := s.output.reverse }
  | .ok _ s => { outcome := .stopped (.internal "main did not return an int"), output := s.output.reverse }
  | .error (.terminate m) s => { outcome := .terminate m, output := s.output.reverse }
  -- the stack unwound when no handler is found ([except.handle]/8, the policy)
  | .error (.thrown _ { term := some m, .. }) s => { outcome := .terminate m, output := s.output.reverse }
  | .error (.thrown ..) s => { outcome := .stopped (.internal "an exception for a handler that left the program"), output := s.output.reverse }
  | .error e s => { outcome := .stopped e, output := s.output.reverse }

end Cxx.Eval
