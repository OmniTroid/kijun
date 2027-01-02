#pragma once
#include "overload.h"

// Whether a handler matches an exception object ([except.handle]/3), a pure function of the type of the
// exception object, the type of the handler and a table semantic analysis writes into the program for
// each class thrown, as an object or through a pointer (Program::excClasses): its unambiguous public
// base classes, each with a path of base-specifiers to its subobject. The machine applies it to the
// handlers of each try block, in order ([except.handle]/4), and the conversion it gives initializes the
// handler's variable ([except.handle]/15). Mirrors formal/Cxx/Sema/Except.lean (MODEL.md 14).
namespace lang::except {

// An unambiguous public base class of a class thrown, with a path of base-specifiers to its subobject,
// the first one (View.path?); in Program::excBases.
struct ExcBase {
  lookup::ClassId cls{};
  u32 path[kMaxPath] = {};
  u32 pathN = 0;
};
// A class that is thrown and its unambiguous public base classes ([except.handle]/3): each class of
// which it has exactly one base class subobject ([class.member.lookup]/10), public by the most
// accessible path ([class.paths]/1, AccessView::subAccess), in Program::excBases (ExcClass).
struct ExcClass {
  lookup::ClassId cls{};
  u32 from = 0, n = 0;
};

// How the handler's variable is initialized from an exception object it matches ([except.handle]/15;
// Conv in Except.lean): from the exception object (Same; Qual, a qualification conversion), from its
// base class subobject at `base` (Base), from its value converted: a pointer to an object of class `cls`
// to a pointer to its base class subobject at `base` (PtrBase), a pointer to a pointer to void (ToVoid),
// std::nullptr_t to the null pointer or null member pointer value (Null); or, for `...`, nothing (Any).
enum class ConvKind : u8 { Same, Qual, Base, PtrBase, ToVoid, Null, Any };
struct Conv {
  ConvKind kind = ConvKind::Same;
  lookup::ClassId cls{};
  const ExcBase* base = nullptr;
};

// The tables of the classes thrown (Program::excClasses, excBases).
struct Tables {
  const Vec<ExcClass>* classes;
  const Vec<ExcBase>* bases;
  // The unambiguous public base class `b` of `d` (baseOf).
  const ExcBase* baseOf(lookup::ClassId d, lookup::ClassId b) const {
    for (u32 i = 0; i < classes->n; i++)
      if ((*classes)[i].cls == d) {
        const ExcClass& c = (*classes)[i];
        for (u32 k = 0; k < c.n; k++)
          if ((*bases)[c.from + k].cls == b) return &(*bases)[c.from + k];
        return nullptr;
      }
    return nullptr;
  }
};

// [except.handle]/3: whether a handler of type `h` (after the adjustment of /2; a reference type for a
// reference) matches an exception object of type `e` (without top-level cv-qualifiers), and how its
// variable is then initialized (matchConv in Except.lean).
inline bool matchConv(const Types& types, const Tables& tab, TypeId h, TypeId e, Conv& out) {
  TypeId t = h;
  bool isRef = false, toConst = false;
  if (types[h].kind == TyKind::Ref) {
    t = types[h].inner;
    isRef = true;
    toConst = types[h].c;
  }
  if (t == e) {
    out = Conv{ConvKind::Same};
    return true;
  }
  const Type& tt = types[t];
  const Type& et = types[e];
  if (tt.kind == TyKind::Class && et.kind == TyKind::Class) {
    const ExcBase* b = tab.baseOf(et.cls, tt.cls);
    if (!b) return false;
    out = Conv{ConvKind::Base, et.cls, b};
    return true;
  }
  // the third and fourth bullets: `cv T` or `const T&`
  if (isRef && !toConst) return false;
  if ((tt.kind == TyKind::Ptr || tt.kind == TyKind::MemPtr) && types.isBasic(e, Basic::NullptrT)) {
    out = Conv{ConvKind::Null};
    return true;
  }
  if (tt.kind == TyKind::Ptr && et.kind == TyKind::Ptr) {
    if (overload::qualConv(types, e, t)) {
      out = Conv{ConvKind::Qual};
      return true;
    }
    // [conv.ptr]/2: to a pointer to void, keeping the qualification ([conv.qual]); from an object pointer type only (S92)
    if (types.isBasic(tt.inner, Basic::Void)) {
      if (!(tt.c || !et.c) || types[et.inner].kind == TyKind::Func) return false;
      out = Conv{ConvKind::ToVoid};
      return true;
    }
    // [conv.ptr]/3: to a pointer to an unambiguous public base class, then [conv.qual]
    const Type& ti = types[tt.inner];
    const Type& ei = types[et.inner];
    if (ti.kind == TyKind::Class && ei.kind == TyKind::Class && (tt.c || !et.c)) {
      const ExcBase* b = tab.baseOf(ei.cls, ti.cls);
      if (!b) return false;
      out = Conv{ConvKind::PtrBase, ei.cls, b};
      return true;
    }
    return false;
  }
  if (tt.kind == TyKind::MemPtr && et.kind == TyKind::MemPtr && overload::qualConv(types, e, t)) {
    out = Conv{ConvKind::Qual};
    return true;
  }
  return false;
}

// A handler, `any` for `...`, which matches any exception ([except.handle]/5; handles).
inline bool handles(const Types& types, const Tables& tab, bool any, TypeId h, TypeId e, Conv& out) {
  if (any) {
    out = Conv{ConvKind::Any};
    return true;
  }
  return matchConv(types, tab, h, e, out);
}

// Whether a reference handler binds to the exception object or its base class subobject rather than to
// a temporary holding the converted value ([dcl.init.ref]/5; Conv.direct).
inline bool direct(const Conv& c) {
  return c.kind == ConvKind::Same || c.kind == ConvKind::Qual || c.kind == ConvKind::Base || c.kind == ConvKind::Any;
}

}  // namespace lang::except
