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

theorem derefPtr_refLoc (p : Ptr) :
    derefPtr p = (do let l ← refLoc p; let _ ← liveAlloc l.alloc; pure l) := by
  cases p with
  | null => simp [derefPtr, refLoc, bind, ub, stop]; rfl
  | elem a path i n =>
    by_cases h : i < n
    · simp [derefPtr, refLoc, h]
    · simp [derefPtr, refLoc, h, bind, ub, stop]; rfl
  | whole a path past =>
    cases past
    · simp [derefPtr, refLoc]
    · simp [derefPtr, refLoc, bind, ub, stop]; rfl

/-- Where the allocation of the object a pointer designates is live, the indirection gives what the reference's glvalue
gives, in the same state. S67: and holds an object (`Alloc.noObj` false: every allocation but the storage of an allocation
function call before its first object, `liveAlloc`'s stop). -/
theorem derefPtr_live (p : Ptr) (s : State) (l : Loc) (s' : State) (h : (refLoc p).run s = .ok l s')
    (hl : ∃ a, s'.allocs[l.alloc]? = some a ∧ a.live = true ∧ a.noObj = false) :
    (derefPtr p).run s = .ok l s' := by
  obtain ⟨a, ha, hlive, hno⟩ := hl
  rw [derefPtr_refLoc]
  simp only [EStateM.run] at h ⊢
  simp only [bind, EStateM.bind]
  rw [h]
  simp [liveAlloc, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, ha, hlive, hno, pure,
    EStateM.pure]

/-- A reference's glvalue changes no state and reads none: its result depends on the pointer value only. -/
theorem refLoc_state (p : Ptr) (s : State) :
    ∃ r : Except Stop Loc, (refLoc p).run s = (match r with | .ok l => .ok l s | .error e => .error e s) := by
  cases p with
  | null => exact ⟨.error (.undefined "indirection through a null pointer [expr.unary.op]/1"), rfl⟩
  | elem a path i n =>
    by_cases h : i < n
    · exact ⟨.ok { alloc := a, path := path ++ [i] }, by simp [refLoc, h] <;> rfl⟩
    · exact ⟨.error (.undefined "indirection through a past-the-end pointer [expr.unary.op]/1"), by simp [refLoc, h] <;> rfl⟩
  | whole a path past =>
    cases past
    · exact ⟨.ok { alloc := a, path := path }, by simp [refLoc] <;> rfl⟩
    · exact ⟨.error (.undefined "indirection through a past-the-end pointer [expr.unary.op]/1"), by simp [refLoc] <;> rfl⟩

/-- A reference designating an element of an allocation whose storage has ended (`live` false) is still a glvalue for
that object: no undefined behavior at its evaluation ([dcl.ref]/6's note). -/
theorem refLoc_dead (a : Nat) (path : List Nat) (i n : Nat) (h : i < n) (s : State) :
    (refLoc (.elem a path i n)).run s = .ok { alloc := a, path := path ++ [i] } s := by
  simp [refLoc, h]

theorem evalL_refGlv (fuel : Nat) (c : Ctx) (p : TExpr) :
    evalL (fuel + 1) c (.refGlv p) = (do let v ← evalR fuel c p; refLoc (← asPtr v)) := by
  simp [evalL]

theorem evalL_deref (fuel : Nat) (c : Ctx) (p : TExpr) :
    evalL (fuel + 1) c (.deref p) = (do let v ← evalR fuel c p; derefPtr (← asPtr v)) := by
  simp [evalL]

end Eval

end Cxx
