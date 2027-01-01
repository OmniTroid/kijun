import Cxx.Eval.Const
import Formal.PadBits
/-! The padding of value-initialized objects (S83; [dcl.init.general]/5, /8, [class.base.init]/7, [dcl.init.list]/3.5; MODEL.md
9.1's S83 [D]s). Semantic analysis marks every zero-initialization the draft performs that is a value-initialization's, beside the
zero steps that stand for other initializations (`TExpr.padding .zero`, `markZero`), and a folded form's padding (`TExpr.padding
false`, `Env.foldObject`); the machine reads the marks (`padMark`). The cheap properties:

- `unmarkPad`, `markZero_unmark`, `markZero_cases`: the marking is only inserted: removing the marks gives the list without them, and
  `markZero` leaves a list or puts one mark before it; `markZero_zero`, `markZero_scalar`: a class's zero-initialization at its path is
  marked, a scalar's never (no padding bits).
- `wholeInit_padding`: a list that is a mark alone is no initialization of the object as a whole (the bug the first snapshot of
  step 2 found: `Hidden h{}` of a class that is not an aggregate was not zeroed).
- `valueInitSub_scalar`: a mem-initializer `()` of a scalar subobject is its zero-initialization, as before S83.
- `setPads_spec`, `padMark_zero`, `padMark_zero_padAt`: a marked step sets the padding state of its object's bytes to zero
  (`padAt` after it, where the machine knows the storage).
- `foldObject_marked`: a folded form begins with the mark of its padding bits.
- `trickPad_zero_fuel`, `trickPad_scalar`: the machine's own zero steps' padding (`trickPad`) changes nothing for a scalar. -/
namespace Cxx.Elab

/-- The list of initializations without the marks of zero-initializations' padding bits (`TExpr.padding .zero`). -/
def unmarkPad (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filter fun (_, e) => match e with
    | .padding .zero => false
    | _ => true

theorem markZero_unmark (p : List Nat) (ty : Ty) (inits : List (List Nat × TExpr)) :
    unmarkPad (markZero p ty inits) = unmarkPad inits := by
  unfold markZero
  split
  · split <;> simp [unmarkPad]
  · split <;> simp [unmarkPad]
  · rfl

theorem markZero_cases (p : List Nat) (ty : Ty) (inits : List (List Nat × TExpr)) :
    markZero p ty inits = inits ∨ markZero p ty inits = (p, .padding .zero) :: inits := by
  unfold markZero
  split
  · split
    · exact .inr rfl
    · exact .inl rfl
  · split
    · exact .inr rfl
    · exact .inl rfl
  · exact .inl rfl

theorem markZero_zero (p : List Nat) (c : Lookup.ClassId) (rest : List (List Nat × TExpr)) :
    markZero p (.classT c) ((p, .zero (.classT c)) :: rest) = (p, .padding .zero) :: (p, .zero (.classT c)) :: rest := by
  simp [markZero, Ty.hasClass]

theorem markZero_scalar (p : List Nat) (b : Basic) (inits : List (List Nat × TExpr)) :
    markZero p (.basic b) inits = inits := by
  unfold markZero
  split <;> simp [Ty.hasClass]

theorem wholeInit_padding (p : List Nat) (z : PadStep) : wholeInit p [(p, .padding z)] = none := by
  simp [wholeInit]

theorem valueInitSub_scalar (env : Env) (fuel : Nat) (b : Basic) (p : List Nat) :
    env.valueInitSub (fuel + 1) (.basic b) p = .ok [(p, .zero (.basic b))] := by
  simp [Env.valueInitSub, pure, Except.pure]

theorem foldObject_marked (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) (x : TExpr)
    (h : env.foldObject c vals = .ok x) : ∃ rest, x = .build (.classT c) (([], .padding .maybeZero) :: rest) := by
  simp only [Env.foldObject, bind, Except.bind] at h
  split at h
  · simp at h
  · simp [pure, Except.pure] at h
    exact ⟨_, h.symm⟩

end Cxx.Elab

namespace Cxx.Eval

theorem setPads_spec (i lo hi : Nat) (p : Repr.Pad) (s : State) (al : Alloc) (h : s.allocs[i]? = some al) (hlt : lo < hi) :
    (setPads i lo hi p).run s = .ok () { s with allocs := s.allocs.set! i { al with pads := (lo, hi, p) :: al.pads } } := by
  have hle : ¬ hi ≤ lo := by omega
  simp [setPads, getAlloc, h, hle, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, modify, modifyGet,
    MonadStateOf.modifyGet, EStateM.modifyGet, pure, EStateM.pure, EStateM.run]

/-- A marked zero-initialization's step (`TExpr.padding .zero`) sets the padding state of its object's bytes to zero. -/
theorem padMark_zero (loc : Loc) (s : State) (al : Alloc) (h : s.allocs[loc.alloc]? = some al)
    (hlt : (subRange s.target s.layouts al.ty loc.path).1 < (subRange s.target s.layouts al.ty loc.path).2) :
    (padMark loc .zero).run s = .ok () { s with allocs := s.allocs.set! loc.alloc { al with pads :=
      ((subRange s.target s.layouts al.ty loc.path).1, (subRange s.target s.layouts al.ty loc.path).2, .zero) :: al.pads } } := by
  have hle : ¬ (subRange s.target s.layouts al.ty loc.path).2 ≤ (subRange s.target s.layouts al.ty loc.path).1 := by omega
  simp [padMark, setPads, getAlloc, h, hle, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, modify, modifyGet,
    MonadStateOf.modifyGet, EStateM.modifyGet, pure, EStateM.pure, EStateM.run]

/-- And so every byte of the object reads zero padding after it, where the machine knows the storage (`padKnown`). -/
theorem padMark_zero_padAt (al : Alloc) (lo hi x : Nat) (hk : padKnown al = true) (h1 : lo ≤ x) (h2 : x < hi) :
    padAt { al with pads := (lo, hi, .zero) :: al.pads } x = .zero :=
  padAt_latest al lo hi x .zero hk h1 h2

theorem trickPad_zero_fuel (i : Nat) (root : Ty) (base q : List Nat) (ty : Ty) (s : State) :
    (trickPad i root base 0 q ty).run s = .ok () s := by
  simp [trickPad, pure, EStateM.pure, EStateM.run]

theorem trickPad_scalar (i : Nat) (root : Ty) (base q : List Nat) (b : Basic) (f : Nat) (s : State) :
    (trickPad i root base (f + 1) q (.basic b)).run s = .ok () s := by
  simp [trickPad, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

end Cxx.Eval
