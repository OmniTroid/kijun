import Cxx.Eval.Const
/-! Implicit object creation in the storage an allocation function call returned, chosen at the first operation whose
definedness depends on the objects created (S68; [intro.object]/13, /14, /16, [basic.types.general]/8, [class.prop]/8; MODEL.md
9.1's S68 [D], 9.4's S68 [I]). The cheap properties:

- `implicitLifetime_aggregate`, `implicitLifetime_trivial`, `implicitLifetime_userDtor`: [class.prop]/8's implicit-lifetime
  classes as `ClassInfo.implicitLifetime` decides them: an aggregate whose destructor is not user-provided is one, a class with
  a trivial default constructor and a trivial destructor that is not deleted is one, and a class with a user-provided
  destructor that is not trivial is none.
- `createsAlive_scalar`, `createsAlive_ptr`, `createsAlive_array`, `createsAlive_not_il`, `createsAlive_class`: the types whose
  creation the machine represents ([basic.types.general]/8: scalar types and arrays of them; implicit-lifetime classes all of
  whose subobjects are of such types); a class that is not an implicit-lifetime class is none, and one that is has no record of
  the dynamic type (`ClassLayout.dynamic` false, so no `ClassLayout.vptr` cell to set).
- `implicitArray_size`, `implicitArray_nonempty`: the array implicit object creation's choice creates, `n / sizeof(T)` elements
  of `T`, fits in the `n` bytes requested and has at least one element when an object of `T` does.
- `resolveAt_path`, `resolveAt_noCall`, `canonStart_noReuse`, `startForArith_zero`, `startForArith_noCall`,
  `implicitActive_explicit`: the new paths are taken only for the start of storage an allocation function call returned
  (`Alloc.call`) or one whose objects implicit object creation created (`Alloc.implicit`) or a placement new-expression of
  another type reused (`Alloc.reusedBy`): every other location, pointer and allocation is unchanged, so the operations of a
  program without allocation function calls are as before (S70: `resolveAt_noCall` and `canonStart_noReuse` restated for an
  allocation that is no non-allocating call's region, `Alloc.viewOf = none`).
- `implicitChoose_zero`: an access to the storage of a request for zero size is undefined under every choice
  ([basic.stc.dynamic.allocation]/2). -/
namespace Cxx

namespace Eval
open Elab (ClassInfo)

theorem implicitLifetime_aggregate (ci : ClassInfo) (ha : ci.aggregate = true) (hu : ci.userDtor = false) :
    ci.implicitLifetime = true := by
  simp [ClassInfo.implicitLifetime, ha, hu]

theorem implicitLifetime_trivial (ci : ClassInfo) (hd : ci.trivialDefault = true) (ht : ci.trivialDtor = true)
    (hdel : ci.dtorDeleted = false) : ci.implicitLifetime = true := by
  simp [ClassInfo.implicitLifetime, hd, ht, hdel]

theorem implicitLifetime_userDtor (ci : ClassInfo) (hu : ci.userDtor = true) (ht : ci.trivialDtor = false) :
    ci.implicitLifetime = false := by
  simp [ClassInfo.implicitLifetime, hu, ht]

theorem createsAlive_scalar (L : Layouts) (f : Nat) (b : Basic) (hb : b ≠ .void) :
    createsAlive L (f + 1) (.basic b) = true := by
  cases b <;> simp_all [createsAlive]

theorem createsAlive_ptr (L : Layouts) (f : Nat) (c : Bool) (t : Ty) : createsAlive L (f + 1) (.ptr c t) = true := by
  simp [createsAlive]

theorem createsAlive_array (L : Layouts) (f : Nat) (c : Bool) (e : Ty) (n : Nat) :
    createsAlive L (f + 1) (.array c e n) = createsAlive L f e := by
  simp [createsAlive]

theorem createsAlive_not_il (L : Layouts) (f : Nat) (id : Lookup.ClassId) (c : ClassLayout) (h : L.cls? id = some c)
    (hc : c.implicitLifetime = false) : createsAlive L (f + 1) (.classT id) = false := by
  simp [createsAlive, h, hc]

theorem createsAlive_class (L : Layouts) (f : Nat) (id : Lookup.ClassId) (h : createsAlive L (f + 1) (.classT id) = true) :
    ∃ c, L.cls? id = some c ∧ c.implicitLifetime = true ∧ c.dynamic = false := by
  simp only [createsAlive] at h
  split at h
  · next c hc =>
    simp only [Bool.and_eq_true, Bool.not_eq_true'] at h
    exact ⟨c, hc, h.1.1, h.1.2⟩
  · exact absurd h (by simp)

theorem implicitArray_size (L : Layouts) (t : Target) (T : Ty) (n : Nat) :
    (L.sizeAlign t (.array false T (n / (L.sizeAlign t T).1))).1 ≤ n := by
  simp only [Layouts.sizeAlign]
  exact Nat.div_mul_le_self n _

theorem implicitArray_nonempty (sz n : Nat) (h0 : 0 < sz) (h : sz ≤ n) : 1 ≤ n / sz :=
  Nat.div_pos h h0

theorem resolveAt_path (l : Loc) (ty : Ty) (h : l.path ≠ []) (s : State) : (resolveAt l ty).run s = .ok l s := by
  have h' : (l.path != []) = true := by simp [h]
  simp [resolveAt, viewLoc, resolveAt0, h', bind, EStateM.bind, pure, EStateM.pure, EStateM.run]

/-- S70: restated with `viewOf = none` (no non-allocating call's region, `viewLoc`). -/
theorem resolveAt_noCall (l : Loc) (ty : Ty) (s : State) (al : Alloc) (h : s.allocs[l.alloc]? = some al)
    (hc : al.call = none) (hv : al.viewOf = none) : (resolveAt l ty).run s = .ok l s := by
  by_cases hp : l.path = []
  · simp [resolveAt, viewLoc, resolveAt0, hp, getAlloc, h, hc, hv, bind, EStateM.bind, get, getThe, MonadStateOf.get,
      EStateM.get, pure, EStateM.pure, EStateM.run]
  · exact resolveAt_path l ty hp s

/-- S70: restated with `viewOf = none` (no non-allocating call's region whose choice was the empty set). -/
theorem canonStart_noReuse (a : Nat) (s : State) (al : Alloc) (h : s.allocs[a]? = some al) (hr : al.reusedBy = none)
    (hv : al.viewOf = none) :
    (canonStart (.whole a [] false)).run s = .ok (.whole a [] false) s := by
  simp [canonStart, getAlloc, h, hr, hv, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

theorem startForArith_zero (p : Ptr) (ety : Ty) (s : State) : (startForArith p ety 0).run s = .ok p s := by
  cases p with
  | whole a path past =>
    cases path with
    | nil => cases past <;> simp [startForArith, pure, EStateM.pure, EStateM.run]
    | cons => simp [startForArith, pure, EStateM.pure, EStateM.run]
  | _ => simp [startForArith, pure, EStateM.pure, EStateM.run]

theorem startForArith_noCall (a : Nat) (ety : Ty) (k : Int) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hc : al.call = none) : (startForArith (.whole a [] false) ety k).run s = .ok (.whole a [] false) s := by
  by_cases hk : k = 0
  · subst hk; exact startForArith_zero _ ety s
  · simp [startForArith, hk, getAlloc, h, hc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
      EStateM.pure, EStateM.run]

theorem implicitActive_explicit (l : Loc) (read : Bool) (s : State) (al : Alloc) (h : s.allocs[l.alloc]? = some al)
    (hi : al.implicit = false) : (implicitActive l read).run s = .ok () s := by
  simp [implicitActive, getAlloc, h, hi, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure, EStateM.run]

theorem implicitChoose_zero (a : Nat) (ty : Ty) (arith : Bool) (s : State) (al : Alloc) (arr : Bool)
    (h : s.allocs[a]? = some al) (hc : al.call = some (0, arr)) :
    ∃ m, (implicitChoose a ty arith).run s = .error (.undefined m) s := by
  cases arith <;>
  simp [implicitChoose, getAlloc, h, hc, ub, stop, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure,
    EStateM.pure, throw, throwThe, MonadExceptOf.throw, EStateM.throw, EStateM.run]

end Eval

end Cxx
