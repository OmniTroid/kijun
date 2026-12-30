import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Explicit destructor calls and pseudo-destructor calls (S61; [expr.prim.id.dtor], [expr.ref]/4, /5, [expr.call]/4,
[basic.lookup.qual.general]/4, [class.dtor]/13, /14, /16, /18, [basic.life]/2, /8, /11, [class.union.general]/5,
[expr.const.core]/2; MODEL.md's destructor section, 9.1, 9.2 and 14). The cheap properties:

- `dtorAccess_some`, `dtorAccess_head`: the parser's new branch of `postfixRest` (`dtorAccess`, its first test) is taken only
  after `.` or `->` whose next tokens are `~`, or a nested-name-specifier (an optional `::`, then identifiers each followed by
  `::`) and `~` (`dtorShape`); `dtorAccess_ident`, `dtorAccess_other`: on `. name` and `-> name` (every member access S60
  accepted but `E.C::m`) and on any token that is not `.` or `->` it is not, and `dtorShape_ident_colon` that `E.C::m` keeps
  today's branch unless `~` follows the nested-name-specifier.
- `dtorTypeLookup_type`: a type the parser's lookup of the type-name after `~` gives is what a lookup considering only types
  found: a class's member types, a namespace's types, or a type-only unqualified lookup ([basic.lookup.qual.general]/4:
  "considers only types").
- `dtorVCall_qualified`, `dtorVCall_virtual`: a qualified destructor name never makes a virtual call ([class.virtual]/16), an
  unqualified one of a virtual destructor does ([expr.call]/2).
- `whyNot_dtorCall`, `whyNot_pseudoDtor`: constant evaluation leaves both calls to the machine's constant mode
  (`NotConstant.machine`), where [expr.const.core]/2's bullet for an object whose lifetime did not begin within the
  evaluation is decided (`NotConstant.destruction`); on every other node `whyNot` is unchanged, its new arm matching only them.
- `endedAlong_nil`, `endedWithin_nil`, `stateOf_ended`: an allocation with no entry of `Alloc.ended`, every allocation of a
  program without an explicit destructor call or pseudo-destructor call, passes the new access checks (`checkEnded`,
  `checkLifetimeCall`'s new test) and the new destruction checks (`checkDestroyEnded`), and its construction states are read
  as before whatever `ended` holds.
- `clear_get_first`: `endActive`'s clearing of a union's cells (the fold `endLifetime` reaches for the active member of a
  union) leaves the union's record of its active member without a value: the union has no active member
  ([class.union.general]/2), so an assignment can make one active ([class.union.general]/5). -/
namespace Cxx

namespace Parse
open Cxx.Lex (Token Tok)
open Cxx.Lookup (State Region Ctx Found classify)

theorem dtorAccess_some {ts : List Token} {arrow : Bool} {rest : List Token} (h : dtorAccess ts = some (arrow, rest)) :
    ∃ t p, ts = t :: rest ∧ t.tok = .punct p ∧ (p = "." ∨ p = "->") ∧ dtorShape rest = true ∧ arrow = (p == "->") := by
  match ts, h with
  | t :: r, h =>
    match t with
    | { tok := .punct p, .. } =>
      simp only [dtorAccess] at h
      split at h
      · rename_i hc
        simp only [Option.some.injEq, Prod.mk.injEq] at h
        obtain ⟨h1, h2⟩ := h
        subst h2
        simp only [Bool.and_eq_true, Bool.or_eq_true, beq_iff_eq] at hc
        exact ⟨_, p, rfl, rfl, hc.1, hc.2, h1.symm⟩
      · exact absurd h (by simp)
    | { tok := .ident _, .. } | { tok := .keyword _, .. } | { tok := .int _, .. } | { tok := .float _, .. }
    | { tok := .char _, .. } | { tok := .string _, .. } | { tok := .bool _, .. } | { tok := .nullptr, .. }
    | { tok := .udl _ _ _, .. } | { tok := .badNumber _, .. } => simp [dtorAccess] at h

/-- The new branch's guard holds only where `dtorShape` holds of the tokens after the `.` or `->`. -/
theorem dtorAccess_head {t : Token} {p : String} {rest : List Token} (ht : t.tok = .punct p) (hs : dtorShape rest = false) :
    dtorAccess (t :: rest) = none := by
  obtain ⟨tk, ln, o⟩ := t
  simp only at ht
  subst ht
  simp [dtorAccess, hs]

theorem dtorAccess_other {t : Token} {rest : List Token} (ht : ∀ p, t.tok ≠ .punct p) : dtorAccess (t :: rest) = none := by
  obtain ⟨tk, ln, o⟩ := t
  cases tk <;> simp_all [dtorAccess]

/-- `. name` and `-> name`: an identifier after the operator is no destructor name's start unless `::` follows it. -/
theorem dtorShape_ident {n : String} {u : Token} {rest : List Token} (hu : ∀ p, p = "::" → u.tok ≠ .punct p)
    (k : Nat) (o : PP.Origin) : dtorShape ({ tok := .ident n, line := k, origin := o } :: u :: rest) = false := by
  obtain ⟨tk, ln, o'⟩ := u
  have : tk ≠ .punct "::" := hu "::" rfl
  cases tk with
  | punct q =>
    have hq : q ≠ "::" := fun h => this (by rw [h])
    simp [dtorShape, nnsTilde, hq]
  | _ => simp [dtorShape, nnsTilde]

theorem dtorAccess_ident {t : Token} {p n : String} {u : Token} {rest : List Token} (ht : t.tok = .punct p)
    (hu : ∀ q, q = "::" → u.tok ≠ .punct q) (k : Nat) (o : PP.Origin) :
    dtorAccess (t :: { tok := .ident n, line := k, origin := o } :: u :: rest) = none :=
  dtorAccess_head ht (dtorShape_ident hu k o)

/-- `E.C::m`: the nested-name-specifier's names followed by a name that is not `~` keep today's branch. -/
theorem dtorShape_ident_colon {n m : String} {rest : List Token} (k k' k'' : Nat) (o o' o'' : PP.Origin)
    (hr : nnsTilde ({ tok := .ident m, line := k'', origin := o'' } :: rest) = false) :
    dtorShape ({ tok := .ident n, line := k, origin := o } :: { tok := .punct "::", line := k', origin := o' } ::
      { tok := .ident m, line := k'', origin := o'' } :: rest) = false := by
  simp only [dtorShape, nnsTilde] at hr ⊢
  exact hr

theorem foundType_some {f : Found} {t : Ty} (h : foundType f = some t) : ∃ td k, f.kind = .type t td k := by
  unfold foundType at h
  split at h
  · rename_i t' td k hk
    split at h
    · exact absurd h (by simp)
    · simp only [Option.some.injEq] at h
      subst h
      exact ⟨td, k, hk⟩
  · exact absurd h (by simp)

/-- What the parser's lookup of the type-name after `~` gives is a type a lookup considering only types found. -/
theorem dtorTypeLookup_type {st : State} {s : Option Nested} {n : String} {ts : List Token} {t : Ty}
    (h : dtorTypeLookup st s n ts = .ok (some t)) :
    ∃ l : Lookup.Lookup, (l = .typeOnly ∨ (∃ c, l = .memberTypes c) ∨ (∃ sc, l = .inNs sc .types)) ∧
      ∃ td k, (classify { st := st, lookup := l } n).kind = .type t td k := by
  match s with
  | some (.ty (.classT c)) =>
    simp only [dtorTypeLookup] at h
    split at h
    · rename_i t' hf
      split at h
      · simp only [pure, Except.pure, Except.ok.injEq, Option.some.injEq] at h
        subst h
        exact ⟨_, Or.inr (Or.inl ⟨c, rfl⟩), foundType_some hf⟩
      · exact absurd h (by simp [fail])
    · exact absurd h (by simp [pure, Except.pure])
  | some (.ns sc) =>
    simp only [dtorTypeLookup, pure, Except.pure, Except.ok.injEq] at h
    exact ⟨_, Or.inr (Or.inr ⟨sc.id, rfl⟩), foundType_some h⟩
  | some (.ty (.basic _)) | some (.ty (.ptr ..)) | some (.ty (.array ..)) | some (.ty (.ref ..)) | some (.ty (.enumT _))
  | some (.ty (.memPtr ..)) | some (.ty (.func ..)) =>
    simp [dtorTypeLookup, pure, Except.pure] at h
  | none =>
    simp only [dtorTypeLookup] at h
    split at h
    · rename_i t' hf
      split at h
      · exact absurd h (by simp [fail])
      · simp only [pure, Except.pure, Except.ok.injEq, Option.some.injEq] at h
        subst h
        exact ⟨_, Or.inl rfl, foundType_some hf⟩
    · exact absurd h (by simp [pure, Except.pure])

end Parse

namespace Elab

theorem dtorVCall_qualified (v : Bool) (t : Ty) (oc : Lookup.ClassId) : dtorVCall v (some t) oc = none := by
  simp [dtorVCall]

theorem dtorVCall_virtual (oc : Lookup.ClassId) : dtorVCall true none oc = some { cls := oc, explicit := true } := by
  simp [dtorVCall]

theorem whyNot_dtorCall (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool) (cw : Lookup.FunId → Bool → NotConstant)
    (fuel : Nat) (c : Lookup.ClassId) (f : Lookup.FunId) (o : TExpr) (v : Option VCall) :
    whyNot t L consts nu cw (fuel + 1) (.dtorCall c f o v) = .constexprCall := by
  simp [whyNot]

theorem whyNot_pseudoDtor (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool) (cw : Lookup.FunId → Bool → NotConstant)
    (fuel : Nat) (ty : Ty) (g : Bool) (o : TExpr) :
    whyNot t L consts nu cw (fuel + 1) (.pseudoDtor ty g o) = .constexprCall := by
  simp [whyNot]

theorem constexprCall_machine : NotConstant.machine .constexprCall = true := rfl

end Elab

namespace Eval

theorem endedAlong_nil (a : Alloc) (p : List Nat) (h : a.ended = []) : endedAlong a p = false := by
  simp [endedAlong, h]

theorem endedWithin_nil (L : Layouts) (a : Alloc) (p : List Nat) (s : Bool) (h : a.ended = []) :
    endedWithin L a p s = none := by
  simp [endedWithin, h]

/-- The construction states are read as before, whatever `Alloc.ended` holds. -/
theorem stateOf_ended (L : Layouts) (a : Alloc) (e : List (List Nat)) (p : List Nat) :
    stateOf L { a with ended := e } p = stateOf L a p := by
  have go : ∀ (q pre : List Nat) (st : Option CState),
      stateOf.go L { a with ended := e } pre q st = stateOf.go L a pre q st := by
    intro q
    induction q with
    | nil => intro pre st; simp [stateOf.go]
    | cons k rest ih => intro pre st; simp only [stateOf.go]; exact ih _ _
  simp only [stateOf]
  exact go _ _ _

/-- The fold that clears the `n` cells from `ti` (`endActive`, `inactiveCells`) leaves the first without a value. -/
theorem clear_get_first (cells : Array (Option Val)) (ti : Nat) :
    ∀ n, 0 < n → ti < cells.size → ((List.range n).foldl (fun cs j => cs.set! (ti + j) none) cells)[ti]? = some none
  | 0, h, _ => absurd h (Nat.lt_irrefl 0)
  | n + 1, _, hs => by
    have hsize : ∀ m, ((List.range m).foldl (fun cs j => cs.set! (ti + j) none) cells).size = cells.size := by
      intro m
      induction m with
      | zero => simp
      | succ m ih =>
        rw [List.range_succ, List.foldl_append]
        simp only [List.foldl_cons, List.foldl_nil, Array.set!, Array.size_setIfInBounds]
        simp only [Array.set!] at ih
        exact ih
    rw [List.range_succ, List.foldl_append]
    simp only [List.foldl_cons, List.foldl_nil]
    cases n with
    | zero =>
      simp only [List.range_zero, List.foldl_nil, Nat.add_zero]
      simp [Array.set!, hs]
    | succ m =>
      have ih := clear_get_first cells ti (m + 1) (Nat.succ_pos m) hs
      have hne : ti + (m + 1) ≠ ti := by omega
      simp only [Array.set!]
      rw [Array.getElem?_setIfInBounds_ne hne]
      exact ih

end Eval

end Cxx
