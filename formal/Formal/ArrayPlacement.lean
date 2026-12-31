import Cxx.Eval.Const
import Cxx.Syntax.Parser
import Cxx.Sema.Sequencing
/-! Array placement new-expressions (S66; [expr.new]/8, /11, /21, /22, /27, /30, [new.delete.placement]/5, /9, [basic.life]/2,
/9, /10, [expr.delete]/2, [expr.const.core]/2; MODEL.md 9.1, 9.2 and 14's destructor section). The cheap properties:
- Without a placement argument the sequencing of `TExpr.newArray` is S65's (Formal/NothrowNew.lean's `seq_newArray_plain`,
  restated there for `pl = none`); `seq_newArray_placement`: the placement argument and a run-time bound,
  two arguments of the call of `operator new[](std::size_t, void*)`, get the policy's order ([expr.call]/8);
  `seq_newArray_placement_const`: with a constant bound the placement argument alone leaves the order as it was.
- `kids_newArray_placement`: the placement argument is the node's first operand.
- `arrayTarget_same`, `arrayTarget_other_bound`, `arrayTarget_other_elem`: `placeArrayTarget`'s type check accepts an array object
  of the allocated type, its elements' const ignored ([basic.life]/9), and no array of another bound or element type.
- `nullOnInvalid_placed`, `nullOnInvalid_nothrow`, `nullOnInvalid_plain`: an invalid bound gives the null pointer value with the
  non-allocating form, as with a nothrow form ([expr.new]/8.2.1), and throws only without either; the machine decides it before
  it allocates or reuses any storage (`.newArray`).
- `reusedAlloc_dynamic`, `reusedAlloc_arrayNew`, `reusedAlloc_align`: the reuse of storage leaves the allocation's storage
  duration and its record of the new-expression that allocated it as they were, so an array delete expression of the result
  into storage that is not an array new-expression's own array object (automatic, static, a member) is undefined
  ([expr.delete]/2: `.deleteArray` tests `Alloc.dynamic` and `Alloc.arrayNew`), and one into an array new-expression's own array
  object deallocates it as before (MODEL.md 9.1's S66 [I], docs/UNCLEAR.md).
- `reusedAlloc_states_below`, `reusedAlloc_ended_below`, `reusedAlloc_vacant_below`: after the reuse no construction state, end
  of lifetime or vacant place is at or below the array object's path, and `reusedAlloc_states_keeps` that every other entry
  is kept.
- `leafPaths_scalar`, `leafPaths_class`, `leafPaths_length`, `leafPaths_class_array`: `vacateArray`'s entries are one per
  innermost element, an array of class objects' its elements' paths. -/

namespace Cxx

namespace Sequencing

theorem seq_newArray_placement (o : Seq) (fuel : Nat) (t : Ty) (c : Bool) (p x : TExpr) (m k : Nat) (z : Bool)
    (inits : List (List Nat × TExpr)) (rz : Bool) (rest : List (List Nat × TExpr)) (f : Option Lookup.FunId) (d : Dealloc) (s : Seq)
    (fb : Option Basic) :
    expr o (fuel + 1) (.newArray t c (some p) (some x) m k z inits rz rest f d none none s fb) =
      .newArray t c (some (expr o fuel p)) (some (expr o fuel x)) m k z (inits.map fun (q, x) => (q, expr o fuel x)) rz
        (rest.map fun (q, x) => (q, expr o fuel x)) f d none none (fix o s) fb := by
  simp [expr]

theorem seq_newArray_placement_const (o : Seq) (fuel : Nat) (t : Ty) (c : Bool) (p : TExpr) (m k : Nat) (z : Bool)
    (inits : List (List Nat × TExpr)) (rz : Bool) (rest : List (List Nat × TExpr)) (f : Option Lookup.FunId) (d : Dealloc) (s : Seq)
    (fb : Option Basic) :
    expr o (fuel + 1) (.newArray t c (some p) none m k z inits rz rest f d none none s fb) =
      .newArray t c (some (expr o fuel p)) none m k z (inits.map fun (q, x) => (q, expr o fuel x)) rz
        (rest.map fun (q, x) => (q, expr o fuel x)) f d none none s fb := by
  simp [expr]

end Sequencing

namespace Elab

theorem kids_newArray_placement (t : Ty) (c : Bool) (p : TExpr) (b : Option TExpr) (m k : Nat) (z : Bool)
    (inits : List (List Nat × TExpr)) (rz : Bool) (rest : List (List Nat × TExpr)) (f : Option Lookup.FunId) (d : Dealloc) (s : Seq)
    (fb : Option Basic) :
    (TExpr.newArray t c (some p) b m k z inits rz rest f d none none s fb).kids =
      p :: (b.toList ++ inits.map (·.2) ++ rest.map (·.2)) := by
  simp [TExpr.kids]

theorem arrayTarget_same (c : Bool) (et : Ty) (n : Nat) :
    (unqualElem (.array c et n) == unqualElem (.array false et n)) = true := by
  simp [unqualElem]

theorem arrayTarget_other_bound (c : Bool) (et : Ty) (m n : Nat) (h : m ≠ n) :
    (unqualElem (.array c et m) == unqualElem (.array false et n)) = false := by
  simp [unqualElem, h]

theorem arrayTarget_other_elem (c : Bool) (e et : Ty) (n : Nat) (h : unqualElem e ≠ unqualElem et) :
    (unqualElem (.array c e n) == unqualElem (.array false et n)) = false := by
  simp [unqualElem, h]

end Elab

namespace Eval

theorem nullOnInvalid_placed {α : Type} (ntE : Option α) (p : α) : nullOnInvalid ntE (some p) = true := by
  simp [nullOnInvalid]

theorem nullOnInvalid_nothrow {α : Type} (x : α) (pl : Option α) : nullOnInvalid (some x) pl = true := by
  simp [nullOnInvalid]

theorem nullOnInvalid_plain {α : Type} : nullOnInvalid (none : Option α) none = false := rfl

theorem reusedAlloc_dynamic (a : Alloc) (p : List Nat) (i n : Nat) : (reusedAlloc a p i n).dynamic = a.dynamic := rfl

theorem reusedAlloc_arrayNew (a : Alloc) (p : List Nat) (i n : Nat) : (reusedAlloc a p i n).arrayNew = a.arrayNew := rfl

theorem reusedAlloc_align (a : Alloc) (p : List Nat) (i n : Nat) : (reusedAlloc a p i n).align = a.align := rfl

theorem reusedAlloc_states_below (a : Alloc) (p : List Nat) (i n : Nat) :
    ∀ e ∈ (reusedAlloc a p i n).states, p.isPrefixOf e.1 = false := by
  intro e he
  simp only [reusedAlloc, List.mem_filter] at he
  simpa using he.2

theorem reusedAlloc_ended_below (a : Alloc) (p : List Nat) (i n : Nat) :
    ∀ q ∈ (reusedAlloc a p i n).ended, p.isPrefixOf q = false := by
  intro q hq
  simp only [reusedAlloc, List.mem_filter] at hq
  simpa using hq.2

theorem reusedAlloc_vacant_below (a : Alloc) (p : List Nat) (i n : Nat) :
    ∀ q ∈ (reusedAlloc a p i n).vacant, p.isPrefixOf q = false := by
  intro q hq
  simp only [reusedAlloc, List.mem_filter] at hq
  simpa using hq.2

theorem reusedAlloc_states_keeps (a : Alloc) (p : List Nat) (i n : Nat) (e : List Nat × CState) (he : e ∈ a.states)
    (hp : p.isPrefixOf e.1 = false) : e ∈ (reusedAlloc a p i n).states := by
  simp [reusedAlloc, List.mem_filter, he, hp]

theorem leafPaths_scalar (b : Basic) : leafPaths (.basic b) = [[]] := rfl

theorem leafPaths_class (id : Lookup.ClassId) : leafPaths (.classT id) = [[]] := rfl

theorem leafPaths_length (c : Bool) (t : Ty) (n : Nat) :
    (leafPaths (.array c t n)).length = n * (leafPaths t).length := by
  simp only [leafPaths]
  induction n with
  | zero => simp
  | succ n ih =>
    rw [List.range_succ, List.flatMap_append, List.length_append, ih]
    simp [Nat.succ_mul]

theorem leafPaths_class_array (c : Bool) (id : Lookup.ClassId) (n : Nat) :
    leafPaths (.array c (.classT id) n) = (List.range n).map fun j => [j] := by
  simp only [leafPaths]
  induction n with
  | zero => simp
  | succ n ih => rw [List.range_succ, List.flatMap_append, ih]; simp

end Eval

end Cxx
