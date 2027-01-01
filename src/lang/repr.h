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
  // S81: [basic.indet]/1's rule: any indeterminate byte makes the value indeterminate, else any byte the machine does not know
  // not known, else any erroneous byte erroneous (S80: all of them)
  bool anyI = false, anyO = false, anyE = false;
  for (u32 k = 0; k < n; k++) {
    anyI = anyI || bs[k].k == BK::Indet;
    anyO = anyO || bs[k].k == BK::Opaque;
    anyE = anyE || bs[k].k == BK::Err;
  }
  if (anyI) { d.k = DK::Indet; return d; }
  if (anyO) return d;
  if (anyE) { d.k = DK::Err; return d; }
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
  // S81 (Leaf.field): of a bit-field, the bit within its first byte at which it starts and its width (plain false).
  bool field = false;
  u32 sh = 0, w = 0;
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

// S81: the bits of bytes, the bit-fields' and the padding's (Repr.lean's S81 part, MODEL.md 9.1's S81 [D]); policy entry
// (DESIGN.md components 1 and 9, [class.bit]/1): a bit-field's bits start at bit `sh` of the byte at its offset, counted from the
// least significant bit, little-endian across bytes; its value's base-2 representation modulo 2^width.
// Bit (Repr.Bit): a known 0 or 1, indeterminate, erroneous, opaque.
enum class BitK : u8 { Zero, One, Indet, Err, Opaque };
// Pad (Repr.Pad): the state of padding bits; S84: also Byte, the bits of the byte `v` (1 to 255; 0 is Zero, Pad::ofByte), and
// WideStore, not known as Opaque, the extra bits of a bit-field wider than its type after a store to it (MODEL.md 9.1's S84 [D]).
enum class PadK : u8 { Zero, Err, Indet, Opaque, Byte, WideStore };
struct Pad {
  PadK k = PadK::Opaque;
  u8 v = 0;
  static const Pad Zero, Err, Indet, Opaque, WideStore;
  static constexpr Pad ofByte(u64 b) { return (b & 255) == 0 ? Pad{PadK::Zero, 0} : Pad{PadK::Byte, static_cast<u8>(b & 255)}; }
  bool operator==(const Pad& o) const { return k == o.k && v == o.v; }
  bool operator!=(const Pad& o) const { return !(*this == o); }
};
inline constexpr Pad Pad::Zero{PadK::Zero, 0};
inline constexpr Pad Pad::Err{PadK::Err, 0};
inline constexpr Pad Pad::Indet{PadK::Indet, 0};
inline constexpr Pad Pad::Opaque{PadK::Opaque, 0};
inline constexpr Pad Pad::WideStore{PadK::WideStore, 0};
// Pad.bit: the state of padding bit j (0 the least significant of its byte).
inline BitK padBit(Pad p, u32 j) {
  switch (p.k) {
  case PadK::Zero: return BitK::Zero;
  case PadK::Err: return BitK::Err;
  case PadK::Indet: return BitK::Indet;
  case PadK::Byte: return ((p.v >> j) & 1) ? BitK::One : BitK::Zero;
  default: return BitK::Opaque;
  }
}
// Byte.bitAt: bit k (0 the least significant) of a byte.
inline BitK bitAt(Byte b, u32 k) {
  switch (b.k) {
  case BK::Val: return ((b.v >> k) & 1) ? BitK::One : BitK::Zero;
  case BK::Indet: return BitK::Indet;
  case BK::Err: return BitK::Err;
  default: return BitK::Opaque;
  }
}
// bitsState ([basic.indet]/1's rule): indeterminate if any bit is, else opaque if any is, else erroneous if any is, else the value
// the bits represent (at most 64 of them).
inline Decoded bitsState(const BitK* bs, u32 n) {
  Decoded d;
  bool ind = false, opq = false, er = false;
  u64 x = 0;
  for (u32 k = 0; k < n; k++) {
    ind = ind || bs[k] == BitK::Indet;
    opq = opq || bs[k] == BitK::Opaque;
    er = er || bs[k] == BitK::Err;
    if (bs[k] == BitK::One && k < 64) x |= 1ull << k;
  }
  if (ind) d.k = DK::Indet;
  else if (opq) d.k = DK::Opaque;
  else if (er) d.k = DK::Err;
  else {
    d.k = DK::Val;
    d.v = x;
  }
  return d;
}
// ofBits: the byte whose eight bits are bs, by bitsState.
inline Byte ofBits(const BitK* bs) {
  Decoded d = bitsState(bs, 8);
  Byte y;
  if (d.k == DK::Val) {
    y.k = BK::Val;
    y.v = (u8)d.v;
  } else if (d.k == DK::Indet) y.k = BK::Indet;
  else if (d.k == DK::Err) y.k = BK::Err;
  return y;
}
// fieldBits: bit k of a bit-field of width w whose cell holds s: of the value modulo 2^w (two's complement).
inline BitK fieldBit(u32 w, Scalar s, u32 k) {
  if (k >= w) return BitK::Opaque;
  switch (s.k) {
  case SK::Int: return (k < 64 && ((s.v >> k) & 1)) ? BitK::One : BitK::Zero;
  case SK::Indet: return BitK::Indet;
  case SK::Err: return BitK::Err;
  default: return BitK::Opaque;
  }
}
// decodeField: the value of a bit-field of type ty and width w (at most 64) whose bits are bs.
inline Decoded decodeField(const Target& t, const Types& types, const Layouts& L, TypeId ty, u32 w, const BitK* bs) {
  Decoded d;
  Basic b;
  if (!reprBasic(types, L, ty, b) || w == 0 || w > 64) return d;
  d = bitsState(bs, w);
  if (d.k != DK::Val) return d;
  u64 x = d.v;
  if (b == Basic::Bool) {
    d.k = x <= 1 ? DK::Val : DK::Invalid;
    return d;
  }
  if (isSignedBasic(t, b) && w < 64 && ((x >> (w - 1)) & 1)) x |= ~0ull << w;
  d.v = x;
  return d;
}
// leafBit: bit i of the region (from the least significant bit of byte 0) of the leaf, if it holds it.
inline bool leafBit(const Target& t, const Types& types, const Layouts& L, const Leaf& lf, u64 i, BitK& out) {
  if (lf.field) {
    u64 st = 8 * lf.off + lf.sh;
    // S82: only its value bits; the extra bits of one wider than its type are padding bits (Layouts.valueWidth)
    u32 vw = L.valueWidth(t, types, lf.ty, lf.w);
    if (st <= i && i < st + vw) {
      out = fieldBit(vw, lf.val, static_cast<u32>(i - st));
      return true;
    }
    return false;
  }
  u64 sz = sizeOf(t, types, L, lf.ty);
  if (8 * lf.off <= i && i < 8 * (lf.off + sz)) {
    out = BitK::Opaque;
    if (lf.plain) {
      Byte tmp[16];
      u32 n = encode(t, types, L, lf.ty, lf.val, tmp);
      u64 bi = i / 8 - lf.off;
      if (bi < n && n <= 16) out = bitAt(tmp[bi], static_cast<u32>(i % 8));
    }
    return true;
  }
  return false;
}
// regionBytesP: regionBytes with bit-fields and padding (pad(x) the padding state of byte x).
template <class PadF>
inline void regionBytesP(const Target& t, const Types& types, const Layouts& L, const Leaf* leaves, u32 nl, PadF pad, u64 s,
                         u64 e, Byte* out) {
  for (u64 x = s; x < e; x++) {
    bool done = false;
    for (u32 i = 0; i < nl && !done; i++) {
      if (leaves[i].field) continue;
      u64 sz = sizeOf(t, types, L, leaves[i].ty);
      if (leaves[i].off <= x && x < leaves[i].off + sz) {
        Byte y;
        if (leaves[i].plain) {
          Byte tmp[16];
          u32 n = encode(t, types, L, leaves[i].ty, leaves[i].val, tmp);
          if (x - leaves[i].off < n && n <= 16) y = tmp[x - leaves[i].off];
        }
        out[x - s] = y;
        done = true;
      }
    }
    if (done) continue;
    BitK bs[8];
    Pad p = pad(x);
    for (u32 j = 0; j < 8; j++) {
      bs[j] = padBit(p, j);
      for (u32 i = 0; i < nl; i++) {
        BitK b;
        if (leafBit(t, types, L, leaves[i], 8 * x + j, b)) {
          bs[j] = b;
          break;
        }
      }
    }
    out[x - s] = ofBits(bs);
  }
}
// regionBits: n bits of the region from bit i on, as regionBytesP computes them.
template <class PadF>
inline void regionBits(const Target& t, const Types& types, const Layouts& L, const Leaf* leaves, u32 nl, PadF pad, u64 i, u32 n,
                       BitK* out) {
  for (u32 j = 0; j < n; j++) {
    u64 b = i + j, x = b / 8;
    bool done = false;
    for (u32 k = 0; k < nl && !done; k++) {
      if (leaves[k].field) continue;
      u64 sz = sizeOf(t, types, L, leaves[k].ty);
      if (leaves[k].off <= x && x < leaves[k].off + sz) {
        Byte y;
        if (leaves[k].plain) {
          Byte tmp[16];
          u32 m = encode(t, types, L, leaves[k].ty, leaves[k].val, tmp);
          if (x - leaves[k].off < m && m <= 16) y = tmp[x - leaves[k].off];
        }
        out[j] = bitAt(y, static_cast<u32>(b % 8));
        done = true;
      }
    }
    if (done) continue;
    out[j] = padBit(pad(x), static_cast<u32>(b % 8));
    for (u32 k = 0; k < nl; k++) {
      BitK v;
      if (leafBit(t, types, L, leaves[k], b, v)) {
        out[j] = v;
        break;
      }
    }
  }
}

}  // namespace lang::repr
