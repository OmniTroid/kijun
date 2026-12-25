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
// end of the full-expression, the others when the function exits.
enum class ParamEnd : u8 { Itanium };

// [class.copy.assign]/12, unspecified: whether the implicitly-defined copy or move assignment operator
// assigns a virtual base class subobject more than once (VBaseAssign in Policy.lean). EachBase: each
// implicitly-defined assignment operator assigns its direct base classes, virtual ones included, so a
// virtual base class subobject reached through several is assigned once by each, as Clang and GCC do.
// Once: the operator of the class of the object assigned assigns each virtual base class subobject
// once, first; those of its base classes, called for base class subobjects, do not.
enum class VBaseAssign : u8 { EachBase, Once };

struct Policy {
  Order order = Order::LeftToRight;
  ParamEnd paramEnd = ParamEnd::Itanium;
  VBaseAssign vbaseAssign = VBaseAssign::EachBase;
};
