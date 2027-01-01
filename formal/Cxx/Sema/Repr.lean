import Cxx.Sema.Types
/-! S80: the object representations of scalar objects ([basic.types.general]/2: "the sequence of N unsigned char objects taken up
by a non-bit-field complete object of type T, where N equals sizeof(T)"), computed on demand from the machine's cells, one per
scalar (MODEL.md 9.1's S80 [D]: no byte-level cells; considered: an array of bytes per allocation, deferred with build order
step 4 because of pointers' provenance, bit-fields and the memory locations the detection of unsequenced accesses uses).

Policy entries (implementation-defined, DESIGN.md components 1 and 9; checked for x86-64 Linux and arm64 Darwin from clang's
target descriptions, both "e-" data layouts):
- the byte order ([intro.memory]/1 fixes none): little-endian, byte 0 the least significant (`Target.littleEndian`);
- integer types: the base-2 representation of [basic.fundamental]/5 modulo 2^N in N/8 bytes, a signed type's that of the
  congruent value of the corresponding unsigned type (/3); a type with an underlying type, an enumeration among them, its
  underlying type's ([basic.fundamental]/6, [dcl.enum]/9);
- `bool` ([basic.fundamental]/10: the representation of "an implementation-defined unsigned integer type"): that of `unsigned
  char`, `false` 0 and `true` 1, no other byte a value of `bool`;
- the floating-point types ([basic.fundamental]/12): their encodings in the policy's interchange formats (`Basic.format`:
  binary32, binary64, `long double` as the target says), which the machine already holds as natural numbers (`FloatArith`);
- not modelled, so opaque: pointers, pointers to members, `std::nullptr_t` and the records of the dynamic type (their bytes
  need provenance, byte-level memory), bit-fields, padding, and the storage of objects whose lifetime ended. -/
namespace Cxx.Repr

/-- The state of one byte of an object representation. -/
inductive Byte where
  /-- A byte with the value `n` (0 to 255). -/
  | val : Nat → Byte
  /-- A byte of an object whose value is indeterminate ([basic.indet]/1). -/
  | indet
  /-- A byte of an object whose value is erroneous ([basic.indet]/1). -/
  | err
  /-- A byte whose value the machine does not know: padding, a bit-field's, an opaque representation's, storage no object
  within its lifetime occupies. -/
  | opaque
  deriving DecidableEq, Repr, Inhabited

/-- What the machine's cell of a scalar holds, for `encode`. -/
inductive Scalar where
  /-- An integer, `bool` or enumeration value, or the encoding of a floating-point value. -/
  | int : Int → Scalar
  | indet
  | err
  /-- A pointer, a pointer to member, `std::nullptr_t`'s value, a record of the dynamic type. -/
  | opaque
  deriving DecidableEq, Repr

/-- The basic type whose representation a scalar type of the subset has, if the policy models it: an arithmetic type its own,
an enumeration its underlying type's ([dcl.enum]/9, `Layouts.enums`); none for `void`, `std::nullptr_t` and the compound types. -/
def reprBasic (L : Layouts) : Ty → Option Basic
  | .basic .void | .basic .nullptrT => none
  | .basic b => some b
  | .enumT id => some ((L.enums.lookup id).getD .int)
  | _ => none

/-- The number of bytes of an object of type `ty` (`sizeof`, [expr.sizeof]). -/
def size (t : Target) (L : Layouts) (ty : Ty) : Nat := (L.sizeAlign t ty).1

/-- The `n` bytes of the natural number `x` modulo 2^(8n), the least significant first. -/
def leBytes : Nat → Nat → List Nat
  | 0, _ => []
  | n + 1, x => x % 256 :: leBytes n (x / 256)

/-- Policy: the `n` bytes representing the natural number `x` (less than 2^(8n)), in the target's byte order. -/
def natBytes (t : Target) (n x : Nat) : List Nat :=
  if t.littleEndian then leBytes n x else (leBytes n x).reverse

/-- The natural number the bytes `bs` represent, in the target's byte order (`natBytes`'s inverse). -/
def bytesNat (t : Target) (bs : List Nat) : Nat :=
  (if t.littleEndian then bs else bs.reverse).foldr (fun b acc => b + 256 * acc) 0

/-- The natural number whose `n` bytes represent the value `v` of the basic type `b`: an integer's base-2 representation
modulo 2^(8n) ([basic.fundamental]/3, /5), a floating-point value's encoding. -/
def repOf (b : Basic) (n : Nat) (v : Int) : Nat :=
  if b.isFloating then v.toNat else (v.emod (2 ^ (8 * n))).toNat

/-- The object representation of a scalar object of type `ty` whose cell holds `s`: `sizeof(ty)` bytes. -/
def encode (t : Target) (L : Layouts) (ty : Ty) (s : Scalar) : List Byte :=
  let n := size t L ty
  match reprBasic L ty, s with
  | some b, .int v => (natBytes t n (repOf b n v)).map .val
  | _, .indet => List.replicate n .indet
  | _, .err => List.replicate n .err
  | _, _ => List.replicate n .opaque

/-- A known byte's value (0 for the others, which `decode` never reads). -/
def byteNat : Byte → Nat
  | .val v => v
  | _ => 0

/-- Whether a byte is known. -/
def isVal : Byte → Bool
  | .val _ => true
  | _ => false

/-- What `decode` gives. -/
inductive Decoded where
  /-- The value with that value representation (a floating-point value's encoding). -/
  | val : Int → Decoded
  | indet
  | err
  /-- [conv.lval]/3: "the bits in the value representation ... are not valid for the object's type": no value of the type has
  them (a `bool` byte other than 0 and 1), with the bytes' value. -/
  | invalid : Nat → Decoded
  /-- Bytes the machine does not know, or a type whose representation is not modelled. -/
  | opaque
  deriving DecidableEq, Repr

/-- The value of type `ty` with the object representation `bs` (`sizeof(ty)` bytes), by [bit.cast]/2's rule, which
[obj.lifetime]/5 also uses: known bytes give the value with that value representation, or none (`invalid`); S81: by [basic.indet]/1,
an indeterminate byte an indeterminate value, else an erroneous byte an erroneous value (S80: all of them). -/
def decode (t : Target) (L : Layouts) (ty : Ty) (bs : List Byte) : Decoded :=
  let n := size t L ty
  match reprBasic L ty with
  | none => .opaque
  | some b =>
    if bs.length != n || n == 0 then .opaque
    -- S81: [basic.indet]/1's rule, any indeterminate byte (an indeterminate bit of the value representation) making the value
    -- indeterminate, else any byte the machine does not know making it not known, else any erroneous byte erroneous (before S81
    -- all indeterminate or all erroneous bytes only, a mix not known)
    else if bs.any (· == .indet) then .indet
    else if bs.any (· == .opaque) then .opaque
    else if bs.any (· == .err) then .err
    else
      let x := bytesNat t (bs.map byteNat)
      if b == .bool then (if x ≤ 1 then .val x else .invalid x)
      else if b.isFloating then .val x
      else if b.isSigned t && x ≥ 2 ^ (8 * n - 1) then .val (x - 2 ^ (8 * n)) else .val x

/-- A scalar object within its lifetime in a region of storage, at byte offset `off`: its type, its cell's state, and whether
its bytes are its object representation (`plain`: not a bit-field, whose bits [basic.types.general]/2 counts, nor a reference). -/
structure Leaf where
  off : Nat
  ty : Ty
  val : Scalar
  plain : Bool
  /-- S81: of a bit-field, the bit within its first byte at which it starts and its width ([class.bit]/1; `plain` false). -/
  field : Option (Nat × Nat) := none
  deriving Repr

/-- The bytes from `s` to `e` of a region of storage the scalar objects `leaves` occupy: each byte the one of the object
representation of the object covering it, opaque where none does or the object is a bit-field or a reference (padding, storage of
objects outside their lifetime). -/
def regionBytes (t : Target) (L : Layouts) (leaves : List Leaf) (s e : Nat) : List Byte :=
  (List.range (e - s)).map fun k =>
    let x := s + k
    match leaves.find? (fun lf => lf.off ≤ x && x < lf.off + size t L lf.ty) with
    | some lf => if lf.plain then (encode t L lf.ty lf.val).getD (x - lf.off) .opaque else .opaque
    | none => .opaque

/-- The value an access through a glvalue of the narrow character type `to` (`char` or `unsigned char`) reads of the byte `b`:
the value of `to` whose representation it is ([basic.fundamental]/7: each bit pattern a distinct value). -/
def byteValue (t : Target) (to : Basic) : Byte → Decoded
  | .val n => .val (convertInt t to n)
  | .indet => .indet
  | .err => .err
  | .opaque => .opaque


/-! S81: the bits of bytes, the bit-fields' and the padding's (MODEL.md 9.1's S81 [D]: a byte whose bits are in different states is
computed as its eight bits, least significant first, from the bit-fields' cells and the padding state, and read by
[basic.indet]/1's rule; considered: a value with masks of its indeterminate, erroneous and opaque bits, which states the same
facts less directly).

Policy entry (implementation-defined, [class.bit]/1: "Allocation of bit-fields within a class object is implementation-defined";
DESIGN.md components 1 and 9; checked for x86-64 Linux by the psABI's "bit-fields are allocated from right to left" and for arm64
Darwin by AAPCS64's "For little-endian data types K(F) is the offset from the least significant bit of the container to the least
significant bit of the bit-field", and for both by clang's code for a store, `x.b = 9` an `or` of 72 into a little-endian load): a
bit-field's bits start at bit `ClassLayout.bitShifts` of the byte at its offset, counted from the least significant bit, and go on
through the following bytes in the target's byte order (`Layouts.fieldStep` counts bits so); its value's base-2 representation
modulo 2^width (`bitValue`'s store value, a signed one's two's complement), `bool`'s 0 and 1. S82: a bit-field wider than its
type has the width of its type of value bits, from that bit on (`Layouts.valueWidth`), then its extra bits, padding bits
([class.bit]/1, [basic.types.general]/2), which no leaf holds (`leafBit`): a byte holding them reads them as the padding state the
caller gives (MODEL.md 9.1's S82 [I], docs/UNCLEAR.md). -/

/-- S81: the state of one bit of an object representation. -/
inductive Bit where
  /-- A bit with a known value. -/
  | val : Bool → Bit
  /-- A bit of an object whose value is indeterminate, or padding with indeterminate values ([basic.indet]/1). -/
  | indet
  /-- A bit of an object whose value is erroneous, or padding with erroneous values ([basic.indet]/1). -/
  | err
  /-- A bit whose state the machine does not know. -/
  | opaque
  deriving DecidableEq, Repr, Inhabited

/-- S81: the state of padding bits, which no scalar object's value representation holds ([basic.types.general]/2): zero (static
storage duration, [basic.start.static]/2, and zero-initialization, [dcl.init.general]/5: "its padding bits are initialized to zero
bits"), erroneous (automatic storage duration, [basic.indet]/1), indeterminate (dynamic storage duration), or not known to the
machine. S84: also padding bits with the values of a byte's bits, and a not-known state that says why. -/
inductive Pad where
  | zero
  | err
  | indet
  | opaque
  /-- S84 (MODEL.md 9.1's S84 [D]): padding bits whose values are the bits of `v` (1 to 255; a byte of value 0 is `zero`,
  `Pad.ofByte`) at their positions within the byte, which an object implicit object creation created has where the storage held a
  byte with a value ([obj.lifetime]/5: "The object representation of a is the contents of the storage prior to the call"; MODEL.md
  9.4's S84 [I]). Bit `j` of the byte is `v`'s bit `j`, a value bit of an object there its own (`leafBit`). -/
  | byte : Nat → Pad
  /-- S84: not known, as `opaque`, because they are the extra bits of a bit-field wider than its type after a store to it
  ([class.bit]/1, S82's `storeVal`), which the draft gives no value (MODEL.md 9.1's S82 [I]); kept apart so that a read of an object
  implicit object creation created over them names the case (`Eval.reprStop`). -/
  | wideStore
  deriving DecidableEq, Repr, Inhabited

/-- S81: the state of padding bit `j` (0 the least significant of its byte) in the padding state `p`; S84: `.byte v`'s `v`'s bit `j`
(before S84 the state did not depend on the bit's position: `Formal/CreatedPad.lean`'s `bit_old`). -/
def Pad.bit : Pad → Nat → Bit
  | .zero, _ => .val false
  | .err, _ => .err
  | .indet, _ => .indet
  | .opaque, _ => .opaque
  | .byte v, j => .val (v.testBit j)
  | .wideStore, _ => .opaque

/-- S84: the padding state of padding bits with the values of the byte `v`'s bits: `zero` for 0, else `byte v`. -/
def Pad.ofByte (v : Nat) : Pad := if v % 256 == 0 then .zero else .byte (v % 256)

/-- S81: bit `k` (0 the least significant) of a byte. -/
def Byte.bitAt : Byte → Nat → Bit
  | .val n, k => .val (n.testBit k)
  | .indet, _ => .indet
  | .err, _ => .err
  | .opaque, _ => .opaque

/-- S81: the natural number known bits represent, the least significant first (others count as 0). -/
def bitsNat : List Bit → Nat
  | [] => 0
  | b :: bs => (if b == .val true then 1 else 0) + 2 * bitsNat bs

/-- S81: the state of an object whose value representation is the bits `bs`, by [basic.indet]/1: "If any bit in the value
representation has an indeterminate value, the object has an indeterminate value; otherwise, if any bit in the value
representation has an erroneous value, the object has an erroneous value", a bit the machine does not know standing for any of
these (so after an indeterminate bit and before an erroneous one); otherwise the value the bits represent. -/
def bitsState (bs : List Bit) : Decoded :=
  if bs.any (· == .indet) then .indet
  else if bs.any (· == .opaque) then .opaque
  else if bs.any (· == .err) then .err
  else .val (bitsNat bs)

/-- S81: the byte whose eight bits (the least significant first) are `bs`, by `bitsState`: a byte with a value, or one that is
indeterminate, erroneous or opaque as a whole (MODEL.md 9.1's S81 [I]: [basic.indet]/1's rule for an object, applied to a byte read
through `char` or `unsigned char`, which S80 reads as byte 0, docs/UNCLEAR.md). -/
def ofBits (bs : List Bit) : Byte :=
  match bitsState bs with
  | .val n => .val n.toNat
  | .indet => .indet
  | .err => .err
  | _ => .opaque

/-- S81: the `w` low bits of the natural number `n`, the least significant first. -/
def lowBits : Nat → Nat → List Bit
  | 0, _ => []
  | w + 1, n => .val (n % 2 == 1) :: lowBits w (n / 2)

/-- S81: the `w` bits of a bit-field of width `w` whose cell holds `s` (its value as `bitValue` stores it), the least significant
first: the base-2 representation of the value modulo 2^w (a signed bit-field's two's complement, `bool`'s 0 and 1). -/
def fieldBits (w : Nat) : Scalar → List Bit
  | .int v => lowBits w (v.emod (2 ^ w)).toNat
  | .indet => List.replicate w .indet
  | .err => List.replicate w .err
  | .opaque => List.replicate w .opaque

/-- S81: the value of a bit-field of type `ty` and width `w` whose bits are `bs` (`fieldBits`' inverse on `bitValue`'s values,
`Formal/PadBits.lean`): by `bitsState`, a known value a signed type's in the range of width `w`, a `bool`'s 0 or 1. -/
def decodeField (t : Target) (L : Layouts) (ty : Ty) (w : Nat) (bs : List Bit) : Decoded :=
  match reprBasic L ty with
  | none => .opaque
  | some b =>
    if bs.length != w || w == 0 then .opaque
    else match bitsState bs with
      | .val x =>
        if b == .bool then (if x ≤ 1 then .val x else .invalid x.toNat)
        else if b.isSigned t && x ≥ 2 ^ (w - 1) then .val (x - 2 ^ w) else .val x
      | d => d

/-- S81: bit `i` (counted from the least significant bit of byte 0 of the region's storage) of the leaf `lf`, if it holds it: a
bit-field's (`Leaf.field`: from bit `sh` of the byte at its offset, `w` bits; S82: its value bits only, `Layouts.valueWidth`), or one of a bit of a byte of another scalar's object
representation (opaque for a reference's). -/
def leafBit (t : Target) (L : Layouts) (lf : Leaf) (i : Nat) : Option Bit :=
  match lf.field with
  | some (sh, w) =>
    let st := 8 * lf.off + sh
    -- S82: only its value bits; the extra bits of one wider than its type are padding bits
    let vw := L.valueWidth t lf.ty w
    if st ≤ i && i < st + vw then some ((fieldBits vw lf.val).getD (i - st) .opaque) else none
  | none =>
    if 8 * lf.off ≤ i && i < 8 * (lf.off + size t L lf.ty) then
      some (if lf.plain then ((encode t L lf.ty lf.val).getD (i / 8 - lf.off) .opaque).bitAt (i % 8) else .opaque)
    else none

/-- S81: `regionBytes` with bit-fields and padding: the bytes from `s` to `e` of a region the scalar objects `leaves` occupy,
`pad x` the padding state of byte `x` (opaque where the caller does not know it, or the byte is in the storage of an object outside
its lifetime): a byte of the object representation of a scalar that is not a bit-field as S80 has it; any other byte its eight
bits (`ofBits`), each a bit-field's (`leafBit`) or a padding bit (`Pad.bit`). Without bit-fields and with every padding state
opaque, `regionBytes` (`Formal/PadBits.lean`: `regionBytesP_old`). -/
def regionBytesP (t : Target) (L : Layouts) (leaves : List Leaf) (pad : Nat → Pad) (s e : Nat) : List Byte :=
  (List.range (e - s)).map fun k =>
    let x := s + k
    match leaves.find? (fun lf => lf.field.isNone && lf.off ≤ x && x < lf.off + size t L lf.ty) with
    | some lf => if lf.plain then (encode t L lf.ty lf.val).getD (x - lf.off) .opaque else .opaque
    | none => ofBits ((List.range 8).map fun j => ((leaves.findSome? (leafBit t L · (8 * x + j))).getD ((pad x).bit j)))

/-- S81: the bits from bit `i` on, `n` of them, of a region (as `regionBytesP` computes them), for a bit-field implicit object
creation creates over them (`Eval.createdCells`). -/
def regionBits (t : Target) (L : Layouts) (leaves : List Leaf) (pad : Nat → Pad) (i n : Nat) : List Bit :=
  (List.range n).map fun j =>
    let b := i + j
    match leaves.find? (fun lf => lf.field.isNone && lf.off ≤ b / 8 && b / 8 < lf.off + size t L lf.ty) with
    | some lf => (if lf.plain then (encode t L lf.ty lf.val).getD (b / 8 - lf.off) .opaque else .opaque).bitAt (b % 8)
    | none => (leaves.findSome? (leafBit t L · b)).getD ((pad (b / 8)).bit (b % 8))

end Cxx.Repr
