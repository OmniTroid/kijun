import Cxx.Lex.Literal
import Cxx.PP.Directive
/-! Translation phases 5 and 6: string concatenation and conversion of preprocessing
tokens into tokens. [lex.phases]/1, [lex.token], [lex.key], [lex.digraph], [lex.literal] -/
namespace Cxx.Lex

open Cxx.PP (Kind)

inductive Tok where
  | keyword : String → Tok
  | ident : String → Tok
  | punct : String → Tok
  | int : IntLit → Tok
  | float : FloatLit → Tok
  | char : CharLit → Tok
  | string : StrLit → Tok
  | bool : Bool → Tok
  | nullptr : Tok
  /-- user-defined-literal: which kind, the spelling without the ud-suffix, the suffix. -/
  | udl : String → String → String → Tok
  /-- A malformed pp-number kept as a token; an error if the parser uses it (extension). -/
  | badNumber : String → Tok

structure Token where
  tok : Tok
  line : Nat
  /-- The origin of the preprocessing token it was converted from (`PP.Origin`); of the first, for
  string-literals concatenated in phase 6. -/
  origin : PP.Origin := .main

/-- [lex.digraph]/2: an alternative token behaves as its primary spelling. -/
def primary (s : String) : String :=
  match s with
  | "<%" => "{" | "%>" => "}" | "<:" => "[" | ":>" => "]" | "%:" => "#" | "%:%:" => "##"
  | "and" => "&&" | "bitor" => "|" | "or" => "||" | "xor" => "^" | "compl" => "~"
  | "bitand" => "&" | "and_eq" => "&=" | "or_eq" => "|=" | "xor_eq" => "^=" | "not" => "!"
  | "not_eq" => "!=" | s => s

def floatFormat (t : Target) : FloatKind → FloatFormat
  | .float => .binary32
  | .double => .binary64
  | .longDouble => t.longDouble

/-- A pp-number as a literal. A token that matches both a user-defined-literal and
another literal kind is the latter ([lex.ext]/1). -/
def numberToken (t : Target) (d : Dialect) (text : String) : Except Err Tok :=
  match integerLiteral t d text with
  | some r => r.map Tok.int
  | none =>
    match floatLiteral text with
    | some f =>
      -- [lex.fcon]/4: out of range is ill-formed; the extension gives infinity
      match roundFloat (floatFormat t f.kind) f.num f.den with
      | some _ => .ok (.float f)
      | none => if d.floatOverflowInfinity then .ok (.float f)
                else .error s!"floating-point literal '{text}' is out of range"
    | none =>
      let cs := text.toList
      let cut (rest : List Char) : String := String.ofList (cs.take (cs.length - rest.length))
      match floatValue cs with
      | some (_, _, rest) =>
        if isUdSuffix rest then .ok (.udl "float" (cut rest) (String.ofList rest))
        else .error s!"'{text}' is not a valid literal"
      | none =>
        match intDigits d cs with
        | some (_, _, rest) =>
          if isUdSuffix rest then .ok (.udl "int" (cut rest) (String.ofList rest))
          else .error s!"'{text}' is not a valid literal"
        | none => .error s!"'{text}' is not a valid literal"

/-- Phases 5 and 6. [lex.pptoken]/3: every token must have the form of a keyword, an
identifier, a literal, or an operator or punctuator. -/
def convertGo (t : Target) (d : Dialect) (fuel : Nat) (ts : List PP.Token) (acc : List Token)
    (prevAvail : Bool := false) (avail : Nat := 0) : Except Err (List Token) :=
  match fuel with
  | 0 => .error "token conversion: limit exceeded"
  | fuel + 1 =>
    match ts with
    | [] => .ok acc.reverse
    | p :: rest =>
      -- `avail` is the parenthesis depth inside the arguments of an `availability` attribute
      let avail' : Nat :=
        if p.isPunct "(" then (if avail > 0 then avail + 1 else if prevAvail then 1 else 0)
        else if p.isPunct ")" then avail - 1 else avail
      let emit (k : Tok) (rest : List PP.Token) :=
        convertGo t d fuel rest ({ tok := k, line := p.line, origin := p.origin } :: acc) (p.isIdent "availability") avail'
      match p.kind with
      | .ident =>
        if p.text == "true" then emit (.bool true) rest
        else if p.text == "false" then emit (.bool false) rest
        else if p.text == "nullptr" then emit .nullptr rest
        else if PP.keywords.contains p.text then emit (.keyword p.text) rest
        else emit (.ident p.text) rest
      | .punct =>
        let s := primary p.text
        if s == "#" || s == "##" then .error s!"line {p.line}: stray '{p.text}'"
        else emit (.punct s) rest
      | .number =>
        match numberToken t d p.text with
        | .ok k => emit k rest
        | .error e =>
          if d.lazyNumber || (d.availabilityVersion && avail > 0) then emit (.badNumber p.text) rest
          else .error s!"line {p.line}: {e}"
      | .charLit => do
        let (c, suffix) ← (charLiteral t d p.text).mapError fun e => s!"line {p.line}: {e}"
        emit (if suffix == "" then .char c
              else .udl "char" (String.ofList (p.text.toList.take (p.text.length - suffix.length))) suffix) rest
      | .strLit => do
        -- phase 5: adjacent string-literals are concatenated
        let group := p :: rest.takeWhile (·.kind == .strLit)
        let after := rest.dropWhile (·.kind == .strLit)
        let (s, suffix) ← (stringLiteral t d (group.map (·.text))).mapError fun e => s!"line {p.line}: {e}"
        emit (if suffix == "" then .string s
              else .udl "string" (" ".intercalate (group.map (·.text))) suffix) after
      | _ => .error s!"line {p.line}: stray '{p.text}'"

/-- Pragmas were acted on in phase 4; the lines kept in its output are not tokens. -/
def convert (t : Target) (d : Dialect) (ts : List PP.Token) : Except Err (List Token) :=
  let ts := ts.filter (!·.directive)
  convertGo t d (ts.length + 1) ts []

def hex (width : Nat) (n : Nat) : String :=
  let ds := (Nat.toDigits 16 n)
  String.ofList (List.replicate (width - ds.length) '0' ++ ds)

/-- One line per token, for the test harnesses. -/
def describe (t : Target) : Tok → String
  | .keyword s => s!"keyword {s}"
  | .ident s => s!"identifier {s}"
  | .punct s => s!"punct {s}"
  | .bool b => s!"bool {b}"
  | .nullptr => "nullptr"
  | .int l => s!"int {l.type.spelling} {l.value}"
  | .float f =>
    let fmt := floatFormat t f.kind
    let name := match f.kind with | .float => "float" | .double => "double" | .longDouble => "long double"
    let width := if fmt == FloatFormat.binary32 then 8 else 16
    match roundFloat fmt f.num f.den with
    | some (q, ulp) => s!"float {name} {hex width (floatBits fmt q ulp)}"
    | none => s!"float {name} {hex width ((2 * fmt.emax + 1) * 2 ^ (fmt.precision - 1))}"   -- infinity
  | .char c =>
    let name := match c.kind with | some k => k.typeName | none => "int"
    s!"char {name} {c.value}"
  | .string s => s!"string {s.kind.typeName} {s.units.length} {" ".intercalate (s.units.map toString)}"
  | .udl k spelling suffix => s!"udl {k} {suffix} {spelling}"
  | .badNumber s => s!"badnumber {s}"

end Cxx.Lex
