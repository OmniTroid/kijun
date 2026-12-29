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
  function exits. [D] (S45) A parameter whose type is a class with a reference member, of its own or of a
  subobject, is also destroyed at the end of the full-expression: a temporary that member binds persists for the
  parameter's lifetime ([class.temporary]/6), and Clang and GCC destroy it at the end of the full-expression
  containing the call (they pass such a class, if trivially copyable, in registers, the callee's parameter a copy
  of a temporary of the caller's, [class.temporary]/3, whose temporary member binds). Only a read of such a parameter
  through a pointer after its function returned sees the difference: undefined in their binaries, defined here. -/
  | itanium
  /-- (S46) Every parameter is destroyed when its function exits ([stmt.return], [except.ctor]), in the reverse order of
  the parameters' construction, the temporaries its reference members bind just after it ([class.temporary]/6, /11);
  `--param-end exit`. An execution the draft allows as the other choice is: either is the implementation's to define. -/
  | atExit
  deriving BEq, Repr, DecidableEq

def ParamEnd.byName : String → Option ParamEnd
  | "itanium" => some .itanium
  | "exit" => some .atExit
  | _ => none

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

/-- [except.handle]/7, /8, [except.terminate]/2, implementation-defined: whether the stack is unwound
before `std::terminate` is invoked when no matching handler is found, and how far when the search for a
handler leaves the body of a function with a non-throwing exception specification (unwound, unwound
partially, or not at all). Every other situation that invokes `std::terminate` does not unwind the
stack further (/2). -/
inductive TerminateUnwind where
  /-- As Clang and GCC do on the Itanium C++ ABI (MODEL.md 14, the probes): when no handler is found,
  the stack is not unwound; when the search leaves a non-throwing function, it is unwound up to that
  function: the objects of the functions it called are destroyed, its own automatic objects are not. -/
  | itanium
  /-- The stack is unwound: when no handler is found, every automatic object is destroyed, up to those
  of `main` or of the initialization of a non-block variable; when the search leaves a non-throwing
  function, its own automatic objects too. -/
  | full
  deriving BEq, Repr, DecidableEq

def TerminateUnwind.byName : String → Option TerminateUnwind
  | "itanium" => some .itanium
  | "full" => some .full
  | _ => none

/-- Whether the stack is unwound when no handler is found. -/
def TerminateUnwind.uncaught : TerminateUnwind → Bool
  | .itanium => false
  | .full => true

/-- Whether the automatic objects of the non-throwing function whose body the search leaves are
destroyed before `std::terminate`; those of the functions it called are in either case. -/
def TerminateUnwind.own : TerminateUnwind → Bool
  | .itanium => false
  | .full => true

structure Policy where
  /-- The order of the evaluations the draft leaves unsequenced or indeterminately sequenced. -/
  order : Order := .leftToRight
  /-- When a parameter is destroyed. -/
  paramEnd : ParamEnd := .itanium
  /-- How often an implicitly-defined assignment operator assigns a virtual base class subobject. -/
  vbaseAssign : VBaseAssign := .eachBase
  /-- How far the stack is unwound before `std::terminate`. -/
  terminateUnwind : TerminateUnwind := .itanium
  /-- [implimits], implementation-defined (S52): the depth of recursive constexpr function invocations in one
  constant evaluation, "Recursive constexpr function invocations [512]", as Clang's `-fconstexpr-depth` and GCC's
  `-fconstexpr-depth=` default to (`--constexpr-depth N`). An evaluation that would invoke one deeper is not a core
  constant expression ([expr.const.core]/2: "an expression that would exceed the implementation-defined limits"). -/
  constexprDepth : Nat := 512
  /-- [implimits], implementation-defined (S52): the full-expressions evaluated within one core constant expression,
  "Full-expressions evaluated within a core constant expression [1 048 576]", as Clang's `-fconstexpr-steps` defaults
  to (Clang counts its own steps; GCC has `-fconstexpr-loop-limit=262144` and `-fconstexpr-ops-limit=33554432`
  instead; `--constexpr-steps N`). An evaluation that would evaluate more is not a core constant expression
  ([expr.const.core]/2). -/
  constexprSteps : Nat := 1048576
  deriving Repr

def Policy.default : Policy := {}

end Cxx
