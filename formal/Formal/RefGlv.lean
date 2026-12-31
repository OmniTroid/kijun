import Cxx.Eval.Const
/-! The machine's indirections and reference glvalues (S54; [expr.unary.op]/1, [basic.compound]/6, [dcl.ref]/6,
[basic.life]/7, /8; MODEL.md 9.1): `TExpr.deref` is the draft's indirection (unary `*`, subscripts, `->`, `*this`), which
checks the storage of the object pointed to (`derefPtr`, `liveAlloc`); `TExpr.refGlv` is the glvalue a reference
designates (a variable or member of reference type, a call returning a reference, the casts to reference types), which
checks nothing (`refLoc`): the accesses do.

- `derefPtr_refLoc`: an indirection is a reference's glvalue followed by the check of the storage of its object, so the two
  agree wherever that allocation is live (`derefPtr_live`): every program accepted before S54 whose reference glvalues all
  designate live allocations evaluates as before.
- `refLoc_state`: a reference's glvalue reads and changes no state, so it never calls `liveAlloc`, whatever the
  allocation (`refLoc_dead`: also where the storage has ended).
- `evalL_refGlv`, `evalL_deref`: the machine evaluates the two nodes alike but for that check. -/
namespace Cxx

namespace Eval

/-- S68: a pointer that is not the pointer to the start of an allocation (`.whole a [] false`), which `canonStart` and the
start-of-storage cases of `derefPtr` leave as it is. -/
def notStart (p : Ptr) : Prop := ∀ a, p ≠ .whole a [] false

theorem canonStart_notStart (p : Ptr) (h : notStart p) : canonStart p = pure p := by
  cases p with
  | null => rfl
  | elem => rfl
  | whole a path past =>
    cases path with
    | nil => cases past with
      | false => exact absurd rfl (h a)
      | true => rfl
    | cons => rfl

/-- S73: what an indirection through `p` records of the elements of an implicitly created array it needs (`markNeed`,
`Alloc.need`): for a pointer to an element at the allocation's own level. -/
def derefNeed : Ptr → M Unit
  | .elem a [] i _ => markNeed a (i + 1)
  | _ => pure ()

/-- S68: restated for pointers other than the start of an allocation's storage, where `derefPtr` also designates the start of
storage an allocation function call returned holding no object, for implicit object creation's choice (`resolveAt`). S73: with
the elements of an implicitly created array the indirection needs recorded (`derefNeed`). -/
theorem derefPtr_refLoc (p : Ptr) (hp : notStart p) :
    derefPtr p = (do let l ← refLoc p; let _ ← liveAlloc l.alloc; derefNeed p; pure l) := by
  have hc := canonStart_notStart p hp
  unfold derefPtr refLoc
  rw [hc, pure_bind, pure_bind]
  cases p with
  | null => simp [bind, ub, stop]; rfl
  | elem a path i n =>
    by_cases h : i < n
    · cases path <;> simp [h, derefNeed]
    · simp [h, bind, ub, stop]; rfl
  | whole a path past =>
    cases past
    · cases path with
      | nil => exact absurd rfl (hp a)
      | cons k q => simp [derefNeed]
    · simp [bind, ub, stop]; rfl

/-- Where the allocation of the object a pointer designates is live, the indirection gives what the reference's glvalue
gives, in the same state. S67: and holds an object (`Alloc.noObj` false: every allocation but the storage of an allocation
function call before its first object, `liveAlloc`'s stop). S68: for pointers other than the start of an allocation. -/
theorem derefPtr_live (p : Ptr) (hp : notStart p) (s : State) (l : Loc) (s' : State) (h : (refLoc p).run s = .ok l s')
    (hl : ∃ a, s'.allocs[l.alloc]? = some a ∧ a.live = true ∧ a.noObj = false ∧ a.reusedBy = none ∧ a.implicit = false) :
    (derefPtr p).run s = .ok l s' := by
  obtain ⟨a, ha, hlive, hno, hr, hi⟩ := hl
  rw [derefPtr_refLoc p hp]
  simp only [EStateM.run] at h ⊢
  simp only [bind, EStateM.bind]
  rw [h]
  have hl' : ∀ b i n, p = .elem b [] i n → l.alloc = b := by
    intro b i n hpe
    subst hpe
    have hr : refLoc (.elem b [] i n) = (if i < n then pure { alloc := b, path := [] ++ [i] }
        else ub "[expr.unary.op]/1" "indirection through a past-the-end pointer") := by
      unfold refLoc; rw [canonStart_notStart _ hp, pure_bind]
    rw [hr] at h
    split at h
    · simp only [pure, EStateM.pure, EStateM.Result.ok.injEq] at h; rw [← h.1]
    · simp only [ub, stop, throw, throwThe, MonadExceptOf.throw, EStateM.throw, reduceCtorEq] at h
  cases p with
  | elem b path i n =>
    cases path with
    | nil =>
      have hb := hl' b i n rfl
      subst hb
      simp [liveAlloc, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha, hlive, hno, pure,
        EStateM.pure, derefNeed, markNeed, hi]
    | cons k q =>
      simp [liveAlloc, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha, hlive, hno, pure,
        EStateM.pure, derefNeed]
  | _ =>
    simp [liveAlloc, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha, hlive, hno, pure,
      EStateM.pure, derefNeed]

/-- A reference's glvalue changes no state and reads none: its result depends on the pointer value only. S68: for pointers
other than the start of an allocation (whose `canonStart` reads the allocation's `reusedBy`). -/
theorem refLoc_state (p : Ptr) (hp : notStart p) (s : State) :
    ∃ r : Except Stop Loc, (refLoc p).run s = (match r with | .ok l => .ok l s | .error e => .error e s) := by
  have hc := canonStart_notStart p hp
  cases p with
  | null => exact ⟨.error (.undefined "indirection through a null pointer [expr.unary.op]/1"), by simp [refLoc, hc]; rfl⟩
  | elem a path i n =>
    by_cases h : i < n
    · exact ⟨.ok { alloc := a, path := path ++ [i] }, by simp [refLoc, hc, h] <;> rfl⟩
    · exact ⟨.error (.undefined "indirection through a past-the-end pointer [expr.unary.op]/1"), by simp [refLoc, hc, h] <;> rfl⟩
  | whole a path past =>
    cases past
    · exact ⟨.ok { alloc := a, path := path }, by simp [refLoc, hc] <;> rfl⟩
    · exact ⟨.error (.undefined "indirection through a past-the-end pointer [expr.unary.op]/1"), by simp [refLoc, hc] <;> rfl⟩

/-- A reference designating an element of an allocation whose storage has ended (`live` false) is still a glvalue for
that object: no undefined behavior at its evaluation ([dcl.ref]/6's note). -/
theorem refLoc_dead (a : Nat) (path : List Nat) (i n : Nat) (h : i < n) (s : State) :
    (refLoc (.elem a path i n)).run s = .ok { alloc := a, path := path ++ [i] } s := by
  simp [refLoc, canonStart, h]

theorem evalL_refGlv (fuel : Nat) (c : Ctx) (p : TExpr) :
    evalL (fuel + 1) c (.refGlv p) = (do let v ← evalR fuel c p; refLoc (← asPtr v)) := by
  simp [evalL]

theorem evalL_deref (fuel : Nat) (c : Ctx) (p : TExpr) :
    evalL (fuel + 1) c (.deref p) = (do let v ← evalR fuel c p; derefPtr (← asPtr v)) := by
  simp [evalL]

end Eval

end Cxx
