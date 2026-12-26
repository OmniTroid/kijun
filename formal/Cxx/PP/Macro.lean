import Cxx.PP.Lex
import Std.Data.HashMap
/-! Macro replacement. [cpp.replace], [cpp.subst], [cpp.stringize], [cpp.concat], [cpp.rescan] -/
namespace Cxx.PP

structure Macro where
  funLike : Bool
  params : List String
  variadic : Bool
  body : List Token
  vaName : String := "__VA_ARGS__"   -- extension: GNU named variable arguments

abbrev Macros := Std.HashMap String Macro

/-- What macro replacement depends on. Feature-test answers are inputs
(DESIGN.md, component 2). -/
structure Env where
  dialect : Dialect := Dialect.standard
  macros : Macros := {}
  file : String := ""
  answers : Std.HashMap String String := {}
  absent : List String := []     -- built-in names this configuration does not have
  protectDefined : Bool := false -- in `#if`: do not replace the operand of `defined`

/-- Whether `name` is a function-like query answered from the input table:
`__has_cpp_attribute` ([cpp.cond]/5) and the dialect's own. -/
def Env.isFeature (env : Env) (name : String) : Bool :=
  (name == "__has_cpp_attribute" || env.dialect.queries.contains name) && !env.absent.contains name

/-- Names that are defined without a `#define`. -/
def Env.isBuiltin (env : Env) (name : String) : Bool :=
  (env.isFeature name || ["__has_include", "__has_embed", "__FILE__", "__LINE__"].contains name ||
    (env.dialect.includeNext && name == "__has_include_next")) && !env.absent.contains name

def Env.isDefined (env : Env) (name : String) : Bool :=
  env.macros.contains name || env.isBuiltin name

def union (a b : List String) : List String := a ++ b.filter (fun x => !a.contains x)
def inter (a b : List String) : List String := a.filter (fun x => b.contains x)

/-- Add `hs` to the hide set of every token (Prosser's `hsadd`). -/
def hsadd (hs : List String) (ts : List Token) : List Token :=
  ts.map fun t => { t with hide := union t.hide hs }

def noPlacemarkers (ts : List Token) : List Token := ts.filter (·.kind != .placemarker)

/-- Inside an argument, new-line is ordinary whitespace ([cpp.replace.general]/13). -/
def flatten (ts : List Token) : List Token :=
  ts.map fun t => { t with ws := t.ws || t.nl, nl := false }

def setLead (ws nl : Bool) (line : Nat) : List Token → List Token
  | t :: ts => { t with ws := ws, nl := nl, line := line } :: ts
  | [] => []

/-- [cpp.stringize]/2: spelling of one token inside the string literal. -/
def spell (t : Token) : String :=
  if t.kind == .strLit || t.kind == .charLit || t.kind == .headerName then
    String.ofList (t.text.toList.flatMap fun c =>
      if c == '"' || c == '\\' then ['\\', c] else if c == '\n' then ['\\', 'n'] else [c])
  else t.text

/-- [cpp.stringize]/2. -/
def stringize (ts : List Token) : Token :=
  let body := match noPlacemarkers ts with
    | [] => ""
    | t :: rest => rest.foldl (fun s u => s ++ (if u.ws || u.nl then " " else "") ++ spell u) (spell t)
  { kind := .strLit, text := "\"" ++ body ++ "\"" }

/-- [cpp.concat]/3. The hide set of the result is the intersection (Prosser's `glue`). -/
def paste (d : Dialect) (a b : Token) : Except Err Token :=
  if a.kind == .placemarker then .ok { b with ws := a.ws, nl := a.nl }
  else if b.kind == .placemarker then .ok a
  else
    match lex d (a.text ++ b.text) with
    | .ok [t] => .ok { t with ws := a.ws, nl := a.nl, line := a.line, hide := inter a.hide b.hide }
    | _ => .error s!"line {a.line}: pasting '{a.text}' and '{b.text}' does not give a valid preprocessing token"

/-- Output of argument substitution: tokens, and `##` operators that came from the
replacement list itself (not from an argument). -/
inductive Item where
  | tok : Token → Item
  | pasteOp : Item

/-- [cpp.concat]/3, left to right. -/
def applyPastes (d : Dialect) : List Item → List Token → Except Err (List Token)
  | [], acc => .ok acc.reverse
  | .tok t :: rest, acc => applyPastes d rest (t :: acc)
  | .pasteOp :: .tok r :: rest, l :: acc => do
    let p ← paste d l r
    applyPastes d rest (p :: acc)
  | .pasteOp :: _, _ => .error "'##' at the edge of a replacement list"

def paramIndex (m : Macro) (t : Token) : Option Nat :=
  if t.kind != .ident then none
  else if m.variadic && t.text == m.vaName then some m.params.length
  else m.params.findIdx? (· == t.text)

/-- Tokens up to the `)` matching an already consumed `(`. -/
def balanced : List Token → Nat → List Token → Option (List Token × List Token)
  | [], _, _ => none
  | t :: rest, depth, acc =>
    if t.isPunct "(" then balanced rest (depth + 1) (t :: acc)
    else if t.isPunct ")" then
      match depth with
      | 0 => some (acc.reverse, rest)
      | d + 1 => balanced rest d (t :: acc)
    else balanced rest depth (t :: acc)

/-- Argument substitution, [cpp.subst]. `raw` are the arguments as written, `exp` the
completely macro-replaced arguments (an error there surfaces only if that form is used). -/
def substBody (d : Dialect) (m : Macro) (raw : List (List Token)) (exp : List (Except Err (List Token)))
    (fuel : Nat) (body : List Token) (prevPaste : Bool) (acc : List Item) :
    Except Err (List Item) :=
  match fuel with
  | 0 => .error "substitution: limit exceeded"
  | fuel + 1 =>
    let rawArg (i : Nat) : List Token := raw.getD i []
    let expArg (i : Nat) : Except Err (List Token) := exp.getD i (.ok [])
    let push (ts : List Token) (acc : List Item) : List Item := ts.foldl (fun a t => .tok t :: a) acc
    /- [cpp.subst]/3: the tokens a va-opt-replacement stands for. -/
    let vaOpt (inner : List Token) : Except Err (List Token) := do
      let va ← expArg m.params.length
      if va.isEmpty then pure [placemarker]
      else
        let items ← substBody d m raw exp fuel inner false []
        let ts ← applyPastes d items []
        pure (if ts.isEmpty then [placemarker] else ts)
    match body with
    | [] => .ok acc.reverse
    | t :: rest =>
      if t.isHash && m.funLike then
        -- [cpp.stringize]/1
        match rest with
        | p :: rest' =>
          if m.variadic && p.isIdent "__VA_OPT__" then
            match rest' with
            | lp :: rest'' =>
              if lp.isPunct "(" then
                match balanced rest'' 0 [] with
                | some (inner, after) => do
                  let r ← vaOpt inner
                  let s := { stringize r with ws := t.ws }
                  substBody d m raw exp fuel after false (.tok s :: acc)
                | none => .error "'__VA_OPT__' without a closing ')'"
              else .error "'__VA_OPT__' must be followed by '('"
            | [] => .error "'__VA_OPT__' must be followed by '('"
          else
            match paramIndex m p with
            | some i =>
              let s := { stringize (rawArg i) with ws := t.ws }
              substBody d m raw exp fuel rest' false (.tok s :: acc)
            | none => .error "'#' is not followed by a macro parameter"
        | [] => .error "'#' is not followed by a macro parameter"
      else if t.isHashHash then
        substBody d m raw exp fuel rest true (.pasteOp :: acc)
      else if m.variadic && t.isIdent "__VA_OPT__" then
        match rest with
        | lp :: rest' =>
          if lp.isPunct "(" then
            match balanced rest' 0 [] with
            | some (inner, after) => do
              let r ← vaOpt inner
              substBody d m raw exp fuel after false (push (setLead t.ws false t.line r) acc)
            | none => .error "'__VA_OPT__' without a closing ')'"
          else .error "'__VA_OPT__' must be followed by '('"
        | [] => .error "'__VA_OPT__' must be followed by '('"
      else if d.commaElision && m.variadic && t.isPunct "," &&
          (match rest with
           | h :: v :: _ => h.isHashHash && paramIndex m v == some m.params.length
           | _ => false) then
        -- extension: `, ## __VA_ARGS__`
        let va := rawArg m.params.length
        let after := rest.drop 2
        if va.isEmpty then substBody d m raw exp fuel after false acc
        else substBody d m raw exp fuel after false (push (setLead true false t.line va) (.tok t :: acc))
      else
        match paramIndex m t with
        | some i =>
          let nextPaste := match rest with | n :: _ => n.isHashHash | [] => false
          if prevPaste || nextPaste then
            -- [cpp.concat]/2
            let a := rawArg i
            let a := if a.isEmpty then [placemarker] else a
            substBody d m raw exp fuel rest false (push (setLead t.ws false t.line a) acc)
          else do
            -- [cpp.subst]/1
            let a ← expArg i
            substBody d m raw exp fuel rest false (push (setLead t.ws false t.line a) acc)
        | none => substBody d m raw exp fuel rest false (.tok t :: acc)

/-- The arguments of an invocation, after its `(`. Returns arguments, the separating
commas, the closing `)`, and the remaining tokens. [cpp.replace.general]/14 -/
def collectArgs : List Token → Nat → List Token → List (List Token) → List Token →
    Option (List (List Token) × List Token × Token × List Token)
  | [], _, _, _, _ => none
  | t :: rest, depth, cur, args, commas =>
    if t.isPunct "(" then collectArgs rest (depth + 1) (t :: cur) args commas
    else if t.isPunct ")" then
      match depth with
      | 0 => some ((cur.reverse :: args).reverse, commas.reverse, t, rest)
      | d + 1 => collectArgs rest d (t :: cur) args commas
    else if t.isPunct "," && depth == 0 then collectArgs rest depth [] (cur.reverse :: args) (t :: commas)
    else collectArgs rest depth (t :: cur) args commas

/-- Join the trailing arguments with their commas, [cpp.replace.general]/16. -/
def joinVar : List (List Token) → List Token → List Token
  | [], _ => []
  | [a], _ => a
  | a :: as, c :: cs => a ++ c :: joinVar as cs
  | a :: as, [] => a ++ joinVar as []

/-- Match arguments to parameters, [cpp.replace.general]/5. The result has one entry per
parameter, plus one for the variable arguments if the macro is variadic. -/
def bindArgs (name : String) (m : Macro) (args : List (List Token)) (commas : List Token) :
    Except Err (List (List Token)) :=
  let n := m.params.length
  let args := if n == 0 && !m.variadic && args.length == 1 && (args.getD 0 []).isEmpty then [] else args
  if !m.variadic then
    if args.length == n then .ok args
    else .error s!"macro '{name}' takes {n} argument(s), {args.length} given"
  else if n == 0 then .ok [joinVar args commas]
  else if args.length < n then
    .error s!"macro '{name}' takes at least {n} argument(s), {args.length} given"
  else .ok (args.take n ++ [joinVar (args.drop n) (commas.drop n)])

/-- Rescanning with hide sets (Prosser's `expand`), [cpp.rescan]. The fuel is the
policy's step limit. -/
def expand (env : Env) (fuel : Nat) (ts : List Token) (acc : List Token) :
    Except Err (List Token) :=
  match fuel with
  | 0 => .error "macro expansion: limit exceeded"
  | fuel + 1 =>
    match ts with
    | [] => .ok acc.reverse
    | t :: rest =>
      if t.isIdent "__LINE__" then
        expand env fuel rest ({ t with kind := .number, text := toString t.line } :: acc)
      else if env.protectDefined && t.isIdent "defined" &&
          (match rest with | n :: _ => n.kind == .ident | [] => false) then
        expand env fuel (rest.drop 1) (rest.take 1 ++ t :: acc)
      else if env.protectDefined && t.isIdent "defined" &&
          (match rest with
           | lp :: n :: cl :: _ => lp.isPunct "(" && n.kind == .ident && cl.isPunct ")"
           | _ => false) then
        expand env fuel (rest.drop 3) ((rest.take 3).reverse ++ t :: acc)
      else if t.isIdent "__FILE__" then
        let esc := String.ofList (env.file.toList.flatMap fun c =>
          if c == '"' || c == '\\' then ['\\', c] else [c])
        expand env fuel rest ({ t with kind := .strLit, text := "\"" ++ esc ++ "\"" } :: acc)
      else if t.kind == .ident && env.isFeature t.text
          && (match rest with | lp :: _ => lp.isPunct "(" | [] => false) then
        match balanced (rest.drop 1) 0 [] with
        | some (inner, after) =>
          let key := t.text ++ "(" ++ String.join (inner.map (·.text)) ++ ")"
          match env.answers.get? key with
          | some v => expand env fuel after ({ t with kind := .number, text := v } :: acc)
          | none => .error s!"no answer recorded for {key}"
        | none => .error s!"line {t.line}: unterminated {t.text}"
      else if t.kind == .ident && !t.hide.contains t.text then
        match env.macros.get? t.text with
        | none => expand env fuel rest (t :: acc)
        | some m =>
          if !m.funLike then do
            let items ← substBody env.dialect m [] [] (m.body.length + 1) m.body false []
            let out ← applyPastes env.dialect items []
            let out := hsadd (union t.hide [t.text]) (noPlacemarkers out)
            -- the replacement's tokens have the invocation's line and origin (`Origin`)
            let out := out.map fun u => { u with line := t.line, origin := t.origin }
            expand env fuel (setLead t.ws t.nl t.line out ++ rest) acc
          else
            match rest with
            | lp :: rest' =>
              if lp.isPunct "(" then
                match collectArgs rest' 0 [] [] [] with
                | some (args, commas, rp, rest'') => do
                  let raw ← bindArgs t.text m (args.map flatten) commas
                  let exp := raw.map fun a => expand env fuel a []
                  let items ← substBody env.dialect m raw exp (2 * m.body.length + 2) m.body false []
                  let out ← applyPastes env.dialect items []
                  let out := hsadd (union (inter t.hide rp.hide) [t.text]) (noPlacemarkers out)
                  -- [cpp.predefined]/1 does not say which line of a multi-line invocation
                  let line := if env.dialect.lineRule == .closeParen then rp.line else t.line
                  let out := out.map fun u => { u with line := line, origin := t.origin }
                  expand env fuel (setLead t.ws t.nl line out ++ rest'') acc
                | none => .error s!"line {t.line}: unterminated invocation of macro '{t.text}'"
              else expand env fuel rest (t :: acc)
            | [] => expand env fuel [] (t :: acc)
      else expand env fuel rest (t :: acc)

end Cxx.PP
