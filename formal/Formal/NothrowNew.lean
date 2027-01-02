import Cxx.Eval.Const
import Cxx.Syntax.Parser
import Cxx.Sema.Sequencing
/-! The nothrow and alignment forms of new-expressions, `std::nothrow`, floating-point bounds and `new T[]()` (S65; [expr.new]/7,
/8, /20, /22, /27 to /30, [new.delete.single], [new.delete.array], [new.delete.general]/1, [basic.align]/4; MODEL.md 9.1, 9.2
and 14). The cheap properties:

- `seq_newObj_plain`, `seq_newArray_plain`, `kids_newObj_plain`: the generalized nodes with no alignment and no nothrow
  argument (`operator new(std::size_t)`, `operator new[](std::size_t)`) are S63's and S64's: the sequencing step leaves their
  order as it was and they have the operands they had; `replaceableForm_plain`, `replaceableForm_placement`: overload
  resolution's `operator new(std::size_t)` and `operator new(std::size_t, void*)` are none of the replaceable forms with a
  new-placement, so their elaboration is S62's and S63's.
- `replaceableForm_nothrow`, `replaceableForm_align`, `replaceableForm_both`: the three forms.
- `placementDealloc_params`: the matching deallocation function of a nothrow form ([expr.new]/30) is a global one whose
  parameter-type-list after its first parameter is the allocation function's.
- `deletable_aligned`, `deletable_plain`: storage an allocation function with an alignment parameter returned is not storage a
  delete-expression of the subset may release (the machine's check before it deallocates: undefined, [new.delete.single]/11,
  [new.delete.array]/10); S63's and S64's allocations, without one, are.
- `validAlignment_zero`, `validAlignment_three`, `validAlignment_sixteen`, `validAlignment_neg`: [new.delete.general]/1 with
  [basic.align]/4.
- `boundValue_neg`, `boundValue_nan`, `newArrayValid_float_neg`: a floating-point bound less than zero before its conversion
  is invalid ([expr.new]/8's first bullet), `-0.5` included, so with a nothrow form the new-expression's value is the null
  pointer value and no allocation function is called (the machine returns before it allocates when `newArrayValid` is false
  and the nothrow argument is present; the order of the steps is the code's, not proved here); a NaN has no value.
- `newOmitted_no_nothrow`: `std::nothrow` is no longer among the names the implementation's <new> leaves out. -/
namespace Cxx

namespace Sequencing

theorem seq_newObj_plain (o : Seq) (fuel : Nat) (t : Ty) (c z : Bool) (inits : List (List Nat × TExpr))
    (f : Option Lookup.FunId) (d : Dealloc) (s : Seq) :
    expr o (fuel + 1) (.newObj t c z inits f d none none s) =
      .newObj t c z (inits.map fun (q, x) => (q, expr o fuel x)) f d none none s := by
  simp [expr]

-- S66: restated for `pl = none` (with a placement argument and a run-time bound the order is the policy's,
-- `Formal/ArrayPlacement.lean`'s `seq_newArray_placement`)
theorem seq_newArray_plain (o : Seq) (fuel : Nat) (t : Ty) (c : Bool) (b : Option TExpr) (m k : Nat) (z : Bool)
    (inits : List (List Nat × TExpr)) (rz : Bool) (rest : List (List Nat × TExpr)) (f : Option Lookup.FunId) (d : Dealloc) (s : Seq)
    (fb : Option Basic) :
    expr o (fuel + 1) (.newArray t c none b m k z inits rz rest f d none none s fb) =
      .newArray t c none (b.map (expr o fuel)) m k z (inits.map fun (q, x) => (q, expr o fuel x)) rz
        (rest.map fun (q, x) => (q, expr o fuel x)) f d none none s fb := by
  cases b <;> simp [expr]

end Sequencing

namespace Elab

theorem kids_newObj_plain (t : Ty) (c z : Bool) (inits : List (List Nat × TExpr)) (f : Option Lookup.FunId) (d : Dealloc) (s : Seq) :
    (TExpr.newObj t c z inits f d none none s).kids = inits.map (·.2) := by
  simp [TExpr.kids]

theorem replaceableForm_plain : replaceableForm [.basic .ulong] = none := rfl

theorem replaceableForm_placement : replaceableForm placementParams = none := rfl

theorem replaceableForm_nothrow (n : Lookup.ClassId) :
    replaceableForm [.basic .ulong, .ref true (.classT n) false] = some (false, true) := rfl

theorem replaceableForm_align (a : Lookup.EnumId) : replaceableForm [.basic .ulong, .enumT a] = some (true, false) := rfl

theorem replaceableForm_both (a : Lookup.EnumId) (n : Lookup.ClassId) :
    replaceableForm [.basic .ulong, .enumT a, .ref true (.classT n) false] = some (true, true) := rfl

theorem placementDealloc_params (env : Env) (p : Nat) (n : String) (params : List Ty) (f : Lookup.FunId)
    (h : env.placementDealloc p n params = some f) :
    ∃ sig ∈ env.globalFns p n, sig.fn = f ∧ sig.params.drop 1 = params.drop 1 := by
  unfold Env.placementDealloc at h
  split at h
  · rename_i d hd
    simp only [Option.some.injEq] at h
    have hm : d ∈ (env.globalFns p n).filter (·.params.drop 1 == params.drop 1) := by rw [hd]; simp
    rw [List.mem_filter] at hm
    exact ⟨d, hm.1, h, by simpa using hm.2⟩
  · cases h

end Elab

namespace Eval

theorem deletable_aligned (a : Alloc) (n : Nat) (h : a.align = some n) : a.deletable = false := by
  simp [Alloc.deletable, h]

theorem deletable_plain (a : Alloc) (h : a.align = none) : a.deletable = true := by
  simp [Alloc.deletable, h]

theorem validAlignment_zero : validAlignment 0 = false := by decide
theorem validAlignment_three : validAlignment 3 = false := by decide
theorem validAlignment_sixteen : validAlignment 16 = true := by decide
theorem validAlignment_neg (x : Int) (h : x < 0) : validAlignment x = false := by
  have : ¬ x > 0 := by omega
  simp [validAlignment, this]

end Eval

namespace FloatArith

theorem boundValue_neg (f : FloatFormat) (x : Nat) (m : Nat) (e : Int) (hd : decode f x = .num true m e) (hm : m ≠ 0) :
    boundValue f x = some (-1) := by
  simp [boundValue, hd, hm]

theorem boundValue_nan (f : FloatFormat) (x : Nat) (hd : decode f x = .nan) : boundValue f x = none := by
  simp [boundValue, hd]

end FloatArith

namespace Eval

theorem newArrayValid_float_neg (f : FloatFormat) (x : Nat) (m : Nat) (e : Int) (hd : FloatArith.decode f x = .num true m e)
    (hm : m ≠ 0) (size k : Nat) :
    ((FloatArith.boundValue f x).map fun v => newArrayValid v size k) = some false := by
  rw [FloatArith.boundValue_neg f x m e hd hm]
  simp [newArrayValid]

end Eval

namespace Parse

theorem newOmitted_no_nothrow : newOmitted.contains "nothrow" = false := by decide

end Parse

end Cxx
