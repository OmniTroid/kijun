import Cxx.PP.Macro
import Cxx.Lex.Literal
/-! The controlling expression of `#if` and `#elif`. [cpp.cond] -/
namespace Cxx.PP

/-- A value of type `intmax_t` or `uintmax_t` ([cpp.cond]/13). Policy: 64 bits. -/
structure V where
  v : Int
  u : Bool

def two64 : Int := 18446744073709551616
def maxS : Int := 9223372036854775807
def minS : Int := -9223372036854775808

def mkU (x : Int) : V := { v := x.emod two64, u := true }
/-- Signed overflow is undefined, so the expression is not constant ([expr.const.core]). -/
def mkS (wrap : Bool) (x : Int) : Except Err V :=
  if minS ≤ x && x ≤ maxS then .ok { v := x, u := false }
  else if wrap then
    -- extension: the result wraps
    let r := x.emod two64
    .ok { v := if r > maxS then r - two64 else r, u := false }
  else .error "#if: signed overflow"
def toU (a : V) : V := if a.u then a else mkU a.v
def ofBool (b : Bool) : V := { v := if b then 1 else 0, u := false }

inductive E where
  | lit : V → E
  | un : String → E → E
  | bin : String → E → E → E
  | cond : E → E → E → E

def isCmpOrLogic (op : String) : Bool :=
  ["||", "&&", "==", "!=", "<", ">", "<=", ">="].contains op

/-- Whether the type is unsigned, without evaluating (needed for unevaluated operands). -/
def E.unsigned : E → Bool
  | .lit a => a.u
  | .un op e => if op == "!" then false else e.unsigned
  | .bin op a b =>
    if isCmpOrLogic op then false
    else if op == "<<" || op == ">>" then a.unsigned
    else a.unsigned || b.unsigned
  | .cond _ a b => a.unsigned || b.unsigned

def arith (wrap : Bool) (op : String) (a b : V) : Except Err V :=
  if a.u || b.u then
    let x := (toU a).v
    let y := (toU b).v
    match op with
    | "+" => .ok (mkU (x + y))
    | "-" => .ok (mkU (x - y))
    | "*" => .ok (mkU (x * y))
    | "/" => if y == 0 then .error "#if: division by zero" else .ok (mkU (x.tdiv y))
    | "%" => if y == 0 then .error "#if: division by zero" else .ok (mkU (x.tmod y))
    | "&" => .ok (mkU (Int.ofNat (x.toNat &&& y.toNat)))
    | "|" => .ok (mkU (Int.ofNat (x.toNat ||| y.toNat)))
    | "^" => .ok (mkU (Int.ofNat (x.toNat ^^^ y.toNat)))
    | "==" => .ok (ofBool (x == y))
    | "!=" => .ok (ofBool (x != y))
    | "<" => .ok (ofBool (x < y))
    | ">" => .ok (ofBool (x > y))
    | "<=" => .ok (ofBool (x ≤ y))
    | ">=" => .ok (ofBool (x ≥ y))
    | _ => .error s!"#if: unknown operator '{op}'"
  else
    let x := a.v
    let y := b.v
    let bits (f : Nat → Nat → Nat) : Except Err V :=
      let r := Int.ofNat (f (x.emod two64).toNat (y.emod two64).toNat)
      .ok { v := if r > maxS then r - two64 else r, u := false }
    match op with
    | "+" => mkS wrap (x + y)
    | "-" => mkS wrap (x - y)
    | "*" => mkS wrap (x * y)
    | "/" => if y == 0 then .error "#if: division by zero" else mkS wrap (x.tdiv y)
    | "%" =>
      if y == 0 then .error "#if: division by zero"
      else if x == minS && y == -1 then (if wrap then .ok { v := 0, u := false } else .error "#if: signed overflow")
      else mkS wrap (x.tmod y)
    | "&" => bits (· &&& ·)
    | "|" => bits (· ||| ·)
    | "^" => bits (· ^^^ ·)
    | "==" => .ok (ofBool (x == y))
    | "!=" => .ok (ofBool (x != y))
    | "<" => .ok (ofBool (x < y))
    | ">" => .ok (ofBool (x > y))
    | "<=" => .ok (ofBool (x ≤ y))
    | ">=" => .ok (ofBool (x ≥ y))
    | _ => .error s!"#if: unknown operator '{op}'"

/-- [expr.shift]: the count must be in range; a signed left shift is modulo 2^64. -/
def shift (op : String) (a b : V) : Except Err V :=
  if b.v < 0 || b.v ≥ 64 then .error "#if: shift count out of range"
  else
    let n := b.v.toNat
    if op == "<<" then
      let r := (a.v.emod two64 * Int.ofNat (2 ^ n)).emod two64
      if a.u then .ok (mkU r) else .ok { v := if r > maxS then r - two64 else r, u := false }
    else if a.u then .ok (mkU (a.v / Int.ofNat (2 ^ n)))
    else .ok { v := a.v.fdiv (Int.ofNat (2 ^ n)), u := false }

def eval (wrap : Bool) : E → Except Err V
  | .lit a => .ok a
  | .un op e => do
    let a ← eval wrap e
    match op with
    | "!" => pure (ofBool (a.v == 0))
    | "+" => pure a
    | "-" => if a.u then pure (mkU (-a.v)) else mkS wrap (-a.v)
    | "~" => if a.u then pure (mkU (two64 - 1 - a.v)) else pure { v := -a.v - 1, u := false }
    | _ => .error s!"#if: unknown operator '{op}'"
  | .bin op l r =>
    if op == "&&" then do
      let a ← eval wrap l
      if a.v == 0 then pure (ofBool false) else do
        let b ← eval wrap r
        pure (ofBool (b.v != 0))
    else if op == "||" then do
      let a ← eval wrap l
      if a.v != 0 then pure (ofBool true) else do
        let b ← eval wrap r
        pure (ofBool (b.v != 0))
    else if op == "<<" || op == ">>" then do
      let a ← eval wrap l
      let b ← eval wrap r
      shift op a b
    else do
      let a ← eval wrap l
      let b ← eval wrap r
      arith wrap op a b
  | .cond c a b => do
    let cv ← eval wrap c
    let r ← if cv.v != 0 then eval wrap a else eval wrap b
    pure (if a.unsigned || b.unsigned then toU r else r)

/-! Literals. Their meaning is that of [lex.icon] and [lex.ccon]; this section only
adapts the types as [cpp.cond]/13 says. -/

/-- [cpp.cond]/13: every signed and unsigned integer type acts as `intmax_t` or `uintmax_t`. -/
def condTarget : Target := { name := "#if", intBits := 64, longBits := 64, llongBits := 64 }

def intLit (d : Dialect) (text : String) : Except Err V :=
  match Lex.integerLiteral condTarget d text with
  | some (.ok l) =>
    -- a 128-bit literal (an extension) is unsigned here, as it does not fit intmax_t
    if l.type.isSigned && l.type != .int128 then
      .ok { v := if Int.ofNat l.value > maxS then Int.ofNat l.value - two64 else Int.ofNat l.value, u := false }
    else .ok (mkU (Int.ofNat l.value))
  | some (.error e) => .error s!"#if: {e}"
  | none => .error s!"#if: '{text}' is not an integer literal"

def charLit (d : Dialect) (text : String) : Except Err V := do
  let (c, suffix) ← (Lex.charLiteral Target.lp64 d text).mapError fun e => s!"#if: {e}"
  if suffix != "" then .error s!"#if: user-defined literal {text}"
  else
    let unsignedTy := match c.kind with
      | some .utf8 | some .utf16 | some .utf32 => true
      | some .wide => !Target.lp64.wcharSigned
      | _ => false
    pure (if unsignedTy then mkU c.value else { v := c.value, u := false })

/-! Parsing. Precedence levels follow [expr.log.or] down to [expr.mul]. -/

def norm (s : String) : String :=
  match s with
  | "and" => "&&" | "or" => "||" | "not" => "!" | "compl" => "~"
  | "bitand" => "&" | "bitor" => "|" | "xor" => "^" | "not_eq" => "!="
  | s => s

def levels : List (List String) :=
  [["||"], ["&&"], ["|"], ["^"], ["&"], ["==", "!="], ["<", ">", "<=", ">="],
   ["<<", ">>"], ["+", "-"], ["*", "/", "%"]]

def opAt (lvl : Nat) (t : Token) : Option String :=
  if t.kind != .punct then none
  else
    let o := norm t.text
    if (levels.getD lvl []).contains o then some o else none

mutual
def parseCond (d : Dialect) (fuel : Nat) (ts : List Token) : Except Err (E × List Token) :=
  match fuel with
  | 0 => .error "#if: limit exceeded"
  | fuel + 1 => do
    let (c, ts) ← parseBin d fuel 0 ts
    match ts with
    | q :: ts' =>
      if q.isPunct "?" then do
        let (a, ts'') ← parseCond d fuel ts'
        match ts'' with
        | col :: ts3 =>
          if col.isPunct ":" then do
            let (b, ts4) ← parseCond d fuel ts3
            pure (.cond c a b, ts4)
          else .error "#if: expected ':'"
        | [] => .error "#if: expected ':'"
      else pure (c, ts)
    | [] => pure (c, ts)

def parseBin (d : Dialect) (fuel : Nat) (lvl : Nat) (ts : List Token) : Except Err (E × List Token) :=
  match fuel with
  | 0 => .error "#if: limit exceeded"
  | fuel + 1 =>
    if lvl ≥ levels.length then parseUnary d fuel ts
    else do
      let (l, ts) ← parseBin d fuel (lvl + 1) ts
      parseBinRest d fuel lvl l ts

def parseBinRest (d : Dialect) (fuel : Nat) (lvl : Nat) (l : E) (ts : List Token) : Except Err (E × List Token) :=
  match fuel with
  | 0 => .error "#if: limit exceeded"
  | fuel + 1 =>
    match ts with
    | t :: ts' =>
      match opAt lvl t with
      | some o => do
        let (r, ts'') ← parseBin d fuel (lvl + 1) ts'
        parseBinRest d fuel lvl (.bin o l r) ts''
      | none => pure (l, ts)
    | [] => pure (l, ts)

def parseUnary (d : Dialect) (fuel : Nat) (ts : List Token) : Except Err (E × List Token) :=
  match fuel with
  | 0 => .error "#if: limit exceeded"
  | fuel + 1 =>
    match ts with
    | [] => .error "#if: expected an expression"
    | t :: ts' =>
      let o := norm t.text
      if t.kind == .punct && ["!", "~", "+", "-"].contains o then do
        let (e, r) ← parseUnary d fuel ts'
        pure (.un o e, r)
      else if t.isPunct "(" then do
        let (e, r) ← parseCond d fuel ts'
        match r with
        | cl :: r' => if cl.isPunct ")" then pure (e, r') else .error "#if: expected ')'"
        | [] => .error "#if: expected ')'"
      else if t.kind == .number then do
        let v ← intLit d t.text
        pure (.lit v, ts')
      else if t.kind == .charLit then do
        let v ← charLit d t.text
        pure (.lit v, ts')
      else .error s!"#if: unexpected token '{t.text}'"
end

/-- [cpp.cond]/1: `defined X` and `defined(X)`, evaluated before macro replacement. -/
def replaceDefined (env : Env) : List Token → List Token → Except Err (List Token)
  | [], acc => .ok acc.reverse
  | t :: rest, acc =>
    let one (name : Token) : Token :=
      { t with kind := .number, text := if env.isDefined name.text then "1" else "0", hide := [] }
    if t.isIdent "defined" then
      match rest with
      | n :: rest' =>
        if n.kind == .ident then replaceDefined env rest' (one n :: acc)
        else if n.isPunct "(" then
          match rest' with
          | n' :: cl :: rest'' =>
            if n'.kind == .ident && cl.isPunct ")" then replaceDefined env rest'' (one n' :: acc)
            else .error "#if: malformed 'defined'"
          | _ => .error "#if: malformed 'defined'"
        else .error "#if: malformed 'defined'"
      | [] => .error "#if: malformed 'defined'"
    else replaceDefined env rest (t :: acc)

/-- [cpp.cond]/10: macro replacement of the controlling expression. A `defined`
produced by replacement is ill-formed, no diagnostic required; the strict reading
rejects it and the extension evaluates it. -/
def condTokens (env : Env) (limit : Nat) (ts : List Token) : Except Err (List Token) := do
  let ts ← replaceDefined env ts []
  let ts ← expand { env with protectDefined := env.dialect.definedAfterReplacement } limit ts []
  if env.dialect.definedAfterReplacement then replaceDefined env ts []
  else if ts.any (·.isIdent "defined") then .error "#if: 'defined' produced by macro replacement"
  else pure ts

/-- [cpp.cond]/12 and /13. -/
def condValue (d : Dialect) (ts : List Token) : Except Err Bool := do
  let ts := ts.map fun t =>
    if t.kind == .ident then
      { t with kind := .number, text := if t.text == "true" then "1" else "0" }
    else t
  let (e, rest) ← parseCond d (16 * (ts.length + 2)) ts
  if !rest.isEmpty then .error "#if: unexpected tokens after the expression"
  else do
    let v ← eval d.overflowWraps e
    pure (v.v != 0)

end Cxx.PP
