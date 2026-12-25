import Cxx.PP.Token
/-! Translation phases 1 to 3. [lex.phases]/1, [lex.pptoken], [lex.ppnumber], [lex.operators] -/
namespace Cxx.PP

/-- Phase 1: every CR LF pair and every lone CR becomes one new-line. -/
def phase1 : List Char → List Char → List Char
  | '\r' :: '\n' :: cs, acc => phase1 cs ('\n' :: acc)
  | '\r' :: cs, acc => phase1 cs ('\n' :: acc)
  | c :: cs, acc => phase1 cs (c :: acc)
  | [], acc => acc.reverse

def isHSpace (c : Char) : Bool := c == ' ' || c == '\t' || c == '\x0b' || c == '\x0c'

/-- A character after phase 2, with its physical line and the line splices deleted
immediately before it (kept because a raw string literal reverts them, [lex.pptoken]/5). -/
structure PChar where
  c : Char
  line : Nat
  pre : List Char := []

/-- If `cs` starts with whitespace other than new-line followed by a new-line: the
characters skipped (in reverse) and the rest. -/
def spliceTail : List Char → List Char → Option (List Char × List Char)
  | '\n' :: cs, acc => some ('\n' :: acc, cs)
  | c :: cs, acc => if isHSpace c then spliceTail cs (c :: acc) else none
  | [], _ => none

/-- Phase 2: delete each backslash that is followed by optional whitespace and a
new-line, together with that whitespace and new-line. -/
def phase2 (fuel : Nat) (cs : List Char) (line : Nat) (pre : List Char) (acc : List PChar) :
    List PChar :=
  match fuel with
  | 0 => acc.reverse
  | fuel + 1 =>
    match cs with
    | [] => acc.reverse
    | '\\' :: rest =>
      match spliceTail rest [] with
      | some (skipped, rest') => phase2 fuel rest' (line + 1) (pre ++ '\\' :: skipped.reverse) acc
      | none => phase2 fuel rest line [] ({ c := '\\', line := line, pre := pre } :: acc)
    | '\n' :: rest => phase2 fuel rest (line + 1) [] ({ c := '\n', line := line, pre := pre } :: acc)
    | c :: rest => phase2 fuel rest line [] ({ c := c, line := line, pre := pre } :: acc)

def isDigit (c : Char) : Bool := c.isDigit
/-- [lex.name]: non-ASCII characters are accepted as identifier characters.
Interpretation: the XID tables of [lex.name]/1 are not checked yet.
`dollar`: the dollar-in-identifier extension. -/
def isIdStart (dollar : Bool) (c : Char) : Bool :=
  c.isAlpha || c == '_' || c.toNat ≥ 0x80 || (dollar && c == '$')
def isIdCont (dollar : Bool) (c : Char) : Bool := isIdStart dollar c || c.isDigit

/-- Longest run of characters satisfying `p`. -/
def takeRun (p : Char → Bool) : List PChar → List Char → List Char × List PChar
  | q :: rest, acc => if p q.c then takeRun p rest (q.c :: acc) else (acc.reverse, q :: rest)
  | [], acc => (acc.reverse, [])

/-- [lex.operators], longest first. -/
def puncts : List String :=
  ["%:%:", "<=>", "->*", "...", "<<=", ">>=",
   "##", "%:", "[:", ":]", "<%", "%>", "<:", ":>", "::", ".*", "->", "^^",
   "+=", "-=", "*=", "/=", "%=", "^=", "&=", "|=", "==", "!=", "<=", ">=",
   "&&", "||", "<<", ">>", "++", "--",
   "#", "{", "}", "[", "]", "(", ")", ";", ":", "?", ".", "~", "!", "+", "-",
   "*", "/", "%", "^", "&", "|", "=", "<", ">", ","]

/-- Alternative tokens spelled like identifiers. They are not identifiers ([lex.digraph]). -/
def altTokens : List String :=
  ["and", "or", "xor", "not", "bitand", "bitor", "compl", "and_eq", "or_eq", "xor_eq", "not_eq"]

/-- Match the literal characters `p` at the front of `cs`. -/
def matchLit : List Char → List PChar → Option (List PChar)
  | [], cs => some cs
  | _ :: _, [] => none
  | c :: p', q :: rest => if c == q.c then matchLit p' rest else none

def matchPunct (cs : List PChar) : Option (String × List PChar) :=
  puncts.findSome? fun p => (matchLit p.toList cs).map fun rest => (p, rest)

def headIs (cs : List PChar) (c : Char) : Bool :=
  match cs with
  | q :: _ => q.c == c
  | [] => false

/-- [lex.pptoken]/5, second and third bullets. -/
def punctAt (cs : List PChar) : Option (String × List PChar) :=
  match matchLit "<::".toList cs with
  | some after =>
    if headIs after ':' || headIs after '>' then matchPunct cs
    else (matchLit ['<'] cs).map fun r => ("<", r)
  | none =>
    let bracket := (matchLit ['['] cs).map fun r => ("[", r)
    match matchLit "[::".toList cs with
    | some after => if headIs after ':' then matchPunct cs else bracket
    | none =>
      match matchLit "[:>".toList cs with
      | some _ => bracket
      | none => matchPunct cs

/-- Body of a character or string literal up to the closing `q`. -/
def quoted (q : Char) : List PChar → List Char → Option (List Char × List PChar)
  | [], _ => none
  | p :: rest, acc =>
    if p.c == '\n' then none
    else if p.c == '\\' then
      match rest with
      | e :: rest' => if e.c == '\n' then none else quoted q rest' (e.c :: '\\' :: acc)
      | [] => none
    else if p.c == q then some ((p.c :: acc).reverse, rest)
    else quoted q rest (p.c :: acc)

/-- Next character with line splices reverted: the deleted characters come back first. -/
def uncons : List PChar → Option (Char × List PChar)
  | [] => none
  | p :: rest =>
    match p.pre with
    | c :: more => some (c, { p with pre := more } :: rest)
    | [] => some (p.c, rest)

def matchRaw (fuel : Nat) (pat : List Char) (cs : List PChar) : Option (List PChar) :=
  match fuel, pat with
  | _, [] => some cs
  | 0, _ => none
  | fuel + 1, c :: pat' =>
    match uncons cs with
    | some (d, rest) => if c == d then matchRaw fuel pat' rest else none
    | none => none

/-- Raw string delimiter after `R"`, up to `(`. [lex.string] -/
def rawDelim (fuel : Nat) (cs : List PChar) (acc : List Char) : Option (List Char × List PChar) :=
  match fuel with
  | 0 => none
  | fuel + 1 =>
    match uncons cs with
    | some (c, rest) =>
      if c == '(' then some (acc.reverse, rest)
      else if c == ')' || c == '\\' || c == '"' || c == ' ' || c == '\n' || c == '\t' then none
      else rawDelim fuel rest (c :: acc)
    | none => none

def rawBody (close : List Char) (fuel : Nat) (cs : List PChar) (acc : List Char) :
    Option (List Char × List PChar) :=
  match fuel with
  | 0 => none
  | fuel + 1 =>
    match matchRaw (close.length + 1) close cs with
    | some rest => some (acc.reverse, rest)
    | none =>
      match uncons cs with
      | some (c, rest) => rawBody close fuel rest (c :: acc)
      | none => none

def strPrefixes : List String := ["u8", "u", "U", "L"]
def rawPrefixes : List String := ["u8R", "uR", "UR", "LR", "R"]

/-- Optional ud-suffix ([lex.ext]). -/
def udSuffix (dollar : Bool) (cs : List PChar) : List Char × List PChar :=
  match cs with
  | p :: _ => if isIdStart dollar p.c then takeRun (isIdCont dollar) cs [] else ([], cs)
  | [] => ([], [])

/-- [lex.ppnumber] continuation. -/
def ppNumberRest (dollar : Bool) (cs : List PChar) (acc : List Char) : List Char × List PChar :=
  match cs with
  | [] => (acc.reverse, [])
  | [p] =>
    if isIdCont dollar p.c || p.c == '.' then ((p.c :: acc).reverse, []) else (acc.reverse, [p])
  | p :: s :: rest' =>
    let c := p.c
    if (c == 'e' || c == 'E' || c == 'p' || c == 'P') && (s.c == '+' || s.c == '-') then
      ppNumberRest dollar rest' (s.c :: c :: acc)
    else if isIdCont dollar c || c == '.' then ppNumberRest dollar (s :: rest') (c :: acc)
    else if c == '\'' && isIdCont dollar s.c then ppNumberRest dollar (s :: rest') (c :: acc)
    else (acc.reverse, p :: s :: rest')
termination_by cs.length

def skipLineComment : List PChar → List PChar
  | p :: rest => if p.c == '\n' then p :: rest else skipLineComment rest
  | [] => []

def skipBlockComment : List PChar → Option (List PChar)
  | p :: q :: rest => if p.c == '*' && q.c == '/' then some rest else skipBlockComment (q :: rest)
  | _ => none

/-- Where a header-name may be formed ([lex.pptoken]/5, last bullet). -/
inductive HState where
  | lineStart | afterHash | headerOK | none
  deriving BEq

def headerName (close : Char) : List PChar → List Char → Option (List Char × List PChar)
  | [], _ => none
  | p :: rest, acc =>
    if p.c == '\n' then none
    else if p.c == close then some ((p.c :: acc).reverse, rest)
    else headerName close rest (p.c :: acc)

structure LexState where
  ws : Bool := false
  nl : Bool := true
  hs : HState := .lineStart
  prevHasInclude : Nat := 0   -- 1 after `__has_include`, 2 after its `(`

def nextH (st : LexState) (t : Token) : HState × Nat :=
  let hs :=
    if st.hs == .lineStart && t.isHash then HState.afterHash
    else if st.hs == .afterHash &&
        (t.isIdent "include" || t.isIdent "embed" || t.isIdent "include_next") then .headerOK
    else .none
  let hi :=
    if t.isIdent "__has_include" || t.isIdent "__has_embed" || t.isIdent "__has_include_next" then 1
    else if st.prevHasInclude == 1 && t.isPunct "(" then 2 else 0
  (hs, hi)

/-- Phase 3: decompose into preprocessing tokens. Comments and whitespace become flags. -/
def lexAll (d : Dialect) (fuel : Nat) (cs : List PChar) (st : LexState) (acc : List Token) :
    Except Err (List Token) :=
  match fuel with
  | 0 => .error "lexer: limit exceeded"
  | fuel + 1 =>
    match cs with
    | [] => .ok acc.reverse
    | p :: rest =>
      let c := p.c
      let emit (k : Kind) (text : List Char) (rest : List PChar) : Except Err (List Token) :=
        let t : Token := { kind := k, text := String.ofList text, ws := st.ws, nl := st.nl, line := p.line }
        let (hs, hi) := nextH st t
        lexAll d fuel rest { ws := false, nl := false, hs := hs, prevHasInclude := hi } (t :: acc)
      if c == '\n' then lexAll d fuel rest { ws := false, nl := true, hs := .lineStart } acc
      else if isHSpace c then lexAll d fuel rest { st with ws := true } acc
      else if c == '/' && headIs rest '/' then
        -- [lex.comment]
        lexAll d fuel (skipLineComment rest) { st with ws := true } acc
      else if c == '/' && headIs rest '*' then
        match skipBlockComment (rest.drop 1) with
        | some r => lexAll d fuel r { st with ws := true } acc
        | none => .error s!"line {p.line}: unterminated comment"
      else if (st.hs == .headerOK || st.prevHasInclude == 2) && (c == '<' || c == '"') then
        match headerName (if c == '<' then '>' else '"') rest [c] with
        | some (h, r) => emit .headerName h r
        | none => .error s!"line {p.line}: unterminated header name"
      else if isIdStart d.dollarInIdentifier c then
        let (id, r) := takeRun (isIdCont d.dollarInIdentifier) cs []
        let ids := String.ofList id
        if headIs r '"' && rawPrefixes.contains ids then
          match rawDelim 18 (r.drop 1) [] with
          | some (dl, body) =>
            match rawBody (')' :: dl ++ ['"']) fuel body [] with
            | some (b, r') =>
              let (suf, r'') := udSuffix d.dollarInIdentifier r'
              emit .strLit (id ++ ['"'] ++ dl ++ ['('] ++ b ++ [')'] ++ dl ++ ['"'] ++ suf) r''
            | none => .error s!"line {p.line}: unterminated raw string"
          | none => .error s!"line {p.line}: invalid raw string delimiter"
        else if headIs r '"' && strPrefixes.contains ids then
          match quoted '"' (r.drop 1) [] with
          | some (b, r') =>
            let (suf, r'') := udSuffix d.dollarInIdentifier r'
            emit .strLit (id ++ ['"'] ++ b ++ suf) r''
          | none => .error s!"line {p.line}: unterminated string literal"
        else if headIs r '\'' && strPrefixes.contains ids then
          match quoted '\'' (r.drop 1) [] with
          | some (b, r') =>
            let (suf, r'') := udSuffix d.dollarInIdentifier r'
            emit .charLit (id ++ ['\''] ++ b ++ suf) r''
          | none => emit .ident id r
        else emit (if altTokens.contains ids then .punct else .ident) id r
      else if isDigit c || (c == '.' && (match rest with | d :: _ => isDigit d.c | [] => false)) then
        let (n, r) := ppNumberRest d.dollarInIdentifier rest [c]
        emit .number n r
      else if c == '"' then
        match quoted '"' rest [] with
        | some (b, r) =>
          let (suf, r') := udSuffix d.dollarInIdentifier r
          emit .strLit (['"'] ++ b ++ suf) r'
        | none =>
          -- [lex.pptoken]/1
          if d.loneQuote then emit .other [c] rest
          else .error s!"line {p.line}: unmatched {c}"
      else if c == '\'' then
        match quoted '\'' rest [] with
        | some (b, r) =>
          let (suf, r') := udSuffix d.dollarInIdentifier r
          emit .charLit (['\''] ++ b ++ suf) r'
        | none =>
          if d.loneQuote then emit .other [c] rest
          else .error s!"line {p.line}: unmatched {c}"
      else
        match punctAt cs with
        | some (s, r) => emit .punct s.toList r
        | none => emit .other [c] rest

/-- Phases 1 to 3 of one source file. -/
def lex (d : Dialect) (src : String) : Except Err (List Token) :=
  let cs := phase1 src.toList []
  let cs := match cs with | '﻿' :: r => r | _ => cs
  let ps := phase2 (cs.length + 1) cs 1 [] []
  lexAll d (ps.length + 1) ps {} []

end Cxx.PP
