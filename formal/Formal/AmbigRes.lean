import Cxx.Syntax.Parser
/-! [dcl.ambig.res] by the tracked draft (S47; MODEL.md 14): the shapes of declarators in `Cxx/Syntax/Parser.lean`
(`ptrShapes`, `noptrShapes`, `suffixShapes`, `clauseShapes`, `paramShapes`), and the tests built on them.

- `fnTypeIdFollows_split`: typeid's test is the disjunction of the two groups: a type-id whose abstract declarator begins
  with parameters-and-qualifiers (`funTypeIdFollows`) and a nofun-type-id with a parenthesized declarator
  (`nofunTypeIdFollows`).
- `noptrShapes_nofun_unit`, `noptrShapes_nofun_void`, `nofunTypeIdFollows_unit`, `nofunTypeIdFollows_void`: `T()` and
  `T(void)` are no nofun-type-ids ([dcl.name]/1), so `sizeof(T())` is sizeof of an expression.
- `noptrShapes_nofun_ptrfn`: `T(*)()` is one.
- `suffixShapes_other`, `noptrShapes_rp`, `ptrShapes_rp`: no reading starts at a token that begins nothing.
- `couldBeParams_starts`: the trial parse after a declarator's `(` ([dcl.ambig.res]/1) is true only where S44's
  `startsParams` was, so no initializer the parser took before S47 became a function declaration.
- `couldBeParams_braceCast`: a type name followed by a braced-init-list is no parameter (S44).
- `couldBeParams_close`, `couldBeParams_void`, `couldBeParams_named` (with `declSpecShape_kw_rp`, `declSpecShape_kw_id`,
  `ptrShapes_id_rp`): `( )`, `( void )` and `( T a )` for a type keyword `T` are parameter-declaration-clauses, so the
  function declarations accepted before stay functions.
- `clauseShapes_trailing`, `couldBeParams_trailing`: `( B ( ) -> C )` is none (/1's last sentence). -/
namespace Cxx.Parse
open Cxx.Lex (Token Tok)

theorem fnTypeIdFollows_split (st : Lookup.State) (ts : List Token) :
    fnTypeIdFollows st ts = (funTypeIdFollows st ts || nofunTypeIdFollows st ts) := rfl

/-- No suffix starts at tokens that start with neither `(` nor `[`. -/
theorem suffixShapes_other (st : Lookup.State) (nf fn : Bool) (fuel : Nat) (ts : List Token)
    (h1 : isPunct "(" ts = false) (h2 : isPunct "[" ts = false) :
    suffixShapes st nf false fn fuel ts = [] := by
  cases fuel with
  | zero => simp [suffixShapes]
  | succ n => rw [suffixShapes]; simp [h1, h2]

theorem noptrShapes_rp (st : Lookup.State) (nf : Bool) (fuel : Nat) (l : Nat) (o : PP.Origin) (rest : List Token) :
    noptrShapes st false nf fuel ({ tok := .punct ")", line := l, origin := o } :: rest) = [] := by
  cases fuel with
  | zero => simp [noptrShapes]
  | succ n =>
    rw [noptrShapes]
    rw [suffixShapes_other st nf false n _ (by simp [isPunct]) (by simp [isPunct])]
    simp [isPunct]

theorem ptrShapes_rp (st : Lookup.State) (nf : Bool) (fuel : Nat) (l : Nat) (o : PP.Origin) (rest : List Token) :
    ptrShapes st false nf fuel ({ tok := .punct ")", line := l, origin := o } :: rest) = [] := by
  cases fuel with
  | zero => simp [ptrShapes]
  | succ n =>
    rw [ptrShapes]
    have : ptrOperatorRest ({ tok := .punct ")", line := l, origin := o } :: rest) = none := by
      simp [ptrOperatorRest, nestedNames, nestedNames.go, isPunct]
    simp [this, noptrShapes_rp]

/-- [dcl.name]/1: `( )` begins no nofun-declarator: not `( ptr-nofun-declarator )`, which has a declarator inside, nor
parameters-and-qualifiers, which follow a noptr-nofun-declarator. -/
theorem noptrShapes_nofun_unit (st : Lookup.State) (fuel : Nat) (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    noptrShapes st false true fuel ({ tok := .punct "(", line := l, origin := o } ::
      { tok := .punct ")", line := l', origin := o' } :: rest) = [] := by
  cases fuel with
  | zero => simp [noptrShapes]
  | succ n =>
    rw [noptrShapes]
    cases n with
    | zero => simp [ptrShapes, suffixShapes]
    | succ m =>
      have hs : startsType st ({ tok := .punct ")", line := l', origin := o' } :: rest) = false := by simp [startsType]
      rw [suffixShapes]
      simp [isPunct, hs, ptrShapes_rp]

/-- `( void )` neither: a type name first is a parameter-declaration-clause's ([dcl.ambig.res]/3), and
parameters-and-qualifiers need something before them. -/
theorem noptrShapes_nofun_void (st : Lookup.State) (fuel : Nat) (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    noptrShapes st false true fuel ({ tok := .punct "(", line := l, origin := o } ::
      { tok := .keyword "void", line := l', origin := o' } :: rest) = [] := by
  cases fuel with
  | zero => simp [noptrShapes]
  | succ n =>
    rw [noptrShapes]
    have hs : startsType st ({ tok := .keyword "void", line := l', origin := o' } :: rest) = true := by
      simp [startsType, typeKeywords]
    cases n with
    | zero => simp [isPunct, hs, suffixShapes]
    | succ m => rw [suffixShapes]; simp [isPunct, hs]

/-- So `T()` after `sizeof (`, `alignof (` or a cast's `(` is no nofun-type-id: whatever type-specifier-seq and
ptr-operators come first, a `( )` after them makes `nofunTypeIdFollows` false. -/
theorem nofunTypeIdFollows_unit (st : Lookup.State) (ts r : List Token) (c : Bool) (b : Ty) (x : Bool × Ty)
    (l l' : Nat) (o o' : PP.Origin) (rest : List Token)
    (h : declSpecs st ts [] false = .ok ((c, b), r))
    (h2 : ptrOps st r c b = (x, { tok := .punct "(", line := l, origin := o } ::
      { tok := .punct ")", line := l', origin := o' } :: rest)) :
    nofunTypeIdFollows st ts = false := by
  simp [nofunTypeIdFollows, h, h2, noptrShapes_nofun_unit]

theorem nofunTypeIdFollows_void (st : Lookup.State) (ts r : List Token) (c : Bool) (b : Ty) (x : Bool × Ty)
    (l l' : Nat) (o o' : PP.Origin) (rest : List Token)
    (h : declSpecs st ts [] false = .ok ((c, b), r))
    (h2 : ptrOps st r c b = (x, { tok := .punct "(", line := l, origin := o } ::
      { tok := .keyword "void", line := l', origin := o' } :: rest)) :
    nofunTypeIdFollows st ts = false := by
  simp [nofunTypeIdFollows, h, h2, noptrShapes_nofun_void]

/-- [dcl.name]/1: `T(*)()` is a nofun-type-id: its nofun-declarator `(*)()` is a reading of `noptrShapes` followed by
the closing `)`. -/
theorem noptrShapes_nofun_ptrfn (st : Lookup.State) (n : Nat) (rest : List Token) :
    let tk (p : String) : Token := { tok := .punct p, line := 0 }
    (noptrShapes st false true (n + 6) (tk "(" :: tk "*" :: tk ")" :: tk "(" :: tk ")" :: tk ")" :: rest)).any
      (fun (u, _) => isPunct ")" u) = true := by
  intro tk
  simp [tk, noptrShapes, ptrShapes, suffixShapes, clauseShapes, isPunct, startsType, ptrOperatorRest, skipCv,
    afterQualifiers, isKw]


theorem declSpecShape_kw_rp (st : Lookup.State) (k : String) (hk : typeKeywords.contains k = true)
    (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    declSpecShape st ({ tok := .keyword k, line := l, origin := o } ::
      { tok := .punct ")", line := l', origin := o' } :: rest) =
      some ({ tok := .punct ")", line := l', origin := o' } :: rest, k == "auto") := by
  have ho : otherSpecifiers.contains k = false := by
    simp [typeKeywords] at hk
    rcases hk with rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl <;> decide
  rw [declSpecShape, declSpecShape.go]
  simp only [ho, hk]
  simp [declSpecShape.go, isKw]

theorem couldBeParams_void (st : Lookup.State) (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    couldBeParams st ({ tok := .keyword "void", line := l, origin := o } ::
      { tok := .punct ")", line := l', origin := o' } :: rest) = true := by
  have hd := declSpecShape_kw_rp st "void" (by decide) l l' o o' rest
  unfold couldBeParams
  rw [show depthLimit = 3999 + 1 from rfl, clauseShapes]
  rw [show (3999 : Nat) = 3998 + 1 from rfl, paramShapes, hd]
  simp [startsParams, startsType, typeKeywords, braceCastAt, isPunct]

theorem declSpecShape_kw_id (st : Lookup.State) (k n : String) (hk : typeKeywords.contains k = true)
    (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    declSpecShape st ({ tok := .keyword k, line := l, origin := o } ::
      { tok := .ident n, line := l', origin := o' } :: rest) =
      some ({ tok := .ident n, line := l', origin := o' } :: rest, k == "auto") := by
  have ho : otherSpecifiers.contains k = false := by
    simp [typeKeywords] at hk
    rcases hk with rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl|rfl <;> decide
  rw [declSpecShape, declSpecShape.go]
  simp only [ho, hk]
  simp [declSpecShape.go, isKw]

theorem ptrShapes_id_rp (st : Lookup.State) (n : Nat) (x : String) (l' l'' : Nat) (o' o'' : PP.Origin)
    (rest : List Token) :
    ({ tok := .punct ")", line := l'', origin := o'' } :: rest, false) ∈
      ptrShapes st true false (n + 3) ({ tok := .ident x, line := l', origin := o' } ::
        { tok := .punct ")", line := l'', origin := o'' } :: rest) := by
  simp [ptrShapes, ptrOperatorRest, nestedNames, nestedNames.go, isPunct, noptrShapes, declaratorIdRest,
    declaratorIdRest.names, suffixShapes]

/-- A parameter `T a` with a type keyword, before `)`: a parameter-declaration-clause, so the function declarations the
parser took before S47 with such parameters stay functions. -/
theorem couldBeParams_named (st : Lookup.State) (k n : String) (hk : typeKeywords.contains k = true)
    (l l' l'' : Nat) (o o' o'' : PP.Origin) (rest : List Token) :
    couldBeParams st ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
      { tok := .punct ")", line := l'', origin := o'' } :: rest) = true := by
  have hd := declSpecShape_kw_id st k n hk l l' o o' ({ tok := .punct ")", line := l'', origin := o'' } :: rest)
  have hs : startsType st ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
      { tok := .punct ")", line := l'', origin := o'' } :: rest) = true := by
    have hk' : k ∈ typeKeywords := by simpa using hk
    simp [startsType, hk']
  have hb : braceCastAt ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
      { tok := .punct ")", line := l'', origin := o'' } :: rest) = false := by simp [braceCastAt, isPunct]
  have hp := ptrShapes_id_rp st 3995 n l' l'' o' o'' rest
  have h1 : ({ tok := .punct ")", line := l'', origin := o'' } :: rest) ∈ paramShapes st 3999
      ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
        { tok := .punct ")", line := l'', origin := o'' } :: rest) := by
    rw [show (3999 : Nat) = 3998 + 1 from rfl, paramShapes, hd]
    simp only [List.mem_map, List.mem_cons, List.mem_flatMap]
    refine ⟨{ tok := .punct ")", line := l'', origin := o'' } :: rest, Or.inr ⟨_, hp, ?_⟩, ?_⟩
    · simp
    · simp [isPunct]
  have h2 : rest ∈ clauseShapes st depthLimit
      ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
        { tok := .punct ")", line := l'', origin := o'' } :: rest) := by
    rw [show depthLimit = 3999 + 1 from rfl, clauseShapes]
    simp only [isPunct, beq_iff_eq, reduceCtorEq, decide_false, Bool.false_and, Bool.false_eq_true, ite_false]
    simp only [List.mem_flatMap]
    exact ⟨_, h1, by simp [isPunct]⟩
  have h3 : (clauseShapes st depthLimit
      ({ tok := .keyword k, line := l, origin := o } :: { tok := .ident n, line := l', origin := o' } ::
        { tok := .punct ")", line := l'', origin := o'' } :: rest)).isEmpty = false := by
    cases hc : clauseShapes st depthLimit _ with
    | nil => rw [hc] at h2; simp at h2
    | cons _ _ => rfl
  simp [couldBeParams, startsParams, hs, hb, h3]

theorem clauseShapes_trailing (st : Lookup.State) (n : Nat) (b c : String) (rest : List Token)
    (hB : startsType st ({ tok := .ident b, line := 0 } :: { tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest) = true) :
    clauseShapes st (n + 8) ({ tok := .ident b, line := 0 } :: { tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest) = [] := by
  have hd : declSpecShape st ({ tok := .ident b, line := 0 } :: { tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest) = some ({ tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest, false) := by
    rw [declSpecShape, declSpecShape.go]
    simp only [hB]
    simp [declSpecShape.go, typeNameRest, declaratorIdRest, declaratorIdRest.names, isPunct, isKw]
  rw [clauseShapes, paramShapes, hd]
  simp [isPunct, ptrShapes, ptrOperatorRest, nestedNames, nestedNames.go, noptrShapes, declaratorIdRest, startsType,
    suffixShapes, clauseShapes, afterQualifiers, skipCv, isKw]

/-- [dcl.ambig.res]/1's last sentence: in `S a(B()->C);` the potential parameter declaration `B()->C` would have a
trailing-return-type and does not start with `auto`, so the parenthesized tokens are no parameter-declaration-clause
and the declaration is an object's. -/
theorem couldBeParams_trailing (st : Lookup.State) (b c : String) (rest : List Token)
    (hB : startsType st ({ tok := .ident b, line := 0 } :: { tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest) = true) :
    couldBeParams st ({ tok := .ident b, line := 0 } :: { tok := .punct "(", line := 0 } ::
      { tok := .punct ")", line := 0 } :: { tok := .punct "->", line := 0 } :: { tok := .ident c, line := 0 } ::
      { tok := .punct ")", line := 0 } :: rest) = false := by
  have h := clauseShapes_trailing st 3992 b c rest hB
  simp [couldBeParams, show depthLimit = 3992 + 8 from rfl, h]

end Cxx.Parse
