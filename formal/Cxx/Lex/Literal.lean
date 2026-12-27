import Cxx.Dialect
import Cxx.Target
/-! Literals: their kinds, types and values. [lex.icon], [lex.ccon], [lex.fcon], [lex.string], [lex.ext] -/
namespace Cxx.Lex

abbrev Err := String

def digitVal (c : Char) : Option Nat :=
  if c.isDigit then some (c.toNat - '0'.toNat)
  else if 'a' ≤ c && c ≤ 'f' then some (c.toNat - 'a'.toNat + 10)
  else if 'A' ≤ c && c ≤ 'F' then some (c.toNat - 'A'.toNat + 10)
  else none

def isDigitIn (base : Nat) (c : Char) : Bool :=
  match digitVal c with
  | some d => d < base
  | none => false

/-- A digit sequence in `base` with optional single quotes between digits. Returns the
value, the number of digits and the rest. -/
def digitsGo (base : Nat) : List Char → Nat → Nat → Nat × Nat × List Char
  | [], acc, n => (acc, n, [])
  | c :: cs, acc, n =>
    match digitVal c with
    | some d => if d < base then digitsGo base cs (acc * base + d) (n + 1) else (acc, n, c :: cs)
    | none =>
      if c == '\'' && n > 0 && (match cs with | c2 :: _ => isDigitIn base c2 | [] => false) then
        digitsGo base cs acc n
      else (acc, n, c :: cs)

def digitSeq (base : Nat) (cs : List Char) : Option (Nat × Nat × List Char) :=
  let (v, n, rest) := digitsGo base cs 0 0
  if n == 0 then none else some (v, n, rest)

def isIdStart (c : Char) : Bool := c.isAlpha || c == '_' || c.toNat ≥ 0x80
def isIdCont (c : Char) : Bool := isIdStart c || c.isDigit

/-- [lex.ext]: a ud-suffix is an identifier. -/
def isUdSuffix (cs : List Char) : Bool :=
  match cs with
  | c :: rest => isIdStart c && rest.all isIdCont
  | [] => false

/-! ### Integer literals, [lex.icon] -/

inductive SizeSuffix where
  | none | l | ll | z
  deriving BEq

/-- integer-suffix: (unsigned, size). -/
def intSuffix (s : String) : Option (Bool × SizeSuffix) :=
  let size (r : String) : Option SizeSuffix :=
    match r with
    | "" => some .none | "l" | "L" => some .l | "ll" | "LL" => some .ll | "z" | "Z" => some .z
    | _ => Option.none
  match s.toList with
  | 'u' :: r | 'U' :: r => (size (String.ofList r)).map fun sz => (true, sz)
  | cs =>
    match cs.getLast? with
    | some 'u' | some 'U' =>
      match size (String.ofList cs.dropLast) with
      | some .none => Option.none          -- a lone `u` was handled above
      | some sz => some (true, sz)
      | Option.none => Option.none
    | _ => (size s).map fun sz => (false, sz)

/-- The candidate types of [lex.icon]/3, in order. -/
def intTypes (t : Target) (decimal unsigned : Bool) (size : SizeSuffix) : List IntType :=
  match unsigned, size with
  | false, .none => if decimal then [.int, .long, .llong] else [.int, .uint, .long, .ulong, .llong, .ullong]
  | true, .none => [.uint, .ulong, .ullong]
  | false, .l => if decimal then [.long, .llong] else [.long, .ulong, .llong, .ullong]
  | true, .l => [.ulong, .ullong]
  | false, .ll => if decimal then [.llong] else [.llong, .ullong]
  | true, .ll => [.ullong]
  | false, .z => if decimal then [t.sizeT.toSigned] else [t.sizeT.toSigned, t.sizeT]
  | true, .z => [t.sizeT]

/-- The digits of an integer-literal: (value, is decimal, rest). -/
def intDigits (d : Dialect) (cs : List Char) : Option (Nat × Bool × List Char) :=
  let pre (base : Nat) (r : List Char) := (digitSeq base r).map fun (v, _, rest) => (v, false, rest)
  match cs with
  | '0' :: 'x' :: r | '0' :: 'X' :: r => pre 16 r
  | '0' :: 'b' :: r | '0' :: 'B' :: r => pre 2 r
  | '0' :: 'o' :: r | '0' :: 'O' :: r => if d.noOctalPrefix then none else pre 8 r
  | '0' :: r =>
    -- unprefixed-octal-literal: `0`, or `0` with an optional quote and octal digits
    let r' := match r with | '\'' :: r2 => r2 | _ => r
    match digitSeq 8 r' with
    | some (v, _, rest) => some (v, false, rest)
    | none => some (0, false, r)
  | c :: _ => if c.isDigit then (digitSeq 10 cs).map fun (v, _, rest) => (v, true, rest) else none
  | [] => none

structure IntLit where
  value : Nat
  type : IntType
  /-- Spelled `0`: the terminal of a pure-specifier ([class.mem.general]/1). -/
  zero : Bool := false

/-- An integer-literal with a standard suffix. -/
def integerLiteral (t : Target) (d : Dialect) (text : String) : Option (Except Err IntLit) :=
  match intDigits d text.toList with
  | none => none
  | some (v, decimal, rest) =>
    match intSuffix (String.ofList rest) with
    | none => none
    | some (unsigned, size) =>
      -- extension: a value of 2^64 or more is reduced modulo 2^64
      let v := if d.integerTruncates then v % 2 ^ 64 else v
      if d.sizeSuffixSigned && size == .z && !unsigned && t.fits t.sizeT v then
        -- nonconforming: the signed type is kept and the value wraps
        some (.ok { value := v, type := t.sizeT.toSigned })
      else
      match (intTypes t decimal unsigned size).find? (t.fits · v) with
      | some ty => some (.ok { value := v, type := ty, zero := text == "0" })
      | none =>
        let plain := decimal && !unsigned && size != .z
        if d.decimalAsInt128 && plain && t.fits .int128 v then
          -- [lex.icon]/4: a signed extended integer type
          some (.ok { value := v, type := .int128 })
        else if d.decimalAsUnsigned && plain && t.fits .ullong v then
          -- extension: a decimal literal too large for every signed type becomes unsigned
          some (.ok { value := v, type := .ullong })
        else some (.error s!"integer literal '{text}' fits none of its types")   -- [lex.icon]/4

/-! ### Floating-point literals, [lex.fcon] -/

inductive FloatKind where
  | float | double | longDouble
  deriving BEq, Repr

structure FloatLit where
  kind : FloatKind
  /-- The scaled value, exactly, as `num / den`. -/
  num : Nat
  den : Nat

def floatSuffix (s : String) : Option FloatKind :=
  match s with
  | "" => some .double | "f" | "F" => some .float | "l" | "L" => some .longDouble
  | _ => none

def expPart (marker : Char → Bool) (cs : List Char) : Option (Int × List Char) :=
  match cs with
  | m :: r =>
    if marker m then
      let (neg, r) := match r with
        | '+' :: r2 => (false, r2) | '-' :: r2 => (true, r2) | _ => (false, r)
      (digitSeq 10 r).map fun (v, _, rest) => ((if neg then -(Int.ofNat v) else Int.ofNat v), rest)
    else none
  | [] => none

/-- The significand and exponent of a floating-point-literal: mantissa digits `m` with
`frac` digits after the period, exponent `e`, in base 10 or 16. Returns the exact value
as a fraction and the rest. -/
def floatValue (cs : List Char) : Option (Nat × Nat × List Char) :=
  let (hex, body) : Bool × List Char :=
    match cs with
    | '0' :: 'x' :: r | '0' :: 'X' :: r => (true, r)
    | _ => (false, cs)
  let base := if hex then 16 else 10
  let (ip, ni, r1) := digitsGo base body 0 0
  let (hasDot, fp, nf, r2) : Bool × Nat × Nat × List Char :=
    match r1 with
    | '.' :: r => let (v, n, rest) := digitsGo base r 0 0; (true, v, n, rest)
    | _ => (false, 0, 0, r1)
  if ni == 0 && nf == 0 then none
  else
    let mant := ip * base ^ nf + fp
    let ex := expPart (fun c => if hex then c == 'p' || c == 'P' else c == 'e' || c == 'E') r2
    match ex with
    | none =>
      -- a decimal literal needs a period or an exponent; a hexadecimal one needs the exponent
      if hex || !hasDot then none else some (mant, base ^ nf, r2)
    | some (e, rest) =>
      let scale : Nat := if hex then 2 else 10
      let fracDen : Nat := (if hex then 16 else 10) ^ nf
      if e ≥ 0 then some (mant * scale ^ e.toNat, fracDen, rest)
      else some (mant, fracDen * scale ^ (-e).toNat, rest)

def floatLiteral (text : String) : Option FloatLit :=
  match floatValue text.toList with
  | none => none
  | some (num, den, rest) => (floatSuffix (String.ofList rest)).map fun k => { kind := k, num := num, den := den }

/-- Whether `num / den ≥ 2^l`. -/
def geScaled (num den : Nat) (l : Int) : Bool :=
  if l ≥ 0 then num ≥ den * 2 ^ l.toNat else num * 2 ^ (-l).toNat ≥ den

/-- Round `num / den` to the nearest value of the format, ties to even (the
implementation-defined choice of [lex.fcon]/4). Returns the significand `q` and the
exponent of its unit in the last place, or `none` if the value is out of range. -/
def roundFloat (f : FloatFormat) (num den : Nat) : Option (Nat × Int) :=
  if num == 0 then some (0, 0)
  else
    let p := f.precision
    let emin : Int := 1 - Int.ofNat f.emax
    let l0 : Int := Int.ofNat num.log2 - Int.ofNat den.log2
    let e2 : Int := if geScaled num den l0 then l0 else l0 - 1      -- floor(log2(num/den))
    let ulp : Int := max (e2 - (Int.ofNat p - 1)) (emin - (Int.ofNat p - 1))
    -- q = num / (den * 2^ulp), rounded to nearest, ties to even
    let (n, dn) : Nat × Nat := if ulp ≥ 0 then (num, den * 2 ^ ulp.toNat) else (num * 2 ^ (-ulp).toNat, den)
    let q := n / dn
    let r := n % dn
    let q := if 2 * r > dn || (2 * r == dn && q % 2 == 1) then q + 1 else q
    let (q, ulp) := if q == 2 ^ p then (2 ^ (p - 1), ulp + 1) else (q, ulp)
    if q ≥ 2 ^ (p - 1) && ulp + (Int.ofNat p - 1) > Int.ofNat f.emax then none else some (q, ulp)

/-- The bit pattern of a non-negative value in a binary interchange format. -/
def floatBits (f : FloatFormat) (q : Nat) (ulp : Int) : Nat :=
  let p := f.precision
  if q < 2 ^ (p - 1) then q                                       -- zero or subnormal
  else
    let biased := (ulp + (Int.ofNat p - 1) + Int.ofNat f.emax).toNat
    biased * 2 ^ (p - 1) + (q - 2 ^ (p - 1))

/-! ### Characters in character and string literals, [lex.ccon], [lex.string] -/

inductive Elem where
  /-- A character of the translation character set. -/
  | char : Nat → Elem
  /-- A numeric-escape-sequence: one code unit with this value. -/
  | numeric : Nat → Elem
  /-- A conditional-escape-sequence, as the character the implementation gives it. -/
  | conditional : Nat → Elem

def simpleEscape (c : Char) : Option Nat :=
  match c with
  | '\'' => some 0x27 | '"' => some 0x22 | '?' => some 0x3f | '\\' => some 0x5c
  | 'a' => some 7 | 'b' => some 8 | 'f' => some 12 | 'n' => some 10 | 'r' => some 13
  | 't' => some 9 | 'v' => some 11
  | _ => none

/-- Digits inside braces, as in `\x{...}`. -/
def braced (base : Nat) (cs : List Char) : Option (Nat × List Char) :=
  match cs with
  | '{' :: r =>
    let ds := r.takeWhile (isDigitIn base)
    match r.drop ds.length with
    | '}' :: rest => if ds.isEmpty then none else some (ds.foldl (fun a c => a * base + (digitVal c).getD 0) 0, rest)
    | _ => none
  | _ => none

def hexN (n : Nat) (cs : List Char) : Option (Nat × List Char) :=
  let ds := cs.take n
  if ds.length == n && ds.all (isDigitIn 16) then
    some (ds.foldl (fun a c => a * 16 + (digitVal c).getD 0) 0, cs.drop n)
  else none

/-- [lex.universal.char]/2: a Unicode scalar value. -/
def isScalar (v : Nat) : Bool := v ≤ 0x10FFFF && !(0xD800 ≤ v && v ≤ 0xDFFF)

/-- One escape sequence, after its backslash. -/
def escape (d : Dialect) (cs : List Char) : Except Err (Elem × List Char) :=
  let ucn (r : Option (Nat × List Char)) : Except Err (Elem × List Char) :=
    match r with
    | some (v, rest) =>
      if isScalar v then .ok (.char v, rest)
      else .error "universal-character-name is not a Unicode scalar value"
    | none => .error "malformed universal-character-name"
  match cs with
  | [] => .error "incomplete escape sequence"
  | c :: r =>
    match simpleEscape c with
    | some v => .ok (.char v, r)
    | none =>
      if isDigitIn 8 c then
        -- octal-escape-sequence: one to three digits
        let ds := (c :: r).take 3 |>.takeWhile (isDigitIn 8)
        .ok (.numeric (ds.foldl (fun a ch => a * 8 + (digitVal ch).getD 0) 0), (c :: r).drop ds.length)
      else if c == 'o' then
        match braced 8 r with
        | some (v, rest) => .ok (.numeric v, rest)
        | none => .error "malformed octal escape sequence"
      else if c == 'x' then
        match r with
        | '{' :: _ =>
          match braced 16 r with
          | some (v, rest) => .ok (.numeric v, rest)
          | none => .error "malformed hexadecimal escape sequence"
        | _ =>
          let ds := r.takeWhile (isDigitIn 16)
          if ds.isEmpty then .error "malformed hexadecimal escape sequence"
          else .ok (.numeric (ds.foldl (fun a ch => a * 16 + (digitVal ch).getD 0) 0), r.drop ds.length)
      else if c == 'u' then
        match r with
        | '{' :: _ => ucn (braced 16 r)
        | _ => ucn (hexN 4 r)
      else if c == 'U' then ucn (hexN 8 r)
      else if c == 'N' then .error "named universal characters are not in the reference yet"
      else if d.unknownEscape then
        -- conditional-escape-sequence: conditionally-supported, implementation-defined value
        if d.escapeE && c == 'e' then .ok (.conditional 27, r) else .ok (.conditional c.toNat, r)
      else .error s!"unknown escape sequence '\\{c}'"

/-- The c-chars or s-chars of a literal body. -/
def elems (d : Dialect) (fuel : Nat) (cs : List Char) (acc : List Elem) : Except Err (List Elem) :=
  match fuel with
  | 0 => .error "literal too long"
  | fuel + 1 =>
    match cs with
    | [] => .ok acc.reverse
    | '\\' :: r => do
      let (e, rest) ← escape d r
      elems d fuel rest (e :: acc)
    | c :: r => elems d fuel r (.char c.toNat :: acc)

inductive Encoding where
  | utf8 | utf16 | utf32
  deriving BEq

def encode (enc : Encoding) (cp : Nat) : List Nat :=
  match enc with
  | .utf32 => [cp]
  | .utf16 =>
    if cp < 0x10000 then [cp]
    else let v := cp - 0x10000; [0xD800 + v / 0x400, 0xDC00 + v % 0x400]
  | .utf8 =>
    if cp < 0x80 then [cp]
    else if cp < 0x800 then [0xC0 + cp / 0x40, 0x80 + cp % 0x40]
    else if cp < 0x10000 then [0xE0 + cp / 0x1000, 0x80 + cp / 0x40 % 0x40, 0x80 + cp % 0x40]
    else [0xF0 + cp / 0x40000, 0x80 + cp / 0x1000 % 0x40, 0x80 + cp / 0x40 % 0x40, 0x80 + cp % 0x40]

/-- The kinds of [lex.ccon]/2 and [lex.string]/1. Policy: the ordinary literal encoding
is UTF-8 and the wide literal encoding is UTF-32. -/
inductive CharKind where
  | ordinary | wide | utf8 | utf16 | utf32
  deriving BEq, Repr

def CharKind.ofPrefix : String → Option CharKind
  | "" => some .ordinary | "L" => some .wide | "u8" => some .utf8 | "u" => some .utf16
  | "U" => some .utf32 | _ => none

def CharKind.encoding : CharKind → Encoding
  | .ordinary | .utf8 => .utf8
  | .utf16 => .utf16
  | .wide | .utf32 => .utf32

def CharKind.typeName : CharKind → String
  | .ordinary => "char" | .wide => "wchar_t" | .utf8 => "char8_t" | .utf16 => "char16_t"
  | .utf32 => "char32_t"

/-- Width and signedness of the code unit type. -/
def CharKind.unit (t : Target) : CharKind → Nat × Bool
  | .ordinary => (8, t.charSigned)
  | .wide => (t.wcharBits, t.wcharSigned)
  | .utf8 => (8, false)
  | .utf16 => (16, false)
  | .utf32 => (32, false)

/-- The code unit a numeric escape contributes ([lex.ccon]/3.2, [lex.string]/10.2), as a
bit pattern, or an error if it is out of range. -/
def numericUnit (t : Target) (d : Dialect) (k : CharKind) (v : Nat) : Except Err Nat :=
  let (bits, signed) := k.unit t
  let maxT := if signed then 2 ^ (bits - 1) else 2 ^ bits
  if v < maxT then .ok v
  else if (k == .ordinary || k == .wide) && v < 2 ^ bits then .ok v
  else if d.escapeOutOfRange then .ok (v % 2 ^ bits)     -- extension
  else .error "escape sequence out of range"

/-- The signed value of a code unit bit pattern. -/
def unitValue (t : Target) (k : CharKind) (u : Nat) : Int :=
  let (bits, signed) := k.unit t
  if signed && u ≥ 2 ^ (bits - 1) then Int.ofNat u - Int.ofNat (2 ^ bits) else Int.ofNat u

/-- Split a character or string literal token into prefix, body and ud-suffix. -/
def splitQuoted (q : Char) (text : String) : Option (String × Bool × List Char × String) :=
  let cs := text.toList
  let pre := cs.takeWhile (· != q)
  let afterQ := (cs.dropWhile (· != q)).drop 1
  let (raw, pre) := if q == '"' && pre.getLast? == some 'R' then (true, pre.dropLast) else (false, pre)
  if raw then
    -- R"delim( ... )delim"
    let delim := afterQ.takeWhile (· != '(')
    let rest := (afterQ.dropWhile (· != '(')).drop 1
    let close := ')' :: delim ++ ['"']
    let rec find (fuel : Nat) (cs acc : List Char) : Option (List Char × List Char) :=
      match fuel, cs with
      | fuel + 1, c :: r => if close.isPrefixOf cs then some (acc.reverse, cs.drop close.length) else find fuel r (c :: acc)
      | _, _ => none
    (find (rest.length + 1) rest []).map fun (body, suffix) => (String.ofList pre, true, body, String.ofList suffix)
  else
    let rec scan (fuel : Nat) (cs acc : List Char) : Option (List Char × List Char) :=
      match fuel, cs with
      | fuel + 1, '\\' :: c :: r => scan fuel r (c :: '\\' :: acc)
      | fuel + 1, c :: r => if c == q then some (acc.reverse, r) else scan fuel r (c :: acc)
      | _, _ => none
    (scan (afterQ.length + 1) afterQ []).map fun (body, suffix) => (String.ofList pre, false, body, String.ofList suffix)

structure CharLit where
  /-- `none` for a multicharacter literal, whose type is `int`. -/
  kind : Option CharKind
  value : Int

/-- [lex.ccon]. Returns the literal and its ud-suffix (empty if none). -/
def charLiteral (t : Target) (d : Dialect) (text : String) : Except Err (CharLit × String) := do
  let some (pre, _, body, suffix) := splitQuoted '\'' text | .error s!"malformed character literal {text}"
  let some kind := CharKind.ofPrefix pre | .error s!"malformed character literal {text}"
  if suffix != "" && !isUdSuffix suffix.toList then .error s!"malformed character literal {text}"
  let es ← elems d (body.length + 1) body []
  match es with
  | [] => .error "empty character literal"
  | [.char c] | [.conditional c] =>
    -- [lex.ccon]/3.1: the code unit value, if the character is a single code unit
    match encode kind.encoding c with
    | [u] => pure ({ kind := some kind, value := unitValue t kind u }, suffix)
    | _ => .error s!"character literal {text} is not a single code unit"
  | [.numeric v] => do
    let u ← numericUnit t d kind v
    pure ({ kind := some kind, value := unitValue t kind u }, suffix)
  | _ =>
    -- [lex.ccon]/1: multicharacter literals are conditionally-supported, type int,
    -- implementation-defined value; no encoding-prefix
    if kind != .ordinary then .error "a multicharacter literal cannot have an encoding prefix"
    else if !d.multicharLiteral then .error "multicharacter literals are not supported"
    else do
      let units ← es.mapM fun e =>
        match e with
        | .char c | .conditional c => if c < 0x80 then pure c else .error "multicharacter literal with a non-encodable character"
        | .numeric v => numericUnit t d .ordinary v
      let v := units.foldl (fun a u => a * 256 + u) 0
      let v := v % 2 ^ t.intBits
      pure ({ kind := none, value := if v ≥ 2 ^ (t.intBits - 1) then Int.ofNat v - Int.ofNat (2 ^ t.intBits) else Int.ofNat v }, suffix)

structure StrLit where
  kind : CharKind
  /-- Code units as bit patterns, with the terminating null. -/
  units : List Nat
  /-- It contains a numeric-escape-sequence or a conditional-escape-sequence, which an unevaluated-string does
  not ([lex.string.uneval]/2). -/
  escapes : Bool := false

/-- Phase 5 and [lex.string]/7 to /10: concatenate adjacent string-literals and evaluate
them. Returns the literal and the common ud-suffix (empty if none). -/
def stringLiteral (t : Target) (d : Dialect) (texts : List String) : Except Err (StrLit × String) := do
  let parts ← texts.mapM fun text =>
    match splitQuoted '"' text with
    | some p => pure p
    | none => .error s!"malformed string literal {text}"
  -- [lex.string]/7: at most one unique encoding-prefix
  let prefixes := (parts.map (·.1)).filter (· != "") |>.eraseDups
  let pre ← match prefixes with
    | [] => pure ""
    | [p] => pure p
    | _ => .error "adjacent string literals with different encoding prefixes"
  let some kind := CharKind.ofPrefix pre | .error "malformed string literal"
  -- [lex.ext]/8: all ud-suffixes are the same
  let suffixes := (parts.map (·.2.2.2)).filter (· != "") |>.eraseDups
  let suffix ← match suffixes with
    | [] => pure ""
    | [s] => if isUdSuffix s.toList then pure s else .error "malformed string literal"
    | _ => .error "adjacent string literals with different ud-suffixes"
  let units ← parts.mapM fun (_, raw, body, _) => do
    let es ← if raw then pure (body.map fun c => Elem.char c.toNat) else elems d (body.length + 1) body []
    let us ← es.mapM fun e =>
      match e with
      | .char c | .conditional c => pure (encode kind.encoding c)
      | .numeric v => (numericUnit t d kind v).map fun u => [u]
    pure (us.flatten, es.any fun | .char _ => false | _ => true)
  pure ({ kind := kind, units := (units.map (·.1)).flatten ++ [0], escapes := units.any (·.2) }, suffix)

end Cxx.Lex
