import Cxx.Sema.Types
/-! Properties of the integer conversions of formal/Cxx/Sema/Types.lean. -/
namespace Conversions
open Cxx

def allBasic : List Basic :=
  [.void, .bool, .char, .schar, .uchar, .short, .ushort, .int, .uint, .long, .ulong, .llong,
   .ullong, .wchar, .char8, .char16, .char32, .float, .double, .longDouble, .nullptrT]

def integers : List Basic := allBasic.filter (·.isInteger)

def t : Target := Target.lp64

/-- [conv.prom]: promotion is idempotent, and a promoted type has at least the rank of `int`. -/
theorem promote_idempotent :
    integers.all (fun b => promote t (promote t b) == promote t b) = true := by native_decide

theorem promote_rank :
    integers.all (fun b => (promote t b).rank ≥ Basic.int.rank) = true := by native_decide

/-- [conv.prom]: promotion preserves every value of the type. -/
theorem promote_preserves :
    integers.all (fun b =>
      (promote t b).represents t (b.minVal t) && (promote t b).represents t (b.maxVal t)) = true := by
  native_decide

/-- [expr.arith.conv]: the usual arithmetic conversions do not depend on operand order. -/
theorem usualArith_comm :
    integers.all (fun a => integers.all fun b => usualArith t a b == usualArith t b a) = true := by
  native_decide

/-- [expr.arith.conv]: the common type is a promoted type. -/
theorem usualArith_promoted :
    integers.all (fun a => integers.all fun b =>
      promote t (usualArith t a b) == usualArith t a b) = true := by native_decide

/-- [expr.arith.conv]: if both promoted operand types have the same signedness, every value of
both is representable in the common type. -/
theorem usualArith_same_sign_lossless :
    integers.all (fun a => integers.all fun b =>
      let c := usualArith t a b
      (promote t a).isSigned t != (promote t b).isSigned t ||
        (c.represents t (a.minVal t) && c.represents t (a.maxVal t) &&
         c.represents t (b.minVal t) && c.represents t (b.maxVal t))) = true := by native_decide

/-- Reduction modulo `2M` into the signed range fixes every value already in it. -/
theorem wrap_signed (M v : Int) (hM : 0 < M) (h1 : -M ≤ v) (h2 : v < M) :
    (if v % (2 * M) ≥ (2 * M) / 2 then v % (2 * M) - 2 * M else v % (2 * M)) = v := by
  have hdiv : (2 * M) / 2 = M := Int.mul_ediv_cancel_left M (by decide)
  rw [hdiv]
  by_cases hneg : v < 0
  · have he : v % (2 * M) = v + 2 * M := by
      have h := Int.add_emod_right v (2 * M)
      rw [← h]
      exact Int.emod_eq_of_lt (by omega) (by omega)
    rw [he]
    split <;> omega
  · have he : v % (2 * M) = v := Int.emod_eq_of_lt (by omega) (by omega)
    rw [he]
    split <;> omega

theorem pow_split (n : Nat) (h : n ≥ 1) : (2 : Int) ^ n = 2 * 2 ^ (n - 1) := by
  have hn : n = (n - 1) + 1 := by omega
  rw [hn, Int.pow_succ]
  simp
  omega

/-- [conv.integral]/3: a value already representable in the target type is unchanged. -/
theorem convertInt_fixed (to : Basic) (v : Int) (hb : (to == Basic.bool) = false)
    (hbits : to.bits t ≥ 1) (h : to.represents t v = true) : convertInt t to v = v := by
  unfold convertInt
  unfold Basic.represents Basic.minVal Basic.maxVal at h
  simp only [hb, Bool.false_eq_true, ite_false, Bool.and_eq_true, decide_eq_true_eq] at h ⊢
  have hm := pow_split (to.bits t) hbits
  have hpos : (0 : Int) < 2 ^ (to.bits t - 1) := Int.pow_pos (by decide)
  have hemod : v.emod (2 ^ to.bits t) = v % (2 * 2 ^ (to.bits t - 1)) := by rw [hm]; rfl
  rw [hemod, hm]
  by_cases hs : to.isSigned t = true
  · simp only [hs, ite_true] at h ⊢
    have := wrap_signed (2 ^ (to.bits t - 1)) v hpos h.1 (by omega)
    simpa using this
  · have hs' : to.isSigned t = false := by simpa using hs
    simp only [hs', Bool.false_eq_true, ite_false] at h ⊢
    exact Int.emod_eq_of_lt (by omega) (by omega)

end Conversions
