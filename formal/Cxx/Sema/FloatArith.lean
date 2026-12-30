import Cxx.Sema.IntArith
import Cxx.Lex.Literal
/-! Floating-point arithmetic of the abstract machine, shared by constant evaluation and
execution (DESIGN.md component 7: evaluated in software, so results do not depend on the
host). A value of a floating-point type is its encoding in the type's binary interchange
format, as a natural number (MODEL.md section 9.1: memory is bits).

Policy (implementation-defined, [basic.fundamental]/12): the operations are those of
ISO/IEC 60559 for the format, each correctly rounded to nearest, ties to even. Each exact
result is computed as a fraction of naturals and rounded once by `Lex.roundFloat`, the
rounding that floating-point literals use. No result is kept in greater precision or
range, which [expr.pre]/6 would allow.

Because the formats have infinities, every real number is in the range of representable
values ([basic.fundamental]/13), so an arithmetic expression on floating operands is
undefined only for division by zero ([expr.pre]/4 with its note, [expr.mul]/4). The
results that are not finite matter to constant evaluation instead ([expr.const.core]/2,
`constantOk`). -/
namespace Cxx

inductive FloatOp where
  | add | sub | mul | div
  deriving BEq, Repr

/-- A decoded encoding. `num neg m e` is `(-1)^neg · m · 2^e`; `m = 0` is a signed zero. -/
inductive FVal where
  | nan
  | inf : Bool → FVal
  | num : Bool → Nat → Int → FVal

namespace FloatArith

def decode (f : FloatFormat) (x : Nat) : FVal :=
  let neg := x ≥ f.signBit
  let mag := x % f.signBit
  let ex := mag / 2 ^ f.fracBits
  let fr := mag % 2 ^ f.fracBits
  let bias : Int := Int.ofNat f.emax
  if ex == 2 ^ f.expBits - 1 then (if fr == 0 then .inf neg else .nan)
  else if ex == 0 then .num neg fr (1 - bias - Int.ofNat f.fracBits)                -- subnormal
  else .num neg (fr + 2 ^ f.fracBits) (Int.ofNat ex - bias - Int.ofNat f.fracBits)

def isNaN (f : FloatFormat) (x : Nat) : Bool := match decode f x with | .nan => true | _ => false
def isFinite (f : FloatFormat) (x : Nat) : Bool := match decode f x with | .num .. => true | _ => false
/-- A zero value, of either sign ([conv.bool]). -/
def isZero (f : FloatFormat) (x : Nat) : Bool := match decode f x with | .num _ 0 _ => true | _ => false
/-- A NaN whose quiet bit is clear. -/
def isSignaling (f : FloatFormat) (x : Nat) : Bool := isNaN f x && x / f.quietBit % 2 == 0

/-- The value `(-1)^neg · num/den · 2^e` rounded to the format, to nearest, ties to even;
past the largest finite value it rounds to infinity. -/
def round (f : FloatFormat) (neg : Bool) (num den : Nat) (e : Int) : Nat :=
  let s := if neg then f.signBit else 0
  if num == 0 then s
  else
    let (n, d) := if e ≥ 0 then (num * 2 ^ e.toNat, den) else (num, den * 2 ^ (-e).toNat)
    match Lex.roundFloat f n d with
    | some (q, ulp) => s + Lex.floatBits f q ulp
    | none => s + f.infBits

/-- Policy: a NaN operand gives itself, made quiet; an invalid operation gives the
default NaN, positive and quiet with no payload. Nothing in the subset observes either. -/
def quiet (f : FloatFormat) (x : Nat) : Nat := if x / f.quietBit % 2 == 1 then x else x + f.quietBit
def defaultNaN (f : FloatFormat) : Nat := f.infBits + f.quietBit
def infinity (f : FloatFormat) (neg : Bool) : Nat := (if neg then f.signBit else 0) + f.infBits

/-- Negation flips the sign, of zeros, infinities and NaNs too ([expr.unary.op]/8). -/
def neg (f : FloatFormat) (x : Nat) : Nat := if x ≥ f.signBit then x - f.signBit else x + f.signBit

/-- Two finite values as integers scaled by a common power of two `2^k`. -/
def align (a : Bool) (m : Nat) (e : Int) (b : Bool) (n : Nat) (g : Int) : Int × Int × Int :=
  let k := min e g
  let x : Int := Int.ofNat (m * 2 ^ (e - k).toNat)
  let y : Int := Int.ofNat (n * 2 ^ (g - k).toNat)
  (if a then -x else x, if b then -y else y, k)

def addV (f : FloatFormat) : FVal → FVal → Nat
  | .inf a, .inf b => if a == b then infinity f a else defaultNaN f
  | .inf a, _ => infinity f a
  | _, .inf b => infinity f b
  | .num a m e, .num b n g =>
    let (x, y, k) := align a m e b n g
    let s := x + y
    -- an exact zero sum is +0 unless both operands are -0 (ISO/IEC 60559, 6.3)
    if s == 0 then (if a && b then f.signBit else 0)
    else round f (s < 0) s.natAbs 1 k
  | _, _ => defaultNaN f

def mulV (f : FloatFormat) : FVal → FVal → Nat
  | .inf a, .inf b => infinity f (a != b)
  | .inf a, .num b m _ | .num b m _, .inf a =>
    if m == 0 then defaultNaN f else infinity f (a != b)
  | .num a m e, .num b n g => round f (a != b) (m * n) 1 (e + g)
  | _, _ => defaultNaN f

/-- Division by a nonzero divisor. -/
def divV (f : FloatFormat) : FVal → FVal → Nat
  | .inf _, .inf _ => defaultNaN f
  | .inf a, .num b _ _ => infinity f (a != b)
  | .num a _ _, .inf b => round f (a != b) 0 1 0
  | .num a m e, .num b n g => if n == 0 then defaultNaN f else round f (a != b) m n (e - g)
  | _, _ => defaultNaN f

def negV : FVal → FVal
  | .inf a => .inf (!a)
  | .num a m e => .num (!a) m e
  | .nan => .nan

/-- A binary arithmetic operator on two values of the format. -/
def arith (f : FloatFormat) (op : FloatOp) (x y : Nat) : Except Undefined Nat :=
  -- [expr.mul]/4: a zero divisor of either sign, whatever the dividend, even a NaN
  if op == .div && isZero f y then .error { rule := "[expr.mul]/4", what := "division by zero" }
  else
    match decode f x, decode f y with
    | .nan, _ => .ok (quiet f x)
    | _, .nan => .ok (quiet f y)
    | a, b => .ok (match op with
      | .add => addV f a b
      | .sub => addV f a (negV b)
      | .mul => mulV f a b
      | .div => divV f a b)

/-- The order of two values that are not NaNs, as extended reals; zeros of both signs are equal. -/
def order : FVal → FVal → Ordering
  | .inf a, .inf b => if a == b then .eq else if a then .lt else .gt
  | .inf a, _ => if a then .lt else .gt
  | _, .inf b => if b then .gt else .lt
  | .num a m e, .num b n g => let (x, y, _) := align a m e b n g; compare x y
  | _, _ => .eq

/-- Relational and equality operators ([expr.rel]/6, [expr.eq]/9): a NaN is unordered,
so only `!=` holds. -/
def cmp (f : FloatFormat) (op : CmpOp) (x y : Nat) : Bool :=
  match decode f x, decode f y with
  | .nan, _ | _, .nan => op == .ne
  | a, b =>
    let o := order a b
    match op with
    | .lt => o == .lt | .gt => o == .gt | .le => o != .gt | .ge => o != .lt
    | .eq => o == .eq | .ne => o != .eq

/-- An integer converted to the format ([conv.fpint]/2). Every integer is in the range of
representable values; the implementation-defined choice for an inexact one is the nearest,
ties to even. -/
def ofInt (f : FloatFormat) (v : Int) : Nat := round f (v < 0) v.natAbs 1 0

/-- The truncated value ([conv.fpint]/1). An infinity or a NaN has none. -/
def truncate (f : FloatFormat) (x : Nat) : Option Int :=
  match decode f x with
  | .num a m e =>
    let mag : Nat := if e ≥ 0 then m * 2 ^ e.toNat else m / 2 ^ (-e).toNat
    some (if a then -(Int.ofNat mag) else Int.ofNat mag)
  | _ => none

/-- S65: the value of an array new-expression's bound of a floating-point type as [expr.new]/8 judges it before its conversion
to std::size_t: `-1` for a value less than zero (the first bullet, `-0.5` included, whose truncated value 0 alone would be
valid), otherwise the truncated value, exact: beyond std::size_t's range the size of the allocated object would exceed the
implementation-defined maximum, the third bullet, which makes it invalid before [conv.fpint]/1's undefined conversion
(MODEL.md 9.1's S65 [I], docs/UNCLEAR.md); a positive infinity likewise (`2 ^ 64` stands for it). A NaN has none: neither
bullet applies, and its conversion is undefined ([conv.fpint]/1). -/
def boundValue (f : FloatFormat) (x : Nat) : Option Int :=
  match decode f x with
  | .num a m _ => if a && m != 0 then some (-1) else truncate f x
  | .inf a => some (if a then -1 else 2 ^ 64)
  | .nan => none

/-- A value converted to another format ([conv.fpprom], [conv.double]/2,
[expr.static.cast]/9). A finite value beyond the destination's largest finite value lies
between that value and an infinity, both values of the destination, so the conversion is
defined: the implementation-defined choice is again the nearest, ties to even, which can be
the infinity. A NaN stays a NaN, with its sign and the leading bits of its payload. -/
def convert (src dst : FloatFormat) (x : Nat) : Nat :=
  match decode src x with
  | .num a m e => round dst a m 1 e
  | .inf a => infinity dst a
  | .nan =>
    let p := x % 2 ^ src.fracBits
    let p' := if dst.fracBits ≥ src.fracBits then p * 2 ^ (dst.fracBits - src.fracBits)
              else p / 2 ^ (src.fracBits - dst.fracBits)
    let p' := if p' / dst.quietBit % 2 == 1 then p' else p' + dst.quietBit
    (if x ≥ src.signBit then dst.signBit else 0) + dst.infBits + p'

/-- [expr.const.core]/2: an arithmetic expression is not a core constant expression if all
its operands are finite and its result is not, if an operand is a signaling NaN, or if no
operand is a NaN and the result is. The result is the value of the type, after rounding
(the example in [expr.pre]/4: `max * 2` is not constant). -/
def constantOk (f : FloatFormat) (operands : List Nat) (r : Nat) : Bool :=
  !(operands.all (isFinite f) && !isFinite f r) &&
  !(operands.any (isSignaling f)) &&
  !(!(operands.any (isNaN f)) && isNaN f r)

/-- A conversion between two arithmetic types of which at least one is floating, on values
as the machine holds them: integers by value, floating-point values by encoding. -/
def conv (t : Target) (to from' : Basic) (v : Int) : Except Undefined Int :=
  if from'.isFloating then
    let f := from'.format t
    let x := v.toNat
    if to == .bool then .ok (if isZero f x then 0 else 1)                   -- [conv.bool]
    else if to.isFloating then .ok (Int.ofNat (convert f (to.format t) x))
    else
      -- [conv.fpint]/1. Policy [I]: an infinity or a NaN has no truncated value that an
      -- integer type can represent, so its conversion is undefined too.
      match truncate f x with
      | some i => if to.represents t i then .ok i
                  else .error { rule := "[conv.fpint]/1", what := "the truncated value does not fit the integer type" }
      | none => .error { rule := "[conv.fpint]/1", what := "conversion of a non-finite value to an integer type" }
  -- [conv.fpint]/2; a bool or an integer is already held as its value
  else .ok (Int.ofNat (ofInt (to.format t) v))

end FloatArith
end Cxx
