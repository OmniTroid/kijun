import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! constexpr functions declared and called at run time, and the invocation rules of [expr.const.core]/2 decidable
without evaluating a body (S51; [dcl.constexpr]/1, /2, /5, [basic.types.general]/9, [expr.const.core]/2; MODEL.md 9.2 and
14; `Parse.ctorConstexpr`, `Parse.immediateCheck` in `Cxx/Syntax/Parser.lean`, `Env.callWhy`, `Env.constexprFn`,
`Env.literal`, `FunSig.redeclared` in `Cxx/Sema/Elab.lean`).

- `ctorConstexpr_zero`, `ctorConstexpr_plain`: a member-declaration whose leading keywords have no `constexpr` before a
  constructor or destructor keeps its tokens, so the paths after it parse it as before S51.
- `immediateCheck_plain`: a declaration whose leading keywords have no `consteval` passes the check, nothing else
  changed.
- `callWhy_not_constexpr`, `callWhy_virtual_not_constexpr`, `callWhy_none`: for a function that is not constexpr (and a
  virtual call none of whose possible targets is), what `whyNot` names for its invocation is S50's rule (`call` for a
  function of the program, `unknown` otherwise); in a program with no constexpr function `Env.callWhy` is that rule,
  so `whyNot`, which takes it as its parameter (`whyNot_call`, `whyNot_mcall`, `whyNot_ctor`), names what it named
  before S51.
- `callWhy_undefined`: `undefinedConstexpr` is named only for a constexpr function invoked by a call that is not
  virtual and no definition of which has ended before the point (`Env.defined`); `callWhy_defined`: a defined one is
  `constexprCall`, which stops, never ill-formed (`constexprCall_stops`).
- `literal_mono`: every type literal by S50's rule (`S50.literal`, copied from `3ca274e`) is literal by today's: the
  rule only adds user-provided constructors and destructors declared `constexpr` ([basic.types.general]/9); S91: where no
  class has a move constructor (every class of the programs before S91), today's rule excluding move constructors too.
- `redeclared_constexpr`: a redeclaration keeps the first declaration's `constexpr`, which [dcl.constexpr]/1 requires of
  every declaration (checked where they meet, `Elab.elabDecl1`, `Elab.elabMethod`). -/
namespace Cxx

namespace Parse

theorem ctorConstexpr_zero (cls : String) (ts : List Lex.Token) (h : (ctorConstexpr cls ts).1 = 0) :
    (ctorConstexpr cls ts).2 = ts := by
  revert h
  unfold ctorConstexpr
  split
  split
  · rename_i hc
    intro h0
    subst h0
    simp at hc
  · simp

theorem ctorConstexpr_plain (cls : String) (ts : List Lex.Token) (h : (ctorConstexpr.go ts).1 = 0) :
    ctorConstexpr cls ts = (0, ts) := by
  unfold ctorConstexpr
  simp [h]

theorem immediateCheck_plain (ts : List Lex.Token) (h : "consteval" ∉ immediateCheck.keys ts) :
    immediateCheck ts = .ok () := by
  simp [immediateCheck, h]
  rfl

end Parse

namespace Elab

theorem whyNot_mcall (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (c : Lookup.ClassId) (f : Lookup.FunId) (o : TExpr)
    (args : List TExpr) (b : Bool) (sq : Seq) (v : Option VCall) :
    whyNot t L consts nu uf (fuel + 1) (.mcall c f o args b sq v) = uf f v.isSome := by
  simp [whyNot]

theorem whyNot_ctor (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (c : Lookup.ClassId) (f : Lookup.FunId) (args : List TExpr) (sq : Seq) :
    whyNot t L consts nu uf (fuel + 1) (.ctor c f args sq) = uf f false := by
  simp [whyNot]

theorem callWhy_not_constexpr (env : Env) (f : Lookup.FunId) (h : env.constexprFn f = false) :
    env.callWhy f false = if env.userFn f then .call else .unknown := by
  simp [Env.callWhy, h]

theorem callWhy_virtual_not_constexpr (env : Env) (f : Lookup.FunId)
    (h : (f :: env.overriders f).any env.constexprFn = false) :
    env.callWhy f true = if env.userFn f then .call else .unknown := by
  unfold Env.callWhy
  simp only [ite_true]
  rw [ite_eq_right_iff.mpr (by intro h'; simp [h] at h')]

theorem callWhy_none (env : Env) (h : ∀ f, env.constexprFn f = false) :
    env.callWhy = fun f _ => if env.userFn f then .call else .unknown := by
  funext f v
  cases v
  · exact callWhy_not_constexpr env f (h f)
  · exact callWhy_virtual_not_constexpr env f (by simp [List.any_eq_false, h])

theorem callWhy_undefined (env : Env) (f : Lookup.FunId) (v : Bool) (h : env.callWhy f v = .undefinedConstexpr) :
    v = false ∧ env.constexprFn f = true ∧ env.defined.contains f = false := by
  unfold Env.callWhy at h
  cases v
  · by_cases hc : env.constexprFn f <;> by_cases hd : env.defined.contains f <;> by_cases hu : env.userFn f <;> simp_all
  · exfalso
    simp only [ite_true] at h
    split at h
    · simp at h
    · split at h <;> simp at h

theorem callWhy_defined (env : Env) (f : Lookup.FunId) (hc : env.constexprFn f = true) (hd : env.defined.contains f = true) :
    env.callWhy f false = .constexprCall := by
  have : f ∈ env.defined := by simpa using hd
  simp [Env.callWhy, hc, this]

theorem constexprCall_stops : NotConstant.constexprCall.stops = true := rfl

end Elab

-- `Env.literal` as S50 left it (`3ca274e`): a user-provided constructor or destructor never constexpr.
namespace S50
open Elab in
def literal (env : Env) : Nat → Ty → Bool
  | 0, _ => false
  | fuel + 1, ty => match ty with
    | .array _ e _ => literal env fuel e
    | .classT id => match env.cls? id with
      | none => false
      | some ci =>
        let constexprCtor (c : CtorInfo) : Bool :=
          !c.deleted && !c.copy && match c.inh with
            | none => !c.user
            | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' => c'.fn == c.fn && !c'.user && c'.inh.isNone
        let unionOk (u : ClassInfo) : Bool := u.members.isEmpty || u.members.any (literal env fuel ·.ty)
        let memberOk (m : MemberInfo) : Bool :=
          if m.anon then match m.ty with
            | .classT u => (env.cls? u).any unionOk
            | _ => false
          else literal env fuel m.ty
        !ci.userDtor && !ci.dtorDeleted &&
          (if ci.isUnion then (ci.aggregate && unionOk ci) || ci.ctors.any constexprCtor
           else ci.members.all memberOk && (ci.aggregate || ci.ctors.any constexprCtor))
    | _ => true
end S50

namespace Elab

theorem literal_mono (env : Env) (hmv : ∀ ci ∈ env.classes, ∀ c ∈ ci.ctors, c.move = false) :
    ∀ fuel ty, S50.literal env fuel ty = true → env.literal fuel ty = true
  | 0, _, h => by simp [S50.literal] at h
  | fuel + 1, ty, h => by
    have ih := literal_mono env hmv fuel
    -- each part of S50's rule implies today's
    have ctorOk : ∀ c : CtorInfo, c.move = false →
        (!c.deleted && !c.copy && match c.inh with
          | none => !c.user
          | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' => c'.fn == c.fn && !c'.user && c'.inh.isNone) = true →
        (!c.deleted && !c.copy && !c.move && match c.inh with
          | none => !c.user || c.constexpr
          | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' =>
              c'.fn == c.fn && (!c'.user || c'.constexpr) && c'.inh.isNone) = true := by
      intro c hmc hc
      cases hi : c.inh with
      | none => simp_all
      | some hh =>
        simp only [hi, hmc, Bool.and_eq_true, Option.any_eq_true, List.any_eq_true, beq_iff_eq, Bool.not_eq_true',
          Bool.or_eq_true, Bool.not_false, and_true] at hc ⊢
        obtain ⟨⟨h1, h2⟩, b, hb, c', hc', ⟨⟨h3, h4⟩, h5⟩⟩ := hc
        exact ⟨⟨h1, h2⟩, b, hb, c', hc', ⟨⟨h3, Or.inl h4⟩, h5⟩⟩
    have unionOk : ∀ u : ClassInfo, (u.members.isEmpty || u.members.any (S50.literal env fuel ·.ty)) = true →
        (u.members.isEmpty || u.members.any (env.literal fuel ·.ty)) = true := by
      intro u hu
      simp only [Bool.or_eq_true, List.any_eq_true] at hu ⊢
      rcases hu with hu | ⟨m, hm, hl⟩
      · exact Or.inl hu
      · exact Or.inr ⟨m, hm, ih _ hl⟩
    cases ty with
    | array c e n => simp only [S50.literal, Env.literal] at h ⊢; exact ih _ h
    | classT id =>
      unfold S50.literal at h
      unfold Env.literal
      cases hci : env.cls? id with
      | none => simp [hci] at h
      | some ci =>
        simp only [hci] at h ⊢
        simp only [Bool.and_eq_true, Bool.not_eq_true'] at h ⊢
        obtain ⟨⟨hd, hdel⟩, hrest⟩ := h
        refine ⟨⟨by simp [hd], hdel⟩, ?_⟩
        have anyCtor : ci.ctors.any (fun c => !c.deleted && !c.copy && match c.inh with
            | none => !c.user
            | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' => c'.fn == c.fn && !c'.user && c'.inh.isNone) = true →
            ci.ctors.any (fun c => !c.deleted && !c.copy && !c.move && match c.inh with
            | none => !c.user || c.constexpr
            | some h => (env.cls? h.origin).any fun b => b.ctors.any fun c' =>
                c'.fn == c.fn && (!c'.user || c'.constexpr) && c'.inh.isNone) = true := by
          intro ha
          simp only [List.any_eq_true] at ha ⊢
          obtain ⟨c, hc, hok⟩ := ha
          have hin : ci ∈ env.classes := by
            unfold Env.cls? at hci
            split at hci
            · exact List.mem_of_find?_eq_some hci
            · exact absurd hci (by simp)
          exact ⟨c, hc, ctorOk c (hmv ci hin c hc) hok⟩
        split at hrest
        · rename_i hu
          simp only [hu, ite_true, Bool.or_eq_true, Bool.and_eq_true] at hrest ⊢
          rcases hrest with ⟨ha, hun⟩ | hc
          · exact Or.inl ⟨ha, by simpa [Bool.or_eq_true] using unionOk ci (by simpa [Bool.or_eq_true] using hun)⟩
          · exact Or.inr (anyCtor hc)
        · rename_i hu
          simp only [hu, Bool.false_eq_true, ite_false, Bool.and_eq_true, Bool.or_eq_true] at hrest ⊢
          obtain ⟨hall, hagg⟩ := hrest
          refine ⟨?_, ?_⟩
          · simp only [List.all_eq_true] at hall ⊢
            intro m hm
            have hm' := hall m hm
            split at hm' <;> rename_i han <;> simp only [han, ite_true] at hm' ⊢
            · cases hmt : m.ty with
              | classT u =>
                simp only [hmt, Option.any_eq_true] at hm' ⊢
                obtain ⟨u', hu', hok⟩ := hm'
                exact ⟨u', hu', unionOk u' hok⟩
              | _ => simp [hmt] at hm'
            · exact ih _ hm'
          · rcases hagg with ha | hc
            · exact Or.inl ha
            · exact Or.inr (anyCtor hc)
    | _ => simp [Env.literal]

theorem redeclared_constexpr (old : FunSig) (d : Bool) (ds : List (Option TExpr)) (ids : List Nat) :
    (old.redeclared d ds ids).constexpr = old.constexpr := rfl

end Elab
end Cxx
