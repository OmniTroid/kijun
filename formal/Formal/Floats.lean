import Cxx.Sema.FloatArith
/-! Properties of the floating-point rules of formal/Cxx/Sema/Types.lean and FloatArith.lean. -/
namespace Floats
open Cxx

def allBasic : List Basic :=
  [.void, .bool, .char, .schar, .uchar, .short, .ushort, .int, .uint, .long, .ulong, .llong,
   .ullong, .wchar, .char8, .char16, .char32, .float, .double, .longDouble, .nullptrT]

def arith : List Basic := allBasic.filter (·.isArith)

def t : Target := Target.lp64

/-- [expr.arith.conv]/1: the common type does not depend on operand order. -/
theorem usualArithAll_comm :
    arith.all (fun a => arith.all fun b => usualArithAll t a b == usualArithAll t b a) = true := by
  native_decide

/-- [expr.arith.conv]/1: with a floating operand the common type is floating, of at least the
rank of each floating operand, so no floating operand is converted to a lower rank. -/
theorem usualArithAll_float :
    arith.all (fun a => arith.all fun b =>
      let c := usualArithAll t a b
      !(a.isFloating || b.isFloating) ||
        (c.isFloating && (!a.isFloating || c.floatRank ≥ a.floatRank) &&
          (!b.isFloating || c.floatRank ≥ b.floatRank))) = true := by native_decide

/-- [conv.rank]/2: the ranks of the standard floating-point types are distinct, so they are
ordered and the "otherwise ill-formed" case of [expr.arith.conv]/1 never arises. -/
theorem floatRank_injective :
    arith.all (fun a => arith.all fun b =>
      !(a.isFloating && b.isFloating && a.floatRank == b.floatRank) || a == b) = true := by
  native_decide

/-- The encodings of the formats on the target: binary32 and binary64 have the widths and
infinities of ISO/IEC 60559. -/
theorem formats :
    (FloatFormat.binary32.width == 32 && FloatFormat.binary64.width == 64 &&
     FloatFormat.binary32.infBits == 0x7f800000 && FloatFormat.binary64.infBits == 0x7ff0000000000000 &&
     FloatFormat.binary32.quietBit == 0x400000) = true := by native_decide

/-- Negation is an involution on encodings, NaNs included ([expr.unary.op]/8). -/
theorem neg_neg (f : FloatFormat) (x : Nat) (h : x < 2 * f.signBit) :
    FloatArith.neg f (FloatArith.neg f x) = x := by
  unfold FloatArith.neg
  split <;> split <;> omega

end Floats
