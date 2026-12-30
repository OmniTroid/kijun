import Cxx.Eval.Const
/-! [basic.lval]/11 for scalar accesses (S70; [basic.fundamental]/2, /3, /6, /7, /9, [conv.qual]/2; MODEL.md 9.1's S70 entry). The
cheap properties:

- `typeAccess_self`, `accessValue_self`, `typeAccess_cv`: an access through a glvalue of the object's own type (or a type differing
  from it only in cv-qualification) is `.same`, and its value is unchanged, so every program without an access through another
  scalar type runs as before S70 (`checkAccess`'s scalar branch accepts `.same` and `.value`, `readAt` and `writeAt` apply
  `accessValue`, which is the identity there).
- `typeAccess_enum_int`, `typeAccess_int_enum`, `typeAccess_schar_int`, `typeAccess_long_llong`, `typeAccess_float_int`,
  `typeAccess_ptr_long`: the accesses [basic.lval]/11 makes undefined are `.bad`: an enumeration through its underlying type and
  back, an `int` through `signed char` (not in /11's third bullet), `long` through `long long`, `float` through `int`, an `int*`
  through `long`.
- `typeAccess_char_schar`: MODEL.md 9.1's S70 [I]: a `char` through `signed char` is `.bad` (no type corresponds to `char`).
- `typeAccess_uint_int`, `typeAccess_int_uint`, `typeAccess_char_uchar`, `typeAccess_uchar_int`, `typeAccess_char_int`: the
  corresponding unsigned and signed types and `unsigned char` on a narrow character type are `.value`; `char` and `unsigned char`
  on another type `.repr` (a stop).
- `correspondingB_bits`, `counterpart_inverse`: corresponding types have one width, and a value of the object's type read through
  the corresponding type and written back through it is the value it was ([basic.fundamental]/3), on the target `lp64`. -/
namespace Cxx

namespace Eval

theorem typeAccess_self (t : Ty) : typeAccess t t = .same := by
  simp [typeAccess, Overload.similar]

theorem accessValue_self (tg : Target) (t : Ty) (v : Val) : accessValue tg t t v = v := by
  unfold accessValue
  split
  · rename_i f o x ho hf
    have : f = o := by rw [ho] at hf; cases hf; rfl
    subst this
    cases f <;> simp (config := { decide := true })
  · rfl

/-- Glvalue and object types that differ only in the cv-qualification of what pointers point to are similar. -/
theorem typeAccess_cv (t : Ty) : typeAccess (.ptr true t) (.ptr false t) = .same := by
  simp [typeAccess, Overload.similar, unqual]

theorem typeAccess_enum_int (e : Lookup.EnumId) : typeAccess (.basic .int) (.enumT e) = .bad := by
  simp [typeAccess, Overload.similar, Overload.decompose, unqual, accessChar]

theorem typeAccess_int_enum (e : Lookup.EnumId) : typeAccess (.enumT e) (.basic .int) = .bad := by
  simp [typeAccess, Overload.similar, Overload.decompose, unqual, accessChar]

theorem typeAccess_schar_int : typeAccess (.basic .schar) (.basic .int) = .bad := by decide

theorem typeAccess_char_schar : typeAccess (.basic .schar) (.basic .char) = .bad := by decide

theorem typeAccess_long_llong : typeAccess (.basic .llong) (.basic .long) = .bad := by decide

theorem typeAccess_float_int : typeAccess (.basic .int) (.basic .float) = .bad := by decide

theorem typeAccess_ptr_long : typeAccess (.basic .long) (.ptr false (.basic .int)) = .bad := by decide

theorem typeAccess_uint_int : typeAccess (.basic .uint) (.basic .int) = .value := by decide

theorem typeAccess_int_uint : typeAccess (.basic .int) (.basic .uint) = .value := by decide

theorem typeAccess_char_uchar : typeAccess (.basic .uchar) (.basic .char) = .value := by decide

theorem typeAccess_uchar_int : typeAccess (.basic .uchar) (.basic .int) = .repr := by decide

theorem typeAccess_char_int : typeAccess (.basic .char) (.basic .int) = .repr := by decide

theorem correspondingB_bits (tg : Target) (o r : Basic) (h : correspondingB o = some r) : r.bits tg = o.bits tg := by
  cases o <;> simp [correspondingB] at h <;> subst h <;> rfl

theorem emod_hmod (x m : Int) : x.emod m = x % m := rfl

theorem counterpart_inverse (o r : Basic) (x : Int) (h : correspondingB o = some r) :
    accessValue .lp64 (.basic r) (.basic o)
      (accessValue .lp64 (.basic o) (.basic r) (.int (convertInt .lp64 o x))) = .int (convertInt .lp64 o x) := by
  cases o <;> simp [correspondingB] at h <;> subst h <;>
    simp (config := { decide := true }) [accessValue, unqual, convertInt, Basic.bits, Basic.isSigned, Target.lp64, emod_hmod] <;>
    (repeat' split) <;> omega

end Eval

end Cxx
