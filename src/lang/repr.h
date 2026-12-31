#pragma once
#include "lang.h"

// S80: the object representations of scalar objects ([basic.types.general]/2), computed on demand from the machine's cells, one
// per scalar (MODEL.md 9.1's S80 [D]: no byte-level cells). Mirrors formal/Cxx/Sema/Repr.lean; its policy entries (DESIGN.md
// components 1 and 9): the byte order little-endian (Target::littleEndian); an integer type's base-2 representation modulo 2^N
// ([basic.fundamental]/3, /5), an enumeration its underlying type's ([dcl.enum]/9); bool that of unsigned char, false 0 and
// true 1; a floating-point type its encoding (formatOf); pointers, pointers to members, std::nullptr_t, records of the dynamic
// type, bit-fields, padding and storage of objects outside their lifetime opaque.
namespace lang::repr {

// Byte (Repr.Byte): a value 0 to 255, indeterminate, erroneous, or opaque.
enum class BK : u8 { Val, Indet, Err, Opaque };
struct Byte {
  BK k = BK::Opaque;
  u8 v = 0;
};
// Scalar (Repr.Scalar): what a scalar's cell holds.
enum class SK : u8 { Int, Indet, Err, Opaque };
struct Scalar {
  SK k = SK::Opaque;
  u64 v = 0;   // an integer's bits (sign- or zero-extended) or a floating-point encoding
};

// reprBasic: the basic type whose representation a scalar type has, if modelled.
inline bool reprBasic(const Types& types, const Layouts& L, TypeId ty, Basic& b) {
  const Type& x = types[ty];
  if (x.kind == TyKind::Basic) {
    if (x.basic == Basic::Void || x.basic == Basic::NullptrT) return false;
    b = x.basic;
    return true;
  }
  if (x.kind == TyKind::Enum) {
    b = Basic::Int;
    for (u32 i = 0; i < L.enums.n; i++)
      if (L.enums[i].id == x.enm) b = L.enums[i].underlying;
    return true;
  }
  return false;
}
inline u64 sizeOf(const Target& t, const Types& types, const Layouts& L, TypeId ty) {
  u64 sz = 0, al = 0;
  L.sizeAlign(t, types, ty, sz, al);
  return sz;
}

// encode: the sizeof(ty) bytes of the object representation, into out (at most 16 bytes are ever asked for a scalar).
inline u32 encode(const Target& t, const Types& types, const Layouts& L, TypeId ty, Scalar s, Byte* out) {
  u32 n = (u32)sizeOf(t, types, L, ty);
  Basic b;
  bool m = reprBasic(types, L, ty, b);
  for (u32 k = 0; k < n; k++) {
    Byte y;
    if (m && s.k == SK::Int) {
      u32 sh = t.littleEndian ? k : n - 1 - k;
      y.k = BK::Val;
      y.v = sh < 8 ? (u8)(s.v >> (8 * sh)) : 0;
    } else if (s.k == SK::Indet) y.k = BK::Indet;
    else if (s.k == SK::Err) y.k = BK::Err;
    out[k] = y;
  }
  return n;
}

// A basic type, for out-parameters of reprBasic.
struct Basic_ { Basic b = Basic::Int; };

// Decoded (Repr.Decoded); Invalid: no value of the type has the bytes, whose value `v` is.
enum class DK : u8 { Val, Indet, Err, Invalid, Opaque };
struct Decoded {
  DK k = DK::Opaque;
  u64 v = 0;
};
// decode: the value with the object representation bs of n bytes ([bit.cast]/2's rule).
inline Decoded decode(const Target& t, const Types& types, const Layouts& L, TypeId ty, const Byte* bs, u32 n) {
  Decoded d;
  Basic b;
  if (!reprBasic(types, L, ty, b)) return d;
  u32 sz = (u32)sizeOf(t, types, L, ty);
  if (n != sz || sz == 0 || sz > 8) return d;
  bool allI = true, allE = true, allV = true;
  for (u32 k = 0; k < n; k++) {
    allI = allI && bs[k].k == BK::Indet;
    allE = allE && bs[k].k == BK::Err;
    allV = allV && bs[k].k == BK::Val;
  }
  if (allI) { d.k = DK::Indet; return d; }
  if (allE) { d.k = DK::Err; return d; }
  if (!allV) return d;
  u64 x = 0;
  for (u32 k = 0; k < n; k++) {
    u32 sh = t.littleEndian ? k : n - 1 - k;
    x |= (u64)bs[k].v << (8 * sh);
  }
  if (b == Basic::Bool) {
    d.k = x <= 1 ? DK::Val : DK::Invalid;
    d.v = x;
    return d;
  }
  d.k = DK::Val;
  if (!isFloating(b) && isSignedBasic(t, b) && n < 8 && (x >> (8 * n - 1)) & 1) x |= ~0ull << (8 * n);
  d.v = x;
  return d;
}

// Leaf (Repr.Leaf): a scalar object within its lifetime at byte offset off.
struct Leaf {
  u64 off = 0;
  TypeId ty{};
  Scalar val;
  bool plain = true;
};
// regionBytes: the bytes from s to e (into out) of the storage the leaves occupy.
inline void regionBytes(const Target& t, const Types& types, const Layouts& L, const Leaf* leaves, u32 nl, u64 s, u64 e,
                        Byte* out) {
  for (u64 x = s; x < e; x++) {
    Byte y;
    for (u32 i = 0; i < nl; i++) {
      u64 sz = sizeOf(t, types, L, leaves[i].ty);
      if (leaves[i].off <= x && x < leaves[i].off + sz) {
        if (leaves[i].plain) {
          Byte tmp[16];
          u32 n = encode(t, types, L, leaves[i].ty, leaves[i].val, tmp);
          if (x - leaves[i].off < n && n <= 16) y = tmp[x - leaves[i].off];
        }
        break;
      }
    }
    out[x - s] = y;
  }
}

}  // namespace lang::repr
