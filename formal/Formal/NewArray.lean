import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Array new-expressions and array delete expressions with dynamic storage duration (S64; [expr.new], [expr.delete],
[new.delete.array], [expr.const.core]/2; MODEL.md 3, 9.1, 9.2 and 14). The cheap properties:

- `deleteExpr_array_iff`: the parser's delete-expression takes the array branch (`Expr.deleteArr`) exactly when `delete` is
  immediately followed by `[` and `]` ([expr.delete]/1's "Whenever the delete keyword is immediately followed by empty
  square brackets, it shall be interpreted as the second alternative"): `deleteExpr_array` (restated in
  `Formal/NewDelete.lean`) and `deleteExpr_single`.
- `header_one_param`: of the parameter-type-lists of <new>'s `operator new[]` declarations, whatever `std::align_val_t` and
  `const std::nothrow_t&` are, the only one with one parameter is `(std::size_t)`, so overload resolution with the argument
  list `(std::size_t)` ([expr.new]/20), whose viable candidates have one parameter ([over.match.viable]/2), selects
  `operator new[](std::size_t)`; `usualDeallocArray_params`: the deallocation function an array delete expression and an
  array new-expression's exception path record, if <new> declares it, is a global `operator delete[](void*)` or
  `operator delete[](void*, std::size_t)` ([expr.delete]/9).
- `newArrayValid_neg`, `newArrayValid_many`, `newArrayValid_size`, `newArrayValid_ok`: [expr.new]/8's invalid values, the
  check the machine makes before it allocates (`.newArray` in `Machine.lean`: no allocation function is called for an
  invalid value; the order of the steps is the code's, not proved here).
- `destroy_reverse`: the elements of an array object are destroyed in order of decreasing index ([expr.delete]/5,
  [class.dtor]/13: `destroyObj` on an array type, whose list of indices is `(List.range n).reverse`), the reverse of their
  construction's.
- `alloc_not_arrayNew`: an allocation `allocRaw` makes is not an array new-expression's, so S63's single-object path, which
  tests `Alloc.arrayNew` first, is unchanged on every allocation that is not one (S63's `killOne_*` and `leaked_none` hold
  unchanged).
- `whyNot_newArray`, `whyNot_deleteArray`: constant evaluation leaves both nodes to the machine's constant mode. -/
namespace Cxx

namespace Parse
open Cxx.Lex (Token Tok)

theorem deleteExpr_single (st : Lookup.State) (fuel : Nat) (g : Bool) (ts : List Token)
    (h : (isPunct "[" ts && isPunct "]" (ts.drop 1)) = false) :
    deleteExpr st (fuel + 1) g ts = (fun (e, ts) => (Expr.deleteE g e st.len, ts)) <$> castExpr st fuel ts := by
  simp only [deleteExpr]
  rw [if_neg (by rw [h]; decide)]
  rfl

theorem deleteExpr_array_iff (st : Lookup.State) (fuel : Nat) (g : Bool) (ts : List Token) :
    deleteExpr st (fuel + 1) g ts =
      if (isPunct "[" ts && isPunct "]" (ts.drop 1)) = true then
        (fun (e, ts) => (Expr.deleteArr g e st.len, ts)) <$> castExpr st fuel (ts.drop 2)
      else (fun (e, ts) => (Expr.deleteE g e st.len, ts)) <$> castExpr st fuel ts := by
  by_cases h : (isPunct "[" ts && isPunct "]" (ts.drop 1)) = true
  · simp only [deleteExpr, if_pos h]
    rfl
  · simp only [h]
    exact deleteExpr_single st fuel g ts (by simpa using h)

end Parse

namespace Elab

theorem header_one_param (a n : Ty) :
    ([[.basic .ulong], [.basic .ulong, a], [.basic .ulong, n], [.basic .ulong, a, n], [.basic .ulong, .ptr false (.basic .void)]]
      : List (List Ty)).filter (·.length == 1) = [[.basic .ulong]] := by
  simp

theorem usualDeallocArray_params (env : Env) (p : Nat) (t : Ty) (f : Lookup.FunId) (h : env.usualDeallocArray p t = some f) :
    ∃ sig ∈ env.globalFns p "operator delete[]", sig.fn = f ∧
      (sig.params = [.ptr false (.basic .void)] ∨ sig.params = [.ptr false (.basic .void), .basic .ulong]) := by
  unfold Env.usualDeallocArray at h
  simp only [Option.map_eq_some_iff] at h
  obtain ⟨sig, hs, rfl⟩ := h
  have hm := List.mem_of_find?_eq_some hs
  have hp := List.find?_some hs
  refine ⟨sig, hm, rfl, ?_⟩
  split at hp <;> simp_all

theorem whyNot_newArray (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (c : Bool) (pl b : Option TExpr) (m k : Nat) (z : Bool)
    (inits : List (List Nat × TExpr)) (rz : Bool) (rest : List (List Nat × TExpr)) (f d : Option Lookup.FunId) :
    whyNot t L consts nu cw (fuel + 1) (.newArray ty c pl b m k z inits rz rest f d none none .unset none) = .constexprCall := by
  simp [whyNot]

theorem whyNot_deleteArray (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (dt : Option (Lookup.ClassId × Lookup.FunId))
    (p : TExpr) (d : Option Lookup.FunId) :
    whyNot t L consts nu cw (fuel + 1) (.deleteArray ty dt p d) = .constexprCall := by
  simp [whyNot]

end Elab

namespace Eval

theorem newArrayValid_neg (x : Int) (s k : Nat) (h : x < 0) : newArrayValid x s k = false := by
  simp [newArrayValid, h]

theorem newArrayValid_many (x : Int) (s k : Nat) (h : k > x.toNat) : newArrayValid x s k = false := by
  simp [newArrayValid, h]

theorem newArrayValid_size (x : Int) (s k : Nat) (h : x.toNat * s > maxObjectSize) : newArrayValid x s k = false := by
  simp [newArrayValid, h]

theorem newArrayValid_ok (x : Int) (s k : Nat) (h0 : 0 ≤ x) (h1 : x.toNat * s ≤ maxObjectSize) (h2 : k ≤ x.toNat) :
    newArrayValid x s k = true := by
  simp [newArrayValid]
  omega

theorem destroy_reverse (n i : Nat) (h : i < n) : (List.range n).reverse[i]? = some (n - 1 - i) := by
  rw [List.getElem?_reverse (by simpa using h)]
  simp only [List.length_range]
  rw [List.getElem?_range (by omega)]

theorem alloc_not_arrayNew (ty : Ty) (cells : Array (Option Val)) :
    ({ ty := ty, live := true, cells := cells } : Alloc).arrayNew = false := rfl

end Eval

end Cxx
