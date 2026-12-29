import Cxx.Eval.Const
/-! The constant evaluation of calls of constexpr functions, slice 2 (S53; [expr.const.core]/2, /9, [expr.const.init]/2,
/3, [expr.eq]/4, [lex.string]/9; DESIGN.md component 7, MODEL.md 9.2): pointers, references and class objects without
constructors in the machine's constant mode (`valOfC`, `outsideVarF`, `outsideCells`, `alloc`, `nonUnique` in
`Cxx/Eval/Machine.lean`; `resultPtr`, `resultVal` in `Cxx/Eval/Const.lean`; `NotConstant.machine` in `Cxx/Sema/Elab.lean`).

- `resultPtr_outside`, `resultPtr_ofC`: the boundary's conversion is the inverse of `valOfC`'s on the allocation of an
  object whose lifetime did not begin within the evaluation: `CPtr.elem` of its root, path, element and bound, an object
  that is not an array element (`single`) the element 0 or 1 of an array of one.
- `resultPtr_created`, `resultVal_created`: a pointer into an allocation that is neither an outside object nor a string
  literal object of the evaluation, one created within the evaluation, is never a constant value at the boundary.
- `resultPtr_str`: a pointer into a string literal object of the evaluation is `CRoot.str` of its units.
- `alloc_old`: for a type without class, `alloc` is S52's (which stopped only for a class type).
- `outsideCells_scalar`: for an object whose values cross no union, `outsideCells` is S52's fold of the values into the
  zero-initialized cells.
- `couldOverlap_self`, `couldOverlap_nil`, `couldOverlap_diff`: two evaluations of one string-literal could give one
  object (the draft's `b2`), and two that differ at the offsets compared could not.
- `machine_iff`: the constant mode decides exactly `constexprCall` and `tempPtr`. -/
namespace Cxx

namespace Eval
open Elab (CPtr CVal NotConstant couldOverlap)

theorem resultPtr_outside (s : State) (x : OutsideObj) (a : Nat) (path : List Nat) (i n : Nat)
    (h : s.outside.find? (·.alloc == a) = some x) :
    resultPtr s (.elem a path i n) = .ok (CPtr.elem { root := .obj x.obj x.static, path := path } i n false) ∧
    resultPtr s (.whole a path (i == 1)) = .ok (CPtr.elem { root := .obj x.obj x.static, path := path } (if i == 1 then 1 else 0) 1 true) := by
  constructor <;> simp [resultPtr, resultAt, h]

/-- The inverse on outside roots: a pointer value `CPtr.elem` with an object root as `valOfC` makes it (`Ptr.ofC`), for
an element of an array, or for an object that is not one at index 0 or 1 of its array of one, converts back to itself. -/
theorem resultPtr_ofC (s : State) (x : OutsideObj) (a : Nat) (path : List Nat) (i n : Nat) (single : Bool)
    (h : s.outside.find? (·.alloc == a) = some x) (hs : single = true → n = 1 ∧ i ≤ 1) :
    resultPtr s (Ptr.ofC a path i n single) = .ok (CPtr.elem { root := .obj x.obj x.static, path := path } i n single) := by
  cases single with
  | false => simp [Ptr.ofC, resultPtr, resultAt, h]
  | true =>
    obtain ⟨hn, hi⟩ := hs rfl
    subst hn
    have : i = 0 ∨ i = 1 := by omega
    rcases this with rfl | rfl <;> simp [Ptr.ofC, resultPtr, resultAt, h]

theorem resultPtr_str (s : State) (x : ConstStr) (a : Nat) (path : List Nat) (i n : Nat)
    (h0 : s.outside.find? (·.alloc == a) = none) (h : s.cstrs.find? (·.alloc == a) = some x) :
    resultPtr s (.elem a path i n) = .ok (CPtr.elem { root := .str x.basic x.units x.ev, path := path } i n false) := by
  simp [resultPtr, resultAt, h0, h]

theorem resultPtr_created (s : State) (a : Nat) (path : List Nat) (i n : Nat) (past : Bool)
    (h0 : s.outside.find? (·.alloc == a) = none) (h1 : s.cstrs.find? (·.alloc == a) = none)
    (hi : s.ctinfos.find? (·.2 == a) = none) :
    (∀ c, resultPtr s (.elem a path i n) ≠ .ok c) ∧ (∀ c, resultPtr s (.whole a path past) ≠ .ok c) := by
  constructor <;> intro c <;> simp only [resultPtr, resultAt, h0, h1, hi] <;> (repeat' split) <;> simp

theorem resultVal_created (s : State) (a : Nat) (path : List Nat) (i n : Nat)
    (h0 : s.outside.find? (·.alloc == a) = none) (h1 : s.cstrs.find? (·.alloc == a) = none)
    (hi : s.ctinfos.find? (·.2 == a) = none) :
    ∀ c, resultVal s (.ptr (.elem a path i n)) ≠ .ok c := by
  intro c hc
  simp only [resultVal] at hc
  cases hp : resultPtr s (.elem a path i n) with
  | error e => simp [hp, Except.map] at hc
  | ok q => exact (resultPtr_created s a path i n false h0 h1 hi).1 q hp

/-- S52's `alloc`, which stopped in the constant mode for an object of class type created within the evaluation. -/
def oldAlloc (ty : Ty) (cells : Array (Option Val)) : M Nat := do
  if ty.hasClass && (← inConst) then
    notConst (.notYet "an object of class type created within the evaluation (slices 2 and 3 of the constant evaluation of calls, CLAUDE.md \"Next\")")
  allocRaw ty cells

theorem alloc_old (ty : Ty) (cells : Array (Option Val)) (h : ty.hasClass = false) (s : State) :
    (oldAlloc ty cells).run s = (alloc ty cells).run s := by
  simp [oldAlloc, alloc, h, inConst, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run, pure,
    EStateM.pure]

/-- S52's cells of an outside object usable in constant expressions: each value at its cell, oldest write first. -/
def oldCells (L : Layouts) (ty : Ty) (vals : List (List Nat × Val)) : Array (Option Val) :=
  vals.foldl (fun cells (p, v) => cells.set! (L.cellIndex ty p) (some v)) (zeroCells L ty)

/-- (S57: and no value is a union's record of its active member, at a union's path.) -/
theorem foldl_noUnion (L : Layouts) (ty : Ty) (vals : List (List Nat × Val)) (c : Array (Option Val))
    (h : ∀ pv ∈ vals, unionSteps L ty [] pv.1 = []) (hu : ∀ pv ∈ vals, L.isUnionAt ty pv.1 = false) :
    vals.foldl (fun cells (p, v) =>
      let cells := (unionSteps L ty [] p).foldl (fun cs (pre, k) => activeCells L ty cs pre k) cells
      if L.isUnionAt ty p then match v with
        | .int j => if j < 0 then inactiveCells L ty cells p else activeCells L ty cells p j.toNat
        | _ => cells
      else cells.set! (L.cellIndex ty p) (some v)) c =
    vals.foldl (fun cells (p, v) => cells.set! (L.cellIndex ty p) (some v)) c := by
  induction vals generalizing c with
  | nil => rfl
  | cons pv rest ih =>
    obtain ⟨p, v⟩ := pv
    have hp : unionSteps L ty [] p = [] := h (p, v) (by simp)
    have hq : L.isUnionAt ty p = false := hu (p, v) (by simp)
    simp only [List.foldl_cons, hp, hq, List.foldl_nil]
    exact ih _ (fun x hx => h x (by simp [hx])) (fun x hx => hu x (by simp [hx]))

/-- (S57: for values none of which is at a union's path, as before S57 none was.) -/
theorem outsideCells_scalar (L : Layouts) (ty : Ty) (vals : List (List Nat × Val))
    (h : ∀ pv ∈ vals, unionSteps L ty [] pv.1 = []) (hu : ∀ pv ∈ vals, L.isUnionAt ty pv.1 = false) :
    outsideCells L ty vals = oldCells L ty vals := by
  unfold outsideCells oldCells
  exact foldl_noUnion L ty vals _ h hu

theorem couldOverlap_self (xs : List Nat) (i : Nat) : couldOverlap xs xs i i = true := by
  unfold couldOverlap
  simp only [List.all_eq_true]
  intro k _
  have : Int.ofNat k - (Int.ofNat i - Int.ofNat i) = Int.ofNat k := by omega
  simp only [this]
  split
  · simp
  · rfl

theorem couldOverlap_nil (ys : List Nat) (i j : Nat) : couldOverlap [] ys i j = true := rfl

/-- Two string literal objects whose units differ at the elements compared, at one offset, are never one object. -/
theorem couldOverlap_diff (xs ys : List Nat) (i : Nat) (hx : i < xs.length) (hy : i < ys.length) (hd : xs[i]? ≠ ys[i]?) :
    couldOverlap xs ys i i = false := by
  unfold couldOverlap
  rw [Bool.eq_false_iff]
  intro hall
  simp only [List.all_eq_true, List.mem_range] at hall
  have h := hall i hx
  simp only [Int.ofNat_eq_natCast, Int.sub_self, Int.sub_zero] at h
  have h1 : (0 : Int) ≤ (i : Int) := by omega
  have h2 : (i : Int) < (ys.length : Int) := by omega
  simp only [h1, h2, decide_true, Bool.and_self, ite_true, Int.toNat_natCast, beq_iff_eq] at h
  exact hd h

end Eval

namespace Elab

theorem machine_iff (r : NotConstant) : r.machine = true ↔ r = .constexprCall ∨ r = .tempPtr := by
  cases r <;> simp [NotConstant.machine]

end Elab

end Cxx
