import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! S68's remaining stops (S73; [conv.array]/1, [intro.object]/2, /10, /13, /14, [expr.add]/4, /6, [basic.compound]/3,
[basic.life]/2; MODEL.md 9.1's S73 [D], 9.4's S73 [I]). The cheap properties:

- `kids_decay`, `seq_decay`: the array type the array-to-pointer conversion carries is no operand: the walkers and the sequencing
  step treat the node as before.
- `decayAt_old`, `decayAt_dead`, `decayAt_not_similar`: off the start of an allocation function call's storage, a decay of a
  glvalue whose object is of a type similar to its type gives the pointer it gave before S73 (and so does one into storage whose
  duration ended); one whose object is not is undefined ([conv.array]/1).
- `decayChoose_first`: the choice for an array type of a glvalue designating the start of storage holding no object gives the
  pointer to the first element of its first element, of an array of the glvalue's bound.
- `down_head`, `interconvertible_root`, `startObjs_find_old`, `startObjs_find_revise`: the objects at the start (`startObjs`) begin
  with the former lists of `resolveAt0` and `fromVoid` (the object, an array's first element, the objects pointer-interconvertible
  with that) and of `implicitRevise` (those pointer-interconvertible with the new first element), so wherever those found an
  object, the new list finds the same: every operation S68 to S72 resolved, and every revision S71 made, is unchanged.
- `implicitRevise_arith`: the revision is still refused once arithmetic used the array (S71's path kept).
- `kEmpty_related`, `arithNone_undefined`: `kEmpty` gives no answer where the operation's type is that of an object at the start
  of the one used, and where it gives one the arithmetic is reported undefined.
- `markNeed_explicit`, `inCallStorage_reused`: allocations implicit object creation did not create are untouched by `Alloc.need`;
  the object a placement new-expression created anew after a reuse is no candidate element of an implicitly created array.
- `placeBase_none`, `familyPaths_none`, `rootFamily_none`: storage without S71's array (`Alloc.around`, `Alloc.aroundOf`) is
  placed in as before S73.
- `killRegion_size`, `killRegion_self`, `foldl_killRegion_size`, `killOne_around`: the release of the storage still ends the
  array whose first element its object is. -/
namespace Cxx

theorem kids_decay (t : Ty) (a : TExpr) : (TExpr.decay t a).kids = [a] := rfl

theorem seq_decay (o : Seq) (f : Nat) (t : Ty) (a : TExpr) :
    Sequencing.expr o (f + 1) (TExpr.decay t a) = TExpr.decay t (Sequencing.expr o f a) := by
  simp [Sequencing.expr]

namespace Eval

/-- Off the start of an allocation function call's storage within its duration, a decay whose object is of a type similar to
the glvalue's gives the pointer it gave before S73, the state unchanged. -/
theorem decayAt_old (loc : Loc) (ty : Ty) (s : State) (a : Alloc) (ha : s.allocs[loc.alloc]? = some a)
    (hs : loc.path ≠ [] ∨ a.call = none) (hsim : Overload.similar (unqual (s.layouts.typeAt a.ty loc.path)) (unqual ty) = true) :
    (decayAt loc ty).run s = .ok (.elem loc.alloc loc.path 0 (arrayLen (s.layouts.typeAt a.ty loc.path))) s := by
  have hc : ¬((loc.path = [] ∧ a.call.isSome = true) ∧ a.live = true) := by
    rcases hs with h | h
    · simp [h]
    · simp [h]
  simp only [EStateM.run, decayAt, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha,
    EStateM.pure, pure]
  simp [hc, hsim, EStateM.get, EStateM.bind, EStateM.pure]

/-- The same in storage whose duration ended: no check, the former pointer. -/
theorem decayAt_dead (loc : Loc) (ty : Ty) (s : State) (a : Alloc) (ha : s.allocs[loc.alloc]? = some a)
    (hd : a.live = false) :
    (decayAt loc ty).run s = .ok (.elem loc.alloc loc.path 0 (arrayLen (s.layouts.typeAt a.ty loc.path))) s := by
  simp only [EStateM.run, decayAt, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha,
    EStateM.pure, pure]
  simp [hd, EStateM.get, EStateM.bind, EStateM.pure]

/-- [conv.array]/1: a decay, off the start of an allocation function call's storage, of a glvalue designating an object of a
type not similar to its type is undefined (before S73 a pointer into an array of one element). -/
theorem decayAt_not_similar (loc : Loc) (ty : Ty) (s : State) (a : Alloc) (ha : s.allocs[loc.alloc]? = some a)
    (hs : loc.path ≠ [] ∨ a.call = none) (hl : a.live = true)
    (hsim : Overload.similar (unqual (s.layouts.typeAt a.ty loc.path)) (unqual ty) = false) :
    ∃ m, (decayAt loc ty).run s = .error (.undefined m) s := by
  have hc : ¬((loc.path = [] ∧ a.call.isSome = true) ∧ a.live = true) := by
    rcases hs with h | h
    · simp [h]
    · simp [h]
  have hb : (loc.path == [] && a.call.isSome && a.live) = false := by
    rcases hs with h | h
    · simp [h]
    · simp [h]
  refine ⟨toString "an array-to-pointer conversion of a glvalue whose result is not an object of a type similar to its type" ++
    toString " " ++ toString "[conv.array]/1", ?_⟩
  simp only [EStateM.run, decayAt, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha,
    EStateM.pure, pure]
  simp only [hb, Bool.false_eq_true, ↓reduceIte]
  simp [hsim, hl, EStateM.get, EStateM.bind, ub, stop, throw, throwThe, MonadExceptOf.throw, EStateM.throw]

theorem run_bind_ok {α β : Type} (m : M α) (f : α → M β) (s : State) (p : β) (s' : State)
    (h : (m >>= f).run s = .ok p s') : ∃ x s1, m.run s = .ok x s1 ∧ (f x).run s1 = .ok p s' := by
  simp only [EStateM.run, bind, EStateM.bind] at h ⊢
  cases hm : m s with
  | ok x s1 => rw [hm] at h; exact ⟨x, s1, rfl, h⟩
  | error e s1 => rw [hm] at h; cases h

/-- Step 3 (a): implicit object creation's choice for the array type `T` of a glvalue designating the start of storage holding
no object gives the pointer to the first element of the first element of the array chosen, an array of `T`'s bound. -/
theorem decayChoose_first (a : Nat) (T : Ty) (sz size : Nat) (s : State) (p : Ptr) (s' : State)
    (h : (decayChoose a T sz size).run s = .ok p s') : p = .elem a [0] 0 (arrayLen T) := by
  unfold decayChoose at h
  split at h
  · simp [EStateM.run, ub, stop, throw, throwThe, MonadExceptOf.throw, EStateM.throw] at h
  · obtain ⟨_, s1, _, h1⟩ := run_bind_ok _ _ _ _ _ h
    obtain ⟨_, s2, _, h2⟩ := run_bind_ok _ _ _ _ _ h1
    simp only [EStateM.run, pure, EStateM.pure, EStateM.Result.ok.injEq] at h2
    exact h2.1.symm

theorem typeAt_nil (L : Layouts) (t : Ty) : L.typeAt t [] = t := by
  cases t <;> simp [Layouts.typeAt]

theorem down_head (L : Layouts) (root : Ty) (f : Nat) (p : List Nat) :
    ∃ rest, interconvertible.down L root (f + 1) p = p :: rest := by
  unfold interconvertible.down
  split
  · split
    · split
      · exact ⟨_, rfl⟩
      · split
        · exact ⟨_, rfl⟩
        · exact ⟨_, rfl⟩
    · exact ⟨_, rfl⟩
  · exact ⟨_, rfl⟩

/-- The objects pointer-interconvertible with an object of type `root` at the root, and with the first element of an array at
the root: those within them, the object first. -/
theorem interconvertible_root (L : Layouts) (root : Ty) :
    ∃ rest, interconvertible L root [] = [] :: rest :=
  down_head L root 999 []

theorem interconvertible_array_root (L : Layouts) (c : Bool) (e : Ty) (n : Nat) :
    interconvertible L (.array c e n) [] = [[]] := by
  simp [interconvertible, interconvertible.up, interconvertible.down, typeAt_nil]

theorem interconvertible_first (L : Layouts) (c : Bool) (e : Ty) (n : Nat) :
    ∃ rest, interconvertible L (.array c e n) [0] = [0] :: rest := by
  have : interconvertible L (.array c e n) [0] = interconvertible.down L (.array c e n) 1000 [0] := by
    simp [interconvertible, interconvertible.up, typeAt_nil]
  rw [this]
  exact down_head L _ 999 [0]

/-- `startObjs` of an array: the array, then the objects pointer-interconvertible with its first element, then the rest. -/
theorem startObjs_array (L : Layouts) (c : Bool) (e : Ty) (n : Nat) :
    ∃ rest, startObjs L (.array c e n) = [] :: (interconvertible L (.array c e n) [0] ++ rest) := by
  unfold startObjs
  rw [startObjs.go, interconvertible_array_root]
  simp only [List.flatMap_cons, List.flatMap_nil, List.append_nil, typeAt_nil, List.nil_append, List.cons_append]
  rw [startObjs.go]
  exact ⟨_, rfl⟩

/-- `startObjs` of any type: the objects pointer-interconvertible with the object, then the rest. -/
theorem startObjs_any (L : Layouts) (root : Ty) :
    ∃ rest, startObjs L root = interconvertible L root [] ++ rest := by
  unfold startObjs
  rw [startObjs.go]
  exact ⟨_, rfl⟩

/-- `resolveAt0`'s and `fromVoid`'s former list for an array at the start: wherever it found an object, `startObjs` finds the
same. -/
theorem startObjs_find_old_array (L : Layouts) (c : Bool) (e : Ty) (n : Nat) (P : List Nat → Bool) (q : List Nat)
    (h : (([] : List Nat) :: [0] :: interconvertible L (.array c e n) [0]).find? P = some q) :
    (startObjs L (.array c e n)).find? P = some q := by
  obtain ⟨rest, hs⟩ := startObjs_array L c e n
  obtain ⟨r0, h0⟩ := interconvertible_first L c e n
  rw [hs, h0]
  rw [h0] at h
  simp only [List.find?_cons, List.cons_append] at h ⊢
  cases hp : P [] with
  | true => simp [hp] at h ⊢; exact h
  | false =>
    simp only [hp] at h ⊢
    cases hq : P [0] with
    | true => simp [hq] at h ⊢; exact h
    | false =>
      simp only [hq] at h ⊢
      rw [List.find?_append, h]
      rfl

/-- The same for an object that is not an array (an object a placement new-expression created): the former list was the object
and those pointer-interconvertible with it. -/
theorem startObjs_find_old (L : Layouts) (root : Ty) (P : List Nat → Bool) (q : List Nat)
    (h : (([] : List Nat) :: interconvertible L root []).find? P = some q) :
    (startObjs L root).find? P = some q := by
  obtain ⟨rest, hs⟩ := startObjs_any L root
  obtain ⟨r0, h0⟩ := interconvertible_root L root
  rw [hs, h0]
  rw [h0] at h
  simp only [List.find?_cons, List.cons_append] at h ⊢
  cases hp : P [] with
  | true => simp [hp] at h ⊢; exact h
  | false =>
    simp only [hp] at h ⊢
    rw [List.find?_append, h]
    rfl

/-- `implicitRevise`'s former list, the objects pointer-interconvertible with the new array's first element: wherever it found
the object of the old element type (which is not the array itself), `startObjs` finds the same, so every revision S71 made is
unchanged. -/
theorem startObjs_find_revise (L : Layouts) (c : Bool) (e : Ty) (n : Nat) (P : List Nat → Bool) (q : List Nat)
    (hn : P [] = false) (h : (interconvertible L (.array c e n) [0]).find? P = some q) :
    (startObjs L (.array c e n)).find? P = some q := by
  obtain ⟨rest, hs⟩ := startObjs_array L c e n
  rw [hs, List.find?_cons, hn]
  simp only
  rw [List.find?_append, h]
  rfl

/-- `kEmpty` gives no answer where an object of the operation's type is at the start of the object the earlier operations
used. -/
theorem kEmpty_related (L : Layouts) (nT nH : Ty → Ty) (H : Ty) (need : Nat) (T : Ty)
    (h : (startChain L 1000 H).any (nT · == nT T) = true) : kEmpty L nT nH H need T = false := by
  simp [kEmpty, h]

/-- Where `kEmpty` answers, pointer arithmetic on the start is reported undefined. -/
theorem arithNone_undefined (al : Alloc) (here T : Ty) (s : State)
    (h : kEmpty s.layouts unqual (startUse al here).2.2 (startUse al here).1 (startUse al here).2.1 T = true) :
    ∃ m, (arithNone al here T).run s = .error (.undefined m) s := by
  unfold arithNone
  simp only [EStateM.run, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get]
  simp only [h, ↓reduceIte]
  simp only [ub, stop, throw, throwThe, MonadExceptOf.throw, EStateM.throw, EStateM.bind]
  exact ⟨_, rfl⟩

/-- `Alloc.need` is recorded only for an array implicit object creation created. -/
theorem markNeed_explicit (a k : Nat) (s : State) (al : Alloc) (ha : s.allocs[a]? = some al) (hi : al.implicit = false) :
    (markNeed a k).run s = .ok () s := by
  simp [EStateM.run, markNeed, getAlloc, ha, hi, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure]

/-- The object a placement new-expression created anew after a reuse is no candidate element of an implicitly created array:
arithmetic from it is the arithmetic on a complete object. -/
theorem inCallStorage_reused (a : Nat) (path : List Nat) (s : State) (al : Alloc) (ha : s.allocs[a]? = some al) (b : Nat)
    (hr : al.reuses = some b) : (inCallStorage a path).run s = .ok false s := by
  simp [EStateM.run, inCallStorage, getAlloc, ha, hr, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure]

theorem placeBase_none (a : Nat) (s : State) (al : Alloc) (ha : s.allocs[a]? = some al) (hn : al.aroundOf = none) :
    (placeBase a).run s = (regionBase a).run s := by
  simp [EStateM.run, placeBase, getAlloc, ha, hn, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure]

theorem familyPaths_none {α : Type} (x : Alloc) (path : α → List Nat) (xs : List α) (hn : x.aroundOf = none) :
    familyPaths x path xs = xs := by
  simp [familyPaths, hn]

theorem killRegion_size (arr : Array Alloc) (j : Nat) : (killRegion arr j).size = arr.size := by
  unfold killRegion
  split <;> simp [Array.set!]

theorem foldl_killRegion_size (l : List Nat) (arr : Array Alloc) : (l.foldl killRegion arr).size = arr.size := by
  induction l generalizing arr with
  | nil => rfl
  | cons j l ih => simp only [List.foldl_cons]; rw [ih, killRegion_size]

theorem killRegion_self (arr : Array Alloc) (j : Nat) (hj : j < arr.size) :
    ∃ x, (killRegion arr j)[j]? = some x ∧ x.live = false := by
  unfold killRegion
  have : arr[j]? = some arr[j] := Array.getElem?_eq_getElem hj
  rw [this]
  refine ⟨{ arr[j] with live := false }, ?_, rfl⟩
  simp [Array.set!, hj]

/-- S71's array whose first element the object of an allocation function call is (`Alloc.around`) ends with that storage. -/
theorem killOne_around (arr : Array Alloc) (i : Nat) (a : Alloc) (h : arr[i]? = some a) (b : Nat) (hb : a.around = some b)
    (hs : b < arr.size) : ∃ x, (killOne arr i)[b]? = some x ∧ x.live = false := by
  unfold killOne
  rw [h]
  simp only [hb]
  apply killRegion_self
  rw [foldl_killRegion_size]
  simp [Array.set!, hs]

end Eval
end Cxx
