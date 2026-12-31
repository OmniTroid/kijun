/-! Implementation-defined properties of the target ([intro.abstract]/2). -/
namespace Cxx

inductive IntType where
  | int | uint | long | ulong | llong | ullong
  /-- An extended integer type ([basic.fundamental]), where the dialect has one. -/
  | int128
  deriving BEq, Repr, DecidableEq

def IntType.isSigned : IntType → Bool
  | .int | .long | .llong | .int128 => true
  | _ => false

def IntType.spelling : IntType → String
  | .int => "int" | .uint => "unsigned int" | .long => "long" | .ulong => "unsigned long"
  | .llong => "long long" | .ullong => "unsigned long long" | .int128 => "__int128"

def IntType.toSigned : IntType → IntType
  | .uint => .int | .ulong => .long | .ullong => .llong | t => t

/-- Binary interchange format parameters: precision and maximum exponent. -/
structure FloatFormat where
  precision : Nat
  emax : Nat
  deriving BEq, Repr

def FloatFormat.binary32 : FloatFormat := { precision := 24, emax := 127 }
def FloatFormat.binary64 : FloatFormat := { precision := 53, emax := 1023 }

namespace FloatFormat
/-- Bits of the biased exponent field (`emax = 2^(w-1) - 1`) and of the trailing significand. -/
def expBits (f : FloatFormat) : Nat := Nat.log2 (f.emax + 1) + 1
def fracBits (f : FloatFormat) : Nat := f.precision - 1
/-- Width of an encoding: sign, exponent and trailing significand. -/
def width (f : FloatFormat) : Nat := 1 + f.expBits + f.fracBits
def signBit (f : FloatFormat) : Nat := 2 ^ (f.expBits + f.fracBits)
/-- The encoding of positive infinity. -/
def infBits (f : FloatFormat) : Nat := (2 ^ f.expBits - 1) * 2 ^ f.fracBits
/-- The quiet bit of a NaN's trailing significand. -/
def quietBit (f : FloatFormat) : Nat := 2 ^ (f.fracBits - 1)
end FloatFormat

structure Target where
  name : String := "lp64"
  intBits : Nat := 32
  longBits : Nat := 64
  llongBits : Nat := 64
  sizeT : IntType := .ulong
  charSigned : Bool := true
  wcharBits : Nat := 32
  wcharSigned : Bool := true
  /-- Policy: `long double` has the format of `double` (as on arm64 Darwin). -/
  longDouble : FloatFormat := .binary64
  /-- S80, policy (DESIGN.md components 1 and 9; [intro.memory]/1 fixes no byte order): the bytes of an object representation
  are little-endian, byte 0 the least significant (x86-64 Linux and arm64 Darwin, `Repr.natBytes`). -/
  littleEndian : Bool := true

def Target.lp64 : Target := {}

def Target.bits (t : Target) : IntType → Nat
  | .int | .uint => t.intBits
  | .long | .ulong => t.longBits
  | .llong | .ullong => t.llongBits
  | .int128 => 128

/-- Whether the non-negative value `v` is representable in `ty`. -/
def Target.fits (t : Target) (ty : IntType) (v : Nat) : Bool :=
  v < 2 ^ (t.bits ty - (if ty.isSigned then 1 else 0))

end Cxx
