import Cxx.Sema.Types
/-! Integer arithmetic of the abstract machine, shared by constant evaluation and
execution. A result is a value, or the rule that makes the operation undefined. -/
namespace Cxx

inductive IntOp where
  | add | sub | mul | div | rem | band | bor | bxor
  deriving BEq, Repr

inductive CmpOp where
  | lt | gt | le | ge | eq | ne
  deriving BEq, Repr

/-- An undefined operation: the rule and a description. -/
structure Undefined where
  rule : String
  what : String

namespace IntArith

def cmp (op : CmpOp) (a b : Int) : Bool :=
  match op with
  | .lt => a < b | .gt => a > b | .le => a ≤ b | .ge => a ≥ b | .eq => a == b | .ne => a != b

/-- Arithmetic on two values of type `ty`. [expr.pre]/4: a result that is not
mathematically defined or not representable is undefined; unsigned arithmetic is modular
([basic.fundamental]/2). -/
def arith (t : Target) (op : IntOp) (ty : Basic) (a b : Int) : Except Undefined Int :=
  let signed := ty.isSigned t
  let fit (r : Int) : Except Undefined Int :=
    if !signed then .ok (convertInt t ty r)
    else if ty.represents t r then .ok r
    else .error { rule := "[expr.pre]/4", what := "signed integer overflow" }
  let bits (f : Nat → Nat → Nat) : Except Undefined Int :=
    let m : Int := 2 ^ ty.bits t
    .ok (convertInt t ty (Int.ofNat (f (a.emod m).toNat (b.emod m).toNat)))
  match op with
  | .add => fit (a + b)
  | .sub => fit (a - b)
  | .mul => fit (a * b)
  | .div =>
    if b == 0 then .error { rule := "[expr.mul]/4", what := "division by zero" } else fit (a.tdiv b)
  | .rem =>
    if b == 0 then .error { rule := "[expr.mul]/4", what := "remainder by zero" }
    else if signed && !ty.represents t (a.tdiv b) then
      .error { rule := "[expr.mul]/4", what := "signed integer overflow" }
    else .ok (a.tmod b)
  | .band => bits (· &&& ·)
  | .bor => bits (· ||| ·)
  | .bxor => bits (· ^^^ ·)

/-- Unary minus, [expr.unary.op]/8 with [expr.pre]/4. -/
def neg (t : Target) (ty : Basic) (v : Int) : Except Undefined Int :=
  if ty.isSigned t then
    if ty.represents t (-v) then .ok (-v)
    else .error { rule := "[expr.pre]/4", what := "signed integer overflow" }
  else .ok (convertInt t ty (-v))

/-- Shifts, [expr.shift]: the count must be in range; a left shift is modulo 2^N. -/
def shift (t : Target) (left : Bool) (ty : Basic) (x y : Int) : Except Undefined Int :=
  if y < 0 || y ≥ Int.ofNat (ty.bits t) then
    .error { rule := "[expr.shift]/1", what := "shift count out of range" }
  else if left then .ok (convertInt t ty (x * 2 ^ y.toNat))
  else .ok (x.fdiv (2 ^ y.toNat))

end IntArith
end Cxx
