#pragma once
#include "support/base.h"

// Mirrors formal/Cxx/Policy.lean: the policy object (DESIGN.md, component 1), the choices the
// draft leaves to the implementation or leaves open. Semantic analysis reads it and records its
// decisions in the typed tree; the abstract machine executes them and never chooses itself.

// An order for evaluations the draft does not order: the unsequenced operands of most operators
// ([intro.execution]/10) and the indeterminately sequenced initializations of the parameters of
// a call ([expr.call]/8). Either is one of the executions the draft allows (MODEL.md 14, [I]).
enum class Order : u8 { LeftToRight, RightToLeft };

// [expr.call]/7, implementation-defined: whether a parameter is destroyed when the function exits
// or at the end of the full-expression containing the call. Itanium: as the Itanium C++ ABI does,
// and Clang and GCC with it, a parameter of a class type whose destructor is not trivial at the
// end of the full-expression, the others when the function exits; [D] (S45) a parameter of a class
// type with a reference member, of its own or of a subobject, at the end of the full-expression
// too, where Clang and GCC destroy the temporary it binds (ParamEnd.itanium in Policy.lean). AtExit (S46): every
// parameter when its function exits, the temporaries its reference members bind just after it (ParamEnd.atExit).
enum class ParamEnd : u8 { Itanium, AtExit };

// [class.copy.assign]/12, unspecified: whether the implicitly-defined copy or move assignment operator
// assigns a virtual base class subobject more than once (VBaseAssign in Policy.lean). EachBase: each
// implicitly-defined assignment operator assigns its direct base classes, virtual ones included, so a
// virtual base class subobject reached through several is assigned once by each, as Clang and GCC do.
// Once: the operator of the class of the object assigned assigns each virtual base class subobject
// once, first; those of its base classes, called for base class subobjects, do not.
enum class VBaseAssign : u8 { EachBase, Once };

// [except.handle]/7, /8, [except.terminate]/2, implementation-defined: whether the stack is unwound before
// std::terminate when no matching handler is found, and how far when the search for a handler leaves
// the body of a function with a non-throwing exception specification (TerminateUnwind in Policy.lean).
// Itanium: as Clang and GCC do on the Itanium C++ ABI, not unwound when no handler is found, unwound up
// to the non-throwing function, its own automatic objects not destroyed. Full: unwound, up to main's
// objects or those of the initialization of a non-block variable when no handler is found, and the
// non-throwing function's own automatic objects too.
enum class TerminateUnwind : u8 { Itanium, Full };

struct Policy {
  Order order = Order::LeftToRight;
  ParamEnd paramEnd = ParamEnd::Itanium;
  VBaseAssign vbaseAssign = VBaseAssign::EachBase;
  TerminateUnwind terminateUnwind = TerminateUnwind::Itanium;
  // [implimits], implementation-defined (S52; Policy.constexprDepth, constexprSteps in Policy.lean): the depth of
  // recursive constexpr function invocations in one constant evaluation ("Recursive constexpr function invocations
  // [512]", Clang's -fconstexpr-depth and GCC's -fconstexpr-depth= default) and the full-expressions evaluated
  // within one core constant expression ("[1 048 576]", Clang's -fconstexpr-steps default); exceeding either is
  // [expr.const.core]/2's limits bullet. --constexpr-depth N, --constexpr-steps N.
  u32 constexprDepth = 512;
  u32 constexprSteps = 1048576;
};
