// Mirrors formal/Cxx/Syntax/Parser.lean. Each function names the grammar production it
// implements.
#include "lookup.h"

namespace lang {
namespace {

using lex::TokKind;
using lex::Token;
using lookup::ClassKey;
using lookup::EnumId;
using lookup::EventId;

const char* const kTypeKeywords[] = {"void",  "bool",   "char",    "short",   "int",      "long",     "signed",
                                     "unsigned", "float", "double", "wchar_t", "char8_t", "char16_t", "char32_t"};
const u32 kDepthLimit = 4000;  // policy: nesting limit

// The decl-specifiers ([dcl.spec.general]/1) the subset does not model yet outside the places that
// take them: a declaration that starts with one is rejected as not in the reference yet, not read
// as an expression. Mirrors laterSpecifiers in Parser.lean.
const char* const kLaterSpecifiers[] = {"volatile", "static",   "extern",   "inline",    "constexpr", "auto",
                                        "register", "thread_local", "decltype", "typename", "consteval",
                                        "constinit", "mutable", "virtual", "friend", "alignas"};
// [dcl.constexpr]/1, [dcl.inline]/1: the messages for `constexpr` on a declaration that is neither the definition
// of a variable nor the declaration of a function, for `inline` on one of neither a function nor a variable, and
// on a block scope declaration, and the stop for a constexpr function (constexprNotVariable, inlineNotVariable,
// inlineInBlock and constexprFunction in Parser.lean).
const char* const kConstexprNotVariable =
    "'constexpr' applies only to the definition of a variable or the declaration of a function ([dcl.constexpr]/1)";
const char* const kInlineNotVariable = "'inline' applies only to the declaration of a function or a variable ([dcl.inline]/1)";
const char* const kInlineInBlock = "'inline' on a block scope declaration ([dcl.inline]/1)";
// [expr.alignof]/1: the message for `alignof(T(...))` whose parenthesized tokens begin with a
// parameter-declaration-clause (alignofNofun in Parser.lean).
// S77: leadNoDeclarator, leadNoMemberDeclarator and leadOther in Parser.lean.
const char* const kLeadNoDeclarator =
    "an attribute-specifier-seq at the start of a simple-declaration needs an init-declarator-list, whose entities it appertains to ([dcl.pre]/1, /4)";
const char* const kLeadNoMemberDeclarator =
    "the attribute-specifier-seq of a member-declaration shall not appear if its member-declarator-list is omitted ([class.mem.general]/18)";
const char* const kLeadOther =
    "an attribute-specifier-seq with an alignment-specifier at the start of a declaration that declares no variable or class data member ([dcl.pre]/1, [dcl.align]/1)";
const char* const kAlignofNofun =
    "the operand of alignof shall be a nofun-type-id ([expr.unary.general]/1, [expr.alignof]/1), and a type-id whose abstract declarator begins with a parameter-declaration-clause is none ([dcl.name]/1)";
// [class.mem.general]/1: a member-declarator whose `(` begins no parameter-declaration-clause (memberParenInit in
// Parser.lean).
const char* const kMemberParenInit =
    "a member-declarator has no initializer in parentheses ([class.mem.general]/1), and what follows the '(' is no parameter-declaration-clause ([dcl.fct]/1, [dcl.ambig.res]/1)";
// The stop for an immediate function ([dcl.constexpr]/2, [expr.const.imm]; immediateFunction in Parser.lean, S51; before
// S51 every constexpr function stopped).
const char* const kImmediateFunction = "an immediate function is not in the reference yet";
// [dcl.fct]/11 (functionReturnsFunction, functionReturnsArray in Parser.lean, S92)
const char* const kFunctionReturnsFunction = "a function shall not have a return type of type function ([dcl.fct]/11)";
const char* const kFunctionReturnsArray = "a function shall not have a return type of type array ([dcl.fct]/11)";
// S92: [dcl.fct]/6, [dcl.fct.default]/3, [dcl.fct]/1 (fnQualifierHere, defaultNotHere, fnConstReturn in Parser.lean)
const char* const kFnQualifierHere = "a function type with a cv-qualifier-seq or a ref-qualifier shall appear only as a non-static member function's, the one a pointer to member refers to, the top-level one of a function typedef declaration or alias-declaration, or in a template argument ([dcl.fct]/6)";
const char* const kDefaultNotHere = "a default argument shall be specified only in the parameter-declaration-clause of a function declaration, not within a declarator or abstract-declarator of a parameter-declaration ([dcl.fct.default]/3)";
const char* const kFnConstReturn = "a function type with a const-qualified return type is not in the reference yet";
// S93 (paramPtrArray, fnTypedefDefinition in Parser.lean)
const char* const kParamPtrArray = "a parameter of type pointer to or reference to an array is not in the reference yet";
const char* const kQualifiedInParens = "a qualified declarator-id in a parenthesized declarator is not in the reference yet";
const char* const kFnTypedefDefinition = "a typedef of function type shall not be used to define a function ([dcl.fct]/19)";
const char* const kFnTypedefInit = "an initializer in the declaration of a function through a typedef-name of function type is not in the reference yet";
const char* const kFnTypedefLinkage = "a function declared through a typedef-name of a function type of another language linkage is not in the reference yet";
const char* const kConstexprTwice =
    "at most one of 'constexpr', 'consteval' and 'constinit' in a decl-specifier-seq ([dcl.spec.general]/2)";
const char* const kConstexprMember = "'constexpr' on a non-static data member, which is not a variable ([dcl.constexpr]/1)";
// [dcl.stc]/1: the message for `static` in a simple-declaration without init-declarators that is not an
// anonymous union (staticNoDeclarator in Parser.lean).
const char* const kStaticNoDeclarator =
    "'static' in a declaration without init-declarators, which only an anonymous union may be ([dcl.stc]/1, /4)";
// [dcl.type.cv]/1: the message for a simple-declaration or a member-declaration whose decl-specifier-seq has
// `const` and that has no declarator (cvNoDeclarator in Parser.lean).
const char* const kCvNoDeclarator =
    "a declaration with 'const' in its decl-specifier-seq declares no declarator ([dcl.type.cv]/1: its init-declarator-list or member-declarator-list shall not be empty)";
// [class.static.general]/2: the message for `static` on a member declared outside its class.
const char* const kStaticMemberOutside =
    "'static' on a declaration of a member outside the member-specification of its class ([class.static.general]/2)";
// [dcl.pre]/12: the message for a static_assert-message that is a string-literal with an encoding-prefix
// (staticAssertPrefix in Parser.lean).
const char* const kStaticAssertPrefix =
    "a static_assert-message that is a string-literal with an encoding-prefix is not an unevaluated-string ([lex.string.uneval]/1), and as an expression it has no member 'size' ([dcl.pre]/12)";
// [stmt.pre]/1: the message for a static_assert-declaration as an init-statement (forInitStaticAssert).
const char* const kForInitStaticAssert =
    "an init-statement is an expression-statement, a simple-declaration or an alias-declaration, not a static_assert-declaration ([stmt.pre]/1)";
// The declarations the subset does not model yet, by the keyword they start with (laterDeclarations).
struct LaterDecl { const char* kw; const char* what; };
const LaterDecl kLaterDeclarations[] = {
    {"template", "a template declaration is not in the reference yet"},
    {"asm", "an asm-declaration is not in the reference yet"},
    {"export", "an export-declaration is not in the reference yet"},
    {"concept", "a concept definition is not in the reference yet"}};

struct Parser {
  // A view of the tokens, not owning them: the program's first, then with the library's unit (parse).
  Vec<Token> ts;
  Types& types;
  Ast& ast;
  Diag& diag;
  u32 pos = 0;
  u32 depth = 0;
  // The parser keeps no table of names: it holds semantic analysis's declarations as they are
  // at the point it has reached (lookup.h, the lookup point of MODEL.md 2.3), tells it of each
  // declaration at its point of declaration, and asks every question about a name through the
  // one classification query, `lk.classify`. The functions below are one-line uses of it.
  lookup::State lk;
  using Found = lookup::Found;
  using Lookup = lookup::Lookup;
  using Kind = lookup::Kind;
  using Region = lookup::Region;

  Parser(const Vec<Token>& t, Types& ty, Ast& a, Diag& d) : ts(t), types(ty), ast(a), diag(d) { lk.init(ty); }

  u32 line() const { return pos < ts.n ? ts[pos].line : 0; }
  bool fail(const char* msg) {
    if (diag.ok) {
      diag.ok = false;
      snprintf(diag.msg, sizeof diag.msg, "line %u: %s", line(), msg);
    }
    return false;
  }
  bool isPunct(const char* s, u32 at) const {
    return at < ts.n && ts[at].kind == TokKind::Punct && ts[at].text == Str(s);
  }
  bool isPunct(const char* s) const { return isPunct(s, pos); }
  bool isKw(const char* s, u32 at) const {
    return at < ts.n && ts[at].kind == TokKind::Keyword && ts[at].text == Str(s);
  }
  bool isKw(const char* s) const { return isKw(s, pos); }
  bool isIdent(u32 at) const { return at < ts.n && ts[at].kind == TokKind::Ident; }
  bool expect(const char* s) {
    if (isPunct(s)) { pos++; return true; }
    char m[64];
    snprintf(m, sizeof m, "expected '%s'", s);
    return fail(m);
  }
  bool typeKeyword(u32 at) const {
    if (at >= ts.n || ts[at].kind != TokKind::Keyword) return false;
    for (const char* k : kTypeKeywords)
      if (ts[at].text == Str(k)) return true;
    return false;
  }
  // The type `n` names in an unqualified lookup, if it names one, with the top-level const a type alias
  // of a const-qualified type gives it ([dcl.type.cv]/1).
  bool typeNamed(Str n, TypeId& ty, bool* cq = nullptr) const {
    Found f = lk.classify(Lookup::Unqual, n);
    if (f.kind != Found::Type) return false;
    ty = f.ty;
    if (cq) *cq = f.cq;
    return true;
  }
  void declareName(Str n) { lk.declare(n, Kind::nonType()); }
  // What a lookup found, as the syntax tree records it for semantic analysis to bind the name to
  // (Ref, MODEL.md 14): an index in `ast.refs`. Mirrors refOf in Parser.lean.
  u32 refOf(const Found& f, Str n) {
    Ref r;
    r.from = ast.ids.n;
    Vec<u32> set;
    lk.lookupSet(f, n, set);
    for (u32 i = 0; i < set.n; i++) ast.ids.push(set[i]);
    free(set.p);
    r.n = ast.ids.n - r.from;
    r.naming = f.naming;
    r.parent = f.parent;
    r.viaFrom = ast.ids.n;
    for (u32 i = 0; i < f.viaN; i++) ast.ids.push(f.via(i).id.v);
    r.viaN = f.viaN;
    r.homesFrom = ast.homes.n;
    for (u32 i = 0; i < f.homesN; i++) ast.homes.push(RefHome{f.home(i).cls, f.home(i).id.v, f.home(i).access});
    r.homesN = f.homesN;
    ast.refs.push(r);
    return ast.refs.n - 1;
  }
  // The declarations an unqualified lookup of `n` finds ([basic.lookup.unqual]).
  u32 lookupRef(Str n) { return refOf(lk.classify(Lookup::Unqual, n), n); }
  // The declarations of `n` in the innermost scope, and in the parent of a guarded one, which a
  // declaration of `n` there must not conflict with ([basic.scope.scope]/4, [basic.scope.block]/2).
  u32 priorRef(Str n) { return refOf(lk.classify(Lookup::Innermost, n), n); }
  // Declares `n` in the innermost scope; the ID of its event.
  u32 declareId(Str n) {
    u32 id = lk.next();
    declareName(n);
    return id;
  }
  void declareType(Str n, TypeId t, bool td = false, bool cq = false) { lk.declare(n, Kind::type(t, td, cq)); }
  // Type-only lookup ([basic.lookup.elab]/1): the innermost type name, skipping other names,
  // and whether it is a typedef-name.
  bool typeOnly(Str n, TypeId& ty, bool* td = nullptr) const {
    Found f = lk.classify(Lookup::TypeOnly, n);
    if (f.kind != Found::Type) return false;
    ty = f.ty;
    if (td) *td = f.typedef_;
    return true;
  }
  // The private or protected member type that an unqualified (or type-only) lookup of the name
  // at `at` finds, which may not be named here ([class.access.general]/4); fails if so.
  bool checkFound(u32 at, bool typeOnlyLookup = false) {
    if (!isIdent(at)) return true;
    Found f = lk.classify(typeOnlyLookup ? Lookup::TypeOnly : Lookup::Unqual, ts[at].text);
    if (f.kind == Found::Type && f.inaccessible) {
      pos = at;
      return fail("a private or protected member is named");
    }
    return true;
  }
  // [class.member.lookup]/6: an unqualified lookup of the name at `at` whose search in a class
  // scope has an invalid declaration set is ill-formed where its result is used (checkAmbiguous in
  // Parser.lean).
  bool checkAmbiguous(u32 at, bool typeOnlyLookup = false) {
    if (!isIdent(at)) return true;
    Found f = lk.classify(typeOnlyLookup ? Lookup::TypeOnly : Lookup::Unqual, ts[at].text);
    if (f.ambiguous) {
      pos = at;
      char buf[320];
      lookup::ambiguityMessage(f, buf, sizeof buf, ts[at].text);
      return fail(buf);
    }
    return true;
  }
  // The declaration of `n` in the innermost scope.
  Found inScope(Str n) const { return lk.classify(Lookup::Innermost, n); }
  // The class named `n` declared in the innermost scope, or none (NONE).
  ClassId classInScope(Str n) const {
    Found f = inScope(n);
    if (f.kind != Found::Type || types[f.ty].kind != TyKind::Class) return ClassId{};
    return types[f.ty].cls;
  }
  // The class or enumeration named `n` of the innermost scope that a declaration of another kind of
  // its name there hides ([basic.lookup.general]/4), which the innermost lookup reports among the
  // declarations it found (Found.named): whether there is one, and its type. A declaration of the class or enumeration
  // there corresponds to it, and not to the variable, data member, function or enumerator
  // ([basic.scope.scope]/4). Mirrors hiddenType in Parser.lean.
  bool hiddenType(Str n, TypeId& t) const {
    Found f = inScope(n);
    if (f.kind == Found::Type || f.parent) return false;
    for (u32 i = 0; i < f.namedN; i++) {
      const lookup::Kind& k = f.named(i).kind;
      if (k.k == lookup::Kind::Type && !k.typedef_) {
        t = k.ty;
        return true;
      }
    }
    return false;
  }
  // Whether the innermost lookup of `n` finds a member of an anonymous union ([class.union.anon]/1),
  // which a class or an enumeration of its name corresponds to and potentially conflicts with
  // ([basic.scope.scope]/4, /6). Mirrors anonMemberHere.
  bool anonMemberHere(Str n) const {
    Found f = inScope(n);
    Vec<u32> set;
    lk.lookupSet(f, n, set);
    bool r = false;
    for (u32 i = 0; i < set.n && !r; i++) r = lk.isAnonMember(EventId{set[i]});
    free(set.p);
    return r;
  }
  bool anonConflict(Str n) {
    char m[400];
    snprintf(m, sizeof m, "a class or an enumeration named '%.*s' and a member of an anonymous union of that name inhabit one scope: they correspond and potentially conflict ([basic.scope.scope]/4, /6)",
             (int)n.n, n.p);
    return fail(m);
  }
  // The class a declaration of a class named `n` in the innermost scope redeclares, in `id`: 1, or 0
  // for a new one, -1 if it is ill-formed ([class.pre]/1, [dcl.type.elab]/2, [basic.scope.scope]/4):
  // the class of that name declared there, also when a variable, a data member, a function or an
  // enumerator of its name hides it ([basic.lookup.general]/4, hiddenType), whose class-key agrees with
  // it in kind ([dcl.type.elab]/7). A typedef-name ([dcl.typedef]/3) and a member of an anonymous
  // union of the name ([basic.scope.scope]/4, /6) conflict with it; an enumeration of its key is
  // [basic.link]/11's, checked before. Mirrors classRedeclared in Parser.lean.
  // [basic.scope.scope]/4: an enumeration does not correspond to a variable, a data member, a function
  // or an enumerator of its name, which hide it ([basic.lookup.general]/4); it does to an enumeration of
  // its name they hide, defined once ([basic.def.odr]/2), and to a member of an anonymous union of its
  // name (/6). Mirrors besideOthers in enumSpec.
  bool enumBesideOthers(Str n) {
    TypeId h;
    if (hiddenType(n, h) && types[h].kind == TyKind::Enum) {
      char m[300];
      snprintf(m, sizeof m, "redeclaration of '%.*s': an enumeration is defined once in a translation unit ([basic.def.odr]/2)", (int)n.n, n.p);
      return fail(m);
    }
    if (anonMemberHere(n)) return anonConflict(n);
    return true;
  }
  int classRedeclared(Str n, bool isUnion, ClassId& id) {
    Found at = inScope(n);
    if (at.kind == Found::None) return 0;
    if (at.kind == Found::Type && at.typedef_) return fail("the name is a typedef-name") ? 0 : -1;   // [dcl.typedef]/3
    TypeId t = at.ty;
    bool has = at.kind == Found::Type || hiddenType(n, t);
    if (at.kind == Found::Type && types[t].kind != TyKind::Class)
      return fail("the name is declared as an enumeration in this scope, a type of another kind") ? 0 : -1;
    if (!has || types[t].kind != TyKind::Class) {
      if (anonMemberHere(n)) return anonConflict(n) ? 0 : -1;
      return 0;
    }
    id = types[t].cls;
    if (isUnion != lk.isUnion(id)) return fail("the class-key does not agree with the class") ? 0 : -1;   // [dcl.type.elab]/7
    return 1;
  }
  // [basic.scope.scope]/4, /6: a variable, function or enumerator `n` conflicts with a
  // typedef-name `n` declared in the same scope.
  bool notTypedef(Str n) {
    if (!notNamespace(n)) return false;
    if (!notUsing(n, Kind::nonType())) return false;
    if (inScope(n).typedef_) return fail("the name is declared as a typedef-name in this scope");
    return true;
  }
  // [basic.scope.scope]/6: a declaration of `n` other than a namespace-definition corresponds to, and
  // conflicts with, a namespace-name `n` of the same scope ([namespace.def.general]/2).
  bool notNamespace(Str n) {
    Found f = inScope(n);
    if (!f.isNamespace()) return true;
    char m[320];
    snprintf(m, sizeof m, f.kind == Found::NsAlias ? "'%.*s' is declared as a namespace alias in this scope, a different entity ([basic.scope.scope]/6)"
                                                   : "'%.*s' is declared as a namespace in this scope, a different entity ([basic.scope.scope]/6)",
             (int)n.n, n.p);
    return fail(m);
  }
  // Declares `n` as a member of class `cls` with access `acc` ([class.mem.general]/3).
  void declareMember(ClassId cls, Access acc, Str n, bool isType, TypeId ty, bool td = false, bool cq = false) {
    lk.declareMember(cls, acc, n, isType ? Kind::type(ty, td, cq) : Kind::nonType());
  }
  bool memberAccessible(ClassId cls, Str n) const { return lk.memberAccessible(cls, n); }
  // What a nested-name-specifier designates ([expr.prim.id.qual]/4; Nested in Parser.lean): a
  // namespace, by its scope (the global namespace's for `::`), or a type.
  struct Nested {
    bool isNs = false;
    TypeId ty = 0;
    lookup::Scope sc{};
    bool isClass(const Types& t) const { return !isNs && t[ty].kind == TyKind::Class; }
    ClassId cls(const Types& t) const { return isClass(t) ? t[ty].cls : ClassId{}; }
  };
  static Nested nestedNs(lookup::ScopeId id, lookup::NsId ns) {
    Nested x;
    x.isNs = true;
    x.sc = lookup::Scope{id, ns.v == NONE ? Region::Namespace : Region::NamedNs, ClassId{}, false, ns};
    return x;
  }
  static Nested nestedTy(TypeId t) {
    Nested x;
    x.ty = t;
    return x;
  }
  // The namespace of a namespace scope, NONE for the global namespace's (nsOf).
  static lookup::NsId nsOf(const lookup::Scope& sc) { return sc.region == Region::NamedNs ? sc.ns : lookup::NsId{}; }
  // nested-name-specifier ([expr.prim.id.qual]) at `at`: `::`, which designates the global
  // namespace (/4), or a first name found by a lookup that considers only namespaces and types
  // ([basic.lookup.qual.general]/1), each later one a namespace or a type found in the namespace
  // before it ([namespace.qual]/1) or a member type of the class before it ([class.qual]/1), whose
  // access is checked ([class.access.general]/1). 0 if the tokens do not start with `::` or a
  // namespace or type name and `::`; 1 with what it designates and the position after the last
  // `::`; -1 for an error (failing if `report`).
  int nestedName(u32 at, Nested& t, u32& rest, bool report, u32 stop = 0xffffffffu) {
    if (isPunct("::", at) && isIdent(at + 1)) {
      t = nestedNs(lookup::ScopeId{0}, lookup::NsId{});
      at += 1;
    } else {
      if (!isIdent(at) || !isPunct("::", at + 1)) return 0;
      Found f = lk.classify(Lookup::Nested, ts[at].text);
      if (f.kind == Found::Type) {
        if (f.inaccessible) {
          if (report) { pos = at; fail("a private or protected member is named"); }
          return -1;
        }
        t = nestedTy(f.ty);
      } else if (f.isNamespace()) {
        t = nestedNs(f.nsScope, f.ns);
      } else {
        // [class.member.lookup]/6: an invalid declaration set; [basic.lookup.general]/1: results of
        // several searches that do not denote one entity
        if (f.ambiguous) {
          if (report) {
            pos = at;
            char buf[320];
            lookup::ambiguityMessage(f, buf, sizeof buf, ts[at].text);
            fail(buf);
          }
          return -1;
        }
        return 0;
      }
      at += 2;
    }
    while (at < stop && isIdent(at) && isPunct("::", at + 1)) {
      if (t.isNs) {
        Found m = lk.classify(Lookup::InNsNested, ts[at].text, ClassId{}, t.sc.id);
        if (m.kind == Found::Type) t = nestedTy(m.ty);
        else if (m.isNamespace()) t = nestedNs(m.nsScope, m.ns);
        else if (m.nsAmbiguous) {
          if (report) {
            pos = at;
            char buf[320];
            lookup::ambiguityMessage(m, buf, sizeof buf, ts[at].text);
            fail(buf);
          }
          return -1;
        } else break;
      } else if (types[t.ty].kind == TyKind::Class) {
        ClassId c = types[t.ty].cls;
        // [basic.lookup.qual.general]/1: a name followed by `::` considers only types (and namespaces,
        // which no class has as members)
        Found m = lk.classify(Lookup::MemberTypes, ts[at].text, c);
        if (m.kind != Found::Type) break;
        TypeId mt = m.ty;
        if (!lk.memberAccessible(c, ts[at].text, true)) {
          if (report) { pos = at; fail("a private or protected member is named"); }
          return -1;
        }
        t = nestedTy(mt);
      } else {
        break;
      }
      at += 2;
    }
    rest = at;
    return 1;
  }
  // Whether the tokens at `at` start a nested-name-specifier: `::` and an identifier, or an
  // identifier and `::`.
  bool startsNested(u32 at) const { return (isPunct("::", at) && isIdent(at + 1)) || (isIdent(at) && isPunct("::", at + 1)); }
  // S61: destructor names ([expr.prim.id.dtor], [basic.lookup.qual.general]/4), mirroring Parser.lean's nnsTilde, dtorShape,
  // nestedWithPrefix, dtorTypeLookup and dtorName.
  bool nnsTilde(u32 at) const {
    while (isIdent(at) && isPunct("::", at + 1)) at += 2;
    return isPunct("~", at);
  }
  bool dtorShape(u32 at) const { return isPunct("::", at) ? nnsTilde(at + 1) : nnsTilde(at); }
  // The lookup of the type-name `n` after `~` the parser can make: in the lookup context `s` designates (the
  // nested-name-specifier's own nested-name-specifier), if `hasS`, else unqualified lookup; types only, discarded if it
  // finds nothing or is ambiguous (`has` false).
  bool dtorTypeLookup(bool hasS, const Nested& s, Str n, u32 at, TypeId& out, bool& has) {
    has = false;
    char msg[320];
    if (hasS && !s.isNs && types[s.ty].kind == TyKind::Class) {
      ClassId c = types[s.ty].cls;
      Found f = lk.classify(Lookup::MemberTypes, n, c);
      if (f.kind != Found::Type || f.ambiguous) return true;
      if (!lk.memberAccessible(c, n, true)) {
        pos = at;
        snprintf(msg, sizeof msg, "'%.*s' is a private or protected member", (int)n.n, n.p);
        return fail(msg);
      }
      out = f.ty; has = true;
      return true;
    }
    if (hasS && s.isNs) {
      Found f = lk.classify(Lookup::InNsTypes, n, ClassId{}, s.sc.id);
      if (f.kind == Found::Type && !f.ambiguous) { out = f.ty; has = true; }
      return true;
    }
    if (hasS) return true;   // /3: only a class (or a namespace) is searched
    Found f = lk.classify(Lookup::TypeOnly, n);
    if (f.kind != Found::Type || f.ambiguous) return true;
    if (f.inaccessible) {
      pos = at;
      snprintf(msg, sizeof msg, "'%.*s' is a private or protected member", (int)n.n, n.p);
      return fail(msg);
    }
    out = f.ty; has = true;
    return true;
  }
  // The id-expression of a destructor name at `pos` (`dtorShape`), for the object expression `obj`.
  bool dtorName(u32 obj, bool arrow, bool memberAccess, u32 ln, u32& out) {
    bool hasQ = false, hasS = false;
    TypeId q = 0;
    Nested s;
    u32 after = pos;
    if (!isPunct("~")) {
      Nested n;
      u32 rest = pos;
      int k = nestedName(pos, n, rest, true);
      if (k < 0) return false;
      if (k == 0 || (n.isNs && isPunct("~", rest)))
        return fail("the nested-name-specifier of a destructor name does not nominate a type ([basic.lookup.qual.general]/4)");
      if (!isPunct("~", rest)) {
        pos = rest;
        if (isIdent(rest)) {
          char msg[320];
          snprintf(msg, sizeof msg, "'%.*s' is not a type or a namespace that the nested-name-specifier of a destructor name can name ([basic.lookup.qual.general]/1)", (int)ts[rest].text.n, ts[rest].text.p);
          return fail(msg);
        }
        return fail("expected a nested-name-specifier and '~'");
      }
      hasQ = true;
      q = n.ty;
      // the nested-name-specifier without its last name and `::`
      u32 preEnd = rest - 2;
      if (preEnd == pos + 1) { hasS = true; s = nestedNs(lookup::ScopeId{0}, lookup::NsId{}); }
      else if (preEnd > pos) {
        u32 r2;
        int k2 = nestedName(pos, s, r2, true, preEnd);
        if (k2 < 0) return false;
        hasS = k2 > 0;
      }
      after = rest;
    }
    u32 t = after + 1;
    if (isIdent(t)) {
      Str n = ts[t].text;
      TypeId f = 0;
      bool has = false;
      if (!dtorTypeLookup(hasS, s, n, after, f, has)) return false;
      out = mk(EKind::DtorName, ln);
      ast.exprs[out].a = obj;
      ast.exprs[out].boolean = arrow;
      ast.exprs[out].hasQ = hasQ;
      ast.exprs[out].ty = q;
      ast.exprs[out].member = n;
      ast.exprs[out].hasF = has;
      ast.exprs[out].dtorF = f;
      ast.exprs[out].dtorMq = memberAccess && !hasS;
      pos = t + 1;
      return true;
    }
    pos = t;
    if (isKw("decltype", t)) {
      // [expr.prim.id.qual]/5
      if (hasQ) return fail("a qualified-id is not of the form nested-name-specifier ~ computed-type-specifier ([expr.prim.id.qual]/5)");
      return fail("a destructor name with a computed-type-specifier ('~decltype(...)') is not in the reference yet");
    }
    if (isPunct("[:", t)) return fail("a destructor name with a splice-type-specifier is not in the reference yet");
    return fail("'~' is followed by a type-name or a computed-type-specifier in a destructor name ([expr.prim.id.unqual], [expr.unary.op]/10)");
  }
  // A qualified name of a type, `C::...::n` or `N::...::n` ([dcl.type.simple]): as `nestedName`,
  // with the type, whether it is a typedef-name, and the position after it. With `elaborated`, the
  // terminal name of an elaborated-type-specifier, whose lookup is type-only ([basic.lookup.elab]/2),
  // so it finds a class or an enumeration a declaration of another kind of its name hides
  // ([basic.lookup.general]/4). `cq`: the top-level const of a type alias of a const-qualified type
  // ([dcl.type.cv]/1).
  int qualifiedType(u32 at, TypeId& t, bool& td, u32& rest, bool report, bool elaborated = false, bool* cq = nullptr) {
    Nested q;
    int r = nestedName(at, q, rest, report);
    if (r <= 0) return r;
    if (!isIdent(rest)) return 0;
    if (q.isNs) {
      Found m = lk.classify(elaborated ? Lookup::InNsTypes : Lookup::InNs, ts[rest].text, ClassId{}, q.sc.id);
      if (m.kind != Found::Type) return 0;
      t = m.ty;
      td = m.typedef_;
      if (cq) *cq = m.cq;
      rest++;
      return 1;
    }
    if (types[q.ty].kind != TyKind::Class) return 0;
    ClassId c = types[q.ty].cls;
    Found m = lk.classify(elaborated ? Lookup::MemberTypes : Lookup::Member, ts[rest].text, c);
    if (m.kind != Found::Type) return 0;
    t = m.ty;
    td = m.typedef_;
    if (cq) *cq = m.cq;
    // the access of the member type found ([class.access.base]/5), hidden or not
    if (!lk.memberAccessible(c, ts[rest].text, elaborated)) {
      if (report) { pos = rest; fail("a private or protected member is named"); }
      return -1;
    }
    rest++;
    return 1;
  }
  // The namespace a qualified-namespace-specifier ([namespace.alias]/1) or the namespace-name of a
  // using-directive ([namespace.udir]) at `pos` denotes, with its scope, `pos` moved past it:
  // nested-name-specifier(opt) namespace-name, the lookup of the namespace-name and of every name of
  // the nested-name-specifier considering only namespace names ([basic.lookup.udir]/1), qualified
  // lookup in the namespace before each `::` ([namespace.qual]/1), `::` designating the global
  // namespace ([expr.prim.id.qual]/4). Mirrors nsSpecifier in Parser.lean.
  bool nsSpecifier(lookup::NsId& ns, lookup::ScopeId& sc) {
    bool qualified = false;
    lookup::ScopeId in{0};
    if (isPunct("::")) {
      pos++;
      qualified = true;
    }
    for (u32 fuel = 64;; fuel--) {
      if (fuel == 0) return fail("a nested-name-specifier too long");
      if (isIdent(pos)) {
        Str m = ts[pos].text;
        Found f = qualified ? lk.classify(Lookup::InNsNs, m, ClassId{}, in) : lk.classify(Lookup::NsName, m);
        char msg[400];
        if (f.ambiguous) {
          lookup::ambiguityMessage(f, msg, sizeof msg, m);
          return fail(msg);
        }
        if (f.isNamespace()) {
          if (isPunct("::", pos + 1)) {
            in = f.nsScope;
            qualified = true;
            pos += 2;
            continue;
          }
          ns = f.ns;
          sc = f.nsScope;
          pos++;
          return true;
        }
        if (!qualified)
          snprintf(msg, sizeof msg,
                   "no namespace named '%.*s' is found: the lookup of a name in a using-directive or a namespace-alias-definition considers only namespaces ([basic.lookup.udir]/1)",
                   (int)m.n, m.p);
        else
          snprintf(msg, sizeof msg, "no namespace named '%.*s' is declared in the namespace before this point ([namespace.qual]/1, [basic.lookup.udir]/1)",
                   (int)m.n, m.p);
        return fail(msg);
      }
      if (isPunct("[:")) return fail("a splice-specifier is not in the reference yet");
      return fail("expected the name of a namespace");
    }
  }
  // namespace-alias-definition after `namespace` ([namespace.alias]/1), up to and including `;`, in
  // a namespace or a block scope: the identifier becomes a namespace-alias whose underlying entity is
  // the namespace the qualified-namespace-specifier denotes (/3, /4), bound in the innermost scope by
  // a declaration that introduces no entity (MODEL.md 3). Another declaration of the name in the
  // scope potentially conflicts with it unless it denotes the same namespace, an alias of it or the
  // namespace-definition of it, which has no effect ([basic.scope.scope]/6, example). Mirrors
  // namespaceAlias in Parser.lean.
  bool namespaceAlias() {
    if (!isIdent(pos) || !isPunct("=", pos + 1)) return fail("expected a namespace-alias-definition");
    Str n = ts[pos].text;
    pos += 2;
    lookup::NsId ns;
    lookup::ScopeId sc;
    if (!nsSpecifier(ns, sc) || !expect(";")) return false;
    Found f = lk.classify(Lookup::Innermost, n);
    if (f.kind == Found::None) {
      if (!notUsing(n, Kind::nsAlias(ns, sc))) return false;
      lk.declare(n, Kind::nsAlias(ns, sc));
      return true;
    }
    char m[320];
    if (f.isNamespace()) {
      if (f.ns == ns) return true;
      snprintf(m, sizeof m, "'%.*s' is declared in this scope as a namespace-name of another namespace, a different entity ([basic.scope.scope]/6)",
               (int)n.n, n.p);
      return fail(m);
    }
    snprintf(m, sizeof m, "'%.*s' is declared in this scope as other than a namespace-name, a different entity ([basic.scope.scope]/6)", (int)n.n, n.p);
    return fail(m);
  }
  // ---- using-declarations ([namespace.udecl]) at namespace and block scope ----

  // Whether a declaration of kind `a` and one of kind `b`, of one name, potentially conflict
  // ([basic.scope.scope]/6) as far as their kinds tell: they correspond unless one declares a type
  // that is not a type alias and the other declares a variable, a function or an enumerator (/4), and
  // then they denote different entities unless they are types that are the same type (a type alias
  // denotes its type, its top-level const included, [dcl.typedef], [dcl.type.cv]/1) or namespace-names of one namespace ([namespace.alias]/4). -1
  // for two declarations neither of a type nor of a namespace, which semantic analysis compares,
  // knowing which are variables, functions and enumerators; else 1 or 0. Mirrors kindsConflict in
  // Parser.lean.
  static int kindsConflict(const Kind& a, const Kind& b) {
    if (a.k == Kind::None || b.k == Kind::None) return 0;
    if (a.k == Kind::NonType && b.k == Kind::NonType) return -1;
    if (a.k == Kind::Type && b.k == Kind::Type) return a.ty != b.ty || a.cq != b.cq;
    if (a.k == Kind::Type && b.k == Kind::NonType) return a.typedef_;
    if (a.k == Kind::NonType && b.k == Kind::Type) return b.typedef_;
    if (a.isNamespace() && b.isNamespace()) return a.ns != b.ns;
    return 1;
  }
  // [namespace.udecl]/10: a declaration of `n` of kind `k` in the innermost scope, a namespace or
  // block scope where a using-declaration before it names a declaration of `n` that potentially
  // conflicts with it, is ill-formed (that declaration and the new one are each reachable from the
  // other); by their kinds (kindsConflict), those of two declarations neither of a type nor of a
  // namespace left to semantic analysis (Ref::viaFrom). Mirrors notUsing in Parser.lean.
  bool notUsing(Str n, const Kind& k) {
    Found f = lk.classify(Lookup::Innermost, n);
    for (u32 i = 0; i < f.viaN; i++)
      if (kindsConflict(f.via(i).kind, k) == 1) {
        char m[400];
        lookup::usingConflictMessage(m, sizeof m, n);
        return fail(m);
      }
    return true;
  }
  // The kind of the declarations a result holds (Found.kind in Lookup.lean).
  static Kind kindOf(const Found& f) {
    Kind k;
    k.k = (Kind::K)f.kind;
    k.ty = f.ty;
    k.typedef_ = f.typedef_;
    k.cq = f.cq;
    k.ns = f.ns;
    k.scope = f.nsScope;
    return k;
  }
  // One using-declarator at namespace or block scope, with terminal name `name`, after the lookup for it
  // found `f` (`member`: the class its nested-name-specifier names, if it names one), its index in
  // `ast.usings` appended to `out`: nothing found is ill-formed ([basic.lookup.general]/1), and so is a
  // namespace ([namespace.udecl]/6). Each declaration it names is checked against the declarations of the
  // innermost scope and those its earlier using-declarators name (/10, by their kinds; semantic analysis
  // compares the others). At its locus, immediately after it ([basic.scope.pdecl]/4), it binds `name` in the
  // innermost scope to those declarations, fixed there (/9): one `usingDecl` event for each. Errors are
  // reported at `pos`. Mirrors usingDeclarator in Parser.lean.
  bool usingDeclarator(Str name, const Found& f, ClassId member, Vec<u32>& out) {
    char m[480];
    if (f.ambiguous) {
      lookup::ambiguityMessage(f, m, sizeof m, name);
      return fail(m);
    }
    if (f.kind == Found::None) {
      snprintf(m, sizeof m, "no declaration of '%.*s' is found by the lookup for the using-declarator ([namespace.udecl]/1, [basic.lookup.general]/1)",
               (int)name.n, name.p);
      return fail(m);
    }
    if (f.isNamespace()) {
      snprintf(m, sizeof m, "a using-declaration names the namespace '%.*s', which it shall not ([namespace.udecl]/6)", (int)name.n, name.p);
      return fail(m);
    }
    // the declarations it names: those found with their kinds; of a class, its lookup set
    Vec<lookup::Named> named;
    if (member.v != NONE) {
      Vec<u32> set;
      lk.lookupSet(f, name, set);
      for (u32 i = 0; i < set.n; i++) named.push(lookup::Named{EventId{set[i]}, kindOf(f)});
      free(set.p);
    } else {
      for (u32 i = 0; i < f.namedN; i++) named.push(f.named(i));
    }
    // [namespace.udecl]/10: a declaration it names that potentially conflicts with a declaration of
    // the scope it inhabits (whose host scope that is, [basic.scope.scope]/2; MODEL.md 14 [I]), or
    // with one that an earlier using-declaration there names, unless both are functions; a
    // using-declarator corresponds to no parameter ([basic.scope.scope]/4, [basic.scope.block]/2)
    Found prior = lk.classify(Lookup::Innermost, name);
    bool withDirect = false, withEarlier = false;
    for (u32 i = 0; i < named.n; i++) {
      for (u32 j = 0; !prior.parent && j < prior.namedN; j++) withDirect |= kindsConflict(named[i].kind, prior.named(j).kind) == 1;
      for (u32 j = 0; j < prior.viaN; j++)
        withEarlier |= named[i].id != prior.via(j).id && kindsConflict(named[i].kind, prior.via(j).kind) == 1;
    }
    if (withDirect || withEarlier) {
      free(named.p);
      if (withDirect) lookup::usingNamesConflictMessage(m, sizeof m, name);
      else lookup::usingPairConflictMessage(m, sizeof m, name);
      return fail(m);
    }
    lookup::ScopeId here = lk.innermost().id;
    UsingDecl u;
    u.name = name;
    u.namedFrom = ast.ids.n;
    for (u32 i = 0; i < named.n; i++) ast.ids.push(named[i].id.v);
    u.namedN = named.n;
    u.found = refOf(f, name);
    u.member = member;
    u.prior = refOf(prior, name);
    ast.usings.push(u);
    out.push(ast.usings.n - 1);
    for (u32 i = 0; i < named.n; i++) lk.add(lookup::Event::mkUsingDecl(here, name, named[i].kind, named[i].id));
    free(named.p);
    return true;
  }
  // using-declaration after `using` ([namespace.udecl]), up to and including `;`, in a namespace or a
  // block scope: each using-declarator of the using-declarator-list in turn, as a sequence of
  // using-declarations (/1, footnote), its index in `ast.usings` appended to `out`. A
  // using-declarator names the set of declarations that qualified lookup for it finds (/1): in the
  // namespace its nested-name-specifier nominates ([namespace.qual]/1), in the enumeration it names (a
  // search of its scope, [basic.lookup.qual.general]/3), or in the class it names ([class.qual]/1), of
  // which it may name only an enumerator here (/7), accessible (/14); the classes and enumerations
  // that would be discarded are among them (/1). Nothing found is ill-formed
  // ([basic.lookup.general]/1), and so is a namespace (/6). Each declaration it names is checked
  // against the declarations of the innermost scope and those its earlier using-declarators name
  // (/10, by their kinds; semantic analysis compares the others). At its locus, immediately after it
  // ([basic.scope.pdecl]/4), it binds its terminal name in the innermost scope to those
  // declarations, fixed there (/9): one `usingDecl` event for each, which a search replaces by it
  // ([basic.lookup.general]/3). It introduces no entity (MODEL.md 3). Mirrors usingDeclaration in
  // Parser.lean.
  bool usingDeclaration(Vec<u32>& out) {
    char m[480];
    for (u32 fuel = 1000;; fuel--) {
      if (fuel == 0) return fail("a using-declaration too long");
      if (isKw("typename")) return fail("a using-declarator with 'typename' is not in the reference yet");
      Nested x;
      u32 rest = pos;
      int k = nestedName(pos, x, rest, true);
      if (k < 0) return false;
      if (k == 0) {
        if (isIdent(pos)) {
          snprintf(m, sizeof m, "'%.*s': a using-declarator has a nested-name-specifier ([namespace.udecl]/1)", (int)ts[pos].text.n,
                   ts[pos].text.p);
          return fail(m);
        }
        return fail("expected a nested-name-specifier");
      }
      pos = rest;
      if (isKw("operator") && isPunct("=", pos + 1)) {
        pos += 2;
        if (isPunct("...")) return fail("a pack expansion in a using-declarator is not in the reference yet");
        if (isPunct("<")) return fail("a using-declaration names a template-id ('operator=<'), which it shall not ([namespace.udecl]/5)");
        pos -= 2;
        // [namespace.udecl]/7: the assignment operators of a class, its copy assignment operator at least
        // ([class.copy.assign]/2), are class members that are not enumerators
        if (!x.isNs && types[x.ty].kind == TyKind::Class) {
          lookup::usingMemberMessage(m, sizeof m, Str("operator="));
          return fail(m);
        }
        // [over.assign]/1: an assignment operator is a non-static member function, so a search in a
        // namespace or an enumeration finds none
        if (x.isNs || types[x.ty].kind == TyKind::Enum) return fail(lookup::usingAssignNotMember());
        return fail("the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)");
      }
      if (isKw("operator"))
        return fail("a using-declarator naming an operator function or a conversion function is not in the reference yet");
      if (!isIdent(pos)) return fail("expected an unqualified-id after the nested-name-specifier of the using-declarator");
      Str name = ts[pos].text;
      if (isPunct("...", pos + 1)) {
        pos++;
        return fail("a pack expansion in a using-declarator is not in the reference yet");
      }
      // [namespace.udecl]/5: a using-declaration shall not name a template-id
      if (isPunct("<", pos + 1)) {
        pos++;
        snprintf(m, sizeof m, "a using-declaration names a template-id ('%.*s<'), which it shall not ([namespace.udecl]/5)", (int)name.n, name.p);
        return fail(m);
      }
      Found f;
      ClassId member{};
      if (x.isNs) {
        f = lk.classify(Lookup::InNs, name, ClassId{}, x.sc.id);
      } else if (types[x.ty].kind == TyKind::Enum) {
        lookup::ScopeId s = lk.enumScopeOf(types[x.ty].enm);
        if (s.v == NONE) return fail("the enumeration of the nested-name-specifier has no scope here");
        f = lk.classify(Lookup::InScope, name, ClassId{}, s);
      } else if (types[x.ty].kind == TyKind::Class) {
        ClassId c = types[x.ty].cls;
        // [class.qual]/1: the constructors of the class, which are class members
        if (namesCtor(c, name)) {
          lookup::usingCtorMessage(m, sizeof m, name);
          return fail(m);
        }
        f = lk.classify(Lookup::Member, name, c);
        if (f.ambiguous) {
          lookup::ambiguityMessage(f, m, sizeof m, name);
          return fail(m);
        }
        if (f.kind == Found::None) {
          snprintf(m, sizeof m, "no member named '%.*s' is declared in the class before this point ([class.qual]/1)", (int)name.n, name.p);
          return fail(m);
        }
        // [namespace.udecl]/7: a class member other than an enumerator is named only by a
        // member-declaration; semantic analysis checks that a member that is not a type is an
        // enumerator
        if (f.injected || f.kind == Found::Type) {
          lookup::usingMemberMessage(m, sizeof m, name);
          return fail(m);
        }
        // [namespace.udecl]/14: every declaration named shall be accessible
        if (!memberAccessible(c, name)) {
          snprintf(m, sizeof m, "the using-declarator names '%.*s', which is not accessible here ([namespace.udecl]/14, [class.access.general]/4)",
                   (int)name.n, name.p);
          return fail(m);
        }
        member = c;
      } else {
        return fail("the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)");
      }
      if (!usingDeclarator(name, f, member, out)) return false;
      pos++;
      if (isPunct(",")) {
        pos++;
        continue;
      }
      return expect(";");
    }
  }
  // One using-declarator that is a member-declaration of class `cid` with access `acc`, at the place
  // `place`, `nplace` and line `ln`, with terminal name `name`, after the lookup for it found `f` (`cls`: the
  // class its nested-name-specifier names, if it names one, `base` whether that is a base class of `cid`),
  // appended to `out`: nothing found, a namespace (/6) and, without a base class, a type (/3) are ill-formed.
  // Each declaration it names must not be named by an earlier using-declarator of the class (/8), nor
  // potentially conflict, as far as kinds tell, with a member of the class or a declaration an earlier
  // using-declarator of it names (/10). At its locus ([basic.scope.pdecl]/4) it binds `name` in the scope of
  // the class: one `memberUsing` event for each declaration it names. Errors are reported at `pos`. Mirrors
  // memberUsingDeclarator in Parser.lean.
  bool memberUsingDeclarator(ClassId cid, Access acc, u32 place, u32 nplace, u32 ln, Str name, const Found& f, ClassId cls,
                             bool base, Vec<MemberUsing>& out) {
    char m[480];
    if (f.ambiguous) {
      lookup::ambiguityMessage(f, m, sizeof m, name);
      return fail(m);
    }
    if (f.kind == Found::None) {
      snprintf(m, sizeof m, "no declaration of '%.*s' is found by the lookup for the using-declarator ([namespace.udecl]/1, [basic.lookup.general]/1)",
               (int)name.n, name.p);
      return fail(m);
    }
    if (f.isNamespace()) {
      snprintf(m, sizeof m, "a using-declaration names the namespace '%.*s', which it shall not ([namespace.udecl]/6)", (int)name.n, name.p);
      return fail(m);
    }
    // the declarations it names: those found with their kinds; of a class, every member of the name
    // of the class where they were found ([namespace.udecl]/1: "class and enumeration declarations
    // that would be discarded are merely ignored when checking for ambiguity", [basic.lookup.general]/4)
    Vec<lookup::Named> named;
    if (cls.v != NONE) {
      lk.ownNamed(f.decl, name, named);
    } else {
      for (u32 i = 0; i < f.namedN; i++) named.push(f.named(i));
    }
    // [namespace.udecl]/3: without a base class, only enumerators: a type is none
    bool notBase = false;
    for (u32 i = 0; i < named.n; i++) notBase |= !base && named[i].kind.k != Kind::NonType;
    // the class's own members of the name, and the declarations its earlier using-declarators name
    Found prior = lk.classify(Lookup::Innermost, name);
    Kind ownKind = kindOf(prior);
    bool hasOwn = prior.kind != Found::None;
    bool dup = false, withOwn = false, withEarlier = false;
    for (u32 i = 0; i < named.n; i++) {
      for (u32 j = 0; j < prior.viaN; j++) {
        // [namespace.udecl]/8; for a member function semantic analysis's, after /11's hiding
        dup |= named[i].id == prior.via(j).id && !lk.isMemberFn(named[i].id);
        withEarlier |= named[i].id != prior.via(j).id && kindsConflict(named[i].kind, prior.via(j).kind) == 1;
      }
      if (hasOwn) withOwn |= kindsConflict(named[i].kind, ownKind) == 1;
    }
    if (notBase || dup || withOwn || withEarlier) {
      free(named.p);
      if (notBase) {
        lookup::memberUsingNotBase(m, sizeof m, name);
        return fail(m);
      }
      if (dup) {
        lookup::memberUsingDuplicate(m, sizeof m, name);
        return fail(m);
      }
      if (withOwn) lookup::usingNamesConflictMessage(m, sizeof m, name);
      else lookup::usingPairConflictMessage(m, sizeof m, name);
      return fail(m);
    }
    MemberUsing u;
    u.name = name;
    u.access = acc;
    u.namedFrom = ast.ids.n;
    for (u32 i = 0; i < named.n; i++) ast.ids.push(named[i].id.v);
    u.namedN = named.n;
    // [namespace.udecl]/14: every declaration named shall be accessible; which are named, /11 leaving
    // out base member functions that correspond to one of the class, semantic analysis decides
    if (cls.v != NONE) {
      Vec<u32> bad;
      lk.inaccessible(cls, name, bad);
      u.inacFrom = ast.ids.n;
      for (u32 i = 0; i < bad.n; i++) ast.ids.push(bad[i]);
      u.inacN = bad.n;
      free(bad.p);
    }
    u.found = refOf(f, name);
    u.cls = cls;
    u.base = base;
    u.line = ln;
    u.place = place;
    u.nplace = nplace;
    out.push(u);
    lk.declareMemberUsing(cid, acc, name, named.p, named.n);
    free(named.p);
    return true;
  }
  // using-declaration after `using` as a member-declaration of class `cid` with access `acc`
  // ([namespace.udecl]/3, /16), up to and including `;`: each using-declarator in turn (/1, footnote),
  // appended to `out`, at the place `place`, `nplace` of the member-specification. Its lookup is
  // qualified lookup from its point (/1): in the class its nested-name-specifier names, which must be a
  // base class of the current class unless it names an enumerator (/3), in the enumeration it names, or
  // in the namespace it nominates (only enumerators, /3, which semantic analysis checks of declarations
  // that are not types); every declaration named accessible (/14). Each declaration it names must not
  // be named by an earlier using-declarator of the class (/8), nor potentially conflict, as far as kinds
  // tell, with a member of the class or a declaration an earlier using-declarator of it names (/10). At
  // its locus ([basic.scope.pdecl]/4) it binds its terminal name in the scope of the class: one
  // `memberUsing` event for each declaration it names. It declares no member ([class.mem.general]/4).
  // Mirrors memberUsingDeclaration in Parser.lean.
  bool memberUsingDeclaration(ClassId cid, Access acc, u32 place, u32 nplace, Vec<MemberUsing>& out, Vec<InheritCtors>& inh,
                              Vec<AssignUsing>& asg) {
    char m[480];
    for (u32 fuel = 1000;; fuel--) {
      if (fuel == 0) return fail("a using-declaration too long");
      if (isKw("typename")) return fail("a using-declarator with 'typename' is not in the reference yet");
      u32 ln = line();
      Nested x;
      u32 rest = pos;
      int k = nestedName(pos, x, rest, true);
      if (k < 0) return false;
      if (k == 0) {
        if (isIdent(pos)) {
          snprintf(m, sizeof m, "'%.*s': a using-declarator has a nested-name-specifier ([namespace.udecl]/1)", (int)ts[pos].text.n,
                   ts[pos].text.p);
          return fail(m);
        }
        return fail("expected a nested-name-specifier");
      }
      pos = rest;
      if (isPunct("~"))
        return fail("a using-declarator names a destructor, which has no name, so no lookup finds it ([namespace.udecl]/4, note; [class.dtor]/1)");
      // an operator-function-id ([namespace.udecl]/1, [over.oper.general]/1): `operator=`, which names the
      // assignment operators the search in the class finds, its implicitly declared ones included
      // ([class.copy.assign]/2, /4), which have no events: no event, the set taken by semantic analysis from
      // the complete class (AssignUsing); the nested-name-specifier names a base class (/3)
      if (isKw("operator") && isPunct("=", pos + 1)) {
        pos += 2;
        if (isPunct("...")) return fail("a pack expansion in a using-declarator is not in the reference yet");
        if (isPunct("<")) return fail("a using-declaration names a template-id ('operator=<'), which it shall not ([namespace.udecl]/5)");
        pos -= 2;
        if (!x.isNs && types[x.ty].kind == TyKind::Class) {
          if (!lk.isBaseOf(cid, types[x.ty].cls)) {
            lookup::memberUsingNotBase(m, sizeof m, Str("operator="));
            return fail(m);
          }
          asg.push(AssignUsing{types[x.ty].cls, acc, ln});
          pos += 2;
          if (isPunct(",")) {
            pos++;
            continue;
          }
          return expect(";");
        }
        // [over.assign]/1: an assignment operator is a non-static member function, so a search in a
        // namespace or an enumeration finds none
        if (x.isNs || types[x.ty].kind == TyKind::Enum) return fail(lookup::usingAssignNotMember());
        return fail("the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)");
      }
      if (isKw("operator"))
        return fail("a member using-declarator naming an operator function or a conversion function is not in the reference yet");
      if (!isIdent(pos)) return fail("expected an unqualified-id after the nested-name-specifier of the using-declarator");
      Str name = ts[pos].text;
      if (isPunct("...", pos + 1)) {
        pos++;
        return fail("a pack expansion in a using-declarator is not in the reference yet");
      }
      // [namespace.udecl]/5: a using-declaration shall not name a template-id
      if (isPunct("<", pos + 1)) {
        pos++;
        snprintf(m, sizeof m, "a using-declaration names a template-id ('%.*s<'), which it shall not ([namespace.udecl]/5)", (int)name.n, name.p);
        return fail(m);
      }
      // [class.qual]/1: the search in the class finds its injected-class-name, so the using-declarator names
      // the constructors of the class ([namespace.udecl]/1); the class inherits them (/2), which binds no
      // name: no event. Its nested-name-specifier names a direct base class (/3), whose constructors no
      // other using-declarator of the class names (/8); no access check is performed (/14).
      if (!x.isNs && types[x.ty].kind == TyKind::Class && namesCtor(types[x.ty].cls, name)) {
        ClassId c = types[x.ty].cls;
        bool direct = false;
        for (u32 i = 0, nb = lk.baseCount(cid); i < nb; i++) {
          ClassId b{};
          Access a{};
          direct |= lk.baseAt(cid, i, b, a) && b == c;
        }
        if (!direct) {
          lookup::inheritNotDirect(m, sizeof m, name);
          return fail(m);
        }
        for (u32 i = 0; i < inh.n; i++)
          if (inh[i].base == c) {
            lookup::inheritDuplicate(m, sizeof m, name);
            return fail(m);
          }
        inh.push(InheritCtors{c, ln});
        pos++;
        if (isPunct(",")) {
          pos++;
          continue;
        }
        return expect(";");
      }
      Found f;
      ClassId cls{};
      bool base = false;
      if (x.isNs) {
        f = lk.classify(Lookup::InNs, name, ClassId{}, x.sc.id);
      } else if (types[x.ty].kind == TyKind::Enum) {
        lookup::ScopeId s = lk.enumScopeOf(types[x.ty].enm);
        if (s.v == NONE) return fail("the enumeration of the nested-name-specifier has no scope here");
        f = lk.classify(Lookup::InScope, name, ClassId{}, s);
      } else if (types[x.ty].kind == TyKind::Class) {
        ClassId c = types[x.ty].cls;
        f = lk.classify(Lookup::Member, name, c);
        if (f.ambiguous) {
          lookup::ambiguityMessage(f, m, sizeof m, name);
          return fail(m);
        }
        if (f.kind == Found::None) {
          snprintf(m, sizeof m, "no member named '%.*s' is declared in the class before this point ([class.qual]/1)", (int)name.n, name.p);
          return fail(m);
        }
        if (f.injected) return fail("a member using-declarator naming an injected-class-name is not in the reference yet");
        cls = c;
        base = lk.isBaseOf(cid, c);
      } else {
        return fail("the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)");
      }
      if (!memberUsingDeclarator(cid, acc, place, nplace, ln, name, f, cls, base, out)) return false;
      pos++;
      if (isPunct(",")) {
        pos++;
        continue;
      }
      return expect(";");
    }
  }
  // [enum.udecl]/1: the message for a using-enum-declarator whose type-only lookup finds no type
  // (usingEnumNoType in Parser.lean).
  bool usingEnumNoType(Str n) {
    char m[320];
    snprintf(m, sizeof m,
             "no type named '%.*s' is found by the type-only lookup for the using-enum-declarator ([enum.udecl]/1, [basic.lookup.general]/1, /4)",
             (int)n.n, n.p);
    return fail(m);
  }
  // using-enum-declarator at `pos`, after `using enum`, up to and including the `;` of its
  // using-enum-declaration ([enum.udecl]): the scope of the enumeration it designates in `s`. It names the
  // set of declarations type-only lookup finds for it (/1; [basic.lookup.general]/4): unqualified lookup for
  // an identifier, qualified lookup in the namespace or class its nested-name-specifier names for a
  // qualified one (InNsTypes, MemberTypes, the member's access checked), so a variable, function or data
  // member of the name does not hide the enumeration, and a typedef-name designates the type it denotes.
  // Nothing found is ill-formed ([basic.lookup.general]/1), and so is a type that is not an enumeration (/1).
  // A simple-template-id and a splice-type-specifier stop. Mirrors usingEnumDeclarator in Parser.lean.
  bool usingEnumDeclarator(lookup::ScopeId& s) {
    const char* templ = "a using-enum-declarator that is a simple-template-id is not in the reference yet";
    if (isPunct("[:")) return fail("a using-enum-declarator that is a splice-type-specifier is not in the reference yet");
    u32 start = pos;
    TypeId t = 0;
    Str n;
    if (startsNested(pos)) {
      Nested x;
      u32 rest = pos;
      int k = nestedName(pos, x, rest, true);
      if (k < 0) return false;
      if (k == 0) return fail("the nested-name-specifier of the using-enum-declarator names no namespace or type ([basic.lookup.qual.general]/1)");
      pos = rest;
      if (!isIdent(pos)) return fail("expected an identifier after the nested-name-specifier of the using-enum-declarator");
      n = ts[pos].text;
      if (isPunct("<", pos + 1)) {
        pos++;
        return fail(templ);
      }
      char m[320];
      if (x.isNs) {
        Found f = lk.classify(Lookup::InNsTypes, n, ClassId{}, x.sc.id);
        if (f.ambiguous || f.nsAmbiguous) {
          lookup::ambiguityMessage(f, m, sizeof m, n);
          return fail(m);
        }
        if (f.kind != Found::Type) return usingEnumNoType(n);
        t = f.ty;
      } else if (types[x.ty].kind == TyKind::Class) {
        ClassId c = types[x.ty].cls;
        Found f = lk.classify(Lookup::MemberTypes, n, c);
        if (f.ambiguous) {
          lookup::ambiguityMessage(f, m, sizeof m, n);
          return fail(m);
        }
        if (f.kind != Found::Type) return usingEnumNoType(n);
        if (!lk.memberAccessible(c, n, true)) {
          snprintf(m, sizeof m, "'%.*s' is a private or protected member", (int)n.n, n.p);
          return fail(m);
        }
        t = f.ty;
      } else {
        // an enumeration's scope declares only enumerators
        return usingEnumNoType(n);
      }
    } else {
      if (!isIdent(pos)) return fail("expected a using-enum-declarator");
      n = ts[pos].text;
      if (isPunct("<", pos + 1)) {
        pos++;
        return fail(templ);
      }
      Found f = lk.classify(Lookup::TypeOnly, n);
      char m[320];
      if (f.ambiguous) {
        lookup::ambiguityMessage(f, m, sizeof m, n);
        return fail(m);
      }
      if (f.kind != Found::Type) return usingEnumNoType(n);
      if (f.inaccessible) {
        snprintf(m, sizeof m, "'%.*s' is a private or protected member", (int)n.n, n.p);
        return fail(m);
      }
      t = f.ty;
    }
    pos++;
    u32 after = pos;
    pos = start;
    if (types[t].kind != TyKind::Enum) {
      char m[320];
      snprintf(m, sizeof m,
               "the using-enum-declarator '%.*s' designates a type that is not an enumeration ([enum.udecl]/1: a non-dependent type with a reachable enum-specifier)",
               (int)n.n, n.p);
      return fail(m);
    }
    s = lk.enumScopeOf(types[t].enm);
    if (s.v == NONE) return fail("the enumeration of the using-enum-declarator has no scope here");
    pos = after;
    return expect(";");
  }
  // The enumerators of the enumeration whose scope is `s`, in the order of its enumerator-list: the
  // declarations that bind their names in that scope ([basic.scope.enum]/1), by the classification query
  // (Lookup::Enumerators, the read declsIn(s)). Mirrors enumeratorsOf in Parser.lean.
  void enumeratorsOf(lookup::ScopeId s, Vec<u32>& out) {
    Found es = lk.classify(Lookup::Enumerators, Str(""), ClassId{}, s);
    for (u32 i = 0; i < es.namedN; i++) out.push(es.named(i).id.v);
  }
  // using-enum-declaration at `pos`, after `using enum` ([enum.udecl]), up to and including `;`, in a
  // namespace or a block scope ([dcl.pre]/1): equivalent to a using-declaration for each enumerator of the
  // enumeration its using-enum-declarator designates (/2), in the order of the enumerator-list, the
  // using-declarator `E::a` for the enumerator `a`, whose lookup is the search of the enumeration's scope
  // (InScope), with the checks of [namespace.udecl]/10 (usingDeclarator); each index in `ast.usings`
  // appended to `out`. Mirrors usingEnumDeclaration in Parser.lean.
  bool usingEnumDeclaration(Vec<u32>& out) {
    u32 start = pos;
    lookup::ScopeId s;
    if (!usingEnumDeclarator(s)) return false;
    u32 after = pos;
    Vec<u32> es;
    enumeratorsOf(s, es);
    bool good = true;
    for (u32 i = 0; good && i < es.n; i++) {
      Str name = lk.log.v[es[i]].name;
      Found f = lk.classify(Lookup::InScope, name, ClassId{}, s);
      pos = start;
      good = usingDeclarator(name, f, ClassId{}, out);
    }
    free(es.p);
    if (!good) return false;
    pos = after;
    return true;
  }
  // using-enum-declaration at `pos`, after `using enum`, as a member-declaration of class `cid` with access
  // `acc` ([class.mem.general]/1), at the place `place`, `nplace`, up to and including `;`: equivalent to a
  // member using-declaration for each enumerator (/2), each a using-declarator `E::a` naming an enumerator,
  // which needs no base class ([namespace.udecl]/3), with the access of the member-declaration (/16) and the
  // checks of /8 and /10 (memberUsingDeclarator), appended to `out`. Mirrors memberUsingEnumDeclaration in
  // Parser.lean.
  bool memberUsingEnumDeclaration(ClassId cid, Access acc, u32 place, u32 nplace, Vec<MemberUsing>& out) {
    u32 start = pos;
    u32 ln = line();
    lookup::ScopeId s;
    if (!usingEnumDeclarator(s)) return false;
    u32 after = pos;
    Vec<u32> es;
    enumeratorsOf(s, es);
    bool good = true;
    for (u32 i = 0; good && i < es.n; i++) {
      Str name = lk.log.v[es[i]].name;
      Found f = lk.classify(Lookup::InScope, name, ClassId{}, s);
      pos = start;
      good = memberUsingDeclarator(cid, acc, place, nplace, ln, name, f, ClassId{}, false, out);
    }
    free(es.p);
    if (!good) return false;
    pos = after;
    return true;
  }
  // Whether the search in the class `c` for the terminal name `n` of a using-declarator whose
  // nested-name-specifier names `c` finds the injected-class-name of `c` ([class.pre]/2): the scope of `c`
  // alone, its own members of the name first. Then the name is considered to name the constructor of `c`
  // ([class.qual]/1). Mirrors namesCtor in Parser.lean.
  bool namesCtor(ClassId c, Str n) {
    Found f = lk.classify(Lookup::Own, n, c);
    return f.injected && f.decl == c;
  }
  // Whether the tokens at `pos` begin a using-declaration rather than an alias-declaration, a
  // using-directive or a using-enum-declaration ([dcl.pre]/1). Mirrors isUsingDeclaration.
  bool isUsingDeclaration() const {
    return isKw("using") && !isAliasDecl() && !isKw("namespace", pos + 1) && !isKw("enum", pos + 1);
  }

  // using-directive after `using namespace` ([namespace.udir]), up to and including `;`, in a
  // namespace or a block scope (/2): an event that inhabits the innermost scope and nominates the
  // namespace ([basic.lookup.unqual]/1). Mirrors usingDirective in Parser.lean.
  bool usingDirective() {
    lookup::NsId ns;
    lookup::ScopeId sc;
    if (!nsSpecifier(ns, sc) || !expect(";")) return false;
    lk.usingDirective(ns, sc);
    return true;
  }
  // Whether the tokens at `pos` begin a namespace-alias-definition: `namespace identifier =`.
  bool isNamespaceAlias() const { return isKw("namespace") && isIdent(pos + 1) && isPunct("=", pos + 2); }
  bool laterSpecifier(u32 at) const {
    for (const char* k : kLaterSpecifiers)
      if (isKw(k, at)) return true;
    return false;
  }
  // What the tokens at `pos` start that the subset does not model yet at the start of a
  // declaration or a statement: a declaration of kLaterDeclarations, an explicit instantiation, or
  // an attribute ([dcl.attr.grammar]/1); fails saying so. Namespace-definitions and
  // namespace-alias-definitions, `inline namespace` included, are recognized where they start,
  // before it is asked. Mirrors laterDeclaration in Parser.lean.
  bool laterDeclaration() {
    if (isKw("extern") && isKw("template", pos + 1)) return !fail("an explicit instantiation is not in the reference yet");
    for (const LaterDecl& d : kLaterDeclarations)
      if (isKw(d.kw)) return !fail(d.what);
    if (isPunct("[") && isPunct("[", pos + 1)) return !fail("an attribute is not in the reference yet");
    return false;
  }
  // staticScan in Parser.lean: the keywords a decl-specifier-seq may have before a `static` the subset
  // takes ([dcl.spec.general]/1): `const`, the simple-type-specifiers that are keywords, and the other
  // storage-class-specifiers and `typedef`, which [dcl.stc]/1 then rejects beside it.
  bool staticScanKw(u32 at) const {
    if (typeKeyword(at)) return true;
    static const char* const ks[] = {"const", "extern", "mutable", "thread_local", "typedef"};
    for (const char* k : ks)
      if (isKw(k, at)) return true;
    return false;
  }
  // takeStatic in Parser.lean: whether the leading keywords from `pos`, all of staticScan, include
  // `static`, and its index. takeStatic's tokens without it are those after `pos` once `rotateStatic`
  // has moved it to `pos`.
  u32 staticAt() const {
    for (u32 q = pos; q < ts.n; q++) {
      if (isKw("static", q)) return q;
      if (!staticScanKw(q)) return NONE;
    }
    return NONE;
  }
  // Moves the token at `q` to `pos`, the tokens between one place on; `unrotateStatic` undoes it.
  void rotateStatic(u32 q) {
    for (u32 k = q; k > pos; k--) {
      Token t = ts[k];
      ts[k] = ts[k - 1];
      ts[k - 1] = t;
    }
  }
  void unrotateStatic(u32 q) {
    for (u32 k = pos; k < q; k++) {
      Token t = ts[k];
      ts[k] = ts[k + 1];
      ts[k + 1] = t;
    }
  }
  // immediateCheck in Parser.lean ([dcl.constexpr]/2, [dcl.spec.general]/2; S51): the leading keywords from `pos` (those
  // of specScan, `constexpr`, `inline`, `explicit` and `virtual`) with `consteval`: ill-formed beside `constexpr` or
  // another `consteval`, otherwise a stop. True for the others.
  bool immediateCheck() {
    u32 nev = 0;
    bool ncx = false;
    for (u32 q = pos; q < ts.n; q++) {
      if (isKw("consteval", q)) nev++;
      else if (isKw("constexpr", q)) ncx = true;
      else if (!isKw("static", q) && !staticScanKw(q) && !isKw("inline", q) && !isKw("explicit", q) && !isKw("virtual", q)) break;
    }
    if (nev == 0) return true;
    if (ncx || nev > 1) return fail(kConstexprTwice);
    return fail(kImmediateFunction);
  }
  // ctorConstexpr in Parser.lean ([class.ctor.general]/1, [class.dtor]/1; S51): the `constexpr` specifiers among the
  // leading `constexpr`, `explicit` and `virtual` from `pos` of a member-declaration that declares a constructor of the
  // class named `cls` or a destructor, moved before `pos` and `pos` past them (`cx`, at most one); nothing otherwise.
  bool ctorConstexpr(Str cls, bool& cx) {
    cx = false;
    Vec<u32> qs;
    u32 q = pos;
    for (; q < ts.n && (isKw("constexpr", q) || isKw("explicit", q) || isKw("virtual", q)); q++)
      if (isKw("constexpr", q)) qs.push(q);
    bool special = isPunct("~", q) || (cls.n > 0 && q + 1 < ts.n && ts[q].kind == TokKind::Ident && ts[q].text == cls &&
                                       isPunct("(", q + 1));
    if (qs.n == 0 || !special) {
      free(qs.p);
      return true;
    }
    for (u32 i = 0; i < qs.n; i++) {
      rotateStatic(qs[i]);
      pos++;
    }
    u32 n = qs.n;
    free(qs.p);
    if (n > 1) return fail(kConstexprTwice);
    cx = true;
    return true;
  }
  // staticChecks in Parser.lean ([dcl.stc]/1, /4), on the tokens from `pos`, after the `static`.
  bool staticChecks() {
    bool other = false, td = false;
    for (u32 q = pos; q < ts.n && (isKw("static", q) || staticScanKw(q)); q++) {
      other |= isKw("static", q) || isKw("extern", q) || isKw("mutable", q);
      td |= isKw("typedef", q);
    }
    if (other) return fail("at most one storage-class-specifier in a decl-specifier-seq, thread_local aside ([dcl.stc]/1)");
    if (td) return fail("a storage-class-specifier with the typedef specifier ([dcl.stc]/1)");
    if (isKw("using") || isKw("namespace") || (isKw("inline") && isKw("namespace", pos + 1)) || isPunct(";"))
      return fail("'static' applies only to the declaration of a variable, a function or an anonymous union ([dcl.stc]/4)");
    return true;
  }
  // [dcl.stc]/4: `static` among the leading decl-specifiers of a declaration (the `stat` of `simple` and
  // `topLevel` in Parser.lean): taken, `pos` past it, when what follows starts a type or (`qualified`) a
  // qualified name; otherwise it stays where it was. False on a failed check.
  bool takeStaticDecl(bool qualified, bool& stat) {
    stat = false;
    u32 q = staticAt();
    if (q == NONE) return true;
    rotateStatic(q);
    pos++;
    if (!staticChecks()) return false;
    if (startsType(pos) || (qualified && ((isIdent(pos) && isPunct("::", pos + 1)) || isPunct("::")))) {
      stat = true;
      return true;
    }
    pos--;
    unrotateStatic(q);
    return true;
  }
  // How many of the leading keywords from `pos` that takeSpecs reads past are `kw` (`constexpr` or `inline`).
  u32 specCount(const char* kw) const {
    u32 n = 0;
    for (u32 q = pos; q < ts.n; q++) {
      if (isKw("constexpr", q) || isKw("inline", q)) {
        n += isKw(kw, q);
        continue;
      }
      if (!isKw("static", q) && !staticScanKw(q)) break;
    }
    return n;
  }
  // specChecks in Parser.lean ([dcl.spec.general]/2, [dcl.constexpr]/1, [dcl.inline]/1, [basic.def]/2), on the
  // tokens from `pos`, after the `constexpr` and `inline` specifiers takeSpecsDecl took.
  bool specChecks(u32 cx, u32 inl) {
    if (cx > 1) return fail(kConstexprTwice);
    if (inl > 1) return fail("at most one 'inline' in a decl-specifier-seq ([dcl.spec.general]/2)");
    bool td = false, ext = false;
    for (u32 q = pos; q < ts.n && (isKw("static", q) || staticScanKw(q)); q++) {
      td |= isKw("typedef", q);
      ext |= isKw("extern", q);
    }
    if (td) return fail(cx > 0 ? kConstexprNotVariable : kInlineNotVariable);
    if (cx > 0 && ext) {
      // whether the declaration has an initializer: a `=` or a `{` before its `;`, outside parentheses
      bool init = false;
      u32 d = 0;
      for (u32 q = pos; q < ts.n; q++) {
        if (isPunct("(", q)) d++;
        else if (isPunct(")", q)) d = d > 0 ? d - 1 : 0;
        else if (d == 0 && (isPunct("=", q) || isPunct("{", q))) { init = true; break; }
        else if (d == 0 && isPunct(";", q)) break;
      }
      if (!init)
        return fail("'constexpr' on a declaration with 'extern' and no initializer, which is not a definition ([dcl.constexpr]/1, [basic.def]/2)");
    }
    return true;
  }
  // takeSpecs and leadingSpecs in Parser.lean ([dcl.constexpr]/1, [dcl.inline]/1): the `constexpr` and `inline`
  // specifiers among the leading keywords from `pos`, all of specScan (`static` and staticScan): moved before
  // `pos`, and `pos` past them, when what follows starts a type or (`qualified`) a qualified name; otherwise they
  // stay where they were. False on a failed check.
  bool takeSpecsDecl(bool qualified, bool& cx, bool& inl) {
    cx = inl = false;
    Vec<u32> qs;
    u32 ncx = 0, ninl = 0;
    for (u32 q = pos; q < ts.n; q++) {
      if (isKw("constexpr", q) || isKw("inline", q)) {
        qs.push(q);
        if (isKw("constexpr", q)) ncx++;
        else ninl++;
        continue;
      }
      if (!isKw("static", q) && !staticScanKw(q)) break;
    }
    if (qs.n == 0) {
      free(qs.p);
      return true;
    }
    for (u32 i = 0; i < qs.n; i++) {
      rotateStatic(qs[i]);
      pos++;
    }
    if (!specChecks(ncx, ninl)) {
      free(qs.p);
      return false;
    }
    if (startsType(pos) || (qualified && ((isIdent(pos) && isPunct("::", pos + 1)) || isPunct("::")))) {
      cx = ncx > 0;
      inl = ninl > 0;
    } else {
      for (u32 i = qs.n; i > 0; i--) {
        pos--;
        unrotateStatic(qs[i - 1]);
      }
    }
    free(qs.p);
    return true;
  }
  // constexprObj and withSpecs in Parser.lean ([dcl.constexpr]/6): the declared variables from `from` with the
  // leading specifiers of their declaration; a constexpr object const as if `const` qualified it at its top level,
  // an array's const in its elements ([basic.type.qualifier]/3), a reference not.
  void withSpecs(u32 from, u32 n, bool stat, bool cx, bool inl) {
    for (u32 i = 0; i < n; i++) {
      VarDecl& d = ast.decls[from + i];
      d.isStatic = stat;
      d.isInline = inl;
      if (!cx) continue;
      d.isConstexpr = true;
      if (types[d.ty].kind == TyKind::Ref) continue;
      if (types[d.ty].kind == TyKind::Array) d.ty = constOver(d.ty);
      else d.c = true;
    }
  }
  // S77: withAligns in Parser.lean: the alignment-specifiers at the start of the declaration (`lf`, `ln`), before those after each
  // declarator-id, for the declared variables from `from` ([dcl.pre]/4).
  void withAligns(u32 from, u32 n, u32 lf, u32 ln) {
    for (u32 i = 0; ln && i < n; i++) {
      VarDecl& d = ast.decls[from + i];
      u32 f, k;
      joinAligns(lf, ln, d.alignsFrom, d.alignsN, f, k);
      ast.decls[from + i].alignsFrom = f;
      ast.decls[from + i].alignsN = k;
    }
  }
  // typedefScan and typedefFirst in Parser.lean ([dcl.spec.general]/1): a `typedef` after other leading
  // decl-specifiers, among keywords of staticScan, class-keys, `enum`, identifiers and `::`, moved to `pos`.
  void typedefFirst() {
    for (u32 q = pos; q < ts.n; q++) {
      if (isKw("typedef", q)) {
        if (q > pos) rotateStatic(q);
        return;
      }
      bool scan = staticScanKw(q) || isKw("struct", q) || isKw("class", q) || isKw("union", q) || isKw("enum", q) ||
                  isIdent(q) || isPunct("::", q);
      if (!scan) return;
    }
  }
  // qualNameTokens in Parser.lean: the end of a type name or qualified name at `q` (`q` if there is none).
  u32 qualNameEnd(u32 q) const {
    u32 r = q;
    if (isPunct("::", r) && isIdent(r + 1)) r += 2;
    else if (isIdent(r)) r++;
    else return q;
    while (isPunct("::", r) && isIdent(r + 1)) r += 2;
    return r;
  }
  // typeSpecifierTokens in Parser.lean: the end of a class-specifier, an enum-specifier or an
  // elaborated-type-specifier at its class-key or `enum` at `q`.
  bool typeSpecifierEnd(u32 q, u32& end) const {
    u32 r = q + 1;
    if (isKw("enum", q) && (isKw("class", r) || isKw("struct", r))) r++;
    u32 nm = qualNameEnd(r);
    bool named = nm > r;
    r = nm;
    if (isIdent(r) && ts[r].text == Str("final")) r++;
    bool mid = false;
    if (isPunct(":", r)) {
      mid = true;
      while (r < ts.n && !isPunct("{", r)) {
        if (isPunct(";", r)) return false;
        r++;
      }
      if (r >= ts.n) return false;
    }
    if (isPunct("{", r)) {
      u32 depth = 0;
      for (; r < ts.n; r++) {
        if (isPunct("{", r)) depth++;
        else if (isPunct("}", r) && depth-- <= 1) {
          end = r + 1;
          return true;
        }
      }
      return false;
    }
    if (!mid && named) {
      end = r;
      return true;
    }
    return false;
  }
  // specsFirst in Parser.lean ([dcl.spec.general]/1): `static`, `constexpr` and `inline` after a type name, a
  // qualified name or a class-key's specifier (in a member-declaration, `member`, after any other keyword too) are
  // moved first, in their order, the other tokens in theirs, with `typedef` and the other storage-class-specifiers
  // there (movedWith).
  void specsFirst(bool member = false) {
    Vec<u32> qs;
    bool named = false, seen = false, primary = false;
    for (u32 q = pos; q < ts.n;) {
      bool prim = isKw("static", q) || isKw("constexpr", q) || isKw("inline", q);
      if (prim || isKw("typedef", q) || isKw("extern", q) || isKw("mutable", q) || isKw("thread_local", q)) {
        if (seen) {
          qs.push(q);
          primary = primary || prim;
        }
        q++;
      } else if (staticScanKw(q)) {
        seen = seen || member;
        q++;
      } else if (!named && (isKw("struct", q) || isKw("class", q) || isKw("union", q) || isKw("enum", q))) {
        u32 end;
        if (!typeSpecifierEnd(q, end)) break;
        named = seen = true;
        q = end;
      } else if (!named && (isIdent(q) || isPunct("::", q))) {
        u32 end = qualNameEnd(q);
        if (end == q) break;
        named = seen = true;
        q = end;
      } else {
        break;
      }
    }
    for (u32 i = 0; primary && i < qs.n; i++)
      for (u32 k = qs[i]; k > pos + i; k--) {
        Token t = ts[k];
        ts[k] = ts[k - 1];
        ts[k - 1] = t;
      }
    free(qs.p);
  }
  // memberDefSpecs in Parser.lean ([dcl.spec.general]/1, /2): `static`, `inline` and `constexpr` among the `const`
  // and `typedef` before a class-specifier or an enum-specifier in a member-declaration, taken (moved before `pos`).
  bool memberDefSpecs(bool& st, bool& inl, bool& cx) {
    st = inl = cx = false;
    u32 q = pos, nst = 0, ninl = 0, ncx = 0;
    Vec<u32> qs;
    for (; q < ts.n && (isKw("static", q) || isKw("inline", q) || isKw("constexpr", q) || isKw("const", q) || isKw("typedef", q)); q++) {
      if (isKw("static", q)) nst++;
      else if (isKw("inline", q)) ninl++;
      else if (isKw("constexpr", q)) ncx++;
      else continue;
      qs.push(q);
    }
    u32 at = pos;
    pos = q;
    bool defines = (startsClassDef() && !isClassFwd()) || startsEnumDef();
    pos = at;
    if (!defines || qs.n == 0) {
      free(qs.p);
      return true;
    }
    if (nst > 1 || ninl > 1 || ncx > 1) {
      free(qs.p);
      return fail(nst > 1 ? "duplicate 'static'" : ninl > 1 ? "duplicate 'inline'" : kConstexprTwice);
    }
    for (u32 i = 0; i < qs.n; i++) {
      rotateStatic(qs[i]);
      pos++;
    }
    free(qs.p);
    st = nst > 0;
    inl = ninl > 0;
    cx = ncx > 0;
    return true;
  }
  // memberDefChecks in Parser.lean ([dcl.stc]/1, [dcl.constexpr]/1, [dcl.inline]/1, [class.union.anon]/2), at `pos`
  // after the class-specifier or enum-specifier.
  bool memberDefChecks(bool st, bool inl, bool cx, bool anon, bool td) {
    if (!st && !inl && !cx) return true;
    if (td || isKw("typedef"))
      return fail(st ? "a storage-class-specifier with the typedef specifier ([dcl.stc]/1)" : cx ? kConstexprNotVariable : kInlineNotVariable);
    if (isPunct(";")) {
      if (anon && st) return fail("an anonymous union declaration at class scope has a storage-class-specifier ([class.union.anon]/2)");
      if (anon) return fail("'constexpr' or 'inline' on an anonymous union is not in the reference yet");
      return fail(st ? kStaticNoDeclarator : cx ? kConstexprNotVariable : kInlineNotVariable);
    }
    return true;
  }
  // definedSpecChecks in Parser.lean ([dcl.constexpr]/1, [dcl.inline]/1): a declaration with `constexpr` (`cx`) or
  // `inline` (`inl`) whose decl-specifier-seq defines a class or an enumeration, at `pos` after the specifier.
  bool definedSpecChecks(bool cx, bool inl, bool anon, bool td) {
    if (!cx && !inl) return true;
    if (td || isKw("typedef")) return fail(cx ? kConstexprNotVariable : kInlineNotVariable);
    if (isPunct(";")) {
      if (anon) return fail("'constexpr' or 'inline' on an anonymous union is not in the reference yet");
      return fail(cx ? kConstexprNotVariable : kInlineNotVariable);
    }
    return true;
  }
  // After a type name, possibly qualified, or a type keyword: whether a braced-init-list follows, so that the tokens
  // are an explicit type conversion in functional notation ([expr.type.conv]/1; braceCastAt in Parser.lean).
  bool braceCastAt(u32 at) const {
    if (typeKeyword(at)) return isPunct("{", at + 1);
    if (isPunct("::", at) && isIdent(at + 1)) at += 2;
    else if (isIdent(at)) at++;
    else return false;
    while (isPunct("::", at) && isIdent(at + 1)) at += 2;
    return isPunct("{", at);
  }
  // [dcl.ambig.res]/1 (startsParams in Parser.lean): whether the tokens after a declarator's `(` could be a
  // parameter-declaration-clause: `)`, `...` or a decl-specifier, but not a type name followed by a braced-init-list
  // (`Q q(M{1});`; before S44 called ill-formed, "expected ')'", a bug).
  bool startsParams(u32 at) { return isPunct(")", at) || isPunct("...", at) || (startsType(at) && !braceCastAt(at)); }
  bool startsType(u32 at) {
    if (typeKeyword(at) || isKw("const", at) || isKw("enum", at) || isKw("struct", at) || isKw("class", at) ||
        isKw("union", at) || laterSpecifier(at))
      return true;
    if (isPunct("::", at) && isIdent(at + 1)) {
      // `::N::n` starts a type when it names one
      bool saved = lk.any, td;
      lk.any = true;
      TypeId t;
      u32 rest;
      int r = qualifiedType(at, t, td, rest, false);
      lk.any = saved;
      return r == 1;
    }
    if (at >= ts.n || ts[at].kind != TokKind::Ident) return false;
    if (isPunct("::", at + 1)) {
      // `C::n` and `N::n` start a type when they name one; otherwise it is a qualified-id
      bool saved = lk.any, td;
      lk.any = true;
      TypeId t;
      u32 rest;
      int r = qualifiedType(at, t, td, rest, false);
      lk.any = saved;
      return r == 1;
    }
    TypeId ty;
    return typeNamed(ts[at].text, ty);
  }

  // The type a combination of simple-type-specifiers designates ([dcl.type.simple]/3).
  static bool basicOf(const Vec<Str>& ks, Basic& out) {
    auto n = [&](const char* k) { u32 c = 0; for (u32 i = 0; i < ks.n; i++) c += ks[i] == Str(k); return c; };
    u32 sg = n("signed"), un = n("unsigned");
    if (sg + un > 1) return false;
    bool u = un == 1, s = sg == 1;
    auto all = [&](const char* a, const char* b, const char* c, const char* d) {
      for (u32 i = 0; i < ks.n; i++)
        if (!(ks[i] == Str(a) || ks[i] == Str(b) || ks[i] == Str(c) || ks[i] == Str(d))) return false;
      return true;
    };
    auto single = [&](const char* k) { return ks.n == 1 && ks[0] == Str(k); };
    if (single("void")) { out = Basic::Void; return true; }
    if (single("bool")) { out = Basic::Bool; return true; }
    if (single("float")) { out = Basic::Float; return true; }
    if (single("double")) { out = Basic::Double; return true; }
    if (n("long") == 1 && n("double") == 1 && ks.n == 2) { out = Basic::LongDouble; return true; }
    if (single("wchar_t")) { out = Basic::WChar; return true; }
    if (single("char8_t")) { out = Basic::Char8; return true; }
    if (single("char16_t")) { out = Basic::Char16; return true; }
    if (single("char32_t")) { out = Basic::Char32; return true; }
    if (n("char") == 1 && all("char", "signed", "unsigned", "char")) {
      out = u ? Basic::UChar : s ? Basic::SChar : Basic::Char;
      return true;
    }
    if (n("short") == 1 && n("int") <= 1 && all("short", "int", "signed", "unsigned")) {
      out = u ? Basic::UShort : Basic::Short;
      return true;
    }
    if (n("long") == 2 && n("int") <= 1 && all("long", "int", "signed", "unsigned")) {
      out = u ? Basic::ULLong : Basic::LLong;
      return true;
    }
    if (n("long") == 1 && n("int") <= 1 && all("long", "int", "signed", "unsigned")) {
      out = u ? Basic::ULong : Basic::Long;
      return true;
    }
    if (n("long") == 0 && n("int") <= 1 && all("int", "signed", "unsigned", "int") && ks.n > 0) {
      out = u ? Basic::UInt : Basic::Int;
      return true;
    }
    return false;
  }
  // [basic.type.qualifier]/3: `const` applied to an array type attaches to its elements, so `const` over
  // an array type is the array of const elements, each bound's for an array of arrays (constOver in
  // Parser.lean); other types unchanged.
  TypeId constOver(TypeId t) {
    if (types[t].kind != TyKind::Array) return t;
    TypeId e = types[t].inner;
    u32 n = types[t].bound;
    TypeId ce = constOver(e);
    return types.array(true, ce, n);
  }
  // Whether the elements of an array type are const (elemConst in Parser.lean).
  bool elemConst(TypeId t) const { return types[t].kind == TyKind::Array && types[t].c; }
  // The top-level const of a declarator's type `t` with `c`: none for an array type, whose const is in its
  // elements ([basic.type.qualifier]/3), or a reference type, where a const a typedef-name introduces is
  // ignored ([dcl.ref]/1) (topConst in Parser.lean).
  bool topConst(bool c, TypeId t) const { return c && types[t].kind != TyKind::Array && types[t].kind != TyKind::Ref; }
  // decl-specifier-seq restricted to type specifiers and `const`. The type is a combination
  // of keywords, or one type name ([dcl.type.simple]), or `enum` and the name of an
  // enumeration ([dcl.type.elab]). A type alias of a const-qualified type gives its const, with the
  // `const` of the decl-specifier-seq or without it, redundant cv-qualifications being ignored
  // ([dcl.type.cv]/1), and `const` over an array type is in its elements (qualify in Parser.lean).
  bool declSpecs(bool& c, TypeId& base) {
    Vec<Str> ks;
    c = false;
    bool named = false, good = true, nc = false;
    for (;;) {
      TypeId ty;
      bool td = false;
      // the name in an elaborated-type-specifier: type-only lookup ([basic.lookup.elab]/1), or a
      // qualified name; a typedef-name there is ill-formed ([dcl.type.elab]/6)
      auto elabName = [&](u32 at, u32& after) -> int {
        if (startsNested(at)) {
          // [basic.lookup.elab]/2: a qualified terminal name is looked up type-only, and must find a
          // type-name
          int r = qualifiedType(at, ty, td, after, true, true);
          if (r == 0) {
            pos = at;
            fail("the qualified name of the elaborated-type-specifier names no type: its type-only lookup finds no previously declared type-name ([basic.lookup.elab]/2)");
            return -1;
          }
          return r;
        }
        after = at + 1;
        if (!checkFound(at, true)) return -1;
        return typeOnly(ts[at].text, ty, &td) ? 1 : 0;
      };
      if (isKw("enum") && (isIdent(pos + 1) || (isPunct("::", pos + 1) && isIdent(pos + 2)))) {
        u32 after;
        int r = elabName(pos + 1, after);
        if (r < 0) { good = false; break; }
        if (r == 0 || types[ty].kind != TyKind::Enum) {
          good = fail("the name after 'enum' does not name an enumeration");
          break;
        }
        if (td) { good = fail("a typedef-name after 'enum'"); break; }
        if (ks.n > 0 || named) { good = fail("invalid combination of type specifiers"); break; }
        named = true;
        base = ty;
        pos = after;
      } else if (isKw("struct") || isKw("class") || isKw("union")) {
        // elaborated-type-specifier: the class-key agrees in kind with a class ([dcl.type.elab]/7):
        // `union` for a union, `struct` or `class` for another class
        bool unionKey = isKw("union");
        // S77: an elaborated-type-specifier with an attribute-specifier-seq other than `class-key attribute-specifier-seq
        // identifier ;` ([dcl.type.elab]/3)
        if (isKw("alignas", pos + 1)) {
          pos++;
          good = fail("an elaborated-type-specifier other than 'class-key attribute-specifier-seq identifier ;' shall not have an attribute-specifier-seq ([dcl.type.elab]/3)");
          break;
        }
        if (!isIdent(pos + 1) && !(isPunct("::", pos + 1) && isIdent(pos + 2))) {
          good = fail("a class defined other than at the start of a declaration is not in the reference yet");
          break;
        }
        u32 after;
        int r = elabName(pos + 1, after);
        if (r < 0) { good = false; break; }
        if (r == 0) {
          good = fail("an elaborated type specifier that declares a class is not in the reference yet");
          break;
        }
        if (types[ty].kind != TyKind::Class) { good = fail("the name does not name a class"); break; }
        if (td) { good = fail("a typedef-name after a class-key"); break; }
        if (unionKey != lk.isUnion(types[ty].cls)) { good = fail("the class-key does not agree with the class"); break; }
        if (ks.n > 0 || named) { good = fail("invalid combination of type specifiers"); break; }
        named = true;
        base = ty;
        pos = after;
      } else if (isKw("const")) {
        if (c) { good = fail("duplicate 'const'"); break; }
        c = true;
        pos++;
      } else if (typeKeyword(pos)) {
        if (named) { good = fail("invalid combination of type specifiers"); break; }
        ks.push(ts[pos].text);
        pos++;
      } else if (isKw("enum")) {
        // S77: an enum-head's attribute-specifier-seq appertains to the enumeration ([dcl.enum]/1)
        if (isKw("alignas", pos + 1) || ((isKw("class", pos + 1) || isKw("struct", pos + 1)) && isKw("alignas", pos + 2)))
          good = alignNotHere("an enumeration ([dcl.enum]/1)");
        else good = fail("an enumeration defined other than at the start of a declaration is not in the reference yet");
        break;
      } else if (startsNested(pos)) {
        // a qualified type name, [dcl.type.simple]; otherwise the declarator-id of a member
        if (ks.n > 0 || named) break;
        u32 after;
        int r = qualifiedType(pos, ty, td, after, true, false, &nc);
        if (r < 0) { good = false; break; }
        if (r == 0) break;
        named = true;
        base = ty;
        pos = after;
      } else if (pos < ts.n && ts[pos].kind == TokKind::Ident && ks.n == 0 && !named &&
                 typeNamed(ts[pos].text, ty, &nc)) {
        if (!checkFound(pos)) { good = false; break; }
        named = true;
        base = ty;
        pos++;
      } else if (pos < ts.n && ts[pos].kind == TokKind::Ident && ks.n == 0 && !named && !checkAmbiguous(pos)) {
        // no type specifier yet: a name whose lookup set is invalid ([class.member.lookup]/6)
        good = false;
        break;
      } else if (isKw("virtual")) {
        // [dcl.fct.spec]/2: `virtual` only in the first declaration of a non-static member function,
        // which is in its class's member-specification; there, after other decl-specifiers, it is not
        // in the reference yet
        if (lk.innermost().region == Region::Class) good = fail("'virtual' after a type specifier is not in the reference yet");
        else good = fail("'virtual' outside a member-specification");
        break;
      } else if (isKw("alignas")) {
        // S77: an attribute-specifier-seq after decl-specifiers appertains to the type they determine ([dcl.spec.general]/1)
        good = ks.n == 0 && !named && !c ? alignNotHere("no variable, class data member or class declared here (after a decl-specifier, to the type, [dcl.spec.general]/1)")
                                         : alignNotHere("the type determined by the preceding decl-specifiers ([dcl.spec.general]/1)");
        break;
      } else {
        bool notYet = false;
        notYet |= laterSpecifier(pos) || isKw("typedef");
        if (notYet) good = fail("this specifier is not in the reference yet");
        break;
      }
    }
    if (good && !named) {
      Basic b;
      good = basicOf(ks, b) || fail("invalid combination of type specifiers");
      if (good) base = types.basic(b);
    }
    if (good && named) {
      c = c || nc;
      if (types[base].kind == TyKind::Array) {
        if (c) base = constOver(base);
        c = false;
      }
      // S93, [dcl.fct]/12: cv-qualifiers over a function type through a typedef-name are ignored (qualify in Parser.lean)
      if (types[base].kind == TyKind::Func) c = false;
    }
    free(ks.p);
    return good;
  }

  // [dcl.ref]/7 (refOver in Parser.lean): `&` over `c t`, `spec` when `t` is the decl-specifier-seq's type (a reference
  // type there is a typedef-name's): reference collapsing gives the lvalue reference to the referenced type, the
  // cv-qualifiers ignored ([dcl.ref]/1); a `&` over a reference a ptr-operator formed is a reference to a reference,
  // which checkTy rejects ([dcl.ref]/5).
  TypeId refOver(bool spec, bool c, TypeId t) {
    const Type& x = types[t];
    if (x.kind == TyKind::Ref && spec) return types.ref(x.c, x.inner);
    return types.ref(c, t);
  }
  // [dcl.ref]/7 for `&&` (rrefOver in Parser.lean, S90): over a typedef-name's reference type TR (`spec`), TR itself;
  // otherwise the rvalue reference to `c t` ([dcl.ref]/2), a reference to a reference over a ptr-operator's reference
  // type, which checkTy rejects ([dcl.ref]/5).
  TypeId rrefOver(bool spec, bool c, TypeId t) {
    if (types[t].kind == TyKind::Ref && spec) return t;
    return types.ref(c, t, true);
  }
  // ptr-operator sequence: `*` with optional `const` ([dcl.ptr]), `&` and (S90) `&&` ([dcl.ref]). `spec`: no ptr-operator has been
  // applied yet (refOver).
  void ptrOps(bool& c, TypeId& t, bool spec = true) {
    for (;; spec = false) {
      Nested cls;
      u32 rest;
      // [dcl.mptr]/2: nested-name-specifier `*`, where it designates a class (an inaccessible
      // member type in it leaves the tokens to fail as a declarator)
      if (nestedName(pos, cls, rest, false) == 1 && cls.isClass(types) && isPunct("*", rest)) {
        pos = rest + 1;
        t = types.memPtr(cls.cls(types), c, t);
        c = false;
        if (isKw("const")) { c = true; pos++; }
        continue;
      }
      if (isPunct("*")) {
        pos++;
        t = types.ptr(c, t);
        c = false;
        if (isKw("const")) { c = true; pos++; }
      } else if (isPunct("&")) {
        pos++;
        t = refOver(spec, c, t);
        c = false;
      } else if (isPunct("&&")) {
        pos++;
        t = rrefOver(spec, c, t);
        c = false;
      } else {
        return;
      }
    }
  }

  // type-id for the subset.
  bool typeId(bool& c, TypeId& t) {
    if (!declSpecs(c, t)) return false;
    ptrOps(c, t);
    // S92: `T(*)(P)`, `T(&)(P)`, `T(&&)(P)` ([dcl.name]/1)
    u32 at = pos;
    Str n("", 0);
    int k = ptrFnInner(kDepthLimit, c, t, n);
    if (k == 2) return false;
    if (k == 1) {
      if (n.n > 0) { pos = at; return fail("expected ')'"); }
      return true;
    }
    // [dcl.name]/1: abstract declarators the subset does not model yet
    if (isPunct("[")) return fail("an array type in a type-id is not in the reference yet");
    return true;
  }
  // Whether a type-id at `at` is followed by `)`. Otherwise what follows `(` is an expression
  // that starts with a simple-type-specifier, an explicit type conversion `T(...)` or `T{...}`
  // ([expr.type.conv]), not a type-id ([dcl.ambig.res]/2).
  bool typeIdInParens(u32 at) {
    u32 save = pos;
    Diag saved = diag;
    pos = at;
    bool c;
    TypeId t;
    bool parsed = typeId(c, t);
    bool closed = !parsed || isPunct(")");
    pos = save;
    diag = saved;
    return closed;
  }

  // The position after balanced groups `( ... )` and `[ ... ]` from `at`, as many as there are
  // (afterGroups in Parser.lean).
  u32 afterGroups(u32 at) const {
    for (u32 fuel = 100; fuel > 0; fuel--) {
      const char* o = isPunct("(", at) ? "(" : isPunct("[", at) ? "[" : nullptr;
      if (!o) return at;
      const char* c = o[0] == '(' ? ")" : "]";
      u32 depth = 0, i = at;
      bool closed = false;
      for (; i < ts.n; i++) {
        if (isPunct(o, i)) depth++;
        else if (isPunct(c, i)) {
          if (depth <= 1) { closed = true; break; }
          depth--;
        }
      }
      if (!closed) return at;
      at = i + 1;
    }
    return at;
  }
  // ---- Shapes of declarators, for [dcl.ambig.res] (the section of that name in Parser.lean) ----
  // Purely syntactic recognizers of the grammar of [dcl.decl.general]/1, [dcl.fct]/1 and [dcl.name]/1: names are told
  // apart only as type names or not (startsType, [stmt.ambig]/3), nothing is declared or checked and no state changes.
  // Each appends every reading of the tokens at `at`, as the position after it (and for a declarator whether it is a
  // noptr-declarator ending in parameters-and-qualifiers), to `out`; every reading consumes at least one token.
  struct Reading {
    u32 at;
    bool fn;
  };
  struct Readings {
    Vec<Reading> v;
    Readings() = default;
    Readings(const Readings&) = delete;
    Readings& operator=(const Readings&) = delete;
    ~Readings() { free(v.p); }
    void add(u32 at, bool fn) { v.push(Reading{at, fn}); }
  };
  // The position after a cv-qualifier-seq (skipCv).
  u32 skipCv(u32 at) const {
    while (isKw("const", at) || isKw("volatile", at)) at++;
    return at;
  }
  // A nested-name-specifier of names, `::` first or not, at least one name (nestedNames).
  bool nestedNames(u32 at, u32& out) const {
    if (isPunct("::", at)) at++;
    bool seen = false;
    while (isIdent(at) && isPunct("::", at + 1)) {
      at += 2;
      seen = true;
    }
    out = at;
    return seen;
  }
  // [dcl.decl.general]/5, ptr-operator (ptrOperatorRest).
  bool ptrOperatorRest(u32 at, u32& out) const {
    if (isPunct("*", at)) { out = skipCv(at + 1); return true; }
    if (isPunct("&", at) || isPunct("&&", at)) { out = at + 1; return true; }
    u32 r;
    if (nestedNames(at, r) && isPunct("*", r)) { out = skipCv(r + 1); return true; }
    return false;
  }
  // [dcl.decl.general]/1, declarator-id of names (declaratorIdRest).
  bool declaratorIdRest(u32 at, u32& out) const {
    if (isPunct("...", at)) at++;
    if (isPunct("::", at)) at++;
    if (!isIdent(at)) return false;
    at++;
    while (isPunct("::", at) && isIdent(at + 1)) at += 2;
    out = at;
    return true;
  }
  // The position after a type name and its nested names (typeNameRest).
  u32 typeNameRest(u32 at) const {
    u32 r;
    if (!isPunct("...", at) && declaratorIdRest(at, r)) return r;
    return at;
  }
  // The position after the balanced group from the opening `o` at `at` to its matching `c` (group in Parser.lean).
  bool groupEnd(const char* o, const char* c, u32 at, u32& out) const {
    u32 depth = 0;
    for (u32 i = at; i < ts.n; i++) {
      if (isPunct(o, i)) depth++;
      else if (isPunct(c, i)) {
        if (depth <= 1) { out = i + 1; return true; }
        depth--;
      }
    }
    return false;
  }
  // After the `)` of parameters-and-qualifiers: cv-qualifiers, a ref-qualifier, a noexcept-specifier (afterQualifiers).
  u32 afterQualifiers(u32 at) const {
    at = skipCv(at);
    if (isPunct("&", at) || isPunct("&&", at)) at++;
    if (isKw("noexcept", at)) {
      if (isPunct("(", at + 1)) {
        u32 r;
        return groupEnd("(", ")", at + 1, r) ? r : at;
      }
      return at + 1;
    }
    return at;
  }
  // The position after a default argument's initializer-clause: a `,` or a `)` outside brackets (skipInitializer).
  u32 skipInitializer(u32 at) const {
    u32 depth = 0;
    for (; at < ts.n; at++) {
      if (isPunct("(", at) || isPunct("[", at) || isPunct("{", at)) depth++;
      else if (isPunct(")", at) || isPunct("]", at) || isPunct("}", at)) {
        if (depth == 0) return at;
        depth--;
      } else if (isPunct(",", at) && depth == 0) return at;
    }
    return at;
  }
  // The decl-specifiers that are keywords and specify no type (otherSpecifiers in Parser.lean).
  bool otherSpecifier(u32 at) const {
    static const char* const ks[] = {"const",     "volatile",  "static",  "extern",  "inline",   "constexpr", "register", "thread_local",
                                     "consteval", "constinit", "mutable", "virtual", "friend", "explicit", "typedef"};
    for (const char* k : ks)
      if (isKw(k, at)) return true;
    return false;
  }
  // [dcl.spec.general]/1, /3: a decl-specifier-seq, syntactically, and whether it starts with `auto` (declSpecShape).
  bool declSpecShape(u32 at, u32& out, bool& autoFirst) {
    bool saw = false, any = false;
    u32 p = at;
    for (u32 fuel = 64; fuel > 0 && p < ts.n; fuel--) {
      if (ts[p].kind == TokKind::Keyword) {
        if (otherSpecifier(p)) { p++; any = true; continue; }
        if (typeKeyword(p) || isKw("auto", p)) { p++; saw = any = true; continue; }
        if (isKw("decltype", p) || isKw("alignas", p)) {
          u32 r;
          if (!isPunct("(", p + 1) || !groupEnd("(", ")", p + 1, r)) break;
          saw = saw || isKw("decltype", p);
          p = r;
          any = true;
          continue;
        }
        if (isKw("struct", p) || isKw("class", p) || isKw("union", p) || isKw("enum", p) || isKw("typename", p)) {
          u32 r = p + 1;
          if (isKw("class", r) || isKw("struct", r)) r++;
          r = typeNameRest(r);
          u32 e;
          if (isPunct("{", r) && groupEnd("{", "}", r, e)) r = e;
          p = r;
          saw = any = true;
          continue;
        }
        break;
      }
      if ((isIdent(p) || isPunct("::", p)) && !saw && startsType(p)) {
        p = typeNameRest(p);
        saw = any = true;
        continue;
      }
      break;
    }
    out = p;
    autoFirst = isKw("auto", at);
    return any;
  }
  // ptr-declarator, ptr-abstract-declarator and ptr-nofun-declarator (ptrShapes).
  void ptrShapes(bool idOk, bool noFun, u32 fuel, u32 at, Readings& out) {
    if (fuel == 0) return;
    fuel--;
    u32 r;
    if (ptrOperatorRest(at, r)) {
      out.add(r, false);
      Readings inner;
      ptrShapes(idOk, noFun, fuel, r, inner);
      for (u32 i = 0; i < inner.v.n; i++) out.add(inner.v[i].at, false);
      return;
    }
    noptrShapes(idOk, noFun, fuel, at, out);
  }
  // noptr-declarator, noptr-abstract-declarator and noptr-nofun-declarator; [dcl.ambig.res]/3 (noptrShapes).
  void noptrShapes(bool idOk, bool noFun, u32 fuel, u32 at, Readings& out) {
    if (fuel == 0) return;
    fuel--;
    u32 r;
    if (idOk && declaratorIdRest(at, r)) suffixShapes(noFun, true, false, fuel, r, out);
    if (isPunct("(", at) && !startsType(at + 1)) {
      Readings inner;
      ptrShapes(idOk, noFun, fuel, at + 1, inner);
      for (u32 i = 0; i < inner.v.n; i++)
        if (isPunct(")", inner.v[i].at)) suffixShapes(noFun, true, false, fuel, inner.v[i].at + 1, out);
    }
    suffixShapes(noFun, false, false, fuel, at, out);
  }
  // The suffixes of a noptr declarator (suffixShapes).
  void suffixShapes(bool noFun, bool ne, bool fn, u32 fuel, u32 at, Readings& out) {
    if (fuel == 0) return;
    fuel--;
    if (ne) out.add(at, fn);
    u32 r;
    if (isPunct("[", at) && groupEnd("[", "]", at, r)) suffixShapes(noFun, true, false, fuel, r, out);
    if (isPunct("(", at) && (ne || !noFun)) {
      Readings after;
      clauseShapes(fuel, at + 1, after);
      for (u32 i = 0; i < after.v.n; i++) suffixShapes(noFun, true, true, fuel, afterQualifiers(after.v[i].at), out);
    }
  }
  // [dcl.fct]/1, parameter-declaration-clause and its `)` (clauseShapes).
  void clauseShapes(u32 fuel, u32 at, Readings& out) {
    if (fuel == 0) return;
    fuel--;
    if (isPunct(")", at)) { out.add(at + 1, false); return; }
    if (isPunct("...", at) && isPunct(")", at + 1)) { out.add(at + 2, false); return; }
    Readings ps;
    paramShapes(fuel, at, ps);
    for (u32 i = 0; i < ps.v.n; i++) {
      u32 r = ps.v[i].at;
      if (isPunct(")", r)) out.add(r + 1, false);
      else if (isPunct("...", r) && isPunct(")", r + 1)) out.add(r + 2, false);
      else if (isPunct(",", r)) {
        if (isPunct("...", r + 1) && isPunct(")", r + 2)) out.add(r + 3, false);
        else if (!isPunct(")", r + 1)) clauseShapes(fuel, r + 1, out);
      }
    }
  }
  // [dcl.fct]/1, parameter-declaration; [dcl.ambig.res]/1's trailing-return-type only after `auto` (paramShapes).
  void paramShapes(u32 fuel, u32 at, Readings& out) {
    if (fuel == 0) return;
    fuel--;
    u32 r;
    bool autoFirst;
    if (!declSpecShape(at, r, autoFirst)) return;
    Readings decls;
    decls.add(r, false);
    Readings ds;
    ptrShapes(true, false, fuel, r, ds);
    for (u32 i = 0; i < ds.v.n; i++) {
      u32 u = ds.v[i].at;
      decls.add(u, false);
      u32 v;
      bool a2;
      if (ds.v[i].fn && autoFirst && isPunct("->", u) && declSpecShape(u + 1, v, a2)) {
        decls.add(v, false);
        Readings tr;
        ptrShapes(false, false, fuel, v, tr);
        for (u32 j = 0; j < tr.v.n; j++) decls.add(tr.v[j].at, false);
      }
    }
    for (u32 i = 0; i < decls.v.n; i++) {
      u32 u = decls.v[i].at;
      out.add(isPunct("=", u) ? skipInitializer(u + 1) : u, false);
    }
  }
  // [dcl.name]/1, [dcl.ambig.res]/2: a nofun-type-id whose nofun-declarator starts with `(` (`T(*)()`, `T(&)[2]`,
  // `T(C::*)`), up to the closing `)` (nofunTypeIdFollows in Parser.lean).
  bool nofunTypeIdFollows(u32 at) {
    u32 save = pos;
    Diag saved = diag;
    pos = at;
    bool c;
    TypeId t;
    bool r = false;
    if (declSpecs(c, t)) {
      ptrOps(c, t);
      if (isPunct("(")) {
        Readings out;
        noptrShapes(false, true, kDepthLimit, pos, out);
        for (u32 i = 0; i < out.v.n && !r; i++) r = isPunct(")", out.v[i].at);
      }
    }
    pos = save;
    diag = saved;
    return r;
  }
  // [dcl.ambig.res]/2: a type-id whose abstract declarator begins with parameters-and-qualifiers (`T()`, `T(int)`), no
  // nofun-type-id (funTypeIdFollows in Parser.lean).
  bool funTypeIdFollows(u32 at) {
    u32 save = pos;
    Diag saved = diag;
    pos = at;
    bool c;
    TypeId t;
    bool r = false;
    if (declSpecs(c, t)) {
      ptrOps(c, t);
      if (isPunct("(")) {
        Readings out;
        suffixShapes(false, false, false, kDepthLimit, pos, out);
        for (u32 i = 0; i < out.v.n && !r; i++) r = isPunct(")", out.v[i].at);
      }
    }
    pos = save;
    diag = saved;
    return r;
  }
  // [dcl.ambig.res]/1 (couldBeParams in Parser.lean): whether the tokens after a declarator's `(` could be a
  // parameter-declaration-clause and its `)`, which makes the declaration a function's; otherwise the `(` begins an
  // initializer. Its first token is one startsParams takes.
  bool couldBeParams(u32 at) {
    if (!startsParams(at) || braceCastAt(at)) return false;
    Readings out;
    clauseShapes(kDepthLimit, at, out);
    return out.v.n > 0;
  }
  // S92: function declarators in pointer, reference and array declarators and in type-ids (fnParams, fnSuffix, ptrFnInner,
  // hasMemFn in Parser.lean). The parameter-declaration-clause of such a declarator is parsed for the function type only: its
  // parameters' names are not declared (no event, MODEL.md 2.1's S92 [D]).
  bool cLink = false;   // State.cLink: in a linkage-specification of C language linkage ([dcl.link]/5)
  bool hasMemFn(TypeId t) const {
    for (;;) {
      const Type& x = types[t];
      if (x.kind == TyKind::MemPtr) return types[x.inner].kind == TyKind::Func;
      if (x.kind != TyKind::Array) return false;
      t = x.inner;
    }
  }
  // S93, [dcl.fct]/5: a parameter of type "array of T" or of function type T adjusted to "pointer to T", every other type
  // unchanged (Ty.adjustParam in Ast.lean).
  TypeId adjustParam(TypeId t) {
    const Type& x = types[t];
    if (x.kind == TyKind::Array) return types.ptr(x.c, x.inner);
    if (x.kind == TyKind::Func) return types.ptr(false, t);
    return t;
  }
  // S93, [dcl.array]/4: why an array type is not a valid type, or nullptr (arrayElemWhy in Parser.lean).
  const char* arrayElemWhy(TypeId t) const {
    while (types[t].kind == TyKind::Array) {
      TypeId e = types[t].inner;
      TyKind k = types[e].kind;
      if (k == TyKind::Ref) return "the element type of an array shall not be a reference type ([dcl.array]/4)";
      if (types.isBasic(e, Basic::Void)) return "the element type of an array shall not be cv void ([dcl.array]/4)";
      if (k == TyKind::Func) return "the element type of an array shall not be a function type ([dcl.array]/4)";
      t = e;
    }
    return nullptr;
  }
  // S93, [dcl.fct]/5, [dcl.array], [dcl.fct]/1 (paramAdjust in Parser.lean): after a parameter's declarator-id, or where an
  // abstract one's would be, whose ptr-operators and parentheses gave `c`, `t` (`ptr`: parentheses around ptr-operators), the
  // array declarator or the parameters-and-qualifiers of a function declarator, or an array or function type through a
  // typedef-name: `c`, `t` the parameter's after the adjustment to a pointer, `zero` whether the array bound is zero.
  bool paramAdjust(u32 fuel, bool ptr, bool& c, TypeId& t, bool& zero) {
    zero = false;
    if (ptr && (isPunct("[") || isPunct("(")))
      return fail(isPunct("[") ? kParamPtrArray : "a parenthesized declarator or a function type in a parameter is not in the reference yet");
    auto arr = [&](TypeId ty) -> bool {
      if (const char* why = arrayElemWhy(ty)) return fail(why);
      if (types[types[ty].inner].kind == TyKind::Array) return fail(kParamPtrArray);
      if (isPunct("(")) return fail("the element type of an array shall not be a function type ([dcl.array]/4)");
      c = false;
      t = adjustParam(ty);
      return true;
    };
    if (isPunct("[")) {
      bool unknown = false;
      TypeId ty = t;
      if (!arraySuffix(c, ty, &unknown)) return false;
      zero = !unknown && types[ty].bound == 0;
      return arr(ty);
    }
    if (isPunct("(")) {
      if (topConst(c, t)) return fail(kFnConstReturn);
      if (types[t].kind == TyKind::Array) return fail(kFunctionReturnsArray);
      if (types[t].kind == TyKind::Func) return fail(kFunctionReturnsFunction);
      TypeId f;
      if (!fnSuffix(fuel, t, f)) return false;
      if (isPunct("(")) return fail(kFunctionReturnsFunction);
      if (isPunct("[")) return fail(kFunctionReturnsArray);
      c = false;
      t = adjustParam(f);
      return true;
    }
    if (types[t].kind == TyKind::Array) {
      zero = types[t].bound == 0;
      return arr(t);
    }
    if (types[t].kind == TyKind::Func) {
      c = false;
      t = adjustParam(t);
    }
    return true;
  }
  // [dcl.fct]/3, /5: the clause after its `(`, the parameter types after /5's adjustments in `out`, `pos` after the `)`.
  bool fnParams(u32 fuel, Vec<TypeId>& out) {
    if (fuel == 0) return fail("too many parameters");
    if (isPunct(")")) { pos++; return true; }
    if (isKw("void") && isPunct(")", pos + 1)) { pos += 2; return true; }
    Str names[64];
    u32 nn = 0;
    for (;;) {
      if (isPunct("...")) return fail("a variadic function is not in the reference yet");
      if (isKw("alignas")) return alignNotHere("a function parameter ([dcl.fct]/2)");
      if (staticAt() != NONE) return fail("a function parameter declared 'static' ([dcl.stc]/4)");
      if (specCount("constexpr") > 0)
        return fail("a function parameter declared 'constexpr', which is not the definition of a variable ([dcl.constexpr]/1)");
      if (specCount("inline") > 0) return fail("'inline' on the declaration of a function parameter ([dcl.inline]/1)");
      if (isIdent(pos))
        for (u32 k = 0; k < nn; k++)
          if (names[k] == ts[pos].text)
            return fail("a parameter name of a function declarator in a pointer or reference declarator or a type-id that a later parameter's declaration names is not in the reference yet");
      bool c;
      TypeId t;
      if (!declSpecs(c, t)) return false;
      u32 beforeOps = pos;
      ptrOps(c, t);
      TypeId t1 = t;
      Str name("", 0);
      int k = ptrFnInner(fuel - 1, c, t, name);
      if (k == 2) return false;
      if (k == 0 && !parenDeclarator(64, c, t, name, pos == beforeOps) && isIdent(pos)) name = ts[pos++].text;
      if (isKw("alignas")) return alignNotHere("a function parameter ([dcl.fct]/2)");
      if (hasMemFn(t)) return fail("a pointer to member function is not in the reference yet");
      // S93, [dcl.fct]/5: an array or function declarator, or such a type through a typedef-name, adjusted to a pointer
      bool zero;
      if (!paramAdjust(fuel - 1, t != t1, c, t, zero)) return false;
      if (zero)
        return fail("a parameter of array type with a zero bound in a function declarator of a pointer, reference or array declarator or a type-id is not in the reference yet");
      if (isPunct("=")) return fail(kDefaultNotHere);
      // [dcl.fct]/2: `void` only as the whole clause `( void )`
      if (types.isBasic(t, Basic::Void)) return fail("a parameter of type void, other than the parameter-declaration-clause '(void)' ([dcl.fct]/2)");
      if (name.n > 0)
        for (u32 j = 0; j < nn; j++)
          if (names[j] == name) return fail("redeclaration of the parameter ([basic.scope.scope]/6)");
      if (isPunct("...")) return fail("a variadic function is not in the reference yet");
      if (name.n > 0) {
        if (nn == 64) return fail("too many parameters");
        names[nn++] = name;
      }
      out.push(t);
      if (isPunct(",")) { pos++; continue; }
      return expect(")");
    }
  }
  // [dcl.fct]/1: the parameters-and-qualifiers at `(` of a function type returning `r` (fnSuffix in Parser.lean).
  bool fnSuffix(u32 fuel, TypeId r, TypeId& f) {
    if (!expect("(")) return false;
    Vec<TypeId> ps;
    bool ok = fnParams(fuel, ps);
    if (ok) {
      if (isKw("const") || isKw("volatile") || isPunct("&") || isPunct("&&")) ok = fail(kFnQualifierHere);
      else if (isKw("noexcept") || isKw("throw")) ok = fail("a noexcept-specifier is not in the reference yet");
      else if (isPunct("->")) ok = fail("a trailing-return-type is not in the reference yet");
      else f = types.func(r, ps.p, ps.n, cLink);
    }
    free(ps.p);
    return ok;
  }
  // `( ptr-operators declarator-id-or-nothing ) parameters-and-qualifiers` at `pos`, after the decl-specifier-seq and
  // ptr-operators giving `c`, `t` (ptrFnInner in Parser.lean): 0, not that shape (`pos` unchanged); 1, a pointer or reference
  // to a function type returning `t` in `c`, `t`, its name in `name` (empty for an abstract declarator), `pos` after it; 2, an
  // error.
  int ptrFnInner(u32 fuel, bool& c, TypeId& t, Str& name) {
    if (!isPunct("(") || !startsPtrOp(pos + 1)) return 0;
    u32 open = pos, close = matchingParen(pos);
    if (close == NONE || !isPunct("(", close + 1)) return 0;
    Diag saved = diag;
    pos = open + 1;
    bool c0 = false;
    TypeId t0 = types.basic(Basic::Void);
    ptrOps(c0, t0, false);
    u32 afterOps = pos;
    pos = open;
    diag = saved;
    bool named = isIdent(afterOps) && afterOps + 1 == close;
    if (afterOps != close && !named) return 0;
    if (topConst(c, t)) { fail(kFnConstReturn); return 2; }
    pos = close + 1;
    TypeId f;
    if (!fnSuffix(fuel, t, f)) return 2;
    if (isPunct("(")) { fail(kFunctionReturnsFunction); return 2; }
    if (isPunct("[")) { fail(kFunctionReturnsArray); return 2; }
    u32 end = pos;
    pos = open + 1;
    bool c2 = false;
    TypeId t2 = f;
    ptrOps(c2, t2, false);
    pos = end;
    if (hasMemFn(t2)) { pos = open; fail("a pointer to member function is not in the reference yet"); return 2; }
    c = c2;
    t = t2;
    name = named ? ts[afterOps].text : Str("", 0);
    return 1;
  }
  // Whether a type-id of a pointer or reference to a function type followed by `)` is at `at` (ptrFnTypeIdFollows).
  bool ptrFnTypeIdFollows(u32 at) {
    u32 save = pos;
    Diag saved = diag;
    pos = at;
    bool c, r = false;
    TypeId t;
    if (declSpecs(c, t)) {
      ptrOps(c, t);
      Str n("", 0);
      r = ptrFnInner(kDepthLimit, c, t, n) == 1 && n.n == 0 && isPunct(")");
    }
    pos = save;
    diag = saved;
    return r;
  }
  // [dcl.fct]/3, [dcl.meaning.general]/3: a parameter's declarator in redundant parentheses at `pos` (parenDeclarator in
  // Parser.lean): `c`, `t` and `name` as the declarator in them declares, `pos` after the `)`; false, nothing changed,
  // where the parentheses hold anything else or a type name first ([dcl.ambig.res]/3).
  bool parenDeclarator(u32 fuel, bool& c, TypeId& t, Str& name, bool spec = true) {
    if (fuel == 0 || !isPunct("(") || startsType(pos + 1)) return false;
    u32 save = pos;
    bool c2 = c;
    TypeId t2 = t;
    pos++;
    u32 before = pos;
    ptrOps(c2, t2, spec);
    spec = spec && pos == before;
    if (isIdent(pos) && isPunct(")", pos + 1)) {
      name = ts[pos].text;
      pos += 2;
      c = c2;
      t = t2;
      return true;
    }
    Str n("", 0);
    if (parenDeclarator(fuel - 1, c2, t2, n, spec) && isPunct(")")) {
      pos++;
      name = n;
      c = c2;
      t = t2;
      return true;
    }
    pos = save;
    return false;
  }
  // [dcl.ambig.res]/2 after `typeid (`: a type-id of a function type or with a parenthesized abstract declarator, of
  // which the subset models only `T()` (fnTypeIdFollows in Parser.lean).
  bool fnTypeIdFollows(u32 at) { return funTypeIdFollows(at) || nofunTypeIdFollows(at); }
  // The type-id of a function type at `at`, `T()`, `T(void)` or, S93, `T(P)` (fnTypeId in Parser.lean): 0, none (`pos`
  // unchanged); 1, the function type in `out`, whether `T` is const-qualified (`k`, topConst), which a function type of the
  // subset does not hold, and the position after it in `rest`; 2, an error.
  int fnTypeId(u32 at, TypeId& out, u32& rest, bool* k = nullptr) {
    u32 save = pos;
    Diag saved = diag;
    pos = at;
    bool c;
    TypeId t;
    int r = 0;
    if (declSpecs(c, t)) {
      ptrOps(c, t);
      if (isPunct("(") && !startsPtrOp(pos + 1) && !isPunct("(", pos + 1)) {
        if (k) *k = topConst(c, t);
        diag = saved;
        TypeId f;
        if (types[t].kind == TyKind::Array) { fail(kFunctionReturnsArray); r = 2; }
        else if (types[t].kind == TyKind::Func) { fail(kFunctionReturnsFunction); r = 2; }
        else if (!fnSuffix(kDepthLimit, t, f)) r = 2;
        else if (isPunct("(")) { fail(kFunctionReturnsFunction); r = 2; }
        else if (isPunct("[")) { fail(kFunctionReturnsArray); r = 2; }
        else { r = 1; out = f; rest = pos; }
        if (r == 2) return 2;
      }
    }
    pos = save;
    diag = saved;
    return r;
  }

  u32 mk(EKind k, u32 ln) {
    Expr e{};
    e.kind = k;
    e.line = ln;
    e.a = e.b = e.c = NONE;
    ast.exprs.push(e);
    return ast.exprs.n - 1;
  }
  struct Depth {
    Parser& p;
    bool ok;
    explicit Depth(Parser& q) : p(q), ok(++q.depth <= kDepthLimit) {
      if (!ok) p.fail("expression too deeply nested");
    }
    ~Depth() { p.depth--; }
  };

  // S62: the names of [new.syn] the implementation's <new> does not declare, which the subset cannot express (DESIGN.md
  // component 12): new_handler (a pointer to function type) with get_new_handler and set_new_handler, and launder (a
  // function template) (Parse.newOmitted). S65: nothrow is declared (an inline const variable).
  static bool newOmitted(Str n) {
    static const char* const names[] = {"new_handler", "get_new_handler", "set_new_handler", "launder"};
    for (const char* x : names)
      if (n == Str(x)) return true;
    return false;
  }
  // The stop for a use of one of them, which a lookup did not find (Parse.newOmittedStop).
  bool newOmittedStop(Str n) {
    char m[300];
    snprintf(m, sizeof m, "'std::%.*s' of <new> ([new.syn]), which the implementation's header does not declare, is not in the reference yet", (int)n.n, n.p);
    return fail(m);
  }

  // primary-expression, [expr.prim].
  bool primary(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    if (pos >= ts.n) return fail("expected an expression");
    const Token& t = ts[pos];
    u32 ln = t.line;
    switch (t.kind) {
      case TokKind::Int: r = mk(EKind::Int, ln); ast.exprs[r].tok = pos++; return true;
      case TokKind::Float: r = mk(EKind::Float, ln); ast.exprs[r].tok = pos++; return true;
      case TokKind::Char: r = mk(EKind::Char, ln); ast.exprs[r].tok = pos++; return true;
      case TokKind::String: r = mk(EKind::String, ln); ast.exprs[r].tok = pos++; return true;
      case TokKind::Bool: r = mk(EKind::Bool, ln); ast.exprs[r].boolean = t.boolean; pos++; return true;
      case TokKind::Nullptr: r = mk(EKind::Nullptr, ln); pos++; return true;
      case TokKind::Ident:
        if (isPunct("::", pos + 1)) return qualifiedId(r, ln);
        {
          if (!checkAmbiguous(pos)) return false;
          Found f = lk.classify(Lookup::Unqual, t.text);
          // [basic.lookup.qual.general]/1: a namespace-name is followed by `::`
          if (f.isNamespace()) {
            char m[300];
            snprintf(m, sizeof m, "the namespace '%.*s' is not an expression", (int)t.text.n, t.text.p);
            return fail(m);
          }
          // S62: a name of <new> the implementation's header does not declare, which a using-directive could make visible
          if (f.kind == Found::None && newOmitted(t.text) && lk.stdDeclared()) return newOmittedStop(t.text);
          r = mk(EKind::Ident, ln);
          ast.exprs[r].op = t.text;
          ast.exprs[r].ref = refOf(f, t.text);
          // the point where the name appears, from which argument-dependent lookup searches
          // ([basic.lookup.argdep]/4)
          ast.refs[ast.exprs[r].ref].point = lk.next();
          pos++;
          return true;
        }
      case TokKind::Keyword:
        if (t.text == Str("this")) {   // [expr.prim.this]
          r = mk(EKind::This, ln);
          pos++;
          return true;
        }
        if (t.text == Str("requires")) return fail("a requires-expression is not in the reference yet");
        // S62: the global allocation and deallocation functions, implicitly declared in every translation unit
        // ([basic.stc.dynamic.general]/2), named by their operator-function-ids (before S62 "expected an expression", a bug);
        // S67: an id-expression (before, a stop), whose use semantic analysis decides (Expr.allocFn)
        if (t.text == Str("operator") && (isKw("new", pos + 1) || isKw("delete", pos + 1))) {
          pos++;
          r = allocFnId(ln);
          return true;
        }
        break;
      case TokKind::Udl: return fail("user-defined literals are not in the reference yet");
      case TokKind::BadNumber: return fail("not a valid literal");
      default: break;
    }
    if (isPunct("(")) {
      pos++;
      if (!expression(r) || !expect(")")) return false;
      if (ast.exprs[r].kind == EKind::MemberName) ast.exprs[r].boolean = true;
      // [basic.lookup.argdep]/1: a parenthesized name is not the unqualified-id of a call
      if (ast.exprs[r].kind == EKind::Ident && ast.exprs[r].ref != NONE) ast.refs[ast.exprs[r].ref].paren = true;
      return true;
    }
    if (isPunct("[") && startsLambda(pos)) return fail("a lambda-expression is not in the reference yet");  // [expr.prim.lambda]
    if (isPunct("::") && isIdent(pos + 1)) return qualifiedId(r, ts[pos].line);
    // S67: `::` and the operator-function-id of an allocation or deallocation function ([expr.prim.id.qual]; the
    // nested-name-specifier `::` nominates the global namespace, [basic.lookup.qual.general]/3)
    if (isPunct("::") && isKw("operator", pos + 1) && (isKw("new", pos + 2) || isKw("delete", pos + 2))) {
      u32 ln = ts[pos].line;
      pos += 2;
      r = allocFnId(ln);
      return true;
    }
    if (isPunct("::")) return fail("a name qualified by '::' alone is not in the reference yet");
    return fail("expected an expression");
  }
  // S67: the id-expression of the operator-function-id `operator new`, `operator delete`, `operator new[]` or `operator
  // delete[]` ([over.oper.general]/1), at `pos` its keyword `new` or `delete`, at the parser's point (Parse.allocFnId).
  u32 allocFnId(u32 ln) {
    bool isNew = isKw("new");
    pos++;
    bool arr = isPunct("[") && isPunct("]", pos + 1);
    if (arr) pos += 2;
    u32 r = mk(EKind::AllocFn, ln);
    ast.exprs[r].op = isNew ? (arr ? Str("operator new[]") : Str("operator new")) : (arr ? Str("operator delete[]") : Str("operator delete"));
    ast.exprs[r].newPoint = lk.next();
    return r;
  }
  // A qualified-id: a nested-name-specifier and the name of a member of the class, or of an
  // enumerator of the enumeration, it designates, or of the namespace ([expr.prim.id.qual]).
  bool qualifiedId(u32& r, u32 ln) {
    // S61: a qualified-id `N::~T` naming a destructor, in a member function `(*this).N::~T` ([expr.prim.id.general]/2)
    if (dtorShape(pos)) {
      u32 th = mk(EKind::This, ln);
      u32 d = mk(EKind::Unary, ln);
      ast.exprs[d].op = Str("*");
      ast.exprs[d].a = th;
      return dtorName(d, false, false, ln, r);
    }
    Nested q;
    u32 rest;
    int k = nestedName(pos, q, rest, true);
    if (k < 0) return false;
    if (k == 0) return fail("the name before '::' is not a class or an enumeration");
    if (q.isNs && isIdent(rest)) {
      // a name of a namespace, found by qualified lookup in it ([namespace.qual]/1); finding nothing
      // is ill-formed ([basic.lookup.general]/1)
      Str m = ts[rest].text;
      char msg[320];
      pos = rest;
      if (isPunct("::", rest + 1)) {
        snprintf(msg, sizeof msg, "'%.*s' is not a namespace, a class or an enumeration ([basic.lookup.qual.general]/1)", (int)m.n, m.p);
        return fail(msg);
      }
      Found f = lk.classify(Lookup::InNs, m, ClassId{}, q.sc.id);
      if (f.ambiguous) {
        lookup::ambiguityMessage(f, msg, sizeof msg, m);
        return fail(msg);
      }
      if (f.kind == Found::None) {
        // S62: a name of <new> the implementation's header does not declare (component 12, newOmitted)
        if (newOmitted(m) && lk.isStdScope(q.sc)) return newOmittedStop(m);
        snprintf(msg, sizeof msg, "no member named '%.*s' is declared in the namespace before this point ([namespace.qual]/1)", (int)m.n, m.p);
        return fail(msg);
      }
      if (f.isNamespace()) {
        snprintf(msg, sizeof msg, "the namespace '%.*s' is not an expression", (int)m.n, m.p);
        return fail(msg);
      }
      r = mk(EKind::Ident, ln);
      ast.exprs[r].op = m;
      ast.exprs[r].ref = refOf(f, m);
      ast.refs[ast.exprs[r].ref].qualified = true;
      pos = rest + 1;
      return true;
    }
    // S67: an allocation or deallocation function's operator-function-id after a nested-name-specifier that nominates a
    // namespace or a class: the qualified lookup finds nothing, such a function being declared in the global scope only
    // ([basic.stc.dynamic.general]/1, [class.free]): ill-formed ([basic.lookup.general]/1)
    if (isKw("operator", rest) && (isKw("new", rest + 1) || isKw("delete", rest + 1))) {
      pos = rest;
      char msg[320];
      const char* k = isKw("new", rest + 1) ? "new" : "delete";
      if (q.isNs)
        snprintf(msg, sizeof msg, "no member named 'operator %s' is declared in the namespace before this point ([namespace.qual]/1; an allocation or deallocation function is declared in the global scope only, [basic.stc.dynamic.general]/1)", k);
      else
        snprintf(msg, sizeof msg, "no member named 'operator %s' is declared in the class or enumeration before this point ([class.qual]/1, [basic.lookup.general]/1)", k);
      return fail(msg);
    }
    if (q.isNs || !isIdent(rest) || (types[q.ty].kind != TyKind::Class && types[q.ty].kind != TyKind::Enum)) {
      pos = rest;
      return fail("expected a member name after '::'");
    }
    r = mk(types[q.ty].kind == TyKind::Class ? EKind::MemberName : EKind::Qual, ln);
    ast.exprs[r].ty = q.ty;
    ast.exprs[r].member = ts[rest].text;
    pos = rest + 1;
    return true;
  }
  // Whether the tokens at `at`, a `[`, begin a lambda-expression ([expr.prim.lambda.general]/1):
  // after the lambda-introducer comes what can follow one. Mirrors startsLambda in Parser.lean.
  bool startsLambda(u32 at) const {
    u32 depth = 0, i = at;
    for (; i < ts.n; i++) {
      if (isPunct("[", i)) depth++;
      else if (isPunct("]", i) && --depth == 0) break;
    }
    if (i >= ts.n) return false;
    i++;
    static const char* const puncts[] = {"(", "{", "<", "->", "["};
    for (const char* p : puncts)
      if (isPunct(p, i)) return true;
    static const char* const kws[] = {"mutable", "constexpr", "consteval", "static", "noexcept", "requires"};
    for (const char* k : kws)
      if (isKw(k, i)) return true;
    return false;
  }

  // expression-list, after `(`.
  bool argList(u32& from, u32& n) {
    Vec<u32> ids;
    bool good = true;
    if (isPunct(")")) {
      pos++;
    } else {
      for (;;) {
        u32 e;
        // an initializer-clause: an assignment-expression or a braced-init-list
        if (!(isPunct("{") ? braced(e) : assignment(e))) { good = false; break; }
        ids.push(e);
        if (isPunct(",")) { pos++; continue; }
        good = expect(")");
        break;
      }
    }
    from = ast.args.n;
    n = ids.n;
    for (u32 i = 0; i < ids.n; i++) ast.args.push(ids[i]);
    free(ids.p);
    return good;
  }

  // The suffixes of a postfix-expression, [expr.post].
  bool postfixRest(u32& e) {
    for (;;) {
      u32 ln = line();
      if ((isPunct(".") || isPunct("->")) && dtorShape(pos + 1)) {
        // S61: a class member access whose id-expression is a destructor name ([expr.ref]/1, [expr.prim.id.dtor]/1)
        bool arrow = isPunct("->");
        pos++;
        u32 d;
        if (!dtorName(e, arrow, true, ln, d)) return false;
        e = d;
        continue;
      }
      if (isPunct("[")) {
        pos++;
        u32 i;
        if (!expression(i) || !expect("]")) return false;
        u32 r = mk(EKind::Index, ln);
        ast.exprs[r].a = e;
        ast.exprs[r].b = i;
        e = r;
      } else if ((isPunct(".") || isPunct("->")) && isIdent(pos + 1) && isPunct("::", pos + 2)) {
        // class member access by a qualified-id, [expr.ref]: [I] the nested-name-specifier's first
        // name is found by the lookup that finds it outside the member access
        Nested c;
        u32 rest;
        int k = nestedName(pos + 1, c, rest, true);
        if (k < 0) return false;
        if (k == 0 || !c.isClass(types) || !isIdent(rest)) return fail("this member access is not in the reference yet");
        u32 r = mk(EKind::MemberQ, ln);
        ast.exprs[r].a = e;
        ast.exprs[r].boolean = isPunct("->");
        ast.exprs[r].ty = c.ty;
        ast.exprs[r].member = ts[rest].text;
        pos = rest + 1;
        e = r;
      } else if ((isPunct(".") || isPunct("->")) && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Ident) {
        // class member access, [expr.ref]
        u32 r = mk(EKind::Member, ln);
        ast.exprs[r].a = e;
        ast.exprs[r].boolean = isPunct("->");
        ast.exprs[r].member = ts[pos + 1].text;
        pos += 2;
        e = r;
      } else if (isPunct("(")) {
        pos++;
        u32 from, n;
        if (!argList(from, n)) return false;
        u32 r = mk(EKind::Call, ln);
        ast.exprs[r].a = e;
        ast.exprs[r].argsFrom = from;
        ast.exprs[r].argsN = n;
        e = r;
      } else if (isPunct("++") || isPunct("--")) {
        u32 r = mk(EKind::Postfix, ln);
        ast.exprs[r].op = ts[pos].text;
        ast.exprs[r].a = e;
        pos++;
        e = r;
      } else if (isPunct(".") || isPunct("->")) {
        return fail("this member access is not in the reference yet");
      } else {
        return true;
      }
    }
  }

  // postfix-expression, [expr.post].
  bool postfix(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    u32 ln = line();
    if (isKw("static_cast")) {
      pos++;
      bool c;
      TypeId t;
      u32 e;
      if (!expect("<") || !typeId(c, t) || !castFnTypeId(c, t) || !expect(">") || !expect("(") || !expression(e) || !expect(")"))
        return false;
      r = mk(EKind::Cast, ln);
      ast.exprs[r].tyConst = c;
      ast.exprs[r].ty = t;
      ast.exprs[r].a = e;
      ast.exprs[r].boolean = true;   // static_cast, not C-style or functional notation
      return postfixRest(r);
    }
    if (isKw("dynamic_cast") || isKw("const_cast")) {
      // dynamic_cast < type-id > ( expression ), const_cast < type-id > ( expression ), [expr.post.general]
      bool dyn = isKw("dynamic_cast");
      pos++;
      bool c;
      TypeId t;
      u32 e;
      if (!expect("<") || !typeId(c, t) || !castFnTypeId(c, t) || !expect(">") || !expect("(") || !expression(e) || !expect(")"))
        return false;
      r = mk(dyn ? EKind::DynamicCast : EKind::ConstCast, ln);
      ast.exprs[r].tyConst = c;
      ast.exprs[r].ty = t;
      ast.exprs[r].a = e;
      return postfixRest(r);
    }
    if (isKw("reinterpret_cast")) return fail("a reinterpret_cast is not in the reference yet");
    if (isKw("typeid")) {
      // typeid ( type-id ), typeid ( expression ), [expr.post.general]; [dcl.ambig.res]/2: what could be a
      // type-id is one, a function type's included (`typeid(T())`; sizeof's operand is a nofun-type-id)
      pos++;
      if (!expect("(")) return false;
      if (startsType(pos) && fnTypeIdFollows(pos) && !ptrFnTypeIdFollows(pos)) {
        TypeId t;
        u32 rest;
        bool k = false;
        int fk = fnTypeId(pos, t, rest, &k);
        if (fk == 2) return false;
        if (fk == 0)
          return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
        // [dcl.fct]/1: the return type, its const included, is part of the function type
        if (k) return fail("a function type with a const-qualified return type is not in the reference yet");
        pos = rest;
        if (!expect(")")) return false;
        r = mk(EKind::TypeidType, ln);
        ast.exprs[r].ty = t;
        return postfixRest(r);
      }
      if (startsType(pos) && typeIdInParens(pos)) {
        bool c;
        TypeId t;
        if (!typeId(c, t) || !expect(")")) return false;
        r = mk(EKind::TypeidType, ln);
        ast.exprs[r].ty = t;
        return postfixRest(r);
      }
      u32 e;
      if (!expression(e) || !expect(")")) return false;
      r = mk(EKind::TypeidExpr, ln);
      ast.exprs[r].a = e;
      return postfixRest(r);
    }
    if (startsType(pos)) {
      // simple-type-specifier ( expression-list ): function-style cast, [expr.type.conv]
      bool c;
      TypeId b;
      u32 from, n;
      if (!declSpecs(c, b)) return false;
      if (isPunct("{")) {
        u32 init;
        if (!initClause(init, 1000000)) return false;
        r = mk(EKind::BraceCast, ln);
        ast.exprs[r].tyConst = c;
        ast.exprs[r].ty = b;
        ast.exprs[r].a = init;
        return postfixRest(r);
      }
      if (isPunct("(") && isPunct(")", pos + 1)) {
        pos += 2;
        r = mk(EKind::ValueInit, ln);
        ast.exprs[r].tyConst = c;
        ast.exprs[r].ty = b;
        return postfixRest(r);
      }
      if (!expect("(") || !argList(from, n)) return false;
      if (n != 1) {
        // [expr.type.conv]/2: with several initializer-clauses, a direct-initialization
        r = mk(EKind::CtorCall, ln);
        ast.exprs[r].tyConst = c;
        ast.exprs[r].ty = b;
        ast.exprs[r].a = clauses(from, n);
        return postfixRest(r);
      }
      r = mk(EKind::Cast, ln);
      ast.exprs[r].tyConst = c;
      ast.exprs[r].ty = b;
      ast.exprs[r].a = ast.args[from];
      return postfixRest(r);
    }
    return primary(r) && postfixRest(r);
  }

  // S62: the rest of a new-expression after `new` ([expr.new]/1), `global` after `::` (Parse.newExpr). A `(` after `new`
  // begins a new-placement unless the parenthesized tokens are a nofun-type-id ([dcl.ambig.res]/2's note); then the
  // parenthesized nofun-type-id or a new-type-id (a type-specifier-seq and ptr-operators, the longest sequence, /3; a
  // noptr-new-declarator and a placeholder type stop); then the new-initializer, if any.
  bool newExpr(u32& r, bool global, u32 ln) {
    u32 point = lk.next();
    bool hasPlace = false;
    u32 from = 0, n = 0;
    bool typeParens = isPunct("(") && startsType(pos + 1) && (nofunTypeIdFollows(pos + 1) || typeIdInParens(pos + 1));
    if (isPunct("(") && !typeParens) {
      pos++;
      if (!argList(from, n)) return false;
      if (n == 0) return fail("the new-placement of a new-expression is a parenthesized expression-list, which is not empty ([expr.new]/1)");
      hasPlace = true;
    }
    bool c = false;
    TypeId t;
    bool isArr = false, typeIdForm = false;
    u32 bound = NONE;
    if (isPunct("(")) {
      pos++;
      if (isKw("auto") || isKw("decltype")) return fail("a placeholder type in a new-expression ([expr.new]/2) is not in the reference yet");
      if (!startsType(pos)) return fail("expected the parenthesized nofun-type-id of a new-expression ([expr.new]/1)");
      if (nofunTypeIdFollows(pos) && !ptrFnTypeIdFollows(pos))
        return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
      // [dcl.name]/1: a type-id of a function type is no nofun-type-id
      if (funTypeIdFollows(pos))
        return fail("the parenthesized type-id of a new-expression shall be a nofun-type-id ([expr.new]/1, [dcl.name]/1), and a function type is none");
      // S64: a nofun-type-id of an array type ([dcl.name]/1): the first bound a literal or omitted, the later ones literals
      bool arrayTypeId = false;
      {
        u32 save = pos;
        Diag saved = diag;
        bool c0 = false;
        TypeId t0;
        if (declSpecs(c0, t0)) {
          ptrOps(c0, t0);
          arrayTypeId = isPunct("[");
        }
        pos = save;
        diag = saved;
      }
      if (arrayTypeId) {
        if (!declSpecs(c, t)) return false;
        ptrOps(c, t);
        pos++;
        if (isPunct("]")) {
          pos++;
          bound = NONE;
        } else if (pos + 1 < ts.n && ts[pos].kind == TokKind::Int && isPunct("]", pos + 1)) {
          bound = mk(EKind::Int, line());
          ast.exprs[bound].tok = pos;
          pos += 2;
        } else return fail("an array bound other than a literal is not in the reference yet");
        if (!arraySuffix(c, t)) return false;
        c = c || elemConst(t);
        isArr = true;
        typeIdForm = true;
        if (!expect(")")) return false;
      } else if (!typeId(c, t) || !expect(")")) return false;
    } else {
      if (isKw("auto") || isKw("decltype")) return fail("a placeholder type in a new-expression ([expr.new]/2) is not in the reference yet");
      if (!startsType(pos)) return fail("expected the new-type-id of a new-expression ([expr.new]/1)");
      if (!declSpecs(c, t)) return false;
      ptrOps(c, t);
      // S64: a noptr-new-declarator: `[ expression opt ]`, then `[ constant-expression ]`s, literals only (arraySuffix)
      if (isPunct("[")) {
        pos++;
        if (isPunct("]")) {
          pos++;
          bound = NONE;
        } else if (!expression(bound) || !expect("]")) return false;
        if (!arraySuffix(c, t)) return false;
        c = c || elemConst(t);
        isArr = true;
      }
    }
    u32 init = NONE;
    bool paren = false;
    if (isPunct("(")) {
      pos++;
      u32 f2, n2;
      if (!argList(f2, n2)) return false;
      init = clauses(f2, n2);
      paren = true;
    } else if (isPunct("{")) {
      if (!initClause(init, 1000000)) return false;
    }
    r = mk(EKind::NewE, ln);
    Expr& x = ast.exprs[r];
    x.boolean = global;
    x.newPlace = hasPlace;
    x.argsFrom = from;
    x.argsN = n;
    x.tyConst = c;
    x.ty = t;
    x.b = init;
    x.newParen = paren;
    x.newPoint = point;
    x.newArr = isArr;
    x.newTypeIdForm = typeIdForm;
    x.c = bound;
    return true;
  }

  // S63: the rest of a delete-expression after `delete` ([expr.delete]/1; Parse.deleteExpr): `delete [ ]` is an array delete
  // expression, which stops; otherwise a single-object delete expression with a cast-expression operand.
  bool deleteExpr(u32& r, bool global, u32 ln) {
    u32 point = lk.next();
    // S64: `delete [ ]`, an array delete expression (before, a stop)
    bool arr = false;
    if (isPunct("[") && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Punct && ts[pos + 1].text == Str("]")) {
      arr = true;
      pos += 2;
    }
    u32 e;
    if (!castExpr(e)) return false;
    r = mk(EKind::DeleteE, ln);
    Expr& x = ast.exprs[r];
    x.boolean = global;
    x.a = e;
    x.newPoint = point;
    x.newArr = arr;
    return true;
  }

  // unary-expression, [expr.unary].
  bool unary(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    u32 ln = line();
    static const char* const ops[] = {"++", "--", "*", "&", "+", "-", "!", "~"};
    // S62: a new-expression ([expr.unary.general]/1, [expr.new]/1), taken only at the keyword `new`, after `::` or not
    if (isPunct("::") && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Keyword && ts[pos + 1].text == Str("new")) {
      pos += 2;
      return newExpr(r, true, ln);
    }
    if (isKw("new")) {
      pos++;
      return newExpr(r, false, ln);
    }
    // S63: a delete-expression ([expr.unary.general]/1, [expr.delete]/1), taken only at the keyword `delete`, after `::` or not
    if (isPunct("::") && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Keyword && ts[pos + 1].text == Str("delete")) {
      pos += 2;
      return deleteExpr(r, true, ln);
    }
    if (pos < ts.n && ts[pos].kind == TokKind::Punct) {
      for (const char* o : ops)
        if (ts[pos].text == Str(o)) {
          Str op = ts[pos].text;
          pos++;
          u32 e;
          if (!castExpr(e)) return false;
          r = mk(EKind::Unary, ln);
          ast.exprs[r].op = op;
          ast.exprs[r].a = e;
          return true;
        }
      return postfix(r);
    }
    if (isKw("sizeof")) {
      pos++;
      if (isPunct("...")) return fail("'sizeof...' is not in the reference yet");
      // [expr.unary.general]/1: `sizeof ( nofun-type-id )`; [dcl.ambig.res]/2 and its note: `sizeof(T{...})` and
      // `sizeof(T(...))` are expressions unless the parenthesized tokens are a nofun-type-id, so `sizeof(X())` is the
      // size of a value-initialized `X` ([dcl.name]/1; S34 took it for the type-id "function returning X", a bug)
      if (isPunct("(") && startsType(pos + 1) && nofunTypeIdFollows(pos + 1) && !ptrFnTypeIdFollows(pos + 1)) {
        pos++;
        return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
      }
      if (isPunct("(") && startsType(pos + 1) && typeIdInParens(pos + 1)) {
        pos++;
        bool c;
        TypeId t;
        if (!typeId(c, t) || !expect(")")) return false;
        r = mk(EKind::SizeofType, ln);
        ast.exprs[r].ty = t;
        return true;
      }
      u32 e;
      if (!unary(e)) return false;
      r = mk(EKind::SizeofExpr, ln);
      ast.exprs[r].a = e;
      return true;
    }
    if (isKw("alignof")) {
      // [expr.alignof]; [expr.unary.general]/1: `alignof ( nofun-type-id )`, with no expression form
      pos++;
      bool c;
      TypeId t;
      if (!expect("(")) return false;
      if (startsType(pos) && nofunTypeIdFollows(pos) && !ptrFnTypeIdFollows(pos))
        return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
      if (startsType(pos) && funTypeIdFollows(pos)) return fail(kAlignofNofun);
      if (!typeId(c, t) || !expect(")")) return false;
      r = mk(EKind::AlignofType, ln);
      ast.exprs[r].ty = t;
      return true;
    }
    // [expr.throw]: a throw-expression is an assignment-expression ([expr.assign]/1), not the operand
    // of a unary or binary operator
    if (isKw("throw")) return fail("a throw-expression is an assignment-expression, not the operand of this operator ([expr.assign]/1)");
    // [expr.unary.noexcept]
    if (isKw("noexcept")) return fail("the noexcept operator is not in the reference yet");
    if (isKw("delete")) {
      pos++;
      return deleteExpr(r, false, ln);
    }
    static const char* const later[] = {"co_await", "co_yield"};
    for (const char* k : later)
      if (isKw(k)) return fail("this expression is not in the reference yet");
    return postfix(r);
  }

  // cast-expression, [expr.cast].
  bool castExpr(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    // [expr.cast]/2: `( nofun-type-id ) cast-expression`; [dcl.ambig.res]/2 (note): `(int())+1` and `(int(a))+1` are
    // expressions ([dcl.name]/1)
    if (isPunct("(") && startsType(pos + 1) && nofunTypeIdFollows(pos + 1) && !ptrFnTypeIdFollows(pos + 1)) {
      pos++;
      return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
    }
    if (isPunct("(") && startsType(pos + 1) && typeIdInParens(pos + 1)) {
      u32 ln = line();
      pos++;
      bool c;
      TypeId t;
      u32 e;
      if (!typeId(c, t) || !expect(")") || !castExpr(e)) return false;
      r = mk(EKind::Cast, ln);
      ast.exprs[r].tyConst = c;
      ast.exprs[r].ty = t;
      ast.exprs[r].a = e;
      return true;
    }
    return unary(r);
  }

  // The binary operators from multiplicative-expression up to logical-or-expression, as
  // precedence levels ([expr.mul] to [expr.log.or]). Level 0 binds loosest.
  bool binary(u32 lvl, u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    if (lvl >= 12) return castExpr(r);
    // the last level is pm-expression, [expr.mptr.oper]/1
    static const char* const levels[12][5] = {{"||"}, {"&&"}, {"|"}, {"^"}, {"&"}, {"==", "!="},
                                              {"<", ">", "<=", ">="}, {"<=>"}, {"<<", ">>"},
                                              {"+", "-"}, {"*", "/", "%"}, {".*", "->*"}};
    if (!binary(lvl + 1, r)) return false;
    for (;;) {
      bool found = false;
      if (pos < ts.n && ts[pos].kind == TokKind::Punct)
        for (const char* o : levels[lvl])
          if (o && ts[pos].text == Str(o)) found = true;
      if (!found) return true;
      u32 ln = line();
      Str op = ts[pos].text;
      pos++;
      u32 rhs;
      if (!binary(lvl + 1, rhs)) return false;
      u32 n = mk(EKind::Binary, ln);
      ast.exprs[n].op = op;
      ast.exprs[n].a = r;
      ast.exprs[n].b = rhs;
      r = n;
    }
  }

  // conditional-expression and assignment-expression, [expr.cond], [expr.assign].
  bool assignment(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    u32 ln = line();
    if (isKw("throw")) {
      // throw-expression ([expr.throw]): `throw` and an optional assignment-expression, absent where
      // what follows cannot begin one
      pos++;
      u32 a = NONE;
      bool none = pos >= ts.n;
      static const char* const ends[] = {";", ")", "]", "}", ",", ":"};
      for (const char* e : ends)
        if (isPunct(e)) none = true;
      if (!none && !assignment(a)) return false;
      r = mk(EKind::Throw, ln);
      ast.exprs[r].a = a;
      return true;
    }
    u32 c;
    if (!binary(0, c)) return false;
    if (isPunct("?")) {
      pos++;
      u32 a, b;
      if (!expression(a) || !expect(":") || !assignment(b)) return false;
      r = mk(EKind::Cond, ln);
      ast.exprs[r].a = c;
      ast.exprs[r].b = a;
      ast.exprs[r].c = b;
      return true;
    }
    static const char* const ops[] = {"=", "*=", "/=", "%=", "+=", "-=", ">>=", "<<=", "&=", "^=", "|="};
    if (pos < ts.n && ts[pos].kind == TokKind::Punct)
      for (const char* o : ops)
        if (ts[pos].text == Str(o)) {
          Str op = ts[pos].text;
          pos++;
          u32 rhs;
          // [expr.assign]/8: a braced-init-list on the right of an assignment
          if (!(op == Str("=") && isPunct("{") ? braced(rhs) : assignment(rhs))) return false;
          r = mk(EKind::Assign, ln);
          ast.exprs[r].op = op;
          ast.exprs[r].a = c;
          ast.exprs[r].b = rhs;
          return true;
        }
    r = c;
    return true;
  }

  // conditional-expression ([expr.cond]): a logical-or-expression, or one followed by
  // `? expression : assignment-expression`. The width of a bit-field is the longest one
  // ([class.mem.general]/14).
  bool conditional(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    u32 ln = line();
    u32 c;
    if (!binary(0, c)) return false;
    if (!isPunct("?")) {
      r = c;
      return true;
    }
    pos++;
    u32 a, b;
    if (!expression(a) || !expect(":") || !assignment(b)) return false;
    r = mk(EKind::Cond, ln);
    ast.exprs[r].a = c;
    ast.exprs[r].b = a;
    ast.exprs[r].c = b;
    return true;
  }

  // expression, [expr.comma].
  bool expression(u32& r) {
    Depth d(*this);
    if (!d.ok) return false;
    if (!assignment(r)) return false;
    while (isPunct(",")) {
      u32 ln = line();
      pos++;
      u32 rhs;
      if (!assignment(rhs)) return false;
      u32 n = mk(EKind::Comma, ln);
      ast.exprs[n].a = r;
      ast.exprs[n].b = rhs;
      r = n;
    }
    return true;
  }

  // Array bounds after a declarator name: `[N]`, with N an integer literal for now. An array whose
  // elements are arrays of const elements is itself an array of const elements
  // ([basic.type.qualifier]/3), as `const int x[3][2]` is.
  bool arraySuffix(bool c, TypeId& t, bool* unknown = nullptr) {
    Vec<u32> dims;
    if (unknown) {
      *unknown = isPunct("[") && isPunct("]", pos + 1);
      if (*unknown) {
        dims.push(0);
        pos += 2;
      }
    }
    while (isPunct("[")) {
      if (pos + 2 < ts.n && ts[pos + 1].kind == TokKind::Int && isPunct("]", pos + 2)) {
        dims.push(static_cast<u32>(ts[pos + 1].intLit.value.low64()));
        pos += 3;
      } else {
        free(dims.p);
        return fail("an array bound other than a literal is not in the reference yet");
      }
    }
    for (u32 i = dims.n; i > 0; i--) t = types.array(c || elemConst(t), t, dims[i - 1]);
    free(dims.p);
    return true;
  }

  // Whether the tokens at `at` begin a ptr-operator ([dcl.decl.general]/4): `*`, `&`, `&&`, or a
  // nested-name-specifier followed by `*`.
  bool startsPtrOp(u32 at) const {
    return isPunct("*", at) || isPunct("&", at) || isPunct("&&", at) || (isIdent(at) && isPunct("::", at + 1));
  }

  // S77: the position after the alignment-specifiers at `at`, without parsing them (`alignas` and a balanced parenthesized
  // group each; skipAligns in Parser.lean).
  u32 skipAligns(u32 at) const {
    for (u32 fuel = 64; fuel > 0 && isKw("alignas", at) && isPunct("(", at + 1); fuel--) {
      u32 depth = 0, i = at + 1;
      for (; i < ts.n; i++) {
        if (isPunct("(", i)) depth++;
        else if (isPunct(")", i) && --depth == 0) break;
      }
      if (i >= ts.n) return at;
      at = i + 1;
    }
    return at;
  }
  // S77: [dcl.align]/1: the message for an alignment-specifier appertaining to `what` (alignNotHere in Parser.lean).
  bool alignNotHere(const char* what) {
    char m[300];
    snprintf(m, sizeof m, "an alignment-specifier appertains to %s, but it may be applied only to a variable, a class data member that is not a bit-field, or a class ([dcl.align]/1)", what);
    return fail(m);
  }
  // S77: the alignment-specifiers of an attribute-specifier-seq at `pos` ([dcl.attr.grammar]/1; alignSpecs and alignsAt in
  // Parser.lean), pushed to `aligns` (`from`, `n`; none unless the tokens start with `alignas`): `alignas ( nofun-type-id )` as
  // the expression `alignof ( nofun-type-id )` ([dcl.align]/3), taken as sizeof takes its type-id ([dcl.ambig.res]/2), or
  // `alignas ( constant-expression )`; an ellipsis (a pack expansion) and an attribute-specifier `[[` among them stop.
  bool alignsAt(u32& from, u32& n) {
    from = ast.aligns.n;
    n = 0;
    if (!isKw("alignas")) return true;
    static const char* const pack = "an alignment-specifier with an ellipsis, a pack expansion ([dcl.align]/1, [temp.variadic]), is not in the reference yet";
    Vec<AlignSpecD> got;
    bool good = true;
    for (u32 fuel = 64;; fuel--) {
      if (fuel == 0) { good = fail("attribute-specifier-seq too long"); break; }
      if (isPunct("[") && isPunct("[", pos + 1)) { good = fail("an attribute is not in the reference yet"); break; }
      if (!isKw("alignas")) break;
      u32 ln = line();
      pos++;
      if (!expect("(")) { good = false; break; }
      u32 e;
      if (startsType(pos) && nofunTypeIdFollows(pos) && !ptrFnTypeIdFollows(pos)) {
        good = fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
        break;
      } else if (startsType(pos) && typeIdInParens(pos)) {
        bool c;
        TypeId t;
        if (!typeId(c, t)) { good = false; break; }
        e = mk(EKind::AlignofType, ln);
        ast.exprs[e].ty = t;
      } else {
        u32 save = pos;
        Diag saved = diag;
        bool c;
        TypeId t;
        bool packed = typeId(c, t) && isPunct("...");
        pos = save;
        diag = saved;
        if (packed) { good = fail(pack); break; }
        if (!conditional(e)) { good = false; break; }
      }
      if (isPunct("...")) { good = fail(pack); break; }
      if (!expect(")")) { good = false; break; }
      got.push(AlignSpecD{ln, e});
    }
    from = ast.aligns.n;
    n = good ? got.n : 0;
    for (u32 i = 0; good && i < got.n; i++) ast.aligns.push(got[i]);
    free(got.p);
    return good;
  }
  // S77: the alignment-specifiers (`f1`, `n1`) at the start of a declaration before those (`f2`, `n2`) after a declarator-id, as
  // one range of `aligns` (withAligns in Parser.lean).
  void joinAligns(u32 f1, u32 n1, u32 f2, u32 n2, u32& from, u32& n) {
    if (n1 == 0) { from = f2; n = n2; return; }
    if (n2 == 0) { from = f1; n = n1; return; }
    from = ast.aligns.n;
    n = n1 + n2;
    for (u32 i = 0; i < n1; i++) { AlignSpecD a = ast.aligns[f1 + i]; ast.aligns.push(a); }
    for (u32 i = 0; i < n2; i++) { AlignSpecD a = ast.aligns[f2 + i]; ast.aligns.push(a); }
  }

  // The `)` matching the `(` at `at`, or NONE.
  u32 matchingParen(u32 at) const {
    u32 depth = 0;
    for (u32 i = at; i < ts.n; i++) {
      if (isPunct("(", i)) depth++;
      else if (isPunct(")", i) && --depth == 0) return i;
    }
    return NONE;
  }

  // declarator for the subset: pointer operators, a name, array bounds ([dcl.decl]), and
  // parentheses around a declarator. `unknown`: the outermost bound is omitted ([dcl.array]).
  // S77: the alignment-specifiers after the declarator-id of the declarator being parsed ([dcl.meaning.general]/1), in `aligns`.
  u32 declAlignFrom = 0, declAlignN = 0;
  // A declarator and the alignment-specifiers after its declarator-id, for the declarations of variables and data members,
  // which take them (declaratorA in Parser.lean).
  // S93: the parenthesized function declarators a declarator with `fnOk` left for the caller (declaratorAN in Parser.lean
  // moves the function declarator's parameters-and-qualifiers before the tokens after the outer suffix): once the caller
  // has parsed them up to the `)` at `close`, the tokens continue at `after` (takeJumps), innermost first.
  struct Jump { u32 close, after; };
  Vec<Jump> jumps;
  void takeJumps() {
    u32 k = 0;
    while (k < jumps.n && pos == jumps[k].close) pos = jumps[k++].after;
    jumps.n = 0;
  }
  bool declaratorA(bool c, TypeId b, Str& name, bool& dc, TypeId& t, bool& unknown, u32& alFrom, u32& alN, bool fnOk = false) {
    declAlignFrom = ast.aligns.n;
    declAlignN = 0;
    jumps.n = 0;
    bool ok = declaratorCore(c, b, name, dc, t, unknown, 64, true, fnOk);
    alFrom = declAlignFrom;
    alN = declAlignN;
    return ok;
  }
  // A declarator whose declarator-id has no alignment-specifier after it (S77: one with them is ill-formed, [dcl.align]/1).
  bool declarator(bool c, TypeId b, Str& name, bool& dc, TypeId& t, bool& unknown) {
    u32 at = pos, f, n;
    if (!declaratorA(c, b, name, dc, t, unknown, f, n)) return false;
    if (n) {
      pos = at;
      return alignNotHere("the entity declared, which is not a variable or a class data member");
    }
    return true;
  }
  bool declaratorCore(bool c, TypeId b, Str& name, bool& dc, TypeId& t, bool& unknown, u32 fuel = 64, bool spec = true, bool fnOk = false) {
    t = b;
    u32 at0 = pos;
    ptrOps(c, t, spec);
    spec = spec && pos == at0;
    // [dcl.meaning.general]/8: in `T ( D1 )` the declarator-id has the type it has in `T D1`. With
    // a ptr-operator in front of D1, an array or function suffix after the parentheses makes a
    // pointer or reference to an array or a function. Without one, the parentheses do not alter
    // the binding: the array bounds after them apply to `T` first ([dcl.array]/3), then D1, which
    // fills them. Mirrors declaratorN in Parser.lean.
    if (isPunct("(")) {
      if (fuel == 0) return fail("declarator too deeply nested");
      if (startsPtrOp(pos + 1)) {
        u32 open = pos, close = matchingParen(pos);
        // S92: `T ( ptr-operator D1 ) parameters-and-qualifiers`: a pointer or reference to a function ([dcl.meaning.general]/8,
        // [dcl.fct]/1; declaratorAN in Parser.lean)
        if (close != NONE && isPunct("(", close + 1)) {
          if (topConst(c, t)) return fail(kFnConstReturn);
          pos = close + 1;
          TypeId f;
          if (!fnSuffix(fuel - 1, t, f)) return false;
          if (isPunct("(")) return fail(kFunctionReturnsFunction);
          if (isPunct("[")) return fail(kFunctionReturnsArray);
          u32 after = pos;
          pos = open + 1;
          if (!declaratorCore(false, f, name, dc, t, unknown, fuel - 1, false, fnOk)) return false;
          // S93: where the caller declares a function (`fnOk`), the function declarator inside is the function's own
          // (`int (*h())(int)`); its parameters-and-qualifiers at `pos`, then the tokens continue at `after` (takeJumps)
          if (pos != close && isPunct("(") && fnOk && couldBeParams(pos + 1)) {
            if (hasMemFn(t)) { pos = open; return fail("a pointer to member function is not in the reference yet"); }
            jumps.push(Jump{close, after});
            return true;
          }
          if (pos != close && isPunct("(")) return fail("a function returning a pointer or reference to a function is not in the reference yet");
          // S93: a qualified declarator-id in parentheses (before, "expected ')'", a false ill-formed report)
          if (pos != close && isPunct("::")) return fail(kQualifiedInParens);
          if (pos != close) return fail("expected ')'");
          if (hasMemFn(t)) { pos = open; return fail("a pointer to member function is not in the reference yet"); }
          pos = after;
          return true;
        }
        pos++;
        if (!declaratorCore(c, t, name, dc, t, unknown, fuel - 1, spec) || !expect(")")) return false;
        if (isPunct("[") || isPunct("("))
          return fail("a declarator of a pointer or reference to an array is not in the reference yet");
        return true;
      }
      u32 open = pos, close = matchingParen(pos);
      if (close == NONE) return fail("expected ')'");
      pos = close + 1;
      TypeId outer = t;
      if (!arraySuffix(c, outer)) return false;
      u32 after = pos;
      pos = open + 1;
      if (!declaratorCore(c, outer, name, dc, t, unknown, fuel - 1, spec && outer == t, fnOk)) return false;
      // S92: a function declarator in the parentheses (`int (h());`; called ill-formed before, a bug): a function returning a
      // function or an array if a suffix follows them ([dcl.fct]/16); S93: where the caller declares a function, the function's
      // own (takeJumps); else a form the subset does not model (Parser.lean)
      if (pos != close && isPunct("(")) {
        if (isPunct("(", close + 1)) { pos = close + 1; return fail(kFunctionReturnsFunction); }
        if (isPunct("[", close + 1)) { pos = close + 1; return fail(kFunctionReturnsArray); }
        if (fnOk && couldBeParams(pos + 1)) {
          jumps.push(Jump{close, after});
          return true;
        }
        return fail("a function declarator in parentheses is not in the reference yet");
      }
      if (pos != close && isPunct("::")) return fail(kQualifiedInParens);
      if (pos != close) return fail("expected ')'");
      pos = after;
      return true;
    }
    // S77: an attribute-specifier-seq after a ptr-operator appertains to the pointer, reference or pointer-to-member type; at
    // the start of a declarator, after the decl-specifier-seq, to the type it determines ([dcl.spec.general]/1)
    if (isKw("alignas")) {
      if (pos == at0) return alignNotHere("the type determined by the preceding decl-specifiers ([dcl.spec.general]/1)");
      return alignNotHere("the pointer, reference or pointer-to-member type of a ptr-operator ([dcl.ptr]/1, [dcl.ref]/1, [dcl.mptr]/2)");
    }
    // operator-function-id for the assignment operator ([over.oper.general]/1, [over.assign])
    if (isKw("operator") && isPunct("=", pos + 1)) {
      name = Str("operator=");
      pos += 2;
      dc = c;
      unknown = false;
      return true;
    }
    // `operator==`, declared only by the implementation's `type_info` ([type.info]; component 12): a
    // member function no expression of the subset calls, `==` on its class stopping (hasOperatorEq)
    if (isKw("operator") && ts[pos].origin == pp::Origin::Impl && isPunct("==", pos + 1)) {
      name = Str("operator==");
      pos += 2;
      dc = c;
      unknown = false;
      return true;
    }
    // S62: the global allocation and deallocation functions, declared only by the implementation's <new> ([new.syn];
    // component 12): `operator new`, `operator new[]`, `operator delete`, `operator delete[]` ([over.oper.general]/1)
    if (isKw("operator") && ts[pos].origin == pp::Origin::Impl && (isKw("new", pos + 1) || isKw("delete", pos + 1))) {
      bool isNew = isKw("new", pos + 1);
      if (isPunct("[", pos + 2) && isPunct("]", pos + 3)) {
        name = Str(isNew ? "operator new[]" : "operator delete[]");
        pos += 4;
      } else {
        name = Str(isNew ? "operator new" : "operator delete");
        pos += 2;
      }
      dc = c;
      unknown = false;
      return true;
    }
    if (isKw("operator"))
      return fail("an operator function other than the assignment operator, or a conversion function, is not in the reference yet");
    if (isPunct("...")) return fail("a pack is not in the reference yet");
    if (pos >= ts.n || ts[pos].kind != TokKind::Ident) return fail("expected a declarator name");
    name = ts[pos].text;
    pos++;
    // S77: the attribute-specifier-seq after the declarator-id appertains to the entity declared ([dcl.meaning.general]/1); one
    // after an array declarator's `]` to the array type ([dcl.array]/3), which [dcl.align]/1 does not allow
    if (!alignsAt(declAlignFrom, declAlignN)) return false;
    TypeId before = t;
    if (!arraySuffix(c, t, &unknown)) return false;
    if (isKw("alignas")) return alignNotHere("the array type of an array declarator ([dcl.array]/3)");
    dc = t != before ? false : c;
    return true;
  }

  // A braced-init-list as an expression operand.
  // The arguments from `from` in `args` as a list of initializer-clauses, an id in `inits`.
  u32 clauses(u32 from, u32 n) {
    Vec<u32> kids;
    for (u32 i = 0; i < n; i++) {
      const Expr& x = ast.exprs[ast.args[from + i]];
      if (x.kind == EKind::Braced) {
        kids.push(x.a);
      } else {
        Init in{};
        in.e = ast.args[from + i];
        ast.inits.push(in);
        kids.push(ast.inits.n - 1);
      }
    }
    Init list{};
    list.isList = true;
    list.from = ast.initKids.n;
    list.n = kids.n;
    for (u32 i = 0; i < kids.n; i++) ast.initKids.push(kids[i]);
    free(kids.p);
    ast.inits.push(list);
    return ast.inits.n - 1;
  }
  bool braced(u32& r) {
    u32 ln = line();
    u32 init;
    if (!initClause(init, 1000000)) return false;
    r = mk(EKind::Braced, ln);
    ast.exprs[r].a = init;
    return true;
  }

  // initializer-clause ([dcl.init.general]/1). The fuel bounds nesting and length together,
  // as in the reference. A clause of a braced list that starts with `.` and an identifier is
  // a designated-initializer-clause.
  bool initClause(u32& r, u32 fuel) {
    if (fuel == 0) return fail("initializer nested too deeply");
    if (!isPunct("{")) {
      Init in{};
      if (!assignment(in.e)) return false;
      ast.inits.push(in);
      r = ast.inits.n - 1;
      return true;
    }
    pos++;
    fuel--;
    Vec<u32> kids;
    bool good = true;
    for (;;) {
      if (fuel == 0) { good = fail("initializer too long"); break; }
      fuel--;
      if (isPunct("}")) { pos++; break; }
      u32 k;
      if (isPunct(".") && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Ident) {
        // designator brace-or-equal-initializer
        Str name = ts[pos + 1].text;
        pos += 2;
        if (isPunct("=")) pos++;
        else if (!isPunct("{")) { good = fail("expected '=' or '{' after a designator"); break; }
        u32 inner;
        if (!initClause(inner, fuel)) { good = false; break; }
        Init d{};
        d.isDesig = true;
        d.name = name;
        d.e = inner;
        ast.inits.push(d);
        k = ast.inits.n - 1;
      } else if (!initClause(k, fuel)) {
        good = false;
        break;
      }
      kids.push(k);
      if (isPunct(",")) { pos++; continue; }   // a trailing comma is allowed
      good = expect("}");
      break;
    }
    if (good) {
      Init in{};
      in.isList = true;
      in.from = ast.initKids.n;
      in.n = kids.n;
      for (u32 i = 0; i < kids.n; i++) ast.initKids.push(kids[i]);
      ast.inits.push(in);
      r = ast.inits.n - 1;
    }
    free(kids.p);
    return good;
  }

  // init-declarator-list ending in `;` ([dcl.pre]).
  bool initDeclarators(bool c, TypeId b, bool haveFirst, Str name, bool dc, TypeId t, bool unknown, u32& from,
                       u32& n, u32 firstAlF = 0, u32 firstAlN = 0) {
    Vec<VarDecl> ds;
    bool good = true;
    for (;;) {
      // S77: with the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1)
      u32 alF = firstAlF, alN = firstAlN;
      if (!haveFirst && !declaratorA(c, b, name, dc, t, unknown, alF, alN)) { good = false; break; }
      haveFirst = false;
      firstAlN = 0;
      if (!notTypedef(name)) { good = false; break; }
      u32 prior = priorRef(name);
      u32 id = declareId(name);   // [basic.scope.pdecl]/1: declared before its initializer
      // brace-or-equal-initializer, [dcl.init.general]/1
      u32 init = NONE;
      bool direct = false, paren = false;
      if (isPunct("=")) {
        pos++;
        if (!initClause(init, 1000000)) { good = false; break; }
      } else if (isPunct("{")) {
        direct = true;
        if (!initClause(init, 1000000)) { good = false; break; }
      } else if (isPunct("(")) {
        // [dcl.ambig.res]/1: what can be a parameter-declaration-clause makes a function declaration
        if (couldBeParams(pos + 1)) {
          good = fail("a declaration of a function in this form is not in the reference yet");
          break;
        }
        pos++;
        u32 from, n;
        if (!argList(from, n)) { good = false; break; }
        init = clauses(from, n);
        paren = true;
      }
      VarDecl vd{name, dc, t, init, unknown, direct, paren};
      vd.id = id;
      vd.prior = prior;
      vd.alignsFrom = alF;
      vd.alignsN = alN;
      ds.push(vd);
      if (isPunct(",")) { pos++; continue; }
      good = expect(";");
      break;
    }
    from = ast.decls.n;
    n = ds.n;
    for (u32 i = 0; i < ds.n; i++) ast.decls.push(ds[i]);
    free(ds.p);
    return good;
  }

  u32 mkStmt(SKind k, u32 ln) {
    Stmt s{};
    s.kind = k;
    s.line = ln;
    s.e = s.e2 = s.s1 = s.s2 = s.s3 = NONE;
    ast.stmts.push(s);
    return ast.stmts.n - 1;
  }

  // Whether the tokens begin an enum-specifier or an opaque-enum-declaration rather than a
  // use of an enumeration's name.
  bool startsEnumDef() const {
    if (!isKw("enum")) return false;
    u32 at = pos + 1;
    if (isKw("class", at) || isKw("struct", at)) at++;
    if (at < ts.n && ts[at].kind == TokKind::Ident) at++;
    return isPunct("{", at) || isPunct(":", at);
  }

  // enum-specifier ([dcl.enum]), at `enum`, in the class `cid` (with the access `acc` of the
  // member-declaration) for a member enumeration. The enumeration is the entity of its key
  // (MODEL.md 3), decided before its ID is stored: of its name and the scope the specifier inhabits,
  // the class for a member enumeration, or for an unnamed one the first event the specifier commits.
  // Its name is declared at the end of its enum-head ([basic.scope.pdecl]/3), a
  // member in a class ([class.mem.general]/5); its enumerator-list is in the enumeration's scope
  // ([basic.scope.enum]/1), each enumerator declared there after its enumerator-definition
  // ([basic.scope.pdecl]/5); then an unscoped enumeration's enumerators are also bound in the
  // enclosing scope ([dcl.enum]/12). Mirrors enumSpec and its callers in Parser.lean.
  bool enumSpec(u32& out, ClassId cid = ClassId{}, Access acc = Access::Public, Str cls = Str()) {
    EnumDef d{};
    d.line = line();
    pos++;
    d.isScoped = isKw("class") || isKw("struct");
    if (d.isScoped) pos++;
    d.name = Str("", 0);
    if (pos < ts.n && ts[pos].kind == TokKind::Ident) d.name = ts[pos++].text;
    // [dcl.enum]/2: a scoped enumeration has a name
    if (d.isScoped && d.name.n == 0) return fail("a scoped enumeration needs a name");
    if (isPunct(":")) {
      pos++;
      bool c;
      if (!declSpecs(c, d.base)) return false;
      d.hasBase = true;
    }
    if (isPunct(";")) return fail("an opaque enumeration declaration is not in the reference yet");
    // the enumeration its key gives (no event has been committed since its first token)
    ClassKey key = cid.v == NONE ? lk.keyHere(d.name)
                   : d.name.n == 0 ? ClassKey::mkUnnamed(EventId{lk.next()})
                                   : ClassKey::mkMember(cid, d.name);
    d.id = lk.declareEnumKey(lookup::State::toEnum(key));
    if (cid.v == NONE) d.namePrior = priorRef(d.name);
    if (d.name.n > 0) {
      d.nameId = lk.next();
      if (cid.v == NONE) {
        if (!notTypedef(d.name)) return false;
        // [basic.link]/8, /11: a class of its key is the same entity, a type of another kind
        if (lk.classHasKey(key)) return fail("the name is declared as a class in this scope, a type of another kind");
        if (!enumBesideOthers(d.name)) return false;
        declareType(d.name, types.enumT(d.id));
      } else {
        // [class.mem.general]/25: not named as the class; /8: a member is declared once
        if (cls.n > 0 && d.name == cls) return fail("a member type or enumerator named as its class");
        if (inScope(d.name).kind == Found::Type) return fail("redeclaration of a member");
        // [basic.link]/8, /11: a member class of its key, hidden by a member of its name
        if (lk.classHasKey(key)) return fail("the name is declared as a class in this scope, a type of another kind");
        if (!enumBesideOthers(d.name)) return false;
        if (!notUsing(d.name, Kind::type(types.enumT(d.id)))) return false;
        declareMember(cid, acc, d.name, true, types.enumT(d.id));
      }
    }
    // [dcl.enum]/5, /6: one whose underlying type is fixed, given or scoped, is complete here
    bool fixed = d.isScoped || d.hasBase;
    if (fixed) {
      d.done = lk.next();
      lk.completeEnum(d.id);
    }
    if (!expect("{")) return false;
    lookup::Mark mark = lk.mark();
    lk.enter(Region::Enum);
    Vec<Enumerator> es;
    Vec<u32> eids;
    bool good = true;
    for (;;) {
      if (isPunct("}")) { pos++; break; }
      if (pos >= ts.n || ts[pos].kind != TokKind::Ident) { good = fail("expected an enumerator"); break; }
      Enumerator e{ts[pos++].text, NONE};
      if (isPunct("=")) {
        pos++;
        if (!assignment(e.init)) { good = false; break; }
      }
      es.push(e);
      eids.push(declareId(e.name));
      if (isPunct(",")) {
        pos++;
        continue;
      }
      good = expect("}");
      break;
    }
    lk.after(mark);
    // otherwise at its closing brace
    if (good && !fixed) {
      d.done = lk.next();
      lk.completeEnum(d.id);
    }
    if (good) {
      d.from = ast.enumerators.n;
      d.n = es.n;
      for (u32 i = 0; i < es.n; i++) ast.enumerators.push(es[i]);
      d.idsFrom = ast.ids.n;
      for (u32 i = 0; i < eids.n; i++) ast.ids.push(eids[i]);
      u32 ne = d.isScoped ? 0 : es.n;
      // the enumerators bound in the enclosing scope, or as members ([dcl.enum]/12), with what the
      // innermost lookup found of each before it
      Vec<u32> outer, priors;
      if (cid.v == NONE) {
        for (u32 i = 0; good && i < ne; i++) good = notTypedef(es[i].name);
        for (u32 i = 0; good && i < ne; i++) {
          priors.push(priorRef(es[i].name));
          outer.push(declareId(es[i].name));
        }
      } else {
        // a member enumeration's enumerators, if unscoped, are members ([class.mem.general]/5,
        // [dcl.enum]/12), not named as the class (/25)
        for (u32 i = 0; good && i < ne; i++)
          if (cls.n > 0 && es[i].name == cls) good = fail("a member type or enumerator named as its class");
        // [basic.scope.scope]/4, /6: an enumerator and a typedef-name of its name conflict; a member
        // class or enumeration of its name, its own enumeration's included ([dcl.enum]/2), does not
        // correspond to it
        for (u32 i = 0; good && i < ne; i++) {
          Found at = inScope(es[i].name);
          if (at.kind == Found::Type && at.typedef_) good = fail("the name is declared as a typedef-name in this scope");
        }
        for (u32 i = 0; good && i < ne; i++) good = notUsing(es[i].name, Kind::nonType());
        for (u32 i = 0; good && i < ne; i++) {
          priors.push(NONE);
          outer.push(lk.next());
          declareMember(cid, acc, es[i].name, false, 0);
        }
      }
      d.outerFrom = ast.ids.n;
      d.outerN = outer.n;
      for (u32 i = 0; i < outer.n; i++) ast.ids.push(outer[i]);
      d.outerPriorsFrom = ast.ids.n;
      for (u32 i = 0; i < priors.n; i++) ast.ids.push(priors[i]);
      free(outer.p);
      free(priors.p);
      ast.enums.push(d);
      out = ast.enums.n - 1;
    }
    free(es.p);
    free(eids.p);
    return good;
  }

  // Whether the tokens begin a class-specifier or a declaration `class-key identifier ;`
  // rather than a use of a class name ([class.pre]/1, [dcl.type.elab]/2). The class-head-name
  // may be qualified ([class.pre]/3).
  bool startsClassDef() const {
    if (!isKw("struct") && !isKw("class") && !isKw("union")) return false;
    // S77: after the class-key's attribute-specifier-seq ([class.pre]/1, [dcl.type.elab]/1; skipAligns in Parser.lean)
    u32 at = skipAligns(pos + 1);
    if (isPunct("::", at) && isIdent(at + 1) && isPunct("::", at + 2)) at++;
    if (isIdent(at) && isPunct("::", at + 1)) {
      while (isIdent(at) && isPunct("::", at + 1)) at += 2;
      if (!isIdent(at)) return false;
      at++;
      if (isIdent(at) && ts[at].text == Str("final")) return isPunct("{", at + 1) || isPunct(":", at + 1);
      return isPunct("{", at) || isPunct(":", at);
    }
    if (at < ts.n && ts[at].kind == TokKind::Ident) {
      at++;
      if (at < ts.n && ts[at].kind == TokKind::Ident && ts[at].text == Str("final"))
        return isPunct("{", at + 1) || isPunct(":", at + 1);
      return isPunct("{", at) || isPunct(";", at) || isPunct(":", at);
    }
    return isPunct("{", at);
  }
  bool isClassFwd() const {
    u32 at = skipAligns(pos + 1);
    return at + 1 < ts.n && ts[at].kind == TokKind::Ident && isPunct(";", at + 1);
  }

  // `class-key identifier ;`: declares the class unless one of that name is declared in the
  // same scope ([dcl.type.elab]/2, [basic.scope.pdecl]/7).
  bool classFwd(Str& name, ClassId& id, u32& alFrom, u32& alN) {
    // S77: `class-key attribute-specifier-seq identifier ;`: its alignment-specifiers appertain to the class ([dcl.type.elab]/2)
    u32 key = pos;
    pos = key + 1;
    if (!alignsAt(alFrom, alN)) return false;
    u32 at = pos;
    pos = key;
    name = ts[at].text;
    bool isUnion = isKw("union");
    if (!notNamespace(name)) return false;
    // [basic.link]/8, /11: an enumeration of its key is the same entity, a type of another kind
    if (lk.enumHasKey(lookup::State::toEnum(lk.keyHere(name))))
      return fail("the name is declared as an enumeration in this scope, a type of another kind");
    int r = classRedeclared(name, isUnion, id);
    if (r < 0) return false;
    if (r > 0) {
      if (!keyedClass(lk.keyHere(name), id)) return false;
    } else {
      // [dcl.type.elab]/2: it declares the class in the scope it inhabits
      id = lk.declareClassKey(lk.keyHere(name));
      if (!notUsing(name, Kind::type(types.classT(id)))) return false;
    }
    pos = at + 2;
    if (r == 0) {
      lk.declareClass(id, name, isUnion);
      declareType(name, types.classT(id));
    }
    return true;
  }
  // The class lookup found as the one a declaration of a class declares, when its key `k` gives
  // that class too: lookup in the scope it inhabits, or in the class its nested-name-specifier
  // designates ([class.pre]/3, [dcl.type.elab]/2), and equality of keys ([basic.link]/8) decide it
  // each, and they must agree (keyedClass in Parser.lean).
  bool keyedClass(const ClassKey& k, ClassId id) {
    if (lk.declareClassKey(k) == id) return true;
    return fail("internal: lookup finds a class other than the one its key gives");
  }

  // base-clause after the class-head-name ([class.derived.general]/1), at its `:`: a
  // base-specifier-list, each base-specifier with its own access (baseClause in Parser.lean).
  bool baseClause(bool isClass, ClassDef& d) {
    for (;;) {
      if (d.nbases == ClassDef::maxBases) return fail("too many base-specifiers");
      if (!baseSpecifier(isClass, d.bases[d.nbases], d.baseAccess[d.nbases], d.baseVirtual[d.nbases])) return false;
      d.nbases++;
      if (!isPunct(",")) return true;
    }
  }
  // One base-specifier: `virtual` before or after the access-specifier, at most once; its
  // class-or-decltype is found by a type-only lookup (/2). The class, the access of the
  // base-specifier, private by default after `class` and public after `struct`
  // ([class.access.base]/2), and whether it specifies a virtual base class ([class.mi]/4).
  bool baseSpecifier(bool isClass, ClassId& base, Access& acc, bool& virt) {
    pos++;
    virt = false;
    if (isKw("virtual")) { virt = true; pos++; }
    bool given = true;
    if (isKw("public")) acc = Access::Public;
    else if (isKw("protected")) acc = Access::Protected;
    else if (isKw("private")) acc = Access::Private;
    else given = false;
    if (given) pos++;
    else acc = isClass ? Access::Private : Access::Public;
    if (!virt && given && isKw("virtual")) { virt = true; pos++; }
    else if (isKw("virtual")) return fail("duplicate 'virtual' in a base-specifier");
    if (isKw("virtual")) return fail("duplicate 'virtual' in a base-specifier");
    TypeId t;
    if (startsNested(pos)) {
      bool td;
      u32 rest;
      int r = qualifiedType(pos, t, td, rest, true);
      if (r < 0) return false;
      if (r == 0) return fail("expected the name of a class");
      pos = rest;
    } else if (isIdent(pos)) {
      if (!typeOnly(ts[pos].text, t)) {
        if (!checkAmbiguous(pos, true)) return false;
        return fail("the name does not name a type");
      }
      if (!checkFound(pos, true)) return false;
      pos++;
    } else if (isPunct("::")) {
      return fail("a name qualified by '::' alone is not in the reference yet");
    } else {
      return fail("expected a base-specifier");
    }
    if (isPunct("...")) return fail("a pack expansion outside a template");   // [temp.variadic]/5
    if (types[t].kind != TyKind::Class) return fail("a base-specifier does not denote a class");   // [class.derived.general]/2
    base = types[t].cls;
    return true;
  }

  // [class.union.anon]/1: an anonymous union has only public non-static data members, no nested
  // types and no functions.
  bool anonUnionOk(const ClassDef& u) {
    if (u.methodsN > 0 || u.nestedN > 0) return fail("an anonymous union with a member function or a nested type");
    if (u.staticsN > 0 || u.unnamedN > 0) return fail("an anonymous union with a member that is not a public non-static data member");
    for (u32 j = 0; j < u.n; j++)
      if (ast.members[u.from + j].access != Access::Public)
        return fail("an anonymous union with a member that is not a public non-static data member");
    return true;
  }
  // anonUnionVar in Parser.lean: the anonymous union variable that the anonymous union `u` defines in
  // the innermost scope, a block or a namespace scope ([class.union.anon]/1), `static` as written: its
  // members' names are bound there, as non-types, after the checks that they conflict with no
  // declaration of the scope ([basic.scope.scope]/4, /6), and recorded as anonymous union members.
  bool anonUnionVar(const ClassDef& u, bool stat, VarDecl& v) {
    if (!anonUnionOk(u)) return false;
    for (u32 j = 0; j < u.n; j++) {
      Str n = ast.members[u.from + j].name;
      if (!notTypedef(n)) return false;
      // [namespace.udecl]/10: a declaration a using-declarator of the scope names potentially conflicts
      // with the member, which corresponds to every declaration of its name ([basic.scope.scope]/4: not a
      // function, and a data member of an anonymous union beside a type) and is a new entity (/6)
      if (lk.classify(Lookup::Innermost, n).viaN > 0) {
        char m[400];
        lookup::usingConflictMessage(m, sizeof m, n);
        return fail(m);
      }
      Found at = inScope(n);
      // [basic.scope.scope]/4, /6: a class or an enumeration of its name corresponds to it
      if (at.kind == Found::Type && !at.typedef_) return anonConflict(n);
      if (at.kind != Found::None) return fail("redeclaration of a name");
    }
    v = VarDecl{Str("", 0), false, types.classT(u.id), NONE, false, false, false};
    v.anon = true;
    v.anonFrom = ast.ids.n;
    v.anonN = u.n;
    v.isStatic = stat;
    for (u32 j = 0; j < u.n; j++) {
      ast.ids.push(lk.next());
      lk.anonMembers.push(EventId{lk.next()});
      declareName(ast.members[u.from + j].name);
    }
    return true;
  }

  // Whether the tokens begin an alias-declaration `using identifier =` ([dcl.pre]/1).
  bool isAliasDecl() const {
    // S77: `using identifier attribute-specifier-seq = ...` too (isAliasDecl in Parser.lean)
    return isKw("using") && isIdent(pos + 1) && (isPunct("=", pos + 2) || (isKw("alignas", pos + 2) && isPunct("=", skipAligns(pos + 2))));
  }

  // One type alias `n` of type `t` (`c` its top-level const) that a typedef declaration or an
  // alias-declaration declares, of the type it denotes (`c` dropped for an array, whose elements have it,
  // and for a reference, [dcl.ref]/1; aliasType in Parser.lean): in the class `cid` as a member with access
  // `acc`, or else in the innermost scope, where a redeclaration must denote the same type, its const
  // included ([basic.scope.scope]/6, [dcl.type.cv]/1), and declares nothing new; in a class not even that
  // ([class.mem.general]/8), and none is named as the class (/25). `fresh` says whether it declared the name
  // (Lean's aliasOne returning some).
  bool aliasOne(ClassId cid, Access acc, Str cls, Str n, bool c, TypeId t, bool& fresh) {
    fresh = false;
    c = topConst(c, t);
    if (!notNamespace(n)) return false;
    if (!notUsing(n, Kind::type(t, true, c))) return false;
    Found at = inScope(n);
    if (at.kind != Found::None) {
      if (at.kind != Found::Type) return fail("redeclaration of a name as a type alias");
      if (at.ty != t || at.cq != c || cid.v != NONE) return fail("the name is redeclared as a type alias");
      return true;
    }
    fresh = true;
    if (cid.v == NONE) {
      declareType(n, t, true, c);
      return true;
    }
    if (cls.n > 0 && n == cls) return fail("a member type or enumerator named as its class");
    declareMember(cid, acc, n, true, t, true, c);
    return true;
  }

  // S93, [dcl.typedef]/1, /2, [dcl.fct]/1 (fnAliasSuffix in Parser.lean): the parameters-and-qualifiers at `(` of a type
  // alias of a function type returning `c t`, the function type in `f`.
  bool fnAliasSuffix(bool c, TypeId t, TypeId& f) {
    if (topConst(c, t)) return fail(kFnConstReturn);
    if (types[t].kind == TyKind::Array) return fail(kFunctionReturnsArray);
    if (types[t].kind == TyKind::Func) return fail(kFunctionReturnsFunction);
    if (!expect("(")) return false;
    Vec<TypeId> ps;
    bool ok = fnParams(kDepthLimit, ps);
    if (ok) {
      if (isKw("const") || isKw("volatile") || isPunct("&") || isPunct("&&"))
        ok = fail("a function type with a cv-qualifier-seq or a ref-qualifier is not in the reference yet");
      else if (isKw("noexcept") || isKw("throw")) ok = fail("a noexcept-specifier is not in the reference yet");
      else if (isPunct("->")) ok = fail("a trailing-return-type is not in the reference yet");
      else if (isPunct("(")) ok = fail(kFunctionReturnsFunction);
      else if (isPunct("[")) ok = fail(kFunctionReturnsArray);
      else f = types.func(t, ps.p, ps.n, cLink);
    }
    free(ps.p);
    return ok;
  }

  // S93: the type-id of a named cast of a function type (`static_cast<int(int)>(g)`), which semantic analysis rejects (the
  // named cast in Parser.lean).
  bool castFnTypeId(bool& c, TypeId& t) {
    if (!isPunct("(") || startsPtrOp(pos + 1) || isPunct("(", pos + 1)) return true;
    TypeId f;
    if (!fnAliasSuffix(c, t, f)) return false;
    c = false;
    t = f;
    return true;
  }
  // S93: the parameters of a function declared through a typedef-name of the function type `t`, unnamed, in ast.params.
  void fnTypeParams(TypeId t, u32& from, u32& n) {
    const Type x = types[t];
    from = ast.params.n;
    n = x.psN;
    for (u32 k = 0; k < x.psN; k++) ast.params.push(Param{Str("", 0), false, types.params[x.ps + k]});
  }

  // The declarators of a typedef declaration over the decl-specifier-seq's type `b` (`c` its const), up
  // to and including `;` ([dcl.typedef]/1), each declaring its type alias (aliasOne); `count` counts those
  // it declares. With `link`, the typedef name for linkage purposes of the unnamed class or enumeration
  // `b` the declaration defines ([dcl.typedef]/4, Lean's linkageName): the first typedef-name it declares
  // to be of type `b`, and the line of its declarator; `*hasLink` false if every declarator gives another
  // type, `const b` among them (`const C` is not of type C, [basic.type.qualifier]/1).
  bool aliasDeclarators(ClassId cid, Access acc, Str cls, bool c, TypeId b, u32* count = nullptr, bool* hasLink = nullptr,
                        Str* link = nullptr, u32* linkLine = nullptr) {
    if (hasLink) *hasLink = false;
    for (;;) {
      u32 l = line();
      Str n;
      bool dc, unknown, fresh;
      TypeId t;
      if (!declarator(c, b, n, dc, t, unknown)) return false;
      if (unknown) return fail("a type alias of an array of unknown bound is not in the reference yet");
      // S93: a type alias of a function type (`typedef int F(int);`)
      if (isPunct("(")) {
        TypeId f;
        if (!fnAliasSuffix(dc, t, f)) return false;
        dc = false;
        t = f;
      }
      if (!aliasOne(cid, acc, cls, n, dc, t, fresh)) return false;
      if (fresh && count) ++*count;
      if (fresh && hasLink && !*hasLink && t == b && !topConst(dc, t)) {
        *hasLink = true;
        *link = n;
        *linkLine = l;
      }
      if (isPunct(",")) { pos++; continue; }
      return expect(";");
    }
  }

  // A typedef declaration or an alias-declaration ([dcl.typedef]/1, /2), up to and including
  // `;`, declaring its type aliases (aliasOne). A class-specifier or enum-specifier at the start of a
  // typedef declaration's decl-specifier-seq is the caller's (typedefDefines); one in an
  // alias-declaration stops: whether its class or enumeration has a typedef name for linkage purposes is
  // unsettled (MODEL.md 14 [I]).
  bool aliasDecl(ClassId cid = ClassId{}, Access acc = Access::Public, Str cls = Str(), u32* count = nullptr) {
    if (isAliasDecl()) {
      // S77: an alias-declaration's attribute-specifier-seq appertains to its typedef-name ([dcl.pre]/1, [dcl.typedef]/2)
      if (isKw("alignas", pos + 2)) {
        pos += 2;
        return alignNotHere("a typedef-name ([dcl.typedef]/1, /2)");
      }
      // [dcl.typedef]/2, /4: an alias-declaration "has the same semantics as if it were introduced by the
      // typedef specifier", but /4 and [basic.link]/4 speak of a class "defined in a typedef declaration"
      Str n = ts[pos + 1].text;
      pos += 3;
      // after `const` too ([dcl.spec.general]/1)
      u32 at = pos;
      if (isKw("const")) pos++;
      bool defines = (startsClassDef() && !isClassFwd()) || startsEnumDef();
      bool named = isIdent(pos + 1) && !(startsEnumDef() && (isKw("class", pos + 1) || isKw("struct", pos + 1)));
      pos = at;
      if (defines) {
        if (named)
          return fail("a class or enumeration defined in an alias-declaration is not in the reference yet");
        return fail("an unnamed class or enumeration defined in an alias-declaration is not in the reference yet: whether it has a typedef name for linkage purposes is unsettled ([dcl.typedef]/2, /4; Clang names it by the alias, GCC does not)");
      }
      // [dcl.typedef]/2: the identifier is not looked up; the defining-type-id follows
      bool c;
      TypeId t;
      if (!declSpecs(c, t)) return false;
      ptrOps(c, t);
      // S92: a pointer or reference to a function type, `using F = int(*)(int);`
      {
        u32 at = pos;
        Str an("", 0);
        int ak = ptrFnInner(kDepthLimit, c, t, an);
        if (ak == 2) return false;
        if (ak == 1 && an.n > 0) { pos = at; return fail("expected ';'"); }
      }
      TypeId before = t;
      if (!arraySuffix(c, t)) return false;
      // S93: a defining-type-id of a function type (`using F = int(int);`); [dcl.name]/1: a parenthesized abstract
      // declarator stops still
      if (isPunct("(")) {
        if (startsPtrOp(pos + 1) || isPunct("(", pos + 1))
          return fail("a function type or a parenthesized abstract declarator in a type-id is not in the reference yet");
        if (types[t].kind == TyKind::Array) return fail("the element type of an array shall not be a function type ([dcl.array]/4)");
        TypeId f;
        if (!fnAliasSuffix(c, t, f)) return false;
        c = false;
        t = f;
      }
      if (!expect(";")) return false;
      bool fresh;
      if (!aliasOne(cid, acc, cls, n, t != before ? false : c, t, fresh)) return false;
      if (fresh && count) ++*count;
      return true;
    }
    if (isKw("using") && isKw("namespace", pos + 1)) return fail("internal: a using-directive taken for an alias-declaration");
    if (isKw("using")) return fail("internal: a using-declaration taken for an alias-declaration");
    pos++;
    bool c;
    TypeId b;
    if (!declSpecs(c, b)) return false;
    // [dcl.typedef]/1: at least one declarator
    if (isPunct(";")) return fail("a typedef declaration without a declarator");
    return aliasDeclarators(cid, acc, cls, c, b, count);
  }

  // Whether the tokens at `at` begin the class-specifier of an unnamed class with a base-clause,
  // `class-key :` ([class.pre]/1), taken only after `typedef` (typedefDefines).
  bool startsUnnamedBase(u32 at) const {
    return (isKw("struct", at) || isKw("class", at) || isKw("union", at)) && isPunct(":", skipAligns(at + 1));
  }

  // The decl-specifiers `typedef` and `const` before a class-specifier or an enum-specifier that defines a
  // class or an enumeration, in either order ([dcl.spec.general]/1, /2, [dcl.type.general]/2;
  // leadingDefines in Parser.lean): `pos` moved past them, `td` and `lc` whether `typedef` and `const` are
  // among them; nothing moves, and both are false, if the tokens do not begin such a decl-specifier-seq
  // (the class-specifier of an unnamed class with a base-clause only after `typedef`).
  void leading(bool& td, bool& lc) {
    td = lc = false;
    bool t = false, c = false;
    u32 k = 0;
    for (; k < 2; k++) {
      if (isKw("typedef", pos + k) && !t) t = true;
      else if (isKw("const", pos + k) && !c) c = true;
      else break;
    }
    if (k == 0) return;
    u32 save = pos;
    pos += k;
    if ((startsClassDef() && !isClassFwd()) || (t && startsUnnamedBase(pos)) || startsEnumDef()) {
      td = t;
      lc = c;
      return;
    }
    pos = save;
  }
  // The `const` right after a class-specifier or an enum-specifier ([dcl.spec.general]/1), with `lc`, a
  // `const` before it: `c` the decl-specifier-seq's const; a second `const` is ill-formed
  // ([dcl.type.general]/2) (trailingConst in Parser.lean).
  bool trailingConst(bool lc, bool& c) {
    c = lc;
    if (!isKw("const")) return true;
    if (lc) return fail("duplicate 'const'");
    c = true;
    pos++;
    return true;
  }

  // The rest of a typedef declaration whose decl-specifier-seq defines the class or enumeration `b`, after
  // the class-specifier or enum-specifier and the `const` before or after it (`c`): its declarators' type aliases,
  // in the class `cid` as members, and for an unnamed class or enumeration (`unnamed`) its typedef name for
  // linkage purposes ([dcl.typedef]/4). `td` says whether `typedef` came before the specifier; otherwise it
  // comes here (`struct { } typedef T;`, [dcl.spec.general]/1), and none other (/2).
  bool typedefDefinition(ClassId cid, Access acc, Str cls, bool td, bool c, TypeId b, bool unnamed, bool& hasLink, Str& link,
                         u32& linkLine, u32* count = nullptr) {
    hasLink = false;
    if (isKw("typedef")) {
      if (td) return fail("duplicate 'typedef' ([dcl.spec.general]/2)");
      pos++;
      // `struct { } typedef const T;` ([dcl.spec.general]/1)
      if (!trailingConst(c, c)) return false;
    }
    if (isKw("typedef")) return fail("duplicate 'typedef' ([dcl.spec.general]/2)");
    // [dcl.typedef]/1: at least one declarator
    if (isPunct(";")) return fail("a typedef declaration without a declarator");
    bool h;
    Str n;
    u32 l = 0;
    if (!aliasDeclarators(cid, acc, cls, c, b, count, &h, &n, &l)) return false;
    if (unnamed && h) {
      hasLink = true;
      link = n;
      linkLine = l;
    }
    return true;
  }

  // What follows the parameters of a member function declarator: the cv-qualifier-seq (only
  // `const` in the subset) and the ref-qualifier, `rq` 0 for `&`, 1 for `&&` and -1 for none
  // ([dcl.fct]/1). In a `member` declaration of the member-specification, a virt-specifier-seq and
  // a pure-specifier may follow (virtSpecifiers, pureSpecifier); elsewhere neither may
  // ([class.mem.general]/1, /19).
  bool cvQualifiers(bool& c, int& rq, bool member = false) {
    c = isKw("const");
    if (c) pos++;
    rq = isPunct("&") ? 0 : isPunct("&&") ? 1 : -1;
    if (rq >= 0) pos++;
    // [dcl.fct]/1: the cv-qualifier-seq comes before the ref-qualifier
    if (rq >= 0 && (isKw("const") || isKw("volatile"))) return fail("a cv-qualifier after the ref-qualifier");
    // [except.spec]/1; only the implementation's headers have one (implNoexcept)
    if (isKw("noexcept") && (ts[pos].origin != pp::Origin::Impl || isPunct("(", pos + 1)))
      return fail("a noexcept-specifier is not in the reference yet");
    static const char* const kws[] = {"volatile", "throw", "const"};
    for (const char* k : kws)
      if (isKw(k)) return fail("this specifier after a function declarator is not in the reference yet");
    if (isPunct("&") || isPunct("&&")) return fail("a second ref-qualifier");
    if (isPunct("->")) return fail("a trailing return type is not in the reference yet");
    if (isPunct("=") && !member && !isKw("delete", pos + 1) && !isKw("default", pos + 1))
      return fail("a pure-specifier outside a member declaration");   // [class.mem.general]/1
    // [class.mem.general]/19: a virt-specifier-seq only in the first declaration of a virtual member
    // function, which is in its class's member-specification
    if (!member && pos < ts.n && ts[pos].kind == TokKind::Ident && (ts[pos].text == Str("override") || ts[pos].text == Str("final")))
      return fail("a virt-specifier outside the first declaration of a virtual member function");
    return true;
  }

  // The noexcept-specifier `noexcept`, without a constant-expression, of a member function declared in
  // a header of the implementation ([except.spec]/1, /2: a non-throwing exception specification), which
  // its token's origin says (component 12): programs have no noexcept-specifier in the subset yet.
  bool implNoexcept() {
    if (isKw("noexcept") && ts[pos].origin == pp::Origin::Impl && !isPunct("(", pos + 1)) {
      pos++;
      return true;
    }
    return false;
  }

  // The virt-specifier-seq after a member function declarator ([class.mem.general]/1): `override`
  // and `final`, each at most once (/19).
  bool virtSpecifiers(bool& o, bool& f) {
    o = f = false;
    for (u32 i = 0; i < 2 && pos < ts.n && ts[pos].kind == TokKind::Ident; i++) {
      if (ts[pos].text == Str("override")) {
        if (o) return fail("duplicate 'override'");
        o = true;
      } else if (ts[pos].text == Str("final")) {
        if (f) return fail("duplicate 'final'");
        f = true;
      } else break;
      pos++;
    }
    return true;
  }

  // A pure-specifier `= 0` after a member function declarator ([class.mem.general]/1), the token `0`
  // as spelled; `= delete` and `= default` are function-bodies ([dcl.fct.def.general]/1), and
  // anything else after `=` is neither.
  bool pureSpecifier(bool& pure) {
    pure = false;
    if (!isPunct("=")) return true;
    if (pos + 1 < ts.n && ts[pos + 1].kind == TokKind::Int) {
      if (!ts[pos + 1].intLit.zero) return fail("a function is initialized by something other than a pure-specifier");
      pure = true;
      pos += 2;
      return true;
    }
    if (isKw("delete", pos + 1) || isKw("default", pos + 1)) return true;
    return fail("a function is initialized by something other than a pure-specifier");
  }

  // The tokens of a compound-statement from its `{` to the matching `}`: skips them and
  // returns the position after the `{`. A member function body is kept as tokens until the
  // class is complete ([class.mem.general]/11).
  bool skipBody(u32& start) {
    start = pos + 1;
    u32 d = 0;
    for (;;) {
      if (pos >= ts.n) return fail("expected '}'");
      if (isPunct("{")) d++;
      else if (isPunct("}") && --d == 0) { pos++; return true; }
      pos++;
    }
  }

  // Skips a balanced group from the opening `o` to its matching `c`.
  bool skipGroup(const char* o, const char* c) {
    u32 d = 0;
    for (;;) {
      if (pos >= ts.n) return fail("unbalanced brackets");
      if (isPunct(o)) d++;
      else if (isPunct(c) && --d == 0) { pos++; return true; }
      pos++;
    }
  }
  // Skips a constructor's ctor-initializer and compound-statement ([class.base.init]/1), from
  // the `:` or `{` to the `}` that ends the body.
  bool skipCtorBody() {
    while (isPunct(":") || isPunct(",")) {
      pos++;
      if (pos >= ts.n || ts[pos].kind != TokKind::Ident) return fail("expected a function body");
      pos++;
      // a qualified mem-initializer-id, a class-or-decltype ([class.base.init]/1)
      while (isPunct("::") && isIdent(pos + 1)) pos += 2;
      if (isPunct("(")) { if (!skipGroup("(", ")")) return false; }
      else if (isPunct("{")) { if (!skipGroup("{", "}")) return false; }
      else return fail("expected '(' or '{' after a mem-initializer-id");
    }
    if (!isPunct("{")) return fail("expected a function body");
    u32 unused;
    return skipBody(unused);
  }
  // A constructor's ctor-initializer and compound-statement, from the `:` or `{`, in its function
  // parameter scope entered again ([basic.scope.param]/1).
  bool ctorBody(MethodDef& m) {
    lookup::Mark mark = lk.mark();
    // the ctor-initializer is in the function parameter scope ([basic.scope.param]/1)
    lk.reenter(lookup::Scope{lookup::ScopeId{m.paramScope}, Region::Param, ClassId{}, false, lookup::NsId{}});
    Vec<MemInit> mis;
    bool good = true;
    while (good && (isPunct(":") || isPunct(","))) {
      pos++;
      MemInit mi{ts[pos].text, NONE, false, line()};
      // [class.base.init]/2: the mem-initializer-id is looked up in the scope of the class, then
      // in the enclosing scope, not among the parameters; a qualified one is a class-or-decltype
      // (/1), whose access is checked
      lookup::Scope params = lk.scopes[lk.scopes.n - 1];
      lk.scopes.n--;
      if (isPunct("::", pos + 1)) {
        TypeId t;
        bool td;
        u32 rest;
        int r = qualifiedType(pos, t, td, rest, true);
        lk.scopes.push(params);
        if (r < 0) { good = false; break; }
        if (r == 0) { good = fail("the qualified mem-initializer-id does not name a type"); break; }
        mi.ty = t;
        mi.name = ts[rest - 1].text;
        pos = rest - 1;
      } else {
        // looked up from before the parameters
        Found f = lk.classify(Lookup::Unqual, mi.name);
        if (f.kind == Found::Type) mi.ty = f.ty;
        mi.ref = refOf(f, mi.name);
        bool ok = checkFound(pos) && checkAmbiguous(pos);
        lk.scopes.push(params);
        if (!ok) { good = false; break; }
      }
      pos++;
      if (isPunct("(")) {
        pos++;
        u32 from, n;
        good = argList(from, n);
        mi.init = clauses(from, n);
        mi.paren = true;
      } else {
        good = initClause(mi.init, 1000000);
      }
      mis.push(mi);
    }
    m.memInitsFrom = ast.memInits.n;
    m.memInitsN = mis.n;
    for (u32 i = 0; i < mis.n; i++) ast.memInits.push(mis[i]);
    free(mis.p);
    // the compound-statement's block scope, in the function parameter scope ([basic.scope.block]/2)
    if (good) good = expect("{");
    if (good) lk.enterGuarded();
    if (good) good = block(m.bodyFrom, m.bodyN, false);
    lk.after(mark);
    return good;
  }

  // Skips the tokens of an initializer-clause after `=`, up to the `,` or `;` that ends the
  // member-declarator, outside parentheses, brackets and braces.
  bool skipClause() {
    u32 d = 0;
    for (;;) {
      if (pos >= ts.n) return fail("expected ';'");
      if (isPunct("(") || isPunct("[") || isPunct("{")) d++;
      else if (isPunct(")") || isPunct("]") || isPunct("}")) {
        if (d == 0) return true;
        d--;
      } else if ((isPunct(",") || isPunct(";")) && d == 0) return true;
      pos++;
    }
  }

  // A member named `n` that is not a type: [class.mem.general]/8, a member is not declared twice, and
  // a typedef-name of its name conflicts with it ([basic.scope.scope]/4, /6). A member class or
  // enumeration of its name does not correspond to a data member or a member function, which hides it
  // ([basic.scope.scope]/4, [basic.lookup.general]/4), but does to a member of an anonymous union
  // (`anon`). Mirrors freshMember in Parser.lean.
  bool freshMember(Str n, bool anon = false) {
    if (!notUsing(n, Kind::nonType())) return false;
    Found at = inScope(n);
    if (at.kind != Found::Type) return true;
    if (at.typedef_) return fail("redeclaration of a member");
    return anon ? anonConflict(n) : true;
  }

  // member-declarator-list after the decl-specifier-seq, up to and including `;`
  // ([class.mem.general]). Each member's name is declared in the class scope of `cid`.
  bool memberDeclarators(ClassId cid, bool c, TypeId b, Access acc, bool st, bool inl, Vec<MemberDecl>& out,
                         Vec<MethodDef>& meths, Vec<u32>& bodies, Vec<u32>& inits, u32 npos, bool virt = false,
                         bool cx = false, u32 leadF = 0, u32 leadN = 0) {
    for (bool first = true;; first = false) {
      u32 ln = line();
      Str name;
      bool dc, unknown;
      TypeId t;
      {
        // an unnamed bit-field: no identifier before the `:` ([class.bit]/2); not a member, and
        // it cannot be initialized
        u32 save = pos;
        bool uc = c;
        TypeId ut = b;
        ptrOps(uc, ut);
        if (isPunct(":")) {
          if (virt) return fail("'virtual' in the declaration of a data member");   // [dcl.fct.spec]/1
          if (st) return fail("a bit-field shall not be a static member");   // [class.bit]/1
          if (cx) return fail(kConstexprMember);
          if (leadN) return alignNotHere("a bit-field ([class.bit]/1)");
          pos++;
          MemberDecl m{Str("", 0), uc, ut, acc, ln, NONE, false};
          if (!conditional(m.width)) return false;
          if (isPunct("=") || isPunct("{")) return fail("an unnamed bit-field cannot be initialized");
          inits.push(NONE);
          inits.push(NONE);
          out.push(m);
          if (isPunct(",")) { pos++; continue; }
          if (!expect(";")) return false;
          break;
        }
        pos = save;
      }
      // S77: with the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1), after those at the start
      u32 alF0, alN0, alF, alN;
      if (!declaratorA(c, b, name, dc, t, unknown, alF0, alN0, true)) return false;
      joinAligns(leadF, leadN, alF0, alN0, alF, alN);
      if (!freshMember(name)) return false;
      if (isPunct("(")) {
        // [class.mem.general]/1: no initializer in parentheses, so the `(` begins parameters-and-qualifiers or nothing
        if (!couldBeParams(pos + 1)) return fail(kMemberParenInit);
        if (alN) return alignNotHere("a function");
        // a member function, [class.mfct]; a constexpr one ([dcl.constexpr]/2, S51)
        if (unknown) return fail("a function cannot return an array");   // [dcl.fct]/11
        if (virt && name == Str("operator=")) return fail("a virtual assignment operator is not in the reference yet");
        pos++;
        MethodDef m{};
        m.name = name;
        m.ret = t;
        m.retConst = topConst(dc, t);
        m.access = acc;
        m.line = ln;
        m.isStatic = st;
        m.virt = virt;
        m.isConstexpr = cx;
        m.place = out.n;
        m.nplace = npos;
        if (!params(m.paramsFrom, m.paramsN, false, &m.paramScope) || !cvQualifiers(m.c, m.rq, true)) return false;
        m.noexcept_ = implNoexcept();
        takeJumps();   // S93
        // member-declarator: declarator virt-specifier-seq? pure-specifier? ([class.mem.general]/1);
        // whether the function is virtual, which they need (/17, /19), is decided with the class
        if (!virtSpecifiers(m.override_, m.final_) || !pureSpecifier(m.pure)) return false;
        // [except.pre]/1
        if (isKw("try")) return fail("a function-try-block is not in the reference yet");
        // [class.abstract]/2 (note): no declaration has both a pure-specifier and a definition
        if (m.pure && isPunct("{")) return fail("a function declaration with both a pure-specifier and a definition");
        // function-body `= delete ;` or `= default ;` ([dcl.fct.def.general]/1)
        if (isPunct("=") && (isKw("delete", pos + 1) || isKw("default", pos + 1))) {
          m.deleted = isKw("delete", pos + 1);
          m.defaulted = !m.deleted;
          pos += 2;
          // S86: `= delete ( unevaluated-string )` too (before, "expected ';'", a false ill-formed report)
          if (m.deleted && !deleteReason()) return false;
          if (m.deleted) { m.delHas = delHas; m.delFrom = delFrom; m.delN = delN; }
        }
        m.id = lk.next();
        // a member function's event, for [namespace.udecl]/8 (State.memberFns)
        lk.memberFns.push(EventId{lk.next()});
        declareMember(cid, acc, name, false, 0);
        if (isPunct("{")) {
          // function-definition: a member-declaration of its own ([class.mem.general]/1)
          if (!first) return fail("a function definition cannot follow other declarators");
          u32 start;
          if (!skipBody(start)) return false;
          m.hasBody = true;
          meths.push(m);
          bodies.push(start);
          break;
        }
        meths.push(m);
        bodies.push(NONE);
      } else if (types[t].kind == TyKind::Func) {
        // S93, [dcl.fct]/11's example, [dcl.fct]/19: a member function declared through a typedef-name of function type
        // (`F m;`), not defined there (Parser.lean)
        if (alN) return alignNotHere("a function");
        if (name == Str("operator=")) return fail("an assignment operator declared through a typedef-name of function type is not in the reference yet");
        if (isPunct("{")) return fail(kFnTypedefDefinition);
        if (!isPunct(";") && !isPunct(","))
          return fail("a member function declared through a typedef-name of function type with a virt-specifier, a pure-specifier or an initializer is not in the reference yet");
        MethodDef m{};
        m.name = name;
        m.ret = types[t].inner;
        m.access = acc;
        m.line = ln;
        m.isStatic = st;
        m.virt = virt;
        m.isConstexpr = cx;
        m.place = out.n;
        m.nplace = npos;
        fnTypeParams(t, m.paramsFrom, m.paramsN);
        m.id = lk.next();
        lk.memberFns.push(EventId{lk.next()});
        declareMember(cid, acc, name, false, 0);
        meths.push(m);
        bodies.push(NONE);
      } else {
        if (name == Str("operator=")) return fail("an operator function is a function");   // [over.oper.general]/1
        if (virt) return fail("'virtual' in the declaration of a data member");   // [dcl.fct.spec]/1
        if (unknown) return fail("the member has an incomplete array type");   // [class.mem.general]/20
        if (isPunct(":") && st) return fail("a bit-field shall not be a static member");   // [class.bit]/1
        // [dcl.inline]/5: `inline` on a variable that is not a static data member here
        if (inl && !st) return fail("an inline non-static data member");
        // [dcl.constexpr]/1: a non-static data member is not a variable ([basic.pre]/7)
        if (cx && !st) return fail(kConstexprMember);
        if (st) {
          // a static data member: its initializer is not a complete-class context
          // ([class.mem.general]/10), so it is parsed here, after the name ([basic.scope.pdecl]/1)
          u32 mid = lk.next();
          declareMember(cid, acc, name, false, 0);
          // [dcl.constexpr]/1: one declared `constexpr` is implicitly inline; /6: the object is const
          bool mc = dc;
          TypeId mt = t;
          if (cx && types[t].kind == TyKind::Array) {
            mc = false;
            mt = constOver(t);
          } else if (cx && types[t].kind != TyKind::Ref) {
            mc = true;
          }
          MemberDecl m{name, mc, mt, acc, ln, NONE, isPunct("{")};
          m.id = mid;
          m.alignsFrom = alF;
          m.alignsN = alN;
          m.isStatic = true;
          m.isInline = inl || cx;
          m.isConstexpr = cx;
          if (isPunct("=")) {
            pos++;
            if (!initClause(m.init, 1000000)) return false;
          } else if (isPunct("{")) {
            if (!initClause(m.init, 1000000)) return false;
          }
          inits.push(NONE);
          inits.push(NONE);
          out.push(m);
          if (isPunct(",")) { pos++; continue; }
          if (!expect(";")) return false;
          break;
        }
        // a bit-field: its width is the longest constant-expression after `:`
        // ([class.mem.general]/14), and a default member initializer may follow
        u32 width = NONE;
        if (isPunct(":")) {
          if (alN) return alignNotHere("a bit-field ([class.bit]/1)");
          pos++;
          if (!conditional(width)) return false;
        }
        // a default member initializer, kept as tokens: it is a complete-class context
        // ([class.mem.general]/10)
        bool direct = isPunct("{");
        u32 start = NONE;
        if (isPunct("=")) {
          pos++;
          start = pos;
          if (!skipClause()) return false;
        } else if (direct) {
          u32 after;
          start = pos;
          if (!skipBody(after)) return false;
        }
        inits.push(start);
        inits.push(pos);
        MemberDecl md{name, dc, t, acc, ln, NONE, direct};
        md.width = width;
        md.id = lk.next();
        md.alignsFrom = alF;
        md.alignsN = alN;
        out.push(md);
        declareMember(cid, acc, name, false, 0);
      }
      if (isPunct(",")) { pos++; continue; }
      if (!expect(";")) return false;
      break;
    }
    return true;
  }

  // specialBody in Parser.lean (S86): a function-body `= default ;` or a deleted-function-body after a declarator
  // ([dcl.fct.def.general]/1): 1 and which it is, 0 if there is none, -1 on an error.
  int specialBody(bool& dft, bool& del) {
    dft = del = false;
    if (!isPunct("=")) return 0;
    if (isKw("default", pos + 1)) {
      pos += 2;
      dft = true;
      return expect(";") ? 1 : -1;
    }
    if (isKw("delete", pos + 1)) {
      pos += 2;
      del = true;
      return deleteReason() && expect(";") ? 1 : -1;
    }
    return 0;
  }

  // freeSpecialBody in Parser.lean (S86): the deleted definition of a function that is not a member; `= default` on one is
  // ill-formed ([dcl.fct.def.default]/1).
  int freeSpecialBody() {
    u32 at = pos;
    bool dft, del;
    int r = specialBody(dft, del);
    if (r == 1 && dft) {
      pos = at;
      fail("a function that is not a member is explicitly defaulted: only special member functions, comparison operator functions and postfix increment and decrement operator functions are ([dcl.fct.def.default]/1)");
      return -1;
    }
    return r;
  }

  // deleteReason in Parser.lean (S86): the optional `( unevaluated-string )` of a deleted-function-body after `= delete`
  // ([dcl.fct.def.general]/1), without an encoding-prefix ([lex.string.uneval]/1) and without numeric or conditional escape
  // sequences (/2); the caller expects the `;`.
  // S89 (deleteText in Parser.lean): the text of the last one's unevaluated-string, in ast.text, for the diagnostics of
  // [dcl.fct.def.delete]/2's recommended practice; `delHas` false without one.
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
  bool deleteReason() {
    delHas = false;
    if (!isPunct("(")) return true;
    pos++;
    if (!(pos < ts.n && ts[pos].kind == TokKind::String && isPunct(")", pos + 1)))
      return fail("the parenthesized operand of a deleted-function-body is an unevaluated-string ([dcl.fct.def.general]/1)");
    const lex::StrLit& s = ts[pos].strLit;
    if (s.kind != lex::CharKind::Ordinary)
      return fail("the unevaluated-string of a deleted-function-body has an encoding-prefix ([lex.string.uneval]/1)");
    if (s.escapes)
      return fail("an unevaluated-string contains a numeric-escape-sequence or a conditional-escape-sequence ([lex.string.uneval]/2)");
    delHas = true;
    delFrom = ast.text.n;
    for (u32 i = 0; i + 1 < s.units.n; i++) ast.text.push(static_cast<char>(s.units[i]));
    delN = ast.text.n - delFrom;
    pos += 2;
    return true;
  }

  // member-specification after `{`, up to and including `}` ([class.mem.general]): data
  // member and member function declarations, access-specifiers ([class.access.spec]) and
  // empty-declarations. Each member's name is declared in the class scope. `bodies` gets,
  // for each member function, the position after the `{` of its body, or NONE; `inits`, for
  // each data member, the position of its default member initializer and the end of it, or
  // NONE.
  // staticAssertDecl in Parser.lean: a static_assert-declaration after its keyword ([dcl.pre]/1): `(
  // constant-expression )` or `( constant-expression , static_assert-message )`, then `;`. A message that is a
  // string-literal before the `)` is an unevaluated-string ([dcl.pre]/12): without an encoding-prefix
  // ([lex.string.uneval]/1) and without numeric or conditional escape sequences (/2); any other is an expression,
  // not in the reference yet.
  bool staticAssertDecl(u32 ln, StaticAssertD& a) {
    a = StaticAssertD{};
    a.line = ln;
    if (!expect("(") || !conditional(a.cond)) return false;
    if (isPunct(")")) {
      pos++;
      return expect(";");
    }
    if (!expect(",")) return false;
    if (!(pos < ts.n && ts[pos].kind == TokKind::String && isPunct(")", pos + 1)))
      return fail("a static_assert-message that is an expression is not in the reference yet");
    const lex::StrLit& s = ts[pos].strLit;
    if (s.kind != lex::CharKind::Ordinary) return fail(kStaticAssertPrefix);
    if (s.escapes)
      return fail("an unevaluated-string contains a numeric-escape-sequence or a conditional-escape-sequence ([lex.string.uneval]/2)");
    a.hasMsg = true;
    a.msgFrom = ast.text.n;
    for (u32 i = 0; i + 1 < s.units.n; i++) ast.text.push(static_cast<char>(s.units[i]));
    a.msgN = ast.text.n - a.msgFrom;
    pos += 2;
    return expect(";");
  }

  bool memberSpec(Str cls, ClassId cid, Access acc, Vec<MemberDecl>& out, Vec<MethodDef>& meths, Vec<u32>& bodies,
                  Vec<u32>& inits, Vec<NestedDef>& nested, Vec<u32>& kids, Vec<MemberUsing>& usings,
                  Vec<InheritCtors>& inh, Vec<AssignUsing>& asg, u32& aliases, Vec<StaticAssertD>& asserts,
                  Vec<ClassFwdD>& fwds) {
    for (;;) {
      if (isPunct("}")) { pos++; return true; }
      if (pos >= ts.n) return fail("expected '}'");
      if (isPunct(";")) { pos++; continue; }
      if ((isKw("public") || isKw("private") || isKw("protected")) && isPunct(":", pos + 1)) {
        acc = isKw("public") ? Access::Public : isKw("private") ? Access::Private : Access::Protected;
        pos += 2;
        continue;
      }
      // S77: the attribute-specifier-seq of alignment-specifiers at the start of a member-declaration appertains to each entity
      // its member-declarators declare ([class.mem.general]/18)
      u32 leadF, leadN;
      if (!alignsAt(leadF, leadN)) return false;
      if (leadN && (isPunct(";") || isPunct("}") || isKw("static_assert") || isKw("using") || isKw("namespace") || isKw("public") ||
                    isKw("private") || isKw("protected")))
        return fail(kLeadOther);
      // [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name, a class-specifier or another
      // keyword, and before a class-specifier or an enum-specifier (memberDefSpecs)
      specsFirst(true);
      bool mst, minl, mcx;
      if (!memberDefSpecs(mst, minl, mcx)) return false;
      // [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration
      bool td, lc;
      typedefFirst();
      leading(td, lc);
      if (!td && (isKw("typedef") || isAliasDecl())) {
        if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1, /2)");
        // a member typedef or alias-declaration ([class.mem.general]/5)
        if (!aliasDecl(cid, acc, cls, &aliases)) return false;
        continue;
      }
      // [class.mem.general]/1: a member-declaration is not a namespace-definition, which inhabits a
      // namespace scope ([namespace.def.general]/1), nor a namespace-alias-definition
      if (isKw("namespace") || (isKw("inline") && isKw("namespace", pos + 1)))
        return fail("a namespace-definition or namespace alias in a class, whose scope is not a namespace scope ([namespace.def.general]/1, [class.mem.general]/1)");
      // [namespace.udir]/2: a using-directive shall not appear in class scope
      if (isKw("using") && isKw("namespace", pos + 1)) return fail("a using-directive in a class scope ([namespace.udir]/2)");
      if (isKw("using") && isKw("enum", pos + 1)) {
        // a using-enum-declaration as a member-declaration ([class.mem.general]/1, [enum.udecl])
        pos += 2;
        if (!memberUsingEnumDeclaration(cid, acc, out.n, nested.n, usings)) return false;
        continue;
      }
      if (isKw("using") && isKw("typename", pos + 1)) return fail("a using-declarator with 'typename' is not in the reference yet");
      if (isKw("using")) {
        // a using-declaration as a member-declaration ([namespace.udecl]/3)
        pos++;
        if (!memberUsingDeclaration(cid, acc, out.n, nested.n, usings, inh, asg)) return false;
        continue;
      }
      // a static_assert-declaration as a member-declaration ([class.mem.general]/1), at its place
      if (isKw("static_assert")) {
        u32 ln = line();
        pos++;
        StaticAssertD a;
        if (!staticAssertDecl(ln, a)) return false;
        a.place = out.n;
        a.nplace = nested.n;
        asserts.push(a);
        continue;
      }
      if (laterDeclaration()) return false;
      if (startsClassDef() && isClassFwd()) {
        if (leadN) return fail(kLeadNoMemberDeclarator);
        // S77, S79: with an attribute-specifier-seq after the class-key ([dcl.type.elab]/2), whose alignment-specifiers appertain to
        // the member class (/3) and which [dcl.align]/6 compares with its definition's (ClassDef.fwds; S77 stopped)
        u32 key = pos, fln = line();
        u32 alF, alN;
        pos = key + 1;
        if (!alignsAt(alF, alN)) return false;
        u32 at = pos;
        pos = key;
        // a nested class declared, to be defined later in the class or outside it ([class.nest]/2)
        Str n = ts[at].text;
        if (cls.n > 0 && n == cls) return fail("a member type or enumerator named as its class");   // /25
        // [basic.link]/8, /11: a member enumeration of its name is the same entity
        if (lk.enumHasKey(lookup::EnumKey::mkMember(cid, n)))
          return fail("the name is declared as an enumeration in this scope, a type of another kind");
        ClassId old;
        int r = classRedeclared(n, isKw("union"), old);
        if (r < 0) return false;
        // [class.mem.general]/8: a member is not declared twice in the member-specification, a nested class being declared and
        // then defined only (S79; before, `struct U { }; struct U;` and `struct U; struct U;` in a class were accepted)
        if (r > 0) return fail("a member class declared twice in the member-specification ([class.mem.general]/8: a nested class can be declared and then later defined, not declared again)");
        if (r == 0) {
          ClassId id = lk.declareClassKey(ClassKey::mkMember(cid, n));
          if (!notUsing(n, Kind::type(types.classT(id)))) return false;
          lk.declareClass(id, n, isKw("union"), cid);
          declareMember(cid, acc, n, true, types.classT(id));
          old = id;
        }
        if (alN) fwds.push(ClassFwdD{out.n, nested.n, old.v, fln, alF, alN});
        pos = at + 2;
        continue;
      }
      if (startsClassDef() || startsEnumDef() || (td && startsUnnamedBase(pos))) {
        // a nested class or a member enumeration defined in the class, optionally declaring
        // members of it ([class.nest], [class.mem.general]/5)
        NestedDef nd{out.n, startsClassDef() || startsUnnamedBase(pos), 0, acc};
        TypeId ty;
        if (nd.isClass) {
          u32 pend;
          if (!classSpec(nd.index, cid, acc, pend)) return false;
          const ClassDef& d = ast.classes[nd.index];
          if (cls.n > 0 && d.name == cls) return fail("a member type or enumerator named as its class");
          kids.push(pend);
          ty = types.classT(d.id);
        } else {
          if (!enumSpec(nd.index, cid, acc, cls)) return false;
          ty = types.enumT(ast.enums[nd.index].id);
        }
        nested.push(nd);
        bool c;
        if (!trailingConst(lc, c)) return false;
        if (!memberDefChecks(mst, minl, mcx, nd.isClass && ast.classes[nd.index].isUnion && ast.classes[nd.index].name.n == 0, td))
          return false;
        if (td || isKw("typedef")) {
          if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1)");
          // the member type aliases of a typedef declaration that defines the class or enumeration
          // ([dcl.typedef]/4)
          bool h;
          Str n;
          u32 l;
          bool unnamed = nd.isClass ? ast.classes[nd.index].name.n == 0 : ast.enums[nd.index].name.n == 0;
          if (!typedefDefinition(cid, acc, cls, td, c, ty, unnamed, h, n, l, &aliases)) return false;
          if (nd.isClass) {
            ast.classes[nd.index].hasLink = h;
            ast.classes[nd.index].linkName = n;
            ast.classes[nd.index].linkLine = l;
          } else {
            ast.enums[nd.index].hasLink = h;
            ast.enums[nd.index].linkName = n;
          }
          continue;
        }
        // [dcl.type.cv]/1: `const` needs a declarator
        if (c && isPunct(";")) return fail(kCvNoDeclarator);
        // S77: an anonymous union member too: no member-declarator-list ([class.mem.general]/18)
        if (isPunct(";") && leadN) return fail(kLeadNoMemberDeclarator);
        // [class.mem.general]/4: a member-declaration declares a member name
        if (isPunct(";") && nd.isClass && ast.classes[nd.index].name.n == 0) {
          const ClassDef& u = ast.classes[nd.index];
          if (!u.isUnion) return fail("a member declaration of an unnamed class that declares nothing");
          // an anonymous union member: its members are named in the class scope, with the access
          // of its member-declaration ([class.union.anon]/1)
          if (!anonUnionOk(u)) return false;
          for (u32 j = 0; j < u.n; j++) {
            Str n = ast.members[u.from + j].name;
            if (cls.n > 0 && n == cls) return fail("a member type or enumerator named as its class");   // [class.mem.general]/25
            if (!freshMember(n, true)) return false;
          }
          MemberDecl m{Str("", 0), false, types.classT(u.id), acc, line(), NONE, false};
          m.anon = true;
          m.anonFrom = ast.ids.n;
          m.anonN = u.n;
          for (u32 j = 0; j < u.n; j++) {
            ast.ids.push(lk.next());
            lk.anonMembers.push(EventId{lk.next()});
            declareMember(cid, acc, ast.members[ast.classes[nd.index].from + j].name, false, 0);
          }
          inits.push(NONE);
          inits.push(NONE);
          out.push(m);
          pos++;
          continue;
        }
        if (isPunct(";") && !nd.isClass && ast.enums[nd.index].name.n == 0 &&
            (ast.enums[nd.index].isScoped || ast.enums[nd.index].n == 0))
          return fail("a member declaration that declares nothing");
        if (isPunct(";")) { pos++; continue; }
        if (!memberDeclarators(cid, c, ty, acc, mst, minl, out, meths, bodies, inits, nested.n, false, mcx, leadF, leadN)) return false;
        continue;
      }
      // [dcl.constexpr]/2: `consteval` stops (an immediate function), beside `constexpr` it is ill-formed (S51)
      if (!immediateCheck()) return false;
      // [class.ctor.general]/1, [class.dtor]/1: `constexpr` among the decl-specifiers of a constructor or a destructor
      // (S51; before, a stop), at most once ([dcl.spec.general]/2): moved before `pos` (ctorConstexpr in Parser.lean)
      bool scx = false;
      if (!ctorConstexpr(cls, scx)) return false;
      // the function-specifier `virtual`, at most once, only in a function declaration
      // ([dcl.fct.spec]/1), and that of a non-static member function (/2)
      bool virt = isKw("virtual");
      if (virt) {
        pos++;
        if (isKw("virtual")) return fail("duplicate 'virtual'");
        bool td, lc;
        u32 at = pos;
        leading(td, lc);
        bool defines = pos != at;
        pos = at;
        if (isKw("typedef") || isAliasDecl() || isKw("using") || startsClassDef() || startsEnumDef() || defines)
          return fail("'virtual' outside the declaration of a function");
      }
      bool explicit_ = isKw("explicit");
      u32 at = explicit_ ? pos + 1 : pos;
      // a conversion function ([class.conv.fct]/1)
      if (isKw("operator", at)) {
        pos = at;
        return fail("a conversion function is not in the reference yet");
      }
      bool ctor = cls.n > 0 && at < ts.n && ts[at].kind == TokKind::Ident && ts[at].text == cls && isPunct("(", at + 1);
      if (ctor && virt) return fail("a constructor cannot be virtual");   // [class.ctor.general]/1
      if (leadN && (ctor || isPunct("~"))) return alignNotHere("a function");
      if (ctor) {
        // a constructor: its declarator-id is the injected-class-name ([class.ctor.general]/1)
        MethodDef m{};
        m.name = cls;
        m.line = ts[at].line;
        m.ret = types.basic(Basic::Void);
        m.access = acc;
        m.ctor = true;
        m.explicit_ = explicit_;
        m.isConstexpr = scx;
        m.place = out.n;
        m.nplace = nested.n;
        pos = at + 2;
        if (!params(m.paramsFrom, m.paramsN, false, &m.paramScope)) return false;
        m.noexcept_ = implNoexcept();
        u32 start = NONE;
        if (isPunct("=") && (isKw("default", pos + 1) || isKw("delete", pos + 1))) {
          m.defaulted = isKw("default", pos + 1);
          m.deleted = !m.defaulted;
          pos += 2;
          if (m.deleted && !deleteReason()) return false;
          if (m.deleted) { m.delHas = delHas; m.delFrom = delFrom; m.delN = delN; }
          if (!expect(";")) return false;
        } else if (isPunct(";")) {
          pos++;
        } else if (isKw("try")) {
          return fail("a function-try-block is not in the reference yet");
        } else if (isPunct(":") || isPunct("{")) {
          start = pos;
          if (!skipCtorBody()) return false;
          m.hasBody = true;
        } else {
          return fail("expected a constructor body");
        }
        meths.push(m);
        bodies.push(start);
        continue;
      }
      // [dcl.fct.spec]/3: `explicit` only in the declaration of a constructor
      if (explicit_) return fail("'explicit' outside the declaration of a constructor");
      if (isPunct("~")) {
        // a prospective destructor ([class.dtor]/1): `~` and the class name, no parameters
        if (pos + 2 >= ts.n || ts[pos + 1].kind != TokKind::Ident || !isPunct("(", pos + 2)) return fail("expected a destructor");
        if (!(ts[pos + 1].text == cls)) return fail("the name after '~' is not the class's name");
        MethodDef m{};
        m.name = cls;
        m.line = ts[pos + 1].line;
        m.ret = types.basic(Basic::Void);
        m.access = acc;
        m.dtor = true;
        m.virt = virt;
        m.isConstexpr = scx;
        m.place = out.n;
        m.nplace = nested.n;
        pos += 3;
        if (isKw("void") && isPunct(")", pos + 1)) pos++;
        if (!isPunct(")")) return fail("a destructor has no parameters");
        pos++;
        m.paramsFrom = ast.params.n;
        // [class.dtor]/11: it may be declared virtual and with a pure-specifier, after a
        // virt-specifier-seq ([class.mem.general]/1)
        if (!virtSpecifiers(m.override_, m.final_) || !pureSpecifier(m.pure)) return false;
        if (isKw("try")) return fail("a function-try-block is not in the reference yet");
        if (m.pure && isPunct("{")) return fail("a function declaration with both a pure-specifier and a definition");
        u32 start = NONE;
        if (isPunct("=") && isKw("default", pos + 1)) {
          m.defaulted = true;
          pos += 2;
          if (!expect(";")) return false;
        } else if (isPunct("=") && isKw("delete", pos + 1)) {
          // [dcl.fct.def.delete]/1: a deleted definition
          m.deleted = true;
          pos += 2;
          if (!deleteReason() || !expect(";")) return false;
          m.delHas = delHas; m.delFrom = delFrom; m.delN = delN;
        } else if (isPunct(";")) {
          pos++;
        } else if (isPunct("{")) {
          if (!skipBody(start)) return false;
          m.hasBody = true;
        } else {
          return fail("expected a destructor body");
        }
        meths.push(m);
        bodies.push(start);
        continue;
      }
      static const char* const later[] = {"friend", "mutable"};
      for (const char* k : later)
        if (isKw(k)) return fail("this member declaration is not in the reference yet");
      // `static` ([class.static]), `inline` ([dcl.inline]), `constexpr` ([dcl.constexpr]) and `virtual`
      // ([dcl.fct.spec]) before the type specifiers
      bool st = false, inl = false, cx = false;
      for (u32 i = 0; i < 5; i++) {
        if (isKw("static")) {
          if (st) return fail("duplicate 'static'");   // [dcl.spec.general]/2
          st = true;
          pos++;
        } else if (isKw("inline")) {
          if (inl) return fail("duplicate 'inline'");
          inl = true;
          pos++;
        } else if (isKw("constexpr")) {
          if (cx) return fail(kConstexprTwice);
          cx = true;
          pos++;
        } else if (isKw("virtual")) {
          if (virt) return fail("duplicate 'virtual'");   // [dcl.fct.spec]/1
          virt = true;
          pos++;
        }
      }
      // [dcl.fct.spec]/2: `virtual` only on a non-static member function
      if (st && virt) return fail("a static member function cannot be virtual");
      // [dcl.constexpr]/1: a member declaration with `constexpr` declares a static data member or a member function
      if (cx && (isKw("typedef") || isKw("using"))) return fail(kConstexprNotVariable);
      // [class.union.anon]/2: an anonymous union at class scope has no storage-class-specifier
      if (st && isKw("union") && isPunct("{", pos + 1)) {
        u32 q = pos + 1, depth = 0;
        for (; q < ts.n; q++) {
          if (isPunct("{", q)) depth++;
          else if (isPunct("}", q) && --depth == 0) break;
        }
        if (q < ts.n && isPunct(";", q + 1))
          return fail("an anonymous union declaration at class scope has a storage-class-specifier ([class.union.anon]/2)");
      }
      if ((st || inl || cx) && (startsClassDef() || startsEnumDef() || isPunct("~") ||
                          (cls.n > 0 && pos + 1 < ts.n && ts[pos].kind == TokKind::Ident && ts[pos].text == cls && isPunct("(", pos + 1))))
        return fail("'static' or 'inline' here is not in the reference yet");
      bool c;
      TypeId b;
      if (!declSpecs(c, b)) return false;
      // [class.mem.general]/17: the member-declarator-list is omitted only after a
      // class-specifier or an enum-specifier
      if (isPunct(";")) return fail("a member declaration that declares nothing");
      if (!memberDeclarators(cid, c, b, acc, st, inl, out, meths, bodies, inits, nested.n, virt, cx, leadF, leadN)) return false;
    }
  }

  // What a class-specifier leaves to be parsed once the outermost class enclosing it is
  // complete, since its default member initializers and member function bodies are
  // complete-class contexts of every class enclosing it ([class.mem.general]/10): its default
  // member initializers (the member's index in `ast.members`, and their tokens' bounds) and member
  // function bodies (the function's index in `ast.methods`, and the position of the body), and its
  // nested classes' pending parts. The class's scope is its class record, complete by then.
  struct Pending { u32 dmiFrom, dmiN, bodyFrom, bodyN, kidFrom, kidN; ClassId cls; };
  struct DeferredDmi { u32 member, start, end; };
  struct DeferredBody { u32 method, start; };
  Vec<Pending> pendings;
  Vec<DeferredDmi> deferredDmis;
  Vec<DeferredBody> deferredBodies;
  Vec<u32> pendingKids;

  // A function body after its `{`, in its function parameter scope `scope` entered again; a
  // destructor's (NONE) in a block scope of its own.
  bool body(u32 scope, u32& from, u32& n) {
    lookup::Mark mark = lk.mark();
    if (scope != NONE) bodyScope(scope);
    else lk.enter(Region::Block);
    bool good = block(from, n, false);
    lk.after(mark);
    return good;
  }

  // Parses what a class-specifier left, in a complete-class context of the class entered on the
  // current scopes: its default member initializers and member function bodies with every member
  // of the class and of the classes enclosing it in scope ([class.member.lookup]/3), then the same
  // for its nested classes.
  bool resolve(u32 pi) {
    Pending p = pendings[pi];
    lookup::Mark mark = lk.mark();
    lk.enter(Region::Complete, p.cls);
    bool good = true;
    for (u32 i = 0; good && i < p.dmiN; i++) {
      DeferredDmi dm = deferredDmis[p.dmiFrom + i];
      pos = dm.start;
      if (pos == dm.end) { good = fail("expected an initializer"); break; }
      u32 init;
      u32 point = lk.next();
      good = initClause(init, 1000000);
      if (good && pos != dm.end) good = fail("expected the end of the default member initializer");
      if (good) {
        ast.members[dm.member].init = init;
        ast.members[dm.member].initPoint = point;
      }
    }
    for (u32 i = 0; good && i < p.bodyN; i++) {
      DeferredBody db = deferredBodies[p.bodyFrom + i];
      pos = db.start;
      MethodDef m = ast.methods[db.method];
      m.bodyPoint = lk.next();
      good = m.ctor ? ctorBody(m) : body(m.paramScope, m.bodyFrom, m.bodyN);
      ast.methods[db.method] = m;
    }
    for (u32 i = 0; good && i < p.kidN; i++) good = resolve(pendingKids[p.kidFrom + i]);
    lk.after(mark);
    return good;
  }

  // class-specifier, at its class-key ([class.pre]), in the class `encCls` (with the access
  // `encAcc` of the member-declaration) for a nested class, else NONE. A class of the same name
  // declared in the same scope is the one defined, as is a class named by a
  // nested-name-specifier and an identifier declared in the class it designates ([class.pre]/3);
  // otherwise the class is identified by the position of the specifier. Declares the class name,
  // which stays declared, and its class record, which holds its members and outlives its scope
  // (lookup.h). A nested class leaves its default
  // member initializers and member function bodies to the outermost class (`pend`); the
  // outermost parses them, and those of its nested classes, at its end.
  bool classSpec(u32& out, ClassId encCls, Access encAcc, u32& pend) {
    ClassDef d{};
    d.line = line();
    d.isClass = isKw("class");
    d.isUnion = isKw("union");
    // defined in a header of the implementation (component 12), as its class-key's origin says
    d.impl = pos < ts.n && ts[pos].origin == pp::Origin::Impl;
    pos++;
    // S77: the class-head's attribute-specifier-seq after the class-key appertains to the class ([class.pre]/2)
    if (!alignsAt(d.alignsFrom, d.alignsN)) return false;
    d.name = Str("", 0);
    ClassId qualOuter;
    // a class-head-name qualified by a namespace: its scope ([class.pre]/3)
    bool qualNs = false;
    lookup::Scope qualSc{};
    if (startsNested(pos)) {
      if (encCls.v != NONE) return fail("a class-specifier with a nested-name-specifier in a class");   // [class.pre]/3
      bool saved = lk.any;
      lk.any = true;
      Nested o;
      u32 rest;
      int r = nestedName(pos, o, rest, false);
      lk.any = saved;
      if (r == 1 && o.isNs && isIdent(rest)) {
        Str n = ts[rest].text;
        char m[320];
        // [class.pre]/3: the class of that name declared in the namespace, by a declaration that
        // inhabits a scope that contains it ([expr.prim.id.qual]/3)
        if (!lk.encloses(o.sc.id)) {
          snprintf(m, sizeof m, "the class '%.*s' is defined in a scope that does not contain it ([expr.prim.id.qual]/3)", (int)n.n, n.p);
          return fail(m);
        }
        // the declarations nominable in the namespace: of its scope or of an element of its inline
        // namespace set ([basic.scope.scope]/7), whose scope is the target scope
        Found f = lk.classify(Lookup::Nominable, n, ClassId{}, o.sc.id);
        lookup::Scope tsc = lk.targetScope(f, o.sc);
        if (f.kind != Found::Type || types[f.ty].kind != TyKind::Class) {
          snprintf(m, sizeof m, "no class '%.*s' is declared in the namespace the nested-name-specifier designates ([class.pre]/3)", (int)n.n, n.p);
          return fail(m);
        }
        if (f.typedef_) {
          snprintf(m, sizeof m, "'%.*s' is a typedef-name", (int)n.n, n.p);
          return fail(m);   // [dcl.typedef]/3
        }
        qualNs = true;
        qualSc = tsc;
        d.id = types[f.ty].cls;
        d.name = n;
        pos = rest + 1;
      } else {
        if (r != 1 || !o.isClass(types) || !isIdent(rest)) return fail("expected a class name");
        // [expr.prim.id.qual]/3: a declaration that uses a declarative nested-name-specifier inhabits a
        // scope that contains the entity it redeclares
        if (notEnclosing(o.cls(types))) {
          Str n = ts[rest].text;
          char m[320];
          snprintf(m, sizeof m, "the class '%.*s' is defined in a scope that does not contain it ([expr.prim.id.qual]/3)", (int)n.n, n.p);
          return fail(m);
        }
        Found m = lk.classify(Lookup::Own, ts[rest].text, o.cls(types));
        if (m.kind != Found::Type || m.injected || types[m.ty].kind != TyKind::Class)
          return fail("no class of that name is declared in the class the nested-name-specifier designates");
        if (m.typedef_) return fail("the name is a typedef-name");   // [dcl.typedef]/3
        qualOuter = o.cls(types);
        d.id = types[m.ty].cls;
        d.name = ts[rest].text;
        pos = rest + 1;
      }
    } else if (isIdent(pos)) {
      d.name = ts[pos++].text;
    }
    // class-property-specifier ([class.pre]/1)
    if (pos < ts.n && ts[pos].kind == TokKind::Ident && ts[pos].text == Str("final")) {
      d.final_ = true;
      pos++;
    }
    // its key: a member of the class the nested-name-specifier designates or of the class it is in,
    // or of the scope it inhabits ([class.pre]/3, [basic.scope.scope]/2); which class it is, lookup
    // also says, and the two must agree (keyedClass)
    ClassKey key = qualOuter.v != NONE ? ClassKey::mkMember(qualOuter, d.name)
                   : qualNs            ? ClassKey::mkNamed(qualSc.id, d.name)
                   : encCls.v == NONE  ? lk.keyHere(d.name)
                   : d.name.n == 0     ? ClassKey::mkUnnamed(EventId{lk.next()})
                                       : ClassKey::mkMember(encCls, d.name);
    if (qualOuter.v != NONE || qualNs) {
      if (!keyedClass(key, d.id)) return false;
    } else if (d.name.n == 0) {
      d.id = lk.declareClassKey(key);
    } else {
      if (!notNamespace(d.name)) return false;
      // [basic.link]/8, /11: an enumeration of its key is the same entity, a type of another kind
      if (lk.enumHasKey(lookup::State::toEnum(key)))
        return fail("the name is declared as an enumeration in this scope, a type of another kind");
      int r = classRedeclared(d.name, d.isUnion, d.id);
      if (r < 0) return false;
      if (r > 0) {
        if (!keyedClass(key, d.id)) return false;
      } else {
        // [basic.scope.pdecl]/3: the class name is declared immediately after its identifier
        d.id = lk.declareClassKey(key);
        if (!notUsing(d.name, Kind::type(types.classT(d.id)))) return false;
        lk.declareClass(d.id, d.name, d.isUnion, encCls);
        if (encCls.v != NONE) declareMember(encCls, encAcc, d.name, true, types.classT(d.id));
        else declareType(d.name, types.classT(d.id));
      }
    }
    lk.declareClass(d.id, d.name, d.isUnion, encCls);
    d.outer = qualOuter.v != NONE ? qualOuter : encCls;
    // the scope its members' scope is in: for a qualified class-head-name, the class's
    // ([basic.scope.class]/1); the base-clause, its names checked as part of the declaration of the
    // class ([class.access.general]/5), is in it
    lookup::Mark mark = lk.mark();
    if (qualOuter.v != NONE) lk.inClass(qualOuter);
    // [basic.scope.namespace]/1: after the class-head-name, in the scope of the namespace
    if (qualNs) lk.inNamespace(qualSc.id);
    if (isPunct(":")) {
      if (!baseClause(d.isClass, d)) { lk.after(mark); return false; }
      if (d.isUnion) { lk.after(mark); return fail("a union has no base classes"); }   // [class.union.general]/4
      for (u32 i = 0; i < d.nbases; i++) {
        if (lk.isUnion(d.bases[i])) { lk.after(mark); return fail("a union is not a base class"); }
        if (lk.isFinal(d.bases[i])) { lk.after(mark); return fail("a class marked final is a base class"); }   // [class.pre]/6
        for (u32 j = 0; j < i; j++)
          if (d.bases[j] == d.bases[i]) { lk.after(mark); return fail("a class is a direct base class more than once"); }   // [class.mi]/3
      }
    }
    if ((qualOuter.v != NONE || qualNs) && d.isUnion != lk.isUnion(d.id)) { lk.after(mark); return fail("the class-key does not agree with the class"); }
    if (!expect("{")) { lk.after(mark); return false; }
    // its definition begins: its base class, `final`, and its injected-class-name ([class.pre]/2);
    // the members of the base classes are found in its scope after its own ([class.member.lookup]/4)
    lk.beginDefinition(d.id, d.bases, d.baseAccess, d.baseVirtual, d.nbases, d.final_);
    lookup::Mark outerMark = lk.mark();
    lk.enter(Region::Class, d.id);
    Vec<MemberDecl> ms;
    Vec<MethodDef> meths;
    Vec<u32> bodies, inits, kids;
    Vec<NestedDef> nested;
    Vec<MemberUsing> usings;
    Vec<InheritCtors> inh;
    Vec<AssignUsing> asg;
    // [class.access.general]/3: private by default after `class`, public after `struct` and `union`
    u32 aliases = 0;
    Vec<StaticAssertD> asserts;
    Vec<ClassFwdD> fwds;
    bool good = memberSpec(d.name, d.id, d.isClass ? Access::Private : Access::Public, ms, meths, bodies, inits, nested, kids, usings, inh,
                           asg, aliases, asserts, fwds);
    if (good) {
      d.typeAliases = aliases;
      d.done = lk.next();
      lk.complete(d.id);   // [class.mem.general]/8: complete at the closing brace
      d.from = ast.members.n;
      for (u32 i = 0; i < ms.n; i++) ms[i].order = i;
      Pending p{deferredDmis.n, 0, deferredBodies.n, 0, pendingKids.n, kids.n, d.id};
      for (u32 i = 0; i < ms.n; i++)
        if (!ms[i].isStatic && (ms[i].name.n > 0 || ms[i].anon)) {
          if (inits[2 * i] != NONE) deferredDmis.push(DeferredDmi{ast.members.n, inits[2 * i], inits[2 * i + 1]});
          ast.members.push(ms[i]);
        }
      d.n = ast.members.n - d.from;
      d.unnamedFrom = ast.members.n;
      for (u32 i = 0; i < ms.n; i++)
        if (!ms[i].isStatic && ms[i].name.n == 0 && !ms[i].anon) ast.members.push(ms[i]);
      d.unnamedN = ast.members.n - d.unnamedFrom;
      d.staticsFrom = ast.members.n;
      for (u32 i = 0; i < ms.n; i++)
        if (ms[i].isStatic) ast.members.push(ms[i]);
      d.staticsN = ast.members.n - d.staticsFrom;
      d.methodsFrom = ast.methods.n;
      d.methodsN = meths.n;
      for (u32 i = 0; i < meths.n; i++) {
        if (bodies[i] != NONE) deferredBodies.push(DeferredBody{ast.methods.n, bodies[i]});
        ast.methods.push(meths[i]);
      }
      d.nestedFrom = ast.nested.n;
      d.nestedN = nested.n;
      for (u32 i = 0; i < nested.n; i++) ast.nested.push(nested[i]);
      d.usingsFrom = ast.memberUsings.n;
      d.usingsN = usings.n;
      for (u32 i = 0; i < usings.n; i++) ast.memberUsings.push(usings[i]);
      d.inheritsFrom = ast.inherits.n;
      d.inheritsN = inh.n;
      for (u32 i = 0; i < inh.n; i++) ast.inherits.push(inh[i]);
      d.assignUsingsFrom = ast.assignUsings.n;
      d.assignUsingsN = asg.n;
      for (u32 i = 0; i < asg.n; i++) ast.assignUsings.push(asg[i]);
      d.assertsFrom = ast.asserts.n;
      d.assertsN = asserts.n;
      for (u32 i = 0; i < asserts.n; i++) ast.asserts.push(asserts[i]);
      d.fwdsFrom = ast.classFwds.n;
      d.fwdsN = fwds.n;
      for (u32 i = 0; i < fwds.n; i++) ast.classFwds.push(fwds[i]);
      for (u32 i = 0; i < kids.n; i++) pendingKids.push(kids[i]);
      p.dmiN = deferredDmis.n - p.dmiFrom;
      p.bodyN = deferredBodies.n - p.bodyFrom;
      pendings.push(p);
      pend = pendings.n - 1;
      ast.classes.push(d);
      out = ast.classes.n - 1;
      // the outermost class parses its complete-class contexts and those of its nested classes in
      // the scopes its own is in, its class record and theirs complete
      lk.after(outerMark);
      if (encCls.v == NONE) {
        u32 after = pos;
        good = resolve(pend);
        pos = after;
      }
    }
    // the class records stay, for qualified lookup
    lk.after(mark);
    free(ms.p);
    free(meths.p);
    free(bodies.p);
    free(inits.p);
    free(kids.p);
    free(nested.p);
    free(usings.p);
    free(inh.p);
    free(asg.p);
    free(asserts.p);
    free(fwds.p);
    return good;
  }

  // A substatement: the names it declares end with it.
  // A substatement of a selection or iteration statement, in its own block scope
  // ([basic.scope.block]/1); one that is a compound-statement has only that one (the note).
  bool sub(u32& r) {
    if (isPunct("{")) return statement(r);
    lookup::Mark mark = lk.mark();
    lk.enter(Region::Block);
    bool good = statement(r);
    lk.after(mark);
    return good;
  }
  // S79: subG in Parser.lean ([basic.scope.block]/2): the substatement of a statement with its own block scope, whose
  // declarations also conflict with that scope's; a substatement that is a block has only that scope (/1).
  bool subG(u32& r) {
    lookup::Mark mark = lk.mark();
    lk.enterGuarded();
    bool good;
    if (isPunct("{")) {
      u32 bl = line();
      pos++;
      u32 from, n;
      if (++depth > kDepthLimit) return fail("statements too deeply nested");
      good = block(from, n, false);
      depth--;
      if (good) {
        r = mkStmt(SKind::Block, bl);
        ast.stmts[r].listFrom = from;
        ast.stmts[r].listN = n;
      }
    } else {
      good = statement(r);
    }
    lk.after(mark);
    return good;
  }
  // S79: selInit in Parser.lean: the init-statement of an `if` or `switch` statement ([stmt.pre]/1, [stmt.if]/3,
  // [stmt.switch]/7), if a `;` closes one before the condition; NONE otherwise.
  bool selInit(u32& init) {
    init = NONE;
    if (!initFollows(pos)) return true;
    if (isPunct(";")) {
      init = mkStmt(SKind::Expr, line());
      pos++;
      return true;
    }
    // [stmt.pre]/1: an expression-statement, a simple-declaration or an alias-declaration
    if (isKw("using") && !isAliasDecl())
      return fail("the init-statement of a selection statement is an expression-statement, a simple-declaration or an alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive ([stmt.pre]/1)");
    if (isKw("static_assert")) return fail(kForInitStaticAssert);
    return simple(init);
  }
  // S79: ownScope in Parser.lean: whether the statement whose `(` precedes `pos` has its own block scope ([D] MODEL.md 2.1): an
  // init-statement (`init`) or a condition-declaration.
  bool ownScope(bool init) { return (init && initFollows(pos)) || isKw("alignas") || condDeclFollows(pos); }

  // An expression-statement or a simple-declaration. [stmt.ambig]: a statement that can
  // be a declaration is one, so the declaration is tried first.
  bool simple(u32& r) {
    u32 ln = line();
    // S77: an attribute-specifier-seq of alignment-specifiers at the start of a simple-declaration appertains to each entity its
    // init-declarators declare ([dcl.pre]/1, /4); no expression-statement begins with one
    u32 leadF, leadN;
    if (!alignsAt(leadF, leadN)) return false;
    if (leadN && (isPunct(";") || isKw("namespace") || (isKw("using") && isKw("namespace", pos + 1)) || isKw("static_assert")))
      return fail(kLeadOther);
    // [dcl.stc]/4: `static` among the leading decl-specifiers of a declaration of a block variable or an
    // anonymous union ([class.union.anon]/2); before anything that starts no type it stays and stops
    // [dcl.constexpr]/1, [dcl.inline]/1: `constexpr` and `inline` among the leading decl-specifiers; `inline` on
    // no block scope declaration
    bool cx, inl;
    // [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name or a class-specifier
    specsFirst();
    // [dcl.constexpr]/2: `consteval` (S51)
    if (!immediateCheck()) return false;
    if (!takeSpecsDecl(false, cx, inl)) return false;
    if (inl) return fail(kInlineInBlock);
    bool stat;
    if (!takeStaticDecl(false, stat)) return false;
    u32 start = pos;
    bool isEnum = isKw("using") && isKw("enum", pos + 1);
    if (isEnum || isUsingDeclaration()) {
      if (leadN) return fail(kLeadOther);
      // a using-declaration ([namespace.udecl]), each using-declarator a statement; a
      // using-enum-declaration ([enum.udecl], [dcl.pre]/1), each of its using-declarators one
      pos += isEnum ? 2 : 1;
      Vec<u32> us;
      bool good = isEnum ? usingEnumDeclaration(us) : usingDeclaration(us);
      if (good && us.n == 1) {
        r = mkStmt(SKind::Using, ln);
        ast.stmts[r].e = us[0];
      } else if (good) {
        Vec<u32> ss;
        for (u32 i = 0; i < us.n; i++) {
          u32 x = mkStmt(SKind::Using, ln);
          ast.stmts[x].e = us[i];
          ss.push(x);
        }
        r = mkStmt(SKind::Seq, ln);
        ast.stmts[r].listFrom = ast.lists.n;
        ast.stmts[r].listN = ss.n;
        for (u32 i = 0; i < ss.n; i++) ast.lists.push(ss[i]);
        free(ss.p);
      }
      free(us.p);
      return good;
    }
    // [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration
    bool td, lc;
    typedefFirst();
    leading(td, lc);
    if (!td && (isKw("typedef") || isKw("using"))) {
      if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1, /2)");
      // a type alias ([dcl.typedef])
      if (!aliasDecl()) return false;
      r = mkStmt(SKind::Expr, ln);
      return true;
    }
    if (startsClassDef() || (td && startsUnnamedBase(pos))) {
      if (isClassFwd()) {
        if (stat) return fail(kStaticNoDeclarator);
        if (cx) return fail(kConstexprNotVariable);
        if (leadN) return fail(kLeadNoDeclarator);
        Str name;
        ClassId id;
        u32 alF, alN;
        if (!classFwd(name, id, alF, alN)) return false;
        r = mkStmt(SKind::ClassFwd, ln);
        ast.stmts[r].e = id.v;  // the class it declares (Stmt.classFwd)
        // S77: its alignment-specifiers, in `aligns` (Stmt.classFwd's last field)
        ast.stmts[r].declsFrom = alF;
        ast.stmts[r].declsN = alN;
        return true;
      }
      if ((isIdent(pos + 1) && isPunct("::", pos + 2)) || (isPunct("::", pos + 1) && isIdent(pos + 2)))
        return fail("a class-specifier with a nested-name-specifier in a block scope, which contains no member of a class or namespace ([expr.prim.id.qual]/3)");
      // a simple-declaration whose decl-specifier-seq is a class-specifier; its default member
      // initializers and member function bodies are parsed once it is complete
      u32 d, pend;
      if (!classSpec(d, ClassId{}, Access::Public, pend)) return false;
      u32 cs = mkStmt(SKind::Class, ln);
      ast.stmts[cs].e = d;
      bool c;
      if (!trailingConst(lc, c)) return false;
      if (!definedSpecChecks(cx, false, ast.classes[d].isUnion && ast.classes[d].name.n == 0, td)) return false;
      if (td || isKw("typedef")) {
        if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1)");
        bool h;
        Str n;
        u32 l;
        if (!typedefDefinition(ClassId{}, Access::Public, Str(), td, c, types.classT(ast.classes[d].id), ast.classes[d].name.n == 0,
                               h, n, l))
          return false;
        ast.classes[d].hasLink = h;
        ast.classes[d].linkName = n;
        ast.classes[d].linkLine = l;
        r = cs;
        return true;
      }
      // [dcl.type.cv]/1: `const` needs a declarator
      if (c && isPunct(";")) return fail(kCvNoDeclarator);
      if (isPunct(";") && leadN) return fail(kLeadNoDeclarator);
      // [dcl.pre]/6: a declaration without declarators introduces a name
      if (isPunct(";") && ast.classes[d].name.n == 0) {
        const ClassDef& u = ast.classes[d];
        if (!u.isUnion) return fail(stat ? kStaticNoDeclarator : "a declaration of an unnamed class that declares nothing");
        // an anonymous union variable: its members are named in the block scope ([class.union.anon]/1);
        // `static`, a storage-class-specifier a block variable may have (/2; [dcl.stc]/1 allows no
        // init-declarator-list to be empty there, MODEL.md 14 [I])
        VarDecl v;
        if (!anonUnionVar(u, stat, v)) return false;
        pos++;
        u32 ds = mkStmt(SKind::Decl, ln);
        ast.stmts[ds].declsFrom = ast.decls.n;
        ast.stmts[ds].declsN = 1;
        ast.decls.push(v);
        r = mkStmt(SKind::Seq, ln);
        ast.stmts[r].listFrom = ast.lists.n;
        ast.stmts[r].listN = 2;
        ast.lists.push(cs);
        ast.lists.push(ds);
        return true;
      }
      if (isPunct(";")) {
        if (stat) return fail(kStaticNoDeclarator);
        pos++;
        r = cs;
        return true;
      }
      u32 from, n;
      if (!initDeclarators(c, types.classT(ast.classes[d].id), false, Str(), false, 0, false, from, n)) return false;
      withSpecs(from, n, stat, cx, false);
      withAligns(from, n, leadF, leadN);
      u32 ds = mkStmt(SKind::Decl, ln);
      ast.stmts[ds].declsFrom = from;
      ast.stmts[ds].declsN = n;
      r = mkStmt(SKind::Seq, ln);
      ast.stmts[r].listFrom = ast.lists.n;
      ast.stmts[r].listN = 2;
      ast.lists.push(cs);
      ast.lists.push(ds);
      return true;
    }
    if (startsEnumDef()) {
      // a simple-declaration whose decl-specifier-seq is an enum-specifier
      u32 d;
      if (!enumSpec(d)) return false;
      u32 es = mkStmt(SKind::Enum, ln);
      ast.stmts[es].e = d;
      bool c;
      if (!trailingConst(lc, c)) return false;
      if (!definedSpecChecks(cx, false, false, td)) return false;
      if (td || isKw("typedef")) {
        if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1)");
        bool h;
        Str n;
        u32 l;
        if (!typedefDefinition(ClassId{}, Access::Public, Str(), td, c, types.enumT(ast.enums[d].id), ast.enums[d].name.n == 0, h, n, l))
          return false;
        ast.enums[d].hasLink = h;
        ast.enums[d].linkName = n;
        r = es;
        return true;
      }
      // [dcl.type.cv]/1: `const` needs a declarator
      if (c && isPunct(";")) return fail(kCvNoDeclarator);
      if (isPunct(";") && leadN) return fail(kLeadNoDeclarator);
      if (isPunct(";") && ast.enums[d].name.n == 0 && ast.enums[d].n == 0)
        return fail("a declaration that declares nothing");   // [dcl.pre]/6
      if (isPunct(";") && stat) return fail(kStaticNoDeclarator);
      if (isPunct(";")) {
        pos++;
        r = es;
        return true;
      }
      u32 from, n;
      if (!initDeclarators(c, types.enumT(ast.enums[d].id), false, Str(), false, 0, false, from, n)) return false;
      withSpecs(from, n, stat, cx, false);
      withAligns(from, n, leadF, leadN);
      u32 ds = mkStmt(SKind::Decl, ln);
      ast.stmts[ds].declsFrom = from;
      ast.stmts[ds].declsN = n;
      r = mkStmt(SKind::Seq, ln);
      ast.stmts[r].listFrom = ast.lists.n;
      ast.stmts[r].listN = 2;
      ast.lists.push(es);
      ast.lists.push(ds);
      return true;
    }
    if (stat) {
      // [dcl.stc]/4: a block variable declared `static` has static storage duration
      // ([basic.stc.static]/1); there are no static function declarations in a block
      bool c;
      TypeId b;
      u32 from, n;
      if (!declSpecs(c, b)) return false;
      {
        u32 at = pos;
        Str name;
        bool dc, unknown = false;
        TypeId t;
        u32 alF, alN;
        bool dok = declaratorA(c, b, name, dc, t, unknown, alF, alN) && !unknown;
        // S93: through a typedef-name of function type too
        bool fn = dok && ((isPunct("(") && couldBeParams(pos + 1)) || (!isPunct("(") && types[t].kind == TyKind::Func));
        if (!diag.ok) diag = Diag{};
        if (fn) return fail("a function declaration within a block declared 'static' ([dcl.stc]/4)");
        pos = at;
      }
      if (!initDeclarators(c, b, false, Str(), false, 0, false, from, n)) return false;
      withSpecs(from, n, true, cx, false);
      withAligns(from, n, leadF, leadN);
      r = mkStmt(SKind::Decl, ln);
      ast.stmts[r].declsFrom = from;
      ast.stmts[r].declsN = n;
      return true;
    }
    if (startsType(pos)) {
      u32 exprs = ast.exprs.n, decls = ast.decls.n, args = ast.args.n;
      lookup::FullMark declared = lk.fullMark();
      bool c;
      TypeId b;
      u32 from, n;
      int fn = 0;
      if (declSpecs(c, b)) {
        // [dcl.meaning.general]/3: a function declaration at block scope
        fn = blockFunDecl(c, b, ln, r, cx, leadN);
        if (fn == 1) return true;
      }
      if (fn == 0 && diag.ok && initDeclarators(c, b, false, Str(), false, 0, false, from, n)) {
        withSpecs(from, n, false, cx, false);
        withAligns(from, n, leadF, leadN);
        r = mkStmt(SKind::Decl, ln);
        ast.stmts[r].declsFrom = from;
        ast.stmts[r].declsN = n;
        return true;
      }
      // [stmt.ambig]/3: disambiguation is syntactic; a declaration whose form the reference does
      // not model yet may still be one, so it is not read as an expression instead
      if (isNotYet(diag.msg) || leadN) return false;
      // not a declaration: try an expression, keeping the declaration's error if that fails too
      Diag declErr = diag;
      diag.ok = true;
      pos = start;
      lk.restore(declared);
      ast.exprs.n = exprs;
      ast.decls.n = decls;
      ast.args.n = args;
      u32 e;
      if (expression(e) && expect(";")) {
        r = mkStmt(SKind::Expr, ln);
        ast.stmts[r].e = e;
        return true;
      }
      diag = declErr;
      return false;
    }
    if (leadN) return fail(kLeadOther);
    u32 e;
    if (!expression(e) || !expect(";")) return false;
    r = mkStmt(SKind::Expr, ln);
    ast.stmts[r].e = e;
    return true;
  }

  // [dcl.meaning.general]/3: a function declaration at block scope, after its decl-specifiers, whose
  // name is bound in the block scope and whose target scope is the innermost enclosing namespace
  // scope: 1 when parsed, -1 when it fails, 0 (the tokens left as they were) when the declaration
  // is not one. Mirrors the `funDecl` case of simple in Parser.lean.
  int blockFunDecl(bool c, TypeId b, u32 ln, u32& r, bool cx, u32 leadN = 0) {
    u32 save = pos;
    Diag saved = diag;
    lookup::NsId ns = nsOf(lk.innermostNs());
    Str name;
    bool dc, unknown = false;
    TypeId t;
    u32 alF, alN;
    bool ok = declaratorA(c, b, name, dc, t, unknown, alF, alN, true);
    // S93, [dcl.fct]/19: a function declared through a typedef-name of function type (`F k;`), no definition
    if (ok && !unknown && types[t].kind == TyKind::Func && isPunct("(") && !couldBeParams(pos + 1))
      return fail(kFnTypedefInit) ? 1 : -1;
    if (ok && !unknown && types[t].kind == TyKind::Func && !isPunct("(")) {
      if (leadN || alN) return alignNotHere("a function") ? 1 : -1;
      if (isPunct("{")) return fail(kFnTypedefDefinition) ? 1 : -1;
      if (isPunct("=")) return fail(kFnTypedefInit) ? 1 : -1;
      if (types[t].c != cLink) return fail(kFnTypedefLinkage) ? 1 : -1;
      if (!notTypedef(name)) return -1;
      if (isPunct(",")) return fail("a declaration of a function with other declarators is not in the reference yet") ? 1 : -1;
      if (!expect(";")) return -1;
      FunDef f{};
      f.line = ln;
      f.isConstexpr = cx;
      f.ret = types[t].inner;
      f.name = name;
      f.member = ClassId{};
      fnTypeParams(t, f.paramsFrom, f.paramsN);
      f.prior = priorRef(name);
      f.id = declareId(name);
      f.ns = ns;
      ast.funs.push(f);
      r = mkStmt(SKind::FunDecl, ln);
      ast.stmts[r].e = ast.funs.n - 1;
      return 1;
    }
    // [dcl.ambig.res]/1
    if (!ok || unknown || !isPunct("(") || !(couldBeParams(pos + 1))) {
      pos = save;
      diag = saved;
      jumps.n = 0;
      return 0;
    }
    // S77: alignment-specifiers appertaining to a function ([dcl.align]/1)
    if (leadN || alN) return alignNotHere("a function") ? 1 : -1;
    u32 at = pos;
    if (!notTypedef(name)) return -1;
    pos++;
    FunDef f{};
    f.line = ln;
    f.isConstexpr = cx;   // [dcl.constexpr]/2 (S51)
    f.ret = t;
    f.retConst = topConst(dc, t);
    f.name = name;
    f.member = ClassId{};
    if (!params(f.paramsFrom, f.paramsN, true)) return -1;
    takeJumps();   // S93
    if (!funTail()) return -1;
    for (u32 i = 0; i < f.paramsN; i++)
      if (ast.params[f.paramsFrom + i].dflt != NONE) {
        pos = at;
        return fail("a default argument in a function declaration at block scope is not in the reference yet") ? 1 : -1;
      }
    if (isPunct("{")) return fail("a function definition at block scope ([dcl.fct.def.general]/2)") ? 1 : -1;
    // S86: a deleted or explicitly-defaulted definition is a function definition too
    if (isPunct("=") && (isKw("delete", pos + 1) || isKw("default", pos + 1)))
      return fail("a function definition at block scope ([dcl.fct.def.general]/2)") ? 1 : -1;
    if (isPunct(",")) return fail("a declaration of a function with other declarators is not in the reference yet") ? 1 : -1;
    if (!expect(";")) return -1;
    f.prior = priorRef(name);
    f.id = declareId(name);
    f.ns = ns;
    ast.funs.push(f);
    r = mkStmt(SKind::FunDecl, ln);
    ast.stmts[r].e = ast.funs.n - 1;
    return 1;
  }

  // The statements of a compound-statement, after its `{` ([stmt.block]).
  bool block(u32& from, u32& n, bool newScope = true) {
    Vec<u32> ids;
    bool good = true;
    lookup::Mark mark = lk.mark();
    if (newScope) lk.enter(Region::Block);
    for (;;) {
      if (isPunct("}")) { pos++; break; }
      if (pos >= ts.n) { good = fail("expected '}'"); break; }
      u32 s;
      if (!statement(s)) { good = false; break; }
      ids.push(s);
    }
    lk.after(mark);
    from = ast.lists.n;
    n = ids.n;
    for (u32 i = 0; i < ids.n; i++) ast.lists.push(ids[i]);
    free(ids.p);
    return good;
  }

  // statement, [stmt.pre].
  bool statement(u32& r) {
    if (++depth > kDepthLimit) return fail("statements too deeply nested");
    bool good = statementBody(r);
    depth--;
    return good;
  }
  // S79: condDeclarators in Parser.lean: the readings of a declarator with a declarator-id ([dcl.decl.general]/1), syntactically
  // (names only as type names or not, [stmt.ambig]/3); the positions after each.
  void condDeclarators(u32 fuel, u32 at, Vec<u32>& out) {
    if (fuel == 0) return;
    fuel--;
    u32 r;
    if (ptrOperatorRest(at, r)) {
      condDeclarators(fuel, r, out);
      return;
    }
    Readings rs;
    // with the alignment-specifiers after the declarator-id ([dcl.meaning.general]/1)
    if (declaratorIdRest(at, r)) suffixShapes(false, true, false, fuel, skipAligns(r), rs);
    if (isPunct("(", at) && !startsType(at + 1)) {
      Vec<u32> inner;
      condDeclarators(fuel, at + 1, inner);
      for (u32 i = 0; i < inner.n; i++)
        if (isPunct(")", inner[i])) suffixShapes(false, true, false, fuel, inner[i] + 1, rs);
      free(inner.p);
    }
    for (u32 i = 0; i < rs.v.n; i++) out.push(rs.v[i].at);
  }
  // S79: condSpecRest in Parser.lean: the position after the decl-specifier-seq of a condition at `at` that starts with one,
  // after its alignment-specifiers.
  bool condSpecRest(u32 at, u32& out) {
    bool autoFirst;
    return declSpecShape(skipAligns(at), out, autoFirst);
  }
  // S79: condDeclFollows in Parser.lean ([stmt.pre]/7): whether the condition at `at` is a condition-declaration by its
  // syntactic shape, a decl-specifier-seq, a declarator with a declarator-id and a brace-or-equal-initializer's `=` or `{`.
  bool condDeclFollows(u32 at) {
    u32 r;
    if (!condSpecRest(at, r)) return false;
    // a structured-binding-declaration ([dcl.pre]/1): `[` after the decl-specifier-seq and a ref-qualifier, which stops
    if (isPunct("[", r) || ((isPunct("&", r) || isPunct("&&", r)) && isPunct("[", r + 1))) return true;
    Vec<u32> ds;
    condDeclarators(kDepthLimit, r, ds);
    bool any = false;
    for (u32 i = 0; i < ds.n && !any; i++) any = isPunct("=", ds[i]) || isPunct("{", ds[i]);
    free(ds.p);
    return any;
  }
  // S79: initFollows in Parser.lean: whether an init-statement follows the `(` of an `if` or `switch` statement at `at`: a `;`
  // outside brackets before the `)` that closes the condition ([stmt.pre]/1).
  bool initFollows(u32 at) const {
    u32 depth = 0;
    for (u32 i = at; i < ts.n; i++) {
      if (isPunct("(", i) || isPunct("[", i) || isPunct("{", i)) depth++;
      else if (isPunct(")", i) || isPunct("]", i) || isPunct("}", i)) {
        if (depth == 0) return false;
        depth--;
      } else if (isPunct(";", i) && depth == 0) return true;
    }
    return false;
  }
  // S79: definesType in Parser.lean ([stmt.pre]/4): whether a class-specifier or an enum-specifier begins at one of the `n`
  // positions from `at`.
  bool definesType(u32 at, u32 n) {
    u32 saved = pos;
    bool any = false;
    for (u32 q = at; q < at + n && !any; q++) {
      pos = q;
      any = startsClassDef() || startsEnumDef();
    }
    pos = saved;
    return any;
  }
  // S79: condDeclaration in Parser.lean: a condition-declaration ([stmt.pre]/1) at `pos`, in the scope it is declared in: its
  // alignment-specifiers, a decl-specifier-seq of type-specifiers and `constexpr` ([stmt.pre]/8) that defines no class or
  // enumeration (/4), one declarator that specifies no function or array (/4), declared at its locus ([basic.scope.pdecl]/1),
  // and a brace-or-equal-initializer. `cdecl` a Decl statement at line `ln` of its decision variable, `c` an id-expression
  // naming it, whose lookup set is its declaration's event.
  bool condDeclaration(u32 ln, u32& c, u32& cdecl) {
    u32 leadF, leadN;
    if (!alignsAt(leadF, leadN)) return false;
    u32 r;
    bool autoFirst;
    if (!declSpecShape(pos, r, autoFirst)) return fail("expected a condition");
    // [stmt.pre]/1: a structured-binding-declaration ([dcl.pre]/1)
    if (isPunct("[", r) || ((isPunct("&", r) || isPunct("&&", r)) && isPunct("[", r + 1)))
      return fail("a structured binding declaration in a condition is not in the reference yet");
    // [stmt.pre]/8
    static const char* const notSpecs[] = {"static", "extern", "inline", "register", "thread_local", "consteval", "constinit",
                                           "mutable", "virtual", "friend", "explicit", "typedef"};
    for (u32 q = pos; q < r; q++)
      for (const char* k : notSpecs)
        if (isKw(k, q)) {
          char m[300];
          snprintf(m, sizeof m, "'%s' in the decl-specifier-seq of a condition, whose decl-specifiers are type-specifiers or 'constexpr' ([stmt.pre]/8)", k);
          return fail(m);
        }
    // [stmt.pre]/4
    if (definesType(pos, r - pos)) return fail("the decl-specifier-seq of a condition defines a class or enumeration ([stmt.pre]/4)");
    specsFirst();
    bool cx, inl;
    if (!takeSpecsDecl(false, cx, inl)) return false;
    bool dc0;
    TypeId b;
    if (!declSpecs(dc0, b)) return false;
    u32 declStart = pos;
    Str name;
    bool dc, unknown;
    TypeId t;
    u32 alF, alN;
    if (!declaratorA(dc0, b, name, dc, t, unknown, alF, alN)) return false;
    if (isPunct("(")) {
      return fail(couldBeParams(pos + 1) ? "the declarator of a condition specifies a function ([stmt.pre]/4)"
                                         : "the initializer of a condition-declaration is a brace-or-equal-initializer, not a parenthesized expression-list ([stmt.pre]/1)");
    }
    bool bracket = false;
    for (u32 q = declStart; q < pos; q++) bracket = bracket || isPunct("[", q);
    if (unknown || bracket) return fail("the declarator of a condition specifies an array ([stmt.pre]/4)");
    if (types[t].kind == TyKind::Array) return fail("a condition-declaration of an array type through a typedef-name is not in the reference yet");
    // S93: whether a declarator whose type is a function type through a typedef-name "specifies a function", as for arrays
    if (types[t].kind == TyKind::Func) return fail("a condition-declaration of a function type through a typedef-name is not in the reference yet");
    if (!notTypedef(name)) return false;
    u32 prior = priorRef(name);
    u32 id = declareId(name);   // [basic.scope.pdecl]/1: declared before its initializer
    u32 point = lk.next();
    u32 init = NONE;
    bool direct = false;
    if (isPunct("=")) {
      pos++;
      if (!initClause(init, 1000000)) return false;
    } else if (isPunct("{")) {
      direct = true;
      if (!initClause(init, 1000000)) return false;
    } else {
      return fail("a condition-declaration has a brace-or-equal-initializer ([stmt.pre]/1)");
    }
    if (isPunct(",")) return fail("a condition-declaration has one declarator ([stmt.pre]/1)");
    VarDecl vd{name, dc, t, init, false, direct, false};
    vd.id = id;
    vd.prior = prior;
    vd.alignsFrom = alF;
    vd.alignsN = alN;
    u32 from = ast.decls.n;
    ast.decls.push(vd);
    withSpecs(from, 1, false, cx, false);
    withAligns(from, 1, leadF, leadN);
    cdecl = mkStmt(SKind::Decl, ln);
    ast.stmts[cdecl].declsFrom = from;
    ast.stmts[cdecl].declsN = 1;
    c = mk(EKind::Ident, ln);
    ast.exprs[c].op = name;
    Ref rf;
    rf.from = ast.ids.n;
    ast.ids.push(id);
    rf.n = 1;
    rf.point = point;
    rf.viaFrom = ast.ids.n;
    rf.homesFrom = ast.homes.n;
    ast.refs.push(rf);
    ast.exprs[c].ref = ast.refs.n - 1;
    return true;
  }
  // The condition of an `if`, `while`, `switch` or `for` statement ([stmt.pre]/1) at `pos`: a condition-declaration when its
  // syntactic shape is one (condDeclFollows, [stmt.pre]/7; S79), `cdecl` its Decl statement, else an expression, `cdecl` NONE.
  // Where the expression is ill-formed, a condition whose shape begins a declaration gets the condition-declaration's message.
  // Mirrors condition in Parser.lean.
  bool condition(u32 ln, u32& c, u32& cdecl) {
    cdecl = NONE;
    if (isPunct("[") && isPunct("[", pos + 1)) return fail("an attribute is not in the reference yet");
    if (isKw("alignas") || condDeclFollows(pos)) return condDeclaration(ln, c, cdecl);
    u32 start = pos;
    if (expression(c)) return true;
    if (isNotYet(diag.msg)) return false;
    u32 r;
    if (!condSpecRest(start, r)) return false;
    Vec<u32> ds;
    condDeclarators(kDepthLimit, r, ds);
    bool none = ds.n == 0;
    free(ds.p);
    if (none) return false;
    // the condition-declaration's message, if it has one; the expression's otherwise
    Diag saved = diag;
    u32 savedPos = pos;
    diag.ok = true;
    pos = start;
    lookup::Mark mark = lk.mark();
    u32 c2, d2;
    bool parsed = condDeclaration(ln, c2, d2);
    lk.after(mark);
    if (parsed) {
      diag = saved;
      pos = savedPos;
    }
    return false;
  }
  // Whether what follows the `(` of a `for` statement at `at` is a for-range-declaration and its
  // `:` ([stmt.ranged]/1): a `:` outside brackets, not that of a conditional operator, before any
  // `;`. Mirrors rangeFor in Parser.lean.
  bool rangeFor(u32 at) const {
    u32 depth = 0, q = 0;
    for (u32 i = at; i < ts.n; i++) {
      if (isPunct("(", i) || isPunct("[", i) || isPunct("{", i)) depth++;
      else if (isPunct(")", i) || isPunct("]", i) || isPunct("}", i)) {
        if (depth == 0) return false;
        depth--;
      } else if (isPunct(";", i)) {
        if (depth == 0) return false;
      } else if (isPunct("?", i)) q++;
      else if (isPunct(":", i)) {
        if (q > 0) q--;
        else if (depth == 0) return true;
      }
    }
    return false;
  }

  bool statementBody(u32& r) {
    u32 ln = line();
    // [namespace.def.general]/1: a namespace-definition inhabits a namespace scope; a namespace alias
    // is a block-declaration ([dcl.pre]/1)
    if ((isKw("namespace") && !isNamespaceAlias()) || (isKw("inline") && isKw("namespace", pos + 1)))
      return fail("a namespace-definition in a block scope, not a namespace scope ([namespace.def.general]/1)");
    // a namespace-alias-definition and a using-directive are block-declarations ([dcl.pre]/1;
    // [namespace.udir]/2)
    if (isNamespaceAlias()) {
      pos++;
      if (!namespaceAlias()) return false;
      r = mkStmt(SKind::Expr, ln);
      return true;
    }
    if (isKw("using") && isKw("namespace", pos + 1)) {
      pos += 2;
      if (!usingDirective()) return false;
      r = mkStmt(SKind::Expr, ln);
      return true;
    }
    // a static_assert-declaration is a block-declaration ([dcl.pre]/1, [stmt.dcl]/1)
    if (isKw("static_assert")) {
      pos++;
      StaticAssertD a;
      if (!staticAssertDecl(ln, a)) return false;
      ast.asserts.push(a);
      r = mkStmt(SKind::StaticAssert, ln);
      ast.stmts[r].e = ast.asserts.n - 1;
      return true;
    }
    if (laterDeclaration()) return false;
    if (isPunct("{")) {
      pos++;
      u32 from, n;
      if (!block(from, n)) return false;
      r = mkStmt(SKind::Block, ln);
      ast.stmts[r].listFrom = from;
      ast.stmts[r].listN = n;
      return true;
    }
    if (isPunct(";")) {
      pos++;
      r = mkStmt(SKind::Expr, ln);
      return true;
    }
    if (isKw("if")) {
      pos++;
      // [stmt.if]/2, /4: `if constexpr` and `if consteval`
      if (isKw("constexpr") || isKw("consteval") || isPunct("!")) return fail("this if statement is not in the reference yet");
      u32 c, cd, init, t, e = NONE;
      if (!expect("(")) return false;
      // S79: the if statement's own block scope, entered with an init-statement or a condition-declaration ([D] MODEL.md 2.1),
      // each substatement's scope guarded by it ([basic.scope.block]/1, /2)
      bool own = ownScope(true);
      lookup::Mark mark = lk.mark();
      if (own) lk.enter(Region::Block);
      if (!selInit(init) || !condition(ln, c, cd) || !expect(")") || !(own ? subG(t) : sub(t))) return false;
      if (isKw("else")) {
        pos++;
        if (!(own ? subG(e) : sub(e))) return false;
      }
      if (own) lk.after(mark);
      r = mkStmt(SKind::If, ln);
      ast.stmts[r].e = c;
      ast.stmts[r].s1 = t;
      ast.stmts[r].s2 = e;
      ast.stmts[r].init = init;
      ast.stmts[r].cdecl = cd;
      return true;
    }
    if (isKw("while")) {
      pos++;
      u32 c, cd, b;
      if (!expect("(")) return false;
      bool own = ownScope(false);
      lookup::Mark mark = lk.mark();
      if (own) lk.enter(Region::Block);
      if (!condition(ln, c, cd) || !expect(")") || !(own ? subG(b) : sub(b))) return false;
      if (own) lk.after(mark);
      r = mkStmt(SKind::While, ln);
      ast.stmts[r].e = c;
      ast.stmts[r].s1 = b;
      ast.stmts[r].cdecl = cd;
      return true;
    }
    if (isKw("do")) {
      pos++;
      u32 b, c;
      if (!sub(b)) return false;
      if (!isKw("while")) return fail("expected 'while'");
      pos++;
      if (!expect("(") || !expression(c) || !expect(")") || !expect(";")) return false;
      r = mkStmt(SKind::Do, ln);
      ast.stmts[r].e = c;
      ast.stmts[r].s1 = b;
      return true;
    }
    if (isKw("for")) {
      pos++;
      if (!expect("(")) return false;
      if (rangeFor(pos)) return fail("a range-based for statement is not in the reference yet");
      u32 init = NONE, c = NONE, cd = NONE, it = NONE, b;
      lookup::Mark mark = lk.mark();
      lk.enter(Region::Block);   // the for statement's own block scope ([basic.scope.block]/1)
      // init-statement: an expression-statement or a simple-declaration, which may define a class or an
      // enumeration in the for statement's own block scope ([stmt.for]/1)
      if (isPunct(";")) pos++;
      // [stmt.pre]/1: an init-statement is an expression-statement, a simple-declaration or an
      // alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive
      else if (isKw("using") && !isAliasDecl())
        return fail("the init-statement of a for statement is an expression-statement, a simple-declaration or an alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive ([stmt.pre]/1)");
      else if (isKw("static_assert")) return fail(kForInitStaticAssert);
      else if (!simple(init)) return false;
      // S79: a condition-declaration in the for statement's block scope, the init-statement's ([stmt.for]/1; before S79 the
      // condition was parsed as an expression only, so `int k = 3 - i` there was called ill-formed, "expected '('")
      if (!isPunct(";") && !condition(ln, c, cd)) return false;
      if (!expect(";")) return false;
      if (!isPunct(")") && !expression(it)) return false;
      if (!expect(")")) return false;
      // the substatement's block scope, whose declarations also conflict with the init-statement's
      // ([basic.scope.block]/2); a substatement that is a block has only that scope (/1, note)
      lk.enterGuarded();
      if (isPunct("{")) {
        u32 bl = line();
        pos++;
        u32 from, n;
        if (++depth > kDepthLimit) return fail("statements too deeply nested");
        bool ok = block(from, n, false);
        depth--;
        if (!ok) return false;
        b = mkStmt(SKind::Block, bl);
        ast.stmts[b].listFrom = from;
        ast.stmts[b].listN = n;
      } else if (!statement(b)) {
        return false;
      }
      lk.after(mark);
      r = mkStmt(SKind::For, ln);
      ast.stmts[r].s1 = init;
      ast.stmts[r].e = c;
      ast.stmts[r].e2 = it;
      ast.stmts[r].s3 = b;
      ast.stmts[r].cdecl = cd;
      return true;
    }
    if (isKw("return")) {
      pos++;
      u32 e = NONE;
      // [stmt.return]/2: a braced-init-list copy-list-initializes the returned object
      if (isPunct("{") ? !braced(e) : !isPunct(";") && !expression(e)) return false;
      if (!expect(";")) return false;
      r = mkStmt(SKind::Return, ln);
      ast.stmts[r].e = e;
      return true;
    }
    if (isKw("switch")) {
      pos++;
      u32 c, cd, init, b;
      if (!expect("(")) return false;
      bool own = ownScope(true);
      lookup::Mark mark = lk.mark();
      if (own) lk.enter(Region::Block);
      if (!selInit(init) || !condition(ln, c, cd) || !expect(")") || !(own ? subG(b) : sub(b))) return false;
      if (own) lk.after(mark);
      r = mkStmt(SKind::Switch, ln);
      ast.stmts[r].e = c;
      ast.stmts[r].s1 = b;
      ast.stmts[r].init = init;
      ast.stmts[r].cdecl = cd;
      return true;
    }
    if (isKw("case")) {
      // labeled-statement, [stmt.label]
      pos++;
      u32 e, s;
      if (!assignment(e) || !expect(":") || !statement(s)) return false;
      r = mkStmt(SKind::Case, ln);
      ast.stmts[r].e = e;
      ast.stmts[r].s1 = s;
      return true;
    }
    if (isKw("default")) {
      pos++;
      u32 s;
      if (!expect(":") || !statement(s)) return false;
      r = mkStmt(SKind::Default, ln);
      ast.stmts[r].s1 = s;
      return true;
    }
    if (isKw("break") || isKw("continue")) {
      bool brk = isKw("break");
      pos++;
      if (!expect(";")) return false;
      r = mkStmt(brk ? SKind::Break : SKind::Continue, ln);
      return true;
    }
    if (isKw("try")) {
      // try-block ([except.pre]/1): a compound-statement, a block of its own, and a handler-seq
      pos++;
      u32 from, n;
      if (!expect("{") || !block(from, n)) return false;
      // (the handlers of try blocks in their compound-statements come first in `handlers`)
      Vec<Handler> hs;
      while (isKw("catch")) {
        // handler: in a block scope of its own, which its exception-declaration and the statements of
        // its compound-statement inhabit ([basic.scope.block]/1)
        Handler h{};
        h.line = line();
        pos++;
        if (!expect("(")) return false;
        lookup::Mark mark = lk.mark();
        lk.enter(Region::Block);
        h.scope = lk.innermost().id.v;
        if (isPunct("...")) {
          pos++;
          h.any = true;
        } else {
          // S77: its attribute-specifier-seq, and one after its declarator-id, appertain to the variable of the handler
          // ([except.pre]/1, [dcl.align]/1)
          if (isKw("alignas")) return alignNotHere("the variable of an exception-declaration ([except.pre]/1)");
          // exception-declaration: a type-specifier-seq with a declarator or an abstract-declarator
          bool c;
          TypeId t;
          if (!declSpecs(c, t)) return false;
          ptrOps(c, t);
          // [except.handle]/1
          if (types.isRvalueRef(t)) return fail("the exception-declaration of a handler denotes an rvalue reference type ([except.handle]/1)");
          Str name("", 0);
          // S92: a pointer or reference to a function
          int hk = ptrFnInner(64, c, t, name);
          if (hk == 2) return false;
          if (hk == 0 && pos < ts.n && ts[pos].kind == TokKind::Ident) name = ts[pos++].text;
          if (isKw("alignas")) return alignNotHere("the variable of an exception-declaration ([except.pre]/1)");
          if (isPunct("(")) return fail("a parenthesized declarator or a function type in an exception-declaration is not in the reference yet");
          if (!arraySuffix(c, t)) return false;
          // declared in the handler's block scope, at its locus after the declarator ([basic.scope.pdecl]/1)
          u32 id = name.n > 0 ? declareId(name) : NONE;
          h.decl = Param{name, c, t, NONE};
          h.decl.id = id;
        }
        u32 bf, bn;
        if (!expect(")") || !expect("{") || !block(bf, bn, false)) return false;
        lk.after(mark);
        h.bodyFrom = bf;
        h.bodyN = bn;
        hs.push(h);
      }
      if (hs.n == 0) return fail("expected 'catch'");
      r = mkStmt(SKind::Try, ln);
      ast.stmts[r].listFrom = from;
      ast.stmts[r].listN = n;
      ast.stmts[r].s1 = ast.handlers.n;
      ast.stmts[r].s2 = hs.n;
      for (u32 i = 0; i < hs.n; i++) ast.handlers.push(hs[i]);
      free(hs.p);
      return true;
    }
    static const char* const later[] = {"goto", "co_return"};
    for (const char* k : later)
      if (isKw(k)) return fail("this statement is not in the reference yet");
    // labeled-statement with an identifier ([stmt.label]/1), for `goto`
    if (isIdent(pos) && isPunct(":", pos + 1)) return fail("a labeled statement is not in the reference yet");
    return simple(r);
  }

  // parameter-declaration-clause, after `(` ([dcl.fct]). With `defaults`, a parameter-declaration
  // may have a default argument ([dcl.fct.default]/1), parsed with the parameters declared before
  // it in scope ([basic.scope.param]); the subset accepts them in declarations of functions that
  // are not members. Mirrors params in Parser.lean.
  // In a function parameter scope of its own ([basic.scope.param]/1), whose ScopeId is set in
  // `scope` for the body to enter again (paramClause in Parser.lean).
  bool params(u32& from, u32& n, bool defaults, u32* scope = nullptr) {
    Vec<Param> ps;
    bool good = true;
    lookup::Mark pmark = lk.mark();
    lk.enter(Region::Param);
    if (scope) *scope = lk.innermost().id.v;
    if (isPunct(")")) {
      pos++;
    } else if (isKw("void") && isPunct(")", pos + 1)) {
      pos += 2;
    } else {
      for (;;) {
        bool c;
        TypeId t;
        if (isPunct("...")) { good = fail("a variadic function is not in the reference yet"); break; }
        // S77: an attribute-specifier-seq of a parameter-declaration appertains to the parameter ([dcl.fct]/2)
        if (isKw("alignas")) { good = alignNotHere("a function parameter ([dcl.fct]/2)"); break; }
        // [dcl.stc]/4: no static function parameters, the specifiers after a type name too ([dcl.spec.general]/1)
        specsFirst();
        if (staticAt() != NONE) { good = fail("a function parameter declared 'static' ([dcl.stc]/4)"); break; }
        // [dcl.constexpr]/1 (note: function parameters cannot be declared constexpr), [dcl.inline]/1
        if (specCount("constexpr") > 0) {
          good = fail("a function parameter declared 'constexpr', which is not the definition of a variable ([dcl.constexpr]/1)");
          break;
        }
        if (specCount("inline") > 0) { good = fail("'inline' on the declaration of a function parameter ([dcl.inline]/1)"); break; }
        if (!declSpecs(c, t)) { good = false; break; }
        u32 beforeOps = pos;
        ptrOps(c, t);
        TypeId t1 = t;
        Str name("", 0);
        // S92: a pointer or reference to a function (ptrFnInner)
        int pk = ptrFnInner(64, c, t, name);
        if (pk == 2) { good = false; break; }
        // [dcl.fct]/3, [dcl.meaning.general]: redundant parentheses around the declarator-id and its ptr-operators
        if (pk == 0 && !parenDeclarator(64, c, t, name, pos == beforeOps) && pos < ts.n && ts[pos].kind == TokKind::Ident) name = ts[pos++].text;
        // S77: after its declarator-id ([dcl.meaning.general]/1)
        if (isKw("alignas")) { good = alignNotHere("a function parameter ([dcl.fct]/2)"); break; }
        // S93, [dcl.fct]/5: an array declarator or the parameters-and-qualifiers of a function declarator, or an array or
        // function type through a typedef-name, adjusted to a pointer (paramAdjust in Parser.lean)
        bool zero;
        if (!paramAdjust(64, t != t1, c, t, zero)) { good = false; break; }
        // what else a parameter-declaration can have ([dcl.fct]/3, [dcl.fct.default]/1)
        if (isPunct("=") && !defaults) { good = fail("a default argument of a member function is not in the reference yet"); break; }
        // declared in the function parameter scope at its locus, after its declarator
        // ([basic.scope.pdecl]/1): the parameters before it and the parameter itself are in scope
        // in its default argument
        u32 id = name.n > 0 ? declareId(name) : NONE;
        u32 dflt = NONE;
        if (isPunct("=")) {
          pos++;
          bool ok = isPunct("{") ? braced(dflt) : assignment(dflt);
          if (!ok) { good = false; break; }
        }
        if (isPunct("...")) { good = fail("a variadic function is not in the reference yet"); break; }
        Param p{name, c, t, dflt};
        p.id = id;
        p.zeroBound = zero;
        ps.push(p);
        if (isPunct(",")) { pos++; continue; }
        good = expect(")");
        break;
      }
    }
    lk.after(pmark);
    from = ast.params.n;
    n = ps.n;
    for (u32 i = 0; i < ps.n; i++) ast.params.push(ps[i]);
    free(ps.p);
    return good;
  }
  // The block scope of a function body's compound-statement, in the function parameter scope
  // `scope` entered again, whose declarations also conflict with the parameters'
  // ([basic.scope.block]/2); bodyScope in Parser.lean.
  void bodyScope(u32 scope) {
    lk.reenter(lookup::Scope{lookup::ScopeId{scope}, Region::Param, ClassId{}, false, lookup::NsId{}});
    lk.enterGuarded();
  }

  // translation-unit: function definitions and declarations, and variable declarations
  // ([basic.link], [dcl.pre], [dcl.fct.def]).
  // What may follow the parameters of the declarator of a function that is not a member, which
  // the subset does not model yet: a noexcept-specifier ([except.spec]), a requires-clause
  // ([dcl.decl.general]/4), a trailing return type ([dcl.fct]/2), an attribute (S86: `= delete` is a
  // deleted definition, specialBody). Mirrors funTail in Parser.lean.
  bool funTail() {
    // [except.pre]/1
    if (isKw("try")) return fail("a function-try-block is not in the reference yet");
    // [except.spec]/1
    if (isKw("noexcept")) return fail("a noexcept-specifier is not in the reference yet");
    static const char* const kws[] = {"throw", "requires"};
    for (const char* k : kws)
      if (isKw(k)) return fail("this specifier after a function declarator is not in the reference yet");
    if (isPunct("->")) return fail("a trailing return type is not in the reference yet");
    if (isPunct("[") && isPunct("[", pos + 1)) return fail("an attribute is not in the reference yet");
    return true;
  }

  // [expr.prim.id.qual]/3: a declaration with a declarative nested-name-specifier inhabits a scope
  // that contains the entity it redeclares: the namespace of a class's members.
  static constexpr const char* kEnclosingMsg = "the member is redeclared in a scope that does not contain it ([expr.prim.id.qual]/3)";
  bool notEnclosing(ClassId id) const {
    lookup::ScopeId sc = lk.classNsScope(id);
    return sc.v != NONE && !lk.encloses(sc);
  }

  // The semantic analysis each top-level declaration goes to once parsed, if any.
  DeclSink* sink = nullptr;
  // Hands the declarations parsed since the last call to the sink.
  bool declBoundary() { return !sink || sink->decls(lk); }

  // named-, unnamed- and nested-namespace-definition after `namespace`, up to and including `{`
  // ([namespace.def.general]), `isInline` if `inline` precedes it (or the identifier, after `::`):
  // enters the scope of the namespace whose body follows. The identifier is looked up by the
  // searches of the namespace A in which the definition appears and of every element of A's inline
  // namespace set (/2, Nominable): a namespace-definition found makes the definition extend that
  // namespace, whose scope it enters again, the scopes of the namespaces between it and A included
  // ([basic.scope.namespace]/1); nothing found introduces the name in A; anything else is another
  // entity of the name in A ([basic.scope.scope]/6), or not a namespace-definition (/2). `inline` on
  // an extension requires that the namespace's first definition was inline (/4).
  // `namespace A::B { }` is `namespace A { namespace B { } }`, `namespace A::inline B { }`
  // `namespace A { inline namespace B { } }` (/8). An unnamed-namespace-definition is the unnamed
  // namespace of A, whose first definition introduces it with its using-directive
  // ([namespace.unnamed]/1). Mirrors namespaceDef in Parser.lean.
  bool namespaceDef(bool isInline, u32 fuel, bool nested = false) {
    if (fuel == 0) return fail("namespaces nested too deeply");
    if (isPunct("{")) {
      if (nested) return fail("expected the name of a namespace");
      lookup::ScopeId here = lk.innermost().id;
      lookup::NsId ns = lk.namespaces.find(lookup::NsKey::mkUnnamed(here));
      if (ns.v != NONE) {
        lookup::ScopeId sc;
        bool wasInline = false;
        if (!lk.insertedDirective(here, ns, sc, wasInline)) return fail("internal: an unnamed namespace without its using-directive");
        if (isInline && !wasInline)
          return fail("'inline' on an unnamed-namespace-definition extending the unnamed namespace, which its first definition did not declare inline ([namespace.unnamed]/1, [namespace.def.general]/4)");
        lk.inNamespace(sc);
      } else {
        lk.introduceUnnamed(isInline);
      }
      pos++;
      return true;
    }
    if (isPunct("[") && isPunct("[", pos + 1))
      return fail("an attribute-specifier-seq in a namespace-definition is not in the reference yet");
    if (!isIdent(pos)) return fail("expected the name of a namespace");
    Str n = ts[pos].text;
    // [namespace.std]/1: namespace std is the library's; only the implementation's headers define it
    // (component 12), which their tokens' origin says (pp::Origin)
    if (n == Str("std") && lk.innermost().id.v == 0 && ts[pos].origin != pp::Origin::Impl)
      return fail("a namespace-definition of std is not in the reference yet: std is the library's namespace ([namespace.std]/1)");
    lookup::ScopeId here = lk.innermost().id;
    Found f = lk.classify(Lookup::Nominable, n, ClassId{}, here);
    char m[400];
    if (f.nsAmbiguous) {
      lookup::ambiguityMessage(f, m, sizeof m, n);
      return fail(m);
    }
    if (f.kind == Found::Namespace) {
      // the key gives the namespace lookup found (MODEL.md 3): its name in the scope that binds it
      lookup::ScopeId p = lk.declScope(f.id);
      if (p.v == NONE || lk.namespaces.find(lookup::NsKey::mkNamed(p, n)) != f.ns) {
        snprintf(m, sizeof m, "internal: lookup finds namespace %u where its key gives another", f.ns.v);
        return fail(m);
      }
      if (isInline && !lk.isInlineNs(f.ns)) {
        snprintf(m, sizeof m,
                 "'inline' on a namespace-definition extending the namespace '%.*s', which the definition that first declared it did not declare inline ([namespace.def.general]/4)",
                 (int)n.n, n.p);
        return fail(m);
      }
      lk.inNamespace(f.nsScope);
    } else if (f.kind == Found::None) {
      // the namespace its key gives ([namespace.def.general]/2), before the definition introduces it
      lookup::NsId ns = lk.namespaces.find(lookup::NsKey::mkNamed(here, n));
      if (ns.v == NONE) ns = lookup::NsId{lk.namespaces.size()};
      if (!notUsing(n, Kind::nspace(ns, lookup::ScopeId{0}))) return false;
      lk.introduceNamespace(n, isInline);
    } else if (f.kind == Found::NsAlias) {
      snprintf(m, sizeof m, "'%.*s' is declared in this scope as a namespace alias, a different entity ([basic.scope.scope]/6)", (int)n.n, n.p);
      return fail(m);
    } else if (lk.classify(Lookup::Innermost, n).kind != Found::None) {
      snprintf(m, sizeof m, "'%.*s' is declared in this scope as other than a namespace, a different entity ([basic.scope.scope]/6)", (int)n.n, n.p);
      return fail(m);
    } else {
      snprintf(m, sizeof m,
               "the lookup of '%.*s' in an inline namespace of the enclosing namespace finds a declaration that is not a namespace-definition ([namespace.def.general]/2)",
               (int)n.n, n.p);
      return fail(m);
    }
    if (isPunct("{", pos + 1)) {
      pos += 2;
      return true;
    }
    if (isPunct("::", pos + 1)) {
      if (isInline && !nested)
        return fail("'inline' before a nested-namespace-definition: only an identifier after '::' may be inline ([namespace.def.general]/1, the grammar)");
      pos += 2;
      if (isKw("inline")) {
        pos++;
        return namespaceDef(true, fuel - 1, true);
      }
      return namespaceDef(false, fuel - 1, true);
    }
    pos++;
    return fail("expected '{'");
  }

  // What a `}` at namespace scope closes: the braced declaration-seq of a linkage-specification
  // ([dcl.link]/2), or a namespace-body ([namespace.def.general]), entered from the context `outer`
  // (Brace in Parser.lean).
  struct Brace {
    bool linkage;
    lookup::Mark outer;
  };
  Vec<Brace> braces;
  bool inLinkage() const {
    for (u32 i = 0; i < braces.n; i++)
      if (braces[i].linkage) return true;
    return false;
  }

  bool translationUnit() {
    // each iteration parses one declaration (or opens or closes a linkage-specification or a
    // namespace-body); the declarations it adds are analyzed before the next one is parsed
    while (declBoundary() && pos < ts.n) {
      u32 ln = line();
      bool c, dc, unknown = false;
      TypeId b;
      Str name;
      TypeId t;
      bool inC = inLinkage();
      // S92, [dcl.link]/5: the function types of the declarators in a linkage-specification have its language linkage
      cLink = inC;
      // linkage-specification, [dcl.link]: `extern "C"` before a declaration or a braced group
      if (isPunct("}")) {
        if (braces.n == 0) return fail("unexpected '}'");
        Brace br = braces[--braces.n];
        // the namespace-body ends: the scopes of the definition's own scope again
        if (!br.linkage) lk.after(br.outer);
        pos++;
        continue;
      }
      if (isKw("namespace")) {
        // [using.headers]/3: a header of the library is included outside of any declaration (no
        // diagnostic is required; the reference gives one): its namespace-definitions are at global scope
        bool impl = ts[pos].origin == pp::Origin::Impl;
        if (impl && (inC || lk.innermost().id.v != 0))
          return fail("a header of the standard library is included inside a declaration ([using.headers]/3)");
        if (!impl && isNamespaceAlias()) {
          // a namespace-alias-definition ([namespace.alias])
          pos++;
          if (!namespaceAlias()) return false;
          continue;
        }
        lookup::Mark outer = lk.mark();
        pos++;
        if (!namespaceDef(false, 1000)) return false;
        braces.push(Brace{false, outer});
        continue;
      }
      // an inline namespace-definition ([namespace.def.general]/4)
      if (isKw("inline") && isKw("namespace", pos + 1)) {
        lookup::Mark outer = lk.mark();
        pos += 2;
        if (!namespaceDef(true, 1000)) return false;
        braces.push(Brace{false, outer});
        continue;
      }
      // a using-directive at namespace scope ([namespace.udir]/2)
      if (isKw("using") && isKw("namespace", pos + 1)) {
        pos += 2;
        if (!usingDirective()) return false;
        continue;
      }
      if (isKw("extern") && pos + 1 < ts.n && ts[pos + 1].kind == TokKind::String) {
        const lex::StrLit& s = ts[pos + 1].strLit;
        if (!(s.kind == lex::CharKind::Ordinary && s.units.n == 2 && s.units[0] == 67))
          return fail("a language linkage other than \"C\" is not in the reference yet");
        pos += 2;
        if (isPunct("{")) {
          pos++;
          braces.push(Brace{true, lk.mark()});
          continue;
        }
        cLink = true;
        // [dcl.spec.general]/1, [dcl.inline]/1: `inline` (and `constexpr`) among the decl-specifiers
        specsFirst();
        bool lcx, linl;
        if (!takeSpecsDecl(false, lcx, linl)) return false;
        // [dcl.link]/8: a declaration directly contained in a linkage-specification has no
        // storage-class-specifier
        if (staticAt() != NONE)
          return fail("a declaration directly contained in a linkage-specification has a storage-class-specifier ([dcl.link]/8)");
        FunDef f{};
        f.line = ln;
        f.isInline = linl;
        if (!declSpecs(c, b) || !declarator(c, b, name, dc, t, unknown)) return false;
        // [dcl.link]/8: a variable so declared is treated as if declared `extern`, which the subset does not model
        if (!isPunct("(")) return fail("a variable declaration directly contained in a linkage-specification is not in the reference yet");
        f.isConstexpr = lcx;
        if (!expect("(")) return false;
        f.ret = t;
        f.retConst = topConst(dc, t);
        f.name = name;
        f.cLinkage = true;
        f.member = ClassId{};
        u32 psc;
        if (!notTypedef(name) || !params(f.paramsFrom, f.paramsN, true, &psc) || !funTail()) return false;
        f.prior = priorRef(name);
        f.id = declareId(name);
        f.ns = nsOf(lk.innermostNs());
        f.nsScope = lk.innermostNs().id.v;
        // S86: a deleted definition ([dcl.fct.def.delete]/1)
        int sb = freeSpecialBody();
        if (sb < 0) return false;
        if (sb == 1) {
          f.hasBody = true;
          f.deleted = true;
          f.delHas = delHas; f.delFrom = delFrom; f.delN = delN;
          f.bodyFrom = f.bodyN = 0;
        } else if (isPunct("{")) {
          // [dcl.link]/2: the declaration of a linkage-specification is a function definition too
          pos++;
          if (!body(psc, f.bodyFrom, f.bodyN)) return false;
          f.hasBody = true;
        } else if (!expect(";")) {
          return false;
        }
        ast.funs.push(f);
        ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
        continue;
      }
      if (isPunct(";")) {   // empty-declaration, [dcl.pre]
        pos++;
        continue;
      }
      // [class.union.anon]/2: an anonymous union in a namespace with external linkage uses `static`, not
      // `extern`; `extern` elsewhere is not in the reference yet
      if (isKw("extern") && isKw("union", pos + 1) && isPunct("{", pos + 2)) {
        if (lk.internalNs(lk.innermost().id)) return fail("'extern' is not in the reference yet");
        u32 at = pos;
        pos++;
        u32 d, pend;
        if (!classSpec(d, ClassId{}, Access::Public, pend)) return false;
        if (isPunct(";") && ast.classes[d].name.n == 0)
          return fail("an anonymous union at namespace scope must be static, not extern ([class.union.anon]/2)");
        pos = at;
        return fail("'extern' is not in the reference yet");
      }
      // S77: an attribute-specifier-seq of alignment-specifiers at the start of the declaration: of a simple-declaration, it
      // appertains to each entity its init-declarators declare ([dcl.pre]/1, /4); before an attribute-declaration's `;`, a
      // namespace-definition, a using-directive or a linkage-specification it appertains to no variable or class
      u32 leadF, leadN;
      if (!alignsAt(leadF, leadN)) return false;
      if (leadN && (isPunct(";") || isPunct("}") || isKw("namespace") || isKw("extern") || (isKw("inline") && isKw("namespace", pos + 1)) ||
                    (isKw("using") && isKw("namespace", pos + 1))))
        return fail(kLeadOther);
      // [dcl.stc]/4: `static` among the leading decl-specifiers of a declaration of a variable, a
      // function or an anonymous union; before anything that starts no type or qualified name (the
      // declarator-id of a constructor or destructor defined outside its class) it stays and stops
      bool stat;
      // [dcl.constexpr]/1, [dcl.inline]/1: `constexpr` and `inline` among the leading decl-specifiers of a
      // declaration of a variable or a function
      bool cx, inl;
      // [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name or a class-specifier
      specsFirst();
      // [dcl.constexpr]/2: `consteval` (S51)
      if (!immediateCheck()) return false;
      if (!takeSpecsDecl(true, cx, inl)) return false;
      if (!takeStaticDecl(true, stat)) return false;
      // a static_assert-declaration ([dcl.pre]/1)
      if (isKw("static_assert")) {
        if (leadN) return fail(kLeadOther);
        u32 sln = line();
        pos++;
        StaticAssertD a;
        if (!staticAssertDecl(sln, a)) return false;
        ast.asserts.push(a);
        TopDecl td{false, sln, 0, 0, 0};
        td.staticAssert = ast.asserts.n - 1;
        ast.top.push(td);
        continue;
      }
      if (laterDeclaration()) return false;
      bool isEnum = isKw("using") && isKw("enum", pos + 1);
      if (isEnum || isUsingDeclaration()) {
        if (leadN) return fail(kLeadOther);
        // a using-declaration ([namespace.udecl]), each using-declarator a declaration; a
        // using-enum-declaration ([enum.udecl], [dcl.pre]/1), each of its using-declarators one
        pos += isEnum ? 2 : 1;
        Vec<u32> us;
        bool good = isEnum ? usingEnumDeclaration(us) : usingDeclaration(us);
        for (u32 i = 0; good && i < us.n; i++) {
          TopDecl td{false, ln, 0, 0, 0};
          td.usingD = us[i];
          ast.top.push(td);
        }
        free(us.p);
        if (!good) return false;
        continue;
      }
      // [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration
      bool tdef, lc;
      typedefFirst();
      leading(tdef, lc);
      if (!tdef && (isKw("typedef") || isKw("using"))) {
        if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1, /2)");
        // a type alias ([dcl.typedef])
        if (!aliasDecl()) return false;
        continue;
      }
      if (startsClassDef() || (tdef && startsUnnamedBase(pos))) {
        if (isClassFwd()) {
          if (stat) return fail(kStaticNoDeclarator);
          if (cx || inl) return fail(cx ? kConstexprNotVariable : kInlineNotVariable);
          if (leadN) return fail(kLeadNoDeclarator);
          Str name;
          ClassId id;
          u32 alF, alN;
          if (!classFwd(name, id, alF, alN)) return false;
          // S77: one with alignment-specifiers is in the tree, for [dcl.align]/6 (TopDecl.classFwd)
          if (alN) {
            TopDecl td{false, ln, 0, 0, 0};
            td.fwdClass = id;
            td.alignsFrom = alF;
            td.alignsN = alN;
            ast.top.push(td);
          }
          continue;
        }
        u32 d, pend;
        if (!classSpec(d, ClassId{}, Access::Public, pend)) return false;
        TopDecl td{false, ln, 0, 0, 0};
        td.classDef = d;
        ast.top.push(td);
        if (!trailingConst(lc, c)) return false;
        if (!definedSpecChecks(cx, inl, ast.classes[d].isUnion && ast.classes[d].name.n == 0, tdef)) return false;
        if (tdef || isKw("typedef")) {
          if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1)");
          bool h;
          Str n;
          u32 l;
          if (!typedefDefinition(ClassId{}, Access::Public, Str(), tdef, c, types.classT(ast.classes[d].id), ast.classes[d].name.n == 0,
                                 h, n, l))
            return false;
          ast.classes[d].hasLink = h;
          ast.classes[d].linkName = n;
          ast.classes[d].linkLine = l;
          continue;
        }
        // [dcl.type.cv]/1: `const` needs a declarator
        if (c && isPunct(";")) return fail(kCvNoDeclarator);
        if (isPunct(";") && leadN) return fail(kLeadNoDeclarator);
        // [dcl.pre]/6: a declaration without declarators introduces a name; [class.union.anon]/2:
        // an anonymous union in a namespace with external linkage is static
        if (isPunct(";") && ast.classes[d].name.n == 0) {
          // [class.union.anon]/2: static in a namespace with external linkage; one of a namespace
          // with internal linkage ([basic.link]/4) need not be. It is a namespace-scope anonymous
          // union variable, its members' names bound in the namespace scope (/1)
          if (ast.classes[d].isUnion && (stat || lk.internalNs(lk.innermost().id))) {
            VarDecl v;
            if (!anonUnionVar(ast.classes[d], stat, v)) return false;
            pos++;
            u32 from = ast.decls.n;
            ast.decls.push(v);
            ast.top.push(TopDecl{false, ln, 0, from, 1});
            continue;
          }
          if (ast.classes[d].isUnion) return fail("an anonymous union at namespace scope must be static");
          return fail(stat ? kStaticNoDeclarator : "a declaration of an unnamed class that declares nothing");
        }
        if (isPunct(";")) {
          if (stat) return fail(kStaticNoDeclarator);
          pos++;
          continue;
        }
        u32 from, n;
        if (!initDeclarators(c, types.classT(ast.classes[d].id), false, Str(), false, 0, false, from, n)) return false;
        withSpecs(from, n, stat, cx, inl);
        withAligns(from, n, leadF, leadN);
        ast.top.push(TopDecl{false, ln, 0, from, n});
        continue;
      }
      if (startsEnumDef()) {
        u32 d;
        if (!enumSpec(d)) return false;
        TopDecl td{false, ln, 0, 0, 0};
        td.enumDef = d;
        ast.top.push(td);
        if (!trailingConst(lc, c)) return false;
        if (!definedSpecChecks(cx, inl, false, tdef)) return false;
        if (tdef || isKw("typedef")) {
          if (leadN) return alignNotHere("a typedef-name ([dcl.typedef]/1)");
          bool h;
          Str n;
          u32 l;
          if (!typedefDefinition(ClassId{}, Access::Public, Str(), tdef, c, types.enumT(ast.enums[d].id), ast.enums[d].name.n == 0, h, n, l))
            return false;
          ast.enums[d].hasLink = h;
          ast.enums[d].linkName = n;
          continue;
        }
        // [dcl.type.cv]/1: `const` needs a declarator
        if (c && isPunct(";")) return fail(kCvNoDeclarator);
        if (isPunct(";") && leadN) return fail(kLeadNoDeclarator);
        if (isPunct(";") && ast.enums[d].name.n == 0 && ast.enums[d].n == 0)
          return fail("a declaration that declares nothing");   // [dcl.pre]/6
        if (isPunct(";") && stat) return fail(kStaticNoDeclarator);
        if (isPunct(";")) {
          pos++;
          continue;
        }
        u32 from, n;
        if (!initDeclarators(c, types.enumT(ast.enums[d].id), false, Str(), false, 0, false, from, n)) return false;
        withSpecs(from, n, stat, cx, inl);
        withAligns(from, n, leadF, leadN);
        ast.top.push(TopDecl{false, ln, 0, from, n});
        continue;
      }
      {
        // the declarator-id of a constructor or destructor defined outside its class: a
        // nested-name-specifier and the class's injected-class-name ([class.mfct]/2, [class.qual]/2)
        Nested cls;
        u32 rest;
        bool saved = lk.any;
        lk.any = true;
        int r = nestedName(pos, cls, rest, false);
        lk.any = saved;
        ClassId id = r == 1 ? cls.cls(types) : ClassId{};
        if (id.v != NONE && isPunct("~", rest) && isIdent(rest + 1) && isPunct("(", rest + 2) && isPunct(")", rest + 3) &&
            lk.classify(Lookup::Own, ts[rest + 1].text, id).injected) {
          if (notEnclosing(id)) return fail(kEnclosingMsg);
          if (stat) return fail(kStaticMemberOutside);
          if (leadN) return alignNotHere("a function");
          // a destructor defined outside its class ([class.mfct]/2)
          FunDef f{};
          f.line = ln;
          f.isConstexpr = cx;
          f.ret = types.basic(Basic::Void);
          f.name = ts[rest + 1].text;
          f.member = id;
          f.dtor = true;
          f.paramsFrom = ast.params.n;
          pos = rest + 4;
          // S86: explicitly defaulted ([dcl.fct.def.default]/1) or deleted ([dcl.fct.def.delete]/1) here, a definition without
          // a compound-statement, so without a block scope
          int sb = specialBody(f.defaulted, f.deleted);
          if (sb < 0) return false;
          if (sb == 0 && isKw("try")) return fail("a function-try-block is not in the reference yet");
          lookup::Mark mark = lk.mark();
          lk.inClass(id);
          if (sb == 1) f.bodyFrom = f.bodyN = 0;
          else if (!expect("{") || !body(NONE, f.bodyFrom, f.bodyN)) return false;
          lk.after(mark);
          f.hasBody = true;
          ast.funs.push(f);
          ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
          continue;
        }
        if (id.v != NONE && isIdent(rest) && isPunct("(", rest + 1) && lk.classify(Lookup::Own, ts[rest].text, id).injected) {
          if (notEnclosing(id)) return fail(kEnclosingMsg);
          if (stat) return fail(kStaticMemberOutside);
          if (leadN) return alignNotHere("a function");
          // a constructor defined outside its class ([class.mfct]/2), without a return type
          FunDef f{};
          f.line = ln;
          f.isConstexpr = cx;
          f.ret = types.basic(Basic::Void);
          f.name = ts[rest].text;
          f.member = id;
          f.ctor = true;
          pos = rest + 2;
          lookup::Mark mark = lk.mark();
          lk.inClass(id);
          MethodDef m{};
          if (!params(f.paramsFrom, f.paramsN, false, &m.paramScope)) return false;
          // S86: explicitly defaulted or deleted here
          int sb = specialBody(f.defaulted, f.deleted);
          if (sb < 0) return false;
          if (sb == 1) {
            lk.after(mark);
            f.hasBody = true;
            f.bodyFrom = f.bodyN = 0;
            f.memInitsFrom = f.memInitsN = 0;
            ast.funs.push(f);
            ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
            continue;
          }
          if (isKw("try")) return fail("a function-try-block is not in the reference yet");
          m.paramsFrom = f.paramsFrom;
          m.paramsN = f.paramsN;
          u32 start = pos;
          if (!skipCtorBody()) return false;
          u32 after = pos;
          pos = start;
          if (!ctorBody(m)) return false;
          pos = after;
          lk.after(mark);
          f.hasBody = true;
          f.bodyFrom = m.bodyFrom;
          f.bodyN = m.bodyN;
          f.memInitsFrom = m.memInitsFrom;
          f.memInitsN = m.memInitsN;
          ast.funs.push(f);
          ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
          continue;
        }
      }
      // names in the decl-specifier-seq and the declarator before the declarator-id have their
      // access checked as part of the declaration of the entity, a member if the declarator-id is
      // qualified ([class.access.general]/5): they are parsed first without access checks
      u32 start = pos;
      lk.any = true;
      if (!declSpecs(c, b)) { lk.any = false; return false; }
      u32 afterSpecs = pos;
      bool qc = c;
      TypeId qt = b;
      Nested cls;
      ptrOps(qc, qt);
      u32 qpos = pos, rest;
      int qr = nestedName(pos, cls, rest, false);
      lk.any = false;
      ClassId member = qr == 1 ? cls.cls(types) : ClassId{};
      if (member.v != NONE && notEnclosing(member)) return fail(kEnclosingMsg);
      if (qr == 1 && cls.isNs) {
        // a declarator-id `N::name` redeclares a member of namespace N outside it ([dcl.meaning.general]/3)
        if (!isIdent(rest)) {
          pos = rest;
          return fail("expected the name of a member of the namespace");
        }
        if (!lk.encloses(cls.sc.id))
          return fail("the declaration is in a scope that does not contain the namespace its qualified name nominates ([expr.prim.id.qual]/3)");
        Str m = ts[rest].text;
        // [dcl.meaning.general]/3: the terminal name is not looked up; the declarator corresponds to
        // declarations nominable in the namespace, of its scope or of an element of its inline
        // namespace set ([basic.scope.scope]/7), among which semantic analysis finds the function by
        // its key
        Found prior = lk.classify(Lookup::Nominable, m, ClassId{}, cls.sc.id);
        // [I] the target scope, for the scope chain: that of the first nominable declaration found
        lookup::Scope tsc = lk.targetScope(prior, cls.sc);
        pos = rest + 1;
        if (!isPunct("(")) {
          // a variable of the subset's namespace scope is declared by its definition (an extern
          // declaration is not in the reference yet), so a definition by a qualified name redeclares
          // no variable that is not defined
          char msg[400];
          snprintf(msg, sizeof msg,
                   "the definition of '%.*s' by a qualified name redeclares no declaration of a variable that is not a definition in the namespace ([dcl.meaning.general]/3, [basic.def.odr]/1)",
                   (int)m.n, m.p);
          return fail(msg);
        }
        if (leadN) return alignNotHere("a function");
        pos++;
        // [basic.scope.namespace]/1: after the declarator-id, in the scope of the target namespace
        // and of those enclosing it
        lookup::Mark mark = lk.mark();
        lk.inNamespace(tsc.id);
        FunDef f{};
        f.line = ln;
        f.isConstexpr = cx;
        f.ret = qt;
        f.retConst = topConst(qc, qt);
        f.name = m;
        f.member = ClassId{};
        f.cLinkage = inC;
        u32 psc;
        if (!params(f.paramsFrom, f.paramsN, true, &psc) || !funTail()) return false;
        if (isPunct(";")) return fail("a redeclaration by a qualified name that is not a definition is not in the reference yet");
        // S86: a deleted definition ([dcl.fct.def.delete]/1), which redeclares the function (/4 in semantic analysis)
        int sb = freeSpecialBody();
        if (sb < 0) return false;
        if (sb == 1) {
          f.deleted = true;
          f.delHas = delHas; f.delFrom = delFrom; f.delN = delN;
          f.bodyFrom = f.bodyN = 0;
        } else if (!expect("{") || !body(psc, f.bodyFrom, f.bodyN)) {
          return false;
        }
        lk.after(mark);
        f.hasBody = true;
        f.prior = refOf(prior, m);
        f.ns = nsOf(cls.sc);
        f.nsScope = cls.sc.id.v;
        f.qualified = true;
        f.isStatic = stat;
        f.isInline = inl;
        ast.funs.push(f);
        ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
        continue;
      }
      {
        lookup::Mark mark = lk.mark();
        if (member.v != NONE) lk.accessOf(member);
        pos = start;
        bool c2;
        TypeId b2;
        bool ok = declSpecs(c2, b2);
        if (ok) ptrOps(c2, b2);
        bool same = pos == qpos;
        lk.after(mark);
        if (!ok) return false;
        if (!same) { pos = qpos; return fail("a private or protected member is named here"); }
      }
      if (member.v != NONE) {
        if (stat) return fail(kStaticMemberOutside);
        pos = rest;
        bool opAssign = isKw("operator") && isPunct("=", pos + 1) && isPunct("(", pos + 2);
        if (isIdent(pos) && !isPunct("(", pos + 1)) {
          // `T C::name` not followed by `(`: the definition of a static data member at namespace
          // scope; its initializer is in the scope of the class ([class.static.data]/3)
          Str mname = ts[pos].text;
          pos++;
          // S77: the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1)
          u32 alF, alN;
          if (!alignsAt(alF, alN)) return false;
          TypeId before = qt;
          if (!arraySuffix(qc, qt)) return false;
          if (isKw("alignas")) return alignNotHere("the array type of an array declarator ([dcl.array]/3)");
          bool mc = qt != before ? false : qc;
          lookup::Mark mark = lk.mark();
          lk.inClass(member);
          u32 from, n;
          if (!initDeclarators(qc, qt, true, mname, mc, qt, false, from, n, alF, alN)) return false;
          lk.after(mark);
          if (n != 1) return fail("a definition of a static data member with other declarators is not in the reference yet");
          ast.decls[from].member = member;
          // it declares the member again, which it does not conflict with ([class.static.data]/3)
          ast.decls[from].prior = NONE;
          withSpecs(from, n, false, cx, inl);
          withAligns(from, n, leadF, leadN);
          ast.top.push(TopDecl{false, ln, 0, from, n});
          continue;
        }
        if (!opAssign && isKw("operator"))
          return fail("an operator function other than the assignment operator, or a conversion function, is not in the reference yet");
        if (!opAssign && !isIdent(pos)) return fail("expected the name of a member");
        if (leadN) return alignNotHere("a function");
        // the definition of a member function ([class.mfct]/2); after the declarator-id the
        // names of the class scope are found ([basic.scope.class]/1)
        FunDef f{};
        f.line = ln;
        f.isConstexpr = cx;
        f.ret = qt;
        f.retConst = topConst(qc, qt);
        f.name = opAssign ? Str("operator=") : ts[pos].text;
        f.member = member;
        pos += opAssign ? 3 : 2;
        lookup::Mark mark = lk.mark();
        lk.inClass(member);
        u32 psc;
        if (!params(f.paramsFrom, f.paramsN, false, &psc) || !cvQualifiers(f.c, f.rq)) return false;
        // [class.mem.general]/9: a redeclaration outside the class is a definition
        if (isPunct(";")) return fail("a member function is redeclared outside its class only by its definition");
        // S86: explicitly defaulted or deleted here
        int sb = specialBody(f.defaulted, f.deleted);
        if (sb < 0) return false;
        if (sb == 0 && isKw("try")) return fail("a function-try-block is not in the reference yet");
        if (sb == 1) f.bodyFrom = f.bodyN = 0;
        else if (!expect("{") || !body(psc, f.bodyFrom, f.bodyN)) return false;
        lk.after(mark);
        f.hasBody = true;
        f.isInline = inl;
        ast.funs.push(f);
        ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
        continue;
      }
      pos = afterSpecs;
      u32 alF, alN;
      if (!declaratorA(c, b, name, dc, t, unknown, alF, alN, true)) return false;
      // [dcl.ambig.res]/1: a parenthesized list that cannot be a parameter-declaration-clause is
      // an initializer
      bool function = isPunct("(") && (couldBeParams(pos + 1));
      if (isPunct("(") && unknown) return fail("a function cannot return an array");  // [dcl.fct]
      if (function) {
        if (leadN || alN) return alignNotHere("a function");
        // [basic.start.main]/3: a program that declares main constexpr is ill-formed
        if (cx && name == Str("main") && nsOf(lk.innermostNs()).v == NONE) return fail("'main' is declared constexpr ([basic.start.main]/3)");
        pos++;
        FunDef f{};
        f.line = ln;
        f.isConstexpr = cx;
        f.ret = t;
        f.retConst = topConst(dc, t);
        f.name = name;
        f.cLinkage = inC;
        f.member = ClassId{};
        u32 psc;
        if (!notTypedef(name) || !params(f.paramsFrom, f.paramsN, true, &psc)) return false;
        // S62: `noexcept` of the implementation's <new> (implNoexcept)
        f.noexcept_ = implNoexcept();
        takeJumps();   // S93
        if (!funTail()) return false;
        // [basic.start.main]/3: a program that defines main as deleted is ill-formed (S86)
        if (name == Str("main") && nsOf(lk.innermostNs()).v == NONE && isPunct("=") && isKw("delete", pos + 1))
          return fail("'main' is defined as deleted ([basic.start.main]/3)");
        // [basic.scope.pdecl]/1: the function's name is declared after its declarator
        f.prior = priorRef(name);
        f.id = declareId(name);
        f.ns = nsOf(lk.innermostNs());
        f.nsScope = lk.innermostNs().id.v;
        f.isStatic = stat;
        f.isInline = inl;
        // S86: a deleted definition ([dcl.fct.def.delete]/1)
        int sb = freeSpecialBody();
        if (sb < 0) return false;
        if (sb == 1) {
          f.hasBody = true;
          f.deleted = true;
          f.delHas = delHas; f.delFrom = delFrom; f.delN = delN;
          f.bodyFrom = f.bodyN = 0;
        } else if (isPunct(";")) {
          pos++;
        } else {
          // the body is in the function parameter scope
          if (!expect("{") || !body(psc, f.bodyFrom, f.bodyN)) return false;
          f.hasBody = true;
        }
        ast.funs.push(f);
        ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
      } else if (types[t].kind == TyKind::Func) {
        // S93, [dcl.fct]/19: a function declared through a typedef-name of function type (`F f;`), its parameters unnamed,
        // no function parameter scope (Parser.lean)
        if (leadN || alN) return alignNotHere("a function");
        if (isPunct("{")) return fail(kFnTypedefDefinition);
        if (isPunct("=") || isPunct("(")) return fail(kFnTypedefInit);
        if (types[t].c != inC) return fail(kFnTypedefLinkage);
        if (cx && name == Str("main") && nsOf(lk.innermostNs()).v == NONE) return fail("'main' is declared constexpr ([basic.start.main]/3)");
        if (!notTypedef(name)) return false;
        if (isPunct(",")) return fail("a declaration of a function through a typedef-name with other declarators is not in the reference yet");
        if (!expect(";")) return false;
        FunDef f{};
        f.line = ln;
        f.isConstexpr = cx;
        f.ret = types[t].inner;
        f.name = name;
        f.cLinkage = inC;
        f.member = ClassId{};
        fnTypeParams(t, f.paramsFrom, f.paramsN);
        f.prior = priorRef(name);
        f.id = declareId(name);
        f.ns = nsOf(lk.innermostNs());
        f.nsScope = lk.innermostNs().id.v;
        f.isStatic = stat;
        f.isInline = inl;
        ast.funs.push(f);
        ast.top.push(TopDecl{true, ln, ast.funs.n - 1, 0, 0});
      } else {
        u32 from, n;
        if (!initDeclarators(c, b, true, name, dc, t, unknown, from, n, alF, alN)) return false;
        withSpecs(from, n, stat, cx, inl);
        withAligns(from, n, leadF, leadN);
        ast.top.push(TopDecl{false, ln, 0, from, n});
      }
    }
    if (!diag.ok) return false;   // the analysis of a declaration failed
    if (braces.n > 0 && braces[braces.n - 1].linkage) return fail("expected '}' to close the linkage-specification");
    if (braces.n > 0) {
      diag.ok = false;
      snprintf(diag.msg, sizeof diag.msg, "expected '}' to close the namespace-body");
      return false;
    }
    return true;
  }
};

}  // namespace

bool parse(const Vec<lex::Token>& toks, Types& types, Ast& ast, Diag& diag, DeclSink* sink, const LookupOptions* opts,
           u32 programN) {
  Parser p(toks, types, ast, diag);
  p.sink = sink;
  if (opts) p.lk.check = opts->check;
  // the program's tokens only: the parser never sees the library's unit while it parses the program
  if (programN < toks.n) p.ts.n = programN;
  bool ok = p.translationUnit();
  // [expr.dynamic.cast]/10: the library's unit of <typeinfo>, after the program's last declaration, if a
  // dynamic_cast to a reference type needs std::bad_cast and the unit has not included it
  // (translateWithLog in Translate.lean)
  if (ok && programN < toks.n && sink && sink->needsLibrary()) {
    p.ts.n = toks.n;
    ok = p.translationUnit();
    if (!ok) {
      char m[sizeof diag.msg];
      snprintf(m, sizeof m, "the implementation's <typeinfo>, added to the translation unit for the std::bad_cast a dynamic_cast to a reference type throws, is not in the reference yet with this program: %s", diag.msg);
      memcpy(diag.msg, m, sizeof m);
    }
  }
  if (ok && sink) ok = sink->end();
  // the log in its text form, then the tables of classes and enumerations
  if (ok && opts && opts->events) p.lk.printLog(opts->events);
  return ok;
}

}  // namespace lang
