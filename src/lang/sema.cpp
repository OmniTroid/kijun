// Mirrors formal/Cxx/Sema/Types.lean and Elab.lean: name lookup, types, value categories
// and the implicit conversions, producing a typed program.
#include "lookup.h"
#include "access.h"
#include "overload.h"
#include "entities.h"
#include "memptr.h"
#include "dyncast.h"
#include "except.h"
#include "adl.h"
#include "mangle.h"

namespace lang {
using lookup::ClassId;
using lookup::EnumId;

bool isInteger(Basic b) {
  return !(b == Basic::Void || b == Basic::Float || b == Basic::Double || b == Basic::LongDouble ||
           b == Basic::NullptrT);
}

// Width in bits ([basic.fundamental], implementation-defined).
u32 bitsOf(const Target& t, Basic b) {
  switch (b) {
    case Basic::Bool: case Basic::Char: case Basic::SChar: case Basic::UChar: case Basic::Char8: return 8;
    case Basic::Short: case Basic::UShort: case Basic::Char16: return 16;
    case Basic::Int: case Basic::UInt: return t.intBits;
    case Basic::Char32: return 32;
    case Basic::WChar: return t.wcharBits;
    case Basic::Long: case Basic::ULong: return t.longBits;
    case Basic::LLong: case Basic::ULLong: return t.llongBits;
    default: return 0;
  }
}

bool isSignedBasic(const Target& t, Basic b) {
  switch (b) {
    case Basic::SChar: case Basic::Short: case Basic::Int: case Basic::Long: case Basic::LLong: return true;
    case Basic::Char: return t.charSigned;
    case Basic::WChar: return t.wcharSigned;
    default: return false;
  }
}

// ---- object layout, [class.mem.general]/7, /24; [basic.align]; [expr.sizeof] ----------

const ClassLayout* Layouts::cls(lookup::ClassId id) const {
  for (u32 i = 0; i < classes.n; i++)
    if (classes[i].id == id) return &classes[i];
  return nullptr;
}

// Size and alignment. A class has the layout computed at its definition; an enumeration
// those of its underlying type ([dcl.enum]/6); a reference member is laid out as a pointer
// ([class.mem.general]/7). Policy (target, [basic.align]/1): a scalar is aligned to its size.
void Layouts::sizeAlign(const Target& t, const Types& types, TypeId ty, u64& size, u64& align) const {
  const Type& x = types[ty];
  switch (x.kind) {
    case TyKind::Basic: {
      u64 sz = x.basic == Basic::NullptrT ? 8 : isFloating(x.basic) ? formatOf(t, x.basic).width() / 8 : bitsOf(t, x.basic) / 8;
      size = sz;
      align = sz > 1 ? sz : 1;
      return;
    }
    case TyKind::Ptr: case TyKind::Ref: size = align = 8; return;
    // policy (target, Itanium C++ ABI): a pointer to data member is a ptrdiff_t offset
    case TyKind::MemPtr: size = align = 8; return;
    case TyKind::Array: sizeAlign(t, types, x.inner, size, align); size *= x.bound; return;
    case TyKind::Enum: {
      Basic b = Basic::Int;
      for (u32 i = 0; i < enums.n; i++)
        if (enums[i].id == x.enm) b = enums[i].underlying;
      size = align = bitsOf(t, b) / 8;
      return;
    }
    case TyKind::Class: {
      const ClassLayout* c = cls(x.cls);
      size = c ? c->size : 0;
      align = c ? c->align : 1;
      return;
    }
    case TyKind::Func: size = 0; align = 1; return;
  }
}
// The number of scalars (cells) of an object.
u32 Layouts::cellCount(const Types& types, TypeId ty) const {
  const Type& x = types[ty];
  if (x.kind == TyKind::Array) return x.bound * cellCount(types, x.inner);
  if (x.kind == TyKind::Class) {
    const ClassLayout* c = cls(x.cls);
    return c ? c->cellsN : 0;
  }
  return 1;
}
void Layouts::cellTypes(const Types& types, TypeId ty, Vec<TypeId>& out) const {
  const Type& x = types[ty];
  if (x.kind == TyKind::Array) {
    for (u32 i = 0; i < x.bound; i++) cellTypes(types, x.inner, out);
  } else if (x.kind == TyKind::Class) {
    if (const ClassLayout* c = cls(x.cls))
      for (u32 i = 0; i < c->cellsN; i++) out.push(cellTys[c->cellsFrom + i]);
  } else {
    out.push(ty);
  }
}
void Layouts::cellBits(const Types& types, TypeId ty, u32 base, Vec<u32>& w, Vec<u32>& loc) const {
  const Type& x = types[ty];
  if (x.kind == TyKind::Array) {
    u32 count = cellCount(types, x.inner);
    for (u32 i = 0; i < x.bound; i++) cellBits(types, x.inner, base + i * count, w, loc);
  } else if (x.kind == TyKind::Class) {
    if (const ClassLayout* c = cls(x.cls))
      for (u32 i = 0; i < c->cellsN; i++) {
        w.push(bitW[c->bitsFrom + i]);
        loc.push(bitLoc[c->bitsFrom + i] + base);
      }
  } else {
    w.push(0);
    loc.push(base);
  }
}
void Layouts::cellVariant(const Types& types, TypeId ty, Vec<u8>& out, bool nv) const {
  const Type& x = types[ty];
  if (x.kind == TyKind::Array) {
    for (u32 i = 0; i < x.bound; i++) cellVariant(types, x.inner, out);
  } else if (x.kind == TyKind::Class) {
    const ClassLayout* c = cls(x.cls);
    if (!c) return;
    if (c->isUnion) {
      for (u32 i = 0; i < c->cellsN; i++) out.push(1);
    } else {
      if (c->vptr) out.push(0);
      for (u32 k = 0; k < c->membersN; k++) {
        if (c->isVirtualSlot(k)) continue;
        cellVariant(types, member(*c, k), out, k < c->nbases);
      }
      // a most derived object's virtual base class subobjects (cellVariantS in Types.lean)
      if (!nv)
        for (u32 j = 0; j < c->vbasesN; j++)
          cellVariant(const_cast<Types&>(types), const_cast<Types&>(types).classT(vbase(*c, j)), out, true);
    }
  } else {
    out.push(0);
  }
}
// The number of cells of member `k` of an object of class `c` (Layouts.memberCells).
u32 Layouts::memberCells(const Types& types, const ClassLayout& c, u32 k) const {
  TypeId t = member(c, k);
  if (k < c.nbases) {
    if (c.isVirtualSlot(k)) return 0;
    const ClassLayout* b = cls(types[t].cls);
    return b ? b->nvCellsN() : 0;
  }
  return cellCount(types, t);
}
// The canonical path (Layouts.canon in Types.lean): a step through the place of a virtual base class
// among a class's bases, or through the index of one of its virtual base classes after its members, goes
// to that virtual base class subobject of the most derived object containing the subobject.
bool Layouts::canon(const Types& types, TypeId root, const u32* path, u32 n, u32* out, u32& outN, u32 cap) const {
  outN = 0;
  u32 md = 0;          // the length of the path of the most derived object containing the current one
  TypeId mdTy = root, ty = root;
  for (u32 i = 0; i < n; i++) {
    const Type& x = types[ty];
    u32 k = path[i];
    if (x.kind == TyKind::Array) {
      if (outN == cap) return false;
      out[outN++] = k;
      md = outN;
      ty = mdTy = x.inner;
      continue;
    }
    if (x.kind != TyKind::Class) {
      for (; i < n; i++) {
        if (outN == cap) return false;
        out[outN++] = path[i];
      }
      return true;
    }
    const ClassLayout* c = cls(x.cls);
    lookup::ClassId v{};
    if (c && c->isVirtualSlot(k)) v = types[member(*c, k)].cls;
    else if (c && k >= c->membersN && k - c->membersN < c->vbasesN) v = vbase(*c, k - c->membersN);
    if (c && v.v != NONE) {
      const ClassLayout* m = types[mdTy].kind == TyKind::Class ? cls(types[mdTy].cls) : nullptr;
      u32 j = NONE;
      for (u32 q = 0; m && q < m->vbasesN && j == NONE; q++)
        if (vbase(*m, q) == v) j = q;
      if (j == NONE) {
        for (; i < n; i++) {
          if (outN == cap) return false;
          out[outN++] = path[i];
        }
        return true;
      }
      outN = md;
      if (outN == cap) return false;
      out[outN++] = m->membersN + j;
      ty = const_cast<Types&>(types).classT(v);
      continue;
    }
    if (!c) {
      for (; i < n; i++) {
        if (outN == cap) return false;
        out[outN++] = path[i];
      }
      return true;
    }
    if (outN == cap) return false;
    out[outN++] = k;
    ty = k < c->membersN ? member(*c, k) : const_cast<Types&>(types).basic(Basic::Void);
    if (k >= c->nbases) {
      md = outN;
      mdTy = ty;
    }
  }
  return true;
}
// The empty class subobjects of an object of the type, by offset and class, shifted by `at`
// (Layouts.emptiesOf in Types.lean).
void Layouts::emptiesOf(const Target& t, const Types& types, TypeId ty, u64 at, Vec<u64>& off, Vec<lookup::ClassId>& cl) const {
  const Type& x = types[ty];
  if (x.kind == TyKind::Class) {
    if (const ClassLayout* c = cls(x.cls))
      for (u32 i = 0; i < c->emptiesN; i++) {
        off.push(at + emptyOff[c->emptiesFrom + i]);
        cl.push(emptyCls[c->emptiesFrom + i]);
      }
  } else if (x.kind == TyKind::Array) {
    u64 sz, al;
    sizeAlign(t, types, x.inner, sz, al);
    for (u32 i = 0; i < x.bound; i++) emptiesOf(t, types, x.inner, at + i * sz, off, cl);
  }
}
// The type of the subobject at `path`: array indices and member indices.
void Layouts::ownersOf(const Types& types, lookup::ClassId id, u32* pre, u32 pn, bool complete, Vec<u32>& out,
                       u32 fuel) const {
  const ClassLayout* c = cls(id);
  if (!c || fuel == 0 || pn >= kMaxPath) return;
  if (c->vptr) {
    out.push(pn);
    for (u32 i = 0; i < pn; i++) out.push(pre[i]);
  }
  for (u32 k = 0; k < c->nbases; k++) {
    TypeId bt = member(*c, k);
    if (c->isVirtualSlot(k) || types[bt].kind != TyKind::Class) continue;
    pre[pn] = k;
    ownersOf(types, types[bt].cls, pre, pn + 1, false, out, fuel - 1);
  }
  for (u32 j = 0; complete && j < c->vbasesN; j++) {
    pre[pn] = c->membersN + j;
    ownersOf(types, vbase(*c, j), pre, pn + 1, false, out, fuel - 1);
  }
}

void Layouts::dynObjs(Types& types, TypeId ty, bool nv, u32* pre, u32 pn, Vec<u32>& paths,
                      Vec<lookup::ClassId>& out, ActFn act, void* ctx, u32 fuel) const {
  if (fuel == 0 || pn >= kMaxPath) return;
  const Type& t = types[ty];
  if (t.kind == TyKind::Array) {
    for (u32 i = 0; i < t.bound; i++) {
      pre[pn] = i;
      dynObjs(types, t.inner, false, pre, pn + 1, paths, out, act, ctx, fuel - 1);
    }
    return;
  }
  if (t.kind != TyKind::Class) return;
  const ClassLayout* c = cls(t.cls);
  if (!c) return;
  if (c->isUnion) {
    // S60: those of the active member, a member subobject
    u32 k = act ? act(ctx, pre, pn) : 0xffffffffu;
    if (k >= c->membersN) return;
    pre[pn] = k;
    dynObjs(types, member(*c, k), false, pre, pn + 1, paths, out, act, ctx, fuel - 1);
    return;
  }
  if (c->dynamic && !nv) {
    paths.push(pn);
    for (u32 i = 0; i < pn; i++) paths.push(pre[i]);
    out.push(t.cls);
  }
  for (u32 k = 0; k < c->membersN; k++) {
    if (c->isVirtualSlot(k)) continue;
    pre[pn] = k;
    dynObjs(types, member(*c, k), k < c->nbases, pre, pn + 1, paths, out, act, ctx, fuel - 1);
  }
  for (u32 j = 0; !nv && j < c->vbasesN; j++) {
    pre[pn] = c->membersN + j;
    dynObjs(types, types.classT(vbase(*c, j)), true, pre, pn + 1, paths, out, act, ctx, fuel - 1);
  }
}

bool Layouts::dynAny(Types& types, TypeId ty, u32 fuel) const {
  if (fuel == 0) return true;
  const Type& t = types[ty];
  if (t.kind == TyKind::Array) return dynAny(types, t.inner, fuel - 1);
  if (t.kind != TyKind::Class) return false;
  const ClassLayout* c = cls(t.cls);
  if (!c) return true;
  if (c->dynamic) return true;
  for (u32 k = 0; k < c->membersN; k++)
    if (dynAny(types, member(*c, k), fuel - 1)) return true;
  // S60: through virtual base classes too (none for a class that is not dynamic)
  for (u32 j = 0; j < c->vbasesN; j++)
    if (dynAny(types, types.classT(vbase(*c, j)), fuel - 1)) return true;
  return false;
}

bool Layouts::dynInUnion(Types& types, TypeId ty, u32 fuel) const {
  if (fuel == 0) return true;
  const Type& t = types[ty];
  if (t.kind == TyKind::Array) return dynInUnion(types, t.inner, fuel - 1);
  if (t.kind != TyKind::Class) return false;
  const ClassLayout* c = cls(t.cls);
  if (!c) return true;
  for (u32 k = 0; k < c->membersN; k++)
    if (c->isUnion ? dynAny(types, member(*c, k), fuel - 1) : dynInUnion(types, member(*c, k), fuel - 1)) return true;
  for (u32 j = 0; j < c->vbasesN; j++)
    if (dynInUnion(types, types.classT(vbase(*c, j)), fuel - 1)) return true;
  return false;
}

TypeId Layouts::typeAt(const Types& types, TypeId ty, const u32* path, u32 n) const {
  for (u32 i = 0; i < n; i++) {
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      ty = x.inner;
    } else if (x.kind == TyKind::Class) {
      const ClassLayout* c = cls(x.cls);
      if (!c) return ty;
      if (path[i] >= c->membersN && path[i] - c->membersN < c->vbasesN)
        ty = const_cast<Types&>(types).classT(vbase(*c, path[i] - c->membersN));
      else
        ty = path[i] < c->membersN ? member(*c, path[i]) : const_cast<Types&>(types).basic(Basic::Void);
    } else {
      return ty;
    }
  }
  return ty;
}
// [I] The value a store gives a bit-field (bitValue in Types.lean; [expr.assign]/4, [dcl.init.general]/15.9).
u64 Layouts::bitValue(const Target& t, const Types& types, TypeId ty, u32 w, u64 v) const {
  Basic b = Basic::Int;
  if (types[ty].kind == TyKind::Basic) b = types[ty].basic;
  else if (types[ty].kind == TyKind::Enum)
    for (u32 i = 0; i < enums.n; i++)
      if (enums[i].id == types[ty].enm) b = enums[i].underlying;
  if (b == Basic::Bool) return v;
  // S82: a bit-field wider than its type holds its type's values, reduced at the width of its type (Layouts.valueWidth)
  if (w > bitsOf(t, b)) w = bitsOf(t, b);
  if (w >= 64 || w == 0) return v;
  u64 m = (1ull << w) - 1, x = v & m;
  if (isSignedBasic(t, b) && (x >> (w - 1)) & 1) x |= ~m;
  return x;
}
// S82: the width of the type of a bit-field of type `ty` (Layouts.fieldTypeBits in Types.lean: an enumeration's underlying type's,
// bool's its underlying type's), 0 for a type that is neither.
u32 Layouts::fieldTypeBits(const Target& t, const Types& types, TypeId ty) const {
  if (types[ty].kind == TyKind::Basic) return bitsOf(t, types[ty].basic);
  if (types[ty].kind == TyKind::Enum) {
    for (u32 i = 0; i < enums.n; i++)
      if (enums[i].id == types[ty].enm) return bitsOf(t, enums[i].underlying);
    return bitsOf(t, Basic::Int);
  }
  return 0;
}
// S82: the bits of a bit-field of type `ty` and width `w` that hold its value (Layouts.valueWidth in Types.lean; [class.bit]/1).
u32 Layouts::valueWidth(const Target& t, const Types& types, TypeId ty, u32 w) const {
  u32 b = fieldTypeBits(t, types, ty);
  return b == 0 || w < b ? w : b;
}
// S82: the alignment of the ABI's T' for a bit-field of width `w` wider than its type's size (wideAlign in Types.lean): the
// largest of long long, long, int, short and signed char whose size in bits is at most w.
u64 wideAlign(const Target& t, u64 w) {
  const Basic cands[] = {Basic::LLong, Basic::Long, Basic::Int, Basic::Short, Basic::SChar};
  for (Basic b : cands)
    if (bitsOf(t, b) <= w) return bitsOf(t, b) / 8;
  return 1;
}
// The bit-field at `path` ([class.bit]/1; Layouts.bitFieldAt in Types.lean).
u32 Layouts::bitFieldAt(const Types& types, TypeId ty, const u32* path, u32 n, TypeId& bt) const {
  for (u32 i = 0; i < n; i++) {
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) { ty = x.inner; continue; }
    if (x.kind != TyKind::Class) return 0;
    const ClassLayout* c = cls(x.cls);
    if (!c || path[i] >= c->membersN) return 0;
    if (i + 1 == n) {
      u32 w = width(*c, path[i]);
      if (w) bt = member(*c, path[i]);
      return w;
    }
    ty = member(*c, path[i]);
  }
  return 0;
}
// Index of the first cell of the subobject at `path`.
u32 Layouts::cellIndex(const Types& types, TypeId ty, const u32* path, u32 n) const {
  u32 r = 0;
  for (u32 i = 0; i < n; i++) {
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      r += path[i] * cellCount(types, x.inner);
      ty = x.inner;
    } else if (x.kind == TyKind::Class) {
      const ClassLayout* c = cls(x.cls);
      if (!c) return r;
      if (path[i] >= c->membersN) {
        // a virtual base class subobject of a most derived object, after its non-virtual part
        u32 j = path[i] - c->membersN;
        if (j >= c->vbasesN) return r;
        r += c->nvCellsN();
        for (u32 q = 0; q < j; q++) {
          const ClassLayout* v = cls(vbase(*c, q));
          r += v ? v->nvCellsN() : 0;
        }
        ty = const_cast<Types&>(types).classT(vbase(*c, j));
        continue;
      }
      if (c->isUnion || c->vptr) r++;   // the record of the active member, or of the dynamic type
      for (u32 k = 0; k < path[i]; k++) r += memberCells(types, *c, k);
      ty = member(*c, path[i]);
    } else {
      return r;
    }
  }
  return r;
}
// Offset in bytes of the subobject at `path`.
u64 Layouts::offsetOf(const Target& t, const Types& types, TypeId ty, const u32* path, u32 n) const {
  u64 r = 0;
  for (u32 i = 0; i < n; i++) {
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      u64 sz, al;
      sizeAlign(t, types, x.inner, sz, al);
      r += path[i] * sz;
      ty = x.inner;
    } else if (x.kind == TyKind::Class) {
      const ClassLayout* c = cls(x.cls);
      if (!c) return r;
      if (path[i] >= c->membersN) {
        u32 j = path[i] - c->membersN;
        if (j >= c->vbasesN) return r;
        r += vbaseOffs[c->vbasesFrom + j];
        ty = const_cast<Types&>(types).classT(vbase(*c, j));
        continue;
      }
      r += offsets[c->membersFrom + path[i]];
      ty = member(*c, path[i]);
    } else {
      return r;
    }
  }
  return r;
}

namespace {

u64 alignUp(u64 x, u64 a) { return a == 0 ? x : (x + a - 1) / a * a; }

// Integer conversion rank, [conv.rank]/1.
u32 rankOf(Basic b) {
  switch (b) {
    case Basic::Bool: return 0;
    case Basic::Char: case Basic::SChar: case Basic::UChar: case Basic::Char8: return 1;
    case Basic::Short: case Basic::UShort: case Basic::Char16: return 2;
    case Basic::Int: case Basic::UInt: case Basic::Char32: case Basic::WChar: return 3;
    case Basic::Long: case Basic::ULong: return 4;
    case Basic::LLong: case Basic::ULLong: return 5;
    default: return 0;
  }
}

Basic toUnsigned(Basic b) {
  switch (b) {
    case Basic::Int: return Basic::UInt;
    case Basic::Long: return Basic::ULong;
    case Basic::LLong: return Basic::ULLong;
    default: return b;
  }
}

// Whether every value of `from` is representable in `to`.
bool allFit(const Target& t, Basic to, Basic from) {
  if (to == Basic::Bool) return from == Basic::Bool;
  u32 tb = bitsOf(t, to), fb = from == Basic::Bool ? 1 : bitsOf(t, from);
  bool ts = isSignedBasic(t, to), fs = isSignedBasic(t, from);
  if (fs && !ts) return false;
  if (ts == fs) return fb <= tb;
  return fb < tb;  // unsigned source, signed target
}

// Integral promotion, [conv.prom].
Basic promote(const Target& t, Basic b) {
  if (b == Basic::Bool) return Basic::Int;
  if (b == Basic::Char8 || b == Basic::Char16 || b == Basic::Char32 || b == Basic::WChar) {
    static const Basic list[] = {Basic::Int, Basic::UInt, Basic::Long, Basic::ULong, Basic::LLong, Basic::ULLong};
    for (Basic c : list)
      if (allFit(t, c, b)) return c;
    return b;
  }
  if (rankOf(b) < rankOf(Basic::Int)) return allFit(t, Basic::Int, b) ? Basic::Int : Basic::UInt;
  return b;
}

bool isArith(Basic b) { return isInteger(b) || isFloating(b); }

// Usual arithmetic conversions for two integer types, [expr.arith.conv]/1.5.
Basic usualArith(const Target& t, Basic a, Basic b) {
  a = promote(t, a);
  b = promote(t, b);
  if (a == b) return a;
  bool sa = isSignedBasic(t, a), sb = isSignedBasic(t, b);
  if (sa == sb) return rankOf(a) >= rankOf(b) ? a : b;
  Basic s = sa ? a : b, u = sa ? b : a;
  if (rankOf(u) >= rankOf(s)) return u;
  if (allFit(t, s, u)) return s;
  return toUnsigned(s);
}

// The common type of the usual arithmetic conversions, [expr.arith.conv]/1. With a floating
// operand: the floating type of the higher floating-point conversion rank; the ranks of the
// standard floating-point types are ordered ([conv.rank]/2).
Basic usualArithAll(const Target& t, Basic a, Basic b) {
  if (!isFloating(a) && !isFloating(b)) return usualArith(t, a, b);
  if (a == b) return a;
  if (!isFloating(a)) return b;
  if (!isFloating(b)) return a;
  return floatRank(a) >= floatRank(b) ? a : b;
}

struct VarInfo {
  Str name;
  // The variable the name denotes (MODEL.md 3), for a variable; for a member of an anonymous union
  // variable, that variable; NONE otherwise. Mirrors VarInfo.var.
  lookup::VarId var;
  bool c;
  TypeId ty;
  bool global;
  u32 scope;
  bool isEnumerator = false;   // the name is an enumerator with this value, not a variable
  u64 value = 0;
  bool isType = false;         // the name is a type name for `ty`
  // The name is a non-static member of this class: a data member of type `ty`, or (`method`)
  // a member function.
  ClassId memberOf{};
  bool method = false;
  u32 level = 0;               // the function nesting of an automatic variable ([basic.def.odr]/10)
  // S91: the number of try-blocks whose compound-statements enclose its declaration (VarInfo.tryLevel)
  u32 tryLevel = 0;
  u32 bit = 0xffffffffu;       // a data member that is a bit-field of this width ([class.bit]/1)
  // A member of an anonymous union ([class.union.anon]/1): the union and the member's index in it;
  // for a member of an anonymous union variable, `var` is that variable, and for a member of an
  // anonymous union member, `field` says where that member is. Mirrors VarInfo.anonOf.
  ClassId anonUnion{};
  u32 anonIdx = 0;
  // A member of a base class found in the scope of a class: that class, the designating class,
  // and the class that declares it; for a static member or an enumerator its declared access,
  // checked where it is named ([class.access.base]/5).
  ClassId viaCls{}, viaDecl{};
  Access acc = Access::Public;
  // For a member, the class that declares it; a lookup that finds it by a search in the scope of a
  // class derived from it names it there (`viaCls`). Mirrors VarInfo.owner.
  ClassId owner{};
  // A non-static data member, from its point of declaration on ([basic.scope.pdecl]/1), so also in
  // the member-specification of a class being defined: its index among the subobjects of the class,
  // which the complete class's members have at the same index; for a member of an anonymous union
  // member ([class.union.anon]/1), the index of that member, and the member's index in the union in
  // `fieldIn`. Mirrors VarInfo.field.
  u32 field = 0xffffffffu, fieldIn = 0xffffffffu;
  // The same entity: every field but `scope`, which the reference does not have (VarInfo's BEq).
  bool same(const VarInfo& o) const {
    return name == o.name && var == o.var && c == o.c && ty == o.ty && global == o.global &&
           isEnumerator == o.isEnumerator && value == o.value && isType == o.isType && memberOf == o.memberOf &&
           method == o.method && level == o.level && bit == o.bit && anonUnion == o.anonUnion &&
           anonIdx == o.anonIdx && viaCls == o.viaCls && viaDecl == o.viaDecl && acc == o.acc && owner == o.owner &&
           field == o.field && fieldIn == o.fieldIn;
  }
};
// An enumeration ([dcl.enum]). Without a fixed underlying type its values are those in
// [lo, hi] (/8).
struct EnumInfo {
  EnumId id;
  bool isScoped, fixed;
  Basic underlying;
  long long lo;
  u64 hi;
  struct Enumerator { Str name; u64 v; };
  Vec<Enumerator> es;
  // The scope of its innermost enclosing namespace ([basic.lookup.argdep]/4, Sema::enumNs).
  u32 nsScope = 0;
  // The class it is a member of, for an unnamed member enumeration's name (EnumInfo.outer, unnamedIndex).
  ClassId outer{};
  // Its typedef name for linkage purposes ([dcl.typedef]/4, EnumInfo.linkName), by which an unnamed one is
  // named (MangleCtx).
  bool hasLink = false;
  Str linkName{};
};
// A function that is not a member ([dcl.fct]), the function `fn` ([basic.link]/8); mirrors FunSig
// in Elab.lean. `defaults` holds, per parameter, the default argument supplied so far converted to
// the parameter's type, or NONE ([dcl.fct.default]/4, /5).
// [basic.start.main]/3 (Env.notMain in Elab.lean, S92)
const char* const kMainNamed = "the function main shall not be named by an expression ([basic.start.main]/3)";
// [dcl.constexpr]/1: the message for a declaration of a function without `constexpr` beside one with it (S51).
const char* const kConstexprMismatch =
    "every declaration of the function contains the constexpr specifier if one does ([dcl.constexpr]/1)";
struct FunSig {
  Str name;
  TypeId ret;
  bool retConst = false;   // its return type is const-qualified (FunDef::retConst), part of its type ([dcl.fct]/1)
  Vec<TypeId> params;
  bool defined;
  lookup::FunId fn;
  Vec<u32> defaults;
  bool cLinkage = false;
  Vec<u32> ids;   // the events of its declarations ([basic.scope.pdecl]/1), which name lookup finds
  // Its name has internal linkage ([basic.link]/3, /4): its first declaration is explicitly declared
  // `static` or belongs to a namespace with internal linkage; every later declaration gives it the same
  // ([dcl.stc]/6). FunSig.internal in Elab.lean.
  bool internal = false;
  // A declaration of it with internal linkage is in a linkage-specification of C language linkage, which
  // gives it none ([dcl.link]/5): its <encoding> differs between Clang and GCC (FunSig.cSpec).
  bool cSpec = false;
  bool isInline = false;   // a declaration of it so far is declared `inline` ([dcl.inline]/2; FunSig.inline)
  // Declared `constexpr` ([dcl.constexpr]/2), as its first declaration says and every declaration must (/1;
  // FunSig.constexpr, S51).
  bool isConstexpr = false;
  // S86: defined as deleted ([dcl.fct.def.delete]/1) by its first declaration (/4), kept by its redeclarations (FunSig.deleted)
  bool deleted = false;
  // S89: the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas` ([dcl.fct.def.delete]/2)
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
};
// What a function's body declares that has a name relative to the function (<local-name>, Itanium C++
// ABI 5.1.7; [class.local]/1, [stmt.dcl]/3): a class or an enumeration whose declaration inhabits one of
// its block scopes, or a block variable with static storage duration, by the event of its declaration;
// with the function whose body declares it and its name (LocalEnt, LocalWhat in Elab.lean).
enum class LocalKind : u8 { Cls, Enm, Var };
struct LocalEnt {
  lookup::FunId fn;
  Str name;
  LocalKind k;
  u32 id;
  bool linked = false;   // an unnamed class or enumeration with a typedef name for linkage purposes, `name`
};

// A non-static data member ([class.mem.general]); `c` also when it is an array of const
// elements.
struct MemberInfo {
  Str name;
  TypeId ty;
  bool c;
  Access access;
  // The member has a default member initializer ([class.mem.general]/12), and once elaborated
  // (`dmiDone`) its initializations of the member's subobjects, in Sema::dmis (an expression
  // in it that is not InThis is evaluated with `this` pointing to the object of the class).
  bool hasInit = false;
  bool dmiDone = false;
  // The default member initializer binds a reference member to a temporary, which is
  // ill-formed where it is used ([class.base.init]/13).
  bool dmiTemp = false;
  u32 dmiFrom = 0, dmiN = 0;
  u32 width = 0xffffffffu;   // a bit-field, of this width ([class.bit]/1)
  bool anon = false;         // an anonymous union member, with an empty name ([class.union.anon]/1)
  // The base class subobject, with an empty name and the access of the base-specifier
  // ([class.derived.general]/2).
  bool base = false;
  // The place of a virtual base class among the bases ([class.mi]/4; MemberInfo.virt).
  bool virt = false;
};
// A non-static member function ([class.mfct]); `c` is its cv-qualifier-seq.
struct MethodInfo {
  Str name;
  TypeId ret;
  u32 paramsFrom, paramsN;   // in Sema::methodParams
  bool c;
  Access access;
  bool deleted;              // defined as deleted ([dcl.fct.def.delete])
  bool isStatic = false;     // a static member function ([class.static.mfct]): it has no `this`
  int rq = -1;               // its ref-qualifier ([dcl.fct]/1): 0 for `&`, 1 for `&&`, -1 for none
  lookup::FunId fn = {};     // the function it is ([basic.link]/8)
  // The event of its member-declaration ([class.mem.general]/3), which class member lookup finds
  // ([over.match.funcs.general]/1: the candidates are the functions of the lookup set).
  u32 id = 0xffffffffu;
  // A virtual function ([class.virtual]/1): declared `virtual`, or overriding a virtual function of a
  // base class; declared with a pure-specifier ([class.abstract]/2), and marked `final` (/4).
  bool virt = false, pure = false, final_ = false;
  bool retConst = false;     // its return type is const-qualified (FunDef::retConst)
  bool isConstexpr = false;  // declared `constexpr` ([dcl.constexpr]/2; MethodInfo.constexpr, S51)
  // S89: the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas` ([dcl.fct.def.delete]/2)
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
};
// A virtual function of a class or of one of its base classes ([class.virtual]/1), with what
// overriding asks of its declaration (/2, /4, /7, /8, /17; its key in the table of functions), and its
// final overrider in the class whose record it is in (/2), with that function's class and return type
// and whether it is pure; `dtor` for a destructor (Virtual in Elab.lean).
struct Virtual {
  lookup::FunId fn;
  ClassId cls;
  bool dtor = false;
  int rq = -1;
  TypeId ret;
  bool deleted = false, final_ = false, pure = false;
  lookup::FunId over;
  ClassId overCls;
  TypeId overRet;
  bool overPure = false;
  // The subobject of `cls` this entry is for, by its path from the class whose record this is, and the
  // path from that class to the final overrider's subobject, its `this`; for a covariant return type
  // the conversion of its result to `ret`'s class (none: NONE), decided where the final overrider is
  // (Virtual.sub, .this, .retConv)
  BasePath sub = BasePath{};
  BasePath thisP = BasePath{};
  ClassId retCls{};
  BasePath retPath = BasePath{};
  bool retConst = false;   // its return type is const-qualified (FunDef::retConst)
};
// The canonical path in a most derived object of a class (`mlen` members, virtual base classes `vbs` in
// the order of its layout) of the subobject at the canonical path `p` in a most derived object of its
// direct base class `bl`, by the base-specifier `k`, virtual if `virt` (liftSub in Elab.lean): a subobject
// in a virtual base class subobject of the base is in the class's subobject of that virtual base class;
// the others are in the base class subobject, for a virtual base class the class's subobject of it.
static BasePath liftSub(const Layouts& L, u32 mlen, const Vec<lookup::ClassId>& vbs, const ClassLayout& bl, u32 k, bool virt,
                        const BasePath& p) {
  auto vIdx = [&](lookup::ClassId v) {
    u32 j = 0;
    for (u32 i = 0; i < vbs.n; i++)
      if (vbs[i] == v) {
        j = i;
        break;
      }
    return mlen + j;
  };
  BasePath r;
  u32 from = 0;
  if (p.n > 0 && p.k[0] >= bl.membersN) {
    u32 j = p.k[0] - bl.membersN;
    r.k[r.n++] = vIdx(j < bl.vbasesN ? L.vbase(bl, j) : bl.id);
    from = 1;
  } else {
    r.k[r.n++] = virt ? vIdx(bl.id) : k;
  }
  for (u32 i = from; i < p.n && r.n < 32; i++) r.k[r.n++] = p.k[i];
  return r;
}
// The class of the subobject at the path of non-virtual base-specifiers `p` from `from` on, from an
// object of class `c` (Layouts.baseClassAt).
static lookup::ClassId baseClassAt(const Types& types, const Layouts& L, lookup::ClassId c, const BasePath& p, u32 from) {
  for (u32 i = from; i < p.n; i++) {
    const ClassLayout* cl = L.cls(c);
    if (!cl || p.k[i] >= cl->membersN) return c;
    const Type& t = types[L.member(*cl, p.k[i])];
    if (t.kind != TyKind::Class) return c;
    c = t.cls;
  }
  return c;
}
// Whether the subobject at the canonical path `a` of a most derived object of a class (`mlen` members,
// virtual base classes `vbs`, direct bases `bases`) is a base class subobject of the one at `b`, or is it
// (subBelow in Elab.lean): both in the same virtual base class subobject, or both in the non-virtual part,
// `b`'s path a prefix of `a`'s; or `a` in the subobject of a virtual base class of `b`'s class
// ([class.mi]/6), which the class itself (`b` empty) has every one of.
static bool subBelow(const Types& types, const Layouts& L, u32 mlen, const Vec<lookup::ClassId>& vbs, const lookup::ClassId* bases,
                     u32 nbases, const BasePath& a, const BasePath& b) {
  u32 va = a.n > 0 && a.k[0] >= mlen ? a.k[0] - mlen : NONE, vb = b.n > 0 && b.k[0] >= mlen ? b.k[0] - mlen : NONE;
  u32 fa = va == NONE ? 0 : 1, fb = vb == NONE ? 0 : 1;
  if (va == vb && b.n - fb <= a.n - fa) {
    bool pre = true;
    for (u32 i = 0; pre && i < b.n - fb; i++) pre = a.k[fa + i] == b.k[fb + i];
    if (pre) return true;
  }
  if (va == NONE) return false;
  lookup::ClassId bc{};
  if (vb != NONE) {
    if (vb >= vbs.n) return false;
    bc = baseClassAt(types, L, vbs[vb], b, 1);
  } else if (b.n == 0) {
    return true;
  } else {
    if (b.k[0] >= nbases) return false;
    bc = baseClassAt(types, L, bases[b.k[0]], b, 1);
  }
  if (va >= vbs.n) return false;
  const ClassLayout* cl = L.cls(bc);
  for (u32 j = 0; cl && j < cl->vbasesN; j++)
    if (L.vbase(*cl, j) == vbs[va]) return true;
  return false;
}
// [class.virtual]/2: the final overriders of one virtual function of one subobject among the candidates
// the direct base classes give, [I] per subobject: each function with the subobject of its `this` once,
// without those whose subobject is a base class subobject of another's (finalOverriders in Elab.lean).
template <class Below>
static void finalOverriders(const Vec<Virtual>& cands, Below below, Vec<Virtual>& out) {
  auto same = [](const Virtual& x, const Virtual& c) { return x.over == c.over && x.thisP == c.thisP; };
  Vec<Virtual> ds;
  for (u32 i = 0; i < cands.n; i++) {
    bool seen = false;
    for (u32 j = 0; j < ds.n && !seen; j++) seen = same(ds[j], cands[i]);
    if (!seen) ds.push(cands[i]);
  }
  for (u32 i = 0; i < ds.n; i++) {
    bool overridden = false;
    for (u32 j = 0; j < ds.n && !overridden; j++) overridden = !same(ds[j], ds[i]) && below(ds[i].thisP, ds[j].thisP);
    if (!overridden) out.push(ds[i]);
  }
  free(ds.p);
}
// A static data member ([class.static.data]): one object with static storage duration, the
// variable `id`, not a subobject of the class.
struct StaticInfo {
  Str name;
  TypeId ty;
  bool c;
  Access access;
  lookup::VarId id;   // its variable, whose key is member(class, name)
  bool isInline;   // its declaration in the class is its definition (/3)
  bool hasInit;    // a const integral one initialized in its class (/4)
  // declared `constexpr` in its class ([dcl.constexpr]/1), so redeclared outside it without an initializer
  // ([basic.def]/2, [depr.static.constexpr]; StaticInfo.constexpr)
  bool isConstexpr = false;
  // S77: its declaration in the class has alignment-specifiers, and the alignment they give (0 for none, /4), which its
  // definition outside the class shall specify equivalently ([dcl.align]/6; StaticInfo.aligned, .align)
  bool aligned = false;
  u64 align = 0;
};
// A constructor ([class.ctor]), declared by the program or implicitly.
struct CtorInfo {
  u32 paramsFrom, paramsN;   // in Sema::methodParams
  bool explicit_;
  bool deleted;
  Access access;
  bool copy;                 // a copy constructor, [class.copy.ctor]/1
  bool user;                 // user-provided ([dcl.fct.def.default]/5)
  lookup::FunId fn = {};     // the function it is ([basic.link]/8)
  // S91: a move constructor ([class.copy.ctor]/2), and defaulted and not user-provided (implicitly declared or explicitly
  // defaulted on its first declaration), for [over.match.funcs.general]/9 (CtorInfo.move, .defaulted)
  bool move = false, defaulted = false;
  // Performed without a definition, where it is used: a deleted one, or one implicitly declared
  // or defaulted on its first declaration that is a default constructor, which initializes the
  // members as dmiInits says, or a trivial copy constructor, which copies the cells
  // ([class.default.ctor]/4, [class.copy.ctor]/11, /15).
  bool inlined = true;
  // A constructor of a base class that the class inherits ([namespace.udecl]/13; CtorInfo.inh and Inherited
  // in Elab.lean): the class whose constructor it is, the ways it was inherited (in Sema::wayData, each its
  // length, then its base-specifiers), how many base class subobjects of that class they reach, the
  // exclusion of [over.match.funcs.general]/9, its class for [over.match.best.general]/2 (the classes it
  // derives from in Sema::tieBases, its height), and its plan: with `planOk` the lists of TK::Inherit in
  // prog.inits and whether the invocation is omitted for a base class subobject, else the message in
  // Sema::msgData.
  bool inh = false;
  ClassId origin{};
  u32 waysFrom = 0, waysN = 0, subsN = 0;
  bool exclSingle = false;
  u32 tieFrom = 0, tieN = 0, height = 0;
  bool planOk = false, omits = false;
  u32 fullFrom = 0, fullN = 0, subFrom = 0, subN = 0, msgFrom = 0;
  bool isConstexpr = false;  // declared `constexpr` ([dcl.constexpr]/2; CtorInfo.constexpr, S51)
  // S89: the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas` ([dcl.fct.def.delete]/2)
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
  bool declared = false;   // S89: declared in the member-specification (CtorInfo.declared)
};
// An assignment operator of a class ([over.assign], [class.copy.assign]), declared by the
// program or implicitly.
struct AssignInfo {
  // The type of its one non-object parameter; the implicitly declared move assignment operator's is `X&&`
  // ([class.copy.assign]/5; before S91, X with `move`, the subset having no type for it).
  TypeId param;
  TypeId ret;
  bool c;          // the cv-qualifier-seq of the member function
  Access access;
  bool deleted;
  bool copy;       // a copy assignment operator ([class.copy.assign]/1)
  bool move;       // a move assignment operator ([class.copy.assign]/3; S91, before only the implicitly declared one, /4, /5)
  bool user;       // user-provided ([dcl.fct.def.default]/5)
  int rq = -1;     // the ref-qualifier of the member function, as MethodInfo::rq
  lookup::FunId fn = {};   // the function it is ([basic.link]/8)
  // Performed without a definition: a deleted one, or a trivial one (/9), which the machine
  // performs as a copy of the cells (/12).
  bool inlined = true;
  bool retConst = false;   // its return type is const-qualified (FunDef::retConst)
  bool isConstexpr = false;  // declared `constexpr` ([dcl.constexpr]/2; AssignInfo.constexpr, S51)
  // S89: the text of its deleted-function-body's unevaluated-string, in Ast::text, if `delHas` ([dcl.fct.def.delete]/2)
  bool delHas = false;
  u32 delFrom = 0, delN = 0;
  bool declared = false;   // S89: declared in the member-specification (CtorInfo.declared)
  bool defaulted = false;  // S91: defaulted and not user-provided (AssignInfo.defaulted), for [over.match.funcs.general]/9
};
// A declaration the search for `operator=` in the scope of a class finds ([over.match.oper]/3,
// [class.member.lookup]; AssignCand in Elab.lean): an assignment operator (an index in Sema::assignInfos),
// the class of which it is a direct member, and as which member access control sees it in the class
// searched: one of the class's own, with its declared access, or one a using-declarator of the class names
// (`via`), with the using-declarator's access ([class.access.general]/4, [namespace.udecl]/16).
struct AssignCand {
  u32 a = 0;
  lookup::ClassId cls{};
  Access access = Access::Public;
  bool via = false;
};
// A complete class, with the properties the rules ask about.
struct ClassInfo {
  ClassId id;
  u32 from, n;            // members, in Sema::memberInfos
  bool aggregate;         // [dcl.init.aggr]/1: no private or protected direct non-static data members
  bool defaultDeleted;    // [class.default.ctor]/2: the defaulted default constructor is deleted
  bool constDefault;      // [dcl.init.general]/7
  bool emptyListOk;       // copy-initialization from {} ([dcl.init.aggr]/6) is possible
  u32 mFrom = 0, mN = 0;  // member functions, in Sema::methodInfos
  Str name = Str();
  u32 cFrom = 0, cN = 0;  // constructors, the implicitly declared ones included, then the inherited ones, in Sema::ctorInfos
  // [class.default.ctor]/2: the potentially constructed subobjects that make a defaulted default
  // constructor deleted, by their indices among the members (Sema::blockedData), its virtual base classes
  // that do (Sema::blockedVData), and whether a destructor does (ClassInfo.defaultBlocked in Elab.lean)
  u32 blockedFrom = 0, blockedN = 0, blockedVFrom = 0, blockedVN = 0;
  bool dtorBlocked = false;
  // [class.dtor]/13, /14: a user-provided destructor's definition destroys a subobject whose destructor is deleted or
  // inaccessible (ClassInfo.dtorDestroysUnusable in Elab.lean; S86)
  bool dtorDestroysUnusable = false;
  // S86: what an explicitly-defaulted definition outside the class of a special member function it declares would be
  // (ClassInfo.outDefaultDeleted and the others in Elab.lean): deleted for the default constructor, the destructor, the
  // copy constructor taking `const X&` and `X&`, the copy assignment operator taking `const X&` and `X&`; the implicitly
  // declared copy constructor's and copy assignment operator's parameters refer to const
  bool outDefaultDeleted = false, outDtorDeleted = false, outCopyDeletedC = false, outCopyDeletedN = false;
  bool copyConst = true, assignConst = true, outAssignDeletedC = false, outAssignDeletedN = false;
  // S91: a defaulted definition outside the class of its move constructor and of its move assignment operator would be
  // deleted (ClassInfo.outMoveDeleted, .outMoveAssignDeleted); a defaulted move constructor would be trivial
  // ([class.copy.ctor]/12, ClassInfo.trivialMove)
  bool outMoveDeleted = false, outMoveAssignDeleted = false, trivialMove = true;
  // It has a user-declared constructor ([dcl.init.aggr]/1), and a user-provided default
  // constructor, so value-initialization does not zero it ([dcl.init.general]/9).
  bool userCtors = false, userDefault = false;
  bool trivialCopy = true;   // its copy constructor copies the cells ([class.copy.ctor]/11)
  // It has a user-provided destructor, and its destructor is trivial ([class.dtor]/8).
  bool userDtor = false, trivialDtor = true;
  bool dtorConstexpr = false;   // its destructor is declared `constexpr` ([dcl.constexpr]/2; S51)
  lookup::FunId dtor = {};   // its destructor, declared by the program or implicitly ([class.dtor]/2)
  // Its destructor is deleted ([dcl.fct.def.delete], [class.dtor]/7), and the access of its
  // declaration ([class.access.general]/1; public if implicitly declared, [class.dtor]/2).
  bool dtorDeleted = false;
  bool dtorDelHas = false;   // S89: its deleted destructor's unevaluated-string, in Ast::text
  bool dtorDeclared = false;   // S89: its member-specification declares its destructor
  u32 dtorDelFrom = 0, dtorDelN = 0;
  Access dtorAccess = Access::Public;
  // Its assignment operators, the implicitly declared ones included ([class.copy.assign]/2, /4),
  // in Sema::assignInfos.
  u32 aFrom = 0, aN = 0;
  // The assignment operators its using-declarators name ([namespace.udecl]/1, /11), in Sema::assignCands: no
  // assignment operators of the class ([class.mem.general]/4), so not among its own.
  u32 uaFrom = 0, uaN = 0;
  u32 sFrom = 0, sN = 0;  // its static data members, in Sema::staticInfos
  ClassId outer{};        // the class it is a member of ([class.nest])
  // Its typedef name for linkage purposes ([dcl.typedef]/4, ClassInfo.linkName), by which an unnamed class
  // is named (MangleCtx); and that of the unnamed class [dcl.typedef]/5 restricts it as, its own or that
  // of a class it is a member class of, recursively, with the line of its declarator (ClassInfo.linkRoot).
  bool hasLink = false;
  Str linkName{};
  bool hasRoot = false;
  Str rootName{};
  u32 rootLine = 0;
  // The scope of its innermost enclosing namespace ([basic.lookup.argdep]/4, Sema::classNs).
  u32 nsScope = 0;
  bool isUnion = false;          // [class.union.general]/1
  bool trivialDefault = false;   // its default constructor is trivial and not deleted ([class.default.ctor]/3)
  // The number of its direct base classes, its first subobjects in the order of their
  // base-specifiers, whose members have their classes and accesses ([class.derived.general]/1, /2,
  // [class.access.base]/2).
  u32 nbases = 0;
  bool ownFields = false;   // it declares a non-static data member or a bit-field ([class.prop]/2)
  bool dtorVirtual = false, dtorPure = false;   // its destructor is virtual, pure
  // S78 (ClassInfo.vdealloc): for a virtual destructor, the non-array deallocation function determined at its point of
  // definition as for `delete this` ([class.dtor]/15): its FunId (NONE: an implicit declaration) and the alignment it is
  // passed (0: no std::align_val_t parameter).
  u32 vdeallocFn = 0xffffffffu;
  u64 vdeallocAlign = 0;
  // The virtual functions of the class and of its base classes, each with its final overrider in
  // the class ([class.virtual]/2), in Sema::virtuals: a class with one is polymorphic (/1), one
  // whose final overrider of one is pure is abstract ([class.abstract]/4).
  u32 vFrom = 0, vN = 0;
  // The paths of its subobjects that record the dynamic type, those with a virtual table pointer of
  // their own, in Sema::ownerData, each its length then its steps (ClassInfo.owners)
  u32 ownersFrom = 0, ownersN = 0;
  // Its virtual base classes in the order of their initialization, in Sema::vinitData
  // (ClassInfo.vinit); and the records of the dynamic type in its virtual base class subobjects, in
  // Sema::ownerData (ClassInfo.vowners).
  u32 vinitFrom = 0, vinitN = 0;
  u32 vownersFrom = 0, vownersN = 0;
  u64 virtMask = 0;   // its base-specifiers that are virtual (ClassInfo.virtualBases)
  bool isVirtualBase(u32 k) const { return k < 64 && ((virtMask >> k) & 1); }
  // S77: the alignment the alignment-specifiers of its class-head give it ([dcl.align]/4; 0 for none; ClassInfo.alignSpec)
  u64 alignSpec = 0;
};
// An enumerator of a member enumeration, with the access of its member-declaration.
struct EnumMember {
  VarInfo v;
  Access access;
};

// The path of a subobject: array indices and member indices ([intro.object]/2).
struct Path {
  u32 p[kMaxPath];
  u32 n = 0;
  bool overflow = false;
  Path with(u32 k) const {
    Path r = *this;
    if (r.n == kMaxPath) r.overflow = true;
    else r.p[r.n++] = k;
    return r;
  }
  Path then(const u32* q, u32 m) const {
    Path r = *this;
    for (u32 i = 0; i < m; i++) r = r.with(q[i]);
    return r;
  }
};

// A typed expression with its type and value category.
// S78 (Dealloc in Elab.lean): a usual deallocation function [expr.delete]/9 selects: its FunId (NONE: an implicit declaration)
// and the alignment argument /10 passes (0: no std::align_val_t parameter).
struct Dealloc {
  u32 fn;
  u64 align;
};
struct R {
  u32 e;
  TypeId ty;
  bool lvalue;
  bool c;        // const qualification of a glvalue
  bool zeroLit;  // an integer literal with value zero ([conv.ptr]/1)
  bool xv = false;   // an xvalue
  // A glvalue that is a bit-field of this width ([class.bit]), or the prvalue an
  // lvalue-to-rvalue conversion read from one, a converted bit-field ([conv.prom]/1).
  u32 bit = 0xffffffffu;
  // S92 (R.ovl in Elab.lean): an argument designating an overload set of two or more functions that are not members, by the
  // Ref of its name (NONE: none), `&` before it if `ovlAmp`
  u32 ovlRef = 0xffffffffu;
  bool ovlAmp = false;
};

// [expr.type]/2: the const of a prvalue whose type is initially `const t` (`c`): kept for a class type,
// dropped for the other types (prvalueConst in Elab.lean).
static bool prvalueConst(const Types& types, bool c, TypeId t) { return c && types[t].kind == TyKind::Class; }
// [expr.call]/15, [expr.type]/2: the result of a call `call` of a function whose return type is `ret`, `rc`
// its top-level const: an lvalue if `ret` is an lvalue reference type, an xvalue if it is an rvalue reference type
// (S90), otherwise a prvalue, `const ret` for a class type (callResult in Elab.lean).
static R callResult(const Types& types, TypeId ret, bool rc, u32 call, u32 deref) {
  // S92, [expr.call]/15: a reference to function, lvalue or rvalue, gives a function lvalue, the pointer the reference holds
  if (types[ret].kind == TyKind::Ref && types[types[ret].inner].kind == TyKind::Func) return R{call, types[ret].inner, true, false, false};
  if (types[ret].kind == TyKind::Ref) {
    bool rv = types.isRvalueRef(ret);
    return R{deref, types[ret].inner, !rv, types[ret].c, false, rv};
  }
  return R{call, ret, false, prvalueConst(types, rc, ret), false};
}

struct Sema {
  const Target& t;
  const Dialect& dialect;
  const Policy& policy;
  const Ast& ast;
  const Vec<lex::Token>& toks;
  Types& types;
  Program& prog;
  Diag& diag;

  // The entities the declarations of the log declare, by the IDs of their events (Env.decls in
  // Elab.lean): a name is bound to the declarations its lookup found (Ref, MODEL.md 14).
  Vec<u32> entityOf;    // an event's entity, an index in `entities`, or NONE
  Vec<VarInfo> entities;
  // The parser's lookup state, whose event log holds the declarations so far, and the point in it
  // analysis has reached (MODEL.md 2.1), at which completeness is asked (Env.point).
  const lookup::State* lk = nullptr;
  u32 point = 0;
  u32 scope = 0;        // the block nesting (Env.depth)
  Vec<FunSig> funs;
  // The member functions declared `noexcept` (only in the implementation's headers), whose exception
  // specification is non-throwing ([except.spec]/1, /2; Env.nothrowFns), and the classes the
  // implementation's headers define, whose member functions are the library's (Env.implClasses).
  Vec<lookup::FunId> nothrowFns;
  Vec<ClassId> implClasses;
  bool isNothrow(lookup::FunId f) const {
    for (u32 i = 0; i < nothrowFns.n; i++)
      if (nothrowFns[i] == f) return true;
    return false;
  }
  // [basic.start.main]/3: whether `f` is `main`, the function of the global namespace of the name (Env.isMain).
  bool isMain(lookup::FunId f) const {
    if (f.v >= prog.functions.size()) return false;
    const lookup::Fun& k = prog.functions[f];
    return k.tag == lookup::FunKind::Free && k.ns.v == NONE && k.name == Str("main");
  }
  // Whether `f` is a function of the implementation's library: a member function, implicitly declared
  // or not, of a class its headers define (component 12; Env.implFun).
  bool implFun(lookup::FunId f) const {
    if (f.v >= prog.functions.size()) return false;
    const lookup::Fun& k = prog.functions[f];
    if (k.tag == lookup::FunKind::Free) return false;
    for (u32 i = 0; i < implClasses.n; i++)
      if (implClasses[i] == k.cls) return true;
    return false;
  }
  // The number of temporaries named so far whose lifetime a reference extends: the next one's ID
  // (Env.nextTemp). The table of variables is prog.vars (Env.vars).
  u32 nextTemp = 0;
  // Env.nextStr (S54): the next identity of an evaluation of a string-literal kept in the constants
  u32 nextStr = 0;
  // Whether extendRoots marks a const object among the temporaries it extends in the tree (a ConstObj around its
  // Extend) instead of leaving it to addExtended (Env.extendsInTree in Elab.lean, S45): for ownedExtends.
  bool extendsInTree = false;
  TypeId retTy = 0;
  u32 loops = 0;
  u32 breakable = 0;          // enclosing loops and switches, for `break`
  // In the compound-statement of a try block or of a handler of a statement of a switch statement
  // outside it: a control-flow-limited statement ([except.pre]/3, [stmt.label]/3; Env.limited).
  bool limited = false;
  bool inSwitch = false;      // and the promoted type of the innermost switch condition
  Basic switchTy = Basic::Int;
  u32 initSinceSwitch = 0;    // initialized declarations in scope since the switch began ([stmt.dcl]/2)
  // A variable usable in constant expressions whose values constant evaluation reads (Env.consts): a scalar
  // (`scalar`, `v`), or an object of type `ty` with its scalars' values by their paths, the last write first, in
  // constCells from `cellsFrom` (`cellsN`).
  // The temporaries a reference extends that are not potentially usable in constant expressions
  // ([expr.const.init]/8: not of a const-qualified type; Consts.unusable in Elab.lean).
  Vec<lookup::TempId> unusableTemps;
  // Consts.typeInfoEq and Consts.badCast in Elab.lean (S50): the implementation's type_info::operator== ([type.info]),
  // and whether its std::bad_cast is defined so far ([expr.const.core]/2)
  lookup::FunId typeInfoEq{};
  // Consts.typeInfoCls (S56): the implementation's std::type_info once complete, for the constant mode's type_info objects.
  ClassId typeInfoCls{};
  bool badCastDefined = false;
  bool badArrayNewLengthDefined = false;   // S64: Consts.badArrayNewLength
  bool runtimeBoundSeen = false;           // S64: an array new-expression with a bound evaluated at run time (TExpr.runtimeBounds)
  // Consts.userDtors in Elab.lean: the classes whose destruction invokes a function that is not constexpr (S48)
  Vec<lookup::ClassId> userDtors;
  // Consts.cxDtors in Elab.lean: the other classes whose destruction invokes user-provided destructors declared
  // `constexpr`, each with those destructors (in cxDtorFns, from `from`, `n` of them; S51)
  struct CxDtor { lookup::ClassId cls; u32 from, n; };
  Vec<CxDtor> cxDtors;
  Vec<lookup::FunId> cxDtorFns;
  // A temporary's (`id` none, `temp`) for one a reference extends ([expr.const.init]/8); a value that is not an
  // integer is `val`, an index in `cvals`.
  struct Const {
    lookup::VarId id;
    u64 v;
    bool scalar = true;
    TypeId ty = 0;
    u32 cellsFrom = 0, cellsN = 0;
    lookup::TempId temp{};
    u32 val = 0xffffffffu;
    Obj obj() const { return id.v != 0xffffffffu ? Obj::ofVar(id) : Obj::ofTemp(temp); }
  };
  // NotConstant in Elab.lean (NotConst in lang.h since S52, which the machine's constant mode gives too).
  struct ConstCell { u32 pathFrom, pathN; u64 v; u32 val = 0xffffffffu; };
  Vec<Const> consts;          // variables usable in constant expressions whose values constant evaluation reads
  // Env.consts' values of objects: each Const's cells (`scalar` false), their paths in constPaths
  Vec<ConstCell> constCells;
  Vec<u32> constPaths;
  // Consts.types in Elab.lean: the types of the variables and temporaries declared so far
  struct ObjTy { Obj obj; TypeId ty; };
  Vec<ObjTy> objTypes;
  // Env.potential, Env.unread and Env.cxVars in Elab.lean: the potentially-constant variables declared with an
  // initializer and whether they may be constant-initialized ([expr.const.init]/5, /6), the constexpr variables
  // whose values constant evaluation does not represent, and the constexpr variables
  struct Potential { lookup::VarId id; bool ok; };
  Vec<Potential> potential;
  Vec<lookup::VarId> unread, cxVars;
  lookup::VarId incomplete;   // a variable whose array bound is not yet known, in its initializer
  Vec<EnumInfo> enums;
  const EnumInfo* switchEnum = nullptr;   // the scoped enumeration type of the innermost switch condition
  Vec<ClassInfo> classes;                 // complete classes, kept when their scope ends
  Vec<MemberInfo> memberInfos;
  bool unevaluated = false;               // an unevaluated operand ([expr.context]/1)
  // Forming an implicit conversion sequence by trying an initialization: narrowing does not affect
  // the sequence ([over.ics.list]/8, /10, examples; [dcl.init.list]/3.7). Mirrors Env.noNarrowing.
  bool noNarrowing = false;
  // A default argument is being analyzed ([dcl.fct.default]/9). Mirrors Env.inDefaultArg.
  bool inDefaultArg = false;
  Vec<MethodInfo> methodInfos;
  Vec<Virtual> virtuals;
  Vec<CtorInfo> ctorInfos;
  Vec<u32> wayData, blockedData;
  Vec<ClassId> tieBases, blockedVData;
  Vec<char> msgData;
  Vec<AssignInfo> assignInfos;
  Vec<AssignCand> assignCands;
  Vec<StaticInfo> staticInfos;
  struct AnonName { Str name; TypeId ty; bool c; };
  Vec<AnonName> anonNames;
  Vec<TInit> dmis;
  Vec<TypeId> methodParams;
  // In a member function body: the class and whether `this` points to const
  // ([expr.prim.this]/4); the class is the current class (/2).
  bool hasThis = false;
  ClassId thisCls;
  bool thisConst = false;
  // The classes whose private and protected members can be named here: the class of a member
  // function, and of the member function a local class is in ([class.access.general]/2).
  Vec<ClassId> access;
  u32 level = 0;                          // function nesting: 0 at namespace scope
  u32 tryLevel = 0;   // S91: the try-blocks whose compound-statements enclose the point (Env.tryLevel)
  // The function whose body is being analyzed (Env.fnHere), and the local entities analyzed so far, in
  // the order of their declarations (Env.locals).
  lookup::FunId fnHere{};
  Vec<LocalEnt> locals;
  // A local entity declared here, in the body of the function being analyzed (Env.addLocal).
  void addLocal(Str name, LocalKind k, u32 id, bool linked = false) {
    if (fnHere.v != NONE) locals.push(LocalEnt{fnHere, name, k, id, linked});
  }
  // While a member class of an unnamed class with a typedef name for linkage purposes is analyzed, that
  // name and the line of its declarator (Env.linkedBy): [dcl.typedef]/5 applies to every member class,
  // recursively.
  bool linkedBy = false;
  Str linkedByName;
  u32 linkedByLine = 0;
  // The typedef name for linkage purposes, with its line, of the unnamed class that [dcl.typedef]/5
  // restricts class `d` as (Env.linkRoot): its own; else, for a member class, its enclosing class's.
  bool linkRoot(const ClassDef& d, Str& name, u32& ln) {
    if (d.hasLink) {
      name = d.linkName;
      ln = d.linkLine;
      return true;
    }
    if (linkedBy) {
      name = linkedByName;
      ln = linkedByLine;
      return true;
    }
    if (d.outer.v != NONE)
      for (u32 i = 0; i < classes.n; i++)
        if (classes[i].id == d.outer && classes[i].hasRoot) {
          name = classes[i].rootName;
          ln = classes[i].rootLine;
          return true;
        }
    return false;
  }
  // [dcl.typedef]/5: what the definition of class `d` declares or has that the paragraph forbids an
  // unnamed class with a typedef name for linkage purposes and its member classes, if anything
  // (linkageViolation in Elab.lean): member functions, static data members, type aliases, base classes and
  // default member initializers.
  const char* linkageViolation(const ClassDef& d) const {
    if (d.methodsN > 0) return "declares a member function";
    if (d.staticsN > 0) return "declares a static data member";
    if (d.typeAliases > 0) return "declares a type alias";
    if (d.nbases > 0) return "has a base class";
    for (u32 k = 0; k < d.n; k++)
      if (ast.members[d.from + k].init != NONE) return "has a default member initializer";
    return nullptr;
  }
  // The member functions defined so far ([basic.def.odr]/2), and the static data members, by their
  // variables (Env.defined, Env.staticsDefined).
  Vec<lookup::FunId> defined;
  Vec<lookup::VarId> staticsDefined;
  bool isDefined(lookup::FunId f) const {
    for (u32 i = 0; i < defined.n; i++)
      if (defined[i] == f) return true;
    return false;
  }
  bool staticDefined(lookup::VarId id) const {
    for (u32 i = 0; i < staticsDefined.n; i++)
      if (staticsDefined[i] == id) return true;
    return false;
  }
  // The functions the class being completed declares, in the order of its member-specification;
  // a stack, for the classes nested in it.
  Vec<lookup::FunId> classFns;
  // The records of the member functions of the classes being defined, other than constructors,
  // destructors and assignment operators, each bound at its point of declaration, with its event in
  // `id` (Env.recs in Elab.lean).
  Vec<MethodInfo> recs;
  // The parameter-type-list of a declaration, for its key.
  lookup::Span declParams(u32 from, u32 n) {
    lookup::Span sp{prog.functions.poolTy.n, n};
    for (u32 i = 0; i < n; i++) prog.functions.poolTy.push(ast.params[from + i].ty);
    return sp;
  }
  // The variable a declaration with key `k` declares ([basic.link]/8, Env.declareVar).
  lookup::VarId declareVar(const lookup::VarKey& k) { return prog.vars.declare(k); }
  // A new temporary for a reference to bind, whose lifetime the reference extends
  // ([class.temporary]/6, Env.newTemp).
  lookup::TempId newTemp() { return lookup::TempId{nextTemp++}; }
  // The function a declaration with key `k` declares ([basic.link]/8, Env.declareFun).
  lookup::FunId declareFun(const lookup::Fun& k) { return lookup::declare(prog.functions, k); }
  lookup::Span paramsOf(const TypeId* ps, u32 n) { return lookup::paramsOf(prog.functions, ps, n); }
  bool pathOverflow = false;
  // The initialization of the subobject at `path` by the expression `e`.
  TInit at(const Path& path, u32 e) {
    if (path.overflow) pathOverflow = true;
    TInit r{prog.paths.n, path.n, e};
    for (u32 i = 0; i < path.n; i++) prog.paths.push(path.p[i]);
    return r;
  }
  u32 line = 0;
  u32 depth = 0;

  Sema(const Target& tg, const Dialect& dl, const Policy& pl, const Ast& a, const Vec<lex::Token>& tk, Types& ty,
       Program& p, Diag& d)
      : t(tg), dialect(dl), policy(pl), ast(a), toks(tk), types(ty), prog(p), diag(d) {}

  bool err(const char* msg) {
    if (diag.ok) {
      diag.ok = false;
      snprintf(diag.msg, sizeof diag.msg, "line %u: %s", line, msg);
    }
    return false;
  }
  // S89 (redefinedInClass in Elab.lean): a definition outside its class of a special member function its first declaration in
  // the class defines as defaulted or deleted ([basic.def.odr]/1, [dcl.fct.def.delete]/4)
  bool redefinedInClass(const char* pre, Str n) {
    char m[400];
    snprintf(m, sizeof m, "redefinition of '%s%.*s': its first declaration in the class defines it as defaulted or deleted ([basic.def.odr]/1, [dcl.fct.def.delete]/4)", pre, (int)n.n, n.p);
    return err(m);
  }
  // S89 (withReason in Elab.lean): the message of a selected or potentially invoked deleted function, with the text of its
  // deleted-function-body's unevaluated-string after it ([dcl.fct.def.delete]/2's recommended practice)
  char delBuf[900];
  // S91: `from` kCopyCtorMoveDeleted or kCopyAssignMoveDeleted is why an implicitly declared copy constructor or copy
  // assignment operator is deleted ([class.copy.ctor]/6, [class.copy.assign]/2; implicitCopyCtorDeleted,
  // implicitCopyAssignDeleted in Elab.lean)
  static constexpr u32 kCopyCtorMoveDeleted = 0xfffffff0u, kCopyAssignMoveDeleted = 0xfffffff1u;
  const char* withReason(const char* msg, bool has, u32 from, u32 n) {
    if (!has) return msg;
    if (from == kCopyCtorMoveDeleted)
      snprintf(delBuf, sizeof delBuf, "%s: the implicitly declared copy constructor of a class that declares a move constructor or move assignment operator is defined as deleted ([class.copy.ctor]/6)", msg);
    else if (from == kCopyAssignMoveDeleted)
      snprintf(delBuf, sizeof delBuf, "%s: the implicitly declared copy assignment operator of a class that declares a move constructor or move assignment operator is defined as deleted ([class.copy.assign]/2)", msg);
    else snprintf(delBuf, sizeof delBuf, "%s: %.*s", msg, (int)n, ast.text.p + from);
    return delBuf;
  }

  // A message of the program at no line, as the reference's end-of-translation messages (finish in Elab.lean).
  bool errNoLine(const char* msg) {
    if (diag.ok) {
      diag.ok = false;
      snprintf(diag.msg, sizeof diag.msg, "%s", msg);
    }
    return false;
  }
  // Env.funName: a function's name, a constructor's its class's, a destructor's `~` and its class's.
  void funNameInto(lookup::FunId f, char* out, u32 size) const {
    out[0] = 0;
    if (f.v >= prog.functions.size()) return;
    const lookup::Fun& k = prog.functions.v[f.v];
    if (k.tag == lookup::FunKind::Free || k.tag == lookup::FunKind::Method) {
      snprintf(out, size, "%.*s", (int)k.name.n, k.name.p);
      return;
    }
    const ClassInfo* c = nullptr;
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == k.cls) c = &classes[i];
    snprintf(out, size, "%s%.*s", k.tag == lookup::FunKind::Dtor ? "~" : "", c ? (int)c->name.n : 0, c ? c->name.p : "");
  }

  // [dcl.link]/7: a variable of the global scope and a function with C language linkage of one name.
  bool cLinkVarErr(Str n) {
    char m[300];
    snprintf(m, sizeof m, "'%.*s' is declared as a variable of the global scope and as a function with C language linkage ([dcl.link]/7)",
             (int)n.n, n.p);
    return err(m);
  }

  // Binds the declaration with event `id` to the entity `v` (Env.bind).
  void bind(u32 id, const VarInfo& v) {
    if (id == NONE) return;
    while (entityOf.n <= id) entityOf.push(NONE);
    entities.push(v);
    entityOf[id] = entities.n - 1;
  }
  // The entity of the declaration with event `id` (Env.entity).
  const VarInfo* entity(u32 id) const { return id < entityOf.n && entityOf[id] != NONE ? &entities[entityOf[id]] : nullptr; }
  // The entity a name denotes: that of the first declaration of its lookup set that declares one,
  // as named in the naming class of a member found in the scope of a class (Env.bound).
  // [expr.prim.id.unqual]/15 (S54; moveEligible in Elab.lean): the operand `rx` of a return statement (S91: or of a
  // throw-expression, checked by the caller) that is an id-expression designating a variable with automatic storage duration
  // that is an object, or (S90) an rvalue reference to an object type, is move-eligible, an xvalue
  void moveEligible(const Expr& rx, R& r) {
    bool movable = rx.kind == EKind::Ident && prog.exprs[r.e].kind == TK::Var && !prog.exprs[r.e].flag &&
                   prog.exprs[r.e].obj.var.v != NONE;
    if (rx.kind == EKind::Ident && prog.exprs[r.e].kind == TK::RefGlv) {
      const TExpr& ld = prog.exprs[prog.exprs[r.e].a];
      VarInfo bv;
      if (ld.kind == TK::Load && prog.exprs[ld.a].kind == TK::Var && !prog.exprs[ld.a].flag &&
          prog.exprs[ld.a].obj.var.v != NONE && bound(rx.ref, bv) && types.isRvalueRef(bv.ty))
        movable = true;
    }
    if (movable && r.lvalue) {
      r.lvalue = false;
      r.xv = true;
    }
  }
  bool bound(u32 ref, VarInfo& out) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    for (u32 i = 0; i < r.n; i++)
      if (const VarInfo* v = entity(ast.ids[r.from + i])) {
        out = *v;
        if (r.naming.v != NONE && v->owner.v != NONE && r.naming != v->owner) {
          out.viaCls = r.naming;
          out.viaDecl = v->owner;
        } else if (r.naming.v != NONE && v->owner.v == NONE) {
          // an enumerator that is no class member, found in the scope of a class through a member
          // using-declarator: access control is applied to the using-declarator
          // ([class.access.general]/4, [namespace.udecl]/16), as which the homes see it
          for (u32 k = 0; k < r.homesN; k++)
            if (ast.homes[r.homesFrom + k].id != NONE) {
              out.viaCls = r.naming;
              out.viaDecl = r.naming;
              break;
            }
        }
        return true;
      }
    return false;
  }
  // Whether a declaration the lookup `ref` found has an entity that is (`type`) or is not a type name,
  // or with `any` either: [basic.scope.scope]/4, a type and a variable, a function or an enumerator do
  // not correspond.
  bool anyEntityOf(u32 ref, bool type) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    for (u32 i = 0; i < r.n; i++) {
      const VarInfo* v = entity(ast.ids[r.from + i]);
      if (v && v->isType == type) return true;
    }
    return false;
  }
  bool anyEntity(u32 ref) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    for (u32 i = 0; i < r.n; i++)
      if (entity(ast.ids[r.from + i])) return true;
    return false;
  }
  // Whether function `fi` is among the declarations a lookup found.
  bool funFound(u32 fi, u32 ref) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    for (u32 i = 0; i < r.n; i++)
      for (u32 k = 0; k < funs[fi].ids.n; k++)
        if (funs[fi].ids[k] == ast.ids[r.from + i]) return true;
    return false;
  }
  // ---- namespaces and argument-dependent lookup (Elab.lean) ----
  // The scope of the innermost namespace enclosing what is being analyzed: the namespace a
  // declaration of namespace scope inhabits, or the target namespace of the function or of the class
  // of the member function whose body it is ([basic.scope.namespace]/1; Env.nsHere).
  u32 nsHere = 0;
  // Whether scope `s` is a namespace scope, the global scope included, by the event that opened it
  // (Env.isNsScope).
  bool isNsScope(u32 s) const {
    lookup::ScopeRegion r;
    return lk && lk->regionOf(lookup::ScopeId{s}, r) && (r.r == lookup::Region::Namespace || r.r == lookup::Region::NamedNs);
  }
  const ClassInfo* classInfo(ClassId c) const {
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == c) return &classes[i];
    return nullptr;
  }
  const EnumInfo* enumInfo(EnumId e) const {
    for (u32 i = 0; i < enums.n; i++)
      if (enums[i].id == e) return &enums[i];
    return nullptr;
  }
  // The scope of the innermost enclosing namespace of class `c` ([basic.lookup.argdep]/4): the
  // namespace scope its key names, through the classes it is a member of; for a class of a block
  // scope or an unnamed class, the namespace analysis was in when it defined the class
  // (ClassInfo::nsScope), or else the one it is in (Env.classNs).
  u32 classNs(ClassId c, u32 fuel = 1000) const {
    for (; fuel > 0; fuel--) {
      const ClassInfo* ci = classInfo(c);
      u32 recorded = ci ? ci->nsScope : nsHere;
      if (!lk || c.v == NONE || c.v >= lk->classes.size()) return recorded;
      const lookup::ClassKey& k = lk->classes.v[c.v];
      if (k.tag == lookup::ClassKeyKind::Member) {
        c = k.cls;
        continue;
      }
      if (k.tag == lookup::ClassKeyKind::Named) return isNsScope(k.scope.v) ? k.scope.v : recorded;
      return recorded;
    }
    return nsHere;
  }
  // The same for enumeration `e`, by its key (Env.enumNs).
  u32 enumNs(EnumId e) const {
    const EnumInfo* ei = enumInfo(e);
    u32 recorded = ei ? ei->nsScope : nsHere;
    if (!lk || e.v == NONE || e.v >= lk->enums.size()) return recorded;
    const lookup::EnumKey& k = lk->enums.v[e.v];
    if (k.tag == lookup::EnumKeyKind::Member) return classNs(k.cls);
    if (k.tag == lookup::EnumKeyKind::Named) return isNsScope(k.scope.v) ? k.scope.v : recorded;
    return recorded;
  }
  // What argument-dependent lookup reads of the program's classes and enumerations at the point
  // analysis has reached ([basic.lookup.argdep]/3, /4; Env.adlTables): the class each is a member
  // of, as the log declares it, the direct base classes of a complete class, and the namespaces
  // enclosing them.
  struct AdlTables : adl::Tables {
    const Sema& s;
    explicit AdlTables(const Sema& x) : s(x) {}
    ClassId outer(ClassId c) const override {
      u32 saved = s.lk->limit;
      s.lk->limit = s.point;
      ClassId o = s.lk->outerClass(c);
      s.lk->limit = saved;
      if (o.v != NONE) return o;
      const ClassInfo* ci = s.classInfo(c);
      return ci ? ci->outer : ClassId{};
    }
    ClassId enumOuter(EnumId e) const override {
      if (e.v == NONE || e.v >= s.lk->enums.size()) return ClassId{};
      const lookup::EnumKey& k = s.lk->enums.v[e.v];
      return k.tag == lookup::EnumKeyKind::Member ? k.cls : ClassId{};
    }
    u32 baseCount(ClassId c) const override { return s.classInfo(c) ? s.lk->baseCount(c) : 0; }
    ClassId base(ClassId c, u32 i) const override {
      ClassId b;
      Access a;
      return s.lk->baseAt(c, i, b, a) ? b : ClassId{};
    }
    lookup::ScopeId classNs(ClassId c) const override { return lookup::ScopeId{s.classNs(c)}; }
    lookup::ScopeId enumNs(EnumId e) const override { return lookup::ScopeId{s.enumNs(e)}; }
    lookup::ScopeId inlineParent(lookup::ScopeId sc) const override { return s.inlineParent(sc); }
    void inlines(lookup::ScopeId sc, Vec<lookup::ScopeId>& out) const override { s.inlinesOf(sc, out); }
  };
  // The namespace whose scope is `s`, NONE for the global scope, by the event that opened it
  // (Env.nsOfScope).
  lookup::NsId nsOfScope(lookup::ScopeId s) const {
    lookup::ScopeRegion r;
    return lk && lk->regionOf(s, r) && r.r == lookup::Region::NamedNs ? r.ns : lookup::NsId{};
  }
  // The scope a declaration's event binds its name in; NONE if it is not a declaration
  // (Env.declScopeOf).
  lookup::ScopeId declScopeOf(u32 i) const {
    if (!lk || i >= lk->log.size() || lk->log.v[i].tag != lookup::EventKind::Decl) return lookup::ScopeId{};
    return lk->log.v[i].scope;
  }
  // Whether the declaration of event `i` is an enumerator ([dcl.enum]/2): its entity says so, or, before
  // analysis has bound it, its event is a declaration in an enumeration scope ([basic.scope.enum]/1): an
  // enumerator of a member enumeration of the class being defined, named by a using-declarator of that class
  // through its enumeration (Env.namesEnumerator).
  bool namesEnumerator(u32 i) const {
    const VarInfo* v = entity(i);
    if (v && v->isEnumerator) return true;
    lookup::ScopeId s = declScopeOf(i);
    lookup::ScopeRegion r;
    return s.v != NONE && lk->regionOf(s, r) && r.r == lookup::Region::Enum;
  }
  // Whether namespace `ns` has internal linkage ([basic.link]/4): it is an unnamed namespace or one
  // declared, directly or indirectly, within one; the global namespace (NONE) does not
  // (Env.internalNs, over the parser's table of namespaces, Env.nsKeys).
  bool internalNs(lookup::NsId ns) const {
    for (u32 fuel = 1000; fuel > 0; fuel--) {
      if (!lk || ns.v == NONE || ns.v >= lk->namespaces.size()) return false;
      const lookup::NsKey& k = lk->namespaces[ns];
      if (k.tag == lookup::NsKeyKind::Unnamed) return true;
      ns = nsOfScope(k.scope);
    }
    return false;
  }
  // The scopes of the inline namespaces of the namespace whose scope is `s`, by the directives of
  // inline namespaces inserted there, latest first ([namespace.def.general]/6, /7; Env.inlinesOf).
  void inlinesOf(lookup::ScopeId s, Vec<lookup::ScopeId>& out) const {
    if (!lk) return;
    for (u32 i = lk->log.size(); i > 0; i--) {
      const lookup::Event& e = lk->log.v[i - 1];
      if (e.tag == lookup::EventKind::UsingDirective && e.scope == s && e.isInline) out.push(e.nsScope);
    }
  }
  // For the scope of an inline namespace, the scope of the namespace enclosing it, where its first
  // definition inserted the directive that records it inline ([namespace.def.general]/4, /6); NONE
  // otherwise (Env.inlineParent).
  lookup::ScopeId inlineParent(lookup::ScopeId s) const {
    lookup::NsId ns = nsOfScope(s);
    if (ns.v == NONE || ns.v >= lk->namespaces.size()) return lookup::ScopeId{};
    lookup::ScopeId p = lk->namespaces[ns].scope;
    Vec<lookup::ScopeId> ins;
    inlinesOf(p, ins);
    bool is = false;
    for (u32 i = 0; i < ins.n && !is; i++) is = ins[i] == s;
    free(ins.p);
    return is ? p : lookup::ScopeId{};
  }
  // [basic.lookup.general]/1 for the declarations neither of types nor of namespaces that a lookup
  // found by several searches (lookup::State::unite), which only semantic analysis can tell apart:
  // unless they all denote functions (an overload set) or are one declaration found more than once,
  // they are ambiguous. Two declarations of which one declares a variable, an enumerator or a
  // parameter (`entity`) are not of one entity: the subset declares each of those once. Not for a
  // member found in a class scope (Env.ambiguousRef).
  bool ambiguousRef(u32 ref) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    return r.naming.v == NONE && r.n > 1 && anyEntity(ref) && !oneEntity(&ast.ids[r.from], r.n);
  }
  // What a declaration of a name that declares neither a type nor a namespace denotes, as far as
  // [basic.scope.scope]/6 compares the declarations of one name: a variable (a parameter included),
  // a function with its parameter-type-list, or an enumerator of an enumeration, which the name and
  // the enumeration identify ([dcl.enum]/2: the enumerators of one enumeration have distinct names).
  // Mirrors Denot in Elab.lean.
  struct Denot {
    // Mfn: a member function, which only a member using-declarator names beside the class's members
    enum K : u8 { Var, Fn, Enumr, Mfn } k = Var;
    lookup::VarId var{};
    lookup::FunId fn{};
    const Vec<TypeId>* params = nullptr;
    TypeId ty = 0;
    static Denot ofVar(lookup::VarId v) { Denot d; d.var = v; return d; }
    static Denot ofFn(lookup::FunId f, const Vec<TypeId>* ps) { Denot d; d.k = Fn; d.fn = f; d.params = ps; return d; }
    static Denot ofEnumr(TypeId t) { Denot d; d.k = Enumr; d.ty = t; return d; }
    bool isFn() const { return k == Fn || k == Mfn; }
    // [basic.scope.scope]/6: whether two declarations of one name potentially conflict: they
    // correspond (/4: two functions only when they have the same parameter-type-list) and denote
    // different entities (Denot.conflicts).
    bool conflicts(const Denot& o) const {
      if (k == Fn && o.k == Fn) {
        bool same = params->n == o.params->n;
        for (u32 i = 0; same && i < params->n; i++) same = (*params)[i] == (*o.params)[i];
        return same && fn != o.fn;
      }
      if (k == Var && o.k == Var) return var != o.var || var.v == NONE || o.var.v == NONE;
      if (k == Enumr && o.k == Enumr) return ty != o.ty;
      // a base member function a member using-declarator of `C` names and a member function of `C` do
      // not correspond, or the using-declarator does not name it ([namespace.udecl]/11); two such are
      // both functions (/10)
      if (k == Mfn && o.k == Mfn) return false;
      return true;
    }
    // Whether two declarations denote one entity: one variable or one enumerator (Denot.same).
    bool same(const Denot& o) const {
      if (k == Var && o.k == Var) return var.v != NONE && o.var.v != NONE && var == o.var;
      if (k == Enumr && o.k == Enumr) return ty == o.ty;
      return false;
    }
  };
  // What the declaration with event `i` denotes, if it is a variable, a function that is not a member
  // or an enumerator (Env.denot).
  bool denot(u32 i, Denot& out) const {
    if (const VarInfo* v = entity(i)) {
      if (v->isType) return false;
      if (v->method) {
        out = Denot{};
        out.k = Denot::Mfn;
        return true;
      }
      out = v->isEnumerator ? Denot::ofEnumr(v->ty) : Denot::ofVar(v->var);
      return true;
    }
    for (u32 f = 0; f < funs.n; f++)
      for (u32 k = 0; k < funs[f].ids.n; k++)
        if (funs[f].ids[k] == i) {
          out = Denot::ofFn(funs[f].fn, &funs[f].params);
          return true;
        }
    return false;
  }
  // Whether the declarations of events `ds` all denote one variable or one enumerator
  // ([basic.lookup.general]/1: then they are not ambiguous), as when a using-declarator names a
  // declaration that another search finds too (Env.oneEntity).
  bool oneEntity(const u32* ds, u32 n) const {
    Denot a;
    if (n == 0 || !denot(ds[0], a)) return false;
    for (u32 i = 1; i < n; i++) {
      Denot b;
      if (!denot(ds[i], b) || !a.same(b)) return false;
    }
    return true;
  }
  // Whether a declaration that denotes `d` potentially conflicts with one a using-declaration of its
  // scope names, of the events `via` of the lookup `ref` ([namespace.udecl]/10: each is reachable from
  // the other) (Env.usingConflicts).
  bool usingConflicts(u32 ref, const Denot& d) const {
    if (ref == NONE) return false;
    const Ref& r = ast.refs[ref];
    for (u32 i = 0; i < r.viaN; i++) {
      Denot b;
      if (denot(ast.ids[r.viaFrom + i], b) && b.conflicts(d)) return true;
    }
    return false;
  }
  bool usingConflictErr(Str n) {
    char m[300];
    lookup::usingConflictMessage(m, sizeof m, n);
    return err(m);
  }
  // A using-declarator at namespace or block scope ([namespace.udecl]), whose declarations the parser
  // bound its name to: what only semantic analysis can tell of them. /7: through a class, it names
  // only enumerators; [basic.lookup.general]/1: the declarations found are an overload set or one
  // entity; /10: a declaration it names that is neither of a type nor of a namespace potentially
  // conflicts neither with a declaration of the scope it inhabits (not a parameter, which it does not
  // correspond to, [basic.scope.scope]/4, [basic.scope.block]/2; MODEL.md 14 [I]) nor, unless both
  // are functions, with one an earlier using-declaration of the scope names (the parser compares the
  // others by their kinds). It introduces no entity (MODEL.md 3): the declarations it names keep
  // theirs. Mirrors Env.usingDecl.
  bool usingDecl(const UsingDecl& u) {
    char m[300];
    if (u.member.v != NONE)
      for (u32 i = 0; i < u.namedN; i++) {
        const VarInfo* v = entity(ast.ids[u.namedFrom + i]);
        if (!v || !v->isEnumerator) {
          lookup::usingMemberMessage(m, sizeof m, u.name);
          return err(m);
        }
      }
    if (ambiguousRef(u.found)) return ambiguousRefErr(u.name);
    const Ref& prior = ast.refs[u.prior];
    Vec<Denot> named;
    for (u32 i = 0; i < u.namedN; i++) {
      Denot a;
      if (denot(ast.ids[u.namedFrom + i], a)) named.push(a);
    }
    bool withDirect = false, withEarlier = false;
    for (u32 i = 0; i < named.n && !withDirect; i++)
      for (u32 j = 0; !prior.parent && j < prior.n && !withDirect; j++) {
        Denot b;
        withDirect = denot(ast.ids[prior.from + j], b) && named[i].conflicts(b);
      }
    for (u32 i = 0; i < named.n && !withDirect && !withEarlier; i++)
      for (u32 j = 0; j < prior.viaN && !withEarlier; j++) {
        u32 e = ast.ids[prior.viaFrom + j];
        bool mine = false;
        for (u32 k = 0; k < u.namedN && !mine; k++) mine = ast.ids[u.namedFrom + k] == e;
        Denot b;
        withEarlier = !mine && denot(e, b) && named[i].conflicts(b) && !(named[i].isFn() && b.isFn());
      }
    free(named.p);
    if (withDirect) {
      lookup::usingNamesConflictMessage(m, sizeof m, u.name);
      return err(m);
    }
    if (withEarlier) {
      lookup::usingPairConflictMessage(m, sizeof m, u.name);
      return err(m);
    }
    return true;
  }
  bool ambiguousRefErr(Str n) {
    char m[300];
    snprintf(m, sizeof m,
             "'%.*s' is ambiguous: lookup finds declarations of it that do not denote one entity and are not all of functions ([basic.lookup.general]/1)",
             (int)n.n, n.p);
    return err(m);
  }
  // Whether the declaration of event `i` binds a name in a scope that is not a namespace scope: for
  // a function, a declaration at block scope ([basic.lookup.argdep]/1, [dcl.meaning.general]/3;
  // Env.inBlockScope).
  bool inBlockScope(u32 i) const {
    if (!lk || i >= lk->log.size()) return false;
    const lookup::Event& e = lk->log.v[i];
    return e.tag == lookup::EventKind::Decl && !isNsScope(e.scope.v);
  }
  // Whether function `fi` is among the declarations `ids` (callCandidates).
  bool funAmong(u32 fi, const Vec<u32>& ids) const {
    for (u32 i = 0; i < ids.n; i++)
      for (u32 k = 0; k < funs[fi].ids.n; k++)
        if (funs[fi].ids[k] == ids[i]) return true;
    return false;
  }
  // Whether the lookup found a function that is not a member (Env.foundFunction).
  bool foundFunction(u32 ref) const {
    for (u32 i = 0; i < funs.n; i++)
      if (funFound(i, ref)) return true;
    return false;
  }
  // The point advanced past the event `i` (Env.past).
  void past(u32 i) {
    if (i != NONE && i + 1 > point) point = i + 1;
  }
  // Whether a class or an enumeration is complete at the point: its completion precedes it in the
  // log ([class.mem.general]/8, [dcl.enum]/6; Env.classComplete).
  bool classComplete(ClassId id) const { return lk && lk->isComplete(id, point); }
  bool enumComplete(EnumId id) const { return lk && lk->isEnumComplete(id, point); }
  // The scope whose declarations must not conflict with those of its parent scope: the
  // substatement of a `for` statement ([basic.scope.block]/2). Mirrors Env.guarded.
  u32 guarded = NONE;
  // What a conflict with a declaration of that parent scope is called (Env.guardMsg in Elab.lean): the init-statement's, or
  // (S79) the init-statement's or the condition's.
  const char* guardMsg = "redeclaration of a name of the init-statement";
  void popScope(u32 to) { scope = to; }

  // Records the type of the object a Load, Assign, Compound or PostIncr node accesses.
  u32 typed(u32 e, TypeId ty) {
    prog.exprs[e].value = ty;
    return e;
  }
  u32 mk(TK k) {
    TExpr e{};
    e.kind = k;
    e.a = e.b = e.c = NONE;
    prog.exprs.push(e);
    return prog.exprs.n - 1;
  }
  u32 intLit(Basic b, u64 v) {
    u32 r = mk(TK::IntLit);
    prog.exprs[r].basic = b;
    prog.exprs[r].value = v;
    return r;
  }
  u32 un(TK k, u32 a) {
    u32 r = mk(k);
    prog.exprs[r].a = a;
    return r;
  }
  u32 unB(TK k, Basic b, u32 a) {
    u32 r = un(k, a);
    prog.exprs[r].basic = b;
    return r;
  }
  // A discarded-value expression ([expr.context]/2): the lvalue-to-rvalue conversion is not
  // applied, and a prvalue of class type is materialized, its temporary destroyed at the end of
  // the full-expression ([class.temporary]/2, /4). Mirrors discard in Elab.lean.
  // The temporary a prvalue of type `t` with the value or initialization `e` materializes ([conv.rval]), a const
  // object if the prvalue's type is const-qualified (`c`; TK::ConstObj, tempOf in Elab.lean).
  u32 tempOf(bool c, TypeId t, u32 e) {
    u32 tmp = un(TK::Temp, e);
    prog.exprs[tmp].value = t;
    return c ? un(TK::ConstObj, tmp) : tmp;
  }
  // S72 (ucharLike in Elab.lean): an unsigned ordinary character type ([basic.indet]/2): unsigned char, and char where its
  // underlying type is unsigned char (MODEL.md 9.1 [I]); std::byte is outside the subset.
  bool ucharLike(TypeId ty) const {
    return types.isBasic(ty, Basic::UChar) || (types.isBasic(ty, Basic::Char) && !t.charSigned);
  }
  // carry in Elab.lean (S72, [basic.indet]/2): the expression `e`, of an unsigned ordinary character type, where an
  // indeterminate or erroneous value it produces is no undefined or erroneous behavior: its Loads and calls marked
  // (TK::UCharValue), through the operands of a prvalue conditional and the right operand of a prvalue comma.
  u32 carry(u32 e) {
    if (e == NONE) return e;
    const TExpr x = prog.exprs[e];
    switch (x.kind) {
      case TK::Load: case TK::Call: case TK::MCall: return un(TK::UCharValue, e);
      case TK::Cond: {
        if (x.flag) return e;
        u32 a = carry(x.b), b = carry(x.c);
        TExpr y = prog.exprs[e];
        y.b = a;
        y.c = b;
        prog.exprs.push(y);
        return prog.exprs.n - 1;
      }
      case TK::Comma: {
        u32 b = carry(x.b);
        TExpr y = prog.exprs[e];
        y.b = b;
        prog.exprs.push(y);
        return prog.exprs.n - 1;
      }
      default: return e;
    }
  }
  u32 carryIf(TypeId ty, u32 e) { return ucharLike(ty) ? carry(e) : e; }
  // A discarded-value expression ([expr.context]/2): a class prvalue materialized; S72: one of an unsigned ordinary
  // character type carries an indeterminate or erroneous value ([basic.indet]/2, carry).
  u32 discard(const R& r) {
    if (r.lvalue || r.xv) return r.e;
    if (types[r.ty].kind != TyKind::Class) return carryIf(r.ty, r.e);
    u32 tmp = tempOf(r.c, r.ty, r.e);
    return tmp;
  }
  u32 bin(TK k, u32 a, u32 b) {
    u32 r = mk(k);
    prog.exprs[r].a = a;
    prog.exprs[r].b = b;
    return r;
  }

  bool isPtr(TypeId ty) const { return types[ty].kind == TyKind::Ptr; }
  bool isArray(TypeId ty) const { return types[ty].kind == TyKind::Array; }
  bool isIntTy(TypeId ty) const { return types[ty].kind == TyKind::Basic && isInteger(types[ty].basic); }
  Basic basicOf(TypeId ty) const { return types[ty].basic; }
  R prInt(Basic b, u32 e) { return R{e, types.basic(b), false, false, false}; }

  // Whether the definition of class `c` has begun at the point and it is not complete there: the
  // point is in its definition (Env.beingDefined).
  bool beingDefined(ClassId c) const {
    if (!lk || classComplete(c)) return false;
    lookup::EventId d = lk->definitionOf(c);
    return d.v != NONE && d.v < point;
  }
  // [expr.ref]/5: the class of an object expression is complete, unless the class member access
  // appears in the definition of that class, which the definition of a class nested in it is part
  // of (Env.accessOk, incompleteAccess).
  bool accessOk(ClassId c) const { return classComplete(c) || beingDefined(c); }
  static const char* incompleteAccess() { return "member access into an incomplete class"; }
  // A class, if it is complete here, with what analysis recorded of it (Env.cls?).
  const ClassInfo* clsOf(TypeId ty) const {
    if (types[ty].kind != TyKind::Class || !classComplete(types[ty].cls)) return nullptr;
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == types[ty].cls) return &classes[i];
    return nullptr;
  }
  const MemberInfo& mem(const ClassInfo& c, u32 k) const { return memberInfos[c.from + k]; }
  // Whether the type is an abstract class ([class.abstract]/4: one of whose virtual functions the
  // final overrider is pure), or an array of them (Env.abstract).
  bool isAbstract(TypeId t) const {
    while (types[t].kind == TyKind::Array) t = types[t].inner;
    const ClassInfo* c = clsOf(t);
    if (!c) return false;
    for (u32 i = 0; i < c->vN; i++)
      if (virtuals[c->vFrom + i].overPure) return true;
    return false;
  }
  // [basic.lval]/9: a prvalue does not have an abstract class type (nor an array of one).
  bool prvalueOk(TypeId t) { return !isAbstract(t) || err("a prvalue of abstract class type"); }
  const MethodInfo* method(const ClassInfo& c, Str n) const {
    for (u32 k = 0; k < c.mN; k++)
      if (methodInfos[c.mFrom + k].name == n) return &methodInfos[c.mFrom + k];
    return nullptr;
  }
  bool accessible(ClassId cls) const {
    for (u32 i = 0; i < access.n; i++)
      if (access[i] == cls) return true;
    return false;
  }
  // The direct base classes of class `c` as the log's `define` events before the point give them
  // (viewAt in Lookup.lean).
  u32 baseCountOf(ClassId c) const { return lk ? lk->baseCountAt(point, c) : 0; }
  bool baseAtOf(ClassId c, u32 i, ClassId& b, Access& a) const { return lk && lk->baseAtPoint(point, c, i, b, a); }
  bool baseVirtualOf(ClassId c, u32 i) const { return lk && lk->baseVirtualAt(point, c, i); }
  // The classes and the point of use as the access rules see them ([class.access.base]): the base
  // classes the log gives at the point, and R occurring in a direct member of each class in
  // `access`. Mirrors Env.view.
  struct View : AccessView {
    const Sema& s;
    explicit View(const Sema& x) : s(x) {}
    u32 baseCount(ClassId c) const override { return s.baseCountOf(c); }
    bool baseAt(ClassId c, u32 i, ClassId& b, Access& a) const override { return s.baseAtOf(c, i, b, a); }
    bool isVirtualBase(ClassId c, u32 i) const override { return s.baseVirtualOf(c, i); }
    bool isIn(ClassId c) const override { return s.accessible(c); }
    u32 inMemberN() const override { return s.access.n; }
    ClassId inMember(u32 i) const override { return s.access[i]; }
  };
  // The view of this analysis, which [over.ics.rank]/4.4 asks whether one base class is derived from
  // another (Conv.above in Overload.lean: the base classes of the target).
  View selfView{*this};
  // `x == y` and `x != y` where an operand has a class type with a member operator== ([over.match.oper]/3,
  // /7, /8, /10; eqOperator in Elab.lean): the member candidates of a search for operator@ in the scope of
  // the class of `x`; no non-member candidates in the subset (MODEL.md 14 [I]) and no built-in ones for an
  // operand of a class without conversion functions; the rewritten candidates of /3.4, for != the member
  // candidates of `x == y` that are rewrite targets with first operand `x` (/4), for both the synthesized
  // ones with reversed parameters of `y == x`; best by overload::betterOperator; a call in operator
  // notation with unsequenced operands (TK::OpCall), `!(x == y)` or `!(y == x)` for a rewritten !=.
  bool eqOperator(bool ne, const R& x, const R& y, R& out) {
    struct OpCand {
      Cand c;
      R o, a;
      overload::Rewrite rw;
    };
    Vec<OpCand> cands;
    Vec<Cand> ms;
    Vec<u32> ks;
    Vec<overload::Ics> icss;
    Vec<overload::Rewrite> rws;
    auto done = [&](bool r) {
      free(cands.p);
      free(ms.p);
      free(ks.p);
      free(icss.p);
      free(rws.p);
      return r;
    };
    // a search for `n` in the scope of the class of `o`, its member functions, into `ms`
    auto members = [&](const R& o, Str n) {
      ms.n = 0;
      if (!isClass(o.ty)) return true;
      ClassId c = types[o.ty].cls;
      if (!accessOk(c)) return true;
      MemberFound mf;
      if (!lookupMember(c, n, mf)) return true;
      if (!candidates(mf.decl, foundIds.p + mf.setFrom, mf.setN, mf.f.homesN ? &mf.f.home(0) : (const lookup::HomeRec*)nullptr,
                      mf.f.homesN, ms))
        return err(incompleteAccess());
      return true;
    };
    // /4: a rewrite target with first operand `o` unless the search for operator!= in the scope of its
    // class finds a function that would correspond to it ([basic.scope.scope]/4)
    auto target = [&](const R& o, const Cand& c, bool& t) {
      Vec<Cand> saved = ms;
      ms = Vec<Cand>{};
      bool good = members(o, Str("operator!="));
      t = true;
      for (u32 i = 0; good && i < ms.n; i++) {
        const MethodInfo& d = ms[i].m;
        bool same = d.paramsN == c.m.paramsN && d.c == c.m.c && d.rq == c.m.rq && d.isStatic == c.m.isStatic;
        for (u32 k = 0; same && k < d.paramsN; k++) same = methodParams[d.paramsFrom + k] == methodParams[c.m.paramsFrom + k];
        if (same) t = false;
      }
      free(ms.p);
      ms = saved;
      return good;
    };
    if (!members(x, ne ? Str("operator!=") : Str("operator=="))) return done(false);
    for (u32 i = 0; i < ms.n; i++) cands.push(OpCand{ms[i], x, y, overload::Rewrite{false, false}});
    if (ne) {
      if (!members(x, Str("operator=="))) return done(false);
      Vec<Cand> eqX = ms;
      ms = Vec<Cand>{};
      for (u32 i = 0; i < eqX.n; i++) {
        bool t;
        if (!target(x, eqX[i], t)) {
          free(eqX.p);
          return done(false);
        }
        if (t) cands.push(OpCand{eqX[i], x, y, overload::Rewrite{true, false}});
      }
      free(eqX.p);
    }
    if (!members(y, Str("operator=="))) return done(false);
    {
      Vec<Cand> eqY = ms;
      ms = Vec<Cand>{};
      for (u32 i = 0; i < eqY.n; i++) {
        bool t;
        if (!target(y, eqY[i], t)) {
          free(eqY.p);
          return done(false);
        }
        if (t) cands.push(OpCand{eqY[i], y, x, overload::Rewrite{true, true}});
      }
      free(eqY.p);
    }
    // [over.match.viable]: one parameter besides the object parameter, an implicit conversion sequence for
    // each, in the order of the operands, the reversed candidate's parameters reversed
    for (u32 k = 0; k < cands.n; k++) {
      const OpCand& oc = cands[k];
      const MethodInfo& m = oc.c.m;
      if (m.paramsN != 1) continue;
      TypeId pt = methodParams[m.paramsFrom];
      bool ok = false;
      overload::Ics ai;
      bool good = types[pt].kind == TyKind::Ref ? icsRef(types[pt].c, types[pt].inner, oc.a, ok, ai, types.isRvalueRef(pt)) : icsValue(pt, oc.a, nullptr, ok, ai);
      if (!good) return done(false);
      overload::Ics oi;
      bool oviable;
      if (m.isStatic) {
        oi = overload::Ics{};
        oi.s.src = types.classT(oc.c.obj);
        oi.s.anyObject = true;
        oviable = true;
      } else {
        oviable = icsObject(oc.c.obj, m.c, m.rq, oc.o, oi);
      }
      if (!ok || !oviable) continue;
      ks.push(k);
      if (oc.rw.reversed) {
        icss.push(ai);
        icss.push(oi);
      } else {
        icss.push(oi);
        icss.push(ai);
      }
      rws.push(oc.rw);
    }
    char nm[300];
    const char* opn = ne ? "!=" : "==";
    if (ks.n == 0) {
      snprintf(nm, sizeof nm, "no operator function is viable for the operands of '%s' ([over.match.oper]/8)", opn);
      return done(err(nm));
    }
    u32 w = overload::best(ks.n, [&](u32 i, u32 j) {
      return overload::betterOperator(types, icss.p + i * 2, rws[i], icss.p + j * 2, rws[j], 2);
    });
    if (w == NONE) {
      snprintf(nm, sizeof nm, "'%s' is ambiguous: no candidate is better than all the others ([over.match.best.general]/3)", opn);
      return done(err(nm));
    }
    const OpCand sel = cands[ks[w]];
    const MethodInfo m = sel.c.m;
    const char* n = sel.rw.rewritten ? "operator==" : ne ? "operator!=" : "operator==";
    ClassId oc = isClass(sel.o.ty) ? types[sel.o.ty].cls : sel.c.obj;
    if (!memberOkIn(sel.c.homesFrom, sel.c.homesN, oc, m.isStatic ? ClassId{} : oc)) {
      snprintf(nm, sizeof nm, "'%s' is a private or protected member", n);
      return done(err(nm));
    }
    if (m.deleted) {
      snprintf(nm, sizeof nm, "the member function '%s' is deleted", n);   // [dcl.fct.def.delete]/2
      return done(err(withReason(nm, m.delHas, m.delFrom, m.delN)));
    }
    // /10: a rewritten operator== returns cv bool
    if (sel.rw.rewritten && !types.isBasic(m.ret, Basic::Bool))
      return done(err("a rewritten operator== candidate selected for this operator does not return bool ([over.match.oper]/10)"));
    if (m.isStatic) return done(err("a static operator function is not in the reference yet"));
    if (isAbstract(methodParams[m.paramsFrom])) {
      snprintf(nm, sizeof nm, "'%s' is called with a parameter of abstract class type", n);
      return done(err(nm));
    }
    if (!prvalueOk(m.ret)) return done(false);
    // [expr.call]/7: the implicit object parameter is initialized with the object, a prvalue materialized,
    // converted to the member function's class along the unique path
    u32 oe = sel.o.e;
    if (!sel.o.lvalue && !sel.o.xv) {
      if (!dtorCheck(sel.o.ty)) return done(false);   // [class.temporary]/1
      oe = tempOf(sel.o.c, sel.o.ty, sel.o.e);
    }
    BasePath p;
    if (!pathOf(oc, sel.c.cls, p)) {
      snprintf(nm, sizeof nm, "'%s' is a member of an ambiguous base class of the class it is named in", n);
      return done(err(nm));
    }
    oe = toBase(oc, p, oe);
    u32 ae;
    if (!argConv(methodParams[m.paramsFrom], sel.a, ae)) return done(false);
    u32 e = un(TK::MCall, oe);
    prog.exprs[e].cls = sel.c.cls;
    prog.exprs[e].fn = m.fn;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = 1;
    prog.args.push(ae);
    if (m.virt) {
      prog.exprs[e].vcall = 2;
      prog.exprs[e].vcls = oc;
    }
    u32 call = un(TK::OpCall, e);
    prog.exprs[call].flag = sel.rw.reversed;
    out = callResult(types, m.ret, m.retConst, call, types[m.ret].kind == TyKind::Ref ? un(TK::RefGlv, call) : NONE);
    // /10: != by a rewritten candidate is !(x == y) or !(y == x)
    if (ne && sel.rw.rewritten) out = prInt(Basic::Bool, un(TK::LogNot, rvalue(out).e));
    return done(true);
  }
  // [expr.typeid]/6, /7: the type a type_info object represents for the type of a type-id or an
  // expression: a reference's referenced type, cv-unqualified, an array's qualification its elements'
  // (typeidTy in Elab.lean).
  TypeId typeidTy(TypeId t) {
    if (types[t].kind == TyKind::Ref) t = types[t].inner;
    return unqualArray(t, 1000);
  }
  TypeId unqualArray(TypeId t, u32 fuel) {
    if (fuel == 0 || types[t].kind != TyKind::Array) return t;
    TypeId e = unqualArray(types[t].inner, fuel - 1);
    return types.array(false, e, types[t].bound);
  }
  // The class `n` of the namespace std of the global namespace of the implementation's headers, if the
  // unit has it, by its keys: the namespace std of the global namespace, the scope its decl event records,
  // and the class `n` of that scope (Env.stdImplClass); none otherwise.
  ClassId stdImplClass(Str n) const {
    if (!lk) return ClassId{};
    lookup::NsId ns = lk->namespaces.find(lookup::NsKey::mkNamed(lookup::ScopeId{0}, Str("std")));
    if (ns.v == NONE) return ClassId{};
    for (u32 i = 0; i < lk->log.size(); i++) {
      const lookup::Event& e = lk->log.v[i];
      if (e.tag != lookup::EventKind::Decl || e.scope.v != 0 || !(e.name == Str("std")) ||
          e.kind.k != lookup::Kind::Namespace || !(e.kind.ns == ns))
        continue;
      ClassId c = lk->classes.find(lookup::ClassKey::mkNamed(e.kind.scope, n));
      for (u32 k = 0; k < implClasses.n; k++)
        if (implClasses[k] == c) return c;
      return ClassId{};
    }
    return ClassId{};
  }
  // [expr.typeid]/8: std::type_info is not predefined; the class of the implementation's <typeinfo>,
  // complete at analysis's point, which its declaration in the header precedes; else the program is
  // ill-formed (typeInfoClass in Elab.lean).
  bool typeInfoClass(ClassId& out) {
    out = stdImplClass(Str("type_info"));
    if (out.v != NONE && classComplete(out)) return true;
    return err("a typeid expression without a standard library declaration of std::type_info before it ([expr.typeid]/8: include <typeinfo>)");
  }
  // Whether `t` is a class that has a member function `operator==` of its own or of a base class, which
  // only the implementation's `type_info` declares (Env.hasOperatorEq).
  bool hasOperatorEq(TypeId t) const {
    if (types[t].kind != TyKind::Class) return false;
    Vec<ClassId> cl;
    View(*this).closure(types[t].cls, cl);
    bool found = false;
    for (u32 j = 0; j < cl.n && !found; j++)
      if (const ClassInfo* ci = classById(cl[j]))
        for (u32 k = 0; k < ci->mN && !found; k++) found = methodInfos[ci->mFrom + k].name == Str("operator==");
    free(cl.p);
    return found;
  }
  // Whether class `b` is class `d` or a base class of it, ambiguous or not (Env.reaches).
  bool reaches(ClassId d, ClassId b) const { return d == b || View(*this).derived(d, b); }
  // The path from class `d` to its base class subobject of class `b`, if `b` is `d` or an unambiguous
  // base class of `d` (Env.path?).
  bool pathOf(ClassId d, ClassId b, BasePath& p) const { return View(*this).path(d, b, p); }
  // The path from class `d` to its base class subobject of class `b`: a conversion to an ambiguous base
  // class is ill-formed ([conv.ptr]/3, [dcl.init.ref]/5, [class.member.lookup]/10; Env.basePath).
  bool basePath(ClassId d, ClassId b, BasePath& p) {
    if (pathOf(d, b, p)) return true;
    return err("the base class is ambiguous");
  }
  // What class member lookup found for a name in class `c` ([class.member.lookup]; MemberFound in
  // Elab.lean): the lookup set, its declarations `foundIds[setFrom .. setFrom + setN)` latest first,
  // the class whose scope declares them, the number of base class hops from `c` up to it, and the
  // entity the name denotes, that of the first declaration of the set that has one (as `bound`),
  // none for a member type or an injected-class-name.
  // An access option of a member (MemberFound.homes in Elab.lean): a class as which access control
  // sees the member, with its access there.
  struct HomeOpt { ClassId cls; Access acc; };
  Vec<HomeOpt> homeOpts;
  // The classes and accesses as which access control sees the declaration `id`, of declared access
  // `acc`, in the homes `h` (`hn` records, lookup::HomeRec or RefHome): in each home, the access of the
  // member using-declarator of that class that names it ([class.access.general]/4,
  // [namespace.udecl]/16), or else its own; with no homes, the class `x` that declares it. Appended to
  // homeOpts (Env.homesOf).
  template <class H>
  void homesOf(const H* h, u32 hn, u32 id, ClassId x, Access acc, u32& from, u32& n) {
    from = homeOpts.n;
    if (hn == 0) homeOpts.push(HomeOpt{x, acc});
    for (u32 i = 0; i < hn; i++) {
      if (idOf(h[i]) != NONE) continue;
      Access a = acc;
      for (u32 j = i + 1; j < hn && idOf(h[j]) != NONE; j++)
        if (idOf(h[j]) == id) a = h[j].access;
      homeOpts.push(HomeOpt{h[i].cls, a});
    }
    n = homeOpts.n - from;
  }
  static u32 idOf(const lookup::HomeRec& h) { return h.id.v; }
  static u32 idOf(const RefHome& h) { return h.id; }
  // Whether a member that access control sees as the members `n` options from `from` of homeOpts,
  // designated in class `nc`, can be named here: as one of them ([class.access.base]/5; [class.paths]/1)
  // (Env.memberOkIn).
  bool memberOkIn(u32 from, u32 n, ClassId nc, ClassId obj) const {
    for (u32 i = 0; i < n; i++)
      if (memberOk(homeOpts[from + i].cls, homeOpts[from + i].acc, nc, obj)) return true;
    return false;
  }
  // The record of the member function whose member-declaration is the event `i`, with the class that
  // declares it (its entity's owner): what its complete class says of it, or in the definition of a
  // class being defined its record bound at its point of declaration (Env.methodOf in Elab.lean).
  const MethodInfo* methodOf(u32 i, ClassId& owner) const {
    const VarInfo* v = entity(i);
    if (!v || !v->method || v->owner.v == NONE) return nullptr;
    owner = v->owner;
    if (const ClassInfo* ci = classInfo(v->owner))
      for (u32 k = 0; k < ci->mN; k++)
        if (methodInfos[ci->mFrom + k].id == i) return &methodInfos[ci->mFrom + k];
    for (u32 j = 0; j < recs.n; j++)
      if (recs[j].id == i) return &recs[j];
    return nullptr;
  }
  // [basic.scope.scope]/3, /4: whether the member functions `b` and `m`, considered as members of one
  // class, correspond (correspondsIn in Elab.lean).
  bool correspondsIn(const MethodInfo& b, const MethodInfo& m) const {
    if (!(b.name == m.name) || b.paramsN != m.paramsN) return false;
    for (u32 i = 0; i < b.paramsN; i++)
      if (methodParams[b.paramsFrom + i] != methodParams[m.paramsFrom + i]) return false;
    return b.isStatic || m.isStatic || lookup::objectCorresponds(b.c, m.c, b.rq, m.rq);
  }
  // [namespace.udecl]/11: whether the declaration `i` of the lookup set `set`, found in the classes of
  // the `hn` homes `h`, is a base member function a using-declarator of a home class `x` names that,
  // considered as a member of `x`, corresponds to a function `x` declares in the set (Env.hide).
  template <class H>
  bool hidden(const H* h, u32 hn, const u32* set, u32 setN, u32 i) const {
    ClassId bo;
    const MethodInfo* b = methodOf(i, bo);
    if (!b) return false;
    for (u32 k = 0; k < hn; k++) {
      if (idOf(h[k]) != NONE) continue;
      bool named = false;
      for (u32 j = k + 1; j < hn && idOf(h[j]) != NONE; j++) named |= idOf(h[j]) == i;
      if (!named) continue;
      for (u32 j = 0; j < setN; j++) {
        ClassId o;
        const MethodInfo* m = methodOf(set[j], o);
        if (m && o == h[k].cls && correspondsIn(*b, *m)) return true;
      }
    }
    return false;
  }
  // A candidate function of a call of a member function (Cand in Elab.lean): its record, the class of
  // which it is a direct member, the class of its implicit object parameter ([over.match.funcs.general]/4,
  // [namespace.udecl]/12), whether a using-declarator named it, and as which members access control sees
  // it (homeOpts).
  struct Cand {
    MethodInfo m;
    ClassId cls, obj;
    bool via = false;
    u32 homesFrom = 0, homesN = 0;
  };
  // The candidate functions of a call of a member function whose lookup set holds the declarations
  // `set`, found in the classes of the homes `h` ([over.call.func]/2, /3, [over.match.funcs.general]/1):
  // the member functions of the set after /11's hiding, of each class that declares one, in declaration
  // order, those of a complete class as it says of them, those of a class being defined the records
  // bound at their points of declaration ([expr.ref]/5, [class.member.lookup]/3); those a
  // using-declarator of a class names as members of that class (/12). With no function in the set, those
  // of class `cls`, none. False if a class is neither (Env.candidates in Elab.lean).
  template <class H>
  bool candidates(ClassId cls, const u32* set0, u32 setN0, const H* h, u32 hn, Vec<Cand>& cs) {
    Vec<u32> set;
    Vec<ClassId> owners;
    auto done = [&](bool r) {
      free(set.p);
      free(owners.p);
      return r;
    };
    for (u32 i = 0; i < setN0; i++)
      if (!hidden(h, hn, set0, setN0, set0[i])) set.push(set0[i]);
    auto in = [&](u32 id) {
      for (u32 i = 0; i < set.n; i++)
        if (set[i] == id) return true;
      return false;
    };
    for (u32 i = 0; i < set.n; i++) {
      ClassId o;
      if (!methodOf(set[i], o)) continue;
      bool seen = false;
      for (u32 k = 0; k < owners.n; k++) seen |= owners[k] == o;
      if (!seen) owners.push(o);
    }
    if (owners.n == 0) owners.push(cls);
    auto add = [&](const MethodInfo& m, ClassId c) {
      Cand k{m, c, c, false, 0, 0};
      for (u32 a = 0; a < hn && !k.via; a++) {
        if (idOf(h[a]) != NONE) continue;
        for (u32 j = a + 1; j < hn && idOf(h[j]) != NONE; j++)
          if (idOf(h[j]) == m.id) {
            k.via = true;
            if (!m.isStatic) k.obj = h[a].cls;
            break;
          }
      }
      homesOf(h, hn, m.id, c, m.access, k.homesFrom, k.homesN);
      cs.push(k);
    };
    for (u32 o = 0; o < owners.n; o++) {
      ClassId c = owners[o];
      if (const ClassInfo* ci = classById(c)) {
        for (u32 k = 0; k < ci->mN; k++)
          if (in(methodInfos[ci->mFrom + k].id)) add(methodInfos[ci->mFrom + k], c);
      } else if (beingDefined(c)) {
        for (u32 j = 0; j < recs.n; j++) {
          ClassId ro;
          if (in(recs[j].id) && methodOf(recs[j].id, ro) && ro == c) add(recs[j], c);
        }
      } else {
        return done(false);
      }
    }
    return done(true);
  }
  struct MemberFound {
    lookup::Found f;
    // the class of which the member is a direct member: its entity's owner, also when a member
    // using-declarator of another class named it; else the class the search found it in
    // (MemberFound.decl in Elab.lean)
    ClassId decl;
    // as which members access control sees it (homeOpts)
    u32 homesFrom = 0, homesN = 0;
    // the path from the class searched to its base class subobject of `decl`, if `decl` is an
    // unambiguous base of it ([expr.ref]/9)
    bool hasPath = false;
    BasePath path;
    u32 setFrom = 0, setN = 0;
    bool hasEnt = false;
    VarInfo ent{};
    bool method() const { return hasEnt && ent.method; }
  };
  Vec<u32> foundIds;
  // Qualified name lookup of `n` in class `c` from the point analysis has reached
  // ([basic.lookup.qual.general]/3, [class.qual]/1, [class.member.lookup]/3 to /5): the parser's
  // classification query over the log up to the point (classifyAt). The search in the scope of `c`
  // finds its own members and then its injected-class-name ([class.pre]/2), `Own`, before those of
  // its base classes, which `Member` adds. Mirrors Env.lookupMember.
  bool lookupMember(ClassId c, Str n, MemberFound& out) {
    if (!lk) return false;
    lookup::Found f = lk->classifyAt(point, access.p, access.n, lookup::Lookup::Own, n, c);
    if (f.decl.v == NONE) f = lk->classifyAt(point, access.p, access.n, lookup::Lookup::Member, n, c);
    if (f.decl.v == NONE) return false;
    out = MemberFound{};
    out.f = f;
    out.decl = f.decl;
    out.setFrom = foundIds.n;
    lk->lookupSet(f, n, foundIds);
    out.setN = foundIds.n - out.setFrom;
    // [namespace.udecl]/11: the set a using-declarator names leaves out the base member functions that
    // correspond to a function of its class
    if (f.homesN > 0) {
      Vec<u32> kept;
      for (u32 i = 0; i < out.setN; i++)
        if (!hidden(&f.home(0), f.homesN, foundIds.p + out.setFrom, out.setN, foundIds[out.setFrom + i]))
          kept.push(foundIds[out.setFrom + i]);
      for (u32 i = 0; i < kept.n; i++) foundIds[out.setFrom + i] = kept[i];
      foundIds.n = out.setFrom + kept.n;
      out.setN = kept.n;
      free(kept.p);
    }
    u32 entId = NONE;
    for (u32 i = 0; i < out.setN; i++)
      if (const VarInfo* v = entity(foundIds[out.setFrom + i])) {
        out.hasEnt = true;
        out.ent = *v;
        entId = foundIds[out.setFrom + i];
        if (f.naming.v != NONE && v->owner.v != NONE && f.naming != v->owner) {
          out.ent.viaCls = f.naming;
          out.ent.viaDecl = v->owner;
        }
        if (v->owner.v != NONE) out.decl = v->owner;
        break;
      }
    out.hasPath = pathOf(c, out.decl, out.path);
    homesOf(f.homesN ? &f.home(0) : (const lookup::HomeRec*)nullptr, f.homesN, entId, f.decl, out.hasEnt ? out.ent.acc : Access::Public,
            out.homesFrom, out.homesN);
    return true;
  }
  // Class member lookup of `n` in class `c` from the point (lookupMember), for class member access,
  // `C::m` and `&C::m`. [class.member.lookup]/6: if `c` is being defined, the program is ill-formed,
  // no diagnostic required, when the declaration set found differs from that of a search from
  // immediately after the class-specifier of `c` (/3); the log already holds the definition of `c`
  // and its completion, so it is diagnosed. `found` is false if nothing is found. Mirrors
  // Env.memberLookup.
  bool differsErr(Str n) {
    char buf[400];
    snprintf(buf, sizeof buf,
             "'%.*s' found in the class here is not what the complete class finds; the program is ill-formed, no diagnostic required ([class.member.lookup]/6)",
             (int)n.n, n.p);
    return err(buf);
  }
  bool memberLookup(ClassId c, Str n, MemberFound& out, bool& found) {
    found = lookupMember(c, n, out);
    if (!found) {
      // nothing found from the point, or an invalid declaration set (/6), against what the complete
      // class finds (differsFromComplete in Elab.lean)
      bool here = ambiguousMember(c, n);
      if (beingDefined(c) && lk) {
        lookup::EventId done = lk->completionOf(c);
        if (done.v != NONE) {
          lookup::Found a = lk->classifyAt(point, access.p, access.n, lookup::Lookup::Member, n, c);
          lookup::Found b = lk->classifyAt(done.v + 1, access.p, access.n, lookup::Lookup::Member, n, c);
          if (!(a == b) && (a.ambiguous || b.ambiguous))
            return differsErr(n);
        }
      }
      if (here) {
        char buf[256];
        lookup::ambiguousMessage(buf, sizeof buf, n);
        return err(buf);
      }
      return true;
    }
    if (!beingDefined(c)) return true;
    lookup::EventId done = lk->completionOf(c);
    if (done.v == NONE) return true;
    u32 saved = point;
    point = done.v + 1;
    MemberFound whole;
    bool same = lookupMember(c, n, whole) && whole.setN == out.setN;
    for (u32 i = 0; same && i < out.setN; i++) same = foundIds[whole.setFrom + i] == foundIds[out.setFrom + i];
    point = saved;
    if (!same)
      return differsErr(n);
    return true;
  }
  // The message for a member the search from the point does not find: in a class being defined, only
  // those declared before the point are found ([class.member.lookup]/3). Mirrors Env.noMember.
  const char* noMember(ClassId c) const {
    return beingDefined(c) ? "no member of that name is declared before this point" : "no member of that name";
  }
  // The subobject of class `c` that a designator `.n` designates in it ([dcl.init.aggr]/3.1, by the
  // lookup set of `n` in `c`): its index `k`, and `anon` if the designated member is a member of
  // the anonymous union member `k`; false unless it is a non-static data member of `c` itself.
  // Mirrors Env.designated.
  bool designated(ClassId c, Str n, u32& k, bool& anon) {
    MemberFound mf;
    if (!lookupMember(c, n, mf) || mf.decl != c || !mf.hasEnt || mf.ent.field == NONE) return false;
    k = mf.ent.field;
    anon = mf.ent.fieldIn != NONE;
    return true;
  }
  // Whether the declaration set of the search for `n` in class `c` from the point is invalid
  // ([class.member.lookup]/6).
  bool ambiguousMember(ClassId c, Str n) const {
    return lk && lk->classifyAt(point, access.p, access.n, lookup::Lookup::Member, n, c).ambiguous;
  }
  // The base class subobject at the path of base-specifiers `p` from the object `e` of class `cls`:
  // the base class subobject `k` of a class is its subobject `k` ([class.derived.general]/2), the base
  // classes being those the log's `define` events give, so also for a class being defined
  // (Env.toBase).
  u32 toBase(ClassId cls, const BasePath& p, u32 e) {
    for (u32 i = 0; i < p.n; i++) {
      ClassId b;
      Access a;
      if (!baseAtOf(cls, p.k[i], b, a)) break;
      u32 m = un(TK::Member, e);
      prog.exprs[m].cls = cls;
      prog.exprs[m].value2 = p.k[i];
      e = m;
      cls = b;
    }
    return e;
  }
  // The glvalue `e` of class `cls` as its base class subobject at the path `p` ([dcl.init.ref]/5).
  u32 toBaseL(ClassId cls, const BasePath& p, u32 e) {
    for (u32 i = 0; i < p.n; i++) {
      ClassId b;
      Access a;
      if (!baseAtOf(cls, p.k[i], b, a)) break;
      u32 x = un(TK::Base, e);
      prog.exprs[x].cls = cls;
      prog.exprs[x].value2 = p.k[i];
      e = x;
      cls = b;
    }
    return e;
  }
  // Whether the class of type `b` is a base class of the class of type `d`, ambiguous or not
  // (Env.baseSteps).
  bool baseSteps(TypeId d, TypeId b) const {
    if (!isClass(d) || !isClass(b) || !classById(types[d].cls)) return false;
    return View(*this).derived(types[d].cls, types[b].cls);
  }
  bool ptrBaseSteps(TypeId d, TypeId b) const {
    if (!isPtr(d) || !isPtr(b)) return false;
    return baseSteps(types[d].inner, types[b].inner);
  }
  // An expression of class type converted to its base class `t` as a glvalue: the base class
  // subobject of the object it designates, a prvalue being materialized first; anything else
  // unchanged. The base class is unambiguous, and accessible unless `anyAccess` (Env.asBase).
  bool asBase(TypeId t, R& r, bool anyAccess = false) {
    if (!baseSteps(r.ty, t)) return true;
    BasePath n;
    if (!basePath(types[r.ty].cls, types[t].cls, n)) return false;
    if (!anyAccess && !baseOk(types[t].cls, types[r.ty].cls)) return err("the base class is inaccessible here");
    if (!r.lvalue && !r.xv) {
      if (!dtorCheck(r.ty)) return false;   // [class.temporary]/1
      u32 tmp = tempOf(r.c, r.ty, r.e);
      r.e = tmp;
      r.xv = true;
    }
    r.e = toBaseL(types[r.ty].cls, n, r.e);
    r.ty = t;
    r.zeroLit = false;
    return true;
  }
  // A pointer of type `from` converted to a pointer to its base class subobject at the path `p`
  // ([conv.ptr]/3); with `kind` Downcast, the reverse ([expr.static.cast]/10), `from` then the
  // pointer to the derived class.
  u32 upcast(TypeId from, const BasePath& p, u32 e, TK kind = TK::Upcast) {
    u32 u = un(kind, e);
    prog.exprs[u].cls = types[types[from].inner].cls;
    prog.exprs[u].argsFrom = prog.args.n;
    prog.exprs[u].argsN = p.n;
    for (u32 i = 0; i < p.n; i++) prog.args.push(p.k[i]);
    return u;
  }
  // Whether the member declared in class `decl` with access `acc`, designated in class `n`, can be
  // named here ([class.access.base]/5); for a non-static member named with an object expression
  // of class `obj` (else none), also [class.access.base]/6 and [class.protected]/1.
  bool memberOk(ClassId decl, Access acc, ClassId n, ClassId obj) const {
    View v(*this);
    if (!v.memberAccessible(decl, acc, n)) return false;
    return obj.v == NONE || (v.baseAccessible(n, obj) && v.protectedOk(decl, acc, n, obj));
  }
  // [class.access.base]/4: the base class `b` of class `d` (or `d` itself) is accessible here.
  bool baseOk(ClassId b, ClassId d) const { return View(*this).baseAccessible(b, d); }
  // The object being initialized is the base class subobject of class `subBase` of an object of
  // class `subDerived`, by a special member function of `subDerived` (Env.subobject). [I] For
  // [class.protected]/1 a constructor or assignment operator of `subBase` called there has an
  // object expression of class `subDerived`; any other call one of the class of its object.
  ClassId subBase, subDerived;
  // Whether a constructor or assignment operator of class `cls` declared with access `acc` can be
  // called here ([class.access.base]/5, [class.protected]/1); mirrors Env.specialOk.
  bool specialOk(ClassId cls, Access acc) const { return memberOk(cls, acc, cls, subBase == cls ? subDerived : cls); }
  // Whether the constructor `c` of class `ci`, which overload resolution selected, can be called here: one of
  // the class's as specialOk says; one it inherits ([namespace.udecl]/16) as if it initialized the base class
  // subobject of the object of class `ci` being initialized, designated in its own class, with that object
  // for [class.protected]/1 (MODEL.md 14 [I]). Mirrors Env.ctorAccessOk.
  bool ctorAccessOk(const ClassInfo& ci, const CtorInfo& c) const {
    if (!c.inh) return specialOk(ci.id, c.access);
    View v(*this);
    return v.memberAccessible(c.origin, c.access, c.origin) && v.protectedOk(c.origin, c.access, c.origin, ci.id);
  }
  static const char* ctorAccessMessage(const CtorInfo& c) {
    return c.inh ? "the inherited constructor selected is not accessible as it would be in constructing an object of its class ([namespace.udecl]/16, [class.access.base]/5)"
                 : "the selected constructor is private or protected";
  }
  // [class.dtor]/14: a destructor that is potentially invoked, that of an object of type `t` or of
  // its elements, is not deleted ([dcl.fct.def.delete]/2) and is accessible from the context of the
  // invocation, here ([class.access.base]/5, [class.protected]/1 as specialOk). Not while a
  // conversion sequence is formed by trying an initialization, since sequences ignore deletedness
  // and access ([over.best.ics.general]/2). Mirrors Env.dtorCheck.
  bool dtorCheck(TypeId t) {
    while (types[t].kind == TyKind::Array) t = types[t].inner;
    if (types[t].kind != TyKind::Class) return true;
    const ClassInfo* ci = classById(types[t].cls);
    if (!ci || noNarrowing) return true;
    if (ci->dtorDeleted) return err(withReason("the destructor of the class is deleted", ci->dtorDelHas, ci->dtorDelFrom, ci->dtorDelN));
    if (!specialOk(ci->id, ci->dtorAccess)) return err("the destructor of the class is private or protected");
    return true;
  }
  // R occurs in a direct member of class `cls` and of the classes it is nested in, as in its
  // implicitly defined special member functions (Env.memberCtx).
  void pushMemberCtx(ClassId cls) {
    for (u32 fuel = 1000; cls.v != NONE && fuel > 0; fuel--) {
      access.push(cls);
      const ClassInfo* ci = classById(cls);
      cls = ci ? ci->outer : ClassId{};
    }
  }
  // Whether two classes are one a base class of the other, between which the subset does not
  // convert yet (Env.related).
  bool related(TypeId a, TypeId b) const {
    if (types[a].kind == TyKind::Ptr && types[b].kind == TyKind::Ptr) return related(types[a].inner, types[b].inner);
    if (!isClass(a) || !isClass(b)) return false;
    ClassId x = types[a].cls, y = types[b].cls;
    return x != y && (reaches(x, y) || reaches(y, x));
  }
  const CtorInfo& ctorAt(const ClassInfo& c, u32 k) const { return ctorInfos[c.cFrom + k]; }
  TypeId ctorParam(const CtorInfo& c, u32 i) const { return methodParams[c.paramsFrom + i]; }
  const ClassInfo* classById(ClassId id) const {
    if (!classComplete(id)) return nullptr;
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == id) return &classes[i];
    return nullptr;
  }
  // The lvalue a static data member designates: the variable ([class.static.data]/1), or for a
  // reference, its referent ([expr.type]/1).
  R staticVar(const StaticInfo& si) {
    u32 v = mk(TK::Var);
    prog.exprs[v].obj = Obj::ofVar(si.id);
    prog.exprs[v].flag = true;
    if (types[si.ty].kind == TyKind::Ref)
      return R{refDesig(types[si.ty].inner, typed(un(TK::Load, v), types.ptr(types[si.ty].c, types[si.ty].inner))), types[si.ty].inner,
               true, types[si.ty].c, false};
    return R{v, si.ty, true, si.c, false};
  }
  // A static member named by `C::m` or `E.m` (`found`), as class member lookup found it (`mf`:
  // declared in class `mf.decl`, designated in the naming class `desig`), with its access checked
  // ([class.access.base]/5): a static data member, the variable it is ([class.static.general]/1).
  // Also an enumerator of a member enumeration, a prvalue of its type ([expr.prim.id.qual]/9,
  // [expr.ref]/8). Mirrors staticMember in Elab.lean.
  bool staticMember(const MemberFound& mf, ClassId desig, bool& found, R& out) {
    found = false;
    if (!mf.hasEnt) return true;
    const VarInfo& v = mf.ent;
    if (v.global) {
      found = true;
      if (!memberOkIn(mf.homesFrom, mf.homesN, desig, ClassId{})) return err("the member is private or protected");
      if (v.var.v == NONE) return err("internal: a static data member without its variable");
      out = staticVar(StaticInfo{v.name, v.ty, v.c, v.acc, v.var, false, false});
      return true;
    }
    if (!v.isEnumerator) return true;
    found = true;
    if (!memberOkIn(mf.homesFrom, mf.homesN, desig, ClassId{})) return err("the member is private or protected");
    const EnumInfo* ei = enumOf(v.ty);
    Basic b = ei ? ei->underlying : types[v.ty].kind == TyKind::Basic ? types[v.ty].basic : Basic::Int;
    out = R{intLit(b, v.value), v.ty, false, false, false};
    return true;
  }
  // The entity of the non-static data member `m` of class `cls`, bound at its point of declaration
  // ([basic.scope.pdecl]/1): the subobject `k` of the class, a bit-field of width `w` ([class.bit]/1).
  // Mirrors dataEntity in Elab.lean.
  VarInfo dataEntity(ClassId cls, const MemberDecl& m, u32 k, u32 w) const {
    VarInfo v{m.name, lookup::VarId{}, m.c || arrayConst(m.ty), m.ty, false, scope};
    v.memberOf = cls;
    v.bit = w;
    v.acc = m.access;
    v.owner = cls;
    v.field = k;
    return v;
  }
  // The entity of the member `um`, at index `j`, of the union `u` of the anonymous union member `am`
  // of class `cls`, the subobject `k` of the class ([class.union.anon]/1): named as a member of `cls`,
  // with the access of `am` there. Mirrors anonEntity in Elab.lean.
  VarInfo anonEntity(ClassId cls, const MemberDecl& am, u32 k, ClassId u, const MemberInfo& um, u32 j) const {
    VarInfo v{um.name, lookup::VarId{}, um.c, um.ty, false, scope};
    v.memberOf = cls;
    v.bit = um.width;
    v.acc = am.access;
    v.owner = cls;
    v.field = k;
    v.fieldIn = j;
    v.anonUnion = u;
    v.anonIdx = j;
    return v;
  }
  // The entity of the member function `m` of class `cls`, bound at its point of declaration
  // (methodEntity).
  VarInfo methodEntity(ClassId cls, const MethodDef& m) const {
    VarInfo v{m.name, lookup::VarId{}, false, m.ret, false, scope};
    v.memberOf = cls;
    v.method = true;
    v.owner = cls;
    return v;
  }
  // [class.virtual]/2: whether the member function `m` corresponds to the virtual function `v` of a
  // base class ([basic.scope.scope]/4) and so overrides it; [I] the object parameters, `cv B&` and
  // `cv D&`, are compared as `same` compares those of two declarations in one class, without their
  // classes (overridesVirtual in Elab.lean).
  bool overridesVirtual(lookup::FunId m, const Virtual& v) const {
    if (v.dtor) return false;
    lookup::Fun a = prog.functions.v[m.v];
    a.cls = v.cls;
    return lookup::same(prog.functions, a, prog.functions.v[v.fn.v]);
  }
  // The member function `m` of class `d` at its point of declaration ([basic.scope.pdecl]/1): the
  // function of its key, decided before any ID naming it is stored (MODEL.md 3), appended to
  // `classFns`; for one that lookup finds by name, its entity, and the point past its event
  // ([class.member.lookup]/3); and for one that is not a constructor, a destructor or an assignment
  // operator, its record in `recs`, virtual if declared `virtual` or if it overrides a virtual
  // function of a base class ([class.virtual]/1, /2), the base classes being complete. Mirrors
  // Env.declareMethod in Elab.lean.
  void declareMethod(const ClassDef& d, const MethodDef& m) {
    lookup::Fun key = m.ctor   ? lookup::Fun::mkCtor(d.id, declParams(m.paramsFrom, m.paramsN))
                      : m.dtor ? lookup::Fun::mkDtor(d.id)
                               : lookup::Fun::mkMethod(d.id, m.name, declParams(m.paramsFrom, m.paramsN), m.c, m.rq, m.isStatic);
    lookup::FunId f = declareFun(key);
    classFns.push(f);
    // [except.spec]/1, /2: `noexcept` makes its exception specification non-throwing
    if (m.noexcept_ && !isNothrow(f)) nothrowFns.push(f);
    if (m.ctor || m.dtor || m.id == NONE) return;
    bind(m.id, methodEntity(d.id, m));
    if (!(m.name == Str("operator="))) {
      MethodInfo mi{m.name, m.ret, methodParams.n, m.paramsN, m.c, m.access, m.deleted, m.isStatic, m.rq, f, m.id};
      for (u32 i = 0; i < m.paramsN; i++) methodParams.push(ast.params[m.paramsFrom + i].ty);
      mi.retConst = m.retConst;
      mi.isConstexpr = m.isConstexpr;
      mi.delHas = m.delHas; mi.delFrom = m.delFrom; mi.delN = m.delN;
      mi.virt = m.virt;
      for (u32 b = 0; b < d.nbases && !mi.virt; b++)
        if (const ClassInfo* bci = classById(d.bases[b]))
          for (u32 i = 0; i < bci->vN && !mi.virt; i++) mi.virt = overridesVirtual(f, virtuals[bci->vFrom + i]);
      recs.push(mi);
    }
    past(m.id);
  }
  // Whether the records of the member functions of the complete class `c`, bound at their points of
  // declaration, are what the class says of them, but for whether each is pure or `final`
  // (Env.recordsAre in Elab.lean).
  bool recordsBound(const ClassInfo& c) const {
    for (u32 k = 0; k < c.mN; k++) {
      const MethodInfo& m = methodInfos[c.mFrom + k];
      if (m.id == NONE) continue;
      const MethodInfo* r = nullptr;
      for (u32 i = recs.n; i-- > 0;)
        if (recs[i].id == m.id) { r = &recs[i]; break; }
      if (!r || !(r->name == m.name) || r->ret != m.ret || r->retConst != m.retConst || r->paramsN != m.paramsN || r->c != m.c ||
          r->access != m.access || r->deleted != m.deleted || r->isStatic != m.isStatic || r->rq != m.rq ||
          r->fn.v != m.fn.v || r->virt != m.virt)
        return false;
      for (u32 i = 0; i < m.paramsN; i++)
        if (methodParams[r->paramsFrom + i] != methodParams[m.paramsFrom + i]) return false;
    }
    return true;
  }
  // Whether the entities of the members of class `d` bound to the events that declare them are what
  // the complete class `c` says of them ([class.member.lookup]/3): its data members and the members
  // of its anonymous union members ([class.union.anon]/1), with their places among the subobjects,
  // and its member functions. They are bound earlier, each data member at its point of declaration
  // (elabItems) and the member functions at the class-head; this is the check at the closing brace.
  // Mirrors classEntities and Env.boundAre in Elab.lean.
  bool entitiesBound(const ClassInfo& c, const ClassDef& d) const {
    // the subobjects of the class are its base class subobject, if it has a base class, then the
    // members of `d` in order: member `k` of `d` is subobject `k + nb`
    u32 nb = d.nbases;
    auto is = [&](u32 id, const VarInfo& v) {
      const VarInfo* b = entity(id);
      return id == NONE || (b && b->same(v));
    };
    for (u32 k = 0; k < d.n && k + nb < c.n; k++) {
      const MemberDecl& m = ast.members[d.from + k];
      if (m.anon) {
        // the members of the anonymous union and their events, in order
        const ClassInfo* u = clsOf(m.ty);
        for (u32 j = 0; u && j < m.anonN && j < u->n; j++)
          if (!is(ast.ids[m.anonFrom + j], anonEntity(c.id, m, k + nb, u->id, mem(*u, j), j))) return false;
        continue;
      }
      if (!is(m.id, dataEntity(c.id, m, k + nb, mem(c, k + nb).width))) return false;
    }
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!is(m.id, methodEntity(c.id, m))) return false;
    }
    return true;
  }
  // A static data member as names denote it: the variable it is (staticEntity in Elab.lean).
  VarInfo staticEntity(const StaticInfo& si, ClassId cls) const {
    VarInfo v{si.name, si.id, si.c, si.ty, true, scope};
    v.acc = si.access;
    v.owner = cls;
    return v;
  }
  // The access of the portion of a declaration after a declarator-id naming a member of class
  // `cls` ([basic.scope.class]/1): the private members of the class and of the classes it is
  // nested in can be named ([class.access.nest]/1). Its names are bound to what the parser's
  // lookup found in those classes' scopes. Mirrors Env.inClass.
  void pushInClass(ClassId cls, u32 fuel = 1000) {
    const ClassInfo* found = classById(cls);
    if (!found || fuel == 0) return;
    const ClassInfo c = *found;
    if (c.outer.v != NONE) pushInClass(c.outer, fuel - 1);
    scope++;
    access.push(c.id);
  }
  // Runs `f` without leaving a diagnostic if it fails; the failure's diagnostic goes to `d`.
  template <class F>
  bool attempt(F f, Diag& d) {
    Diag saved = diag;
    bool ok = f();
    d = diag;
    diag = saved;
    return ok;
  }
  // (*this) in a member function of the current class ([expr.prim.id.general]/2).
  R thisObject() {
    return R{un(TK::Deref, mk(TK::ThisPtr)), types.classT(thisCls), true, thisConst, false};
  }
  bool isClass(TypeId ty) const { return types[ty].kind == TyKind::Class; }
  TypeId scalarOf(TypeId ty) const {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    return ty;
  }
  // Whether a type is complete here ([basic.types.general]/4, [class.mem.general]/11).
  bool complete(TypeId ty) const {
    const Type& x = types[ty];
    if (x.kind == TyKind::Basic) return x.basic != Basic::Void;
    if (x.kind == TyKind::Class) return clsOf(ty) != nullptr;
    // [dcl.enum]/6: an enumeration is complete after its closing brace, or after its enum-base if
    // its underlying type is fixed (elabEnum)
    if (x.kind == TyKind::Enum) return enumOf(ty) != nullptr;
    if (x.kind == TyKind::Array) return complete(x.inner);
    return x.kind != TyKind::Func;
  }
  // [dcl.init.general]/7.
  bool constDefault(TypeId ty) const {
    ty = scalarOf(ty);
    if (types.isBasic(ty, Basic::NullptrT)) return true;
    const ClassInfo* c = clsOf(ty);
    return c && c->constDefault;
  }
  // Default-initialization of an object of the type calls a deleted constructor.
  // Env.defaultText: the message for the deleted default constructor of the class of `ty` (or of its elements), with the text of
  // its deleted-function-body's unevaluated-string (S89)
  bool errDefault(const char* msg, TypeId ty) {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    const ClassInfo* c = types[ty].kind == TyKind::Class ? classById(types[ty].cls) : nullptr;
    for (u32 k = 0; c && k < c->cN; k++)
      if (ctorAt(*c, k).paramsN == 0 && ctorAt(*c, k).deleted)
        return err(withReason(msg, ctorAt(*c, k).delHas, ctorAt(*c, k).delFrom, ctorAt(*c, k).delN));
    return err(msg);
  }
  bool defaultDeleted(TypeId ty) const {
    const ClassInfo* c = clsOf(scalarOf(ty));
    return c && c->defaultDeleted;
  }
  // Whether an object of the type can be copy-initialized from {} ([dcl.init.aggr]/6).
  bool emptyListOk(TypeId ty) const {
    if (types[ty].kind == TyKind::Ref) return false;
    if (types[ty].kind == TyKind::Array) return emptyListOk(types[ty].inner);
    if (isClass(ty)) {
      const ClassInfo* c = clsOf(ty);
      return c && c->emptyListOk;
    }
    return true;
  }
  // The type with every array level const-qualified: a member of a const object.
  TypeId constArray(TypeId ty) {
    if (types[ty].kind != TyKind::Array) return ty;
    return types.array(true, constArray(types[ty].inner), types[ty].bound);
  }
  bool arrayConst(TypeId ty) const { return types[ty].kind == TyKind::Array && types[ty].c; }

  // To a prvalue: lvalue-to-rvalue and array-to-pointer conversions ([conv.lval], [conv.array]).
  // For a class type the conversion copy-initializes the result ([conv.lval]/3).
  // [basic.type.qualifier]/1, /3: whether an object declared with the top-level const `c` and the type `t` is a
  // const object (constObject in Elab.lean): an array's const is in its elements; a reference is no object.
  bool constObject(bool c, TypeId t) const {
    if (types[t].kind == TyKind::Ref) return false;
    if (types[t].kind == TyKind::Array) return types[t].c;
    return c;
  }
  // The complete object `o` recorded as a const object if `isConst` (Program::constObjs; Env.markConst).
  void markConst(Obj o, bool isConst = true) {
    if (isConst) prog.constObjs.push(o);
  }
  // The type of rvalue(r), without its nodes.
  TypeId rvalueTy(const R& r) {
    if ((r.lvalue || r.xv) && isArray(r.ty)) return types.ptr(types[r.ty].c, types[r.ty].inner);
    return r.ty;
  }
  R rvalue(R r) {
    if (!r.lvalue && !r.xv) return r;
    if (isArray(r.ty)) return R{typed(un(TK::Decay, r.e), r.ty), types.ptr(types[r.ty].c, types[r.ty].inner), false, false, false};
    // S92, [conv.func]: the function-to-pointer conversion, the same pointer in the tree
    if (types[r.ty].kind == TyKind::Func) return R{r.e, types.ptr(false, r.ty), false, false, false};
    R out{typed(un(TK::Load, r.e), r.ty), r.ty, false, false, false};
    out.bit = r.bit;
    return out;
  }
  // [conv.prom]/5: a converted bit-field of integral type promotes to int if int can represent
  // all its values, else to unsigned int if that can; otherwise, and for one of enumeration type
  // (/4, note), it promotes as any value of its type.
  R bitPromote(R r) {
    if (r.bit == NONE || r.lvalue || r.xv || types[r.ty].kind != TyKind::Basic || !isInteger(basicOf(r.ty))) return r;
    Basic b = basicOf(r.ty);
    bool sg = isSignedBasic(t, b);
    u32 w = r.bit, ib = bitsOf(t, Basic::Int);
    // S82: the values of a bit-field wider than its type are its type's (bitPromote in Elab.lean)
    if (w > bitsOf(t, b)) w = bitsOf(t, b);
    if (b == Basic::Bool || (sg && w <= ib) || (!sg && w < ib)) return R{toInt(Basic::Int, b, r.e), types.basic(Basic::Int), false, false, false};
    if (!sg && w <= bitsOf(t, Basic::UInt)) return R{toInt(Basic::UInt, b, r.e), types.basic(Basic::UInt), false, false, false};
    r.bit = NONE;
    return r;
  }

  u32 toInt(Basic to, Basic from, u32 e) { return to == from ? e : unB(TK::IntConv, to, e); }
  // A prvalue of arithmetic type `from` converted to the arithmetic type `to`.
  u32 toArith(Basic to, Basic from, u32 e) {
    if (to == from) return e;
    if (!isFloating(to) && !isFloating(from)) return unB(TK::IntConv, to, e);
    u32 r = unB(TK::FloatConv, to, e);
    prog.exprs[r].basic2 = from;
    return r;
  }
  bool isFloatTy(TypeId ty) const { return types[ty].kind == TyKind::Basic && isFloating(types[ty].basic); }

  // An enumeration, if it is complete here ([dcl.enum]/6), with what analysis recorded of it.
  const EnumInfo* enumOf(TypeId ty) const {
    if (types[ty].kind != TyKind::Enum || !enumComplete(types[ty].enm)) return nullptr;
    for (u32 i = 0; i < enums.n; i++)
      if (enums[i].id == types[ty].enm) return &enums[i];
    return nullptr;
  }
  // The type an unscoped enumeration promotes to: [conv.prom]/3 when its underlying type is
  // not fixed, /4 when it is.
  Basic enumPromoted(const EnumInfo& i) const {
    if (i.fixed) return promote(t, i.underlying);
    static const Basic list[] = {Basic::Int, Basic::UInt, Basic::Long, Basic::ULong, Basic::LLong, Basic::ULLong};
    for (Basic b : list)
      if (represents(b, Basic::LLong, static_cast<u64>(i.lo)) && represents(b, Basic::ULLong, i.hi)) return b;
    return Basic::ULLong;
  }
  // A prvalue of unscoped enumeration type after integral promotion; anything else as is.
  R promoteEnum(R r) {
    const EnumInfo* i = enumOf(r.ty);
    if (!i || i->isScoped) return r;
    Basic p = enumPromoted(*i);
    return R{toInt(p, i->underlying, r.e), types.basic(p), false, false, false};
  }
  // The integer value of a prvalue of integer or enumeration type, with the type that
  // represents it. Scoped enumerations count only on request.
  bool intValue(R r, bool scopedToo, u32& e, Basic& b) const {
    e = r.e;
    if (isIntTy(r.ty)) { b = basicOf(r.ty); return true; }
    const EnumInfo* i = enumOf(r.ty);
    if (!i || (i->isScoped && !scopedToo)) return false;
    b = i->underlying;
    return true;
  }
  // Whether the dialect lets two different unscoped enumerations meet in an operator.
  bool mixedEnums(const EnumInfo* a, const EnumInfo* b) const {
    return dialect.enumEnumConversion && a && b && !a->isScoped && !b->isScoped;
  }

  bool asInt(R r, u32& e, Basic& b) {
    r = promoteEnum(bitPromote(rvalue(r)));
    if (!isIntTy(r.ty)) return err("an integer is required");
    e = r.e;
    b = basicOf(r.ty);
    return true;
  }

  // An operand of arithmetic or unscoped enumeration type, the latter promoted.
  bool asArith(R r, u32& e, Basic& b) {
    r = promoteEnum(bitPromote(rvalue(r)));
    if (types[r.ty].kind != TyKind::Basic || !isArith(basicOf(r.ty))) return err("an arithmetic operand is required");
    e = r.e;
    b = basicOf(r.ty);
    return true;
  }
  // [expr.arith.conv]/1: where the usual arithmetic conversions apply, an operand of
  // enumeration type and one of floating-point type make the expression ill-formed.
  bool enumAndFloat(TypeId a, TypeId b) const {
    if (dialect.enumFloatConversion) return false;
    return (types[a].kind == TyKind::Enum && isFloatTy(b)) || (types[b].kind == TyKind::Enum && isFloatTy(a));
  }

  // Contextual conversion to bool, [conv.general]/4 with [conv.bool].
  bool toBool(R r, u32& out) {
    r = promoteEnum(rvalue(r));
    // [dcl.init.general]/15: from std::nullptr_t in a direct-initialization, the value is false
    if (types.isBasic(r.ty, Basic::NullptrT)) { out = bin(TK::Comma, r.e, intLit(Basic::Bool, 0)); return true; }
    if (isIntTy(r.ty)) { out = toInt(Basic::Bool, basicOf(r.ty), r.e); return true; }
    if (isFloatTy(r.ty)) { out = toArith(Basic::Bool, basicOf(r.ty), r.e); return true; }
    if (isPtr(r.ty)) { out = un(TK::PtrToBool, r.e); return true; }
    // [conv.bool]: the null member pointer value is false
    if (types[r.ty].kind == TyKind::MemPtr) { out = memCmp(CmpOp::Ne, 0, r.e, memNull()); return true; }
    return err("a condition must be convertible to bool");
  }
  // The null member pointer value ([conv.mem]/1), and the member pointer value that selects `path` in
  // an object of class `cls`, with no part (TK::MemPtr).
  u32 memNull() { return mk(TK::MemPtr); }
  u32 memPtrTo(ClassId cls, const Path& path) {
    if (path.overflow) pathOverflow = true;
    u32 e = mk(TK::MemPtr);
    prog.exprs[e].flag = true;
    prog.exprs[e].cls = cls;
    prog.exprs[e].argsFrom = prog.paths.n;
    prog.exprs[e].argsN = path.n;
    for (u32 i = 0; i < path.n; i++) prog.paths.push(path.p[i]);
    return e;
  }
  // [conv.mem]/2: the pointer to member `e` of class `b` converted to a pointer to member of the class
  // `d` derived from it, which is complete, along the path of base-specifiers from `d` to its base class
  // subobject of class `b` (TK::MemPtrConv): ill-formed if `b` is a transitively virtual ([class.mi]/4),
  // an ambiguous or, unless `anyAccess` (a cast in C-style or functional notation, [expr.cast]/4), an
  // inaccessible base class of `d` (Env.memPtrToDerived).
  bool memPtrToDerived(ClassId d, ClassId b, u32 e, bool anyAccess, u32& out) {
    if (!classById(d)) return err("the class is incomplete here");
    if (View(*this).transitivelyVirtual(d, b))
      return err("a conversion of a pointer to member to a derived class from a virtual base class or a base class of one");
    BasePath n;
    if (!basePath(d, b, n)) return false;
    if (!anyAccess && !baseOk(b, d)) return err("the base class is inaccessible here");
    out = memPtrPath(TK::MemPtrConv, d, n, e);
    return true;
  }
  // A conversion of the pointer to member `e` (TK::MemPtrConv, TK::MemPtrCast) of or to class `cls`
  // along the path of base-specifiers `p`.
  u32 memPtrPath(TK kind, ClassId cls, const BasePath& p, u32 e) {
    u32 u = un(kind, e);
    prog.exprs[u].cls = cls;
    prog.exprs[u].argsFrom = prog.args.n;
    prog.exprs[u].argsN = p.n;
    for (u32 i = 0; i < p.n; i++) prog.args.push(p.k[i]);
    return u;
  }
  // [expr.eq]/5: the comparison of two member pointer values by the first `depth` steps of their
  // paths (memPtrDepth).
  u32 memCmp(CmpOp o, u32 depth, u32 a, u32 b) {
    u32 e = bin(TK::MemPtrCmp, a, b);
    prog.exprs[e].op = static_cast<u8>(o);
    prog.exprs[e].value = depth;
    return e;
  }
  // [expr.eq]/5: how many leading steps of the paths of two member pointer values of class `c` that
  // are not null decide their equality: none for a union, all of whose members compare equal; the
  // first, the member of `c` itself, for another class, the members of one of its anonymous union
  // members being members of the same union (Env.memPtrDepth in Elab.lean). The class-key is the
  // log's.
  u32 memPtrDepth(ClassId c) const { return lk && lk->isUnion(c) ? 0 : 1; }

  // Whether a pointer converts implicitly to another pointer type: the same pointee with at
  // least the qualification ([conv.qual]), or to void ([conv.ptr]/2).
  bool ptrCompatible(TypeId to, TypeId from) const {
    const Type& a = types[to];
    const Type& b = types[from];
    // [conv.ptr]/2 from an object pointer type only (S92: a pointer to function is none)
    return overload::qualConv(types, from, to) ||
           ((a.c || !b.c) && types.isBasic(a.inner, Basic::Void) && types[b.inner].kind != TyKind::Func);
  }

  // Runs a conversion: an error that says the reference does not model a case is passed on
  // (false); any other makes the candidate not viable (`viable` false).
  template <class F>
  bool viableOr(F f, bool& viable) {
    Diag d;
    viable = attempt(f, d);
    if (!viable && isNotYet(d.msg)) {
      diag = d;
      return false;
    }
    return true;
  }
  // ---- implicit conversion sequences of overload resolution ([over.best.ics]) ----
  // Mirrors the functions of that name in Elab.lean: formed from types, value categories and the
  // classes, they model the initialization of the parameter ([over.best.ics.general]/1) but ignore
  // what does not concern types: access, deletedness, bit-fields bound to references
  // ([over.best.ics.general]/2, [over.ics.ref]/4). The selected function's arguments are then
  // converted, which diagnoses those. Every overload resolution of the subset goes through these
  // and overload::best: calls of functions and of member functions, constructors, and assignment
  // operators. Each returns false only to pass on an error; `viable` says whether there is a
  // sequence.

  // [dcl.init.ref]/4: `t` is reference-related to `s`: similar ([conv.qual]/2) or a base class.
  bool refRelated(TypeId t, TypeId s) { return overload::similar(types, t, s) || baseSteps(s, t); }
  // The type is class `x` or a reference to it ([over.best.ics.general]/4).
  bool ofClass(ClassId x, TypeId t) const {
    if (types[t].kind == TyKind::Ref) t = types[t].inner;
    return isClass(t) && types[t].cls == x;
  }
  // The type of an expression after its Lvalue Transformation.
  TypeId afterLvalue(const R& r) {
    if ((r.lvalue || r.xv) && types[r.ty].kind == TyKind::Func) return types.ptr(false, r.ty);   // S92, [conv.func]
    return (r.lvalue || r.xv) && isArray(r.ty) ? types.ptr(types[r.ty].c, types[r.ty].inner) : r.ty;
  }
  // S92 (FunSig.fnTy): the function type of the function `fi` that is not a member, the language linkage of its first
  // declaration's linkage-specification included ([dcl.link]/1, /5).
  TypeId fnTy(u32 fi) {
    const FunSig& f = funs[fi];
    return types.func(f.ret, f.params.p, f.params.n, f.cLinkage || f.cSpec);
  }
  // S92 (Env.fnDesignator): an id-expression designating the function `fi`, an lvalue of its function type in the tree as the
  // pointer to it (TK::FnAddr); deleted ([dcl.fct.def.delete]/2) and main ([basic.start.main]/3) ill-formed.
  bool fnDesignator(u32 fi, R& out) {
    if (funs[fi].deleted) {
      char dm[300];
      snprintf(dm, sizeof dm, "the function '%.*s' is deleted", (int)funs[fi].name.n, funs[fi].name.p);
      return err(withReason(dm, funs[fi].delHas, funs[fi].delFrom, funs[fi].delN));
    }
    if (isMain(funs[fi].fn)) return err(kMainNamed);
    if (funs[fi].retConst) return err("a function type with a const-qualified return type is not in the reference yet");
    u32 e = mk(TK::FnAddr);
    prog.exprs[e].fn = funs[fi].fn;
    out = R{e, fnTy(fi), true, false, false};
    return true;
  }
  // S92, [expr.unary.op]/3: `&` of a function lvalue (addrOfFn).
  R addrOfFn(const R& r) { return R{r.e, types.ptr(false, r.ty), false, false, false}; }
  // S92 (refDesig): the glvalue a reference to `to` holding the pointer `p` designates; for a reference to function the
  // function lvalue, the pointer itself.
  u32 refDesig(TypeId to, u32 p) { return types[to].kind == TyKind::Func ? p : un(TK::RefGlv, p); }
  // S92 (Env.fnsNamed): the functions that are not members an id-expression's Ref designates.
  void fnsNamed(u32 ref, Vec<u32>& out) const {
    VarInfo v;
    if (ref == NONE || bound(ref, v)) return;
    for (u32 i = 0; i < funs.n; i++)
      if (funFound(i, ref)) out.push(i);
  }
  // S92 (Env.overloadSetOf): `e`, possibly after `&`, designates two or more functions that are not members.
  bool overloadSetOf(u32 e, bool& amp, u32& ref) const {
    const Expr& x = ast.exprs[e];
    amp = false;
    u32 id = e;
    if (x.kind == EKind::Unary && x.op == Str("&") && ast.exprs[x.a].kind == EKind::Ident) { amp = true; id = x.a; }
    if (ast.exprs[id].kind != EKind::Ident) return false;
    ref = ast.exprs[id].ref;
    if (ambiguousRef(ref)) return false;
    Vec<u32> fs;
    fnsNamed(ref, fs);
    bool r = fs.n >= 2;
    free(fs.p);
    return r;
  }
  // S92 (targetFnTy): the function type of a pointer to function or reference to function target type, NONE otherwise.
  TypeId targetFnTy(TypeId t) const {
    const Type& x = types[t];
    if ((x.kind == TyKind::Ptr || x.kind == TyKind::Ref) && types[x.inner].kind == TyKind::Func) return x.inner;
    return NONE;
  }
  // S92 (ovlSelected): the function of the set `ref` whose type is the target's function type, NONE if none; S93: `*many` if
  // two or more functions (by FunId) are (before, the first was taken, a bug).
  u32 ovlSelected(TypeId target, u32 ref, bool* many = nullptr) {
    TypeId ft = targetFnTy(target);
    Vec<u32> fs;
    fnsNamed(ref, fs);
    u32 r = NONE;
    if (many) *many = false;
    for (u32 i = 0; i < fs.n; i++)
      if (ft != NONE && fnTy(fs[i]) == ft) {
        if (r == NONE) r = fs[i];
        else if (!(funs[fs[i]].fn == funs[r].fn) && many) *many = true;
      }
    free(fs.p);
    return r;
  }
  // S92 (Env.overOver): the overload set resolved for the target type ([over.over]/2, /5).
  bool overOver(TypeId target, bool amp, u32 ref, R& out) {
    bool many;
    u32 fi = ovlSelected(target, ref, &many);
    if (fi == NONE) return err("no function of the overload set has the function type of the target type ([over.over]/2, /5)");
    if (many) return err("more than one function of the overload set has the function type of the target type ([over.over]/2, /5)");
    if (!fnDesignator(fi, out)) return false;
    if (amp) out = addrOfFn(out);
    return true;
  }
  // S92 (ovlSelect): an argument designating an overload set resolved for the parameter type `pt` by an implicit conversion
  // sequence, no deletedness checked; false: no function selected, not viable. Any other argument itself.
  bool ovlSelect(TypeId pt, R r, R& out) {
    out = r;
    if (r.ovlRef == NONE) return true;
    bool many;
    u32 fi = ovlSelected(pt, r.ovlRef, &many);
    if (fi == NONE || many) return false;
    u32 e = mk(TK::FnAddr);
    prog.exprs[e].fn = funs[fi].fn;
    out = R{e, fnTy(fi), true, false, false};
    if (r.ovlAmp) out = addrOfFn(out);
    return true;
  }
  // S92 (Env.resolveOvl): the argument resolved where it is converted.
  bool resolveOvl(TypeId pt, R& r) {
    if (r.ovlRef == NONE) return true;
    return overOver(pt, r.ovlAmp, r.ovlRef, r);
  }
  // S92 (elabFor): an expression in a context whose target type is `target` ([over.over]/1).
  bool exprFor(TypeId target, u32 e, R& out) {
    bool amp;
    u32 ref;
    if (overloadSetOf(e, amp, ref)) return overOver(target, amp, ref, out);
    return expr(e, out);
  }
  // S92 (elabArgR): an argument before overload resolution, an overload set kept as the set.
  bool exprArg(u32 e, R& out) {
    bool amp;
    u32 ref;
    if (!overloadSetOf(e, amp, ref)) return expr(e, out);
    Vec<u32> fs;
    fnsNamed(ref, fs);
    u32 ex = mk(TK::FnAddr);
    prog.exprs[ex].fn = funs[fs[0]].fn;
    out = R{ex, fnTy(fs[0]), true, false, false};
    free(fs.p);
    if (amp) out = addrOfFn(out);
    out.ovlRef = ref;
    out.ovlAmp = amp;
    return true;
  }
  static overload::Conv conv(overload::ConvKind k) {
    overload::Conv c;
    c.kind = k;
    return c;
  }
  // [over.ics.scs]: the standard conversion of `r` to `to`, not a class or a reference.
  bool stdSteps(TypeId to, R r, overload::Scs& s) {
    using overload::ConvKind;
    TypeId src = afterLvalue(r);
    s = overload::Scs();
    s.src = src;
    auto one = [&](overload::Conv c) {
      s.push(overload::Step{c, src, to});
      return true;
    };
    // [conv.prom]: a converted bit-field promotes by /5, or by /6 if that does not apply, never by /2
    auto intPromotes = [&](Basic b, Basic p) {
      if (r.bit != NONE) {
        R pr = bitPromote(rvalue(r));
        if (pr.ty != src) return types.isBasic(pr.ty, p);
        return (b == Basic::Char8 || b == Basic::Char16 || b == Basic::Char32 || b == Basic::WChar) && promote(t, b) == p;
      }
      return promote(t, b) == p;
    };
    if (src == to) return true;
    const Type T = types[to], S = types[src];
    if (types.isBasic(to, Basic::Bool)) {
      // [conv.bool]: from arithmetic, unscoped enumeration, pointer and pointer to member types
      if (S.kind == TyKind::Basic) return S.basic != Basic::NullptrT && isArith(S.basic) && one(conv(ConvKind::Bool));
      if (S.kind == TyKind::Enum) {
        const EnumInfo* i = enumOf(src);
        return i && !i->isScoped && one(conv(ConvKind::Bool));
      }
      if (S.kind == TyKind::Ptr || S.kind == TyKind::MemPtr) {
        overload::Conv c = conv(ConvKind::Bool);
        c.fromPointer = true;
        return one(c);
      }
      return false;
    }
    if (T.kind == TyKind::Basic && S.kind == TyKind::Basic) {
      Basic p = T.basic, b = S.basic;
      if (!isArith(p) || !isArith(b)) return false;
      if (isInteger(b) && intPromotes(b, p)) return one(conv(ConvKind::IntProm));     // [conv.prom]
      if (b == Basic::Float && p == Basic::Double) return one(conv(ConvKind::FpProm));  // [conv.fpprom]
      if (isInteger(p) && isInteger(b)) return one(conv(ConvKind::IntConv));         // [conv.integral]
      if (isFloating(p) && isFloating(b)) return one(conv(ConvKind::FpConv));        // [conv.double]
      return one(conv(ConvKind::FpIntConv));                                          // [conv.fpint]
    }
    if (T.kind == TyKind::Basic && S.kind == TyKind::Enum) {
      const EnumInfo* i = enumOf(src);
      Basic p = T.basic;
      if (!i || i->isScoped || !isArith(p)) return false;  // [conv.integral]/1
      overload::Conv c = conv(ConvKind::IntProm);
      // [conv.prom]/4: to the fixed underlying type, and to its promoted type; /3
      if (i->fixed && p == i->underlying) c.enumProm = overload::EnumProm::ToUnderlying;
      else if (i->fixed && p == promote(t, i->underlying)) c.enumProm = overload::EnumProm::ToPromotedUnderlying;
      else if (i->fixed || p != enumPromoted(*i)) c = conv(isInteger(p) ? ConvKind::IntConv : ConvKind::FpIntConv);
      return one(c);
    }
    if (T.kind == TyKind::Ptr && S.kind == TyKind::Ptr) {
      if (overload::qualConv(types, src, to)) return one(conv(ConvKind::Qual));  // [conv.qual]
      // a pointer conversion keeping the qualification, then a qualification conversion
      auto via = [&](TypeId mid, overload::Conv k) {
        if (!(T.c || !S.c)) return false;
        s.push(overload::Step{k, src, mid});
        if (mid != to) s.push(overload::Step{conv(ConvKind::Qual), mid, to});
        return true;
      };
      overload::Conv k = conv(ConvKind::Ptr);
      if (types.isBasic(T.inner, Basic::Void) && !types.isBasic(S.inner, Basic::Void) &&
          types[S.inner].kind != TyKind::Func) {  // [conv.ptr]/2 (S92: of an object pointer type only)
        k.ptr = overload::PtrConv::ToVoid;
        return via(types.ptr(S.c, T.inner), k);
      }
      if (!baseSteps(S.inner, T.inner)) return false;
      k.ptr = overload::PtrConv::ToBase;  // [conv.ptr]/3
      k.d = types[S.inner].cls;
      k.b = types[T.inner].cls;
      k.view = &selfView;
      return via(types.ptr(S.c, T.inner), k);
    }
    // [conv.ptr]/1, [conv.mem]/1: a null pointer constant
    if (T.kind == TyKind::Ptr) {
      if (!types.isBasic(src, Basic::NullptrT) && !r.zeroLit) return false;
      overload::Conv k = conv(ConvKind::Ptr);
      k.ptr = overload::PtrConv::Null;
      return one(k);
    }
    if (T.kind == TyKind::MemPtr) {
      if (S.kind == TyKind::MemPtr) {
        if (overload::qualConv(types, src, to)) return one(conv(ConvKind::Qual));
        // [conv.mem]/2: to a pointer to member of a complete class derived from the class, of the same
        // type, then a qualification conversion ([conv.qual])
        if (T.cls == S.cls || !classById(T.cls) || !View(*this).derived(T.cls, S.cls)) return false;
        TypeId mid = types.memPtr(T.cls, S.c, S.inner);
        if (!overload::qualConv(types, mid, to)) return false;
        overload::Conv k = conv(ConvKind::MemPtr);
        k.toDerived = true;
        k.d = T.cls;
        k.b = S.cls;
        k.view = &selfView;
        s.push(overload::Step{k, src, mid});
        if (mid != to) s.push(overload::Step{conv(ConvKind::Qual), mid, to});
        return true;
      }
      return (types.isBasic(src, Basic::NullptrT) || r.zeroLit) && one(conv(ConvKind::MemPtr));
    }
    return false;
  }
  // The user-defined conversion sequences a context considers ([over.best.ics.general]/4), the
  // UserConvs of Elab.lean: with `user` those of userByCtor, without it none (noUser, where
  // [over.best.ics.general]/4 or /8 allows no user-defined conversion sequence).

  // [over.best.ics.general]/6, /7: the implicit conversion sequence of `r` to a parameter of type
  // `pt`, not a reference: for a class, the identity from the class, a derived-to-base Conversion
  // from a class derived from it, or one of the user-defined conversions `user` considers, from
  // any other type, another class included ([over.ics.user]; the subset has no conversion
  // functions); otherwise a standard conversion sequence.
  bool icsValueWith(bool user, TypeId pt, R r0, const overload::Binding* ref, bool& viable, overload::Ics& ics) {
    ics = overload::Ics();
    viable = false;
    // S92, [over.over]/1: an argument designating an overload set, resolved for the parameter type
    R r;
    if (!ovlSelect(pt, r0, r)) return true;
    TypeId src = afterLvalue(r);
    if (isClass(pt)) {
      bool derived = src != pt && baseSteps(src, pt);
      if (src != pt && !derived) return user ? userByCtor(types[pt].cls, r, ref, viable, ics) : true;
      viable = true;
      ics.s.src = src;
      if (derived) {
        overload::Conv k = conv(overload::ConvKind::DerivedToBase);
        k.d = types[src].cls;
        k.b = types[pt].cls;
        k.view = &selfView;
        ics.s.push(overload::Step{k, src, pt});
      }
    } else {
      viable = stdSteps(pt, r, ics.s);
    }
    if (ref) {
      ics.s.hasRef = true;
      ics.s.ref = *ref;
    }
    return true;
  }
  // [over.ics.ref]: the implicit conversion sequence of `r` to a parameter of type reference to
  // `c t`, an rvalue reference with `rv` ([dcl.init.ref]/5). Bound directly to a
  // reference-compatible expression: for an lvalue reference an lvalue, or an rvalue for a
  // reference to const; for an rvalue reference an rvalue: a derived-to-base Conversion, the
  // identity, or a qualification conversion (/1). An lvalue reference to non-const binds nothing
  // else (/3), nor does an rvalue reference bind to an expression of a reference-related type
  // ([dcl.init.ref]/5.4.4, /5.4.3); otherwise the sequence converts the expression to the
  // referenced type, for a temporary (/2). A bit-field counts as an lvalue of its type (/4).
  bool icsRefWith(bool user, bool c, TypeId t, R r0, bool rv, bool& viable, overload::Ics& ics) {
    ics = overload::Ics();
    viable = false;
    // S92, [over.over]/1: an argument designating an overload set, resolved for the parameter type
    R r;
    if (!ovlSelect(types.ref(c, t, rv), r0, r)) return true;
    TypeId s = r.ty;
    // S92, [dcl.init.ref]/5.1, /5.3.1: a function lvalue binds an lvalue or rvalue reference to its type directly
    bool fnLvalue = types[s].kind == TyKind::Func && r.lvalue;
    overload::Scs d;
    d.src = s;
    bool direct = true;
    if (overload::qualConv(types, types.ptr(r.c, s), types.ptr(c, t))) {
      if (s != t) d.push(overload::Step{conv(overload::ConvKind::Qual), s, t});
    } else if (isClass(s) && isClass(t) && baseSteps(s, t) && (c || !r.c)) {
      overload::Conv k = conv(overload::ConvKind::DerivedToBase);
      k.d = types[s].cls;
      k.b = types[t].cls;
      k.view = &selfView;
      d.push(overload::Step{k, s, t});
    } else {
      direct = false;
    }
    overload::Binding b{c, t, rv, false, false};
    if (direct) {
      if (!fnLvalue && (rv ? r.lvalue : !r.lvalue && !c)) return true;
      b.toRvalue = !r.lvalue;
      d.hasRef = true;
      d.ref = b;
      ics.s = d;
      viable = true;
      return true;
    }
    if (rv ? refRelated(t, s) : !c) return true;
    b.toRvalue = true;
    return icsValueWith(user, t, r, &b, viable, ics);
  }
  // The implicit conversion sequence of `r` to a parameter of type `pt`, a reference or not.
  bool icsArgWith(bool user, TypeId pt, R r, bool& viable, overload::Ics& ics) {
    const Type P = types[pt];
    if (P.kind == TyKind::Ref) return icsRefWith(user, P.c, P.inner, r, P.bound == 1, viable, ics);
    return icsValueWith(user, pt, r, nullptr, viable, ics);
  }

  // How a class object is being initialized, for the constructors that are candidates; list-
  // initialization direct or copy ([over.match.list]/1). Mirrors InitCtx.
  enum class Ctx { Direct, Copy, Default, ListDirect, ListCopy };

  // The outcome of overload resolution ([over.match.general]/3): no viable function, the best one
  // (by its index `k`), or viable functions none of which is better than all the others.
  struct Choice {
    enum Kind : u8 { None, Best, Ambiguous } kind = None;
    u32 k = 0;
  };
  // Overload resolution among candidates given the implicit conversion sequences of each viable one,
  // `n` of them for each, those of the viable candidate `ks[i]` at `icss[i * n]` ([over.match.viable],
  // [over.match.best.general]/2, /3): the tournament of overload::best, whose result
  // Formal/Overload.lean proves to be the viable function better than every other.
  Choice choose(const Vec<u32>& ks, const Vec<overload::Ics>& icss, u32 n) {
    u32 w = overload::best(ks.n, [&](u32 i, u32 j) { return overload::betterFunction(types, icss.p + i * n, icss.p + j * n, n); });
    if (w != NONE) return Choice{Choice::Best, ks[w]};
    return Choice{ks.n == 0 ? Choice::None : Choice::Ambiguous, 0};
  }

  // Whether the constructor `c` is a candidate for `n` arguments ([over.match.ctor]/1,
  // [over.match.copy]/1, [over.match.list]/1): all of them, but only the non-explicit ones in a
  // copy-initialization; an implicitly deleted one is a candidate ([class.copy.ctor]/10, note);
  // those with `n` parameters only, since the subset's constructors have no default arguments
  // ([over.match.viable]/2). Mirrors ctorCands.
  // The constructors the class inherits are among them ([namespace.udecl]/13), but not, for one argument, one
  // excluded by [over.match.funcs.general]/9 (CtorInfo::exclSingle).
  // S91: a defaulted move constructor defined as deleted is excluded in all contexts ([over.match.funcs.general]/9).
  bool ctorCand(const CtorInfo& c, u32 n, Ctx ctx) const {
    return c.paramsN == n && (ctx != Ctx::Copy || !c.explicit_) && !(n == 1 && c.inh && c.exclSingle) &&
           !(c.move && c.defaulted && c.deleted);
  }

  // [over.match.ctor], [over.match.copy], [over.match.list] (its second phase: the subset has no
  // initializer-list constructors): overload resolution among the constructors of class `ci` for
  // `n` arguments, `ics(pt, i, viable, s)` forming the implicit conversion sequence of argument `i`
  // to a parameter of type `pt` (none: the candidate is not viable, [over.match.viable]/4).
  // Deletedness, access and an explicit constructor chosen in copy-list-initialization do not
  // affect the choice ([over.best.ics.general]/2, note; [over.match.list]/1, note); selectCtor
  // checks them. Mirrors chooseCtor in Elab.lean.
  template <class F>
  bool chooseCtor(const ClassInfo& ci, u32 n, Ctx ctx, F ics, Choice& out) {
    Vec<u32> ks;
    Vec<overload::Ics> all;
    bool good = true;
    for (u32 k = 0; k < ci.cN && good; k++) {
      const CtorInfo c = ctorAt(ci, k);
      if (!ctorCand(c, n, ctx)) continue;
      u32 from = all.n;
      bool viable = true;
      for (u32 i = 0; i < n && good; i++) {
        bool ok = false;
        overload::Ics s;
        good = ics(ctorParam(c, i), i, ok, s);
        viable = viable && ok;
        all.push(s);
      }
      if (good && viable) ks.push(k);
      else all.n = from;
    }
    if (good) {
      // [over.match.best.general]/3 with the tie-breaker between constructors of a class and of its base
      // class, which only inherited constructors carry a class for (chooseCtorOf in Elab.lean)
      Vec<overload::CtorOrigin> org;
      for (u32 i = 0; i < ks.n; i++) {
        const CtorInfo& c = ctorAt(ci, ks[i]);
        overload::CtorOrigin o;
        if (c.inh) {
          o.some = true;
          o.cls = c.origin;
          o.bases = tieBases.p + c.tieFrom;
          o.basesN = c.tieN;
          o.height = c.height;
          o.params = methodParams.p + c.paramsFrom;
          o.paramsN = c.paramsN;
        }
        org.push(o);
      }
      u32 w = overload::best(ks.n, [&](u32 i, u32 j) {
        return overload::betterCtor(types, all.p + i * n, org[i], all.p + j * n, org[j], n);
      });
      out = w != NONE ? Choice{Choice::Best, ks[w]} : Choice{ks.n == 0 ? Choice::None : Choice::Ambiguous, 0};
      free(org.p);
    }
    free(ks.p);
    free(all.p);
    return good;
  }

  // [over.ics.user], [over.match.copy]: the user-defined conversion sequence of `r` to class `x` by
  // a converting constructor, its argument by standard conversions only
  // ([over.best.ics.general]/4), with the second standard conversion sequence the identity, binding
  // `ref` if the parameter is a reference ([over.ics.user]/2); the ambiguous conversion sequence
  // where no viable constructor is best ([over.best.ics.general]/12).
  bool userByCtor(ClassId x, R r, const overload::Binding* ref, bool& viable, overload::Ics& ics) {
    viable = false;
    ics = overload::Ics();
    const ClassInfo* cp = classById(x);
    if (!cp) return true;
    const ClassInfo c = *cp;
    Choice ch;
    if (!chooseCtor(c, 1, Ctx::Copy, [&](TypeId pt, u32, bool& v, overload::Ics& s) { return icsArgWith(false, pt, r, v, s); }, ch))
      return false;
    if (ch.kind == Choice::None) return true;
    viable = true;
    if (ch.kind == Choice::Ambiguous) {
      ics.user = overload::User::Ambiguous;
      return true;
    }
    ics.user = overload::User::Ctor;
    ics.cls = x;
    ics.idx = ch.k;
    ics.s.src = types.classT(x);
    if (ref) {
      ics.s.hasRef = true;
      ics.s.ref = *ref;
    }
    return true;
  }

  bool icsValue(TypeId pt, R r, const overload::Binding* ref, bool& viable, overload::Ics& ics) {
    return icsValueWith(true, pt, r, ref, viable, ics);
  }
  bool icsRef(bool c, TypeId t, R r, bool& viable, overload::Ics& ics, bool rv = false) {
    return icsRefWith(true, c, t, r, rv, viable, ics);
  }
  bool icsArg(TypeId pt, R r, bool& viable, overload::Ics& ics) { return icsArgWith(true, pt, r, viable, ics); }

  // The argument of the constructor selected to copy the glvalue `r` of class X or of a class
  // derived from it: a reference bound directly to it or to its base class subobject
  // ([dcl.init.ref]/5). [I] Another parameter, which only a constructor by a user-defined
  // conversion of the object or one taking a base class by value would have, is not in the
  // reference yet.
  bool copyArg(TypeId pt, R r, u32& out) {
    const Type P = types[pt];
    if (P.kind == TyKind::Ref && r.bit == NONE && (P.c || !r.c) && (r.ty == P.inner || baseSteps(r.ty, P.inner))) {
      if (!asBase(P.inner, r)) return false;
      out = un(TK::Addr, r.e);
      return true;
    }
    return err("a copy by a constructor whose parameter does not bind to the object is not in the reference yet");
  }
  // The initialization of an object of class `cls` from the glvalue or prvalue `r` of class `cls` or
  // of a class derived from it ([dcl.init.general]/16.6): a prvalue of the class initializes the
  // object itself (/16.6.1); otherwise overload resolution among the constructors with `r` as the
  // argument, the explicit ones only in a direct-initialization ([over.match.ctor]/1,
  // /16.6.2.1), and the selected one must be usable ([over.match.general]/4); a trivial copy
  // constructor copies the cells ([class.copy.ctor]/11). A prvalue of a derived class is
  // materialized first ([conv.rval]).
  bool copyFrom(ClassId cls, R r, bool direct, u32& out) {
    const ClassInfo* cp = classById(cls);
    if (!cp) return err("the class is incomplete here");  // [conv.lval]/1
    TypeId xt = types.classT(cls);
    bool prvalue = !r.lvalue && !r.xv;
    if (prvalue && r.ty == xt) {
      out = r.e;
      return true;
    }
    if (prvalue) {
      u32 tmp = tempOf(r.c, r.ty, r.e);
      r.e = tmp;
      r.xv = true;
    }
    const ClassInfo ci = *cp;
    Choice ch;
    if (!chooseCtor(ci, 1, direct ? Ctx::Direct : Ctx::Copy, [&](TypeId pt, u32, bool& v, overload::Ics& s) { return icsArg(pt, r, v, s); }, ch))
      return false;
    if (ch.kind == Choice::None) return err("no constructor of the class can copy this object");
    if (ch.kind == Choice::Ambiguous) return err("the choice of constructor is ambiguous");  // [over.match.best.general]/3
    const CtorInfo c = ctorAt(ci, ch.k);
    if (c.deleted) return err(withReason("the selected constructor is deleted", c.delHas, c.delFrom, c.delN));  // [dcl.fct.def.delete]/2
    if (!ctorAccessOk(ci, c)) return err(ctorAccessMessage(c));
    if (c.paramsN != 1) return err("internal: a copy by a constructor");
    if (c.inh) {
      u32 a;
      return copyArg(ctorParam(c, 0), r, a) && inheritExpr(ci, c, &a, 1, Seq::Unset, out);
    }
    if (c.inlined) {
      if (!asBase(xt, r)) return false;
      out = typed(un(TK::Load, r.e), xt);
      return true;
    }
    u32 a;
    if (!copyArg(ctorParam(c, 0), r, a)) return false;
    out = ctorCall(cls, c.fn, &a, 1);
    return true;
  }
  // S91: the constructor overload resolution selects to initialize an object of class `ci` from the glvalue `r` of the
  // class, in a direct-initialization, as copyFrom selects it, if one is best (`found`; selectedCtor in Elab.lean): for
  // [class.copy.ctor]/10's and /12's "the constructor selected to copy/move" a subobject. False to pass on an error.
  bool selectedCtor(const ClassInfo& ci, R r, bool& found, CtorInfo& out) {
    Choice ch;
    if (!chooseCtor(ci, 1, Ctx::Direct, [&](TypeId pt, u32, bool& v, overload::Ics& s) { return icsArg(pt, r, v, s); }, ch))
      return false;
    found = ch.kind == Choice::Best;
    if (found) out = ctorAt(ci, ch.k);
    return true;
  }
  // The initialization of an object of class `ci` by the inherited constructor `c` with the arguments `vs`
  // (TK::Inherit), by its plan, which says why it is ill-formed if it is. Mirrors inheritExpr.
  bool inheritExpr(const ClassInfo& ci, const CtorInfo& c, const u32* vs, u32 n, Seq o, u32& out) {
    if (!c.planOk) return err(msgData.p + c.msgFrom);
    u32 e = mk(TK::Inherit);
    u32 from = prog.args.n;
    for (u32 i = 0; i < n; i++) prog.args.push(vs[i]);
    TExpr& x = prog.exprs[e];
    x.cls = ci.id;
    x.fn = c.fn;
    x.argsFrom = from;
    x.argsN = n;
    x.seq = o;
    x.flag = c.omits;
    x.value = (u64(c.fullFrom) << 32) | c.fullN;
    x.value2 = (u64(c.subFrom) << 32) | c.subN;
    out = e;
    return true;
  }
  // The Inherit `e` with its lists without their last step, at the object's own path, that records its
  // construction complete (dropConstructed in Elab.lean).
  u32 dropConstructed(u32 e) {
    TExpr x = prog.exprs[e];
    auto drop = [&](u64 list) {
      u32 from = prog.inits.n;
      for (u32 i = 0; i < u32(list); i++) {
        TInit in = prog.inits[u32(list >> 32) + i];
        const TExpr& y = prog.exprs[in.e];
        if (in.pathN == 0 && y.kind == TK::SetState && static_cast<CState>(y.op) == CState::Constructed && y.argsN == 1 &&
            prog.args[y.argsFrom] == 0)
          continue;
        prog.inits.push(in);
      }
      return (u64(from) << 32) | (prog.inits.n - from);
    };
    x.value = drop(x.value);
    x.value2 = drop(x.value2);
    u32 r = mk(TK::Inherit);
    prog.exprs[r] = x;
    return r;
  }
  u32 ctorCall(ClassId cls, lookup::FunId fn, const u32* args, u32 n) {
    u32 e = mk(TK::Ctor);
    prog.exprs[e].cls = cls;
    prog.exprs[e].fn = fn;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = n;
    for (u32 i = 0; i < n; i++) prog.args.push(args[i]);
    return e;
  }

  // [expr.dynamic.cast]/9: the base class subobjects of a polymorphic class, each once, with its class,
  // its canonical path in a most derived object (through the index of a virtual base class after the
  // members) and whether it is a public base class subobject, by the path that gives most access
  // ([class.paths]/1, AccessView::subAccess; MODEL.md 14 [I]): Program.dynClasses, recorded at the
  // class's closing brace, where the view of its bases is the log's.
  // [class.virtual]/2: the table of final overriders of a polymorphic class (Program.vtables, Env.vtables), pushed at its
  // closing brace beside dynTable (S56; before, in finish), so the constant mode's snapshot has the tables of the classes
  // complete at the point: for each virtual function of each base class subobject, its final overrider, how far up the
  // final overrider's object is from the object of the virtual function's class, and, for a covariant return type, the
  // conversion of its result ([class.virtual]/9, [expr.call]/5).
  void vtableOf(const ClassInfo& ci) {
    if (ci.vN == 0) return;
    VTable vt{ci.id, prog.overriders.n, ci.vN};
    for (u32 k = 0; k < ci.vN; k++) {
      const Virtual& v = virtuals[ci.vFrom + k];
      FinalOverrider o{v.fn, v.over};
      for (u32 j = 0; j < v.sub.n && j < 16; j++) o.sub[j] = v.sub.k[j];
      o.subN = v.sub.n;
      for (u32 j = 0; j < v.thisP.n && j < 16; j++) o.thisP[j] = v.thisP.k[j];
      o.thisN = v.thisP.n;
      o.pure = v.overPure;
      o.ret = v.retCls;
      for (u32 j = 0; j < v.retPath.n && j < 16; j++) o.retPath[j] = v.retPath.k[j];
      o.retN = v.retPath.n;
      prog.overriders.push(o);
    }
    prog.vtables.push(vt);
  }
  void dynTable(const ClassInfo& ci) {
    if (ci.vN == 0) return;
    View view(*this);
    dyncast::DynClass dc;
    dc.cls = ci.id;
    dc.from = prog.dynSubs.n;
    Vec<ClassId> cl;
    view.closure(ci.id, cl);
    for (u32 j = 1; j < cl.n; j++) {
      Vec<BasePath> ps;
      view.allPaths(ci.id, cl[j], ps);
      Vec<Sub> seen;
      for (u32 q = 0; q < ps.n; q++) {
        Sub sb = view.subOf(ci.id, ps[q]);
        bool dup = false;
        for (u32 t = 0; t < seen.n; t++) dup |= seen[t] == sb;
        if (dup) continue;
        seen.push(sb);
        dyncast::DynSub e;
        e.sub = sb;
        e.cls = cl[j];
        e.pub = view.subAccess(ci.id, sb) == (int)Access::Public;
        if (sb.virt.v != NONE) e.path[e.pathN++] = vbaseIndex(ci, sb.virt);
        for (u32 t = 0; t < sb.path.n && e.pathN < kMaxPath; t++) e.path[e.pathN++] = sb.path.k[t];
        prog.dynSubs.push(e);
      }
      free(ps.p);
      free(seen.p);
    }
    free(cl.p);
    dc.n = prog.dynSubs.n - dc.from;
    prog.dynClasses.push(dc);
  }
  // [except.handle]/3: a class thrown, as an object or through a pointer, with its unambiguous public base
  // classes: of each a single subobject ([class.member.lookup]/10), public by the path that gives most
  // access ([class.paths]/1, AccessView::subAccess), with a path of base-specifiers to it, the first
  // (Program.excClasses, built in finish in Elab.lean; here at the throw-expression, the class complete).
  void excTable(ClassId d) {
    for (u32 i = 0; i < prog.excClasses.n; i++)
      if (prog.excClasses[i].cls == d) return;
    View view(*this);
    except::ExcClass ec;
    ec.cls = d;
    ec.from = prog.excBases.n;
    Vec<ClassId> cl;
    view.closure(d, cl);
    for (u32 j = 1; j < cl.n; j++) {
      BasePath first;
      if (view.subs(d, cl[j], &first) != 1) continue;
      Sub sb = view.subOf(d, first);
      if (view.subAccess(d, sb) != (int)Access::Public) continue;
      except::ExcBase b;
      b.cls = cl[j];
      for (u32 t = 0; t < first.n && b.pathN < kMaxPath; t++) b.path[b.pathN++] = first.k[t];
      prog.excBases.push(b);
    }
    free(cl.p);
    ec.n = prog.excBases.n - ec.from;
    prog.excClasses.push(ec);
  }
  // Whether class `id` is polymorphic ([class.virtual]/1), which its table of final overriders says
  // (Env.polymorphic).
  bool polymorphic(ClassId id) const {
    const ClassInfo* ci = classById(id);
    return ci && ci->vN > 0;
  }
  // dynamic_cast<T>(v) for a pointer type T ([expr.dynamic.cast]; dynCast in Elab.lean): T is a pointer
  // to a complete class type or to cv void (/1); v, converted to a prvalue ([basic.lval]/6), a pointer
  // to a complete class type (/2); the cast does not cast away constness (/1). To the same class (/3)
  // or to a base class (/4), the implicit conversion; otherwise the operand's class is polymorphic (/5)
  // and the run-time check is the machine's (TK::DynCast, /6 to /10).
  bool dynCast(TypeId to, R r, R& out) {
    static const char* const badT =
        "the type of a dynamic_cast is not a pointer or reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)";
    static const char* const badV =
        "the operand of a dynamic_cast to a pointer type is not a prvalue of a pointer to a complete class type ([expr.dynamic.cast]/2)";
    static const char* const notPoly =
        "the operand of a dynamic_cast is not a pointer to a polymorphic class ([expr.dynamic.cast]/5)";
    R pr = rvalue(r);
    if (!isPtr(to)) return err(badT);
    TypeId tt = types[to].inner;
    bool toVoid = types.isBasic(tt, Basic::Void);
    if (!toVoid && !(isClass(tt) && complete(tt))) return err(badT);
    if (!isPtr(pr.ty)) return err(badV);
    TypeId ft = types[pr.ty].inner;
    if (!isClass(ft) || !complete(ft)) return err(badV);
    if (types[pr.ty].c && !types[to].c) return err("a dynamic_cast cannot cast away constness ([expr.dynamic.cast]/1)");
    ClassId d = types[ft].cls;
    if (!toVoid) {
      // /3, /4: the implicit conversion of `B* bp = dp;`
      if (types[tt].cls == d || baseSteps(ft, tt)) {
        // S75: on the operand the machine checks (TK::DynCheck: [expr.dynamic.cast]/7, [basic.life]/7)
        R chk = pr;
        chk.e = un(TK::DynCheck, pr.e);
        prog.exprs[chk.e].cls = d;
        u32 e;
        if (!convertStd(to, chk, e)) return false;
        out = R{e, to, false, false, false};
        return true;
      }
    }
    if (!polymorphic(d)) return err(notPoly);
    u32 e = un(TK::DynCast, pr.e);
    prog.exprs[e].cls = d;
    if (!toVoid) prog.exprs[e].vcls = types[tt].cls;
    out = R{e, to, false, false, false};
    return true;
  }
  // `T()` for the type `ty` ([expr.type.conv]/2; EKind::ValueInit; also the `std::bad_cast()` of a
  // failed dynamic_cast to a reference type, finish).
  bool valueInitOf(TypeId ty, R& out) {
    // [expr.type.conv]/2: T() value-initializes; [dcl.init.general]/8: zero-initialization,
    // then the default constructor, which must not be deleted
    if (!checkTy(ty) || !prvalueOk(ty)) return false;   // [basic.lval]/9
    if (!complete(ty)) return err("the type is incomplete");
    if (defaultDeleted(ty)) return errDefault("the default constructor of the class is deleted", ty);
    if (types.isBasic(ty, Basic::Void)) return err("void() is not in the reference yet");
    if (isClass(ty)) {
      const ClassInfo c = *clsOf(ty);
      // [dcl.init.general]/9: with a user-provided default constructor, default-initialization
      if (c.userDefault) {
        u32 k, ve;
        if (!defaultCtor(c, k)) return false;
        if (ctorAt(c, k).inh) {
          if (!inheritExpr(c, ctorAt(c, k), nullptr, 0, Seq::Unset, ve)) return false;
        } else {
          ve = ctorCall(c.id, ctorAt(c, k).fn, nullptr, 0);
        }
        out = R{ve, ty, false, false, false};
        return true;
      }
      // otherwise zero-initialization, then default-initialization; S81: the zero-initialization of the object as a whole
      // first in the list (zeroInitMarked in Machine.lean), which zeroes its padding bits ([dcl.init.general]/5), as distinct
      // from the machine's zero-initialization before an aggregate initialization, which [dcl.init.aggr] does not perform
      Vec<TInit> v;
      u32 z = mk(TK::Zero);
      prog.exprs[z].value = ty;
      v.push(at(Path(), z));
      bool good = dmiInits(ty, Path(), v);
      // S83: marked so (markZero, TK::Padding)
      if (good) markZero(v, 0, Path(), ty);
      if (good) out = R{build(ty, v.p, v.n), ty, false, false, false};
      free(v.p);
      return good;
    }
    out = R{zeroValue(ty), ty, false, false, false};
    return true;
  }
  // The throw-expression `throw v` for the operand `r` ([expr.throw]/2, [except.throw]/3, /5): the
  // exception object's type and its copy-initialization from the operand (EKind::Throw; also the
  // `throw std::bad_cast()` of a failed dynamic_cast to a reference type, finish).
  bool throwOf(R r, R& out) {
    // [expr.throw]/2: the array-to-pointer conversion of the operand (the subset has no
    // function-to-pointer conversion); the type of the exception object, without top-level
    // cv-qualifiers
    if (types[r.ty].kind == TyKind::Array || types[r.ty].kind == TyKind::Func) r = rvalue(r);   // S92: and function-to-pointer
    TypeId ety = r.ty;
    if (types[ety].kind == TyKind::Func) return err("a throw-expression whose operand is a function is not in the reference yet");
    // [except.throw]/3
    if (!complete(ety)) return err("the exception object would have an incomplete type ([except.throw]/3)");
    if (isAbstract(ety)) return err("the exception object would have an abstract class type ([except.throw]/3)");
    if (types[ety].kind == TyKind::Ptr && !types.isBasic(types[ety].inner, Basic::Void) && types[types[ety].inner].kind != TyKind::Func &&
        !complete(types[ety].inner))
      return err("the exception object would be a pointer to an incomplete type ([except.throw]/3)");
    // [except.throw]/5: copy-initialization of the exception object's class from an lvalue of the
    // class, const, in a context unrelated to it is well-formed; and its destructor is potentially
    // invoked, [I] in the context of the throw-expression ([class.dtor]/14), where it is neither
    // deleted nor inaccessible
    if (isClass(ety)) {
      Vec<ClassId> savedAccess = access;
      access = Vec<ClassId>{};
      ClassId sb = subBase, sd = subDerived;
      subBase = subDerived = ClassId{};
      Diag savedDiag = diag;
      u32 unused;
      bool copies = copyFrom(types[ety].cls, R{mk(TK::Caught), ety, true, true, false}, false, unused);
      bool notYet = !copies && isNotYet(diag.msg);
      if (!notYet) diag = savedDiag;
      free(access.p);
      access = savedAccess;
      subBase = sb;
      subDerived = sd;
      if (notYet) return false;
      if (!copies) return err("the exception object's class cannot be copy-initialized from an lvalue of its type, const ([except.throw]/5)");
      savedDiag = diag;
      if (!dtorCheck(ety)) {
        diag = savedDiag;
        return err("the destructor of the exception object's class is deleted or not accessible here ([except.throw]/5)");
      }
    }
    // [except.handle]/3: the table of the class thrown, as an object or through a pointer
    if (isClass(ety)) excTable(types[ety].cls);
    else if (types[ety].kind == TyKind::Ptr && isClass(types[ety].inner)) excTable(types[types[ety].inner].cls);
    // /2: the exception object is copy-initialized from the operand
    u32 init;
    if (!convertTo(ety, r, init)) return false;
    // [class.temporary]/6: a temporary a reference member of the exception object binds persists for the exception
    // object's lifetime, which ends at its last point of potential destruction ([except.throw]/4): the exception
    // object owns it (S45, ownedExtends; before, a stop; Clang and GCC destroy it before the handler, catalogue
    // exception-object-reference-member-temporary)
    init = ownedExtends(ety, init);
    u32 e = un(TK::ThrowE, init);
    prog.exprs[e].value = ety;
    out = R{e, types.basic(Basic::Void), false, false, false};
    return true;
  }
  // dynamic_cast<T>(v) for an lvalue reference type T ([expr.dynamic.cast]; dynCastRef in Elab.lean): T is a
  // reference to a complete class type (/1); v an lvalue of a complete class type (/2); the cast does not
  // cast away constness (/1). To the same class (/3) or to a base class (/4), the implicit conversion of
  // the reference binding `B& b = d;`; otherwise the operand's class is polymorphic (/5) and the run-time
  // check is the machine's on the operand's address (TK::DynCastRef), an lvalue of the target class.
  bool dynCastRef(TypeId to, R r, R& out) {
    static const char* const badT =
        "the type of a dynamic_cast is not a pointer or reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)";
    // S90: for an rvalue reference `v` a glvalue, the result an xvalue (/2)
    bool rv = types.isRvalueRef(to);
    const char* const badV = rv ?
        "the operand of a dynamic_cast to an rvalue reference type is not a glvalue of a complete class type ([expr.dynamic.cast]/2)" :
        "the operand of a dynamic_cast to an lvalue reference type is not an lvalue of a complete class type ([expr.dynamic.cast]/2)";
    TypeId tt = types[to].inner;
    bool tc = types[to].c;
    if (!isClass(tt) || !complete(tt)) return err(badT);
    // [basic.lval]/7: a prvalue operand is materialized, an xvalue (S90: a glvalue for an rvalue reference), its destructor
    // potentially invoked ([class.temporary]/1)
    if (rv && isClass(r.ty) && !r.lvalue && !r.xv && complete(r.ty)) {
      if (!dtorCheck(r.ty)) return false;
      r.e = tempOf(r.c, r.ty, r.e);
      r.xv = true;
    }
    if (!isClass(r.ty) || (rv ? !r.lvalue && !r.xv : !r.lvalue || r.xv) || !complete(r.ty)) return err(badV);
    if (r.c && !tc) return err("a dynamic_cast cannot cast away constness ([expr.dynamic.cast]/1)");
    ClassId d = types[r.ty].cls;
    // /3, /4: the implicit conversion of `B& b = d;`
    if (types[tt].cls == d || baseSteps(r.ty, tt)) {
      // S75: on the operand the machine checks (TK::DynCheck on its address: [expr.dynamic.cast]/7, [basic.life]/8)
      R chk = r;
      u32 dc = un(TK::DynCheck, un(TK::Addr, r.e));
      prog.exprs[dc].cls = d;
      prog.exprs[dc].flag = true;
      chk.e = un(TK::RefGlv, dc);
      // the operand converted as an lvalue by the lvalue reference binding
      chk.lvalue = true;
      chk.xv = false;
      u32 p, temp;
      if (!bindRef(types.ref(tc, tt), chk, RefUse::Argument, p, temp, true)) return false;
      // the operand's glvalue converted (its bases), not `*&` of it ([class.temporary]/6, extendRoots)
      out = R{prog.exprs[p].kind == TK::Addr ? prog.exprs[p].a : un(TK::RefGlv, p), tt, !rv, tc, false, rv};
      return true;
    }
    if (!polymorphic(d)) return err("the operand of a dynamic_cast is not a glvalue of a polymorphic class type ([expr.dynamic.cast]/5)");
    u32 e = un(TK::DynCastRef, un(TK::Addr, r.e));
    prog.exprs[e].cls = d;
    prog.exprs[e].vcls = types[tt].cls;
    out = R{un(TK::RefGlv, e), tt, !rv, tc, false, rv};
    return true;
  }
  // Standard conversion of an expression to a type, as in copy-initialization
  // ([dcl.init.general]/15, [conv]); for a class only the copy of an object of the class.
  bool convertStd(TypeId to, R r, u32& out) {
    // S92, [over.over]/1: an argument designating an overload set, resolved for the target type
    if (!resolveOvl(to, r)) return false;
    R p = rvalue(r);
    // [dcl.init.general]/15: std::nullptr_t becomes bool only in a direct-initialization
    if (types.isBasic(to, Basic::Bool) && types.isBasic(p.ty, Basic::NullptrT))
      return err("std::nullptr_t converts to bool only in a direct-initialization");
    if (types.isBasic(to, Basic::Bool)) return toBool(r, out);
    if (types[to].kind == TyKind::Basic && types[p.ty].kind == TyKind::Basic) {
      Basic tb = basicOf(to), fb = basicOf(p.ty);
      // [conv.integral], [conv.fpprom], [conv.double], [conv.fpint]
      if (isArith(tb) && isArith(fb)) { out = toArith(tb, fb, p.e); return true; }
      if (tb == Basic::NullptrT && fb == Basic::NullptrT) { out = p.e; return true; }
      return err("cannot convert between these types");
    }
    if (isPtr(to) && isPtr(p.ty)) {
      if (ptrCompatible(to, p.ty)) { out = p.e; return true; }
      // [conv.ptr]/3: to a pointer to an accessible base class, with the qualification ([conv.qual])
      if (ptrBaseSteps(p.ty, to)) {
        if (!types[to].c && types[p.ty].c) return err("cannot convert between these pointer types");
        BasePath n;
        if (!basePath(types[types[p.ty].inner].cls, types[types[to].inner].cls, n)) return false;
        if (!baseOk(types[types[to].inner].cls, types[types[p.ty].inner].cls)) return err("the base class is inaccessible here");
        out = upcast(p.ty, n, p.e);
        return true;
      }
      return err("cannot convert between these pointer types");
    }
    if (isPtr(to) && types.isBasic(p.ty, Basic::NullptrT)) { out = mk(TK::NullPtr); return true; }  // [conv.ptr]/1
    // [conv.qual] for a pointer to member; [conv.mem]/1: a null pointer constant
    if (types[to].kind == TyKind::MemPtr) {
      const Type& a = types[to];
      const Type& b = types[p.ty];
      if (b.kind == TyKind::MemPtr && a.cls == b.cls && a.inner == b.inner && (a.c || !b.c)) { out = p.e; return true; }
      // [conv.mem]/2: to a pointer to member of a class derived from the class, then [conv.qual]
      if (b.kind == TyKind::MemPtr && a.cls != b.cls && View(*this).derived(a.cls, b.cls) && a.inner == b.inner && (a.c || !b.c))
        return memPtrToDerived(a.cls, b.cls, p.e, false, out);
      if (types.isBasic(p.ty, Basic::NullptrT) || (b.kind == TyKind::Basic && r.zeroLit)) { out = memNull(); return true; }
      return err("cannot convert to this pointer to member type");
    }
    if (isPtr(to) && types[p.ty].kind == TyKind::Basic) {
      if (r.zeroLit) { out = mk(TK::NullPtr); return true; }  // [conv.ptr]/1
      return err("cannot convert an integer to a pointer");
    }
    if (isClass(to) && isClass(p.ty)) {
      // copy-initialization from an object of the same class or of a derived class: the constructors,
      // with the object as the argument ([dcl.init.general]/16.6.2.1, [over.match.ctor])
      if (to == p.ty || baseSteps(p.ty, to)) return copyFrom(types[to].cls, r, false, out);
      return err("cannot convert between different classes");
    }
    if (types[to].kind == TyKind::Enum && types[p.ty].kind == TyKind::Enum) {
      if (to == p.ty) { out = p.e; return true; }
      return err("cannot convert between different enumeration types");
    }
    // [conv.integral]/1: only an unscoped enumeration converts to an integer type
    if (types[to].kind == TyKind::Basic && types[p.ty].kind == TyKind::Enum) {
      u32 e;
      Basic u;
      if (!intValue(p, false, e, u)) return err("a scoped enumeration does not convert implicitly");
      if (!isArith(basicOf(to))) return err("cannot convert an enumeration to this type");
      out = toArith(basicOf(to), u, e);
      return true;
    }
    return err("cannot convert between these types");
  }

  // The constructor of class `ci` that overload resolution selects (chooseCtor), which must be
  // usable ([over.match.general]/4), and its arguments, converted by `conv(pt, i, v)`. Without a
  // viable constructor, the conversion of the arguments of the only candidate says why it is not
  // viable. Mirrors selectCtor in Elab.lean.
  template <class I, class F>
  bool selectCtor(const ClassInfo& ci, u32 n, Ctx ctx, I ics, F conv, u32& chosen, Vec<u32>& vs) {
    Choice ch;
    if (!chooseCtor(ci, n, ctx, ics, ch)) return false;
    if (ch.kind == Choice::Ambiguous) return err("the choice of constructor is ambiguous");  // [over.match.best.general]/3
    if (ch.kind == Choice::None) {
      // S91: a move constructor that is not user-provided does not count (selectCtor in Elab.lean)
      u32 only = NONE, count = 0;
      for (u32 k = 0; k < ci.cN; k++)
        if (ctorCand(ctorAt(ci, k), n, ctx) && !(ctorAt(ci, k).move && ctorAt(ci, k).defaulted)) {
          only = k;
          count++;
        }
      if (count == 1) {
        const CtorInfo c = ctorAt(ci, only);
        for (u32 i = 0; i < n; i++) {
          u32 v;
          if (!conv(ctorParam(c, i), i, v)) return false;
        }
      }
      return err("no constructor of the class can be called with these arguments");
    }
    chosen = ch.k;
    const CtorInfo c = ctorAt(ci, chosen);
    for (u32 i = 0; i < n; i++) {
      u32 v;
      if (!conv(ctorParam(c, i), i, v)) return false;
      vs.push(v);
    }
    if (c.deleted) return err(withReason("the selected constructor is deleted", c.delHas, c.delFrom, c.delN));  // [dcl.fct.def.delete]/2
    if (!ctorAccessOk(ci, c)) return err(ctorAccessMessage(c));  // [class.access.base]/5
    if (ctx == Ctx::ListCopy && c.explicit_) return err("copy-list-initialization selects an explicit constructor");  // [over.match.list]/1
    return true;
  }

  // The initializations of the object of class `ci` at `path` by its constructor `k` with the
  // arguments `vs`, the initializer-clauses of a braced-init-list if `braced`: those are
  // evaluated in the order written ([dcl.init.list]/4); the others are the arguments of a call,
  // whose order the draft leaves open ([expr.call]/8, [intro.execution]/14).
  bool ctorInits(const ClassInfo& ci, u32 k, const Vec<u32>& vs, const Path& path, Vec<TInit>& out,
                 bool braced = false) {
    const CtorInfo& c = ctorAt(ci, k);
    if (c.inh) {
      u32 e;
      if (!inheritExpr(ci, c, vs.p, vs.n, braced ? Seq::Written : Seq::Unset, e)) return false;
      out.push(at(path, e));
      return true;
    }
    if (!c.inlined) {
      u32 e = ctorCall(ci.id, c.fn, vs.p, vs.n);
      if (braced) prog.exprs[e].seq = Seq::Written;
      out.push(at(path, e));
      return true;
    }
    if (vs.n == 0) return members(ci, path, out);
    out.push(at(path, typed(un(TK::Load, un(TK::RefGlv, vs[0])), types.classT(ci.id))));
    return true;
  }
  // A prvalue from initializations of a whole object.
  bool whole(const Vec<TInit>& inits, u32& out) {
    if (inits.n != 1 || inits[0].pathN != 0) return err("internal: a constructor");
    out = inits[0].e;
    return true;
  }

  // [class.temporary]/6 for an object whose initialization `v` is part of an expression, a by-value parameter
  // ([expr.call]/7) or the exception object ([except.throw]/3) (ownedExtends in Elab.lean, S45; before, both stopped):
  // the temporaries its reference members, and those of its subobjects, bind, recursively, replaced by Extend nodes
  // with automatic storage duration, a const object marked in the tree (a ConstObj around its Extend,
  // extendsInTree), as the reference does; the machine gives them to the parameter or exception object whose
  // initialization creates them. Their IDs come from the counter here (the reference numbers them at the end of
  // translation, numberExtends, since its analysis of an expression returns no Env); distinct either way.
  u32 ownedExtends(TypeId ty, u32 v) {
    u32 o = v;
    Vec<ExtTemp> ts;
    bool saved = extendsInTree;
    extendsInTree = true;
    extendObject(ty, v, false, true, o, ts);
    extendsInTree = saved;
    free(ts.p);
    return o;
  }
  // The initialization `v` of a parameter of type `pt` ([expr.call]/7; Env.paramValue in Elab.lean), with the
  // temporaries its reference members bind owned by the parameter (ownedExtends; S45, before a stop): by
  // [class.temporary]/6 they persist for its lifetime, which the policy decides after semantic analysis (paramAtEnd).
  bool paramValue(TypeId pt, u32& v) {
    v = ownedExtends(pt, v);
    return true;
  }
  // The argument `r` for a parameter of type `pt`, by standard conversions only.
  bool argStd(TypeId pt, R r, u32& out) {
    u32 unused;
    if (types[pt].kind == TyKind::Ref) return bindRef(pt, r, RefUse::Argument, out, unused, true);
    // S72: the parameter is an object of the type initialized by the argument ([expr.call]/7, [basic.indet]/2)
    if (!convertStd(pt, r, out)) return false;
    out = carryIf(pt, out);
    return paramValue(pt, out);
  }

  // Implicit conversion of an expression to a type, as in copy-initialization
  // ([dcl.init.general]/16, [conv]): for a class from another type, by a converting
  // constructor ([dcl.init.general]/16.6.3, [over.match.copy]), whose argument converts by
  // standard conversions only ([over.best.ics.general]/4). S72: unless `carried` is false (a cast), a value of an unsigned
  // ordinary character type converted to that type carries an indeterminate or erroneous value ([basic.indet]/2, carry).
  bool convertTo(TypeId to, R r, u32& out, bool carried = true) {
    TypeId src = rvalue(r).ty;
    if (!isClass(to)) {
      if (!convertStd(to, r, out)) return false;
      if (carried) out = carryIf(to, out);
      return true;
    }
    if (isClass(src) && (src == to || baseSteps(src, to))) return convertStd(to, r, out);
    const ClassInfo* ci = clsOf(to);
    if (!ci) return err("the class is incomplete here");
    const ClassInfo c = *ci;
    // [basic.lval]/9: the converting constructor's result is a prvalue of the class
    if (!prvalueOk(to)) return false;
    u32 k;
    Vec<u32> vs;
    Vec<TInit> inits;
    bool good = selectCtor(
                    c, 1, Ctx::Copy, [&](TypeId pt, u32, bool& v, overload::Ics& s) { return icsArgWith(false, pt, r, v, s); },
                    [&](TypeId pt, u32, u32& v) { return argStd(pt, r, v); }, k, vs) &&
                ctorInits(c, k, vs, Path(), inits) && whole(inits, out);
    free(vs.p);
    free(inits.p);
    return good;
  }

  // The argument `r` for a parameter of type `pt` ([expr.call]/7, [dcl.init.general]/15).
  bool argConv(TypeId pt, R r, u32& out) {
    u32 unused;
    if (types[pt].kind == TyKind::Ref) return bindRef(pt, r, RefUse::Argument, out, unused);
    return convertTo(pt, r, out) && paramValue(pt, out);
  }

  // Direct-initialization from one expression ([dcl.init.general]/16): for a class, the
  // constructors, explicit ones included ([over.match.ctor]/1).
  bool convertDirect(TypeId to, R r, u32& out, bool carried = true) {
    TypeId s = rvalue(r).ty;
    if (types.isBasic(to, Basic::Bool) && types.isBasic(s, Basic::NullptrT)) return toBool(r, out);
    if (!isClass(to)) return convertTo(to, r, out, carried);
    // from the class or a class derived from it, the constructors with the object as the argument
    // (/16.6.2.1); from another type too, the explicit ones included
    if (s == to || baseSteps(s, to)) return copyFrom(types[to].cls, r, true, out);
    const ClassInfo* ci = clsOf(to);
    if (!ci) return err("the class is incomplete here");
    const ClassInfo c = *ci;
    u32 k;
    Vec<u32> vs;
    Vec<TInit> inits;
    bool good = selectCtor(
                    c, 1, Ctx::Direct, [&](TypeId pt, u32, bool& v, overload::Ics& x) { return icsArg(pt, r, v, x); },
                    [&](TypeId pt, u32, u32& v) { return argConv(pt, r, v); }, k, vs) &&
                ctorInits(c, k, vs, Path(), inits) && whole(inits, out);
    free(vs.p);
    free(inits.p);
    return good;
  }
  // Whether an object of the type can be created by an assignment to a union member
  // ([class.union.general]/5): not of class or array type, of a class type with a trivial default
  // constructor that is not deleted, or an array of such (Env.unionCreatable in Elab.lean).
  bool unionCreatable(TypeId ty) const {
    while (isArray(ty)) ty = types[ty].inner;
    if (!isClass(ty)) return true;
    const ClassInfo* c = clsOf(ty);
    return c && c->trivialDefault;
  }
  // [class.union.general]/5: the union members S(E) contains for the lvalue `e`, as distances
  // from the end of the path of the object it designates (unionChain in Elab.lean).
  void unionChain(u32 e, u32 d, Vec<u32>& out, u32 fuel = 1000) const {
    if (fuel == 0) return;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Member) {
      const ClassInfo* ci = classById(x.cls);
      if (ci && ci->isUnion && x.value2 < ci->n && unionCreatable(mem(*ci, static_cast<u32>(x.value2)).ty)) out.push(d);
      unionChain(x.a, d + 1, out, fuel - 1);
    } else if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay) {
      unionChain(prog.exprs[prog.exprs[x.a].a].a, d + 1, out, fuel - 1);
    }
  }
  // The left operand of a built-in or trivial assignment, with the union members it may create.
  u32 activateL(u32 e) {
    Vec<u32> ds;
    unionChain(e, 0, ds);
    if (ds.n == 0) {
      free(ds.p);
      return e;
    }
    u32 r = un(TK::Activate, e);
    prog.exprs[r].argsFrom = prog.args.n;
    prog.exprs[r].argsN = ds.n;
    for (u32 i = 0; i < ds.n; i++) prog.args.push(ds[i]);
    free(ds.p);
    return r;
  }
  // [over.match.funcs.general]/4, /5: the implicit conversion sequence of the implied object
  // argument `obj`, of class `x` or of a class derived from it, to the implicit object parameter of
  // a non-static member function of class `x` with the cv-qualifier-seq `c` and the ref-qualifier
  // `rq` (-1 for none, 0 for `&`, 1 for `&&`): a reference to `c X`, an lvalue reference unless
  // `rq` is `&&`. Only a standard conversion sequence binds it ([over.best.ics.general]/9): the
  // identity or a derived-to-base Conversion ([over.ics.ref]/1), which needs at least the object's
  // qualification. Without a ref-qualifier an rvalue binds even to a reference to non-const (/5);
  // with `&` only as [dcl.init.ref]/5 allows, and with `&&` only an rvalue. False if there is none.
  bool icsObject(ClassId x, bool c, int rq, const R& obj, overload::Ics& ics) {
    if (!isClass(obj.ty)) return false;
    ClassId d = types[obj.ty].cls;
    TypeId xt = types.classT(x);
    ics = overload::Ics();
    ics.s.src = obj.ty;
    if (d != x) {
      // [dcl.init.ref]/4, [conv.ptr]/3: a derived-to-base Conversion of an object of a complete class
      if (!classById(d) || !View(*this).derived(d, x)) return false;
      overload::Conv k = conv(overload::ConvKind::DerivedToBase);
      k.d = d;
      k.b = x;
      k.view = &selfView;
      ics.s.push(overload::Step{k, obj.ty, xt});
    }
    bool rv = !obj.lvalue;
    bool binds = rq < 0 ? true : rq == 0 ? !rv || c : rv;
    if ((obj.c && !c) || !binds) return false;
    ics.s.hasRef = true;
    ics.s.ref = overload::Binding{c, xt, rq == 1, rv, rq < 0};
    return true;
  }

  // An argument of a call as overload resolution uses it (Arg in Elab.lean): `ics(pt, rv, viable,
  // s)`, its implicit conversion sequence to a parameter of type `pt` (`rv`: an rvalue reference to
  // that type), and `conv(pt, rv, v)`, its conversion to that parameter once the function is
  // selected. ArgR is the argument that is the expression `r` (Arg.ofR).
  struct ArgR {
    Sema& s;
    R r;
    bool ics(TypeId pt, bool rv, bool& viable, overload::Ics& out) {
      const Type P = s.types[pt];
      if (P.kind == TyKind::Ref) return s.icsRef(P.c, P.inner, r, viable, out, rv || P.bound == 1);
      return s.icsValue(pt, r, nullptr, viable, out);
    }
    bool conv(TypeId pt, bool rv, u32& out) {
      const Type P = s.types[pt];
      u32 unused;
      if (P.kind == TyKind::Ref) return s.bindRef(s.types.ref(P.c || rv, P.inner, P.bound == 1), r, RefUse::Argument, out, unused);
      return s.convertTo(pt, r, out) && s.paramValue(pt, out);
    }
  };
  // The argument that is the braced-init-list `list` of an assignment ([expr.assign]/8): it
  // initializes the parameter of the operator function, its sequence a list-initialization
  // sequence ([over.ics.list]).
  struct ArgList {
    Sema& s;
    u32 list;
    bool ics(TypeId pt, bool rv, bool& viable, overload::Ics& out) { return s.icsList(pt, list, viable, out, rv); }
    bool conv(TypeId pt, bool rv, u32& out) {
      const Type P = s.types[pt];
      return s.listArg(P.kind == TyKind::Ref ? s.types.ref(P.c || rv, P.inner, P.bound == 1) : pt, list, out);
    }
  };

  // The result of the search for `operator=` in the scope of the complete class `ci` (ClassInfo.assignSet in
  // Elab.lean): its own assignment operators, those implicitly declared included, so the search ends in its
  // scope ([class.member.lookup]/4, [class.copy.assign]/2, /8), then those its using-declarators name
  // ([basic.lookup.general]/3).
  u32 assignSetN(const ClassInfo& ci) const { return ci.aN + ci.uaN; }
  AssignCand assignAt(const ClassInfo& ci, u32 k) const {
    if (k < ci.aN) return AssignCand{ci.aFrom + k, ci.id, assignInfos[ci.aFrom + k].access, false};
    return assignCands[ci.uaFrom + k - ci.aN];
  }
  // [namespace.udecl]/11, [basic.scope.scope]/3, /4: whether the assignment operators `b` and `a`, considered as
  // members of one class, correspond: their keys in it are the same function's (AssignInfo.keyIn and Fun.same
  // in Elab.lean, as correspondsIn).
  static bool assignCorresponds(const AssignInfo& b, const AssignInfo& a) {
    return b.param == a.param && lookup::objectCorresponds(b.c, a.c, b.rq, a.rq);
  }

  // Overload resolution for `x = y` with `x` of class type, which is `x.operator=(y)`
  // ([over.match.oper]/2, /3; [over.assign]/1, note); mirrors selectAssign in Elab.lean. The member
  // candidates are the result of the search for `operator=` in the scope of the class (assignAt: its
  // assignment operators and those its using-declarators name), a defaulted move assignment operator
  // defined as deleted excepted ([over.match.funcs.general]/9, in all contexts); the non-member candidates
  // are none for `=` (/3.2) and no built-in candidate is viable, since only standard conversions convert
  // the left operand ([over.best.ics.general]/9) and the subset has no conversion functions. The argument
  // list is the implied object argument `x`, converted to the implicit object parameter (icsObject), a
  // reference to the class also for a function a using-declarator names ([namespace.udecl]/12,
  // [over.match.funcs.general]/4), and `y`; the best viable function by the tournament ([over.match.best]).
  // Access is checked for the selected one only, through the using-declarator for one it names
  // ([class.access.general]/4); the object is converted to the class of which it is a direct member
  // ([expr.ref]/9, [namespace.udecl]/15). Returns false to pass on an error (the reference does not model a
  // case); otherwise `bad` says why the program is ill-formed (no viable or best candidate, a deleted or
  // inaccessible one, an ambiguous base class), or is null and `out` is the call; `chosen` is the index of
  // the selected one in the set (assignAt).
  template <class A>
  bool selectAssign(const ClassInfo& ci, const R& obj, A& arg, u32& chosen, R& out, const char*& bad) {
    bad = nullptr;
    TypeId xt = types.classT(ci.id);
    auto pt = [&](const AssignCand& c) { return assignInfos[c.a].param; };
    Vec<u32> ks;
    Vec<overload::Ics> icss;
    for (u32 k = 0, n = assignSetN(ci); k < n; k++) {
      const AssignCand c = assignAt(ci, k);
      const AssignInfo a = assignInfos[c.a];
      if (a.move && a.defaulted && a.deleted) continue;
      overload::Ics o;
      if (!icsObject(ci.id, a.c, a.rq, obj, o)) continue;
      bool ok = false;
      overload::Ics s;
      // S91: the parameter's own type decides its binding (selectAssign in Elab.lean)
      if (!arg.ics(pt(c), false, ok, s)) {
        free(ks.p);
        free(icss.p);
        return false;
      }
      if (!ok) continue;
      ks.push(k);
      icss.push(o);
      icss.push(s);
    }
    Choice ch = choose(ks, icss, 2);
    free(ks.p);
    free(icss.p);
    if (ch.kind == Choice::None) {
      bad = "no assignment operator of the class can assign this operand";   // [over.match.viable]
      return true;
    }
    if (ch.kind == Choice::Ambiguous) {
      bad = "the assignment is ambiguous";   // [over.match.best.general]/3
      return true;
    }
    chosen = ch.k;
    const AssignCand c = assignAt(ci, chosen);
    const AssignInfo a = assignInfos[c.a];
    if (a.deleted) {
      bad = withReason("the selected assignment operator is deleted", a.delHas, a.delFrom, a.delN);   // [dcl.fct.def.delete]/2
      return true;
    }
    // [class.access.base]/5, [class.protected]/1: the object of an assignment of a base class
    // subobject by an implicitly defined assignment operator is `*this`, of the derived class ([I]);
    // [class.access.general]/4: for one a using-declarator names, the using-declarator's access
    if (!specialOk(ci.id, c.access)) {
      bad = c.via ? "the selected assignment operator is named through a using-declarator that is not accessible here ([class.access.general]/4, [namespace.udecl]/16)"
                  : "the selected assignment operator is private or protected";   // [class.access.general]/1
      return true;
    }
    u32 v;
    Diag d;
    if (!attempt([&] { return arg.conv(pt(c), false, v); }, d)) {
      if (isNotYet(d.msg)) {
        diag = d;
        return false;
      }
      bad = "the argument cannot initialize the parameter of the assignment operator";
      return true;
    }
    u32 oe = obj.e;
    if (!obj.lvalue && !obj.xv) {
      oe = tempOf(obj.c, xt, obj.e);
    }
    // [expr.call]/7, [expr.ref]/9: the object converted to the class of which the operator is a direct
    // member; [namespace.udecl]/15: a using-declarator designates a base class member, not a subobject
    if (!(c.cls == ci.id)) {
      BasePath p;
      if (!pathOf(ci.id, c.cls, p)) {
        bad = "'operator=' is selected through a using-declarator, which designates a base class member and not a subobject, and its class is an ambiguous base class of the class it is named in ([expr.ref]/9, [namespace.udecl]/15)";
        return true;
      }
      oe = toBase(ci.id, p, oe);
    }
    TypeId ct = types.classT(c.cls);
    if (a.inlined) {
      // trivial ([class.copy.assign]/9): the machine copies the cells of the argument, those of the
      // subobject of the operator's class; it may begin the lifetime of union members
      // ([class.union.general]/5)
      u32 ld = typed(un(TK::Load, un(TK::RefGlv, v)), ct);
      out = R{typed(bin(TK::Assign, activateL(oe), ld), ct), ct, true, false, false};
      return true;
    }
    u32 e = un(TK::MCall, oe);
    prog.exprs[e].cls = c.cls;
    prog.exprs[e].fn = a.fn;
    prog.exprs[e].flag = true;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = 1;
    prog.args.push(v);
    out = callResult(types, a.ret, a.retConst, e, types[a.ret].kind == TyKind::Ref ? un(TK::RefGlv, e) : NONE);
    return true;
  }

  // [dcl.array]/1: an array bound is greater than zero. [dcl.ref]/5: no references to
  // references, arrays of references or pointers to references; /1: no reference to void.
  bool checkTy(TypeId ty) {
    const Type& x = types[ty];
    bool toRef = x.kind != TyKind::Basic && x.kind != TyKind::Func && types[x.inner].kind == TyKind::Ref;
    switch (x.kind) {
      case TyKind::Array:
        if (x.bound == 0 && !dialect.zeroLengthArray) return err("an array bound must be greater than zero");
        if (toRef) return err("an array of references");
        // S93: reachable through a typedef-name of function type (`F a[2];`)
        if (types[x.inner].kind == TyKind::Func) return err("the element type of an array shall not be a function type ([dcl.array]/4)");
        return checkTy(x.inner);
      case TyKind::Ptr:
        if (toRef) return err("a pointer to a reference");
        return checkTy(x.inner);
      case TyKind::Ref:
        if (toRef) return err("a reference to a reference");
        if (types.isBasic(x.inner, Basic::Void)) return err("a reference to void");
        return checkTy(x.inner);
      case TyKind::MemPtr:
        // [dcl.mptr]/4: not to a member of reference type or to void
        if (types[x.inner].kind == TyKind::Ref) return err("a pointer to a member of reference type");
        if (types.isBasic(x.inner, Basic::Void)) return err("a pointer to member of type void");
        return checkTy(x.inner);
      default: return true;
    }
  }

  // S93, [dcl.array]/1 (checkZeroBound in Elab.lean): no parameter declared of an array type with a zero bound before
  // [dcl.fct]/5's adjustment, unless the dialect accepts zero-length arrays.
  bool checkZeroBound(u32 from, u32 n) {
    if (dialect.zeroLengthArray) return true;
    for (u32 k = 0; k < n; k++)
      if (ast.params[from + k].zeroBound) return err("an array bound must be greater than zero");
    return true;
  }

  // [expr.cond]/5 (condGlvalue in Elab.lean): two lvalues, or two xvalues of a non-class type, of the same type give
  // a glvalue of that category (S43; before, a prvalue for the xvalues, a bug); two class xvalues are the case before.
  static bool condGlvalue(bool cls, const R& a, const R& b) {
    return ((a.lvalue && b.lvalue) || (a.xv && b.xv && !cls)) && a.ty == b.ty;
  }
  // What [class.temporary]/6 makes of a glvalue a reference binds (Extended in Elab.lean): no temporary whose
  // lifetime it extends, or the temporaries it extends, replaced by TK::Extend. Before S44 a third answer, Unsure,
  // for a static_cast to a reference to a derived class, which TK::DowncastRef now tells from `*static_cast<D*>(&x)`.
  enum class Ext { None, Found };
  struct ExtTemp { lookup::TempId id; TypeId ty; u32 v; bool c; };
  // [class.temporary]/6 (extendRoots in Elab.lean): the temporaries a reference with static storage duration if
  // `global` extends when it binds the glvalue `e`, through the forms of the list; with `make` the glvalue with
  // each replaced by an Extend node with an ID of its own (`out`), the temporaries appended to `ts` in the order
  // the expression names them. Not through `*` and `&`, nor a pointer's Downcast. With `subFuel` (S44, the `sub` of
  // extendRoots: extendObject with that fuel) each temporary's value has its reference members' temporaries
  // extended too.
  Ext extendRoots(u32 e, bool global, bool make, u32& out, Vec<ExtTemp>& ts, u32 subFuel = 0) {
    const TExpr x = prog.exprs[e];
    auto copyWith = [&](u32 a) { u32 r = mk(x.kind); prog.exprs[r] = x; prog.exprs[r].a = a; return r; };
    auto inner = [&](u32 sub, auto rebuild) -> Ext {
      u32 o = NONE;
      Ext k = extendRoots(sub, global, make, o, ts, subFuel);
      if (k == Ext::Found && make) out = rebuild(o);
      return k;
    };
    switch (x.kind) {
      case TK::Temp: case TK::ConstObj: {
        if (x.kind == TK::ConstObj && prog.exprs[x.a].kind != TK::Temp) return Ext::None;
        const TExpr t = prog.exprs[x.kind == TK::Temp ? e : x.a];
        if (make) {
          ExtTemp et{newTemp(), static_cast<TypeId>(t.value), t.a, x.kind == TK::ConstObj};
          u32 idx = ts.n;
          ts.push(et);
          u32 v = t.a;
          if (subFuel > 0) extendObject(et.ty, t.a, global, true, v, ts, subFuel);
          ts[idx].v = v;
          u32 r = mk(TK::Extend);
          prog.exprs[r].obj = Obj::ofTemp(et.id);
          prog.exprs[r].flag = global;
          prog.exprs[r].value = t.value;
          prog.exprs[r].a = v;
          // S45 (extendsInTree): a const object of an owner whose initialization is part of an expression is
          // marked in the tree
          out = extendsInTree && et.c ? un(TK::ConstObj, r) : r;
        }
        return Ext::Found;
      }
      case TK::Member: case TK::Base: case TK::MemAccess: return inner(x.a, copyWith);
      case TK::Comma: return inner(x.b, [&](u32 b) { u32 r = mk(x.kind); prog.exprs[r] = x; prog.exprs[r].b = b; return r; });
      case TK::Cond: {
        if (!x.flag) return Ext::None;
        u32 oa = NONE, ob = NONE;
        Ext ka = extendRoots(x.b, global, make, oa, ts, subFuel);
        Ext kb = extendRoots(x.c, global, make, ob, ts, subFuel);
        if (ka == Ext::None && kb == Ext::None) return Ext::None;
        if (make) {
          u32 r = mk(TK::Cond);
          prog.exprs[r] = x;
          if (ka == Ext::Found) prog.exprs[r].b = oa;
          if (kb == Ext::Found) prog.exprs[r].c = ob;
          out = r;
        }
        return Ext::Found;
      }
      case TK::Deref: {
        const TExpr ix = prog.exprs[x.a];
        if (ix.kind == TK::Index && prog.exprs[ix.a].kind == TK::Decay) {
          const TExpr dc = prog.exprs[ix.a];
          return inner(dc.a, [&](u32 a) {
            u32 d = mk(TK::Decay); prog.exprs[d] = dc; prog.exprs[d].a = a;
            u32 i = mk(TK::Index); prog.exprs[i] = ix; prog.exprs[i].a = d;
            u32 r = mk(TK::Deref); prog.exprs[r] = x; prog.exprs[r].a = i;
            return r;
          });
        }
        return Ext::None;
      }
      case TK::RefGlv: {
        const TExpr ix = prog.exprs[x.a];
        if ((ix.kind == TK::DynCastRef || ix.kind == TK::DowncastRef || ix.kind == TK::DynCheck) && prog.exprs[ix.a].kind == TK::Addr) {
          const TExpr ad = prog.exprs[ix.a];
          return inner(ad.a, [&](u32 a) {
            u32 d = mk(TK::Addr); prog.exprs[d] = ad; prog.exprs[d].a = a;
            u32 i = mk(ix.kind); prog.exprs[i] = ix; prog.exprs[i].a = d;
            u32 r = mk(TK::RefGlv); prog.exprs[r] = x; prog.exprs[r].a = i;
            return r;
          });
        }
        return Ext::None;
      }
      default: return Ext::None;
    }
  }
  // Whether a reference bound to the glvalue `e` binds a temporary of [class.temporary]/6's list or a subobject of
  // one, a "temporary expression" (boundTemp in Elab.lean).
  bool boundTemp(u32 e) {
    u32 o = NONE;
    Vec<ExtTemp> ts;
    return extendRoots(e, false, false, o, ts) == Ext::Found;
  }
  // [class.temporary]/6 for the object of type `ty` that the initializations `in` (paths from it) initialize
  // (extendInits in Elab.lean, S44): each reference member's temporaries, which persist with the object, replaced
  // with `make` by Extend nodes (`out`, `ts`), and recursively those of their own reference members; the walk enters
  // the class prvalues that initialize a subobject in place (extendObject), nothing else. Whether it found one.
  bool extendInits(TypeId ty, const TInit* in, u32 n, bool global, bool make, Vec<TInit>& out, Vec<ExtTemp>& ts,
                   u32 fuel = 1000) {
    if (fuel == 0) {
      for (u32 i = 0; i < n; i++) out.push(in[i]);
      return false;
    }
    bool any = false;
    for (u32 i = 0; i < n; i++) {
      TInit t = in[i];
      TypeId st = prog.layouts.typeAt(types, ty, prog.paths.p + t.pathFrom, t.pathN);
      if (types[st].kind == TyKind::Ref && prog.exprs[t.e].kind == TK::Addr) {
        u32 o = NONE;
        if (extendRoots(prog.exprs[t.e].a, global, make, o, ts, fuel - 1) == Ext::Found) {
          any = true;
          if (make) t.e = un(TK::Addr, o);
        }
      } else {
        u32 o = t.e;
        if (extendObject(st, t.e, global, make, o, ts, fuel - 1)) {
          any = true;
          t.e = o;
        }
      }
      out.push(t);
    }
    return any;
  }
  // extendInits for the value `v` of an object of type `ty` (extendObject in Elab.lean): a Build's initializations,
  // either operand of a prvalue conditional and a comma's right operand; `out` the value, changed with `make`.
  bool extendObject(TypeId ty, u32 v, bool global, bool make, u32& out, Vec<ExtTemp>& ts, u32 fuel = 1000) {
    out = v;
    if (fuel == 0) return false;
    const TExpr x = prog.exprs[v];
    switch (x.kind) {
      case TK::Build: {
        Vec<TInit> in, res;
        for (u32 i = 0; i < x.argsN; i++) in.push(prog.inits[x.argsFrom + i]);
        bool f = extendInits(static_cast<TypeId>(x.value), in.p, in.n, global, make, res, ts, fuel - 1);
        if (f && make) out = build(static_cast<TypeId>(x.value), res.p, res.n);
        free(in.p);
        free(res.p);
        return f;
      }
      case TK::Cond: {
        if (x.flag) return false;
        u32 a = x.b, b = x.c;
        bool fa = extendObject(ty, x.b, global, make, a, ts, fuel - 1);
        bool fb = extendObject(ty, x.c, global, make, b, ts, fuel - 1);
        if ((fa || fb) && make) {
          u32 r = mk(TK::Cond);
          prog.exprs[r] = x;
          prog.exprs[r].b = a;
          prog.exprs[r].c = b;
          out = r;
        }
        return fa || fb;
      }
      case TK::Comma: {
        u32 b = x.b;
        bool f = extendObject(ty, x.b, global, make, b, ts, fuel - 1);
        if (f && make) {
          u32 r = mk(TK::Comma);
          prog.exprs[r] = x;
          prog.exprs[r].b = b;
          out = r;
        }
        return f;
      }
      default: return false;
    }
  }
  // Whether the initializations `in` of an object of type `ty` bind a reference member of it to a temporary
  // expression (initsBindTemp in Elab.lean), or the value `v` (bindsTemp).
  bool initsBindTemp(TypeId ty, const TInit* in, u32 n) {
    Vec<TInit> out;
    Vec<ExtTemp> ts;
    bool f = extendInits(ty, in, n, false, false, out, ts);
    free(out.p);
    return f;
  }
  bool bindsTemp(TypeId ty, u32 v) {
    u32 o;
    Vec<ExtTemp> ts;
    return extendObject(ty, v, false, false, o, ts);
  }
  // The temporaries a declaration extends: const objects as their references say, and their types (addExtended).
  void addExtended(const Vec<ExtTemp>& ts) {
    for (u32 i = 0; i < ts.n; i++) {
      markConst(Obj::ofTemp(ts[i].id), ts[i].c);
      objTypes.push(ObjTy{Obj::ofTemp(ts[i].id), ts[i].ty});
    }
  }
  // [dcl.init.ref]/5.3: a class prvalue a reference to const binds, its type considered `cv1 T4`, materializes a
  // const object, also where it is converted to a base class first (refPrvalue in Elab.lean; before S43 only when
  // of the referenced type, a bug of S42).
  void refPrvalue(bool c, R& r) const {
    if (c && isClass(r.ty) && !r.lvalue && !r.xv) r.c = true;
  }

  // How a reference is being initialized, for the lifetime of a temporary it binds to. Cast: the invented
  // variable of a cast to a reference type ([expr.static.cast]/5, [expr.type.conv]/2), whose temporary is the
  // full-expression's unless a reference binding the result extends it.
  enum class RefUse { Variable, Argument, Returned, Member, MemInit, Cast };

  // Initialization of a reference by an expression ([dcl.init.ref]/5). `out` is the pointer
  // to the referent; when the reference binds to a temporary that must live as long as a
  // variable ([class.temporary]/6), `temp` is the value of that temporary instead.
  // `std`: the conversion for a temporary takes standard conversions only.
  // S90, [dcl.init.ref]/5.4 (rvalueRefBlocked in Elab.lean): "Otherwise, T1 shall not be reference-related to T2": the
  // message for an rvalue reference to `t` that /5.3 does not bind directly to `r`, or null where it binds a temporary
  // ([I] an rvalue that is a bit-field, as for a reference to const).
  const char* rvalueRefBlocked(TypeId t, bool compatible, const R& r) {
    if (!refRelated(t, r.ty)) return nullptr;
    if (r.lvalue) return "an rvalue reference cannot bind to an lvalue of a reference-related type ([dcl.init.ref]/5.4)";
    if (r.bit == NONE && !compatible)
      return "an rvalue reference to a type reference-related to the initializer's but not reference-compatible with it cannot bind to it ([dcl.init.ref]/5.4)";
    return nullptr;
  }
  // The operand of a reference binding (refOperand in Elab.lean): a class prvalue a reference to const binds considered
  // `cv1 T4`, then converted to the base class subobject the reference binds; an lvalue an rvalue reference is to bind
  // left as it is (S90).
  bool refOperand(bool c, TypeId to, bool rv, R& r) {
    refPrvalue(c, r);
    if (rv && r.lvalue) return true;
    // a class reference-compatible with its derived classes binds to the base class subobject
    if (r.bit == NONE && (c || !r.c || (!r.lvalue && !r.xv)) && !asBase(to, r)) return false;
    return true;
  }
  bool bindRef(TypeId ref, R r, RefUse use, u32& out, u32& temp, bool std = false) {
    bool c = types[ref].c;
    bool rv = types.isRvalueRef(ref);
    TypeId to = types[ref].inner;
    temp = NONE;
    // S92, [over.over]/1: an overload set resolved for the reference type
    if (!resolveOvl(ref, r)) return false;
    // S92, [dcl.init.ref]/5.1, /5.3.1: a reference to a function type binds a function lvalue of that type directly, holding the
    // pointer to the function; nothing else (bindRefWith in Elab.lean)
    if (types[to].kind == TyKind::Func) {
      if (r.lvalue && r.ty == to) {
        out = r.e;
        return true;
      }
      return err("a reference to a function type binds only a function lvalue of that type ([dcl.init.ref]/5)");
    }
    if (!refOperand(c, to, rv, r)) return false;
    // reference-compatible ([dcl.init.ref]/4): a pointer to the type converts to a pointer to the
    // referenced type by a qualification conversion ([conv.qual]), the same type with at least the
    // qualification included; [dcl.init.ref]/5.1, /5.3.1: a bit-field is not bound directly, so a
    // reference to non-const does not bind to one ([class.bit]/3), and one to const binds to a
    // temporary holding its value
    bool compatible = overload::qualConv(types, types.ptr(r.c, r.ty), types.ptr(c, to)) && r.bit == NONE;
    // [stmt.return]/6: a returned reference bound to a temporary (a constituent reference of a returned object: the
    // return statement's bindsTemp, S44); [class.base.init]/8: a reference member by a mem-initializer
    auto temporary = [&] {
      if (use == RefUse::Returned) return err("a return statement binds a reference to a temporary");
      return err("a mem-initializer binds a reference member to a temporary");
    };
    bool ownRule = use == RefUse::Returned || use == RefUse::MemInit;
    // [dcl.init.ref]/5.1: an lvalue reference binds an lvalue directly
    if (!rv && r.lvalue && compatible) {
      // a cast's lvalue that designates a temporary (S43) binds it as an xvalue of it would
      if (ownRule && boundTemp(r.e)) return temporary();
      out = un(TK::Addr, r.e);
      return true;
    }
    if (!rv && !c) return err("a reference to a non-const type cannot bind to this expression");
    // [dcl.init.ref]/5.3: an xvalue binds directly; it designates a subobject of a temporary, or (S54) a move-eligible
    // variable, which is not one
    if (r.xv && compatible) {
      if (ownRule && boundTemp(r.e)) return temporary();
      out = un(TK::Addr, r.e);
      return true;
    }
    if (rv)
      if (const char* m = rvalueRefBlocked(to, compatible, r)) return err(m);
    // the expression is converted to a prvalue of the referenced type, which is materialized
    u32 v;
    if (!(std ? convertStd(to, r, v) : convertTo(to, r, v))) return false;
    switch (use) {
      case RefUse::Variable:
        if (!dtorCheck(to)) return false;   // [class.dtor]/14
        temp = v;
        return true;
      // [dcl.init.ref]/5: the prvalue's type considered `cv1 T4`, the reference's: a const object for a reference to
      // const (every lvalue reference here), not for an rvalue reference to non-const (S90); a reference member's (S44)
      // the full-expression's until the owner of the aggregate extends it (extendInits)
      case RefUse::Argument: case RefUse::Cast: case RefUse::Member: {
        if (!dtorCheck(to)) return false;
        u32 tmp = tempOf(c, to, v);
        out = un(TK::Addr, tmp);
        return true;
      }
      case RefUse::Returned: case RefUse::MemInit: break;
    }
    return temporary();
  }

  static bool intOp(Str s, IntOp& o) {
    static const char* const ops[] = {"+", "-", "*", "/", "%", "&", "|", "^"};
    for (u32 i = 0; i < 8; i++)
      if (s == Str(ops[i])) { o = static_cast<IntOp>(i); return true; }
    return false;
  }
  static bool floatOp(Str s, FloatOp& o) {
    static const char* const ops[] = {"+", "-", "*", "/"};
    for (u32 i = 0; i < 4; i++)
      if (s == Str(ops[i])) { o = static_cast<FloatOp>(i); return true; }
    return false;
  }
  static bool cmpOp(Str s, CmpOp& o) {
    static const char* const ops[] = {"<", ">", "<=", ">=", "==", "!="};
    for (u32 i = 0; i < 6; i++)
      if (s == Str(ops[i])) { o = static_cast<CmpOp>(i); return true; }
    return false;
  }

  // A binary operator applied to two operands ([expr.mul] to [expr.eq]).
  bool binaryOp(Str op, R l, R r, R& out) {
    l = rvalue(l);
    r = rvalue(r);
    // [expr.eq]/5: pointers to members of one type, or of a class and a class derived from it
    // ([dcl.init.ref]/4: reference-related), converted to their composite pointer type, the derived
    // class's ([expr.type]/3: by [conv.mem]/2 and the qualification conversions), or one and a null
    // pointer constant ([conv.mem]/1); there is no relational comparison of pointers to members
    // ([expr.rel]/2). Which comparison applies is decided here, from the class (memPtrDepth)
    {
      bool lm = types[l.ty].kind == TyKind::MemPtr, rm = types[r.ty].kind == TyKind::MemPtr;
      bool eq = op == Str("=="), ne = op == Str("!=");
      auto isNull = [&](const R& x) { return types.isBasic(x.ty, Basic::NullptrT) || x.zeroLit; };
      if (lm || rm) {
        if (!eq && !ne) return err("invalid operands to a binary operator");
        CmpOp o = eq ? CmpOp::Eq : CmpOp::Ne;
        if (lm && rm) {
          ClassId lc = types[l.ty].cls, rc = types[r.ty].cls;
          TypeId lt = types[l.ty].inner, rt = types[r.ty].inner;
          if (lt != rt) {
            if (overload::similar(types, lt, rt))
              return err("the composite pointer type of similar pointer to member types is not in the reference yet");
            return err("invalid operands to a binary operator");
          }
          u32 le = l.e, re = r.e;
          ClassId c = lc;
          if (lc != rc) {
            if (View(*this).derived(rc, lc)) {
              if (!memPtrToDerived(rc, lc, l.e, false, le)) return false;
              c = rc;
            } else if (View(*this).derived(lc, rc)) {
              if (!memPtrToDerived(lc, rc, r.e, false, re)) return false;
            } else {
              return err("invalid operands to a binary operator");
            }
          }
          out = prInt(Basic::Bool, memCmp(o, memPtrDepth(c), le, re));
          return true;
        }
        if (lm ? !isNull(r) : !isNull(l)) return err("invalid operands to a binary operator");
        u32 d = memPtrDepth(types[lm ? l.ty : r.ty].cls);
        out = prInt(Basic::Bool, lm ? memCmp(o, d, l.e, memNull()) : memCmp(o, d, memNull(), r.e));
        return true;
      }
    }
    // [expr.arith.conv]/1: operands of two different enumeration types are ill-formed where
    // the usual arithmetic conversions apply; a scoped enumeration is not converted
    const EnumInfo* ea = enumOf(l.ty);
    const EnumInfo* eb = enumOf(r.ty);
    if (ea && eb) {
      bool shift = op == Str("<<") || op == Str(">>");
      if (ea != eb && !shift && !mixedEnums(ea, eb)) return err("operands of different enumeration types");
      CmpOp o;
      if (ea->isScoped && cmpOp(op, o)) {
        u32 e = bin(TK::Cmp, l.e, r.e);
        prog.exprs[e].op = static_cast<u8>(o);
        prog.exprs[e].basic = ea->underlying;
        out = prInt(Basic::Bool, e);
        return true;
      }
    }
    if (enumAndFloat(l.ty, r.ty)) return err("operands of enumeration and floating-point type");
    l = promoteEnum(bitPromote(l));
    r = promoteEnum(bitPromote(r));
    Basic ptrdiff = t.sizeT == IntType::ULong ? Basic::Long : t.sizeT == IntType::ULLong ? Basic::LLong : Basic::Int;
    CmpOp co;
    bool isCmp = cmpOp(op, co);
    bool lp = isPtr(l.ty), rp = isPtr(r.ty);
    bool lb = types[l.ty].kind == TyKind::Basic, rb = types[r.ty].kind == TyKind::Basic;
    bool plus = op == Str("+"), minus = op == Str("-");
    // S92, [expr.add]/1, /2: no arithmetic on a pointer to function
    bool lf = lp && types[types[l.ty].inner].kind == TyKind::Func, rf = rp && types[types[r.ty].inner].kind == TyKind::Func;
    if ((plus || minus) && (lf || rf))
      return err("a pointer to function is no pointer to a completely-defined object type, the operand of additive arithmetic ([expr.add]/1, /2)");
    auto ptrAdd = [&](R p, R i, bool sub) {
      Basic ib = basicOf(i.ty);
      Basic pi = promote(t, ib);
      u32 e = bin(TK::PtrAdd, p.e, toInt(pi, ib, i.e));
      prog.exprs[e].flag = sub;
      prog.exprs[e].basic2 = pi;
      // S68: the element type, for implicit object creation's choice in the machine (`TExpr.ptrAdd`'s type in Elab.lean):
      // the top bit marks it
      prog.exprs[e].value = (1ull << 63) | types[p.ty].inner;
      out = R{e, p.ty, false, false, false};
      return true;
    };
    auto ptrCmpNull = [&](u32 a, u32 b) {
      u32 e = bin(TK::PtrCmp, a, b);
      prog.exprs[e].op = static_cast<u8>(co);
      out = prInt(Basic::Bool, e);
      return true;
    };
    if (lp && rb) {
      Basic ib = basicOf(r.ty);
      if ((plus || minus) && isInteger(ib) && !types.isBasic(types[l.ty].inner, Basic::Void)) return ptrAdd(l, r, minus);
      if (isCmp && (r.zeroLit || ib == Basic::NullptrT)) return ptrCmpNull(l.e, mk(TK::NullPtr));
      return err("invalid operands to a binary operator");
    }
    if (lb && rp) {
      Basic ib = basicOf(l.ty);
      if (plus && isInteger(ib) && !types.isBasic(types[r.ty].inner, Basic::Void)) return ptrAdd(r, l, false);
      if (isCmp && (l.zeroLit || ib == Basic::NullptrT)) return ptrCmpNull(mk(TK::NullPtr), r.e);
      return err("invalid operands to a binary operator");
    }
    if (lp && rp) {
      // [expr.type]/3: with a pointer to void the composite pointer type is a pointer to void
      bool toVoid = types.isBasic(types[l.ty].inner, Basic::Void) || types.isBasic(types[r.ty].inner, Basic::Void);
      // [expr.type]/4: for pointers to a class and to a class derived from it, the composite
      // pointer type points to the base class ([conv.ptr]/3)
      bool rUp = ptrBaseSteps(r.ty, l.ty), lUp = ptrBaseSteps(l.ty, r.ty);
      if ((rUp || lUp) && isCmp) {
        const R& d = rUp ? r : l;
        const R& b = rUp ? l : r;
        BasePath n;
        if (!basePath(types[types[d.ty].inner].cls, types[types[b.ty].inner].cls, n)) return false;
        if (!baseOk(types[types[b.ty].inner].cls, types[types[d.ty].inner].cls)) return err("the base class is inaccessible here");
        u32 de = upcast(d.ty, n, d.e);
        return rUp ? ptrCmpNull(l.e, de) : ptrCmpNull(de, r.e);
      }
      if (types[l.ty].inner != types[r.ty].inner && toVoid && isCmp && !lf && !rf) return ptrCmpNull(l.e, r.e);
      // [expr.type]/4.6: similar pointer types have a composite pointer type, cv-combined ([conv.qual]/3)
      if (types[l.ty].inner != types[r.ty].inner && isCmp && overload::similar(types, types[l.ty].inner, types[r.ty].inner))
        return err("the composite pointer type of similar pointer types is not in the reference yet");
      if (types[l.ty].inner != types[r.ty].inner) return err("invalid operands: different pointer types");
      if (minus) { out = prInt(ptrdiff, bin(TK::PtrDiff, l.e, r.e)); return true; }  // [expr.add]/5
      if (isCmp) return ptrCmpNull(l.e, r.e);
      return err("invalid operands to a binary operator");
    }
    if (lb && rb) {
      Basic x = basicOf(l.ty), y = basicOf(r.ty);
      if (!(isArith(x) && isArith(y))) return err("invalid operands to a binary operator");
      if (isFloating(x) || isFloating(y)) {
        Basic c = usualArithAll(t, x, y);
        u32 a = toArith(c, x, l.e), b = toArith(c, y, r.e);
        FloatOp fo;
        if (floatOp(op, fo)) {
          u32 e = bin(TK::FArith, a, b);
          prog.exprs[e].op = static_cast<u8>(fo);
          prog.exprs[e].basic = c;
          out = prInt(c, e);
          return true;
        }
        if (isCmp) {
          u32 e = bin(TK::FCmp, a, b);
          prog.exprs[e].op = static_cast<u8>(co);
          prog.exprs[e].basic = c;
          out = prInt(Basic::Bool, e);
          return true;
        }
        // [expr.mul]/2, [expr.shift]/1, [expr.bit.and]/1, [expr.xor]/1, [expr.or]/1
        return err("the operands of this operator must be integral");
      }
      if (op == Str("<<") || op == Str(">>")) {
        // [expr.shift]/1: integral promotions on each operand; the type is the promoted left operand
        Basic pl = promote(t, x), pr = promote(t, y);
        u32 e = bin(TK::Shift, toInt(pl, x, l.e), toInt(pr, y, r.e));
        prog.exprs[e].flag = op == Str("<<");
        prog.exprs[e].basic = pl;
        prog.exprs[e].basic2 = pr;
        out = prInt(pl, e);
        return true;
      }
      Basic c = usualArith(t, x, y);
      IntOp io;
      if (intOp(op, io)) {
        u32 e = bin(TK::Arith, toInt(c, x, l.e), toInt(c, y, r.e));
        prog.exprs[e].op = static_cast<u8>(io);
        prog.exprs[e].basic = c;
        out = prInt(c, e);
        return true;
      }
      if (isCmp) {
        u32 e = bin(TK::Cmp, toInt(c, x, l.e), toInt(c, y, r.e));
        prog.exprs[e].op = static_cast<u8>(co);
        prog.exprs[e].basic = c;
        out = prInt(Basic::Bool, e);
        return true;
      }
      return err("this operator is not in the reference yet");
    }
    return err("invalid operands to a binary operator");
  }

  // An lvalue that can be assigned to ([expr.assign]/1: a modifiable lvalue).
  bool modifiable(R r) {
    if (!r.lvalue) return err("the left operand is not an lvalue");
    if (r.c) return err("assignment to a const object");
    if (isArray(r.ty)) return err("an array is not assignable");
    // S92, [basic.lval]/10: a function lvalue is no modifiable lvalue
    if (types[r.ty].kind == TyKind::Func) return err("a function lvalue is not a modifiable lvalue ([basic.lval]/10)");
    return true;
  }

  // [expr.sizeof]/2, [expr.alignof]/3: a reference type has the size and alignment of the
  // referenced type.
  u64 sizeOf(TypeId ty) const {
    if (types[ty].kind == TyKind::Ref) ty = types[ty].inner;
    u64 sz, al;
    prog.layouts.sizeAlign(t, types, ty, sz, al);
    return sz;
  }
  u64 alignOf(TypeId ty) const {
    if (types[ty].kind == TyKind::Ref) ty = types[ty].inner;
    u64 sz, al;
    prog.layouts.sizeAlign(t, types, ty, sz, al);
    return al;
  }

  bool incDec(R r, bool inc, bool prefix, R& out) {
    if (!modifiable(r)) return false;
    // [expr.pre.incr]/1, [expr.post.incr]/1
    if (types.isBasic(r.ty, Basic::Bool)) return err("bool cannot be incremented or decremented");
    R one = prInt(Basic::Int, intLit(Basic::Int, 1));
    // the old value of a bit-field is a converted bit-field ([expr.pre.incr]/1, [expr.assign]/6);
    // [expr.post.incr]/1: the result of a postfix one is a prvalue, not a bit-field
    R oldR{mk(TK::Old), r.ty, false, false, false};
    oldR.bit = r.bit;
    R nv;
    if (!binaryOp(inc ? Str("+") : Str("-"), oldR, one, nv)) return false;
    u32 conv;
    if (!convertTo(r.ty, nv, conv)) return false;
    if (prefix) {
      u32 e = typed(mk(TK::Compound), r.ty);
      prog.exprs[e].a = r.e;
      prog.exprs[e].b = intLit(Basic::Int, 1);
      prog.exprs[e].c = conv;
      out = R{e, r.ty, true, r.c, false};
      out.bit = r.bit;
    } else {
      u32 e = typed(mk(TK::PostIncr), r.ty);
      prog.exprs[e].a = r.e;
      prog.exprs[e].c = conv;
      out = R{e, r.ty, false, false, false};
    }
    return true;
  }

  // The object expression of `E1.E2`, or of `E1->E2`, which is (*(E1)).E2 ([expr.ref]/2).
  bool object(u32 a, bool arrow, R& obj) {
    R r;
    if (!expr(a, r)) return false;
    obj = r;
    if (arrow) {
      R p = rvalue(r);
      if (!isPtr(p.ty)) return err("the operand of '->' is not a pointer");
      obj = R{un(TK::Deref, p.e), types[p.ty].inner, true, types[p.ty].c, false};
    }
    return true;
  }

  // Class member access to a data member ([expr.ref]): the object `obj` and the member `n` looked
  // up in class `desig`, which is the object's class or, named by a nested-name-specifier, a base
  // class of it ([class.member.lookup]). The class is complete, or the access appears in its
  // definition (/5), where the search from the point finds the members declared before it (/3);
  // either way the member is its entity, bound at its point of declaration (dataEntity, anonEntity).
  // It is reached through the base class subobjects the log gives (toBase), with its access checked
  // as designated in `desig`. Mirrors memberAccess in Elab.lean.
  // S92 (Env.staticFnDesig): `C::f` designating member functions, not called: 0, not member functions; 1, the one static member
  // function's lvalue in `out`; 2, an error (a non-static one, a set of them, deleted, inaccessible).
  int staticFnDesig(const MemberFound& mf, ClassId desig, R& out) {
    if (!mf.method()) return 0;
    Vec<Cand> ms;
    bool ok = candidates(mf.decl, foundIds.p + mf.setFrom, mf.setN, mf.f.homesN ? &mf.f.home(0) : (const lookup::HomeRec*)nullptr,
                         mf.f.homesN, ms);
    int r = 2;
    if (!ok) err("the class is incomplete here");
    else if (ms.n != 1) err("the address of an overload set of member functions is not in the reference yet");
    else if (!ms[0].m.isStatic)
      err("a pointer to member function, or a non-static member function named without an object other than to call it, is not in the reference yet");
    else if (!memberOkIn(ms[0].homesFrom, ms[0].homesN, desig, ClassId{})) err("the member is private or protected");
    else if (ms[0].m.deleted) err(withReason("the member function is deleted", ms[0].m.delHas, ms[0].m.delFrom, ms[0].m.delN));
    else if (ms[0].m.retConst) err("a function type with a const-qualified return type is not in the reference yet");
    else {
      u32 e = mk(TK::FnAddr);
      prog.exprs[e].fn = ms[0].m.fn;
      out = R{e, types.func(ms[0].m.ret, methodParams.p + ms[0].m.paramsFrom, ms[0].m.paramsN, false), true, false, false};
      r = 1;
    }
    free(ms.p);
    return r;
  }
  // S92: whether the member functions `mf` names are all static (the candidates of a call would be).
  bool allStatic(const MemberFound& mf) {
    if (!mf.method()) return false;
    Vec<Cand> ms;
    bool ok = candidates(mf.decl, foundIds.p + mf.setFrom, mf.setN, mf.f.homesN ? &mf.f.home(0) : (const lookup::HomeRec*)nullptr,
                         mf.f.homesN, ms);
    bool all = ok && ms.n > 0;
    for (u32 i = 0; all && i < ms.n; i++) all = ms[i].m.isStatic;
    free(ms.p);
    return all;
  }
  bool memberAccess(R obj, Str n, R& out, ClassId desig = ClassId{}) {
    if (!isClass(obj.ty)) return err("the operand of '.' or '->' does not have class type");
    ClassId cls = types[obj.ty].cls;
    if (!accessOk(cls)) return err(incompleteAccess());  // [expr.ref]/5
    if (desig.v == NONE) desig = cls;
    // [basic.lookup.qual.general]/2, /3: the lookup context is the class of `E`, or the class the
    // nested-name-specifier nominates; the member is the entity of the lookup set
    MemberFound mf;
    bool found;
    if (!memberLookup(desig, n, mf, found)) return false;
    if (!found) return err(noMember(desig));
    // [class.static.general]/1: a static member named by member access; the object expression
    // is evaluated, its value discarded
    bool isStatic;
    if (!staticMember(mf, desig, isStatic, out)) return false;
    if (isStatic) {
      out.e = bin(TK::Comma, discard(obj), out.e);
      return true;
    }
    // S92, [expr.ref]/7: naming a static member function, an lvalue of its function type, the object expression discarded
    if (allStatic(mf)) {
      if (staticFnDesig(mf, desig, out) != 1) return false;
      out.e = bin(TK::Comma, discard(obj), out.e);
      return true;
    }
    // [expr.ref]/2: the object expression is a glvalue; a prvalue is materialized, also in an
    // unevaluated operand ([class.temporary]/1)
    if (!obj.lvalue && !obj.xv) {
      if (!dtorCheck(obj.ty)) return false;
      u32 oe = tempOf(obj.c, obj.ty, obj.e);
      obj.e = oe;
      obj.xv = true;
    }
    const VarInfo& v = mf.ent;
    if (!mf.hasEnt || v.field == NONE) {
      // [expr.ref]/8: a member function is only the left operand of a call; a nested type is not
      // named by member access
      if (mf.method()) return err("a member function is not called");
      return err("the name names a type");
    }
    // the object converted to the class of which the member is a direct member: through the
    // designating class, an unambiguous base of the object's class ([class.access.base]/6), to the
    // member's class, an unambiguous base of the designating class ([expr.ref]/9)
    BasePath p1;
    if (!pathOf(cls, desig, p1)) return err("the class the member is named in is an ambiguous base class of the object's class");
    if (!mf.hasPath) return err("the member is a member of an ambiguous base class of the class it is named in");
    obj.e = toBase(cls, p1, obj.e);
    obj.e = toBase(desig, mf.path, obj.e);
    obj.ty = types.classT(mf.decl);
    if (v.fieldIn != NONE) {
      // [class.union.anon]/1: a member of an anonymous union member, named as a member: the
      // anonymous union member, with its access, then its member, public in the union
      if (v.anonUnion.v == NONE) return err("internal: the union");
      R ur;
      return memberAt(obj, mf.decl, v.field, types.classT(v.anonUnion), false, NONE, v.acc, ur, desig, cls, mf.homesFrom, mf.homesN) &&
             memberAt(ur, v.anonUnion, v.fieldIn, v.ty, v.c, v.bit, Access::Public, out, v.anonUnion, v.anonUnion);
    }
    return memberAt(obj, mf.decl, v.field, v.ty, v.c, v.bit, v.acc, out, desig, cls, mf.homesFrom, mf.homesN);
  }
  // [expr.cond]/4: the attempt to form an implicit conversion sequence from the operand `e1` to a
  // type related to the other operand `e2`, at least one of them of class type: not formed if none
  // can be; else whether it is the ambiguous conversion sequence, and the conversion, which may
  // still be ill-formed (/4, note), applied by condApply. To "lvalue reference to T2" for an lvalue
  // `e2`, or "rvalue reference to T2" for an xvalue, only binding directly to a glvalue (/4.1, /4.2:
  // an identity, qualification or derived-to-base binding, [dcl.init.ref]/5); otherwise, or for a
  // prvalue `e2` (/4.3): for the same class, to `T2` if it is at least as cv-qualified as `T1`
  // (/4.3.1); to `cv1 T2` for a base class `T2` of `T1` (/4.3.2); else to the type of `e2` after the
  // lvalue-to-rvalue, array-to-pointer and function-to-pointer conversions (/4.3.3). A class
  // prvalue's qualification is its `c`. Mirrors condConv.
  struct CondConv {
    bool formed = false, ambiguous = false;
    bool direct = false;   // to a glvalue of `e2`'s type and category, else a prvalue of `target`
    TypeId target = 0;
    bool c = false;
  };
  bool condConv(const R& e1, const R& e2, CondConv& out) {
    out = CondConv();
    TypeId t1 = e1.ty, t2 = e2.ty;
    bool pr1 = !e1.lvalue && !e1.xv, pr2 = !e2.lvalue && !e2.xv;
    bool compatible = overload::qualConv(types, types.ptr(e1.c, t1), types.ptr(e2.c, t2)) ||
                      (baseSteps(t1, t2) && (e2.c || !e1.c));
    bool direct = !pr1 && !pr2 && compatible && (e2.lvalue ? e1.lvalue || e2.c : e1.xv);
    if (direct) {
      out.formed = out.direct = true;
      out.target = t2;
      out.c = e2.c;
      return true;
    }
    // the outcome of an implicit conversion sequence of `e1` to `target`
    auto byIcs = [&](TypeId target, bool c) {
      bool viable;
      overload::Ics ics;
      if (!icsValue(target, e1, nullptr, viable, ics)) return false;
      out.formed = viable;
      out.ambiguous = viable && ics.user == overload::User::Ambiguous;
      out.target = target;
      out.c = c;
      return true;
    };
    if (isClass(t1) && isClass(t2)) {
      if (t1 == t2) {
        out.formed = e2.c || !e1.c;
        out.target = t2;
        out.c = e2.c;
        return true;
      }
      if (baseSteps(t1, t2)) {
        out.formed = true;
        out.target = t2;
        out.c = e1.c;
        return true;
      }
      return byIcs(t2, e2.c);
    }
    return isClass(t2) ? byIcs(t2, e2.c) : byIcs(afterLvalue(e2), false);
  }
  // The conversion condConv formed of the operand `e1` for the other operand `e2`.
  bool condApply(const CondConv& k, const R& e1, const R& e2, R& out) {
    if (k.direct) {
      R r = e1;
      if (!asBase(k.target, r)) return false;
      r.ty = k.target;
      r.c = e2.c;
      r.lvalue = e2.lvalue;
      r.xv = e2.xv;
      out = r;
      return true;
    }
    u32 v;
    if (!convertTo(k.target, e1, v)) return false;
    out = R{v, k.target, false, k.c, false};
    return true;
  }
  // The member `k` of class `ci` of the object `obj` ([expr.ref]), designated in class `desig`
  // for an object of class `objCls`.
  // The member `k` of class `cid` of the object `obj`, of type `ty`, `mc` its own qualification and
  // `w` its width, declared with access `acc` in class `cid`, or seen by access control as the `hN`
  // members from `hFrom` of homeOpts (MemberFound.homes), designated in class `desig` for an object of
  // class `objCls` (memberAccess in Elab.lean).
  bool memberAt(R obj, ClassId cid, u32 k, TypeId ty, bool mc, u32 w, Access acc, R& out, ClassId desig, ClassId objCls,
                u32 hFrom = 0, u32 hN = 0) {
    if (hN > 0 ? !memberOkIn(hFrom, hN, desig, objCls) : !memberOk(cid, acc, desig, objCls))
      return err("the member is private or protected");
    // [expr.ref]/2: the object expression is a glvalue; a prvalue is materialized
    u32 oe = obj.e;
    bool xv = obj.xv;
    if (!obj.lvalue && !obj.xv) {
      oe = tempOf(obj.c, obj.ty, obj.e);
      xv = true;
    }
    u32 e = un(TK::Member, oe);
    prog.exprs[e].cls = cid;
    prog.exprs[e].value2 = k;
    if (types[ty].kind == TyKind::Ref) {
      // [expr.ref]/8: a reference member designates the object it is bound to
      TypeId to = types[ty].inner;
      bool rc = types[ty].c;
      u32 ld = typed(un(TK::Load, e), types.ptr(rc, to));
      out = R{refDesig(to, ld), to, true, rc, false};
      return true;
    }
    // the qualification is the union of the object's and the member's
    bool c = obj.c || mc;
    if (isArray(ty)) out = R{e, c ? constArray(ty) : ty, !xv, false, false};
    else out = R{e, ty, !xv, c, false};
    out.xv = xv;
    out.bit = w;   // [expr.ref]/7: `E1.E2` is a bit-field if `E2` designates one
    return true;
  }

  // [over.call.func]/2, /3: overload resolution among the candidates `ms` (candidates), the member
  // functions of the lookup set ([class.member.lookup]) of the name in the designating class `desig`
  // ([over.match.funcs.general]/1), for the arguments and the implied object argument `obj`, an
  // expression of class `oc` (null: a contrived object). `pre`: the object expression of a member
  // access, evaluated also for a static member function ([class.static.general]/1). Frees `ms`.
  // Mirrors memberCall in Elab.lean.
  bool memberCall(Vec<Cand>& ms, Str n, ClassId desig, const R* obj, ClassId oc, bool pre, bool qualified,
                  u32 argsFrom, u32 argsN, R& out) {
    Vec<R> rs;
    Vec<u32> ks;
    Vec<overload::Ics> icss;
    Vec<u32> vs;
    // the reference's messages, which name the function
    char nm[512];
    auto named = [&](const char* pre, const char* post) {
      snprintf(nm, sizeof nm, "%s%.*s%s", pre, (int)n.n, n.p, post);
      return err(nm);
    };
    auto done = [&](bool r) {
      free(ms.p);
      free(rs.p);
      free(ks.p);
      free(icss.p);
      free(vs.p);
      return r;
    };
    if (ms.n == 0) return done(named("the member '", "' is not a function"));
    for (u32 i = 0; i < argsN; i++) {
      R r{};
      u32 a = ast.args[argsFrom + i];
      if (ast.exprs[a].kind != EKind::Braced && !exprArg(a, r)) return done(false);
      rs.push(r);
    }
    // [over.match.funcs.general]/4: the implicit object parameter of a static member function, and
    // the contrived object argument, match any object ([over.best.ics.general]/8); [namespace.udecl]/12:
    // that of a function a using-declarator of a derived class names refers to that class (Cand.obj)
    auto objIcs = [&](const Cand& c, overload::Ics& o) {
      if (c.m.isStatic || !obj) {
        o = overload::Ics{};
        o.s.src = types.classT(c.obj);
        o.s.anyObject = true;
        return true;
      }
      return icsObject(c.obj, c.m.c, c.m.rq, *obj, o);
    };
    // [over.match.viable]/2: as many parameters as arguments (no default arguments for member
    // functions in the subset); /4: an implicit conversion sequence for each argument
    for (u32 k = 0; k < ms.n; k++) {
      const MethodInfo m = ms[k].m;
      if (m.paramsN != argsN) continue;
      u32 from = icss.n;
      overload::Ics o;
      bool viable = objIcs(ms[k], o);
      icss.push(o);
      for (u32 i = 0; i < argsN; i++) {
        TypeId pt = methodParams[m.paramsFrom + i];
        u32 a = ast.args[argsFrom + i];
        bool ok = false;
        overload::Ics ics;
        bool good = ast.exprs[a].kind == EKind::Braced ? icsList(pt, ast.exprs[a].a, ok, ics)
                    : types[pt].kind == TyKind::Ref    ? icsRef(types[pt].c, types[pt].inner, rs[i], ok, ics, types.isRvalueRef(pt))
                                                       : icsValue(pt, rs[i], nullptr, ok, ics);
        if (!good) return done(false);
        viable = viable && ok;
        icss.push(ics);
      }
      if (viable) ks.push(k);
      else icss.n = from;
    }
    Choice ch = choose(ks, icss, argsN + 1);
    if (ch.kind == Choice::Ambiguous) return done(named("the call of '", "' is ambiguous"));   // [over.match.best.general]/3
    if (ch.kind == Choice::None) {
      if (ms.n > 1) return done(named("no member function '", "' is viable for the arguments"));   // [over.match.viable]
      const MethodInfo m = ms[0].m;
      if (argsN != m.paramsN) {
        snprintf(nm, sizeof nm, "'%.*s' takes %u argument(s), %u given", (int)n.n, n.p, m.paramsN, argsN);
        return done(err(nm));
      }
      overload::Ics o;
      if (!objIcs(ms[0], o)) {
        // [dcl.init.ref]/4, [conv.ptr]/3: an object of a class not complete here, in its definition,
        // does not convert to its base class
        if (isClass(obj->ty) && types[obj->ty].cls != ms[0].obj && !classById(types[obj->ty].cls))
          return done(named("the object expression of '", "' does not convert to the base class that declares it, its class being incomplete here"));
        if (obj->c && !m.c) return done(named("the non-const member function '", "' is called for a const object"));
        return done(named("the ref-qualifier of '", "' does not admit this object expression"));
      }
      // the conversion of an argument says why the one candidate is not viable
      for (u32 i = 0; i < argsN; i++) {
        u32 v;
        if (!arg(methodParams[m.paramsFrom + i], ast.args[argsFrom + i], v)) return done(false);
      }
      return done(named("no implicit conversion sequence converts the arguments of '", "'"));
    }
    const Cand sel = ms[ch.k];
    const MethodInfo m = sel.m;
    ClassId cls = sel.cls;
    // the access of the selected function ([class.access.general]/4, [class.access.base]/5, /6),
    // applied to the using-declarator if one named it
    if (!memberOkIn(sel.homesFrom, sel.homesN, desig, m.isStatic || !obj ? ClassId{} : oc)) return done(named("'", "' is a private or protected member"));
    if (m.deleted) {   // [dcl.fct.def.delete]/2
      snprintf(nm, sizeof nm, "the member function '%.*s' is deleted", (int)n.n, n.p);
      return done(err(withReason(nm, m.delHas, m.delFrom, m.delN)));
    }   // [dcl.fct.def.delete]/2
    // [expr.call]/15: a prvalue result has a complete type
    if (isClass(m.ret) && !complete(m.ret)) return done(named("'", "' returns an incomplete class type"));
    // [expr.call]/7: no parameter of abstract class type; [basic.lval]/9: nor a prvalue result
    for (u32 i = 0; i < m.paramsN; i++)
      if (isAbstract(methodParams[m.paramsFrom + i])) return done(named("'", "' is called with a parameter of abstract class type"));
    if (!prvalueOk(m.ret)) return done(false);
    auto result = [&](u32 call) {
      out = callResult(types, m.ret, m.retConst, call, types[m.ret].kind == TyKind::Ref ? un(TK::RefGlv, call) : NONE);
    };
    auto args = [&]() {
      for (u32 i = 0; i < argsN; i++) {
        u32 v;
        if (!arg(methodParams[m.paramsFrom + i], ast.args[argsFrom + i], v)) return false;
        vs.push(v);
      }
      return true;
    };
    if (m.isStatic) {
      // [class.static.mfct]: no object; the object expression is evaluated and discarded
      if (!args()) return done(false);
      u32 e = mk(TK::Call);
      prog.exprs[e].fn = m.fn;
      prog.exprs[e].argsFrom = prog.args.n;
      prog.exprs[e].argsN = vs.n;
      for (u32 i = 0; i < vs.n; i++) prog.args.push(vs[i]);
      result(e);
      if (obj && pre) out.e = bin(TK::Comma, discard(*obj), out.e);
      return done(true);
    }
    // [over.call.func]/3: a non-static member function selected for a contrived object
    if (!obj) return done(named("the member function '", "' is called without an object"));   // [expr.prim.id.general]/4
    // [expr.call]/7: the implicit object parameter is initialized with the object expression, a
    // glvalue, a prvalue being materialized, converted to the class of the member function;
    // [over.match.funcs.general]/5: an rvalue binds to it even for a function that is not const
    u32 oe = obj->e;
    if (!obj->lvalue && !obj->xv) {
      if (!dtorCheck(obj->ty)) return done(false);   // [class.temporary]/1
      oe = tempOf(obj->c, obj->ty, obj->e);
    }
    // [class.access.base]/6, [expr.ref]/9: through the designating class, an unambiguous base of the
    // object's class, to the member function's class, an unambiguous base of it
    BasePath p1, p2;
    if (!pathOf(oc, desig, p1)) return done(named("the class '", "' is named in is an ambiguous base class of the object's class"));
    // [namespace.udecl]/15: a using-declarator designates a base class member, not a subobject
    if (!pathOf(desig, cls, p2)) {
      if (sel.via) {
        char msg[400];
        snprintf(msg, sizeof msg,
                 "'%.*s' is selected through a using-declarator, which designates a base class member and not a subobject, and its class is an ambiguous base class of the class it is named in ([expr.ref]/9, [namespace.udecl]/15)",
                 (int)n.n, n.p);
        return done(err(msg));
      }
      return done(named("'", "' is a member of an ambiguous base class of the class it is named in"));
    }
    oe = toBase(desig, p2, toBase(oc, p1, oe));
    if (!args()) return done(false);
    u32 e = un(TK::MCall, oe);
    prog.exprs[e].cls = cls;
    prog.exprs[e].fn = m.fn;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = vs.n;
    // [expr.call]/2: a call of a virtual function is a virtual call unless the id-expression is a
    // qualified-id ([class.virtual]/16), `E.C::f()` or `C::f()`, the latter `(*this).C::f()` in a
    // member function ([class.mfct.non.static]/2)
    if (m.virt && !qualified) {
      prog.exprs[e].vcall = pre ? 2 : 1;
      prog.exprs[e].vcls = oc;
    }
    for (u32 i = 0; i < vs.n; i++) prog.args.push(vs[i]);
    result(e);
    return done(true);
  }
  // S61: the type the type-name `n` of a member-qualified destructor name denotes by the search in the scope of class `c`
  // (types only, at the point), the class's own injected-class-name first, and whether it is accessible. Mirrors
  // Env.dtorClassLookup.
  bool dtorClassLookup(ClassId c, Str n, TypeId& t, bool& acc) {
    if (!lk) return false;
    lookup::Found o = lk->classifyAt(point, access.p, access.n, lookup::Lookup::Own, n, c);
    if (o.injected) { t = types.classT(c); acc = true; return true; }
    lookup::Found f = lk->classifyAt(point, access.p, access.n, lookup::Lookup::MemberTypes, n, c);
    if (f.kind != lookup::Found::Type || f.ambiguous) return false;
    t = f.ty;
    acc = lk->memberAccessibleAt(point, access.p, access.n, c, n, true);
    return true;
  }
  // S61: a scalar type (scalarTy in Elab.lean).
  bool scalarTy(TypeId t) const {
    switch (types[t].kind) {
      case TyKind::Basic: return types[t].basic != Basic::Void;
      case TyKind::Enum: case TyKind::Ptr: case TyKind::MemPtr: return true;
      default: return false;
    }
  }
  // S61: a call with no arguments whose postfix-expression is the destructor name `f` (EKind::DtorName) of the object
  // `obj`: [basic.lookup.qual.general]/4, [expr.ref]/4, /5, [class.dtor]/14, /16, [expr.call]/2, /4. Mirrors Env.dtorCallOf.
  bool dtorCallOf(R obj, const Expr& f, R& out) {
    TypeId ty = obj.ty;
    TypeId ctx = f.hasQ ? f.ty : ty;
    Str n = f.member;
    char msg[400];
    bool hasC = false;
    TypeId inClass = 0;
    if (f.dtorMq && isClass(ty)) {
      ClassId c = types[ty].cls;
      if (!accessOk(c)) return err(incompleteAccess());   // [expr.ref]/5
      bool acc;
      if (dtorClassLookup(c, n, inClass, acc)) {
        if (!acc) {
          snprintf(msg, sizeof msg, "'%.*s' is a private or protected member", (int)n.n, n.p);
          return err(msg);
        }
        hasC = true;
      }
    }
    if (!f.hasF && !hasC) {
      snprintf(msg, sizeof msg, "no type named '%.*s' is found for the destructor name '~%.*s' ([basic.lookup.qual.general]/4)", (int)n.n, n.p, (int)n.n, n.p);
      return err(msg);
    }
    if (!((f.hasF && f.dtorF == ctx) || (hasC && inClass == ctx))) {
      snprintf(msg, sizeof msg, "the type-name '%.*s' after '~' does not denote the type of its lookup context, the object expression's or the one the nested-name-specifier nominates ([basic.lookup.qual.general]/4)", (int)n.n, n.p);
      return err(msg);
    }
    TypeId voidTy = types.basic(Basic::Void);
    if (isClass(ty)) {
      ClassId oc = types[ty].cls;
      if (!accessOk(oc)) return err(incompleteAccess());   // [expr.ref]/5
      if (!isClass(ctx)) {
        snprintf(msg, sizeof msg, "the destructor name '~%.*s' names the pseudo-destructor of a scalar type, which is not a member of the object expression's class ([expr.ref]/5)", (int)n.n, n.p);
        return err(msg);
      }
      ClassId dc = types[ctx].cls;
      if (!reaches(oc, dc)) {
        snprintf(msg, sizeof msg, "'~%.*s' is not a member of the object's class ([class.dtor]/16, [class.access.base]/6)", (int)n.n, n.p);
        return err(msg);
      }
      const ClassInfo* ci = classById(dc);
      if (!ci) return err("the destructor of an incomplete class is called");
      if (ci->dtorDeleted)
        return err(withReason("the destructor called is deleted ([class.dtor]/14, [dcl.fct.def.delete]/2)", ci->dtorDelHas, ci->dtorDelFrom, ci->dtorDelN));
      if (!memberOk(dc, ci->dtorAccess, dc, oc))
        return err("the destructor called is private or protected ([class.dtor]/14, [class.access.base]/5, [class.protected]/1)");
      u32 oe = obj.e;
      if (!obj.lvalue && !obj.xv) {
        if (!dtorCheck(obj.ty)) return false;   // [class.temporary]/1
        oe = tempOf(obj.c, obj.ty, obj.e);
      }
      BasePath p;
      if (!pathOf(oc, dc, p)) {
        snprintf(msg, sizeof msg, "the class '~%.*s' is named in is an ambiguous base class of the object's class", (int)n.n, n.p);
        return err(msg);
      }
      u32 e = un(TK::DtorCall, toBase(oc, p, oe));
      prog.exprs[e].cls = dc;
      prog.exprs[e].fn = ci->dtor;
      if (ci->dtorVirtual && !f.hasQ) {
        prog.exprs[e].vcall = 2;
        prog.exprs[e].vcls = oc;
      }
      out = R{e, voidTy, false, false, false};
      return true;
    }
    if (!scalarTy(ty)) {
      snprintf(msg, sizeof msg, "the object expression of the destructor name '~%.*s' is neither of scalar nor of class type ([expr.ref]/4, /5)", (int)n.n, n.p);
      return err(msg);
    }
    if (ctx != ty) {
      snprintf(msg, sizeof msg, "'~%.*s' does not name the pseudo-destructor of the object expression's type ([expr.ref]/4)", (int)n.n, n.p);
      return err(msg);
    }
    u32 e = un(TK::PseudoDtor, obj.e);
    prog.exprs[e].flag = obj.lvalue || obj.xv;
    prog.exprs[e].value = ty;
    out = R{e, voidTy, false, false, false};
    return true;
  }
  // A call of the member function `n` by a class member access of the object `obj` ([expr.ref]),
  // looked up in class `desig` (the object's class unless a nested-name-specifier names a base
  // class of it).
  bool accessCall(R obj, Str n, u32 argsFrom, u32 argsN, R& out, ClassId desig = ClassId{}) {
    bool qualified = desig.v != NONE;
    if (!isClass(obj.ty)) return err("the operand of '.' or '->' does not have class type");
    // [expr.ref]/5: the class is complete, or the call appears in its definition
    if (!accessOk(types[obj.ty].cls)) return err(incompleteAccess());
    ClassId id = types[obj.ty].cls;
    if (desig.v == NONE) desig = id;
    if (!reaches(id, desig)) return err("the name is not a member of the object's class");
    MemberFound mf;
    bool found;
    if (!memberLookup(desig, n, mf, found)) return false;
    if (!found) return err(noMember(desig));
    // S92: a data member of pointer to function or reference to function type, called through
    if (mf.hasEnt && !mf.ent.method) {
      const Type& vt = types[mf.ent.ty];
      if ((vt.kind == TyKind::Ptr || vt.kind == TyKind::Ref) && types[vt.inner].kind == TyKind::Func) {
        R rf;
        if (!memberAccess(obj, n, rf, qualified ? desig : ClassId{})) return false;
        return callThrough(rf, argsFrom, argsN, out);
      }
    }
    Vec<Cand> ms;
    if (!candidates(mf.decl, foundIds.p + mf.setFrom, mf.setN, mf.f.homesN ? &mf.f.home(0) : (const lookup::HomeRec*)nullptr,
                    mf.f.homesN, ms)) {
      free(ms.p);
      return err("no member of that name");
    }
    return memberCall(ms, n, desig, &obj, id, true, qualified, argsFrom, argsN, out);
  }

  // An expression ([expr]). A prvalue of class type, where it is evaluated, initializes an object
  // whose destructor is potentially invoked here ([class.dtor]/14): a variable, a temporary, a
  // parameter, a result object or a subobject, destroyed in the context of its construction. In an
  // unevaluated operand a temporary that is materialized counts too ([class.temporary]/1), one that
  // is not does not exist. Mirrors elabExpr and elabExprCore.
  bool expr(u32 id, R& out) {
    if (++depth > 100000) return err("expression too deeply nested");
    // an expression initializes no base class subobject
    ClassId sb = subBase, sd = subDerived;
    subBase = subDerived = ClassId{};
    bool good = exprBody(id, out);
    subBase = sb;
    subDerived = sd;
    depth--;
    if (good && isClass(out.ty) && !out.lvalue && !out.xv && !unevaluated && !dtorCheck(out.ty)) return false;
    return good;
  }

  bool exprBody(u32 id, R& out) {
    const Expr x = ast.exprs[id];
    switch (x.kind) {
      case EKind::Int: {
        const lex::IntLit& l = toks[x.tok].intLit;
        if (l.type == IntType::Int128) return err("128-bit literals are not in the reference yet");
        static const Basic map[] = {Basic::Int, Basic::UInt, Basic::Long, Basic::ULong, Basic::LLong, Basic::ULLong};
        Basic b = map[static_cast<u32>(l.type)];
        out = prInt(b, intLit(b, convertBits(t, b, l.value.low64())));
        out.zeroLit = l.value.isZero();
        return true;
      }
      case EKind::Bool: out = prInt(Basic::Bool, intLit(Basic::Bool, x.boolean)); return true;
      case EKind::Char: {
        const lex::CharLit& c = toks[x.tok].charLit;
        Basic b = c.multi ? Basic::Int
                  : c.kind == lex::CharKind::Ordinary ? Basic::Char
                  : c.kind == lex::CharKind::Wide ? Basic::WChar
                  : c.kind == lex::CharKind::Utf8 ? Basic::Char8
                  : c.kind == lex::CharKind::Utf16 ? Basic::Char16 : Basic::Char32;
        out = prInt(b, intLit(b, static_cast<u64>(c.value)));
        return true;
      }
      case EKind::Nullptr: out = R{mk(TK::NullPtr), types.basic(Basic::NullptrT), false, false, false}; return true;
      case EKind::Float: {
        const lex::FloatLit& l = toks[x.tok].floatLit;
        Basic b = l.kind == lex::FloatKind::Float ? Basic::Float
                  : l.kind == lex::FloatKind::Double ? Basic::Double : Basic::LongDouble;
        FloatFormat f = formatOf(t, b);
        // [lex.fcon]/4: the value rounded to nearest, ties to even (MODEL.md section 13); a
        // value out of range reaches here only in a dialect that makes it an infinity
        u64 bits;
        if (!lex::roundFloat(f, l.num, l.den, bits)) bits = f.infBits();
        u32 e = mk(TK::FloatLit);
        prog.exprs[e].basic = b;
        prog.exprs[e].value = bits;
        out = prInt(b, e);
        return true;
      }
      case EKind::String: {
        // [expr.prim.literal]/1: a string-literal is an lvalue; [lex.string]/1: array of n const T
        const lex::StrLit& s = toks[x.tok].strLit;
        Basic b = s.kind == lex::CharKind::Ordinary ? Basic::Char
                  : s.kind == lex::CharKind::Wide ? Basic::WChar
                  : s.kind == lex::CharKind::Utf8 ? Basic::Char8
                  : s.kind == lex::CharKind::Utf16 ? Basic::Char16 : Basic::Char32;
        u32 e = mk(TK::StrLit);
        prog.exprs[e].basic = b;
        prog.exprs[e].argsFrom = prog.units.n;
        prog.exprs[e].argsN = s.units.n;
        for (u32 i = 0; i < s.units.n; i++) prog.units.push(s.units[i]);
        out = R{e, types.array(true, types.basic(b), s.units.n), true, true, false};
        return true;
      }
      case EKind::This:
        // [expr.prim.this]/4: in a member function of X, a prvalue of type "pointer to cv X";
        // /6: nowhere else
        if (!hasThis) return err("'this' outside a member function");
        out = R{mk(TK::ThisPtr), types.ptr(thisConst, types.classT(thisCls)), false, false, false};
        return true;
      case EKind::Ident: {
        if (ambiguousRef(x.ref)) return ambiguousRefErr(x.op);
        // bound to the declaration lookup found (MODEL.md 14)
        VarInfo bv;
        if (bound(x.ref, bv)) {
          const VarInfo* v = &bv;
          if (v->isType) return err("the name is a type");
          // a static member or an enumerator of a base class, designated in the class in whose
          // scope it was found ([class.access.base]/5)
          if (v->viaCls.v != NONE && v->memberOf.v == NONE) {
            const Ref& rr = ast.refs[x.ref];
            u32 bid = NONE;
            for (u32 i = 0; i < rr.n && bid == NONE; i++)
              if (entity(ast.ids[rr.from + i])) bid = ast.ids[rr.from + i];
            u32 hf, hn;
            homesOf(rr.homesN ? &ast.homes[rr.homesFrom] : (const RefHome*)nullptr, rr.homesN, bid, v->viaDecl, v->acc, hf, hn);
            if (!memberOkIn(hf, hn, v->viaCls, ClassId{})) return err("the member is private or protected");
          }
          if (v->memberOf.v != NONE) {
            // [expr.prim.id.general]/2: a non-static member of a class C named where the current
            // class is C or a class derived from it is transformed into the member access (*this).n
            if (hasThis && reaches(thisCls, v->memberOf)) {
              if (v->method) return err("a member function is not called");   // [expr.ref]/8
              return memberAccess(thisObject(), x.op, out);
            }
            // /4: otherwise only a data member in an unevaluated operand, where only its type counts
            if (v->method || !unevaluated) return err("a non-static member is named without an object");
            if (types[v->ty].kind == TyKind::Ref) out = R{intLit(Basic::Int, 0), types[v->ty].inner, true, types[v->ty].c, false};
            else out = R{intLit(Basic::Int, 0), v->ty, true, v->c, false};
            if (types[v->ty].kind != TyKind::Ref) out.bit = v->bit;
            return true;
          }
          // [basic.def.odr]/10: a variable of an enclosing function is not odr-usable in a
          // member function of a local class
          if (!v->global && !v->isEnumerator && v->level != level && !unevaluated) {
            for (u32 i = 0; i < consts.n; i++)
              if (consts[i].id == v->var) return err("naming a constant of an enclosing function is not in the reference yet");
            // [dcl.fct.default]/9: a parameter appears in a default argument only unevaluated
            if (inDefaultArg) return err("a parameter is named in a default argument");
            return err("a local variable of an enclosing function is not odr-usable here");
          }
          if (v->isEnumerator) {
            const EnumInfo* i = enumOf(v->ty);
            out = R{intLit(i ? i->underlying : basicOf(v->ty), v->value), v->ty, false, false, false};
            return true;
          }
          if (v->var.v == NONE) return err("internal: a name that names no variable");
          u32 e = mk(TK::Var);
          prog.exprs[e].obj = Obj::ofVar(v->var);
          prog.exprs[e].flag = v->global;
          if (v->anonUnion.v != NONE) {
            // a member of an anonymous union variable ([class.union.anon]/1)
            u32 m = un(TK::Member, e);
            prog.exprs[m].cls = v->anonUnion;
            prog.exprs[m].value2 = v->anonIdx;
            out = R{m, v->ty, true, v->c, false};
            out.bit = v->bit;
            return true;
          }
          out = R{e, v->ty, true, v->c, false};
          // [expr.type]/1: the expression has the referenced type and designates the referent
          if (types[v->ty].kind == TyKind::Ref)
            out = R{refDesig(types[v->ty].inner, typed(un(TK::Load, e), types.ptr(types[v->ty].c, types[v->ty].inner))),
                    types[v->ty].inner, true, types[v->ty].c, false};
          return true;
        }
        // S92, [expr.prim.id.unqual]/3: a name of a function that is not a member, an lvalue of its function type; of two or
        // more, with no target, ill-formed ([over.over]/2, /5)
        if (foundFunction(x.ref)) {
          Vec<u32> fs;
          fnsNamed(x.ref, fs);
          u32 n = fs.n, f0 = n ? fs[0] : NONE;
          free(fs.p);
          if (n == 1) return fnDesignator(f0, out);
          if (n >= 2) return err("the overload set is named with no target type, and more than one function is selected ([over.over]/2, /5)");
        }
        return err("name was not declared");
      }
      case EKind::Qual: {
        // [expr.prim.id.qual]: an enumerator named through its enumeration
        const EnumInfo* i = enumOf(x.ty);
        if (!i) return err("the enumeration is not complete here");
        for (u32 k = 0; k < i->es.n; k++)
          if (i->es[k].name == x.member) {
            out = R{intLit(i->underlying, i->es[k].v), x.ty, false, false, false};
            return true;
          }
        return err("the enumeration has no such enumerator");
      }
      case EKind::Comma: {
        R a, b;
        if (!expr(x.a, a) || !expr(x.b, b)) return false;
        out = b;
        // [expr.comma]/1: the left expression is a discarded-value expression
        out.e = bin(TK::Comma, discard(a), b.e);
        out.zeroLit = false;
        return true;
      }
      case EKind::Unary: {
        R r;
        Str op = x.op;
        const Expr& operand = ast.exprs[x.a];
        // [expr.unary.op]/3, /4: `&C::m`, not parenthesized, is a pointer to member of class C
        // of the member's type
        bool ptrToMember = op == Str("&") && operand.kind == EKind::MemberName && !operand.boolean;
        // the class of which the member is a member ([class.member.lookup]): the lookup set of the
        // name in the class the nested-name-specifier nominates ([class.qual]/1). [expr.unary.op]/3
        // asks for no complete class, so it is formed also in the definition of the class, from the
        // member's entity, bound at its point of declaration
        MemberFound pm;
        ClassId nn = types[operand.ty].cls;
        if (ptrToMember) {
          if (!accessOk(nn)) return err("the class is incomplete here");
          bool found;
          if (!memberLookup(nn, operand.member, pm, found)) return false;
          if (!found) return err(noMember(nn));
          // for a static member it is a pointer to the variable
          if (pm.hasEnt && pm.ent.global) ptrToMember = false;
          // S92: for a static member function, a pointer to the function ([expr.unary.op]/3)
          if (pm.method()) {
            R fr;
            int k = staticFnDesig(pm, nn, fr);
            if (k == 2) return false;
            if (k == 1) {
              out = addrOfFn(fr);
              return true;
            }
          }
        }
        if (ptrToMember) {
          const VarInfo& v = pm.ent;
          u32 k = pm.hasEnt ? v.field : NONE;
          if (k == NONE) {
            if (pm.method()) return err("a pointer to member function is not in the reference yet");
            return err("no member of that name");
          }
          // [class.access.base]/5; [class.protected]/1: for a protected member the
          // nested-name-specifier designates a class through which access is granted
          if (!memberOkIn(pm.homesFrom, pm.homesN, nn, nn)) return err("the member is private or protected");
          if (v.bit != NONE) return err("a pointer to a bit-field member");   // [expr.unary.op]/3
          if (types[v.ty].kind == TyKind::Ref) return err("a pointer to a member of reference type");  // [dcl.mptr]/4
          // [expr.unary.op]/3: of the class of which m is a member
          // a member of an anonymous union member k is a direct member of the class
          // ([class.mem.general]/3), its member fieldIn, with the access of that member's
          // member-declaration ([class.union.anon]/1): the value selects the path [k, fieldIn]
          Path mp = Path().with(k);
          if (v.fieldIn != NONE) mp = mp.with(v.fieldIn);
          r = R{memPtrTo(pm.decl, mp), types.memPtr(pm.decl, !isArray(v.ty) && v.c, v.ty), false, false, false};
        } else if (!expr(x.a, r)) {
          return false;
        }
        if (op == Str("+") || op == Str("-")) {
          // [expr.unary.op]/7: the operand of unary + may be a prvalue of pointer type, after the array-to-pointer
          // conversion, and the result is its value (S53: before, called ill-formed)
          if (op == Str("+")) {
            R pr = rvalue(r);
            if (isPtr(pr.ty)) {
              out = pr;
              return true;
            }
          }
          // [expr.unary.op]/7, /8: integral promotion of an integral or enumeration operand
          u32 v;
          Basic b;
          if (!asArith(r, v, b)) return false;
          if (isFloating(b)) {
            out = prInt(b, op == Str("-") ? unB(TK::FNeg, b, v) : v);
            return true;
          }
          Basic p = promote(t, b);
          v = toInt(p, b, v);
          out = prInt(p, op == Str("-") ? unB(TK::Neg, p, v) : v);
          return true;
        }
        if (op == Str("~")) {
          u32 v;
          Basic b;
          if (!asInt(r, v, b)) return false;
          Basic p = promote(t, b);
          out = prInt(p, unB(TK::BitNot, p, toInt(p, b, v)));
          return true;
        }
        if (op == Str("!")) {
          u32 c;
          if (!toBool(r, c)) return false;
          out = prInt(Basic::Bool, un(TK::LogNot, c));
          return true;
        }
        if (op == Str("*")) {
          r = rvalue(r);
          if (!isPtr(r.ty)) return err("indirection requires a pointer");
          // S92, [expr.unary.op]/1: through a pointer to function, the function lvalue, the same pointer in the tree
          if (types[types[r.ty].inner].kind == TyKind::Func) {
            out = R{r.e, types[r.ty].inner, true, false, false};
            return true;
          }
          if (types.isBasic(types[r.ty].inner, Basic::Void)) return err("cannot dereference a pointer to void");
          out = R{un(TK::Deref, r.e), types[r.ty].inner, true, types[r.ty].c, false};
          return true;
        }
        if (op == Str("&")) {
          if (ptrToMember) {
            out = r;
            return true;
          }
          // S92, [expr.unary.op]/3: of a function lvalue, a pointer to the function
          if (types[r.ty].kind == TyKind::Func && r.lvalue) {
            out = addrOfFn(r);
            return true;
          }
          if (r.xv) return err("cannot take the address of an xvalue ([expr.unary.op]/3: the operand of '&' shall be an lvalue)");
          if (!r.lvalue) return err("cannot take the address of an rvalue");
          if (r.bit != NONE) return err("the address of a bit-field");   // [expr.unary.op]/3, [class.bit]/3
          out = R{un(TK::Addr, r.e), types.ptr(r.c, r.ty), false, false, false};
          return true;
        }
        if (op == Str("++") || op == Str("--")) return incDec(r, op == Str("++"), true, out);
        return err("this operator is not in the reference yet");
      }
      case EKind::Postfix: {
        R r;
        if (!expr(x.a, r)) return false;
        return incDec(r, x.op == Str("++"), false, out);
      }
      case EKind::Binary: {
        R a, b;
        if (!expr(x.a, a) || !expr(x.b, b)) return false;
        if (x.op == Str(".*") || x.op == Str("->*")) {
          R obj = a;
          R mp = rvalue(b);
          if (x.op == Str("->*")) {
            // [expr.mptr.oper]/3: E1->*E2 is (*(E1)).*E2
            R p = rvalue(a);
            if (!isPtr(p.ty)) return err("the left operand of '->*' is not a pointer");
            obj = R{un(TK::Deref, p.e), types[p.ty].inner, true, types[p.ty].c, false};
          }
          if (!isClass(obj.ty) || types[mp.ty].kind != TyKind::MemPtr) return err("invalid operands to a pointer-to-member operator");
          if (!clsOf(obj.ty)) return err("the class is incomplete here");
          // [expr.mptr.oper]/2, /3: the object is of class y or of a class of which y is an
          // accessible base class
          ClassId ox = types[obj.ty].cls, oy = types[mp.ty].cls;
          if (!reaches(ox, oy)) return err("the pointer to member is of another class");
          BasePath hops;
          if (!pathOf(ox, oy, hops)) return err("the class of the pointer to member is an ambiguous base class");
          if (!baseOk(oy, ox)) return err("the class of the pointer to member is an inaccessible base class");
          // [expr.mptr.oper]/2, /6: the object expression is a glvalue, a prvalue being
          // materialized; the result is an lvalue if it is one and an xvalue otherwise
          u32 oe = obj.e;
          bool xv = obj.xv;
          if (!obj.lvalue && !obj.xv) {
            oe = tempOf(obj.c, obj.ty, obj.e);
            xv = true;
          }
          oe = toBase(ox, hops, oe);
          u32 e = bin(TK::MemAccess, oe, mp.e);
          prog.exprs[e].cls = oy;
          TypeId mt = types[mp.ty].inner;
          // [expr.mptr.oper]/5: the qualifications combine as for E1.E2
          bool c = obj.c || types[mp.ty].c;
          if (isArray(mt)) out = R{e, c ? constArray(mt) : mt, !xv, false, false};
          else out = R{e, mt, !xv, c, false};
          out.xv = xv;
          return true;
        }
        if (x.op == Str("&&") || x.op == Str("||")) {
          u32 ca, cb;
          if (!toBool(a, ca) || !toBool(b, cb)) return false;
          out = prInt(Basic::Bool, bin(x.op == Str("&&") ? TK::LogAnd : TK::LogOr, ca, cb));
          return true;
        }
        if (x.op == Str("<=>")) return err("'<=>' is not in the reference yet");
        // [expr.eq]/1, /2, [expr.rel]/1, /2 (S54): two operands of array type are not converted to pointers
        {
          bool eq = x.op == Str("==") || x.op == Str("!=");
          bool rel = x.op == Str("<") || x.op == Str(">") || x.op == Str("<=") || x.op == Str(">=");
          if ((eq || rel) && isArray(a.ty) && isArray(b.ty))
            return err(eq ? "two operands of array type to an equality operator are not converted to pointers, and arrays are not scalar ([expr.eq]/1, /2)"
                          : "two operands of array type to a relational operator are not converted to pointers, and arrays are not scalar ([expr.rel]/1, /2)");
        }
        // [over.match.oper]/3: `x == y` and `x != y` have the member candidates `operator==` of either
        // operand's class, reversed or rewritten (/3.4); only the implementation's `type_info` declares
        // one (component 12)
        if ((x.op == Str("==") || x.op == Str("!=")) && (hasOperatorEq(a.ty) || hasOperatorEq(b.ty)))
          return eqOperator(x.op == Str("!="), a, b, out);
        return binaryOp(x.op, a, b, out);
      }
      case EKind::Assign: {
        R l, r;
        if (!expr(x.a, l)) return false;
        if (isClass(l.ty)) {
          // [over.match.oper]/2, [over.assign]: for an operand of class type `x = y` is
          // `x.operator=(y)`, and there is no compound assignment operator in the subset
          if (!(x.op == Str("="))) return err("invalid operands to a compound assignment");
          // [over.match.oper]/3: in the definition of the class, a class currently being defined, the
          // member candidates are those a search in its scope finds; assignment operators have no
          // records before the closing brace (MODEL.md 14, [I])
          if (beingDefined(types[l.ty].cls)) return err("an assignment to an object of a class in its definition is not in the reference yet");
          const ClassInfo* found = clsOf(l.ty);
          if (!found) return err("the class is incomplete here");
          const ClassInfo c = *found;
          const char* bad;
          u32 chosen;
          if (ast.exprs[x.b].kind == EKind::Braced) {
            // [expr.assign]/8: the list initializes the parameter of the operator function, its
            // sequence a list-initialization sequence ([over.ics.list])
            ArgList al{*this, ast.exprs[x.b].a};
            if (!selectAssign(c, l, al, chosen, out, bad)) return false;
          } else {
            if (!expr(x.b, r)) return false;
            ArgR ar{*this, r};
            if (!selectAssign(c, l, ar, chosen, out, bad)) return false;
          }
          return bad ? err(bad) : true;
        }
        if (!modifiable(l)) return false;
        if (ast.exprs[x.b].kind == EKind::Braced) {
          // [expr.assign]/8: `x = {v}` is `x = t` with `T t = {v}` for a scalar; for a class
          // the list initializes the parameter of the copy assignment operator
          if (!(x.op == Str("="))) return err("a braced-init-list after a compound assignment is not in the reference yet");
          u32 v;
          if (!listValue(l.ty, ast.exprs[x.b].a, dialect.assignListDirect && isScalarTy(l.ty), v)) return false;
          out = R{typed(bin(TK::Assign, activateL(l.e), v), l.ty), l.ty, true, l.c, false};
          out.bit = l.bit;
          return true;
        }
        // S92: the left side is the target of a right operand designating an overload set ([over.over]/1)
        if (!(x.op == Str("=") ? exprFor(l.ty, x.b, r) : expr(x.b, r))) return false;
        if (x.op == Str("=")) {
          u32 v;
          if (!convertTo(l.ty, r, v)) return false;
          // [expr.assign]/1: the result is a bit-field if the left operand is one
          out = R{typed(bin(TK::Assign, activateL(l.e), v), l.ty), l.ty, true, l.c, false};
          out.bit = l.bit;
          return true;
        }
        // [expr.assign]/6: E1 op= E2 is E1 = E1 op E2, with E1 evaluated once
        R oldR{mk(TK::Old), l.ty, false, false, false};
        oldR.bit = l.bit;
        R rr = rvalue(r);
        R rhsR{mk(TK::Rhs), rr.ty, false, false, false};
        R nv;
        if (!binaryOp(Str(x.op.p, x.op.n - 1), oldR, rhsR, nv)) return false;
        u32 conv;
        if (!convertTo(l.ty, nv, conv)) return false;
        u32 e = typed(mk(TK::Compound), l.ty);
        prog.exprs[e].a = l.e;
        prog.exprs[e].b = rr.e;
        prog.exprs[e].c = conv;
        out = R{e, l.ty, true, l.c, false};
        out.bit = l.bit;
        return true;
      }
      case EKind::Cond: {
        R c, a, b;
        u32 cc;
        if (!expr(x.a, c) || !toBool(c, cc) || !expr(x.b, a) || !expr(x.c, b)) return false;
        auto node = [&](bool lv, u32 ea, u32 eb) {
          u32 e = mk(TK::Cond);
          prog.exprs[e].flag = lv;
          prog.exprs[e].a = cc;
          prog.exprs[e].b = ea;
          prog.exprs[e].c = eb;
          return e;
        };
        // [expr.cond]/2: an operand of type void: the other is a throw-expression (possibly
        // parenthesized; the parser keeps no parentheses), and the result has the type and value category
        // of the other, and is a bit-field if it is one; or both have type void, which gives a prvalue of
        // type void, both throw-expressions included (its note)
        if (types.isBasic(a.ty, Basic::Void) || types.isBasic(b.ty, Basic::Void)) {
          bool ta = ast.exprs[x.b].kind == EKind::Throw, tb = ast.exprs[x.c].kind == EKind::Throw;
          if (ta && tb) {
            out = R{node(false, a.e, b.e), types.basic(Basic::Void), false, false, false};
            return true;
          }
          if (ta || tb) {
            R o = ta ? b : a;
            // S92: a function lvalue is the pointer in the tree, evaluated as a prvalue
            o.e = node((o.lvalue || o.xv) && types[o.ty].kind != TyKind::Func, a.e, b.e);
            o.zeroLit = false;
            out = o;
            return true;
          }
          // [I] two operands of type void neither of which is a throw-expression (MODEL.md 14)
          if (types.isBasic(a.ty, Basic::Void) && types.isBasic(b.ty, Basic::Void))
            return err("a conditional expression of type void is not in the reference yet");
          return err("one operand of '?:' has type void");
        }
        // [expr.cond]/4: operands of different types, one of class type, are converted to each
        // other's type where exactly one implicit conversion sequence can be formed
        if ((isClass(a.ty) || isClass(b.ty)) && (a.ty != b.ty || a.c != b.c)) {
          CondConv ka, kb;
          if (!condConv(a, b, ka) || !condConv(b, a, kb)) return false;
          if (ka.formed && kb.formed) return err("each operand of '?:' converts to the type of the other");
          if ((ka.formed && ka.ambiguous) || (kb.formed && kb.ambiguous))
            return err("the conversion of an operand of '?:' is ambiguous");   // [over.best.ics.general]/12
          if (ka.formed) {
            R na;
            if (!condApply(ka, a, b, na)) return false;
            a = na;
          } else if (kb.formed) {
            R nb;
            if (!condApply(kb, b, a, nb)) return false;
            b = nb;
          }
        }
        // [expr.cond]/5: xvalues of the same class type give an xvalue
        if (a.xv && b.xv && isClass(a.ty) && a.ty == b.ty && a.c == b.c) {
          out = R{node(true, a.e, b.e), a.ty, false, a.c, false};
          out.xv = true;
          return true;
        }
        // [expr.cond]/5: lvalues of the same type give an lvalue, and xvalues of the same non-class type an
        // xvalue ("glvalues of the same value category and the same type", before S43 a prvalue, a bug); /4.1,
        // /4.2: when only one is const, only the other converts to a reference to it
        // S92, [expr.cond]/5: two function lvalues of one type give a function lvalue, the pointer the operand evaluated gives
        if (types[a.ty].kind == TyKind::Func && a.lvalue && b.lvalue && a.ty == b.ty) {
          out = R{node(false, a.e, b.e), a.ty, true, false, false};
          return true;
        }
        if (condGlvalue(isClass(a.ty), a, b)) {
          out = R{node(true, a.e, b.e), a.ty, a.lvalue, a.c || b.c, false};
          out.xv = a.xv;
          // [expr.cond]/5: the result is a bit-field if an operand is one; for the promotion of
          // the value read from it, of the larger width, one that is not a bit-field counting
          // with the width of its type (MODEL.md section 14)
          if (a.bit != NONE || b.bit != NONE) {
            auto full = [&](const R& x) -> u32 {
              if (types[x.ty].kind == TyKind::Basic) return bitsOf(t, basicOf(x.ty));
              const EnumInfo* ei = enumOf(x.ty);
              return ei ? bitsOf(t, ei->underlying) : 0;
            };
            u32 wa = a.bit != NONE ? a.bit : full(a), wb = b.bit != NONE ? b.bit : full(b);
            out.bit = wa > wb ? wa : wb;
          }
          return true;
        }
        R pa = rvalue(a), pb = rvalue(b);
        // [expr.cond]/6: a prvalue; operands of different types, one of class type, would need
        // overload resolution among built-in candidates, of which none takes a class ([over.built]);
        // /7: operands of the same class type give a prvalue of that type
        if (isClass(pa.ty) || isClass(pb.ty)) {
          if (pa.ty != pb.ty || a.c != b.c) return err("incompatible operands to '?:'");
          // the result object is copy-initialized from the operand evaluated, a glvalue by the
          // constructor overload resolution selects ([dcl.init.general]/16.6)
          u32 ea, eb;
          if (!copyFrom(types[pa.ty].cls, a, false, ea) || !copyFrom(types[pa.ty].cls, b, false, eb)) return false;
          out = R{node(false, ea, eb), pa.ty, false, a.c, false};
          return true;
        }
        // operands of the same enumeration type give that type; otherwise the usual
        // arithmetic conversions, which reject two different enumerations ([expr.cond]/7)
        if (enumOf(pa.ty) && enumOf(pb.ty)) {
          if (pa.ty == pb.ty) {
            out = R{node(false, pa.e, pb.e), pa.ty, false, false, false};
            return true;
          }
          if (!mixedEnums(enumOf(pa.ty), enumOf(pb.ty))) return err("operands of different enumeration types to '?:'");
        }
        if (enumAndFloat(pa.ty, pb.ty)) return err("operands of enumeration and floating-point type to '?:'");
        // [expr.cond]/7.1: operands of the same arithmetic type give a prvalue of that type, copy-initialized
        // from the operand selected (S72; before, /7.2's usual arithmetic conversions promoted two operands
        // of a type that promotes: `b ? c : (unsigned char)1` was an int)
        if (pa.ty == pb.ty && types[pa.ty].kind == TyKind::Basic && isArith(basicOf(pa.ty))) {
          out = R{node(false, pa.e, pb.e), pa.ty, false, false, false};
          return true;
        }
        pa = promoteEnum(bitPromote(pa));
        pb = promoteEnum(bitPromote(pb));
        bool ba = types[pa.ty].kind == TyKind::Basic, bb = types[pb.ty].kind == TyKind::Basic;
        if (ba && bb) {
          Basic bx = basicOf(pa.ty), by = basicOf(pb.ty);
          if (isArith(bx) && isArith(by)) {
            // [expr.cond]/7: the usual arithmetic conversions
            Basic ct = usualArithAll(t, bx, by);
            out = prInt(ct, node(false, toArith(ct, bx, pa.e), toArith(ct, by, pb.e)));
            return true;
          }
          if (bx == Basic::NullptrT && by == Basic::NullptrT) {
            out = R{node(false, pa.e, pb.e), pa.ty, false, false, false};
            return true;
          }
          return err("incompatible operands to '?:'");
        }
        if (isPtr(pa.ty) && isPtr(pb.ty)) {
          // [expr.cond]/7.3, [expr.type]/4: the composite pointer type of pointers to a class and to
          // a class derived from it points to the base class
          bool aUp = ptrBaseSteps(pa.ty, pb.ty), bUp = ptrBaseSteps(pb.ty, pa.ty);
          if (aUp || bUp) {
            const R& d = aUp ? pa : pb;
            const R& b = aUp ? pb : pa;
            BasePath n;
            if (!basePath(types[types[d.ty].inner].cls, types[types[b.ty].inner].cls, n)) return false;
            if (!baseOk(types[types[b.ty].inner].cls, types[types[d.ty].inner].cls)) return err("the base class is inaccessible here");
            u32 de = upcast(d.ty, n, d.e);
            TypeId ct = types.ptr(types[pa.ty].c || types[pb.ty].c, types[b.ty].inner);
            out = R{aUp ? node(false, de, pb.e) : node(false, pa.e, de), ct, false, false, false};
            return true;
          }
          // [expr.type]/4.6: similar pointer types have a composite pointer type, cv-combined
          if (types[pa.ty].inner != types[pb.ty].inner && overload::similar(types, types[pa.ty].inner, types[pb.ty].inner))
            return err("the composite pointer type of similar pointer types is not in the reference yet");
          if (types[pa.ty].inner != types[pb.ty].inner) return err("incompatible operands to '?:'");
          out = R{node(false, pa.e, pb.e), types.ptr(types[pa.ty].c || types[pb.ty].c, types[pa.ty].inner), false, false, false};
          return true;
        }
        bool ma = types[pa.ty].kind == TyKind::MemPtr, mb = types[pb.ty].kind == TyKind::MemPtr;
        if (ma && mb) {
          if (pa.ty == pb.ty) {
            out = R{node(false, pa.e, pb.e), pa.ty, false, false, false};
            return true;
          }
          const Type A = types[pa.ty], B = types[pb.ty];
          if (A.inner != B.inner) {
            if (overload::similar(types, A.inner, B.inner))
              return err("the composite pointer type of similar pointer to member types is not in the reference yet");
            return err("incompatible operands to '?:'");
          }
          // [expr.cond]/7.4, [expr.type]/3: the composite pointer type of pointers to members of a class
          // and of a class derived from it is the derived class's ([conv.mem]/2), qualification-combined
          // ([conv.qual]/3)
          bool c = A.c || B.c;
          if (A.cls == B.cls) {
            out = R{node(false, pa.e, pb.e), types.memPtr(A.cls, c, A.inner), false, false, false};
            return true;
          }
          u32 va = pa.e, vb = pb.e;
          ClassId cls;
          if (View(*this).derived(B.cls, A.cls)) {
            if (!memPtrToDerived(B.cls, A.cls, pa.e, false, va)) return false;
            cls = B.cls;
          } else if (View(*this).derived(A.cls, B.cls)) {
            if (!memPtrToDerived(A.cls, B.cls, pb.e, false, vb)) return false;
            cls = A.cls;
          } else {
            return err("incompatible operands to '?:'");
          }
          out = R{node(false, va, vb), types.memPtr(cls, c, A.inner), false, false, false};
          return true;
        }
        if (ma || mb) {
          u32 v;
          if (!convertTo(ma ? pa.ty : pb.ty, ma ? b : a, v)) return false;
          out = R{ma ? node(false, pa.e, v) : node(false, v, pb.e), ma ? pa.ty : pb.ty, false, false, false};
          return true;
        }
        if (isPtr(pa.ty)) {
          u32 vb;
          if (!convertTo(pa.ty, b, vb)) return false;
          out = R{node(false, pa.e, vb), pa.ty, false, false, false};
          return true;
        }
        if (isPtr(pb.ty)) {
          u32 va;
          if (!convertTo(pb.ty, a, va)) return false;
          out = R{node(false, va, pb.e), pb.ty, false, false, false};
          return true;
        }
        return err("incompatible operands to '?:'");
      }
      case EKind::Index: {
        // [expr.sub]/2: E1[E2] is *((E1)+(E2))
        R a, i, sum;
        if (!expr(x.a, a) || !expr(x.b, i) || !binaryOp(Str("+"), a, i, sum)) return false;
        if (!isPtr(sum.ty) || prog.exprs[sum.e].kind != TK::PtrAdd)
          return err("subscript requires a pointer or array and an integer");
        // [expr.sub]/1: the first expression as written is sequenced before the second
        prog.exprs[sum.e].kind = TK::Index;
        prog.exprs[sum.e].flag = !isPtr(rvalue(a).ty);
        out = R{un(TK::Deref, sum.e), types[sum.ty].inner, true, types[sum.ty].c, false};
        // [expr.sub]/2: an xvalue array operand gives an xvalue
        if ((isArray(a.ty) && a.xv) || (isArray(i.ty) && i.xv)) {
          out.lvalue = false;
          out.xv = true;
        }
        return true;
      }
      case EKind::Call: {
        const Expr& f = ast.exprs[x.a];
        // S67: a call of a global allocation or deallocation function by its operator-function-id
        if (f.kind == EKind::AllocFn) return allocFnCall(x, f, out);
        // S61: a call whose postfix-expression is a destructor name ([expr.call]/4, [expr.prim.id.dtor])
        if (f.kind == EKind::DtorName) {
          char msg[320];
          if (x.argsN != 0) {
            snprintf(msg, sizeof msg, "the destructor or pseudo-destructor '~%.*s' is called with arguments ([class.dtor]/1, [expr.ref]/4)", (int)f.member.n, f.member.p);
            return err(msg);
          }
          R obj;
          return object(f.a, f.boolean, obj) && dtorCallOf(obj, f, out);
        }
        // [expr.prim.id.general]/2: a member function named without an object expression, where
        // the current class is the designating class or derived from it, is called for (*this):
        // the class that declares it, the designating class and the lookup set
        ClassId mcls, mdesig;
        const u32* mset = nullptr;
        u32 msetN = 0;
        // where the lookup set was found (Ref.homes, Found.homes)
        const RefHome* rhomes = nullptr;
        u32 rhomesN = 0;
        MemberFound mf;
        bool fromFound = false;
        Str mname = f.kind == EKind::Ident ? f.op : f.member;
        if (f.kind == EKind::Ident) {
          VarInfo v;
          if (bound(f.ref, v) && v.method) {
            mcls = v.memberOf;
            mdesig = v.viaCls.v != NONE ? v.viaCls : mcls;
            mset = ast.ids.p + ast.refs[f.ref].from;
            msetN = ast.refs[f.ref].n;
            rhomes = ast.refs[f.ref].homesN ? &ast.homes[ast.refs[f.ref].homesFrom] : nullptr;
            rhomesN = ast.refs[f.ref].homesN;
          }
        } else if (f.kind == EKind::MemberName && clsOf(f.ty)) {
          if (lookupMember(types[f.ty].cls, f.member, mf) && mf.method()) {
            mcls = mf.decl;
            mdesig = types[f.ty].cls;
            mset = foundIds.p + mf.setFrom;
            msetN = mf.setN;
            fromFound = true;
          }
        } else if (f.kind == EKind::MemberName && beingDefined(types[f.ty].cls)) {
          // `C::f()` in the definition of `C` ([expr.ref]/5): the search from the point finds the
          // members declared before it ([class.member.lookup]/3), and one whose result differs from
          // the complete class's is diagnosed (/6, memberLookup)
          bool found;
          if (!memberLookup(types[f.ty].cls, f.member, mf, found)) return false;
          if (!found) return err(noMember(types[f.ty].cls));
          if (mf.method()) {
            mcls = mf.decl;
            mdesig = types[f.ty].cls;
            mset = foundIds.p + mf.setFrom;
            msetN = mf.setN;
            fromFound = true;
          }
        }
        // S92, [over.match.call.general]/2: the address of an overload set as the postfix-expression: with one function and as
        // many arguments as parameters the call through the pointer, otherwise a stop
        if (f.kind == EKind::Unary && f.op == Str("&") && ast.exprs[f.a].kind == EKind::Ident) {
          Vec<u32> fs;
          fnsNamed(ast.exprs[f.a].ref, fs);
          u32 n = fs.n, f0 = n ? fs[0] : NONE;
          free(fs.p);
          if (n == 1) {
            if (funs[f0].params.n != x.argsN)
              return err("a call of the address of a function with default arguments for the missing arguments ([over.match.call.general]/2) is not in the reference yet");
            R fr;
            if (!fnDesignator(f0, fr)) return false;
            return callThrough(addrOfFn(fr), x.argsFrom, x.argsN, out);
          }
          if (n >= 2) return err("a call of the address of an overload set ([over.match.call.general]/2) is not in the reference yet");
        }
        if (mcls.v != NONE) {
          Vec<Cand> ms;
          bool ok = fromFound ? candidates(mcls, mset, msetN, mf.f.homesN ? &mf.f.home(0) : (const lookup::HomeRec*)nullptr, mf.f.homesN, ms)
                              : candidates(mcls, mset, msetN, rhomes, rhomesN, ms);
          if (!ok) {
            free(ms.p);
            return err(incompleteAccess());  // [expr.ref]/5
          }
          // [over.call.func]/3: the implied object argument is (*this) where the current class is the
          // designating class or derived from it, else a contrived object (in the member-specification
          // outside a complete-class context there is no `this`, [expr.prim.this]/4, /6)
          if (hasThis && reaches(thisCls, mdesig)) {
            R self = thisObject();
            return memberCall(ms, mname, mdesig, &self, thisCls, false, f.kind == EKind::MemberName, x.argsFrom, x.argsN, out);
          }
          return memberCall(ms, mname, mdesig, nullptr, ClassId{}, false, f.kind == EKind::MemberName, x.argsFrom, x.argsN, out);
        }
        if (f.kind == EKind::Member) {
          R obj;
          return object(f.a, f.boolean, obj) && accessCall(obj, f.member, x.argsFrom, x.argsN, out);
        }
        if (f.kind == EKind::MemberQ) {
          R obj;
          return object(f.a, f.boolean, obj) && accessCall(obj, f.member, x.argsFrom, x.argsN, out, types[f.ty].cls);
        }
        // S92: any other postfix-expression, of function type or function pointer type ([expr.call]/1)
        if (f.kind != EKind::Ident) {
          R rf;
          if (!expr(x.a, rf)) return false;
          TypeId pt = rvalue(rf).ty;
          if (types[pt].kind == TyKind::Ptr && types[types[pt].inner].kind == TyKind::Func) return callThrough(rf, x.argsFrom, x.argsN, out);
          return err("a call of something other than a named function or a pointer to function is not in the reference yet");
        }
        if (ambiguousRef(f.ref)) return ambiguousRefErr(f.op);
        VarInfo v;
        if (bound(f.ref, v)) {
          // S92: a variable of pointer to function or reference to function type
          const Type& vt = types[v.ty];
          if ((vt.kind == TyKind::Ptr || vt.kind == TyKind::Ref) && types[vt.inner].kind == TyKind::Func) {
            R rf;
            if (!expr(x.a, rf)) return false;
            return callThrough(rf, x.argsFrom, x.argsN, out);
          }
          return err("the called name is not a function");
        }
        return callFree(f.ref, f.op, x.argsFrom, x.argsN, out);
      }
      // [expr.typeid]/6, /7: the type-id's type, a reference's referenced type, cv-unqualified
      case EKind::TypeidType: {
        ClassId ti;
        if (!typeInfoClass(ti) || !checkTy(x.ty)) return false;
        TypeId t = typeidTy(x.ty);
        // /2: a class type, or a reference to one, is completely defined
        if (isClass(t) && !complete(t)) return err("typeid of an incomplete class type ([expr.typeid]/2)");
        u32 e = mk(TK::TypeInfo);
        prog.exprs[e].value = t;
        out = R{e, types.classT(ti), true, true, false};
        return true;
      }
      case EKind::TypeidExpr: {
        ClassId ti;
        if (!typeInfoClass(ti)) return false;
        // /5: an unevaluated operand, unless /4 finds it a glvalue of a polymorphic class type
        R ru;
        bool saved = unevaluated;
        unevaluated = true;
        bool good = expr(x.a, ru);
        unevaluated = saved;
        if (!good) return false;
        TypeId t = typeidTy(ru.ty);
        if (isClass(t) && !complete(t)) return err("typeid of an expression of an incomplete class type ([expr.typeid]/2)");
        if (isClass(ru.ty)) {
          ClassId c = types[ru.ty].cls;
          bool prv = !ru.lvalue && !ru.xv;
          if (!prv && polymorphic(c)) {
            // /4: the most derived object's type, the operand evaluated; /3: a possibly-parenthesized `*e`,
            // its operand the pointer
            R r;
            if (!expr(x.a, r)) return false;
            bool star = ast.exprs[x.a].kind == EKind::Unary && ast.exprs[x.a].op == Str("*") && prog.exprs[r.e].kind == TK::Deref;
            u32 pe = star ? prog.exprs[r.e].a : un(TK::Addr, r.e);
            u32 e = un(TK::TypeidDyn, pe);
            prog.exprs[e].cls = c;
            prog.exprs[e].flag = star;
            out = R{un(TK::Deref, e), types.classT(ti), true, true, false};
            return true;
          }
          // /5: a prvalue is materialized, a temporary whose destructor is potentially invoked though its
          // creation is unevaluated ([class.temporary]/1)
          if (prv && !dtorCheck(ru.ty)) return false;
        }
        u32 e = mk(TK::TypeInfo);
        prog.exprs[e].value = t;
        out = R{e, types.classT(ti), true, true, false};
        return true;
      }
      case EKind::Throw: {
        line = x.line;
        // [expr.throw]/3: rethrow the currently handled exception
        if (x.a == NONE) {
          out = R{mk(TK::Rethrow), types.basic(Basic::Void), false, false, false};
          return true;
        }
        R r;
        if (!expr(x.a, r)) return false;
        // S91, [expr.prim.id.unqual]/15 (Env.throwMovable in Elab.lean): an id-expression naming a variable declared with no
        // try-block's compound-statement between its declaration and the throw-expression is move-eligible
        {
          const Expr& ax = ast.exprs[x.a];
          VarInfo bv;
          if (ax.kind == EKind::Ident && bound(ax.ref, bv) && !bv.global && bv.tryLevel == tryLevel) moveEligible(ax, r);
        }
        return throwOf(r, out);
      }
      case EKind::DynamicCast: {
        R r;
        // S93: no cast converts to a function type (funcCastMsg in Elab.lean)
        if (types[x.ty].kind == TyKind::Func)
          return err("a dynamic_cast to a function type, which is no pointer or reference to a complete class type or pointer to cv void ([expr.dynamic.cast]/1)");
        if (!checkTy(x.ty) || !expr(x.a, r)) return false;
        // [expr.dynamic.cast]: to an lvalue reference type, throwing on failure (/10)
        if (types[x.ty].kind == TyKind::Ref) return dynCastRef(x.ty, r, out);
        return dynCast(x.ty, r, out);
      }
      case EKind::Cast: {
        R r;
        if (types[x.ty].kind == TyKind::Func)
          return err(x.boolean ? "a static_cast to a function type, which no conversion of [expr.static.cast] gives ([expr.static.cast]/6)"
                               : "an explicit type conversion to a function type, which none of the conversions of [expr.cast]/4 gives ([expr.type.conv]/2 for the functional notation)");
        // [basic.lval]/9: the result of a cast to a class type is a prvalue of it; S92: the type the target of an operand
        // designating an overload set ([over.over]/1)
        if (!checkTy(x.ty) || !prvalueOk(x.ty) || !exprFor(x.ty, x.a, r)) return false;
        // [expr.cast]/4, [expr.type.conv]/2: in C-style or functional notation, a conversion that casts away
        // constness is not a static_cast ([expr.static.cast]/1) but one of the other interpretations; one that
        // does not is elaborated as a static_cast is
        return castExpr(!x.boolean, x.tyConst, x.ty, r, out);
      }
      // [expr.const.cast]
      case EKind::ConstCast: {
        R r;
        if (types[x.ty].kind == TyKind::Func)
          return err("a const_cast to a function type, which no conversion of [expr.const.cast] gives ([expr.const.cast]/1)");
        return checkTy(x.ty) && expr(x.a, r) && constCast(x.ty, r, out);
      }
      case EKind::SizeofType: case EKind::AlignofType: {
        if (!checkTy(x.ty)) return false;
        // [expr.sizeof]/1, [expr.alignof]/1: a complete type, or a reference to one
        TypeId ty = types[x.ty].kind == TyKind::Ref ? types[x.ty].inner : x.ty;
        // [expr.sizeof]/1: nor a function type
        if (x.kind == EKind::SizeofType && types[ty].kind == TyKind::Func) return err("sizeof applied to a function type ([expr.sizeof]/1)");
        // S93, [expr.alignof]/1: a function type is no object type (reachable through a typedef-name, `alignof(F)`)
        if (types[ty].kind == TyKind::Func) return err("alignof applied to a function type ([expr.alignof]/1)");
        if (!complete(ty)) return err("sizeof or alignof applied to an incomplete type");
        u64 v = x.kind == EKind::SizeofType ? sizeOf(x.ty) : alignOf(x.ty);
        out = prInt(Basic::ULong, intLit(Basic::ULong, v));  // [expr.sizeof]
        return true;
      }
      case EKind::Member: {
        R obj;
        return object(x.a, x.boolean, obj) && memberAccess(obj, x.member, out);
      }
      case EKind::DtorName: {
        char msg[320];
        snprintf(msg, sizeof msg, "the destructor name or pseudo-destructor '~%.*s' is not the postfix-expression of a function call ([expr.prim.id.dtor]/2, [expr.ref]/4, /8.3)", (int)x.member.n, x.member.p);
        return err(msg);
      }
      // S67: an allocation or deallocation function's operator-function-id not called
      case EKind::AllocFn: {
        char msg[320];
        snprintf(msg, sizeof msg, "a use of '%.*s' other than as the postfix-expression of a function call (its address, a reference to it) is not in the reference yet", (int)x.op.n, x.op.p);
        return err(msg);
      }
      // S62: a new-expression ([expr.new])
      case EKind::NewE: return newExpr(x, out);
      // S63: a single-object delete expression ([expr.delete])
      case EKind::DeleteE: return deleteExpr(x, out);
      case EKind::MemberQ: {
        R obj;
        if (!object(x.a, x.boolean, obj)) return false;
        // the nested-name-specifier designates the class or a base class of it
        if (!isClass(obj.ty)) return err("the operand of '.' or '->' does not have class type");
        if (!accessOk(types[obj.ty].cls)) return err(incompleteAccess());   // [expr.ref]/5
        if (!reaches(types[obj.ty].cls, types[x.ty].cls)) return err("the name is not a member of the object's class");
        return memberAccess(obj, x.member, out, types[x.ty].cls);
      }
      case EKind::BraceCast: {
        if (types[x.ty].kind == TyKind::Ref) {
          // [expr.type.conv]/2: a reference type, "direct-initializing an invented variable `t` of type `T` from the
          // initializer and then using `t` as the result", an lvalue for an lvalue reference: [dcl.init.list]/3.9 from
          // the one element if the referenced type is reference-related to its type, without narrowing; otherwise
          // /3.10, a prvalue of the referenced type copy-list-initialized from the list and bound (RefUse::Cast)
          if (!checkTy(x.ty)) return false;
          TypeId t = types[x.ty].inner;
          bool rc = types[x.ty].c;
          // S90: an xvalue for an rvalue reference ([expr.type]/1), its temporary no const object unless to const
          bool rv = types.isRvalueRef(x.ty);
          const Init& in = ast.inits[x.a];
          if (singleExpr(in)) {
            R r;
            if (!expr(ast.inits[kids(in)[0]].e, r)) return false;
            if (refRelated(t, r.ty)) {
              u32 p, unused;
              if (!bindRef(x.ty, r, RefUse::Cast, p, unused)) return false;
              if (prog.exprs[p].kind != TK::Addr) return err("internal: a reference initialized by a braced-init-list");
              u32 e2 = prog.exprs[p].a;
              bool own = (prog.exprs[e2].kind == TK::ConstObj && prog.exprs[prog.exprs[e2].a].kind == TK::Temp) ||
                         prog.exprs[e2].kind == TK::Temp;
              if (own && narrowing(t, r)) return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
              out = R{e2, t, !rv, rc, false, rv};
              return true;
            }
          }
          if (!rc && !rv) return err("a reference to a non-const type cannot bind to a temporary");
          if (!dtorCheck(t)) return false;
          u32 v;
          if (!listValue(t, x.a, false, v)) return false;
          out = R{tempOf(rc, t, v), t, !rv, rc, false, rv};
          return true;
        }
        // [expr.type.conv]/2: direct-list-initialization of the result object
        if (!checkTy(x.ty) || !prvalueOk(x.ty)) return false;   // [basic.lval]/9
        if (!complete(x.ty)) return err("the type is incomplete");
        u32 v;
        if (!listValue(x.ty, x.a, true, v)) return false;
        out = R{v, x.ty, false, prvalueConst(types, x.tyConst, x.ty), false};
        return true;
      }
      case EKind::ValueInit:
        if (!valueInitOf(x.ty, out)) return false;
        out.c = prvalueConst(types, x.tyConst, x.ty);
        return true;
      case EKind::CtorCall: {
        // [expr.type.conv]/2: a direct-initialization of the result object
        if (!checkTy(x.ty) || !prvalueOk(x.ty)) return false;   // [basic.lval]/9
        if (!isClass(x.ty)) return err("a type conversion of several expressions to a type that is not a class");
        if (!complete(x.ty)) return err("the type is incomplete");
        const ClassInfo c = *clsOf(x.ty);
        if (!c.userCtors && c.aggregate) return err("a parenthesized aggregate initialization is not in the reference yet");
        const Init& in = ast.inits[x.a];
        Vec<TInit> v;
        u32 e;
        bool good = classArgs(c, kids(in), in.n, Ctx::Direct, Path(), v) && whole(v, e);
        if (good) out = R{e, x.ty, false, prvalueConst(types, x.tyConst, x.ty), false};
        free(v.p);
        return good;
      }
      case EKind::Braced: return err("a braced-init-list is not an expression here");
      case EKind::MemberName: {
        // [class.qual]/1: lookup in the class the nested-name-specifier nominates, from the point
        // where the name appears ([basic.lookup.qual.general]/3): in a class not complete there, a
        // search among the members declared before it ([class.member.lookup]/3)
        ClassId desig = types[x.ty].cls;
        MemberFound mf;
        bool found;
        if (!memberLookup(desig, x.member, mf, found)) return false;
        if (!found)
          return err(clsOf(x.ty)              ? "no member of that name"
                     : beingDefined(desig) ? "no member of that name is declared before this point"
                                           : "the class is incomplete here");
        if (!staticMember(mf, desig, found, out)) return false;
        if (found) return true;
        // S92: static member functions not called, an lvalue of the one function's type (staticFnDesig)
        if (allStatic(mf)) return staticFnDesig(mf, desig, out) == 1;
        // [expr.prim.id.general]/2: in a member function of X, with C X or a base class of X,
        // `C::m` is (*this).C::m
        if (hasThis && reaches(thisCls, desig)) {
          if (mf.method()) return err("a member function is not called");   // [expr.ref]/8
          return memberAccess(thisObject(), x.member, out, desig);
        }
        // [expr.prim.id.general]/4: a non-static data member is named without an object only
        // to form a pointer to member or in an unevaluated operand, where only its type counts
        if (!unevaluated) return err("a non-static member is named without an object");
        // its type, qualification and width, from its entity, bound at its point of declaration,
        // whether the class is complete or not, a member of an anonymous union member included
        // ([class.union.anon]/1)
        const VarInfo& v = mf.ent;
        if (!mf.hasEnt || v.field == NONE) return err("no member of that name");
        if (types[v.ty].kind == TyKind::Ref) out = R{intLit(Basic::Int, 0), types[v.ty].inner, true, types[v.ty].c, false};
        else out = R{intLit(Basic::Int, 0), v.ty, true, v.c, false};
        if (types[v.ty].kind != TyKind::Ref) out.bit = v.bit;
        return true;
      }
      case EKind::SizeofExpr: {
        R r;
        bool saved = unevaluated;
        unevaluated = true;
        bool good = expr(x.a, r);
        unevaluated = saved;
        if (!good) return false;
        // [expr.sizeof]/1: not an incomplete type; an array of unknown bound is incomplete
        // until the end of its initializer ([dcl.array])
        if (incomplete.v != NONE && prog.exprs[r.e].kind == TK::Var && prog.exprs[r.e].obj.var == incomplete)
          return err("sizeof applied to an array whose bound is not known yet");
        // S92, [expr.sizeof]/1: not to an expression of function type
        if (types[types[r.ty].kind == TyKind::Ref ? types[r.ty].inner : r.ty].kind == TyKind::Func)
          return err("sizeof applied to an expression of function type ([expr.sizeof]/1)");
        if (!complete(types[r.ty].kind == TyKind::Ref ? types[r.ty].inner : r.ty))
          return err("sizeof applied to an incomplete type");
        // [expr.sizeof]/1: nor to a glvalue that designates a bit-field
        if ((r.lvalue || r.xv) && r.bit != NONE) return err("sizeof applied to a bit-field");
        out = prInt(Basic::ULong, intLit(Basic::ULong, sizeOf(r.ty)));
        return true;
      }
    }
    return err("unsupported expression");
  }

  // ---- constant values (CRoot, CLoc, CPtr and CVal in Elab.lean; MODEL.md 9.2) ----
  // The object an address constant designates, points into or past: a variable or a temporary a reference extends
  // (`obj`, with static storage duration if `isStatic`), a string literal object (the TK::StrLit expression `e`, its
  // element type and code units), or a type_info object (the TK::TypeInfo expression `e`).
  // A temporary of class type created within the evaluation (`Temp`, CRoot.temp in Elab.lean, S48): the TK::Temp
  // expression `e`, whose values tempVals gives from its prvalue each time they are read; never one object with
  // another root ([intro.object]/9).
  enum class RootK : u8 { Obj, Str, TypeInfo, Temp };
  struct CRoot {
    RootK k = RootK::Obj;
    Obj obj{};
    bool isStatic = false;
    u32 e = NONE;
    u32 ev = NONE;      // Str (S54): the evaluation of the string-literal (CRoot.str's identity), NONE for one within the evaluation
    TypeId ti = NONE;   // TypeInfo: the type the type_info object describes (S50: also of a polymorphic typeid)
  };
  struct CLoc {
    CRoot root;
    Path path;   // outermost step first
  };
  // The null pointer value (`null`), or a pointer to the (possibly-hypothetical) element `idx` of the array object
  // at `arr` with `bound` elements, `single` for an object that is not an array element ([expr.add]/4, footnote).
  struct CPtr {
    bool null = true;
    CLoc arr;
    u32 idx = 0, bound = 0;
    bool single = false;
    lookup::FunId fn{};   // S92 (CPtr.fn): `null` false and this set, the pointer to the function; `arr` unused
  };
  static bool isFnC(const CPtr& p) { return !p.null && p.fn.v != NONE; }
  enum class CK : u8 { Int, Ptr, MemPtr };
  struct CVal {
    CK k = CK::Int;
    u64 v = 0;
    CPtr p;
    bool mpNull = true;
    memptr::MemPtrV mp{};
  };
  // the values of Env.consts' cells that are not integers (Const.val, ConstCell.val)
  Vec<CVal> cvals;
  // a value at a path, as constVals and tempVals give them
  struct CellVal { Path path; CVal v; };
  static bool sameObj(const Obj& a, const Obj& b) { return a.var == b.var && a.temp == b.temp; }
  bool sameRoot(const CRoot& a, const CRoot& b) const {
    if (a.k != b.k) return false;
    // two temporaries created within the evaluation are two objects, whatever their values (S48)
    if (a.k == RootK::Temp) return false;
    if (a.k == RootK::Obj) return sameObj(a.obj, b.obj) && a.isStatic == b.isStatic;
    if (a.k == RootK::TypeInfo) return a.ti == b.ti;
    if (a.ev != b.ev) return false;
    const TExpr& x = prog.exprs[a.e];
    const TExpr& y = prog.exprs[b.e];
    if (x.basic != y.basic || x.argsN != y.argsN) return false;
    for (u32 i = 0; i < x.argsN; i++)
      if (prog.units[x.argsFrom + i] != prog.units[y.argsFrom + i]) return false;
    return true;
  }
  bool sameLoc(const CLoc& a, const CLoc& b) const { return sameRoot(a.root, b.root) && samePath(a.path, b.path); }
  // The entry of Env.consts for an object, the latest.
  const Const* constOfObj(const Obj& o) const {
    for (u32 i = consts.n; i > 0; i--)
      if (sameObj(consts[i - 1].obj(), o)) return &consts[i - 1];
    return nullptr;
  }
  // Consts.rootTy in Elab.lean: the type of a root's object, if constant evaluation knows it.
  bool rootTy(const CRoot& r, TypeId& out) const {
    if (r.k == RootK::Obj) {
      if (const Const* k = constOfObj(r.obj)) {
        out = k->ty;
        return true;
      }
      for (u32 i = objTypes.n; i > 0; i--)
        if (sameObj(objTypes[i - 1].obj, r.obj)) {
          out = objTypes[i - 1].ty;
          return true;
        }
      return false;
    }
    if (r.k == RootK::Str) {
      const TExpr& x = prog.exprs[r.e];
      out = types.array(true, types.basic(x.basic), x.argsN);
      return true;
    }
    if (r.k == RootK::Temp) {
      out = static_cast<TypeId>(prog.exprs[r.e].value);
      return true;
    }
    return false;
  }
  // CVal.zeroOf in Elab.lean.
  CVal zeroOf(TypeId ty) const {
    CVal z;
    if (types[ty].kind == TyKind::Ptr || types[ty].kind == TyKind::Ref) z.k = CK::Ptr;
    else if (types[ty].kind == TyKind::MemPtr) z.k = CK::MemPtr;
    return z;
  }
  CVal cellValue(u64 v, u32 val) const {
    if (val != NONE) return cvals[val];
    CVal c;
    c.v = v;
    return c;
  }
  // constRead in Elab.lean: the value of the scalar a constant glvalue designates.
  bool constRead(const CLoc& l, CVal& out) const {
    if (l.root.k == RootK::Obj) {
      const Const* k = constOfObj(l.root.obj);
      return k && constCell(*k, l.path, out);
    }
    if (l.root.k == RootK::Str) {
      const TExpr& x = prog.exprs[l.root.e];
      if (l.path.n != 1 || l.path.p[0] >= x.argsN) return false;
      out = CVal{};
      out.v = convertBits(t, x.basic, prog.units[x.argsFrom + l.path.p[0]]);
      return true;
    }
    // a temporary created within the evaluation: its values (S48)
    if (l.root.k == RootK::Temp) {
      Vec<CellVal> vals;
      bool ok = tempRootVals(l.root.e, vals) && cellOf(static_cast<TypeId>(prog.exprs[l.root.e].value), vals, l.path, out);
      free(vals.p);
      return ok;
    }
    return false;
  }
  // Consts.ptrTo, Consts.decayOf, CPtr.target, CPtr.add, CPtr.diff and CPtr.offset in Elab.lean.
  bool ptrTo(const CLoc& l, CPtr& out) const {
    out = CPtr{};
    out.null = false;
    out.arr = l;
    out.bound = 1;
    out.single = true;
    if (l.path.n == 0) return true;
    TypeId rt;
    if (!rootTy(l.root, rt)) return false;
    CLoc arr = l;
    arr.path.n--;
    TypeId at = prog.layouts.typeAt(types, rt, arr.path.p, arr.path.n);
    if (types[at].kind == TyKind::Array) {
      out.arr = arr;
      out.idx = l.path.p[l.path.n - 1];
      out.bound = types[at].bound;
      out.single = false;
    }
    return true;
  }
  bool decayOf(const CLoc& l, CPtr& out) const {
    TypeId rt;
    if (!rootTy(l.root, rt)) return false;
    TypeId at = prog.layouts.typeAt(types, rt, l.path.p, l.path.n);
    if (types[at].kind != TyKind::Array) return false;
    out = CPtr{};
    out.null = false;
    out.arr = l;
    out.bound = types[at].bound;
    return true;
  }
  static bool ptrTarget(const CPtr& p, CLoc& out) {
    if (p.null || isFnC(p) || p.idx >= p.bound) return false;
    out = p.arr;
    if (!p.single) out.path = out.path.with(p.idx);
    return !out.path.overflow;
  }
  // `j` as a mathematical integer: `huge` an unsigned value above the signed range, in no array.
  static bool ptrAddC(const CPtr& p, long long j, bool huge, CPtr& out) {
    if (huge) return false;
    out = p;
    if (p.null) return j == 0;
    if (isFnC(p)) return false;   // S92: no arithmetic on a pointer to function
    long long k = static_cast<long long>(p.idx) + j;
    if (k < 0 || k > static_cast<long long>(p.bound)) return false;
    out.idx = static_cast<u32>(k);
    return true;
  }
  bool ptrDiffC(const CPtr& a, const CPtr& b, long long& out) const {
    if (a.null && b.null) {
      out = 0;
      return true;
    }
    if (a.null || b.null || !sameLoc(a.arr, b.arr) || a.bound != b.bound || a.single != b.single) return false;
    // S54: two string literal objects of evaluations within the evaluation are two evaluations (CRoot.isFreshStr)
    if (a.arr.root.k == RootK::Str && a.arr.root.ev == NONE) return false;
    out = static_cast<long long>(a.idx) - static_cast<long long>(b.idx);
    return true;
  }
  bool ptrOffset(const CPtr& p, u64& off, u64& size) const {
    if (p.null || isFnC(p)) return false;
    TypeId rt;
    if (!rootTy(p.arr.root, rt)) return false;
    u64 base = prog.layouts.offsetOf(t, types, rt, p.arr.path.p, p.arr.path.n);
    Path ep = p.single ? p.arr.path : p.arr.path.with(0);
    if (ep.overflow) return false;
    TypeId et = prog.layouts.typeAt(types, rt, ep.p, ep.n);
    u64 es, ea, al;
    prog.layouts.sizeAlign(t, types, et, es, ea);
    prog.layouts.sizeAlign(t, types, rt, size, al);
    off = base + p.idx * es;
    return true;
  }
  // PtrOrd, ptrOrder, cmpPtr and ptrCmpResult in Elab.lean ([expr.eq]/4, [expr.rel]/4, /5).
  enum class PtrOrd : u8 { Lt, Eq, Gt, Ne, Unspec, Unknown, NonUnique };
  PtrOrd ptrOrder(TypeId ty, const Path& a, const Path& b, u32 i) const {
    if (i >= a.n || i >= b.n) return PtrOrd::Ne;
    u32 x = a.p[i], y = b.p[i];
    if (types[ty].kind == TyKind::Array) {
      if (x == y) return ptrOrder(types[ty].inner, a, b, i + 1);
      return x < y ? PtrOrd::Lt : PtrOrd::Gt;
    }
    if (types[ty].kind == TyKind::Class) {
      const ClassLayout* c = prog.layouts.cls(types[ty].cls);
      if (!c) return PtrOrd::Unknown;
      if (x == y) return x < c->membersN ? ptrOrder(prog.layouts.member(*c, x), a, b, i + 1) : PtrOrd::Ne;
      if (c->isUnion || x < c->nbases || y < c->nbases || x >= c->membersN || y >= c->membersN) return PtrOrd::Ne;
      return x < y ? PtrOrd::Lt : PtrOrd::Gt;
    }
    return PtrOrd::Ne;
  }
  PtrOrd cmpPtr(const CPtr& p, const CPtr& q) const {
    if (p.null && q.null) return PtrOrd::Eq;
    if (p.null || q.null) return PtrOrd::Ne;
    // S92, [expr.eq]/4, [expr.rel]/5: pointers to functions, equal iff to one function
    if (isFnC(p) || isFnC(q)) return isFnC(p) && isFnC(q) && p.fn == q.fn ? PtrOrd::Eq : PtrOrd::Ne;
    const CRoot& a = p.arr.root;
    const CRoot& b = q.arr.root;
    // S54: two string literal objects of one evaluation of a string-literal are one; of two, [expr.const.core]/2's bullet on
    // potentially non-unique objects where couldOverlap holds, two objects otherwise; of different element types unknown
    if (a.k == RootK::Str && b.k == RootK::Str) {
      const TExpr& x = prog.exprs[a.e];
      const TExpr& y = prog.exprs[b.e];
      if (x.basic != y.basic) return PtrOrd::Unknown;
      if (!(a.ev != NONE && sameRoot(a, b))) {
        return couldOverlapUnits(prog.units.p + x.argsFrom, x.argsN, prog.units.p + y.argsFrom, y.argsN, p.idx, q.idx)
                 ? PtrOrd::NonUnique : PtrOrd::Ne;
      }
    }
    if (a.k == RootK::TypeInfo || b.k == RootK::TypeInfo) return PtrOrd::Unknown;
    u64 x, sx, y, sy;
    TypeId rt;
    if (!ptrOffset(p, x, sx) || !ptrOffset(q, y, sy) || !rootTy(a, rt)) return PtrOrd::Unknown;
    if (!sameRoot(a, b)) return (x == 0 && y == sy) || (y == 0 && x == sx) ? PtrOrd::Unspec : PtrOrd::Ne;
    if (x == y) return PtrOrd::Eq;
    Path ka = p.single ? p.arr.path : p.arr.path.with(p.idx);
    Path kb = q.single ? q.arr.path : q.arr.path.with(q.idx);
    if (ka.overflow || kb.overflow) return PtrOrd::Unknown;
    if (p.single && q.single) {
      if (sameLoc(p.arr, q.arr)) return p.idx < q.idx ? PtrOrd::Lt : PtrOrd::Gt;
      if (p.idx == 0 && q.idx == 0) return ptrOrder(rt, ka, kb, 0);
      return PtrOrd::Ne;
    }
    if (p.single && p.idx != 0) return PtrOrd::Ne;
    if (q.single && q.idx != 0) return PtrOrd::Ne;
    return ptrOrder(rt, ka, kb, 0);
  }
  // none (false) where the result is unspecified or unknown
  static bool ptrCmpResult(CmpOp op, PtrOrd o, bool& r) {
    switch (o) {
      case PtrOrd::Eq: r = op == CmpOp::Eq || op == CmpOp::Le || op == CmpOp::Ge; return true;
      case PtrOrd::Lt: r = op == CmpOp::Ne || op == CmpOp::Lt || op == CmpOp::Le; return true;
      case PtrOrd::Gt: r = op == CmpOp::Ne || op == CmpOp::Gt || op == CmpOp::Ge; return true;
      case PtrOrd::Ne:
        if (op != CmpOp::Eq && op != CmpOp::Ne) return false;
        r = op == CmpOp::Ne;
        return true;
      default: return false;
    }
  }
  // The integer operand of pointer arithmetic as a mathematical integer (TK::PtrAdd's `basic2`).
  bool ptrOperand(u32 e, Basic b, bool subtract, long long& k, bool& huge) const {
    u64 i;
    if (!constEval(e, i)) return false;
    huge = !isSignedBasic(t, b) && (i >> 63);
    k = static_cast<long long>(i);
    if (subtract) {
      if (!huge && k == static_cast<long long>(0x8000000000000000ull)) huge = true;
      else k = -k;
    }
    return true;
  }

  // The value of an integral or floating-point constant expression, if it is one ([expr.const.core]): no
  // variable other than one usable in constant expressions whose value constant evaluation represents, and no
  // undefined operation; pointers and pointers to data members as operands of comparisons, conversions to `bool`
  // and pointer subtraction (constEval in Elab.lean).
  bool constEval(u32 e, u64& out) const {
    const TExpr& x = prog.exprs[e];
    Undefined u;
    u64 a, b;
    switch (x.kind) {
      case TK::IntLit: case TK::FloatLit: out = x.value; return true;
      case TK::FloatConv: return constEval(x.a, a) && convFloat(t, x.basic, x.basic2, a, out, u);
      case TK::FNeg: {
        if (!constEval(x.a, a)) return false;
        FloatFormat f = formatOf(t, x.basic);
        out = negFloat(f, a);
        return floatConstantOk(f, &a, 1, out);
      }
      case TK::FArith: {
        if (!constEval(x.a, a) || !constEval(x.b, b)) return false;
        FloatFormat f = formatOf(t, x.basic);
        if (!arithFloat(f, static_cast<FloatOp>(x.op), a, b, out, u)) return false;
        // [expr.const.core]/2: results that are not finite
        u64 ops[2] = {a, b};
        return floatConstantOk(f, ops, 2, out);
      }
      case TK::FCmp:
        if (!constEval(x.a, a) || !constEval(x.b, b)) return false;
        out = cmpFloat(formatOf(t, x.basic), static_cast<CmpOp>(x.op), a, b);
        return true;
      case TK::Load: {
        // [expr.const.core]/2: a temporary of scalar type whose lifetime began within the evaluation (a cast's to a
        // reference type, S43): the value of the prvalue it was materialized from
        u32 tm = prog.exprs[x.a].kind == TK::ConstObj ? prog.exprs[x.a].a : x.a;
        if (prog.exprs[tm].kind == TK::Temp) {
          TyKind k = types[static_cast<TypeId>(prog.exprs[tm].value)].kind;
          if (k == TyKind::Basic || k == TyKind::Enum) return constEval(prog.exprs[tm].a, out);
        }
        CLoc l;
        CVal v;
        if (!constPath(x.a, l) || !constRead(l, v) || v.k != CK::Int) return false;
        out = v.v;
        return true;
      }
      case TK::UCharValue: return constEval(x.a, out);   // S72: the read or call it marks
      case TK::IntConv: if (!constEval(x.a, a)) return false; out = convertBits(t, x.basic, a); return true;
      case TK::Neg: return constEval(x.a, a) && negInt(t, x.basic, a, out, u);
      case TK::BitNot: if (!constEval(x.a, a)) return false; out = convertBits(t, x.basic, ~a); return true;
      case TK::LogNot: if (!constEval(x.a, a)) return false; out = a == 0; return true;
      case TK::Arith:
        return constEval(x.a, a) && constEval(x.b, b) && arithInt(t, static_cast<IntOp>(x.op), x.basic, a, b, out, u);
      case TK::Shift:
        return constEval(x.a, a) && constEval(x.b, b) && shiftInt(t, x.flag, x.basic, x.basic2, a, b, out, u);
      case TK::Cmp:
        if (!constEval(x.a, a) || !constEval(x.b, b)) return false;
        out = cmpInt(t, static_cast<CmpOp>(x.op), x.basic, a, b);
        return true;
      case TK::LogAnd:
        if (!constEval(x.a, a)) return false;
        if (a == 0) { out = 0; return true; }
        return constEval(x.b, out);
      case TK::LogOr:
        if (!constEval(x.a, a)) return false;
        if (a != 0) { out = 1; return true; }
        return constEval(x.b, out);
      case TK::Cond:
        if (x.flag || !constEval(x.a, a)) return false;
        return constEval(a != 0 ? x.b : x.c, out);
      case TK::EnumConv:
        return constEval(x.a, a) && enumConvert(t, x, a, out);
      // [expr.comma]/1: the left operand is a discarded-value expression, evaluated first; naming a
      // variable evaluates nothing [expr.const.core]/2 excludes, as in `E.m` for a static member `m`,
      // whose object expression is so evaluated ([expr.ref]/2)
      case TK::Comma: return constDiscarded(x.a) && constEval(x.b, out);
      // [expr.const.core]/2: not an equality operator whose result is unspecified
      case TK::MemPtrCmp: {
        memptr::MemPtrV pa, pb;
        bool na, nb;
        if (!constMemPtr(x.a, na, pa) || !constMemPtr(x.b, nb, pb)) return false;
        u32 r = memptr::eq(prog.layouts, types, static_cast<u32>(x.value), na ? nullptr : &pa, nb ? nullptr : &pb);
        if (r == 2) return false;
        out = (r == 1) != (static_cast<CmpOp>(x.op) == CmpOp::Ne);
        return true;
      }
      // [conv.bool]: the null pointer value is false, any other true
      case TK::PtrToBool: {
        CPtr p;
        if (!constPtr(x.a, p)) return false;
        out = p.null ? 0 : 1;
        return true;
      }
      // [expr.add]/5
      case TK::PtrDiff: {
        CPtr p, q;
        long long r;
        if (!constPtr(x.a, p) || !constPtr(x.b, q) || !ptrDiffC(p, q, r)) return false;
        out = static_cast<u64>(r);
        return true;
      }
      // [expr.eq]/4, [expr.rel]/5, [expr.const.core]/2: not an equality or relational operator whose result is
      // unspecified
      case TK::PtrCmp: {
        CPtr p, q;
        bool r;
        if (!constPtr(x.a, p) || !constPtr(x.b, q) || !ptrCmpResult(static_cast<CmpOp>(x.op), cmpPtr(p, q), r)) return false;
        out = r ? 1 : 0;
        return true;
      }
      // [type.info]: the implementation's type_info::operator==, constexpr, in operator notation; its argument a
      // reference, the address of the glvalue (S50)
      case TK::OpCall: {
        const TExpr& m = prog.exprs[x.a];
        if (m.kind != TK::MCall || typeInfoEq.v == NONE || !(m.fn == typeInfoEq) || m.argsN != 1) return false;
        CLoc a, b;
        CPtr q;
        bool r;
        if (!constPath(m.a, a) || !constPtr(prog.args[m.argsFrom], q) || !ptrTarget(q, b) || !typeInfoSame(a, b, r)) return false;
        out = r ? 1 : 0;
        return true;
      }
      default: return false;
    }
  }
  // constPtr in Elab.lean: the value of a constant expression of pointer type ([basic.compound]/3).
  bool constPtr(u32 e, CPtr& out) const {
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::NullPtr:
        out = CPtr{};
        return true;
      // S92: the pointer to a function, a constant ([expr.const.const]/2)
      case TK::FnAddr:
        out = CPtr{};
        out.null = false;
        out.fn = x.fn;
        return true;
      case TK::Zero:
        if (types[static_cast<TypeId>(x.value)].kind != TyKind::Ptr) return false;
        out = CPtr{};
        return true;
      case TK::Addr: {
        CLoc l;
        return constPath(x.a, l) && ptrTo(l, out);
      }
      case TK::Decay: {
        CLoc l;
        return constPath(x.a, l) && decayOf(l, out);
      }
      case TK::Load: {
        if (types[static_cast<TypeId>(x.value)].kind != TyKind::Ptr) return false;
        CLoc l;
        CVal v;
        if (!constPath(x.a, l) || !constRead(l, v) || v.k != CK::Ptr) return false;
        out = v.p;
        return true;
      }
      case TK::PtrAdd: case TK::Index: {
        CPtr p;
        long long k;
        bool huge;
        if (!constPtr(x.a, p) || !ptrOperand(x.b, x.basic2, x.kind == TK::PtrAdd && x.flag, k, huge)) return false;
        return ptrAddC(p, k, huge, out);
      }
      case TK::Cond: {
        u64 a;
        if (x.flag || !constEval(x.a, a)) return false;
        return constPtr(a != 0 ? x.b : x.c, out);
      }
      case TK::Comma: return constDiscarded(x.a) && constPtr(x.b, out);
      // [conv.ptr]/3, [expr.static.cast]/10, /2 (S46)
      case TK::Upcast: case TK::Downcast: case TK::DowncastRef: {
        CPtr p;
        if (!constPtr(x.a, p)) return false;
        return x.kind == TK::Upcast ? upcastC(x.cls, prog.args.p + x.argsFrom, x.argsN, p, out)
                                    : downcastC(x.cls, prog.args.p + x.argsFrom, x.argsN, p, out);
      }
      // [expr.dynamic.cast]/6 to /10, [expr.typeid]/3, /4, where the dynamic type is known (S50)
      case TK::DynCast: case TK::DynCastRef: case TK::TypeidDyn: {
        CPtr p;
        NotConst why;
        return constPtr(x.a, p) && dynamicC(e, p, out, why);
      }
      // S75: the machine's check of a dynamic_cast whose result is its operand (/3, /4): the operand
      case TK::DynCheck: return constPtr(x.a, out);
      default: return false;
    }
  }
  // upcastPath in Elab.lean: the path of the base class subobject at the path of base-specifiers `n` from the subobject
  // at `path`, of class `cls`, in an object of type `rt`: as the machine's stepTo steps, through a virtual base class to
  // its subobject in the most derived object (Layouts::canon), every other step appended (S46).
  bool upcastPath(TypeId rt, ClassId cls, Path& path, const u32* n, u32 nN) const {
    for (u32 i = 0; i < nN; i++) {
      u32 k = n[i];
      const ClassLayout* c = prog.layouts.cls(cls);
      Path q = path.with(k);
      if (q.overflow) return false;
      if (c && (c->isVirtualSlot(k) || k >= c->membersN) && prog.layouts.anyVirtual) {
        u32 buf[kMaxPath];
        u32 m;
        if (!prog.layouts.canon(types, rt, q.p, q.n, buf, m, kMaxPath)) return false;
        q = Path().then(buf, m);
        if (q.overflow) return false;
      }
      path = q;
      if (!c || k >= c->membersN) return true;
      TypeId mt = prog.layouts.member(*c, k);
      if (types[mt].kind != TyKind::Class) return true;
      cls = types[mt].cls;
    }
    return true;
  }
  // Consts.upcast in Elab.lean ([conv.ptr]/3 on a constant pointer value): the null pointer value to the null pointer
  // value, a pointer to an object of class `cls` to its base class subobject at `n`; false where it is undefined (past
  // the end, another type) or the root's type is not known.
  bool upcastC(ClassId cls, const u32* n, u32 nN, const CPtr& p, CPtr& out) const {
    if (p.null) {
      out = p;
      return true;
    }
    CLoc l;
    TypeId rt;
    if (!ptrTarget(p, l) || !rootTy(l.root, rt)) return false;
    TypeId at = prog.layouts.typeAt(types, rt, l.path.p, l.path.n);
    if (types[at].kind != TyKind::Class || types[at].cls != cls) return false;
    return upcastPath(rt, cls, l.path, n, nN) && ptrTo(l, out);
  }
  // Consts.downcast in Elab.lean ([expr.static.cast]/10, /2): the null pointer value to the null pointer value, a pointer
  // to the base class subobject at `n` of an object of class `cls` to that object (the path ends with `n`).
  bool downcastC(ClassId cls, const u32* n, u32 nN, const CPtr& p, CPtr& out) const {
    if (p.null) {
      out = p;
      return true;
    }
    CLoc l;
    TypeId rt;
    if (!ptrTarget(p, l) || !rootTy(l.root, rt) || l.path.n < nN) return false;
    u32 pre = l.path.n - nN;
    for (u32 i = 0; i < nN; i++)
      if (l.path.p[pre + i] != n[i]) return false;
    l.path.n = pre;
    TypeId at = prog.layouts.typeAt(types, rt, l.path.p, l.path.n);
    if (types[at].kind != TyKind::Class || types[at].cls != cls) return false;
    return ptrTo(l, out);
  }
  // Consts.dynKnown in Elab.lean ([I] MODEL.md 9.2, S50): whether constant evaluation knows the dynamic type of the
  // objects of a root: a temporary created within the evaluation, an object usable in constant expressions whose values
  // it represents (Env.consts; not a temporary that is not usable), and their subobjects.
  bool dynKnown(const CRoot& r) const {
    if (r.k == RootK::Temp) return true;
    if (r.k != RootK::Obj || !constOfObj(r.obj)) return false;
    for (u32 i = 0; i < unusableTemps.n; i++)
      if (r.obj.var.v == NONE && unusableTemps[i].v == r.obj.temp.v) return false;
    return true;
  }
  // DynObj in Elab.lean: the root and its type, the path of the most derived object, the canonical path of the subobject
  // in it, and its class, the dynamic type (S50).
  struct DynObjC {
    CRoot root;
    TypeId rt = 0;
    Path md, sub;
    ClassId cls{};
  };
  // Consts.dynObj in Elab.lean: the object a constant pointer to an object of the polymorphic class `cls` points to,
  // for its dynamic type: undefined if it points to no object or to one of another type ([expr.dynamic.cast]/7,
  // [expr.typeid]/4), DynUnknownVia if its dynamic type is not known (dynKnown), Unknown where the root's type is not;
  // the most derived object by Layouts.latticeRoot (S50).
  bool dynObj(ClassId cls, const CPtr& p, DynObjC& out, NotConst& why) const {
    CLoc l;
    if (!ptrTarget(p, l)) {
      why = NotConst::Undefined;
      return false;
    }
    if (!dynKnown(l.root)) {
      why = NotConst::DynUnknownVia;
      return false;
    }
    TypeId rt;
    if (!rootTy(l.root, rt)) {
      why = NotConst::Unknown;
      return false;
    }
    TypeId at = prog.layouts.typeAt(types, rt, l.path.p, l.path.n);
    if (types[at].kind != TyKind::Class || types[at].cls != cls) {
      why = NotConst::Undefined;
      return false;
    }
    // Layouts.latticeRoot: up the steps to base class subobjects (Layouts.baseStepAt)
    u32 n = l.path.n;
    while (n > 0) {
      TypeId pt = prog.layouts.typeAt(types, rt, l.path.p, n - 1);
      const ClassLayout* c = types[pt].kind == TyKind::Class ? prog.layouts.cls(types[pt].cls) : nullptr;
      u32 k = l.path.p[n - 1];
      if (!c || !(k < c->nbases || k >= c->membersN)) break;
      n--;
    }
    TypeId mt = prog.layouts.typeAt(types, rt, l.path.p, n);
    if (types[mt].kind != TyKind::Class) {
      why = NotConst::Unknown;
      return false;
    }
    out.root = l.root;
    out.rt = rt;
    out.md = Path().then(l.path.p, n);
    out.sub = Path().then(l.path.p + n, l.path.n - n);
    out.cls = types[mt].cls;
    return true;
  }
  // Consts.dynCastPtr, Consts.dynCastRefPtr and Consts.typeidPtr in Elab.lean, for the node `e` (TK::DynCast,
  // TK::DynCastRef, TK::TypeidDyn) on the constant pointer `p`: [expr.dynamic.cast]/6 to /10 as the machine's
  // dynCastPtr casts (the most derived object for void, else dyncast::cast on the table of the most derived object's
  // class, formed through it by Layouts::canon, or the null pointer value); a failed cast to a reference type
  // BadCast or BadCastUnreachable ([expr.const.core]/2), the null pointer value as a glvalue's address undefined;
  // [expr.typeid]/3, /4: the type_info object of the most derived object's class, BadTypeid for `*p` of the null
  // pointer value (S50).
  bool dynamicC(u32 e, const CPtr& p, CPtr& out, NotConst& why) const {
    const TExpr& x = prog.exprs[e];
    if (p.null) {
      if (x.kind == TK::DynCast) {
        out = p;
        return true;
      }
      why = x.kind == TK::TypeidDyn && x.flag ? NotConst::BadTypeid : NotConst::Undefined;
      return false;
    }
    DynObjC d;
    if (!dynObj(x.cls, p, d, why)) return false;
    CLoc l;
    l.root = d.root;
    if (x.kind == TK::TypeidDyn) {
      l = CLoc{};
      l.root.k = RootK::TypeInfo;
      l.root.isStatic = true;
      l.root.ti = types.classT(d.cls);
      return ptrTo(l, out);
    }
    if (x.kind == TK::DynCast && x.vcls.v == NONE) l.path = d.md;
    else {
      dyncast::Tables T{&prog.dynClasses, &prog.dynSubs};
      const dyncast::DynClass* m = T.find(d.cls);
      if (!m) {
        why = NotConst::Unknown;
        return false;
      }
      u32 rp[kMaxPath];
      u32 rn = 0;
      if (!dyncast::cast(T, *m, d.sub.p, d.sub.n, x.vcls, rp, rn)) {
        if (x.kind == TK::DynCastRef) {
          why = badCastDefined ? NotConst::BadCast : NotConst::BadCastUnreachable;
          return false;
        }
        out = CPtr{};
        return true;
      }
      Path q = d.md.then(rp, rn);
      u32 buf[kMaxPath];
      u32 bn = 0;
      if (q.overflow || !prog.layouts.canon(types, d.rt, q.p, q.n, buf, bn, kMaxPath)) {
        why = NotConst::Unknown;
        return false;
      }
      l.path = Path().then(buf, bn);
    }
    if (!ptrTo(l, out)) {
      why = NotConst::Unknown;
      return false;
    }
    return true;
  }
  // typeInfoSame in Elab.lean ([type.info]): whether two constant glvalues that designate type_info objects describe the
  // same type, by the types, never by the objects' addresses (S50).
  static bool typeInfoSame(const CLoc& a, const CLoc& b, bool& out) {
    if (a.root.k != RootK::TypeInfo || b.root.k != RootK::TypeInfo || a.path.n != 0 || b.path.n != 0) return false;
    out = a.root.ti == b.root.ti;
    return true;
  }
  // The member pointer value of a constant expression of pointer to data member type, `isNull` for the
  // null member pointer value: chosen by a conditional or a comma's right operand, read from an object usable in
  // constant expressions, and converted between a base and a derived class, not constant where a conversion is
  // undefined ([expr.const.core]/2; constMemPtr in Elab.lean).
  bool constMemPtr(u32 e, bool& isNull, memptr::MemPtrV& out) const {
    const TExpr& x = prog.exprs[e];
    u64 a;
    switch (x.kind) {
      case TK::MemPtr:
        isNull = !x.flag;
        return isNull || memptr::make(out, x.cls, nullptr, 0, nullptr, 0, prog.paths.p + x.argsFrom, x.argsN);
      case TK::Zero:
        if (types[static_cast<TypeId>(x.value)].kind != TyKind::MemPtr) return false;
        isNull = true;
        return true;
      case TK::Load: {
        if (types[static_cast<TypeId>(x.value)].kind != TyKind::MemPtr) return false;
        CLoc l;
        CVal v;
        if (!constPath(x.a, l) || !constRead(l, v) || v.k != CK::MemPtr) return false;
        isNull = v.mpNull;
        out = v.mp;
        return true;
      }
      case TK::MemPtrConv:
        if (!constMemPtr(x.a, isNull, out)) return false;
        return isNull ||
               memptr::toDerived(prog.layouts, types, x.cls, prog.args.p + x.argsFrom, x.argsN, out) == memptr::Conv::Ok;
      case TK::MemPtrCast:
        if (!constMemPtr(x.a, isNull, out)) return false;
        return isNull || memptr::toBase(prog.args.p + x.argsFrom, x.argsN, out) == memptr::Conv::Ok;
      case TK::Cond:
        if (x.flag || !constEval(x.a, a)) return false;
        return constMemPtr(a != 0 ? x.b : x.c, isNull, out);
      case TK::Comma: return constDiscarded(x.a) && constMemPtr(x.b, isNull, out);
      default: return false;
    }
  }
  // Whether the left operand `e` of a comma is a core constant expression (constEval, constPtr, constMemPtr,
  // constPath in Elab.lean).
  bool constDiscarded(u32 e) const {
    if (prog.exprs[e].kind == TK::Var) return true;
    u64 v;
    CPtr p;
    bool null;
    memptr::MemPtrV m;
    CLoc l;
    return constEval(e, v) || constPtr(e, p) || constMemPtr(e, null, m) || constPath(e, l);
  }
  // The entry of Env.consts for the variable, the latest.
  const Const* constOf(lookup::VarId id) const { return constOfObj(Obj::ofVar(id)); }
  // constPath in Elab.lean: the object a constant glvalue designates.
  bool constPath(u32 e, CLoc& out) const {
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      // a temporary a reference extends, its values those reachedExtends finds (S43)
      case TK::Var: case TK::Extend:
        out = CLoc{};
        out.root.obj = x.obj;
        out.root.isStatic = x.flag;
        return x.obj.var.v != NONE || x.obj.temp.v != NONE;
      case TK::StrLit: case TK::TypeInfo:
        out = CLoc{};
        out.root.k = x.kind == TK::StrLit ? RootK::Str : RootK::TypeInfo;
        out.root.isStatic = true;
        out.root.e = e;
        // S54: a folded string-literal's identity (TK::StrLit's value, k + 1)
        if (x.kind == TK::StrLit && x.value != 0) out.root.ev = static_cast<u32>(x.value - 1);
        if (x.kind == TK::TypeInfo) out.root.ti = static_cast<TypeId>(x.value);
        return true;
      // [expr.const.core]/2: a temporary of class type whose lifetime begins within the evaluation, a const object
      // or not: its values those its prvalue's initialization gives (tempVals); none if its destruction, the last
      // step of the full-expression ([class.temporary]/4), invokes a non-constexpr function, or a value is a pointer
      // into another such temporary (S48, before none; S49 any pointer)
      case TK::Temp: case TK::ConstObj: {
        u32 tm = x.kind == TK::ConstObj ? x.a : e;
        const TExpr& m = prog.exprs[tm];
        if (m.kind != TK::Temp) return false;
        TypeId ty = static_cast<TypeId>(m.value);
        // or a user-provided constexpr destructor, whose constant evaluation is not in the reference yet (S51)
        if (types[ty].kind != TyKind::Class || dtorNotConstexpr(types[ty].cls) || cxDtorOf(types[ty].cls)) return false;
        Vec<CellVal> vals;
        bool ok = tempVals(m.a, vals);
        // a pointer into another such temporary is not represented (CScalar; S49, before every pointer)
        for (u32 i = 0; i < vals.n && ok; i++) ok = vals[i].v.k != CK::Ptr || vals[i].v.p.null || vals[i].v.p.arr.root.k != RootK::Temp;
        free(vals.p);
        if (!ok) return false;
        out = CLoc{};
        out.root.k = RootK::Temp;
        out.root.e = tm;
        return true;
      }
      case TK::Comma: return constDiscarded(x.a) && constPath(x.b, out);
      case TK::Deref: case TK::RefGlv: {
        CPtr p;
        return constPtr(x.a, p) && ptrTarget(p, out);
      }
      // a member subobject or a base class subobject, by its index among the subobjects ([expr.ref]/8)
      case TK::Member: case TK::Base: {
        if (!constPath(x.a, out)) return false;
        u32 k = static_cast<u32>(x.value2);
        // through a virtual base class, its subobject in the most derived object (upcastPath; S46, before not constant);
        // (S56) a member access of a base class subobject through the place of a virtual base class among the bases too,
        // as memberStep in the machine (before, the path through the place, which no value is written at)
        {
          const ClassLayout* c = prog.layouts.cls(x.cls);
          if (c && c->isVirtualSlot(k)) {
            TypeId rt;
            if (!rootTy(out.root, rt)) return false;
            TypeId at = prog.layouts.typeAt(types, rt, out.path.p, out.path.n);
            if (types[at].kind != TyKind::Class || types[at].cls != x.cls) return false;
            return upcastPath(rt, x.cls, out.path, &k, 1);
          }
        }
        out.path = out.path.with(k);
        return !out.path.overflow;
      }
      case TK::MemAccess: {
        bool null;
        memptr::MemPtrV v;
        TypeId rt;
        if (!constPath(x.a, out) || !constMemPtr(x.b, null, v) || null || !rootTy(out.root, rt)) return false;
        u32 buf[kMaxPath];
        u32 n;
        if (!memptr::apply(prog.layouts, types, rt, out.path.p, out.path.n, v, buf, n)) return false;
        out.path = Path().then(buf, n);
        return !out.path.overflow;
      }
      case TK::Cond: {
        u64 a;
        if (!x.flag || !constEval(x.a, a)) return false;
        return constPath(a != 0 ? x.b : x.c, out);
      }
      default: return false;
    }
  }
  // Consts.userDtors in Elab.lean: destroying an object of the class invokes a non-constexpr function (S48).
  bool dtorNotConstexpr(lookup::ClassId c) const {
    for (u32 i = 0; i < userDtors.n; i++)
      if (userDtors[i] == c) return true;
    return false;
  }
  // Consts.cxDtors in Elab.lean (S51): the entry of a class whose destruction invokes user-provided constexpr
  // destructors, or null.
  const CxDtor* cxDtorOf(lookup::ClassId c) const {
    for (u32 i = 0; i < cxDtors.n; i++)
      if (cxDtors[i].cls == c) return &cxDtors[i];
    return nullptr;
  }
  // bitVals in Elab.lean ([class.bit]/4, [expr.assign]/4, [dcl.init.general]/15.9; S49): the writes to the scalars of
  // an object of type `ty` as the object holds them, a write to a bit-field reduced by bitValue at its width and type.
  void bitVals(TypeId ty, Vec<CellVal>& vals) const {
    for (u32 i = 0; i < vals.n; i++) {
      if (vals[i].v.k != CK::Int) continue;
      TypeId bt;
      u32 w = prog.layouts.bitFieldAt(types, ty, vals[i].path.p, vals[i].path.n, bt);
      if (w) vals[i].v.v = prog.layouts.bitValue(t, types, bt, w, vals[i].v.v);
    }
  }
  // The values of the temporary created within the evaluation at the TK::Temp node `tm` (CRoot.temp in Elab.lean):
  // those its prvalue's initialization gives (tempVals), its bit-fields' reduced (bitVals, S49).
  bool tempRootVals(u32 tm, Vec<CellVal>& out) const {
    if (!tempVals(prog.exprs[tm].a, out)) return false;
    bitVals(static_cast<TypeId>(prog.exprs[tm].value), out);
    return true;
  }
  // scalarWrite in Elab.lean: a constant scalar value at a path.
  bool scalarWrite(const Path& p, u32 e, Vec<CellVal>& out) const {
    CVal c;
    bool null;
    if (constEval(e, c.v)) {
      c.k = CK::Int;
    } else if (constPtr(e, c.p)) {
      c.k = CK::Ptr;
    } else if (constMemPtr(e, null, c.mp)) {
      c.k = CK::MemPtr;
      c.mpNull = null;
    } else {
      return false;
    }
    out.push(CellVal{p, c});
    return true;
  }
  // Consts.copyOf in Elab.lean: the values of the scalars of the constant object `l` designates, at their paths in
  // it after `p`, in the order of the writes: of an object of Env.consts or of a temporary created within the
  // evaluation (S48).
  bool copyOf(const CLoc& l, const Path& p, Vec<CellVal>& out) const {
    const Path& src = l.path;
    // S65: a copy of an object without scalars reads no scalar, usable in constant expressions or not (Consts.copyOf)
    {
      TypeId rt;
      if (rootTy(l.root, rt) && prog.layouts.cellCount(types, prog.layouts.typeAt(types, rt, src.p, src.n)) == 0) return true;
    }
    if (l.root.k == RootK::Temp) {
      Vec<CellVal> vals;
      bool ok = tempRootVals(l.root.e, vals);
      // S57: the copy's reads are of objects within their lifetime: within the active member of each union on its path
      if (ok && !withinActive(static_cast<TypeId>(prog.exprs[l.root.e].value), src, [&](u32 i) { return activeOf(vals, src, i); }))
        ok = false;
      for (u32 c = 0; c < vals.n && ok; c++) {
        const Path& q0 = vals[c].path;
        if (q0.n < src.n) continue;
        bool prefixOk = true;
        for (u32 j = 0; j < src.n && prefixOk; j++) prefixOk = q0.p[j] == src.p[j];
        if (!prefixOk) continue;
        Path q = p.then(q0.p + src.n, q0.n - src.n);
        if (q.overflow) ok = false;
        else out.push(CellVal{q, vals[c].v});
      }
      free(vals.p);
      return ok;
    }
    if (l.root.k != RootK::Obj) return false;
    const Const* k = constOfObj(l.root.obj);
    if (!k) return false;
    if (k->scalar) {
      if (src.n == 0) out.push(CellVal{p, cellValue(k->v, k->val)});
      return true;
    }
    if (!withinActive(k->ty, src, [&](u32 i) { return constActive(*k, src, i); })) return false;
    // the source's cells in the order of their writes (stored last first)
    for (u32 c = k->cellsN; c > 0; c--) {
      const ConstCell& cell = constCells[k->cellsFrom + c - 1];
      if (cell.pathN < src.n) continue;
      bool prefixOk = true;
      for (u32 j = 0; j < src.n && prefixOk; j++) prefixOk = constPaths[cell.pathFrom + j] == src.p[j];
      if (!prefixOk) continue;
      Path q = p.then(constPaths.p + cell.pathFrom + src.n, cell.pathN - src.n);
      if (q.overflow) return false;
      out.push(CellVal{q, cellValue(cell.v, cell.val)});
    }
    return true;
  }
  // tempVals in Elab.lean: the values a class prvalue's initialization writes to the scalars of its result object,
  // by their paths, in the order of the writes, where constant evaluation represents them (S48).
  bool buildZeroes(const TExpr& x) const { return lang::buildZeroes(prog, x); }
  bool tempVals(u32 v, Vec<CellVal>& out) const {
    const TExpr& x = prog.exprs[v];
    switch (x.kind) {
      // S57: with the records of its unions' active members, as constVals gives them
      case TK::Build:
        if (buildZeroes(x)) zeroMark(static_cast<TypeId>(x.value), Path(), out);
        return tempValsL(prog.inits.p + x.argsFrom, x.argsN, Path(), static_cast<TypeId>(x.value), out);
      case TK::Zero:
        zeroMark(static_cast<TypeId>(x.value), Path(), out);
        return true;
      case TK::Load: {
        if (!isClass(static_cast<TypeId>(x.value))) return false;
        CLoc l;
        return constPath(x.a, l) && copyOf(l, Path(), out);
      }
      case TK::Cond: {
        u64 c;
        if (x.flag || !constEval(x.a, c)) return false;
        return tempVals(c != 0 ? x.b : x.c, out);
      }
      case TK::Comma: return constDiscarded(x.a) && tempVals(x.b, out);
      default: return false;
    }
  }
  // tempValsL in Elab.lean: a class prvalue conditional or comma that initializes the subobject at `p` itself
  // ([dcl.init.general]/15.6.1, [expr.cond]/7, [expr.comma]/1), also as a default member initializer (with a copy of a
  // constant object there): the values tempVals gives (S49); otherwise scalarWrite.
  bool inPlaceWrite(const Path& p, u32 e, Vec<CellVal>& out) const {
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Cond || x.kind == TK::Comma || (x.kind == TK::Load && isClass(static_cast<TypeId>(x.value)))) {
      Vec<CellVal> tv;
      bool ok = tempVals(e, tv);
      for (u32 j = 0; ok && j < tv.n; j++) {
        Path q = p.then(tv[j].path.p, tv[j].path.n);
        if (q.overflow) ok = false;
        else out.push(CellVal{q, tv[j].v});
      }
      free(tv.p);
      if (ok) return true;
    }
    return scalarWrite(p, e, out);
  }
  // tempValsL in Elab.lean: tempVals of a list of initializations, each at its path.
  // `root` is the type of the object the paths are in (S57: for the records of its unions' active members, unionMarks
  // from the step `prefix.n` on).
  bool tempValsL(const TInit* inits, u32 n, const Path& prefix, TypeId root, Vec<CellVal>& out) const {
    for (u32 i = 0; i < n; i++) {
      Path p = prefix.then(prog.paths.p + inits[i].pathFrom, inits[i].pathN);
      if (p.overflow) return false;
      const TExpr& x = prog.exprs[inits[i].e];
      switch (x.kind) {
        case TK::SetState: case TK::Done: case TK::FullStart: case TK::FullEnd: break;
        case TK::SetDynamic: unionMarks(root, p, prefix.n, out); break;
        case TK::Zero:
          unionMarks(root, p, prefix.n, out);
          zeroMark(root, p, out);
          break;
        case TK::EndActive:
          unionMarks(root, p, prefix.n, out);
          out.push(CellVal{p, unionRec(~0ull)});
          break;
        case TK::Uninit: case TK::Padding: break;
        case TK::Build:
          unionMarks(root, p, prefix.n, out);
          if (buildZeroes(x)) zeroMark(root, p, out);
          if (!tempValsL(prog.inits.p + x.argsFrom, x.argsN, p, root, out)) return false;
          break;
        case TK::InThis: {
          const TExpr& y = prog.exprs[x.a];
          unionMarks(root, p, prefix.n, out);
          if (y.kind == TK::Build) {
            if (buildZeroes(y)) zeroMark(root, p, out);
            if (!tempValsL(prog.inits.p + y.argsFrom, y.argsN, p, root, out)) return false;
          } else if (y.kind == TK::Zero) {
            zeroMark(root, p, out);
          } else if (!inPlaceWrite(p, x.a, out)) {
            return false;
          }
          break;
        }
        default:
          unionMarks(root, p, prefix.n, out);
          if (x.kind == TK::Load && isClass(static_cast<TypeId>(x.value))) {
            CLoc l;
            if (!constPath(x.a, l) || !copyOf(l, p, out)) return false;
          } else if (!inPlaceWrite(p, inits[i].e, out)) {
            return false;
          }
      }
    }
    return true;
  }
  // constPathVar in Elab.lean: the variable and the path (outermost first) of a subobject named by a variable and
  // subscripts with constant indices, member and base class subobjects, and a comma's right operand.
  bool constPathVar(u32 e, lookup::VarId& id, Path& path) const {
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Var:
        if (x.obj.var.v == NONE) return false;
        id = x.obj.var;
        path = Path();
        return true;
      case TK::Comma: {
        u64 v;
        if (prog.exprs[x.a].kind != TK::Var && !constEval(x.a, v)) return false;
        return constPathVar(x.b, id, path);
      }
      case TK::Deref: {
        const TExpr& ix = prog.exprs[x.a];
        if (ix.kind != TK::Index || prog.exprs[ix.a].kind != TK::Decay) return false;
        u64 v;
        if (!constPathVar(prog.exprs[ix.a].a, id, path) || !constEval(ix.b, v)) return false;
        if (isSignedBasic(t, ix.basic2) && static_cast<long long>(v) < 0) return false;
        path = path.with(v > 0xffffffffull ? 0xffffffffu : static_cast<u32>(v));
        return !path.overflow;
      }
      case TK::Member: case TK::Base:
        if (!constPathVar(x.a, id, path)) return false;
        path = path.with(static_cast<u32>(x.value2));
        return !path.overflow;
      default: return false;
    }
  }
  // CVal.unionMember in Elab.lean (S57): the active member a union's record names, NONE for none (~0).
  static u32 unionMember(u64 v) { return static_cast<long long>(v) < 0 || v > 0xfffffffeull ? NONE : static_cast<u32>(v); }
  // unionActive in Elab.lean: the active member of the union at `pre` (its first `n` steps) of a constant object: that
  // of its last entry at or below it, a record at its own path (S57, CVal.unionRec) or a write through the member; its
  // first if there is none.
  u32 constActive(const Const& k, const Path& pre, u32 n) const {
    for (u32 c = 0; c < k.cellsN; c++) {
      const ConstCell& cell = constCells[k.cellsFrom + c];
      if (cell.pathN < n) continue;
      bool prefix = true;
      for (u32 i = 0; i < n && prefix; i++) prefix = constPaths[cell.pathFrom + i] == pre.p[i];
      if (!prefix) continue;
      if (cell.pathN == n) return cell.val == NONE ? unionMember(cell.v) : NONE;
      return constPaths[cell.pathFrom + n];
    }
    return 0;
  }
  // unionActive over the values of a temporary created within the evaluation, in the order of their writes (S48).
  u32 activeOf(const Vec<CellVal>& vals, const Path& pre, u32 n) const {
    for (u32 c = vals.n; c > 0; c--) {
      const Path& q = vals[c - 1].path;
      if (q.n < n) continue;
      bool prefix = true;
      for (u32 i = 0; i < n && prefix; i++) prefix = q.p[i] == pre.p[i];
      if (!prefix) continue;
      if (q.n == n) return vals[c - 1].v.k == CK::Int ? unionMember(vals[c - 1].v.v) : NONE;
      return q.p[n];
    }
    return 0;
  }
  // Layouts.isUnionAt in Types.lean (S57): whether the subobject at the first `n` steps of `p` of an object of type `ty`
  // is a union.
  bool unionAtPath(TypeId ty, const u32* p, u32 n) const {
    TypeId at = prog.layouts.typeAt(types, ty, p, n);
    if (types[at].kind != TyKind::Class) return false;
    const ClassLayout* c = prog.layouts.cls(types[at].cls);
    return c && c->isUnion;
  }
  static CVal unionRec(u64 k) {
    CVal c;
    c.v = k;
    return c;
  }
  // unionMarks in Elab.lean (S57): the records of the unions the initialization of the subobject at `p` of an object of
  // type `ty` goes through, from its step `from` on, each the member it initializes active.
  void unionMarks(TypeId ty, const Path& p, u32 from, Vec<CellVal>& out) const {
    for (u32 i = from; i < p.n; i++)
      if (unionAtPath(ty, p.p, i)) {
        Path q;
        for (u32 j = 0; j < i; j++) q = q.with(p.p[j]);
        out.push(CellVal{q, unionRec(p.p[i])});
      }
  }
  // zeroMark in Elab.lean (S57): the record a zero-initialization of the union at `p` gives, its first member active.
  void zeroMark(TypeId ty, const Path& p, Vec<CellVal>& out) const {
    TypeId at = prog.layouts.typeAt(types, ty, p.p, p.n);
    if (types[at].kind != TyKind::Class) return;
    const ClassLayout* c = prog.layouts.cls(types[at].cls);
    if (c && c->isUnion) out.push(CellVal{p, unionRec(c->membersN == 0 ? ~0ull : 0)});
  }
  // S57 (Consts.copyOf): whether the subobject at `src` of the object of type `ty` whose values are `active` reads (a
  // Const's or a temporary's) is within the active member of each union on its path.
  template <class F> bool withinActive(TypeId ty, const Path& src, F active) const {
    for (u32 i = 0; i < src.n; i++)
      if (unionAtPath(ty, src.p, i) && active(i) != src.p[i]) return false;
    return true;
  }
  bool cellOf(TypeId ty, const Vec<CellVal>& vals, const Path& path, CVal& out, NotConst* why = nullptr) const {
    if (why) *why = NotConst::Unknown;
    for (u32 i = 0; i < path.n; i++) {
      const Type& x = types[ty];
      if (x.kind == TyKind::Array) {
        if (path.p[i] >= x.bound) {
          if (why) *why = NotConst::Undefined;
          return false;
        }
        ty = x.inner;
      } else if (x.kind == TyKind::Class) {
        const ClassLayout* c = prog.layouts.cls(x.cls);
        if (!c) return false;
        if (c->isUnion && path.p[i] != activeOf(vals, path, i)) {
          if (why) *why = NotConst::Inactive;
          return false;
        }
        // a bit-field too (S49, before none); (S56) after a class's members, a virtual base class subobject of a most
        // derived object by its index (Layouts::typeAt), the canonical path constPath gives
        if (path.p[i] >= c->membersN + c->vbasesN) return false;
        ty = prog.layouts.typeAt(types, ty, &path.p[i], 1);
      } else {
        return false;
      }
    }
    if (types[ty].kind == TyKind::Array || types[ty].kind == TyKind::Class) return false;
    out = zeroOf(ty);
    for (u32 c = vals.n; c > 0; c--)
      if (samePath(vals[c - 1].path, path)) {
        out = vals[c - 1].v;
        break;
      }
    return true;
  }
  // constCell and cellWhy in Elab.lean: the value of the scalar at `path` in a constant object, or why there is
  // none (`why`): an index out of bounds (Undefined), a non-active member of a union (Inactive), else Unknown.
  bool constCell(const Const& k, const Path& path, CVal& out, NotConst* why = nullptr) const {
    if (why) *why = NotConst::Unknown;
    if (k.scalar) {
      if (path.n != 0) return false;
      out = cellValue(k.v, k.val);
      return true;
    }
    TypeId ty = k.ty;
    for (u32 i = 0; i < path.n; i++) {
      const Type& x = types[ty];
      if (x.kind == TyKind::Array) {
        if (path.p[i] >= x.bound) {
          if (why) *why = NotConst::Undefined;
          return false;
        }
        ty = x.inner;
      } else if (x.kind == TyKind::Class) {
        const ClassLayout* c = prog.layouts.cls(x.cls);
        if (!c) return false;
        if (c->isUnion && path.p[i] != constActive(k, path, i)) {
          if (why) *why = NotConst::Inactive;
          return false;
        }
        // a bit-field too (S49, before none); (S56) after a class's members, a virtual base class subobject of a most
        // derived object by its index (Layouts::typeAt), the canonical path constPath gives
        if (path.p[i] >= c->membersN + c->vbasesN) return false;
        ty = prog.layouts.typeAt(types, ty, &path.p[i], 1);
      } else {
        return false;
      }
    }
    if (types[ty].kind == TyKind::Array || types[ty].kind == TyKind::Class) return false;
    out = zeroOf(ty);
    for (u32 c = 0; c < k.cellsN; c++) {
      const ConstCell& cell = constCells[k.cellsFrom + c];
      if (cell.pathN != path.n) continue;
      bool same = true;
      for (u32 i = 0; i < path.n && same; i++) same = constPaths[cell.pathFrom + i] == path.p[i];
      if (same) {
        out = cellValue(cell.v, cell.val);
        break;
      }
    }
    return true;
  }

  // The case and default labels of a switch body, not entering nested switches
  // ([stmt.switch]/4).
  void labels(u32 id, Vec<u32>& cases, u32& defaults) const {
    const Stmt& x = ast.stmts[id];
    switch (x.kind) {
      case SKind::Case: cases.push(x.e); labels(x.s1, cases, defaults); break;
      case SKind::Default: defaults++; labels(x.s1, cases, defaults); break;
      case SKind::Block:
        for (u32 i = 0; i < x.listN; i++) labels(ast.lists[x.listFrom + i], cases, defaults);
        break;
      case SKind::If:
        labels(x.s1, cases, defaults);
        if (x.s2 != NONE) labels(x.s2, cases, defaults);
        break;
      case SKind::While: case SKind::Do: labels(x.s1, cases, defaults); break;
      case SKind::For: labels(x.s3, cases, defaults); break;
      default: break;
    }
  }

  // Whether the value `v` of type `from` is representable in `to`. An unsigned value above
  // the signed range fits only an unsigned 64-bit type.
  bool represents(Basic to, Basic from, u64 v) const {
    bool top = (v >> 63) != 0;
    if (top && !isSignedBasic(t, from)) return !isSignedBasic(t, to) && bitsOf(t, to) == 64;
    if (top) return isSignedBasic(t, to) && convertBits(t, to, v) == v;
    return convertBits(t, to, v) == v;
  }

  // The conversion of the integer `v` of type `from` to an enumeration.
  u32 enumConv(const EnumInfo& i, Basic from, u32 v) {
    u32 e = unB(TK::EnumConv, i.underlying, v);
    prog.exprs[e].basic2 = from;
    prog.exprs[e].flag = !i.fixed;
    prog.exprs[e].value = static_cast<u64>(i.lo);
    prog.exprs[e].value2 = i.hi;
    return e;
  }

  static u32 bitsFor(u64 n) {
    u32 b = 0;
    while (n) { b++; n >>= 1; }
    return b;
  }
  bool isNeg(u64 v, Basic b) const { return isSignedBasic(t, b) && (v >> 63); }
  // Mathematical order of two values with their types.
  bool less(u64 a, Basic ta, u64 b, Basic tb) const {
    bool na = isNeg(a, ta), nb = isNeg(b, tb);
    return na != nb ? na : a < b;
  }
  u64 maxBits(Basic b) const {
    if (b == Basic::Bool) return 1;
    u32 n = bitsOf(t, b) - (isSignedBasic(t, b) ? 1 : 0);
    return n >= 64 ? ~0ull : (1ull << n) - 1;
  }

  // An enum-specifier ([dcl.enum]): the values of the enumerators, the underlying type, the
  // range of values, and the names it declares.
  bool elabEnum(const EnumDef& d) {
    line = d.line;
    // [dcl.enum]/2: the enum-base names an integral type
    if (d.hasBase && !isIntTy(d.base)) return err("the underlying type of an enumeration must be integral");
    // [dcl.enum]/5: fixed if given, or if the enumeration is scoped (then int)
    bool fixed = d.isScoped || d.hasBase;
    Basic u0 = d.hasBase ? basicOf(d.base) : Basic::Int;
    static const Basic wider[] = {Basic::Int, Basic::UInt, Basic::Long, Basic::ULong, Basic::LLong, Basic::ULLong};
    struct Val { Str name; u64 v; Basic ty; };
    Vec<Val> vals;
    // Each enumerator's value and its type before the closing brace (/2, /5); earlier
    // enumerators are in scope with that type.
    u32 saved = scope, savedPoint = point;
    scope++;
    // [dcl.enum]/6: in its enumerator-list an enumeration whose underlying type is fixed is
    // complete, one whose underlying type is not fixed incomplete: the log has its completion
    // before the list or after it
    if (fixed) past(d.done);
    if (fixed) {
      enums.push(EnumInfo{d.id, d.isScoped, true, u0, 0, 0, {}});
      prog.layouts.enums.push(Layouts::EnumBase{d.id, u0});
    }
    bool good = true;
    for (u32 k = 0; k < d.n && good; k++) {
      const Enumerator& en = ast.enumerators[d.from + k];
      for (u32 j = 0; j < vals.n && good; j++)
        if (vals[j].name == en.name) good = err("duplicate enumerator");
      if (!good) break;
      u64 v = 0;
      Basic ty = fixed ? u0 : Basic::Int;
      if (en.init != NONE) {
        R r;
        u32 ev;
        Basic b;
        if (!expr(en.init, r)) { good = false; break; }
        // S52: a call of a constexpr function evaluated by the machine's constant mode (constInt)
        if (!intValue(rvalue(r), false, ev, b) || !constInt(ev, v)) {
          good = constStop(rvalue(r).e) && err("an enumerator value must be an integral constant expression");
          break;
        }
        if (fixed) {
          if (!represents(u0, b, v)) { good = err("the enumerator value does not fit the underlying type"); break; }
          v = convertBits(t, u0, v);
        } else {
          ty = b;
        }
      } else if (vals.n > 0) {
        u64 pv = vals[vals.n - 1].v;
        Basic pb = vals[vals.n - 1].ty;
        bool atMax = !isNeg(pv, pb) && pv == maxBits(pb);
        if (fixed) {
          if (atMax) { good = err("the enumerator value does not fit the underlying type"); break; }
          v = pv + 1;
        } else if (!atMax) {
          v = pv + 1;
          ty = pb;
        } else if (dialect.enumDoubleWidth) {
          // an unspecified type that can hold the value: in the Clang dialect the type of
          // twice the width and the same signedness, with the value wrapping when there is none
          bool sg = isSignedBasic(t, pb);
          u32 bits = bitsOf(t, pb);
          ty = bits == 8 ? (sg ? Basic::Short : Basic::UShort)
               : bits == 16 ? (sg ? Basic::Int : Basic::UInt)
               : bits == 32 ? (sg ? Basic::Long : Basic::ULong) : pb;
          v = bits >= 64 ? convertBits(t, pb, pv + 1) : pv + 1;
        } else {
          bool found = false;
          for (Basic b : wider)
            if (!found && pv != ~0ull && represents(b, Basic::ULLong, pv + 1)) {
              found = true;
              ty = b;
            }
          if (!found) { good = err("no integral type can represent the enumerator"); break; }
          v = pv + 1;
        }
      }
      vals.push(Val{en.name, v, ty});
      VarInfo info{en.name, lookup::VarId{}, true, types.basic(ty), false, scope};
      info.isEnumerator = true;
      info.value = v;
      u32 eid = ast.ids[d.idsFrom + k];
      past(eid);
      bind(eid, info);
    }
    popScope(saved);
    point = savedPoint;
    past(d.done);
    if (fixed) {
      enums.n--;
      prog.layouts.enums.n--;
    }
    EnumInfo info{d.id, d.isScoped, fixed, u0, 0, 0, {}};
    info.nsScope = enumNs(d.id);
    info.hasLink = d.hasLink;
    info.linkName = d.linkName;
    if (good) {
      // /7 and /8: an empty list is as a single enumerator with value 0
      u64 mn = 0, mx = 0;
      Basic tmn = Basic::Int, tmx = Basic::Int;
      for (u32 k = 0; k < vals.n; k++) {
        if (k == 0 || less(vals[k].v, vals[k].ty, mn, tmn)) { mn = vals[k].v; tmn = vals[k].ty; }
        if (k == 0 || less(mx, tmx, vals[k].v, vals[k].ty)) { mx = vals[k].v; tmx = vals[k].ty; }
      }
      bool negative = isNeg(mn, tmn);
      if (!fixed) {
        // /7: implementation-defined; as Clang and GCC, the first of these that holds every value
        static const Basic signedList[] = {Basic::Int, Basic::Long, Basic::LLong};
        static const Basic unsignedList[] = {Basic::UInt, Basic::ULong, Basic::ULLong};
        bool found = false;
        for (Basic b : negative ? signedList : unsignedList)
          if (!found && represents(b, tmn, mn) && represents(b, tmx, mx)) {
            found = true;
            info.underlying = b;
          }
        if (!found) good = err("no integral type can represent all the enumerator values");
        // /8: the values of the narrowest bit-field that holds every enumerator
        if (!negative) {
          u32 m = bitsFor(mx) < 1 ? 1 : bitsFor(mx);
          info.lo = 0;
          info.hi = m >= 64 ? ~0ull : (1ull << m) - 1;
        } else {
          u32 a = isNeg(mx, tmx) ? 0 : bitsFor(mx), b = bitsFor(~mn);
          u32 m = a > b ? a : b;
          info.lo = static_cast<long long>(~0ull << m);
          info.hi = (1ull << m) - 1;
        }
      }
    }
    if (good) {
      for (u32 k = 0; k < vals.n; k++)
        info.es.push(EnumInfo::Enumerator{vals[k].name, convertBits(t, info.underlying, vals[k].v)});
      enums.push(info);
      prog.layouts.enums.push(Layouts::EnumBase{d.id, info.underlying});
      // [basic.scope.scope]/4: an enumerator conflicts with a variable or an enumerator, and an
      // enumeration's name with an enumeration's name, that the innermost lookup found before it; an
      // enumeration and a variable, a data member or an enumerator of its name do not correspond
      // (`enum E { E };`)
      TypeId ety = types.enumT(d.id);
      // /5: after the closing brace each enumerator has the type of its enumeration, for a
      // using-declarator that names it through the enumeration ([namespace.udecl]/1), by its
      // declaration in the enumeration's scope
      for (u32 k = 0; k < info.es.n && k < d.n; k++) {
        VarInfo v{info.es[k].name, lookup::VarId{}, true, ety, false, scope};
        v.isEnumerator = true;
        v.value = info.es[k].v;
        bind(ast.ids[d.idsFrom + k], v);
      }
      auto bindNew = [&](u32 id, u32 prior, VarInfo v) {
        if (anyEntityOf(prior, v.isType)) return err("redeclaration of a name");
        // [namespace.udecl]/10
        if (v.isEnumerator && usingConflicts(prior, Denot::ofEnumr(v.ty))) return usingConflictErr(v.name);
        bind(id, v);
        return true;
      };
      if (d.name.n > 0) {
        VarInfo v{d.name, lookup::VarId{}, false, ety, false, scope};
        v.isType = true;
        good = bindNew(d.nameId, d.namePrior, v);
      }
      // /12: unscoped enumerators are also declared in the enclosing scope
      for (u32 k = 0; good && !d.isScoped && k < info.es.n && k < d.outerN; k++) {
        VarInfo v{info.es[k].name, lookup::VarId{}, true, ety, false, scope};
        v.isEnumerator = true;
        v.value = info.es[k].v;
        good = bindNew(ast.ids[d.outerFrom + k], ast.ids[d.outerPriorsFrom + k], v);
      }
    }
    free(vals.p);
    return good;
  }

  // The members of class `d` in declaration order, with the nested classes and enumerations it
  // defines among them ([class.mem.general]); mirrors elabItems in Elab.lean. A non-static data
  // member has a complete type (/20); a static data member's initializer is elaborated where it is
  // ([class.static.data]), its information collected in `sts`; a nested class is complete at its
  // closing brace (/11), its members having the access of members of this class
  // ([class.access.nest]/1); the enumerators of a member enumeration are members (/5), collected
  // in `ens`. The class scope as declared so far is a scope of its own, where the initializers of
  // static data members and of enumerators, which are not complete-class contexts, look names up.
  // A non-static data member or an unnamed bit-field, for layout (Field in Types.lean): its
  // width if it is a bit-field, else NONE.
  struct Field { TypeId ty; u32 width; bool named; u64 align = 0; };   // S77: align, Field.align in Types.lean
  // The point advanced past the events of the member using-declarator `u` of class `c`, one `memberUsing`
  // event for each declaration it names: analysis has reached its locus ([basic.scope.pdecl]/4), so a
  // search from there finds it ([class.member.lookup]/3; Env.pastUsings in Elab.lean).
  void pastUsing(ClassId c, const MemberUsing& u) {
    if (!lk) return;
    for (u32 i = 0; i < lk->log.size(); i++) {
      const lookup::Event& e = lk->log.v[i];
      if (e.tag != lookup::EventKind::MemberUsing || e.cls != c || !(e.name == u.name)) continue;
      for (u32 j = 0; j < u.namedN; j++)
        if (ast.ids[u.namedFrom + j] == e.target.v) {
          past(i);
          break;
        }
    }
  }
  // staticAssertVerdict and Env.staticAssert in Elab.lean ([dcl.pre]/13): the static_assert-declaration at the
  // point analysis has reached; nothing of it is kept.
  bool staticAssert(const StaticAssertD& a) {
    line = a.line;
    R r;
    u32 b;
    if (!expr(a.cond, r) || !toBool(r, b)) return false;
    u64 v;
    char m[700];
    if (constEval(b, v)) {
      if (v != 0) return true;
      if (a.hasMsg) snprintf(m, sizeof m, "static assertion failed: %.*s ([dcl.pre]/13)", (int)a.msgN, ast.text.p + a.msgFrom);
      else snprintf(m, sizeof m, "static assertion failed ([dcl.pre]/13)");
      return err(m);
    }
    NotConst why = whyNot(b, 1000);
    // S52: an evaluation that invokes a defined constexpr function is the machine's constant mode's (constCall)
    ConstResult cr;
    cr.why = why;
    if (machineCase(why) && !isConstAny(b)) {
      constCall(b, cr);
      if (cr.ok) {
        if (cr.v != 0) return true;
        if (a.hasMsg) snprintf(m, sizeof m, "static assertion failed: %.*s ([dcl.pre]/13)", (int)a.msgN, ast.text.p + a.msgFrom);
        else snprintf(m, sizeof m, "static assertion failed ([dcl.pre]/13)");
        return err(m);
      }
      why = cr.why;
    }
    if (why == NotConst::Unknown) {
      if (!constImpl(b)) return false;
      return err("the constant evaluation of the condition of a static_assert-declaration is not in the reference yet");
    }
    char mm[1400];
    if (why == NotConst::TempPtr || why == NotConst::DynUnknownVia || why == NotConst::ConstexprCall || why == NotConst::NotYet) {
      snprintf(mm, sizeof mm, "the constant evaluation of the condition of a static_assert-declaration is not in the reference yet: %s", resultMessage(cr));
      return err(mm);
    }
    snprintf(mm, sizeof mm, "the condition of the static_assert-declaration is not a constant expression: %s ([dcl.pre]/13)",
             resultMessage(cr));
    return err(mm);
  }
  bool elabItems(const ClassDef& d, Vec<StaticInfo>& sts, Vec<EnumMember>& ens, Vec<Field>& fields, u32 fuel) {
    u32 savedScope = scope, savedAccess = access.n;
    lookup::VarId savedIncomplete = incomplete;
    scope++;
    access.push(d.id);
    u32 total = d.n + d.staticsN + d.unnamedN, ni = 0, mi = 0, si = 0, ui = 0, fi = 0;
    bool good = true;
    // the member functions declared before the next item, after `k` data members and `n` nested
    // definitions (MethodDef.place), at their points of declaration ([basic.scope.pdecl]/1)
    // and the member using-declarators before it at their loci (/4)
    u32 uj = 0, aj = 0, wj = 0;
    // and the static_assert-declarations before it, where the class is incomplete and only the members declared
    // before them are bound ([class.mem.general]/8: not a complete-class context; Env.classAsserts)
    auto reach = [&](u32 k, u32 n) {
      while (fi < d.methodsN && ast.methods[d.methodsFrom + fi].place <= k && ast.methods[d.methodsFrom + fi].nplace <= n)
        declareMethod(d, ast.methods[d.methodsFrom + fi++]);
      while (uj < d.usingsN && ast.memberUsings[d.usingsFrom + uj].place <= k && ast.memberUsings[d.usingsFrom + uj].nplace <= n)
        pastUsing(d.id, ast.memberUsings[d.usingsFrom + uj++]);
      while (good && aj < d.assertsN && ast.asserts[d.assertsFrom + aj].place <= k && ast.asserts[d.assertsFrom + aj].nplace <= n)
        good = staticAssert(ast.asserts[d.assertsFrom + aj++]);
      // S79: the member class declarations with alignment-specifiers before it ([dcl.align]/6; Env.classFwds)
      while (good && wj < d.fwdsN && ast.classFwds[d.fwdsFrom + wj].place <= k && ast.classFwds[d.fwdsFrom + wj].nplace <= n) {
        const ClassFwdD& f = ast.classFwds[d.fwdsFrom + wj++];
        u32 ln = line;
        line = f.line;
        good = alignFwd(ClassId{f.cls}, f.alFrom, f.alN);
        if (good) line = ln;
      }
    };
    for (u32 k = 0; good; k++) {
      while (good && ni < d.nestedN && ast.nested[d.nestedFrom + ni].pos <= k) {
        reach(k, ni);
        if (!good) break;
        const NestedDef nd = ast.nested[d.nestedFrom + ni++];
        if (nd.isClass) {
          // a member class: [dcl.typedef]/5 restricts it as this class is (Env.linkedBy)
          bool savedL = linkedBy;
          Str savedN = linkedByName;
          u32 savedLn = linkedByLine;
          linkedBy = linkRoot(d, linkedByName, linkedByLine);
          good = elabClass(ast.classes[nd.index], fuel - 1);
          linkedBy = savedL;
          linkedByName = savedN;
          linkedByLine = savedLn;
          continue;
        }
        const EnumDef& ed = ast.enums[nd.index];
        good = elabEnum(ed);
        // the class it is a member of, for an unnamed one's name (unnamedIndex)
        for (u32 q = 0; good && q < enums.n; q++)
          if (enums[q].id == ed.id) enums[q].outer = d.id;
        const EnumInfo* ei = good && !ed.isScoped ? enumOf(types.enumT(ed.id)) : nullptr;
        for (u32 j = 0; ei && good && j < ei->es.n; j++) {
          VarInfo v{ei->es[j].name, lookup::VarId{}, true, types.enumT(ed.id), false, scope};
          v.isEnumerator = true;
          v.value = ei->es[j].v;
          // [class.mem.general]/8: a member is not declared twice
          bool dup = false;
          for (u32 q = 0; q < d.n; q++) dup |= ast.members[d.from + q].name == v.name;
          for (u32 q = 0; q < d.staticsN; q++) dup |= ast.members[d.staticsFrom + q].name == v.name;
          for (u32 q = 0; q < d.methodsN; q++) dup |= ast.methods[d.methodsFrom + q].name == v.name;
          for (u32 q = 0; q < ens.n; q++) dup |= ens[q].v.name == v.name;
          if (dup) { good = err("duplicate member"); break; }
          ens.push(EnumMember{v, nd.access});
          VarInfo b = v;
          b.acc = nd.access;
          b.owner = d.id;
          if (j < ed.outerN) bind(ast.ids[ed.outerFrom + j], b);
        }
      }
      if (!good || k == total) break;
      reach(k, ni);
      if (!good) break;
      bool named = mi < d.n && ast.members[d.from + mi].order == k;
      bool unnamed = !named && ui < d.unnamedN && ast.members[d.unnamedFrom + ui].order == k;
      bool isStatic = !named && !unnamed;
      const MemberDecl& m = named ? ast.members[d.from + mi++] : unnamed ? ast.members[d.unnamedFrom + ui++]
                                                               : ast.members[d.staticsFrom + si++];
      line = m.line;
      if (!isStatic) {
        if (!checkTy(m.ty)) { good = false; break; }
        // [class.mem.general]/20: a non-static data member does not have an incomplete type
        if (types[m.ty].kind != TyKind::Ref && !complete(m.ty)) { good = err("a member has an incomplete type"); break; }
        // [class.mem.general]/20: nor an abstract class type, nor an array of one
        if (isAbstract(m.ty)) { good = err("a member has an abstract class type"); break; }
        // its entity from its point of declaration on ([basic.scope.pdecl]/1), with its place among
        // the subobjects of the class: after the base class subobject, the first
        // ([class.derived.general]/2), and the members declared before it, of which an unnamed
        // bit-field is none ([class.bit]/2); analysis reaches the point past its event, so a search
        // from there finds it ([class.member.lookup]/3)
        u32 k = d.nbases + (named ? mi - 1 : 0);
        if (m.width == NONE) {
          if (!m.anon) {
            bind(m.id, dataEntity(d.id, m, k, NONE));
            past(m.id);
          } else if (const ClassInfo* u = clsOf(m.ty)) {
            // [class.union.anon]/1: the names of the members of an anonymous union member are bound
            // in the class scope, at its declaration; the union is complete at its closing brace
            // ([class.mem.general]/11)
            const ClassInfo uc = *u;
            for (u32 j = 0; j < m.anonN && j < uc.n; j++) {
              bind(ast.ids[m.anonFrom + j], anonEntity(d.id, m, k, uc.id, mem(uc, j), j));
              past(ast.ids[m.anonFrom + j]);
            }
          }
          // S77: the alignment its alignment-specifiers require ([dcl.align]/2 to /5), in its field (Field.align)
          u64 fa = 0;
          if (m.alignsN) {
            if (types[m.ty].kind == TyKind::Ref) {
              good = err("an alignment-specifier applied to a data member of reference type is not in the reference yet");
              break;
            }
            access.push(d.id);
            bool ok = alignOfSpecs(m.alignsFrom, m.alignsN, fa);
            access.n--;
            if (!ok) { good = false; break; }
            line = m.line;
            char what[200];
            snprintf(what, sizeof what, "the member '%.*s'", (int)m.name.n, m.name.p);
            if (!alignNotWeaker(what, m.ty, fa)) { good = false; break; }
          }
          fields.push(Field{m.ty, NONE, true, fa});
          continue;
        }
        // [class.bit]/1: of integral or enumeration type, its width an integral constant
        // expression, evaluated in the class scope as declared so far
        bool integral = types[m.ty].kind == TyKind::Basic && isInteger(basicOf(m.ty));
        if (!integral && !enumOf(m.ty)) { good = err("a bit-field has a type that is not integral or an enumeration"); break; }
        R r;
        if (!expr(m.width, r)) { good = false; break; }
        r = rvalue(r);
        u32 we;
        Basic wb;
        u64 v;
        if (!intValue(r, false, we, wb) || !constInt(we, v)) {   // S52: and calls of constexpr functions
          good = constStop(r.e) && err("the width of a bit-field must be an integral constant expression");
          break;
        }
        line = m.line;
        if (isSignedBasic(t, wb) && static_cast<long long>(v) < 0) { good = err("the width of a bit-field is negative"); break; }
        // /2: only an unnamed bit-field may have width zero, and it is not cv-qualified
        if (v == 0 && !unnamed) { good = err("a named bit-field has width zero"); break; }
        if (unnamed && m.c) { good = err("an unnamed bit-field with a const-qualified type"); break; }
        // S82: a bit-field wider than its type is well-formed ([class.bit]/1); from 128 bits on a policy limit (wideLimit in Elab.lean)
        if (v >= 128) { good = err("a bit-field of width 128 or more, whose layout the implementations give differently (a 128-bit integer type as the ABI's T'), is not in the reference yet"); break; }
        if (!unnamed) {
          bind(m.id, dataEntity(d.id, m, k, static_cast<u32>(v)));
          past(m.id);
        }
        fields.push(Field{m.ty, static_cast<u32>(v), !unnamed});
        continue;
      }
      // /3: a declaration that is not inline is not a definition and may have an incomplete type;
      // /4: a const one of integral or enumeration type may have an initializer whose clauses are
      // constant expressions; an inline one is a definition and may have one. Initializers are
      // elaborated here, in the class scope as declared so far, with the class incomplete.
      incomplete = lookup::VarId{};
      if (!checkTy(m.ty)) { good = false; break; }
      if (types.isBasic(m.ty, Basic::Void)) { good = err("a static data member has type void"); break; }
      TyKind mk_ = types[m.ty].kind;
      bool integral = (mk_ == TyKind::Basic && isInteger(types[m.ty].basic)) || mk_ == TyKind::Enum;
      if (m.isInline || m.init != NONE) {
        if (!m.isInline && !(m.c && integral)) {
          good = err("a static data member initialized in its class is neither inline nor a const integral");
          break;
        }
        VarDecl vd{m.name, m.c, m.ty, m.init, false, m.direct, false};
        vd.isConstexpr = m.isConstexpr;
        vd.id = m.id;
        vd.alignsFrom = m.alignsFrom;
        vd.alignsN = m.alignsN;
        // S77: the alignment its declaration in the class specifies ([dcl.align]/4, /5), for /6 at its definition
        u64 sal;
        if (!alignOfSpecs(m.alignsFrom, m.alignsN, sal)) { good = false; break; }
        line = m.line;
        lookup::VarId id;
        u32 from, n;
        TypeId ty;
        bool zero;
        // [basic.link]/5, /8: a static data member is the variable of its class and name
        if (!var(vd, true, lookup::VarKey::mkMember(d.id, m.name), id, ty, zero, from, n)) { good = false; break; }
        bool constant = false;
        for (u32 i = 0; i < consts.n; i++) constant |= consts[i].id == id;
        if (!m.isInline && !constant) {
          for (u32 i = 0; i < n; i++)
            if (!constStop(prog.inits[from + i].e)) { good = false; break; }
          if (good) good = err("the initializer of a static data member is not a constant expression");
          break;
        }
        if (!pushGlobal(TGlobal{Obj::ofVar(id), ty, from, n})) { good = false; break; }
        sts.push(StaticInfo{m.name, ty, m.c || arrayConst(ty), m.access, id, m.isInline, !m.isInline, m.isConstexpr, sal != 0, sal});
        bind(m.id, staticEntity(sts[sts.n - 1], d.id));
      } else {
        // a declaration only: the variable of its key, which its definition declares again
        // ([class.static.data]/3, [basic.link]/8)
        lookup::VarId id = declareVar(lookup::VarKey::mkMember(d.id, m.name));
        objTypes.push(ObjTy{Obj::ofVar(id), m.ty});
        u64 sal;
        if (!alignOfSpecs(m.alignsFrom, m.alignsN, sal)) { good = false; break; }
        line = m.line;
        if (types[m.ty].kind == TyKind::Ref && m.alignsN) {
          good = err("an alignment-specifier applied to a variable of reference type is not in the reference yet");
          break;
        }
        char what[200];
        snprintf(what, sizeof what, "'%.*s'", (int)m.name.n, m.name.p);
        if (!alignNotWeaker(what, m.ty, sal)) { good = false; break; }
        sts.push(StaticInfo{m.name, m.ty, m.c || arrayConst(m.ty), m.access, id, false, false, false, sal != 0, sal});
        bind(m.id, staticEntity(sts[sts.n - 1], d.id));
      }
    }
    if (good) reach(NONE, NONE);
    popScope(savedScope);
    access.n = savedAccess;
    incomplete = savedIncomplete;
    return good;
  }

  // A class-specifier ([class.pre], [class.mem.general]) up to its closing brace: the members,
  // its nested classes and enumerations, the layout, and the properties of the class that later
  // rules ask about. Its default member initializers and member function bodies are
  // complete-class contexts, elaborated by elabDmis and elabClassMethods once the outermost class
  // enclosing it is complete ([class.mem.general]/10).
  // A subobject `m` of class `d` of class type whose default constructor overload resolution finds
  // no usable candidate for, from the defaulted default constructor of `d`: none, deleted, or
  // inaccessible ([class.default.ctor]/2; defaultUnusable in Elab.lean).
  bool defaultUnusable(ClassId d, const MemberInfo& m) {
    const ClassInfo* mc = clsOf(scalarOf(m.ty));
    if (!mc || !mc->userCtors) return false;
    const ClassInfo c = *mc;
    u32 savedAccess = access.n, k;
    ClassId sb = subBase, sd = subDerived;
    access.push(d);
    subBase = m.base ? c.id : ClassId{};
    subDerived = d;
    Diag dd;
    bool ok = attempt([&] { return defaultCtor(c, k); }, dd);
    access.n = savedAccess;
    subBase = sb;
    subDerived = sd;
    return !ok;
  }
  // [class.prop]/2: the set M of a type, but for the type itself: the types of the subobjects
  // that can be at a zero offset in it other than base class subobjects.
  void msetOf(TypeId t, Vec<TypeId>& out, u32 fuel) {
    if (fuel == 0) return;
    if (isArray(t)) {
      out.push(types[t].inner);
      msetOf(types[t].inner, out, fuel - 1);
      return;
    }
    const ClassInfo* found = clsOf(t);
    if (!found) return;
    const ClassInfo c = *found;
    for (u32 j = 0; j < c.n; j++) {
      if (mem(c, j).base) continue;
      out.push(mem(c, j).ty);
      msetOf(mem(c, j).ty, out, fuel - 1);
      if (!c.isUnion) break;
    }
  }
  // [class.mi]/4, /6: the virtual base classes, direct and indirect, of the class `d` defines, in
  // inheritance graph order (Layouts.vbasesOf in Types.lean).
  void vbasesOf(const ClassDef& d, Vec<ClassId>& vbs) const {
    const Layouts& L = prog.layouts;
    auto addV = [&](ClassId v) {
      for (u32 i = 0; i < vbs.n; i++)
        if (vbs[i] == v) return;
      vbs.push(v);
    };
    for (u32 k = 0; k < d.nbases; k++) {
      if (d.baseVirtual[k]) addV(d.bases[k]);
      const ClassLayout* b = L.cls(d.bases[k]);
      for (u32 j = 0; b && j < b->vbasesN; j++) addV(L.vbase(*b, j));
    }
  }
  bool elabClass(const ClassDef& d, u32 fuel = 100000) {
    if (fuel == 0) return err("classes nested too deeply");
    line = d.line;
    // [basic.def.odr]/2: one definition in a translation unit
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == d.id) return err("redefinition of a class");
    if (d.impl) implClasses.push(d.id);
    // [class.mem.general]/8: a member is not declared twice, static or not
    for (u32 k = 0; k < d.n + d.staticsN; k++) {
      const MemberDecl& m = k < d.n ? ast.members[d.from + k] : ast.members[d.staticsFrom + k - d.n];
      line = m.line;
      // an anonymous union member has no name
      for (u32 j = 0; j < k && m.name.n > 0; j++) {
        const MemberDecl& o = j < d.n ? ast.members[d.from + j] : ast.members[d.staticsFrom + j - d.n];
        if (o.name == m.name) return err("duplicate member");
      }
    }
    line = d.line;
    // [class.static.data]/2: not in a local or unnamed class
    if (d.staticsN > 0 && (level > 0 || d.name.n == 0)) return err("a local or unnamed class cannot have a static data member");
    // [dcl.typedef]/5: an unnamed class with a typedef name for linkage purposes, and its member classes
    // recursively, declare only non-static data members, member enumerations and member classes, and have
    // no base class or default member initializer
    {
      Str rn;
      u32 rl = 0;
      const char* what = linkageViolation(d);
      if (what && linkRoot(d, rn, rl)) {
        char m[300];
        if (d.hasLink)
          snprintf(m, sizeof m, "the unnamed class with the typedef name for linkage purposes '%.*s' %s ([dcl.typedef]/5)", (int)rn.n, rn.p, what);
        else
          snprintf(m, sizeof m, "a member class of the unnamed class with the typedef name for linkage purposes '%.*s' %s ([dcl.typedef]/5, recursively)",
                   (int)rn.n, rn.p, what);
        line = rl;
        return err(m);
      }
    }
    // [class.derived.general]/2: each base class is a complete class
    for (u32 i = 0; i < d.nbases; i++)
      if (!classById(d.bases[i])) return err("the base class is incomplete here");
    // S77: the alignment the alignment-specifiers of its class-head require ([class.pre]/2, [dcl.align]/2 to /4), evaluated where
    // the class-head is; every earlier declaration `class-key attribute-specifier-seq identifier ;` of it with alignment-specifiers
    // specifies the same ([dcl.align]/6; elabClass in Elab.lean)
    u64 calign;
    {
      u32 ln = line;
      if (!alignOfSpecs(d.alignsFrom, d.alignsN, calign)) return false;
      line = ln;
      for (u32 i = 0; i < fwdCls.n; i++)
        if (fwdCls[i] == d.id && fwdVals[i] != calign) {
          char m[300];
          snprintf(m, sizeof m, "the definition of '%.*s' does not specify the alignment a declaration of it specifies ([dcl.align]/6)", (int)d.name.n, d.name.p);
          return err(m);
        }
    }
    // its member using-declarators ([namespace.udecl]/3): what only semantic analysis tells of the
    // declarations each names (elabClass in Elab.lean)
    // /11: whether a using-declarator of the class names none of the base member function of event `i`:
    // considered as a member of the class, it corresponds to a function the class declares (usingHidden in
    // Elab.lean)
    auto usingHidden = [&](u32 i) {
      ClassId bo;
      const MethodInfo* b = methodOf(i, bo);
      bool hide = false;
      for (u32 k = 0; b && k < d.methodsN && !hide; k++) {
        const MethodDef& md = ast.methods[d.methodsFrom + k];
        if (md.ctor || md.dtor || !(md.name == b->name) || md.paramsN != b->paramsN) continue;
        bool same = true;
        for (u32 p = 0; same && p < md.paramsN; p++) same = ast.params[md.paramsFrom + p].ty == methodParams[b->paramsFrom + p];
        hide = same && (md.isStatic || b->isStatic || lookup::objectCorresponds(md.c, b->c, md.rq, b->rq));
      }
      return hide;
    };
    // /8 for the member functions they name, after /11's hiding (checkUsingDuplicates in Elab.lean): a member
    // function named by two of them, at the second; a hidden one is named by neither
    for (u32 ui = 0; ui < d.usingsN; ui++) {
      const MemberUsing& u = ast.memberUsings[d.usingsFrom + ui];
      for (u32 i = 0; i < u.namedN; i++) {
        u32 f = ast.ids[u.namedFrom + i];
        ClassId bo;
        if (!methodOf(f, bo) || usingHidden(f)) continue;
        for (u32 uj = 0; uj < ui; uj++) {
          const MemberUsing& w = ast.memberUsings[d.usingsFrom + uj];
          for (u32 j = 0; j < w.namedN; j++)
            if (ast.ids[w.namedFrom + j] == f) {
              line = u.line;
              char m[400];
              lookup::memberUsingDuplicate(m, sizeof m, u.name);
              return err(m);
            }
        }
      }
    }
    for (u32 ui = 0; ui < d.usingsN; ui++) {
      const MemberUsing& u = ast.memberUsings[d.usingsFrom + ui];
      line = u.line;
      char m[400];
      // /14: every declaration it names is accessible at its point; /11: it does not name the base
      // member functions that, considered as members of the class, correspond to a function the class
      // declares
      for (u32 i = 0; i < u.inacN; i++) {
        if (!usingHidden(ast.ids[u.inacFrom + i])) {
          lookup::usingInaccessibleMessage(m, sizeof m, u.name);
          return err(m);
        }
      }
      if (ambiguousRef(u.found)) return ambiguousRefErr(u.name);
      bool notEnum = false;
      for (u32 i = 0; i < u.namedN; i++) notEnum |= !namesEnumerator(ast.ids[u.namedFrom + i]);
      // /3: through a nested-name-specifier that names no base class, only enumerators
      if (!u.base && notEnum) {
        lookup::memberUsingNotBase(m, sizeof m, u.name);
        return err(m);
      }
    }
    line = d.line;
    // the members in declaration order, with the nested classes and enumerations among them
    Vec<StaticInfo> sts;
    Vec<EnumMember> ens;
    Vec<Field> fields;
    // analysis has reached the class-head: the start of the definition, which gives the base class
    // (View), precedes the point ([class.derived.general]/2)
    if (lk) past(lk->definitionOf(d.id).v);
    // a name in the member-specification denotes a member declared before it
    // ([class.member.lookup]/3), its member functions among them, each declared at its point of
    // declaration among the members (declareMethod); [basic.link]/8: each member function the class
    // declares is a function of the table, decided from its key there, before any ID naming it is
    // stored (MODEL.md 3), in declaration order; the implicitly declared ones follow (below)
    u32 fnsFrom = classFns.n;
    bool itemsOk = elabItems(d, sts, ens, fields, fuel);
    if (!itemsOk) {
      free(sts.p);
      free(ens.p);
      free(fields.p);
      return false;
    }
    if (d.isUnion) {
      u32 inits = 0;
      for (u32 k = 0; k < d.n; k++) {
        const MemberDecl& m = ast.members[d.from + k];
        line = m.line;
        // [class.union.general]/4: no member of reference type
        if (types[m.ty].kind == TyKind::Ref) return err("a union with a member of reference type");
        inits += m.init != NONE;
        // S60: a member of class type whose copy constructor, assignment operator or destructor is not trivial, or
        // whose destructor is deleted or not public, makes the union's special member functions what
        // [class.default.ctor]/2, [class.copy.ctor]/10, [class.copy.assign]/7 and [class.dtor]/7 say of variant members
        // (below); S13's stop is gone
      }
      line = d.line;
      // [class.union.anon]/4: at most one variant member with a default member initializer
      if (inits > 1) return err("more than one member of the union has a default member initializer");
    }
    // [class.union.anon]/1: the members of an anonymous union member are named as members, so
    // [class.mem.general]/8 counts them
    u32 anFrom = anonNames.n;
    for (u32 k = 0; k < d.n; k++) {
      const MemberDecl& m = ast.members[d.from + k];
      if (!m.anon) continue;
      const ClassInfo* u = classById(types[m.ty].cls);
      for (u32 j = 0; u && j < u->n; j++) {
        Str n = mem(*u, j).name;
        bool dup = false;
        for (u32 q = 0; q < d.n; q++) dup |= ast.members[d.from + q].name == n;
        for (u32 q = 0; q < d.staticsN; q++) dup |= ast.members[d.staticsFrom + q].name == n;
        for (u32 q = 0; q < d.methodsN; q++) dup |= ast.methods[d.methodsFrom + q].name == n;
        for (u32 q = 0; q < ens.n; q++) dup |= ens[q].v.name == n;
        for (u32 q = anFrom; q < anonNames.n; q++) dup |= anonNames[q].name == n;
        if (dup) {
          anonNames.n = anFrom;
          return err("duplicate member");
        }
        anonNames.push(AnonName{n, mem(*u, j).ty, mem(*u, j).c});
      }
    }
    anonNames.n = anFrom;
    u32 sFrom = staticInfos.n;
    for (u32 i = 0; i < sts.n; i++) staticInfos.push(sts[i]);
    u32 sN = sts.n;
    free(sts.p);
    free(ens.p);
    // member functions: [class.mem.general]/8, a member is not declared twice;
    // [basic.scope.scope]/6, a function does not share its name with a data member;
    // [basic.scope.scope]/3, /4: two member functions of one name with the same parameter-type-list
    // correspond, and so declare the member twice ([class.mem.general]/8), unless both are
    // non-static and their object parameters do not correspond: their cv-qualifications differ, or
    // both have ref-qualifiers and these differ. Other declarations of the name are overloads.
    u32 mFrom = methodInfos.n;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (m.ctor || m.dtor || m.name == Str("operator=")) continue;
      line = m.line;
      for (u32 j = 0; j < d.n; j++)
        if (ast.members[d.from + j].name == m.name) { methodInfos.n = mFrom; return err("duplicate member"); }
      for (u32 j = 0; j < d.staticsN; j++)
        if (ast.members[d.staticsFrom + j].name == m.name) { methodInfos.n = mFrom; return err("duplicate member"); }
      // [class.static.mfct]/2 (note), [dcl.fct]/11: a static member function has no cv-qualifier
      // and no ref-qualifier
      if (m.isStatic && m.c) { methodInfos.n = mFrom; return err("a static member function cannot be const"); }
      if (m.isStatic && m.rq >= 0) { methodInfos.n = mFrom; return err("a static member function cannot have a ref-qualifier"); }
      for (u32 j = mFrom; j < methodInfos.n; j++)
        if (methodInfos[j].name == m.name) {
          const MethodInfo& o = methodInfos[j];
          bool same = o.paramsN == m.paramsN;
          for (u32 i = 0; same && i < m.paramsN; i++) same = methodParams[o.paramsFrom + i] == ast.params[m.paramsFrom + i].ty;
          if (same && (o.isStatic || m.isStatic || (o.c == m.c && (o.rq == m.rq || o.rq < 0 || m.rq < 0)))) {
            methodInfos.n = mFrom;
            return err("duplicate member");
          }
        }
      if (!checkTy(m.ret)) { methodInfos.n = mFrom; return false; }
      if (!checkZeroBound(m.paramsFrom, m.paramsN)) { methodInfos.n = mFrom; return false; }
      for (u32 i = 0; i < m.paramsN; i++)
        if (!checkTy(ast.params[m.paramsFrom + i].ty)) { methodInfos.n = mFrom; return false; }
      TyKind rk = types[m.ret].kind;
      if (rk == TyKind::Array || rk == TyKind::Func) {   // [dcl.fct]/11
        methodInfos.n = mFrom;
        return err("a function cannot return an array or a function");
      }
      // [dcl.fct.def.default]/1: only a special member function is explicitly defaulted
      if (m.defaulted) { methodInfos.n = mFrom; return err("a function that is not a special member function cannot be defaulted"); }
      MethodInfo mi{m.name, m.ret, methodParams.n, m.paramsN, m.c, m.access, m.deleted, m.isStatic, m.rq,
                    classFns[fnsFrom + k], m.id};
      mi.retConst = m.retConst;
      mi.isConstexpr = m.isConstexpr;
      mi.delHas = m.delHas; mi.delFrom = m.delFrom; mi.delN = m.delN;
      mi.virt = m.virt;
      mi.pure = m.pure;
      mi.final_ = m.final_;
      for (u32 i = 0; i < m.paramsN; i++) {
        TypeId pt = ast.params[m.paramsFrom + i].ty;
        if (types.isBasic(pt, Basic::Void)) { methodInfos.n = mFrom; return err("a parameter cannot have type void"); }
        methodParams.push(pt);
      }
      methodInfos.push(mi);
    }
    // [class.virtual]/2: the virtual functions of the base class subobjects, each entry with its final
    // overrider in its base class, for its subobject of the base, now by its canonical path in a most
    // derived object of this class (liftSub; MODEL.md 14 [I]), so a shared virtual base class subobject
    // has the entries of each direct base class that has it
    u32 mlen = d.nbases + d.n;
    Vec<ClassId> vbaseOrder;
    vbasesOf(d, vbaseOrder);
    Vec<Virtual> baseV;
    for (u32 b = 0; b < d.nbases; b++)
      if (const ClassInfo* bci = classById(d.bases[b]))
        if (const ClassLayout* bl = prog.layouts.cls(d.bases[b]))
          for (u32 i = 0; i < bci->vN; i++) {
            Virtual v = virtuals[bci->vFrom + i];
            v.sub = liftSub(prog.layouts, mlen, vbaseOrder, *bl, b, d.baseVirtual[b], v.sub);
            v.thisP = liftSub(prog.layouts, mlen, vbaseOrder, *bl, b, d.baseVirtual[b], v.thisP);
            baseV.push(v);
          }
    u32 bvN = baseV.n;
    // whether one subobject is a base class subobject of another, by their canonical paths
    auto below = [&](const BasePath& a, const BasePath& b) {
      return subBelow(types, prog.layouts, mlen, vbaseOrder, d.bases, d.nbases, a, b);
    };
    // [class.virtual]/2: a member function that corresponds to a virtual function of a base class
    // overrides it (overridesVirtual)
    auto corresponds = [&](lookup::FunId m, const Virtual& v) { return overridesVirtual(m, v); };
    // /8: the return type of an overrider is the overridden function's, or covariant with it: pointers
    // or lvalue references to classes, the overridden function's class the overrider's or an
    // unambiguous base class of it accessible in the overrider's class, no more cv-qualified than
    // the overridden function's; /9: a class other than the overridden function's complete at the
    // locus of the overriding declaration or the class itself
    auto retOk = [&](const MethodInfo& m, const Virtual& v) {
      if (m.ret == v.ret && m.retConst == v.retConst) return true;
      // the return types differ in their top-level const ([dcl.fct]/1)
      if (m.ret == v.ret) return err("the return type differs from that of the function it overrides");
      const Type& a = types[m.ret];
      const Type& b = types[v.ret];
      if (!(a.kind == b.kind && (a.kind == TyKind::Ptr || a.kind == TyKind::Ref) && isClass(a.inner) && isClass(b.inner)))
        return err("the return type differs from that of the function it overrides");
      if (a.c && !b.c) return err("the return type is more cv-qualified than that of the function it overrides");
      ClassId x = types[a.inner].cls, y = types[b.inner].cls;
      if (!(x == d.id) && !(lk && lk->isComplete(x, m.id != NONE ? m.id + 1 : point)))
        return err("the class in the return type is incomplete at its declaration");
      u32 saved = access.n;
      pushMemberCtx(d.id);
      BasePath py;
      bool ok = reaches(x, y), unamb = ok && pathOf(x, y, py), acc = ok && baseOk(y, x);
      access.n = saved;
      if (!ok) return err("the return type is not covariant with that of the function it overrides");
      if (!unamb) return err("the class in the return type of the function it overrides is an ambiguous base class");
      if (!acc) return err("the class in the return type of the function it overrides is an inaccessible base class");
      return true;
    };
    // which virtual functions of the base classes each member function overrides, and the checks
    // overriding makes; a function that overrides one is virtual (/1)
    for (u32 k = 0, j = mFrom; k < d.methodsN; k++) {
      const MethodDef& md = ast.methods[d.methodsFrom + k];
      if (md.ctor || md.dtor || md.name == Str("operator=")) continue;
      MethodInfo& m = methodInfos[j++];
      line = md.line;
      bool any = false;
      for (u32 i = 0; i < bvN; i++) any |= corresponds(m.fn, baseV[i]);
      bool virt = md.virt || any;
      // [I] [class.virtual]/1 makes only a non-static member function virtual, as its notes /11 and
      // [class.static.mfct]/2 say, so a static one that would override a virtual function is ill-formed
      if (m.isStatic && any) { methodInfos.n = mFrom; return err("a static member function overrides a virtual function"); }
      if (d.isUnion && virt) { methodInfos.n = mFrom; return err("a union has no virtual functions"); }   // [class.union.general]/4
      if (md.pure && !virt) { methodInfos.n = mFrom; return err("a pure-specifier on a function that is not virtual"); }   // [class.mem.general]/17
      if ((md.override_ || md.final_) && !virt) { methodInfos.n = mFrom; return err("a virt-specifier on a function that is not virtual"); }   // /19
      if (md.override_ && !any) { methodInfos.n = mFrom; return err("a function marked override overrides no member function of a base class"); }   // [class.virtual]/5
      // [except.spec]/5: an overrider of a virtual function with a non-throwing exception specification
      // has one too, unless it is deleted. Only `noexcept` gives a member function other than a destructor
      // one (/4), which a program cannot write yet, so a program's overrider without it is
      // potentially-throwing: ill-formed, exactly
      if (!md.noexcept_ && !md.deleted)
        for (u32 i = 0; i < bvN; i++)
          if (corresponds(m.fn, baseV[i]) && isNothrow(baseV[i].fn)) {
            methodInfos.n = mFrom;
            return err("a function has a potentially-throwing exception specification and overrides a virtual function with a non-throwing one ([except.spec]/4, /5)");
          }
      for (u32 i = 0; i < bvN; i++) {
        const Virtual v = baseV[i];
        if (!corresponds(m.fn, v)) continue;
        if (v.final_) { methodInfos.n = mFrom; return err("a function overrides a function marked final"); }   // /4
        if (v.rq != m.rq) { methodInfos.n = mFrom; return err("the ref-qualifier differs from that of the function it overrides"); }   // /7
        if (v.deleted != m.deleted) { methodInfos.n = mFrom; return err("a function and the function it overrides are not both deleted"); }   // /17
        if (!retOk(m, v)) { methodInfos.n = mFrom; return false; }
      }
      m.virt = virt;
    }
    line = d.line;
    // constructors ([class.ctor]): those the class declares, each identified by its position
    TypeId cty = types.classT(d.id);
    auto isCopyParams = [&](const MethodDef& m) {
      if (m.paramsN != 1) return false;
      TypeId pt = ast.params[m.paramsFrom].ty;
      return types[pt].kind == TyKind::Ref && types[pt].inner == cty && !types.isRvalueRef(pt);
    };
    // S91, [class.copy.ctor]/2: `X&&` or `const X&&`
    auto isMoveParams = [&](const MethodDef& m) {
      if (m.paramsN != 1) return false;
      TypeId pt = ast.params[m.paramsFrom].ty;
      return types.isRvalueRef(pt) && types[pt].inner == cty;
    };
    u32 nUser = 0;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!m.ctor) continue;
      line = m.line;
      if (!checkZeroBound(m.paramsFrom, m.paramsN)) return false;
      for (u32 i = 0; i < m.paramsN; i++) {
        TypeId pt = ast.params[m.paramsFrom + i].ty;
        if (!checkTy(pt)) return false;
        if (types.isBasic(pt, Basic::Void)) return err("a parameter cannot have type void");
      }
      // [class.mem.general]/8: a member is not declared twice
      for (u32 j = 0; j < k; j++) {
        const MethodDef& o = ast.methods[d.methodsFrom + j];
        if (!o.ctor || o.paramsN != m.paramsN) continue;
        bool same = true;
        for (u32 i = 0; same && i < m.paramsN; i++) same = ast.params[o.paramsFrom + i].ty == ast.params[m.paramsFrom + i].ty;
        if (same) return err("a constructor is declared twice");
      }
      // [class.copy.ctor]/5: a constructor whose only parameter is of its class type
      if (m.paramsN == 1 && ast.params[m.paramsFrom].ty == cty) return err("a constructor cannot take its own class by value");
      // [dcl.fct.def.default]/1: only a special member function is defaulted: a default, copy or move constructor (S91)
      if (m.defaulted && m.paramsN != 0 && !isCopyParams(m) && !isMoveParams(m))
        return err("only a default, copy or move constructor can be defaulted ([dcl.fct.def.default]/1)");
      // S91, [dcl.fct.def.default]/2: a defaulted move constructor has the type `X(X&&)` of the implicitly declared one
      if (m.defaulted && isMoveParams(m) && types[ast.params[m.paramsFrom].ty].c) {
        char msg[400];
        snprintf(msg, sizeof msg, "a defaulted move constructor takes 'const %.*s&&', where the implicitly declared one would take '%.*s&&' ([dcl.fct.def.default]/2)",
                 (int)d.name.n, d.name.p, (int)d.name.n, d.name.p);
        return err(msg);
      }
      nUser++;
    }
    // [class.dtor]/4: one destructor; /2: else one implicitly declared
    u32 nDtor = 0;
    bool userDtor = false, dtorDeclDeleted = false, dtorConstexpr = false;
    bool dtorDelHas = false;   // S89: its deleted destructor's unevaluated-string
    u32 dtorDelFrom = 0, dtorDelN = 0;
    Access dtorAccess = Access::Public;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!m.dtor) continue;
      dtorConstexpr |= m.isConstexpr;
      line = m.line;
      if (++nDtor > 1) return err("a destructor is declared twice");   // [class.mem.general]/8
      // user-provided: not defaulted or deleted on its first declaration ([dcl.fct.def.default]/5)
      if (!m.defaulted && !m.deleted) userDtor = true;
      if (m.deleted) { dtorDeclDeleted = true; dtorDelHas = m.delHas; dtorDelFrom = m.delFrom; dtorDelN = m.delN; }
      dtorAccess = m.access;
    }
    // [class.virtual]/2: the destructor, declared or implicitly declared, corresponds to the
    // destructor of a base class ([basic.scope.scope]/4) and so overrides it if that is virtual
    const Virtual* baseDtorV = nullptr;
    for (u32 i = 0; i < bvN; i++)
      if (baseV[i].dtor) baseDtorV = &baseV[i];
    bool dtorVirtual = baseDtorV != nullptr, dtorPure = false, dtorFinal = false;
    for (u32 k = 0; k < d.methodsN; k++)
      if (ast.methods[d.methodsFrom + k].dtor) {
        dtorVirtual |= ast.methods[d.methodsFrom + k].virt;
        dtorPure |= ast.methods[d.methodsFrom + k].pure;
        dtorFinal |= ast.methods[d.methodsFrom + k].final_;
      }
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!m.dtor) continue;
      line = m.line;
      if (m.pure && !dtorVirtual) return err("a pure-specifier on a destructor that is not virtual");   // [class.mem.general]/17
      if ((m.override_ || m.final_) && !dtorVirtual) return err("a virt-specifier on a destructor that is not virtual");   // /19
      if (m.override_ && !baseDtorV) return err("the destructor is marked override and overrides no destructor of a base class");   // [class.virtual]/5
    }
    line = d.line;
    for (u32 i = 0; i < bvN; i++)
      if (baseV[i].dtor && baseV[i].final_) return err("the destructor overrides a destructor marked final");   // [class.virtual]/4
    if (d.isUnion && dtorVirtual) return err("a union has no virtual functions");   // [class.union.general]/4
    // [class.virtual]/1: a polymorphic class, which has a virtual function, its own or a base class's
    bool poly = bvN > 0 || dtorVirtual;
    for (u32 j = mFrom; j < methodInfos.n; j++) poly |= methodInfos[j].virt;
    // [class.mi]/4, [class.base.init]/15: its virtual base classes in the order of their initialization,
    // [I] each once the depth-first traversal has left it (ClassInfo.vinit)
    u32 vinitFrom = vinitData.n;
    for (u32 k = 0; k < d.nbases; k++) {
      auto add = [&](ClassId v) {
        for (u32 i = vinitFrom; i < vinitData.n; i++)
          if (vinitData[i] == v) return;
        vinitData.push(v);
      };
      const ClassInfo* bi = classById(d.bases[k]);
      for (u32 i = 0; bi && i < bi->vinitN; i++) add(vinitData[bi->vinitFrom + i]);
      if (d.baseVirtual[k]) add(d.bases[k]);
    }
    u32 vinitN = vinitData.n - vinitFrom;
    // [class.virtual]/2: the table of final overriders (overriderTable in Elab.lean): one entry for each
    // virtual function of each base class subobject (groupSubs), whose final overrider is the class's own
    // function that overrides it, else the one final overrider the direct base classes that have the
    // subobject give (resolveEntry), then the class's own virtual functions, each its own final overrider
    // (the destructor's by its function `dtorFn`); `conflict`, a function of a subobject with more than
    // one final overrider (overriderConflicts)
    auto buildTable = [&](lookup::FunId dtorFn, bool dtorDel, Vec<Virtual>& out, bool& conflict, bool& conflictDtor) {
      Vec<Virtual> own;
      for (u32 j = mFrom; j < methodInfos.n; j++) {
        const MethodInfo& m = methodInfos[j];
        if (m.virt) {
          own.push(Virtual{m.fn, d.id, false, m.rq, m.ret, m.deleted, m.final_, m.pure, m.fn, d.id, m.ret, m.pure});
          own[own.n - 1].retConst = m.retConst;
        }
      }
      TypeId vt = types.basic(Basic::Void);
      if (dtorVirtual) own.push(Virtual{dtorFn, d.id, true, -1, vt, dtorDel, dtorFinal, dtorPure, dtorFn, d.id, vt, dtorPure});
      conflict = conflictDtor = false;
      for (u32 i = 0; i < bvN; i++) {
        bool first = true;
        for (u32 j = 0; j < i && first; j++) first = !(baseV[j].fn == baseV[i].fn && baseV[j].sub == baseV[i].sub);
        if (!first) continue;
        Virtual v = baseV[i];
        const Virtual* o = nullptr;
        for (u32 q = 0; q < own.n && !o; q++)
          if (v.dtor ? own[q].dtor : !own[q].dtor && corresponds(own[q].fn, v)) o = &own[q];
        if (o) {
          v.over = o->over;
          v.overCls = o->overCls;
          v.overRet = o->overRet;
          v.overPure = o->overPure;
        } else {
          Vec<Virtual> cands, fin;
          for (u32 j = i; j < bvN; j++)
            if (baseV[j].fn == v.fn && baseV[j].sub == v.sub) cands.push(baseV[j]);
          finalOverriders(cands, below, fin);
          if (fin.n == 1) {
            v.over = fin[0].over;
            v.overCls = fin[0].overCls;
            v.overRet = fin[0].overRet;
            v.overPure = fin[0].overPure;
            v.thisP = fin[0].thisP;
            v.retCls = fin[0].retCls;
            v.retPath = fin[0].retPath;
          } else if (fin.n > 1 && !conflict) {
            conflict = true;
            conflictDtor = v.dtor;
          }
          free(cands.p);
          free(fin.p);
        }
        out.push(v);
      }
      for (u32 q = 0; q < own.n; q++) out.push(own[q]);
      free(own.p);
    };
    // [class.virtual]/2: a virtual function of a base class subobject with more than one final overrider,
    // which only a shared virtual base class subobject can have, makes the class ill-formed, unless the
    // class's own function overrides it (the examples of /14: `Error`, `Okay`); [class.abstract]/4:
    // abstract if the final overrider of a virtual function, for some subobject, is pure
    bool abstract = false;
    {
      Vec<Virtual> table0;
      bool conflict, conflictDtor;
      buildTable(lookup::FunId{0}, dtorDeclDeleted, table0, conflict, conflictDtor);
      for (u32 i = 0; i < table0.n; i++) abstract |= table0[i].overPure;
      free(table0.p);
      if (conflict)
        return err(conflictDtor ? "a virtual destructor of a base class subobject has more than one final overrider in the class"
                                : "the virtual function of a base class subobject has more than one final overrider in the class");
    }
    // [special]/7: its potentially constructed subobjects include its virtual base classes only if it
    // is not abstract (pcs in Elab.lean)
    u32 pcsVN = abstract ? 0 : vinitN;
    // assignment operators ([over.assign], [class.copy.assign]): those the class declares
    auto isCopyParam = [&](TypeId pt) {
      return pt == cty || (types[pt].kind == TyKind::Ref && types[pt].inner == cty && !types.isRvalueRef(pt));
    };
    u32 nAssign = 0;
    bool userCopyAssign = false, userMoveAssign = false;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!(m.name == Str("operator="))) continue;
      line = m.line;
      // [over.assign]/1: a non-static member function with exactly one non-object parameter
      if (m.paramsN != 1) return err("an assignment operator takes exactly one parameter");
      TypeId pt = ast.params[m.paramsFrom].ty;
      if (!checkZeroBound(m.paramsFrom, m.paramsN) || !checkTy(pt) || !checkTy(m.ret)) return false;
      TyKind rk = types[m.ret].kind;
      if (rk == TyKind::Array || rk == TyKind::Func) return err("a function cannot return an array or a function");   // [dcl.fct]/11
      if (types.isBasic(pt, Basic::Void)) return err("a parameter cannot have type void");
      // [basic.scope.scope]/3, /4, [class.mem.general]/8, as for the other member functions
      for (u32 j = 0; j < k; j++) {
        const MethodDef& o = ast.methods[d.methodsFrom + j];
        if (o.name == Str("operator=") && o.paramsN == 1 && ast.params[o.paramsFrom].ty == pt && o.c == m.c &&
            (o.rq == m.rq || o.rq < 0 || m.rq < 0))
          return err("an assignment operator is declared twice");
      }
      // [dcl.fct.def.default]/2: an explicitly defaulted assignment operator may have the `&` ref-qualifier, not `&&` (S89)
      if (m.defaulted && m.rq == 1)
        return err("a defaulted assignment operator has the ref-qualifier '&&', which the implicitly declared one does not have ([dcl.fct.def.default]/2: it may have '&')");
      // [dcl.fct.def.default]/2: a defaulted copy assignment operator has the type of the implicit
      // one, `X& (const X&)`, but for a parameter `X&`; S91: a defaulted move assignment operator `X& (X&&)` (/5)
      if (m.defaulted && !(m.ret == types.ref(false, cty) && !m.c &&
                           (pt == types.ref(true, cty) || pt == types.ref(false, cty) || pt == types.ref(false, cty, true))))
        return err("a defaulted assignment operator does not have the type of the implicitly declared one");
      if (isCopyParam(pt)) userCopyAssign = true;
      if (types.isRvalueRef(pt) && types[pt].inner == cty) userMoveAssign = true;   // S91, [class.copy.assign]/3
      nAssign++;
    }
    line = d.line;
    // the base class subobjects are the first subobjects, in the order of the base-specifiers
    // ([class.derived.general]/2)
    Vec<MemberDecl> ms;
    for (u32 i = 0; i < d.nbases; i++) {
      MemberDecl bm{Str("", 0), false, types.classT(d.bases[i]), d.baseAccess[i], d.line, NONE, false};
      bm.base = true;
      bm.virt = d.baseVirtual[i];
      ms.push(bm);
    }
    // [special]/7: the virtual base classes are potentially constructed subobjects too, of a class that
    // is not abstract (`pcsVN`); the places of the direct ones stand for them among the members (pcs in
    // Elab.lean)
    auto vbaseDecl = [&](u32 i) {
      MemberDecl vm{Str("", 0), false, types.classT(vinitData[vinitFrom + i]), Access::Public, d.line, NONE, false};
      vm.base = true;
      return vm;
    };
    for (u32 k = 0; k < d.n; k++) ms.push(ast.members[d.from + k]);
    u32 nb = d.nbases;
    ClassInfo ci{d.id, memberInfos.n, ms.n, true, false, true, true};
    ci.isUnion = d.isUnion;
    ci.vinitFrom = vinitFrom;
    ci.vinitN = vinitN;
    for (u32 k = 0; k < d.nbases && k < 64; k++)
      if (d.baseVirtual[k]) ci.virtMask |= u64(1) << k;
    ci.mFrom = mFrom;
    ci.mN = d.methodsN - nUser - nDtor - nAssign;
    // [class.dtor]/8: trivial if not user-provided and not virtual, and the direct base classes' and, unless the class is
    // a union, the non-variant non-static data members' of class type are (an anonymous union member's always is, S60)
    ci.userDtor = userDtor;
    ci.dtorConstexpr = dtorConstexpr;
    ci.trivialDtor = !userDtor && !dtorVirtual;
    for (u32 k = 0; k < ms.n && !d.isUnion; k++) {
      const ClassInfo* mc = clsOf(scalarOf(ms[k].ty));
      if (mc && !mc->trivialDtor) ci.trivialDtor = false;
    }
    ci.name = d.name;
    ci.userCtors = nUser > 0;
    // [class.prop]/2: the same access for every non-static data member, no reference member,
    // members of class type and base classes that are standard-layout, the non-static data
    // members and bit-fields of the class and its base classes all declared in one class, and no
    // base class of a type of the set M of the class
    // [class.prop]/2: no virtual functions either; a dynamic class is not POD (Itanium C++ ABI 1.1)
    bool standard = !poly && vinitN == 0, sameAccess = true, pod = d.nbases == 0 && !poly;
    ci.blockedFrom = blockedData.n;
    for (u32 k = 0; k < ms.n; k++) {
      const MemberDecl& m = ms[k];
      MemberInfo mi{m.name, m.ty, m.c || arrayConst(m.ty), m.access};
      mi.hasInit = m.init != NONE;
      mi.anon = m.anon;
      mi.base = m.base;
      mi.virt = m.virt;
      bool ref = types[m.ty].kind == TyKind::Ref;
      if (k > nb && mi.access != ms[nb].access) standard = sameAccess = false;
      if (ref) standard = pod = false;
      if (mi.hasInit) pod = false;
      if (const ClassInfo* mc = clsOf(scalarOf(m.ty))) {
        if (!prog.layouts.cls(mc->id)->standardLayout) standard = false;
        if (!m.base && !prog.layouts.cls(mc->id)->pod) pod = false;
      }
      if (mi.access != Access::Public) ci.aggregate = false;
      // [class.default.ctor]/2: members with a default member initializer do not count
      // ([special]/7: the place of a virtual base class stands for none; pcs in Elab.lean); /2.3: in a union, only its
      // anonymous union members are non-variant subobjects (S60)
      if (!m.virt && !mi.hasInit && (ref || (mi.c && !constDefault(m.ty)) || defaultDeleted(m.ty) || defaultUnusable(d.id, mi))) {
        if (!d.isUnion || m.anon) ci.defaultDeleted = true;
        blockedData.push(k);
      }
      // [dcl.init.general]/7: each member has a default member initializer or a
      // const-default-constructible class type
      if (!mi.hasInit && !constDefault(m.ty)) ci.constDefault = false;
      // a bit-field's width ([class.bit]/1); the fields include unnamed bit-fields, which are
      // not members (/2)
      for (u32 j = 0, named = 0; j < fields.n && !m.base; j++)
        if (fields[j].named && named++ == k - nb) mi.width = fields[j].width;
      memberInfos.push(mi);
    }
    ci.blockedN = blockedData.n - ci.blockedFrom;
    ci.blockedVFrom = blockedVData.n;
    for (u32 i = 0; i < pcsVN; i++) {
      MemberInfo vi{Str("", 0), types.classT(vinitData[vinitFrom + i]), false, Access::Public};
      vi.base = true;
      if (defaultDeleted(vi.ty) || defaultUnusable(d.id, vi)) {
        ci.defaultDeleted = true;
        blockedVData.push(vinitData[vinitFrom + i]);
      }
    }
    ci.blockedVN = blockedVData.n - ci.blockedVFrom;
    if (d.nbases > 0) {
      // the base classes, each once, and the set M of the class's first member; at most one base
      // class subobject of any given type
      View v(*this);
      Vec<ClassId> all, subs;
      for (u32 k = 0; k < d.nbases; k++) {
        Vec<ClassId> one;
        v.closure(d.bases[k], one);
        for (u32 i = 0; i < one.n; i++) {
          bool seen = false;
          for (u32 j = 0; j < all.n; j++) seen |= all[j] == one[i];
          if (!seen) all.push(one[i]);
        }
        free(one.p);
        v.lattice(d.bases[k], subs);
      }
      for (u32 i = 0; i < subs.n; i++)
        for (u32 j = 0; j < i; j++)
          if (subs[i] == subs[j]) standard = false;
      free(subs.p);
      ClassId* cs = all.p;
      u32 cn = all.n, withFields = fields.n > 0;
      Vec<TypeId> mset;
      if (ms.n > nb) {
        mset.push(ms[nb].ty);
        msetOf(ms[nb].ty, mset, 100);
      }
      for (u32 i = 0; i < cn; i++) {
        const ClassInfo* bi = classById(cs[i]);
        if (!bi) continue;
        withFields += bi->ownFields;
        for (u32 j = 0; j < mset.n; j++)
          if (mset[j] == types.classT(bi->id)) standard = false;
      }
      if (withFields > 1) standard = false;
      free(mset.p);
      free(all.p);
    }
    // [dcl.init.aggr]/1: no user-declared constructors, and no virtual functions or virtual base classes
    // and no inherited ones
    if (ci.userCtors || poly || vinitN > 0 || d.inheritsN > 0) ci.aggregate = false;
    // [class.copy.ctor]/11: trivial if the members' copy constructors are; /10: deleted if a
    // member cannot be copied from a const object
    // for a union only a reference member would (/2.1, which [class.union.general]/4 excludes)
    // a subobject of class type whose destructor is deleted or inaccessible from the class's special
    // member functions ([class.default.ctor]/2, [class.copy.ctor]/10, [class.dtor]/7); S60: an anonymous union member's
    // too, which /7 can make deleted. subDtorUnusable: [class.dtor]/7, a non-union class's non-variant potentially
    // constructed subobject; destroyedUnusable: /13, /14, one a user-provided destructor destroys (not an anonymous union
    // member); copyDtorUnusable: [class.copy.ctor]/10, any potentially constructed subobject, variant members included;
    // defaultDtorUnusable: [class.default.ctor]/2.4, a non-variant one or one with a default member initializer
    bool subDtorUnusable = false, destroyedUnusable = false, copyDtorUnusable = false, defaultDtorUnusable = false;
    for (u32 k = 0; k < ms.n + pcsVN; k++) {
      MemberDecl mk = k < ms.n ? ms[k] : vbaseDecl(k - ms.n);
      if (k < ms.n && mk.virt) continue;
      const ClassInfo* mc = clsOf(scalarOf(mk.ty));
      if (!mc) continue;
      ClassId mid = mc->id, sb = subBase, sd = subDerived;
        u32 savedAccess = access.n;
      access.push(d.id);
      subBase = mk.base ? mid : ClassId{};
      subDerived = d.id;
      Diag dd;
      TypeId mt = mk.ty;
      if (!attempt([&] { return dtorCheck(mt); }, dd)) {
        copyDtorUnusable = true;
        if (!d.isUnion) subDtorUnusable = true;
        if (!d.isUnion && !mk.anon) destroyedUnusable = true;
        if (!d.isUnion || mk.anon || mk.init != NONE) defaultDtorUnusable = true;
      }
      access.n = savedAccess;
      subBase = sb;
      subDerived = sd;
    }
    bool implicitDefaultDeleted = defaultDtorUnusable || ci.defaultDeleted;
    ci.dtorBlocked = subDtorUnusable;
    // [class.copy.ctor]/11: trivial if the members' copy constructors are; /10: a defaulted copy
    // constructor is deleted if a subobject cannot be copied from an lvalue of its type, const if the
    // constructor's parameter refers to const (`pc`): no usable copy constructor, deleted or
    // inaccessible from the defaulted constructor (copyOkFor in Elab.lean; false for a construct not
    // in the reference yet)
    bool membersTrivial = true;
    for (u32 k = 0; k < ms.n; k++) {
      const ClassInfo* mc = clsOf(scalarOf(ms[k].ty));
      if (mc && !mc->trivialCopy) membersTrivial = false;
    }
    auto copyOkFor = [&](bool pc, bool& okOut) {
      okOut = true;
      for (u32 k = 0; k < ms.n + pcsVN; k++) {
        MemberDecl mk = k < ms.n ? ms[k] : vbaseDecl(k - ms.n);
        if (k < ms.n && mk.virt) continue;
        const ClassInfo* mc = clsOf(scalarOf(mk.ty));
        if (!mc) continue;
        ClassId mid = mc->id, sb = subBase, sd = subDerived;
        u32 savedAccess = access.n, v;
        access.push(d.id);
        subBase = mk.base ? mid : ClassId{};
        subDerived = d.id;
        Diag dd;
        // the subobject of the source: a const member is const whatever the parameter ([basic.type.qualifier]/1)
        bool sc = pc || mk.c || arrayConst(mk.ty);
        bool ok = attempt([&] { return copyFrom(mid, R{intLit(Basic::Int, 0), types.classT(mid), true, sc, false}, true, v); }, dd);
        access.n = savedAccess;
        subBase = sb;
        subDerived = sd;
        if (!ok && isNotYet(dd.msg)) {
          diag = dd;
          return false;
        }
        if (!ok) okOut = false;
      }
      if (copyDtorUnusable) okOut = false;
      // /10: in the case of a variant member, the selected constructor not trivial (S60)
      for (u32 k = 0; k < ms.n && d.isUnion; k++)
        if (const ClassInfo* mc = clsOf(scalarOf(ms[k].ty)); mc && !ms[k].anon && !mc->trivialCopy) okOut = false;
      return true;
    };
    bool membersCopyOk;
    if (!copyOkFor(true, membersCopyOk)) return false;
    // S90, /10: "for the copy constructor, a non-static data member of rvalue reference type"
    bool rvMember = false;
    for (u32 k = 0; k < ms.n; k++) if (!ms[k].base && types.isRvalueRef(ms[k].ty)) rvMember = true;
    // S91, /10 for a defaulted move constructor (moveOk in Elab.lean): each potentially constructed subobject of class type
    // M has a usable candidate for its move from an xvalue of M (const for a const member), a defaulted move constructor of
    // M defined as deleted being no candidate ([over.match.funcs.general]/9); no deleted or inaccessible destructor; in the
    // case of a variant member, the selected constructor trivial. Not deleted by an rvalue reference member.
    bool moveCtorDeleted = copyDtorUnusable;
    for (u32 k = 0; k < ms.n + pcsVN; k++) {
      MemberDecl mk = k < ms.n ? ms[k] : vbaseDecl(k - ms.n);
      if (k < ms.n && mk.virt) continue;
      const ClassInfo* mc = clsOf(scalarOf(mk.ty));
      if (!mc) continue;
      // an anonymous union member's members are direct members of the class ([class.mem.general]/4), and its variant
      // members: moved as the anonymous union's own move constructor moves them, whose /10 is theirs (moveOk)
      if (mk.anon) {
        bool has = false;
        for (u32 i = 0; i < mc->cN; i++)
          if (ctorAt(*mc, i).move && !ctorAt(*mc, i).deleted) has = true;
        if (!has) moveCtorDeleted = true;
        continue;
      }
      ClassId mid = mc->id, sb = subBase, sd = subDerived;
      u32 savedAccess = access.n, v;
      access.push(d.id);
      subBase = mk.base ? mid : ClassId{};
      subDerived = d.id;
      Diag dd;
      R xr{intLit(Basic::Int, 0), types.classT(mid), false, mk.c || arrayConst(mk.ty), false, true};
      bool ok = attempt([&] { return copyFrom(mid, xr, true, v); }, dd);
      bool sel = true, found = false;
      CtorInfo chosen{};
      if (ok && d.isUnion && !mk.anon) sel = selectedCtor(*mc, xr, found, chosen);
      access.n = savedAccess;
      subBase = sb;
      subDerived = sd;
      if (!ok && isNotYet(dd.msg)) {
        diag = dd;
        return false;
      }
      if (!sel) return false;
      if (!ok) moveCtorDeleted = true;
      if (ok && d.isUnion && !mk.anon && !(found && chosen.inlined && !chosen.deleted)) moveCtorDeleted = true;
    }
    // /12: the constructor selected to move each direct base class subobject and non-static data member of class type
    // trivial (membersMoveTrivial in Elab.lean)
    bool membersMoveTrivial = true;
    for (u32 k = 0; k < ms.n; k++) {
      const ClassInfo* mc = clsOf(scalarOf(ms[k].ty));
      if (!mc) continue;
      ClassId mid = mc->id, sb = subBase, sd = subDerived;
      u32 savedAccess = access.n;
      access.push(d.id);
      subBase = ms[k].base ? mid : ClassId{};
      subDerived = d.id;
      bool found = false;
      CtorInfo chosen{};
      bool sel = selectedCtor(*mc, R{intLit(Basic::Int, 0), types.classT(mid), false, ms[k].c || arrayConst(ms[k].ty), false, true}, found, chosen);
      access.n = savedAccess;
      subBase = sb;
      subDerived = sd;
      if (!sel) return false;
      if (found && !chosen.inlined) membersMoveTrivial = false;
    }
    // /7: the implicitly declared copy constructor takes `const X&` if each potentially constructed
    // subobject of a class type M (or array thereof) has a copy constructor whose first parameter is
    // of type `const M&`, else `X&`
    bool copyConst = true;
    for (u32 k = 0; k < ms.n + pcsVN; k++) {
      if (k < ms.n && ms[k].virt) continue;
      const ClassInfo* mc = clsOf(scalarOf(k < ms.n ? ms[k].ty : vbaseDecl(k - ms.n).ty));
      if (!mc) continue;
      TypeId want = types.ref(true, types.classT(mc->id));
      bool has = false;
      for (u32 i = 0; i < mc->cN; i++) has |= ctorAt(*mc, i).copy && ctorAt(*mc, i).paramsN == 1 && ctorParam(ctorAt(*mc, i), 0) == want;
      if (!has) copyConst = false;
    }
    // a defaulted copy constructor taking `const X&` where the implicit one takes `X&` is deleted
    // ([dcl.fct.def.default]/2); otherwise as /10 says for its parameter (copyDeleted)
    auto copyDeleted = [&](bool pc, bool& del) {
      if (pc) {
        del = rvMember || !copyConst || !membersCopyOk;
        return true;
      }
      bool ok;
      if (!copyOkFor(false, ok)) return false;
      del = rvMember || !ok;
      return true;
    };
    // [class.dtor]/7: a defaulted destructor (implicitly declared or `= default`) is deleted by such a
    // subobject; /13, /14: a user-provided one calls the subobjects' destructors, which must be usable.
    // [I] Policy for CWG2999 and CWG3189: the first rule of /7 for unions added by P3074R7 (deleted where the
    // default constructor is not trivial) is not applied; S60: its second is, a variant member with a default member
    // initializer of a class type whose destructor is not trivial (or an array of one), and through an anonymous union
    // member, whose own variant members are the union's ([class.union.anon]/4), that member's deleted destructor
    bool unionDtorDeleted = false;
    for (u32 k = 0; k < ms.n && d.isUnion; k++) {
      if (ms[k].init != NONE && needsDestroy(ms[k].ty)) unionDtorDeleted = true;
      if (const ClassInfo* mc = clsOf(scalarOf(ms[k].ty)); mc && ms[k].anon && mc->dtorDeleted) unionDtorDeleted = true;
    }
    ci.dtorDeleted = dtorDeclDeleted || (!userDtor && (subDtorUnusable || unionDtorDeleted));
    ci.dtorDelHas = dtorDelHas; ci.dtorDelFrom = dtorDelFrom; ci.dtorDelN = dtorDelN;
    ci.dtorDeclared = nDtor > 0;
    ci.dtorAccess = dtorAccess;
    // [class.dtor]/13, /14: checked where a user-provided destructor is defined (S86; ClassInfo.dtorDestroysUnusable)
    ci.dtorDestroysUnusable = destroyedUnusable;
    // S86: for explicitly-defaulted definitions outside the class ([dcl.fct.def.default]/5)
    ci.outDefaultDeleted = implicitDefaultDeleted;
    ci.outDtorDeleted = subDtorUnusable || unionDtorDeleted;
    ci.outCopyDeletedC = rvMember || !membersCopyOk;
    ci.copyConst = copyConst;
    // [class.virtual]/17: a deleted destructor does not override one that is not, nor the reverse
    for (u32 i = 0; i < bvN; i++)
      if (baseV[i].dtor && baseV[i].deleted != ci.dtorDeleted) return err("the destructor and the destructor it overrides are not both deleted");
    const MethodDef* userCopy = nullptr;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (m.ctor && isCopyParams(m)) userCopy = &m;
    }
    // S86: for an explicitly-defaulted definition outside the class of a copy constructor the class declares taking `X&`:
    // deleted ([class.copy.ctor]/10), computed only where the class declares one
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (m.ctor && !m.defaulted && !m.deleted && m.paramsN == 1 && ast.params[m.paramsFrom].ty == types.ref(false, cty)) {
        bool ok;
        if (!copyOkFor(false, ok)) return false;
        ci.outCopyDeletedN = rvMember || !ok;
        break;
      }
    }
    // [class.copy.ctor]/12: and no virtual functions or virtual base classes
    ci.trivialCopy = !poly && vinitN == 0 && membersTrivial && (!userCopy || userCopy->defaulted);
    // S91: the user-declared move constructor, if any; /12 as for the copy constructor; /6, [class.copy.assign]/2
    const MethodDef* userMove = nullptr;
    for (u32 k = 0; k < d.methodsN && !userMove; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (m.ctor && isMoveParams(m)) userMove = &m;
    }
    ci.trivialMove = !poly && vinitN == 0 && membersMoveTrivial && (!userMove || userMove->defaulted);
    ci.outMoveDeleted = moveCtorDeleted;
    bool declaresMove = userMove || userMoveAssign;
    ci.cFrom = ctorInfos.n;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!m.ctor) continue;
      CtorInfo c{methodParams.n, m.paramsN, m.explicit_, m.deleted, m.access, isCopyParams(m), !m.defaulted && !m.deleted,
                 classFns[fnsFrom + k]};
      c.move = isMoveParams(m);
      c.defaulted = m.defaulted;
      c.isConstexpr = m.isConstexpr;
      c.delHas = m.delHas; c.delFrom = m.delFrom; c.delN = m.delN;
      c.declared = true;
      for (u32 i = 0; i < m.paramsN; i++) methodParams.push(ast.params[m.paramsFrom + i].ty);
      if (m.defaulted) {
        c.inlined = m.paramsN == 0 || (c.move ? ci.trivialMove : ci.trivialCopy);
        c.deleted = implicitDefaultDeleted;
        if (c.move) c.deleted = moveCtorDeleted;
        else if (m.paramsN != 0) {
          TypeId pt = ast.params[m.paramsFrom].ty;
          if (!copyDeleted(types[pt].kind == TyKind::Ref ? types[pt].c : true, c.deleted)) return false;
        }
      } else {
        c.inlined = m.deleted;
      }
      ctorInfos.push(c);
    }
    // [class.default.ctor]/1, [class.copy.ctor]/6: the implicitly declared ones; /6: the copy constructor defined as
    // deleted if the class declares a move constructor or move assignment operator (S91)
    u32 implicitDefault = NONE, implicitCopy = NONE, implicitMove = NONE;   // in ctorInfos
    if (!ci.userCtors) {
      implicitDefault = ctorInfos.n;
      CtorInfo c{methodParams.n, 0, false, implicitDefaultDeleted, Access::Public, false, false};
      c.defaulted = true;
      ctorInfos.push(c);
    }
    if (!userCopy) {
      CtorInfo c{methodParams.n, 1, false, false, Access::Public, true, false};
      if (!copyDeleted(copyConst, c.deleted)) return false;
      c.defaulted = true;
      if (declaresMove) {
        c.deleted = true;
        c.delHas = true;
        c.delFrom = kCopyCtorMoveDeleted;
      }
      c.inlined = ci.trivialCopy;
      implicitCopy = ctorInfos.n;
      ctorInfos.push(c);
      methodParams.push(types.ref(copyConst, cty));
    }
    // S91, /8, /9: the move constructor `X(X&&)`, implicitly declared as defaulted if the class declares no copy or move
    // constructor, copy or move assignment operator or destructor; deleted by /10, trivial by /12
    if (!userCopy && !userMove && !userCopyAssign && !userMoveAssign && nDtor == 0) {
      CtorInfo c{methodParams.n, 1, false, moveCtorDeleted, Access::Public, false, false};
      c.move = true;
      c.defaulted = true;
      c.inlined = ci.trivialMove;
      implicitMove = ctorInfos.n;
      ctorInfos.push(c);
      methodParams.push(types.ref(false, cty, true));
    }
    ci.cN = ctorInfos.n - ci.cFrom;
    // [class.copy.assign]/2: the implicitly declared copy assignment operator takes `const X&` if
    // each member of class type M (or array thereof) has a copy assignment operator taking
    // `const M&` or `M`, else `X&`
    bool constForm = true;
    for (u32 k = 0; k < ms.n; k++) {
      const ClassInfo* mc = clsOf(scalarOf(ms[k].ty));
      if (!mc) continue;
      TypeId mt = types.classT(mc->id);
      bool has = false;
      for (u32 i = 0; i < mc->aN; i++) {
        const AssignInfo& a = assignInfos[mc->aFrom + i];
        if (a.copy && (a.param == types.ref(true, mt) || a.param == mt)) has = true;
      }
      if (!has) constForm = false;
    }
    access.push(d.id);
    bool copyDel, copyTriv, moveDel, moveTriv;
    if (!defaultedAssign(d.id, d.isUnion, ms, false, constForm, copyDel, copyTriv) || !defaultedAssign(d.id, d.isUnion, ms, true, false, moveDel, moveTriv)) {
      access.n--;
      return false;
    }
    // S86: for an explicitly-defaulted definition outside the class of a copy assignment operator the class declares, taking
    // `const X&` or `X&`: deleted ([class.copy.assign]/7); `X&` computed only where the class declares one (taking `const X&`
    // where the implicit one takes `X&` is ill-formed by [dcl.fct.def.default]/2 first)
    ci.assignConst = constForm;
    ci.outAssignDeletedC = constForm && copyDel;
    ci.outAssignDeletedN = !constForm && copyDel;
    if (constForm)
      for (u32 k = 0; k < d.methodsN; k++) {
        const MethodDef& m = ast.methods[d.methodsFrom + k];
        if (m.name == Str("operator=") && !m.defaulted && !m.deleted && m.paramsN == 1 && ast.params[m.paramsFrom].ty == types.ref(false, cty)) {
          bool del, triv;
          if (!defaultedAssign(d.id, d.isUnion, ms, false, false, del, triv)) {
            access.n--;
            return false;
          }
          ci.outAssignDeletedN = del;
          break;
        }
      }
    // [class.copy.assign]/9: trivial only without virtual functions and virtual base classes
    if (poly || vinitN > 0) copyTriv = moveTriv = false;
    ci.aFrom = assignInfos.n;
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (!(m.name == Str("operator="))) continue;
      TypeId pt = ast.params[m.paramsFrom].ty;
      AssignInfo a{pt, m.ret, m.c, m.access, m.deleted, isCopyParam(pt), false, !m.deleted && !m.defaulted, m.rq,
                   classFns[fnsFrom + k], m.deleted};
      a.retConst = m.retConst;
      a.delHas = m.delHas; a.delFrom = m.delFrom; a.delN = m.delN;
      a.declared = true;
      a.isConstexpr = m.isConstexpr;
      a.move = types.isRvalueRef(pt) && types[pt].inner == cty;   // S91, [class.copy.assign]/3
      if (m.defaulted && a.move) {
        // S91: a defaulted move assignment operator ([class.copy.assign]/7, /9), its type `X& (X&&)` (checked above)
        a.defaulted = true;
        a.deleted = moveDel;
        a.inlined = moveTriv;
      } else if (m.defaulted) {
        // [dcl.fct.def.default]/2: `const X&` where the implicit one takes `X&` defines it as deleted
        bool pc = pt == types.ref(true, cty), del, triv;
        if (!defaultedAssign(d.id, d.isUnion, ms, false, pc, del, triv)) {
          access.n--;
          return false;
        }
        a.copy = true;
        a.defaulted = true;
        a.deleted = del || (pc && !constForm);
        a.inlined = triv && !poly && vinitN == 0;
      }
      assignInfos.push(a);
    }
    access.n--;
    // /2: implicitly declared if the class declares no copy assignment operator, defined as deleted if it declares a move
    // constructor or move assignment operator; /4: the move assignment operator if it declares no copy constructor, move
    // constructor (S91), copy or move assignment operator or destructor
    u32 implicitA = assignInfos.n;   // the implicitly declared ones, in assignInfos from here
    if (!userCopyAssign) {
      AssignInfo a{types.ref(constForm, cty), types.ref(false, cty), false, Access::Public, copyDel || declaresMove, true,
                   false, false, -1, lookup::FunId{}, copyTriv};
      a.defaulted = true;
      if (declaresMove) {
        a.delHas = true;
        a.delFrom = kCopyAssignMoveDeleted;
      }
      assignInfos.push(a);
    }
    if (!userCopy && !userMove && !userCopyAssign && !userMoveAssign && nDtor == 0) {
      AssignInfo a{types.ref(false, cty, true), types.ref(false, cty), false, Access::Public, moveDel, false, true, false, -1,
                   lookup::FunId{}, moveTriv};
      a.defaulted = true;
      assignInfos.push(a);
    }
    ci.outMoveAssignDeleted = moveDel;
    ci.aN = assignInfos.n - ci.aFrom;
    // [basic.link]/8: the implicitly declared ones are functions of the table too, after those the
    // class declares: the default, copy and move constructors, the copy and move assignment operators and
    // the destructor
    if (implicitDefault != NONE) ctorInfos[implicitDefault].fn = declareFun(lookup::Fun::mkCtor(d.id, paramsOf(nullptr, 0)));
    if (implicitCopy != NONE) {
      TypeId p = types.ref(copyConst, cty);
      ctorInfos[implicitCopy].fn = declareFun(lookup::Fun::mkCtor(d.id, paramsOf(&p, 1)));
    }
    // S91: the move constructor after the copy constructor (MODEL.md 3)
    if (implicitMove != NONE) {
      TypeId p = types.ref(false, cty, true);
      ctorInfos[implicitMove].fn = declareFun(lookup::Fun::mkCtor(d.id, paramsOf(&p, 1)));
    }
    for (u32 i = implicitA; i < assignInfos.n; i++) {
      AssignInfo& a = assignInfos[i];
      a.fn = declareFun(lookup::Fun::mkMethod(d.id, Str("operator="), paramsOf(&a.param, 1), false, -1, false));
    }
    // [namespace.udecl]/1, /11: the assignment operators its using-declarators name, not its own: for each, the
    // result of the search for `operator=` in its base class, complete, without those that, considered as
    // members of the class, correspond to one of the class's own, the implicitly declared ones included
    // (namedAssigns in Elab.lean); /14: each accessible at the using-declarator, as a member of the base class,
    // from the class's member-specification; /8: none named by two of them (checkAssignUsings)
    ci.uaFrom = assignCands.n;
    if (d.assignUsingsN > 0) {
      access.push(d.id);
      for (u32 ui = 0; ui < d.assignUsingsN; ui++) {
        const AssignUsing& u = ast.assignUsings[d.assignUsingsFrom + ui];
        const ClassInfo* b = classById(u.base);
        if (!b) continue;
        const ClassInfo bci = *b;
        u32 from = assignCands.n;
        for (u32 k = 0, n = assignSetN(bci); k < n; k++) {
          AssignCand c = assignAt(bci, k);
          bool hidden = false;
          for (u32 j = 0; j < ci.aN && !hidden; j++) hidden = assignCorresponds(assignInfos[c.a], assignInfos[ci.aFrom + j]);
          if (!hidden) assignCands.push(c);
        }
        char m[400];
        bool inaccessible = false, dup = false;
        for (u32 k = from; k < assignCands.n; k++) {
          const AssignCand& c = assignCands[k];
          inaccessible |= !memberOk(u.base, c.access, u.base, ClassId{});
          for (u32 j = ci.uaFrom; j < from; j++) dup |= assignInfos[assignCands[j].a].fn == assignInfos[c.a].fn;
        }
        if (inaccessible || dup) {
          access.n--;
          line = u.line;
          if (inaccessible) lookup::usingInaccessibleMessage(m, sizeof m, Str("operator="));
          else lookup::memberUsingDuplicate(m, sizeof m, Str("operator="));
          return err(m);
        }
        for (u32 k = from; k < assignCands.n; k++) {
          assignCands[k].access = u.access;
          assignCands[k].via = true;
        }
      }
      access.n--;
    }
    ci.uaN = assignCands.n - ci.uaFrom;
    ci.dtor = lookup::FunId{};
    for (u32 k = 0; k < d.methodsN && ci.dtor.v == NONE; k++)
      if (ast.methods[d.methodsFrom + k].dtor) ci.dtor = classFns[fnsFrom + k];
    if (ci.dtor.v == NONE) ci.dtor = declareFun(lookup::Fun::mkDtor(d.id));
    classFns.n = fnsFrom;
    ci.defaultDeleted = true;
    bool inlineDefault = false;
    for (u32 k = 0; k < ci.cN; k++)
      if (ctorAt(ci, k).paramsN == 0) {
        ci.defaultDeleted = ctorAt(ci, k).deleted;
        ci.userDefault = ctorAt(ci, k).user;
        inlineDefault = ctorAt(ci, k).inlined;
      }
    // [dcl.init.general]/7: for a union with members, exactly one has a default member
    // initializer; default-initialization calls a user-provided constructor
    if (d.isUnion) {
      u32 inits = 0;
      for (u32 k = 0; k < ms.n; k++) inits += ms[k].init != NONE;
      ci.constDefault = ms.n == 0 || inits == 1;
    }
    if (ci.userDefault) ci.constDefault = true;
    // [class.default.ctor]/3: trivial when not user-provided nor deleted, with no default member
    // initializer and the members' trivial: unless the class is a union, its non-variant members' (S60: "either `X` is a
    // union or"; an anonymous union member counted for its members' default member initializers)
    ci.trivialDefault = !ci.userDefault && !ci.defaultDeleted && inlineDefault && !poly && vinitN == 0;
    for (u32 k = 0; k < ms.n; k++) {
      const MemberDecl& m = ms[k];
      if (m.init != NONE) ci.trivialDefault = false;
      if (d.isUnion && !m.anon) continue;
      if (const ClassInfo* mc = clsOf(scalarOf(m.ty)))
        if (!mc->trivialDefault) ci.trivialDefault = false;
    }
    if (ci.aggregate && d.isUnion) {
      // [dcl.init.aggr]/6: only the member with a default member initializer, or the first
      bool any = false;
      for (u32 k = 0; k < ms.n; k++) any |= ms[k].init != NONE;
      ci.emptyListOk = any || ms.n == 0 || emptyListOk(ms[0].ty);
    } else if (ci.aggregate) {
      for (u32 k = 0; k < ms.n; k++)
        if (ms[k].init == NONE && !emptyListOk(ms[k].ty)) ci.emptyListOk = false;
    } else {
      ci.emptyListOk = !ci.defaultDeleted;
    }
    // Policy (target): the Itanium C++ ABI, which for these classes places each member at the
    // next offset aligned for it and rounds the size up to the alignment; a class without
    // members has size 1 ([class.pre]/7, note; [expr.sizeof]/2).
    // Policy (target): the Itanium C++ ABI with the psABI of x86-64 Linux and of arm64 Darwin;
    // mirrors fieldStep, bitsStep and classLayout in Types.lean ([class.bit]/1, implementation-defined).
    // [I] POD for the purpose of layout (Itanium C++ ABI), as on arm64 Darwin: no base class, no
    // user-provided constructor, copy assignment operator or destructor, no default member
    // initializer, no member of reference type or of a class type that is not POD for layout, and
    // non-static data members of one access (`pod` in Elab.lean)
    for (u32 k = 0; k < ci.cN; k++)
      if (ctorAt(ci, k).user) pod = false;
    for (u32 k = 0; k < ci.aN; k++)
      if (assignInfos[ci.aFrom + k].copy && assignInfos[ci.aFrom + k].user) pod = false;
    if (userDtor || !sameAccess) pod = false;
    Layouts& L = prog.layouts;
    ClassLayout cl{d.id, L.memberTys.n, ms.n, 0, 1, 0, 0, standard};
    cl.widthsFrom = L.memberWidths.n;
    cl.isUnion = d.isUnion;
    cl.pod = pod;
    u64 cur = 0;   // in bits
    Vec<TypeId> cells;
    Vec<u32> bw, bl;
    Vec<u64> eo;   // the empty class subobjects placed so far (ClassLayout.empties)
    Vec<ClassId> ec;
    u32 rep = NONE;
    bool inRun = false;
    bool baseEmpty = true;
    // [class.mi]/4, /6: its virtual base classes, direct and indirect, in inheritance graph order
    // (nvPart in Types.lean)
    Vec<ClassId> vbs;
    vbasesOf(d, vbs);
    // Itanium C++ ABI 2.4 (classLayout, baseStep in Types.lean): a dynamic class (polymorphic, or with a
    // virtual base class) whose first dynamic non-virtual base, its primary base, shares that base's
    // virtual table pointer at offset 0; one without a primary base has one of its own there (size and
    // alignment 8), the record of the dynamic type in its first cell (ClassLayout.vptr), which a nearly
    // empty virtual base class chosen as its primary base shares (I-2b)
    bool dynamic = poly || vbs.n > 0;
    u32 primary = NONE;
    for (u32 k = 0; k < d.nbases && dynamic && primary == NONE; k++)
      if (!d.baseVirtual[k] && L.cls(d.bases[k])->dynamic) primary = k;
    ClassId primaryV{};
    if (dynamic && primary == NONE) {
      // the primary bases of its base classes (I-2b: indirect primary bases)
      Vec<ClassId> bcl, indirect;
      for (u32 k = 0; k < d.nbases; k++) baseClassesOf(d.bases[k], bcl);
      for (u32 i = 0; i < bcl.n; i++) {
        ClassId p = primaryOfLayout(bcl[i]);
        if (p.v != NONE) indirect.push(p);
      }
      ClassId first{};
      for (u32 j = 0; j < vbs.n && primaryV.v == NONE; j++) {
        if (!L.cls(vbs[j])->nearlyEmpty) continue;
        if (first.v == NONE) first = vbs[j];
        bool ind = false;
        for (u32 i = 0; i < indirect.n; i++) ind |= indirect[i] == vbs[j];
        if (!ind) primaryV = vbs[j];
      }
      if (primaryV.v == NONE) primaryV = first;
      free(bcl.p);
      free(indirect.p);
    }
    cl.dynamic = dynamic;
    cl.vptr = dynamic && primary == NONE;
    cl.nbases = d.nbases;
    cl.primary = primary;
    cl.primaryV = primaryV;
    cl.hasBase = d.nbases > 0;
    for (u32 k = 0; k < d.nbases && k < 64; k++)
      if (d.baseVirtual[k]) cl.virtMask |= u64(1) << k;
    u64 ds = 0, sz0 = 0;
    if (cl.vptr) {
      cells.push(types.classT(d.id));
      bw.push(0);
      bl.push(0);
      cur = 64;
      cl.align = 8;
      ds = sz0 = 8;
      // a primary virtual base class at offset 0, with its empty class subobjects
      if (const ClassLayout* p = primaryV.v != NONE ? L.cls(primaryV) : nullptr)
        for (u32 i = 0; i < p->nvEmptiesN(); i++) {
          eo.push(L.emptyOff[p->emptiesFrom + i]);
          ec.push(L.emptyCls[p->emptiesFrom + i]);
        }
    }
    // Policy (target, the Itanium C++ ABI; [class.derived.general]/5, [intro.object]/10): a base class
    // subobject (its non-virtual part: nvsize, nvalign and its empty class subobjects there) that is
    // empty goes at offset 0 unless a subobject of its type is there, otherwise, like one that is not
    // empty, at the data size so far aligned for it, moved on by its alignment while one of its empty
    // class subobjects would be at the address of another of the same class; one that is not empty
    // extends the data size to its end, so the next component may use the tail padding of a base that is
    // not POD (baseStep)
    auto placeBase = [&](ClassId bid, u64& dsz, u64& al, u64& sz) -> u64 {
      const ClassLayout* b = L.cls(bid);
      u32 eFrom = b->emptiesFrom, eN = b->nvEmptiesN();
      auto clashAt = [&](u64 o) {
        for (u32 i = 0; i < eN; i++)
          for (u32 j = 0; j < eo.n; j++)
            if (eo[j] == o + L.emptyOff[eFrom + i] && ec[j] == L.emptyCls[eFrom + i]) return true;
        return false;
      };
      u64 o = 0;
      if (!b->empty || clashAt(0)) {
        o = alignUp(dsz, b->nvAlign());
        for (u32 fuel = eo.n + 1; fuel > 0; fuel--) {
          if (!clashAt(o)) break;
          o += b->nvAlign();
        }
      }
      for (u32 i = 0; i < eN; i++) {
        eo.push(o + L.emptyOff[eFrom + i]);
        ec.push(L.emptyCls[eFrom + i]);
      }
      if (b->nvAlign() > al) al = b->nvAlign();
      if (b->empty) {
        if (o + b->size > sz) sz = o + b->size;
      } else {
        dsz = o + b->dsize;
        if (dsz > sz) sz = dsz;
      }
      return o;
    };
    // the primary base first, at offset 0, then the other non-virtual bases in declaration order
    u64 boff[ClassDef::maxBases] = {};
    for (u32 step = 0; step < d.nbases; step++) {
      u32 k = primary == NONE ? step : step == 0 ? primary : step <= primary ? step - 1 : step;
      if (d.baseVirtual[k]) continue;
      boff[k] = placeBase(d.bases[k], ds, cl.align, sz0);
      if (!L.cls(d.bases[k])->empty) baseEmpty = false;
    }
    for (u32 k = 0; k < d.nbases; k++) {
      TypeId bt = types.classT(d.bases[k]);
      L.memberTys.push(bt);
      L.offsets.push(boff[k]);
      L.memberWidths.push(0);
      L.memberShifts.push(0);
      if (d.baseVirtual[k]) continue;
      // a base class subobject has the cells of its class's non-virtual part (ClassLayout.nvCells)
      const ClassLayout* b = L.cls(d.bases[k]);
      u32 base = bw.n;
      for (u32 i = 0; i < b->nvCellsN(); i++) {
        cells.push(L.cellTys[b->cellsFrom + i]);
        bw.push(L.bitW[b->bitsFrom + i]);
        bl.push(L.bitLoc[b->bitsFrom + i] + base);
      }
    }
    if (d.nbases > 0 || cl.vptr) cur = ds * 8;
    if (d.isUnion) {
      // [class.union.general]/3: each member allocated as if it were the sole member of a class,
      // at offset 0; the record of the active member is the first cell (unionLayout in Types.lean)
      u64 sz = 1;
      cells.push(types.classT(d.id));
      bw.push(0);
      bl.push(0);
      for (u32 k = 0; k < fields.n; k++) {
        const Field f = fields[k];
        u64 fs, fa;
        L.sizeAlign(t, types, f.ty, fs, fa);
        if (f.align > fa) fa = f.align;   // S77: its alignment-specifiers (Field.align)
        if (f.width != NONE) {
          // S82: one wider than its type's size aligned for the ABI's T' (wideAlign), named or not
          bool wide = 8 * fs < f.width;
          fs = (f.width + 7) / 8;
          if (wide) fa = wideAlign(t, f.width);
          else if (!f.named) fa = 1;
        }
        if (fs > sz) sz = fs;
        if (fa > cl.align) cl.align = fa;
        if (!f.named) continue;
        L.memberTys.push(f.ty);
        L.offsets.push(0);
        L.memberWidths.push(f.width == NONE ? 0 : f.width);
        L.memberShifts.push(0);
        if (f.width != NONE) {
          cells.push(f.ty);
          bw.push(f.width);
          bl.push(bw.n - 1);
        } else {
          L.cellTypes(types, f.ty, cells);
          L.cellBits(types, f.ty, bw.n, bw, bl);
        }
      }
      cur = sz * 8;
    }
    for (u32 k = 0; k < fields.n && !d.isUnion; k++) {
      const Field f = fields[k];
      u64 sz, al;
      L.sizeAlign(t, types, f.ty, sz, al);
      if (f.align > al) al = f.align;   // S77: its alignment-specifiers (Field.align; fieldStep's max in Types.lean)
      if (f.width == NONE) {
        u64 o = alignUp((cur + 7) / 8, al);
        // Itanium C++ ABI: none of its empty class subobjects at the address of another of the
        // same class (avoidEmpty in Types.lean)
        Vec<u64> mo;
        Vec<ClassId> mc;
        L.emptiesOf(t, types, f.ty, 0, mo, mc);
        for (u32 fuel = eo.n + 1; fuel > 0; fuel--) {
          bool clash = false;
          for (u32 i = 0; i < mo.n && !clash; i++)
            for (u32 j = 0; j < eo.n && !clash; j++) clash = eo[j] == o + mo[i] && ec[j] == mc[i];
          if (!clash) break;
          o += al;
        }
        for (u32 i = 0; i < mo.n; i++) {
          eo.push(o + mo[i]);
          ec.push(mc[i]);
        }
        free(mo.p);
        free(mc.p);
        L.memberTys.push(f.ty);
        L.offsets.push(o);
        L.memberWidths.push(0);
        L.memberShifts.push(0);
        cur = (o + sz) * 8;
        if (al > cl.align) cl.align = al;
        L.cellTypes(types, f.ty, cells);
        L.cellBits(types, f.ty, bw.n, bw, bl);
        rep = NONE;
        inRun = false;
      } else if (f.width == 0) {
        cur = alignUp(cur, 8 * al);
        rep = NONE;
        inRun = false;
      } else {
        u64 w = f.width, u = 8 * al;
        u64 start = cur / u == (cur + w - 1) / u ? cur : alignUp(cur, u);
        // S82: the ABI's case sizeof(T)*8 < n (fieldStep in Types.lean): at the next boundary of T''s alignment, which the
        // class gets, named or not
        if (8 * sz < w) {
          al = wideAlign(t, w);
          start = alignUp(cur, 8 * al);
          if (al > cl.align) cl.align = al;
        }
        cur = start + w;
        if (!f.named) {
          if (!inRun) rep = NONE;
          inRun = true;
          continue;
        }
        L.memberTys.push(f.ty);
        L.offsets.push(start / 8);
        L.memberWidths.push(f.width);
        L.memberShifts.push(static_cast<u32>(start % 8));
        if (al > cl.align) cl.align = al;
        cells.push(f.ty);
        u32 r = inRun && rep != NONE ? rep : bw.n;
        bw.push(f.width);
        bl.push(r);
        rep = r;
        inRun = true;
      }
    }
    // Itanium empty class: no named member, no unnamed bit-field of nonzero width, no base class
    // that is not empty, and not dynamic
    cl.empty = baseEmpty && !dynamic;
    for (u32 k = 0; k < fields.n; k++)
      if (fields[k].named || fields[k].width != 0) cl.empty = false;
    if (d.isUnion) {
      for (u32 k = 0; k < fields.n; k++)
        if (fields[k].named) L.emptiesOf(t, types, fields[k].ty, 0, eo, ec);
      cl.empty = false;
    }
    free(fields.p);
    u64 bytes = (cur + 7) / 8;
    u64 big = bytes > sz0 ? bytes : sz0;   // the non-virtual size
    // III (vbaseAlloc in Types.lean): the virtual base class subobjects of a most derived object; one
    // that is the primary base of a subobject before it in inheritance graph order is at that
    // subobject's address, the others placed in inheritance graph order as non-virtual bases
    Vec<GraphNode> top;
    {
      Vec<ClassId> seen;
      top.push(GraphNode{d.id, ClassId{}, 0});
      for (u32 k = 0; k < d.nbases; k++) {
        if (d.baseVirtual[k]) {
          bool dup = false;
          for (u32 i = 0; i < seen.n; i++) dup |= seen[i] == d.bases[k];
          if (dup) continue;
          seen.push(d.bases[k]);
          graphOrderOf(d.bases[k], d.bases[k], 0, seen, top);
        } else {
          graphOrderOf(d.bases[k], ClassId{}, boff[k], seen, top);
        }
      }
      free(seen.p);
    }
    auto holderOf = [&](ClassId v) -> int {
      for (u32 i = 0; i < top.n; i++) {
        ClassId p = top[i].cls == d.id ? primaryV : L.cls(top[i].cls)->primaryV;
        if (p.v != NONE && p == v) return (int)i;
      }
      return -1;
    };
    u64 alC = cl.align, szC = big, dsC = bytes;
    Vec<u64> voff;
    u32 eoN = eo.n;
    for (u32 j = 0; j < vbs.n; j++) voff.push(holderOf(vbs[j]) < 0 ? placeBase(vbs[j], dsC, alC, szC) : 0);
    eo.n = ec.n = eoN;   // the non-virtual part's empty class subobjects; those of the others below
    for (u32 j = 0; j < vbs.n; j++) {
      // the offset of a virtual base class at a subobject's address: that subobject's
      ClassId v = vbs[j];
      u64 o = 0;
      for (u32 fuel = 1000; fuel > 0; fuel--) {
        int h = holderOf(v);
        if (h < 0) {
          for (u32 q = 0; q < vbs.n; q++)
            if (vbs[q] == v) o += voff[q];
          break;
        }
        o += top[h].off;
        if (top[h].cont.v == NONE) break;
        v = top[h].cont;
      }
      voff[j] = o;
    }
    free(top.p);
    // S77: the class's own alignment-specifiers raise its alignment, nvalign included, not its data size and non-virtual size
    // (classLayout's classAlign in Types.lean); [dcl.align]/5: not less strict than the alignment it would have without them
    {
      u64 natural = alC > 1 ? alC : 1;
      if (calign && calign < natural) {
        char m[300];
        snprintf(m, sizeof m, "the alignment-specifiers of '%.*s' specify the alignment %llu, less strict than the alignment %llu it would have without them ([dcl.align]/5)",
                 (int)d.name.n, d.name.p, static_cast<unsigned long long>(calign), static_cast<unsigned long long>(natural));
        return err(m);
      }
    }
    cl.nvalign = cl.align > calign ? cl.align : calign;
    cl.align = alC > 1 ? alC : 1;
    if (calign > cl.align) cl.align = calign;
    cl.size = alignUp(szC > 0 ? szC : 1, cl.align);
    cl.dsize = d.isUnion ? cl.size : pod ? cl.size : big;
    cl.nearlyEmpty = dynamic && cl.dsize == 8;
    cl.vbasesFrom = L.vbaseIds.n;
    cl.vbasesN = vbs.n;
    for (u32 j = 0; j < vbs.n; j++) {
      L.vbaseIds.push(vbs[j]);
      L.vbaseOffs.push(voff[j]);
    }
    if (vbs.n > 0) L.anyVirtual = true;
    cl.emptiesFrom = L.emptyOff.n;
    if (cl.empty) {
      L.emptyOff.push(0);
      L.emptyCls.push(d.id);
    }
    for (u32 i = 0; i < eo.n; i++) {
      L.emptyOff.push(eo[i]);
      L.emptyCls.push(ec[i]);
    }
    // the cells, bits and empty class subobjects of the virtual base class subobjects of a most derived
    // object, after those of the non-virtual part
    u32 nvBitsN = bw.n;
    for (u32 j = 0; j < vbs.n; j++) {
      const ClassLayout* v = L.cls(vbs[j]);
      u32 base = bw.n;
      for (u32 i = 0; i < v->nvCellsN(); i++) {
        cells.push(L.cellTys[v->cellsFrom + i]);
        bw.push(L.bitW[v->bitsFrom + i]);
        bl.push(L.bitLoc[v->bitsFrom + i] + base);
      }
      cl.vcells += v->nvCellsN();
      for (u32 i = 0; i < v->nvEmptiesN(); i++) {
        L.emptyOff.push(voff[j] + L.emptyOff[v->emptiesFrom + i]);
        L.emptyCls.push(L.emptyCls[v->emptiesFrom + i]);
        cl.vempties++;
      }
    }
    (void)nvBitsN;
    free(voff.p);
    free(vbs.p);
    cl.emptiesN = L.emptyOff.n - cl.emptiesFrom;
    free(eo.p);
    free(ec.p);
    cl.cellsFrom = L.cellTys.n;
    cl.cellsN = cells.n;
    for (u32 i = 0; i < cells.n; i++) L.cellTys.push(cells[i]);
    free(cells.p);
    cl.bitsFrom = L.bitW.n;
    for (u32 i = 0; i < bw.n; i++) {
      L.bitW.push(bw[i]);
      L.bitLoc.push(bl[i]);
    }
    free(bw.p);
    free(bl.p);
    ci.sFrom = sFrom;
    ci.sN = sN;
    ci.outer = d.outer;
    ci.nsScope = classNs(d.id);
    ci.hasLink = d.hasLink;
    ci.linkName = d.linkName;
    ci.alignSpec = calign;
    ci.hasRoot = linkRoot(d, ci.rootName, ci.rootLine);
    ci.nbases = d.nbases;
    ci.ownFields = d.n + d.unnamedN > 0;
    // [class.virtual]/2: the final overrider in the class of each virtual function of a base class is
    // the class's own function that overrides it, if one does, else its final overrider in the base
    // class; each virtual function the class declares is its own final overrider (overriderTable)
    ci.dtorVirtual = dtorVirtual;
    ci.dtorPure = dtorPure;
    {
      ci.vFrom = virtuals.n;
      bool conflict, conflictDtor;
      buildTable(ci.dtor, ci.dtorDeleted, virtuals, conflict, conflictDtor);
      ci.vN = virtuals.n - ci.vFrom;
      // for the entries whose final overrider is the class's own: how far up the virtual function's
      // class is, and the conversion of a covariant result ([class.virtual]/9)
      auto retClass = [&](TypeId t) {
        const Type& x = types[t];
        return (x.kind == TyKind::Ptr || x.kind == TyKind::Ref) && isClass(x.inner) ? types[x.inner].cls : ClassId{};
      };
      for (u32 i = ci.vFrom; i < virtuals.n; i++) {
        Virtual& v = virtuals[i];
        if (!(v.overCls == d.id)) continue;
        v.thisP = BasePath{};
        v.retCls = ClassId{};
        v.retPath = BasePath{};
        ClassId x = retClass(v.overRet), y = retClass(v.ret);
        if (x.v != NONE && y.v != NONE && !(x == y)) {
          BasePath h;
          if (pathOf(x, y, h)) {
            v.retCls = x;
            v.retPath = h;
          }
        }
      }
    }
    // [basic.type.qualifier]/1: the members of a const-qualified type or an array type of const elements are const
    // objects in every object of the class (ClassLayout.constMembers, [dcl.type.cv]/4)
    cl.constFrom = L.constIdx.n;
    for (u32 k = 0; k < ms.n; k++)
      if ((ms[k].c || arrayConst(ms[k].ty)) && !ms[k].base && types[ms[k].ty].kind != TyKind::Ref) L.constIdx.push(k);
    cl.constN = L.constIdx.n - cl.constFrom;
    L.classes.push(cl);
    // the paths of its subobjects that record the dynamic type (ClassInfo.owners)
    ci.ownersFrom = ownerData.n;
    if (cl.dynamic) {
      BasePath pre;
      ownersOf(d.id, pre, ownerData);
    }
    ci.ownersN = ownerData.n - ci.ownersFrom;
    // and of its virtual base class subobjects, by their paths through the index of each after the
    // members (Layouts.ownersVirtual)
    ci.vownersFrom = ownerData.n;
    if (cl.dynamic)
      for (u32 j = 0; j < cl.vbasesN; j++) {
        BasePath pre;
        pre.k[pre.n++] = cl.membersN + j;
        ownersOf(L.vbase(cl, j), pre, ownerData);
      }
    ci.vownersN = ownerData.n - ci.vownersFrom;
    classes.push(ci);
    // [expr.const.core]/2, [class.dtor]/9, /13: whether destroying an object of the class invokes a non-constexpr
    // function (Env.dtorInvokesUser in Elab.lean, S48): a user-provided destructor, or that of a direct base class
    // subobject or of a non-variant non-static data member (an array's elements too)
    {
      bool bad = ci.userDtor && !ci.dtorConstexpr;
      for (u32 k = 0; k < ci.n && !bad; k++) {
        const MemberInfo& mi = memberInfos[ci.from + k];
        if (k >= ci.nbases && (ci.isUnion || mi.anon)) continue;
        TypeId mt = scalarOf(mi.ty);
        if (types[mt].kind == TyKind::Class && dtorNotConstexpr(types[mt].cls)) bad = true;
      }
      if (bad) {
        userDtors.push(ci.id);
      } else {
        // or user-provided constexpr destructors (Env.dtorConstexprFns, Consts.cxDtors; S51)
        u32 from = cxDtorFns.n;
        if (ci.userDtor && ci.dtorConstexpr) cxDtorFns.push(ci.dtor);
        for (u32 k = 0; k < ci.n; k++) {
          const MemberInfo& mi = memberInfos[ci.from + k];
          if (k >= ci.nbases && (ci.isUnion || mi.anon)) continue;
          TypeId mt = scalarOf(mi.ty);
          const CxDtor* d = types[mt].kind == TyKind::Class ? cxDtorOf(types[mt].cls) : nullptr;
          if (d)
            for (u32 j = 0; j < d->n; j++) cxDtorFns.push(cxDtorFns[d->from + j]);
        }
        if (cxDtorFns.n > from) cxDtors.push(CxDtor{ci.id, from, cxDtorFns.n - from});
      }
    }
    dynTable(classes[classes.n - 1]);
    vtableOf(classes[classes.n - 1]);
    // S78 (ClassInfo.vdealloc): [class.dtor]/15: for a virtual destructor the deallocation function of `delete this`, decided
    // at the closing brace with the class's alignment ([expr.delete]/9), for Program::vdeallocs
    if (classes[classes.n - 1].dtorVirtual) {
      Dealloc dd = usualDeallocWith(point, Str("operator delete"), alignArg(alignOf(types.classT(classes[classes.n - 1].id))), true);
      classes[classes.n - 1].vdeallocFn = dd.fn;
      classes[classes.n - 1].vdeallocAlign = dd.align;
      prog.vdeallocs.push(VDealloc{classes[classes.n - 1].id, dd.fn, dd.align});
    }
    // the implementation's type_info::operator== ([type.info]) and std::bad_cast ([expr.const.core]/2), for constant
    // evaluation (Consts.typeInfoEq, Consts.badCast; S50); the tables of dynTable are its Consts.dyn
    if (ci.id == stdImplClass(Str("type_info"))) {
      typeInfoCls = ci.id;
      typeInfoEq = lookup::FunId{};
      for (u32 k = 0; k < ci.mN; k++)
        if (methodInfos[ci.mFrom + k].name == Str("operator==")) {
          typeInfoEq = methodInfos[ci.mFrom + k].fn;
          break;
        }
    }
    if (ci.id == stdImplClass(Str("bad_cast"))) badCastDefined = true;
    if (ci.id == stdImplClass(Str("bad_array_new_length"))) badArrayNewLengthDefined = true;
    free(ms.p);
    free(baseV.p);
    free(vbaseOrder.p);
    // [namespace.udecl]/10 in the class scope, where each declaration is reachable from the other: a
    // declaration a member using-declarator names potentially conflicts neither with a member of the
    // class of its name, in either order, nor with one another member using-declarator of the class
    // names, the subset naming no member functions (elabClass in Elab.lean)
    u32 savedLine = line;
    for (u32 ui = 0; ui < d.usingsN; ui++) {
      const MemberUsing& u = ast.memberUsings[d.usingsFrom + ui];
      line = u.line;
      bool withOwn = false, withOther = false;
      for (u32 i = 0; i < u.namedN; i++) {
        Denot a;
        if (!denot(ast.ids[u.namedFrom + i], a)) continue;
        for (u32 e = 0; e < lk->log.size(); e++) {
          const lookup::Event& ev = lk->log.v[e];
          if (ev.tag != lookup::EventKind::Member || !(ev.cls == d.id) || !(ev.name == u.name)) continue;
          Denot b;
          if (denot(e, b) && a.conflicts(b)) withOwn = true;
        }
        for (u32 vi = 0; vi < d.usingsN; vi++) {
          const MemberUsing& w = ast.memberUsings[d.usingsFrom + vi];
          if (vi == ui || !(w.name == u.name)) continue;
          for (u32 j = 0; j < w.namedN; j++) {
            u32 id = ast.ids[w.namedFrom + j];
            bool mine = false;
            for (u32 q = 0; q < u.namedN && !mine; q++) mine = ast.ids[u.namedFrom + q] == id;
            Denot b;
            if (!mine && denot(id, b) && a.conflicts(b) && !(a.isFn() && b.isFn())) withOther = true;
          }
        }
      }
      char m[400];
      if (withOwn) {
        lookup::usingNamesConflictMessage(m, sizeof m, u.name);
        return err(m);
      }
      if (withOther) {
        lookup::usingPairConflictMessage(m, sizeof m, u.name);
        return err(m);
      }
    }
    line = savedLine;
    // complete at its closing brace ([class.mem.general]/11); its members have had their entities
    // from their points of declaration, and those are what the complete class says of them
    past(d.done);
    if (!entitiesBound(ci, d)) return err("internal: a member's entity differs from what the complete class says of it");
    // the records of its member functions, bound at their points of declaration, are what the
    // complete class says of them
    if (!recordsBound(ci)) return err("internal: a member function's record differs from what the complete class says of it");
    // [namespace.udecl]/2, /13: the constructors it inherits
    if (d.inheritsN > 0)
      for (u32 i = 0; i < classes.n; i++)
        if (classes[i].id == d.id && !inheritCtors(d, i, false)) return false;
    // S68: whether it is an implicit-lifetime class ([class.prop]/8: an aggregate whose destructor is not user-provided, or
    // a class with a trivial eligible constructor and a trivial, non-deleted destructor), its constructors inherited or not,
    // for the machine's implicit object creation (ClassInfo.implicitLifetime in Elab.lean, ClassLayout.implicitLifetime)
    {
      const ClassInfo& ic = *classById(d.id);
      // S91: or a trivial move constructor that is not deleted
      bool copyOk = false, moveOk = false;
      for (u32 k = 0; k < ic.cN; k++) {
        const CtorInfo& x = ctorAt(ic, k);
        if (x.copy && !x.deleted && !x.inh) copyOk = true;
        if (x.move && x.inlined && !x.deleted && !x.inh) moveOk = true;
      }
      bool il = (ic.aggregate && !ic.userDtor) ||
                ((ic.trivialDefault || (ic.trivialCopy && copyOk) || moveOk) && ic.trivialDtor && !ic.dtorDeleted);
      for (u32 i = 0; i < L.classes.n; i++)
        if (L.classes[i].id == d.id) {
          L.classes[i].implicitLifetime = il;
          L.classes[i].aggregate = ic.aggregate;   // S81
        }
    }
    // a copy constructor that is not trivial and not deleted, implicitly declared or defaulted,
    // copies member by member ([class.copy.ctor]/15): each such function has a definition of its own
    const ClassInfo c = *classById(d.id);
    for (u32 k = 0; k < c.cN; k++) {
      const CtorInfo& x = ctorAt(c, k);
      if (!x.user && !x.inlined && !x.deleted && !x.inh && !synthCopyCtor(d, c, x.fn, types[ctorParam(x, 0)].c, x.move)) return false;
    }
    // a copy or move assignment operator that is not trivial and not deleted, implicitly declared
    // or defaulted, assigns member by member: a definition of its own
    for (u32 k = 0; k < c.aN; k++) {
      const AssignInfo a = assignInfos[c.aFrom + k];
      if (!a.user && !a.deleted && !a.inlined && !synthAssign(d, c, a)) return false;
    }
    // S55: its plan of destruction and whether its constructors are trivial, for the snapshot (Env.dtorPlans)
    dtorPlanOf(*classById(d.id));
    return true;
  }
  // The implicit or defaulted copy constructor that copies member by member ([class.copy.ctor]/15).
  // Its parameter, `X&` or `const X&` (`pc`), names the object copied from; S91: for the move constructor (`mv`), `X&&`,
  // each subobject is initialized from an xvalue (copyCtorDef in Elab.lean).
  bool synthCopyCtor(const ClassDef& d, const ClassInfo& c, lookup::FunId fn, bool pc, bool mv = false) {
    TypeId cty = types.classT(d.id);
    // the parameter: a variable no event declares, keyed by its function and position
    lookup::VarId pid = declareVar(lookup::VarKey::mkParam(fn, 0));
    u32 var = mk(TK::Var);
    prog.exprs[var].obj = Obj::ofVar(pid);
    u32 src = un(TK::RefGlv, typed(un(TK::Load, var), types.ptr(pc, cty)));
    Vec<TInit> inits;
    bool good = true;
    // in the context of the class, which copies its base class subobject
    u32 savedAccess = access.n;
    ClassId sb = subBase, sd = subDerived;
    access.push(d.id);
    for (u32 k = 0; good && k < c.n; k++) {
      dynStep(c, Path(), k, inits);
      basesStep(c, Path(), k, inits);
      // a base class subobject as one, without its virtual base class subobjects
      if (mem(c, k).virt) continue;
      u32 m = un(TK::Member, src);
      prog.exprs[m].cls = d.id;
      prog.exprs[m].value2 = k;
      subBase = mem(c, k).base ? types[mem(c, k).ty].cls : ClassId{};
      subDerived = d.id;
      u32 from = inits.n;
      // the subobject of the parameter's object is const for `const X&` or a const member ([basic.type.qualifier]/1)
      good = copyElem(mem(c, k).ty, m, Path().with(k), inits, pc || mem(c, k).c, mv);
      if (good && mem(c, k).base) asBaseInits(*clsOf(mem(c, k).ty), Path().with(k), inits, from);
      // [except.ctor]/3: each subobject, once copied, is known to be initialized
      if (good) memberDone(c, Path(), k, inits);
    }
    if (good) {
      dynStep(c, Path(), c.n, inits);
      basesStep(c, Path(), c.n, inits);
      startSteps(Path(), inits, 0);
    }
    // /15: the virtual base class subobjects first, once, each from the corresponding one of the
    // parameter, which only the most derived object's constructor initializes ([class.base.init]/7),
    // never an abstract class's ([special]/7)
    Vec<TInit> vinits;
    if (good && prog.layouts.cls(c.id)->dynamic && c.vinitN > 0) vinits.push(at(Path(), setDyn(c, DynPhase::Started, true)));
    bool abstract = isAbstract(cty);
    for (u32 i = 0; good && !abstract && i < c.vinitN; i++) {
      ClassId v = vinitData[c.vinitFrom + i];
      BasePath p;
      if (!View(*this).virtualPath(d.id, v, p)) { good = err("internal: the path to a virtual base class"); break; }
      subBase = v;
      subDerived = d.id;
      u32 from = vinits.n;
      Path vp = Path().with(vbaseIndex(c, v));
      good = copyElem(types.classT(v), toBase(d.id, p, src), vp, vinits, pc, mv);
      if (good) asBaseInits(*classById(v), vp, vinits, from);
      if (good) doneAt(vp, types.classT(v), false, vinits);
    }
    // the most derived object's construction begins before its virtual base class subobjects'
    if (good && c.vinitN > 0) startSteps(Path(), vinits, 0);
    access.n = savedAccess;
    subBase = sb;
    subDerived = sd;
    if (good) {
      TFun tf{fn, types.basic(Basic::Void), prog.params.n, 1, 0, 0};
      prog.params.push(TParam{pid, types.ref(pc, cty, mv)});
      tf.initFrom = prog.inits.n;
      tf.initN = inits.n;
      for (u32 i = 0; i < inits.n; i++) prog.inits.push(inits[i]);
      tf.vinitFrom = prog.inits.n;
      tf.vinitN = vinits.n;
      for (u32 i = 0; i < vinits.n; i++) prog.inits.push(vinits[i]);
      finishSteps(tf);
      prog.funs.push(tf);
      defined.push(fn);
    }
    free(inits.p);
    free(vinits.p);
    return good;
  }
  // The definition of a static data member at namespace scope ([class.static.data]/3, /4); mirrors
  // staticDef in Elab.lean.
  bool staticDef(const VarDecl& d) {
    const ClassInfo* found = classById(d.member);
    if (!found) return err("the class is incomplete here");
    const ClassInfo ci = *found;
    // [dcl.meaning.general]/3, [class.static.data]/3: it defines the variable its class declared with
    // its key, member(class, name) ([basic.link]/8), which must be in the table already
    lookup::VarKey key = lookup::VarKey::mkMember(ci.id, d.name);
    lookup::VarId vid = prog.vars.find(key);
    const StaticInfo* sp = nullptr;
    for (u32 k = 0; vid.v != NONE && k < ci.sN; k++)
      if (staticInfos[ci.sFrom + k].id == vid) sp = &staticInfos[ci.sFrom + k];
    if (!sp) return err("no static data member of that name is declared in the class");
    const StaticInfo si = *sp;
    // [basic.def]/2: a declaration outside the class of one defined in it with `constexpr` is not a definition
    // (deprecated, [depr.static.constexpr]); [class.static.data]/4: without an initializer
    if (si.isConstexpr && d.init == NONE) {
      if (d.ty != si.ty || (d.c || arrayConst(d.ty)) != si.c)
        return err("the redeclaration of a static data member does not have the type of its declaration");   // [basic.link]/11
      return alignStaticRedecl(d, si, false);
    }
    // [basic.def.odr]/2: one definition; an inline one is defined in its class
    if (si.isInline || staticDefined(si.id)) return err("redefinition of a static data member");
    if (d.ty != si.ty || (d.c || arrayConst(d.ty)) != si.c)
      return err("the definition of a static data member does not have the type of its declaration");   // [basic.link]/11
    staticsDefined.push(si.id);
    if (si.hasInit) {
      // /4: initialized in its class, it is defined without an initializer
      if (d.init != NONE) return err("a static data member is initialized in its class and in its definition");
      return alignStaticRedecl(d, si, true);
    }
    // the variable of its key, the one declared in the class: the declaration adds no entry; the
    // initializer is in the scope of the class, with its access
    u32 savedScope = scope, savedAccess = access.n;
    pushInClass(ci.id);
    scope++;
    VarDecl vd = d;
    vd.member = ClassId{};
    lookup::VarId id;
    u32 from, n;
    TypeId ty;
    bool zero;
    alignDecl = &si;
    bool good = var(vd, true, key, id, ty, zero, from, n);
    alignDecl = nullptr;
    popScope(savedScope);
    access.n = savedAccess;
    if (!good) return false;
    return pushGlobal(TGlobal{Obj::ofVar(id), ty, from, n});
  }
  // Whether the initialization of a variable with static storage duration is constant
  // initialization ([basic.start.static]/2, [expr.const.init]); mirrors constInit in Elab.lean.
  bool constAddr(u32 e, u32 fuel) const {
    if (fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    u64 v;
    if ((x.kind == TK::Var && x.flag) || (x.kind == TK::Extend && x.flag) || x.kind == TK::StrLit) return true;
    // a type_info object has static storage duration ([expr.typeid]/1)
    if (x.kind == TK::TypeInfo) return true;
    if (x.kind == TK::Member) return constAddr(x.a, fuel - 1);
    if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay)
      return constAddr(prog.exprs[prog.exprs[x.a].a].a, fuel - 1) && constEval(prog.exprs[x.a].b, v);
    return false;
  }
  // the root of a glvalue constAddr accepts (rootOf in constInit)
  bool rootOf(u32 e, u32 fuel, CRoot& r) const {
    if (fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Var || x.kind == TK::Extend || x.kind == TK::StrLit || x.kind == TK::TypeInfo) {
      CLoc l;
      if (!constPath(e, l)) return false;
      r = l.root;
      return true;
    }
    if (x.kind == TK::Member) return rootOf(x.a, fuel - 1, r);
    if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay)
      return rootOf(prog.exprs[prog.exprs[x.a].a].a, fuel - 1, r);
    return false;
  }
  // a constant pointer value constexpr-representable at namespace scope ([expr.const.init]/2, /3): null, or to or
  // past an object with static storage duration (staticPtr in constInit)
  static bool staticPtr(const CPtr& p) { return p.null || isFnC(p) || p.arr.root.isStatic; }   // S92: [expr.const.init]/2
  bool constInit(u32 e, u32 fuel) const {
    if (fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::IntLit: case TK::FloatLit: case TK::NullPtr: case TK::Zero: return true;
      // an implicitly defined default constructor of a polymorphic class is constexpr
      // ([class.default.ctor]/4): recording the dynamic type is part of a constant initialization
      case TK::SetDynamic: return true;
      // the construction states are part of it too (MODEL.md 9.1)
      case TK::SetState: return true;
      // and what is known to be initialized ([except.ctor]/3)
      case TK::Done: return true;
      // the marks of full-expressions of its own ([intro.execution]/5)
      case TK::FullStart: case TK::FullEnd: return true;
      // S57: the step of a folded initialization that leaves a union without an active member (foldObject)
      case TK::EndActive: case TK::Uninit: case TK::Padding: return true;
      case TK::Addr: case TK::Decay: {
        CPtr p;
        if (constPtr(e, p)) return staticPtr(p);
        // S40's acceptance where constant evaluation does not know the type of the object
        CRoot r;
        TypeId rt;
        return constAddr(x.a, fuel - 1) && !(rootOf(x.a, fuel - 1, r) && rootTy(r, rt));
      }
      case TK::Build:
        for (u32 i = 0; i < x.argsN; i++)
          if (!constInit(prog.inits[x.argsFrom + i].e, fuel - 1)) return false;
        return true;
      case TK::InThis: return constInit(x.a, fuel - 1);
      default: {
        u64 v;
        bool null;
        memptr::MemPtrV m;
        CPtr p;
        if (constEval(e, v) || constMemPtr(e, null, m) || (constPtr(e, p) && staticPtr(p))) return true;
        // a copy by a trivial copy constructor of a constant object, or of a temporary created within the evaluation
        // (copyOf; [class.copy.ctor]/12, /13, /15; S48, before S48 dynamic initialization)
        if (x.kind == TK::Load && isClass(static_cast<TypeId>(x.value))) {
          CLoc l;
          if (!constPath(x.a, l)) return false;
          Vec<CellVal> vals;
          bool ok = copyOf(l, Path(), vals);
          free(vals.p);
          return ok;
        }
        // a class prvalue conditional or comma that initializes the object itself ([dcl.init.general]/15.6.1): the
        // operand a constant condition selects ([expr.cond]/7), the right operand ([expr.comma]/1), its values those
        // tempVals gives, each pointer constexpr-representable (S49; before, dynamic initialization, or a stop for a
        // comma whose left operand is a temporary of class type)
        if (x.kind == TK::Cond || x.kind == TK::Comma) {
          Vec<CellVal> vals;
          bool ok = tempVals(e, vals);
          for (u32 i = 0; ok && i < vals.n; i++) ok = vals[i].v.k != CK::Ptr || staticPtr(vals[i].v.p);
          free(vals.p);
          return ok;
        }
        return false;
      }
    }
  }
  // The operands of a typed expression (TExpr.kids in Elab.lean), as callsImpl visits them.
  // S66: the placement argument of an array placement new-expression (NewArr::place; NONE for any other node).
  u32 placeOf(const TExpr& x) const { return x.kind == TK::NewArray ? prog.newArrs[static_cast<u32>(x.value)].place : NONE; }
  void kidsOf(u32 e, Vec<u32>& out) const {
    const TExpr& x = prog.exprs[e];
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++) out.push(prog.args[x.argsFrom + i]);
    if (x.kind == TK::Build)
      for (u32 i = 0; i < x.argsN; i++) out.push(prog.inits[x.argsFrom + i].e);
    // S62: the placement argument (`a`, below) and the initializations
    if (x.kind == TK::PlacementNew) {
      out.push(x.a);
      for (u32 i = 0; i < x.argsN; i++) out.push(prog.inits[x.argsFrom + i].e);
      return;
    }
    // S63: the initializations (TExpr.kids)
    if (x.kind == TK::NewObj) {
      for (u32 i = 0; i < x.argsN; i++) out.push(prog.inits[x.argsFrom + i].e);
      return;
    }
    // S64: the placement argument, the bound, the initializations of the first elements and of each later one; S65: the
    // argument of `const std::nothrow_t&` (`a`) and the alignment argument (`c`)
    if (x.kind == TK::NewArray) {
      if (placeOf(x) != NONE) out.push(placeOf(x));
      if (x.b != NONE) out.push(x.b);
      if (x.c != NONE) out.push(x.c);
      if (x.a != NONE) out.push(x.a);
      for (u32 i = 0; i < x.argsN; i++) out.push(prog.inits[x.argsFrom + i].e);
      for (u32 i = 0; i < u32(x.value2); i++) out.push(prog.inits[u32(x.value2 >> 32) + i].e);
      return;
    }
    if (x.kind == TK::Inherit) {
      u64 lists[2] = {x.value, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++) out.push(prog.inits[u32(list >> 32) + i].e);
    }
    u32 abc[3] = {x.a, x.b, x.c};
    for (u32 k : abc)
      if (k != NONE) out.push(k);
  }
  // TExpr.varsRead in Elab.lean: whether the expression names one of the variables.
  bool readsAny(u32 e, const Vec<lookup::VarId>& ids, u32 fuel = 100000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Var && x.obj.var.v != NONE)
      for (u32 i = 0; i < ids.n; i++)
        if (ids[i] == x.obj.var) return true;
    Vec<u32> ks;
    kidsOf(e, ks);
    bool r = false;
    for (u32 i = 0; i < ks.n && !r; i++) r = readsAny(ks[i], ids, fuel - 1);
    free(ks.p);
    return r;
  }
  // autoRead in Elab.lean: whether the expression names an object with automatic storage duration.
  bool autoRead(u32 e, u32 fuel = 100000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if ((x.kind == TK::Var || x.kind == TK::Extend) && !x.flag) return true;
    Vec<u32> ks;
    kidsOf(e, ks);
    bool r = false;
    for (u32 i = 0; i < ks.n && !r; i++) r = autoRead(ks[i], fuel - 1);
    free(ks.p);
    return r;
  }
  // autoRoot and autoAddrOf in Elab.lean: whether the glvalue designates an object with automatic storage
  // duration or a subobject of one, and whether an expression takes the address of one.
  bool autoRoot(u32 e, u32 fuel) const {
    if (fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Var || x.kind == TK::Extend) return !x.flag;
    if (x.kind == TK::Member || x.kind == TK::Base) return autoRoot(x.a, fuel - 1);
    if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay)
      return autoRoot(prog.exprs[prog.exprs[x.a].a].a, fuel - 1);
    return false;
  }
  bool autoAddrOf(u32 e, u32 fuel) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if ((x.kind == TK::Addr || x.kind == TK::Decay) && autoRoot(x.a, 1000)) return true;
    Vec<u32> ks;
    kidsOf(e, ks);
    bool r = false;
    for (u32 i = 0; i < ks.n && !r; i++) r = autoAddrOf(ks[i], fuel - 1);
    free(ks.p);
    return r;
  }
  // Env.notUsable in Elab.lean ([expr.const.init]/7).
  bool notUsable(lookup::VarId id) const {
    for (u32 i = potential.n; i > 0; i--)
      if (potential[i - 1].id == id) return !potential[i - 1].ok;
    return true;
  }
  // Env.userFn in Elab.lean: a function the program declares, not constexpr in the subset.
  bool userFn(lookup::FunId f) const {
    for (u32 i = 0; i < funs.n; i++)
      if (funs[i].fn == f) return true;
    for (u32 i = 0; i < recs.n; i++)
      if (recs[i].fn == f) return true;
    for (u32 c = 0; c < classes.n; c++) {
      const ClassInfo& ci = classes[c];
      for (u32 i = 0; i < ci.mN; i++)
        if (methodInfos[ci.mFrom + i].fn == f) return true;
      for (u32 i = 0; i < ci.cN; i++) {
        const CtorInfo& k = ctorInfos[ci.cFrom + i];
        if (k.fn == f && k.user && !k.inh) return true;
      }
      for (u32 i = 0; i < ci.aN; i++)
        if (assignInfos[ci.aFrom + i].fn == f && assignInfos[ci.aFrom + i].user) return true;
      if (ci.userDtor && ci.dtor == f) return true;
    }
    return false;
  }
  // Env.constexprFn in Elab.lean ([dcl.constexpr]/2; S51): a function the program declares `constexpr`; the implicitly
  // declared and defaulted special members are performed without a definition as before.
  bool constexprFn(lookup::FunId f) const {
    for (u32 i = 0; i < funs.n; i++)
      if (funs[i].fn == f && funs[i].isConstexpr) return true;
    for (u32 i = 0; i < recs.n; i++)
      if (recs[i].fn == f && recs[i].isConstexpr) return true;
    for (u32 c = 0; c < classes.n; c++) {
      const ClassInfo& ci = classes[c];
      for (u32 i = 0; i < ci.mN; i++)
        if (methodInfos[ci.mFrom + i].fn == f && methodInfos[ci.mFrom + i].isConstexpr) return true;
      for (u32 i = 0; i < ci.cN; i++) {
        const CtorInfo& k = ctorInfos[ci.cFrom + i];
        if (k.fn == f && k.user && !k.inh && k.isConstexpr) return true;
      }
      for (u32 i = 0; i < ci.aN; i++)
        if (assignInfos[ci.aFrom + i].fn == f && assignInfos[ci.aFrom + i].user && assignInfos[ci.aFrom + i].isConstexpr) return true;
      if (ci.userDtor && ci.dtorConstexpr && ci.dtor == f) return true;
    }
    return false;
  }
  // Env.callWhy in Elab.lean ([expr.const.core]/2; S51): what an invocation of `f` meets, a virtual call (`virt`) by the
  // final overriders of `f` in the complete classes (Env.overriders).
  NotConst callWhy(lookup::FunId f, bool virt) const {
    bool cx = constexprFn(f);
    if (virt)
      for (u32 c = 0; c < classes.n && !cx; c++) {
        const ClassInfo& ci = classes[c];
        for (u32 i = 0; i < ci.vN && !cx; i++)
          if (virtuals[ci.vFrom + i].fn == f && constexprFn(virtuals[ci.vFrom + i].over)) cx = true;
      }
    if (cx) {
      bool def = false;
      for (u32 i = 0; i < defined.n; i++)
        if (defined[i] == f) def = true;
      return !virt && !def ? NotConst::UndefinedConstexpr : NotConst::ConstexprCall;
    }
    return userFn(f) ? NotConst::Call : NotConst::Unknown;
  }
  // whyNot and whyNotL in Elab.lean: the first rule of NotConstant the evaluation of `e` meets.
  bool isConstAny(u32 a) const {
    u64 v;
    CPtr p;
    bool null;
    memptr::MemPtrV m;
    return constEval(a, v) || constPtr(a, p) || constMemPtr(a, null, m);
  }
  // a variable that is not usable in constant expressions: a reference is treated as binding to an unspecified
  // object ([expr.const.core]/9), an object's value is not read ([expr.const.core]/2)
  NotConst unusable(lookup::VarId id) const {
    for (u32 i = objTypes.n; i > 0; i--)
      if (sameObj(objTypes[i - 1].obj, Obj::ofVar(id)))
        return types[objTypes[i - 1].ty].kind == TyKind::Ref ? NotConst::UnknownRef : NotConst::Read;
    return NotConst::Read;
  }
  NotConst readWhy(const CLoc& l) const {
    // a temporary created within the evaluation: a non-active union member (S48; a bit-field too before S49)
    if (l.root.k == RootK::Temp) {
      Vec<CellVal> vals;
      NotConst why = NotConst::Unknown;
      CVal o;
      if (tempRootVals(l.root.e, vals) && cellOf(static_cast<TypeId>(prog.exprs[l.root.e].value), vals, l.path, o, &why))
        why = NotConst::Unknown;
      free(vals.p);
      return why;
    }
    if (l.root.k != RootK::Obj) return NotConst::Unknown;
    if (l.root.obj.var.v != NONE && notUsable(l.root.obj.var)) return unusable(l.root.obj.var);
    for (u32 i = 0; i < unusableTemps.n; i++)
      if (l.root.obj.var.v == NONE && unusableTemps[i].v == l.root.obj.temp.v) return NotConst::ReadTemp;
    const Const* k = constOfObj(l.root.obj);
    if (!k) return NotConst::Unknown;
    NotConst why;
    CVal o;
    if (constCell(*k, l.path, o, &why)) return NotConst::Unknown;
    return why;
  }
  NotConst whyNot(u32 e, u32 fuel) const {
    if (fuel == 0) return NotConst::Unknown;
    const TExpr& x = prog.exprs[e];
    u64 v;
    // the first of the operands that constant evaluation does not find constant, else `own`
    auto first = [&](u32 a, u32 b, NotConst own) {
      if (!isConstAny(a)) return whyNot(a, fuel - 1);
      if (b != NONE && !isConstAny(b)) return whyNot(b, fuel - 1);
      return own;
    };
    switch (x.kind) {
      // [expr.const.core]/2: the invocation of a function (callWhy, S51), a virtual call by its possible targets
      case TK::Call: case TK::Ctor: case TK::Inherit: return callWhy(x.fn, false);
      // S92: a call through a pointer, whose function the machine's constant mode finds and checks
      case TK::CallPtr: return NotConst::ConstexprCall;
      case TK::MCall: return callWhy(x.fn, x.vcall != 0);
      // S61: an explicit destructor call and a pseudo-destructor call are the machine's constant mode's
      case TK::DtorCall: case TK::PseudoDtor: return NotConst::ConstexprCall;
      // S67: a call of a replaceable global allocation or deallocation function, not constexpr
      // S70: the non-allocating forms are constexpr ([new.syn]) and defined in <new> (Elab.lean's whyNot): the invocation's
      // rules, the call's value in the machine's constant mode
      case TK::AllocCall:
        if ((x.value & 1) && x.argsN == 2 && x.value2 == (static_cast<u64>(AllocParam::Ptr) << 2) && x.fn.v != NONE)
          return callWhy(x.fn, false);
        return NotConst::Call;
      // S62: a placement new-expression: [expr.const.core]/2's new-expression bullet, the machine's constant mode's
      case TK::PlacementNew: return NotConst::ConstexprCall;
      // S63: a non-placement new-expression and a delete-expression: the machine's constant mode decides their bullets
      case TK::NewObj: case TK::DeleteObj: case TK::NewArray: case TK::DeleteArray: return NotConst::ConstexprCall;
      case TK::ThrowE: case TK::Rethrow: return NotConst::Exception;
      case TK::Assign: case TK::Compound: case TK::PostIncr: return NotConst::Modification;
      case TK::Load: {
        // a variable named with constant subscripts: whether it is usable first
        lookup::VarId id;
        Path path;
        if (constPathVar(x.a, id, path) && notUsable(id)) return unusable(id);
        CLoc l;
        if (constPath(x.a, l)) return readWhy(l);
        return whyNotL(x.a, fuel - 1);
      }
      case TK::UCharValue: return whyNot(x.a, fuel - 1);   // S72: the read or call it marks
      case TK::IntConv: case TK::BitNot: case TK::LogNot: case TK::FloatConv: case TK::PtrToBool:
        return first(x.a, NONE, NotConst::Unknown);
      case TK::Neg: case TK::FNeg: case TK::EnumConv: return first(x.a, NONE, NotConst::Undefined);
      case TK::Arith: case TK::Shift: case TK::FArith: return first(x.a, x.b, NotConst::Undefined);
      case TK::Cmp: case TK::FCmp: return first(x.a, x.b, NotConst::Unknown);
      // [expr.add]/4, /5: out of the array object, or two pointers into different array objects
      case TK::PtrAdd: case TK::Index: case TK::PtrDiff: return first(x.a, x.b, NotConst::Undefined);
      // [expr.eq]/4, /5, [expr.rel]/5: a result that is unspecified
      case TK::PtrCmp: {
        CPtr p, q;
        NotConst own = NotConst::Unknown;
        if (constPtr(x.a, p) && constPtr(x.b, q)) {
          PtrOrd o = cmpPtr(p, q);
          // S54: the bullet on potentially non-unique objects, for an equality operator
          own = o == PtrOrd::Unknown ? NotConst::Unknown
                : o == PtrOrd::NonUnique && (static_cast<CmpOp>(x.op) == CmpOp::Eq || static_cast<CmpOp>(x.op) == CmpOp::Ne)
                  ? NotConst::NonUnique : NotConst::Unspecified;
        }
        return first(x.a, x.b, own);
      }
      case TK::MemPtrCmp: {
        memptr::MemPtrV pa, pb;
        bool na, nb;
        NotConst own = NotConst::Unknown;
        if (constMemPtr(x.a, na, pa) && constMemPtr(x.b, nb, pb) &&
            memptr::eq(prog.layouts, types, static_cast<u32>(x.value), na ? nullptr : &pa, nb ? nullptr : &pb) == 2)
          own = NotConst::Unspecified;
        return first(x.a, x.b, own);
      }
      case TK::MemPtrConv: case TK::MemPtrCast: return first(x.a, NONE, NotConst::Undefined);
      // [conv.ptr]/3, [expr.static.cast]/10, /2: a pointer to or past an object whose type constant evaluation knows
      // that the conversion does not apply to (S46)
      case TK::Upcast: case TK::Downcast: case TK::DowncastRef: {
        CPtr p;
        TypeId rt;
        NotConst own = NotConst::Unknown;
        if (constPtr(x.a, p) && !p.null && rootTy(p.arr.root, rt)) own = x.kind == TK::Upcast ? NotConst::Upcast : NotConst::Downcast;
        return first(x.a, NONE, own);
      }
      // [expr.dynamic.cast]/6 to /10, [expr.typeid]/3, /4: the operand first, then the dynamic type; /2's bullet for a
      // glvalue designated by an id-expression naming a variable not usable in constant expressions (S50)
      // S75: the operand of a dynamic_cast whose result is the operand (/3, /4), as the operand
      case TK::DynCheck: return whyNot(x.a, fuel - 1);
      case TK::DynCast: case TK::DynCastRef: case TK::TypeidDyn: {
        CPtr p, q;
        NotConst own = NotConst::Unknown;
        if (constPtr(x.a, p) && !dynamicC(e, p, q, own)) {
          lookup::VarId id;
          Path path;
          if (own == NotConst::DynUnknownVia && x.kind != TK::DynCast && !(x.kind == TK::TypeidDyn && x.flag) &&
              prog.exprs[x.a].kind == TK::Addr && constPathVar(prog.exprs[x.a].a, id, path) && notUsable(id))
            own = NotConst::DynUnknown;
        } else own = NotConst::Unknown;
        return first(x.a, NONE, own);
      }
      // [type.info]: type_info::operator==, its operands first (S50)
      case TK::OpCall: {
        const TExpr& m = prog.exprs[x.a];
        if (m.kind != TK::MCall || typeInfoEq.v == NONE || !(m.fn == typeInfoEq) || m.argsN != 1) return NotConst::Unknown;
        CLoc l;
        if (!constPath(m.a, l)) return whyNotL(m.a, fuel - 1);
        return first(prog.args[m.argsFrom], NONE, NotConst::Unknown);
      }
      case TK::LogAnd: case TK::LogOr: return first(x.a, NONE, whyNot(x.b, fuel - 1));
      case TK::Cond:
        if (x.flag) return NotConst::Unknown;
        if (!constEval(x.a, v)) return whyNot(x.a, fuel - 1);
        return whyNot(v != 0 ? x.b : x.c, fuel - 1);
      case TK::Comma: {
        if (prog.exprs[x.a].kind == TK::Var) return whyNot(x.b, fuel - 1);
        CLoc l;
        if (isConstAny(x.a) || constPath(x.a, l)) return whyNot(x.b, fuel - 1);
        return first(x.a, NONE, whyNot(x.b, fuel - 1));
      }
      case TK::Temp: case TK::ConstObj: {
        // a temporary of class type created within the evaluation: its initialization first, then its destruction at
        // the end of the full-expression ([class.temporary]/4), which invokes a non-constexpr function if
        // userDtors has its class ([expr.const.core]/2; S48)
        const TExpr& m = prog.exprs[x.kind == TK::ConstObj ? x.a : e];
        if (m.kind == TK::Temp && types[static_cast<TypeId>(m.value)].kind == TyKind::Class) {
          NotConst r = whyNot(m.a, fuel - 1);
          if (r != NotConst::Unknown) return r;
          if (dtorNotConstexpr(types[static_cast<TypeId>(m.value)].cls)) return NotConst::Call;
          // or user-provided constexpr destructors: one undefined at the point, or their constant evaluation (S51)
          if (const CxDtor* d = cxDtorOf(types[static_cast<TypeId>(m.value)].cls)) {
            for (u32 j = 0; j < d->n; j++)
              if (callWhy(cxDtorFns[d->from + j], false) == NotConst::UndefinedConstexpr) return NotConst::UndefinedConstexpr;
            return NotConst::ConstexprCall;
          }
          // a pointer into another such temporary (CScalar, S49)
          Vec<CellVal> vals;
          bool ptr = false;
          if (tempVals(m.a, vals))
            for (u32 i = 0; i < vals.n; i++) ptr |= vals[i].v.k == CK::Ptr && !vals[i].v.p.null && vals[i].v.p.arr.root.k == RootK::Temp;
          free(vals.p);
          return ptr ? NotConst::TempPtr : NotConst::Unknown;
        }
        return whyNotL(x.a, fuel - 1);
      }
      case TK::Addr: case TK::Decay: case TK::InThis: return whyNotL(x.a, fuel - 1);
      case TK::Build:
        for (u32 i = 0; i < x.argsN; i++)
          if (!constInit(prog.inits[x.argsFrom + i].e, 1000)) return whyNot(prog.inits[x.argsFrom + i].e, fuel - 1);
        return NotConst::Unknown;
      default: return NotConst::Unknown;
    }
  }
  NotConst whyNotL(u32 e, u32 fuel) const {
    if (fuel == 0) return NotConst::Unknown;
    const TExpr& x = prog.exprs[e];
    u64 v;
    CPtr p;
    if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay) {
      if (!constEval(prog.exprs[x.a].b, v)) return whyNot(prog.exprs[x.a].b, fuel - 1);
      if (!constPtr(prog.exprs[x.a].a, p)) return whyNotL(prog.exprs[prog.exprs[x.a].a].a, fuel - 1);
      return NotConst::Undefined;
    }
    // [expr.unary.op]/1: through the null pointer value, or past the end of an array
    if (x.kind == TK::Deref || x.kind == TK::RefGlv) return constPtr(x.a, p) ? NotConst::Undefined : whyNot(x.a, fuel - 1);
    if (x.kind == TK::Member || x.kind == TK::Base) return whyNotL(x.a, fuel - 1);
    if (x.kind == TK::MemAccess) {
      CLoc l;
      bool null;
      memptr::MemPtrV m;
      if (!constPath(x.a, l)) return whyNotL(x.a, fuel - 1);
      if (!constMemPtr(x.b, null, m)) return whyNot(x.b, fuel - 1);
      // [expr.mptr.oper]/6: the null member pointer value
      return null ? NotConst::Undefined : NotConst::Unknown;
    }
    if (x.kind == TK::Cond && x.flag) {
      if (!constEval(x.a, v)) return whyNot(x.a, fuel - 1);
      return whyNotL(v != 0 ? x.b : x.c, fuel - 1);
    }
    if (x.kind == TK::Var || x.kind == TK::StrLit || x.kind == TK::TypeInfo) return NotConst::Unknown;
    return whyNot(e, fuel - 1);
  }
  // constInitCx in Elab.lean: constInit for a constexpr variable, also a copy of an object of a constant
  // variable whose values constant evaluation represents, and (`automatic`) the address of an object with
  // automatic storage duration ([expr.const.init]/2, /3).
  bool autoAddr(u32 e, u32 fuel) const {
    if (fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    u64 v;
    if (x.kind == TK::Var || x.kind == TK::StrLit || x.kind == TK::TypeInfo || x.kind == TK::Extend) return true;
    if (x.kind == TK::Member) return autoAddr(x.a, fuel - 1);
    if (x.kind == TK::Deref && prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay)
      return autoAddr(prog.exprs[prog.exprs[x.a].a].a, fuel - 1) && constEval(prog.exprs[x.a].b, v);
    return false;
  }
  bool constInitCx(u32 e, bool automatic, u32 fuel) const {
    if (fuel == 0) return false;
    if (constInit(e, fuel)) return true;
    // for automatic storage duration, every pointer value constant evaluation finds that does not point into a temporary
    // created within the evaluation ([expr.const.init]/2, /3; S50, before only `&x` forms)
    CPtr p;
    if (automatic && constPtr(e, p) && (p.null || isFnC(p) || p.arr.root.k != RootK::Temp)) return true;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Addr: case TK::Decay: return automatic && autoAddr(x.a, fuel - 1);
      case TK::Build:
        for (u32 i = 0; i < x.argsN; i++)
          if (!constInitCx(prog.inits[x.argsFrom + i].e, automatic, fuel - 1)) return false;
        return true;
      case TK::InThis: return constInitCx(x.a, automatic, fuel - 1);
      case TK::Load: {
        if (!isClass(static_cast<TypeId>(x.value))) return false;
        // a copy of a constant object, or of a temporary created within the evaluation (S48)
        CLoc l;
        if (!constPath(x.a, l)) return false;
        Vec<CellVal> vals;
        bool ok = copyOf(l, Path(), vals);
        free(vals.p);
        return ok;
      }
      // a class prvalue conditional or comma that initializes the object itself, for automatic storage duration with
      // the addresses of objects with automatic storage duration too (S49)
      case TK::Cond: case TK::Comma: {
        if (!automatic) return false;
        Vec<CellVal> vals;
        bool ok = tempVals(e, vals);
        for (u32 i = 0; ok && i < vals.n; i++) ok = vals[i].v.k != CK::Ptr || vals[i].v.p.null || vals[i].v.p.arr.root.k != RootK::Temp;
        free(vals.p);
        return ok;
      }
      default: return false;
    }
  }
  // constexprVerdict in Elab.lean ([dcl.constexpr]/6, [expr.const.init]/4): none (true) if the initialization
  // is constant-initializable as far as constant evaluation finds, else the first rule that makes one of its
  // expressions not a constant expression.
  bool constexprVerdict(bool isStatic, const TInit* inits, u32 n, NotConst& r) const {
    for (u32 i = 0; i < n; i++) {
      u32 e = inits[i].e;
      if (constInit(e, 1000) || constInitCx(e, !isStatic, 1000)) continue;
      // a pointer into a temporary created within the evaluation (S48)
      CPtr p;
      if (constPtr(e, p) && !p.null && p.arr.root.k == RootK::Temp) {
        r = NotConst::TempResult;
        return false;
      }
      r = whyNot(e, 1000);
      if (r == NotConst::Unknown && isStatic && autoAddrOf(e, 1000)) r = NotConst::Automatic;
      return false;
    }
    return true;
  }
  // [expr.reinterpret.cast]: whether a reinterpret_cast, or one followed by a const_cast, converts the prvalue of
  // `r` to `to`, the qualifications aside, for the conversions [expr.cast]/4 reaches when no static_cast performs
  // the conversion (reinterpretable in Elab.lean): between pointers (/6 to /8), between pointers to data members
  // (/10), from a pointer or std::nullptr_t to an integral type large enough to hold a pointer (/4), from an
  // integral or enumeration type to a pointer (/5).
  bool reinterpretable(TypeId to, R r) {
    TypeId f = rvalueTy(r);
    const Type T = types[to], F = types[f];
    auto large = [&](const Type& b) {
      return b.kind == TyKind::Basic && isInteger(b.basic) && sizeOf(types.basic(b.basic)) >= sizeOf(types.ptr(false, types.basic(Basic::Void)));
    };
    if ((T.kind == TyKind::Ptr && F.kind == TyKind::Ptr) || (T.kind == TyKind::MemPtr && F.kind == TyKind::MemPtr)) return true;
    if (T.kind == TyKind::Basic && (F.kind == TyKind::Ptr || (F.kind == TyKind::Basic && F.basic == Basic::NullptrT))) return large(T);
    if (T.kind == TyKind::Ptr && F.kind == TyKind::Basic) return isInteger(F.basic);
    if (T.kind == TyKind::Ptr && F.kind == TyKind::Enum) return true;
    return false;
  }
  // [expr.const.cast]: const_cast<to>(v) of the operand `r` (constCast in Elab.lean). /1: to an lvalue reference
  // type an lvalue, otherwise a prvalue after the lvalue-to-rvalue, array-to-pointer and function-to-pointer
  // conversions; no other conversion than those of /3 (similar object pointer or pointer to data member types
  // with the same levels: the value unchanged) and /4 (an lvalue to an lvalue reference if pointers convert so:
  // the same object; S90: a glvalue, or a class prvalue materialized, to an rvalue reference: an xvalue of the same
  // object).
  bool constCast(TypeId to, R r, R& out) {
    const Type T = types[to];
    if (T.kind == TyKind::Ref) {
      bool rv = T.bound == 1;
      if (rv && !r.lvalue && !r.xv && isClass(r.ty)) {
        r.e = tempOf(r.c, r.ty, r.e);
        r.xv = true;
      }
      if (rv && !r.lvalue && !r.xv)
        return err("a const_cast to an rvalue reference type of a prvalue that is not of a class or array type ([expr.const.cast]/4)");
      if (!rv && !r.lvalue) return err("a const_cast to an lvalue reference type of an operand that is not an lvalue ([expr.const.cast]/4)");
      if (!overload::constCastable(types, types.ptr(r.c, r.ty), types.ptr(T.c, T.inner)))
        return err("a const_cast to a reference type from an lvalue whose type a const_cast of pointers does not convert to it ([expr.const.cast]/1, /3, /4)");
      // [I] /4 and [class.bit]/3 do not say what the result is for a bit-field (MODEL.md 14)
      if (r.bit != NONE) return err("a const_cast of a bit-field is not in the reference yet");
      out = R{r.e, T.inner, !rv, T.c, false, rv};
      return true;
    }
    if (T.kind == TyKind::Ptr || T.kind == TyKind::MemPtr) {
      R pr = rvalue(r);
      if (!overload::constCastable(types, pr.ty, to))
        return err("a const_cast between types that are not similar object pointer or pointer to data member types with the same levels ([expr.const.cast]/1, /3)");
      out = R{pr.e, to, false, false, false};
      return true;
    }
    return err("a const_cast to a type that is not a pointer, a pointer to data member or an lvalue reference ([expr.const.cast]/1: no other conversion shall be performed explicitly using const_cast)");
  }
  // [expr.cast]/4: the const_cast interpretation of a cast in C-style or functional notation applies
  // (constCastApplies).
  bool constCastApplies(TypeId to, R r) {
    const Type T = types[to];
    if (T.kind == TyKind::Ref)
      return (r.lvalue || (T.bound == 1 && (r.xv || isClass(r.ty)))) &&
             overload::constCastable(types, types.ptr(r.c, r.ty), types.ptr(T.c, T.inner));
    if (T.kind == TyKind::Ptr || T.kind == TyKind::MemPtr) return overload::constCastable(types, rvalueTy(r), to);
    return false;
  }
  // [expr.const.cast]/6, /7: whether the conversion of `r` to `to` casts away constness, for a reference type
  // as a conversion of pointers (castAway).
  bool castAway(TypeId to, R r) {
    const Type T = types[to];
    if (T.kind == TyKind::Ref) return overload::castsAwayConst(types, types, types.ptr(r.c, r.ty), types.ptr(T.c, T.inner));
    return overload::castsAwayConst(types, types, rvalueTy(r), to);
  }
  // [expr.cast]/4, [expr.type.conv]/2: a cast in C-style or functional notation (`cstyle`) or a static_cast
  // (castExpr in Elab.lean): one that casts away no constness is a static_cast if one performs it, else a
  // reinterpret_cast or not a cast; one that does is a const_cast if that applies, else a static_cast to the
  // target with the operand's qualifications at each level followed by a const_cast, else a reinterpret_cast
  // followed by a const_cast.
  bool castExpr(bool cstyle, bool tyc, TypeId to, R r, R& out) {
    if (!cstyle || !castAway(to, r)) return staticCast(cstyle, tyc, to, r, out);
    if (constCastApplies(to, r)) return constCast(to, r, out);
    const Type T = types[to];
    if (T.kind == TyKind::Ref) {
      TypeId mid = types.ref(T.c || r.c, overload::addConstOf(types, types, T.inner, r.ty), T.bound == 1);
      if (!staticCast(cstyle, tyc, mid, r, out)) return false;
      // the static_cast binds a temporary of its own or an rvalue: [I] CWG 2878 (staticCast)
      bool own = prog.exprs[out.e].kind == TK::ConstObj && prog.exprs[prog.exprs[out.e].a].kind == TK::Temp;
      if (!T.c && (!r.lvalue || own))
        return err("a cast in C-style or functional notation to a reference to a non-const type, as a static_cast to a reference to const followed by a const_cast, of an rvalue or binding a temporary ([expr.cast]/4; CWG 2878) is not in the reference yet");
      out.ty = T.inner;
      out.c = T.c;
      return true;
    }
    TypeId mid = overload::addConstOf(types, types, to, rvalueTy(r));
    if (!staticCast(cstyle, tyc, mid, r, out)) return false;
    out.ty = to;
    return true;
  }
  // [expr.static.cast], and [expr.cast]/4, [expr.type.conv]/2 for a static_cast in C-style or functional notation
  // (`cstyle`), with its additional conversions to and from inaccessible base classes: static_cast<to> of `r`;
  // `tyc` the top-level const of the target. In C-style or functional notation a conversion no static_cast
  // performs is a reinterpret_cast where one converts so (reinterpretable). Mirrors staticCast in Elab.lean.
  bool staticCast(bool cstyle, bool tyc, TypeId to, R r, R& out) {
    // [expr.static.cast], [expr.cast], [expr.type.conv] for conversions that are also
    // implicit, plus the conversion from void* ([expr.static.cast]/12)
    if (types.isBasic(to, Basic::Void)) {
      // [expr.static.cast]/4: the operand is a discarded-value expression
      out = R{bin(TK::Comma, discard(r), intLit(Basic::Int, 0)), to, false, false, false};
      return true;
    }
    R pr = rvalue(r);
    if (isPtr(to) && isPtr(pr.ty) && types.isBasic(types[pr.ty].inner, Basic::Void)) {
      if (types[to].c || !types[pr.ty].c) {
        u32 e = pr.e;
        if (!types.isBasic(types[to].inner, Basic::Void)) {
          e = un(TK::FromVoid, pr.e);
          prog.exprs[e].value = types[to].inner;
        }
        out = R{e, to, false, false, false};
        return true;
      }
      return err("a cast cannot remove const here");
    }
    // [expr.cast]/4: a cast in C-style or functional notation may convert to or from an
    // inaccessible base class
    bool anyAcc = cstyle;
    if (isPtr(to) && isPtr(pr.ty)) {
      bool cv = types[to].c || !types[pr.ty].c;
      bool down = ptrBaseSteps(to, pr.ty), up = ptrBaseSteps(pr.ty, to);
      if (down || up) {
        if (!cv) return err("a cast cannot remove const here");
        TypeId d = types[down ? to : pr.ty].inner, b = types[down ? pr.ty : to].inner;
        // [expr.static.cast]/10: not from a virtual base class or a base class of one; in C-style
        // notation too ([expr.cast]/4 converts only from a non-virtual base class)
        if (down && View(*this).transitivelyVirtual(types[d].cls, types[b].cls))
          return err("a cast to a derived class from a virtual base class or a base class of one");
        BasePath n;
        if (!basePath(types[d].cls, types[b].cls, n)) return false;
        if (!anyAcc && !baseOk(types[b].cls, types[d].cls)) return err("the base class is inaccessible here");
        u32 e;
        if (down) {
          // [expr.static.cast]/10: to a pointer to a derived class, with at least the qualification;
          // ill-formed without a valid conversion back ([conv.ptr]/3)
          e = upcast(to, n, pr.e, TK::Downcast);
        } else {
          e = upcast(pr.ty, n, pr.e);   // [conv.ptr]/3
        }
        out = R{e, to, false, false, false};
        return true;
      }
    }
    if (types[to].kind == TyKind::MemPtr && types[pr.ty].kind == TyKind::MemPtr) {
      const Type T = types[to], F = types[pr.ty];
      if (T.inner == F.inner && T.cls != F.cls) {
        bool cv = T.c || !F.c;
        // [expr.static.cast]/11: to a pointer to member of a base class, with at least the
        // qualification; ill-formed without a valid conversion back ([conv.mem]/2: an ambiguous, a
        // transitively virtual or an inaccessible base, the access aside in C-style or functional
        // notation, [expr.cast]/4)
        if (View(*this).derived(F.cls, T.cls)) {
          if (!cv) return err("a cast cannot remove const here");
          u32 back;
          if (!memPtrToDerived(F.cls, T.cls, pr.e, anyAcc, back)) return false;
          BasePath n;
          if (!basePath(F.cls, T.cls, n)) return false;
          out = R{memPtrPath(TK::MemPtrCast, F.cls, n, pr.e), to, false, false, false};
          return true;
        }
        // [expr.static.cast]/4: as `T t(E)`, [conv.mem]/2; [expr.cast]/4: also from an inaccessible
        // base class
        if (View(*this).derived(T.cls, F.cls)) {
          if (!cv) return err("a cast cannot remove const here");
          u32 e;
          if (!memPtrToDerived(T.cls, F.cls, pr.e, anyAcc, e)) return false;
          out = R{e, to, false, false, false};
          return true;
        }
      }
    }
    if (types[to].kind == TyKind::Ref) {
      bool c = types[to].c;
      TypeId t = types[to].inner;
      // [expr.static.cast]/1: an lvalue for an lvalue reference type, an xvalue for an rvalue reference to an object type
      // (S90)
      bool rv = types.isRvalueRef(to);
      // [expr.static.cast]/5: otherwise as `T t(E);` for an invented variable `t`, the result `t`: an lvalue
      // designating the object the reference binds, a temporary materialized there (RefUse::Cast: the
      // full-expression's, a const object, [dcl.init.ref]/5) unless it binds directly. [expr.cast]/4: a cast in
      // C-style or functional notation to a reference to a non-const type that no static_cast performs: the
      // static_cast to a reference to const followed by a const_cast, where that binds a temporary or an rvalue,
      // stops ([I] CWG 2878); otherwise for a glvalue a reinterpret_cast ([expr.reinterpret.cast]/11), which stops
      auto reinterp = [&] {
        diag.ok = true;
        return err("a cast in C-style or functional notation that is a reinterpret_cast ([expr.cast]/4, [expr.reinterpret.cast]) is not in the reference yet");
      };
      auto viaTemp = [&](R x) -> bool {
        u32 p = NONE, v = NONE;
        Diag d;
        if (cstyle && !c && !rv) {
          if (attempt([&] { return bindRef(types.ref(true, t), x, RefUse::Cast, p, v); }, d))
            return err("a cast in C-style or functional notation to a reference to a non-const type, as a static_cast to a reference to const followed by a const_cast, of an rvalue or binding a temporary ([expr.cast]/4; CWG 2878) is not in the reference yet");
          if (!isNotYet(d.msg) && (x.lvalue || x.xv)) return reinterp();
        }
        if (!attempt([&] { return bindRef(to, x, RefUse::Cast, p, v); }, d)) {
          if (cstyle && !isNotYet(d.msg) && (x.lvalue || x.xv)) return reinterp();
          diag = d;
          return false;
        }
        if (prog.exprs[p].kind != TK::Addr) return err("internal: a cast to a reference type");
        out = R{prog.exprs[p].a, t, !rv, c, false, rv};
        return true;
      };
      if (baseSteps(t, r.ty)) {
        // [expr.static.cast]/2: an lvalue of a base class to a reference to a derived class, and (S90) an xvalue of one to
        // an rvalue reference to it; a prvalue is not one (/5's `T t(E)`, a user-defined conversion), nor an xvalue to an
        // lvalue reference
        // [basic.lval]/7: a class prvalue operand is materialized, an xvalue (S90: observable for an rvalue reference), its
        // destructor potentially invoked ([class.temporary]/1)
        if (rv && !r.lvalue && !r.xv) {
          if (!dtorCheck(r.ty)) return false;
          r.e = tempOf(r.c, r.ty, r.e);
          r.xv = true;
        }
        if ((!r.lvalue && !r.xv) || (r.xv && !rv)) return viaTemp(r);
        if (r.c && !c) return err("a cast cannot remove const here");
        // /2: not from a virtual base class or a base class of one
        if (View(*this).transitivelyVirtual(types[t].cls, types[r.ty].cls))
          return err("a cast to a derived class from a virtual base class or a base class of one");
        BasePath n;
        if (!basePath(types[t].cls, types[r.ty].cls, n)) return false;
        if (!anyAcc && !baseOk(types[r.ty].cls, types[t].cls)) return err("the base class is inaccessible here");
        u32 e = upcast(types.ptr(false, t), n, un(TK::Addr, r.e), TK::DowncastRef);
        out = R{un(TK::RefGlv, e), t, !rv, c, false, rv};
        return true;
      }
      // [expr.static.cast]/5: as `T t(E)`, for a reference bound directly to an lvalue of the type or of a class derived
      // from it; /3 (S90): an lvalue to an rvalue reference to a type reference-compatible with its type, a bit-field's
      // value materialized (viaTemp); an xvalue binds an rvalue reference directly by /5
      R b = r;
      refPrvalue(c, b);
      if (!asBase(t, b, anyAcc)) return false;
      if ((b.lvalue || (rv && b.xv)) && b.ty == t && (c || !b.c) && b.bit == NONE) {
        out = R{b.e, t, !rv, c, false, rv};
        return true;
      }
      if (rv && b.lvalue && b.bit != NONE) {
        R pv = rvalue(b);
        pv.bit = NONE;
        return viaTemp(pv);
      }
      return viaTemp(b);
    }
    if (const EnumInfo* i = enumOf(to)) {
      // [expr.static.cast]/8
      u32 v;
      Basic from;
      if (intValue(pr, true, v, from)) {
        out = R{enumConv(*i, from, v), to, false, false, false};
        return true;
      }
      // from a floating-point type: to the underlying type ([conv.fpint]), then to the enumeration
      if (!isFloatTy(pr.ty)) return err("cannot cast this to an enumeration");
      out = R{enumConv(*i, i->underlying, toArith(i->underlying, basicOf(pr.ty), pr.e)), to, false, false, false};
      return true;
    }
    if (types[to].kind == TyKind::Basic && types[pr.ty].kind == TyKind::Enum) {
      // [expr.static.cast]/7: also from a scoped enumeration, to an integral or a
      // floating-point type
      u32 v;
      Basic u;
      if (!intValue(pr, true, v, u) || !isArith(basicOf(to))) return err("cannot cast an enumeration to this type");
      out = R{toArith(basicOf(to), u, v), to, false, false, false};
      return true;
    }
    u32 v;
    // S72: the cast's own value is carried by the use it is the operand of (carry), not here
    if (!convertDirect(to, r, v, false)) {
      // [expr.cast]/4: in C-style or functional notation, a conversion no static_cast performs may be a
      // reinterpret_cast
      if (cstyle && !isNotYet(diag.msg) && reinterpretable(to, r)) {
        diag.ok = true;
        return err("a cast in C-style or functional notation that is a reinterpret_cast ([expr.cast]/4, [expr.reinterpret.cast]) is not in the reference yet");
      }
      return false;
    }
    // [expr.static.cast]/4, [expr.type]/2: a prvalue of type `const T` for a class `T`
    out = R{v, to, false, prvalueConst(types, tyc, to), false};
    return true;
  }
  // NotConstant.message in Elab.lean (lang.h since S58, shared with the machine's termination pass).
  static const char* notConstMessage(NotConst r) { return lang::notConstMessage(r); }
  // NotConstant.stops in Elab.lean: whether a verdict leaves the constant evaluation not in the reference yet rather
  // than the program ill-formed.
  // NotConstant.machine in Elab.lean: a verdict the machine's constant mode decides at the point (constCall): the
  // invocation of a defined constexpr function (S52), a temporary holding a pointer into another (S53).
  static bool machineCase(NotConst r) { return r == NotConst::ConstexprCall || r == NotConst::TempPtr; }
  static bool stops(NotConst r) { return lang::notConstStops(r); }
  // NotConstant.message in Elab.lean for an outcome of the machine's constant mode, with its message (S52).
  char cmBuf[1000];
  const char* resultMessage(const ConstResult& r) {
    switch (r.why) {
      case NotConst::Limit: snprintf(cmBuf, sizeof cmBuf, "it would exceed an implementation-defined limit, %s ([expr.const.core]/2, [implimits])", r.msg); return cmBuf;
      case NotConst::Operation: snprintf(cmBuf, sizeof cmBuf, "an operation it evaluates would have undefined or erroneous behavior ([expr.const.core]/2): %s", r.msg); return cmBuf;
      case NotConst::NotYet: snprintf(cmBuf, sizeof cmBuf, "its constant evaluation reaches %s, which is not in the reference yet", r.msg); return cmBuf;
      default: return notConstMessage(r.why);
    }
  }
  // A constant value as it crosses the boundary of the machine's constant mode (ConstScalar in lang.h, S53), and back.
  static ConstScalar toScalar(const CVal& c) {
    ConstScalar r;
    if (c.k == CK::Int) {
      r.k = ConstScalar::K::Int;
      r.v = c.v;
    } else if (c.k == CK::MemPtr) {
      r.k = ConstScalar::K::MemPtr;
      r.mpNull = c.mpNull;
      r.mpCls = c.mp.cls;
      r.upN = c.mp.upN;
      r.downN = c.mp.downN;
      r.memberN = c.mp.memberN;
      for (u32 i = 0; i < c.mp.n() && i < kMaxPath; i++) r.mpSteps[i] = c.mp.steps[i];
    } else {
      r.k = ConstScalar::K::Ptr;
      r.null = c.p.null;
      r.fn = c.p.fn;
      r.root = c.p.arr.root.k == RootK::Str ? ConstScalar::Root::Str
               : c.p.arr.root.k == RootK::TypeInfo ? ConstScalar::Root::TypeInfo : ConstScalar::Root::Obj;
      r.obj = c.p.arr.root.obj;
      r.isStatic = c.p.arr.root.isStatic;
      r.strE = c.p.arr.root.e;
      r.strEv = c.p.arr.root.ev;
      r.ti = c.p.arr.root.ti;
      r.pathN = c.p.arr.path.n;
      for (u32 i = 0; i < c.p.arr.path.n; i++) r.path[i] = c.p.arr.path.p[i];
      r.idx = c.p.idx;
      r.bound = c.p.bound;
      r.single = c.p.single;
    }
    return r;
  }
  static CVal ofScalar(const ConstScalar& c) {
    CVal r;
    if (c.k == ConstScalar::K::Int) {
      r.k = CK::Int;
      r.v = c.v;
    } else if (c.k == ConstScalar::K::MemPtr) {
      r.k = CK::MemPtr;
      r.mpNull = c.mpNull;
      r.mp.cls = c.mpCls;
      r.mp.upN = c.upN;
      r.mp.downN = c.downN;
      r.mp.memberN = c.memberN;
      for (u32 i = 0; i < r.mp.n() && i < kMaxPath; i++) r.mp.steps[i] = c.mpSteps[i];
    } else {
      r.k = CK::Ptr;
      r.p.null = c.null;
      r.p.fn = c.fn;
      r.p.arr.root.k = c.root == ConstScalar::Root::Str ? RootK::Str : c.root == ConstScalar::Root::TypeInfo ? RootK::TypeInfo : RootK::Obj;
      r.p.arr.root.obj = c.obj;
      r.p.arr.root.isStatic = c.isStatic;
      r.p.arr.root.e = c.strE;
      r.p.arr.root.ev = c.strEv;
      r.p.arr.root.ti = c.ti;
      r.p.arr.path = Path().then(c.path, c.pathN);
      r.p.idx = c.idx;
      r.p.bound = c.bound;
      r.p.single = c.single;
    }
    return r;
  }
  // ConstQuery in Elab.lean (S52, DESIGN.md component 7): what the machine's constant mode reads of analysis at the point
  // (Env.constCall): Env.callWhy, the definitions that have ended (Env.bodies, Env.methods: those in prog.funs),
  // Env.notUsable, and what Env.consts knows of an object whose lifetime did not begin within the evaluation.
  struct Query : ConstQuery {
    const Sema& s;
    explicit Query(const Sema& x) : s(x) {
      depth = x.policy.constexprDepth;
      steps = x.policy.constexprSteps;
    }
    NotConst callWhy(lookup::FunId f) const override { return s.implFun(f) ? NotConst::NotYet : s.callWhy(f, false); }
    const TFun* def(lookup::FunId f) const override {
      for (u32 i = s.prog.funs.n; i > 0; i--)
        if (s.prog.funs[i - 1].fn == f) return &s.prog.funs[i - 1];
      return nullptr;
    }
    bool notUsable(lookup::VarId v) const override { return s.notUsable(v); }
    lookup::FunId typeInfoEq() const override { return s.typeInfoEq; }
    bool typeInfoClass(lookup::ClassId& out) const override {
      if (s.typeInfoCls.v == NONE) return false;
      out = s.typeInfoCls;
      return true;
    }
    bool badCastDefined() const override { return s.badCastDefined; }
    bool badArrayNewLengthDefined() const override { return s.badArrayNewLengthDefined; }
    // outsideVar in Machine.lean: the type (Consts.vals', else Consts.types'), usability (a variable by Env.notUsable, a
    // temporary if Consts.vals has it and Consts.unusable does not), and the integer values, oldest write first
    bool outside(const Obj& o, TypeId& ty, bool& usable, Vec<Scalar>& vals, Vec<u32>& paths, bool& ok,
                 const char*& why) const override {
      const Const* k = s.constOfObj(o);
      if (k) ty = k->ty;
      else {
        bool found = false;
        for (u32 i = s.objTypes.n; i > 0 && !found; i--)
          if (sameObj(s.objTypes[i - 1].obj, o)) {
            ty = s.objTypes[i - 1].ty;
            found = true;
          }
        if (!found) return false;
      }
      if (o.var.v != NONE) usable = !s.notUsable(o.var);
      else {
        usable = k != nullptr;
        for (u32 i = 0; i < s.unusableTemps.n && usable; i++)
          if (s.unusableTemps[i].v == o.temp.v) usable = false;
      }
      if (!usable) return true;
      if (!k) {
        ok = false;
        why = "the value of a variable usable in constant expressions that the subset's constant evaluation does not represent";
        return true;
      }
      // S53: values of every kind, pointers and pointers to members included (before, those stopped, slice 2)
      auto val = [&](u64 v, u32 cv) {
        if (cv != NONE) return toScalar(s.cvals[cv]);
        ConstScalar c;
        c.v = v;
        return c;
      };
      if (k->scalar) {
        vals.push(Scalar{0, 0, val(k->v, k->val)});
        return true;
      }
      for (u32 i = k->cellsN; i > 0; i--) {
        const ConstCell& c = s.constCells[k->cellsFrom + i - 1];
        vals.push(Scalar{paths.n, c.pathN, val(c.v, c.val)});
        for (u32 j = 0; j < c.pathN; j++) paths.push(s.constPaths[c.pathFrom + j]);
      }
      return true;
    }
    bool paramAtEnd(TypeId ty) const override { return s.paramAtEnd(ty); }
  };
  // Env.termTables in Elab.lean (S58, MODEL.md 9.2's S58 [D]): the machine's constant mode's inputs at the end of
  // translation, written into the program for [basic.start.term]/3's evaluation at termination (ProgQuery in machine.cpp),
  // as the query of the end (Query) answers them: callWhy for each function, notUsable for each variable, outside for each
  // object constant evaluation knows (those of `consts` and `objTypes`, each once), the type_info and bad_cast facts and
  // the policy's limits.
  void termTables() {
    Query q(*this);
    for (u32 i = 0; i < prog.functions.size(); i++) prog.endCallWhy.push(q.callWhy(lookup::FunId{i}));
    for (u32 i = 0; i < prog.vars.size(); i++) prog.endNotUsable.push(q.notUsable(lookup::VarId{i}) ? 1 : 0);
    auto add = [&](const Obj& o) {
      for (u32 i = 0; i < prog.endObjs.n; i++)
        if (sameObj(prog.endObjs[i].obj, o)) return;
      TypeId ty = 0;
      bool usable = false, ok = true;
      const char* why = nullptr;
      Vec<ConstQuery::Scalar> vals;
      Vec<u32> paths;
      if (q.outside(o, ty, usable, vals, paths, ok, why)) {
        Program::EndObj e{o, ty, usable, ok, why, prog.endScalars.n, vals.n};
        for (u32 i = 0; i < vals.n; i++) {
          prog.endScalars.push(Program::EndScalar{prog.endPaths.n, vals[i].pathN, vals[i].c});
          for (u32 j = 0; j < vals[i].pathN; j++) prog.endPaths.push(paths[vals[i].pathFrom + j]);
        }
        prog.endObjs.push(e);
      }
      free(vals.p);
      free(paths.p);
    };
    for (u32 i = 0; i < consts.n; i++) add(consts[i].obj());
    for (u32 i = 0; i < objTypes.n; i++) add(objTypes[i].obj);
    prog.endTypeInfoEq = typeInfoEq;
    prog.endTypeInfoCls = typeInfoCls;
    prog.endBadCast = badCastDefined;
    prog.endBadArrayNewLength = badArrayNewLengthDefined;
    for (u32 i = 0; i < userDtors.n; i++) prog.endUserDtors.push(userDtors[i]);
    prog.constexprDepth = policy.constexprDepth;
    prog.constexprSteps = policy.constexprSteps;
  }
  // Env.foldValue in Elab.lean (S52's foldStep): the expression `e` of the initialization of an object of type `ty` at
  // path `p`, replaced by the literal of the value the machine's constant mode gives where its constant evaluation
  // invokes a defined constexpr function; false with the first rule an evaluation meets.
  bool foldValue(TypeId ty, const Path& p, u32 e, u32& out, ConstResult& r, const Obj* obj = nullptr, bool isStatic = false) {
    out = e;
    if (isConstAny(e) || !machineCase(whyNot(e, 1000))) return true;
    // S55: a subobject of class type by the values of its scalars the constant mode gives (constObjCall), folded by
    // foldObject (Env.foldValue)
    TypeId st = prog.layouts.typeAt(types, ty, p.p, p.n);
    if (!p.overflow && types[st].kind == TyKind::Class) {
      Vec<ConstObjVal> vals;
      Vec<u32> paths;
      Vec<PadRange> pads;
      bool padsKnown = false;
      constObjCall(obj, isStatic, ty, p, e, r, vals, paths, padsKnown, pads);
      bool good = r.ok && foldObject(st, vals, paths, out, r, padsKnown ? &pads : nullptr);
      free(vals.p);
      free(paths.p);
      free(pads.p);
      return good;
    }
    constCall(e, r);
    if (!r.ok) return false;
    TypeId ct;
    u32 lit;
    CVal cv = ofScalar(r.c);
    if (p.overflow || !cellTy(ty, p, ct) || !litOfVal(ct, cv, lit)) {
      r.ok = false;
      r.why = NotConst::NotYet;
      snprintf(r.msg, sizeof r.msg, "a value that is not a scalar of the object it initializes");
      return false;
    }
    out = lit;
    return true;
  }
  // unionFold in Elab.lean (S57): the step of a folded initialization of an object of type `ty` that gives the union at
  // `q` the active member its record `v` names: the member zero-initialized, or none (EndActive); false for a record
  // naming no member.
  bool unionFold(TypeId ty, const Path& q, u64 v, Vec<TInit>& out) {
    u32 k = unionMember(v);
    if (k == NONE) {
      out.push(at(q, mk(TK::EndActive)));
      return true;
    }
    TypeId at0 = prog.layouts.typeAt(types, ty, q.p, q.n);
    if (types[at0].kind != TyKind::Class) return false;
    const ClassLayout* c = prog.layouts.cls(types[at0].cls);
    if (!c || k >= c->membersN) return false;
    Path m = q.with(k);
    if (m.overflow) return false;
    u32 z = mk(TK::Zero);
    prog.exprs[z].value = prog.layouts.member(*c, k);
    out.push(at(m, z));
    return true;
  }
  // Env.foldObject in Elab.lean (S55): the folded form of the initialization of an object of class type `ty` whose
  // constituent values are `vals`: a Build of the literals of its scalars, which zero-initializes it and writes them;
  // (S57) each union's record of its active member by unionFold's step; S85: the padding states the initialization gave
  // (`pads`, constEvalObj's foldedPads) as its last step (TK::Padding, `op` 1), or where the constant mode does not give them
  // (null) S83's first step (TK::Padding unset, `op` 0).
  bool foldObject(TypeId ty, const Vec<ConstObjVal>& vals, const Vec<u32>& paths, u32& out, ConstResult& r,
                  const Vec<PadRange>* pads = nullptr) {
    Vec<TInit> lits;
    if (!pads) lits.push(TInit{prog.paths.n, 0, mk(TK::Padding)});
    for (u32 i = 0; i < vals.n; i++) {
      Path q = Path().then(paths.p + vals[i].pathFrom, vals[i].pathN);
      if (!q.overflow && unionAtPath(ty, q.p, q.n)) {
        if (!unionFold(ty, q, vals[i].c.v, lits)) {
          free(lits.p);
          r.ok = false;
          r.why = NotConst::NotYet;
          snprintf(r.msg, sizeof r.msg, "a record of a union's active member that names no member");
          return false;
        }
        continue;
      }
      TypeId ct;
      u32 lit;
      if (q.overflow || !cellTy(ty, q, ct) || !litOfVal(ct, ofScalar(vals[i].c), lit)) {
        free(lits.p);
        r.ok = false;
        r.why = NotConst::NotYet;
        snprintf(r.msg, sizeof r.msg, "a value of a scalar of an object of class type that the folded initialization does not write");
        return false;
      }
      TInit in{prog.paths.n, q.n, lit};
      for (u32 j = 0; j < q.n; j++) prog.paths.push(q.p[j]);
      lits.push(in);
    }
    // Env.foldRecords (S56): the steps that record the dynamic type of each most derived object of a dynamic class within
    // it, constructed, at each of its subobjects with a record of its own; S60: within a union, those of its active member
    // only, by the union records of `vals` (unionActive in Elab.lean)
    {
      Vec<u32> dpaths;
      Vec<ClassId> dcls;
      u32 pre[kMaxPath];
      struct ActCtx {
        const Vec<ConstObjVal>& vals;
        const Vec<u32>& paths;
      } actCtx{vals, paths};
      auto act = [](void* ctx, const u32* q, u32 qn) -> u32 {
        const ActCtx& a = *static_cast<const ActCtx*>(ctx);
        for (u32 i = 0; i < a.vals.n; i++) {
          const ConstObjVal& v = a.vals[i];
          if (v.pathN < qn) continue;
          bool prefix = true;
          for (u32 j = 0; j < qn && prefix; j++) prefix = a.paths[v.pathFrom + j] == q[j];
          if (!prefix) continue;
          if (v.pathN == qn) return unionMember(v.c.v);
          return a.paths[v.pathFrom + qn];
        }
        return 0;
      };
      prog.layouts.dynObjs(types, ty, false, pre, 0, dpaths, dcls, act, &actCtx);
      for (u32 i = 0, at = 0; i < dcls.n; i++) {
        u32 n = dpaths[at++];
        Vec<u32> owners;
        u32 q[kMaxPath];
        prog.layouts.ownersOf(types, dcls[i], q, 0, true, owners);
        u32 sd = mk(TK::SetDynamic);
        prog.exprs[sd].cls = dcls[i];
        prog.exprs[sd].op = static_cast<u8>(DynPhase::Constructed);
        prog.exprs[sd].argsFrom = prog.args.n;
        for (u32 j = 0; j < owners.n; j++) prog.args.push(owners[j]);
        prog.exprs[sd].argsN = owners.n;
        free(owners.p);
        TInit in{prog.paths.n, n, sd};
        for (u32 j = 0; j < n; j++) prog.paths.push(dpaths[at++]);
        lits.push(in);
      }
      free(dpaths.p);
      free(dcls.p);
    }
    // S85 (MODEL.md 9.1's S85 [D]): last, so that they supersede the padding of the form's own steps (Machine's Build)
    if (pads) {
      u32 m = mk(TK::Padding);
      prog.exprs[m].op = 1;
      prog.exprs[m].argsFrom = prog.padRanges.n;
      for (u32 i = 0; i < pads->n; i++) prog.padRanges.push((*pads)[i]);
      prog.exprs[m].argsN = pads->n;
      lits.push(TInit{prog.paths.n, 0, m});
    }
    out = build(ty, lits.p, lits.n);
    free(lits.p);
    return true;
  }
  // Env.constObjCall in Elab.lean (S55): the machine's constant mode on the initialization by the class prvalue `e` of the
  // subobject at `p` of an object of type `ty`, the object `obj` if given.
  void constObjCall(const Obj* obj, bool isStatic, TypeId ty, const Path& p, u32 e, ConstResult& r, Vec<ConstObjVal>& vals,
                    Vec<u32>& paths, bool& padsKnown, Vec<PadRange>& pads) {
    Query q(*this);
    constEvalObj(t, prog, types, q, obj, isStatic, ty, p.p, p.n, e, r, vals, paths, padsKnown, pads);
  }
  // Env.constDestroy in Elab.lean (S55): [expr.const.defns]/3's hypothetical expression destroying `o` of type `ty`.
  void constDestroy(const Obj& o, bool isStatic, TypeId ty, ConstResult& r) {
    Query q(*this);
    constEvalDestroy(t, prog, types, q, o, isStatic, ty, r);
  }
  // Env.foldExtends in Elab.lean (S54): `e` with the initializer of each temporary a reference extends that its constant
  // evaluation reaches (reachedExtends' choices) folded by foldValue, a scalar's whole, an aggregate's (Build) one scalar
  // at a time; the Extend keeps its temporary, storage duration and type. Changed nodes are copies.
  bool foldExtends(u32 e, u32& out, ConstResult& r, u32 fuel) {
    out = e;
    if (fuel == 0 || e == NONE) return true;
    const TExpr x = prog.exprs[e];
    // a copy of `x` with its operand `a` (or `b`, `c`) replaced
    auto with = [&](u32 field, u32 v) {
      if (v == (field == 0 ? x.a : field == 1 ? x.b : x.c)) return e;
      u32 n = mk(x.kind);
      prog.exprs[n] = x;
      if (field == 0) prog.exprs[n].a = v; else if (field == 1) prog.exprs[n].b = v; else prog.exprs[n].c = v;
      return n;
    };
    // a copy of the Build node `b` with its initializations folded (`value`: by foldValue for an object of type `ty`)
    auto build = [&](u32 b, bool value, TypeId ty, u32& res, const Obj* obj, bool isStatic) {
      const TExpr bx = prog.exprs[b];
      Vec<TInit> ins;
      bool changed = false;
      for (u32 k = 0; k < bx.argsN; k++) {
        TInit in = prog.inits[bx.argsFrom + k];
        u32 v;
        if (!foldExtends(in.e, v, r, fuel - 1)) { free(ins.p); return false; }
        if (value) {
          Path pth = Path().then(prog.paths.p + in.pathFrom, in.pathN);
          if (!foldValue(ty, pth, v, v, r, obj, isStatic)) { free(ins.p); return false; }
        }
        changed = changed || v != in.e;
        in.e = v;
        ins.push(in);
      }
      res = b;
      if (changed) {
        res = mk(TK::Build);
        prog.exprs[res] = bx;
        prog.exprs[res].argsFrom = prog.inits.n;
        for (u32 k = 0; k < ins.n; k++) prog.inits.push(ins[k]);
      }
      free(ins.p);
      return true;
    };
    u32 v;
    switch (x.kind) {
      case TK::Extend: {
        TypeId ty = static_cast<TypeId>(x.value);
        if (x.a != NONE && prog.exprs[x.a].kind == TK::Build) {
          if (!build(x.a, true, ty, v, &x.obj, x.flag)) return false;
        } else {
          if (!foldExtends(x.a, v, r, fuel - 1) || !foldValue(ty, Path(), v, v, r, &x.obj, x.flag)) return false;
        }
        out = with(0, v);
        return true;
      }
      case TK::Build:
        return build(e, false, 0, out, nullptr, false);
      case TK::ConstObj: case TK::Addr: case TK::Member: case TK::Base: case TK::MemAccess:
        if (!foldExtends(x.a, v, r, fuel - 1)) return false;
        out = with(0, v);
        return true;
      case TK::Comma:
        if (!foldExtends(x.b, v, r, fuel - 1)) return false;
        out = with(1, v);
        return true;
      case TK::Deref: case TK::RefGlv: {
        // a subscript of an array operand, and the casts to reference types: their operands' glvalues
        const TExpr ix = prog.exprs[x.a];
        bool index = x.kind == TK::Deref && ix.kind == TK::Index && prog.exprs[ix.a].kind == TK::Decay;
        bool cast = x.kind == TK::RefGlv && (ix.kind == TK::DynCastRef || ix.kind == TK::DowncastRef || ix.kind == TK::DynCheck) &&
                    prog.exprs[ix.a].kind == TK::Addr;
        if (!index && !cast) return true;
        const TExpr mid = prog.exprs[ix.a];   // the Decay or the Addr
        if (!foldExtends(mid.a, v, r, fuel - 1)) return false;
        if (v == mid.a) return true;
        u32 m = mk(mid.kind); prog.exprs[m] = mid; prog.exprs[m].a = v;
        u32 i2 = mk(ix.kind); prog.exprs[i2] = ix; prog.exprs[i2].a = m;
        out = with(0, i2);
        return true;
      }
      case TK::Cond: {
        u64 c;
        if (!x.flag || !constEval(x.a, c)) return true;
        if (!foldExtends(c != 0 ? x.b : x.c, v, r, fuel - 1)) return false;
        out = with(c != 0 ? 1 : 2, v);
        return true;
      }
      default: return true;
    }
  }
  // Env.foldCalls and Env.foldStep in Elab.lean (S52): the expressions of the initialization `out` of an object of type
  // `ty` whose constant evaluation invokes a defined constexpr function, each replaced by the literal of the value the
  // machine's constant mode gives at the point (foldValue), so the variable's constant initialization, its values in
  // Env.consts and the machine's constant phase never invoke the function; false with the first rule an evaluation
  // meets otherwise (`out` then partly folded: the caller keeps a copy). S54: the initializers of the temporaries a
  // reference extends that the evaluation reaches first (foldExtends), and the expression judged again.
  bool foldCalls(TypeId ty, Vec<TInit>& out, ConstResult& r, const Obj* obj = nullptr, bool isStatic = false) {
    for (u32 i = 0; i < out.n; i++) {
      u32 e = out[i].e;
      // the address of a temporary a reference extends is constant whatever its initializer (constPath of Extend)
      u32 f;
      if (!foldExtends(e, f, r, 1000)) return false;
      out[i].e = e = f;
      if (isConstAny(e) || !machineCase(whyNot(e, 1000))) continue;
      Path p = Path().then(prog.paths.p + out[i].pathFrom, out[i].pathN);
      if (!foldValue(ty, p, e, out[i].e, r, obj, isStatic)) return false;
    }
    return true;
  }
  // Env.constCall in Elab.lean (S52, DESIGN.md component 7): the machine's constant mode on `e` at the point, the
  // evaluation of a core constant expression that invokes a defined constexpr function ([dcl.constexpr]/4).
  void constCall(u32 e, ConstResult& r) const {
    Query q(*this);
    constEvalCall(t, prog, types, q, e, r);
  }
  // Env.constInt in Elab.lean (S52): the integer (or floating-point encoding) value of `e` at the point, constEval's
  // where it gives one, otherwise the constant mode's where whyNot finds a call of a defined constexpr function.
  bool constInt(u32 e, u64& v) const {
    if (constEval(e, v)) return true;
    if (isConstAny(e) || !machineCase(whyNot(e, 1000))) return false;
    ConstResult r;
    constCall(e, r);
    if (!r.ok) return false;
    v = r.v;
    return true;
  }
  // constVals in Elab.lean: the values a constant initialization writes to the scalars of an object, by their
  // paths, in the order of the writes, appended to `out` (paths in `paths`); false if one is not a value constant
  // evaluation represents.
  // S57: `root` is the type of the object the paths are in, for the records of its unions' active members (unionMarks
  // from the step `prefix.n` on, zeroMark, EndActive).
  bool constVals(const TInit* inits, u32 n, const Path& prefix, TypeId root, Vec<CellVal>& out, u32 fuel) const {
    if (fuel == 0) return false;
    for (u32 i = 0; i < n; i++) {
      Path p = prefix.then(prog.paths.p + inits[i].pathFrom, inits[i].pathN);
      if (p.overflow) return false;
      const TExpr& x = prog.exprs[inits[i].e];
      switch (x.kind) {
        case TK::SetState: case TK::Done: case TK::FullStart: case TK::FullEnd: break;
        case TK::InThis: {
          TInit one{inits[i].pathFrom, inits[i].pathN, x.a};
          if (!constVals(&one, 1, prefix, root, out, fuel - 1)) return false;
          break;
        }
        case TK::SetDynamic: unionMarks(root, p, prefix.n, out); break;
        case TK::Zero:
          unionMarks(root, p, prefix.n, out);
          zeroMark(root, p, out);
          break;
        case TK::EndActive:
          unionMarks(root, p, prefix.n, out);
          out.push(CellVal{p, unionRec(~0ull)});
          break;
        case TK::Uninit: case TK::Padding: break;
        case TK::Build:
          unionMarks(root, p, prefix.n, out);
          if (buildZeroes(x)) zeroMark(root, p, out);
          if (!constVals(prog.inits.p + x.argsFrom, x.argsN, p, root, out, fuel - 1)) return false;
          break;
        default: {
          unionMarks(root, p, prefix.n, out);
          // a copy of a constant object's subobject, or of a temporary's created within the evaluation (S48)
          if (x.kind == TK::Load && isClass(static_cast<TypeId>(x.value))) {
            CLoc l;
            if (!constPath(x.a, l) || !copyOf(l, p, out)) return false;
            break;
          }
          // a class prvalue conditional or comma that initializes the subobject itself ([dcl.init.general]/15.6.1,
          // [expr.cond]/7, [expr.comma]/1): the values tempVals gives (S49)
          if (x.kind == TK::Cond || x.kind == TK::Comma) {
            Vec<CellVal> tv;
            bool ok = tempVals(inits[i].e, tv);
            for (u32 j = 0; ok && j < tv.n; j++) {
              Path q = p.then(tv[j].path.p, tv[j].path.n);
              if (q.overflow) ok = false;
              else out.push(CellVal{q, tv[j].v});
            }
            free(tv.p);
            if (ok) break;
          }
          CVal c;
          bool null;
          if (constEval(inits[i].e, c.v)) {
            c.k = CK::Int;
          } else if (constPtr(inits[i].e, c.p)) {
            c.k = CK::Ptr;
          } else if (constMemPtr(inits[i].e, null, c.mp)) {
            c.k = CK::MemPtr;
            c.mpNull = null;
          } else {
            return false;
          }
          out.push(CellVal{p, c});
        }
      }
    }
    return true;
  }
  // Env.literal in Elab.lean ([dcl.constexpr]/6, [basic.types.general]/9).
  bool literal(TypeId ty, u32 fuel) const {
    if (fuel == 0) return false;
    if (types[ty].kind == TyKind::Array) return literal(types[ty].inner, fuel - 1);
    if (types[ty].kind != TyKind::Class) return true;
    const ClassInfo* ci = classById(types[ty].cls);
    if (!ci) return false;
    // a user-provided one when declared `constexpr` (S51)
    // [basic.types.general]/9: not a copy or move constructor (S91: the move)
    auto constexprCtor = [&](const CtorInfo& c) {
      if (c.deleted || c.copy || c.move) return false;
      if (!c.inh) return !c.user || c.isConstexpr;
      const ClassInfo* b = classById(c.origin);
      if (!b) return false;
      for (u32 i = 0; i < b->cN; i++) {
        const CtorInfo& k = ctorInfos[b->cFrom + i];
        if (k.fn == c.fn && (!k.user || k.isConstexpr) && !k.inh) return true;
      }
      return false;
    };
    auto unionOk = [&](const ClassInfo& u) {
      if (u.n == 0) return true;
      for (u32 i = 0; i < u.n; i++)
        if (literal(memberInfos[u.from + i].ty, fuel - 1)) return true;
      return false;
    };
    bool anyCtor = false;
    for (u32 i = 0; i < ci->cN; i++) anyCtor = anyCtor || constexprCtor(ctorInfos[ci->cFrom + i]);
    if ((ci->userDtor && !ci->dtorConstexpr) || ci->dtorDeleted) return false;
    if (ci->isUnion) return (ci->aggregate && unionOk(*ci)) || anyCtor;
    for (u32 i = 0; i < ci->n; i++) {
      const MemberInfo& m = memberInfos[ci->from + i];
      if (m.anon) {
        const ClassInfo* u = isClass(m.ty) ? classById(types[m.ty].cls) : nullptr;
        if (!u || !unionOk(*u)) return false;
      } else if (!literal(m.ty, fuel - 1)) {
        return false;
      }
    }
    return ci->aggregate || anyCtor;
  }
  // Env.constexprVar in Elab.lean ([dcl.constexpr]/6, [expr.const.init]): the constexpr variable `id` of type `ty`,
  // with static storage duration if `isStatic`, initialized by `inits`.
  bool constexprVar(lookup::VarId id, TypeId ty, bool isStatic, const TInit* inits, u32 n) {
    NotConst r = NotConst::Unknown;
    Vec<TInit> all;
    // the temporaries a constexpr reference is bound to are part of its constant initialization
    extendedInits(inits, n, all);
    for (u32 i = 0; i < n; i++) all.push(inits[i]);
    bool ok = constexprVerdict(isStatic, all.p, all.n, r);
    if (!ok) {
      for (u32 i = 0; i < all.n; i++)
        if (!constImpl(all[i].e)) {
          free(all.p);
          return false;
        }
      free(all.p);
      if (r == NotConst::Unknown) return err("the constant evaluation of the initializer of the constexpr variable is not in the reference yet");
      if (r == NotConst::TempResult || r == NotConst::TempPtr || r == NotConst::DynUnknownVia || r == NotConst::ConstexprCall) {
        char m[600];
        snprintf(m, sizeof m, "the constant evaluation of the initializer of the constexpr variable is not in the reference yet: %s", notConstMessage(r));
        return err(m);
      }
      char m[600];
      snprintf(m, sizeof m, "the constexpr variable is not constant-initializable: %s ([dcl.constexpr]/6)", notConstMessage(r));
      return err(m);
    }
    free(all.p);
    potential.push(Potential{id, true});
    cxVars.push(id);
    if (!constOf(id)) storeConst(id, ty, inits, n);
    // [dcl.constexpr]/6: constant destruction of the variable and of the temporaries a constexpr reference is bound to
    // ([expr.const.defns]/3), where the destruction invokes a user-provided constexpr destructor (Consts.cxDtors): the
    // hypothetical expression destroying it evaluated in the machine's constant mode (S55, constDestroy; S51 to S54
    // stopped here); such an object with static storage duration destroyed at termination after the others
    // ([basic.start.term]/3, Program.constDestruction)
    auto cxClass = [&](TypeId dt) {
      while (types[dt].kind == TyKind::Array) dt = types[dt].inner;
      return types[dt].kind == TyKind::Class && cxDtorOf(types[dt].cls) != nullptr;
    };
    Vec<Obj> objs;
    Vec<TypeId> tys;
    if (types[ty].kind != TyKind::Ref) { objs.push(Obj::ofVar(id)); tys.push(ty); }
    Vec<u32> ext;
    for (u32 i = 0; i < n; i++) reachedExtends(inits[i].e, ext, 1000);
    for (u32 j = 0; j < ext.n; j++) { objs.push(prog.exprs[ext[j]].obj); tys.push(static_cast<TypeId>(prog.exprs[ext[j]].value)); }
    free(ext.p);
    bool good = true;
    for (u32 i = 0; i < objs.n && good; i++) {
      if (!cxClass(tys[i])) continue;
      ConstResult r2;
      constDestroy(objs[i], isStatic, tys[i], r2);
      if (r2.ok) {
        if (isStatic) prog.constDestruction.push(objs[i]);
        continue;
      }
      char m[1300];
      if (stops(r2.why)) snprintf(m, sizeof m, "the constant destruction of the constexpr variable is not in the reference yet: %s", resultMessage(r2));
      else snprintf(m, sizeof m, "the constexpr variable does not have constant destruction: %s ([dcl.constexpr]/6, [expr.const.defns]/3)", resultMessage(r2));
      good = err(m);
    }
    free(objs.p);
    free(tys.p);
    return good;
  }
  // CVal.automatic in Elab.lean: a value pointing to or past an object with automatic storage duration, which
  // constant evaluation does not keep (MODEL.md 9.2 [I]).
  static bool automaticVal(const CVal& v) { return v.k == CK::Ptr && !v.p.null && !isFnC(v.p) && !v.p.arr.root.isStatic; }
  // The values of `vals` as the Const of `obj` (a variable, or the temporary `temp`), of type `ty`.
  void keepConst(lookup::VarId id, lookup::TempId temp, TypeId ty, const Vec<CellVal>& vals) {
    Const k{id, 0, false, ty, constCells.n, vals.n};
    k.temp = temp;
    auto valOf = [&](const CVal& c0, u64& v, u32& val) {
      // S54 (Env.identify): a pointer into a string literal object of an evaluation within the constant evaluation gets
      // its identity
      CVal c = c0;
      if (c.k == CK::Ptr && !c.p.null && c.p.arr.root.k == RootK::Str && c.p.arr.root.ev == NONE) c.p.arr.root.ev = nextStr++;
      v = c.v;
      val = NONE;
      if (c.k != CK::Int) {
        val = cvals.n;
        cvals.push(c);
      }
    };
    if (vals.n == 1 && vals[0].path.n == 0 && types[ty].kind != TyKind::Array && types[ty].kind != TyKind::Class) {
      k.scalar = true;
      valOf(vals[0].v, k.v, k.val);
      k.cellsN = 0;
    } else {
      // the last write first, which constCell reads
      for (u32 i = vals.n; i > 0; i--) {
        ConstCell cell{constPaths.n, vals[i - 1].path.n, 0};
        valOf(vals[i - 1].v, cell.v, cell.val);
        constCells.push(cell);
        for (u32 j = 0; j < vals[i - 1].path.n; j++) constPaths.push(vals[i - 1].path.p[j]);
      }
    }
    consts.push(k);
  }
  // reachedExtends in Elab.lean: the Extend nodes of the temporaries a reference extends that the constant glvalue
  // `e` designates or goes through, by constPath's choices (a glvalue conditional's operand its constant condition
  // selects, a comma's right operand), appended to `out`; in a value, those its reference members extend (S44).
  void reachedExtends(u32 e, Vec<u32>& out, u32 fuel) const {
    if (fuel == 0) return;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      // and those its value reaches: its reference members' (S44, [class.temporary]/6's second note)
      case TK::Extend: out.push(e); reachedExtends(x.a, out, fuel - 1); return;
      case TK::Build:
        for (u32 i = 0; i < x.argsN; i++) reachedExtends(prog.inits[x.argsFrom + i].e, out, fuel - 1);
        return;
      case TK::Addr: case TK::Member: case TK::Base: case TK::MemAccess: reachedExtends(x.a, out, fuel - 1); return;
      case TK::Comma: reachedExtends(x.b, out, fuel - 1); return;
      case TK::Deref: {
        const TExpr& ix = prog.exprs[x.a];
        if (ix.kind == TK::Index && prog.exprs[ix.a].kind == TK::Decay) reachedExtends(prog.exprs[ix.a].a, out, fuel - 1);
        return;
      }
      case TK::RefGlv: {
        const TExpr& ix = prog.exprs[x.a];
        if ((ix.kind == TK::DynCastRef || ix.kind == TK::DowncastRef || ix.kind == TK::DynCheck) && prog.exprs[ix.a].kind == TK::Addr)
          reachedExtends(prog.exprs[ix.a].a, out, fuel - 1);
        return;
      }
      case TK::Cond: {
        u64 v;
        if (x.flag && constEval(x.a, v)) reachedExtends(v != 0 ? x.b : x.c, out, fuel - 1);
        return;
      }
      default: return;
    }
  }
  // extendedInits in Elab.lean: the initializations of those temporaries, part of the reference's constant
  // initialization ([dcl.constexpr]/6, [expr.const.init]/4), appended to `out`.
  void extendedInits(const TInit* inits, u32 n, Vec<TInit>& out) {
    Vec<u32> ext;
    for (u32 i = 0; i < n; i++) reachedExtends(inits[i].e, ext, 1000);
    for (u32 j = 0; j < ext.n; j++) out.push(at(Path(), prog.exprs[ext[j]].a));
    free(ext.p);
  }
  // Env.storeConst in Elab.lean: the values of a constant-initialized variable usable in constant expressions, and
  // of the temporary `tmp` its reference binds to and extends, into consts; else (and for values pointing to an
  // object with automatic storage duration) the variable is unread.
  void storeConst(lookup::VarId id, TypeId ty, const TInit* inits, u32 n) {
    // the values of the temporaries the reference extends that its constant evaluation reaches, of a
    // const-qualified type ([expr.const.init]/8; S43, before also the others, a bug of S41)
    Vec<u32> ext;
    for (u32 i = 0; i < n; i++) reachedExtends(inits[i].e, ext, 1000);
    for (u32 j = 0; j < ext.n; j++) {
      const TExpr x = prog.exprs[ext[j]];
      bool isConst = false;
      for (u32 k = 0; k < prog.constObjs.n; k++) isConst |= sameObj(prog.constObjs[k], x.obj);
      if (!isConst) { unusableTemps.push(x.obj.temp); continue; }
      Vec<CellVal> tv;
      TInit ti = at(Path(), x.a);
      bool keep = constVals(&ti, 1, Path(), static_cast<TypeId>(x.value), tv, 1000);
      // its bit-fields hold their writes reduced (bitVals, S49)
      if (keep) bitVals(static_cast<TypeId>(x.value), tv);
      for (u32 i = 0; keep && i < tv.n; i++) keep = !automaticVal(tv[i].v);
      if (keep) keepConst(lookup::VarId{}, x.obj.temp, static_cast<TypeId>(x.value), tv);
      free(tv.p);
    }
    free(ext.p);
    Vec<CellVal> vals;
    bool keep = constVals(inits, n, Path(), ty, vals, 1000);
    if (keep) bitVals(ty, vals);
    for (u32 i = 0; keep && i < vals.n; i++) keep = !automaticVal(vals[i].v);
    if (keep) keepConst(id, lookup::TempId{}, ty, vals);
    else unread.push(id);
    free(vals.p);
  }
  // Env.potentialRef in Elab.lean ([expr.const.init]/6, /7): a reference declared with an initializer is usable in
  // constant expressions if it is constant-initialized.
  void potentialRef(lookup::VarId id, TypeId ty, bool isStatic, const TInit* inits, u32 n) {
    Vec<TInit> all;
    extendedInits(inits, n, all);
    for (u32 i = 0; i < n; i++) all.push(inits[i]);
    NotConst r = NotConst::Unknown;
    if (constexprVerdict(isStatic, all.p, all.n, r)) {
      potential.push(Potential{id, true});
      storeConst(id, ty, inits, n);
    } else if (r == NotConst::Unknown || r == NotConst::TempResult || r == NotConst::TempPtr || r == NotConst::DynUnknownVia ||
               r == NotConst::ConstexprCall) {
      potential.push(Potential{id, true});
      unread.push(id);
    } else {
      potential.push(Potential{id, false});
    }
    free(all.p);
  }
  // cellTy, Env.litOf and Env.foldInit in Elab.lean ([basic.start.static]/2): a constant initialization of a
  // variable with static storage duration that reads an object with automatic storage duration writes its values
  // as literals; false if constant evaluation does not represent them.
  bool cellTy(TypeId ty, const Path& p, TypeId& out) {
    for (u32 i = 0; i < p.n; i++) {
      if (types[ty].kind == TyKind::Array) {
        ty = types[ty].inner;
      } else if (types[ty].kind == TyKind::Class) {
        const ClassLayout* c = prog.layouts.cls(types[ty].cls);
        // (S56) after a class's members, a virtual base class subobject of a most derived object by its index
        if (!c || p.p[i] >= c->membersN + c->vbasesN) return false;
        ty = prog.layouts.typeAt(types, ty, &p.p[i], 1);
      } else {
        return false;
      }
    }
    out = ty;
    return true;
  }
  bool litOf(TypeId ty, u64 v, u32& out) {
    if (types[ty].kind == TyKind::Basic) {
      Basic b = types[ty].basic;
      if (isFloating(b)) {
        out = mk(TK::FloatLit);
        prog.exprs[out].basic = b;
        prog.exprs[out].value = v;
      } else {
        out = intLit(b, v);
      }
      return true;
    }
    if (types[ty].kind == TyKind::Enum) {
      const EnumInfo* i = enumOf(ty);
      out = intLit(i ? i->underlying : Basic::Int, v);
      return true;
    }
    return false;
  }
  // vbaseSteps in Elab.lean: the base-specifiers from an object of class `c` to its virtual base class subobject of class
  // `v`, the last through the place of `v` among a class's bases where it is a virtual base class.
  bool vbaseSteps(u32 fuel, lookup::ClassId c, lookup::ClassId v, u32* out, u32& n) {
    if (fuel == 0 || n >= kMaxPath) return false;
    const ClassLayout* cl = prog.layouts.cls(c);
    if (!cl) return false;
    for (u32 k = 0; k < cl->nbases; k++) {
      if (k >= cl->membersN) break;
      TypeId bt = prog.layouts.member(*cl, k);
      if (types[bt].kind != TyKind::Class) continue;
      lookup::ClassId b = types[bt].cls;
      if (cl->isVirtualSlot(k) && b == v) {
        out[n++] = k;
        return true;
      }
      const ClassLayout* bl = prog.layouts.cls(b);
      bool has = false;
      for (u32 j = 0; bl && j < bl->vbasesN; j++) has = has || prog.layouts.vbase(*bl, j) == v;
      if (!has) continue;
      u32 save = n;
      out[n++] = k;
      if (vbaseSteps(fuel - 1, b, v, out, n)) return true;
      n = save;
    }
    return false;
  }
  // glvAt and Env.litOfVal in Elab.lean: the glvalue of the subobject at `path` of the object of type `ty` that `x`
  // designates, and an expression whose value is the constant value `v` of a scalar of type `ty`; false for a pointer
  // into a string literal object, whose evaluation again could give another object ([lex.string]/9).
  bool glvAt(TypeId ty, const Path& path, u32 x, u32& out) {
    for (u32 i = 0; i < path.n; i++) {
      u32 k = path.p[i];
      if (types[ty].kind == TyKind::Array) {
        u32 ix = bin(TK::Index, typed(un(TK::Decay, x), ty), intLit(Basic::Long, k));
        prog.exprs[ix].basic2 = Basic::Long;
        x = un(TK::Deref, ix);
        ty = types[ty].inner;
      } else if (types[ty].kind == TyKind::Class) {
        const ClassLayout* c = prog.layouts.cls(types[ty].cls);
        if (!c) return false;
        if (k >= c->membersN) {
          // the virtual base class subobject of the most derived object at the index of its virtual base class after
          // its members (Layouts::canon): TK::Base along base-specifiers to it (vbaseSteps), as constPath (S46) and the
          // machine take them (S47; before, false)
          if (k - c->membersN >= c->vbasesN) return false;
          lookup::ClassId v = prog.layouts.vbase(*c, k - c->membersN);
          u32 steps[kMaxPath];
          u32 n = 0;
          if (!vbaseSteps(64, types[ty].cls, v, steps, n)) return false;
          lookup::ClassId cls = types[ty].cls;
          for (u32 j = 0; j < n; j++) {
            u32 b = un(TK::Base, x);
            prog.exprs[b].cls = cls;
            prog.exprs[b].value2 = steps[j];
            x = b;
            const ClassLayout* cl = prog.layouts.cls(cls);
            TypeId bt = cl && steps[j] < cl->membersN ? prog.layouts.member(*cl, steps[j]) : TypeId{};
            if (!cl || steps[j] >= cl->membersN || types[bt].kind != TyKind::Class) break;
            cls = types[bt].cls;
          }
          ty = types.classT(v);
          continue;
        }
        u32 m = un(TK::Member, x);
        prog.exprs[m].cls = types[ty].cls;
        prog.exprs[m].value2 = k;
        x = m;
        ty = prog.layouts.member(*c, k);
      } else {
        return false;
      }
    }
    out = x;
    return true;
  }
  bool litOfVal(TypeId ty, const CVal& v, u32& out) {
    if (v.k == CK::Int) return litOf(ty, v.v, out);
    if (v.k == CK::MemPtr) {
      if (v.mpNull) {
        out = memNull();
        return true;
      }
      if (v.mp.upN != 0 || v.mp.downN != 0) return false;
      out = memPtrTo(v.mp.cls, Path().then(v.mp.member(), v.mp.memberN));
      return true;
    }
    if (v.p.null) {
      out = mk(TK::NullPtr);
      return true;
    }
    // S92: a pointer to a function
    if (isFnC(v.p)) {
      out = mk(TK::FnAddr);
      prog.exprs[out].fn = v.p.fn;
      return true;
    }
    // the address of a type_info object, as a polymorphic typeid's constant evaluation gives it (S50)
    if (v.p.arr.root.k == RootK::TypeInfo && v.p.arr.path.n == 0 && v.p.single && v.p.idx == 0) {
      u32 ti = mk(TK::TypeInfo);
      prog.exprs[ti].value = v.p.arr.root.ti;
      out = un(TK::Addr, ti);
      return true;
    }
    // S53: a pointer into a string literal object, by an evaluation of a string-literal of its code units, which the
    // run-time policy makes the same object as every evaluation of such a string-literal ([lex.string]/9; MODEL.md 9.2 [I])
    if (v.p.arr.root.k == RootK::Str) {
      if (v.p.arr.path.n != 0 || v.p.single || v.p.bound != prog.exprs[v.p.arr.root.e].argsN) return false;
      TExpr sx = prog.exprs[v.p.arr.root.e];
      u32 str = mk(TK::StrLit);
      prog.exprs[str] = sx;
      // S54: the value's evaluation of the string-literal, kept (TK::StrLit's value, k + 1; 0 for none)
      prog.exprs[str].value = v.p.arr.root.ev == NONE ? 0 : u64(v.p.arr.root.ev) + 1;
      out = bin(TK::Index, typed(un(TK::Decay, str), types.array(true, types.basic(sx.basic), sx.argsN)), intLit(Basic::Long, v.p.idx));
      prog.exprs[out].basic2 = Basic::Long;
      return true;
    }
    TypeId rt;
    if (v.p.arr.root.k != RootK::Obj || !rootTy(v.p.arr.root, rt)) return false;
    u32 var = mk(TK::Var);
    prog.exprs[var].obj = v.p.arr.root.obj;
    prog.exprs[var].flag = v.p.arr.root.isStatic;
    u32 glv;
    if (!glvAt(rt, v.p.arr.path, var, glv)) return false;
    if (v.p.single && v.p.idx == 0) {
      out = un(TK::Addr, glv);
      return true;
    }
    // a subscript's pointer, sequenced as written ([expr.sub]/1), to the element or past the end
    out = bin(TK::Index, v.p.single ? un(TK::Addr, glv) : typed(un(TK::Decay, glv), prog.layouts.typeAt(types, rt, v.p.arr.path.p, v.p.arr.path.n)),
              intLit(Basic::Long, v.p.idx));
    prog.exprs[out].basic2 = Basic::Long;
    return true;
  }
  bool foldInit(TGlobal& g) {
    bool any = false;
    for (u32 k = 0; k < g.initN; k++) any = any || autoRead(prog.inits[g.initFrom + k].e);
    if (!any) return true;
    Vec<TInit> out;
    bool good = true;
    for (u32 k = 0; good && k < g.initN; k++) {
      TInit in = prog.inits[g.initFrom + k];
      if (!autoRead(in.e)) {
        out.push(in);
        continue;
      }
      Vec<CellVal> vals;
      good = constVals(&in, 1, Path(), g.ty, vals, 1000);
      // a bit-field's literal the value it holds (bitVals, S49)
      if (good) bitVals(g.ty, vals);
      for (u32 i = 0; good && i < vals.n; i++) {
        // S57: a union's record by the step that gives it its active member (unionFold)
        if (unionAtPath(g.ty, vals[i].path.p, vals[i].path.n)) {
          good = unionFold(g.ty, vals[i].path, vals[i].v.v, out);
          continue;
        }
        TypeId t;
        u32 lit;
        good = cellTy(g.ty, vals[i].path, t) && litOfVal(t, vals[i].v, lit);
        if (good) out.push(at(vals[i].path, lit));
      }
      free(vals.p);
    }
    if (good) {
      g.initFrom = prog.inits.n;
      g.initN = out.n;
      for (u32 i = 0; i < out.n; i++) prog.inits.push(out[i]);
    }
    free(out.p);
    return good || err("a constant initialization of a variable with static storage duration that reads an object with automatic storage duration whose value the subset's constant evaluation does not represent is not in the reference yet");
  }
  // Whether `e` calls a function of the implementation's library (implFun), which the draft makes
  // constexpr ([exception], [bad.cast], [bad.typeid]) and the subset does not (Env.callsImpl).
  bool callsImpl(u32 e, u32 fuel = 100000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    // type_info::operator==, whose constant evaluation is the reference's (typeInfoSame; S50)
    if ((x.kind == TK::Call || x.kind == TK::MCall || x.kind == TK::Ctor || x.kind == TK::Inherited || x.kind == TK::Inherit) &&
        implFun(x.fn) && !(typeInfoEq.v != NONE && x.fn == typeInfoEq))
      return true;
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++)
        if (callsImpl(prog.args[x.argsFrom + i], fuel - 1)) return true;
    if (x.kind == TK::Build || x.kind == TK::PlacementNew || x.kind == TK::NewObj || x.kind == TK::NewArray)
      for (u32 i = 0; i < x.argsN; i++)
        if (callsImpl(prog.inits[x.argsFrom + i].e, fuel - 1)) return true;
    if (x.kind == TK::Inherit || x.kind == TK::NewArray) {
      u64 lists[2] = {x.kind == TK::Inherit ? x.value : 0, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++)
          if (callsImpl(prog.inits[u32(list >> 32) + i].e, fuel - 1)) return true;
    }
    return callsImpl(placeOf(x), fuel - 1) || callsImpl(x.a, fuel - 1) || callsImpl(x.b, fuel - 1) || callsImpl(x.c, fuel - 1);
  }
  // Whether an expression has a dynamic_cast to a reference type that is a run-time check
  // (TK::DynCastRef), which may throw ([expr.dynamic.cast]/10; TExpr.refCasts).
  bool refCasts(u32 e, u32 fuel = 1000000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::DynCastRef) return true;
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++)
        if (refCasts(prog.args[x.argsFrom + i], fuel - 1)) return true;
    if (x.kind == TK::Build || x.kind == TK::PlacementNew || x.kind == TK::NewObj || x.kind == TK::NewArray)
      for (u32 i = 0; i < x.argsN; i++)
        if (refCasts(prog.inits[x.argsFrom + i].e, fuel - 1)) return true;
    if (x.kind == TK::Inherit || x.kind == TK::NewArray) {
      u64 lists[2] = {x.kind == TK::Inherit ? x.value : 0, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++)
          if (refCasts(prog.inits[u32(list >> 32) + i].e, fuel - 1)) return true;
    }
    return refCasts(placeOf(x), fuel - 1) || refCasts(x.a, fuel - 1) || refCasts(x.b, fuel - 1) || refCasts(x.c, fuel - 1);
  }
  bool stmtRefCasts(u32 id) const {
    if (id == NONE) return false;
    const TStmt& x = prog.stmts[id];
    if (x.kind == TS::Block || x.kind == TS::Group || x.kind == TS::Try)
      for (u32 i = 0; i < x.listN; i++)
        if (stmtRefCasts(prog.lists[x.listFrom + i])) return true;
    // S79: a loop's condition-declaration
    for (u32 i = 0; i < x.dN; i++)
      if (stmtRefCasts(prog.lists[x.dFrom + i])) return true;
    if (x.kind == TS::Try)
      for (u32 i = 0; i < x.hN; i++) {
        const THandler& h = prog.handlers[x.hFrom + i];
        for (u32 k = 0; k < h.initN; k++)
          if (refCasts(prog.inits[h.initFrom + k].e)) return true;
        for (u32 k = 0; k < h.bodyN; k++)
          if (stmtRefCasts(prog.lists[h.bodyFrom + k])) return true;
      }
    if (x.kind == TS::Decl)
      for (u32 i = 0; i < x.listN; i++)
        if (refCasts(prog.inits[x.listFrom + i].e)) return true;
    return refCasts(x.e) || refCasts(x.e2) || stmtRefCasts(x.s1) || stmtRefCasts(x.s2) || stmtRefCasts(x.s3);
  }
  // The types of the type_info objects an expression names statically, whether it has a typeid of a
  // polymorphic glvalue, and one whose operand is a possibly-parenthesized `*e` (TExpr.typeInfoTys,
  // TExpr.typeidDyns), over the same operands as refCasts.
  struct TypeidUses {
    Vec<TypeId> tys;
    bool dyn = false, star = false;
  };
  void typeidUses(u32 e, TypeidUses& u, u32 fuel = 1000000) const {
    if (e == NONE || fuel == 0) return;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::TypeInfo) {
      bool seen = false;
      for (u32 i = 0; i < u.tys.n; i++) seen |= u.tys[i] == static_cast<TypeId>(x.value);
      if (!seen) u.tys.push(static_cast<TypeId>(x.value));
    }
    if (x.kind == TK::TypeidDyn) {
      u.dyn = true;
      u.star |= x.flag;
    }
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++) typeidUses(prog.args[x.argsFrom + i], u, fuel - 1);
    if (x.kind == TK::Build || x.kind == TK::PlacementNew || x.kind == TK::NewObj || x.kind == TK::NewArray)
      for (u32 i = 0; i < x.argsN; i++) typeidUses(prog.inits[x.argsFrom + i].e, u, fuel - 1);
    if (x.kind == TK::Inherit || x.kind == TK::NewArray) {
      u64 lists[2] = {x.kind == TK::Inherit ? x.value : 0, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++) typeidUses(prog.inits[u32(list >> 32) + i].e, u, fuel - 1);
    }
    typeidUses(placeOf(x), u, fuel - 1);
    typeidUses(x.a, u, fuel - 1);
    typeidUses(x.b, u, fuel - 1);
    typeidUses(x.c, u, fuel - 1);
  }
  void stmtTypeidUses(u32 id, TypeidUses& u) const {
    if (id == NONE) return;
    const TStmt& x = prog.stmts[id];
    if (x.kind == TS::Block || x.kind == TS::Group || x.kind == TS::Try)
      for (u32 i = 0; i < x.listN; i++) stmtTypeidUses(prog.lists[x.listFrom + i], u);
    for (u32 i = 0; i < x.dN; i++) stmtTypeidUses(prog.lists[x.dFrom + i], u);   // S79
    if (x.kind == TS::Try)
      for (u32 i = 0; i < x.hN; i++) {
        const THandler& h = prog.handlers[x.hFrom + i];
        for (u32 k = 0; k < h.initN; k++) typeidUses(prog.inits[h.initFrom + k].e, u);
        for (u32 k = 0; k < h.bodyN; k++) stmtTypeidUses(prog.lists[h.bodyFrom + k], u);
      }
    if (x.kind == TS::Decl)
      for (u32 i = 0; i < x.listN; i++) typeidUses(prog.inits[x.listFrom + i].e, u);
    typeidUses(x.e, u);
    typeidUses(x.e2, u);
    stmtTypeidUses(x.s1, u);
    stmtTypeidUses(x.s2, u);
    stmtTypeidUses(x.s3, u);
  }
  // Those of the program analyzed so far (programExprs in Elab.lean).
  void programTypeidUses(TypeidUses& u) const {
    for (u32 i = 0; i < prog.funs.n; i++) {
      const TFun& f = prog.funs[i];
      for (u32 k = 0; k < f.bodyN; k++) stmtTypeidUses(prog.lists[f.bodyFrom + k], u);
      for (u32 k = 0; k < f.vbodyN; k++) stmtTypeidUses(prog.lists[f.vbodyFrom + k], u);
      for (u32 k = 0; k < f.initN; k++) typeidUses(prog.inits[f.initFrom + k].e, u);
      for (u32 k = 0; k < f.vinitN; k++) typeidUses(prog.inits[f.vinitFrom + k].e, u);
      for (u32 k = 0; k < f.finishN; k++) typeidUses(prog.inits[f.finishFrom + k].e, u);
    }
    for (u32 i = 0; i < prog.globals.n; i++)
      for (u32 k = 0; k < prog.globals[i].initN; k++) typeidUses(prog.inits[prog.globals[i].initFrom + k].e, u);
  }
  // The function whose body declares the local entity (k, id) (Env.localFnOf), or none.
  lookup::FunId localFnOf(LocalKind k, u32 id) const {
    for (u32 i = 0; i < locals.n; i++)
      if (locals[i].k == k && locals[i].id == id) return locals[i].fn;
    return lookup::FunId{};
  }
  // The number of distinct local entities of function `f` named `n` (Env.localsNamed).
  u32 localsNamed(lookup::FunId f, Str n) const {
    u32 c = 0;
    for (u32 i = 0; i < locals.n; i++) {
      if (locals[i].fn != f || !(locals[i].name == n)) continue;
      bool seen = false;
      for (u32 j = 0; j < i && !seen; j++)
        seen = locals[j].fn == f && locals[j].name == n && locals[j].k == locals[i].k && locals[j].id == locals[i].id;
      if (!seen) c++;
    }
    return c;
  }
  // The typedef name for linkage purposes of class `c` ([dcl.typedef]/4, Env.classLink), if it has one.
  const Str* classLink(ClassId c) const {
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == c) return classes[i].hasLink ? &classes[i].linkName : nullptr;
    return nullptr;
  }
  // The same for enumeration `e` (Env.enumLink).
  const Str* enumLink(EnumId e) const {
    for (u32 i = 0; i < enums.n; i++)
      if (enums[i].id == e) return enums[i].hasLink ? &enums[i].linkName : nullptr;
    return nullptr;
  }
  // Whether class `c` is local ([class.local]/1; Env.isLocalClass).
  bool isLocalClass(ClassId c, u32 fuel = 1000) const {
    if (fuel == 0 || c.v >= lk->classes.size()) return false;
    const lookup::ClassKey& k = lk->classes.v[c.v];
    if (k.tag == lookup::ClassKeyKind::Named) return k.scope.v != 0 && nsOfScope(k.scope).v == NONE;
    if (k.tag == lookup::ClassKeyKind::Member) return isLocalClass(k.cls, fuel - 1);
    if (k.first.v < lk->log.size() && lk->log.v[k.first.v].tag == lookup::EventKind::ClassDecl &&
        lk->log.v[k.first.v].outer.v != NONE)
      return isLocalClass(lk->log.v[k.first.v].outer, fuel - 1);
    return localFnOf(LocalKind::Cls, c.v).v != NONE;
  }
  // The number of the unnamed class or enumeration whose first declaration is the event `ev` among the
  // unnamed members of class `o` in lexical order (Env.unnamedOf, Env.unnamedIndex): how many of the
  // classDecl events of unnamed classes whose outer is `o` and first events of unnamed enumerations
  // analysis met as members of `o` precede it, each event once.
  u32 unnamedIndex(ClassId o, u32 ev) const {
    Vec<u32> evs;
    // without those that have a typedef name for linkage purposes ([dcl.typedef]/4), named by it
    for (u32 i = 0; i < lk->log.size(); i++) {
      const lookup::Event& e = lk->log.v[i];
      if (e.tag == lookup::EventKind::ClassDecl && e.name.n == 0 && e.outer == o && !classLink(e.cls)) evs.push(i);
    }
    for (u32 i = 0; i < enums.n; i++) {
      if (enums[i].outer != o || enums[i].hasLink || enums[i].id.v >= lk->enums.size()) continue;
      const lookup::EnumKey& k = lk->enums.v[enums[i].id.v];
      if (k.tag == lookup::EnumKeyKind::Unnamed) evs.push(k.first.v);
    }
    u32 c = 0;
    for (u32 i = 0; i < evs.n; i++) {
      bool seen = false;
      for (u32 j = 0; j < i && !seen; j++) seen = evs[j] == evs[i];
      if (!seen && evs[i] < ev) c++;
    }
    free(evs.p);
    return c;
  }
  // What the mangling of the names of the type_info objects knows of the program (Env.mangleCtx): each
  // class and enumeration by its key, each namespace by its key; a local class or enumeration by the
  // function whose body declares it (locals), its encoding from that function's key in the table of
  // functions, an unnamed member class or enumeration by its number in its class; the forms on which
  // Clang and GCC differ fail with the reason (MODEL.md 14).
  struct MangleCtx : mangle::Ctx {
    const Sema& s;
    explicit MangleCtx(const Sema& x) : s(x) {}
    bool parentOf(lookup::ScopeId sc, const char* internal, mangle::Parent& p, const char*& why) const {
      if (sc.v == 0) {
        p = mangle::Parent{mangle::PK::Global, NONE};
        return true;
      }
      lookup::NsId n = s.nsOfScope(sc);
      if (n.v != NONE) {
        p = mangle::Parent{mangle::PK::Ns, n.v};
        return true;
      }
      why = internal;
      return false;
    }
    // [class.local]/1: a class or an enumeration of a block scope is named relative to its function
    bool named(lookup::ScopeId sc, Str n, LocalKind k, u32 id, mangle::Parent& p, const char*& why) const {
      bool isCls = k == LocalKind::Cls;
      if (sc.v == 0 || s.nsOfScope(sc).v != NONE)
        return parentOf(sc, isCls ? "internal: a class of a block scope" : "internal: a enumeration of a block scope", p, why);
      lookup::FunId f = s.localFnOf(k, id);
      if (f.v == NONE) {
        why = isCls ? "internal: a local class without its function" : "internal: a local enumeration without its function";
        return false;
      }
      if (s.localsNamed(f, n) != 1) {
        why = isCls ? "a local class whose function declares another local entity of its name (the discriminator, which Clang and GCC number differently)"
                    : "a local enumeration whose function declares another local entity of its name (the discriminator, which Clang and GCC number differently)";
        return false;
      }
      p = mangle::Parent{mangle::PK::Fn, f.v};
      return true;
    }
    // [dcl.typedef]/4: an unnamed class or enumeration with a typedef name for linkage purposes is named by
    // it, at namespace scope by the scope of its innermost enclosing namespace; a local one relative to its
    // function, alone of the function's unnamed classes and enumerations with one (Clang numbers those
    // together, in the order it mangles them, GCC by name)
    bool linked(Str n, LocalKind k, u32 id, u32 sc, mangle::Ent& out, const char*& why) const {
      bool isCls = k == LocalKind::Cls;
      out.name = n;
      lookup::FunId f = s.localFnOf(k, id);
      if (f.v == NONE)
        return parentOf(lookup::ScopeId{sc}, isCls ? "internal: a class of a block scope" : "internal: a enumeration of a block scope", out.parent, why);
      u32 c = 0;
      for (u32 i = 0; i < s.locals.n; i++) {
        if (s.locals[i].fn != f || !s.locals[i].linked) continue;
        bool seen = false;
        for (u32 j = 0; j < i && !seen; j++)
          seen = s.locals[j].fn == f && s.locals[j].linked && s.locals[j].k == s.locals[i].k && s.locals[j].id == s.locals[i].id;
        if (!seen) c++;
      }
      if (c != 1) {
        why = isCls ? "a local unnamed class with a typedef name for linkage purposes whose function declares another unnamed class or enumeration with one (the discriminator: Clang numbers them together in the order it mangles them, GCC by name)"
                    : "a local unnamed enumeration with a typedef name for linkage purposes whose function declares another unnamed class or enumeration with one (the discriminator: Clang numbers them together in the order it mangles them, GCC by name)";
        return false;
      }
      if (s.localsNamed(f, n) != 1) {
        why = isCls ? "a local class whose function declares another local entity of its name (the discriminator, which Clang and GCC number differently)"
                    : "a local enumeration whose function declares another local entity of its name (the discriminator, which Clang and GCC number differently)";
        return false;
      }
      out.parent = mangle::Parent{mangle::PK::Fn, f.v};
      return true;
    }
    bool member(ClassId o, u32 ev, bool isCls, mangle::Ent& out, const char*& why) const {
      if (s.isLocalClass(o)) {
        why = isCls ? "an unnamed class of a local class (Clang's `$_<n>` against GCC's `Ut_`)"
                    : "an unnamed enumeration of a local class (Clang's `$_<n>` against GCC's `Ut_`)";
        return false;
      }
      // [basic.link]/4: a class of an unnamed namespace has internal linkage
      if (s.internalNs(s.nsOfScope(lookup::ScopeId{s.classNs(o)}))) {
        why = isCls ? "an unnamed class of a class of an unnamed namespace (Clang's `$_<n>` against GCC's `Ut_`)"
                    : "an unnamed enumeration of a class of an unnamed namespace (Clang's `$_<n>` against GCC's `Ut_`)";
        return false;
      }
      out.name = Str("");
      out.parent = mangle::Parent{mangle::PK::Cls, o.v};
      out.unnamed = true;
      out.unnamedK = s.unnamedIndex(o, ev);
      return true;
    }
    bool cls(ClassId c, mangle::Ent& out, const char*& why) const override {
      if (c.v >= s.lk->classes.size()) {
        why = "internal: a class without a key";
        return false;
      }
      const lookup::ClassKey& k = s.lk->classes.v[c.v];
      out.name = k.name;
      if (k.tag == lookup::ClassKeyKind::Named) return named(k.scope, k.name, LocalKind::Cls, c.v, out.parent, why);
      if (k.tag == lookup::ClassKeyKind::Member) {
        out.parent = mangle::Parent{mangle::PK::Cls, k.cls.v};
        return true;
      }
      const Str* t = s.classLink(c);
      if (k.first.v < s.lk->log.size() && s.lk->log.v[k.first.v].tag == lookup::EventKind::ClassDecl &&
          s.lk->log.v[k.first.v].outer.v != NONE) {
        // [dcl.typedef]/4: a member by its typedef name for linkage purposes, also of a local class or a
        // class of an unnamed namespace
        if (t) {
          out.name = *t;
          out.parent = mangle::Parent{mangle::PK::Cls, s.lk->log.v[k.first.v].outer.v};
          return true;
        }
        return member(s.lk->log.v[k.first.v].outer, k.first.v, true, out, why);
      }
      if (t) {
        u32 sc = 0;
        for (u32 i = 0; i < s.classes.n; i++)
          if (s.classes[i].id == c) sc = s.classes[i].nsScope;
        return linked(*t, LocalKind::Cls, c.v, sc, out, why);
      }
      why = s.localFnOf(LocalKind::Cls, c.v).v != NONE ? "an unnamed local class (Clang's `$_<n>` against GCC's `Ut_`)"
                                                       : "an unnamed class of a namespace (Clang's `$_<n>` against GCC's `._anon_<n>`)";
      return false;
    }
    bool enm(EnumId e, mangle::Ent& out, const char*& why) const override {
      if (e.v >= s.lk->enums.size()) {
        why = "internal: an enumeration without a key";
        return false;
      }
      const lookup::EnumKey& k = s.lk->enums.v[e.v];
      out.name = k.name;
      if (k.tag == lookup::EnumKeyKind::Named) return named(k.scope, k.name, LocalKind::Enm, e.v, out.parent, why);
      if (k.tag == lookup::EnumKeyKind::Member) {
        out.parent = mangle::Parent{mangle::PK::Cls, k.cls.v};
        return true;
      }
      ClassId o{};
      u32 sc = 0;
      for (u32 i = 0; i < s.enums.n && o.v == NONE; i++)
        if (s.enums[i].id == e) {
          o = s.enums[i].outer;
          sc = s.enums[i].nsScope;
        }
      const Str* t = s.enumLink(e);
      if (o.v != NONE && t) {
        out.name = *t;
        out.parent = mangle::Parent{mangle::PK::Cls, o.v};
        return true;
      }
      if (o.v != NONE) return member(o, k.first.v, false, out, why);
      if (t) return linked(*t, LocalKind::Enm, e.v, sc, out, why);
      why = s.localFnOf(LocalKind::Enm, e.v).v != NONE ? "an unnamed local enumeration (Clang's `$_<n>` against GCC's `Ut_`)"
                                                        : "an unnamed enumeration of a namespace (Clang's `$_<n>` against GCC's `Ue`)";
      return false;
    }
    bool ns(lookup::NsId n, bool& named, Str& name, mangle::Parent& parent, const char*& why) const override {
      if (n.v >= s.lk->namespaces.size()) {
        why = "internal: a namespace without a key";
        return false;
      }
      const lookup::NsKey& k = s.lk->namespaces.v[n.v];
      named = k.tag == lookup::NsKeyKind::Named;
      name = k.name;
      return parentOf(k.scope, "internal: a namespace of a block scope", parent, why);
    }
    bool isStd(lookup::NsId n) const override {
      if (n.v >= s.lk->namespaces.size()) return false;
      return s.lk->namespaces.v[n.v] == lookup::NsKey::mkNamed(lookup::ScopeId{0}, Str("std"));
    }
    // the encoding of a function whose body declares a local entity (<encoding>, 5.1.2), from its key
    bool fn(lookup::FunId f, mangle::FunEnc& out, const char*& why) const override {
      if (f.v >= s.prog.functions.size()) {
        why = "internal: a function without a key";
        return false;
      }
      const lookup::Fun& k = s.prog.functions[f];
      out.name = k.name;
      out.params = s.prog.functions.poolTy.p + k.params.from;
      out.paramsN = k.params.n;
      out.hasParams = true;
      if (k.tag == lookup::FunKind::Ctor) {
        why = "a local entity of a constructor (Clang's encoding has `C1`, GCC's `C4`)";
        return false;
      }
      if (k.tag == lookup::FunKind::Dtor) {
        why = "a local entity of a destructor (Clang's encoding has `D1`, GCC's `D4`)";
        return false;
      }
      if (k.tag == lookup::FunKind::Method) {
        out.parent = mangle::Parent{mangle::PK::Cls, k.cls.v};
        out.isConst = k.isConst;
        out.rq = k.refQual;
        return true;
      }
      const FunSig* sig = nullptr;
      for (u32 i = 0; i < s.funs.n && !sig; i++)
        if (s.funs[i].fn == f) sig = &s.funs[i];
      bool internal = sig && sig->internal;
      // [basic.link]/4: a function of an unnamed namespace has internal linkage
      if (internal && s.internalNs(k.ns)) {
        why = "a local entity of a function of an unnamed namespace (GCC's encoding has `L`, Clang's not)";
        return false;
      }
      // [dcl.link]/5: no language linkage for a function with internal linkage
      if (sig && sig->cSpec) {
        why = "a local entity of a function with internal linkage declared in a linkage-specification (Clang's encoding has `L` and the parameter types, GCC's neither)";
        return false;
      }
      // a function with C language linkage ([dcl.link]/1) is not mangled (Itanium C++ ABI 5.1.2), its
      // encoding its name alone, without a namespace or parameter types; `main`'s has no parameter types,
      // as both compilers give them
      if (k.cLinkage) {
        out.parent = mangle::Parent{mangle::PK::Global, NONE};
        out.hasParams = false;
        return true;
      }
      out.parent = k.ns.v == NONE ? mangle::Parent{mangle::PK::Global, NONE} : mangle::Parent{mangle::PK::Ns, k.ns.v};
      out.hasParams = !(k.name == Str("main") && k.ns.v == NONE);
      out.internal = internal;
      return true;
    }
  };
  // [expr.typeid]/1: the type_info objects (finish in Elab.lean), decided after the unit's last
  // declaration, the parser's state still there; a name not in the reference yet is reported by finish
  // where the reference reports it (typeInfoStop).
  bool typeInfoObjects() {
    TypeidUses u;
    programTypeidUses(u);
    // [expr.typeid]/3: the null pointer value as the operand of `*` throws a std::bad_typeid,
    // default-initialized, of the implementation's <typeinfo>, which /8 asks to be included before the
    // typeid, decided as badCast is
    if (u.star) {
      ClassId bt = stdImplClass(Str("bad_typeid"));
      if (bt.v == NONE) {
        free(u.tys.p);
        return err("internal: a typeid without the implementation's std::bad_typeid");
      }
      Vec<ClassId> savedAccess = access;
      access = Vec<ClassId>{};
      line = 0;
      R v, t;
      bool good = valueInitOf(types.classT(bt), v) && throwOf(v, t);
      free(access.p);
      access = savedAccess;
      if (!good) {
        free(u.tys.p);
        return false;
      }
      prog.badTypeid = t.e;
    }
    // one object for each cv-unqualified type a typeid names statically, and, with a typeid of a
    // polymorphic glvalue, for each polymorphic class
    if (u.dyn)
      for (u32 i = 0; i < classes.n; i++)
        if (classes[i].vN > 0) {
          TypeId t = types.classT(classes[i].id);
          bool seen = false;
          for (u32 k = 0; k < u.tys.n; k++) seen |= u.tys[k] == t;
          if (!seen) u.tys.push(t);
        }
    if (u.tys.n == 0) {
      free(u.tys.p);
      return true;
    }
    ClassId ti = stdImplClass(Str("type_info"));
    const ClassInfo* ci = ti.v == NONE ? nullptr : classInfo(ti);
    u32 k = NONE;
    for (u32 i = 0; ci && i < ci->n; i++)
      if (memberInfos[ci->from + i].name == Str("__name")) {
        k = i;
        break;
      }
    if (!ci || k == NONE) {
      free(u.tys.p);
      return err("internal: a typeid without the implementation's std::type_info");
    }
    MangleCtx mc(*this);
    Vec<TGlobal> gs;
    for (u32 i = 0; i < u.tys.n; i++) {
      Vec<char> name;
      const char* why = nullptr;
      if (!mangle::mangle(types, mc, u.tys[i], name, why)) {
        if (!typeInfoStop[0])
          snprintf(typeInfoStop, sizeof typeInfoStop,
                   "the name of the type_info object of a type with %s is not in the reference yet",
                   why);
        free(name.p);
        continue;
      }
      prog.typeInfos.push(u.tys[i]);
      // [expr.typeid]/1: a type_info object is an lvalue of type `const std::type_info`, a const object
      markConst(Obj::ofTypeInfo(prog.typeInfos.n - 1));
      // its record of the dynamic type std::type_info's, its name the mangled name
      TGlobal g{Obj::ofTypeInfo(prog.typeInfos.n - 1), types.classT(ti), prog.inits.n, 2};
      g.constant = true;
      u32 sd = setDyn(*ci, DynPhase::Constructed, false);
      u32 str = mk(TK::StrLit);
      prog.exprs[str].basic = Basic::Char;
      prog.exprs[str].argsFrom = prog.units.n;
      prog.exprs[str].argsN = name.n + 1;
      for (u32 j = 0; j < name.n; j++) prog.units.push(static_cast<u8>(name[j]));
      prog.units.push(0);
      prog.inits.push(TInit{prog.paths.n, 0, sd});
      prog.paths.push(k);
      prog.inits.push(TInit{prog.paths.n - 1, 1, typed(un(TK::Decay, str), types.array(true, types.basic(Basic::Char), name.n + 1))});
      gs.push(g);
      free(name.p);
    }
    free(u.tys.p);
    // the type_info objects first, initialized before any other initialization ([basic.start.static]/2)
    for (u32 i = 0; i < prog.globals.n; i++) gs.push(prog.globals[i]);
    free(prog.globals.p);
    prog.globals = gs;
    return true;
  }
  char typeInfoStop[400] = {};
  // Whether the program analyzed so far has a dynamic_cast to a reference type that may throw
  // std::bad_cast ([expr.dynamic.cast]/10; needsBadCast in Elab.lean).
  bool needsBadCast() const {
    for (u32 i = 0; i < prog.funs.n; i++) {
      const TFun& f = prog.funs[i];
      for (u32 k = 0; k < f.bodyN; k++)
        if (stmtRefCasts(prog.lists[f.bodyFrom + k])) return true;
      for (u32 k = 0; k < f.vbodyN; k++)
        if (stmtRefCasts(prog.lists[f.vbodyFrom + k])) return true;
      for (u32 k = 0; k < f.initN; k++)
        if (refCasts(prog.inits[f.initFrom + k].e)) return true;
      for (u32 k = 0; k < f.vinitN; k++)
        if (refCasts(prog.inits[f.vinitFrom + k].e)) return true;
      for (u32 k = 0; k < f.finishN; k++)
        if (refCasts(prog.inits[f.finishFrom + k].e)) return true;
    }
    for (u32 i = 0; i < prog.globals.n; i++)
      for (u32 k = 0; k < prog.globals[i].initN; k++)
        if (refCasts(prog.inits[prog.globals[i].initFrom + k].e)) return true;
    return false;
  }
  // The class std::bad_cast of the implementation's <typeinfo>, if the unit has it, by its keys: the
  // namespace std of the global namespace, the scope its decl event records, and the class bad_cast of
  // that scope (Env.badCastClass); none otherwise.
  ClassId badCastClass() const {
    if (!lk) return ClassId{};
    lookup::NsId ns = lk->namespaces.find(lookup::NsKey::mkNamed(lookup::ScopeId{0}, Str("std")));
    if (ns.v == NONE) return ClassId{};
    for (u32 i = lk->log.size(); i-- > 0;) {
      const lookup::Event& e = lk->log.v[i];
      if (e.tag != lookup::EventKind::Decl || e.scope.v != 0 || !(e.name == Str("std")) ||
          e.kind.k != lookup::Kind::Namespace || !(e.kind.ns == ns))
        continue;
      ClassId c = lk->classes.find(lookup::ClassKey::mkNamed(e.kind.scope, Str("bad_cast")));
      for (u32 k = 0; k < implClasses.n; k++)
        if (implClasses[k] == c) return c;
      return ClassId{};
    }
    return ClassId{};
  }
  // Whether the implementation's <typeinfo> must be added after the unit's last declaration for the
  // std::bad_cast a dynamic_cast to a reference type throws (translateWithLog).
  bool needsLibrary() {
    if (badCastCls.v == NONE && implClasses.n > 0) badCastCls = badCastClass();
    return needsBadCast() && badCastCls.v == NONE;
  }
  ClassId badCastCls{};   // badCastClass(), once the unit has it
  // After the unit's last declaration, the parser's state still there (DeclSink::end): the exception a
  // failed dynamic_cast to a reference type throws (finish in Elab.lean).
  bool end() {
    // [expr.dynamic.cast]/10: a failed cast to a reference type throws an exception of a type that would
    // match a handler of type std::bad_cast: the implementation throws a std::bad_cast, default-initialized
    // (component 12), whose class its keys give, the implementation's <typeinfo> being in the unit by
    // then; its initialization, constructor and destructor are decided here, as for
    // `throw std::bad_cast()` where nothing is accessible (finish in Elab.lean)
    if (needsBadCast()) {
      if (badCastCls.v == NONE && implClasses.n > 0) badCastCls = badCastClass();
      ClassId bc = badCastCls;
      if (bc.v == NONE) return err("internal: a dynamic_cast to a reference type without the implementation's std::bad_cast");
      Vec<ClassId> savedAccess = access;
      access = Vec<ClassId>{};
      line = 0;
      R v, t;
      bool good = valueInitOf(types.classT(bc), v) && throwOf(v, t);
      free(access.p);
      access = savedAccess;
      if (!good) return false;
      prog.badCast = t.e;
    }
    if (!typeInfoObjects()) return false;
    // S64: [expr.new]/8: the std::bad_array_new_length an array new-expression with a bound evaluated at run time throws for
    // an invalid value, value-initialized, of the implementation's <new> if it defines the class (Program.badArrayNewLength)
    if (runtimeBoundSeen) {
      ClassId bl = stdImplClass(Str("bad_array_new_length"));
      if (bl.v != NONE) {
        Vec<ClassId> savedAccess = access;
        access = Vec<ClassId>{};
        line = 0;
        R v, t;
        bool good = valueInitOf(types.classT(bl), v) && throwOf(v, t);
        free(access.p);
        access = savedAccess;
        if (!good) return false;
        prog.badArrayNewLength = t.e;
      }
    }
    // S58: the constant mode's inputs at the end of translation, for [basic.start.term]/3 (Env.termTables)
    termTables();
    return true;
  }
  // Where the subset finds that `e` is not a constant expression ([expr.const]): if it calls a function
  // of the implementation's library, the draft could find that it is one, and its constant evaluation is
  // not in the reference yet (Env.constImpl); false then.
  bool constImpl(u32 e) {
    if (callsImpl(e))
      return err("the constant evaluation of a function of the implementation's library, constexpr in the draft ([exception], [bad.cast], [bad.typeid]), is not in the reference yet");
    // a constexpr variable is usable in constant expressions ([expr.const.init]/7) whatever its type
    if (unread.n > 0 && readsAny(e, unread))
      return err("the constant evaluation of a constexpr variable whose value the subset's constant evaluation does not represent (MODEL.md 9.2) is not in the reference yet");
    return true;
  }
  // TExpr.classTemps in Elab.lean: whether the expression has a temporary of class type (S48).
  bool classTemps(u32 e, u32 fuel = 100000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Temp && types[static_cast<TypeId>(x.value)].kind == TyKind::Class) return true;
    Vec<u32> ks;
    kidsOf(e, ks);
    bool r = false;
    for (u32 i = 0; i < ks.n && !r; i++) r = classTemps(ks[i], fuel - 1);
    free(ks.p);
    return r;
  }
  // Env.constStop in Elab.lean: where a constant expression is required and constant evaluation finds none, not in
  // the reference yet also where the expression has a temporary of class type created within it and whyNot finds no
  // rule (S48: before, called ill-formed); false then.
  // Env.constStopInit in Elab.lean (S55): constStop for the initialization of a subobject of a variable with static
  // storage duration whose initialization is dynamic; of a subobject of class type by the constant mode's evaluation of an
  // object's initialization, a stop staying one and a rule leaving the dynamic initialization.
  bool constStopInit(const TGlobal& g, const TInit& in) {
    Path p = Path().then(prog.paths.p + in.pathFrom, in.pathN);
    TypeId st = prog.layouts.typeAt(types, g.ty, p.p, p.n);
    if (p.overflow || types[st].kind != TyKind::Class) return constStop(in.e, false);
    if (!machineCase(whyNot(in.e, 1000))) return constStop(in.e, false);
    if (!constImpl(in.e)) return false;
    Vec<ConstObjVal> vals;
    Vec<u32> paths;
    Vec<PadRange> pads;
    bool padsKnown = false;
    ConstResult r;
    constObjCall(&g.obj, true, g.ty, p, in.e, r, vals, paths, padsKnown, pads);
    free(vals.p);
    free(paths.p);
    free(pads.p);
    if (r.ok || !stops(r.why)) return true;
    char m[1300];
    snprintf(m, sizeof m, "the constant evaluation of a call of a constexpr function is not in the reference yet: %s", resultMessage(r));
    return err(m);
  }
  bool constStop(u32 e, bool required = true) {
    if (!constImpl(e)) return false;
    u64 v;
    CPtr p;
    // [I] where a constant expression is required (not a variable's initialization, classify, which is dynamic then):
    // a dynamic_cast or typeid on an object the subset reads as of a constexpr-unknown dynamic type (S50)
    if (required && !constEval(e, v) && !constPtr(e, p) && whyNot(e, 1000) == NotConst::DynUnknownVia) {
      char m[600];
      snprintf(m, sizeof m, "the constant evaluation of the expression is not in the reference yet: %s", notConstMessage(NotConst::DynUnknownVia));
      return err(m);
    }
    // the invocation of a constexpr function defined before the point, whose constant evaluation is not in the reference
    // yet: the draft could find a constant expression, here and in a variable's initialization (S51)
    if (!isConstAny(e) && machineCase(whyNot(e, 1000))) {
      // S52: the machine's constant mode evaluates it (constCall); the caller evaluated it with constInt and found no
      // value: a rule the evaluation meets makes the expression not a constant expression, ill-formed with the rule named
      // where one is required (otherwise the caller's choice: dynamic initialization); a stop stays one
      ConstResult cr;
      constCall(e, cr);
      if (cr.ok) return true;
      char m[1200];
      if (stops(cr.why)) {
        snprintf(m, sizeof m, "the constant evaluation of a call of a constexpr function is not in the reference yet: %s", resultMessage(cr));
        return err(m);
      }
      if (required) {
        snprintf(m, sizeof m, "the expression is not a constant expression: %s", resultMessage(cr));
        return err(m);
      }
      return true;
    }
    // where a constant expression is required, the invocation of an undefined constexpr function makes it none (S51)
    if (required && !constEval(e, v) && !constPtr(e, p) && whyNot(e, 1000) == NotConst::UndefinedConstexpr) {
      char m[600];
      snprintf(m, sizeof m, "the expression is not a constant expression: %s", notConstMessage(NotConst::UndefinedConstexpr));
      return err(m);
    }
    if (!classTemps(e) || constEval(e, v)) return true;
    if (constPtr(e, p) && !p.null && p.arr.root.k == RootK::Temp) {
      char m[600];
      snprintf(m, sizeof m, "the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet: %s", notConstMessage(NotConst::TempResult));
      return err(m);
    }
    NotConst r = whyNot(e, 1000);
    if (r == NotConst::Unknown)
      return err("the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet (MODEL.md 9.2)");
    if (r == NotConst::TempPtr) {
      char m[600];
      snprintf(m, sizeof m, "the constant evaluation of an expression with a temporary object of class type created within it is not in the reference yet: %s", notConstMessage(r));
      return err(m);
    }
    return true;
  }
  // elabAnon in Elab.lean: the anonymous union variable `d` declares ([class.union.anon]/1), a variable
  // whose key is its union's, its members named as variables, bound to it by the events that declare
  // their names, and its default-initialization ([class.base.init]/9), in `prog.inits` from `from`: with
  // static storage duration (`global`) when it belongs to a namespace scope or is declared static in a
  // block ([basic.stc.static]/1).
  bool anonVar(const VarDecl& d, bool global, lookup::VarId& vid, u32& from, u32& n) {
    const ClassInfo* found = clsOf(d.ty);
    if (!found) return err("internal: an anonymous union");
    const ClassInfo u = *found;
    // the unnamed object the anonymous union defines, a variable whose key is its union's
    vid = declareVar(lookup::VarKey::mkAnon(u.id));
    // the parser has checked that they do not conflict with the scope's declarations
    for (u32 j = 0; j < u.n && j < d.anonN; j++) {
      VarInfo v{mem(u, j).name, vid, mem(u, j).c, mem(u, j).ty, global, scope};
      v.level = level;
      v.tryLevel = tryLevel;
      v.bit = mem(u, j).width;
      v.anonUnion = u.id;
      v.anonIdx = j;
      bind(ast.ids[d.anonFrom + j], v);
    }
    Vec<TInit> inits;
    bool good = dmiInits(d.ty, Path(), inits);
    from = prog.inits.n;
    n = inits.n;
    if (good)
      for (u32 q = 0; q < inits.n; q++) prog.inits.push(inits[q]);
    free(inits.p);
    return good;
  }
  // Env.classify: a variable whose initialization the subset finds dynamic and which calls a function
  // of the implementation's library could be constant-initialized ([basic.start.static]/2).
  bool pushGlobal(TGlobal g) {
    g.constant = true;
    for (u32 k = 0; k < g.initN; k++) g.constant = g.constant && constInit(prog.inits[g.initFrom + k].e, 1000);
    // the initializations of the temporaries a reference extends and its evaluation reaches (TGlobal.classify)
    Vec<TInit> ext;
    extendedInits(&prog.inits[g.initFrom], g.initN, ext);
    for (u32 k = 0; k < ext.n; k++) g.constant = g.constant && constInit(ext[k].e, 1000);
    free(ext.p);
    // [dcl.constexpr]/6: a constexpr variable is constant-initialized ([expr.const.init]/5), so its initialization is
    // constant initialization ([basic.start.static]/2) (Env.classify in Elab.lean)
    for (u32 i = 0; i < cxVars.n && g.obj.var.v != NONE; i++) g.constant = g.constant || cxVars[i] == g.obj.var;
    if (g.constant && !foldInit(g)) return false;
    if (!g.constant)
      for (u32 k = 0; k < g.initN; k++)
        if (!constStopInit(g, prog.inits[g.initFrom + k])) return false;
    prog.globals.push(g);
    return true;
  }
  // [class.copy.assign]/7, /9: whether a defaulted copy (`pc`: its parameter refers to const) or
  // move assignment operator of the class being defined is deleted, for a reference member, a
  // const member of non-class type, or a member of class type that overload resolution, from the
  // function's context, finds no usable operator for; and whether it is trivial, every member's
  // selected operator being trivial; /7: deleted also, in the case of a variant member of a union (`isUnion`), where the
  // selected operator is not trivial (S60; an anonymous union member's is trivial unless deleted).
  bool defaultedAssign(ClassId cls, bool isUnion, const Vec<MemberDecl>& ms, bool move, bool pc, bool& del, bool& triv) {
    del = false;
    triv = true;
    for (u32 k = 0; k < ms.n; k++) {
      const MemberDecl& m = ms[k];
      bool mc = m.c || arrayConst(m.ty);
      if (types[m.ty].kind == TyKind::Ref) {
        del = true;
        triv = false;
        continue;
      }
      TypeId st = scalarOf(m.ty);
      if (!isClass(st)) {
        if (mc) del = true, triv = false;
        continue;
      }
      const ClassInfo* found = clsOf(st);
      if (!found) {
        del = true;
        triv = false;
        continue;
      }
      const ClassInfo mci = *found;
      // S91: an anonymous union member's members are direct members of the class ([class.mem.general]/4), variant members:
      // moved as the anonymous union's own move assignment operator moves them, whose /7 is theirs
      if (move && m.anon) {
        const AssignInfo* um = nullptr;
        for (u32 i = 0; i < mci.aN && !um; i++)
          if (assignInfos[mci.aFrom + i].move) um = &assignInfos[mci.aFrom + i];
        if (!um || um->deleted) del = true, triv = false;
        else if (!um->inlined) triv = false;
        continue;
      }
      R objR{intLit(Basic::Int, 0), st, true, mc, false};
      R argR{intLit(Basic::Int, 0), st, !move, mc || (pc && !move), false, move};
      const char* bad;
      u32 chosen;
      R out;
      ClassId sb = subBase, sd = subDerived;
      subBase = m.base ? mci.id : ClassId{};
      subDerived = cls;
      ArgR ar{*this, argR};
      bool good = selectAssign(mci, objR, ar, chosen, out, bad);
      subBase = sb;
      subDerived = sd;
      if (!good) return false;
      if (bad) del = true, triv = false;
      // /9: for a base class subobject, the operator selected is a direct member of the base class; [I] for a
      // member too: one a using-declarator of the member's class names assigns only its own subobject of the
      // member (/12), not all its cells (MODEL.md 14)
      else if (!assignInfos[assignAt(mci, chosen).a].inlined || !(assignAt(mci, chosen).cls == mci.id)) {
        triv = false;
        if (isUnion) del = true;
      }
    }
    return true;
  }
  // The assignment of the subobject `sx` (a glvalue of type `t`, const if `sc`, an xvalue for a
  // move) to the subobject `dst` (const if `dc`), as its type does: by the selected operator for
  // a class, element by element for an array, by the built-in operator for a scalar
  // ([class.copy.assign]/12).
  bool elemAssign(TypeId t, u32 dst, u32 sx, bool dc, bool sc, bool move, Vec<u32>& out, u32 fuel) {
    if (fuel == 0) return err("objects nested too deeply");
    if (isClass(t)) {
      const ClassInfo* found = clsOf(t);
      if (!found) return err("internal: the class of a member");
      const ClassInfo mci = *found;
      const char* bad;
      u32 chosen;
      R r;
      ArgR ar{*this, R{sx, t, !move, sc, false, move}};
      if (!selectAssign(mci, R{dst, t, true, dc, false}, ar, chosen, r, bad)) return false;
      if (bad) return err(bad);
      out.push(r.e);
      return true;
    }
    if (isArray(t)) {
      TypeId et = types[t].inner;
      for (u32 i = 0; i < types[t].bound; i++) {
        u32 ix = bin(TK::Index, typed(un(TK::Decay, dst), t), intLit(Basic::Long, i));
        prog.exprs[ix].basic2 = Basic::Long;
        u32 iy = bin(TK::Index, typed(un(TK::Decay, sx), t), intLit(Basic::Long, i));
        prog.exprs[iy].basic2 = Basic::Long;
        if (!elemAssign(et, un(TK::Deref, ix), un(TK::Deref, iy), dc, sc, move, out, fuel - 1)) return false;
      }
      return true;
    }
    // S72: assigned the value ([basic.indet]/2)
    out.push(typed(bin(TK::Assign, dst, carryIf(t, typed(un(TK::Load, sx), t))), t));
    return true;
  }
  // The definition of a copy or move assignment operator that is not trivial, implicitly
  // declared or defaulted: member by member in declaration order, then `return *this`
  // ([class.copy.assign]/12, /13).
  bool synthAssign(const ClassDef& d, const ClassInfo& c, const AssignInfo& a) {
    TypeId cty = types.classT(d.id);
    bool pc = types[a.param].kind == TyKind::Ref && types[a.param].c;
    // its parameter, keyed by its function and position ([class.copy.assign]/12)
    lookup::VarId pid = declareVar(lookup::VarKey::mkParam(a.fn, 0));
    u32 var = mk(TK::Var);
    prog.exprs[var].obj = Obj::ofVar(pid);
    u32 src = un(TK::RefGlv, typed(un(TK::Load, var), types.ptr(pc, cty)));
    u32 self = un(TK::Deref, mk(TK::ThisPtr));
    access.push(d.id);
    Vec<u32> es;
    bool good = true;
    // policy ([class.copy.assign]/12, unspecified; VBaseAssign): with Once, a class with a virtual base
    // class assigns its virtual base class subobjects once, first, for the object assigned only, and its
    // direct non-virtual base class subobjects as base class subobjects, which do not
    bool once = policy.vbaseAssign == VBaseAssign::Once && c.vinitN > 0;
    auto asSub = [&](ClassId b, u32 from, Vec<u32>& xs) {
      const ClassInfo* bi = b.v != NONE ? classById(b) : nullptr;
      if (!once || !bi || bi->vinitN == 0) return;
      for (u32 i = from; i < xs.n; i++) {
        const TExpr& x = prog.exprs[xs[i]];
        if (x.kind == TK::RefGlv && prog.exprs[x.a].kind == TK::MCall) prog.exprs[xs[i]].a = un(TK::AsBase, x.a);
        else xs[i] = un(TK::AsBase, xs[i]);
      }
    };
    // in the context of the class, which assigns its base class subobject
    ClassId sb = subBase, sd = subDerived;
    for (u32 k = 0; good && k < c.n; k++) {
      if (once && mem(c, k).virt) continue;
      bool mc = mem(c, k).c;
      u32 dm = un(TK::Member, self), sm = un(TK::Member, src);
      prog.exprs[dm].cls = prog.exprs[sm].cls = d.id;
      prog.exprs[dm].value2 = prog.exprs[sm].value2 = k;
      subBase = mem(c, k).base ? types[mem(c, k).ty].cls : ClassId{};
      subDerived = d.id;
      u32 from = es.n;
      good = elemAssign(mem(c, k).ty, dm, sm, mc, mc || pc, a.move, es, 100);
      if (good && mem(c, k).base) asSub(types[mem(c, k).ty].cls, from, es);
    }
    Vec<u32> ves;
    for (u32 i = 0; good && once && i < c.vinitN; i++) {
      ClassId v = vinitData[c.vinitFrom + i];
      BasePath p;
      if (!View(*this).virtualPath(d.id, v, p)) { good = err("internal: the path to a virtual base class"); break; }
      subBase = v;
      subDerived = d.id;
      u32 from = ves.n;
      good = elemAssign(types.classT(v), toBase(d.id, p, self), toBase(d.id, p, src), false, pc, a.move, ves, 100);
      if (good) asSub(v, from, ves);
    }
    subBase = sb;
    subDerived = sd;
    access.n--;
    if (good) {
      Vec<u32> body, vbody;
      for (u32 i = 0; i < es.n; i++) {
        u32 st = mkS(TS::Expr);
        prog.stmts[st].e = es[i];
        body.push(st);
      }
      for (u32 i = 0; i < ves.n; i++) {
        u32 st = mkS(TS::Expr);
        prog.stmts[st].e = ves[i];
        vbody.push(st);
      }
      u32 ret = mkS(TS::Return);
      prog.stmts[ret].e = mk(TK::ThisPtr);
      body.push(ret);
      TFun tf{a.fn, types.ref(false, cty), prog.params.n, 1, prog.lists.n, body.n};
      for (u32 i = 0; i < body.n; i++) prog.lists.push(body[i]);
      tf.vbodyFrom = prog.lists.n;
      tf.vbodyN = vbody.n;
      for (u32 i = 0; i < vbody.n; i++) prog.lists.push(vbody[i]);
      prog.params.push(TParam{pid, types.ref(pc, cty, a.move)});
      prog.funs.push(tf);
      defined.push(a.fn);
      free(body.p);
      free(vbody.p);
    }
    free(es.p);
    free(ves.p);
    return good;
  }
  // The copy of the subobject `x` (a glvalue of type `t`, const if `pc`; an xvalue if `mv`, for the move constructor,
  // [class.copy.ctor]/15) into the subobject at `path`.
  bool copyElem(TypeId t, u32 x, const Path& path, Vec<TInit>& out, bool pc, bool mv = false) {
    if (types[t].kind == TyKind::Ref) {
      out.push(at(path, typed(un(TK::Load, x), types.ptr(types[t].c, types[t].inner))));
      return true;
    }
    if (isClass(t)) {
      u32 v;
      if (!copyFrom(types[t].cls, R{x, t, !mv, pc, false, mv}, true, v)) return false;
      out.push(at(path, v));
      return true;
    }
    if (isArray(t)) {
      TypeId et = types[t].inner;
      for (u32 i = 0; i < types[t].bound; i++) {
        u32 ix = bin(TK::Index, typed(un(TK::Decay, x), t), intLit(Basic::Long, i));
        prog.exprs[ix].basic2 = Basic::Long;
        if (!copyElem(et, un(TK::Deref, ix), path.with(i), out, pc, mv)) return false;
        // [except.ctor]/3: each element, once copied, is known to be initialized
        doneAt(path.with(i), et, true, out);
      }
      return true;
    }
    // S72: an unsigned char member is initialized by the value ([basic.indet]/2)
    out.push(at(path, carryIf(t, typed(un(TK::Load, x), t))));
    return true;
  }

  bool elabDmi(ClassId cls, u32 k, const MemberDecl& m) {
    line = m.line;
    u32 ci = 0;
    while (classes[ci].id != cls) ci++;
    u32 savedScope = scope, savedAccess = access.n, savedLevel = level;
    ClassId savedThisCls = thisCls;
    u32 savedPoint = point;
    lookup::VarId savedIncomplete = incomplete;
    bool savedUneval = unevaluated, savedHasThis = hasThis, savedThisConst = thisConst;
    pushInClass(cls);
    // analyzed at the point where it was parsed, once the outermost class was complete (MODEL.md 2.4)
    point = m.initPoint;
    hasThis = true;
    thisCls = cls;
    thisConst = false;
    level++;
    unevaluated = false;
    incomplete = lookup::VarId{};
    Vec<TInit> out;
    bool good, temp = false;
    if (types[m.ty].kind == TyKind::Ref) {
      const Init& in = ast.inits[m.init];
      u32 e = !in.isList ? in.e : singleExpr(in) ? ast.inits[kids(in)[0]].e : NONE;
      R r;
      u32 p, unused;
      good = e != NONE ? expr(e, r) : err("a reference is initialized from one expression");
      // [class.base.init]/13: binding to a temporary, or to a subobject of one, is ill-formed
      // where the initializer is used
      if (good) good = bindRef(m.ty, r, RefUse::Variable, p, unused);
      if (good) {
        // through a cast's lvalue that designates a temporary too (S43, boundTemp); since S90 an xvalue need not designate
        // one
        temp = unused != NONE || boundTemp(r.e);
        if (!temp) out.push(at(Path(), p));
      }
    } else {
      bool zero;
      Vec<TInit> v;
      good = initFor(m.ty, m.init, m.direct, zero, v);
      // [class.base.init]/13 for a reference member of the member, or of a subobject of it, that its initialization
      // binds to a temporary expression (S44, initsBindTemp; MODEL.md 14 [I])
      if (good && initsBindTemp(m.ty, v.p, v.n)) temp = true;
      else if (good && zero) {
        u32 z = mk(TK::Zero);
        prog.exprs[z].value = m.ty;
        out.push(at(Path(), z));
      }
      if (!temp)
        for (u32 i = 0; i < v.n; i++) out.push(v[i]);
      free(v.p);
    }
    popScope(savedScope);
    point = savedPoint;
    access.n = savedAccess;
    level = savedLevel;
    hasThis = savedHasThis;
    thisCls = savedThisCls;
    thisConst = savedThisConst;
    unevaluated = savedUneval;
    incomplete = savedIncomplete;
    if (good) {
      MemberInfo& mi = memberInfos[classes[ci].from + k];
      mi.dmiFrom = dmis.n;
      mi.dmiN = out.n;
      for (u32 i = 0; i < out.n; i++) dmis.push(out[i]);
      mi.dmiDone = true;
      mi.dmiTemp = temp;
    }
    free(out.p);
    return good;
  }

  // The body of the member function `name` of the complete class `cls`, in the class scope
  // ([class.member.lookup]/3), with `this` ([expr.prim.this]/4), and with access to the
  // class's members ([class.access.general]/1).
  bool elabMethod(ClassId cls, Str name, TypeId ret, u32 paramsFrom, u32 paramsN, bool c, u32 bodyFrom, u32 bodyN,
                  u32 ln, bool ctor = false, u32 memInitsFrom = 0, u32 memInitsN = 0, bool dtor = false,
                  bool isStatic = false, int rq = -1, u32 bodyPoint = 0, bool retConst = false, bool cx = false,
                  bool dft = false, bool del = false) {
    line = ln;
    const ClassInfo* found = nullptr;
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == cls) found = &classes[i];
    if (!found) return err("internal: the class of a member function");
    const ClassInfo ci = *found;
    // [basic.scope.namespace]/1: the body is in the scope of the class's namespace; the namespace
    // of what follows the body is the one before it
    struct Restore { u32& r; u32 v; ~Restore() { r = v; } } restore{nsHere, nsHere};
    nsHere = ci.nsScope;
    // [dcl.fct.def.general]/2: within the body the parameter and return types are complete
    bool incompleteClass = isClass(ret) && !complete(ret);
    for (u32 k = 0; k < paramsN; k++) {
      TypeId pt = ast.params[paramsFrom + k].ty;
      incompleteClass |= isClass(pt) && !complete(pt);
    }
    if (incompleteClass) return err("a function is defined with an incomplete parameter or return type");
    // [dcl.fct.def.general]/2: nor abstract
    bool abstract = isAbstract(ret);
    for (u32 k = 0; k < paramsN; k++) abstract |= isAbstract(ast.params[paramsFrom + k].ty);
    if (abstract) return err("a function is defined with a parameter or return type of abstract class type");
    // the function it defines: the one the class declares with its key ([dcl.meaning.general]/3,
    // [basic.link]/8)
    lookup::FunId fn;
    bool declCx = false;   // whether its declaration in the class is declared `constexpr`
    if (dtor) {
      if (!ci.userDtor && ci.dtorDeclared) return redefinedInClass("~", ci.name);   // S89: [basic.def.odr]/1
      if (!ci.userDtor) return err("no destructor is declared in the class");  // [dcl.meaning.general]/3
      fn = ci.dtor;
      declCx = ci.dtorConstexpr;
    }
    if (ctor) {
      for (u32 k = 0; k < ci.cN; k++) {
        const CtorInfo& ck = ctorAt(ci, k);
        if (!ck.user || ck.paramsN != paramsN) continue;
        bool same = true;
        for (u32 i = 0; same && i < paramsN; i++) same = ctorParam(ck, i) == ast.params[paramsFrom + i].ty;
        if (same && fn.v == NONE) {
          fn = ck.fn;
          declCx = ck.isConstexpr;
        }
      }
      for (u32 k = 0; k < ci.cN && fn.v == NONE; k++) {
        const CtorInfo& ck = ctorAt(ci, k);
        if (!ck.declared || ck.paramsN != paramsN) continue;
        bool same = true;
        for (u32 i = 0; same && i < paramsN; i++) same = ctorParam(ck, i) == ast.params[paramsFrom + i].ty;
        if (same) return redefinedInClass("", ci.name);   // S89: [basic.def.odr]/1
      }
      if (fn.v == NONE) return err("no constructor with these parameters is declared in the class");  // [dcl.meaning.general]/3
    }
    if (!ctor && !dtor && name == Str("operator=")) {
      bool found = false;
      for (u32 k = 0; k < ci.aN && !found; k++) {
        const AssignInfo& a = assignInfos[ci.aFrom + k];
        if (a.user && paramsN == 1 && a.param == ast.params[paramsFrom].ty && a.c == c && a.rq == rq) {
          if (a.ret != ret || a.retConst != retConst) return err("the definition of 'operator=' does not match its declaration");
          fn = a.fn;
          declCx = a.isConstexpr;
          found = true;
        }
      }
      for (u32 k = 0; k < ci.aN && !found; k++) {
        const AssignInfo& a = assignInfos[ci.aFrom + k];
        if (a.declared && paramsN == 1 && a.param == ast.params[paramsFrom].ty && a.c == c && a.rq == rq)
          return redefinedInClass("", Str("operator="));   // S89: [basic.def.odr]/1
      }
      if (!found) return err("no assignment operator with these parameters is declared in the class");   // [dcl.meaning.general]/3
    }
    if (!ctor && !dtor && !(name == Str("operator="))) {
      // [basic.scope.scope]/4: the overload with this parameter-type-list and these qualifiers
      const MethodInfo* o = nullptr;
      for (u32 k = 0; k < ci.mN && !o; k++) {
        const MethodInfo& mk = methodInfos[ci.mFrom + k];
        bool same = mk.name == name && mk.paramsN == paramsN && mk.c == c && mk.rq == rq && mk.isStatic == isStatic;
        for (u32 i = 0; same && i < paramsN; i++) same = methodParams[mk.paramsFrom + i] == ast.params[paramsFrom + i].ty;
        if (same) o = &mk;
      }
      if (!o) return err("no member function with these parameters is declared in the class");   // [dcl.meaning.general]/3
      fn = o->fn;
      declCx = o->isConstexpr;
    }
    // [basic.def.odr]/2: one definition
    if (isDefined(fn)) return err("redefinition of a member function");
    // [dcl.constexpr]/1: a definition outside the class contains `constexpr` if and only if the declaration in it does
    // (S51)
    if (cx != declCx) return err(kConstexprMismatch);
    // S86: a deleted definition outside the class is not the first declaration of the member function, which is in the class
    // ([class.mem.general]/9); explicitly defaulted after its first declaration, implicitly defined here
    // ([dcl.fct.def.default]/5; elabMethod in Elab.lean)
    char mname[300];
    snprintf(mname, sizeof mname, "%s%.*s", dtor ? "~" : "", (int)name.n, name.p);
    char msg[800];
    if (del) {
      snprintf(msg, sizeof msg, "the deleted definition of '%s' is not the first declaration of the function ([dcl.fct.def.delete]/4)", mname);
      return err(msg);
    }
    TypeId cty = types.classT(cls);
    auto notSpecial = [&] {
      snprintf(msg, sizeof msg, "'%s' is not a special member function and cannot be explicitly defaulted ([dcl.fct.def.default]/1)", mname);
      return err(msg);
    };
    auto asDeleted = [&](const char* what, const char* rule) {
      snprintf(msg, sizeof msg,
               "the %s of '%.*s' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, %s)",
               what, (int)ci.name.n, ci.name.p, rule);
      return err(msg);
    };
    auto constMismatch = [&](const char* what) {
      snprintf(msg, sizeof msg,
               "the %s of '%.*s' explicitly defaulted after its first declaration takes 'const %.*s&' where the implicitly declared one would take '%.*s&' ([dcl.fct.def.default]/2)",
               what, (int)ci.name.n, ci.name.p, (int)ci.name.n, ci.name.p, (int)ci.name.n, ci.name.p);
      return err(msg);
    };
    if (dft) {
      if (dtor) {
        if (ci.outDtorDeleted) return asDeleted("destructor", "[class.dtor]/7");
      } else if (ctor) {
        if (paramsN == 0) {
          if (ci.outDefaultDeleted) return asDeleted("default constructor", "[class.default.ctor]/2");
        } else if (paramsN == 1 && types[ast.params[paramsFrom].ty].kind == TyKind::Ref &&
                   types[ast.params[paramsFrom].ty].inner == cty) {
          bool pc = types[ast.params[paramsFrom].ty].c, mv = types.isRvalueRef(ast.params[paramsFrom].ty);
          if (mv) {
            // S91: a move constructor ([class.copy.ctor]/2): `X(X&&)` (/9, [dcl.fct.def.default]/2), deleted by /10
            if (pc) {
              snprintf(msg, sizeof msg, "a defaulted move constructor takes 'const %.*s&&', where the implicitly declared one would take '%.*s&&' ([dcl.fct.def.default]/2)",
                       (int)ci.name.n, ci.name.p, (int)ci.name.n, ci.name.p);
              return err(msg);
            }
            if (ci.outMoveDeleted) return asDeleted("move constructor", "[class.copy.ctor]/10");
          } else {
            if (pc && !ci.copyConst) return constMismatch("copy constructor");
            if (pc ? ci.outCopyDeletedC : ci.outCopyDeletedN) return asDeleted("copy constructor", "[class.copy.ctor]/10");
          }
          const ClassDef* cd = nullptr;
          for (u32 i = 0; i < ast.classes.n && !cd; i++)
            if (ast.classes[i].id == cls) cd = &ast.classes[i];
          if (!cd) return err("internal: the copy constructor defaulted outside its class");
          u32 savedAccess = access.n, savedScope = scope;
          pushInClass(cls);
          bool ok = synthCopyCtor(*cd, ci, fn, pc, mv);
          access.n = savedAccess;
          scope = savedScope;
          return ok;
        } else {
          return notSpecial();
        }
      } else if (name == Str("operator=")) {
        if (paramsN != 1) return notSpecial();
        TypeId p = ast.params[paramsFrom].ty;
        if (!(p == cty || p == types.ref(true, cty) || p == types.ref(false, cty) || p == types.ref(true, cty, true) ||
              p == types.ref(false, cty, true)))
          return notSpecial();
        // [dcl.fct.def.default]/2: it may have the `&` ref-qualifier, not `&&` (S89)
        if (rq == 1)
          return err("a defaulted assignment operator has the ref-qualifier '&&', which the implicitly declared one does not have ([dcl.fct.def.default]/2: it may have '&')");
        // S91: a move assignment operator `X& (X&&)` ([class.copy.assign]/5)
        if (!(ret == types.ref(false, cty) && !c && (p == types.ref(true, cty) || p == types.ref(false, cty) || p == types.ref(false, cty, true))))
          return err("a defaulted assignment operator does not have the type of the implicitly declared one ([dcl.fct.def.default]/2)");
        bool pc = p == types.ref(true, cty);
        if (p == types.ref(false, cty, true)) {
          if (ci.outMoveAssignDeleted) return asDeleted("move assignment operator", "[class.copy.assign]/7");
        } else {
          if (pc && !ci.assignConst) return constMismatch("copy assignment operator");
          if (pc ? ci.outAssignDeletedC : ci.outAssignDeletedN) return asDeleted("copy assignment operator", "[class.copy.assign]/7");
        }
        const ClassDef* cd = nullptr;
        for (u32 i = 0; i < ast.classes.n && !cd; i++)
          if (ast.classes[i].id == cls) cd = &ast.classes[i];
        const AssignInfo* a = nullptr;
        for (u32 k = 0; k < ci.aN && !a; k++)
          if (assignInfos[ci.aFrom + k].fn == fn) a = &assignInfos[ci.aFrom + k];
        if (!cd || !a) return err("internal: the assignment operator defaulted outside its class");
        const AssignInfo ac = *a;
        u32 savedAccess = access.n, savedScope = scope;
        pushInClass(cls);
        access.n--;   // assignDef's acc: the classes the class is nested in; synthAssign pushes the class itself
        bool ok = synthAssign(*cd, ci, ac);
        access.n = savedAccess;
        scope = savedScope;
        return ok;
      } else {
        return notSpecial();
      }
    }
    // [class.dtor]/13, /14: the definition of a user-provided destructor invokes the destructors of the subobjects it destroys
    // (S86: checked here, where it is defined)
    if (dtor && ci.dtorDestroysUnusable)
      return err("the destructor of the class destroys a subobject whose destructor is deleted or inaccessible");
    u32 savedScope = scope, savedLoops = loops, savedBreakable = breakable, savedInit = initSinceSwitch;
    u32 savedAccess = access.n, savedLevel = level;
    lookup::VarId savedIncomplete = incomplete;
    ClassId savedThisCls = thisCls;
    TypeId savedRet = retTy;
    bool savedInSwitch = inSwitch, savedUneval = unevaluated, savedHasThis = hasThis,
         savedThisConst = thisConst;
    Basic savedSwitchTy = switchTy;
    const EnumInfo* savedSwitchEnum = switchEnum;
    // the access of the class and of the classes it is nested in; the parameters are bound to
    // their declarations in the function parameter scope
    pushInClass(cls);
    scope++;
    // a body parsed once the class is complete is analyzed at the point where it was parsed
    // (MODEL.md 2.4); one defined outside the class where it is
    if (bodyPoint != 0) point = bodyPoint;
    retTy = ret;
    loops = breakable = initSinceSwitch = 0;
    inSwitch = unevaluated = false;
    switchEnum = nullptr;
    incomplete = lookup::VarId{};
    hasThis = !isStatic;   // [class.static.mfct]/2 (note): a static member function has no `this`
    thisCls = cls;
    // [expr.prim.this]/4: in a constructor or destructor, `this` points to non-const ([class.dtor]/5)
    thisConst = c && !ctor && !dtor;
    level++;
    TFun tf{fn, ret, prog.params.n, paramsN, 0, 0};
    bool good = true;
    for (u32 k = 0; k < paramsN && good; k++) {
      const Param& p = ast.params[paramsFrom + k];
      if (types.isBasic(p.ty, Basic::Void)) { good = err("a parameter cannot have type void"); break; }
      // [basic.scope.scope]/4: two parameters of one clause do not have one name
      for (u32 q = k + 1; good && p.name.n > 0 && q < paramsN; q++)
        if (ast.params[paramsFrom + q].name == p.name) good = err("redeclaration of a name");
      if (!good) break;
      // an unnamed parameter is an object without a name in the scope, a variable keyed by its
      // function and position ([dcl.fct]/20); a named one by the event of its declaration
      lookup::VarId id;
      if (p.name.n > 0 && p.id == NONE) good = err("internal: a parameter without the event of its declaration");
      else if (p.name.n > 0) good = declare(p.id, NONE, p.name, p.c, p.ty, false, lookup::VarKey::mkLocal(lookup::EventId{p.id}), id);
      else id = declareVar(lookup::VarKey::mkParam(fn, k));
      // [basic.type.qualifier]/1: a parameter of a const-qualified type is a const object
      if (good) markConst(Obj::ofVar(id), constObject(p.c, p.ty));
      if (good) prog.params.push(TParam{id, p.ty});
    }
    Vec<TInit> inits, vinits;
    bool delegates = false;
    if (good && ctor) good = ctorInitsOf(ci, memInitsFrom, memInitsN, inits, vinits, delegates);
    if (good) {
      tf.initFrom = prog.inits.n;
      tf.initN = inits.n;
      for (u32 i = 0; i < inits.n; i++) prog.inits.push(inits[i]);
      tf.vinitFrom = prog.inits.n;
      tf.vinitN = vinits.n;
      for (u32 i = 0; i < vinits.n; i++) prog.inits.push(vinits[i]);
      tf.delegates = delegates;
      if (ctor) finishSteps(tf);
    }
    free(inits.p);
    free(vinits.p);
    Vec<u32> body;
    // the function whose body this is, for the local entities it declares (Env.fnHere)
    lookup::FunId savedFn = fnHere;
    fnHere = fn;
    if (good) good = stmts(bodyFrom, bodyN, body);
    fnHere = savedFn;
    popScope(savedScope);
    retTy = savedRet;
    loops = savedLoops;
    breakable = savedBreakable;
    initSinceSwitch = savedInit;
    inSwitch = savedInSwitch;
    switchTy = savedSwitchTy;
    switchEnum = savedSwitchEnum;
    unevaluated = savedUneval;
    incomplete = savedIncomplete;
    hasThis = savedHasThis;
    thisCls = savedThisCls;
    thisConst = savedThisConst;
    access.n = savedAccess;
    level = savedLevel;
    if (good) {
      tf.bodyFrom = prog.lists.n;
      tf.bodyN = body.n;
      for (u32 k = 0; k < body.n; k++) prog.lists.push(body[k]);
      prog.funs.push(tf);
      defined.push(fn);
    }
    free(body.p);
    return good;
  }

  // The member functions class `d` and the classes nested in it define in their
  // member-specifications, elaborated once the outermost class is complete
  // ([class.mem.general]/10).
  bool elabClassMethods(const ClassDef& d, u32 fuel = 100000) {
    if (fuel == 0) return err("classes nested too deeply");
    for (u32 k = 0; k < d.methodsN; k++) {
      const MethodDef& m = ast.methods[d.methodsFrom + k];
      if (m.hasBody && !elabMethod(d.id, m.name, m.ret, m.paramsFrom, m.paramsN, m.c, m.bodyFrom, m.bodyN, m.line,
                                   m.ctor, m.memInitsFrom, m.memInitsN, m.dtor, m.isStatic, m.rq, m.bodyPoint, m.retConst,
                                   m.isConstexpr))
        return false;
    }
    for (u32 k = 0; k < d.nestedN; k++) {
      const NestedDef& nd = ast.nested[d.nestedFrom + k];
      if (nd.isClass && !elabClassMethods(ast.classes[nd.index], fuel - 1)) return false;
    }
    return true;
  }

  // The default member initializers of class `d` and of the classes nested in it, in
  // declaration order with a nested class's at its place among the members: complete-class
  // contexts of every class enclosing them ([class.mem.general]/10), elaborated once the
  // outermost is complete. A default member initializer used before it is elaborated is
  // ill-formed (dmiInits, policy for CWG 2335). Mirrors elabDmis in Elab.lean.
  bool elabDmis(const ClassDef& d, u32 fuel = 100000) {
    if (fuel == 0) return err("classes nested too deeply");
    u32 total = d.n + d.staticsN + d.unnamedN, ni = 0, mi = 0;
    for (u32 k = 0;; k++) {
      while (ni < d.nestedN && ast.nested[d.nestedFrom + ni].pos <= k) {
        const NestedDef& nd = ast.nested[d.nestedFrom + ni++];
        if (nd.isClass && !elabDmis(ast.classes[nd.index], fuel - 1)) return false;
      }
      if (k == total) break;
      if (mi < d.n && ast.members[d.from + mi].order == k) {
        const MemberDecl& m = ast.members[d.from + mi];
        // the base class subobject is member 0
        if (m.init != NONE && !elabDmi(d.id, mi + d.nbases, m)) return false;
        mi++;
      }
    }
    // the plans of the constructors it inherits, which initialize its members as its defaulted default
    // constructor would, by their default member initializers ([class.inhctor.init]/1)
    if (d.inheritsN > 0)
      for (u32 i = 0; i < classes.n; i++)
        if (classes[i].id == d.id) return inheritCtors(d, i, true);
    return true;
  }

  // A class-specifier and what is elaborated once it is complete. A nested class defined outside
  // the class it is a member of is in that class's scope ([basic.scope.class]/1), with its access
  // ([class.access.nest]/1).
  bool elabClassFull(const ClassDef& d) {
    u32 savedScope = scope, savedAccess = access.n;
    if (d.outer.v != NONE) pushInClass(d.outer);
    bool good = elabClass(d);
    popScope(savedScope);
    access.n = savedAccess;
    return good && elabDmis(d) && elabClassMethods(d);
  }

  // The value of a case label: a converted constant expression of the adjusted type of the
  // switch condition ([stmt.switch]/2), so it must fit that type.
  bool caseValue(Basic p, u32 e, u64& out) {
    R r;
    u32 ev;
    Basic eb;
    u64 v;
    if (!expr(e, r)) return false;
    if (switchEnum) {
      // for a condition of scoped enumeration type the constant has that type, unconverted
      R pr = rvalue(r);
      if (enumOf(pr.ty) != switchEnum) return err("the case value does not have the type of the switch condition");
      ev = pr.e;
      eb = p;
    } else if (!asInt(r, ev, eb)) {
      return false;
    }
    // S52: a call of a constexpr function evaluated by the machine's constant mode (constInt)
    if (!constInt(ev, v)) return constStop(ev) && err("a case label must be a constant expression");
    if (!represents(p, eb, v)) return err("the case value does not fit the type of the switch condition");
    out = convertBits(t, p, v);
    return true;
  }

  // Declares a variable or a parameter, the declaration with event `eid` and key `key`: the variable
  // of the table whose key it has, or else a new one (MODEL.md 3), decided before its ID is stored;
  // `prior` is what the innermost lookup found of its name before it (a `refs` index, or NONE).
  // Mirrors declare in Elab.lean.
  bool declare(u32 eid, u32 prior, Str name, bool c, TypeId ty, bool global, const lookup::VarKey& key,
               lookup::VarId& id) {
    // [basic.scope.scope]/4: a second declaration of a name in a scope conflicts, except that a
    // variable may hide an enumeration's name (/2)
    bool conflicts = false;
    if (prior != NONE) {
      const Ref& r = ast.refs[prior];
      for (u32 i = 0; i < r.n; i++)
        if (const VarInfo* v = entity(ast.ids[r.from + i])) conflicts |= !v->isType;
      // [basic.scope.block]/2: nor with a declaration of the parent scope of the substatement of a
      // `for` statement, its init-statement's, or of a function body, the parameters
      if (conflicts && r.parent && guarded == scope) return err(guardMsg);
    }
    if (conflicts) return err("redeclaration of a name");
    id = declareVar(key);
    // [namespace.udecl]/10
    if (usingConflicts(prior, Denot::ofVar(id))) return usingConflictErr(name);
    // its type, for constant evaluation of addresses into it (Consts.types in Elab.lean)
    objTypes.push(ObjTy{Obj::ofVar(id), ty});
    VarInfo v{name, id, c, ty, global, scope};
    v.level = level;
    v.tryLevel = tryLevel;
    bind(eid, v);
    return true;
  }

  u32 scalarCount(TypeId ty) const { return prog.layouts.cellCount(types, ty); }

  // Whether a string literal of kind `k` may initialize an array of `b` ([dcl.init.string]/1).
  static bool strInitOk(Basic b, lex::CharKind k) {
    switch (k) {
      case lex::CharKind::Ordinary: return b == Basic::Char || b == Basic::SChar || b == Basic::UChar;
      case lex::CharKind::Utf8: return b == Basic::Char8 || b == Basic::Char || b == Basic::UChar;
      case lex::CharKind::Utf16: return b == Basic::Char16;
      case lex::CharKind::Utf32: return b == Basic::Char32;
      case lex::CharKind::Wide: return b == Basic::WChar;
    }
    return false;
  }
  static Basic strKindBasic(lex::CharKind k) {
    return k == lex::CharKind::Ordinary ? Basic::Char
           : k == lex::CharKind::Wide ? Basic::WChar
           : k == lex::CharKind::Utf8 ? Basic::Char8
           : k == lex::CharKind::Utf16 ? Basic::Char16 : Basic::Char32;
  }
  // The string literal that initializes an array of `et` as a whole, if the clause is one.
  const lex::StrLit* strFor(TypeId et, u32 clause) const {
    const Init& c = ast.inits[clause];
    if (c.isList || c.isDesig || types[et].kind != TyKind::Basic || ast.exprs[c.e].kind != EKind::String) return nullptr;
    const lex::StrLit& s = toks[ast.exprs[c.e].tok].strLit;
    return strInitOk(basicOf(et), s.kind) ? &s : nullptr;
  }

  // Whether converting `r` to `to` is a narrowing conversion ([dcl.init.list]/7). A source
  // that is not a constant expression narrows unless every value of its type converts exactly.
  bool narrowing(TypeId to, R r) {
    if (noNarrowing) return false;
    R p = rvalue(r);
    bool nonConstant = !dialect.narrowingNonConstant;
    if (types.isBasic(to, Basic::Bool) && isPtr(p.ty)) return nonConstant;
    if (types[to].kind != TyKind::Basic) return false;
    Basic tb = basicOf(to);
    u64 v;
    if (isFloatTy(p.ty)) {
      Basic fb = basicOf(p.ty);
      // from a floating-point type to an integer type, even from a constant
      if (isInteger(tb)) return constInt(p.e, v) || nonConstant;
      // to a floating-point type of lower rank, unless the result of the conversion is a
      // constant expression whose value is finite, or the values before and after are both
      // not finite: with rounding to nearest, unless a finite value becomes infinite
      if (isFloating(tb) && floatRank(tb) < floatRank(fb)) {
        if (!constInt(p.e, v)) return nonConstant;
        FloatFormat src = formatOf(t, fb), dst = formatOf(t, tb);
        return isFiniteFloat(src, v) && !isFiniteFloat(dst, convertFloat(src, dst, v));
      }
      return false;
    }
    // from an integer type or an unscoped enumeration type
    u32 e;
    Basic fb;
    if (!intValue(p, false, e, fb)) return false;
    if (isFloating(tb)) {
      // to a floating-point type, unless the source is a constant expression whose value the
      // conversion keeps (every integer is in the range, [basic.fundamental]/13)
      if (!constInt(e, v)) return nonConstant;
      return !intRoundTrips(t, formatOf(t, tb), fb, v);
    }
    if (!isInteger(tb)) return false;
    if (allFit(t, tb, fb)) return false;
    // [dcl.init.list]/7.4: nor from a bit-field narrower than its type whose values the target
    // type can all represent
    if (p.bit != NONE && p.bit < bitsOf(t, fb)) {
      u32 w = p.bit, tw = bitsOf(t, tb);
      bool ts = isSignedBasic(t, tb);
      bool fits = tb == Basic::Bool ? !isSignedBasic(t, fb) && w <= 1
                  : isSignedBasic(t, fb) ? ts && w <= tw : (ts ? w < tw : w <= tw);
      if (fits) return false;
    }
    if (!constInt(e, v)) return nonConstant;
    return !represents(tb, fb, v);
  }

  // A scalar initialized from one expression of a braced list; `direct` for `T x{e}`.
  // The initializations the default member initializers make in default-initializing the
  // subobject at `path` (of type `ty`) of an object, in declaration order: those of its
  // members and, for members without one, of their own subobjects ([class.base.init]/9,
  // [class.default.ctor]/4). Scalars without one are left alone: indeterminate after
  // default-initialization, zero where the object was zero-initialized first.
  // With `copyList` the object is copy-initialized from {} ([dcl.init.aggr]/6), where an
  // explicit default constructor is ill-formed ([over.match.ctor]/1).
  bool dmiInits(TypeId ty, const Path& path, Vec<TInit>& out, bool copyList = false, bool sub = false) {
    if (isArray(ty)) {
      u32 before = out.n;
      if (!dmiInits(types[ty].inner, path.with(0), out, copyList)) return false;
      if (out.n == before) return true;
      // [except.ctor]/3: each element, once initialized, is known to be initialized
      doneAt(path.with(0), types[ty].inner, true, out);
      for (u32 i = 1; i < types[ty].bound; i++) {
        if (!dmiInits(types[ty].inner, path.with(i), out, copyList)) return false;
        doneAt(path.with(i), types[ty].inner, true, out);
      }
      return true;
    }
    const ClassInfo* ci = clsOf(ty);
    if (!ci) return true;
    const ClassInfo c = *ci;
    // S83: copy-initialized from {} (`copyList`), a class that is not an aggregate is value-initialized ([dcl.init.list]/3.5),
    // zero-initialized first unless its default constructor is user-provided ([dcl.init.general]/8): the mark of its padding
    // bits (TK::Padding set)
    if (copyList && !c.aggregate && !c.userDefault) out.push(padMark(path));
    // an aggregate copy-initialized from {} copy-initializes its members from {}
    if (!c.userCtors) {
      if (!members(c, path, out, copyList && c.aggregate, sub)) return false;
      // [class.default.ctor]/2, [dcl.fct.def.delete]/2: the implicit default constructor of a base
      // class subobject, which does not initialize its virtual base classes, may still be deleted by
      // one of them (dmiInits in Elab.lean)
      if (sub && c.defaultDeleted) return errDefault("the default constructor of the class is deleted", ty);
      return true;
    }
    // default-initialization calls the default constructor, selected by overload resolution
    // with no arguments ([dcl.init.general]/7, [over.match.ctor]/1)
    u32 k;
    if (!defaultCtor(c, k)) return false;
    if (copyList && ctorAt(c, k).explicit_) return err("copy-list-initialization selects an explicit constructor");
    // [namespace.udecl]/13: a default constructor the class inherits
    // S65: copy-initialized from {} (`copyList`), value-initialized: by a user-provided default constructor,
    // default-initialized without zero-initialization ([dcl.init.general]/9.1; markUninit)
    if (ctorAt(c, k).inh) {
      u32 e, from = out.n;
      if (!inheritExpr(c, ctorAt(c, k), nullptr, 0, Seq::Unset, e)) return false;
      out.push(at(path, e));
      if (sub) asBaseInits(c, path, out, from);
      if (copyList) markUninit(ty, path, out, from);
      return true;
    }
    if (ctorAt(c, k).inlined) return members(c, path, out, false, sub);
    u32 from = out.n;
    out.push(at(path, ctorCall(c.id, ctorAt(c, k).fn, nullptr, 0)));
    if (sub) asBaseInits(c, path, out, from);
    if (copyList) markUninit(ty, path, out, from);
    return true;
  }
  // The initializations at the subobject's own path, from `out[from]` on, of a base class subobject of a
  // class with a virtual base class run as those of a base class subobject (asBaseInits in Elab.lean).
  void asBaseInits(const ClassInfo& c, const Path& path, Vec<TInit>& out, u32 from) {
    if (c.vinitN == 0) return;
    for (u32 i = from; i < out.n; i++) {
      if (out[i].pathN != path.n) continue;
      bool same = true;
      for (u32 j = 0; j < path.n && same; j++) same = prog.paths[out[i].pathFrom + j] == path.p[j];
      TK kd = prog.exprs[out[i].e].kind;
      if (same && (kd == TK::Ctor || kd == TK::Zero || kd == TK::Inherit)) out[i].e = un(TK::AsBase, out[i].e);
    }
  }
  // S65 (Env.userInit in Elab.lean): whether the initialization `e` of an object is by a user-provided constructor
  // ([dcl.fct.def.default]/5), one the class declares or a base class's it inherits: it does not zero-initialize the
  // object ([dcl.init.general]/9.1; TK::Uninit).
  bool userInit(u32 e) const {
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::AsBase) return userInit(x.a);
    if (x.kind == TK::Ctor) {
      const ClassInfo* c = clsOf(types.classT(x.cls));
      if (!c) return false;
      for (u32 k = 0; k < c->cN; k++)
        if (ctorAt(*c, k).fn.v == x.fn.v && ctorAt(*c, k).user) return true;
      return false;
    }
    if (x.kind == TK::Inherit) {
      for (u32 i = 0; i < classes.n; i++)
        for (u32 k = 0; k < classes[i].cN; k++) {
          const CtorInfo& ct = ctorAt(classes[i], k);
          if (ct.fn.v == x.fn.v && ct.user && !ct.inh) return true;
        }
    }
    return false;
  }
  // S65 (Env.markUninit): the mark TK::Uninit before the initialization out[from..] of the subobject at `path`, of type
  // `ty`, if it is one step by a user-provided constructor.
  void markUninit(TypeId ty, const Path& path, Vec<TInit>& out, u32 from) {
    if (out.n - from != 1 || out[from].pathN != path.n || !userInit(out[from].e)) return;
    TInit last = out[from];
    u32 m = mk(TK::Uninit);
    prog.exprs[m].value = ty;
    out[from] = at(path, m);
    out.push(last);
  }
  // S65 (uninitPaths): the paths of the subobjects the initializations mark as not zero-initialized (TK::Uninit), also
  // within the Builds that initialize a subobject in place, after `prefix`.
  void uninitPaths(const TInit* inits, u32 n, const Path& prefix, Vec<Path>& out, u32 fuel = 1000) const {
    if (fuel == 0) return;
    for (u32 i = 0; i < n; i++) {
      Path p = prefix.then(prog.paths.p + inits[i].pathFrom, inits[i].pathN);
      const TExpr& x = prog.exprs[inits[i].e];
      const TExpr* b = x.kind == TK::Build ? &x : x.kind == TK::InThis && prog.exprs[x.a].kind == TK::Build ? &prog.exprs[x.a] : nullptr;
      if (x.kind == TK::Uninit) out.push(p);
      else if (b) uninitPaths(prog.inits.p + b->argsFrom, b->argsN, p, out, fuel - 1);
    }
  }
  // S65 (Env.zeroOutside): the zero-initialization of the subobject at `path` (of type `ty`) but of the subobjects at the
  // paths `ex`: the Zero steps of the largest subobjects that contain none of them; a union containing one is left to its
  // member's initialization.
  void zeroOutside(TypeId ty, const Path& path, const Vec<Path>& ex, Vec<TInit>& out, u32 fuel = 1000) {
    if (fuel == 0) return;
    bool inside = false;
    for (u32 i = 0; i < ex.n; i++) {
      bool pre = ex[i].n >= path.n;
      for (u32 j = 0; pre && j < path.n; j++) pre = ex[i].p[j] == path.p[j];
      if (pre && ex[i].n == path.n) return;
      inside = inside || pre;
    }
    auto zero = [&] {
      u32 z = mk(TK::Zero);
      prog.exprs[z].value = ty;
      out.push(at(path, z));
    };
    if (!inside) return zero();
    if (isArray(ty)) {
      TypeId et = types[ty].inner;
      u32 bound = types[ty].bound;
      for (u32 i = 0; i < bound; i++) zeroOutside(et, path.with(i), ex, out, fuel - 1);
      return;
    }
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci || ci->isUnion) return;
      const ClassInfo c = *ci;
      for (u32 k = 0; k < c.n; k++) {
        const MemberInfo m = mem(c, k);
        if (m.virt) continue;
        if (m.base) {
          // a base class subobject with virtual base classes of its own is zeroed as one (asBaseInits)
          const ClassInfo* bi = clsOf(m.ty);
          if (!bi) continue;
          const ClassInfo b = *bi;
          u32 from = out.n;
          zeroOutside(m.ty, path.with(k), ex, out, fuel - 1);
          asBaseInits(b, path.with(k), out, from);
        } else
          zeroOutside(m.ty, path.with(k), ex, out, fuel - 1);
      }
      return;
    }
    zero();
  }
  // The initializations `ins` inserted before out[at_].
  static void insertInits(Vec<TInit>& out, u32 at_, const Vec<TInit>& ins) {
    Vec<TInit> tail;
    for (u32 i = at_; i < out.n; i++) tail.push(out[i]);
    out.n = at_;
    for (u32 i = 0; i < ins.n; i++) out.push(ins[i]);
    for (u32 i = 0; i < tail.n; i++) out.push(tail[i]);
    free(tail.p);
  }
  bool tyHasClass(TypeId ty) const {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    return isClass(ty);
  }
  // S83 (markZero in Elab.lean): the initialization out[from..] of the subobject at `path` of type `ty` by a
  // value-initialization, with the mark of its zero-initialization's padding bits (TK::Padding set, [dcl.init.general]/5)
  // before it where it begins with the zero-initialization of the subobject as a whole, at its path (a Zero step, or an
  // AsBase of one), for a class or an array with elements of class type.
  void markZero(Vec<TInit>& out, u32 from, const Path& path, TypeId ty) {
    if (from >= out.n || !tyHasClass(ty)) return;
    const TInit& f = out[from];
    if (f.pathN != path.n) return;
    for (u32 j = 0; j < path.n; j++) if (prog.paths[f.pathFrom + j] != path.p[j]) return;
    const TExpr* z = &prog.exprs[f.e];
    if (z->kind == TK::AsBase) z = &prog.exprs[z->a];
    if (z->kind != TK::Zero || static_cast<TypeId>(z->value) != ty) return;
    Vec<TInit> m;
    m.push(padMark(path));
    insertInits(out, from, m);
    free(m.p);
  }
  TInit padMark(const Path& path) {
    u32 e = mk(TK::Padding);
    prog.exprs[e].flag = true;
    return at(path, e);
  }
  // S65 (Env.zeroSplit, Env.buildInits): the object at `path` of type `ty`, zero-initialized first (`zero`) and then
  // initialized by out[from..]: unchanged, or, where they mark subobjects not zero-initialized (uninitPaths), not zeroed as a
  // whole but by the Zero steps of the rest, inserted before them (`zero` false).
  void zeroSplit(TypeId ty, bool& zero, Vec<TInit>& out, u32 from = 0, const Path& path = Path()) {
    if (!zero) return;
    Vec<Path> ex;
    uninitPaths(out.p + from, out.n - from, Path(), ex);
    if (ex.n != 0) {
      zero = false;
      Vec<TInit> zs;
      zeroOutside(ty, path, ex, zs);
      insertInits(out, from, zs);
      free(zs.p);
    }
    free(ex.p);
  }
  // S65 (wholeInit): one initialization of the object at the path of length `pathN` as a whole, out[from..]: by a
  // constructor or a copy, not a step that records its dynamic type; a user-provided constructor's after its mark.
  bool wholeIn(const Vec<TInit>& out, u32 from, u32 pathN) const {
    // S83: not the mark TK::Padding, a value-initialization's list may be that alone
    if (out.n - from == 1)
      return out[from].pathN == pathN && prog.exprs[out[from].e].kind != TK::SetDynamic &&
             prog.exprs[out[from].e].kind != TK::Padding;
    return out.n - from == 2 && prog.exprs[out[from].e].kind == TK::Uninit && out[from].pathN == pathN &&
           out[from + 1].pathN == pathN;
  }
  // The path of the virtual base class subobject of class `v` of a most derived object of class `c`
  // (ClassInfo.vbasePath).
  u32 vbaseIndex(const ClassInfo& c, ClassId v) const {
    const ClassLayout* l = prog.layouts.cls(c.id);
    for (u32 j = 0; l && j < l->vbasesN; j++)
      if (prog.layouts.vbase(*l, j) == v) return l->membersN + j;
    return l ? l->membersN : 0;
  }
  // The virtual base class subobjects of an object of class `c` at `path` that is a most derived object,
  // each default-initialized as a base class subobject, which the class's constructor initializes
  // ([class.base.init]/15; the vparts of dmiInits.members).
  bool vbasesDefault(const ClassInfo& c, const Path& path, Vec<TInit>& out) {
    for (u32 i = 0; i < c.vinitN; i++) {
      ClassId v = vinitData[c.vinitFrom + i];
      ClassId sb = subBase, sd = subDerived;
      subBase = v;
      subDerived = c.id;
      bool good = dmiInits(types.classT(v), path.with(vbaseIndex(c, v)), out, false, true);
      subBase = sb;
      subDerived = sd;
      if (!good) return false;
      doneAt(path.with(vbaseIndex(c, v)), types.classT(v), false, out);
    }
    return true;
  }
  // The steps of a constructor of a polymorphic class `c` that record the dynamic type of its object
  // at `path` ([class.cdtor]/4, MODEL.md 14; withDynamic in Elab.lean), to be made before the
  // initialization of its subobject `k` (`k` = c.n after the last): its construction begun, before
  // its base class subobject is initialized ([class.base.init]/18), and the class itself, after that
  // and before the members.
  u32 setDyn(const ClassInfo& c, DynPhase ph, bool withVirtual) {
    u32 e = mk(TK::SetDynamic);
    prog.exprs[e].cls = c.id;
    prog.exprs[e].op = static_cast<u8>(ph);
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = c.ownersN + (withVirtual ? c.vownersN : 0);
    for (u32 i = 0; i < c.ownersN; i++) prog.args.push(ownerData[c.ownersFrom + i]);
    for (u32 i = 0; withVirtual && i < c.vownersN; i++) prog.args.push(ownerData[c.vownersFrom + i]);
    return e;
  }
  // Before the base class subobjects' initializations (and the virtual base class subobjects' of a most
  // derived object, `complete`), and after them (withDynamic in Elab.lean), for a dynamic class; the
  // records in the virtual base class subobjects record the class once its bases are initialized.
  void dynStep(const ClassInfo& c, const Path& path, u32 k, Vec<TInit>& out, bool complete = false) {
    if (!prog.layouts.cls(c.id)->dynamic) return;
    if (c.nbases > 0 && k == 0) out.push(at(path, setDyn(c, DynPhase::Started, complete)));
    if (k == c.nbases) out.push(at(path, setDyn(c, DynPhase::Constructed, true)));
  }
  // A step that records the construction state `st` (MODEL.md 9.1) of the subobjects at the paths
  // `rels` (each its length, then its steps) from the object at the item's path (TExpr.setState); with
  // `rels` null, the object itself.
  u32 setState(CState st, const Vec<u32>* rels = nullptr) {
    u32 e = mk(TK::SetState);
    prog.exprs[e].op = static_cast<u8>(st);
    prog.exprs[e].argsFrom = prog.args.n;
    if (rels) {
      prog.exprs[e].argsN = rels->n;
      for (u32 i = 0; i < rels->n; i++) prog.args.push((*rels)[i]);
    } else {
      prog.exprs[e].argsN = 1;
      prog.args.push(0);
    }
    return e;
  }
  // The step that records the base class subobjects of the object of class `c` at `path` initialized
  // (CState::BasesConstructed), made before the initialization of its subobject `k` = c.nbases, after
  // dynStep's (withStates in Elab.lean: inserted among the parts before the first member).
  void basesStep(const ClassInfo& c, const Path& path, u32 k, Vec<TInit>& out) {
    if (k == c.nbases) out.push(at(path, setState(CState::BasesConstructed)));
  }
  // Whether the initialization `e` is by a constructor, which records the subobject's own construction
  // states (TExpr.byCtor).
  bool byCtor(u32 e, u32 fuel = 1000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Ctor: case TK::Inherit: case TK::Inherited: return true;
      case TK::SetState: return static_cast<CState>(x.op) == CState::Started;
      case TK::AsBase:
      case TK::InThis:
      case TK::Target: return byCtor(x.a, fuel - 1);
      default: return false;
    }
  }
  // The subobjects of a declared object, as a step's paths (len, indices...), that its initializations
  // prog.inits[from, from + n) initialize by constructors and that are not within another such
  // subobject, in the order of the items (declUnconstructed in Elab.lean): the step that records them
  // unconstructed, or NONE when there are none (MODEL.md 9.1).
  u32 declUnconstructed(u32 from, u32 n) {
    Vec<u32> ps;
    for (u32 i = 0; i < n; i++) {
      const TInit in = prog.inits[from + i];
      if (!byCtor(in.e)) continue;
      ps.push(in.pathN);
      for (u32 j = 0; j < in.pathN; j++) ps.push(prog.paths[in.pathFrom + j]);
    }
    Vec<u32> kept;
    for (u32 r = 0; r < ps.n; r += 1 + ps[r]) {
      bool within = false;
      for (u32 t = 0; t < ps.n && !within; t += 1 + ps[t]) {
        if (ps[t] >= ps[r]) continue;
        bool prefix = true;
        for (u32 j = 0; j < ps[t] && prefix; j++) prefix = ps[t + 1 + j] == ps[r + 1 + j];
        within = prefix;
      }
      if (within) continue;
      for (u32 j = 0; j <= ps[r]; j++) kept.push(ps[r + j]);
    }
    u32 st = kept.n > 0 ? setState(CState::Unconstructed, &kept) : NONE;
    free(ps.p);
    free(kept.p);
    return st;
  }
  // A declaration's initializations with its construction states (declSteps in Elab.lean): the step of
  // declUnconstructed first, when there is one, then the items; `from` and `n` are updated.
  void declSteps(u32& from, u32& n) {
    u32 st = declUnconstructed(from, n);
    if (st == NONE) return;
    u32 nf = prog.inits.n;
    prog.inits.push(at(Path(), st));
    for (u32 i = 0; i < n; i++) {
      TInit in = prog.inits[from + i];
      prog.inits.push(in);
    }
    from = nf;
    n++;
  }
  // The steps at the start of the construction of the object at `path`, inserted at out[from] before
  // the items from there (startSteps in Elab.lean): its construction begun, and that of the subobjects
  // those items initialize by constructors not (stateResets), each once, in the order of the items.
  void startSteps(const Path& path, Vec<TInit>& out, u32 from) {
    Vec<u32> rels;
    for (u32 i = from; i < out.n; i++) {
      const TInit& in = out[i];
      if (in.pathN <= path.n || !byCtor(in.e)) continue;
      bool prefix = true;
      for (u32 j = 0; j < path.n && prefix; j++) prefix = prog.paths[in.pathFrom + j] == path.p[j];
      if (!prefix) continue;
      u32 len = in.pathN - path.n;
      const u32* q = prog.paths.p + in.pathFrom + path.n;
      bool dup = false;
      for (u32 r = 0; r < rels.n && !dup; r += 1 + rels[r]) {
        if (rels[r] != len) continue;
        bool same = true;
        for (u32 j = 0; j < len && same; j++) same = rels[r + 1 + j] == q[j];
        dup = same;
      }
      if (dup) continue;
      rels.push(len);
      for (u32 j = 0; j < len; j++) rels.push(q[j]);
    }
    TInit steps[2];
    u32 n = 0;
    steps[n++] = at(path, setState(CState::Started));
    if (rels.n > 0) steps[n++] = at(path, setState(CState::Unconstructed, &rels));
    free(rels.p);
    for (u32 i = 0; i < n; i++) out.push(TInit{});
    for (u32 i = out.n; i-- > from + n;) out[i] = out[i - n];
    for (u32 i = 0; i < n; i++) out[from + i] = steps[i];
  }
  // A constructor's steps after its body: its object's construction complete (finishSteps in Elab.lean).
  void finishSteps(TFun& tf) {
    TInit in = at(Path(), setState(CState::Constructed));
    tf.finishFrom = prog.inits.n;
    tf.finishN = 1;
    prog.inits.push(in);
  }
  // A delegating constructor's initialization by its target ([class.base.init]/6; targetInits in
  // Elab.lean): a target constructor called leaves the step after its body to the delegating
  // constructor (TK::Target), and an inline target's last step goes.
  void targetInits(Vec<TInit>& out) {
    u32 w = 0;
    for (u32 i = 0; i < out.n; i++) {
      TInit in = out[i];
      if (in.pathN == 0) {
        const TExpr& x = prog.exprs[in.e];
        if (x.kind == TK::SetState && static_cast<CState>(x.op) == CState::Constructed && x.argsN == 1 && prog.args[x.argsFrom] == 0)
          continue;
        if (x.kind == TK::Ctor) in.e = un(TK::Target, in.e);
        // an inherited constructor's: its last step, the object's construction complete
        // ([class.inhctor.init]/3), is the delegating constructor's
        if (x.kind == TK::Inherit) in.e = un(TK::Target, dropConstructed(in.e));
      }
      out[w++] = in;
    }
    out.n = w;
  }
  // A subobject in inheritance graph order (Layouts.graphOrder): its class, the virtual base class whose
  // subobject holds it (NONE for the non-virtual part of the most derived object), its offset there.
  struct GraphNode { ClassId cls, cont; u64 off; };
  void graphOrderOf(ClassId x, ClassId cont, u64 off, Vec<ClassId>& seen, Vec<GraphNode>& out, u32 fuel = 1000) const {
    const ClassLayout* c = prog.layouts.cls(x);
    if (!c || fuel == 0) return;
    out.push(GraphNode{x, cont, off});
    for (u32 k = 0; k < c->nbases; k++) {
      ClassId b = types[prog.layouts.member(*c, k)].cls;
      if (c->isVirtualSlot(k)) {
        bool dup = false;
        for (u32 i = 0; i < seen.n; i++) dup |= seen[i] == b;
        if (dup) continue;
        seen.push(b);
        graphOrderOf(b, b, 0, seen, out, fuel - 1);
      } else {
        graphOrderOf(b, cont, off + prog.layouts.offsets[c->membersFrom + k], seen, out, fuel - 1);
      }
    }
  }
  // The classes of the base class subobjects of class `id` and the class itself, each once
  // (Layouts.baseClasses, with `id`).
  void baseClassesOf(ClassId id, Vec<ClassId>& out, u32 fuel = 1000) const {
    for (u32 i = 0; i < out.n; i++)
      if (out[i] == id) return;
    out.push(id);
    const ClassLayout* c = prog.layouts.cls(id);
    for (u32 k = 0; c && fuel > 0 && k < c->nbases; k++) baseClassesOf(types[prog.layouts.member(*c, k)].cls, out, fuel - 1);
  }
  // The primary base class of a class by its layout (Layouts.primaryOf).
  ClassId primaryOfLayout(ClassId id) const {
    const ClassLayout* c = prog.layouts.cls(id);
    if (!c) return ClassId{};
    if (c->primary != NONE) return types[prog.layouts.member(*c, c->primary)].cls;
    return c->primaryV;
  }
  // The paths of the subobjects of an object of class `id` that have a virtual table pointer of their
  // own, the object itself first, then those in each base class subobject in order, appended to `out`
  // as their lengths then their steps (owners in Types.lean).
  Vec<u32> ownerData;
  Vec<ClassId> vinitData;   // ClassInfo.vinit of each class
  void ownersOf(ClassId id, BasePath& prefix, Vec<u32>& out, u32 fuel = 1000) const {
    const ClassLayout* c = prog.layouts.cls(id);
    if (!c || fuel == 0) return;
    if (c->vptr) {
      out.push(prefix.n);
      for (u32 i = 0; i < prefix.n; i++) out.push(prefix.k[i]);
    }
    for (u32 k = 0; k < c->nbases && prefix.n < 32; k++) {
      if (c->isVirtualSlot(k)) continue;
      prefix.k[prefix.n++] = k;
      ownersOf(types[prog.layouts.member(*c, k)].cls, prefix, out, fuel - 1);
      prefix.n--;
    }
  }
  // The members of the object of class `ci` at `path`, initialized by its implicitly declared
  // or defaulted default constructor ([class.default.ctor]/4, [class.base.init]/9).
  // Whether objects of the type have a destructor to run: a class whose destructor is not trivial, or an
  // array of them ([class.dtor]/8; Env.needsDestroy).
  bool needsDestroy(TypeId ty) const {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    if (types[ty].kind != TyKind::Class) return false;
    const ClassInfo* c = classById(types[ty].cls);
    return c && !c->trivialDtor;
  }
  // [except.ctor]/3: after the initializations of the subobject at `path`, of type `ty`, the step that
  // records that it is known to be initialized (TK::Done), if it has a destructor to run (Env.doneAt).
  void doneAt(const Path& path, TypeId ty, bool complete, Vec<TInit>& out) {
    if (!needsDestroy(ty)) return;
    u32 e = mk(TK::Done);
    prog.exprs[e].value = ty;
    prog.exprs[e].flag = complete;
    out.push(at(path, e));
  }
  // S60, [except.ctor]/3 and its note (Env.knownVariants): the variant members of the class of `ci` that a non-delegating
  // constructor's initialization knows to be initialized, by their paths and types, given the members its mem-initializers
  // designate (`dk`, `dj`, `dn`: the member and, for one of an anonymous union member, its index there, else NONE): in a
  // union, the member designated, else the one with a default member initializer; for each anonymous union member `k` of a
  // class that is not a union, its member designated, else the one with a default member initializer; through an anonymous
  // union member, recursively, the member with a default member initializer. Never an anonymous union member itself.
  void knownDmi(const ClassInfo& u, const Path& path, Vec<Path>& ps, Vec<TypeId>& ts, u32 fuel) {
    if (fuel == 0) return;
    for (u32 j = 0; j < u.n; j++) {
      const MemberInfo m = mem(u, j);
      if (m.hasInit) {
        ps.push(path.with(j));
        ts.push(m.ty);
      } else if (m.anon) {
        if (const ClassInfo* a = clsOf(m.ty)) knownDmi(*a, path.with(j), ps, ts, fuel - 1);
      }
    }
  }
  void knownVariants(const ClassInfo& ci, const u32* dk, const u32* dj, u32 dn, Vec<Path>& ps, Vec<TypeId>& ts) {
    auto one = [&](u32 k, u32 j) {
      if (k >= ci.n) return;
      const MemberInfo m = mem(ci, k);
      if (j == NONE) {
        ps.push(Path().with(k));
        ts.push(m.ty);
        return;
      }
      const ClassInfo* u = clsOf(m.ty);
      if (!u || j >= u->n) return;
      ps.push(Path().with(k).with(j));
      ts.push(mem(*u, j).ty);
    };
    if (ci.isUnion) {
      if (dn > 0) one(dk[0], dj[0]);
      else knownDmi(ci, Path(), ps, ts, 100);
      return;
    }
    for (u32 k = 0; k < ci.n; k++) {
      const MemberInfo m = mem(ci, k);
      if (!m.anon) continue;
      u32 found = NONE;
      for (u32 i = 0; i < dn && found == NONE; i++)
        if (dk[i] == k) found = i;
      if (found != NONE && dj[found] != NONE) one(k, dj[found]);
      else if (const ClassInfo* a = clsOf(m.ty)) knownDmi(*a, Path().with(k), ps, ts, 100);
    }
  }
  // The same for the member `k` of the object of class `ci` at `path` (Env.memberDone): a base class
  // subobject destroyed as one if its class has a virtual base class; not for an anonymous union member, a
  // union's variant member or the place of a virtual base class.
  void memberDone(const ClassInfo& ci, const Path& path, u32 k, Vec<TInit>& out) {
    const MemberInfo m = mem(ci, k);
    if (m.anon || m.virt || ci.isUnion) return;
    bool viaVirtual = false;
    if (m.base) {
      const ClassInfo* b = classById(types[m.ty].cls);
      viaVirtual = b && b->vinitN > 0;
    }
    doneAt(path.with(k), m.ty, !viaVirtual, out);
  }
  // S60, [except.ctor]/3 (Env.anonDone): for the anonymous union member `k` of the object of class `ci` at `path` that
  // aggregate initialization initialized by out[from..], the variant member they initialize (the first member of a path
  // below the anonymous union member's), known to be initialized, if it has a destructor to run.
  void anonDone(const ClassInfo& ci, const Path& path, u32 k, Vec<TInit>& out, u32 from) {
    if (k >= ci.n) return;
    const MemberInfo m = mem(ci, k);
    if (!m.anon) return;
    const ClassInfo* u = clsOf(m.ty);
    if (!u) return;
    for (u32 i = from; i < out.n; i++) {
      const TInit& in = out[i];
      if (in.pathN <= path.n + 1) continue;
      bool prefix = prog.paths[in.pathFrom + path.n] == k;
      for (u32 q = 0; q < path.n && prefix; q++) prefix = prog.paths[in.pathFrom + q] == path.p[q];
      if (!prefix) continue;
      u32 j = prog.paths[in.pathFrom + path.n + 1];
      if (j < u->n) doneAt(path.with(k).with(j), mem(*u, j).ty, true, out);
      return;
    }
  }
  bool members(const ClassInfo& c, const Path& path, Vec<TInit>& out, bool copyList = false, bool sub = false) {
    // the implicitly defined default constructor is a member of its class; aggregate
    // initialization happens where it is ([dcl.init.aggr]/1, note)
    u32 savedAccess = access.n;
    if (!copyList) pushMemberCtx(c.id);
    bool good = membersIn(c, path, out, copyList, sub);
    access.n = savedAccess;
    return good;
  }
  bool membersIn(const ClassInfo& c, const Path& path, Vec<TInit>& out, bool copyList, bool sub = false) {
    // [class.base.init]/9: a variant member without a default member initializer is not
    // initialized; with `copyList`, a union whose members have none copy-initializes its first
    // from {} ([dcl.init.aggr]/6)
    if (c.isUnion) {
      for (u32 k = 0; k < c.n; k++)
        if (mem(c, k).hasInit) return memberDefault(c, path, k, out, copyList);
      return copyList && c.n > 0 ? memberDefault(c, path, 0, out, copyList) : true;
    }
    // a default constructor that is not trivial records the object's construction states (withStates
    // in Elab.lean); aggregate initialization from {} (`copyList`) runs no constructor
    bool states = !copyList && !c.trivialDefault;
    u32 from = out.n;
    for (u32 k = 0; k < c.n; k++) {
      dynStep(c, path, k, out, !sub);
      // [class.base.init]/15: a most derived object's virtual base class subobjects first
      if (k == 0 && !sub && !vbasesDefault(c, path, out)) return false;
      if (states) basesStep(c, path, k, out);
      if (!memberDefault(c, path, k, out, copyList)) return false;
      // [except.ctor]/3: each subobject, once initialized, is known to be initialized
      memberDone(c, path, k, out);
    }
    dynStep(c, path, c.n, out, !sub);
    if (states) {
      basesStep(c, path, c.n, out);
      startSteps(path, out, from);
      out.push(at(path, setState(CState::Constructed)));
    }
    return true;
  }
  // The paths, in a most derived object of class `d`, of the base class subobjects along the way `w` (`wn`
  // base-specifiers) of an inherited constructor: through a virtual base class to the most derived object's
  // subobject of it ([class.mi]/4). The last is that of the constructor's class. Mirrors Env.inheritPath.
  bool inheritPath(const ClassInfo& d, const u32* w, u32 wn, Vec<Path>& out) {
    const ClassInfo* x = &d;
    Path p;
    for (u32 i = 0; i < wn; i++) {
      if (w[i] >= x->nbases) return false;
      ClassId b = types[mem(*x, w[i]).ty].cls;
      Path q = x->isVirtualBase(w[i]) ? Path().with(vbaseIndex(d, b)) : p.with(w[i]);
      out.push(q);
      x = classById(b);
      if (!x) return false;
      p = q;
    }
    return true;
  }
  // The length of the longest chain of base classes below class `c` (Env.height).
  u32 height(ClassId c, u32 fuel = 1000) const {
    const ClassInfo* ci = fuel ? classById(c) : nullptr;
    if (!ci) return 0;
    u32 h = 0;
    for (u32 k = 0; k < ci->nbases; k++) {
      u32 b = height(types[mem(*ci, k).ty].cls, fuel - 1) + 1;
      if (b > h) h = b;
    }
    return h;
  }
  static bool samePath(const Path& a, const Path& b) {
    if (a.n != b.n) return false;
    for (u32 i = 0; i < a.n; i++)
      if (a.p[i] != b.p[i]) return false;
    return true;
  }
  // [class.inhctor.init]/1: the initializations of the object of class `c` at `path` in an object of class
  // `d`, as membersIn says with its construction states, except that the base class subobject at `tgt` is
  // initialized by `call` (TK::Inherited) and those at `ways` as this says of them; a most derived object's
  // virtual base class subobjects first, not a base class subobject's (`sub`). The defaulted default
  // constructors are not deleted for the parts they initialize so ([class.default.ctor]/2). Mirrors
  // inheritInits in Elab.lean.
  bool inheritInits(const ClassInfo& d, const ClassInfo& c, const Path& path, bool sub, const Vec<Path>& ways, const Path& tgt,
                    u32 call, Vec<TInit>& out, u32 fuel = 1000) {
    if (fuel == 0) return err("initializer nested too deeply");
    // the defaulted default constructor is a member of its class
    u32 savedAccess = access.n;
    pushMemberCtx(c.id);
    bool good = inheritIn(d, c, path, sub, ways, tgt, call, out, fuel);
    access.n = savedAccess;
    return good;
  }
  bool inheritIn(const ClassInfo& d, const ClassInfo& c, const Path& path, bool sub, const Vec<Path>& ways, const Path& tgt,
                 u32 call, Vec<TInit>& out, u32 fuel) {
    auto exempt = [&](const Path& q) {
      if (samePath(q, tgt)) return true;
      for (u32 i = 0; i < ways.n; i++)
        if (samePath(q, ways[i])) return true;
      return false;
    };
    bool blocked = c.dtorBlocked;
    for (u32 i = 0; i < c.blockedN && !blocked; i++) blocked = !exempt(path.with(blockedData[c.blockedFrom + i]));
    for (u32 i = 0; i < c.blockedVN && !blocked; i++) blocked = !exempt(Path().with(vbaseIndex(d, blockedVData[c.blockedVFrom + i])));
    if (blocked) {
      char m[300];
      snprintf(m, sizeof m,
               "the inherited constructor initializes the other parts of '%.*s' as its defaulted default constructor would, which is deleted for them ([class.inhctor.init]/1, [class.default.ctor]/2)",
               (int)c.name.n, c.name.p);
      return err(m);
    }
    // the subobject of class `b` at `p`: by the inherited constructor, as a base class subobject if `b` has
    // virtual base classes; on a way, as this says; otherwise as the defaulted default constructor would
    auto special = [&](ClassId b, const Path& p, bool& done) {
      done = true;
      const ClassInfo* bi = classById(b);
      if (!bi) return err("internal: the class of a base class subobject");
      if (samePath(p, tgt)) {
        out.push(at(p, bi->vinitN == 0 ? call : un(TK::AsBase, call)));
        return true;
      }
      bool on = false;
      for (u32 i = 0; i < ways.n && !on; i++) on = samePath(p, ways[i]);
      if (on) {
        const ClassInfo bc = *bi;
        return inheritInits(d, bc, p, true, ways, tgt, call, out, fuel - 1);
      }
      done = false;
      return true;
    };
    u32 from = out.n;
    for (u32 k = 0; k < c.n; k++) {
      dynStep(c, path, k, out, !sub);
      // [class.base.init]/15: a most derived object's virtual base class subobjects first
      if (k == 0 && !sub)
        for (u32 i = 0; i < c.vinitN; i++) {
          ClassId v = vinitData[c.vinitFrom + i];
          Path p = path.with(vbaseIndex(c, v));
          ClassId sb = subBase, sd = subDerived;
          subBase = v;
          subDerived = c.id;
          bool done;
          bool good = special(v, p, done) && (done || dmiInits(types.classT(v), p, out, false, true));
          subBase = sb;
          subDerived = sd;
          if (!good) return false;
          doneAt(p, types.classT(v), false, out);
        }
      basesStep(c, path, k, out);
      const MemberInfo m = mem(c, k);
      bool done = false;
      if (m.base && !m.virt) {
        ClassId sb = subBase, sd = subDerived;
        subBase = types[m.ty].cls;
        subDerived = c.id;
        bool good = special(types[m.ty].cls, path.with(k), done);
        subBase = sb;
        subDerived = sd;
        if (!good) return false;
      }
      if (!done && !memberDefault(c, path, k, out)) return false;
      // [except.ctor]/3: each subobject, once initialized, is known to be initialized
      memberDone(c, path, k, out);
    }
    dynStep(c, path, c.n, out, !sub);
    basesStep(c, path, c.n, out);
    startSteps(path, out, from);
    out.push(at(path, setState(CState::Constructed)));
    return true;
  }
  // [namespace.udecl]/2, /13: the constructors the class `classes[ix]` of the definition `d` inherits, at its
  // closing brace (`replan` false: appended to its constructors) or once its default member initializers are
  // elaborated (`replan`: their plans again), as inheritCtors in Elab.lean says.
  bool inheritCtors(const ClassDef& d, u32 ix, bool replan) {
    ClassInfo info = classes[ix];
    u32 ownN = 0;
    while (ownN < info.cN && !ctorAt(info, ownN).inh) ownN++;
    if (!replan && ctorInfos.n != info.cFrom + info.cN) return err("internal: the constructors of a class are not together");
    // the constructors of each nominated direct base class, without those that correspond to one of its own
    struct Raw { u32 c; ClassId origin; u32 waysFrom, waysN; };
    Vec<Raw> raw;
    Vec<u32> ws;   // the ways, each its length, then its base-specifiers
    for (u32 ui = 0; ui < d.inheritsN; ui++) {
      ClassId b = ast.inherits[d.inheritsFrom + ui].base;
      u32 j = NONE;
      for (u32 k = 0; k < d.nbases && j == NONE; k++)
        if (d.bases[k] == b) j = k;
      const ClassInfo* bi = classById(b);
      if (j == NONE || !bi) continue;
      for (u32 k = 0; k < bi->cN; k++) {
        const CtorInfo& c = ctorAt(*bi, k);
        bool hidden = false;
        for (u32 o = 0; o < ownN && !hidden; o++) {
          const CtorInfo& own = ctorAt(info, o);
          if (own.paramsN != c.paramsN) continue;
          bool same = true;
          for (u32 i = 0; i < c.paramsN && same; i++) same = ctorParam(own, i) == ctorParam(c, i);
          hidden = same;
        }
        if (hidden) continue;
        Raw r{bi->cFrom + k, c.inh ? c.origin : b, ws.n, 0};
        if (c.inh) {
          for (u32 w = 0, at0 = c.waysFrom; w < c.waysN; w++) {
            u32 len = wayData[at0];
            ws.push(len + 1);
            ws.push(j);
            for (u32 i = 0; i < len; i++) ws.push(wayData[at0 + 1 + i]);
            at0 += 1 + len;
            r.waysN++;
          }
        } else {
          ws.push(1);
          ws.push(j);
          r.waysN = 1;
        }
        raw.push(r);
      }
    }
    // T1 is reference-related to T2 ([dcl.init.ref]/4)
    View v(*this);
    auto refRel = [&](ClassId t1, ClassId t2) { return t1 == t2 || v.derived(t2, t1); };
    u32 g = 0;
    bool good = true;
    for (u32 ri = 0; ri < raw.n && good; ri++) {
      lookup::FunId fn = ctorInfos[raw[ri].c].fn;
      bool seen = false;
      for (u32 q = 0; q < ri && !seen; q++) seen = ctorInfos[raw[q].c].fn == fn;
      if (seen) continue;
      CtorInfo n = ctorInfos[raw[ri].c];
      ClassId origin = raw[ri].origin;
      n.inh = true;
      n.origin = origin;
      n.inlined = false;
      n.user = false;
      n.copy = false;
      n.move = false;
      n.defaulted = false;
      // every way it was inherited, each once
      n.waysFrom = wayData.n;
      n.waysN = 0;
      for (u32 q = ri; q < raw.n; q++) {
        if (!(ctorInfos[raw[q].c].fn == fn)) continue;
        for (u32 w = 0, at0 = raw[q].waysFrom; w < raw[q].waysN; w++) {
          u32 len = ws[at0];
          bool dup = false;
          for (u32 e = 0, at1 = n.waysFrom; e < n.waysN && !dup; e++) {
            u32 l1 = wayData[at1];
            bool same = l1 == len;
            for (u32 i = 0; i < len && same; i++) same = wayData[at1 + 1 + i] == ws[at0 + 1 + i];
            dup = same;
            at1 += 1 + l1;
          }
          if (!dup) {
            for (u32 i = 0; i <= len; i++) wayData.push(ws[at0 + i]);
            n.waysN++;
          }
          at0 += 1 + len;
        }
      }
      // its base class subobjects (/2) and the subobjects along its ways
      Vec<Path> subs, mids;
      bool pathsOk = true;
      for (u32 w = 0, at0 = n.waysFrom; w < n.waysN; w++) {
        u32 len = wayData[at0];
        Vec<Path> ps;
        if (inheritPath(info, wayData.p + at0 + 1, len, ps) && ps.n > 0) {
          bool dup = false;
          for (u32 i = 0; i < subs.n && !dup; i++) dup = samePath(subs[i], ps[ps.n - 1]);
          if (!dup) subs.push(ps[ps.n - 1]);
          for (u32 i = 0; i + 1 < ps.n; i++) {
            bool d2 = false;
            for (u32 e = 0; e < mids.n && !d2; e++) d2 = samePath(mids[e], ps[i]);
            if (!d2) mids.push(ps[i]);
          }
        } else {
          pathsOk = false;
        }
        free(ps.p);
        at0 += 1 + len;
      }
      (void)pathsOk;
      n.subsN = subs.n;
      // [over.match.funcs.general]/9: a first parameter of type reference to cv P, C reference-related to P
      // and P to the class
      n.exclSingle = false;
      if (n.paramsN > 0) {
        const Type& pt = types[ctorParam(n, 0)];
        if (pt.kind == TyKind::Ref && types[pt.inner].kind == TyKind::Class) {
          ClassId p = types[pt.inner].cls;
          n.exclSingle = refRel(origin, p) && refRel(p, d.id);
        }
      }
      // its class for [over.match.best.general]/2
      Vec<ClassId> cl;
      v.closure(origin, cl);
      n.tieFrom = tieBases.n;
      for (u32 i = 0; i < cl.n; i++)
        if (!(cl[i] == origin)) tieBases.push(cl[i]);
      n.tieN = tieBases.n - n.tieFrom;
      free(cl.p);
      n.height = height(origin);
      // its plan
      n.planOk = false;
      n.msgFrom = msgData.n;
      if (subs.n == 1) {
        u32 call = mk(TK::Inherited);
        prog.exprs[call].cls = origin;
        prog.exprs[call].fn = fn;
        Vec<TInit> full, sub;
        Diag dd;
        bool ok = attempt([&] { return inheritInits(info, info, Path(), false, mids, subs[0], call, full); }, dd) &&
                  attempt([&] { return inheritInits(info, info, Path(), true, mids, subs[0], call, sub); }, dd);
        if (ok) {
          n.planOk = true;
          n.omits = subs[0].n > 0 && subs[0].p[0] >= info.n;
          n.fullFrom = prog.inits.n;
          n.fullN = full.n;
          for (u32 i = 0; i < full.n; i++) prog.inits.push(full[i]);
          n.subFrom = prog.inits.n;
          n.subN = sub.n;
          for (u32 i = 0; i < sub.n; i++) prog.inits.push(sub[i]);
        } else {
          // without the line of its message
          const char* msg = dd.msg;
          const char* colon = nullptr;
          for (const char* q = msg; *q && !colon; q++)
            if (q[0] == ':' && q[1] == ' ') colon = q;
          if (colon) msg = colon + 2;
          for (const char* q = msg; *q; q++) msgData.push(*q);
          msgData.push(0);
        }
        free(full.p);
        free(sub.p);
      } else {
        const ClassInfo* oc = classById(origin);
        char m[300];
        snprintf(m, sizeof m, "the constructor of '%.*s' is inherited from several base class subobjects of that class ([class.inhctor.init]/2)",
                 oc ? (int)oc->name.n : 0, oc ? oc->name.p : "");
        for (const char* q = m; *q; q++) msgData.push(*q);
        msgData.push(0);
      }
      free(subs.p);
      free(mids.p);
      if (replan) ctorInfos[info.cFrom + ownN + g] = n;
      else ctorInfos.push(n);
      g++;
    }
    free(raw.p);
    free(ws.p);
    if (!good) return false;
    ClassInfo& ci = classes[ix];
    ci.cN = ownN + g;
    // where the class has no default constructor of its own, an inherited one is its default constructor
    bool ownDefault = false;
    for (u32 o = 0; o < ownN; o++) ownDefault |= ctorAt(ci, o).paramsN == 0;
    if (!ownDefault) {
      u32 zero = 0, k0 = 0;
      for (u32 k = ownN; k < ci.cN; k++)
        if (ctorAt(ci, k).paramsN == 0) {
          zero++;
          k0 = k;
        }
      if (zero > 0) {
        bool deleted = zero > 1 || ctorAt(ci, k0).deleted || !ctorAt(ci, k0).planOk;
        ci.userDefault = true;
        ci.trivialDefault = false;
        ci.defaultDeleted = deleted;
        ci.emptyListOk = !deleted;
      }
    }
    return true;
  }
  // The default constructor of a class: the one constructor without parameters, which must not
  // be deleted ([dcl.fct.def.delete]/2) and must be accessible ([class.access.general]/1).
  bool defaultCtor(const ClassInfo& c, u32& k) {
    u32 count = 0;
    for (u32 i = 0; i < c.cN; i++)
      if (ctorAt(c, i).paramsN == 0) { k = i; count++; }
    if (count == 0) return err("the class has no default constructor");
    if (count > 1) return err("the class has several default constructors");
    if (ctorAt(c, k).deleted)
      return err(withReason("the default constructor of the class is deleted", ctorAt(c, k).delHas, ctorAt(c, k).delFrom, ctorAt(c, k).delN));
    if (!ctorAccessOk(c, ctorAt(c, k)))
      return err(ctorAt(c, k).inh ? ctorAccessMessage(ctorAt(c, k)) : "the default constructor of the class is private or protected");
    return true;
  }
  // Member `k` of the object of class `ci` at `path`, without an initializer of its own: from
  // its default member initializer if it has one ([dcl.init.aggr]/6, [class.base.init]/9),
  // else as dmiInits says.
  bool memberDefault(const ClassInfo& ci, const Path& path, u32 k, Vec<TInit>& out, bool copyList = false) {
    const MemberInfo m = mem(ci, k);
    // the place of a virtual base class: the most derived object's constructor initializes it
    if (m.virt) return true;
    if (m.dmiTemp) return err("a default member initializer that binds a reference member to a temporary is used");
    if (!m.hasInit && m.base && !copyList) {
      // a constructor of the class initializes its base class subobject
      ClassId sb = subBase, sd = subDerived;
      subBase = types[m.ty].cls;
      subDerived = ci.id;
      bool good = dmiInits(m.ty, path.with(k), out, copyList, true);
      subBase = sb;
      subDerived = sd;
      return good;
    }
    if (!m.hasInit) return dmiInits(m.ty, path.with(k), out, copyList, m.base);
    // [class.mem.general]/12: the default member initializers of a class are not used before
    // the class has them all (policy for CWG 2335)
    if (!m.dmiDone) return err("a default member initializer is used before the end of its class");
    Path mp = path.with(k);
    // [intro.execution]/5: used by a constructor, a full-expression of its own; by aggregate initialization
    // (`copyList`), part of the enclosing one (fullExpr in Elab.lean)
    if (!copyList) out.push(at(path, mk(TK::FullStart)));
    for (u32 i = 0; i < m.dmiN; i++) {
      const TInit in = dmis[m.dmiFrom + i];
      const TExpr x = prog.exprs[in.e];
      u32 e = in.e;
      // S83: nor the marks beside the steps (TK::Uninit, TK::Padding)
      if (x.kind != TK::FullStart && x.kind != TK::FullEnd && x.kind != TK::Uninit && x.kind != TK::Padding) {
        Path base = x.kind == TK::InThis ? mp.then(prog.paths.p + x.argsFrom, x.argsN) : path;
        e = inThis(base, x.kind == TK::InThis ? x.a : in.e);
      }
      out.push(at(mp.then(prog.paths.p + in.pathFrom, in.pathN), e));
    }
    if (!copyList) out.push(at(path, mk(TK::FullEnd)));
    return true;
  }
  // The initializations of a mem-initializer from `from` in `out`, a full-expression ([intro.execution]/5):
  // marked as one when they are several steps, which a constructor would run each as one (fullSteps in
  // Elab.lean).
  void fullSteps(Vec<TInit>& out, u32 from) {
    if (out.n - from < 2) return;
    out.push(TInit{});
    for (u32 i = out.n - 1; i > from; i--) out[i] = out[i - 1];
    out[from] = at(Path(), mk(TK::FullStart));
    out.push(at(Path(), mk(TK::FullEnd)));
  }
  u32 inThis(const Path& path, u32 e) {
    u32 r = un(TK::InThis, e);
    if (path.overflow) pathOverflow = true;
    prog.exprs[r].argsFrom = prog.paths.n;
    prog.exprs[r].argsN = path.n;
    for (u32 i = 0; i < path.n; i++) prog.paths.push(path.p[i]);
    return r;
  }

  bool initScalar(TypeId ty, const Path& path, u32 e, bool direct, Vec<TInit>& out) {
    R r;
    u32 v;
    if (!exprFor(ty, e, r)) return false;   // S92, [over.over]/1
    // [dcl.init.list]/3: an enumeration with a fixed underlying type is direct-list-initialized
    // from one integer that converts to that type without narrowing
    const EnumInfo* en = enumOf(ty);
    R p = rvalue(r);
    if (en && direct && en->fixed && isIntTy(p.ty)) {
      if (narrowing(types.basic(en->underlying), r)) return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
      out.push(at(path, enumConv(*en, basicOf(p.ty), p.e)));
      return true;
    }
    if (!(direct ? convertDirect(ty, r, v) : convertTo(ty, r, v))) return false;
    // [dcl.init.list]/3; for an element of an aggregate see MODEL.md section 14
    if (narrowing(ty, r)) return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
    out.push(at(path, v));
    return true;
  }

  // [dcl.init.string]: successive characters initialize the elements; there shall not be
  // more initializers than elements (/2); the rest is zero (/3).
  bool initString(Basic b, u32 n, const Path& path, const lex::StrLit& s, Vec<TInit>& out) {
    if (s.units.n > n) return err("the string literal is longer than the array");
    Basic from = strKindBasic(s.kind);
    for (u32 i = 0; i < s.units.n; i++)
      out.push(at(path.with(i), intLit(b, convertBits(t, b, convertBits(t, from, s.units[i])))));
    return true;
  }

  const u32* kids(const Init& c) const { return ast.initKids.p + c.from; }
  bool isScalarTy(TypeId ty) const { return !isArray(ty) && !isClass(ty); }
  // A list of one clause that is an expression.
  bool singleExpr(const Init& in) const {
    return in.isList && in.n == 1 && !ast.inits[kids(in)[0]].isList && !ast.inits[kids(in)[0]].isDesig;
  }

  // The zero value of a scalar type ([dcl.init.general]/5).
  u32 zeroValue(TypeId ty) {
    const Type x = types[ty];
    if (x.kind == TyKind::Basic) {
      if (isFloating(x.basic)) {
        u32 e = mk(TK::FloatLit);
        prog.exprs[e].basic = x.basic;
        prog.exprs[e].value = 0;
        return e;
      }
      if (x.basic == Basic::NullptrT) return mk(TK::NullPtr);
      return intLit(x.basic, 0);
    }
    if (x.kind == TyKind::Enum) {
      const EnumInfo* i = enumOf(ty);
      return intLit(i ? i->underlying : Basic::Int, 0);
    }
    if (x.kind == TyKind::MemPtr) return memNull();
    return mk(TK::NullPtr);
  }
  // A prvalue of class type, zero-initialized, then given the values (by relative path).
  u32 build(TypeId ty, const TInit* inits, u32 n) {
    u32 e = mk(TK::Build);
    prog.exprs[e].value = ty;
    prog.exprs[e].argsFrom = prog.inits.n;
    prog.exprs[e].argsN = n;
    for (u32 i = 0; i < n; i++) prog.inits.push(inits[i]);
    return e;
  }

  // A braced-init-list argument, the list `list`, for a parameter of type `pt`.
  bool listArg(TypeId pt, u32 list, u32& out) {
    const Init& in = ast.inits[list];
    bool ref = types[pt].kind == TyKind::Ref;
    u32 unused;
    // [expr.call]/7: a parameter is destroyed in the context of the calling function ([class.dtor]/14)
    if (isClass(pt) && !dtorCheck(pt)) return false;
    if (!ref) return listValue(pt, list, false, out) && paramValue(pt, out);
    TypeId t = types[pt].inner;
    if (singleExpr(in)) {
      R r;
      if (!expr(ast.inits[kids(in)[0]].e, r)) return false;
      if (refRelated(t, r.ty)) {
        // [dcl.init.list]/3.9: a reference to a type reference-related to that of the one element
        // is initialized from it, without narrowing
        if (!bindRef(pt, r, RefUse::Argument, out, unused)) return false;
        const TExpr& o = prog.exprs[out];
        if (o.kind == TK::Addr && (prog.exprs[o.a].kind == TK::ConstObj || prog.exprs[o.a].kind == TK::Temp) && narrowing(t, r))
          return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
        return true;
      }
    }
    // [dcl.init.list]/3.10: a prvalue of the referenced type, copy-list-initialized (S90: for an rvalue reference to
    // non-const too, no const object)
    if (!types[pt].c && !types.isRvalueRef(pt)) return err("a reference to a non-const type cannot bind to a temporary");
    if (!dtorCheck(t)) return false;
    u32 v;
    if (!listValue(t, list, false, v)) return false;
    u32 tmp = tempOf(types[pt].c, t, v);
    out = un(TK::Addr, tmp);
    return true;
  }

  // An argument for a parameter of type `pt`, which it copy-initializes ([expr.call]/7).
  // A call of the function `name` that is not a member, with the arguments `argsFrom`..: overload
  // resolution ([over.call.func], [over.match.viable], [over.match.best]), then the conversion of
  // the arguments and the default arguments of the other parameters. Mirrors the call of a name in
  // elabExpr (Elab.lean).
  bool callFree(u32 ref, Str calleeName, u32 argsFrom, u32 m, R& out) {
    Vec<u32> cands;
    Vec<R> rs;
    Vec<u32> viable;
    Vec<overload::Ics> icss;
    auto done = [&](bool r) {
      free(cands.p);
      free(rs.p);
      free(viable.p);
      free(icss.p);
      return r;
    };
    const Ref& rf = ast.refs[ref];
    // the arguments are analyzed before the candidates are complete, which argument-dependent lookup
    // adds; with no function found by ordinary lookup, an argument that is ill-formed leaves the name
    // undeclared
    for (u32 i = 0; i < m; i++) {
      R r{};
      u32 a = ast.args[argsFrom + i];
      if (ast.exprs[a].kind != EKind::Braced && !exprArg(a, r)) {
        if (rf.n == 0) {
          diag.ok = true;
          err("the called function was not declared");
        }
        return done(false);
      }
      rs.push(r);
    }
    // [over.call.func]/3: the candidates are the functions lookup finds, those of namespace scopes
    // declared before the call ([basic.lookup.general]). [basic.lookup.argdep]/1: an unqualified-id
    // that is not parenthesized, whose ordinary lookup finds no declaration of a class member, of a
    // function at block scope or of anything other than a function (`bound`), also looks the name up
    // in the associated namespaces of the arguments' types, from the point of the call (/3, /4,
    // adl.h); those functions are candidates too
    Vec<u32> decls;
    for (u32 i = 0; i < rf.n; i++) decls.push(ast.ids[rf.from + i]);
    bool adlOn = !rf.qualified && !rf.paren && rf.naming.v == NONE;
    for (u32 i = 0; adlOn && i < rf.n; i++) adlOn = !inBlockScope(ast.ids[rf.from + i]);
    if (adlOn) {
      Vec<TypeId> argTys;
      for (u32 i = 0; i < m; i++)
        if (ast.exprs[ast.args[argsFrom + i]].kind != EKind::Braced) argTys.push(rs[i].ty);
      AdlTables tb(*this);
      Vec<lookup::ScopeId> nss;
      adl::namespaces(tb, types, argTys.p, argTys.n, nss);
      auto search = [&](lookup::ScopeId sc, Vec<u32>& acc) {
        lookup::Found f = lk->classifyAt(rf.point, nullptr, 0, lookup::Lookup::FnsIn, calleeName, ClassId{}, sc);
        lk->lookupSet(f, calleeName, acc);
      };
      adl::found(search, nss, decls);
      free(argTys.p);
      free(nss.p);
    }
    for (u32 i = 0; i < funs.n; i++)
      if (funAmong(i, decls)) cands.push(i);
    free(decls.p);
    if (cands.n == 0) return done(err("the called function was not declared"));
    // [over.match.viable]/2: as many parameters as arguments, or more with default arguments for
    // the rest; /4: an implicit conversion sequence for each argument
    for (u32 c = 0; c < cands.n; c++) {
      const FunSig& sig = funs[cands[c]];
      bool ok = sig.params.n >= m;
      for (u32 k = m; ok && k < sig.params.n; k++) ok = sig.defaults[k] != NONE;
      u32 from = icss.n;
      for (u32 i = 0; ok && i < m; i++) {
        TypeId pt = sig.params[i];
        u32 a = ast.args[argsFrom + i];
        overload::Ics ics;
        bool good = ast.exprs[a].kind == EKind::Braced ? icsList(pt, ast.exprs[a].a, ok, ics)
                    : types[pt].kind == TyKind::Ref    ? icsRef(types[pt].c, types[pt].inner, rs[i], ok, ics, types.isRvalueRef(pt))
                                                       : icsValue(pt, rs[i], nullptr, ok, ics);
        if (!good) return done(false);
        if (ok) icss.push(ics);
      }
      if (ok) viable.push(cands[c]);
      else icss.n = from;
    }
    // [over.match.best.general]/2, /3: the one viable function better than every other
    u32 w = overload::best(viable.n, [&](u32 i, u32 j) { return overload::betterFunction(types, icss.p + i * m, icss.p + j * m, m); });
    if (w == NONE) {
      if (viable.n > 0) return done(err("the call is ambiguous"));
      if (cands.n > 1) return done(err("no function of the name is viable for the arguments"));  // [over.match.viable]
      const FunSig& sig = funs[cands[0]];
      bool arity = m <= sig.params.n;
      for (u32 k = m; arity && k < sig.params.n; k++) arity = sig.defaults[k] != NONE;
      if (!arity) return done(err("wrong number of arguments"));
      // the conversion of an argument says why the one candidate is not viable
      for (u32 i = 0; i < m; i++) {
        u32 v;
        if (!arg(funs[cands[0]].params[i], ast.args[argsFrom + i], v)) return done(false);
      }
      return done(err("no implicit conversion sequence converts the arguments"));
    }
    u32 fi = viable[w];
    TypeId ret = funs[fi].ret;
    // [dcl.fct.def.delete]/2: the function selected is deleted (S86; in an unevaluated operand too, its note)
    if (funs[fi].deleted) {
      char dm[300];
      snprintf(dm, sizeof dm, "the function '%.*s' is deleted", (int)funs[fi].name.n, funs[fi].name.p);
      return done(err(withReason(dm, funs[fi].delHas, funs[fi].delFrom, funs[fi].delN)));
    }
    // [basic.start.main]/3: main is not named by an expression, a call included (S92; Env.notMain)
    if (isMain(funs[fi].fn)) return done(err(kMainNamed));
    // [expr.call]/15: a prvalue result has a complete type
    if (isClass(ret) && !complete(ret)) return done(err("the function returns an incomplete class type"));
    // [expr.call]/7: no parameter of abstract class type; [basic.lval]/9: nor a prvalue result
    for (u32 i = 0; i < funs[fi].params.n; i++)
      if (isAbstract(funs[fi].params[i])) return done(err("a function is called with a parameter of abstract class type"));
    if (!prvalueOk(ret)) return done(false);
    // [expr.call]/7: each parameter is copy-initialized with its argument, the parameters for which
    // there is none with their default arguments ([dcl.fct.default]/1, /9)
    Vec<u32> vs;
    for (u32 i = 0; i < m; i++) {
      u32 v;
      if (!arg(funs[fi].params[i], ast.args[argsFrom + i], v)) {
        free(vs.p);
        return done(false);
      }
      vs.push(v);
    }
    for (u32 k = m; k < funs[fi].params.n; k++) vs.push(funs[fi].defaults[k]);
    u32 e = mk(TK::Call);
    prog.exprs[e].fn = funs[fi].fn;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = vs.n;
    for (u32 i = 0; i < vs.n; i++) prog.args.push(vs[i]);
    free(vs.p);
    // [expr.call]/15: a call is an lvalue if the result type is an lvalue reference
    out = callResult(types, ret, funs[fi].retConst, e, types[ret].kind == TyKind::Ref ? un(TK::RefGlv, e) : NONE);
    return done(true);
  }

  // S62: whether `sig` has the parameter-type-list of operator new(std::size_t, void*) (placementParams in Elab.lean).
  bool placementParams(const FunSig& sig) const {
    return sig.params.n == 2 && types.isBasic(sig.params[0], Basic::ULong) && types[sig.params[1]].kind == TyKind::Ptr &&
           !types[sig.params[1]].c && types.isBasic(types[sig.params[1]].inner, Basic::Void);
  }
  // S62: the functions a search for `name` in the global scope finds at `point` (Env.globalFns: [expr.new]/13, /28).
  void globalFns(u32 point, Str name, Vec<u32>& out) {
    Vec<u32> decls;
    if (lk) {
      lookup::Found f = lk->classifyAt(point, nullptr, 0, lookup::Lookup::FnsIn, name, ClassId{}, lookup::ScopeId{0});
      lk->lookupSet(f, name, decls);
    }
    for (u32 i = 0; i < funs.n; i++)
      if (funAmong(i, decls)) out.push(i);
    free(decls.p);
  }
  // S65 (Env.selectAlloc): [expr.new]/20's overload resolution among the allocation functions `cands` (indices in `funs`)
  // for the argument list `as`; the selected one's index in `w`, or false with the reference's message.
  // S78 (Env.allocResolve): `found` false where no function is viable (no error), an error where the call is ambiguous.
  bool allocResolve(const Vec<u32>& cands, const Vec<R>& as, u32& w, bool& found) {
    u32 n = as.n;
    Vec<u32> viable;
    Vec<overload::Ics> icss;
    found = false;
    auto done = [&](bool v) {
      free(viable.p);
      free(icss.p);
      return v;
    };
    for (u32 c = 0; c < cands.n; c++) {
      const FunSig& sig = funs[cands[c]];
      bool ok = sig.params.n == n;
      u32 from = icss.n;
      for (u32 i = 0; ok && i < n; i++) {
        TypeId pt = sig.params[i];
        overload::Ics ics;
        bool good = types[pt].kind == TyKind::Ref ? icsRef(types[pt].c, types[pt].inner, as[i], ok, ics, types.isRvalueRef(pt))
                                                  : icsValue(pt, as[i], nullptr, ok, ics);
        if (!good) return done(false);
        if (ok) icss.push(ics);
      }
      if (ok) viable.push(cands[c]);
      else icss.n = from;
    }
    if (viable.n == 0) return done(true);
    u32 b = overload::best(viable.n, [&](u32 i, u32 j) { return overload::betterFunction(types, icss.p + i * n, icss.p + j * n, n); });
    if (b == NONE) return done(err("the call of the allocation function of the new-expression is ambiguous ([expr.new]/20, [over.match.best.general]/3)"));
    w = viable[b];
    found = true;
    return done(true);
  }
  bool selectAlloc(const Vec<u32>& cands, const Vec<R>& as, u32& w) {
    bool found;
    if (!allocResolve(cands, as, w, found)) return false;
    if (!found) return err("no allocation function is viable for the arguments of the new-expression ([expr.new]/20, [over.match.viable])");
    return true;
  }
  // S78 (alignValTy): the type std::align_val_t among the candidates' parameter types, NONE without <new>.
  TypeId alignValTy(const Vec<u32>& cands) const {
    for (u32 c = 0; c < cands.n; c++)
      for (u32 i = 0; i < funs[cands[c]].params.n; i++)
        if (types[funs[cands[c]].params[i]].kind == TyKind::Enum) return funs[cands[c]].params[i];
    return NONE;
  }
  // S78 (Env.selectAllocNew): [expr.new]/20's two argument lists: `as` holds the size then the new-placement's arguments; for
  // `ext` (new-extended alignment) the alignment argument `al` (synthesized, alignArgLit) after the size first, removed if no
  // function matches; otherwise added after the size for the second resolution. `synth`: the selected function's second
  // argument is the alignment argument.
  bool selectAllocNew(const Vec<u32>& cands, const Vec<R>& as, u64 al, bool ext, u32& w, bool& synth) {
    TypeId at = alignValTy(cands);
    Vec<R> withAl;
    auto makeWithAl = [&] {
      withAl.push(as[0]);
      R a = prInt(Basic::ULong, intLit(Basic::ULong, al));
      a.ty = at;
      withAl.push(a);
      for (u32 i = 1; i < as.n; i++) withAl.push(as[i]);
    };
    auto done = [&](bool v) {
      free(withAl.p);
      return v;
    };
    bool found;
    if (ext && at != NONE) makeWithAl();
    if (!allocResolve(cands, ext && at != NONE ? withAl : as, w, found)) return done(false);
    if (found) {
      synth = ext && at != NONE;
      return done(true);
    }
    if (!ext && at != NONE) makeWithAl();
    if (!allocResolve(cands, !ext && at != NONE ? withAl : as, w, found)) return done(false);
    if (found) {
      synth = !ext && at != NONE;
      return done(true);
    }
    return done(err("no allocation function is viable for the arguments of the new-expression ([expr.new]/20, [over.match.viable])"));
  }
  // S65 (replaceableForm): which of <new>'s replaceable allocating forms with parameters after the size `sig` is: bit 1 the
  // alignment parameter (std::align_val_t), bit 2 the `const std::nothrow_t&` one; 0 for any other.
  int replaceableForm(const FunSig& sig) const {
    if (sig.params.n < 2 || sig.params.n > 3 || !types.isBasic(sig.params[0], Basic::ULong)) return 0;
    auto isAlign = [&](TypeId t) { return types[t].kind == TyKind::Enum; };
    auto isNothrow = [&](TypeId t) { return types[t].kind == TyKind::Ref && types[t].c && types[types[t].inner].kind == TyKind::Class; };
    if (sig.params.n == 2) return isAlign(sig.params[1]) ? 1 : isNothrow(sig.params[1]) ? 2 : 0;
    return isAlign(sig.params[1]) && isNothrow(sig.params[2]) ? 3 : 0;
  }
  // S65 (Env.placementDealloc): /30's matching deallocation function named `name` of a placement allocation function `sig`:
  // the one whose parameter-type-list after its first is the allocation function's, NONE unless exactly one remains.
  u32 placementDealloc(u32 point, Str name, const FunSig& sig) {
    Vec<u32> dels;
    globalFns(point, name, dels);
    u32 dealloc = NONE, matching = 0;
    for (u32 i = 0; i < dels.n; i++) {
      const FunSig& d = funs[dels[i]];
      bool same = d.params.n == sig.params.n;
      for (u32 k = 1; same && k < d.params.n; k++) same = d.params[k] == sig.params[k];
      if (same) { matching++; dealloc = d.fn.v; }
    }
    free(dels.p);
    return matching == 1 ? dealloc : NONE;
  }
  // S62: a parameter type of a global allocation or deallocation function, as [new.syn] writes it (allocParamName).
  const char* allocParamName(TypeId t) const {
    const Type& T = types[t];
    if (types.isBasic(t, Basic::ULong)) return "std::size_t";
    if (T.kind == TyKind::Ptr && !T.c && types.isBasic(T.inner, Basic::Void)) return "void*";
    if (T.kind == TyKind::Enum) return "std::align_val_t";
    if (T.kind == TyKind::Ref && T.c && types[T.inner].kind == TyKind::Class) return "const std::nothrow_t&";
    return "?";
  }
  // S62: the new-expression `x` ([expr.new]; the case `.newE` of elabExprCore in Elab.lean).
  // [expr.new]/24: the initialization of the object a new-expression creates (Elab.lean's newInits): default-initialization
  // without a new-initializer, else direct-initialization by it.
  bool newInitsOf(const Expr& x, TypeId ty, bool& zero, Vec<TInit>& v) {
    if (x.b == NONE) {
      if (defaultDeleted(ty)) return errDefault("the default constructor of the allocated type of the new-expression is deleted ([dcl.init.general]/7, [class.default.ctor]/2)", ty);
      if (x.tyConst && !constDefault(ty))
        return err("a new-expression default-initializes a const object whose type is not const-default-constructible ([dcl.init.general]/7)");
      return dmiInits(ty, Path(), v);
    }
    if (x.newParen && ast.inits[x.b].n == 0) {
      // [dcl.init.general]/16.4: `()`, value-initialization
      R r;
      if (!valueInitOf(ty, r)) return false;
      v.push(at(Path(), r.e));
      return true;
    }
    if (x.newParen) return parenInit(ty, x.b, zero, v);
    return initFor(ty, x.b, true, zero, v);
  }
  // S78 (Env.usualDeallocWith): [expr.delete]/9's selection among the usual deallocation functions named `name` the global
  // search finds at `point` for the alignment argument `al` (0: none, the type without new-extended alignment) and `sized`: the
  // one with a std::align_val_t parameter iff `al`, with a std::size_t one iff `sized`; its FunId (NONE: an implicit
  // declaration) and the alignment passed.
  Dealloc usualDeallocWith(u32 point, Str name, u64 al, bool sized) {
    Vec<u32> dels;
    globalFns(point, name, dels);
    Dealloc r{NONE, al};
    for (u32 i = 0; i < dels.n && r.fn == NONE; i++) {
      const FunSig& d = funs[dels[i]];
      if (d.params.n < 1 || types[d.params[0]].kind != TyKind::Ptr || types[d.params[0]].c ||
          !types.isBasic(types[d.params[0]].inner, Basic::Void))
        continue;
      bool hasAl = false, hasSz = false;
      for (u32 k = 1; k < d.params.n; k++) {
        if (types[d.params[k]].kind == TyKind::Enum) hasAl = true;
        if (types.isBasic(d.params[k], Basic::ULong)) hasSz = true;
      }
      if (hasAl == (al != 0) && hasSz == sized && d.params.n == 1 + (al != 0) + (sized ? 1 : 0)) r.fn = d.fn.v;
    }
    free(dels.p);
    return r;
  }
  // S78 (alignArg): the alignment argument of [expr.new]/20 and [expr.delete]/10 for a type of alignment `a`: `a` if it is a
  // new-extended alignment ([basic.align]/3: beyond the policy's default new alignment, 16), else 0 (none).
  static u64 alignArg(u64 a) { return a > 16 ? a : 0; }
  // S63: the deallocation function [expr.delete]/8, /9 select for an object of complete type `t` (Env.usualDealloc): operator
  // delete(void*, std::size_t), S78: or for new-extended alignment operator delete(void*, std::size_t, std::align_val_t).
  Dealloc usualDealloc(u32 point, TypeId t) { return usualDeallocWith(point, Str("operator delete"), alignArg(alignOf(t)), true); }
  // S63: a new-expression that is not a placement new-expression, whose allocation function `alloc` is operator
  // new(std::size_t) (NONE: its implicit declaration), creating one object with dynamic storage duration (Elab.lean's `newObj`).
  // S78: the deallocation function of the exception path `d` (usualDealloc, or for a nothrow form the matching placement one
  // with no alignment, `placed`); its alignment in bits 1 to 31 of `value2`.
  bool newObj(const Expr& x, TypeId ty, lookup::FunId alloc, R& out, u32 al = NONE, u32 nt = NONE, bool placed = false,
              u32 placedDealloc = NONE) {
    bool zero = false;
    Vec<TInit> v;
    if (!newInitsOf(x, ty, zero, v)) {
      free(v.p);
      return false;
    }
    u32 from = prog.inits.n, cnt = v.n;
    for (u32 i = 0; i < v.n; i++) prog.inits.push(v[i]);
    free(v.p);
    declSteps(from, cnt);
    u32 e = mk(TK::NewObj);
    prog.exprs[e].value = ty;
    prog.exprs[e].flag = x.tyConst;
    // S65: the argument of `const std::nothrow_t&` in `a`, the alignment argument in `c` (operands for the walkers)
    prog.exprs[e].a = nt;
    prog.exprs[e].c = al;
    Dealloc d = placed ? Dealloc{placedDealloc, 0} : usualDealloc(x.newPoint, ty);
    prog.exprs[e].value2 = (static_cast<u64>(d.fn) << 32) | (d.align << 1) | (zero ? 1u : 0u);
    prog.exprs[e].argsFrom = from;
    prog.exprs[e].argsN = cnt;
    prog.exprs[e].fn = alloc;
    out = R{e, types.ptr(x.tyConst, ty), false, false, false};
    return true;
  }
  // S63: a single-object delete expression ([expr.delete]; Elab.lean's `.deleteE`).
  bool deleteExpr(const Expr& x, R& out) {
    if (x.newArr) return deleteArrayExpr(x, out);
    R r;
    if (!expr(x.a, r)) return false;
    if (isClass(r.ty))
      return err("the operand of a delete-expression of class type is contextually implicitly converted to a pointer to object type ([expr.delete]/1, [conv.general]/5), and the class has no conversion function");
    R p = types[r.ty].kind == TyKind::Func ? r : rvalue(r);
    const char* notObjPtr = "the operand of a delete-expression shall be a prvalue of pointer to object type ([expr.delete]/1)";
    char msg[300];
    if (types[p.ty].kind != TyKind::Ptr) {
      snprintf(msg, sizeof msg, "%s, and its type is no pointer type", notObjPtr);
      return err(msg);
    }
    TypeId t = types[p.ty].inner;
    if (types.isBasic(t, Basic::Void)) {
      snprintf(msg, sizeof msg, "%s, and void is no object type ([basic.types.general]/8)", notObjPtr);
      return err(msg);
    }
    if (types[t].kind == TyKind::Func) {
      snprintf(msg, sizeof msg, "%s, and a pointer to function is none", notObjPtr);
      return err(msg);
    }
    if (isArray(t)) return err("a delete-expression whose operand is a pointer to an array type is not in the reference yet");
    // /4
    if (!complete(t)) return err("the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)");
    u32 e = un(TK::DeleteObj, p.e);
    prog.exprs[e].value = t;
    // S78: /9's selection for the static type (usualDealloc), its alignment in the upper half of `value2`; for a class with a
    // virtual destructor the machine takes the dynamic type's (Program::vdeallocs, Elab.lean's comment)
    Dealloc d = usualDealloc(x.newPoint, t);
    prog.exprs[e].value2 = d.fn | (d.align << 32);
    prog.exprs[e].flag = false;
    if (isClass(t)) {
      // /5: the destructor potentially invoked ([class.dtor]/14), virtual for a virtual destructor
      ClassId id = types[t].cls;
      const ClassInfo* ci = classById(id);
      if (!ci) return err("the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)");
      if (ci->dtorDeleted)
        return err(withReason("the destructor the delete-expression invokes is deleted ([expr.delete]/5, [class.dtor]/14, [dcl.fct.def.delete]/2)", ci->dtorDelHas, ci->dtorDelFrom, ci->dtorDelN));
      if (!specialOk(id, ci->dtorAccess))
        return err("the destructor the delete-expression invokes is not accessible from the point where it appears ([expr.delete]/5, [class.dtor]/14, [class.access.base]/5)");
      prog.exprs[e].flag = true;
      prog.exprs[e].cls = id;
      prog.exprs[e].fn = ci->dtor;
      if (ci->dtorVirtual) {
        prog.exprs[e].vcall = 1;
        prog.exprs[e].vcls = id;
      }
    }
    out = R{e, types.basic(Basic::Void), false, false, false};
    return true;
  }
  // S64: the element type of an array delete expression's static type without its cv-qualifiers (unqualElem in Elab.lean).
  TypeId unqualElem(TypeId t) {
    if (types[t].kind != TyKind::Array) return t;
    return types.array(false, unqualElem(types[t].inner), types[t].bound);
  }
  // S64: the deallocation function [expr.delete]/8, /9 select for an array delete expression of elements of type `t`, and for
  // an array new-expression's exception path (Env.usualDeallocArray): the sized one for a class with a non-trivial destructor
  // or an array of one, otherwise the unsized one, the policy's choice of the unspecified case (DESIGN.md component 1); S78:
  // with a std::align_val_t parameter for elements with new-extended alignment.
  Dealloc usualDeallocArray(u32 point, TypeId t) {
    const ClassInfo* ci = clsOf(scalarOf(t));
    bool sized = isClass(scalarOf(t)) && ci && !ci->trivialDtor;
    return usualDeallocWith(point, Str("operator delete[]"), alignArg(alignOf(t)), sized);
  }
  // S64: the initialization of an element the new-initializer provides no initializer for (newRestInits in Elab.lean):
  // /9's hypothetical element, copy-initialized from {} for a braced-init-list, default-initialized without a new-initializer,
  // value-initialized for `()`, then known to be initialized.
  bool newRestInits(const Expr& x, TypeId t, bool& zero, Vec<TInit>& v) {
    zero = false;
    if (x.b != NONE) {
      if (x.newParen) {
        if (isArray(t)) return err("a value-initialized array new-expression of an array of arrays is not in the reference yet");
        if (!newInitsOf(x, t, zero, v)) return false;
      } else if (emptyListOk(t)) {
        // S65: not zero-initialized where a user-provided constructor initializes it or its subobjects (zeroSplit)
        zero = true;
        if (!dmiInits(t, Path(), v, true)) return false;
        if (wholeIn(v, 0, 0)) zero = false;
        zeroSplit(t, zero, v);
      } else
        return err("an element of the array the new-expression creates that its new-initializer provides no initializer for, or the hypothetical element of /9, cannot be copy-initialized from an empty initializer list ([expr.new]/9, [dcl.init.aggr]/6.2)");
    } else if (!newInitsOf(x, t, zero, v))
      return false;
    doneAt(Path(), t, true, v);
    return true;
  }
  // S64: an array new-expression ([expr.new]/11; the case `.newArr` of elabExprCore in Elab.lean).
  bool newArrayExpr(const Expr& x, R& out) {
    TypeId t = x.ty;
    if (!checkTy(t)) return false;
    const Type& T = types[t];
    if (types.isBasic(t, Basic::Void))
      return err("the allocated type of a new-expression shall be a complete object type, and void is none ([expr.new]/1, [basic.types.general]/5)");
    if (T.kind == TyKind::Ref)
      return err("the allocated type of a new-expression shall be a complete object type: references are not objects, and cannot be created by new-expressions ([expr.new]/1 and its note)");
    if (T.kind == TyKind::Func)
      return err("the allocated type of a new-expression shall be a complete object type, and a function type is none ([expr.new]/1)");
    if (!complete(t)) return err("the allocated type of a new-expression shall be a complete object type, and it is incomplete ([expr.new]/1)");
    if (isAbstract(t)) return err("the allocated type of a new-expression shall not be an abstract class type ([expr.new]/1, [class.abstract]/3)");
    if (unevaluated) return err("an array new-expression in an unevaluated operand is not in the reference yet");
    // S78: /20 for elements with new-extended alignment, as for a single object (selectAllocNew)
    u64 tyAlign = alignOf(t);
    bool ext = tyAlign > 16;
    // S65: a new-placement whose overload resolution selects one of <new>'s replaceable forms of operator new[] with an
    // alignment parameter, a `const std::nothrow_t&` one or both (replaceableForm); S66: or the non-allocating form operator
    // new[](std::size_t, void*), its placement argument copy-initialized to void* ([expr.call]/7, `placeArg`); every other
    // one an array placement new-expression that stops (Elab.lean's `placed`)
    int placedForm = 0;
    FunSig placedSig{};
    u32 placedArgs[2] = {NONE, NONE};
    u32 placeArg = NONE;
    bool placedSynth = false;
    if (x.newPlace) {
      auto stopPlaced = [&] { return err("an array placement new-expression is not in the reference yet"); };
      u32 m = x.argsN;
      for (u32 i = 0; i < m; i++)
        if (ast.exprs[ast.args[x.argsFrom + i]].kind == EKind::Braced) return stopPlaced();
      Vec<u32> pc;
      globalFns(x.newPoint, Str("operator new[]"), pc);
      if (pc.n == 0) { free(pc.p); return stopPlaced(); }
      Vec<R> as;
      as.push(prInt(Basic::ULong, intLit(Basic::ULong, 0)));
      for (u32 i = 0; i < m; i++) {
        R r;
        if (!expr(ast.args[x.argsFrom + i], r)) { free(as.p); free(pc.p); return false; }
        as.push(r);
      }
      u32 w;
      bool sel = selectAllocNew(pc, as, tyAlign, ext, w, placedSynth);
      free(as.p);
      free(pc.p);
      if (!sel) {
        diag.ok = true;
        return stopPlaced();
      }
      placedSig = funs[w];
      placedForm = replaceableForm(placedSig);
      if (!placedForm) {
        if (!placementParams(placedSig) || placedSynth || m != 1) return stopPlaced();
        if (!arg(placedSig.params[1], ast.args[x.argsFrom], placeArg)) return false;
      } else {
        u32 skip = placedSynth ? 2 : 1;
        for (u32 i = 0; i < m && i + skip < placedSig.params.n && i < 2; i++)
          if (!arg(placedSig.params[i + skip], ast.args[x.argsFrom + i], placedArgs[i])) return false;
      }
    }
    TypeId ut = unqualElem(t);
    // /26: the destructor of an array of objects of class type potentially invoked ([class.dtor]/14)
    if (isClass(scalarOf(t))) {
      ClassId id = types[scalarOf(t)].cls;
      if (const ClassInfo* ci = classById(id)) {
        if (ci->dtorDeleted)
          return err("an array new-expression creating an array of objects of class type potentially invokes the destructor ([expr.new]/26), which is deleted ([class.dtor]/14, [dcl.fct.def.delete]/2)");
        if (!specialOk(id, ci->dtorAccess))
          return err("an array new-expression creating an array of objects of class type potentially invokes the destructor ([expr.new]/26), which is not accessible from the point where it appears ([class.dtor]/14, [class.access.base]/5)");
      }
    }
    // the number of elements the new-initializer provides initializers for (/7, /8)
    u64 provided = 0;
    if (x.b != NONE) {
      const Init& in = ast.inits[x.b];
      if (x.newParen) {
        if (in.n != 0) return err("a parenthesized aggregate initialization is not in the reference yet");
      } else {
        const lex::StrLit* str = in.n == 1 ? strFor(t, kids(in)[0]) : nullptr;
        if (str) provided = str->units.n;
        else
          for (u32 i = 0; i < in.n; provided++) {
            u32 before = i;
            Vec<TInit> scratch;
            bool good = initElided(t, Path(), kids(in), in.n, i, scratch);
            free(scratch.p);
            if (!good) return false;
            if (i == before) break;
          }
      }
    }
    const u64 sizeLimit = 9223372036854775807ull;
    u64 elemSize = sizeOf(t);
    bool constant = false, boundSigned = false, isFloatBound = false;
    Basic floatBasic = Basic::Double;
    u64 n = 0;
    u32 dyn = NONE;
    if (x.c == NONE) {
      // /7: an array of unknown bound
      if (x.b == NONE) return err("the new-initializer of a new-expression whose type-id denotes an array of unknown bound shall not be omitted ([expr.new]/7)");
      // S65: `()` supplies no initial element, so n is 0 (Elab.lean's comment)
      constant = true;
      n = provided;
    } else {
      R r;
      if (!expr(x.c, r)) return false;
      r = rvalue(r);
      char msg[400];
      auto notConv = [&](const char* what) {
        snprintf(msg, sizeof msg, "the expression of a noptr-new-declarator is implicitly converted to std::size_t ([expr.new]/8), and %s does not implicitly convert to it", what);
        return err(msg);
      };
      const Type& B = types[r.ty];
      Basic bb = Basic::Int;
      if (B.kind == TyKind::Basic) {
        // S65: a floating-point type converts ([conv.fpint]/1), its value judged before the conversion (boundValueFloat)
        if (isFloating(B.basic)) {
          isFloatBound = true;
          floatBasic = B.basic;
        } else if (!isInteger(B.basic))
          return notConv("an expression of that type");
        bb = B.basic;
      } else if (B.kind == TyKind::Enum) {
        const EnumInfo* ei = enumInfo(B.enm);
        if (ei && ei->isScoped) return notConv("an expression of a scoped enumeration type");
        if (ei) bb = ei->underlying;
      } else if (B.kind == TyKind::Class) {
        return notConv("an expression of class type, whose class declares no conversion function,");
      } else
        return notConv("an expression of that type");
      // /8: a potentially evaluated core constant expression (Env.constValue)
      u64 v = 0;
      bool isConst = constEval(r.e, v);
      if (!isConst && x.newTypeIdForm) return err("internal: the bound of an array type-id");
      if (!isConst) {
        NotConst w = whyNot(r.e, 1000);
        const char* why = nullptr;
        if (machineCase(w)) {
          ConstResult cr;
          constCall(r.e, cr);
          if (cr.ok) {
            isConst = true;
            v = cr.v;
          } else if (notConstStops(cr.why))
            why = cr.msg[0] ? cr.msg : notConstMessage(cr.why);
        } else if (notConstStops(w))
          why = notConstMessage(w);
        if (why) {
          snprintf(msg, sizeof msg, "whether the bound of the array new-expression is a core constant expression is not in the reference yet: %s", why);
          return err(msg);
        }
      }
      boundSigned = !isFloatBound && isSignedBasic(this->t, bb);
      bool bigConst = false;
      if (isConst && isFloatBound) {
        // S65: a floating-point value judged before its conversion (FloatArith.boundValue)
        bool fneg, fbig;
        u64 mag;
        if (!boundValueFloat(formatOf(this->t, floatBasic), v, fneg, fbig, mag))
          return err("an array new-expression whose bound is a floating-point constant without a truncated value (a NaN, [conv.fpint]/1) is not in the reference yet");
        if (fneg)
          return err("the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: less than zero before its conversion to std::size_t ([expr.new]/8)");
        bigConst = fbig;
        v = mag;
      }
      if (isConst) {
        if (boundSigned && (v >> 63) != 0)
          return err("the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: less than zero before its conversion to std::size_t ([expr.new]/8)");
        if (bigConst) {
          char msg2[400];
          snprintf(msg2, sizeof msg2, "the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: the size of the allocated object would exceed the implementation-defined maximum of %llu bytes ([expr.new]/8, [implimits])", static_cast<unsigned long long>(sizeLimit));
          return err(msg2);
        }
        constant = true;
        n = v;
      } else {
        dyn = r.e;
        runtimeBoundSeen = true;
      }
    }
    if (constant) {
      unsigned __int128 size = static_cast<unsigned __int128>(n) * elemSize;
      if (size > sizeLimit) {
        char msg[400];
        snprintf(msg, sizeof msg, "the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: the size of the allocated object would exceed the implementation-defined maximum of %llu bytes ([expr.new]/8, [implimits])", static_cast<unsigned long long>(sizeLimit));
        return err(msg);
      }
      if (provided > n) {
        if (x.newTypeIdForm) return err("too many initializers for the array ([dcl.init.aggr]/15)");
        return err("the value of the expression of the noptr-new-declarator, a potentially evaluated core constant expression, is invalid: the new-initializer provides initializers for more array elements than there are ([expr.new]/8)");
      }
      if (x.newTypeIdForm && n <= 0xffffffffull && !checkTy(types.array(x.tyConst, t, static_cast<u32>(n)))) return false;
    }
    bool cq = x.tyConst || (types[t].kind == TyKind::Array && types[t].c);
    u64 k = constant ? (provided < n ? provided : n) : provided;
    bool zero = false, rz = false;
    Vec<TInit> v, rest;
    auto fail = [&] {
      free(v.p);
      free(rest.p);
      return false;
    };
    if (k > 0 && !newInitsOf(x, types.array(cq, t, static_cast<u32>(k)), zero, v)) return fail();
    bool needRest = constant ? n > k : true;
    if (needRest && !newRestInits(x, t, rz, rest)) return fail();
    // /20: operator new[] by overload resolution with the argument list (std::size_t); its implicit declaration if none
    Vec<u32> cands;
    globalFns(x.newPoint, Str("operator new[]"), cands);
    lookup::FunId alloc{NONE};
    // S78: for elements with new-extended alignment (std::size_t, std::align_val_t) first (selectAllocNew), the synthesized
    // alignment argument `synthAl`; without <new> the implicit declaration of operator new[](std::size_t, std::align_val_t)
    u32 synthAl = NONE;
    if (placedForm || placeArg != NONE) alloc = placedSig.fn;
    else if (cands.n == 0) {
      if (ext) synthAl = intLit(Basic::ULong, tyAlign);
    } else {
      Vec<R> as;
      as.push(prInt(Basic::ULong, intLit(Basic::ULong, 0)));
      u32 w;
      bool synth = false;
      bool good = selectAllocNew(cands, as, tyAlign, ext, w, synth);
      free(as.p);
      if (good) {
        const FunSig& sig = funs[w];
        if (sig.params.n == 1 && !synth && types.isBasic(sig.params[0], Basic::ULong)) alloc = sig.fn;
        else if (synth && replaceableForm(sig) == 1) {
          alloc = sig.fn;
          synthAl = intLit(Basic::ULong, tyAlign);
        } else {
          char msg[300];
          int k = snprintf(msg, sizeof msg, "an array new-expression whose selected allocation function is operator new[](");
          for (u32 i = 0; i < sig.params.n && k < (int)sizeof msg; i++)
            k += snprintf(msg + k, sizeof msg - k, "%s%s", i ? ", " : "", allocParamName(sig.params[i]));
          if (k < (int)sizeof msg) snprintf(msg + k, sizeof msg - k, ") is not in the reference yet");
          good = err(msg);
        }
      }
      if (!good) { free(cands.p); return fail(); }
    }
    free(cands.p);
    u32 from = prog.inits.n, cnt = v.n;
    for (u32 i = 0; i < v.n; i++) prog.inits.push(v[i]);
    declSteps(from, cnt);
    u32 rfrom = prog.inits.n, rcnt = rest.n;
    for (u32 i = 0; i < rest.n; i++) prog.inits.push(rest[i]);
    u32 rst = declUnconstructed(rfrom, rcnt);
    u32 restState = NONE;
    if (rst != NONE) {
      restState = prog.inits.n;
      prog.inits.push(at(Path(), rst));
    }
    free(v.p);
    free(rest.p);
    u32 e = mk(TK::NewArray);
    // S65: the argument of `const std::nothrow_t&` in `a`, the alignment argument in `c`; S66: the placement argument in
    // NewArr::place
    u32 al = placedSynth ? intLit(Basic::ULong, tyAlign) : (placedForm & 1) ? placedArgs[0] : synthAl;
    u32 nt = (placedForm & 2) ? placedArgs[x.argsN - 1] : NONE;
    prog.exprs[e].a = nt;
    prog.exprs[e].b = dyn;
    prog.exprs[e].c = al;
    prog.exprs[e].value = prog.newArrs.n;
    prog.exprs[e].value2 = (static_cast<u64>(rfrom) << 32) | rcnt;
    prog.exprs[e].argsFrom = from;
    prog.exprs[e].argsN = cnt;
    prog.exprs[e].fn = alloc;
    // /27, /29: S65: a nothrow form's matching placement deallocation function, the aligned one's [expr.delete]/9's; S66: the
    // non-allocating form's /30's, operator delete[](void*, void*)
    // S78: [expr.delete]/9's preference for elements with new-extended alignment (usualDeallocArray), its alignment in
    // NewArr::deallocAlign
    Dealloc dealloc = ((placedForm & 2) || placeArg != NONE) ? Dealloc{placementDealloc(x.newPoint, Str("operator delete[]"), placedSig), 0}
                                                             : usualDeallocArray(x.newPoint, ut);
    NewArr rec{t, cq, zero, rz, boundSigned, constant ? n : 0, k, dealloc.fn, restState};
    rec.deallocAlign = dealloc.align;
    rec.place = placeArg;
    rec.boundFloat = dyn != NONE && isFloatBound;
    rec.floatType = floatBasic;
    prog.newArrs.push(rec);
    out = R{e, types.ptr(cq, t), false, false, false};
    return true;
  }
  // S64: an array delete expression ([expr.delete]; the case `.deleteArr` in Elab.lean).
  bool deleteArrayExpr(const Expr& x, R& out) {
    R r;
    if (!expr(x.a, r)) return false;
    if (isClass(r.ty))
      return err("the operand of a delete-expression of class type is contextually implicitly converted to a pointer to object type ([expr.delete]/1, [conv.general]/5), and the class has no conversion function");
    R p = types[r.ty].kind == TyKind::Func ? r : rvalue(r);
    const char* notObjPtr = "the operand of a delete-expression shall be a prvalue of pointer to object type ([expr.delete]/1)";
    char msg[300];
    if (types[p.ty].kind != TyKind::Ptr) {
      snprintf(msg, sizeof msg, "%s, and its type is no pointer type", notObjPtr);
      return err(msg);
    }
    TypeId t = types[p.ty].inner;
    if (types.isBasic(t, Basic::Void)) {
      snprintf(msg, sizeof msg, "%s, and void is no object type ([basic.types.general]/8)", notObjPtr);
      return err(msg);
    }
    if (types[t].kind == TyKind::Func) {
      snprintf(msg, sizeof msg, "%s, and a pointer to function is none", notObjPtr);
      return err(msg);
    }
    // /4
    if (!complete(t)) return err("the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)");
    TypeId ut = unqualElem(t);
    u32 e = un(TK::DeleteArray, p.e);
    prog.exprs[e].value = ut;
    // S78: its alignment in the upper half of `value2`
    Dealloc d = usualDeallocArray(x.newPoint, ut);
    prog.exprs[e].value2 = d.fn | (d.align << 32);
    prog.exprs[e].flag = false;
    if (isClass(scalarOf(t))) {
      // /5: the destructor of each element potentially invoked ([class.dtor]/14); never a virtual call (/3)
      ClassId id = types[scalarOf(t)].cls;
      const ClassInfo* ci = classById(id);
      if (!ci) return err("the object being deleted has incomplete class type at the point of deletion ([expr.delete]/4)");
      if (ci->dtorDeleted)
        return err(withReason("the destructor the delete-expression invokes is deleted ([expr.delete]/5, [class.dtor]/14, [dcl.fct.def.delete]/2)", ci->dtorDelHas, ci->dtorDelFrom, ci->dtorDelN));
      if (!specialOk(id, ci->dtorAccess))
        return err("the destructor the delete-expression invokes is not accessible from the point where it appears ([expr.delete]/5, [class.dtor]/14, [class.access.base]/5)");
      prog.exprs[e].flag = true;
      prog.exprs[e].cls = id;
      prog.exprs[e].fn = ci->dtor;
    }
    out = R{e, types.basic(Basic::Void), false, false, false};
    return true;
  }
  // S67 (Elab.lean's `.call (.allocFn n point) args`): a function call whose postfix-expression `f` is the operator-function-id of
  // a global allocation or deallocation function ([over.call.func]/1, /3): overload resolution among <new>'s declarations the
  // global search finds at the point, or the implicit declarations of [basic.stc.dynamic.general]/2 (implicitAllocParams);
  // the non-allocating `operator new` forms stop ([intro.object]/16), the non-allocating `operator delete` forms are ordinary
  // calls of <new>'s definitions, the replaceable ones TK::AllocCall, performed by the machine.
  bool allocFnCall(const Expr& x, const Expr& f, R& out) {
    Str n = f.op;
    char msg[400];
    for (u32 i = 0; i < x.argsN; i++)
      if (ast.exprs[ast.args[x.argsFrom + i]].kind == EKind::Braced) {
        snprintf(msg, sizeof msg, "a braced-init-list as an argument of a call of '%.*s' is not in the reference yet", (int)n.n, n.p);
        return err(msg);
      }
    struct Cand { TypeId ps[4]; u32 n; lookup::FunId fn; };
    Vec<R> as;
    Vec<u32> found;
    Vec<Cand> cands;
    Vec<u32> viable;
    Vec<overload::Ics> icss;
    auto done = [&](bool v) {
      free(as.p);
      free(found.p);
      free(cands.p);
      free(viable.p);
      free(icss.p);
      return v;
    };
    for (u32 i = 0; i < x.argsN; i++) {
      R r;
      if (!expr(ast.args[x.argsFrom + i], r)) return done(false);
      as.push(r);
    }
    bool isNew = n == Str("operator new") || n == Str("operator new[]");
    bool isArr = n == Str("operator new[]") || n == Str("operator delete[]");
    TypeId sz = types.basic(Basic::ULong), vp = types.ptr(false, types.basic(Basic::Void));
    globalFns(f.newPoint, n, found);
    if (found.n == 0) {
      // the implicit declarations whose parameter types a program without <new> can name (implicitAllocParams)
      if (isNew) cands.push(Cand{{sz, 0, 0, 0}, 1, lookup::FunId{NONE}});
      else {
        cands.push(Cand{{vp, 0, 0, 0}, 1, lookup::FunId{NONE}});
        cands.push(Cand{{vp, sz, 0, 0}, 2, lookup::FunId{NONE}});
      }
    } else
      for (u32 i = 0; i < found.n; i++) {
        const FunSig& sig = funs[found[i]];
        if (sig.params.n > 4) continue;
        Cand c{{0, 0, 0, 0}, sig.params.n, sig.fn};
        for (u32 k = 0; k < sig.params.n; k++) c.ps[k] = sig.params[k];
        cands.push(c);
      }
    // Env.selectAllocFn: [over.match.viable]/2, /4, [over.match.best.general]/2, /3
    u32 m = as.n;
    for (u32 c = 0; c < cands.n; c++) {
      bool ok = cands[c].n == m;
      u32 from = icss.n;
      for (u32 i = 0; ok && i < m; i++) {
        TypeId pt = cands[c].ps[i];
        overload::Ics ics;
        bool good = types[pt].kind == TyKind::Ref ? icsRef(types[pt].c, types[pt].inner, as[i], ok, ics, types.isRvalueRef(pt))
                                                  : icsValue(pt, as[i], nullptr, ok, ics);
        if (!good) return done(false);
        if (ok) icss.push(ics);
      }
      if (ok) viable.push(c);
      else icss.n = from;
    }
    u32 b = overload::best(viable.n, [&](u32 i, u32 j) { return overload::betterFunction(types, icss.p + i * m, icss.p + j * m, m); });
    if (b == NONE) {
      if (viable.n == 0)
        snprintf(msg, sizeof msg, "no function named '%.*s' is viable for the arguments of the call ([over.match.viable], [over.call.func]/3; the global allocation and deallocation functions, [basic.stc.dynamic.general]/2, [new.syn])", (int)n.n, n.p);
      else snprintf(msg, sizeof msg, "the call of '%.*s' is ambiguous ([over.match.best.general]/3)", (int)n.n, n.p);
      return done(err(msg));
    }
    const Cand sel = cands[viable[b]];
    auto isVp = [&](TypeId t) {
      return types[t].kind == TyKind::Ptr && !types[t].c && types.isBasic(types[t].inner, Basic::Void);
    };
    // S70: the non-allocating forms ([new.delete.placement]/2, /5) are TK::AllocCall too, <new>'s constexpr definitions,
    // performed by the machine (Elab.lean's comment; before S70 a stop)
    // [expr.call]/7: each argument copy-initializes its parameter
    u32 es[4] = {NONE, NONE, NONE, NONE};
    for (u32 i = 0; i < m; i++)
      if (!arg(sel.ps[i], ast.args[x.argsFrom + i], es[i])) return done(false);
    // operator delete(void*, void*) and operator delete[](void*, void*): <new>'s definitions, called as any function
    if (!isNew && sel.n == 2 && isVp(sel.ps[0]) && isVp(sel.ps[1])) {
      if (sel.fn.v == NONE) return done(err("internal: a non-allocating deallocation function without a declaration"));
      u32 e = mk(TK::Call);
      prog.exprs[e].fn = sel.fn;
      prog.exprs[e].argsFrom = prog.args.n;
      prog.exprs[e].argsN = m;
      for (u32 i = 0; i < m; i++) prog.args.push(es[i]);
      out = R{e, types.basic(Basic::Void), false, false, false};
      return done(true);
    }
    // the replaceable ones ([new.delete.single], [new.delete.array]), performed by the machine
    u64 kinds = 0;
    for (u32 i = 0; i < m; i++) {
      TypeId pt = sel.ps[i];
      AllocParam k = types.isBasic(pt, Basic::ULong) ? AllocParam::Size
                     : isVp(pt)                       ? AllocParam::Ptr
                     : types[pt].kind == TyKind::Enum ? AllocParam::Align
                                                      : AllocParam::Nothrow;
      kinds |= static_cast<u64>(k) << (2 * i);
    }
    u32 e = mk(TK::AllocCall);
    prog.exprs[e].value = (isNew ? 1u : 0u) | (isArr ? 2u : 0u);
    prog.exprs[e].value2 = kinds;
    prog.exprs[e].fn = sel.fn;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = m;
    for (u32 i = 0; i < m; i++) prog.args.push(es[i]);
    out = R{e, isNew ? vp : types.basic(Basic::Void), false, false, false};
    return done(true);
  }

  bool newExpr(const Expr& x, R& out) {
    if (x.newArr) return newArrayExpr(x, out);
    TypeId ty = x.ty;
    if (!checkTy(ty)) return false;
    // [expr.new]/1: the allocated type (Env.allocatedTypeError)
    const Type& T = types[ty];
    if (types.isBasic(ty, Basic::Void))
      return err("the allocated type of a new-expression shall be a complete object type, and void is none ([expr.new]/1, [basic.types.general]/5)");
    if (T.kind == TyKind::Ref)
      return err("the allocated type of a new-expression shall be a complete object type: references are not objects, and cannot be created by new-expressions ([expr.new]/1 and its note)");
    if (T.kind == TyKind::Func)
      return err("the allocated type of a new-expression shall be a complete object type, and a function type is none ([expr.new]/1)");
    if (!complete(ty)) return err("the allocated type of a new-expression shall be a complete object type, and it is incomplete ([expr.new]/1)");
    if (isAbstract(ty)) return err("the allocated type of a new-expression shall not be an abstract class type ([expr.new]/1, [class.abstract]/3)");
    // /20: the argument list of the allocation function's call: the size, then the new-placement's initializer-clauses
    u32 m = x.newPlace ? x.argsN : 0;
    for (u32 i = 0; i < m; i++)
      if (ast.exprs[ast.args[x.argsFrom + i]].kind == EKind::Braced)
        return err("a braced-init-list in the new-placement of a new-expression is not in the reference yet");
    Vec<R> as;
    as.push(prInt(Basic::ULong, intLit(Basic::ULong, sizeOf(ty))));
    for (u32 i = 0; i < m; i++) {
      R r;
      if (!expr(ast.args[x.argsFrom + i], r)) { free(as.p); return false; }
      as.push(r);
    }
    // S78: /20: for a type with new-extended alignment ([basic.align]/3) its alignment, of type std::align_val_t, after the size
    // (selectAllocNew), synthesized as the literal of its value (alignArgLit)
    u64 tyAlign = alignOf(ty);
    bool ext = tyAlign > 16;
    Vec<u32> cands, viable;
    Vec<overload::Ics> icss;
    auto done = [&](bool v) {
      free(as.p);
      free(cands.p);
      free(viable.p);
      free(icss.p);
      return v;
    };
    // /13: searched for in the global scope; with none declared there, only the implicit declarations of
    // [basic.stc.dynamic.general]/2, which no placement argument fits (Elab.lean's comment)
    globalFns(x.newPoint, Str("operator new"), cands);
    if (cands.n == 0) {
      // S63: the implicit declaration of operator new(std::size_t) (Elab.lean's `newObj`); S78: or of operator
      // new(std::size_t, std::align_val_t) for new-extended alignment, with the synthesized alignment argument
      if (m == 0) return done(newObj(x, ty, lookup::FunId{NONE}, out, ext ? intLit(Basic::ULong, tyAlign) : NONE));
      return done(err("no allocation function is viable for the placement new-expression ([expr.new]/20, [over.match.viable]): the global allocation functions implicitly declared in every translation unit, operator new(std::size_t) and operator new(std::size_t, std::align_val_t) ([basic.stc.dynamic.general]/2), take no such placement arguments, and no other is declared before it (the non-allocating form operator new(std::size_t, void*) is declared by <new>, [new.syn])"));
    }
    u32 w;
    bool synth = false;
    if (!selectAllocNew(cands, as, tyAlign, ext, w, synth)) return done(false);
    const FunSig sig = funs[w];
    if (m == 0 && !synth && sig.params.n == 1 && types.isBasic(sig.params[0], Basic::ULong)) return done(newObj(x, ty, sig.fn, out));
    // S65: <new>'s other replaceable forms (Elab.lean's comment): the arguments copy-initialized to their parameters, the
    // matching placement deallocation function for a nothrow form, [expr.delete]/9's for the aligned one; S78: the alignment
    // argument the synthesized one where /20's list has it, the placement arguments after it
    if (int form = replaceableForm(sig)) {
      u32 es[2] = {NONE, NONE};
      u32 skip = synth ? 2 : 1;
      for (u32 i = 0; i < m && i + skip < sig.params.n && i < 2; i++)
        if (!arg(sig.params[i + skip], ast.args[x.argsFrom + i], es[i])) return done(false);
      u32 al = synth ? intLit(Basic::ULong, tyAlign) : (form & 1) ? es[0] : NONE;
      u32 nt = (form & 2) ? es[m - 1] : NONE;
      u32 dealloc = (form & 2) ? placementDealloc(x.newPoint, Str("operator delete"), sig) : NONE;
      return done(newObj(x, ty, sig.fn, out, al, nt, (form & 2) != 0, dealloc));
    }
    if (!placementParams(sig) || synth) {
      char msg[400];
      int k = snprintf(msg, sizeof msg, "a new-expression whose selected allocation function is operator new(");
      for (u32 i = 0; i < sig.params.n && k < (int)sizeof msg; i++)
        k += snprintf(msg + k, sizeof msg - k, "%s%s", i ? ", " : "", allocParamName(sig.params[i]));
      if (k < (int)sizeof msg)
        snprintf(msg + k, sizeof msg - k, "), an allocating form ([new.delete.single]) creating an object with dynamic storage duration, is not in the reference yet");
      return done(err(msg));
    }
    lookup::FunId alloc = sig.fn;
    // the placement argument, copy-initialized to the parameter of type void* ([expr.call]/7)
    u32 pe;
    if (m != 1) return done(err("internal: the placement argument"));
    if (!arg(types.ptr(false, types.basic(Basic::Void)), ast.args[x.argsFrom], pe)) return done(false);
    // /24: the initialization of the object created (newInits)
    bool zero = false;
    Vec<TInit> v;
    if (!newInitsOf(x, ty, zero, v)) {
      free(v.p);
      return done(false);
    }
    // /28 to /30: the deallocation function for a placement allocation function
    u32 dealloc = placementDealloc(x.newPoint, Str("operator delete"), sig);
    u32 from = prog.inits.n, cnt = v.n;
    for (u32 i = 0; i < v.n; i++) prog.inits.push(v[i]);
    free(v.p);
    declSteps(from, cnt);
    u32 e = mk(TK::PlacementNew);
    prog.exprs[e].value = ty;
    prog.exprs[e].flag = x.tyConst;
    prog.exprs[e].a = pe;
    // the deallocation function's FunId in the upper half of `value2` (`b` is an operand for the walkers)
    prog.exprs[e].value2 = (static_cast<u64>(dealloc) << 32) | (zero ? 1u : 0u);
    prog.exprs[e].argsFrom = from;
    prog.exprs[e].argsN = cnt;
    prog.exprs[e].fn = alloc;
    // /11: a prvalue of type pointer to the allocated type
    out = R{e, types.ptr(x.tyConst, ty), false, false, false};
    return done(true);
  }

  // [over.ics.list]: the implicit conversion sequence of the braced-init-list `list` (an id in
  // `inits`) to a parameter of type `pt` (`rv`: an rvalue reference to `pt`'s referenced type).
  // Whether a list can initialize an aggregate is decided by trying the initialization with
  // narrowing ignored ([over.ics.list]/8, example). Without `user` the user-defined conversion
  // sequences are not considered ([over.best.ics.general]/4). Mirrors icsList in Elab.lean.
  bool icsList(TypeId pt, u32 list, bool& viable, overload::Ics& ics, bool rv = false, bool user = true) {
    viable = false;
    ics = overload::Ics();
    const Init in = ast.inits[list];
    const u32* cs = kids(in);
    u32 n = in.n;
    bool anyDesig = false;
    for (u32 i = 0; i < n; i++) anyDesig |= ast.inits[cs[i]].isDesig;
    // whether the clauses can initialize an aggregate, narrowing ignored (/8, example)
    auto aggregate = [&](ClassId x, const u32* clauses) {
      if (!user) return true;
      Vec<TInit> inits;
      bool ok, saved = noNarrowing;
      noNarrowing = true;
      bool good = viableOr([&] { return initBraced(pt, Path(), clauses, n, inits); }, ok);
      noNarrowing = saved;
      free(inits.p);
      if (good && ok) {
        viable = true;
        ics.user = overload::User::Aggregate;
        ics.cls = x;
        ics.s.src = pt;
      }
      return good;
    };
    const Type P = types[pt];
    if (P.kind == TyKind::Ref) {
      // /9, [dcl.init.list]/3.9: one element to whose type the referenced type is reference-related
      // binds the reference ([over.ics.ref]); otherwise the reference binds a temporary
      // copy-list-initialized from the list (/3.10), which an lvalue reference to non-const cannot
      bool c = P.c;
      TypeId t = P.inner;
      // S90: an rvalue reference parameter by its type, or by `rv` (the implicit move assignment operator's, S30)
      rv = rv || P.bound == 1;
      auto temp = [&] {
        if (!c && !rv) return true;
        if (!icsList(t, list, viable, ics, false, user)) return false;
        if (viable && ics.user != overload::User::Ambiguous) {
          ics.s.hasRef = true;
          ics.s.ref = overload::Binding{c, t, rv, true, false};
        }
        return true;
      };
      if (singleExpr(in)) {
        R r;
        if (!expr(ast.inits[cs[0]].e, r)) return false;
        if (refRelated(t, r.ty)) return icsRef(c, t, r, viable, ics, rv);
      }
      return temp();
    }
    if (P.kind == TyKind::Class) {
      ClassId x = P.cls;
      const ClassInfo* cp = classById(x);
      if (!cp) return true;
      const ClassInfo ci = *cp;
      // /2: a designated-initializer-list converts only to an aggregate it can initialize; the order
      // of the designators does not matter (/2, note), so where each names a member they are tried
      // in declaration order
      if (anyDesig) {
        if (!ci.aggregate) return true;
        Vec<u32> sorted, keys;
        bool all = true;
        for (u32 i = 0; i < n && all; i++) {
          const Init& c = ast.inits[cs[i]];
          u32 key = NONE;
          bool anon;
          if (c.isDesig && (!designated(ci.id, c.name, key, anon) || anon)) key = NONE;
          all = key != NONE;
          // stable insertion by key
          u32 at = keys.n;
          while (at > 0 && keys[at - 1] > key) at--;
          sorted.push(0);
          keys.push(0);
          for (u32 j = keys.n - 1; j > at; j--) {
            sorted[j] = sorted[j - 1];
            keys[j] = keys[j - 1];
          }
          sorted[at] = cs[i];
          keys[at] = key;
        }
        bool good = aggregate(x, all ? sorted.p : cs);
        free(sorted.p);
        free(keys.p);
        return good;
      }
      R single{};
      bool hasSingle = false;
      if (singleExpr(in)) {
        R r;
        if (!expr(ast.inits[cs[0]].e, r)) return false;
        TypeId u = afterLvalue(r);
        if (u == pt || baseSteps(u, pt)) {
          single = r;
          hasSingle = true;
        }
      }
      // /3, /8
      if (ci.aggregate) return hasSingle ? icsValue(pt, single, nullptr, viable, ics) : aggregate(x, cs);
      // /7: the constructor that [over.match.list] chooses, with the elements as arguments
      // (user-defined conversions allowed for them as [over.best.ics.general]/4 says); several
      // viable, none best, give the ambiguous conversion sequence
      auto cv = [&](TypeId p, u32 i, bool& v, overload::Ics& s) {
        const Init& c = ast.inits[cs[i]];
        if (c.isDesig) {
          v = false;
          return true;
        }
        if (c.isList) return icsList(p, cs[i], v, s, false, !(n == 1 && ofClass(x, p)));
        R r;
        return expr(c.e, r) && icsArg(p, r, v, s);
      };
      Choice ch;
      bool saved = noNarrowing;
      noNarrowing = true;
      bool good = chooseCtor(ci, n, Ctx::ListCopy, cv, ch);
      noNarrowing = saved;
      if (!good) return false;
      viable = false;
      ics = overload::Ics();
      if (ch.kind == Choice::None) return true;
      if (ch.kind == Choice::Ambiguous) {
        if (user) {
          viable = true;
          ics.user = overload::User::Ambiguous;
        }
        return true;
      }
      // one element of the class or of a derived class: Exact Match or Conversion rank, the subset
      // having no initializer-list constructors
      if (hasSingle) return icsValue(pt, single, nullptr, viable, ics);
      if (!user) return true;
      viable = true;
      ics.user = overload::User::Ctor;
      ics.cls = x;
      ics.idx = ch.k;
      ics.s.src = pt;
      return true;
    }
    // /10: a type that is not a class, from one element that is not a list, or from {}
    if (anyDesig) return true;
    if (singleExpr(in)) {
      R r;
      return expr(ast.inits[cs[0]].e, r) && icsValue(pt, r, nullptr, viable, ics);
    }
    if (n == 0) {
      viable = true;
      ics.s.src = pt;
    }
    return true;
  }

  bool arg(TypeId pt, u32 a, u32& out) {
    const Expr& x = ast.exprs[a];
    bool ref = types[pt].kind == TyKind::Ref;
    u32 unused;
    if (x.kind == EKind::Braced) return listArg(pt, x.a, out);
    // [expr.call]/7: a parameter is destroyed in the context of the calling function ([class.dtor]/14)
    if (isClass(pt) && !dtorCheck(pt)) return false;
    R r;
    // S92: the parameter is the target of an argument designating an overload set ([over.over]/1)
    if (!exprFor(pt, a, r)) return false;
    return ref ? bindRef(pt, r, RefUse::Argument, out, unused) : convertTo(pt, r, out) && paramValue(pt, out);
  }
  // S92 (callThrough in Elab.lean), [expr.call]/1, /7: a call whose postfix-expression `rf` is a function lvalue or a prvalue of
  // function pointer type: the arguments copy-initialize the parameters of its function type, as many as there are.
  bool callThrough(R rf, u32 argsFrom, u32 m, R& out) {
    R p = rvalue(rf);
    if (types[p.ty].kind != TyKind::Ptr || types[types[p.ty].inner].kind != TyKind::Func)
      return err("the postfix-expression of a call has neither function type nor function pointer type ([expr.call]/1)");
    TypeId ft = types[p.ty].inner;
    const Type F = types[ft];
    if (m != F.psN) return err("a call through a pointer to function with another number of arguments than parameters ([expr.call]/7, [dcl.fct.default]/3)");
    TypeId ret = F.inner;
    if (isClass(ret) && !complete(ret)) return err("the call returns an incomplete class type");
    for (u32 k = 0; k < F.psN; k++)
      if (isAbstract(types.param(ft, k))) return err("a call with a parameter of abstract class type");
    if (isAbstract(ret)) return err("a prvalue of abstract class type");
    Vec<u32> vs;
    for (u32 k = 0; k < m; k++) {
      u32 v;
      if (!arg(types.param(ft, k), ast.args[argsFrom + k], v)) {
        free(vs.p);
        return false;
      }
      vs.push(v);
    }
    u32 e = mk(TK::CallPtr);
    prog.exprs[e].a = p.e;
    prog.exprs[e].value = ft;
    prog.exprs[e].argsFrom = prog.args.n;
    prog.exprs[e].argsN = vs.n;
    for (u32 k = 0; k < vs.n; k++) prog.args.push(vs[k]);
    free(vs.p);
    out = callResult(types, ret, false, e, types[ret].kind == TyKind::Ref ? un(TK::RefGlv, e) : NONE);
    return true;
  }

  // Initialize the object at `path` from clause `i` on, in a list in which braces may be
  // elided; `i` advances past the clauses used ([dcl.init.aggr]/15).
  bool initElided(TypeId ty, const Path& path, const u32* cs, u32 n, u32& i, Vec<TInit>& out) {
    if (i >= n) return true;
    const Init& c = ast.inits[cs[i]];
    if (c.isDesig) return err("a designated initializer is not allowed here");
    if (isArray(ty)) {
      TypeId et = types[ty].inner;
      if (const lex::StrLit* s = strFor(et, cs[i])) {
        i++;
        return initString(basicOf(et), types[ty].bound, path, *s, out);
      }
      if (c.isList) {
        i++;
        return initBraced(ty, path, kids(c), c.n, out);
      }
      return initElems(et, types[ty].bound, path, cs, n, i, out);
    }
    if (types[ty].kind == TyKind::Ref) {
      // a reference member is copy-initialized from an expression ([dcl.init.ref]/5, RefUse::Member: a temporary it
      // binds is the full-expression's until the owner of the aggregate extends it, extendInits; S44), without a
      // narrowing conversion to the temporary's type; from a braced-init-list by [dcl.init.list]/3.9 (one element of a
      // type the referenced type is reference-related to) or /3.10 (a prvalue of the referenced type
      // copy-list-initialized, to which it is bound; before S44 always from the one element, and `{}` called
      // ill-formed, a bug)
      bool rc = types[ty].c;
      TypeId t = types[ty].inner;
      u32 clause = cs[i];
      i++;
      auto one = [&](R r) {
        u32 p, unused;
        if (!bindRef(ty, r, RefUse::Member, p, unused)) return false;
        const TExpr& o = prog.exprs[p];
        if (o.kind == TK::Addr && ((prog.exprs[o.a].kind == TK::ConstObj && prog.exprs[prog.exprs[o.a].a].kind == TK::Temp) ||
                                   prog.exprs[o.a].kind == TK::Temp) &&
            narrowing(t, r))
          return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
        out.push(at(path, p));
        return true;
      };
      auto listRef = [&]() {
        const Init& l = ast.inits[clause];
        // S90: a temporary an rvalue reference to non-const binds is no const object
        if (!rc && !types.isRvalueRef(ty)) return err("a reference to a non-const type cannot bind to a temporary");
        if (isClass(t)) {
          if (!dtorCheck(t)) return false;
          u32 v;
          if (!listValue(t, clause, false, v)) return false;
          out.push(at(path, un(TK::Addr, tempOf(rc, t, v))));
          return true;
        }
        if (l.n == 0) {
          out.push(at(path, un(TK::Addr, tempOf(rc, t, zeroValue(t)))));
          return true;
        }
        if (singleExpr(l)) {
          R r;
          return expr(ast.inits[kids(l)[0]].e, r) && one(r);
        }
        return err("a reference is initialized from one expression");
      };
      if (!c.isList) {
        R r;
        return expr(c.e, r) && one(r);
      }
      if (singleExpr(c)) {
        R r;
        if (!expr(ast.inits[kids(c)[0]].e, r)) return false;
        return refRelated(t, r.ty) ? one(r) : listRef();
      }
      return listRef();
    }
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci) return err("the class is incomplete here");
      if (c.isList) {
        i++;
        u32 from = out.n;
        if (!initBraced(ty, path, kids(c), c.n, out)) return false;
        markUninit(ty, path, out, from);
        return true;
      }
      // [dcl.init.aggr]/15: the clause appertains to the element if the element is not an
      // aggregate or has no elements, or if the expression converts to its type; otherwise
      // the braces are elided and the clause starts the element's own elements
      R r;
      if (!expr(c.e, r)) return false;
      if (!ci->aggregate || ci->n == 0 || rvalue(r).ty == ty || baseSteps(rvalue(r).ty, ty)) {
        i++;
        u32 v;
        if (!convertTo(ty, r, v)) return false;
        out.push(at(path, v));
        markUninit(ty, path, out, out.n - 1);
        return true;
      }
      return initMembers(*ci, path, cs, n, i, out);
    }
    i++;
    return c.isList ? initBraced(ty, path, kids(c), c.n, out) : initScalar(ty, path, c.e, false, out);
  }
  // The elements of an array, in order ([dcl.init.aggr]/8, /14); those without a clause are
  // copy-initialized from {} (/6).
  bool initElems(TypeId et, u32 count, const Path& path, const u32* cs, u32 n, u32& i, Vec<TInit>& out) {
    for (u32 k = 0; k < count; k++) {
      if (i >= n) {
        if (!emptyListOk(et)) return err("an element without an initializer cannot be initialized from {}");
        // copy-initialized from {}: value-initialized, so zero, then default member initializers
        u32 before = out.n;
        if (!dmiInits(et, path.with(k), out, true)) return false;
        if (out.n == before) return true;
        doneAt(path.with(k), et, true, out);
        for (u32 j = k + 1; j < count; j++) {
          if (!dmiInits(et, path.with(j), out, true)) return false;
          doneAt(path.with(j), et, true, out);
        }
        return true;
      }
      if (!initElided(et, path.with(k), cs, n, i, out)) return false;
      // [except.ctor]/3: the element, once initialized, is known to be initialized
      doneAt(path.with(k), et, true, out);
    }
    return true;
  }
  // The members of a class aggregate, in declaration order ([dcl.init.aggr]/2, /8); those
  // without a clause are initialized from their default member initializer, else
  // copy-initialized from {}, which a reference cannot be (/6).
  bool initMembers(const ClassInfo& ci, const Path& path, const u32* cs, u32 n, u32& i, Vec<TInit>& out) {
    // [dcl.init.aggr]/21: a union has at most one explicitly initialized element, its first
    // member when there is no designator; with no clause, /6: the member with a default member
    // initializer, else the first, copy-initialized from {}
    if (ci.isUnion) {
      if (ci.n == 0) return true;
      if (i >= n) return members(ci, path, out, true);
      return initElided(mem(ci, 0).ty, path.with(0), cs, n, i, out);
    }
    for (u32 k = 0; k < ci.n; k++) {
      TypeId mt = mem(ci, k).ty;
      if (i >= n) {
        for (u32 j = k; j < ci.n; j++)
          if (!mem(ci, j).hasInit && !emptyListOk(mem(ci, j).ty))
            return err("a member without an initializer cannot be initialized from {}");
        for (u32 j = k; j < ci.n; j++) {
          u32 from = out.n;
          if (!memberDefault(ci, path, j, out, true)) return false;
          memberDone(ci, path, j, out);
          anonDone(ci, path, j, out, from);
        }
        return true;
      }
      u32 from = out.n;
      if (!initElided(mt, path.with(k), cs, n, i, out)) return false;
      // [except.ctor]/3: the member, once initialized, is known to be initialized (S60: an anonymous union member's
      // variant member initialized, anonDone)
      memberDone(ci, path, k, out);
      anonDone(ci, path, k, out, from);
    }
    return true;
  }
  // A designated-initializer-list for the aggregate class `ci` ([dcl.init.aggr]/4): the
  // initializer-clauses of its initializer-list, before the designated ones, each appertain to a base
  // class subobject, in order, so the subset allows one for each base class itself; a designator
  // names a non-static data member of the class, or of a base class through aggregate bases, by a
  // lookup set with one subobject, whose associated element is the direct base class subobject on
  // its path. Each base class subobject is then initialized from its clause, or copy-initialized from
  // the designated-initializer-list of the designators associated with it (/5), not from both; the
  // associated elements are in non-decreasing element order ([dcl.init.list]/3.1). Mirrors
  // initDesigList in Elab.lean.
  bool initDesigList(const ClassInfo& ci, const Path& path, const u32* cs, u32 n, Vec<TInit>& out) {
    u32 pre = 0;
    while (pre < n && !ast.inits[cs[pre]].isDesig) pre++;
    // [dcl.init.general]/1: designated-initializer-list
    for (u32 i = pre; i < n; i++)
      if (!ast.inits[cs[i]].isDesig) return err("an initializer-clause without a designator follows a designator");
    u32 nb = ci.nbases;
    if (nb == 0) {
      if (pre > 0) return err("an initializer-clause without a designator appertains to no base class");
      return initDesig(ci, path, cs, n, out, 0);
    }
    // [dcl.init.aggr]/3.1, /4: the associated element of each designator: the base class subobject
    // on the path of the one subobject its lookup set has, or NONE for a member of the class; one
    // the lookup does not find is left to the first base class to diagnose
    Vec<u32> as;
    bool good = true;
    for (u32 i = pre; i < n && good; i++) {
      const Init& c = ast.inits[cs[i]];
      MemberFound mf;
      if (lookupMember(ci.id, c.name, mf)) {
        if (mf.decl == ci.id) as.push(NONE);
        else if (mf.hasPath && mf.path.n > 0) as.push(mf.path.k[0]);
        else good = err("the designator names a member of more than one base class subobject");
      } else if (ambiguousMember(ci.id, c.name)) {
        char buf[256];
        lookup::ambiguousMessage(buf, sizeof buf, c.name);
        good = err(buf);
      } else {
        as.push(0);
      }
    }
    if (!good) { free(as.p); return false; }
    u32 nbcs = 0;
    while (nbcs < as.n && as[nbcs] != NONE) nbcs++;
    for (u32 i = nbcs; i < as.n && good; i++)
      if (as[i] != NONE) good = err("a designator of a member of the base class follows one of a member of the class");
    for (u32 i = 1; i < nbcs && good; i++)
      if (as[i] < as[i - 1]) good = err("a designator is out of order or repeated");
    if (good && pre > nb) good = err("more initializer-clauses without a designator than base classes");
    for (u32 j = 0; j < nb && good; j++) {
      TypeId bt = mem(ci, j).ty;
      const ClassInfo* found = classById(types[bt].cls);
      if (!found) { good = err("internal: the base class"); break; }
      const ClassInfo bi = *found;
      u32 from = 0, cnt = 0;
      for (u32 i = 0; i < nbcs; i++)
        if (as[i] == j) {
          if (cnt == 0) from = i;
          cnt++;
        }
      if (j >= pre && cnt == 0) {
        good = memberDefault(ci, path, j, out, true);
      } else if (j >= pre) {
        good = initBraced(bt, path.with(j), cs + pre + from, cnt, out);
      } else if (cnt == 0) {
        // the clause appertains to the base class subobject itself (/15)
        const Init& c = ast.inits[cs[j]];
        if (!c.isList) {
          R r;
          if (!expr(c.e, r)) { good = false; break; }
          if (bi.aggregate && bi.n > 0 && rvalue(r).ty != bt && !baseSteps(rvalue(r).ty, bt)) {
            good = err("the initializer-clause appertains to a member of the base class, not to a base class subobject");
            break;
          }
        }
        u32 i = 0;
        good = initElided(bt, path.with(j), cs + j, 1, i, out);
      } else {
        good = err("the base class subobject is initialized both by an initializer-clause and by designators");
      }
      // [except.ctor]/3: the base class subobject, once initialized, is known to be initialized
      if (good) memberDone(ci, path, j, out);
    }
    free(as.p);
    return good && initDesig(ci, path, cs + pre + nbcs, n - pre - nbcs, out, nb);
  }
  // The designated clauses for the members of class `ci` from `next` on ([dcl.init.aggr]/4, /5).
  bool initDesig(const ClassInfo& ci, const Path& path, const u32* cs, u32 n, Vec<TInit>& out, u32 next) {
    auto omittedOk = [&](u32 upto) {
      for (u32 j = next; j < upto; j++)
        if (!mem(ci, j).hasInit && !emptyListOk(mem(ci, j).ty)) return false;
      return true;
    };
    // the members a designator skips, from their default member initializers or from {}
    auto omitted = [&](u32 upto) {
      for (u32 j = next; j < upto; j++) {
        u32 from = out.n;
        if (!memberDefault(ci, path, j, out, true)) return false;
        memberDone(ci, path, j, out);
        anonDone(ci, path, j, out, from);
      }
      return true;
    };
    for (u32 i = 0; i < n; i++) {
      const Init& c = ast.inits[cs[i]];
      if (!c.isDesig) return err("an initializer-clause without a designator appertains to no base class");
      // [dcl.init.aggr]/3.1: the lookup set of the identifier in the class
      u32 k;
      bool au;
      if (!designated(ci.id, c.name, k, au)) return err("no member of that name");
      // [dcl.init.list]/3.1: designators in non-decreasing element order;
      // [dcl.init.general]/20: no identifier twice
      if (k < next) return err("a designator is out of order or repeated");
      if (au) {
        // [dcl.init.aggr]/5: a member of an anonymous union member makes that member the
        // explicitly initialized element, initialized by the designated-initializer-list {D}
        if (!omittedOk(k)) return err("a member without an initializer cannot be initialized from {}");
        if (!omitted(k)) return false;
        u32 one = cs[i];
        u32 from = out.n;
        if (!initBraced(mem(ci, k).ty, path.with(k), &one, 1, out)) return false;
        // [except.ctor]/3: the variant member designated, once initialized, is known to be initialized (S60)
        anonDone(ci, path, k, out, from);
        next = k + 1;
        continue;
      }
      if (ci.isUnion) {
        // [dcl.init.aggr]/21: at most one explicitly initialized element of a union; a member
        // other than the first is not zeroed with the union ([dcl.init.general]/5), so what its
        // clause leaves is value-initialized here
        if (i > 0) return err("a union is initialized by more than one designator");
      } else {
        if (!omittedOk(k)) return err("a member without an initializer cannot be initialized from {}");
        if (!omitted(k)) return false;
      }
      u32 dfrom = out.n;
      if (!initDesignated(mem(ci, k).ty, path.with(k), c.e, out)) return false;
      if (ci.isUnion && k > 0 && !isScalarTy(mem(ci, k).ty)) {
        // S65: but of its subobjects a user-provided constructor initializes (zeroOutside)
        Vec<Path> ex;
        uninitPaths(out.p + dfrom, out.n - dfrom, Path(), ex);
        Vec<TInit> zs;
        zeroOutside(mem(ci, k).ty, path.with(k), ex, zs);
        insertInits(out, dfrom, zs);
        free(zs.p);
        free(ex.p);
      }
      memberDone(ci, path, k, out);
      next = k + 1;
    }
    // a union's members other than the one designated are not initialized ([dcl.init.aggr]/6)
    if (ci.isUnion) return true;
    if (!omittedOk(ci.n)) return err("a member without an initializer cannot be initialized from {}");
    return omitted(ci.n);
  }
  // A member named by a designator, initialized with its brace-or-equal-initializer
  // ([dcl.init.aggr]/5): `= e` copy-initializes it, with no brace elision, and narrowing is
  // ill-formed; a braced list list-initializes it.
  bool initDesignated(TypeId ty, const Path& path, u32 initId, Vec<TInit>& out) {
    const Init& c = ast.inits[initId];
    auto elided = [&] {
      u32 i = 0;
      return initElided(ty, path, &initId, 1, i, out);
    };
    if (c.isDesig) return err("a designator names a direct member only");
    if (c.isList) {
      if (types[ty].kind == TyKind::Ref) return elided();
      u32 from = out.n;
      if (!initBraced(ty, path, kids(c), c.n, out)) return false;
      markUninit(ty, path, out, from);
      return true;
    }
    if (isArray(ty)) {
      TypeId et = types[ty].inner;
      if (const lex::StrLit* s = strFor(et, initId)) return initString(basicOf(et), types[ty].bound, path, *s, out);
      if (dialect.designatedElision) return elided();
      return err("an array member is initialized by a braced list or a string literal");
    }
    if (isClass(ty)) {
      R r;
      if (!expr(c.e, r)) return false;
      if (dialect.designatedElision && rvalue(r).ty != ty) return elided();
      u32 v;
      if (!convertTo(ty, r, v)) return false;
      out.push(at(path, v));
      markUninit(ty, path, out, out.n - 1);
      return true;
    }
    return elided();
  }
  // [dcl.init.aggr]/10: aggregate initialization potentially invokes the destructor of each element
  // of the aggregate `ci`, its anonymous union members excepted ([class.dtor]/14).
  bool elementDtors(const ClassInfo& ci) {
    for (u32 k = 0; k < ci.n; k++)
      if (!mem(ci, k).anon && !dtorCheck(mem(ci, k).ty)) return false;
    return true;
  }
  // The object at `path` list-initialized from the clauses of a braced-init-list
  // ([dcl.init.list]/3). What the clauses do not initialize is value-initialized, which the
  // zeroing of the object provides ([dcl.init.aggr]/6, [dcl.init.general]/8).
  bool initBraced(TypeId ty, const Path& path, const u32* cs, u32 n, Vec<TInit>& out, bool direct = false) {
    bool desig = false;
    for (u32 i = 0; i < n; i++) desig |= ast.inits[cs[i]].isDesig;
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci) return err("the class is incomplete here");
      if (desig) {
        // [dcl.init.list]/3.1
        if (!ci->aggregate) return err("designated initializers need an aggregate class");
        // [dcl.init.aggr]/10: the destructor of each element, from here
        if (!elementDtors(*ci)) return false;
        return initDesigList(*ci, path, cs, n, out);
      }
      if (n == 1 && !ast.inits[cs[0]].isList) {
        // [dcl.init.list]/3.2: an element of the same class, or for an aggregate of a derived
        // class, initializes the object; for a class that is not an aggregate this is its copy
        // constructor (/3.7)
        R r;
        if (!expr(ast.inits[cs[0]].e, r)) return false;
        if (rvalue(r).ty == ty || (ci->aggregate && baseSteps(rvalue(r).ty, ty))) {
          u32 v;
          if (!(direct ? convertDirect(ty, r, v) : convertTo(ty, r, v))) return false;
          out.push(at(path, v));
          return true;
        }
      }
      if (ci->aggregate) {
        // [dcl.init.list]/3.4; [dcl.init.aggr]/10: the destructor of each element, from here
        if (!elementDtors(*ci)) return false;
        // [dcl.init.aggr]/15: every clause must appertain to an element
        u32 i = 0;
        if (!initMembers(*ci, path, cs, n, i, out)) return false;
        return i == n || err("too many initializers for the class");
      }
      // [dcl.init.list]/3.5: value-initialization ([dcl.init.general]/9)
      // S83: its zero-initialization's padding bits marked (TK::Padding), here for a direct-list-initialization, by dmiInits
      // for a copy-list-initialization
      if (n == 0 && !ci->defaultDeleted) {
        if (direct && !ci->userDefault) out.push(padMark(path));
        return dmiInits(ty, path, out, !direct);
      }
      // [dcl.init.list]/3.7: the constructors, with the elements as arguments
      return classArgs(*ci, cs, n, direct ? Ctx::ListDirect : Ctx::ListCopy, path, out);
    }
    if (desig) return err("designated initializers need an aggregate class");  // [dcl.init.list]/3.1
    if (isArray(ty)) {
      TypeId et = types[ty].inner;
      if (n == 1)
        if (const lex::StrLit* s = strFor(et, cs[0])) return initString(basicOf(et), types[ty].bound, path, *s, out);
      u32 i = 0;
      if (!initElems(et, types[ty].bound, path, cs, n, i, out)) return false;
      // [dcl.init.aggr]/15: every clause must appertain to an element
      return i == n || err("too many initializers for the array");
    }
    if (n == 0) return true;
    if (n > 1) return err("too many initializers for a scalar");
    const Init& c = ast.inits[cs[0]];
    if (!c.isList) return initScalar(ty, path, c.e, false, out);
    if (dialect.scalarBraces) return initBraced(ty, path, kids(c), c.n, out);
    return err("braces around the initializer of a scalar are nested");
  }
  // The value of a prvalue of type `ty` list-initialized from the list `list`:
  // copy-list-initialization, or direct with `direct` ([dcl.init.list]/3).
  bool listValue(TypeId ty, u32 list, bool direct, u32& out) {
    const Init& in = ast.inits[list];
    Vec<TInit> v;
    bool good;
    if (isClass(ty)) {
      good = initBraced(ty, Path(), kids(in), in.n, v, direct);
      // a constructor or a copy initializes the object itself; a step that records its dynamic type
      // does not (wholeInit in Elab.lean)
      if (good && wholeIn(v, 0, 0)) out = v[v.n - 1].e;
      else if (good) {
        // S65: the zero steps of what a user-provided constructor does not initialize first (Env.buildInits)
        bool z = true;
        zeroSplit(ty, z, v);
        out = build(ty, v.p, v.n);
      }
    } else if (isArray(ty) || types[ty].kind == TyKind::Ref || types.isBasic(ty, Basic::Void) ||
               types[ty].kind == TyKind::Func) {
      good = err("this list-initialization is not in the reference yet");
    } else {
      good = singleExpr(in) ? initScalar(ty, Path(), ast.inits[kids(in)[0]].e, direct, v)
                            : initBraced(ty, Path(), kids(in), in.n, v);
      if (good) out = v.n == 0 ? zeroValue(ty) : v[0].e;
    }
    free(v.p);
    return good;
  }

  // The type of a variable declared with an omitted array bound, from its initializer.
  bool completeBound(const VarDecl& d, TypeId& ty) {
    // [basic.def]/5: an object shall not be defined with an incomplete type
    if (d.init == NONE) return err("the array needs a bound or an initializer");
    const Type a = types[d.ty];
    const Init& in = ast.inits[d.init];
    u32 single = !in.isList ? d.init : in.n == 1 ? kids(in)[0] : NONE;
    const lex::StrLit* s = single == NONE ? nullptr : strFor(a.inner, single);
    u32 count = 0;
    if (s) {
      count = s->units.n;  // [dcl.init.string]/1
    } else if (!in.isList) {
      return err("an array needs a braced initializer or a string literal");
    } else if (in.n == 0) {
      // [dcl.init.aggr]/11: not an empty braced-init-list
      if (!dialect.zeroLengthArray) return err("an array without a bound cannot be initialized with {}");
    } else {
      // [dcl.init.aggr]/11, /15: the number of elements the clauses initialize, which depends
      // on the types of expressions where an element is of class type
      for (u32 i = 0; i < in.n; count++) {
        u32 before = i;
        Vec<TInit> scratch;
        bool good = initElided(a.inner, Path(), kids(in), in.n, i, scratch);
        free(scratch.p);
        if (!good) return false;
        if (i == before) break;   // an element that uses no clause (an array of no elements)
      }
    }
    ty = types.array(a.c, a.inner, count);
    return true;
  }

  // A reference variable ([dcl.init.ref]/3, [dcl.init.list]/3). [class.temporary]/6: the glvalue it binds, each
  // temporary whose lifetime it extends replaced by an Extend node with an ID of its own (extendRoots), created
  // where the initializer evaluates it, so in the initializer's order and within its full-expression (before S43
  // declared first, a full-expression of its own, a bug).
  bool refVar(const VarDecl& d, bool global, TypeId ty, u32& initFrom, u32& initN) {
    bool c = types[ty].c;
    bool rv = types.isRvalueRef(ty);
    TypeId to = types[ty].inner;
    u32 p = NONE;
    if (d.init == NONE) return err("a reference needs an initializer");
    const Init& in = ast.inits[d.init];
    Vec<ExtTemp> ts;
    // a temporary of the referenced type, `cv1 T4` ([dcl.init.ref]/5.3, /5.4): a const object for a reference to const,
    // not for an rvalue reference to non-const (S90)
    // (S44: and the temporaries its reference members bind, recursively, extendObject)
    auto fresh = [&](u32 v) {
      ExtTemp et{newTemp(), to, v, c};
      u32 idx = ts.n;
      ts.push(et);
      extendObject(to, et.v, global, true, v, ts, 1000);
      ts[idx].v = v;
      u32 x = mk(TK::Extend);
      prog.exprs[x].obj = Obj::ofTemp(et.id);
      prog.exprs[x].flag = global;
      prog.exprs[x].value = to;
      prog.exprs[x].a = v;
      return un(TK::Addr, x);
    };
    auto bind = [&](R r, bool list) -> bool {
      // [dcl.init.ref]/5: to the base class subobject, of a temporary materialized from a prvalue (refOperand)
      if (!refOperand(c, to, rv, r)) return false;
      u32 v = NONE;
      if (!bindRef(ty, r, RefUse::Variable, p, v)) return false;
      if (v != NONE) {
        if (list && narrowing(to, r)) return constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
        p = fresh(v);
        return true;
      }
      u32 o = NONE;
      Ext k = extendRoots(r.e, global, true, o, ts, 1000);
      if (k == Ext::Found) { p = un(TK::Addr, o); return true; }
      // S90: an xvalue that designates no temporary of [class.temporary]/6's list extends nothing (before S90 a stop)
      return true;
    };
    // [dcl.init.list]/3.10: a prvalue, copy-list-initialized, to which the reference binds (S90: an rvalue reference to
    // non-const too)
    auto listPr = [&]() -> bool {
      if (!c && !rv) return err("a reference to a non-const type cannot bind to a temporary");
      if (isClass(to)) {
        if (!dtorCheck(to)) return false;
        u32 v;
        if (!listValue(to, d.init, false, v)) return false;
        p = fresh(v);
        return true;
      }
      if (in.n == 0) { p = fresh(zeroValue(to)); return true; }
      if (singleExpr(in)) {
        // of a type not reference-related to the element's: copy-initialized from it, without narrowing
        R r;
        if (!expr(ast.inits[kids(in)[0]].e, r)) return false;
        return bind(r, true);
      }
      return err("a reference is initialized from one expression");
    };
    bool good;
    if (!in.isList) {
      R r;
      // S92: the reference is the target of an initializer designating an overload set ([over.over]/1)
      good = exprFor(ty, in.e, r) && bind(r, false);
    } else if (singleExpr(in)) {
      R r;
      if (!(d.paren ? exprFor(ty, ast.inits[kids(in)[0]].e, r) : expr(ast.inits[kids(in)[0]].e, r))) return false;
      // [dcl.init.list]/3.9: from the one element if the referenced type is reference-related to its type, otherwise
      // /3.10 (before S43 always from the element, `const S& r{1};` for an aggregate `S` called ill-formed, a bug)
      good = d.paren || refRelated(to, r.ty) ? bind(r, !d.paren) : listPr();
    } else {
      if (d.paren) return err("a reference is initialized from one expression");
      good = listPr();
    }
    if (!good) return false;
    // [dcl.init.ref]/5: a temporary the reference to const binds, of type `cv1 T4`, or the temporary of a const
    // class prvalue of which it binds a subobject: a const object
    addExtended(ts);
    free(ts.p);
    initFrom = prog.inits.n;
    initN = 1;
    prog.inits.push(at(Path(), p));
    return true;
  }

  // The initialization of an object of type `ty` (not a reference) by the initializer `init`,
  // as writes to its subobjects, and whether it is zero-initialized first: by a braced list
  // or a string literal ([dcl.init.aggr]/6, [dcl.init.string]/3). `direct` for `T x{...}`.
  bool initFor(TypeId ty, u32 init, bool direct, bool& zero, Vec<TInit>& out) {
    const Init& in = ast.inits[init];
    zero = false;
    if (!in.isList && !isArray(ty)) {
      R r;
      u32 v;
      // S92: the object is the target of an initializer designating an overload set ([over.over]/1)
      if (!exprFor(ty, in.e, r) || !convertTo(ty, r, v)) return false;
      out.push(at(Path(), v));
      return true;
    }
    zero = true;
    if (!in.isList)
      return ast.exprs[in.e].kind == EKind::String ? initBraced(ty, Path(), &init, 1, out)
                                                   : err("an array needs a braced initializer or a string literal");
    if (isScalarTy(ty) && singleExpr(in)) return initScalar(ty, Path(), ast.inits[kids(in)[0]].e, direct, out);
    if (!initBraced(ty, Path(), kids(in), in.n, out, direct)) return false;
    // an object initialized as a whole by a constructor or a copy is not zeroed first
    // ([dcl.init.general]/9: value-initialization with a user-provided default constructor)
    if (wholeIn(out, 0, 0)) zero = false;
    // S65: but of the subobjects a user-provided constructor initializes (Env.zeroSplit)
    zeroSplit(ty, zero, out);
    return true;
  }

  // The object of class `ci` at `path` initialized by the constructor overload resolution
  // selects for the initializer-clauses `cs` ([over.match.ctor], [over.match.list]); in a
  // list-initialization an argument that needs a narrowing conversion is ill-formed
  // ([dcl.init.list]/3.7).
  bool classArgs(const ClassInfo& ci, const u32* cs, u32 n, Ctx ctx, const Path& path, Vec<TInit>& out) {
    bool list = ctx == Ctx::ListDirect || ctx == Ctx::ListCopy;
    auto ics = [&](TypeId pt, u32 i, bool& viable, overload::Ics& s) {
      const Init& c = ast.inits[cs[i]];
      if (c.isDesig) return err("a designated initializer is not allowed here");
      // [over.best.ics.general]/4: in the second phase of [over.match.list], one element that is
      // itself a list, for the first parameter of a constructor of X, converts to X or a reference
      // to X without user-defined conversion sequences
      if (c.isList) return icsList(pt, cs[i], viable, s, false, !(list && n == 1 && ofClass(ci.id, pt)));
      R r;
      return expr(c.e, r) && icsArg(pt, r, viable, s);
    };
    auto conv = [&](TypeId pt, u32 i, u32& v) {
      const Init& c = ast.inits[cs[i]];
      if (c.isDesig) return err("a designated initializer is not allowed here");
      if (c.isList) return listArg(pt, cs[i], v);
      R r;
      return expr(c.e, r) && argConv(pt, r, v);
    };
    u32 k;
    Vec<u32> vs;
    bool good = selectCtor(ci, n, ctx, ics, conv, k, vs);
    // narrowing does not decide the overload resolution; it makes the selected call ill-formed
    for (u32 i = 0; good && list && i < n; i++) {
      const Init& c = ast.inits[cs[i]];
      if (c.isList) continue;
      TypeId pt = ctorParam(ctorAt(ci, k), i);
      R r;
      good = expr(c.e, r);
      if (good && narrowing(types[pt].kind == TyKind::Ref ? types[pt].inner : pt, r))
        good = constStop(rvalue(r).e) && err("narrowing conversion in a braced initializer");
    }
    if (good) good = ctorInits(ci, k, vs, path, out, list);
    free(vs.p);
    return good;
  }

  // Direct-initialization by a parenthesized expression-list, the list `init`
  // ([dcl.init.general]/16): a class by a constructor, or by copying an object of the class; a
  // scalar from one expression (/16.9).
  bool parenInit(TypeId ty, u32 init, bool& zero, Vec<TInit>& out) {
    const Init& in = ast.inits[init];
    zero = false;
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci) return err("the class is incomplete here");
      const ClassInfo c = *ci;
      if (singleExpr(in)) {
        R r;
        if (!expr(ast.inits[kids(in)[0]].e, r)) return false;
        if (rvalue(r).ty == ty) {
          u32 v;
          if (!copyFrom(c.id, r, true, v)) return false;
          out.push(at(Path(), v));
          return true;
        }
        // /16.6.2.1: from a derived class, the constructors
        if (baseSteps(rvalue(r).ty, ty)) {
          u32 v;
          if (!convertDirect(ty, r, v)) return false;
          out.push(at(Path(), v));
          return true;
        }
      }
      // /16.6.2.2: a parenthesized aggregate initialization
      if (c.aggregate) return err("a parenthesized aggregate initialization is not in the reference yet");
      return classArgs(c, kids(in), in.n, Ctx::Direct, Path(), out);
    }
    if (isArray(ty)) return err("a parenthesized aggregate initialization is not in the reference yet");
    if (!singleExpr(in)) return err("a scalar is initialized from one expression");
    R r;
    u32 v;
    if (!exprFor(ty, ast.inits[kids(in)[0]].e, r) || !convertDirect(ty, r, v)) return false;   // S92, [over.over]/1
    out.push(at(Path(), v));
    return true;
  }

  // S83 (Env.valueInitSub): [dcl.init.general]/8's value-initialization of the subobject at `path` of type `ty`, not a base
  // class subobject, by a mem-initializer with an empty expression-list: a class zero-initialized first unless its selected
  // default constructor is user-provided, then default-initialized; an array each element value-initialized, each followed by
  // its Done step ([except.ctor]/3), zeroed in one step where no element needs more than its zeros; otherwise zero-initialized.
  bool valueInitSub(const Path& path, TypeId ty, Vec<TInit>& out, u32 fuel = 1000) {
    if (fuel == 0) return err("initializer nested too deeply");
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci) return err("the class is incomplete here");
      if (ci->defaultDeleted) return errDefault("the default constructor of the class is deleted", ty);
      u32 before = out.n;
      if (!dmiInits(ty, path, out, false, false)) return false;
      if (wholeIn(out, before, path.n)) return true;
      Vec<Path> ex;
      uninitPaths(out.p + before, out.n - before, Path(), ex);
      Vec<TInit> zs;
      zeroOutside(ty, path, ex, zs);
      insertInits(out, before, zs);
      free(zs.p);
      free(ex.p);
      markZero(out, before, path, ty);
      return true;
    }
    if (isArray(ty)) {
      TypeId et = types[ty].inner;
      u32 before = out.n;
      bool onlyZero = true;
      for (u32 i = 0; i < types[ty].bound; i++) {
        u32 b = out.n;
        Path q = path.with(i);
        if (!valueInitSub(q, et, out, fuel - 1)) return false;
        doneAt(q, et, true, out);
        bool zero = out.n == b + 1 && prog.exprs[out[b].e].kind == TK::Zero;
        bool marked = out.n == b + 2 && prog.exprs[out[b].e].kind == TK::Padding && prog.exprs[out[b + 1].e].kind == TK::Zero;
        if (!zero && !marked) onlyZero = false;
      }
      if (!onlyZero) return true;
      out.n = before;
    }
    u32 before = out.n;
    u32 z = mk(TK::Zero);
    prog.exprs[z].value = ty;
    out.push(at(path, z));
    markZero(out, before, path, ty);
    return true;
  }

  // The subobject at `path` of the object, of type `ty`, direct-initialized by a mem-initializer
  // ([class.base.init]/7) with an expression-list (`paren`) or a braced-init-list, the list
  // `init`: a member [k], or the member j of the anonymous union member k, [k, j], whose lifetime
  // that initialization begins ([basic.life]/2). The object is not zeroed first, so a
  // value-initialization writes its zeros.
  bool memberInit(const Path& path, TypeId ty, u32 init, bool paren, Vec<TInit>& out, bool sub = false) {
    const Init& in = ast.inits[init];
    u32 before = out.n;
    auto zeroed = [&] {
      // zeros first, unless one initialization covers the whole member
      if (wholeIn(out, before, path.n)) return;
      // S65: but of the subobjects a user-provided constructor initializes (zeroOutside)
      Vec<Path> ex;
      uninitPaths(out.p + before, out.n - before, Path(), ex);
      Vec<TInit> zs;
      zeroOutside(ty, path, ex, zs);
      insertInits(out, before, zs);
      free(zs.p);
      free(ex.p);
    };
    // [class.base.init]/8 for a reference member of the subobject, or of a subobject of it, that its initialization
    // binds to a temporary expression (S44, initsBindTemp; MODEL.md 14 [I])
    auto own = [&](u32 from) {
      Vec<TInit> rel;
      for (u32 i = from; i < out.n; i++) {
        const TInit& t = out[i];
        bool pre = t.pathN >= path.n;
        for (u32 j = 0; pre && j < path.n; j++) pre = prog.paths[t.pathFrom + j] == path.p[j];
        if (pre) rel.push(TInit{t.pathFrom + path.n, t.pathN - path.n, t.e});
      }
      bool f = initsBindTemp(ty, rel.p, rel.n);
      free(rel.p);
      return !f || err("a mem-initializer binds a reference member to a temporary");
    };
    if (types[ty].kind == TyKind::Ref) {
      u32 e = NONE;
      if (singleExpr(in)) {
        const Init& c = ast.inits[kids(in)[0]];
        e = c.e;
      } else if (in.n == 1 && ast.inits[kids(in)[0]].isList && singleExpr(ast.inits[kids(in)[0]])) {
        e = ast.inits[kids(ast.inits[kids(in)[0]])[0]].e;
      }
      if (e == NONE) return err("a reference is initialized from one expression");
      R r;
      u32 p, unused;
      if (!expr(e, r) || !bindRef(ty, r, RefUse::MemInit, p, unused)) return false;
      out.push(at(path, p));
      return true;
    }
    if (isClass(ty)) {
      const ClassInfo* ci = clsOf(ty);
      if (!ci) return err("the class is incomplete here");
      // a base class subobject (`sub`) of a class with a virtual base class is initialized as one
      const ClassInfo c = *ci;
      if (!paren) {
        if (!initBraced(ty, path, kids(in), in.n, out, true) || !own(before)) return false;
        zeroed();
        if (sub) asBaseInits(c, path, out, before);
        return true;
      }
      if (in.n == 0) {
        // [dcl.init.general]/9: value-initialization
        if (ci->defaultDeleted) return errDefault("the default constructor of the class is deleted", ty);
        if (!dmiInits(ty, path, out, false, sub)) return false;
        zeroed();
        // S83: its zero-initialization marked (markZero)
        markZero(out, before, path, ty);
        if (sub) asBaseInits(c, path, out, before);
        return true;
      }
      bool zero;
      Vec<TInit> v;
      bool good = parenInit(ty, init, zero, v);
      for (u32 i = 0; good && i < v.n; i++)
        out.push(at(path.then(prog.paths.p + v[i].pathFrom, v[i].pathN), v[i].e));
      free(v.p);
      if (good) good = own(before);
      if (good && sub) asBaseInits(c, path, out, before);
      return good;
    }
    if (isArray(ty)) {
      if (paren && in.n != 0) return err("a parenthesized aggregate initialization is not in the reference yet");
      // [dcl.init.general]/8: each element value-initialized (S83; before, zeroed only)
      if (paren) return valueInitSub(path, ty, out);
      if (!initBraced(ty, path, kids(in), in.n, out, true) || !own(before)) return false;
      // S65: but of the subobjects a user-provided constructor initializes (zeroOutside)
      Vec<Path> ex;
      uninitPaths(out.p + before, out.n - before, Path(), ex);
      Vec<TInit> zs;
      zeroOutside(ty, path, ex, zs);
      insertInits(out, before, zs);
      free(zs.p);
      free(ex.p);
      return true;
    }
    if (!paren) {
      if (!initBraced(ty, path, kids(in), in.n, out, true)) return false;
      if (out.n == before) out.push(at(path, zeroValue(ty)));
      return true;
    }
    if (in.n == 0) {
      out.push(at(path, zeroValue(ty)));
      return true;
    }
    if (!singleExpr(in)) return err("a scalar is initialized from one expression");
    R r;
    u32 v;
    if (!expr(ast.inits[kids(in)[0]].e, r) || !convertDirect(ty, r, v)) return false;
    out.push(at(path, v));
    return true;
  }

  // A constructor's initializations of its object before its body ([class.base.init]): by a
  // target constructor if it delegates (/6), else member by member in declaration order
  // (/15), by its mem-initializer, else its default member initializer, else
  // default-initialization (/9).
  bool ctorInitsOf(const ClassInfo& ci, u32 from, u32 n, Vec<TInit>& out, Vec<TInit>& vout, bool& delegates) {
    // [class.base.init]/2, /6: a mem-initializer-id that names a type names the class itself, for
    // a delegating constructor, or its direct base class
    // by any class-or-decltype that denotes it, also one that is an indirect base class as well
    // ([class.base.init]/3, [class.mi]/3): the index of its base-specifier, that of its subobject
    TypeId self = types.classT(ci.id);
    auto baseOfInit = [&](const MemInit& mi) {
      for (u32 b = 0; b < ci.nbases && mi.ty != NONE; b++)
        if (mem(ci, b).ty == mi.ty) return b;
      return NONE;
    };
    // /2: or a virtual base class, direct or indirect: its index in the order of their initialization
    auto vbaseOfInit = [&](const MemInit& mi) {
      for (u32 i = 0; i < ci.vinitN && mi.ty != NONE; i++)
        if (types.classT(vinitData[ci.vinitFrom + i]) == mi.ty) return i;
      return NONE;
    };
    // the subobject it designates: the direct non-virtual base class subobject `k`, or (k + 64) the
    // virtual base class subobject `k` of the order of their initialization (target in Elab.lean)
    auto target = [&](const MemInit& mi) {
      u32 b = baseOfInit(mi), v = vbaseOfInit(mi);
      if (b != NONE && v != NONE) return ci.isVirtualBase(b) ? v + 64 : b;
      if (b != NONE) return b;
      if (v != NONE) return v + 64;
      return NONE;
    };
    auto isBase = [&](const MemInit& mi) { return target(mi) != NONE; };
    // /2: a mem-initializer-id that is not a type names the entity of the declarations its lookup
    // found (MemInit.ref): a non-static data member of the class itself, its index among the
    // subobjects, and for a member of an anonymous union member, a variant member of the class
    // ([class.union.anon]/1, /4; [class.mem.general]/3), its index in that union too (`in`); else
    // false
    auto fieldOf = [&](const MemInit& mi, u32& k, u32& in) {
      VarInfo v;
      if (mi.ty != NONE || !bound(mi.ref, v) || v.memberOf != ci.id || v.field == NONE) return false;
      k = v.field;
      in = v.fieldIn;
      return true;
    };
    delegates = false;
    if (n == 1 && ast.memInits[from].ty == self) {
      const MemInit& mi = ast.memInits[from];
      line = mi.line;
      delegates = true;
      // the target constructor, by overload resolution: a direct-initialization
      const Init& in = ast.inits[mi.init];
      bool good = mi.paren ? classArgs(ci, kids(in), in.n, Ctx::Direct, Path(), out)
                           : initBraced(types.classT(ci.id), Path(), kids(in), in.n, out, true);
      if (good) targetInits(out);
      return good;
    }
    // [class.base.init]/14: a non-delegating constructor potentially invokes the destructor of each
    // subobject of class type (the base class subobject's for `*this`, [class.protected]/1); [I] (S60) of a variant member
    // only where the initialization knows it to be initialized ([except.ctor]/3; knownVariants, below), and never of an
    // anonymous union member (MODEL.md 14)
    for (u32 k = 0; k < ci.n + ci.vinitN; k++) {
      // the virtual base class subobjects too
      MemberInfo m{Str("", 0), k < ci.n ? TypeId{} : types.classT(vinitData[ci.vinitFrom + k - ci.n]), false, Access::Public};
      if (k < ci.n) m = mem(ci, k);
      else m.base = true;
      if (m.anon || m.virt || (k < ci.n && ci.isUnion)) continue;
      ClassId sb = subBase, sd = subDerived;
      subBase = m.base ? types[m.ty].cls : ClassId{};
      subDerived = m.base ? ci.id : ClassId{};
      bool ok = dtorCheck(m.ty);
      subBase = sb;
      subDerived = sd;
      if (!ok) return false;
    }
    bool designated = false;
    for (u32 i = 0; i < n; i++) {
      const MemInit& mi = ast.memInits[from + i];
      line = mi.line;
      // /6: a delegating mem-initializer is the only one
      if (mi.ty == self) return err("a delegating constructor has no other mem-initializer");
      // /2: it names a direct non-static data member or the direct base class; /5: once
      if (mi.ty != NONE) {
        if (!isBase(mi))
          return err(ci.vinitN == 0 ? "a mem-initializer names a type that is not a direct base class"
                                    : "a mem-initializer names a type that is not a direct or virtual base class");
        // /4: a direct non-virtual base class that is also an indirect virtual base class
        u32 b = baseOfInit(mi);
        if (b != NONE && vbaseOfInit(mi) != NONE && !ci.isVirtualBase(b))
          return err("a mem-initializer names both a direct non-virtual base class and an indirect virtual base class");
        for (u32 j = 0; j < i; j++)
          if (target(ast.memInits[from + j]) == target(mi)) return err("the base class is initialized twice");
        continue;
      }
      u32 k, in;
      if (!fieldOf(mi, k, in)) return err("a mem-initializer names no member of the class");
      designated = true;
      for (u32 j = 0; j < n; j++)
        if (j != i && ast.memInits[from + j].ty == NONE && ast.memInits[from + j].name == mi.name)
          return err("a member is initialized twice");
      // /10: two different members of one union designated: of the class itself if it is a union,
      // or of one of its anonymous union members
      for (u32 j = 0; j < n; j++) {
        u32 k2, in2;
        if (j == i || !fieldOf(ast.memInits[from + j], k2, in2) || (k2 == k && in2 == in)) continue;
        if (ci.isUnion || (k2 == k && in != NONE)) return err("more than one member of the union is initialized");
      }
    }
    Vec<u32> dk, dj;
    for (u32 i = 0; i < n; i++) {
      u32 k, in;
      if (fieldOf(ast.memInits[from + i], k, in)) {
        dk.push(k);
        dj.push(in);
      }
    }
    Vec<Path> knownP;
    Vec<TypeId> knownT;
    knownVariants(ci, dk.p, dj.p, dk.n, knownP, knownT);
    free(dk.p);
    free(dj.p);
    struct FreeKnown {
      Vec<Path>& p;
      Vec<TypeId>& t;
      ~FreeKnown() { free(p.p); free(t.p); }
    } freeKnown{knownP, knownT};
    for (u32 i = 0; i < knownT.n; i++)
      if (!dtorCheck(knownT[i])) return false;
    // [except.ctor]/3: the variant members knownVariants names, once initialized, are known to be initialized (S60)
    auto knownDone = [&](u32 k) {
      for (u32 i = 0; i < knownP.n; i++)
        if (knownP[i].n > 0 && knownP[i].p[0] == k) doneAt(knownP[i], knownT[i], true, out);
    };
    u32 outFrom = out.n;
    for (u32 k = 0; k < ci.n; k++) {
      dynStep(ci, Path(), k, out);
      basesStep(ci, Path(), k, out);
      const MemberInfo m = mem(ci, k);
      // the subobject a mem-initializer designates: the base class subobject, the member k, or the
      // member j of the anonymous union member k, which /15 initializes at the place of k
      u32 found = NONE, j = NONE;
      for (u32 i = 0; i < n && found == NONE; i++) {
        const MemInit& mi = ast.memInits[from + i];
        u32 k2, in;
        if (m.base ? target(mi) == k : fieldOf(mi, k2, in) && k2 == k) {
          found = from + i;
          j = m.base ? NONE : in;
        }
      }
      // the place of a virtual base class: initialized with the virtual base class subobjects
      if (m.virt) continue;
      if (found != NONE) {
        line = ast.memInits[found].line;
        TypeId ty = m.ty;
        Path path = Path().with(k);
        if (j != NONE) {
          const ClassInfo* u = clsOf(m.ty);
          if (!u || j >= u->n) return err("internal: the member of the anonymous union");
          ty = mem(*u, j).ty;
          path = path.with(j);
        }
        // the base class subobject is initialized by this constructor of the derived class
        ClassId sb = subBase, sd = subDerived;
        if (m.base) {
          subBase = types[m.ty].cls;
          subDerived = ci.id;
        }
        u32 partFrom = out.n;
        bool good = memberInit(path, ty, ast.memInits[found].init, ast.memInits[found].paren, out, m.base);
        subBase = sb;
        subDerived = sd;
        if (!good) return false;
        // [intro.execution]/5: the mem-initializer is a full-expression; with several steps, marked as one
        fullSteps(out, partFrom);
        // [except.ctor]/3: each subobject, once initialized by the constructor, is known to be initialized
        memberDone(ci, Path(), k, out);
        knownDone(k);
        continue;
      }
      // /9: a variant member of a union, or an anonymous union member of it, is initialized from a
      // default member initializer only if no variant member of the union is designated; otherwise
      // no initialization is performed (the anonymous union member's own members as `members`
      // says)
      if (ci.isUnion) {
        if (!designated && (m.hasInit || m.anon) && !memberDefault(ci, Path(), k, out)) return false;
        knownDone(k);
        continue;
      }
      // [dcl.init.general]/9: not a reference; /7: a const object of a type that is
      // const-default-constructible. An anonymous union member none of whose members is designated
      // is initialized as `members` says: its member with a default member initializer if it has
      // one (/9), else not at all
      if (!m.hasInit && types[m.ty].kind == TyKind::Ref) return err("a reference member is not initialized");
      if (!m.hasInit && m.c && !constDefault(m.ty)) return err("a const member is not initialized");
      if (!memberDefault(ci, Path(), k, out)) return false;
      memberDone(ci, Path(), k, out);
      knownDone(k);
    }
    dynStep(ci, Path(), ci.n, out);
    basesStep(ci, Path(), ci.n, out);
    // the construction states (MODEL.md 9.1)
    startSteps(Path(), out, outFrom);
    // /15: the virtual base class subobjects first, in the order of a depth-first left-to-right traversal
    // ([I] each after its own virtual base classes), each by its mem-initializer, else default-initialized
    // (/9), as a base class subobject; /7: only the most derived object's constructor performs them
    // (vparts in Elab.lean), and an abstract class's never does (/9, note; [special]/7): its
    // mem-initializers of virtual base classes are checked, and it may omit them
    if (prog.layouts.cls(ci.id)->dynamic && ci.vinitN > 0) vout.push(at(Path(), setDyn(ci, DynPhase::Started, true)));
    bool abstract = isAbstract(types.classT(ci.id));
    u32 vkeep = vout.n;
    for (u32 i = 0; i < ci.vinitN; i++) {
      ClassId v = vinitData[ci.vinitFrom + i];
      ClassId sb = subBase, sd = subDerived;
      subBase = v;
      subDerived = ci.id;
      Path path = Path().with(vbaseIndex(ci, v));
      u32 found = NONE;
      for (u32 q = 0; q < n && found == NONE; q++)
        if (target(ast.memInits[from + q]) == i + 64) found = from + q;
      bool good;
      if (found != NONE) {
        line = ast.memInits[found].line;
        u32 partFrom = vout.n;
        good = memberInit(path, types.classT(v), ast.memInits[found].init, ast.memInits[found].paren, vout, true);
        if (good) fullSteps(vout, partFrom);
      } else if (!abstract) {
        good = dmiInits(types.classT(v), path, vout, false, true);
      } else {
        good = true;
      }
      subBase = sb;
      subDerived = sd;
      if (!good) return false;
      doneAt(path, types.classT(v), false, vout);
    }
    if (abstract) vout.n = vkeep;
    // the most derived object's construction begins before its virtual base class subobjects'
    if (ci.vinitN > 0) startSteps(Path(), vout, 0);
    return true;
  }

  // S77: the alignment the alignment-specifiers `from`, `n` of a declaration require ([dcl.align]/2 to /4; Env.alignOfSpecs in
  // Elab.lean): each an integral constant expression, its value 0 or an alignment value (a power of two up to the policy's
  // maxAlignment, [basic.align]/4, /9); the strictest nonzero one in `out`, 0 if none.
  static constexpr u64 maxAlignment = 268435456;   // DESIGN.md component 1 (maxAlignment in Types.lean)
  bool alignOfSpecs(u32 from, u32 n, u64& out) {
    out = 0;
    for (u32 i = 0; i < n; i++) {
      const AlignSpecD sp = ast.aligns[from + i];
      line = sp.line;
      R r;
      if (!expr(sp.e, r)) return false;
      line = sp.line;
      r = rvalue(r);
      u32 we;
      Basic wb;
      u64 v;
      if (!intValue(r, false, we, wb) || !constInt(we, v))
        return constStop(r.e) && err("the constant-expression of an alignment-specifier shall be an integral constant expression ([dcl.align]/2)");
      line = sp.line;
      if (v == 0) continue;
      bool neg = isSignedBasic(t, wb) && static_cast<long long>(v) < 0;
      bool pow2 = !neg && (v & (v - 1)) == 0;
      char m[300];
      if (pow2 && v > maxAlignment) {
        snprintf(m, sizeof m, "the alignment-specifier requests the extended alignment %llu, which the implementation does not support ([dcl.align]/2, [basic.align]/9; the policy's strictest alignment is %llu)",
                 static_cast<unsigned long long>(v), static_cast<unsigned long long>(maxAlignment));
        return err(m);
      }
      if (!pow2) {
        if (neg) snprintf(m, sizeof m, "the constant expression of an alignment-specifier evaluates to %lld, which is not an alignment value ([dcl.align]/2, [basic.align]/4: a power of two)", static_cast<long long>(v));
        else snprintf(m, sizeof m, "the constant expression of an alignment-specifier evaluates to %llu, which is not an alignment value ([dcl.align]/2, [basic.align]/4: a power of two)", static_cast<unsigned long long>(v));
        return err(m);
      }
      if (v > out) out = v;
    }
    return true;
  }
  // S77: [dcl.align]/5 (Env.alignNotWeaker): the alignment `a` the alignment-specifiers specify is not less strict than the type's.
  bool alignNotWeaker(const char* what, TypeId ty, u64 a) {
    if (a == 0 || a >= alignOf(ty)) return true;
    char m[300];
    snprintf(m, sizeof m, "the alignment-specifiers of %s specify the alignment %llu, less strict than the alignment %llu it would have without them ([dcl.align]/5)",
             what, static_cast<unsigned long long>(a), static_cast<unsigned long long>(alignOf(ty)));
    return err(m);
  }
  // S77: the alignment-specifiers of the declaration `d` of the variable `id` of type `ty` (Env.alignVar): their alignment, not
  // less strict than the type's (/5), recorded for the machine (Program::alignObjs); a static data member's definition outside its
  // class specifies the alignment its declaration in the class specifies, if that has alignment-specifiers (/6); [I] on a
  // reference, not in the reference yet.
  // the declaration in its class of the static data member staticDef is defining (Lean's alignVar finds it by d.member)
  const StaticInfo* alignDecl = nullptr;
  bool alignVar(const VarDecl& d, TypeId ty, lookup::VarId id) {
    const StaticInfo* decl = alignDecl;
    if (d.alignsN == 0 && !(decl && decl->aligned)) return true;
    if (types[ty].kind == TyKind::Ref && d.alignsN)
      return err("an alignment-specifier applied to a variable of reference type is not in the reference yet");
    u32 ln = line;
    u64 a;
    if (!alignOfSpecs(d.alignsFrom, d.alignsN, a)) return false;
    line = ln;
    char what[200];
    snprintf(what, sizeof what, "'%.*s'", (int)d.name.n, d.name.p);
    if (!alignNotWeaker(what, ty, a)) return false;
    if (decl && decl->aligned && decl->align != a) {
      snprintf(what, sizeof what, "the definition of the static data member '%.*s' does not specify the alignment its declaration in the class specifies ([dcl.align]/6)", (int)d.name.n, d.name.p);
      return err(what);
    }
    if (a) {
      prog.alignObjs.push(Obj::ofVar(id));
      prog.alignVals.push(a);
    }
    return true;
  }
  // S77: [dcl.align]/6 for a declaration of the static data member `si` outside its class that var() does not elaborate
  // (Env.alignStaticRedecl): the definition of one initialized in its class (`defining`), a redeclaration of a constexpr one.
  bool alignStaticRedecl(const VarDecl& d, const StaticInfo& si, bool defining) {
    if (d.alignsN == 0 && !si.aligned) return true;
    if (types[d.ty].kind == TyKind::Ref && d.alignsN)
      return err("an alignment-specifier applied to a variable of reference type is not in the reference yet");
    u32 ln = line;
    u64 a;
    if (!alignOfSpecs(d.alignsFrom, d.alignsN, a)) return false;
    line = ln;
    char m[300];
    snprintf(m, sizeof m, "'%.*s'", (int)d.name.n, d.name.p);
    if (!alignNotWeaker(m, d.ty, a)) return false;
    if (defining && si.aligned && si.align != a) {
      snprintf(m, sizeof m, "the definition of the static data member '%.*s' does not specify the alignment its declaration in the class specifies ([dcl.align]/6)", (int)d.name.n, d.name.p);
      return err(m);
    }
    if (!defining && a && si.align != a) {
      snprintf(m, sizeof m, "the redeclaration of the static data member '%.*s' does not specify the alignment its definition in the class specifies ([dcl.align]/6)", (int)d.name.n, d.name.p);
      return err(m);
    }
    if (defining && a) {
      prog.alignObjs.push(Obj::ofVar(si.id));
      prog.alignVals.push(a);
    }
    return true;
  }
  // S77: [dcl.align]/6 for `class-key attribute-specifier-seq identifier ;` of the class `c` (Env.alignFwd): equivalent to the
  // definition's alignment if the class is defined, else recorded for its definition (fwdCls, fwdVals).
  Vec<ClassId> fwdCls;
  Vec<u64> fwdVals;
  bool alignFwd(ClassId c, u32 from, u32 n) {
    if (n == 0) return true;
    u32 ln = line;
    u64 a;
    if (!alignOfSpecs(from, n, a)) return false;
    line = ln;
    // [I] alignment-specifiers that all have the value 0 have no effect (/4): the declaration counts as one without them
    if (a == 0) return true;
    if (const ClassInfo* ci = clsOf(types.classT(c))) {
      if (ci->alignSpec != a) return err("the declaration of the class specifies an alignment that is not equivalent to the one its definition specifies ([dcl.align]/6)");
      return true;
    }
    fwdCls.push(c);
    fwdVals.push(a);
    return true;
  }
  // A declared variable, of key `key`: its variable, completed type, whether it is zeroed first, and
  // the values written to it (appended to prog.inits). A reference bound to a temporary comes with
  // that temporary, an object with an ID of its own declared first, which persists for the lifetime
  // of the reference ([class.temporary]/6). Mirrors elabVar in Elab.lean.
  bool var(const VarDecl& d, bool global, const lookup::VarKey& key, lookup::VarId& id, TypeId& ty, bool& zero,
           u32& initFrom, u32& initN) {
    if (types.isBasic(d.ty, Basic::Void)) return err("a variable cannot have type void");
    ty = d.ty;
    if (d.unknownBound && !completeBound(d, ty)) return false;
    if (!checkTy(ty)) return false;
    // [basic.def]/5: an object is not defined with an incomplete type
    if (types[ty].kind != TyKind::Ref && !complete(ty)) return err("the variable has an incomplete type");
    // [basic.def]/5: nor with an abstract class type, nor an array of one
    if (isAbstract(ty)) return err("the variable has an abstract class type");
    // [class.dtor]/14: the variable's destructor is invoked at the exit of its block, or at
    // termination for static storage duration, in the context of its construction
    if (types[ty].kind != TyKind::Ref && !dtorCheck(ty)) return false;
    // [dcl.constexpr]/6: a constexpr variable is initialized (without an initializer, a class type, or an array of
    // one, that is const-default-constructible, [dcl.init.general]/7), and of literal type
    if (d.isConstexpr && d.init == NONE) {
      TypeId e = ty;
      while (types[e].kind == TyKind::Array) e = types[e].inner;
      if (!isClass(e) || !constDefault(ty)) {
        // S57: a class type (or an array of one) is default-initialized, a const object of a type that is not
        // const-default-constructible ([dcl.init.general]/7)
        if (isClass(e)) return err("the constexpr variable, a const object ([dcl.constexpr]/6), is default-initialized and its type is not const-default-constructible ([dcl.init.general]/7)");
        return err("the constexpr variable is not initialized ([dcl.constexpr]/6: it shall be initialized)");
      }
    }
    if (d.isConstexpr && !literal(ty, 1000))
      return err("the constexpr variable does not have a literal type ([dcl.constexpr]/6, [basic.types.general]/9)");
    // [basic.scope.pdecl]/1: the name is in scope in its own initializer
    past(d.id);
    if (!declare(d.id, d.prior, d.name, d.c, ty, global, key, id)) return false;
    // [basic.type.qualifier]/1: a const object, from the end of its initialization ([dcl.type.cv]/4)
    markConst(Obj::ofVar(id), constObject(d.c, ty));
    // S77: the alignment its alignment-specifiers require ([dcl.align]), for the machine
    if (!alignVar(d, ty, id)) return false;
    zero = false;
    initFrom = prog.inits.n;
    initN = 0;
    if (types[ty].kind == TyKind::Ref) {
      if (!refVar(d, global, ty, initFrom, initN)) return false;
      // S53: a reference is potentially-constant ([expr.const.init]/6), its initializer manifestly constant-evaluated
      // ([expr.const.defns]/1): where its constant evaluation is the machine's constant mode's (foldCalls), the address
      // of the object the glvalue designates is written as the expression of it (litOfVal); a rule that evaluation meets
      // makes a constexpr reference ill-formed ([dcl.constexpr]/6) and another not usable in constant expressions; a
      // stop stays one
      bool notConstFold = false;
      {
        ConstResult fr;
        Vec<TInit> folded;
        for (u32 i = 0; i < initN; i++) folded.push(prog.inits[initFrom + i]);
        if (foldCalls(ty, folded, fr)) {
          for (u32 i = 0; i < initN; i++) prog.inits[initFrom + i] = folded[i];
          free(folded.p);
        } else {
          free(folded.p);
          if (d.isConstexpr) {
            char m[1300];
            if (fr.why == NotConst::Unknown) return err("the constant evaluation of the initializer of the constexpr variable is not in the reference yet");
            if (stops(fr.why)) snprintf(m, sizeof m, "the constant evaluation of the initializer of the constexpr variable is not in the reference yet: %s", resultMessage(fr));
            else snprintf(m, sizeof m, "the constexpr variable is not constant-initializable: %s ([dcl.constexpr]/6)", resultMessage(fr));
            return err(m);
          }
          notConstFold = !stops(fr.why);
        }
      }
      // [expr.const.init]/6: a reference is potentially-constant
      if (!d.isConstexpr) {
        if (notConstFold) potential.push(Potential{id, false});
        else potentialRef(id, ty, global, prog.inits.p + initFrom, initN);
        return true;
      }
      // [dcl.constexpr]/6: the temporaries a constexpr reference is bound to are part of its constant initialization
      return constexprVar(id, ty, global, prog.inits.p + initFrom, initN);
    }
    if (d.init == NONE) {
      // [dcl.init.general]/6: default-initialization of a class calls its default constructor,
      // which must not be deleted ([class.default.ctor]/2)
      if (defaultDeleted(ty)) {
        char dm[300];
        snprintf(dm, sizeof dm, "the default constructor for '%.*s' is deleted", (int)d.name.n, d.name.p);
        return errDefault(dm, ty);
      }
      // [dcl.init.general]/7: a const object needs a const-default-constructible type
      if ((isArray(ty) ? types[ty].c : d.c) && !constDefault(ty)) return err("a const variable needs an initializer");
      // the default member initializers of its members and of theirs ([class.base.init]/9)
      Vec<TInit> out;
      bool good = dmiInits(ty, Path(), out);
      // S55: a default-initialization by a constructor folded as an initializer is, for a constexpr variable and one with
      // static storage duration
      if (good && (d.isConstexpr || global)) {
        ConstResult fr;
        Vec<TInit> folded;
        for (u32 i = 0; i < out.n; i++) folded.push(out[i]);
        Obj self = Obj::ofVar(id);
        if (foldCalls(ty, folded, fr, &self, global)) {
          free(out.p);
          out = folded;
        } else {
          free(folded.p);
          if (d.isConstexpr) {
            free(out.p);
            char m[1300];
            if (fr.why == NotConst::Unknown) return err("the constant evaluation of the initializer of the constexpr variable is not in the reference yet");
            if (stops(fr.why)) snprintf(m, sizeof m, "the constant evaluation of the initializer of the constexpr variable is not in the reference yet: %s", resultMessage(fr));
            else snprintf(m, sizeof m, "the constexpr variable is not constant-initializable: %s ([dcl.constexpr]/6)", resultMessage(fr));
            return err(m);
          }
        }
      }
      initFrom = prog.inits.n;
      initN = out.n;
      for (u32 i = 0; i < out.n; i++) prog.inits.push(out[i]);
      free(out.p);
      if (good && d.isConstexpr) good = constexprVar(id, ty, global, prog.inits.p + initFrom, initN);
      return good;
    }
    Vec<TInit> out;
    lookup::VarId saved = incomplete;
    incomplete = d.unknownBound ? id : lookup::VarId{};
    bool good = d.paren ? parenInit(ty, d.init, zero, out) : initFor(ty, d.init, d.direct, zero, out);
    incomplete = saved;
    if (good) {
      // [class.temporary]/6: the temporaries its reference members, and those of its subobjects, bind persist with it
      // (S44, extendInits; before, a stop), owned by its declaration as a reference's are
      Vec<TInit> ext;
      Vec<ExtTemp> ts;
      extendInits(ty, out.p, out.n, global, true, ext, ts, 1000);
      free(out.p);
      out = ext;
      addExtended(ts);
      free(ts.p);
      // [expr.const.init]/6: potentially-constant, of const-qualified integral or enumeration type
      bool potentialTy = d.c && (isIntTy(ty) || types[ty].kind == TyKind::Enum);
      // S52: [expr.const.defns]/1: the initializer of a variable usable in constant expressions or with constant
      // initialization is manifestly constant-evaluated. Where its constant evaluation invokes a defined constexpr
      // function, the machine's constant mode evaluates it at the point (foldCalls) and its value is written as a
      // literal, for a constexpr variable, a potentially-constant one and one with static storage duration; a rule that
      // evaluation meets makes a constexpr variable ill-formed ([dcl.constexpr]/6), and the others are not usable in
      // constant expressions and initialized at run time (dynamic initialization for static storage duration,
      // [basic.start.static]/2); a stop stays one
      bool notConstFold = false;
      if (d.isConstexpr || global || potentialTy) {
        ConstResult fr;
        Vec<TInit> folded;
        for (u32 i = 0; i < out.n; i++) folded.push(out[i]);
        // S55: an initialization of a subobject of class type folded too, the variable's object its result object's
        Obj self = Obj::ofVar(id);
        if (foldCalls(ty, folded, fr, &self, global)) {
          free(out.p);
          out = folded;
        } else {
          free(folded.p);
          if (d.isConstexpr) {
            free(out.p);
            char m[1300];
            if (fr.why == NotConst::Unknown) return err("the constant evaluation of the initializer of the constexpr variable is not in the reference yet");
            if (stops(fr.why)) snprintf(m, sizeof m, "the constant evaluation of the initializer of the constexpr variable is not in the reference yet: %s", resultMessage(fr));
            else snprintf(m, sizeof m, "the constexpr variable is not constant-initializable: %s ([dcl.constexpr]/6)", resultMessage(fr));
            return err(m);
          }
          notConstFold = !stops(fr.why);
        }
      }
      // [expr.const.init]/6: a const integer variable with a constant initializer is usable
      // in constant expressions
      u64 v = 0;
      if (d.c && isIntTy(ty) && (out.n == 0 || constEval(out[0].e, v))) consts.push(Const{id, v, true, ty});
      // the draft could make it usable in constant expressions through the implementation's library
      else if (d.c && isIntTy(ty))
        for (u32 i = 0; i < out.n && good; i++) good = constImpl(out[i].e);
      // [expr.const.init]/6: potentially-constant, of const-qualified integral or enumeration type; it may be
      // constant-initialized unless a rule of [expr.const.core]/2 makes its initialization not constant
      if (good && potentialTy && !d.isConstexpr) {
        // not where the constant mode found a rule (S52)
        bool ok = !notConstFold, cxCall = false;
        for (u32 i = 0; i < out.n && ok; i++) ok = constEval(out[i].e, v) || stops(whyNot(out[i].e, 1000));
        potential.push(Potential{id, ok});
        // a call of a constexpr function whose constant evaluation is not in the reference yet: its reads in constant
        // expressions stop (unread; S51)
        for (u32 i = 0; i < out.n; i++) cxCall |= !constEval(out[i].e, v) && machineCase(whyNot(out[i].e, 1000));
        if (cxCall && ok) unread.push(id);
      }
      if (good && d.isConstexpr) good = constexprVar(id, ty, global, out.p, out.n);
      initFrom = prog.inits.n;
      initN = out.n;
      for (u32 i = 0; i < out.n; i++) prog.inits.push(out[i]);
    }
    free(out.p);
    return good;
  }

  u32 mkS(TS k) {
    TStmt s{};
    s.kind = k;
    s.e = s.e2 = s.s1 = s.s2 = s.s3 = NONE;
    prog.stmts.push(s);
    return prog.stmts.n - 1;
  }
  u32 list(TS k, const Vec<u32>& ids) {
    u32 s = mkS(k);
    prog.stmts[s].listFrom = prog.lists.n;
    prog.stmts[s].listN = ids.n;
    for (u32 i = 0; i < ids.n; i++) prog.lists.push(ids[i]);
    return s;
  }

  bool stmts(u32 from, u32 n, Vec<u32>& out) {
    for (u32 i = 0; i < n; i++) {
      u32 s;
      if (!stmt(ast.lists[from + i], s)) return false;
      out.push(s);
    }
    return true;
  }

  bool scoped(u32 id, u32& out, bool loop) {
    u32 saved = scope, savedInit = initSinceSwitch;
    scope++;
    if (loop) { loops++; breakable++; }
    bool good = stmt(id, out);
    if (loop) { loops--; breakable--; }
    popScope(saved);
    initSinceSwitch = savedInit;
    return good;
  }

  bool cond(u32 e, u32& out) {
    R r;
    return expr(e, r) && toBool(r, out);
  }
  // S79: Env.condValue in Elab.lean ([stmt.pre]/6): the condition of `x` contextually converted to bool; a condition-declaration's
  // statements (its Decl, Env.condDecl: a block variable with automatic storage duration, counted for [stmt.dcl]/2) pushed to
  // `ids` first, its decision variable converted, "If that conversion is ill-formed, the program is ill-formed".
  bool condOf(const Stmt& x, Vec<u32>& ids, u32& out) {
    if (x.cdecl == NONE) return cond(x.e, out);
    u32 s;
    if (!stmt(x.cdecl, s)) return false;
    ids.push(s);
    R r;
    if (!expr(x.e, r)) return false;
    if (toBool(r, out)) return true;
    if (isNotYet(diag.msg)) return false;
    diag.ok = true;
    return err("the decision variable of the condition is not contextually converted to bool ([stmt.pre]/6)");
  }
  // S79: the substatement of a statement with its own block scope (`subG` in Parser.lean), whose declarations must not conflict
  // with the init-statement's or the condition's ([basic.scope.block]/2); a substatement that is a block has only that scope
  // (/1, note). `loop`: of an iteration statement.
  bool subG(u32 id, u32& out, bool loop) {
    u32 savedGuard = guarded;
    guarded = scope + 1;
    const Stmt& body = ast.stmts[id];
    bool good;
    if (body.kind == SKind::Block) {
      u32 s0 = scope, i0 = initSinceSwitch;
      scope++;
      if (loop) { loops++; breakable++; }
      Vec<u32> ids;
      good = stmts(body.listFrom, body.listN, ids);
      if (loop) { loops--; breakable--; }
      popScope(s0);
      initSinceSwitch = i0;
      if (good) out = list(TS::Block, ids);
      free(ids.p);
    } else {
      good = scoped(id, out, loop);
    }
    guarded = savedGuard;
    return good;
  }
  // S79: [basic.scope.block]/2's message for a conflict with the init-statement's or the condition's declaration.
  static constexpr const char* kCondGuard = "redeclaration of a name of the init-statement or the condition, whose scope is the parent of the substatement's ([basic.scope.block]/2)";

  // The switch statement `x` ([stmt.switch]) after its init-statement and condition-declaration (S79: `own`, the statement has
  // its own block scope, which holds them).
  bool switchStmt(const Stmt& x, bool own, u32& out) {
    // [stmt.switch]/2: an integral or enumeration condition, converted to its promoted
    // type if it has one; a scoped enumeration is not promoted
    R r;
    u32 cv;
    Basic cb;
    if (!expr(x.e, r)) return false;
    R cr = rvalue(r);
    const EnumInfo* scopedEnum = enumOf(cr.ty);
    if (scopedEnum && !scopedEnum->isScoped) scopedEnum = nullptr;
    if (scopedEnum) {
      cv = cr.e;
      cb = scopedEnum->underlying;
    } else if (!asInt(cr, cv, cb)) {
      return false;
    }
    Basic p = scopedEnum ? cb : promote(t, cb);
    u32 cnd = toInt(p, cb, cv);
    Vec<u32> cases;
    u32 defaults = 0;
    labels(x.s1, cases, defaults);
    bool good = defaults <= 1 || err("more than one default label");  // [stmt.switch]/3
    u32 saved = scope, savedInit = initSinceSwitch;
    bool savedIn = inSwitch;
    Basic savedTy = switchTy;
    const EnumInfo* savedEnum = switchEnum;
    scope++;
    inSwitch = true;
    switchTy = p;
    switchEnum = scopedEnum;
    breakable++;
    initSinceSwitch = 0;
    Vec<u64> vals;
    for (u32 i = 0; i < cases.n && good; i++) {
      u64 v;
      good = caseValue(p, cases[i], v);
      for (u32 k = 0; good && k < vals.n; k++)
        if (vals[k] == v) good = err("duplicate case value");  // [stmt.switch]/2
      vals.push(v);
    }
    u32 body = NONE;
    // S79: with its own block scope, the substatement's scope is guarded by it ([basic.scope.block]/2); a substatement that
    // is a block has only that scope (/1)
    u32 savedGuard = guarded;
    if (own) guarded = scope;
    if (good && own && ast.stmts[x.s1].kind == SKind::Block) {
      Vec<u32> ids;
      good = stmts(ast.stmts[x.s1].listFrom, ast.stmts[x.s1].listN, ids);
      if (good) body = list(TS::Block, ids);
      free(ids.p);
    } else if (good) {
      good = stmt(x.s1, body);
    }
    guarded = savedGuard;
    breakable--;
    inSwitch = savedIn;
    switchTy = savedTy;
    switchEnum = savedEnum;
    popScope(saved);
    initSinceSwitch = savedInit;
    if (good) {
      out = mkS(TS::Switch);
      prog.stmts[out].e = cnd;
      prog.stmts[out].s1 = body;
      prog.stmts[out].flag = defaults == 1;
      prog.stmts[out].listFrom = prog.caseVals.n;
      prog.stmts[out].listN = vals.n;
      for (u32 i = 0; i < vals.n; i++) prog.caseVals.push(vals[i]);
    }
    free(cases.p);
    free(vals.p);
    return good;
  }
  bool stmt(u32 id, u32& out) {
    const Stmt x = ast.stmts[id];
    switch (x.kind) {
      case SKind::Expr: {
        if (x.e == NONE) { out = mkS(TS::Nop); return true; }
        line = x.line;
        R r;
        if (!expr(x.e, r)) return false;
        out = mkS(TS::Expr);
        prog.stmts[out].e = discard(r);   // [stmt.expr]/1
        return true;
      }
      case SKind::Decl: {
        line = x.line;
        Vec<u32> ids;
        bool good = true;
        for (u32 i = 0; i < x.declsN && good; i++) {
          const VarDecl& d = ast.decls[x.declsFrom + i];
          lookup::VarId vid;
          u32 from, n;
          TypeId ty;
          bool zero;
          if (d.anon) {
            // [class.union.anon]/1: an anonymous union variable, its members named as variables;
            // default-initialized ([class.base.init]/9)
            good = anonVar(d, d.isStatic, vid, from, n);
            if (good && d.isStatic) {
              // [class.union.anon]/2: declared static, an object of the program, zero- or
              // constant-initialized at its start and dynamically initialized the first time control
              // passes through its declaration ([stmt.dcl]/3), as a block variable declared static
              TGlobal g{Obj::ofVar(vid), d.ty, from, n};
              g.block = true;
              good = pushGlobal(g);
              if (good) {
                u32 s = mkS(TS::StaticInit);
                prog.stmts[s].obj = Obj::ofVar(vid);
                ids.push(s);
              }
            } else if (good) {
              u32 s = mkS(TS::Decl);
              prog.stmts[s].obj = Obj::ofVar(vid);
              prog.stmts[s].ty = d.ty;
              prog.stmts[s].flag = false;
              prog.stmts[s].listFrom = from;
              prog.stmts[s].listN = n;
              ids.push(s);
            }
            continue;
          }
          // [basic.link]/7: a variable of block scope has no linkage; its key is its declaration
          if (d.id == NONE) { good = err("internal: a variable without the event of its declaration"); break; }
          if (d.isStatic) {
            // [dcl.stc]/4: a block variable with static storage duration, an object of the program
            // ([basic.stc.static]/1), zero- or constant-initialized at its start ([basic.start.static]/2)
            // and dynamically initialized the first time control passes through its declaration
            // ([stmt.dcl]/3); (S59) one of reference type too, as a reference at namespace scope (var's reference path
            // with static storage duration): potentially-constant ([expr.const.init]/6; [dcl.constexpr]/6 for a constexpr
            // one), the temporaries it extends with static storage duration ([class.temporary]/6) and owned by it
            // (extendedBy); before S59 a stop
            addLocal(d.name, LocalKind::Var, d.id);
            good = var(d, true, lookup::VarKey::mkLocal(lookup::EventId{d.id}), vid, ty, zero, from, n);
            if (good) {
              TGlobal g{Obj::ofVar(vid), ty, from, n};
              g.block = true;
              good = pushGlobal(g);
            }
            if (good) {
              u32 s = mkS(TS::StaticInit);
              prog.stmts[s].obj = Obj::ofVar(vid);
              ids.push(s);
            }
            continue;
          }
          good = var(d, false, lookup::VarKey::mkLocal(lookup::EventId{d.id}), vid, ty, zero, from, n);
          if (good) {
            // MODEL.md 9.1: what constructors initialize has not begun its construction until they do
            // ([basic.life]/7: its storage is obtained when the declaration runs, [basic.stc.auto]/1)
            declSteps(from, n);
            u32 s = mkS(TS::Decl);
            prog.stmts[s].obj = Obj::ofVar(vid);
            prog.stmts[s].ty = ty;
            prog.stmts[s].flag = zero;
            prog.stmts[s].listFrom = from;
            prog.stmts[s].listN = n;
            ids.push(s);
          }
        }
        if (good) out = ids.n == 1 ? ids[0] : list(TS::Group, ids);
        // [stmt.dcl]/2: a jump does not pass a declaration whose initialization is not vacuous
        // ([basic.life]/2): one with an initializer, or default-initialization that does something
        for (u32 i = 0; good && i < ids.n; i++)
          initSinceSwitch += prog.stmts[ids[i]].flag || prog.stmts[ids[i]].listN > 0;
        free(ids.p);
        return good;
      }
      case SKind::Enum:
        addLocal(ast.enums[x.e].hasLink ? ast.enums[x.e].linkName : ast.enums[x.e].name, LocalKind::Enm, ast.enums[x.e].id.v,
                 ast.enums[x.e].hasLink);
        if (!elabEnum(ast.enums[x.e])) return false;
        out = mkS(TS::Nop);
        return true;
      case SKind::Class:
        addLocal(ast.classes[x.e].hasLink ? ast.classes[x.e].linkName : ast.classes[x.e].name, LocalKind::Cls, ast.classes[x.e].id.v,
                 ast.classes[x.e].hasLink);
        if (!elabClassFull(ast.classes[x.e])) return false;
        out = mkS(TS::Nop);
        return true;
      case SKind::ClassFwd:
        // S77: its alignment-specifiers ([dcl.align]/6; Stmt.classFwd's last field, in declsFrom/declsN)
        line = x.line;
        if (!alignFwd(ClassId{x.e}, x.declsFrom, x.declsN)) return false;
        // the class it declares, by the key's name
        if (x.e < lk->classes.size()) addLocal(lk->classes.v[x.e].name, LocalKind::Cls, x.e);
        out = mkS(TS::Nop);
        return true;
      case SKind::Using:
        line = x.line;
        if (!usingDecl(ast.usings[x.e])) return false;
        out = mkS(TS::Nop);
        return true;
      case SKind::StaticAssert:
        if (!staticAssert(ast.asserts[x.e])) return false;
        out = mkS(TS::Nop);
        return true;
      case SKind::FunDecl: {
        // a function declaration at block scope ([dcl.meaning.general]/3)
        const FunDef& f = ast.funs[x.e];
        line = f.line;
        // [basic.scope.scope]/4, /6: a function corresponds to a variable or an enumerator of the block
        // scope, a different entity, not to an enumeration
        if (anyEntityOf(f.prior, false)) return err("a variable is redeclared as a function");
        if (!checkTy(f.ret)) return false;
        if (!checkZeroBound(f.paramsFrom, f.paramsN)) return false;
        for (u32 k = 0; k < f.paramsN; k++)
          if (!checkTy(ast.params[f.paramsFrom + k].ty)) return false;
        if (isArray(f.ret)) return err("a function cannot return an array");  // [dcl.fct]
        if (types[f.ret].kind == TyKind::Func) return err("a function shall not have a return type of type function ([dcl.fct]/16)");   // S93
        // the named parameters are variables of the table, as those of a declaration of namespace scope
        {
          u32 savedScope = scope;
          scope++;
          level++;
          bool good = true;
          for (u32 k = 0; good && k < f.paramsN; k++) {
            const Param& p = ast.params[f.paramsFrom + k];
            if (types.isBasic(p.ty, Basic::Void)) { good = err("a parameter cannot have type void"); break; }
            for (u32 q = k + 1; good && q < f.paramsN; q++)
              if (p.name.n > 0 && p.name == ast.params[f.paramsFrom + q].name) good = err("redeclaration of a name");
            if (!good) break;
            if (p.name.n == 0) continue;
            if (p.id == NONE) { good = err("internal: a parameter without the event of its declaration"); break; }
            lookup::VarId id;
            good = declare(p.id, NONE, p.name, p.c, p.ty, false, lookup::VarKey::mkLocal(lookup::EventId{p.id}), id);
          }
          level--;
          popScope(savedScope);
          if (!good) return false;
        }
        // [dcl.meaning.general]/3: its target scope is the innermost enclosing namespace scope, so it
        // declares the function of that namespace with its key ([basic.link]/8; its language linkage
        // that of an earlier declaration, [dcl.link]/6)
        lookup::FunId fid = declareFun(lookup::Fun::mkFree(f.name, declParams(f.paramsFrom, f.paramsN), false, f.ns));
        {
          // [namespace.udecl]/10
          Vec<TypeId> pts;
          for (u32 k = 0; k < f.paramsN; k++) pts.push(ast.params[f.paramsFrom + k].ty);
          bool bad = usingConflicts(f.prior, Denot::ofFn(fid, &pts));
          free(pts.p);
          if (bad) return usingConflictErr(f.name);
        }
        FunSig* old = nullptr;
        for (u32 i = 0; i < funs.n; i++)
          if (funs[i].fn == fid) old = &funs[i];
        if (old) {
          // [basic.link]/11
          if (old->ret != f.ret || old->retConst != f.retConst) return err("a function is redeclared with another return type");
          bool sameParams = old->params.n == f.paramsN;
          for (u32 k = 0; sameParams && k < f.paramsN; k++) sameParams = old->params[k] == ast.params[f.paramsFrom + k].ty;
          if (!sameParams) return err("a function with C language linkage is redeclared with another type");
          // [dcl.constexpr]/1 (S51)
          if (old->isConstexpr != f.isConstexpr) return err(kConstexprMismatch);
          old->ids.push(f.id);
        } else {
          FunSig sg{};
          sg.name = f.name;
          sg.ret = f.ret;
          sg.retConst = f.retConst;
          sg.defined = false;
          for (u32 k = 0; k < f.paramsN; k++) {
            sg.params.push(ast.params[f.paramsFrom + k].ty);
            sg.defaults.push(NONE);
          }
          sg.fn = fid;
          sg.cLinkage = false;
          sg.ids.push(f.id);
          sg.internal = internalNs(f.ns);
          sg.isInline = sg.isConstexpr = f.isConstexpr;
          funs.push(sg);
        }
        out = mkS(TS::Nop);
        return true;
      }
      case SKind::Seq: {
        Vec<u32> ids;
        bool good = stmts(x.listFrom, x.listN, ids);
        if (good) out = list(TS::Group, ids);
        free(ids.p);
        return good;
      }
      case SKind::Block: {
        u32 saved = scope, savedInit = initSinceSwitch;
        scope++;
        Vec<u32> ids;
        bool good = stmts(x.listFrom, x.listN, ids);
        popScope(saved);
        initSinceSwitch = savedInit;
        if (good) out = list(TS::Block, ids);
        free(ids.p);
        return good;
      }
      case SKind::If: {
        line = x.line;
        u32 c, th, el = NONE;
        if (x.init == NONE && x.cdecl == NONE) {
          if (!cond(x.e, c) || !scoped(x.s1, th, false)) return false;
          if (x.s2 != NONE && !scoped(x.s2, el, false)) return false;
          out = mkS(TS::If);
          prog.stmts[out].e = c;
          prog.stmts[out].s1 = th;
          prog.stmts[out].s2 = el;
          return true;
        }
        // S79: an if statement with an init-statement or a condition-declaration: its own block scope holds them
        // ([basic.scope.block]/1), each substatement's guarded by it (/2); [stmt.if]/3's equivalence, the block
        // `{ init-statement if (condition) ... }` with the condition's declaration before the if statement
        u32 saved = scope, savedInit = initSinceSwitch;
        const char* savedMsg = guardMsg;
        scope++;
        guardMsg = kCondGuard;
        Vec<u32> ids;
        bool good = true;
        if (x.init != NONE) {
          u32 s;
          good = stmt(x.init, s);
          if (good) ids.push(s);
        }
        good = good && condOf(x, ids, c) && subG(x.s1, th, false) && (x.s2 == NONE || subG(x.s2, el, false));
        popScope(saved);
        initSinceSwitch = savedInit;
        guardMsg = savedMsg;
        if (good) {
          u32 f = mkS(TS::If);
          prog.stmts[f].e = c;
          prog.stmts[f].s1 = th;
          prog.stmts[f].s2 = el;
          ids.push(f);
          out = list(TS::Block, ids);
        }
        free(ids.p);
        return good;
      }
      case SKind::While: {
        line = x.line;
        u32 c, b;
        if (x.cdecl == NONE) {
          if (!cond(x.e, c) || !scoped(x.s1, b, true)) return false;
          out = mkS(TS::While);
          prog.stmts[out].e = c;
          prog.stmts[out].s1 = b;
          return true;
        }
        // S79: a while statement with a condition-declaration: its own block scope holds the decision variable, the
        // substatement's guarded by it ([basic.scope.block]/1, /2); the declaration recorded on the loop, executed in a scope of
        // each iteration ([stmt.while]/2's note)
        u32 saved = scope, savedInit = initSinceSwitch;
        const char* savedMsg = guardMsg;
        scope++;
        guardMsg = kCondGuard;
        Vec<u32> ids;
        bool good = condOf(x, ids, c) && subG(x.s1, b, true);
        popScope(saved);
        initSinceSwitch = savedInit;
        guardMsg = savedMsg;
        if (good) {
          out = mkS(TS::While);
          prog.stmts[out].e = c;
          prog.stmts[out].s1 = b;
          prog.stmts[out].dFrom = prog.lists.n;
          prog.stmts[out].dN = ids.n;
          for (u32 i = 0; i < ids.n; i++) prog.lists.push(ids[i]);
        }
        free(ids.p);
        return good;
      }
      case SKind::Do: {
        line = x.line;
        u32 c, b;
        if (!scoped(x.s1, b, true) || !cond(x.e, c)) return false;
        out = mkS(TS::Do);
        prog.stmts[out].e = c;
        prog.stmts[out].s1 = b;
        return true;
      }
      case SKind::For: {
        // [stmt.for]: the init-statement's names are in a scope enclosing the loop
        line = x.line;
        u32 saved = scope, savedInit = initSinceSwitch;
        scope++;
        u32 init = NONE, c = NONE, it = NONE, b;
        bool good = x.s1 == NONE || stmt(x.s1, init);
        // S79: a condition-declaration in the for statement's block scope, the init-statement's ([stmt.for]/1)
        Vec<u32> ds;
        const char* savedMsg = guardMsg;
        if (good && x.e != NONE) good = condOf(x, ds, c);
        if (good && x.e2 != NONE) {
          R r;
          good = expr(x.e2, r);
          it = discard(r);
        }
        // the substatement's scope, whose declarations must not conflict with the
        // init-statement's ([basic.scope.block]/2); a substatement that is a block has only that
        // scope (/1, note)
        if (good) {
          u32 savedGuard = guarded;
          guarded = scope + 1;
          if (ds.n) guardMsg = kCondGuard;
          const Stmt& body = ast.stmts[x.s3];
          if (body.kind == SKind::Block) {
            u32 s0 = scope, i0 = initSinceSwitch;
            scope++;
            loops++;
            breakable++;
            Vec<u32> ids;
            good = stmts(body.listFrom, body.listN, ids);
            loops--;
            breakable--;
            popScope(s0);
            initSinceSwitch = i0;
            if (good) b = list(TS::Block, ids);
            free(ids.p);
          } else {
            good = scoped(x.s3, b, true);
          }
          guarded = savedGuard;
        }
        popScope(saved);
        initSinceSwitch = savedInit;
        guardMsg = savedMsg;
        if (!good) {
          free(ds.p);
          return false;
        }
        u32 f = mkS(TS::For);
        prog.stmts[f].s1 = init;
        prog.stmts[f].e = c;
        prog.stmts[f].e2 = it;
        prog.stmts[f].s3 = b;
        prog.stmts[f].dFrom = prog.lists.n;
        prog.stmts[f].dN = ds.n;
        for (u32 i = 0; i < ds.n; i++) prog.lists.push(ds[i]);
        free(ds.p);
        Vec<u32> one;
        one.push(f);
        out = list(TS::Block, one);
        free(one.p);
        return true;
      }
      case SKind::Return: {
        line = x.line;
        bool voidRet = types.isBasic(retTy, Basic::Void);
        if (x.e == NONE) {
          if (!voidRet) return err("a value must be returned");  // [stmt.return]/2
          out = mkS(TS::Return);
          return true;
        }
        if (voidRet) return err("a void function cannot return a value");
        R r;
        u32 v, unused;
        const Expr& rx = ast.exprs[x.e];
        bool ref = types[retTy].kind == TyKind::Ref;
        if (rx.kind == EKind::Braced) {
          const Init& in = ast.inits[rx.a];
          if (ref) {
            if (!singleExpr(in)) return err("a return statement binds the returned reference to a temporary");  // [stmt.return]/6
            if (!expr(ast.inits[kids(in)[0]].e, r) || !bindRef(retTy, r, RefUse::Returned, v, unused)) return false;
          } else {
            // [stmt.return]/3: the destructor of the result object is potentially invoked
            if (!dtorCheck(retTy)) return false;
            // [stmt.return]/2: copy-list-initialization of the returned object
            if (!listValue(retTy, rx.a, false, v)) return false;
            // [stmt.return]/6: a constituent reference of the returned object bound to a temporary expression (S44: by
            // the walk of its own reference members, bindsTemp; before, any reference member bound to a temporary in
            // the operand, a bug)
            if (bindsTemp(retTy, v)) return err("a return statement binds a reference to a temporary");
          }
        } else {
          // S92: the return value is the target of an operand designating an overload set ([over.over]/1)
          if (!exprFor(retTy, x.e, r)) return false;
          moveEligible(rx, r);
          if (!ref && !dtorCheck(retTy)) return false;   // [stmt.return]/3
          if (ref ? !bindRef(retTy, r, RefUse::Returned, v, unused) : !convertTo(retTy, r, v)) return false;
          if (!ref && bindsTemp(retTy, v)) return err("a return statement binds a reference to a temporary");   // [stmt.return]/6
        }
        out = mkS(TS::Return);
        prog.stmts[out].e = v;
        return true;
      }
      case SKind::Break:
      case SKind::Continue:
        line = x.line;
        // [stmt.break]/1: in an iteration statement or a switch
        if (x.kind == SKind::Break ? breakable == 0 : loops == 0)
          return err("'break' or 'continue' outside a loop or switch");
        out = mkS(x.kind == SKind::Break ? TS::Break : TS::Continue);
        return true;
      case SKind::Switch: {
        line = x.line;
        if (x.init == NONE && x.cdecl == NONE) return switchStmt(x, false, out);
        // S79: with an init-statement or a condition-declaration, its own block scope holds them ([basic.scope.block]/1), the
        // substatement's guarded by it (/2); [stmt.switch]/7's equivalence, the block `{ init-statement switch (condition) ... }`
        // with the condition's declaration before the switch statement; the value is the decision variable's ([stmt.switch]/2)
        u32 saved = scope, savedInit = initSinceSwitch;
        const char* savedMsg = guardMsg;
        scope++;
        guardMsg = kCondGuard;
        Vec<u32> ids;
        bool good = true;
        u32 s;
        if (x.init != NONE) {
          good = stmt(x.init, s);
          if (good) ids.push(s);
        }
        if (good && x.cdecl != NONE) {
          good = stmt(x.cdecl, s);
          if (good) ids.push(s);
        }
        line = x.line;
        if (good) good = switchStmt(x, true, s);
        popScope(saved);
        initSinceSwitch = savedInit;
        guardMsg = savedMsg;
        if (good) {
          ids.push(s);
          out = list(TS::Block, ids);
        }
        free(ids.p);
        return good;
      }
      case SKind::Try: return tryStmt(x, out);
      case SKind::Case:
      case SKind::Default: {
        line = x.line;
        // [except.pre]/3, [stmt.label]/3: in a try block or a handler, a label of a switch statement
        // outside it
        if (!inSwitch && limited)
          return err("a case or default label in a try block or handler is not associated with a switch statement within it ([except.pre]/3, [stmt.label]/3)");
        if (!inSwitch) return err("a case or default label outside a switch");
        // [stmt.dcl]/2: the jump to a label must not bypass an initialization
        if (initSinceSwitch > 0) return err("the jump to this label bypasses an initialization");
        u64 v = 0;
        if (x.kind == SKind::Case && !caseValue(switchTy, x.e, v)) return false;
        u32 inner;
        if (!stmt(x.s1, inner)) return false;
        out = mkS(x.kind == SKind::Case ? TS::CaseL : TS::DefaultL);
        prog.stmts[out].s1 = inner;
        prog.stmts[out].val = v;
        return true;
      }
    }
    return err("unsupported statement");
  }

  // A try-block ([except.pre]; the case of elabStmt in Elab.lean): its compound-statement and its
  // handlers, each in a block scope of its own, control-flow-limited ([except.pre]/3: a case or default
  // label in them is associated with a switch statement in them; `break`, `continue` and `return` may
  // leave them).
  bool tryStmt(const Stmt& x, u32& out) {
    line = x.line;
    bool savedLimited = limited, savedIn = inSwitch;
    u32 saved = scope, savedInit = initSinceSwitch;
    limited = savedLimited || savedIn;
    inSwitch = false;
    scope++;
    Vec<u32> ids;
    tryLevel++;   // S91: the block scope of a try-block ([expr.prim.id.unqual]/15)
    bool good = stmts(x.listFrom, x.listN, ids);
    tryLevel--;
    popScope(saved);
    initSinceSwitch = savedInit;
    // [except.handle]/5: a `...` handler is the last of its try block
    for (u32 i = 0; good && i + 1 < x.s2; i++)
      if (ast.handlers[x.s1 + i].any) good = err("a handler with '...' is not the last handler of its try block ([except.handle]/5)");
    Vec<THandler> hs;
    for (u32 i = 0; good && i < x.s2; i++) {
      const Handler& h = ast.handlers[x.s1 + i];
      line = h.line;
      THandler th{};
      scope++;
      if (h.any) {
        th.any = true;
      } else {
        // [except.handle]/2: a handler of array type or function type `T` is adjusted to "pointer to T" (S93: the function
        // type too, reachable through a typedef-name; [dcl.fct]/5's adjustment)
        TypeId t = h.decl.ty;
        if (types[t].kind == TyKind::Array) t = types.ptr(types[t].c, types[t].inner);
        else if (types[t].kind == TyKind::Func) t = types.ptr(false, t);
        good = checkTy(t);
        // [except.handle]/1
        bool isRef = types[t].kind == TyKind::Ref;
        TypeId referred = isRef ? types[t].inner : t;
        if (good && !complete(referred))
          good = err(isRef ? "the exception-declaration of a handler denotes a reference to an incomplete type ([except.handle]/1)"
                           : "the exception-declaration of a handler denotes an incomplete type ([except.handle]/1)");
        if (good && isAbstract(t)) good = err("the exception-declaration of a handler denotes an abstract class type ([except.handle]/1)");
        if (good && types[t].kind == TyKind::Ptr && !types.isBasic(types[t].inner, Basic::Void) &&
            types[types[t].inner].kind != TyKind::Func && !complete(types[t].inner))   // S92: a pointer to function is none
          good = err("the exception-declaration of a handler denotes a pointer to an incomplete type ([except.handle]/1)");
        // its variable, a block variable of the handler's block scope: one that a declaration names, or
        // an unnamed object ([except.handle]/15, MODEL.md 3)
        lookup::VarId vid{};
        if (good) {
          if (h.decl.id != NONE) good = declare(h.decl.id, NONE, h.decl.name, h.decl.c, t, false, lookup::VarKey::mkLocal(lookup::EventId{h.decl.id}), vid);
          else vid = declareVar(lookup::VarKey::mkHandler(lookup::ScopeId{h.scope}));
          // [basic.type.qualifier]/1: a handler's variable of a const-qualified type is a const object; the
          // exception object a reference names is not one ([except.throw]/3)
          if (good) markConst(Obj::ofVar(vid), constObject(h.decl.c, t));
        }
        // [except.handle]/15: copy-initialized from an lvalue designating the exception object or its base
        // class subobject (TK::Caught); [class.dtor]/14: its destructor is potentially invoked
        u32 init = NONE;
        if (good) {
          if (isClass(t)) {
            good = dtorCheck(t) && copyFrom(types[t].cls, R{mk(TK::Caught), t, true, false, false}, false, init);
          } else if (isRef) {
            init = un(TK::Addr, mk(TK::Caught));
            // a reference to const of a pointer or pointer-to-member type binds to a temporary holding
            // the converted value where the match converts ([dcl.init.ref]/5)
            TyKind rk = types[referred].kind;
            if (types[t].c && (rk == TyKind::Ptr || rk == TyKind::MemPtr)) {
              th.hasTemp = true;
              th.temp = Obj::ofTemp(newTemp());
              th.tempTy = referred;
              markConst(th.temp);   // [dcl.init.ref]/5: of type `cv1 T4`, a const object
            }
          } else {
            init = mk(TK::CaughtValue);
            prog.exprs[init].value = t;
            // S72: a handler's variable of an unsigned ordinary character type is initialized by the exception object's
            // value ([basic.indet]/2, TK::UCharValue)
            if (ucharLike(t)) init = un(TK::UCharValue, init);
          }
        }
        if (good) {
          th.ty = t;
          th.hasVar = true;
          th.var = Obj::ofVar(vid);
          th.varTy = t;
          th.initFrom = prog.inits.n;
          th.initN = 1;
          prog.inits.push(TInit{prog.paths.n, 0, init});
        }
      }
      Vec<u32> bids;
      if (good) good = stmts(h.bodyFrom, h.bodyN, bids);
      popScope(saved);
      initSinceSwitch = savedInit;
      if (good) {
        th.bodyFrom = prog.lists.n;
        th.bodyN = bids.n;
        for (u32 k = 0; k < bids.n; k++) prog.lists.push(bids[k]);
        hs.push(th);
      }
      free(bids.p);
    }
    limited = savedLimited;
    inSwitch = savedIn;
    if (good) {
      out = mkS(TS::Try);
      prog.stmts[out].listFrom = prog.lists.n;
      prog.stmts[out].listN = ids.n;
      for (u32 k = 0; k < ids.n; k++) prog.lists.push(ids[k]);
      prog.stmts[out].hFrom = prog.handlers.n;
      prog.stmts[out].hN = hs.n;
      for (u32 k = 0; k < hs.n; k++) prog.handlers.push(hs[k]);
    }
    free(ids.p);
    free(hs.p);
    return good;
  }

  // Analyzes, in order, the top-level declarations parsed since the last call. The parser calls
  // it at each declaration boundary, so a declaration is analyzed before the next is parsed
  // (DESIGN.md, component 3); mirrors elabDecl in Elab.lean.
  u32 nextTop = 0;
  bool decls(const lookup::State& state) {
    lk = &state;
    // the implementation's std::bad_cast once the unit has it, found while the parser's state exists
    // (finish runs after it is gone)
    if (badCastCls.v == NONE && implClasses.n > 0) badCastCls = badCastClass();
    // each declaration starts after the events of the one before (elabDecl in Elab.lean)
    for (; nextTop < ast.top.n; nextTop++, point = point < lk->next() ? lk->next() : point) {
      const TopDecl& td = ast.top[nextTop];
      line = td.line;
      // the namespace the declaration inhabits ([basic.scope.namespace]/1)
      nsHere = lk->innermostNs().id.v;
      if (td.usingD != NONE) {
        if (!usingDecl(ast.usings[td.usingD])) return false;
        continue;
      }
      if (td.staticAssert != NONE) {
        if (!staticAssert(ast.asserts[td.staticAssert])) return false;
        continue;
      }
      // S77: `class-key attribute-specifier-seq identifier ;` with alignment-specifiers (TopDecl.classFwd)
      if (td.fwdClass.v != NONE) {
        line = td.line;
        if (!alignFwd(td.fwdClass, td.alignsFrom, td.alignsN)) return false;
        continue;
      }
      if (td.enumDef != NONE) {
        if (!elabEnum(ast.enums[td.enumDef])) return false;
        continue;
      }
      if (td.classDef != NONE) {
        if (!elabClassFull(ast.classes[td.classDef])) return false;
        continue;
      }
      if (!td.isFunc) {
        for (u32 k = 0; k < td.declsN; k++) {
          const VarDecl& d = ast.decls[td.declsFrom + k];
          if (d.member.v != NONE) {
            if (!staticDef(d)) return false;
            continue;
          }
          if (d.anon) {
            // [class.union.anon]/1, /2: a namespace-scope anonymous union variable, with static storage
            // duration ([basic.stc.static]/1): a global of the program, initialized in the order of the
            // definitions with the others ([basic.start.static]/2, [basic.start.dynamic]/3)
            lookup::VarId vid;
            u32 from, n;
            if (!anonVar(d, true, vid, from, n) || !pushGlobal(TGlobal{Obj::ofVar(vid), d.ty, from, n})) return false;
            continue;
          }
          // [basic.scope.scope]/4, /6: a variable and a function of namespace scope with one name
          // correspond and denote different entities
          if (foundFunction(d.prior)) return err("a function is redeclared as a variable");
          // [basic.link]/3, /4: a variable of namespace scope has linkage; its key is its target
          // scope and name
          if (d.id == NONE || lk->log[lookup::EventId{d.id}].tag != lookup::EventKind::Decl)
            return err("internal: a variable without the event of its declaration");
          const lookup::Event& ev = lk->log[lookup::EventId{d.id}];
          // [dcl.link]/7: a variable that belongs to the global scope and a function with C language
          // linkage of its name, in any namespace, declare the same entity
          if (ev.scope.v == 0 && ev.name == d.name)
            for (u32 i = 0; i < funs.n; i++)
              if (funs[i].name == d.name && funs[i].cLinkage) return cLinkVarErr(d.name);
          lookup::VarId id;
          u32 from, n;
          TypeId ty;
          bool zero;
          if (!var(d, true, lookup::VarKey::mkNamed(ev.scope, ev.name), id, ty, zero, from, n)) return false;
          if (!pushGlobal(TGlobal{Obj::ofVar(id), ty, from, n})) return false;
        }
        continue;
      }
      // a copy: the analysis of a function that is not a member decides its language linkage and its
      // target namespace
      FunDef f = ast.funs[td.func];
      line = f.line;
      if (!checkZeroBound(f.paramsFrom, f.paramsN)) return false;
      if (f.member.v != NONE) {
        // [class.mfct]/2: the definition of a member function declared in its class
        const ClassInfo* ci = nullptr;
        for (u32 k = 0; k < classes.n; k++)
          if (classes[k].id == f.member) ci = &classes[k];
        if (!ci) return err("a member function of an incomplete class");
        if (f.ctor || f.dtor) {
          if (!elabMethod(f.member, f.name, f.ret, f.paramsFrom, f.paramsN, false, f.bodyFrom, f.bodyN, f.line, f.ctor,
                          f.memInitsFrom, f.memInitsN, f.dtor, false, -1, 0, false, f.isConstexpr, f.defaulted, f.deleted))
            return false;
          continue;
        }
        if (f.name == Str("operator=")) {
          if (!elabMethod(f.member, f.name, f.ret, f.paramsFrom, f.paramsN, f.c, f.bodyFrom, f.bodyN, f.line, false, 0, 0,
                          false, false, f.rq, 0, f.retConst, f.isConstexpr, f.defaulted, f.deleted))
            return false;
          continue;
        }
        // [dcl.meaning.general]/3: the member it defines is the overload whose parameter-type-list
        // and qualifiers it has ([basic.scope.scope]/4)
        const MethodInfo* m = nullptr;
        for (u32 k = 0; k < ci->mN && !m; k++) {
          const MethodInfo& o = methodInfos[ci->mFrom + k];
          bool same = o.name == f.name && o.paramsN == f.paramsN && (o.isStatic || (o.c == f.c && o.rq == f.rq));
          for (u32 i = 0; same && i < f.paramsN; i++) same = methodParams[o.paramsFrom + i] == ast.params[f.paramsFrom + i].ty;
          if (same) m = &o;
        }
        if (!m) {
          if (method(*ci, f.name)) return err("the definition of a member function does not match its declaration");
          return err("no member function of that name is declared in the class");
        }
        if (!(m->ret == f.ret && m->retConst == f.retConst && m->c == f.c && m->rq == f.rq))
          return err("the definition of a member function does not match its declaration");
        if (!elabMethod(f.member, f.name, f.ret, f.paramsFrom, f.paramsN, f.c, f.bodyFrom, f.bodyN, f.line, false, 0, 0,
                        false, m->isStatic, f.rq, 0, false, f.isConstexpr, f.defaulted, f.deleted))
          return false;
        continue;
      }
      // [basic.start.main]/3: a program that declares main static is ill-formed
      if (f.isStatic && f.name == Str("main") && f.ns.v == NONE) return err("'main' is declared static ([basic.start.main]/3)");
      // and one that declares main inline
      if (f.isInline && f.name == Str("main") && f.ns.v == NONE) return err("'main' is declared inline ([basic.start.main]/3)");
      // [basic.link]/4: a function of a namespace with internal linkage has internal linkage, and so has
      // one explicitly declared static (/3), in this declaration or an earlier one of the function
      // ([dcl.stc]/6, its note and example; MODEL.md 14 [I]); so a linkage-specification gives it no
      // language linkage ([dcl.link]/5: only to functions and variables whose names have external
      // linkage), and [dcl.link]/7 makes it one entity with no other declaration (cLinkageGiven)
      bool inCSpec = f.cLinkage;
      if (f.cLinkage) {
        bool internal = internalNs(f.ns) || f.isStatic;
        lookup::Fun k0 = lookup::Fun::mkFree(f.name, declParams(f.paramsFrom, f.paramsN), false, f.ns);
        for (u32 i = 0; i < funs.n && !internal; i++)
          internal = funs[i].internal && funs[i].fn.v < prog.functions.size() &&
                     lookup::same(prog.functions, prog.functions.v[funs[i].fn.v], k0);
        if (internal) f.cLinkage = false;
      }
      // [basic.start.main]/3: a program that declares an entity named main with C language linkage, in
      // any namespace, is ill-formed (and the main function is declared with no linkage-specification
      // other than "C++")
      if (f.name == Str("main") && f.cLinkage)
        return err("an entity named 'main' is declared with C language linkage ([basic.start.main]/3)");
      // [over.assign]/1: an assignment operator is a non-static member function
      if (f.name == Str("operator=")) return err("an assignment operator is declared outside a class");
      // [basic.scope.scope]/4, /6: a function corresponds to a variable or enumerator of the scope, not
      // to an enumeration
      if (anyEntityOf(f.prior, false)) return err("a variable is redeclared as a function");
      if (isArray(f.ret)) return err("a function cannot return an array");  // [dcl.fct]
        if (types[f.ret].kind == TyKind::Func) return err("a function shall not have a return type of type function ([dcl.fct]/16)");   // S93
      if (!checkTy(f.ret)) return false;
      for (u32 k = 0; k < f.paramsN; k++)
        if (!checkTy(ast.params[f.paramsFrom + k].ty)) return false;
      // A function with C language linkage that the machine models counts as defined
      // (DESIGN.md, component 10).
      bool modelled = f.cLinkage && f.name == Str("putchar") && types.isBasic(f.ret, Basic::Int) &&
                      f.paramsN == 1 && types.isBasic(ast.params[f.paramsFrom].ty, Basic::Int);
      // [dcl.fct.default]/5: each default argument is checked as the copy-initialization of a
      // variable of the parameter's type, where it appears, with the parameters before it and the
      // parameter itself in scope ([basic.scope.param]; [basic.scope.pdecl]/1: its locus is after
      // its declarator, before the default argument), each of which it names only in an
      // unevaluated operand (/9)
      for (u32 k = 0; k < f.paramsN; k++)
        for (u32 q = k + 1; q < f.paramsN; q++)
          if (ast.params[f.paramsFrom + k].name.n > 0 && ast.params[f.paramsFrom + k].name == ast.params[f.paramsFrom + q].name)
            return err("redeclaration of a name");
      Vec<u32> ds;
      {
        // the variables of the named parameters stay in the table, so no ID a default argument stores
        // is given again
        u32 savedScope = scope;
        scope++;
        bool good = true;
        for (u32 k = 0; good && k < f.paramsN; k++) {
          const Param& p = ast.params[f.paramsFrom + k];
          if (types.isBasic(p.ty, Basic::Void)) good = err("a parameter cannot have type void");
          level = 1;
          lookup::VarId id;
          if (good && p.name.n > 0 && p.id == NONE) good = err("internal: a parameter without the event of its declaration");
          if (good && p.name.n > 0) good = declare(p.id, NONE, p.name, p.c, p.ty, false, lookup::VarKey::mkLocal(lookup::EventId{p.id}), id);
          level = 0;
          u32 d = NONE;
          if (good && p.dflt != NONE) {
            inDefaultArg = true;
            good = arg(p.ty, p.dflt, d);
            inDefaultArg = false;
          }
          ds.push(d);
        }
        popScope(savedScope);
        if (!good) {
          free(ds.p);
          return false;
        }
      }
      // [basic.scope.scope]/4: declarations of functions with the name correspond if they have the
      // same parameter-type-list ([dcl.fct]/5); in one scope they declare the same function
      // ([basic.link]/8), as do two declarations of the name with C language linkage
      // ([dcl.link]/7); otherwise overloads. The function is decided from the declaration's key
      // (Fun.same, MODEL.md 3).
      // [dcl.meaning.general]/3: a qualified declarator-id corresponds to declarations nominable in
      // the namespace it nominates (`f.prior`: declared before it, not inhabiting a block scope, of
      // its scope or of an element of its inline namespace set, [basic.scope.scope]/7), all of one
      // target scope, the declaration's
      if (f.qualified) {
        // the namespaces of the scopes of the declarations found, each once, the first kept
        Vec<lookup::NsId> nss;
        Vec<u32> scs;
        const Ref& pr = ast.refs[f.prior];
        for (u32 i = 0; i < pr.n; i++) {
          lookup::ScopeId sc = declScopeOf(ast.ids[pr.from + i]);
          if (sc.v == NONE) continue;
          lookup::NsId ns = nsOfScope(sc);
          bool seen = false;
          for (u32 k = 0; k < nss.n && !seen; k++) seen = nss[k] == ns;
          if (!seen) {
            nss.push(ns);
            scs.push(sc.v);
          }
        }
        // those of which a function of this type is among the declarations found
        u32 hits = 0, hit = 0;
        lookup::Span hps = declParams(f.paramsFrom, f.paramsN);
        for (u32 k = 0; k < nss.n; k++) {
          lookup::Fun hk = lookup::Fun::mkFree(f.name, hps, f.cLinkage, nss[k]);
          bool any = false;
          for (u32 i = 0; i < funs.n && !any; i++)
            any = funs[i].fn.v < prog.functions.size() && lookup::same(prog.functions, prog.functions.v[funs[i].fn.v], hk) &&
                  funFound(i, f.prior);
          if (any) {
            if (hits == 0) hit = k;
            hits++;
          }
        }
        if (hits == 1) {
          f.ns = nss[hit];
          f.nsScope = scs[hit];
        }
        free(nss.p);
        free(scs.p);
        if (hits != 1) {
          free(ds.p);
          char m[400];
          if (hits == 0)
            snprintf(m, sizeof m,
                     "no function '%.*s' of this type is declared in the namespace before its definition by a qualified name ([dcl.meaning.general]/3)",
                     (int)f.name.n, f.name.p);
          else
            snprintf(m, sizeof m,
                     "the definition of '%.*s' by a qualified name corresponds to declarations of more than one namespace ([dcl.meaning.general]/3: they shall have the same target scope)",
                     (int)f.name.n, f.name.p);
          return err(m);
        }
      }
      lookup::Fun key = lookup::Fun::mkFree(f.name, declParams(f.paramsFrom, f.paramsN), f.cLinkage, f.ns);
      // [dcl.link]/7: a function with C language linkage and a variable that belongs to the global
      // scope, of one name, declare the same entity
      if (f.cLinkage && f.ns.v != NONE && prog.vars.find(lookup::VarKey::mkNamed(lookup::ScopeId{0}, f.name)).v != NONE) {
        free(ds.p);
        return cLinkVarErr(f.name);
      }
      lookup::FunId fid = declareFun(key);
      {
        // [namespace.udecl]/10
        Vec<TypeId> pts;
        for (u32 k = 0; k < f.paramsN; k++) pts.push(ast.params[f.paramsFrom + k].ty);
        bool bad = usingConflicts(f.prior, Denot::ofFn(fid, &pts));
        free(pts.p);
        if (bad) {
          free(ds.p);
          return usingConflictErr(f.name);
        }
      }
      FunSig* old = nullptr;
      u32 others = 0;
      bool otherC = false;
      // the other functions of that name are those the innermost lookup found
      for (u32 i = 0; i < funs.n; i++) {
        if (funs[i].fn == fid) {
          old = &funs[i];
          continue;
        }
        if (!funFound(i, f.prior)) continue;
        others++;
        otherC |= funs[i].cLinkage;
      }
      if (old) {
        // [basic.link]/11: overloads may not differ only in their return types
        if (old->ret != f.ret || old->retConst != f.retConst) { free(ds.p); return err("a function is redeclared with another return type"); }
        bool sameParams = old->params.n == f.paramsN;
        for (u32 k = 0; sameParams && k < f.paramsN; k++) sameParams = old->params[k] == ast.params[f.paramsFrom + k].ty;
        if (!sameParams) { free(ds.p); return err("a function with C language linkage is redeclared with another type"); }
        // [dcl.link]/6: the declarations of a function do not give it different language linkages
        if (f.cLinkage && !old->cLinkage) { free(ds.p); return err("a function is redeclared with C language linkage"); }
        // [dcl.stc]/6: a declaration with static gives the name internal linkage, which an earlier
        // declaration did not
        if (f.isStatic && !old->internal) {
          free(ds.p);
          char m[300];
          snprintf(m, sizeof m, "'%.*s' is declared static after a declaration that gives its name external linkage ([dcl.stc]/6)",
                   (int)f.name.n, f.name.p);
          return err(m);
        }
        if (old->defined && (f.hasBody || modelled)) { free(ds.p); return err("redefinition of a function"); }  // [basic.def.odr]/2
        // [dcl.fct.def.delete]/4: a deleted definition is the first declaration of the function (S86)
        if (f.deleted) {
          free(ds.p);
          char m[300];
          snprintf(m, sizeof m, "the deleted definition of '%.*s' is not the first declaration of the function ([dcl.fct.def.delete]/4)",
                   (int)f.name.n, f.name.p);
          return err(m);
        }
        // [dcl.constexpr]/1: all its declarations contain `constexpr` if any does (S51)
        if (old->isConstexpr != f.isConstexpr) { free(ds.p); return err(kConstexprMismatch); }
        // [dcl.inline]/4: no definition is reachable at the first declaration as inline
        if (f.isInline && !old->isInline && old->defined) {
          free(ds.p);
          return err("the first declaration of a function as inline follows its definition ([dcl.inline]/4)");
        }
        // [dcl.fct.default]/4: later declarations add default arguments, none supplied twice
        // ([basic.def.odr]/2: a default argument is a definable item)
        for (u32 k = 0; k < f.paramsN; k++) {
          if (old->defaults[k] != NONE && ds[k] != NONE) { free(ds.p); return err("a default argument is supplied again"); }
          if (ds[k] != NONE) old->defaults[k] = ds[k];
        }
        old->defined = old->defined || f.hasBody || modelled;
        if (f.id != NONE) old->ids.push(f.id);
        old->cSpec = old->cSpec || (inCSpec && old->internal);
        old->isInline = old->isInline || f.isInline;
        free(ds.p);
      } else {
        if (others > 0 && (f.cLinkage || otherC)) {
          free(ds.p);
          return err("overloading a function with C language linkage is not in the reference yet");
        }
        if (others > 0 && f.name == Str("main") && f.ns.v == NONE) { free(ds.p); return err("overloading 'main' is not in the reference yet"); }
        FunSig s{};
        s.name = f.name;
        s.ret = f.ret;
        s.retConst = f.retConst;
        s.defined = f.hasBody || modelled;
        for (u32 k = 0; k < f.paramsN; k++) s.params.push(ast.params[f.paramsFrom + k].ty);
        s.fn = fid;
        s.defaults = ds;
        s.cLinkage = f.cLinkage;
        if (f.id != NONE) s.ids.push(f.id);
        s.internal = f.isStatic || internalNs(f.ns);
        s.cSpec = inCSpec && s.internal;
        // [dcl.constexpr]/1: declared constexpr on its first declaration, it is implicitly inline (S51); [dcl.fct.def.delete]/4:
        // a deleted function too (S86)
        s.isInline = f.isInline || f.isConstexpr || f.deleted;
        s.isConstexpr = f.isConstexpr;
        s.deleted = f.deleted;
        s.delHas = f.delHas; s.delFrom = f.delFrom; s.delN = f.delN;
        // [except.spec]/2: `noexcept` (only the implementation's <new> has it on a function that is not a member, S62)
        if (f.noexcept_ && !isNothrow(fid)) nothrowFns.push(fid);
        funs.push(s);
        old = &funs[funs.n - 1];
      }
      // [dcl.fct.default]/4: each parameter after one with a default argument has one
      {
        bool seen = false;
        for (u32 k = 0; k < old->defaults.n; k++) {
          if (old->defaults[k] != NONE) seen = true;
          else if (seen) return err("a parameter after one with a default argument has none");
        }
      }
      if (!f.hasBody) continue;
      // S86: a deleted definition has no body to run; [dcl.fct.def.general]/2's complete and non-abstract types do not apply
      if (f.deleted) continue;
      // [basic.start.main]/2
      if (f.name == Str("main") && f.ns.v == NONE && (!types.isBasic(f.ret, Basic::Int) || f.retConst || f.paramsN != 0))
        return err("a 'main' other than 'int main()' is not in the reference yet");
      // [dcl.fct.def.general]/2: the parameter and return types of a definition are complete
      bool incompleteClass = isClass(f.ret) && !complete(f.ret);
      for (u32 k = 0; k < f.paramsN; k++) {
        TypeId pt = ast.params[f.paramsFrom + k].ty;
        incompleteClass |= isClass(pt) && !complete(pt);
      }
      if (incompleteClass) return err("a function is defined with an incomplete parameter or return type");
      // [dcl.fct.def.general]/2: nor abstract
      bool abstract = isAbstract(f.ret);
      for (u32 k = 0; k < f.paramsN; k++) abstract |= isAbstract(ast.params[f.paramsFrom + k].ty);
      if (abstract) return err("a function is defined with a parameter or return type of abstract class type");
      // the parameters, bound to their declarations in the function parameter scope ([basic.scope.param])
      u32 saved = scope;
      scope++;
      level = 1;
      retTy = f.ret;
      loops = 0;
      breakable = 0;
      inSwitch = false;
      switchEnum = nullptr;
      initSinceSwitch = 0;
      TFun tf{fid, f.ret, prog.params.n, f.paramsN, 0, 0};
      for (u32 k = 0; k < f.paramsN; k++) {
        const Param& p = ast.params[f.paramsFrom + k];
        if (types.isBasic(p.ty, Basic::Void)) return err("a parameter cannot have type void");
        // an unnamed parameter is an object without a name in the scope, a variable keyed by its
        // function and position ([dcl.fct]/20); a named one by the event of its declaration
        lookup::VarId id;
        if (p.name.n > 0) {
          if (p.id == NONE) return err("internal: a parameter without the event of its declaration");
          if (!declare(p.id, NONE, p.name, p.c, p.ty, false, lookup::VarKey::mkLocal(lookup::EventId{p.id}), id)) return false;
        } else {
          id = declareVar(lookup::VarKey::mkParam(fid, k));
        }
        // [basic.type.qualifier]/1: a parameter of a const-qualified type is a const object
        markConst(Obj::ofVar(id), constObject(p.c, p.ty));
        prog.params.push(TParam{id, p.ty});
      }
      Vec<u32> body;
      // [basic.scope.namespace]/1: the body is in the scope of the function's namespace
      u32 savedNs = nsHere;
      nsHere = f.nsScope;
      lookup::FunId savedFn = fnHere;
      fnHere = fid;
      bool good = stmts(f.bodyFrom, f.bodyN, body);
      fnHere = savedFn;
      nsHere = savedNs;
      popScope(saved);
      if (!good) { free(body.p); return false; }
      // [basic.start.main]/5: flowing off the end of main is a return with operand 0
      if (f.name == Str("main") && f.ns.v == NONE) {
        u32 ret = mkS(TS::Return);
        prog.stmts[ret].e = intLit(Basic::Int, 0);
        body.push(ret);
      }
      tf.bodyFrom = prog.lists.n;
      tf.bodyN = body.n;
      for (u32 k = 0; k < body.n; k++) prog.lists.push(body[k]);
      free(body.p);
      level = 0;
      prog.funs.push(tf);
      // its definition ends here: a constexpr one is defined from here on ([expr.const.core]/2, callWhy; S51)
      defined.push(fid);
    }
    return true;
  }

  // What is checked once the translation unit is complete; mirrors finish in Elab.lean.
  bool finish() {
    if (pathOverflow) return err("objects nested too deeply for the C++ implementation");
    // the definitions by function, for the machine (Program.def?)
    for (u32 i = 0; i < prog.functions.size(); i++) prog.defOf.push(NONE);
    for (u32 i = 0; i < prog.funs.n; i++) prog.defOf[prog.funs[i].fn.v] = i;
    // [basic.start.main]/1: the program defines `main`, a function of the global namespace
    // [basic.start.main]/3: main is the function of the global namespace; the name is not otherwise
    // reserved
    for (u32 i = 0; i < funs.n; i++) {
      if (!(funs[i].name == Str("main")) || funs[i].fn.v >= prog.functions.size()) continue;
      const lookup::Fun& k = prog.functions.v[funs[i].fn.v];
      if (k.tag == lookup::FunKind::Free && k.ns.v == NONE) prog.main = funs[i].fn;
    }
    line = 0;
    // a message of the program, at no line (as the reference's)
    if (!prog.def(prog.main)) {
      if (diag.ok) {
        diag.ok = false;
        snprintf(diag.msg, sizeof diag.msg, "no definition of 'main'");
      }
      return false;
    }
    // [basic.def.odr]/12: every function that is odr-used is defined (no diagnostic is required; the reference gives one).
    // S89 (finish in Elab.lean): the functions named by the potentially evaluated expressions and conversions of the
    // program's definitions, every one whether or not it is called, and of its variables' initializations, the destructors
    // they potentially invoke (/9), and, closed under them, what the implicit definitions of the odr-used special members
    // odr-use (odrClosure); first those of the program, then the functions the implementation's headers declare and do not
    // define (type_info's members), whose call is not in the reference yet, then the destructors
    Vec<lookup::FunId> roots, used;
    for (u32 i = 0; i < prog.funs.n; i++)
      if (!implicitDef(prog.funs[i].fn)) funOdr(prog.funs[i], roots);
    for (u32 i = 0; i < prog.globals.n; i++) {
      for (u32 k = 0; k < prog.globals[i].initN; k++) exprOdr(prog.inits[prog.globals[i].initFrom + k].e, roots);
      dtorOfTy(prog.globals[i].ty, roots);
    }
    // the default arguments of functions that are not members ([dcl.fct.default]/9) and the default member initializers
    // ([class.mem.general]/15), whether or not a call or a constructor uses them
    for (u32 i = 0; i < funs.n; i++)
      for (u32 k = 0; k < funs[i].defaults.n; k++) exprOdr(funs[i].defaults[k], roots);
    for (u32 i = 0; i < classes.n; i++)
      for (u32 k = 0; k < classes[i].n; k++) {
        const MemberInfo& mi = memberInfos[classes[i].from + k];
        if (mi.dmiDone)
          for (u32 q = 0; q < mi.dmiN; q++) exprOdr(dmis[mi.dmiFrom + q].e, roots);
      }
    odrClosure(roots, used);
    for (implCallPass = false;; implCallPass = true) {
      for (u32 i = 0; i < used.n; i++) {
        lookup::FunId f = used[i];
        if (f.v >= prog.functions.size()) continue;
        const lookup::Fun& k = prog.functions.v[f.v];
        if (k.tag == lookup::FunKind::Dtor || calledDefined(f) || implicitDef(f) || implFun(f) != implCallPass) continue;
        if (implCallPass) {
          // a function the implementation's headers declare and do not define (component 12)
          const ClassInfo* ci = classAtEnd(k.cls);
          char m[300];
          snprintf(m, sizeof m, "a call of 'std::%.*s::%.*s', a function of the implementation's library its headers do not define (it needs the built-in hooks of typeid), is not in the reference yet",
                   ci ? ci->name.n : 0, ci ? ci->name.p : "", k.name.n, k.name.p);
          return errNoLine(m);
        }
        // [basic.def.odr]/13: a definition of an inline function odr-used is reachable from the end of the
        // definition domain (a diagnostic is required); [dcl.constexpr]/1: a constexpr function is inline (S51)
        bool inl = constexprFn(f);
        for (u32 q = 0; q < funs.n; q++)
          if (funs[q].fn == f && funs[q].isInline) inl = true;
        char nm[200], m[400];
        funNameInto(f, nm, sizeof nm);
        if (inl)
          snprintf(m, sizeof m, "the inline function '%s' is odr-used but not defined in the translation unit ([basic.def.odr]/13)", nm);
        else
          snprintf(m, sizeof m, "'%s' is called but not defined", nm);
        return errNoLine(m);
      }
      if (implCallPass) break;
    }
    // [basic.def.odr]/8, /9: a destructor is odr-used where it is potentially invoked, and a virtual one that is not pure
    // always (a pure virtual one through the destructors of the classes derived from it); only those need a definition
    // (S89; before, every user-provided destructor)
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].dtorVirtual && !classes[i].dtorPure) roots.push(classes[i].dtor);
    used.n = 0;
    odrClosure(roots, used);
    for (u32 i = 0; i < classes.n; i++) {
      bool odr = false;
      for (u32 k = 0; k < used.n && !odr; k++) odr = used[k] == classes[i].dtor;
      if (classes[i].userDtor && !isDefined(classes[i].dtor) && odr) {
        char m[300];
        snprintf(m, sizeof m, "the destructor of '%.*s' is odr-used but not defined ([basic.def.odr]/9, /12)", (int)classes[i].name.n, classes[i].name.p);
        return errNoLine(m);
      }
    }
    // [basic.def.odr]/8: a virtual member function is odr-used if it is not pure, so /12 needs its
    // definition ([class.virtual]/12; no diagnostic is required, the reference gives one)
    for (u32 i = 0; i < classes.n; i++)
      for (u32 k = 0; k < classes[i].mN; k++) {
        const MethodInfo& m = methodInfos[classes[i].mFrom + k];
        if (m.virt && !m.pure && !isDefined(m.fn)) {
          char msg[400];
          snprintf(msg, sizeof msg, "the virtual function '%.*s::%.*s' is not pure and not defined", (int)classes[i].name.n,
                   classes[i].name.p, (int)m.name.n, m.name.p);
          return errNoLine(msg);
        }
      }
    // [basic.def.odr]/12: a static data member that is odr-used is defined (no diagnostic
    // required; the reference gives one). One that is not has no object; the machine still gets
    // a variable for it, which nothing observes.
    for (u32 i = 0; i < classes.n; i++)
      for (u32 k = 0; k < classes[i].sN; k++) {
        const StaticInfo& si = staticInfos[classes[i].sFrom + k];
        if (si.isInline || staticDefined(si.id)) continue;
        bool used = false;
        for (u32 f = 0; f < prog.funs.n && !used; f++) {
          const TFun& fn = prog.funs[f];
          for (u32 j = 0; j < fn.bodyN && !used; j++) used = stmtOdrUses(prog.lists[fn.bodyFrom + j], si.id);
          for (u32 j = 0; j < fn.vbodyN && !used; j++) used = stmtOdrUses(prog.lists[fn.vbodyFrom + j], si.id);
          for (u32 j = 0; j < fn.initN && !used; j++) used = odrUses(prog.inits[fn.initFrom + j].e, si.id, 0, 1000000);
          for (u32 j = 0; j < fn.vinitN && !used; j++) used = odrUses(prog.inits[fn.vinitFrom + j].e, si.id, 0, 1000000);
        }
        for (u32 g = 0; g < prog.globals.n && !used; g++)
          for (u32 j = 0; j < prog.globals[g].initN && !used; j++)
            used = odrUses(prog.inits[prog.globals[g].initFrom + j].e, si.id, 0, 1000000);
        if (used) {
          char msg[400];
          snprintf(msg, sizeof msg, "'%.*s::%.*s' is odr-used but not defined", (int)classes[i].name.n, classes[i].name.p,
                   (int)si.name.n, si.name.p);
          return errNoLine(msg);
        }
      }
    // [expr.typeid]/1: a type_info object whose name is not in the reference yet (typeInfoObjects)
    if (typeInfoStop[0]) {
      if (diag.ok) {
        diag.ok = false;
        snprintf(diag.msg, sizeof diag.msg, "%s", typeInfoStop);
      }
      return false;
    }
    for (u32 i = 0; i < classes.n; i++)
      for (u32 k = 0; k < classes[i].sN; k++) {
        const StaticInfo& si = staticInfos[classes[i].sFrom + k];
        if (!si.isInline && !si.hasInit && !staticDefined(si.id)) {
          TGlobal g{Obj::ofVar(si.id), si.ty, prog.inits.n, 0};
          g.constant = true;
          prog.globals.push(g);
        }
      }
    // [class.dtor]/13: the plan of destruction of each class whose destructor is not trivial is pushed at its closing
    // brace (dtorPlanOf, S55: the snapshot's at each point, Env.dtorPlans), in the order of the classes
    // MODEL.md 9.1: an object with static storage duration that a constructor initializes dynamically, or
    // an element of an array or a member of an aggregate that one does, has not begun its construction
    // until then; [I] one initialized otherwise, or constant-initialized, is within its lifetime from the
    // program's start (TGlobal.unconstructed, declUnconstructed)
    for (u32 i = 0; i < prog.globals.n; i++) {
      TGlobal& g = prog.globals[i];
      if (!g.constant) g.unconstructed = declUnconstructed(g.initFrom, g.initN);
    }
    // [class.cdtor]/1: the classes of objects with a non-trivial constructor (Program.nontrivialCtors) are pushed at their
    // closing braces (dtorPlanOf, S55)
    // [class.virtual]/2: the final overriders in each polymorphic class, for the machine's virtual
    // calls ([expr.call]/2): how far up the final overrider's object is from the object of the
    // virtual function's class, and, for a covariant return type, the conversion of its result to the
    // virtual function's return type ([class.virtual]/9, [expr.call]/5)
    // (Env.vtables; S56: pushed at each class's closing brace, vtableOf, so the snapshot has them at each point)
    return true;
  }

  // Whether a typed expression odr-uses the variable `id` ([basic.def.odr]/5); mirrors
  // TExpr.odrUses in Elab.lean: `mode` 1 where the lvalue-to-rvalue conversion is applied to the
  // expression, 2 where it is a discarded-value expression without one.
  bool usableConst(lookup::VarId id) const {
    for (u32 i = 0; i < consts.n; i++)
      if (consts[i].id == id) return true;
    // [expr.const.init]/7: a constexpr variable is usable in constant expressions whatever its type
    for (u32 i = 0; i < cxVars.n; i++)
      if (cxVars[i] == id) return true;
    return false;
  }
  bool odrUses(u32 e, lookup::VarId id, int mode, u32 fuel) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Var: return x.obj == Obj::ofVar(id) && !(mode == 2 || (mode == 1 && usableConst(id)));
      case TK::Load: return odrUses(x.a, id, 1, fuel - 1);
      case TK::UCharValue: case TK::Member: return odrUses(x.a, id, mode, fuel - 1);
      // S75: the operand of a dynamic_cast whose result is the operand (/3, /4), as the operand (TK::DynCheck)
      case TK::DynCheck: return odrUses(x.a, id, mode, fuel - 1);
      case TK::RefGlv:
        if (prog.exprs[x.a].kind == TK::DynCheck && prog.exprs[prog.exprs[x.a].a].kind == TK::Addr)
          return odrUses(prog.exprs[prog.exprs[x.a].a].a, id, mode, fuel - 1);
        break;
      case TK::Deref:
        if (prog.exprs[x.a].kind == TK::Index && prog.exprs[prog.exprs[x.a].a].kind == TK::Decay)
          return odrUses(prog.exprs[prog.exprs[x.a].a].a, id, mode, fuel - 1) || odrUses(prog.exprs[x.a].b, id, 0, fuel - 1);
        break;
      case TK::Cond:
        if (x.flag) return odrUses(x.a, id, 0, fuel - 1) || odrUses(x.b, id, mode, fuel - 1) || odrUses(x.c, id, mode, fuel - 1);
        break;
      case TK::Comma: return odrUses(x.a, id, 2, fuel - 1) || odrUses(x.b, id, mode, fuel - 1);
      default: break;
    }
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++)
        if (odrUses(prog.args[x.argsFrom + i], id, 0, fuel - 1)) return true;
    if (x.kind == TK::Build || x.kind == TK::PlacementNew || x.kind == TK::NewObj || x.kind == TK::NewArray)
      for (u32 i = 0; i < x.argsN; i++)
        if (odrUses(prog.inits[x.argsFrom + i].e, id, 0, fuel - 1)) return true;
    if (x.kind == TK::Inherit || x.kind == TK::NewArray) {
      u64 lists[2] = {x.kind == TK::Inherit ? x.value : 0, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++)
          if (odrUses(prog.inits[u32(list >> 32) + i].e, id, 0, fuel - 1)) return true;
    }
    return odrUses(placeOf(x), id, 0, fuel - 1) || odrUses(x.a, id, 0, fuel - 1) || odrUses(x.b, id, 0, fuel - 1) ||
           odrUses(x.c, id, 0, fuel - 1);
  }
  bool stmtOdrUses(u32 sid, lookup::VarId id) const {
    if (sid == NONE) return false;
    const TStmt& x = prog.stmts[sid];
    if (x.kind == TS::Block || x.kind == TS::Group || x.kind == TS::Try)
      for (u32 i = 0; i < x.listN; i++)
        if (stmtOdrUses(prog.lists[x.listFrom + i], id)) return true;
    for (u32 i = 0; i < x.dN; i++)   // S79
      if (stmtOdrUses(prog.lists[x.dFrom + i], id)) return true;
    if (x.kind == TS::Try)
      for (u32 i = 0; i < x.hN; i++) {
        const THandler& h = prog.handlers[x.hFrom + i];
        for (u32 k = 0; k < h.initN; k++)
          if (odrUses(prog.inits[h.initFrom + k].e, id, 0, 1000000)) return true;
        for (u32 k = 0; k < h.bodyN; k++)
          if (stmtOdrUses(prog.lists[h.bodyFrom + k], id)) return true;
      }
    if (x.kind == TS::Decl)
      for (u32 i = 0; i < x.listN; i++)
        if (odrUses(prog.inits[x.listFrom + i].e, id, 0, 1000000)) return true;
    // [stmt.expr]/1: the expression of an expression statement is a discarded-value expression
    int mode = x.kind == TS::Expr ? 2 : 0;
    return odrUses(x.e, id, mode, 1000000) || odrUses(x.e2, id, 0, 1000000) || stmtOdrUses(x.s1, id) ||
           stmtOdrUses(x.s2, id) || stmtOdrUses(x.s3, id);
  }

  // Whether a function that is called is defined: a function that is not a member by one of its
  // declarations (or modelled), another by its definition (isDefined in finish, Elab.lean).
  bool implCallPass = false;   // the second pass of finish's check, for the implementation's functions
  bool calledDefined(lookup::FunId f) const {
    for (u32 i = 0; i < funs.n; i++)
      if (funs[i].fn == f) return funs[i].defined;
    return isDefined(f);
  }
  // The subobjects at `path` of type `ty` a destructor destroys, the last constructed first
  // (mirrors DtorPlan.partsOf in Elab.lean).
  // Env.dtorPlanOf, Env.dtorPlans, Env.nontrivialCtors in Elab.lean (S55): at the closing brace of the class `ci`, its plan
  // of destruction if its destructor is not trivial ([class.dtor]/13: the direct non-variant members in the reverse order
  // of their declaration, an array member's elements in the reverse order of their construction, then the base class
  // subobjects, the virtual base class subobjects last), and whether it has a non-trivial constructor ([class.cdtor]/1):
  // what the machine's constant mode reads in the snapshot at each later point, and the program at the end
  void dtorPlanOf(const ClassInfo& ci) {
    bool user = false;
    for (u32 k = 0; k < ci.cN; k++) {
      const CtorInfo& c = ctorAt(ci, k);
      user |= c.user || c.inh || (c.move && !c.inlined && !c.deleted);   // S91: a non-trivial move constructor
    }
    if (user || !ci.trivialDefault || !ci.trivialCopy) prog.nontrivialCtors.push(ci.id);
    if (ci.trivialDtor) return;
    DtorInfo d{ci.id, ci.userDtor ? ci.dtor : lookup::FunId{}};
    const ClassLayout* c = prog.layouts.cls(ci.id);
    if (c && c->dynamic) {
      d.ownersFrom = prog.args.n;
      d.ownersN = ci.ownersN;
      for (u32 k = 0; k < ci.ownersN; k++) prog.args.push(ownerData[ci.ownersFrom + k]);
      d.vownersFrom = prog.args.n;
      d.vownersN = ci.vownersN;
      for (u32 k = 0; k < ci.vownersN; k++) prog.args.push(ownerData[ci.vownersFrom + k]);
    }
    d.partsFrom = prog.dtorParts.n;
    if (c && !c->isUnion)
      for (u32 k = c->membersN; k > 0; k--) {
        if (c->isVirtualSlot(k - 1)) continue;
        u32 before = prog.dtorParts.n;
        dtorParts(Path().with(k - 1), prog.layouts.member(*c, k - 1), 1000);
        // a base class subobject of a class with a virtual base class is destroyed as such
        // (DtorPlan.subParts)
        const ClassLayout* bl = prog.layouts.cls(types[prog.layouts.member(*c, k - 1)].cls);
        if (k - 1 < c->nbases && bl && bl->vbasesN > 0)
          for (u32 q = before; q < prog.dtorParts.n; q++) prog.dtorParts[q].sub = true;
      }
    d.partsN = prog.dtorParts.n - d.partsFrom;
    // the members first, then the base class subobjects (DtorPlan.members)
    for (u32 q = d.partsFrom; c && q < prog.dtorParts.n; q++)
      if (prog.paths[prog.dtorParts[q].pathFrom] >= c->nbases) d.members++;
    // [class.dtor]/13: the virtual base class subobjects last, in the reverse order of their
    // construction, by the most derived object's destructor (DtorPlan.vparts)
    d.vpartsFrom = prog.dtorParts.n;
    for (u32 q = ci.vinitN; q > 0; q--) {
      ClassId v = vinitData[ci.vinitFrom + q - 1];
      if (classHasDtor(v)) dtorParts(Path().with(vbaseIndex(ci, v)), types.classT(v), 1000);
    }
    d.vpartsN = prog.dtorParts.n - d.vpartsFrom;
    prog.dtors.push(d);
  }
  bool classHasDtor(ClassId id) const {
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == id) return !classes[i].trivialDtor;
    return false;
  }
  void dtorParts(const Path& path, TypeId ty, u32 fuel) {
    if (fuel == 0) return;
    if (types[ty].kind == TyKind::Class && classHasDtor(types[ty].cls)) {
      if (path.overflow) pathOverflow = true;
      prog.dtorParts.push(DtorPart{prog.paths.n, path.n, types[ty].cls});
      for (u32 i = 0; i < path.n; i++) prog.paths.push(path.p[i]);
    } else if (types[ty].kind == TyKind::Array) {
      for (u32 i = types[ty].bound; i > 0; i--) dtorParts(path.with(i - 1), types[ty].inner, fuel - 1);
    }
  }
  // Whether an object of the class type `ty` has a reference member, of its own or of a subobject (a cell of
  // reference type; hasRefMember in Sequencing.lean).
  bool hasRefMember(TypeId ty) const {
    Vec<TypeId> cells;
    prog.layouts.cellTypes(types, ty, cells);
    bool any = false;
    for (u32 i = 0; i < cells.n; i++)
      if (types[cells[i]].kind == TyKind::Ref) any = true;
    free(cells.p);
    return any;
  }
  // [expr.call]/7, implementation-defined: whether a parameter of type `ty` is destroyed at the
  // end of the full-expression containing the call (mirrors paramAtEnd in Sequencing.lean): a class with a
  // destructor that is not trivial, or, since S45, with a reference member; under ParamEnd::AtExit (S46) none.
  bool paramAtEnd(TypeId ty) const {
    if (policy.paramEnd != ParamEnd::Itanium || types[ty].kind != TyKind::Class) return false;
    for (u32 i = 0; i < prog.dtors.n; i++)
      if (prog.dtors[i].cls == types[ty].cls) return true;
    return hasRefMember(ty);
  }

  // The sequencing step (mirrors formal/Cxx/Sema/Sequencing.lean, which lists the constructs and
  // their rules): every order the draft leaves open, an Unset Seq, becomes the policy's, so the
  // machine executes an order semantic analysis chose. [intro.execution]/16: a constant
  // initializer is evaluated as a core constant expression, in lexical order. It also decides
  // by the policy when each parameter is destroyed ([expr.call]/7).
  static bool openOrder(TK k) {
    switch (k) {
      // [intro.execution]/10: unsequenced operands
      case TK::FArith: case TK::FCmp: case TK::Arith: case TK::Cmp: case TK::PtrAdd: case TK::PtrDiff:
      case TK::PtrCmp: case TK::MemPtrCmp:
      // [expr.call]/8: indeterminately sequenced initializations of the parameters (S67: also of an allocation or
      // deallocation function's called by its operator-function-id)
      case TK::Call: case TK::MCall: case TK::Ctor: case TK::AllocCall: case TK::CallPtr:
      // [class.inhctor.init]/1: a single function call
      case TK::Inherit:
      // [over.match.oper]/2: the operands of an operator function called in operator notation, unsequenced
      // as those of the built-in == and != ([intro.execution]/10)
      case TK::OpCall:
        return true;
      default: return false;
    }
  }
  void seqExpr(u32 e, Seq o, u32 fuel) {
    if (e == NONE || fuel == 0) return;
    TExpr& x = prog.exprs[e];
    if (openOrder(x.kind) && x.seq == Seq::Unset) x.seq = o;
    // S65: the arguments of a replaceable form with a new-placement, indeterminately sequenced ([expr.call]/8), the bound's
    // evaluation among them for an array; the order left unset with fewer than two
    // S66: the placement argument of operator new[](std::size_t, void*) among them
    if ((x.kind == TK::NewObj || x.kind == TK::NewArray) && x.seq == Seq::Unset &&
        (x.a != NONE) + (x.kind == TK::NewArray && x.b != NONE) + (x.c != NONE) + (placeOf(x) != NONE) >= 2)
      x.seq = o;
    if (hasArgList(x.kind))
      for (u32 i = 0; i < x.argsN; i++) seqExpr(prog.args[x.argsFrom + i], o, fuel - 1);
    if (x.kind == TK::Build || x.kind == TK::PlacementNew || x.kind == TK::NewObj || x.kind == TK::NewArray)
      for (u32 i = 0; i < x.argsN; i++) seqExpr(prog.inits[x.argsFrom + i].e, o, fuel - 1);
    if (x.kind == TK::Inherit || x.kind == TK::NewArray) {
      u64 lists[2] = {x.kind == TK::Inherit ? x.value : 0, x.value2};
      for (u64 list : lists)
        for (u32 i = 0; i < u32(list); i++) seqExpr(prog.inits[u32(list >> 32) + i].e, o, fuel - 1);
    }
    seqExpr(placeOf(x), o, fuel - 1);
    seqExpr(x.a, o, fuel - 1);
    seqExpr(x.b, o, fuel - 1);
    seqExpr(x.c, o, fuel - 1);
  }
  void seqStmt(u32 id, Seq o) {
    if (id == NONE) return;
    const TStmt& x = prog.stmts[id];
    if (x.kind == TS::Block || x.kind == TS::Group || x.kind == TS::Try)
      for (u32 i = 0; i < x.listN; i++) seqStmt(prog.lists[x.listFrom + i], o);
    for (u32 i = 0; i < x.dN; i++) seqStmt(prog.lists[x.dFrom + i], o);   // S79
    if (x.kind == TS::Try)
      for (u32 i = 0; i < x.hN; i++) {
        const THandler& h = prog.handlers[x.hFrom + i];
        for (u32 k = 0; k < h.initN; k++) seqExpr(prog.inits[h.initFrom + k].e, o, 1000000);
        for (u32 k = 0; k < h.bodyN; k++) seqStmt(prog.lists[h.bodyFrom + k], o);
      }
    if (x.kind == TS::Decl)
      for (u32 i = 0; i < x.listN; i++) seqExpr(prog.inits[x.listFrom + i].e, o, 1000000);
    seqExpr(x.e, o, 1000000);
    seqExpr(x.e2, o, 1000000);
    seqStmt(x.s1, o);
    seqStmt(x.s2, o);
    seqStmt(x.s3, o);
  }
  bool sequence() {
    Seq o = policy.order == Order::RightToLeft ? Seq::Reversed : Seq::Written;
    // [except.handle]/8, [except.terminate]/2: whether the stack is unwound when no handler is found
    prog.unwindUncaught = policy.terminateUnwind == TerminateUnwind::Full;
    for (u32 i = 0; i < prog.funs.n; i++) {
      TFun& f = prog.funs[i];
      // [except.spec]/4, /8: a destructor's exception specification is non-throwing, and that of a function
      // declared `noexcept` (/2; only the implementation's headers have one); where the search for a handler
      // leaves its body, the policy says whether its own automatic objects are destroyed before
      // std::terminate ([except.handle]/7, [except.terminate]/2)
      f.nothrow = lookup::nonThrowing(prog.functions[f.fn]) || isNothrow(f.fn) ? (policy.terminateUnwind == TerminateUnwind::Full ? 1 : 0) : -1;
      for (u32 k = 0; k < f.bodyN; k++) seqStmt(prog.lists[f.bodyFrom + k], o);
      for (u32 k = 0; k < f.vbodyN; k++) seqStmt(prog.lists[f.vbodyFrom + k], o);
      for (u32 k = 0; k < f.initN; k++) seqExpr(prog.inits[f.initFrom + k].e, o, 1000000);
      for (u32 k = 0; k < f.vinitN; k++) seqExpr(prog.inits[f.vinitFrom + k].e, o, 1000000);
      for (u32 k = 0; k < f.paramsN; k++) prog.params[f.paramsFrom + k].atEnd = paramAtEnd(prog.params[f.paramsFrom + k].ty);
    }
    for (u32 i = 0; i < prog.globals.n; i++) {
      const TGlobal& g = prog.globals[i];
      for (u32 k = 0; k < g.initN; k++) seqExpr(prog.inits[g.initFrom + k].e, g.constant ? Seq::Written : o, 1000000);
    }
    // the exception a failed dynamic_cast to a reference type throws, elaborated at the end
    if (prog.badCast != NONE) seqExpr(prog.badCast, o, 1000000);
    // and the one a typeid of the null pointer value throws ([expr.typeid]/3)
    if (prog.badTypeid != NONE) seqExpr(prog.badTypeid, o, 1000000);
    if (prog.badArrayNewLength != NONE) seqExpr(prog.badArrayNewLength, o, 1000000);
    return true;
  }
  // S89 (Env.dtorOf, TExpr.odrFns, TStmt.odrFns, TFun.odrFns, TGlobal.odrFns, Env.implicitDef, Env.implicitUses, odrClosure in
  // Elab.lean): the functions odr-used in the program ([basic.def.odr]/8, /9, /12). The class by its ID only: the parser's
  // state, which completeness reads, is gone at the end.
  const ClassInfo* classAtEnd(ClassId id) const {
    for (u32 i = 0; i < classes.n; i++)
      if (classes[i].id == id) return &classes[i];
    return nullptr;
  }
  // the destructor that the destruction of an object of type `t` invokes, where it is not trivial ([class.dtor]/8)
  void dtorOfTy(TypeId t, Vec<lookup::FunId>& out) const {
    while (types[t].kind == TyKind::Array) t = types[t].inner;
    if (types[t].kind != TyKind::Class) return;
    const ClassInfo* c = classAtEnd(types[t].cls);
    if (c && !c->trivialDtor) out.push(c->dtor);
  }
  // the destructors of the parameters of class type of a function called ([expr.call]/7)
  void paramDtors(lookup::FunId f, Vec<lookup::FunId>& out) const {
    if (f.v >= prog.functions.size()) return;
    const lookup::Fun& k = prog.functions.v[f.v];
    if (k.tag == lookup::FunKind::Dtor) return;
    for (u32 i = 0; i < k.params.n; i++) dtorOfTy(prog.functions.poolTy.p[k.params.from + i], out);
  }
  void exprOdr(u32 e, Vec<lookup::FunId>& out, u32 fuel = 1000000) {
    if (e == NONE || fuel == 0) return;
    const TExpr& x = prog.exprs[e];
    if (x.kind == TK::Call || (x.kind == TK::MCall && x.vcall == 0) || x.kind == TK::Ctor || x.kind == TK::Inherited) {
      out.push(x.fn);
      paramDtors(x.fn, out);
    } else if (x.kind == TK::MCall || x.kind == TK::Inherit) {
      paramDtors(x.fn, out);
    } else if (x.kind == TK::Temp || x.kind == TK::Extend || x.kind == TK::ThrowE || x.kind == TK::Done) {
      dtorOfTy(TypeId(x.value), out);
    } else if (x.kind == TK::NewArray) {
      dtorOfTy(prog.newArrs[x.value].elem, out);
    } else if ((x.kind == TK::DeleteObj || x.kind == TK::DeleteArray) && x.flag) {
      out.push(x.fn);
    } else if (x.kind == TK::DtorCall) {
      out.push(x.fn);
    } else if (x.kind == TK::FnAddr) {
      // S92: a function named other than to call it is odr-used ([basic.def.odr]/4, /8)
      out.push(x.fn);
    } else if (x.kind == TK::CallPtr) {
      // S92: the destructors of the parameters of its function type ([expr.call]/7)
      for (u32 k = 0; k < types[TypeId(x.value)].psN; k++) dtorOfTy(types.param(TypeId(x.value), k), out);
    }
    Vec<u32> ks;
    kidsOf(e, ks);
    for (u32 i = 0; i < ks.n; i++) exprOdr(ks[i], out, fuel - 1);
  }
  void stmtOdr(u32 id, TypeId ret, Vec<lookup::FunId>& out) {
    if (id == NONE) return;
    const TStmt& x = prog.stmts[id];
    if (x.kind == TS::StaticInit) return;   // a block variable's initializations and destruction are its global's
    if (x.kind == TS::Block || x.kind == TS::Group || x.kind == TS::Try)
      for (u32 i = 0; i < x.listN; i++) stmtOdr(prog.lists[x.listFrom + i], ret, out);
    for (u32 i = 0; i < x.dN; i++) stmtOdr(prog.lists[x.dFrom + i], ret, out);
    if (x.kind == TS::Try)
      for (u32 i = 0; i < x.hN; i++) {
        const THandler& h = prog.handlers[x.hFrom + i];
        for (u32 k = 0; k < h.initN; k++) exprOdr(prog.inits[h.initFrom + k].e, out);
        if (h.hasVar) dtorOfTy(h.varTy, out);
        if (h.hasTemp) dtorOfTy(h.tempTy, out);
        for (u32 k = 0; k < h.bodyN; k++) stmtOdr(prog.lists[h.bodyFrom + k], ret, out);
      }
    if (x.kind == TS::Decl) {
      for (u32 i = 0; i < x.listN; i++) exprOdr(prog.inits[x.listFrom + i].e, out);
      dtorOfTy(x.ty, out);
    }
    exprOdr(x.e, out);
    // [stmt.return]/3: the destructor of the result object is potentially invoked
    if (x.kind == TS::Return && x.e != NONE) dtorOfTy(ret, out);
    exprOdr(x.e2, out);
    stmtOdr(x.s1, ret, out);
    stmtOdr(x.s2, ret, out);
    stmtOdr(x.s3, ret, out);
  }
  void funOdr(const TFun& f, Vec<lookup::FunId>& out) {
    for (u32 k = 0; k < f.vinitN; k++) exprOdr(prog.inits[f.vinitFrom + k].e, out);
    for (u32 k = 0; k < f.initN; k++) exprOdr(prog.inits[f.initFrom + k].e, out);
    for (u32 k = 0; k < f.finishN; k++) exprOdr(prog.inits[f.finishFrom + k].e, out);
    for (u32 k = 0; k < f.vbodyN; k++) stmtOdr(prog.lists[f.vbodyFrom + k], f.ret, out);
    for (u32 k = 0; k < f.bodyN; k++) stmtOdr(prog.lists[f.bodyFrom + k], f.ret, out);
  }
  // a special member function implicitly defined where it is odr-used: not user-provided ([dcl.fct.def.default]/5)
  bool implicitDef(lookup::FunId f) const {
    for (u32 i = 0; i < classes.n; i++) {
      const ClassInfo& ci = classes[i];
      for (u32 k = 0; k < ci.cN; k++)
        if (ctorAt(ci, k).fn == f && !ctorAt(ci, k).user && !ctorAt(ci, k).inh) return true;
      for (u32 k = 0; k < ci.aN; k++)
        if (assignInfos[ci.aFrom + k].fn == f && !assignInfos[ci.aFrom + k].user) return true;
      if (ci.dtor == f && !ci.userDtor) return true;
    }
    return false;
  }
  // what the implicit definition of `f` odr-uses: its definition's functions, a destructor's subobjects' destructors
  void implicitUses(lookup::FunId f, Vec<lookup::FunId>& out) {
    if (!implicitDef(f)) return;
    for (u32 i = 0; i < prog.funs.n; i++)
      if (prog.funs[i].fn == f) funOdr(prog.funs[i], out);
    for (u32 i = 0; i < prog.dtors.n; i++) {
      const DtorInfo& d = prog.dtors[i];
      const ClassInfo* c = classAtEnd(d.cls);
      if (!c || !(c->dtor == f)) continue;
      for (u32 q = 0; q < d.partsN; q++) dtorOfTy(types.classT(prog.dtorParts[d.partsFrom + q].cls), out);
      for (u32 q = 0; q < d.vpartsN; q++) dtorOfTy(types.classT(prog.dtorParts[d.vpartsFrom + q].cls), out);
    }
  }
  // the closure of `todo` under implicitUses, each function once, in the order found
  void odrClosure(Vec<lookup::FunId>& todo, Vec<lookup::FunId>& seen) {
    for (u32 i = 0; i < todo.n; i++) {
      lookup::FunId f = todo[i];
      bool have = false;
      for (u32 k = 0; k < seen.n && !have; k++) have = seen[k] == f;
      if (have) continue;
      seen.push(f);
      implicitUses(f, todo);
    }
  }
};

}  // namespace

namespace {
struct SemaSink : DeclSink {
  Sema& s;
  explicit SemaSink(Sema& x) : s(x) {}
  bool decls(const lookup::State& lk) override { return s.decls(lk); }
  bool needsLibrary() override { return s.needsLibrary(); }
  bool end() override { return s.end(); }
};
}  // namespace

bool translate(const Target& t, const Dialect& dialect, const Policy& policy, const Vec<lex::Token>& toks,
               Types& types, Ast& ast, Program& prog, Diag& diag, const LookupOptions* opts,
               const Vec<lex::Token>* lib) {
  // the program's tokens, then the library's unit's: one vector, since the typed tree names literals by
  // their tokens' positions
  Vec<lex::Token> all;
  for (u32 i = 0; i < toks.n; i++) all.push(toks[i]);
  if (lib)
    for (u32 i = 0; i < lib->n; i++) all.push((*lib)[i]);
  Sema s(t, dialect, policy, ast, all, types, prog, diag);
  SemaSink sink(s);
  // the orders the draft leaves open are decided by the policy once the program is complete
  return parse(all, types, ast, diag, &sink, opts, toks.n) && s.finish() && s.sequence();
}

}  // namespace lang
