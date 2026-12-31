import Cxx.Eval.Const
import Formal.StorageReuse
import Formal.TypeAccess
/-! Non-allocating calls at base class subobjects, beside placed objects and over bytes with values (S76; [intro.object]/2, /3,
/13, /14, /16, [basic.life]/2, /9, /10, [basic.indet]/1; MODEL.md 9.1's S76 [D] and [I], 9.4's S76 [I]). The cheap properties:

- `writeRepr_nil`, `writeRepr_clears`, `writeRepr_keeps`: a write of a cell (`storeVal`, `reusedAlloc`) ends its mark of a value
  implicit object creation did not know (`Alloc.repr`) and keeps the others; without marks it changes nothing.
- `reprCell_nil`, `reprCell_not_indet`, `reprCell_spec`: without marks no cell is one (`readAt`, `readCarry` and the copy of a class
  object are then as before S76: their new stops are guarded by `reprCell`), nor is one whose value is not indeterminate (a mark the
  write of a value left stale).
- `reusedAlloc_repr_range`: the reuse of an object's place by a placement new-expression ends the marks of its cells.
- `bytesState_nil`: with no object within its lifetime over a nonempty range of bytes, the created objects' values are not taken
  as indeterminate or erroneous (`2`, `Alloc.repr`), so a read of them stops rather than report undefined or erroneous behavior.
- `bytesState_lt`: the result is one of the three cases.
- `isBitFieldAt_nil`: a complete object is no bit-field.
- `viewLife_fresh`: an object of an allocation without ends of lifetimes, vacant places, construction states and unions on its path
  is within its lifetime for `viewTarget` (so every empty set S70 chose on such an object is still chosen).
- `overlap_disjoint`: an object within its lifetime whose storage is disjoint from the call's region is not among those the choice
  ends (S69's `overlapObjs_disjoint`, restated for the region's bytes), so only overlapping placed objects matter (S76's test).
- `viewChoose_noView` (S70's `viewChoose_none`, unchanged): an allocation that is no view is never touched, so the run of a program
  without a call of a non-allocating form is unchanged; `nonAllocCall_const`, `nonAllocCall_null` and `nonAllocCall_start` of
  `Formal/TypeAccess.lean` hold unchanged (the constant mode reaches no view). -/
namespace Cxx
namespace Eval

theorem writeRepr_nil (i n : Nat) : writeRepr [] i n = [] := rfl

theorem writeRepr_clears (r : List Nat) (i n j : Nat) (h1 : i ≤ j) (h2 : j < i + n) : (writeRepr r i n).contains j = false := by
  unfold writeRepr
  split
  · rename_i he
    cases r with
    | nil => rfl
    | cons _ _ => simp at he
  · simp [List.mem_filter, h1, h2]

theorem writeRepr_keeps (r : List Nat) (i n j : Nat) (h : j < i ∨ i + n ≤ j) (hm : j ∈ r) : j ∈ writeRepr r i n := by
  unfold writeRepr
  split
  · exact hm
  · simp only [List.mem_filter]
    refine ⟨hm, ?_⟩
    rcases h with h | h <;> simp <;> omega

theorem reprCell_nil (a : Alloc) (i : Nat) (h : a.repr = []) : reprCell a i = false := by
  simp [reprCell, h]

theorem reprCell_not_indet (a : Alloc) (i : Nat) (h : a.indet.contains i = false) : reprCell a i = false := by
  unfold reprCell
  rw [h]
  rfl

theorem reprCell_spec (a : Alloc) (i : Nat) : reprCell a i = true ↔ i ∈ a.indet ∧ i ∈ a.repr := by
  simp [reprCell]

theorem reusedAlloc_repr_range (a : Alloc) (p : List Nat) (i n j : Nat) (h1 : i ≤ j) (h2 : j < i + n) :
    (reusedAlloc a p i n).repr.contains j = false := by
  simp only [reusedAlloc]
  exact writeRepr_clears a.repr i n j h1 h2

theorem bytesState_nil (L : Layouts) (s e : Nat) (h : s < e) : bytesState L [] s e = 2 := by
  have : (0 == e - s) = false := by
    have : e - s ≠ 0 := by omega
    simp [Ne.symm this]
  simp [bytesState, this]

theorem bytesState_lt (L : Layouts) (objs : List (Alloc × List RegionObj)) (s e : Nat) : bytesState L objs s e < 3 := by
  simp only [bytesState]
  split
  · omega
  · split
    · omega
    · split <;> omega

theorem isBitFieldAt_nil (L : Layouts) (root : Ty) : isBitFieldAt L root [] = false := rfl

theorem viewLife_fresh (L : Layouts) (al : Alloc) (path : List Nat) (he : al.ended = []) (hv : al.vacant = [])
    (hs : al.states = []) (hu : unionSteps L al.ty [] path = []) : viewLife L al path = none := by
  have hc : endedCase al path = none := by simp [endedCase, he]
  have hst : stateOf L al path = none := by
    unfold stateOf
    have go : ∀ (q r : List Nat), stateOf.go L al q r none = none := by
      intro q r
      induction r generalizing q with
      | nil => rfl
      | cons k rest ih =>
        simp only [stateOf.go, hs, List.lookup, Option.map]
        exact ih _
    simp [hs, go]
  simp [viewLife, hc, hv, hu, hst]

theorem overlap_disjoint (t : Target) (L : Layouts) (al : Alloc) (s e f : Nat) (path : List Nat) (ty : Ty) (off : Nat)
    (part : Part) (h : endedAlong al path = false) (hd : off + partSize t L part ty ≤ s ∨ e ≤ off) :
    overlapObjs t L al s e (f + 1) path ty off part = .ok ([], true) :=
  overlapObjs_disjoint t L al s e f path ty off part h hd

theorem viewChoose_noView (a : Nat) (ty : Ty) (arith : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hv : al.viewOf = none) : (viewChoose a ty arith).run s = .ok none s :=
  viewChoose_none a ty arith s al h hv

/-! S77: a pointer argument past the end of an object (`nonAllocPath`). On a pointer that is not past the end (it points to an object,
`objectPath p = some q`), the path `nonAllocAt` goes on with is that object's, as S76's `let some path := objectPath p` gave it, so
`nonAllocAt` is S76's: `nonAllocPath_some` and `nonAllocTail_s76` (S76's tail, `S76.nonAllocTail`, is the match S76 wrote). -/

theorem nonAllocPath_some (p : Ptr) (q : List Nat) (h : objectPath p = some q) : nonAllocPath p = q := by
  cases p with
  | elem a path i n =>
    simp only [objectPath] at h
    by_cases hi : i < n
    · simp [hi] at h; simp [nonAllocPath, hi, h]
    · simp [hi] at h
  | whole a path past =>
    cases past <;> simp_all [objectPath, nonAllocPath]
  | null => simp [objectPath] at h

/-- S76's tail of `nonAllocAt` after its checks of the storage: a stop for a pointer past the end of an object. -/
def S76.nonAllocTail (n : Nat) (p : Ptr) (b : Nat) (arr : Bool) (bl : Alloc) : M Ptr :=
  match objectPath p with
  | some path => nonAllocRest n p b arr bl path
  | none => viewNope "the pointer argument points past the end of an object"

theorem nonAllocTail_s76 (n : Nat) (p : Ptr) (b : Nat) (arr : Bool) (bl : Alloc) (q : List Nat) (h : objectPath p = some q) :
    nonAllocRest n p b arr bl (nonAllocPath p) = S76.nonAllocTail n p b arr bl := by
  simp [S76.nonAllocTail, h, nonAllocPath_some p q h]

/-- S77: a pointer past the end of an object is no pointer to an object (`objectPath`), so the empty set (`viewTarget`) is never the
answer for it: the choice is `viewChoose`'s in the region. -/
theorem viewTarget_past (a : Nat) (path : List Nat) (T : Ty) (arith : Bool) (s : State) :
    (viewTarget (.whole a path true) T arith).run s = .ok none s := by
  simp [viewTarget, objectPath, allocOf]; rfl


end Eval
end Cxx
