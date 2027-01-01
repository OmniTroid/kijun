import Cxx.Eval.Const
/-! The padding of value-initialized objects (S83; [dcl.init.general]/5, /8, [class.base.init]/7, [dcl.init.list]/3.5; MODEL.md
9.1's S83 [D]s). Semantic analysis marks every zero-initialization the draft performs that is a value-initialization's, beside the
zero steps that stand for other initializations (`TExpr.padding true`, `markZero`), and a folded form's padding (`TExpr.padding
false`, `Env.foldObject`). The cheap properties:

- `unmarkPad`, `markZero_unmark`, `markZero_cases`: the marking is only inserted: removing the marks gives the list without them, and
  `markZero` leaves a list or puts one mark before it; `markZero_zero`, `markZero_scalar`: a class's zero-initialization at its path is
  marked, a scalar's never (no padding bits).
- `wholeInit_padding`: a list that is a mark alone is no initialization of the object as a whole (the bug the first snapshot of
  step 2 found: `Hidden h{}` of a class that is not an aggregate was not zeroed).
- `valueInitSub_scalar`: a mem-initializer `()` of a scalar subobject is its zero-initialization, as before S83.
- `foldObject_marked`: a folded form begins with the mark of its padding bits.
(The machine reads the marks from S83's next step on.) -/
namespace Cxx.Elab

/-- The list of initializations without the marks of zero-initializations' padding bits (`TExpr.padding true`). -/
def unmarkPad (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filter fun (_, e) => match e with
    | .padding true => false
    | _ => true

theorem markZero_unmark (p : List Nat) (ty : Ty) (inits : List (List Nat × TExpr)) :
    unmarkPad (markZero p ty inits) = unmarkPad inits := by
  unfold markZero
  split
  · split <;> simp [unmarkPad]
  · split <;> simp [unmarkPad]
  · rfl

theorem markZero_cases (p : List Nat) (ty : Ty) (inits : List (List Nat × TExpr)) :
    markZero p ty inits = inits ∨ markZero p ty inits = (p, .padding true) :: inits := by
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
    markZero p (.classT c) ((p, .zero (.classT c)) :: rest) = (p, .padding true) :: (p, .zero (.classT c)) :: rest := by
  simp [markZero, Ty.hasClass]

theorem markZero_scalar (p : List Nat) (b : Basic) (inits : List (List Nat × TExpr)) :
    markZero p (.basic b) inits = inits := by
  unfold markZero
  split <;> simp [Ty.hasClass]

theorem wholeInit_padding (p : List Nat) (z : Bool) : wholeInit p [(p, .padding z)] = none := by
  simp [wholeInit]

theorem valueInitSub_scalar (env : Env) (fuel : Nat) (b : Basic) (p : List Nat) :
    env.valueInitSub (fuel + 1) (.basic b) p = .ok [(p, .zero (.basic b))] := by
  simp [Env.valueInitSub, pure, Except.pure]

theorem foldObject_marked (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) (x : TExpr)
    (h : env.foldObject c vals = .ok x) : ∃ rest, x = .build (.classT c) (([], .padding false) :: rest) := by
  simp only [Env.foldObject, bind, Except.bind] at h
  split at h
  · simp at h
  · simp [pure, Except.pure] at h
    exact ⟨_, h.symm⟩

end Cxx.Elab
