import Cxx.Translate
/-! [basic.def.odr]/12 by odr-use (S89; MODEL.md 14's S89 [D] and [I]). The cheap properties:

- `odrClosure_seen`, `odrClosure_roots`: the closure keeps what it has found, and contains each of its roots (given the fuel of
  their number and of what their uses add, `odrClosure_roots` with no uses).
- `odrClosure_step`: a function found for the first time adds what its implicit definition odr-uses to what is still to be
  examined, so the closure is closed under `Env.implicitUses` where its fuel suffices.
- `odrClosure_mono`: examining another root loses nothing already found (the closure is monotone in what it has found).
- `calls_sub_odrFns`, `stmt_calls_sub_odrFns`: every function a definition names in a call (`TExpr.calls`, `TStmt.calls`, S88's
  set) is odr-used by it (`TExpr.odrFns`, `TStmt.odrFns`): the new set only adds destructors and the implicit definitions' uses.
  So every function S88's `finish` required a definition of in a definition that is not an implicit one still needs one; the
  functions it required only in implicit definitions that are not odr-used (S89's false ill-formed reports) no longer do.
- `dtorOf_trivial`, `dtorOf_scalar`: a class whose destructor is trivial, or a type that is no class, adds no destructor.
- `implicitUses_user`: a function that is not implicitly defined (user-provided, or not a special member) adds nothing beyond its
  own definition, which is a root.
- `icsObject_lref_rvalue`: the implicit object parameter of an assignment operator with the `&` ref-qualifier, the record of one
  explicitly defaulted with it keeps (S89, [dcl.fct.def.default]/2), binds no rvalue object ([over.match.funcs.general]/5):
  `S{} = b` has no viable candidate for it.
- `deleteText_string`, `deleteText_nil`, `withReason_none`, `withReason_some`: the text of a deleted-function-body's
  unevaluated-string is its `unevaluatedText`, and a message without one is the message before S89. -/
namespace Cxx
namespace Elab

theorem odrClosure_seen (uses : Lookup.FunId → List Lookup.FunId) :
    ∀ (n : Nat) (todo seen : List Lookup.FunId) (f : Lookup.FunId), f ∈ seen → f ∈ odrClosure uses n todo seen
  | 0, _, seen, f, h => by simp [odrClosure, h]
  | _ + 1, [], seen, f, h => by simp [odrClosure, h]
  | n + 1, g :: todo, seen, f, h => by
    unfold odrClosure
    split
    · exact odrClosure_seen uses n todo seen f h
    · exact odrClosure_seen uses n (todo ++ uses g) (g :: seen) f (List.mem_cons_of_mem _ h)

theorem odrClosure_step (uses : Lookup.FunId → List Lookup.FunId) (n : Nat) (f : Lookup.FunId) (todo seen : List Lookup.FunId)
    (h : seen.contains f = false) :
    odrClosure uses (n + 1) (f :: todo) seen = odrClosure uses n (todo ++ uses f) (f :: seen) := by
  conv => lhs; unfold odrClosure
  rw [h]; rfl

theorem odrClosure_roots :
    ∀ (todo seen : List Lookup.FunId) (k : Nat) (f : Lookup.FunId), f ∈ todo ∨ f ∈ seen →
      f ∈ odrClosure (fun _ => []) (todo.length + k) todo seen
  | [], seen, k, f, h => by
    rcases h with h | h
    · simp at h
    · exact odrClosure_seen _ _ _ _ f h
  | g :: todo, seen, k, f, h => by
    have hl : (g :: todo).length + k = (todo.length + k) + 1 := by simp; omega
    rw [hl]
    unfold odrClosure
    split
    · apply odrClosure_roots todo seen k f
      rcases h with h | h
      · rcases List.mem_cons.mp h with h | h
        · subst h; right; simpa using ‹seen.contains f = true›
        · left; exact h
      · right; exact h
    · have := odrClosure_roots todo (g :: seen) k f
      simp only [List.append_nil] at this ⊢
      apply this
      rcases h with h | h
      · rcases List.mem_cons.mp h with h | h
        · right; simp [h]
        · left; exact h
      · right; exact List.mem_cons_of_mem _ h

theorem odrClosure_mono (uses : Lookup.FunId → List Lookup.FunId) (n : Nat) (f : Lookup.FunId) (todo seen : List Lookup.FunId)
    (g : Lookup.FunId) (h : g ∈ seen) : g ∈ odrClosure uses (n + 1) (f :: todo) seen :=
  odrClosure_seen uses (n + 1) (f :: todo) seen g h

theorem dtorOf_trivial (env : Env) (id : Lookup.ClassId) (ci : ClassInfo) (h : env.classes.find? (·.id == id) = some ci)
    (ht : ci.trivialDtor = true) : env.dtorOf (.classT id) = [] := by
  simp [Env.dtorOf, h, ht]

theorem dtorOf_scalar (env : Env) (b : Basic) : env.dtorOf (.basic b) = [] := rfl

theorem implicitUses_user (env : Env) (f : Lookup.FunId) (h : env.implicitDef f = false) : env.implicitUses f = [] := by
  simp [Env.implicitUses, h]

theorem calls_sub_odrFns (env : Env) :
    ∀ (n : Nat) (e : TExpr) (f : Lookup.FunId), f ∈ e.calls n → f ∈ e.odrFns env n
  | 0, _, _, h => by simp [TExpr.calls] at h
  | n + 1, e, f, h => by
    unfold TExpr.calls at h
    unfold TExpr.odrFns
    rcases List.mem_append.mp h with h | h
    · apply List.mem_append_left
      cases e with
      | mcall c g o as b q vc => cases vc <;> simp_all
      | _ => simp_all
    · apply List.mem_append_right
      obtain ⟨k, hk, hf⟩ := List.mem_flatMap.mp h
      exact List.mem_flatMap.mpr ⟨k, hk, calls_sub_odrFns env n k f hf⟩

theorem stmt_calls_sub_odrFns (env : Env) (ret : Ty) :
    ∀ (n : Nat) (s : TStmt) (f : Lookup.FunId), f ∈ s.calls n → f ∈ s.odrFns env ret n
  | 0, _, _, h => by simp [TStmt.calls] at h
  | n + 1, s, f, h => by
    have ce := calls_sub_odrFns env 1000000
    have cs := stmt_calls_sub_odrFns env ret n
    unfold TStmt.calls at h
    unfold TStmt.odrFns
    cases s with
    | tryS b hs =>
      simp only [List.mem_append, List.mem_flatMap] at h ⊢
      rcases h with ⟨x, hx, hf⟩ | ⟨hh, hm, hf⟩
      · exact Or.inl ⟨x, hx, cs x f hf⟩
      · refine Or.inr ⟨hh, hm, ?_⟩
        rcases hf with ⟨i, hi, hf⟩ | ⟨x, hx, hf⟩
        · exact Or.inl (Or.inl ⟨i, hi, ce _ f hf⟩)
        · exact Or.inr ⟨x, hx, cs x f hf⟩
    | ifS c t e =>
      cases e with
      | none => simp only [List.mem_append, Option.map, Option.getD] at h ⊢; rcases h with (h | h) | h
                <;> simp_all
      | some e =>
        simp only [List.mem_append, Option.map, Option.getD] at h ⊢
        rcases h with (h | h) | h
        · exact Or.inl (Or.inl (ce _ f h))
        · exact Or.inl (Or.inr (cs _ f h))
        · exact Or.inr (cs _ f h)
    | whileS ds c b =>
      simp only [List.mem_append, List.mem_flatMap] at h ⊢
      rcases h with (⟨x, hx, h⟩ | h) | h
      · exact Or.inl (Or.inl ⟨x, hx, cs x f h⟩)
      · exact Or.inl (Or.inr (ce _ f h))
      · exact Or.inr (cs _ f h)
    | doS b c =>
      simp only [List.mem_append] at h ⊢
      rcases h with h | h
      · exact Or.inl (cs _ f h)
      · exact Or.inr (ce _ f h)
    | forS i ds c it b =>
      simp only [List.mem_append, List.mem_flatMap] at h ⊢
      rcases h with (((h | ⟨x, hx, h⟩) | h) | h) | h
      · refine Or.inl (Or.inl (Or.inl (Or.inl ?_)))
        cases i <;> simp_all
      · exact Or.inl (Or.inl (Or.inl (Or.inr ⟨x, hx, cs x f h⟩)))
      · refine Or.inl (Or.inl (Or.inr ?_))
        cases c <;> simp_all
      · refine Or.inl (Or.inr ?_)
        cases it <;> simp_all
      · exact Or.inr (cs _ f h)
    | switchS c _ _ b =>
      simp only [List.mem_append] at h ⊢
      rcases h with h | h
      · exact Or.inl (ce _ f h)
      · exact Or.inr (cs _ f h)
    | caseL _ b => exact cs _ f h
    | defaultL b => exact cs _ f h
    | brk => simp at h
    | cont => simp at h
    | nop => simp at h
    | staticInit _ _ => simp at h
    | expr _ e => exact ce _ f h
    | decl _ _ t _ inits =>
      simp only [List.mem_append, List.mem_flatMap] at h ⊢
      obtain ⟨x, hx, h⟩ := h
      exact Or.inl ⟨x, hx, ce _ f h⟩
    | block ss =>
      simp only [List.mem_flatMap] at h ⊢
      obtain ⟨x, hx, h⟩ := h
      exact ⟨x, hx, cs x f h⟩
    | group ss =>
      simp only [List.mem_flatMap] at h ⊢
      obtain ⟨x, hx, h⟩ := h
      exact ⟨x, hx, cs x f h⟩
    | ret _ e =>
      cases e with
      | none => simp at h
      | some e => simp only [List.mem_append, Option.map, Option.getD] at h ⊢; exact Or.inl (ce _ f h)

theorem icsObject_lref_rvalue (env : Env) (x : Lookup.ClassId) (obj : R) (h : obj.cat ≠ .lvalue) :
    icsObject env x false (some false) obj = none := by
  have hb : (obj.cat != .lvalue) = true := by
    cases hc : obj.cat <;> first | (exact absurd hc h) | rfl
  unfold icsObject
  split
  · simp only [hb]
    split <;> simp
  · rfl

theorem withReason_none (m : String) : withReason m none = m := rfl

theorem withReason_some (m t : String) : withReason m (some t) = s!"{m}: {t}" := rfl

end Elab

open Parse in
theorem deleteText_string (s : Lex.StrLit) (l l' : Nat) (rest : List Lex.Token) :
    deleteText ({ tok := .punct "(", line := l } :: { tok := .string s, line := l' } :: rest) = some (unevaluatedText s) := rfl

open Parse in
theorem deleteText_nil : deleteText [] = none := rfl
end Cxx
