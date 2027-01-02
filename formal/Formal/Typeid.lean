import Cxx.Sema.Sequencing
import Formal.Except
/-! `typeid` and the `type_info` objects (MODEL.md 14, S34; `typeidTy`, `typeInfoClass` and the `.typeidType`
and `.typeidExpr` cases of `elabExprCore` in `Cxx/Sema/Elab.lean`, `Mangle` in `Cxx/Sema/Mangle.lean`).

- `typeidTy_ref`, `typeidTy_const_array`, `typeidTy_idem`: the type a `type_info` object represents for a
  reference is the referenced type's (/6), for a const-qualified array type the unqualified array's (/7,
  [basic.type.qualifier]/3), and it is cv-unqualified already: so the program's table, keyed by the type
  `typeidTy` gives, has one object for `T`, `const T` and `const T&`.
- `builtin_injective`, `mangle_basic`, `mangle_basic_injective`: distinct fundamental types have distinct
  names.
- `seqId_zero`, `seqId_one`: the first substitutions are `S_` and `S0_`.
- `typeInfoTys_typeInfo`, `typeidDyns_typeidDyn`: `finish` finds every static `typeid`'s type and every
  `typeid` of a polymorphic glvalue in the program's expressions; `typeInfoTys_none`: an expression without
  a `typeid` names no `type_info` object.
- `badTypeid_thrown`, `badTypeid_matches_self`, `badTypeid_matches_base`: the exception of /3 is one of the
  classes `finish` puts in `Program.excClasses`, and it matches handlers of type `std::bad_typeid` and
  `std::exception` (as `badCast_*` for [expr.dynamic.cast]/10). -/
namespace Cxx
open Cxx.Lookup (ClassId)

namespace Elab

theorem typeidTy_ref (c : Bool) (t : Ty) (rv : Bool) (h : ∀ c' u rv', t ≠ .ref c' u rv') : typeidTy (.ref c t rv) = typeidTy t := by
  cases t <;> simp_all [typeidTy]

theorem typeidTy_const_array (e : Ty) (n : Nat) : typeidTy (.array true e n) = typeidTy (.array false e n) := by
  simp [typeidTy, typeidTy.unq]

theorem unq_idem : ∀ (f : Nat) (t : Ty), typeidTy.unq f (typeidTy.unq f t) = typeidTy.unq f t
  | 0, t => by simp [typeidTy.unq]
  | f + 1, .array _ e n => by simp [typeidTy.unq, unq_idem f e]
  | _ + 1, .basic _ | _ + 1, .ptr .. | _ + 1, .ref .. | _ + 1, .enumT _ | _ + 1, .classT _
  | _ + 1, .memPtr .. | _ + 1, .func .. => by simp [typeidTy.unq]

theorem typeidTy_idem (t : Ty) (h : ∀ c u rv, t ≠ .ref c u rv) : typeidTy (typeidTy t) = typeidTy t := by
  have hu : ∀ c u rv, typeidTy.unq 1000 t ≠ .ref c u rv := by
    intro c u rv; cases t <;> simp_all [typeidTy.unq]
  cases t <;> simp_all [typeidTy] <;> first | rfl | exact unq_idem 1000 _

end Elab

namespace Mangle

theorem builtin_injective (a b : Basic) (h : builtin a = builtin b) : a = b := by
  cases a <;> cases b <;> simp_all [builtin]

theorem mangle_basic (C : Ctx) (b : Basic) : mangle C (.basic b) = .ok (builtin b) := rfl

theorem mangle_basic_injective (C : Ctx) (a b : Basic) (h : mangle C (.basic a) = mangle C (.basic b)) : a = b := by
  rw [mangle_basic, mangle_basic] at h
  exact builtin_injective a b (by injection h)

theorem seqId_zero : seqId 0 = "S_" := rfl
theorem seqId_one : seqId 1 = "S0_" := by decide

end Mangle

theorem typeInfoTys_typeInfo (t : Ty) (n : Nat) : t ∈ (TExpr.typeInfo t).typeInfoTys (n + 1) := by
  simp [TExpr.typeInfoTys]

theorem typeidDyns_typeidDyn (c : ClassId) (star : Bool) (a : TExpr) (n : Nat) :
    star ∈ (TExpr.typeidDyn c star a).typeidDyns (n + 1) := by
  simp [TExpr.typeidDyns]

/-- An expression none of whose subexpressions is a static `typeid` names no `type_info` object. -/
theorem typeInfoTys_none : ∀ (n : Nat) (e : TExpr), (∀ t, e ≠ .typeInfo t) →
    (∀ k ∈ e.kids, k.typeInfoTys n = []) → e.typeInfoTys (n + 1) = []
  | n, e, h, hk => by
    cases e
    case typeInfo t => exact absurd rfl (h t)
    all_goals (simp only [TExpr.typeInfoTys, List.nil_append, List.flatMap_eq_nil_iff]; exact hk)

theorem badTypeid_thrown (bt : ClassId) (init : TExpr) (n : Nat) :
    Ty.classT bt ∈ (TExpr.throwE (.classT bt) init).throws (n + 1) :=
  badCast_thrown bt init n

namespace Catch

theorem badTypeid_matches_self (tables : ClassId → Option ExcClass) (bt : ClassId) (c : Bool) :
    matchConv tables (.classT bt) (.classT bt) = some .same ∧
    matchConv tables (.ref c (.classT bt) false) (.classT bt) = some .same :=
  badCast_matches_self tables bt c

theorem badTypeid_matches_base (tables : ClassId → Option ExcClass) (bt ex : ClassId) (c : Bool)
    (e : ExcClass) (p : List Nat) (hne : ex ≠ bt) (ht : tables bt = some e)
    (hb : e.bases.find? (·.1 == ex) = some (ex, p)) :
    matchConv tables (.classT ex) (.classT bt) = some (.base p) ∧
    matchConv tables (.ref c (.classT ex) false) (.classT bt) = some (.base p) :=
  badCast_matches_base tables bt ex c e p hne ht hb

end Catch
end Cxx
