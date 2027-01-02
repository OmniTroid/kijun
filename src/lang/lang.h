#pragma once
#include "../dialect.h"
#include "../policy.h"
#include "../lex/token.h"
#include "ids.h"

// The language subset: syntax, semantic analysis and the abstract machine. Mirrors
// formal/Cxx/Syntax, formal/Cxx/Sema and formal/Cxx/Eval.
namespace lang {

// Fundamental types, [basic.fundamental].
enum class Basic : u8 {
  Void, Bool, Char, SChar, UChar, Short, UShort, Int, UInt, Long, ULong, LLong, ULLong,
  WChar, Char8, Char16, Char32, Float, Double, LongDouble, NullptrT
};

enum class TyKind : u8 { Basic, Ptr, Array, Ref, Enum, Func, Class, MemPtr };

// Types live in one table and are interned, so type identity is id equality.
struct Type {
  TyKind kind;
  Basic basic;
  bool c;      // const qualification of the pointee, element or referent
  u32 inner;   // pointee, element, referent or return type
  u32 bound;   // Array: the bound; Ref: 1 for an rvalue reference ([dcl.ref]/2, S90; Ty.ref's last field in Ast.lean)
  lookup::ClassId cls{};   // Class: the class; MemPtr: the class of the member ([class.pre]/1)
  lookup::EnumId enm{};  // Enum: the enumeration ([dcl.enum]/5)
  // S92, Func: the parameter-type-list after [dcl.fct]/5's adjustments, `psN` types from `ps` in Types::params; `c` is
  // C language linkage ([dcl.link]/1: "Two function types with different language linkages are distinct types"; the
  // last field of Ty.func in Ast.lean)
  u32 ps = 0, psN = 0;
};
using TypeId = u32;

struct Types {
  Vec<Type> v;
  Vec<TypeId> params;   // S92: the parameter types of function types (Type::ps, Type::psN)
  bool sameParams(const Type& a, const Type& b) const {
    if (a.psN != b.psN) return false;
    for (u32 k = 0; k < a.psN; k++) if (params[a.ps + k] != params[b.ps + k]) return false;
    return true;
  }
  TypeId intern(Type t) {
    for (u32 i = 0; i < v.n; i++) {
      const Type& o = v[i];
      if (o.kind == t.kind && o.basic == t.basic && o.c == t.c && o.inner == t.inner && o.bound == t.bound &&
          o.cls == t.cls && o.enm == t.enm && sameParams(o, t))
        return i;
    }
    v.push(t);
    return v.n - 1;
  }
  TypeId basic(Basic b) { return intern(Type{TyKind::Basic, b, false, 0, 0, {}, {}}); }
  TypeId ptr(bool c, TypeId t) { return intern(Type{TyKind::Ptr, Basic::Void, c, t, 0, {}, {}}); }
  TypeId array(bool c, TypeId t, u32 n) { return intern(Type{TyKind::Array, Basic::Void, c, t, n, {}, {}}); }
  // An enumeration, [dcl.enum]/5.
  TypeId enumT(lookup::EnumId id) { return intern(Type{TyKind::Enum, Basic::Void, false, 0, 0, {}, id}); }
  // Pointer to a data member of class `cls`, of a possibly const-qualified type ([dcl.mptr]).
  TypeId memPtr(lookup::ClassId cls, bool c, TypeId t) { return intern(Type{TyKind::MemPtr, Basic::Void, c, t, 0, cls, {}}); }
  // A class, [class.pre]/1.
  TypeId classT(lookup::ClassId id) { return intern(Type{TyKind::Class, Basic::Void, false, 0, 0, id, {}}); }
  // Reference, [dcl.ref]: an lvalue reference, or with `rv` an rvalue reference ([dcl.ref]/2: distinct types).
  TypeId ref(bool c, TypeId t, bool rv = false) { return intern(Type{TyKind::Ref, Basic::Void, c, t, rv ? 1u : 0u, {}, {}}); }
  bool isRvalueRef(TypeId i) const { return v[i].kind == TyKind::Ref && v[i].bound == 1; }
  // A function type ([dcl.fct]/1) returning `r` with the parameter types `ps` (`n` of them, after [dcl.fct]/5's
  // adjustments) and C language linkage if `cl` ([dcl.link]/1; S92, Ty.func in Ast.lean); S93: `rc` (in `bound`) if the return
  // type is const-qualified ([dcl.fct]/1: part of the function type).
  TypeId func(TypeId r, const TypeId* ps = nullptr, u32 n = 0, bool cl = false, bool rc = false) {
    Type t{TyKind::Func, Basic::Void, cl, r, rc ? 1u : 0u, {}, {}};
    t.psN = n;
    TypeId tmp[64];
    if (n > 64) n = 64;
    for (u32 k = 0; k < n; k++) tmp[k] = ps[k];   // `ps` may point into `params`, which push may move
    t.psN = n;
    u32 mark = params.n;
    t.ps = mark;
    for (u32 k = 0; k < n; k++) params.push(tmp[k]);
    u32 before = v.n;
    TypeId id = intern(t);
    if (v.n == before) params.n = mark;   // found: the pushed parameters are not needed
    return id;
  }
  TypeId param(TypeId f, u32 k) const { return params[v[f].ps + k]; }
  const Type& operator[](TypeId i) const { return v[i]; }
  bool isBasic(TypeId i, Basic b) const { return v[i].kind == TyKind::Basic && v[i].basic == b; }
};

// ---- syntax --------------------------------------------------------------------------

enum class EKind : u8 {
  Int, Char, Bool, Nullptr, Float, String, Ident, Unary, Postfix, Binary, Assign, Cond, Call, Index,
  Cast, SizeofExpr, SizeofType, Comma,
  Qual,  // `E::name`, a qualified-id naming an enumerator of the enumeration `ty`, whose
         // nested-name-specifier the parser has resolved ([expr.prim.id.qual])
  Member,       // `a.member` or, with `boolean`, `a->member` ([expr.ref])
  AlignofType,  // alignof ( type-id ), [expr.alignof]
  BraceCast,    // `T{...}` ([expr.type.conv]/2): `ty`, and the list in `a` (an id in `inits`)
  ValueInit,    // `T()` ([expr.type.conv]/2)
  Braced,       // a braced-init-list as an argument, operand of return or right of `=`: `a`
  MemberName,   // `C::m` with C a class (`ty`): `member`; `boolean` if parenthesized
                // ([expr.unary.op]/4)
  This,         // the keyword `this`, [expr.prim.this]
  CtorCall,     // `T(e1, e2, ...)` with two or more initializer-clauses ([expr.type.conv]/2): `ty`,
                // and the clauses as a list in `a` (an id in `inits`)
  MemberQ,      // `a.C::member` or, with `boolean`, `a->C::member`: member access by a qualified-id
                // whose nested-name-specifier designates the class `ty` ([expr.ref])
  DynamicCast,  // `dynamic_cast < ty > ( a )` ([expr.dynamic.cast]; CastKind.dynamic)
  ConstCast,    // `const_cast < ty > ( a )` ([expr.const.cast]; CastKind.const)
  TypeidType,   // `typeid ( ty )` ([expr.typeid]/6)
  TypeidExpr,   // `typeid ( a )` ([expr.typeid]/3 to /5), the parentheses of `a` dropped
  Throw,        // throw-expression ([expr.throw]): `throw a`, or `throw` without an operand (`a` NONE)
  DtorName      // S61: `a.~member`, `a.N::~member`, with `boolean` through `->` (Expr.dtorName in Ast.lean): the type `N`
                // nominates in `ty` if `hasQ`, the type the parser's lookups of `member` found in `dtorF` if `hasF`, and
                // whether `member` is member-qualified (`dtorMq`)
  ,
  NewE          // S62: a new-expression (Expr.newE in Ast.lean): `::` before `new` in `boolean`; the new-placement's expressions
                // in `args` (`argsFrom`, `argsN`) if `newPlace`; the allocated type `ty` with its top-level const `tyConst`; the
                // new-initializer in `b`, a list in `inits` (NONE if omitted), parenthesized if `newParen`; the point `newPoint`
  ,
  DeleteE       // S63: a single-object delete expression (Expr.deleteE in Ast.lean): `::` before `delete` in `boolean`, the
                // operand `a`, the point `newPoint`; S64: an array delete expression with `newArr` (Expr.deleteArr)
  ,
  AllocFn       // S67: the operator-function-id of a global allocation or deallocation function (Expr.allocFn in Ast.lean):
                // its name in `op` ("operator new", "operator new[]", "operator delete", "operator delete[]"), unqualified or
                // after `::`, the point `newPoint`
};

struct Expr {
  EKind kind;
  u32 line;
  Str op;            // operator spelling or identifier
  Str member;        // Qual: the enumerator's name; Member: the member's name
  u32 a, b, c;       // operands
  u32 argsFrom, argsN;
  u32 tok;           // literal: index of its token
  bool boolean;      // Member: `->`; MemberName: parenthesized; Cast: the static_cast notation
  bool tyConst;      // cast or sizeof: the named type
  TypeId ty;
  u32 ref = 0xffffffffu;   // Ident: what its lookup found, an index in `refs`
  TypeId dtorF = 0;        // DtorName (S61)
  bool hasQ = false, hasF = false, dtorMq = false;
  bool newPlace = false, newParen = false;   // NewE (S62)
  // S64: an array new-expression (Expr.newArr in Ast.lean), its element type `ty` and its first bound's expression in `c`
  // (NONE for an array of unknown bound), the bound of the parenthesized nofun-type-id if `newTypeIdForm`; with DeleteE, an
  // array delete expression (Expr.deleteArr)
  bool newArr = false, newTypeIdForm = false;
  u32 newPoint = 0;
};
// What the parser's name lookup answered for a name ([basic.lookup], classify; MODEL.md 14): the
// declarations it found, the IDs of their events, latest first (the lookup set,
// [basic.lookup.general]/3), in `ids`; for a member found by a search in the scope of a class, the
// naming class ([class.access.base]/5); and `parent` for one found by the innermost lookup in the
// parent scope of a guarded scope ([basic.scope.block]/2). Mirrors Ref in Ast.lean.
// `qualified` for the terminal name of a qualified-id whose nested-name-specifier designates a
// namespace, found by qualified lookup in it ([namespace.qual]/1), and `paren` for an
// unqualified-id in parentheses: neither is the unqualified-id of a postfix-expression that
// argument-dependent lookup applies to ([basic.lookup.argdep]/1). `point`: where the name appears,
// the length of the log there, from which argument-dependent lookup searches (/4).
struct Ref {
  u32 from = 0, n = 0;
  lookup::ClassId naming{};
  bool parent = false;
  bool qualified = false;
  bool paren = false;
  u32 point = 0;
  // For the lookup of the declarations a new declaration corresponds to (lookup::Lookup::Innermost):
  // the declarations named by the using-declarators of the innermost scope, which it must not
  // potentially conflict with ([namespace.udecl]/10), `viaN` event IDs from `viaFrom` in `ids`.
  u32 viaFrom = 0, viaN = 0;
  // For a member found by a search in the scope of a class, where its lookup set was found
  // (lookup::Found::hpool): `homesN` records from `homesFrom` in `homes` (Ref.homes in Ast.lean).
  u32 homesFrom = 0, homesN = 0;
};

enum class SKind : u8 {
  Expr, Decl, Block, If, While, Do, For, Return, Break, Continue, Switch, Case, Default,
  Enum,   // an enum-specifier: `e` is its index in `enums`
  Seq,    // several statements in the enclosing scope, in `lists`
  Class,  // a class-specifier: `e` is its index in `classes`
  ClassFwd,  // `class-key identifier ;`
  // try-block ([except.pre]/1): its compound-statement, a block of its own, in `lists` (listFrom, listN),
  // and its handlers in `handlers` (from s1, s2 of them)
  Try,
  // A function declaration at block scope ([dcl.meaning.general]/3): `e` is its index in `funs`,
  // with its line, return type, name, parameters, the event that binds its name in the block
  // scope, what the innermost lookup found before it, and the innermost enclosing namespace, to
  // which the function belongs (`ns`, NONE for the global namespace)
  FunDecl,
  // A using-declaration at block scope, one using-declarator ([namespace.udecl]/1, footnote: one with
  // several is a sequence of using-declarations): `e` is its index in `usings`; it declares a name
  // and does nothing at run time
  Using,
  // A static_assert-declaration at block scope ([dcl.pre]/1): `e` is its index in `asserts`
  StaticAssert
};

// Access to a member, [class.access].
enum class Access : u8 { Public, Protected, Private };
// A non-static data member declaration ([class.mem.general]), with its default member
// initializer if it has one: `init`, an id in `inits` or NONE; `direct` if it is a braced
// list ([class.mem.general]/12).
struct MemberDecl {
  Str name;
  bool c;
  TypeId ty;
  Access access;
  u32 line;
  u32 init;
  bool direct;
  // A static data member ([class.static.data]), and declared `inline`. Its initializer is
  // parsed where it appears: it is not a complete-class context ([class.mem.general]/10).
  bool isStatic = false, isInline = false;
  // Declared `constexpr` ([dcl.constexpr]/1): a static data member, implicitly inline.
  bool isConstexpr = false;
  // Its position among the class's data members, static ones and unnamed bit-fields included,
  // in declaration order.
  u32 order = 0;
  // A bit-field ([class.bit]/1): the expression of its width, else NONE. An unnamed bit-field
  // has an empty name and is not a member (/2).
  u32 width = 0xffffffffu;
  // An anonymous union member ([class.union.anon]/1), with an empty name: its type is the
  // unnamed union, whose members are named as members of the class.
  bool anon = false;
  // The base class subobject ([class.derived.general]/2), with an empty name, which semantic
  // analysis places first among the class's subobjects.
  bool base = false;
  bool virt = false;   // that of a virtual base class ([class.mi]/4)
  // The event that declares it as a member ([class.mem.general]/3), NONE without a name; for an
  // anonymous union member, the events that declare its members' names in the class, in `ids`.
  u32 id = 0xffffffffu;
  u32 anonFrom = 0, anonN = 0;
  // The point at which its default member initializer was parsed (MODEL.md 2.4).
  u32 initPoint = 0;
  // S77: the alignment-specifiers appertaining to it ([dcl.align]/1; MemberDecl.aligns in Ast.lean), in `aligns`.
  u32 alignsFrom = 0, alignsN = 0;
};
// A non-static member function declared in its class ([class.mfct]): its declarator, the
// cv-qualifier-seq (`c`, [class.mfct.non.static]/2), and the body when the declaration is a
// definition. The body is parsed at the end of the class, a complete-class context
// ([class.mem.general]/11).
struct MethodDef {
  Str name;
  TypeId ret;
  bool retConst = false;     // its return type is const-qualified (FunDef::retConst)
  u32 paramsFrom, paramsN;   // in `params`
  bool c;
  Access access;
  bool hasBody;
  u32 bodyFrom, bodyN;       // statement ids in `lists`
  u32 line;
  bool ctor;                 // a constructor ([class.ctor.general]/1), named by its class
  bool explicit_;            // [class.conv.ctor]/2
  bool deleted, defaulted;   // `= delete`, `= default` on this, the first declaration
  // S89 (MethodDef.deleteText): the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas`
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
  u32 memInitsFrom, memInitsN;   // the ctor-initializer ([class.base.init]/1), in `memInits`
  bool dtor;                 // a destructor ([class.dtor]/1)
  bool isStatic;             // a static member function ([class.static.mfct])
  int rq = -1;               // the ref-qualifier ([dcl.fct]/1): 0 for `&`, 1 for `&&`, -1 for none
  u32 id = 0xffffffffu;      // the event that declares it as a member; NONE for a constructor or destructor
  u32 bodyPoint = 0;         // the point at which its body was parsed (MODEL.md 2.4)
  u32 paramScope = 0xffffffffu;   // its function parameter scope, entered again for its body
  // Declared with the function-specifier `virtual` ([dcl.fct.spec]/2), with a pure-specifier
  // ([class.mem.general]/1, [class.abstract]/2), and with the virt-specifiers `override` and `final`
  // ([class.mem.general]/19); whether it is virtual semantic analysis decides with the class.
  bool virt = false, pure = false, override_ = false, final_ = false;
  // Declared with the noexcept-specifier `noexcept` ([except.spec]/1, /2): only in a header of the
  // implementation (Parser::implNoexcept).
  bool noexcept_ = false;
  // Its place in the member-specification: the numbers of data members (static ones and unnamed
  // bit-fields included) and of nested classes and enumerations declared before it, by which
  // semantic analysis reaches its point of declaration among them (MethodDef.place).
  u32 place = 0, nplace = 0;
  bool isConstexpr = false;   // declared `constexpr` ([dcl.constexpr]/1, /2; MethodDef.constexpr, S51)
};
// class-specifier, [class.pre].
struct ClassDef {
  lookup::ClassId id{};
  Str name;        // empty for an unnamed class
  bool isClass;    // class-key `class`: members are private by default
  u32 from, n;     // in `members`: the non-static data members
  u32 methodsFrom, methodsN;   // in `methods`
  u32 line;
  u32 staticsFrom = 0, staticsN = 0;   // in `members`: the static data members, in order
  // The nested classes and member enumerations it defines ([class.nest], [dcl.enum]), in
  // `nested`, in order.
  u32 nestedFrom = 0, nestedN = 0;
  lookup::ClassId outer{};      // the class it is a member of, for a nested class
  u32 unnamedFrom = 0, unnamedN = 0;   // in `members`: its unnamed bit-fields ([class.bit]/2)
  bool isUnion = false;                // class-key `union` ([class.union.general]/1)
  // Its base-clause ([class.derived.general]/1): the direct base classes in the order of their
  // base-specifiers, each with the access of its base-specifier ([class.access.base]/2).
  static constexpr u32 maxBases = 64;
  lookup::ClassId bases[maxBases];
  Access baseAccess[maxBases];
  bool baseVirtual[maxBases] = {};   // the base-specifier contains `virtual` ([class.mi]/4)
  u32 nbases = 0;
  bool final_ = false;                 // marked `final` ([class.pre]/1)
  u32 done = 0;   // the event of its completion ([class.mem.general]/8)
  u32 usingsFrom = 0, usingsN = 0;   // in `memberUsings`: its member using-declarators, in order
  // in `inherits`: its using-declarators that name constructors of its direct base classes, in order
  u32 inheritsFrom = 0, inheritsN = 0;
  u32 assignUsingsFrom = 0, assignUsingsN = 0;   // in `assignUsings`: its using-declarators naming `operator=`
  // Defined in a header of the implementation (pp::Origin::Impl, component 12): its member functions,
  // the implicitly declared ones included, are the library's (Sema::implFun).
  bool impl = false;
  // The number of type aliases its member-specification declares ([class.mem.general]/5: nested types,
  // members other than member classes and enumerations, which [dcl.typedef]/5 restricts); Lean's
  // ClassDef.typeAliases has their names.
  u32 typeAliases = 0;
  // For an unnamed class defined in a typedef declaration, its typedef name for linkage purposes
  // ([dcl.typedef]/4): the first typedef-name the declaration declares to be of its type, and the line of
  // that declarator (Parser::aliasDeclarators).
  bool hasLink = false;
  Str linkName;
  u32 linkLine = 0;
  // in `asserts`: its static_assert-declarations ([class.mem.general]/1), in order, each with its place
  // (ClassDef.asserts in Ast.lean)
  u32 assertsFrom = 0, assertsN = 0;
  // S77: the alignment-specifiers of its class-head ([class.pre]/2; ClassDef.aligns), in `aligns`.
  u32 alignsFrom = 0, alignsN = 0;
  // S79: in `classFwds`: its member class declarations `class-key attribute-specifier-seq identifier ;` with
  // alignment-specifiers, each with its place (ClassDef.fwds in Ast.lean)
  u32 fwdsFrom = 0, fwdsN = 0;
};
// S79: a member class declaration with alignment-specifiers (ClassDef.fwds): its place in the member-specification (as
// StaticAssertD's), the member class it declares, its line and its alignment-specifiers in `aligns`.
struct ClassFwdD {
  u32 place = 0, nplace = 0;
  u32 cls = 0;
  u32 line = 0;
  u32 alFrom = 0, alN = 0;
};
// A static_assert-declaration ([dcl.pre]/1, /12, /13; StaticAssert in Ast.lean): its line, its constant-expression,
// the text of its static_assert-message (an unevaluated-string) if it has one, in `text`, and in a class its place
// in the member-specification (as MethodDef.place). It declares nothing.
struct StaticAssertD {
  u32 line = 0;
  u32 cond = 0;
  bool hasMsg = false;
  u32 msgFrom = 0, msgN = 0;
  u32 place = 0, nplace = 0;
};
// A nested type defined in a member-specification ([class.mem.general]/5): a class (an index
// in `classes`) or an enumeration (an index in `enums`, with the access of its
// member-declaration), after `pos` data members of the class, static ones included.
struct NestedDef {
  u32 pos;
  bool isClass;
  u32 index;
  Access access;
};

// enum-specifier, [dcl.enum].
struct Enumerator {
  Str name;
  u32 init;   // expression id, or NONE
};
struct EnumDef {
  lookup::EnumId id{};
  Str name;            // empty for an unnamed enumeration
  bool isScoped;
  bool hasBase;
  TypeId base;         // enum-base; const-qualification is ignored
  u32 from, n;         // in `enumerators`
  u32 line;
  // The events that declare its name, its enumerators in its scope (in `ids`, one per enumerator),
  // and an unscoped enumeration's enumerators in the enclosing scope or as members (in `ids`, with
  // what the innermost lookup found of each before it, `refs` indices in `ids`); its completion
  // ([dcl.enum]/6). Mirrors EnumDef in Ast.lean.
  u32 nameId = 0xffffffffu, namePrior = 0xffffffffu;
  u32 idsFrom = 0, outerFrom = 0, outerN = 0, outerPriorsFrom = 0;
  u32 done = 0;
  // For an unnamed enumeration defined in a typedef declaration, its typedef name for linkage purposes
  // ([dcl.typedef]/4), as ClassDef's.
  bool hasLink = false;
  Str linkName;
};

// initializer-clause: an expression or a braced-init-list ([dcl.init.general]/1), or a
// designated-initializer-clause `.name brace-or-equal-initializer` inside a braced list.
struct Init {
  bool isList;
  u32 e;         // the expression; a designated clause: its initializer, an id in `inits`
  u32 from, n;   // the clauses of a list, in `initKids`
  bool isDesig;
  Str name;      // the designator's identifier
};

struct VarDecl {
  Str name;
  bool c;
  TypeId ty;
  u32 init;            // id in `inits`, or NONE
  bool unknownBound;   // the outermost array bound is omitted, [dcl.array]
  bool direct;         // `T x{...}` without `=`, [dcl.init.list]/1
  bool paren;          // `T x(...)`: `init` is the expression-list as a list ([dcl.init.general]/16)
  // The definition `T C::name ...` of a static data member of class `C` at namespace scope
  // ([class.static.data]/3); none (NONE) otherwise.
  lookup::ClassId member{};
  // An anonymous union variable ([class.union.anon]/1), with an empty name: its members are
  // named as variables.
  bool anon = false;
  // The event that declares it, and what the innermost lookup found of its name before it (a
  // `refs` index, NONE for nothing); for an anonymous union variable, the events that declare its
  // members' names, in `ids`.
  u32 id = 0xffffffffu, prior = 0xffffffffu;
  u32 anonFrom = 0, anonN = 0;
  // Declared `static` ([dcl.stc]/4). A block variable so declared, an anonymous union variable of a
  // block included ([class.union.anon]/2), has static storage duration ([basic.stc.static]/1) and is
  // dynamically initialized the first time control passes through its declaration ([stmt.dcl]/3); one of
  // namespace scope has internal linkage ([basic.link]/3), which nothing in the subset observes.
  bool isStatic = false;
  // Declared `constexpr` ([dcl.constexpr]/1, /6): the object is const, which `c` and `ty` already say (the
  // parser makes a non-reference object const as if `const` were spelled, constexprObj); declared
  // `inline` ([dcl.inline]/2), an inline variable at namespace scope. VarDecl.constexpr and .inline in Ast.lean.
  bool isConstexpr = false, isInline = false;
  // S77: the alignment-specifiers appertaining to it ([dcl.align]/1; VarDecl.aligns), in `aligns`.
  u32 alignsFrom = 0, alignsN = 0;
};
// S77: an alignment-specifier ([dcl.attr.grammar]/1, [dcl.align]; AlignSpec in Ast.lean): its line and expression, an id in
// `exprs` (`alignas ( nofun-type-id )` as `alignof ( nofun-type-id )`, [dcl.align]/3).
struct AlignSpecD {
  u32 line;
  u32 e;
};
// mem-initializer, [class.base.init]/1: the mem-initializer-id, and its expression-list
// (`paren`) or braced-init-list, as a list in `init` (an id in `inits`).
struct MemInit {
  Str name;
  u32 init;
  bool paren;
  u32 line;
  // The type the mem-initializer-id names when lookup in the scope of the constructor's class,
  // then in the enclosing scope, finds a type (/2), else NONE.
  TypeId ty = 0xffffffffu;
  // Otherwise the declarations that lookup found (/2, MODEL.md 14), an index in `refs`, which
  // semantic analysis binds the mem-initializer-id to.
  u32 ref = 0xffffffffu;
};

inline constexpr u32 NONE = 0xffffffffu;

struct Stmt {
  SKind kind;
  u32 line;
  u32 e;                 // expression, or NONE
  u32 declsFrom, declsN; // Decl
  u32 listFrom, listN;   // Block: statement ids in `lists`
  u32 s1, s2, s3;        // If: then, else; While/Do: body; For: init, body
  u32 e2;                // For: iteration expression
  // S79 (Stmt.ifS, .switchS, Cond in Ast.lean): If, Switch: the init-statement, or NONE; If, While, Switch, For: the
  // condition-declaration, a Decl statement of its decision variable, or NONE, `e` then the id-expression naming it
  u32 init = NONE, cdecl = NONE;
};

struct Param {
  Str name;
  bool c;
  TypeId ty;
  u32 dflt = NONE;   // its default argument, an expression id ([dcl.fct.default]/1), or NONE
  u32 id = NONE;     // the event that declares it in its function parameter scope; NONE if unnamed
  bool zeroBound = false;   // S93: declared of an array type with a zero bound, before [dcl.fct]/5's adjustment (Param.zeroBound)
};

// handler ([except.pre]/1), in Ast::handlers: its exception-declaration, declared as a parameter is,
// or `...` (`any`); the event that opened its block scope, by which a variable without a name is keyed;
// and the statements of its compound-statement, in `lists`, in that scope ([basic.scope.block]/1).
// Mirrors Handler in Ast.lean.
struct Handler {
  u32 line;
  bool any;
  Param decl;
  u32 scope;
  u32 bodyFrom, bodyN;
};

struct FunDef {
  u32 line;
  TypeId ret;
  // Its return type is const-qualified at the top level: `const T` with `T` neither an array nor a
  // reference type ([dcl.fct]/1, [dcl.ref]/1); a prvalue of class type keeps it ([expr.type]/2).
  bool retConst = false;
  Str name;
  u32 paramsFrom, paramsN;
  bool hasBody;
  u32 bodyFrom, bodyN;
  bool cLinkage;   // declared with C language linkage, [dcl.link]
  // An out-of-class definition `C::name` of a member function of class C ([class.mfct]/2),
  // with its cv-qualifier-seq; NONE for other functions.
  lookup::ClassId member{};
  bool c;
  bool ctor;                     // an out-of-class constructor definition `C::C(...)`
  u32 memInitsFrom, memInitsN;
  bool dtor;                     // an out-of-class destructor definition `C::~C()`
  int rq = -1;                   // its ref-qualifier, as MethodDef::rq
  // For a function that is not a member, the event that declares it and what the innermost lookup
  // found of its name before it (a `refs` index).
  u32 id = NONE, prior = NONE;
  // For a function that is not a member, its target scope: the namespace it belongs to, NONE for the
  // global namespace, and that namespace's scope ([basic.scope.scope]/2, [dcl.meaning.general]/3).
  lookup::NsId ns{};
  u32 nsScope = 0;
  // Its declarator-id is a qualified-id that nominates that namespace ([dcl.meaning.general]/3): it
  // redeclares a function declared there, and binds no name.
  bool qualified = false;
  // Declared `static` at namespace scope ([dcl.stc]/4): its name has internal linkage ([basic.link]/3),
  // as every declaration of the function gives it ([dcl.stc]/6).
  bool isStatic = false;
  // Declared `inline` ([dcl.inline]/2): an inline function, which a definition before its first inline
  // declaration makes ill-formed (/4).
  bool isInline = false;
  // Declared `constexpr` ([dcl.constexpr]/1, /2): a constexpr function, constructor or destructor (FunDef.constexpr, S51).
  bool isConstexpr = false;
  // S62: declared with `noexcept` ([except.spec]/2), which only the implementation's <new> has on a function that is not a
  // member (FunDef.noexcept)
  bool noexcept_ = false;
  // S86: its function-body is `= default ;` ([dcl.fct.def.default]/1) or a deleted-function-body ([dcl.fct.def.delete]/1): a
  // definition (hasBody) with an empty body and no block scope (FunDef.defaulted, .deleted)
  bool defaulted = false, deleted = false;
  // S89 (FunDef.deleteText): the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas`
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
};

// A using-declarator at namespace or block scope ([namespace.udecl]): its terminal name, the events
// of the declarations it names (/1, `namedN` from `namedFrom` in `ids`), which the parser bound the
// name to at its locus ([basic.scope.pdecl]/4), those the lookup for it found after discarding
// classes and enumerations ([basic.lookup.general]/4), whose ambiguity semantic analysis judges
// ([basic.lookup.general]/1; `found`, a `refs` index), the class its nested-name-specifier names, if
// any (/7), and what the innermost lookup found of the name before it (`prior`, a `refs` index): the
// declarations of the scope and those named by its using-declarators (Ref::viaFrom), which those it
// names must not potentially conflict with (/10). Mirrors UsingDecl in Ast.lean.
struct UsingDecl {
  Str name;
  u32 namedFrom = 0, namedN = 0;
  u32 found = 0xffffffffu;
  lookup::ClassId member{};
  u32 prior = 0xffffffffu;
};

// A record of the homes of a Ref (lookup::HomeRec): {cls, NONE} for each class where the lookup set
// was found, followed by {cls, id, access} for each declaration a member using-declarator of it names.
struct RefHome {
  lookup::ClassId cls{};
  u32 id = 0xffffffffu;
  Access access = Access::Public;
};

// A using-declarator that is a member-declaration ([namespace.udecl]/3; MemberUsing in Ast.lean): its
// terminal name, the access of its member-declaration (/16), the events of the declarations it names
// (`namedN` from `namedFrom` in `ids`), what the lookup for it found (an index in `refs`), the class its
// nested-name-specifier names if it names one, whether that is a base class of the class, its line and
// its place in the member-specification. It declares no member ([class.mem.general]/4).
struct MemberUsing {
  Str name;
  Access access = Access::Public;
  u32 namedFrom = 0, namedN = 0;
  u32 found = 0xffffffffu;
  lookup::ClassId cls{};
  bool base = false;
  u32 line = 0;
  u32 place = 0, nplace = 0;
  // the declarations found that cannot be named at its point, in `ids` ([namespace.udecl]/14, which
  // semantic analysis applies to those it names, /11)
  u32 inacFrom = 0, inacN = 0;
};

// A using-declarator that is a member-declaration and names a constructor ([namespace.udecl]/1, [class.qual]/1):
// the class inherits the constructors of its direct base class `base` (/2, /3). It binds no name (/2, note), so
// it is no event; its access is ignored (/16) and not checked (/14). Mirrors InheritCtors in Ast.lean.
struct InheritCtors {
  lookup::ClassId base{};
  u32 line = 0;
};

// A using-declarator that is a member-declaration and names `operator=` ([namespace.udecl]/1): the
// assignment operators the search in its base class `base` finds (/3), with the access of its
// member-declaration (/16). The search finds the implicitly declared ones too, which have no events, so it is
// no event: semantic analysis takes the set from the complete class (MODEL.md 2.1). Mirrors AssignUsing in
// Ast.lean.
struct AssignUsing {
  lookup::ClassId base{};
  Access access = Access::Public;
  u32 line = 0;
};

struct TopDecl {
  bool isFunc;
  u32 line;
  u32 func;              // index in funs
  u32 declsFrom, declsN;
  u32 enumDef = NONE;    // an enum-specifier instead: its index in `enums`
  u32 classDef = NONE;   // a class-specifier instead: its index in `classes`
  u32 usingD = NONE;     // a using-declarator at namespace scope instead: its index in `usings`
  u32 staticAssert = NONE;   // a static_assert-declaration instead: its index in `asserts`
  // S77: `class-key attribute-specifier-seq identifier ;` with alignment-specifiers instead (TopDecl.classFwd): the class, and
  // the alignment-specifiers in `aligns`
  lookup::ClassId fwdClass{};
  u32 alignsFrom = 0, alignsN = 0;
};

struct Ast {
  Vec<Expr> exprs;
  Vec<u32> args;         // argument expression ids
  Vec<Stmt> stmts;
  Vec<u32> lists;        // statement ids of blocks
  Vec<VarDecl> decls;
  Vec<Init> inits;
  Vec<u32> initKids;
  Vec<EnumDef> enums;
  Vec<Enumerator> enumerators;
  Vec<ClassDef> classes;
  Vec<NestedDef> nested;
  Vec<MemberDecl> members;
  Vec<MethodDef> methods;
  Vec<MemInit> memInits;
  Vec<Param> params;
  Vec<Handler> handlers;
  Vec<FunDef> funs;
  Vec<UsingDecl> usings;
  Vec<MemberUsing> memberUsings;
  Vec<InheritCtors> inherits;
  Vec<AssignUsing> assignUsings;
  Vec<RefHome> homes;
  Vec<TopDecl> top;
  Vec<Str> strs;
  Vec<Ref> refs;
  Vec<u32> ids;          // event IDs: of `refs`, and the lists of declarations
  Vec<StaticAssertD> asserts;
  Vec<ClassFwdD> classFwds;   // S79
  Vec<AlignSpecD> aligns;   // S77: alignment-specifiers
  Vec<char> text;        // the texts of static_assert-messages
};

struct Diag {
  bool ok = true;
  char msg[300];
};

// Mirrors notYetPhrase and isNotYet in formal/Cxx/Syntax/Ast.lean: every rejection of a construct
// the reference does not model yet contains this phrase, and is reported as the outcome
// `not in the reference yet`, never as `ill-formed`.
inline constexpr const char* kNotYetPhrase = "not in the reference yet";
inline bool isNotYet(const char* msg) { return strstr(msg, kNotYetPhrase) != nullptr; }

// What the parser hands each top-level declaration to as soon as it is parsed: semantic
// analysis, which analyzes the declarations added to `ast.top` since its last call (DESIGN.md,
// component 3). False stops the translation, with the reason in the Diag.
namespace lookup {
struct ReuseCheck;
struct State;
}
struct DeclSink {
  // `log` is the parser's lookup state there, whose event log holds the declarations so far.
  virtual bool decls(const lookup::State& log) = 0;
  // After the program's last declaration: whether the library's unit of <typeinfo> is added to it
  // (translateWithLog in Translate.lean).
  virtual bool needsLibrary() { return false; }
  // After the unit's last declaration, its library's unit included, while the parser's lookup state
  // still exists (it does not during the checks of the unit as a whole).
  virtual bool end() { return true; }
};
// What a driver asks of the parser's lookup state besides the parse (lookup.h): to check each
// reuse of a classification, and to print the event log at the end (`events` of the drivers).
struct LookupOptions {
  lookup::ReuseCheck* check = nullptr;
  FILE* events = nullptr;
};

// Parses a translation unit, calling `sink` (if any) at each declaration boundary.
// The tokens of the program are the first `programN` of `toks` (all of them by default); the rest, the
// library's unit of <typeinfo>, are parsed after the program's last declaration only if the sink needs
// them (DeclSink::needsLibrary).
bool parse(const Vec<lex::Token>& toks, Types& types, Ast& ast, Diag& diag, DeclSink* sink = nullptr,
           const LookupOptions* opts = nullptr, u32 programN = ~0u);

}  // namespace lang
// The typed IDs and the table of functions (the schema's `Fun` node, DESIGN.md "Entities"), which
// the typed program refers to; generated into events.h, which needs the declarations above.
#include "events.h"
namespace lang {

// ---- typed program -------------------------------------------------------------------

enum class TK : u8 {
  IntLit, StrLit, NullPtr, Var, Load, Decay, IntConv, PtrToBool, Neg, BitNot, LogNot, Arith, Shift, Cmp,
  PtrAdd, Index, PtrDiff, PtrCmp, LogAnd, LogOr, Cond, Assign, Compound, PostIncr, Old, Rhs, Deref, Addr,
  Call, Comma,
  // The glvalue a reference designates, from the pointer value `a` that stands for the reference (TExpr.refGlv, S54):
  // no indirection ([dcl.ref]/6's note); Deref is the draft's indirection (unary `*`, subscripts, `->`, `*this`).
  RefGlv,
  // Temporary materialization ([conv.rval]): an lvalue for a new object of type `value`
  // holding the value `a`, destroyed at the end of the full-expression ([class.temporary]/4).
  Temp,
  // Conversion of an integer value to an enumeration ([expr.static.cast]/8): to the fixed
  // underlying type `basic`, or, with `flag`, unchanged if within [value, value2] and
  // undefined otherwise.
  EnumConv,
  // A floating-point literal of type `basic`, by its encoding in `value` ([lex.fcon]).
  FloatLit,
  // A conversion between arithmetic types of which at least one is floating, to `basic`
  // from `basic2`: [conv.fpprom], [conv.double], [conv.fpint], [conv.bool].
  FloatConv,
  // Floating-point negation, arithmetic (`op` a FloatOp) and comparison (`op` a CmpOp) on
  // operands of type `basic`.
  FNeg, FArith, FCmp,
  // The member with index `value2` of the object `a` of class `cls` ([expr.ref]/8).
  Member,
  // A prvalue of class type `value`, zero-initialized and then given the values in
  // `inits` from `argsFrom` ([dcl.init.aggr]/8, [dcl.init.general]/8).
  Build,
  // static_cast of the pointer to void `a` to a pointer to `value` ([expr.static.cast]/12).
  FromVoid,
  // `a.*b` for a pointer to data member of class `cls`: the subobject the path of the member
  // pointer value `b` selects ([expr.mptr.oper]/2).
  MemAccess,
  // A pointer to data member value (MemPtr in Elab.lean, MODEL.md 14): with `flag`, that of `&C::m`,
  // the class `cls` of the member and the path in `paths` from `argsFrom`, `argsN` steps, of the
  // subobject it selects in an object of the class, [k] for the member k and [k, j] for the member j
  // of the anonymous union member k ([class.mem.general]/3), with no part (memptr::MemPtrV); without,
  // the null member pointer value ([conv.mem]/1).
  MemPtr,
  // `a == b` (`op` Eq) or `a != b` (Ne) of two pointers to data members of one type ([expr.eq]/5,
  // memptr::eq): equal if both are null, unequal if one is, unspecified for members of two classes
  // neither a base class of the other, otherwise equal if their parts are and the first `value` steps
  // of their paths, which semantic analysis decided from the class (memPtrDepth).
  MemPtrCmp,
  // [conv.mem]/2: the pointer to member `a` of a base class of class `cls`, at the path of
  // base-specifiers in `args` (argsFrom, argsN), converted to a pointer to member of `cls`
  // (memptr::toDerived); the null member pointer value to the null member pointer value.
  MemPtrConv,
  // [expr.static.cast]/11: the pointer to member `a` of class `cls` converted to a pointer to member of
  // its base class at the path of base-specifiers in `args` (memptr::toBase); the null member pointer
  // value to the null member pointer value.
  MemPtrCast,
  // The value of `this` in a member function, [expr.prim.this].
  ThisPtr,
  // A call of the non-static member function `fn`, of class `cls`, for the object the glvalue
  // `a` designates ([expr.call]/7), with the arguments in `args`. With `flag` the call is written in
  // operator notation `x = y`, whose operands are sequenced as for the built-in operator: the
  // argument before the object expression ([over.match.oper]/2, [expr.assign]/1). With `vcall` a
  // virtual call ([expr.call]/2): the final overrider of `fn` in the dynamic type of the object runs,
  // from Program::vtables; `vcls` is the class of the object expression as written (VCall in
  // Elab.lean).
  MCall,
  // In a list of initializations of an object: the expression `a`, evaluated with `this`
  // pointing to the subobject at the path in `paths` from `argsFrom` ([expr.prim.this]/5),
  // whose default member initializer it comes from.
  InThis,
  // The value of an object of type `value` with every scalar zero ([dcl.init.general]/5).
  Zero,
  // A prvalue of class `cls` initialized by its constructor `fn` with the arguments in `args`:
  // the constructor runs on the result object ([class.ctor.general]/5).
  Ctor,
  // The left operand `a` of an assignment that may begin the lifetime of union members
  // ([class.union.general]/5): for each distance in `args` from `argsFrom`, from the end of the
  // path of the object `a` designates, the union member there is created if it is not active.
  Activate,
  // The direct base class subobject `value2` (the base-specifier `value2`) of the object of class
  // `cls` the glvalue `a` designates, which need not be within its lifetime ([dcl.init.ref]/5,
  // [basic.life]/8): a glvalue.
  Base,
  // A pointer `a` to an object of class `cls` converted to a pointer to its base class subobject at
  // the path of base-specifiers in `args` (argsFrom, argsN), the null pointer value to the null
  // pointer value ([conv.ptr]/3).
  Upcast,
  // static_cast of a pointer `a` to a base class of class `cls`, at the path in `args`, to a pointer
  // to `cls`: to the object of which it points to the base class subobject at that path
  // ([expr.static.cast]/10).
  Downcast,
  // static_cast of an lvalue of a base class to a reference to the derived class `cls`, on the operand's address `a`
  // ([expr.static.cast]/2; TExpr.downcastRef): evaluated exactly as Downcast, a node of its own (S44) so that
  // [class.temporary]/6's cast bullet can tell it from `*static_cast<D*>(&x)`, which extends nothing.
  DowncastRef,
  // dynamic_cast of a pointer `a` to the polymorphic class `cls` to a pointer to class `vcls`, or to cv
  // void (`vcls` none), by the run-time check ([expr.dynamic.cast]/6 to /10; TExpr.dynCast): the null
  // pointer value to the null pointer value; otherwise, by the record of the dynamic type of the object
  // pointed to and Program::dynClasses (dyncast::cast), the most derived object for void, else the
  // result of the check or the null pointer value.
  DynCast,
  // dynamic_cast of an lvalue of the polymorphic class `cls` to an lvalue reference to class `vcls`, on the
  // address `a` of the operand ([expr.dynamic.cast]/2, /7 to /10; TExpr.dynCastRef): the address of the
  // result of DynCast's run-time check on it, never the null pointer value; on failure the exception
  // semantic analysis decided for the program is thrown (Program::badCast, /10).
  DynCastRef,
  // S75: the operand of a dynamic_cast whose result is the operand or its implicit conversion ([expr.dynamic.cast]/3, /4;
  // TExpr.dynCheck): the prvalue `a` of type pointer to class `cls` (the operand, or for a cast to a reference type the
  // address of the lvalue operand, `flag`), evaluated as `a`, then checked by the machine (Machine::dynOperand); the
  // implicit conversion is applied on top. Every walker but the machine treats it as `a`.
  DynCheck,
  // An lvalue designating the type_info object of the type `value`, cv-unqualified and not a reference
  // ([expr.typeid]/1, /5 to /7; TExpr.typeInfo): the object of Program::typeInfos for it, with static
  // storage duration; nothing is evaluated.
  TypeInfo,
  // typeid of a glvalue of the polymorphic class `cls` ([expr.typeid]/4; TExpr.typeidDyn): a pointer to the
  // type_info object of the class of the most derived object, which the record of its dynamic type gives
  // ([class.cdtor]/5). With `flag` the operand is a possibly-parenthesized `*e` and `a` is `e`, the pointer,
  // whose null pointer value throws Program::badTypeid (/3); otherwise `a` is the glvalue's address.
  TypeidDyn,
  // A call `a` (an MCall) of an operator function in operator notation whose operands are unsequenced, as
  // the built-in operator's ([over.match.oper]/2; TExpr.opCall): with `flag` the left operand is the
  // argument (a synthesized candidate with reversed parameters, /3.4); `seq` orders the operands.
  OpCall,
  // In a list of initializations of an object: the records of the dynamic type of the object of
  // polymorphic class `cls` at the path, one in each of its subobjects at the paths in `args` (each its
  // length, then its steps; Layouts.owners), set to `cls` in the phase `op` (DynPhase), each with its
  // own path, by its constructor ([class.cdtor]/4).
  SetDynamic,
  // In a list of initializations: the initialization `a` of a base class subobject of a class with a
  // virtual base class, which has the non-virtual part of its class only: a constructor runs as that
  // of a base class subobject, without the virtual base class subobjects ([class.base.init]/7, /15),
  // and zero-initialization reaches the non-virtual part ([dcl.init.general]/5). Mirrors TExpr.asBase.
  AsBase,
  // In a list of initializations of an object: its subobjects at the paths in `args` (each its length,
  // then its steps) from the object at the path, by their canonical paths, enter the construction state
  // `op` (CState, MODEL.md 9.1): a step of a constructor (Sema::withStates, TFun::finish). Mirrors
  // TExpr.setState.
  SetState,
  // In a delegating constructor's list of initializations: the initialization `a` by its target
  // constructor ([class.base.init]/6), which leaves the step after its body (TFun::finish) to the
  // delegating constructor. Mirrors TExpr.target.
  Target,
  // A throw-expression with an operand ([expr.throw]/2, [except.throw]/3): an exception object of type
  // `value`, with dynamic storage duration, copy-initialized by `a` (its result object, for a class
  // prvalue); then control passes to the nearest handler that matches (except::matchConv). A prvalue of
  // type void. Mirrors TExpr.throwE.
  ThrowE,
  // A throw-expression without an operand ([expr.throw]/3): the currently handled exception rethrown, or
  // std::terminate if there is none (TExpr.rethrow).
  Rethrow,
  // In the initialization of a handler's variable ([except.handle]/15): an lvalue designating the
  // exception object or, for a handler of a base class of its class, the base class subobject
  // (TExpr.caught).
  Caught,
  // In the initialization of a handler's variable of a type `value` that is not a class: the exception
  // object's value converted by the match (TExpr.caughtValue).
  CaughtValue,
  // In a list of initializations of an object: its subobject at the path, of type `value`, is known to be
  // initialized and its initialization complete ([except.ctor]/3; TExpr.done): if an exception terminates
  // the initialization of the object, it is destroyed, as a complete object with `flag`, else as a base
  // class subobject of a class with a virtual base class.
  Done,
  // A prvalue of class `cls` initialized by the inherited constructor `fn`, a constructor of a base class
  // ([namespace.udecl]/2, /13; [class.inhctor.init]/1; TExpr.inherit): one function call, the constructor's
  // parameters initialized from the arguments in `args` (ordered by `seq`) before any part of the object,
  // then the object initialized by the list in `inits` at `value` (its start in the high 32 bits, its length
  // in the low ones), as if by its defaulted default constructor, with the base class subobject of the
  // constructor's class initialized by it (Inherited); `value2` the list for a base class subobject (under
  // AsBase), and with `flag` the invocation, including the evaluation of the arguments, is omitted there.
  Inherit,
  // In the lists of an Inherit: the base class subobject of class `cls` initialized by the inherited
  // constructor `fn` on its parameters, already initialized (TExpr.inherited).
  Inherited,
  // In a list of initializations: the start and the end of a full-expression of its own ([intro.execution]/5;
  // TExpr.fullStart, TExpr.fullEnd): the temporaries the initializations between them create are destroyed
  // at its end ([class.temporary]/4). Around a default member initializer a constructor uses, and around a
  // mem-initializer of several steps; not an initialization of the subobject at its path.
  FullStart, FullEnd,
  // A temporary that is a const object ([basic.type.qualifier]/1; TExpr.constObj): the glvalue `a` (a Temp) of a
  // prvalue of a const-qualified type, a class prvalue of type `const T` ([expr.type]/2) or one a reference to
  // const binds ([dcl.init.ref]/5: `cv1 T4`); its allocation is a const object from the end of its
  // initialization (Alloc::isConst, [dcl.type.cv]/4).
  ConstObj,
  // The temporary `obj` (Obj::ofTemp) of type `value` with the value or initialization `a` whose lifetime a reference
  // extends ([class.temporary]/6; with static storage duration if `flag`; TExpr.extend): an lvalue, created where it
  // is evaluated, as Temp, and destroyed with the reference, which owns it (Machine::extended; S43); a const object
  // if prog.constObjs has it. Only the evaluated operand's of a conditional expression exists.
  Extend,
  // S57 (TExpr.endActive): in a list of initializations of an object, the union at the path has no active member, the
  // lifetime of the member active before ended ([class.union.general]/2): a step of the folded form of an object whose
  // union the constant mode left so (Sema::foldLits).
  EndActive,
  // S65 (TExpr.uninit): in a list of initializations of an object, the subobject at the path, of type `value`, is
  // initialized by a user-provided constructor (the next step), so it is not zero-initialized ([dcl.init.general]/9.1): the
  // zero-initialization before the list (a zero flag, a Zero step, a Build) leaves it out (Sema::zeroOutside). No step of
  // its own.
  Uninit,
  // S83 (TExpr.padding, PadStep in Elab.lean): in a list of initializations of an object, the padding bits of the subobject at
  // the path: `flag` set (PadStep.zero), initialized to zero bits ([dcl.init.general]/5, a zero-initialization the draft
  // performs, a value-initialization's); unset with `op` 0 (PadStep.maybeZero), the first step of a folded form whose padding
  // the constant mode does not give (Sema::foldObject), zero where they were zero, else not known; S85: unset with `op` 1
  // (PadStep.fold), the last step of a folded form, the padding states its initialization gave, the ranges
  // Program::padRanges[argsFrom, argsFrom + argsN) by their offsets from the subobject. No step of its own.
  Padding,
  // S61 (TExpr.dtorCall): an explicit destructor call, of the destructor `fn` of class `cls`, for the glvalue `a`; a virtual
  // call ([expr.call]/2) has `vcall` 2 and the class of the object expression in `vcls`. A prvalue of type void.
  DtorCall,
  // S61 (TExpr.pseudoDtor): a pseudo-destructor call of the scalar type `value`, `a` the object expression, a glvalue if
  // `flag` (whose object the call destroys), else a prvalue evaluated with no effect. A prvalue of type void.
  PseudoDtor,
  // S62 (TExpr.placementNew): a placement new-expression whose allocation function is operator new(std::size_t, void*):
  // the allocated type `value` with its top-level const `flag`, the placement argument `a` converted to void*, whether the
  // object is zero-initialized first (bit 0 of `value2`), its initializations in `inits` (`argsFrom`, `argsN`) with their
  // construction states (declSteps), the allocation function `fn` and the deallocation function [expr.new]/30 selects, its
  // FunId in the upper half of `value2` (NONE if none). A prvalue of type pointer to the allocated type.
  PlacementNew,
  // S63 (TExpr.newObj): a non-placement new-expression whose allocation function is operator new(std::size_t): the allocated
  // type `value` with its top-level const `flag`, whether the object is zero-initialized first (bit 0 of `value2`), its
  // initializations in `inits` (`argsFrom`, `argsN`) with their construction states (declSteps), the allocation function `fn`
  // (NONE: its implicit declaration) and the deallocation function of the exception path, operator delete(void*,
  // std::size_t), its FunId in the upper half of `value2` (NONE: its implicit declaration). A prvalue of type pointer to the
  // allocated type. S78: the alignment argument that deallocation function is passed in bits 1 to 31 of `value2` (0: none;
  // Dealloc.align), the synthesized alignment argument of a type with new-extended alignment in `c`.
  NewObj,
  // S63 (TExpr.deleteObj): a single-object delete expression: the static type `value` of the object, cv-unqualified; for a
  // class type (`flag`) its class `cls` and destructor `fn`, a virtual call (`vcall` 1, `vcls` the class) for a virtual
  // destructor; the operand `a`, a prvalue of pointer to object type; the deallocation function's FunId in the lower half of
  // `value2` (NONE: its implicit declaration), S78: the alignment argument it is passed in the upper half (0: none; for a virtual
  // destructor the machine takes the dynamic type's, Program::vdeallocs). A prvalue of type void.
  DeleteObj,
  // S64 (TExpr.newArray): an array new-expression: the bound's expression `b` evaluated at run time (NONE: a constant bound);
  // S65: the argument of `const std::nothrow_t&` `a` and the alignment argument `c` of a replaceable form with a
  // new-placement (NONE without), in the order `seq`; S66: the placement argument of operator new[](std::size_t, void*) in
  // NewArr::place (NONE: not an array placement new-expression); the rest in `prog.newArrs[value]` (NewArr), its
  // initializations of the first elements in `inits` (`argsFrom`, `argsN`) and of each later element in `inits` from
  // `value2 >> 32`, `u32(value2)` of them, the allocation function `fn` (NONE: its implicit declaration). A prvalue of type
  // pointer to the element type.
  NewArray,
  // S64 (TExpr.deleteArray): an array delete expression: the static type `value` of the elements, cv-unqualified; for elements
  // of a class type, or arrays of one (`flag`), the class `cls` and its destructor `fn`; the operand `a`; the deallocation
  // function's FunId in the lower half of `value2` (NONE: its implicit declaration), S78: its alignment argument in the upper half
  // (0: none). A prvalue of type void.
  DeleteArray,
  // S67 (TExpr.allocCall): a call of a replaceable global allocation or deallocation function by its operator-function-id:
  // bit 0 of `value` set for an allocation function, bit 1 for an array form's name; the selected function's parameters in
  // `value2`, two bits each from bit 0 (AllocParam), `argsN` of them; its FunId `fn` (NONE: an implicit declaration of
  // [basic.stc.dynamic.general]/2); the arguments in `args` (`argsFrom`, `argsN`), in the order `seq`. A prvalue of type
  // void* for an allocation function, void for a deallocation function.
  AllocCall,
  // S72 (TExpr.ucharValue): the Load or call `a`, of an unsigned ordinary character type, evaluated where an indeterminate or
  // erroneous value it produces is no undefined or erroneous behavior ([basic.indet]/2; semantic analysis's `carry`).
  UCharValue,
  // S92 (TExpr.fnAddr): the pointer to the function `fn`, the value of a function lvalue and of `&f` (MODEL.md 9.1's S92 [D]).
  FnAddr,
  // S92 (TExpr.callPtr): a call through the prvalue pointer to function `a`, of the function type in `value` (its TypeId),
  // the arguments in `args` (`argsFrom`, `argsN`) in the order `seq`, `a` sequenced before each ([expr.call]/8).
  CallPtr
};
// The nodes whose operands include a list in `args` (Call, MCall, Ctor, Inherit, AllocCall, CallPtr), for the walkers.
inline bool hasArgList(TK k) {
  return k == TK::Call || k == TK::MCall || k == TK::Ctor || k == TK::Inherit || k == TK::AllocCall || k == TK::CallPtr;
}
// S67: the kinds of parameters of the replaceable global allocation and deallocation functions (TExpr.allocCall's parameter-type-list).
enum class AllocParam : u8 { Size, Ptr, Align, Nothrow };
// S64: what TExpr.newArray records besides its operands and lists: the element type, whether the elements are const, the
// constant bound (or the number of elements the new-initializer provides for), whether those are zero-initialized first and
// whether each later element is, and the deallocation function of the exception path (NONE: its implicit declaration).
// S78: a class with a virtual destructor and the deallocation function [class.dtor]/15 determines (ClassInfo.vdealloc): its
// FunId (NONE: an implicit declaration) and the alignment argument it is passed (0: none).
struct VDealloc {
  lookup::ClassId cls;
  u32 fn;
  u64 align;
};
struct NewArr {
  TypeId elem;
  bool cq, zero, restZero;
  bool boundSigned;   // the bound's type is a signed integer type (its value's bits sign-extended)
  u64 n;              // the constant bound (0 with a run-time bound)
  u64 k;              // the number of elements the new-initializer provides initializers for
  u32 dealloc;
  u32 restState;      // the index in `inits` of the step that records an element's subobjects constructors initialize
                      // unconstructed (declUnconstructed of the later elements' initializations, relative to one), or NONE
  // S65: a run-time bound of a floating-point type (`boundFloat`, its type in `floatType`), judged by boundValueFloat
  bool boundFloat = false;
  Basic floatType = Basic::Double;
  // S66: the placement argument, converted to void*, of an array placement new-expression whose allocation function is
  // operator new[](std::size_t, void*) (TExpr.newArray's third field), NONE otherwise
  u32 place = NONE;
  // S78: the alignment argument the deallocation function of the exception path is passed (Dealloc.align; 0: none)
  u64 deallocAlign = 0;
};
// The construction state of a class object (CState in Elab.lean, MODEL.md 9.1), Ramananandro's chain.
enum class CState : u8 { Unconstructed, Started, BasesConstructed, Constructed, StartedDestructing, DestructingBases, Destructed };
// Under construction or destruction ([class.cdtor]: CState.underway).
inline bool underway(CState s) {
  return s == CState::Started || s == CState::BasesConstructed || s == CState::StartedDestructing || s == CState::DestructingBases;
}
// What a step of a constructor or destructor records of the dynamic type of an object of a
// polymorphic class (DynPhase in Elab.lean): its construction begun, its base class subobject not yet
// initialized; that subobject initialized, so the class is the dynamic type; its destruction begun.
enum class DynPhase : u8 { Started, Constructed, Destroying };
enum class IntOp : u8 { Add, Sub, Mul, Div, Rem, Band, Bor, Bxor };
enum class CmpOp : u8 { Lt, Gt, Le, Ge, Eq, Ne };
enum class FloatOp : u8 { Add, Sub, Mul, Div };

// How the machine orders evaluations the draft does not order: the unsequenced operands of an
// operator ([intro.execution]/10) or the indeterminately sequenced initializations of the
// parameters of a call ([expr.call]/8). Elaboration leaves it Unset where the draft leaves the
// order open and gives the order its rule fixes otherwise ([dcl.init.list]/4); Sema::sequence
// then replaces every Unset by the policy's order. Mirrors Seq in Elab.lean.
enum class Seq : u8 { Unset, Written, Reversed };

// An object the typed tree names (Obj in Elab.lean): that of a variable, an entity with an ID from its
// key (MODEL.md 3), or a temporary whose lifetime a reference extends ([class.temporary]/6), numbered
// by semantic analysis from a counter of its own. Exactly one of the two IDs is set. The machine gives
// each its object: one for the program with static storage duration, else one in each execution of
// its block or call ([basic.stc.auto]/1).
struct Obj {
  lookup::VarId var{};
  lookup::TempId temp{};
  static Obj ofVar(lookup::VarId v) {
    Obj o;
    o.var = v;
    return o;
  }
  static Obj ofTemp(lookup::TempId t) {
    Obj o;
    o.temp = t;
    return o;
  }
  // The type_info object of entry `k` of Program::typeInfos ([expr.typeid]/1; Obj.typeInfo): no variable.
  u32 typeInfo = 0xffffffffu;
  static Obj ofTypeInfo(u32 k) {
    Obj o;
    o.typeInfo = k;
    return o;
  }
  bool operator==(Obj o) const { return var == o.var && temp == o.temp && typeInfo == o.typeInfo; }
};

struct TExpr {
  TK kind;
  // FArith, FCmp, Arith, Cmp, PtrAdd, PtrDiff, PtrCmp, MemPtrCmp: the order of the operands; Call, MCall,
  // Ctor: of the initializations of the parameters
  Seq seq;
  Basic basic;     // the operation's type, or the target of a conversion
  Basic basic2;    // PtrAdd: the type of the integer operand
  u8 op;           // IntOp or CmpOp
  bool flag;       // Var: static storage; Shift: left; PtrAdd: subtract; Cond: lvalue;
                   // Index: the integer operand is written first
  u64 value;       // IntLit: the value's bits; Decay (S73): the TypeId of its operand, an array type
  u64 value2;
  u32 a, b, c;
  lookup::FunId fn;   // Call (of a function that is not a member, or a static member function),
                      // MCall, Ctor: the function called
  lookup::ClassId cls{};   // Member, MemAccess, MCall, Ctor, Base, Upcast, Downcast, DowncastRef: the class
  u32 argsFrom, argsN;   // Call: in `args`; StrLit: code units in `units`
  Obj obj{};             // Var: the object named
  // MCall: 0 for a call that is not virtual, 1 for a virtual call through `(*this)`, 2 for one written
  // as a class member access ([class.cdtor]/4); and the class of its object expression as written
  // (DynCast: the target class, none for cv void)
  u8 vcall = 0;
  lookup::ClassId vcls{};
};

// StaticInit: the declaration of a block variable with static storage duration (TGlobal::block), `obj`:
// its dynamic initialization the first time control passes through it ([stmt.dcl]/3).
// Try: a try-block ([except.pre]): its compound-statement, a block, in `lists` (listFrom, listN), and its
// handlers in Program::handlers (hFrom, hN), in order ([except.handle]/4).
enum class TS : u8 { Expr, Decl, Block, Group, If, While, Do, For, Return, Break, Continue, Nop, Switch, CaseL, DefaultL, StaticInit, Try };

struct TStmt {
  TS kind;
  u32 e;                 // expression or condition, or NONE
  Obj obj;               // Decl: the variable, or the temporary a reference declared after it binds
  TypeId ty;             // Decl
  u32 listFrom, listN;   // Block, Group; Switch: its case constants in `caseVals`;
                         // Decl: the values written to the object, in `inits`
  bool flag;             // Switch: has a default label; Decl: the object is zeroed first
  u64 val;               // CaseL: the case constant
  u32 s1, s2, s3;        // If: then, else; loops: body; For: init, body
  u32 e2;                // For: iteration expression
  u32 hFrom = 0, hN = 0; // Try: its handlers in Program::handlers
  // S79: While, For: the statements declaring the condition's decision variable, executed in a scope of each iteration
  // (TStmt.whileS's and .forS's list in Elab.lean), `dN` from `dFrom` in `lists`; none without a condition-declaration
  u32 dFrom = 0, dN = 0;
};

// A handler ([except.pre]/1) as semantic analysis decides it (THandler in Elab.lean): the type it
// matches after [except.handle]/2 (a reference type for a reference), or `any` for `...`; its variable,
// named or not, of type `varTy`, a block variable of the handler's block scope; the variable's
// initialization from the exception object ([except.handle]/15), in `inits`, in which TK::Caught and
// TK::CaughtValue stand for it; for a reference to const of a pointer or pointer-to-member type, the
// temporary of type `tempTy` it binds to, holding the converted value, where the match converts
// ([dcl.init.ref]/5); and its compound-statement, in `lists`.
struct THandler {
  bool any = false;
  TypeId ty = 0;
  bool hasVar = false;
  Obj var{};
  TypeId varTy = 0;
  u32 initFrom = 0, initN = 0;
  bool hasTemp = false;
  Obj temp{};
  TypeId tempTy = 0;
  u32 bodyFrom = 0, bodyN = 0;
};

// The definition of the function `fn` ([dcl.fct.def.general]).
struct TFun {
  lookup::FunId fn;
  TypeId ret;
  u32 paramsFrom, paramsN;   // in `params`: (id, type) pairs
  u32 bodyFrom, bodyN;
  // A constructor's initializations of its object before the body, in `inits`: by the
  // mem-initializers, the default member initializers or default-initialization, in
  // declaration order, each a full-expression ([class.base.init]/7, /9, /15).
  u32 initFrom = 0, initN = 0;
  // A constructor's initializations of the virtual base class subobjects, in `inits`, before the
  // others, which it performs only as the constructor of the most derived object ([class.base.init]/7,
  // /15; TFun.vinits).
  u32 vinitFrom = 0, vinitN = 0;
  // A delegating constructor ([class.base.init]/6): its target runs as it does (TFun.delegates).
  bool delegates = false;
  // An implicitly-defined assignment operator's assignments of the virtual base class subobjects, in
  // `lists`, before the body, for the object assigned only (TFun.vbody, policy VBaseAssign::Once).
  u32 vbodyFrom = 0, vbodyN = 0;
  // A constructor's steps after its body, in `inits`: its object's construction is complete
  // ([class.base.init]/11; CState::Constructed), unless it runs as a delegating constructor's target
  // (TFun.finish).
  u32 finishFrom = 0, finishN = 0;
  // Its exception specification ([except.spec]/1; TFun.nothrow): -1 potentially-throwing; 0 or 1
  // non-throwing, a destructor's ([except.spec]/4, /8), where the search for a handler that leaves its
  // body invokes std::terminate ([except.handle]/7) after the stack is unwound up to it, its own
  // automatic objects included with 1 (the policy's terminateUnwind, [except.terminate]/2).
  int nothrow = -1;
};
// A class whose destructor is not trivial ([class.dtor]/8), and its user-provided destructor, if it
// has one (NONE otherwise): destroying an object of it runs that function's body, then destroys the
// subobjects of its plan.
struct DtorInfo {
  lookup::ClassId cls{};
  lookup::FunId body;
  // Its plan of destruction after the body ([class.dtor]/13), decided by semantic analysis: the
  // subobjects to destroy, in order, in `dtorParts`. Mirrors DtorPlan in Elab.lean.
  u32 partsFrom = 0, partsN = 0;
  // For a polymorphic class, the paths of the records of the dynamic type of the object, in
  // Program::args (each its length, then its steps; Layouts.owners in Types.lean): its destruction
  // records the class in each as the dynamic type before the body ([class.cdtor]/4), and its end,
  // after the subobjects, ends the records. None for a class that is not polymorphic.
  u32 ownersFrom = 0, ownersN = 0;
  // The virtual base class subobjects, destroyed after the parts only by the destructor of the most
  // derived object, in the reverse order of their construction, in `dtorParts` ([class.dtor]/13;
  // DtorPlan.vparts); and the records of the dynamic type in them, in Program::args
  // (DtorPlan.vdynamic).
  u32 vpartsFrom = 0, vpartsN = 0;
  u32 vownersFrom = 0, vownersN = 0;
  // How many of the parts are members, destroyed before the base class subobjects; the destruction
  // records the object's construction states before the body, after the members and at the end
  // (DtorPlan.members, destructionStates).
  u32 members = 0;
};
// The final overrider in a class of one of the virtual functions `fn` of it and of its base classes
// ([class.virtual]/2), for the subobject of `fn`'s class at the path `sub` from the class: the function a
// virtual call of `fn` runs for that subobject of an object of that dynamic type ([expr.call]/2): its
// object is the subobject at the path `thisP` from the object of the class; `pure` when it
// is a pure virtual function ([class.abstract]/6); for a covariant return type, the result converted to
// its base class subobject at the path `retPath` from the class `ret` (NONE for none) ([class.virtual]/9).
// Mirrors
// FinalOverrider in Elab.lean.
struct FinalOverrider {
  lookup::FunId fn, final_;
  u32 sub[16] = {};
  u32 subN = 0;
  u32 thisP[16] = {};
  u32 thisN = 0;
  bool pure = false;
  lookup::ClassId ret{};
  u32 retPath[16] = {};
  u32 retN = 0;
};
// The final overriders in a polymorphic class, in Program::overriders (VTable).
struct VTable {
  lookup::ClassId cls{};
  u32 from = 0, n = 0;
};
// A subobject a destructor destroys: its path (in `paths`) and its class.
struct DtorPart {
  u32 pathFrom, pathN;
  lookup::ClassId cls{};
  // A base class subobject of a class with a virtual base class, destroyed as such: without its virtual
  // base class subobjects (DtorPlan.subParts).
  bool sub = false;
};
// A parameter of a function definition, a variable ([basic.pre]/7).
struct TParam {
  lookup::VarId var;
  TypeId ty;
  // Destroyed at the end of the full-expression containing the call rather than when the
  // function exits ([expr.call]/7, implementation-defined): decided by the policy in
  // Sema::sequence.
  bool atEnd = false;
};
// A variable with static storage duration, or the temporary a reference with static storage duration
// binds ([class.temporary]/6), with its initialization.
struct TGlobal {
  Obj obj;
  TypeId ty;
  u32 initFrom, initN;   // in `inits`
  // Its initialization is constant initialization ([basic.start.static]/2), which happens
  // before every dynamic initialization.
  bool constant = false;
  // The step (TK::SetState, CState::Unconstructed) whose paths are the subobjects of its object (itself,
  // or the elements of an array and the members of an aggregate) that have not begun their construction
  // from the program's start until its dynamic initialization reaches their constructors, or NONE
  // (TGlobal.unconstructed, MODEL.md 9.1).
  u32 unconstructed = NONE;
  // A block variable declared `static` ([dcl.stc]/4): dynamically initialized the first time control
  // passes through its declaration (TS::StaticInit, [stmt.dcl]/3), not at the program's start.
  bool block = false;
};
// The initialization of a subobject of an object, by its path (array indices and member
// indices, in Program::paths): from a value, or in place for a class ([dcl.init.general]/16).
struct TInit {
  u32 pathFrom, pathN;
  u32 e;
};
// Nesting limit for subobject paths.
inline constexpr u32 kMaxPath = 24;

// The layout of a complete class ([class.mem.general]/7, /24; [basic.align]).
struct ClassLayout {
  lookup::ClassId id{};
  u32 membersFrom, membersN;   // member types and offsets, in Layouts::memberTys and offsets
  u64 size, align;
  u32 cellsFrom, cellsN;       // the type of each scalar of an object, in Layouts::cellTys
  bool standardLayout;         // [class.prop]/2
  // The width of each member that is a bit-field, 0 for the others, in Layouts::memberWidths;
  // and for each cell its width if it is a bit-field and the cell standing for its memory
  // location, counted from the first cell of the object ([intro.memory]/3), in Layouts::bitW
  // and Layouts::bitLoc. Mirrors ClassLayout.widths and .bits in Types.lean.
  u32 widthsFrom = 0, bitsFrom = 0;
  // A union ([class.union.general]): its members overlap at offset 0, and its first cell is not a
  // scalar but the record of which member is active, of the union's own type.
  bool isUnion = false;
  bool hasBase = false;   // its first members are base class subobjects ([class.derived.general]/2),
  u32 nbases = 0;         // this many
  u32 primary = 0xffffffffu;   // its primary base, by its index (Itanium C++ ABI 2.4), or NONE
  // Empty in the sense of the Itanium C++ ABI; POD for the purpose of layout, and the data size
  // (ClassLayout.empty, .pod, .dsize in Types.lean).
  bool empty = false, pod = true;
  u64 dsize = 0;
  // Its empty class subobjects, the object itself first if it is empty, in Layouts::emptyOff and
  // emptyCls (ClassLayout.empties).
  u32 emptiesFrom = 0, emptiesN = 0;
  // A dynamic class (Itanium C++ ABI; polymorphic, [class.virtual]/1), and one with a virtual table
  // pointer of its own at offset 0, without a primary base: its first cell records the object's
  // dynamic type (ClassLayout.dynamic, .vptr in Types.lean).
  bool dynamic = false, vptr = false;
  // The bases that are virtual base classes ([class.mi]/4), by their indices among the bases
  // (ClassLayout.virtualBases): their members are places in the paths of a conversion only
  // (Layouts::canon).
  u64 virtMask = 0;
  // Its virtual base classes in inheritance graph order with their offsets in a most derived object, in
  // Layouts::vbaseIds and vbaseOffs (ClassLayout.vbases, .vbaseOffsets), at indices membersN + j of the
  // paths from it; of its cells and bits the last `vcells`, of its empty class subobjects the last
  // `vempties`, are those of the virtual base class subobjects of a most derived object; the alignment of
  // its non-virtual part; its primary base if that is a virtual base class; nearly empty.
  u32 vbasesFrom = 0, vbasesN = 0;
  u32 vcells = 0, vempties = 0;
  u64 nvalign = 0;
  lookup::ClassId primaryV{};
  bool nearlyEmpty = false;
  // The indices of its non-static data members of a const-qualified type or an array type of const elements,
  // in Layouts::constIdx ([basic.type.qualifier]/1; ClassLayout.constMembers).
  u32 constFrom = 0, constN = 0;
  // S68: an implicit-lifetime class ([class.prop]/8; ClassLayout.implicitLifetime in Types.lean), whose objects implicit
  // object creation can create ([intro.object]/13; createsAlive in machine.cpp).
  bool implicitLifetime = false;
  // S81: an aggregate ([dcl.init.aggr]/1; ClassLayout.aggregate in Types.lean), whose padding the machine's zero-initialization
  // before an aggregate initialization leaves as it was (S81's Machine::trickPad; S87: no zero step changes a padding state).
  bool aggregate = false;
  bool isVirtualSlot(u32 k) const { return k < nbases && k < 64 && ((virtMask >> k) & 1); }
  u32 nvCellsN() const { return cellsN - vcells; }
  u32 nvEmptiesN() const { return emptiesN - vempties; }
  u64 nvAlign() const { return vbasesN == 0 ? align : nvalign; }
};
// What layout and the machine need to know of a program's enumerations and classes.
struct Layouts {
  Vec<ClassLayout> classes;
  Vec<TypeId> memberTys;
  Vec<u64> offsets;
  Vec<TypeId> cellTys;
  Vec<u32> memberWidths, bitW, bitLoc;
  // S74: for each member, the bit within the byte at its offset at which a bit-field starts, 0 for the others, beside
  // memberWidths (ClassLayout.bitShifts in Types.lean).
  Vec<u32> memberShifts;
  Vec<u64> emptyOff;
  Vec<lookup::ClassId> emptyCls;
  Vec<lookup::ClassId> vbaseIds;
  Vec<u64> vbaseOffs;
  Vec<u32> constIdx;
  bool anyVirtual = false;   // some class has a virtual base class (Layouts.anyVirtual)
  struct EnumBase { lookup::EnumId id; Basic underlying; };
  Vec<EnumBase> enums;

  const ClassLayout* cls(lookup::ClassId id) const;
  // Size and alignment; a reference member is laid out as a pointer.
  void sizeAlign(const Target& t, const Types& types, TypeId ty, u64& size, u64& align) const;
  u32 cellCount(const Types& types, TypeId ty) const;
  // Appends the type of each cell of an object.
  void cellTypes(const Types& types, TypeId ty, Vec<TypeId>& out) const;
  TypeId typeAt(const Types& types, TypeId ty, const u32* path, u32 n) const;
  u32 cellIndex(const Types& types, TypeId ty, const u32* path, u32 n) const;
  u64 offsetOf(const Target& t, const Types& types, TypeId ty, const u32* path, u32 n) const;
  TypeId member(const ClassLayout& c, u32 k) const { return memberTys[c.membersFrom + k]; }
  u32 width(const ClassLayout& c, u32 k) const { return memberWidths[c.widthsFrom + k]; }
  u32 shift(const ClassLayout& c, u32 k) const { return memberShifts[c.widthsFrom + k]; }
  // [I] The value of a bit-field of width `w` and type `ty` that a store gives it ([expr.assign]/4,
  // [dcl.init.general]/15.9, implementation-defined when it cannot represent the value): the value
  // modulo 2^w in the range of an integer type of width `w` with the signedness of the bit-field's
  // type, as Clang and GCC do (also in their constant evaluators). Values are held sign- or
  // zero-extended. The machine's stores and constant evaluation's writes (S49) both apply it
  // (bitValue in Types.lean).
  u64 bitValue(const Target& t, const Types& types, TypeId ty, u32 w, u64 v) const;
  // S82: the width of a bit-field's type, and the bits of one of width w that hold its value (Layouts.fieldTypeBits, valueWidth).
  u32 fieldTypeBits(const Target& t, const Types& types, TypeId ty) const;
  u32 valueWidth(const Target& t, const Types& types, TypeId ty, u32 w) const;
  // The width (nonzero) and type of the bit-field at `path` in an object of type `ty`, if the path's
  // last step is a bit-field member; 0 otherwise (Layouts.bitFieldAt).
  u32 bitFieldAt(const Types& types, TypeId ty, const u32* path, u32 n, TypeId& bt) const;
  // Appends, for each cell of an object, its width if it is a bit-field (else 0) and its memory
  // location, counted from `base` (Layouts.cellBits in Types.lean).
  void cellBits(const Types& types, TypeId ty, u32 base, Vec<u32>& w, Vec<u32>& loc) const;
  // Appends, for each cell of an object, whether it is part of a union object (Layouts.cellVariant).
  void cellVariant(const Types& types, TypeId ty, Vec<u8>& out, bool nv = false) const;
  // The number of cells of member `k` of an object of class `c` (Layouts.memberCells): a base class
  // subobject's non-virtual part, none for the place of a virtual base class.
  u32 memberCells(const Types& types, const ClassLayout& c, u32 k) const;
  lookup::ClassId vbase(const ClassLayout& c, u32 j) const { return vbaseIds[c.vbasesFrom + j]; }
  // Member `k` of the class is of a const-qualified type (ClassLayout.constMembers).
  bool isConstMember(const ClassLayout& c, u32 k) const {
    for (u32 i = 0; i < c.constN; i++)
      if (constIdx[c.constFrom + i] == k) return true;
    return false;
  }
  // The canonical path of the subobject at `path` of an object of type `root` (Layouts.canon), into
  // `out`; false if it is longer than `cap`.
  bool canon(const Types& types, TypeId root, const u32* path, u32 n, u32* out, u32& outN, u32 cap) const;
  // Layouts.owners / ownersComplete in Types.lean (S56): the paths of the subobjects of an object of class `id` with a
  // record of the dynamic type of their own (ClassLayout.vptr), the object itself first, then those of each base class
  // subobject (not through the places of virtual base classes), and for a most derived object (`complete`) those of each
  // virtual base class subobject by its index after the members; appended to `out` in Program::args' form (each its
  // length, then its steps), the prefix `pre` (`pn` steps) before each.
  void ownersOf(const Types& types, lookup::ClassId id, u32* pre, u32 pn, bool complete, Vec<u32>& out, u32 fuel = 1000) const;
  // Layouts.dynObjsS in Types.lean (S56): the most derived objects of dynamic classes within an object of type `ty` that
  // is a most derived object or (`nv`) the non-virtual part of a base class subobject, each its path (in `paths`, after
  // its length) and class, appended; none within unions (dynInUnion) without `act`. S60 (Layouts.dynObjsA): with `act`,
  // within a union those of its active member, `act(ctx, pre, pn)` the member active in the union at the path `pre` (NONE
  // for none).
  using ActFn = u32 (*)(void* ctx, const u32* pre, u32 pn);
  void dynObjs(Types& types, TypeId ty, bool nv, u32* pre, u32 pn, Vec<u32>& paths, Vec<lookup::ClassId>& cls,
               ActFn act = nullptr, void* ctx = nullptr, u32 fuel = 1000) const;
  // Layouts.dynInUnion in Types.lean (S56): an object of the type has a union with a member that is or has an object of
  // a dynamic class.
  bool dynInUnion(Types& types, TypeId ty, u32 fuel = 1000) const;
  bool dynAny(Types& types, TypeId ty, u32 fuel = 1000) const;
  // Appends the empty class subobjects of an object, shifted by `at` (Layouts.emptiesOf).
  void emptiesOf(const Target& t, const Types& types, TypeId ty, u64 at, Vec<u64>& off, Vec<lookup::ClassId>& cls) const;
};

namespace dyncast {
struct DynClass;
struct DynSub;
}
namespace except {
struct ExcClass;
struct ExcBase;
}

// NotConstant in Elab.lean: why an expression is not a core constant expression ([expr.const.core]/2), or not in the
// reference yet (Unknown, TempResult, TempPtr, DynUnknownVia, ConstexprCall, NotYet; NotConstant.stops). StaticVar,
// Limit, Operation and NotYet are met by the machine's constant mode (S52), the last three with a message.
enum class NotConst : u8 { Call, Read, Exception, Modification, Undefined, Automatic, Inactive, Unspecified, UnknownRef, ReadTemp, Upcast, Downcast, TempResult, TempPtr,
                           DynUnknown, DynUnknownVia, VirtualUnknown, Destruction, PlacementNew, VoidPtr, NewStorage, DeleteStorage, DynamicResult, BadCast, BadCastUnreachable, BadTypeid, UndefinedConstexpr, ConstexprCall,
                           StaticVar, Limit, Operation, NotYet, Unknown, NonUnique, LocalResult, ErroneousResult,
                           BadArrayNewLength, BadArrayNewLengthUnreachable };

// couldOverlap in Elab.lean (S53; S54: shared by semantic analysis's cmpPtr and the machine's nonUnique): whether one
// string literal object could hold the code units `xs` (`xn` of them) and `ys` with the element `i` of the first and
// `j` of the second at one offset ([lex.string]/9, [intro.object]/9).
inline bool couldOverlapUnits(const u64* xs, u32 xn, const u64* ys, u32 yn, u32 i, u32 j) {
  long long d = (long long)i - (long long)j;
  for (u32 k = 0; k < xn; k++) {
    long long m = (long long)k - d;
    if (m >= 0 && m < (long long)yn && xs[k] != ys[u32(m)]) return false;
  }
  return true;
}

// CVal in Elab.lean as it crosses the boundary of the machine's constant mode (S53): an integer, `bool`, enumeration or
// floating-point value (`v`); a pointer value, the null pointer value or one to or past the element `idx` of the array
// object with `bound` elements (`single`: the object itself, not an array element) at `path` in the object of its root,
// an object (`obj`, with static storage duration if `isStatic`), a string literal object (the TK::StrLit expression
// `strE`) or a type_info object (of type `ti`); a pointer to data member value (the null member pointer value, or the
// class and steps of memptr::MemPtrV).
struct ConstScalar {
  enum class K : u8 { Int, Ptr, MemPtr };
  enum class Root : u8 { Obj, Str, TypeInfo };
  K k = K::Int;
  u64 v = 0;
  bool null = true;
  Root root = Root::Obj;
  Obj obj{};
  bool isStatic = false;
  u32 strE = 0xffffffffu;
  u32 strEv = 0xffffffffu;   // S54: the evaluation of the string-literal (CRoot.str's identity), none if 0xffffffff
  TypeId ti = 0;
  u32 path[kMaxPath] = {};
  u32 pathN = 0;
  u32 idx = 0, bound = 0;
  bool single = false;
  bool mpNull = true;
  lookup::ClassId mpCls{};
  u32 mpSteps[kMaxPath] = {};
  u32 upN = 0, downN = 0, memberN = 0;
  lookup::FunId fn{};   // S92 (CPtr.fn): with K::Ptr and `null` false, the pointer to this function (none: an object pointer)
};

// S85 (PadStep.fold in Elab.lean): a range [lo, hi) of bytes, by their offsets from a subobject, with the padding state `k`
// (a repr::PadK) and its byte `v` (repr::Pad).
struct PadRange { u64 lo, hi; u8 k, v; };

struct Program {
  Layouts layouts;
  Vec<TExpr> exprs;
  Vec<u32> args;
  Vec<u64> units;        // code units of string literals
  Vec<u64> caseVals;     // case constants of switches
  Vec<TStmt> stmts;
  Vec<u32> lists;
  Vec<TFun> funs;
  Vec<TParam> params;
  Vec<TGlobal> globals;
  Vec<TInit> inits;
  Vec<u32> paths;
  Vec<PadRange> padRanges;          // S85: the ranges of the folded forms' padding steps (TK::Padding, `op` 1)
  Vec<DtorInfo> dtors;
  Vec<DtorPart> dtorParts;
  Vec<VTable> vtables;              // the polymorphic classes, with their final overriders
  Vec<FinalOverrider> overriders;
  // The table of functions (entities.h), each by its key; a function has at most one definition
  // in `funs`, the one `defOf` gives by its ID (NONE for none; Program.def? in Elab.lean).
  lookup::FunTable functions;
  Vec<u32> defOf;
  lookup::FunId main;   // the function `main` ([basic.start.main]/1)
  lookup::Vars vars;    // the table of variables, each by its key (MODEL.md 3)
  // The classes with a constructor that is not trivial ([class.cdtor]/1; Program.nontrivialCtors).
  Vec<lookup::ClassId> nontrivialCtors;
  // The polymorphic classes, each with its base class subobjects in `dynSubs`, for the run-time check of
  // dynamic_cast ([expr.dynamic.cast]/9; Program.dynClasses, dyncast.h).
  Vec<dyncast::DynClass> dynClasses;
  Vec<dyncast::DynSub> dynSubs;
  // The handlers of the try blocks (TS::Try).
  Vec<THandler> handlers;
  // The classes thrown as objects or through pointers, each with its unambiguous public base classes
  // in `excBases`, for the match of handlers ([except.handle]/3; Program.excClasses, except.h).
  Vec<except::ExcClass> excClasses;
  Vec<except::ExcBase> excBases;
  // Whether the stack is unwound before std::terminate when no handler is found, also for the
  // initialization of a non-block variable ([except.handle]/8; Program.unwindUncaught).
  bool unwindUncaught = false;
  // The exception a failed dynamic_cast to a reference type throws ([expr.dynamic.cast]/10), if the
  // program has such a cast: the throw-expression `throw std::bad_cast()` of the implementation's
  // std::bad_cast (component 12), elaborated at the end of translation (Program.badCast); NONE otherwise.
  u32 badCast = 0xffffffffu;
  // The exception a typeid of a possibly-parenthesized `*e` throws when `e` is the null pointer value
  // ([expr.typeid]/3): `throw std::bad_typeid()`, decided as badCast is (Program.badTypeid); NONE otherwise.
  u32 badTypeid = 0xffffffffu;
  // S64: the exception an array new-expression throws for an invalid bound at run time ([expr.new]/8): `throw
  // std::bad_array_new_length()` of the implementation's <new> if it defines the class (Program.badArrayNewLength); NONE
  // otherwise (an invalid bound then stops).
  u32 badArrayNewLength = 0xffffffffu;
  // S64: the records of the TK::NewArray nodes.
  Vec<NewArr> newArrs;
  // The types of the type_info objects ([expr.typeid]/1; Program.typeInfos): entry `k` is the global
  // Obj::ofTypeInfo(k), its name the Itanium mangled name in its initialization.
  Vec<TypeId> typeInfos;
  // The complete objects that are const objects ([basic.type.qualifier]/1; Program.constObjs): the variables
  // of a const-qualified type or an array type of const elements, parameters and handlers' variables
  // included, the temporaries a reference to const binds, and the type_info objects; the machine makes each a
  // const object at the end of its initialization ([dcl.type.cv]/4).
  Vec<Obj> constObjs;
  // S77: the variables whose alignment-specifiers give them an alignment ([dcl.align]/4; Program.objAligns), with it: the
  // machine aligns their storage to the larger of it and their type's (Alloc::declAlign, storageBaseAlign).
  Vec<Obj> alignObjs;
  Vec<u64> alignVals;
  // S78 (Program.vdeallocs): each class with a virtual destructor with its deallocation function ([class.dtor]/15): a
  // single-object delete expression through a class with a virtual destructor calls the dynamic type's ([expr.delete]/8).
  Vec<VDealloc> vdeallocs;
  // The objects with static storage duration that have constant destruction and whose destruction invokes a
  // user-provided constexpr destructor (Program.constDestruction, S55): destroyed at termination after every other
  // object with static storage duration ([basic.start.term]/3).
  Vec<Obj> constDestruction;
  // S58 (MODEL.md 9.2's S58 [D]): the machine's constant mode's inputs at the end of translation, for
  // [basic.start.term]/3's evaluation at termination of [expr.const.defns]/3's hypothetical destruction of an object not
  // usable in constant expressions (Program.consts, callWhys, potential and the limits in Elab.lean; ProgQuery in
  // machine.cpp), which DeclSink::end writes while Sema exists: what an invocation of each function meets, by its index
  // (Env.constCallWhy; the machine asks only of a call that is not virtual), whether each variable is not usable in
  // constant expressions, by its index (Env.notUsable), what ConstQuery::outside answers of each object constant
  // evaluation knows (Consts.vals, Consts.types: its type, usability, and the values of its scalars by their paths, in
  // endScalars from `valsFrom`, `valsN` of them, their paths in endPaths), the implementation's type_info::operator==,
  // std::type_info (`endTypeInfoCls` NONE for none) and whether std::bad_cast is defined, and the policy's limits.
  struct EndObj { Obj obj; TypeId ty; bool usable, ok; const char* why; u32 valsFrom, valsN; };
  struct EndScalar { u32 pathFrom, pathN; ConstScalar c; };
  Vec<NotConst> endCallWhy;
  Vec<u8> endNotUsable;
  Vec<EndObj> endObjs;
  Vec<EndScalar> endScalars;
  Vec<u32> endPaths;
  lookup::FunId endTypeInfoEq{};
  lookup::ClassId endTypeInfoCls{};
  bool endBadCast = false;
  bool endBadArrayNewLength = false;   // S64: Consts.badArrayNewLength at the end of translation
  // Consts.userDtors at the end: the classes whose destruction invokes a function that is not constexpr, which have no
  // constant destruction (destroysUser in Machine.lean).
  Vec<lookup::ClassId> endUserDtors;
  u32 constexprDepth = 512, constexprSteps = 1048576;
  const TFun* def(lookup::FunId f) const { return f.v < defOf.n && defOf[f.v] != NONE ? &funs[defOf[f.v]] : nullptr; }
};

// Phase 7 one declaration at a time: each top-level declaration is analyzed as soon as it is
// parsed, then the translation unit is checked as a whole. Mirrors translate in
// formal/Cxx/Translate.lean.
// `lib`: the tokens of the library's unit of <typeinfo> (component 12), preprocessed on its own, added
// after the program's last declaration when a dynamic_cast to a reference type needs std::bad_cast and
// the unit has not included it (translateWithLog in Translate.lean).
bool translate(const Target& t, const Dialect& dialect, const Policy& policy, const Vec<lex::Token>& toks,
               Types& types, Ast& ast, Program& prog, Diag& diag, const LookupOptions* opts = nullptr,
               const Vec<lex::Token>* lib = nullptr);

// ---- execution -----------------------------------------------------------------------

// Writes the program's output to `out` and one line describing the outcome to `outcome`,
// as kijunref's `run` mode does. Returns the process exit status for the tool.
int run(const Target& t, const Program& prog, const Types& types, FILE* out, FILE* outcome);

// ConstQuery in Elab.lean (S52, DESIGN.md component 7): what the machine's constant mode needs to evaluate an expression
// at a point of semantic analysis, which Sema gives it: the program's snapshot there (`prog` as analysis has built it, its
// definitions those `def` gives: the functions whose definitions have ended, Env.defined), what an invocation of each
// function meets ([expr.const.core]/2, Env.callWhy), which variables are not usable in constant expressions
// (Env.notUsable), what constant evaluation knows of an object whose lifetime did not begin within the evaluation
// (Consts: its type and its scalars' values by their paths), and the policy's limits ([implimits]).
struct ConstQuery {
  u32 depth = 512;
  u32 steps = 1048576;
  virtual ~ConstQuery() = default;
  // Env.constCallWhy (S55): Env.callWhy, NotYet for a member function of the implementation's library.
  virtual NotConst callWhy(lookup::FunId f) const = 0;
  virtual const TFun* def(lookup::FunId f) const = 0;
  virtual bool notUsable(lookup::VarId v) const = 0;
  // The object `o` whose lifetime did not begin within the evaluation: false if constant evaluation does not know its
  // type. Otherwise its type, whether it is usable in constant expressions, and, if it is, its scalars' values (`ok`
  // false where constant evaluation has none, with the case in `why`); S53: of every kind, pointers and pointers to
  // members included.
  struct Scalar { u32 pathFrom, pathN; ConstScalar c; };
  // Whether a parameter of the type is destroyed at the end of the full-expression containing the call ([expr.call]/7),
  // as the policy decides it at run time (Sequencing.withParamEnds; S55).
  virtual bool paramAtEnd(TypeId ty) const = 0;
  // S58: the query of the machine at termination (ProgQuery): its program is the executed one, whose parameters' points of
  // destruction the sequencing step decided (TParam.atEnd), so paramAtEnd is not asked.
  virtual bool sequenced() const { return false; }
  // Consts.typeInfoEq, Consts.typeInfoCls, Consts.badCast (S50, S56): the implementation's type_info::operator== and
  // std::type_info once complete, and whether std::bad_cast is defined at the point.
  virtual lookup::FunId typeInfoEq() const = 0;
  virtual bool typeInfoClass(lookup::ClassId& out) const = 0;
  virtual bool badCastDefined() const = 0;
  // S64: Consts.badArrayNewLength: whether the implementation's std::bad_array_new_length is defined at the point.
  virtual bool badArrayNewLengthDefined() const = 0;
  virtual bool outside(const Obj& o, TypeId& ty, bool& usable, Vec<Scalar>& vals, Vec<u32>& paths, bool& ok,
                       const char*& why) const = 0;
};
// The outcome of the constant mode: the integer value (an integer, `bool`, enumeration, or a floating-point value by its
// encoding, as constEval gives them), or the rule it meets (`why`, with the machine's message for Limit, Operation and
// NotYet).
struct ConstResult {
  bool ok = false;
  u64 v = 0;
  ConstScalar c;   // S53: the value of every kind (`v` that of an integer)
  NotConst why = NotConst::Unknown;
  char msg[600] = {0};
};
// NotConstant.message in Elab.lean (S58: shared by Sema and the machine's termination pass).
inline const char* notConstMessage(NotConst r) {
  switch (r) {
    case NotConst::Call: return "it invokes a non-constexpr function ([expr.const.core]/2)";
    case NotConst::Read: return "it applies the lvalue-to-rvalue conversion to a variable that is not usable in constant expressions ([expr.const.core]/2, [expr.const.init]/7)";
    case NotConst::Exception: return "it constructs an exception object that its evaluation does not destroy, or rethrows ([expr.const.core]/2)";
    case NotConst::Modification: return "it modifies an object whose lifetime did not begin within its evaluation ([expr.const.core]/2)";
    case NotConst::Undefined: return "an operation it evaluates has undefined behavior, or a finite arithmetic operation gives a result that is not ([expr.const.core]/2)";
    case NotConst::Automatic: return "the address of an object with automatic storage duration is not constexpr-representable at namespace scope ([expr.const.init]/2, /3, /4)";
    case NotConst::Inactive: return "it applies the lvalue-to-rvalue conversion to a non-active member of a union ([expr.const.core]/2)";
    case NotConst::Unspecified: return "the result of an equality or relational operator it evaluates is unspecified ([expr.const.core]/2, [expr.eq]/4, /5, [expr.rel]/5)";
    case NotConst::UnknownRef: return "it uses a reference that is not usable in constant expressions, which is treated as binding to an unspecified object ([expr.const.core]/9, [expr.const.init]/7)";
    case NotConst::ReadTemp: return "it applies the lvalue-to-rvalue conversion to a temporary object that is not usable in constant expressions, not being of a const-qualified type ([expr.const.core]/2, [expr.const.init]/8)";
    case NotConst::Upcast: return "it converts a pointer that does not point to an object of the derived class, such as a pointer past the end of an object, to a pointer to a base class, which has undefined behavior ([expr.const.core]/2, [conv.ptr]/3, [defns.undefined])";
    case NotConst::Downcast: return "it casts a pointer or an lvalue of a base class that does not point to or designate a base class subobject of an object of the derived class to the derived class, which has undefined behavior ([expr.const.core]/2, [expr.static.cast]/10, /2)";
    case NotConst::TempResult: return "its result points into a temporary object whose lifetime ended at the end of the full-expression, and the draft does not specify that temporary's storage duration (CWG1634)";
    case NotConst::TempPtr: return "a temporary object created within it holds a pointer into another such temporary, which the subset's constant evaluation does not represent (MODEL.md 9.2)";
    case NotConst::DynUnknown: return "it applies a dynamic_cast or typeid to a glvalue that refers to an object whose dynamic type is constexpr-unknown, a variable that is not usable in constant expressions ([expr.const.core]/2, /9)";
    case NotConst::VirtualUnknown: return "it invokes a virtual function for an object whose dynamic type is constexpr-unknown, an object that is not usable in constant expressions ([expr.const.core]/2, /9)";
    case NotConst::Destruction: return "it invokes a destructor, or calls a pseudo-destructor, for an object whose lifetime did not begin within its evaluation ([expr.const.core]/2)";
    case NotConst::NewStorage: return "it evaluates a new-expression whose allocated storage is not deallocated within its evaluation ([expr.const.core]/2)";
    case NotConst::DeleteStorage: return "it evaluates a delete-expression that does not deallocate a region of storage allocated within its evaluation ([expr.const.core]/2)";
    case NotConst::DynamicResult: return "its result points to or past an object with dynamic storage duration, which is not constexpr-referenceable where the result is used ([expr.const.init]/2, /3, [basic.compound]/6)";
    case NotConst::PlacementNew: return "it evaluates a placement new-expression whose placement argument does not point to an object transparently replaceable by the object the new-expression creates ([basic.life]/9) in storage whose duration began within its evaluation ([expr.const.core]/2)";
    case NotConst::VoidPtr: return "it converts a pointer to void that is not a null pointer value and does not point to an object whose type is similar to the target type ([expr.const.core]/2, [expr.static.cast]/12)";
    case NotConst::DynUnknownVia: return "a dynamic_cast or typeid it evaluates depends on the dynamic type of an object that is not usable in constant expressions, which the subset reads as constexpr-unknown ([expr.const.core]/2, /9; MODEL.md 9.2 [I])";
    case NotConst::BadCast: return "a dynamic_cast to a reference type it evaluates fails and throws an exception of a type that would match a handler of type std::bad_cast, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.dynamic.cast]/10)";
    case NotConst::BadCastUnreachable: return "a dynamic_cast to a reference type it evaluates fails and would throw an exception of type std::bad_cast, where no definition of the exception type is reachable ([expr.const.core]/2, [expr.dynamic.cast]/10)";
    case NotConst::BadArrayNewLength: return "it evaluates an array new-expression whose bound's value is invalid, which throws an exception of a type that would match a handler of type std::bad_array_new_length, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.new]/8)";
    case NotConst::BadArrayNewLengthUnreachable: return "it evaluates an array new-expression whose bound's value is invalid, which would throw an exception of a type that would match a handler of type std::bad_array_new_length, where no definition of the exception type is reachable ([expr.const.core]/2, [expr.new]/8)";
    case NotConst::BadTypeid: return "a typeid it evaluates applies to the null pointer value as the operand of '*' and throws an exception of a type that would match a handler of type std::bad_typeid, constructing an exception object its evaluation does not destroy ([expr.const.core]/2, [expr.typeid]/3)";
    case NotConst::UndefinedConstexpr: return "it invokes a constexpr function no definition of which precedes the point where it is evaluated, an undefined constexpr function ([expr.const.core]/2; MODEL.md 9.2 [I])";
    case NotConst::ConstexprCall: return "it invokes a constexpr function, and the constant evaluation of a call of a constexpr function is not in the reference yet (MODEL.md 9.2)";
    case NotConst::NonUnique: return "it compares for equality pointers into two string literal objects, potentially non-unique objects associated with different evaluations of string-literals, that could both point to the same offset within one such object ([expr.const.core]/2, [basic.compound]/4, [lex.string]/9)";
    case NotConst::LocalResult: return "its result points to or past an object with automatic storage duration created within its evaluation, which is not constexpr-referenceable where the result is used ([expr.const.init]/2, /3, [basic.compound]/6)";
    case NotConst::ErroneousResult: return "its result object has a constituent value that is erroneous: a scalar its initialization does not initialize ([expr.const.const]/4, [intro.object]/12, [basic.indet]/1)";
    case NotConst::StaticVar: return "control passes through a declaration of a block variable with static storage duration that is not usable in constant expressions ([expr.const.core]/2)";
    default: return "the subset cannot decide";
  }
}
// NotConstant.stops in Elab.lean: whether a verdict leaves the constant evaluation not in the reference yet rather than the
// program ill-formed.
inline bool notConstStops(NotConst r) {
  return r == NotConst::Unknown || r == NotConst::TempResult || r == NotConst::TempPtr || r == NotConst::DynUnknownVia ||
         r == NotConst::ConstexprCall || r == NotConst::NotYet;
}
// constEvalCall in Const.lean: `e` evaluated as a core constant expression in the machine's constant mode
// ([expr.const.core]/2, [dcl.constexpr]/4), at the point the query describes.
void constEvalCall(const Target& t, const Program& prog, Types& types, const ConstQuery& q, u32 e, ConstResult& out);
// A constituent value of the result object of constEvalObj (S55): its path from the subobject (in `paths`) and value.
struct ConstObjVal { u32 pathFrom, pathN; ConstScalar c; };
// constEvalObj in Const.lean (S55): the initialization of the subobject at `path`, of class type, of an object of type
// `ty` by the class prvalue `e`, the result object that of `obj` if given; its constituent values in `vals` (`out.ok`),
// or the rule it meets (`out.why`). S85: the result object's storage begins with the padding state the object's storage has
// at run time (resultPad), and `pads` gets the padding states the initialization gave the subobject's bytes, by their offsets
// from it (foldedPads), `padsKnown` false where the machine does not know them.
void constEvalObj(const Target& t, const Program& prog, Types& types, const ConstQuery& q, const Obj* obj, bool isStatic,
                  TypeId ty, const u32* path, u32 pathN, u32 e, ConstResult& out, Vec<ConstObjVal>& vals, Vec<u32>& paths,
                  bool& padsKnown, Vec<PadRange>& pads);
// constEvalDestroy in Const.lean (S55): [expr.const.defns]/3's hypothetical expression destroying the object `o`.
void constEvalDestroy(const Target& t, const Program& prog, Types& types, const ConstQuery& q, const Obj& o, bool isStatic,
                      TypeId ty, ConstResult& out);

// Integer arithmetic of the abstract machine, shared by constant evaluation and execution
// (mirrors formal/Cxx/Sema/IntArith.lean). Values are 64-bit patterns extended per their
// type. On an undefined operation the functions return false and set `rule` and `what`.
struct Undefined {
  const char* rule;
  const char* what;
};
u64 convertBits(const Target& t, Basic to, u64 v);
bool arithInt(const Target& t, IntOp op, Basic ty, u64 a, u64 b, u64& out, Undefined& u);
bool negInt(const Target& t, Basic ty, u64 v, u64& out, Undefined& u);
bool shiftInt(const Target& t, bool left, Basic ty, Basic countTy, u64 x, u64 y, u64& out, Undefined& u);
bool cmpInt(const Target& t, CmpOp op, Basic ty, u64 a, u64 b);
// The value of an EnumConv node applied to `v`; false if the value is outside the range of
// an enumeration without a fixed underlying type ([expr.static.cast]/8).
struct TExpr;
bool enumConvert(const Target& t, const TExpr& x, u64 v, u64& out);

// Floating-point arithmetic of the abstract machine (mirrors formal/Cxx/Sema/FloatArith.lean).
// A value is its encoding in the format of its type; nothing is computed with the host's
// floating point. On an undefined operation the functions return false and set `u`.
FloatFormat formatOf(const Target& t, Basic b);
bool arithFloat(FloatFormat f, FloatOp op, u64 x, u64 y, u64& out, Undefined& u);
u64 negFloat(FloatFormat f, u64 x);
bool cmpFloat(FloatFormat f, CmpOp op, u64 x, u64 y);
bool isFiniteFloat(FloatFormat f, u64 x);
u64 convertFloat(FloatFormat src, FloatFormat dst, u64 x);
// [expr.const.core]/2: whether an arithmetic expression with these operands and result can
// be part of a core constant expression.
bool floatConstantOk(FloatFormat f, const u64* operands, u32 n, u64 r);
// A conversion between two arithmetic types of which at least one is floating, on values
// as the machine holds them (integers as sign- or zero-extended bits).
bool convFloat(const Target& t, Basic to, Basic from, u64 v, u64& out, Undefined& u);
// S65 (FloatArith.boundValue): an array new-expression's bound of a floating-point type, judged before its conversion.
bool boundValueFloat(FloatFormat f, u64 x, bool& neg, bool& big, u64& mag);
// Whether the integer `v` of type `from` converts to the format and back unchanged.
bool intRoundTrips(const Target& t, FloatFormat f, Basic from, u64 v);

// Properties of fundamental types, [basic.fundamental], [conv.rank], [conv.prom].
bool isFloating(Basic b);
u32 floatRank(Basic b);
bool isInteger(Basic b);
u32 bitsOf(const Target& t, Basic b);
bool isSignedBasic(const Target& t, Basic b);

// S65 (uninitPaths, buildZeroes in Elab.lean): whether initializations mark a subobject not zero-initialized
// (TK::Uninit), also within the Builds among them that initialize a subobject in place; a Build that has one does not
// zero-initialize its object as a whole first (its Zero steps zero the rest, Sema::zeroSplit).
inline bool hasUninit(const Program& prog, u32 from, u32 n, u32 fuel = 1000) {
  if (fuel == 0) return false;
  for (u32 i = 0; i < n; i++) {
    const TExpr& x = prog.exprs[prog.inits[from + i].e];
    if (x.kind == TK::Uninit) return true;
    const TExpr* b = x.kind == TK::Build ? &x : x.kind == TK::InThis && prog.exprs[x.a].kind == TK::Build ? &prog.exprs[x.a] : nullptr;
    if (b && hasUninit(prog, b->argsFrom, b->argsN, fuel - 1)) return true;
  }
  return false;
}
inline bool buildZeroes(const Program& prog, const TExpr& x) { return !hasUninit(prog, x.argsFrom, x.argsN); }

}  // namespace lang
