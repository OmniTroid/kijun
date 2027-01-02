#pragma once
#include "lang.h"

// The types the event log's schema (schema/events.schema) names as written by hand, and the
// printers its generated printer calls (events.h). Mirrors formal/Cxx/Sema/EventTypes.lean.
namespace lang {
namespace lookup {

// The kind of scope (Region in EventTypes.lean): the namespace scope of the global namespace
// ([basic.scope.namespace]/1), the scope of a namespace other than the global one (named or unnamed), a block scope, a class scope, a
// complete-class context of a class ([class.mem.general]/7), an enumeration scope
// ([basic.scope.enum]/1), or the function parameter scope of a parameter-declaration-clause
// ([basic.scope.param]/1), entered again for the function body.
enum class Region : u8 { Namespace, Block, Class, Complete, Enum, Param, NamedNs };
// A region with its class or its namespace, as the reference's Region holds it: the schema's `Region`.
struct ScopeRegion {
  Region r = Region::Namespace;
  ClassId cls;
  NsId ns;
};

// What a name is, as far as the parser needs to know: a type-name (and whether a typedef-name),
// something that is not a type, a namespace-name ([namespace.def.general]/2: the namespace, and
// the scope its first definition opened, which every definition extending it enters again,
// [basic.scope.namespace]/1), a namespace alias ([namespace.alias]/3: the namespace it denotes, its
// underlying entity, /4, and that namespace's scope; an alias introduces no entity, MODEL.md 3), or
// nothing.
struct Kind {
  enum K : u8 { None, Type, NonType, Namespace, NsAlias } k = None;
  TypeId ty = 0;
  bool typedef_ = false;
  // For a typedef-name, whether its type is const-qualified at the top level: the type a type alias
  // denotes is `const` and `ty` ([dcl.type.cv]/1); never for an array type, which has the const in its
  // elements, a reference type ([dcl.ref]/1), a class's or an enumeration's own name (Kind.type in
  // EventTypes.lean).
  bool cq = false;
  NsId ns;
  ScopeId scope;
  static Kind type(TypeId t, bool td = false, bool cq = false) { Kind x; x.k = Type; x.ty = t; x.typedef_ = td; x.cq = cq; return x; }
  static Kind nonType() { Kind x; x.k = NonType; return x; }
  static Kind nspace(NsId n, ScopeId s) { Kind x; x.k = Namespace; x.ns = n; x.scope = s; return x; }
  static Kind nsAlias(NsId n, ScopeId s) { Kind x; x.k = NsAlias; x.ns = n; x.scope = s; return x; }
  bool isType() const { return k == Type; }
  // A namespace-name: a namespace's or a namespace alias's ([namespace.def.general]/1, the grammar;
  // Kind.isNamespace). Its namespace and scope are `ns` and `scope` (Kind.nsOf?).
  bool isNamespace() const { return k == Namespace || k == NsAlias; }
};

// The ref-qualifier of a member function ([dcl.fct]/1): 0 for `&`, 1 for `&&`, -1 for none
// (RefQual in EventTypes.lean).
using RefQual = int;

// A list field of an event: a range of a pool of the log.
struct Span { u32 from = 0, n = 0; };

// What the printers need: the types. An ID, a class's or an enumeration's included, prints as its
// index (printId).
struct PrintCx {
  const Types* types;
};

inline void printId(FILE* f, u32 v) { fprintf(f, "%u", v); }
inline void printBool(FILE* f, bool b, const PrintCx&) { fputs(b ? "true" : "false", f); }
inline void printString(FILE* f, Str s, const PrintCx&) { fprintf(f, "%.*s", (int)s.n, s.p); }
inline void printNat(FILE* f, u32 n, const PrintCx&) { fprintf(f, "%u", n); }
template <class F>
void printOption(FILE* f, bool has, F print) {
  if (has) print();
  else fputs("-", f);
}
template <class F>
void printList(FILE* f, Span s, F print) {
  fputs("[", f);
  for (u32 i = 0; i < s.n; i++) {
    if (i) fputs(",", f);
    print(s.from + i);
  }
  fputs("]", f);
}

inline void printAccess(FILE* f, Access a, const PrintCx&) {
  fputs(a == Access::Public ? "public" : a == Access::Protected ? "protected" : "private", f);
}

inline void printBasic(FILE* f, Basic b) {
  static const char* const names[] = {
      "void", "bool", "char", "signed char", "unsigned char", "short", "unsigned short", "int",
      "unsigned int", "long", "unsigned long", "long long", "unsigned long long", "wchar_t",
      "char8_t", "char16_t", "char32_t", "float", "double", "long double", "nullptr_t"};
  fputs(names[(u32)b], f);
}

inline void printTy(FILE* f, TypeId t, const PrintCx& cx) {
  const Type& x = (*cx.types)[t];
  const char* c = x.c ? "const " : "";
  switch (x.kind) {
    case TyKind::Basic: printBasic(f, x.basic); return;
    case TyKind::Ptr: fprintf(f, "ptr(%s", c); printTy(f, x.inner, cx); fputs(")", f); return;
    case TyKind::Array: fprintf(f, "array(%s", c); printTy(f, x.inner, cx); fprintf(f, ",%u)", x.bound); return;
    case TyKind::Ref: fprintf(f, x.bound == 1 ? "rref(%s" : "ref(%s", c); printTy(f, x.inner, cx); fputs(")", f); return;
    case TyKind::Enum: fprintf(f, "enum%u", x.enm.v); return;
    case TyKind::Class: fprintf(f, "class%u", x.cls.v); return;
    case TyKind::MemPtr: fprintf(f, "memptr(class%u,%s", x.cls.v, c); printTy(f, x.inner, cx); fputs(")", f); return;
    case TyKind::Func:   // S92: the return type, the parameter types and `C` for C language linkage (printTy in EventTypes.lean)
      fputs(x.bound == 1 ? "func(const " : "func(", f); printTy(f, x.inner, cx); fputs(";", f);   // S93: a const return type
      for (u32 k = 0; k < x.psN; k++) { if (k) fputs(",", f); printTy(f, cx.types->params[x.ps + k], cx); }
      fputs(x.c ? ";C)" : ")", f); return;
  }
}

inline void printRefQual(FILE* f, RefQual q, const PrintCx&) { fputs(q < 0 ? "none" : q == 0 ? "&" : "&&", f); }

inline void printKind(FILE* f, const Kind& k, const PrintCx& cx) {
  if (k.k == Kind::None) { fputs("none", f); return; }
  if (k.k == Kind::NonType) { fputs("nontype", f); return; }
  if (k.k == Kind::Namespace) { fprintf(f, "namespace(%u,%u)", k.ns.v, k.scope.v); return; }
  if (k.k == Kind::NsAlias) { fprintf(f, "namespaceAlias(%u,%u)", k.ns.v, k.scope.v); return; }
  fputs(k.typedef_ ? "typedef(" : "type(", f);
  if (k.cq) fputs("const ", f);
  printTy(f, k.ty, cx);
  fputs(")", f);
}

inline void printRegion(FILE* f, ScopeRegion r, const PrintCx&) {
  switch (r.r) {
    case Region::Namespace: fputs("namespace", f); return;
    case Region::NamedNs: fprintf(f, "namespace(%u)", r.ns.v); return;
    case Region::Block: fputs("block", f); return;
    case Region::Class: fprintf(f, "class(%u)", r.cls.v); return;
    case Region::Complete: fprintf(f, "complete(%u)", r.cls.v); return;
    case Region::Enum: fputs("enumeration", f); return;
    case Region::Param: fputs("parameter", f); return;
  }
}

}  // namespace lookup
}  // namespace lang
