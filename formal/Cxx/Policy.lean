/-! The policy object (DESIGN.md, component 1): the choices the draft leaves to the implementation
or leaves open, made once and documented here. The properties of the target are `Cxx.Target`.
Semantic analysis reads the policy and records its decisions in the typed tree; the abstract
machine executes those decisions and never chooses itself. Mirrored by `lang::Policy` in
`src/lang/lang.h`. -/
namespace Cxx

/-- An order for evaluations that the draft does not order. [intro.execution]/10: the operands of
most operators are unsequenced; [expr.call]/8: the initializations of the parameters of a call are
indeterminately sequenced. Either order is one of the executions the draft allows; the policy
picks one for every such construct of the program, so that a test can run a program under each
(MODEL.md 14, [I]). -/
inductive Order where
  /-- The evaluations in the order they are written: first operand first, first argument first. -/
  | leftToRight
  /-- The last first. -/
  | rightToLeft
  deriving BEq, Repr, DecidableEq

def Order.byName : String → Option Order
  | "ltr" => some .leftToRight
  | "rtl" => some .rightToLeft
  | _ => none

/-- [expr.call]/7, implementation-defined: whether a parameter is destroyed when the function
exits or at the end of the full-expression containing the call. -/
inductive ParamEnd where
  /-- As the Itanium C++ ABI does, and Clang and GCC with it: a parameter whose type is a class
  with a destructor that is not trivial at the end of the full-expression, the others when the
  function exits. -/
  | itanium
  deriving BEq, Repr, DecidableEq

/-- [class.copy.assign]/12, unspecified: whether the implicitly-defined copy or move assignment
operator assigns a virtual base class subobject more than once (MODEL.md 14). -/
inductive VBaseAssign where
  /-- Each implicitly-defined assignment operator assigns the direct base classes of its class, virtual
  ones included, by their assignment operators, so a virtual base class subobject reached through
  several direct base classes is assigned once by each: as Clang and GCC do. -/
  | eachBase
  /-- The implicitly-defined assignment operator of the class of the object assigned assigns each of
  its virtual base class subobjects once, first, in the order of their initialization
  ([class.base.init]/15); those of its base classes, called for base class subobjects, do not. -/
  | once
  deriving BEq, Repr, DecidableEq

def VBaseAssign.byName : String → Option VBaseAssign
  | "each" => some .eachBase
  | "once" => some .once
  | _ => none

structure Policy where
  /-- The order of the evaluations the draft leaves unsequenced or indeterminately sequenced. -/
  order : Order := .leftToRight
  /-- When a parameter is destroyed. -/
  paramEnd : ParamEnd := .itanium
  /-- How often an implicitly-defined assignment operator assigns a virtual base class subobject. -/
  vbaseAssign : VBaseAssign := .eachBase
  deriving Repr

def Policy.default : Policy := {}

end Cxx
