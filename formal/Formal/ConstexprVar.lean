import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! constexpr and inline variables, and the classes defined after them ([dcl.constexpr]/1, /6, [dcl.inline]/1,
[expr.const.init], [expr.const.core]/2, [dcl.spec.general]/1; MODEL.md 3, 9.2 and 14, S40; `Parse.takeSpecs`,
`Parse.leadingSpecs`, `Parse.withSpecs`, `Parse.constexprObj`, `Parse.typedefFirst` in `Cxx/Syntax/Parser.lean`,
`Elab.constexprVerdict`, `Elab.constCell` in `Cxx/Sema/Elab.lean`).

- `takeSpecs_none`, `leadingSpecs_none`: a declaration with neither `constexpr` nor `inline` among its tokens is
  parsed from the same tokens as before S40, with both flags false.
- `withSpecs_plain`: the variables of such a declaration are those of S39, `static` set as it was.
- `constexprObj_scalar`, `constexprObj_array`, `constexprObj_ref`: a constexpr object is const as if `const` were
  spelled at its top level, an array's const in its elements; a reference is unchanged ([dcl.constexpr]/6).
- `typedefFirst_none`, `typedefFirst_first`: without a `typedef`, or with one first, the tokens of a
  declaration are unchanged, so `leading` and `leadingDefines` (itself unchanged) see what they saw in S39;
  `leadingDefines_typedef_const`: S39's `const typedef` before a class-specifier, moved to `typedef const`, is
  read as it was.
- `constexprVerdict_constInit`: an initialization `constInit` finds constant (every one the subset classified
  as constant initialization before S40) is accepted for a constexpr variable; `constexprVerdict_some`: the
  verdict names a rule (ill-formed, or `unknown`, not in the reference yet) only for an initialization one of
  whose expressions `constInit` does not find constant.
- `whyNot_call`, `whyNot_read`, `whyNot_throw`: the rules it names: for an invocation of a function, what `callWhy`
  says of it ([expr.const.core]/2; S51 restated: before, a function of the program, none constexpr, or `unknown`; see
  `Formal/ConstexprFn.lean`);
  the lvalue-to-rvalue conversion of a variable that is not usable in constant expressions (since S41 one that is
  not a reference, named with constant subscripts, `constPathVar`); the construction of an exception object.
- `constCell_scalar`, `constCell_array`: the value of a constant of scalar type and of an element of a constant
  array are read as before S40. -/
namespace Cxx

namespace Parse

theorem takeSpecs_none : ∀ ts : List Lex.Token,
    (∀ t ∈ ts, t.tok ≠ Lex.Tok.keyword "constexpr" ∧ t.tok ≠ Lex.Tok.keyword "inline") → takeSpecs ts = (0, 0, ts)
  | [], _ => rfl
  | ⟨tok, line, origin⟩ :: rest, h => by
    have h0 := h ⟨tok, line, origin⟩ (List.mem_cons_self ..)
    have ih := takeSpecs_none rest (fun t ht => h t (List.mem_cons_of_mem _ ht))
    cases tok with
    | keyword k =>
      have h1 : k ≠ "constexpr" := fun e => h0.1 (by rw [e])
      have h2 : k ≠ "inline" := fun e => h0.2 (by rw [e])
      simp only [takeSpecs, h1, h2, ih, ite_false, beq_iff_eq]
      split <;> rfl
    | _ => rfl

theorem leadingSpecs_none (starts : List Lex.Token → Bool) (ts : List Lex.Token)
    (h : ∀ t ∈ ts, t.tok ≠ Lex.Tok.keyword "constexpr" ∧ t.tok ≠ Lex.Tok.keyword "inline") :
    leadingSpecs starts ts = .ok (false, false, ts) := by
  simp [leadingSpecs, takeSpecs_none ts h]
  rfl

theorem withSpecs_plain (stat : Bool) (d : VarDecl) :
    withSpecs stat false false d = { d with static := stat, inline := false } := rfl

theorem constexprObj_scalar (d : VarDecl) (h1 : ∀ c t rv, d.ty ≠ .ref c t rv) (h2 : ∀ c e n, d.ty ≠ .array c e n) :
    (constexprObj d).const = true ∧ (constexprObj d).ty = d.ty ∧ (constexprObj d).constexpr = true := by
  unfold constexprObj
  split
  · next c t rv h => exact absurd h (h1 c t rv)
  · next c e n h => exact absurd h (h2 c e n)
  · exact ⟨rfl, rfl, rfl⟩

theorem constexprObj_array (d : VarDecl) (c : Bool) (e : Ty) (n : Nat) (h : d.ty = .array c e n) :
    (constexprObj d).ty = constOver d.ty ∧ (constexprObj d).const = d.const := by
  unfold constexprObj
  rw [h]
  exact ⟨rfl, rfl⟩

theorem constexprObj_ref (d : VarDecl) (c : Bool) (t : Ty) (rv : Bool) (h : d.ty = .ref c t rv) :
    (constexprObj d).ty = d.ty ∧ (constexprObj d).const = d.const ∧ (constexprObj d).constexpr = true := by
  unfold constexprObj
  rw [h]
  exact ⟨rfl, rfl, rfl⟩

theorem typedefFirst_go_none : ∀ (acc ts : List Lex.Token), (∀ t ∈ ts, t.tok ≠ Lex.Tok.keyword "typedef") →
    typedefFirst.go acc ts = none
  | _, [], _ => by simp [typedefFirst.go]
  | acc, t :: rest, h => by
    have h0 := h t (List.mem_cons_self ..)
    have ih := fun acc' => typedefFirst_go_none acc' rest (fun t ht => h t (List.mem_cons_of_mem _ ht))
    unfold typedefFirst.go
    split
    · next heq =>
      simp only [List.cons.injEq] at heq
      exact absurd (by rw [heq.1]) h0
    · next heq =>
      simp only [List.cons.injEq] at heq
      obtain ⟨rfl, rfl⟩ := heq
      split
      · exact ih _
      · rfl
    · next heq => simp at heq

theorem typedefFirst_none (ts : List Lex.Token) (h : ∀ t ∈ ts, t.tok ≠ Lex.Tok.keyword "typedef") : typedefFirst ts = ts := by
  simp [typedefFirst, typedefFirst_go_none [] ts h]

theorem typedefFirst_first (t : Lex.Token) (rest : List Lex.Token) (h : t.tok = Lex.Tok.keyword "typedef") :
    typedefFirst (t :: rest) = t :: rest := by
  obtain ⟨tok, line, origin⟩ := t
  simp at h
  subst h
  simp [typedefFirst, typedefFirst.go]

/-- S39's `const typedef` before a class-specifier, which `typedefFirst` makes `typedef const`, is read by
`leadingDefines` as it was. -/
theorem leadingDefines_typedef_const (a b : Lex.Token) (r : List Lex.Token)
    (ha : a.tok = Lex.Tok.keyword "typedef") (hb : b.tok = Lex.Tok.keyword "const") :
    leadingDefines (a :: b :: r) = leadingDefines (b :: a :: r) := by
  obtain ⟨ta, la, oa⟩ := a
  obtain ⟨tb, lb, ob⟩ := b
  simp at ha hb
  subst ha hb
  rfl

end Parse

namespace Elab

theorem constexprVerdict_constInit (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (static : Bool) (inits : Inits)
    (h : ∀ p ∈ inits, constInit t L consts 1000 p.2 = true) :
    constexprVerdict t L consts nu uf static inits = none := by
  unfold constexprVerdict
  rw [List.findSome?_eq_none_iff]
  intro p hp
  simp [h p hp]

theorem constexprVerdict_some (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (static : Bool) (inits : Inits) (r : NotConstant)
    (h : constexprVerdict t L consts nu uf static inits = some r) :
    ∃ p ∈ inits, constInit t L consts 1000 p.2 = false := by
  unfold constexprVerdict at h
  obtain ⟨p, hp, hs⟩ := List.exists_of_findSome?_eq_some h
  refine ⟨p, hp, ?_⟩
  cases hc : constInit t L consts 1000 p.2
  · rfl
  · simp [hc] at hs

theorem whyNot_call (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (f : Lookup.FunId) (args : List TExpr) (sq : Seq) :
    whyNot t L consts nu uf (fuel + 1) (.call f args sq) = uf f false := by
  simp [whyNot]

theorem whyNot_read (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (lv : TExpr) (id : Lookup.VarId) (path : List Nat)
    (hp : constPathVar t L consts lv = some (id, path)) (hu : nu id = true)
    (hr : ∀ c r rv, consts.types.lookup (.var id) ≠ some (.ref c r rv)) :
    whyNot t L consts nu uf (fuel + 1) (.load ty lv) = .read := by
  cases h : consts.types.lookup (Obj.var id) with
  | none => simp [whyNot, hp, hu, h]
  | some ty' => cases ty' <;> simp_all [whyNot]

theorem whyNot_throw (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (e : TExpr) :
    whyNot t L consts nu uf (fuel + 1) (.throwE ty e) = .exception := by
  simp [whyNot]

theorem constCell_scalar (L : Layouts) (b : Basic) (vals : List (List Nat × CVal)) :
    constCell L (.basic b) vals [] [] = some ((vals.lookup []).getD (.int 0)) := rfl

theorem constCell_array (L : Layouts) (c : Bool) (et : Ty) (n : Nat) (vals : List (List Nat × CVal)) (i : Nat)
    (rest done : List Nat) :
    constCell L (.array c et n) vals (i :: rest) done = if i < n then constCell L et vals rest (i :: done) else none := by
  simp [constCell]

end Elab

end Cxx
