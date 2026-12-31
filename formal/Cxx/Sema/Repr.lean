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
  /-- Bytes the machine does not know, a type whose representation is not modelled, or bytes of which some are indeterminate
  or erroneous and others not (which [bit.cast]/2 would make undefined or erroneous bit by bit; not modelled). -/
  | opaque
  deriving DecidableEq, Repr

/-- The value of type `ty` with the object representation `bs` (`sizeof(ty)` bytes), by [bit.cast]/2's rule, which
[obj.lifetime]/5 also uses: known bytes give the value with that value representation, or none (`invalid`); bytes that are all
indeterminate (erroneous) an indeterminate (erroneous) value. -/
def decode (t : Target) (L : Layouts) (ty : Ty) (bs : List Byte) : Decoded :=
  let n := size t L ty
  match reprBasic L ty with
  | none => .opaque
  | some b =>
    if bs.length != n || n == 0 then .opaque
    else if bs.all (· == .indet) then .indet
    else if bs.all (· == .err) then .err
    else if !bs.all isVal then .opaque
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

end Cxx.Repr
