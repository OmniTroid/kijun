import Cxx.Syntax.Parser
/-! [dcl.ambig.res] by the tracked draft (S47; MODEL.md 14): the shapes of declarators in `Cxx/Syntax/Parser.lean`
(`ptrShapes`, `noptrShapes`, `suffixShapes`, `clauseShapes`, `paramShapes`), and the tests built on them.

- `fnTypeIdFollows_split`: typeid's test is the disjunction of the two groups: a type-id whose abstract declarator begins
  with parameters-and-qualifiers (`funTypeIdFollows`) and a nofun-type-id with a parenthesized declarator
  (`nofunTypeIdFollows`).
- `noptrShapes_nofun_unit`, `noptrShapes_nofun_void`, `nofunTypeIdFollows_unit`, `nofunTypeIdFollows_void`: `T()` and
  `T(void)` are no nofun-type-ids ([dcl.name]/1), so `sizeof(T())` is sizeof of an expression.
- `noptrShapes_nofun_ptrfn`: `T(*)()` is one.
- `suffixShapes_other`, `noptrShapes_rp`, `ptrShapes_rp`: no reading starts at a token that begins nothing. -/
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

end Cxx.Parse
