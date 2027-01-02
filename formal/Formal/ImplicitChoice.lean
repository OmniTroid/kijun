import Cxx.Eval.Const
/-! Implicit object creation's choice beyond the first maximal array (S71; [intro.object]/2, /13 and its note, /14,
[basic.types.general]/8, [class.prop]/8, [basic.life]/3, /7, /8, [expr.delete]/2; MODEL.md 9.1's S71 [D], 9.4's S71 [I]). The
cheap properties:

- `implicitLifetimeTy_array`, `implicitLifetimeTy_ref`, `unbegunPaths_scalar`, `unbegunPaths_ptr`, `unbegunPaths_union`,
  `unbegunPaths_not_il`, `elemUnbegun_not_il`, `elemUnbegun_scalar`: an array type is an implicit-lifetime type whatever its
  element type, a reference is none; a scalar is created with its lifetime begun (no subobject left out), a union with none of
  its members' lifetimes begun (S69's reading) and nothing below it left out, no class that is not an implicit-lifetime class is
  created implicitly on its own, and the elements of an array of one are left out whole.
- `unbegunIn_whole`, `unbegunIn_none`, `unbegunIn_mem`: the entries of `Alloc.unbegun` for an array of a class that is not an
  implicit-lifetime class are its elements, every one of them, and nothing for a type all of whose subobjects' lifetimes begin;
  each entry lies within an element in the range.
- `markArith_explicit`, `implicitRevise_noCall`, `implicitRevise_arith`, `implicitRevise_placed`, `classAround_noCall`,
  `aroundPtr_other`, `aroundNorm_none`: an allocation no allocation function call made, or one whose array no arithmetic used
  and no placement new-expression created the first element of, is untouched by the new paths; the revision of the choice applies
  only when no pointer but the start designated an element (its precondition).
- `aroundNorm_start`, `aroundNorm_sub`, `aroundPtr_first`: after `classAround`, a pointer to the old object or into it reads, for
  comparison and subtraction, as one to the array's first element or to its corresponding subobject, and arithmetic back to the
  first element gives the pointer to the storage's start, the old object.
- `implicitArray_maximal`: the array of the choice (and of `classAround`, `implicitRevise`) has the most elements of `T` that fit
  in the `n` bytes requested. -/
namespace Cxx

namespace Eval

theorem implicitLifetimeTy_array (L : Layouts) (c : Bool) (e : Ty) (n : Nat) :
    implicitLifetimeTy L (.array c e n) = true := by
  simp [implicitLifetimeTy, unqual]

theorem implicitLifetimeTy_ref (L : Layouts) (c : Bool) (t : Ty) (rv : Bool) : implicitLifetimeTy L (.ref c t rv) = false := by
  simp [implicitLifetimeTy, unqual]

theorem unbegunPaths_scalar (L : Layouts) (f : Nat) (b : Basic) (hb : b ≠ .void) :
    unbegunPaths L (f + 1) (.basic b) = some [] := by
  cases b <;> simp_all [unbegunPaths]

theorem unbegunPaths_ptr (L : Layouts) (f : Nat) (c : Bool) (t : Ty) : unbegunPaths L (f + 1) (.ptr c t) = some [] := by
  simp [unbegunPaths]

theorem unbegunPaths_union (L : Layouts) (f : Nat) (id : Lookup.ClassId) (c : ClassLayout) (h : L.cls? id = some c)
    (hi : c.implicitLifetime = true) (hd : c.dynamic = false) (hu : c.isUnion = true) :
    unbegunPaths L (f + 1) (.classT id) = some [] := by
  simp [unbegunPaths, h, hi, hd, hu]

theorem unbegunPaths_not_il (L : Layouts) (f : Nat) (id : Lookup.ClassId) (c : ClassLayout) (h : L.cls? id = some c)
    (hi : c.implicitLifetime = false) : unbegunPaths L (f + 1) (.classT id) = none := by
  simp [unbegunPaths, h, hi]

theorem elemUnbegun_not_il (L : Layouts) (id : Lookup.ClassId) (c : ClassLayout) (h : L.cls? id = some c)
    (hi : c.implicitLifetime = false) : elemUnbegun L (.classT id) = some [[]] := by
  simp [elemUnbegun, implicitLifetimeTy, unqual, h, hi]

theorem elemUnbegun_scalar (L : Layouts) (b : Basic) (hb : b ≠ .void) : elemUnbegun L (.basic b) = some [] := by
  have hi : implicitLifetimeTy L (.basic b) = true := by cases b <;> simp_all [implicitLifetimeTy, unqual]
  simp only [elemUnbegun, hi, ite_true, unqual]
  exact unbegunPaths_scalar L 999 b hb

theorem flatMap_single (l : List Nat) : l.flatMap (fun j => [[j]]) = l.map (fun j => [j]) := by
  induction l with
  | nil => rfl
  | cons x xs ih => simp [List.flatMap_cons, ih]

theorem unbegunIn_whole (m : Nat) : unbegunIn [[]] 0 m = (List.range m).map (fun j => [j]) := by
  simp only [unbegunIn, List.range_eq_range', Nat.sub_zero]
  simpa using flatMap_single (List.range' 0 m)

theorem unbegunIn_none (lo m : Nat) : unbegunIn [] lo m = [] := by
  simp [unbegunIn]

theorem unbegunIn_mem (ps : List (List Nat)) (lo m : Nat) (q : List Nat) (h : q ∈ unbegunIn ps lo m) :
    ∃ j p, lo ≤ j ∧ j < m ∧ p ∈ ps ∧ q = j :: p := by
  simp only [unbegunIn, List.mem_flatMap, List.mem_range', List.mem_map] at h
  obtain ⟨j, ⟨i, hi, hj⟩, p, hp, hq⟩ := h
  exact ⟨j, p, by omega, by omega, hp, hq.symm⟩

theorem markArith_explicit (a : Nat) (s : State) (al : Alloc) (h : s.allocs[a]? = some al) (hi : al.implicit = false) :
    (markArith a).run s = .ok () s := by
  simp [markArith, getAlloc, h, hi, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

theorem implicitRevise_noCall (a : Nat) (ty : Ty) (ar : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hc : al.call = none) : (implicitRevise a ty ar).run s = .ok false s := by
  simp [implicitRevise, getAlloc, h, hc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure, EStateM.run]

/-- The revision's precondition: no pointer but the storage's start ever designated an element of the array chosen first. -/
theorem implicitRevise_arith (a : Nat) (ty : Ty) (ar : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hr : al.arith = true) : (implicitRevise a ty ar).run s = .ok false s := by
  unfold implicitRevise
  cases hc : al.call with
  | none => simp [getAlloc, h, hc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
      EStateM.run]
  | some x =>
    cases ht : al.ty <;>
    simp [getAlloc, h, hc, ht, hr, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
      EStateM.run]

/-- The revision's precondition: no placement new-expression created the first element (whose delete-expression S71's
`viaElem` takes as that new-expression's object). -/
theorem implicitRevise_placed (a : Nat) (ty : Ty) (ar : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hr : al.placedFirst = true) : (implicitRevise a ty ar).run s = .ok false s := by
  unfold implicitRevise
  cases hc : al.call with
  | none => simp [getAlloc, h, hc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
      EStateM.run]
  | some x =>
    cases ht : al.ty <;>
    simp [getAlloc, h, hc, ht, hr, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
      EStateM.run]

theorem classAround_noCall (a : Nat) (s : State) (al : Alloc) (h : s.allocs[a]? = some al) (hc : al.call = none)
    (hb : al.around = none) : (classAround a).run s = .ok none s := by
  simp [classAround, getAlloc, h, hc, hb, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure, EStateM.run]

theorem aroundPtr_other (p : Ptr) (s : State) (h : ∀ b m, p ≠ .elem b [] 0 m) : (aroundPtr p).run s = .ok p s := by
  cases p with
  | elem b path i m =>
    cases path with
    | nil =>
      cases i with
      | zero => exact absurd rfl (h b m)
      | succ i => simp [aroundPtr, pure, EStateM.pure, EStateM.run]
    | cons => simp [aroundPtr, pure, EStateM.pure, EStateM.run]
  | _ => simp [aroundPtr, pure, EStateM.pure, EStateM.run]

theorem aroundPtr_first (b a m : Nat) (s : State) (bl : Alloc) (h : s.allocs[b]? = some bl) (ha : bl.aroundOf = some a) :
    (aroundPtr (.elem b [] 0 m)).run s = .ok (.whole a [] false) s := by
  simp [aroundPtr, getAlloc, h, ha, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

theorem aroundNorm_none (p : Ptr) (a : Nat) (s : State) (al : Alloc) (hp : allocOf p = some a) (h : s.allocs[a]? = some al)
    (hb : al.around = none) : (aroundNorm p).run s = .ok p s := by
  simp [aroundNorm, hp, getAlloc, h, hb, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

theorem aroundNorm_start (a b : Nat) (s : State) (al bl : Alloc) (h : s.allocs[a]? = some al) (hb : al.around = some b)
    (hbl : s.allocs[b]? = some bl) :
    (aroundNorm (.whole a [] false)).run s = .ok (.elem b [] 0 (arrayLen bl.ty)) s := by
  simp [aroundNorm, allocOf, getAlloc, h, hb, hbl, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

/-- After `classAround`, a pointer into the old object designates the corresponding subobject of the array's first element. -/
theorem aroundNorm_sub (a b : Nat) (k : Nat) (path : List Nat) (past : Bool) (s : State) (al bl : Alloc)
    (h : s.allocs[a]? = some al) (hb : al.around = some b) (hbl : s.allocs[b]? = some bl) :
    (aroundNorm (.whole a (k :: path) past)).run s = .ok (.whole b (0 :: k :: path) past) s := by
  simp [aroundNorm, allocOf, getAlloc, h, hb, hbl, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

/-- The maximal array: one more element of `T` would not fit in the `n` bytes requested. -/
theorem implicitArray_maximal (sz n : Nat) (h0 : 0 < sz) : n < (n / sz + 1) * sz := by
  rw [Nat.add_mul, Nat.one_mul]
  have := Nat.lt_div_mul_add (a := n) h0
  omega

end Eval

end Cxx
