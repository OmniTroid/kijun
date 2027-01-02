#pragma once
#include "lang.h"

// The names of the type_info objects ([type.info]: name(), an implementation-defined NTBS): the Itanium
// C++ ABI's mangling of the subset's types (<type>, 5.1.5), as Clang and GCC give it, a policy entry of
// DESIGN.md component 12. A pure function of the type and of what semantic analysis knows of the
// program's classes, enumerations, namespaces and functions (Ctx). Mirrors formal/Cxx/Sema/Mangle.lean:
// a form not checked against both compilers fails with the reason, and semantic analysis stops the
// program that has a type_info object of such a type.
namespace lang::mangle {

using lookup::ClassId;
using lookup::EnumId;
using lookup::FunId;
using lookup::NsId;

// Where a class, an enumeration, a namespace or a function is declared (Parent).
enum class PK : u8 { Global, Ns, Cls, Fn };
struct Parent {
  PK k = PK::Global;
  u32 id = 0xffffffffu;
};
// A class or an enumeration: its name and where it is declared (Ent); for an unnamed member class or
// enumeration, its number among the unnamed classes and enumerations of its class in lexical order
// (<unnamed-type-name>, 5.1.5.5), anonymous unions counted, as Clang and GCC count them.
struct Ent {
  Str name;
  Parent parent;
  bool unnamed = false;
  u32 unnamedK = 0;
};
// A function whose body declares a local class or enumeration (FunEnc): its name, where it is
// declared, whether its name has internal linkage by `static` (`L`), its parameter types unless it has
// none in its encoding, its qualifiers.
struct FunEnc {
  Str name;
  Parent parent;
  bool hasParams = true;
  const TypeId* params = nullptr;
  u32 paramsN = 0;
  bool isConst = false;
  int rq = -1;
  bool internal = false;
};
// What semantic analysis knows of the program (Ctx); each answer false with the reason when the form
// is not in the reference yet.
struct Ctx {
  virtual bool cls(ClassId c, Ent& out, const char*& why) const = 0;
  virtual bool enm(EnumId e, Ent& out, const char*& why) const = 0;
  // a namespace: whether it is named, its name, where it is declared
  virtual bool ns(NsId n, bool& named, Str& name, Parent& parent, const char*& why) const = 0;
  virtual bool isStd(NsId n) const = 0;
  virtual bool fn(FunId f, FunEnc& out, const char*& why) const = 0;
  virtual ~Ctx() = default;
};

// A substitution candidate (Key): a type other than a builtin type (interned, so by its id), a
// const-qualified type, a class or an enumeration, a namespace.
enum class KK : u8 { Ty, Konst, Cls, Enm, Ns };
struct Key {
  KK k;
  u32 id;
  bool operator==(const Key& o) const { return k == o.k && id == o.id; }
};

struct Mangler {
  const Types& types;
  const Ctx& C;
  Vec<Key> subs;
  Vec<char> out;
  const char* why = nullptr;
  Mangler(const Types& t, const Ctx& c) : types(t), C(c) {}
  ~Mangler() {
    free(subs.p);
    free(out.p);
  }
  bool fail(const char* w) {
    if (!why) why = w;
    return false;
  }
  void put(const char* s) {
    for (; *s; s++) out.push(*s);
  }
  void put(Str s) {
    for (u32 i = 0; i < s.n; i++) out.push(s.p[i]);
  }
  void putNum(u64 n) {
    char b[24];
    snprintf(b, sizeof b, "%llu", (unsigned long long)n);
    put(b);
  }
  // <source-name>
  void source(Str n) {
    putNum(n.n);
    put(n);
  }
  // <unnamed-type-name> (utName): Ut_ for the first unnamed type of a class, Ut <n-2> _ for the n-th
  void utName(u32 k) {
    put("Ut");
    if (k > 0) putNum(k - 1);
    put("_");
  }
  // The <unqualified-name> of a class or an enumeration (unq)
  void unq(const Ent& e) {
    if (e.unnamed) utName(e.unnamedK);
    else source(e.name);
  }
  // The <unqualified-name> of a function (funName): its <source-name>, aS for operator=
  bool funName(Str n) {
    if (n == Str("operator=")) {
      put("aS");
      return true;
    }
    if (n.n >= 8 && Str(n.p, 8) == Str("operator")) return fail("a local class of an operator function other than operator=");
    source(n);
    return true;
  }
  static const char* builtin(Basic b) {
    switch (b) {
      case Basic::Void: return "v";
      case Basic::Bool: return "b";
      case Basic::Char: return "c";
      case Basic::SChar: return "a";
      case Basic::UChar: return "h";
      case Basic::Short: return "s";
      case Basic::UShort: return "t";
      case Basic::Int: return "i";
      case Basic::UInt: return "j";
      case Basic::Long: return "l";
      case Basic::ULong: return "m";
      case Basic::LLong: return "x";
      case Basic::ULLong: return "y";
      case Basic::WChar: return "w";
      case Basic::Char8: return "Du";
      case Basic::Char16: return "Ds";
      case Basic::Char32: return "Di";
      case Basic::Float: return "f";
      case Basic::Double: return "d";
      case Basic::LongDouble: return "e";
      case Basic::NullptrT: return "Dn";
    }
    return "";
  }
  // <seq-id>: S_, S0_, S1_, ... (seqId); base 36, digits then capital letters
  void seqId(u32 i) {
    put("S");
    if (i > 0) {
      u32 n = i - 1;
      char b[16];
      u32 k = 0;
      do {
        u32 d = n % 36;
        b[k++] = static_cast<char>(d < 10 ? '0' + d : 'A' + d - 10);
        n /= 36;
      } while (n > 0);
      while (k > 0) out.push(b[--k]);
    }
    put("_");
  }
  // A candidate met before: its substitution (sub's first case).
  bool substituted(Key k) {
    for (u32 i = 0; i < subs.n; i++)
      if (subs[i] == k) {
        seqId(i);
        return true;
      }
    return false;
  }
  bool localFn(Parent p, bool& isLocal, FunId& f) {
    isLocal = false;
    for (u32 fuel = 1000; fuel > 0; fuel--) {
      if (p.k == PK::Fn) {
        isLocal = true;
        f = FunId{p.id};
        return true;
      }
      if (p.k != PK::Cls) return true;
      Ent e;
      if (!C.cls(ClassId{p.id}, e, why)) return false;
      p = e.parent;
    }
    return fail("a name nested too deeply");
  }
  // <prefix> (pfx)
  bool pfx(Parent p, u32 fuel) {
    if (fuel == 0) return fail("a name nested too deeply");
    if (p.k == PK::Global || p.k == PK::Fn) return true;
    if (p.k == PK::Ns) {
      if (C.isStd(NsId{p.id})) {
        put("St");
        return true;
      }
      Key k{KK::Ns, p.id};
      if (substituted(k)) return true;
      bool named;
      Str name;
      Parent q;
      if (!C.ns(NsId{p.id}, named, name, q, why)) return false;
      if (!pfx(q, fuel - 1)) return false;
      source(named ? name : Str("_GLOBAL__N_1"));
      subs.push(k);
      return true;
    }
    Key k{KK::Cls, p.id};
    if (substituted(k)) return true;
    Ent e;
    if (!C.cls(ClassId{p.id}, e, why)) return false;
    if (!pfx(e.parent, fuel - 1)) return false;
    unq(e);
    subs.push(k);
    return true;
  }
  // The <name> of a class or an enumeration (entName), its <unqualified-name> that of `n`.
  bool entName(Key key, const Ent& n, Parent p, u32 fuel) {
    if (fuel == 0) return fail("a name nested too deeply");
    if (substituted(key)) return true;
    bool isLocal;
    FunId f;
    if (!localFn(p, isLocal, f)) return false;
    if (isLocal) {
      put("Z");
      if (!encoding(f, fuel - 1)) return false;
      put("E");
      if (p.k == PK::Fn) unq(n);
      else {
        put("N");
        if (!pfx(p, fuel - 1)) return false;
        unq(n);
        put("E");
      }
    } else if (p.k == PK::Global) {
      unq(n);
    } else if (p.k == PK::Ns && C.isStd(NsId{p.id})) {
      put("St");
      unq(n);
    } else {
      put("N");
      if (!pfx(p, fuel - 1)) return false;
      unq(n);
      put("E");
    }
    subs.push(key);
    return true;
  }
  // <encoding> of a function (encoding): `L` before the unqualified name of one with internal linkage;
  // a member function of a local class has a <local-name> itself
  bool encoding(FunId f, u32 fuel) {
    if (fuel == 0) return fail("a name nested too deeply");
    FunEnc e;
    if (!C.fn(f, e, why)) return false;
    Vec<char> nm;
    {
      // the unqualified name, written aside: it comes after the prefix
      Vec<char> saved = out;
      out = Vec<char>{};
      if (e.internal) put("L");
      bool ok = funName(e.name);
      nm = out;
      out = saved;
      if (!ok) {
        free(nm.p);
        return false;
      }
    }
    auto putName = [&] {
      for (u32 i = 0; i < nm.n; i++) out.push(nm[i]);
    };
    bool good = true;
    if (e.parent.k == PK::Global) putName();
    else if (e.parent.k == PK::Ns && C.isStd(NsId{e.parent.id})) {
      put("St");
      putName();
    } else if (e.parent.k == PK::Ns) {
      put("N");
      good = pfx(e.parent, fuel - 1);
      if (good) {
        putName();
        put("E");
      }
    } else if (e.parent.k == PK::Cls) {
      bool isLocal;
      FunId g;
      good = localFn(e.parent, isLocal, g);
      if (good && isLocal) {
        put("Z");
        good = encoding(g, fuel - 1);
        if (good) put("E");
      }
      if (good) {
        put("N");
        if (e.isConst) put("K");
        if (e.rq == 0) put("R");
        if (e.rq == 1) put("O");
        good = pfx(e.parent, fuel - 1);
      }
      if (good) {
        putName();
        put("E");
      }
    } else {
      good = fail("a local function");
    }
    free(nm.p);
    if (!good) return false;
    if (e.hasParams) return params(e.params, e.paramsN, fuel - 1);
    return true;
  }
  // <bare-function-type> (params)
  bool params(const TypeId* ps, u32 n, u32 fuel) {
    if (fuel == 0) return fail("a name nested too deeply");
    if (n == 0) {
      put("v");
      return true;
    }
    for (u32 i = 0; i < n; i++)
      if (!type(ps[i], fuel - 1)) return false;
    return true;
  }
  // A type, const-qualified if `c` (qual): an array's qualification is its elements'.
  bool qual(bool c, TypeId t, u32 fuel) {
    if (fuel == 0) return fail("a type nested too deeply");
    if (!c) return type(t, fuel - 1);
    const Type& x = types[t];
    if (x.kind == TyKind::Array) {
      // the array of const elements, as Types interns it
      for (u32 i = 0; i < types.v.n; i++) {
        const Type& y = types.v[i];
        if (y.kind == TyKind::Array && y.c && y.inner == x.inner && y.bound == x.bound) return type(i, fuel - 1);
      }
      return fail("internal: an array of const elements that is not interned");
    }
    Key k{KK::Konst, t};
    if (substituted(k)) return true;
    put("K");
    if (!type(t, fuel - 1)) return false;
    subs.push(k);
    return true;
  }
  // <type> (type)
  bool type(TypeId t, u32 fuel) {
    if (fuel == 0) return fail("a type nested too deeply");
    const Type& x = types[t];
    switch (x.kind) {
      case TyKind::Basic: put(builtin(x.basic)); return true;
      case TyKind::Enum: {
        Ent e;
        if (!C.enm(x.enm, e, why)) return false;
        return entName(Key{KK::Enm, x.enm.v}, e, e.parent, fuel - 1);
      }
      case TyKind::Class: {
        Ent e;
        if (!C.cls(x.cls, e, why)) return false;
        return entName(Key{KK::Cls, x.cls.v}, e, e.parent, fuel - 1);
      }
      default: break;
    }
    if (x.kind == TyKind::Array && x.bound == 0)
      return fail("an array of unknown bound (its Itanium mangling not checked against Clang and GCC)");
    Key k{KK::Ty, t};
    if (substituted(k)) return true;
    switch (x.kind) {
      case TyKind::Ptr:
        put("P");
        if (!qual(x.c, x.inner, fuel - 1)) return false;
        break;
      case TyKind::Ref:
        put(x.bound == 1 ? "O" : "R");   // S90: an rvalue reference `O`
        if (!qual(x.c, x.inner, fuel - 1)) return false;
        break;
      case TyKind::Array:
        put("A");
        putNum(x.bound);
        put("_");
        if (!qual(x.c, x.inner, fuel - 1)) return false;
        break;
      case TyKind::MemPtr: {
        put("M");
        Ent e;
        if (!C.cls(x.cls, e, why)) return false;
        if (!entName(Key{KK::Cls, x.cls.v}, e, e.parent, fuel - 1)) return false;
        if (!qual(x.c, x.inner, fuel - 1)) return false;
        break;
      }
      case TyKind::Func:
        // S92: `FY ... E` for C language linkage (5.1.5.3), which Clang 21 and GCC 16 do not mangle: a stop (Mangle.lean)
        if (x.c) return fail("a function type with C language linkage (Clang and GCC mangle no 'Y', 5.1.5.3)");
        put("F");
        // S93: a const-qualified return type is `K <type>` (Mangle.lean)
        if (!qual(x.bound == 1, x.inner, fuel - 1)) return false;
        if (x.psN == 0) put("v");
        for (u32 k = 0; k < x.psN; k++)
          if (!type(types.params[x.ps + k], fuel - 1)) return false;
        put("E");
        break;
      default: return fail("internal: a type the mangling does not know");
    }
    subs.push(k);
    return true;
  }
};

// The mangled name of type `t` into `name` (mangle), or false with the reason in `why`.
inline bool mangle(const Types& types, const Ctx& C, TypeId t, Vec<char>& name, const char*& why) {
  Mangler m(types, C);
  if (!m.type(t, 10000)) {
    why = m.why ? m.why : "internal: a mangling that failed";
    return false;
  }
  for (u32 i = 0; i < m.out.n; i++) name.push(m.out[i]);
  return true;
}

}  // namespace lang::mangle
