import Cxx.PP.Cond
/-! Translation phase 4: directives. [cpp.pre], [cpp.cond], [cpp.replace], [cpp.scope] -/
namespace Cxx.PP

/-- One `#if` section. -/
structure Frame where
  parentActive : Bool
  taken : Bool      -- some group of this section has been processed
  active : Bool
  sawElse : Bool

/-- A file being processed. `dirIdx` is the position in the search list where it was
found, for `#include_next`. -/
structure FileCtx where
  shown : String          -- the name `__FILE__` reports
  path : String           -- canonical path
  dirIdx : Nat
  frameDepth : Nat

/-- Access to source files, abstract so that the semantics stays pure. `resolve` gives
the canonical path of an existing regular file. -/
structure FS (m : Type → Type) where
  resolve : String → m (Option String)
  read : String → m (Option String)

structure Config where
  dialect : Dialect := Dialect.standard
  dirs : List String := []                      -- search list for `<...>`, in order
  answers : Std.HashMap String String := {}     -- feature-test answers (inputs)
  absent : List String := []                    -- built-in names not provided (input)
  limit : Nat := 4000000                        -- policy: macro replacement step limit
  maxDepth : Nat := 200                         -- policy: include nesting
  lineLimit : Nat := 4000000                    -- policy: logical lines processed

structure State where
  macros : Macros := {}
  saved : Std.HashMap String (List (Option Macro)) := {}   -- #pragma push_macro
  frames : List Frame := []
  files : List FileCtx := []
  once : List String := []
  out : List Token := []          -- reversed
  afterPragma : Bool := false     -- the last output line is a pragma
  warnings : List String := []

def State.active (st : State) : Bool :=
  match st.frames with
  | f :: _ => f.active
  | [] => true

def State.env (cfg : Config) (st : State) : Env :=
  { dialect := cfg.dialect, macros := st.macros, answers := cfg.answers, absent := cfg.absent,
    file := match st.files with | f :: _ => f.shown | [] => "" }

def splitLines : List Token → List Token → List (List Token) → List (List Token)
  | [], cur, acc => (if cur.isEmpty then acc else cur.reverse :: acc).reverse
  | t :: rest, cur, acc =>
    if t.nl && !cur.isEmpty then splitLines rest [t] (cur.reverse :: acc)
    else splitLines rest (t :: cur) acc

def reserved : List String :=
  ["defined", "__VA_ARGS__", "__VA_OPT__", "__has_include", "__has_embed", "__has_cpp_attribute"]

/-- [lex.key], without the alternative tokens, which are not identifiers. -/
def keywords : List String :=
  ["alignas", "alignof", "asm", "auto", "bool", "break", "case", "catch", "char", "char16_t",
   "char32_t", "char8_t", "class", "co_await", "co_return", "co_yield", "concept", "const",
   "const_cast", "consteval", "constexpr", "constinit", "continue", "contract_assert", "decltype",
   "default", "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "export",
   "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable",
   "namespace", "new", "noexcept", "nullptr", "operator", "private", "protected", "public",
   "register", "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static",
   "static_assert", "static_cast", "struct", "switch", "template", "this", "thread_local", "throw",
   "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
   "volatile", "wchar_t", "while"]

/-- The identifiers with special meaning ([lex.name]) and the attribute-tokens of [dcl.attr]. -/
def specialNames : List String :=
  ["final", "import", "module", "override", "post", "pre",
   "assume", "deprecated", "fallthrough", "indeterminate", "likely", "maybe_unused",
   "no_unique_address", "nodiscard", "noreturn", "unlikely"]

/-- [cpp.replace.general]/9. -/
def forbiddenMacroName (name : String) (funLike : Bool) : Bool :=
  (keywords.contains name || specialNames.contains name) &&
    !(funLike && (name == "likely" || name == "unlikely"))

/-- Parameters of a function-like macro, after its `(`: names, whether it is
variadic, the name of the variable arguments, and the rest of the line. -/
def parseParams (named : Bool) : List Token → List String → Except Err (List String × Bool × String × List Token)
  | [], _ => .error "#define: missing ')' in the parameter list"
  | t :: rest, acc =>
    if t.isPunct ")" && acc.isEmpty then .ok ([], false, "__VA_ARGS__", rest)
    else if t.isPunct "..." then
      match rest with
      | cl :: rest' => if cl.isPunct ")" then .ok (acc.reverse, true, "__VA_ARGS__", rest')
                       else .error "#define: '...' must be the last parameter"
      | [] => .error "#define: missing ')' in the parameter list"
    else if t.kind == .ident then
      if acc.contains t.text then .error s!"#define: duplicate parameter '{t.text}'"   -- /7
      else if reserved.contains t.text then .error s!"#define: '{t.text}' cannot be a parameter"
      else
        match rest with
        | sep :: rest' =>
          if sep.isPunct ")" then .ok ((t.text :: acc).reverse, false, "__VA_ARGS__", rest')
          else if sep.isPunct "..." && named then
            -- extension: named variable arguments, `name...`
            match rest' with
            | cl :: rest'' => if cl.isPunct ")" then .ok (acc.reverse, true, t.text, rest'')
                              else .error "#define: '...' must be the last parameter"
            | [] => .error "#define: missing ')' in the parameter list"
          else if sep.isPunct "," then
            match rest' with
            | nx :: _ => if nx.isPunct ")" then .error "#define: expected a parameter name"
                         else parseParams named rest' (t.text :: acc)
            | [] => .error "#define: missing ')' in the parameter list"
          else .error "#define: expected ',' or ')' in the parameter list"
        | [] => .error "#define: missing ')' in the parameter list"
    else .error "#define: expected a parameter name"

def edgePaste (body : List Token) : Bool :=
  match body, body.getLast? with
  | f :: _, some l => f.isHashHash || l.isHashHash
  | _, _ => false

/-- Checks on the tokens of a replacement list or of the inside of a `__VA_OPT__`
(`top = false`): [cpp.replace.general]/6, [cpp.stringize]/1, [cpp.subst]/3. -/
def checkTokens (d : Dialect) (m : Macro) (top : Bool) : List Token → Except Err Unit
  | [] => .ok ()
  | t :: rest =>
    if ((t.isIdent "__VA_ARGS__" && !d.vaArgsOutsideVariadic) || t.isIdent "__VA_OPT__") && !m.variadic then
      .error s!"#define: '{t.text}' in a macro without '...'"
    else if t.isIdent "__VA_OPT__" && !top then .error "#define: nested '__VA_OPT__'"
    else if t.isHash && m.funLike then
      match rest with
      | p :: _ =>
        if (paramIndex m p).isSome || (m.variadic && p.isIdent "__VA_OPT__") then checkTokens d m top rest
        else .error "#define: '#' is not followed by a macro parameter"
      | [] => .error "#define: '#' is not followed by a macro parameter"
    else checkTokens d m top rest

/-- Each `__VA_OPT__` has a balanced group that is itself a valid replacement list. -/
def checkVaOpts (d : Dialect) (m : Macro) : List Token → Except Err Unit
  | [] => .ok ()
  | t :: rest =>
    if t.isIdent "__VA_OPT__" then
      match rest with
      | lp :: rest' =>
        if lp.isPunct "(" then
          match balanced rest' 0 [] with
          | some (inner, _) =>
            if edgePaste inner then .error "#define: '##' at the edge of a '__VA_OPT__' group"
            else do
              checkTokens d m false inner
              checkVaOpts d m rest
          | none => .error "#define: '__VA_OPT__' without a closing ')'"
        else .error "#define: '__VA_OPT__' must be followed by '('"
      | [] => .error "#define: '__VA_OPT__' must be followed by '('"
    else checkVaOpts d m rest

/-- Well-formedness of a replacement list, adding [cpp.concat]/1. -/
def checkBody (d : Dialect) (m : Macro) : Except Err Unit :=
  if edgePaste m.body then .error "#define: '##' at the edge of a replacement list"
  else do
    checkTokens d m true m.body
    checkVaOpts d m m.body

/-- [cpp.replace.general]/1. -/
def sameBody : List Token → List Token → Bool
  | [], [] => true
  | a :: as, b :: bs => a.text == b.text && a.kind == b.kind && a.ws == b.ws && sameBody as bs
  | _, _ => false

def sameMacro (a b : Macro) : Bool :=
  a.funLike == b.funLike && a.params == b.params && a.variadic == b.variadic &&
  a.vaName == b.vaName && sameBody a.body b.body

def normBody (ts : List Token) : List Token :=
  setLead false false 0 (ts.map fun t => { t with nl := false })

def define (d : Dialect) (st : State) (ts : List Token) : Except Err State :=
  match ts with
  | [] => .error "#define: missing macro name"
  | name :: rest =>
    if name.kind != .ident then .error s!"#define: '{name.text}' is not an identifier"
    else if reserved.contains name.text then .error s!"#define: '{name.text}' cannot be a macro name"
    else do
      let m : Macro ←
        match rest with
        | lp :: rest' =>
          if lp.isPunct "(" && !lp.ws then do
            let (ps, va, vaName, body) ← parseParams d.namedVariadic rest' []
            pure { funLike := true, params := ps, variadic := va, body := normBody body, vaName := vaName }
          else if !lp.ws && !d.noSpaceAfterMacroName then
            -- [cpp.replace.general]/4
            .error s!"#define: whitespace is required after the macro name '{name.text}'"
          else pure { funLike := false, params := [], variadic := false, body := normBody rest }
        | [] => pure { funLike := false, params := [], variadic := false, body := [] }
      if !d.keywordMacro && forbiddenMacroName name.text m.funLike then
        .error s!"#define: '{name.text}' cannot be a macro name"       -- [cpp.replace.general]/9
      else
        checkBody d m
        match st.macros.get? name.text with
        | some old =>
          -- [cpp.replace.general]/2
          if sameMacro old m then pure st
          else if d.redefinition then
            pure { st with macros := st.macros.insert name.text m,
                           warnings := s!"line {name.line}: '{name.text}' redefined" :: st.warnings }
          else .error s!"line {name.line}: '{name.text}' redefined with a different replacement list"
        | none => pure { st with macros := st.macros.insert name.text m }

/-- The single identifier a directive takes. `extra`: further tokens are ignored. -/
def oneIdent (extra : Bool) (what : String) : List Token → Except Err String
  | [t] => if t.kind == .ident then .ok t.text else .error s!"{what}: expected an identifier"
  | t :: _ =>
    if extra && t.kind == .ident then .ok t.text else .error s!"{what}: expected exactly one identifier"
  | [] => .error s!"{what}: expected exactly one identifier"

def textOf (ts : List Token) : String :=
  " ".intercalate (ts.map (·.text))

def dirOf (path : String) : String :=
  match (path.toList.reverse.dropWhile (· != '/')).reverse with
  | [] => "."
  | cs => String.ofList cs.dropLast

/-- Spelling of a header name given as separate tokens, [cpp.include]/4. -/
def joinSpelling (ts : List Token) : String :=
  String.join (ts.map fun t => (if t.ws then " " else "") ++ t.text)

/-- The header named by the tokens after `#include`: (name, angled). [cpp.include] -/
def headerOf (env : Env) (limit : Nat) (ts : List Token) : Except Err (String × Bool) := do
  let strip (s : String) : String := String.ofList ((s.toList.drop 1).dropLast)
  let direct (ts : List Token) : Option (String × Bool) :=
    match ts with
    | [t] =>
      if t.kind == .headerName then some (strip t.text, t.text.startsWith "<")
      else if t.kind == .strLit && t.text.startsWith "\"" then some (strip t.text, false)
      else none
    | _ => none
  match direct ts with
  | some r => pure r
  | none =>
    let ts ← expand env limit ts []
    match direct ts with
    | some r => pure r
    | none =>
      match ts, ts.getLast? with
      | f :: rest, some l =>
        if f.isPunct "<" && l.isPunct ">" && !rest.isEmpty then
          pure (joinSpelling (setLead false false 0 rest.dropLast), true)
        else .error "#include: expected \"file\" or <file>"
      | _, _ => .error "#include: expected \"file\" or <file>"

section
variable {m : Type → Type} [Monad m]

/-- Search for a header, [cpp.include]/2 and /3. Returns the name to show, the
canonical path and the position in the search list. -/
def searchDirs (fs : FS m) (name : String) : List (String × Nat) → m (Option (String × String × Nat))
  | [] => pure none
  | (d, i) :: rest => do
    let cand := d ++ "/" ++ name
    match ← fs.resolve cand with
    | some p => pure (some (cand, p, i))
    | none => searchDirs fs name rest

def findHeader (fs : FS m) (cfg : Config) (st : State) (name : String) (angled next : Bool) :
    m (Option (String × String × Nat)) := do
  let indexed := cfg.dirs.zip (List.range cfg.dirs.length)
  let cur := st.files.head?
  if name.startsWith "/" then
    match ← fs.resolve name with
    | some p => pure (some (name, p, 0))
    | none => pure none
  else if next then
    -- extension: #include_next continues after the directory of the current file
    let from' := match cur with | some f => f.dirIdx + 1 | none => 0
    searchDirs fs name (indexed.filter (·.2 ≥ from'))
  else
    let own : List (String × Nat) :=
      match angled, cur with
      | false, some f => [(dirOf f.shown, f.dirIdx)]
      | _, _ => []
    searchDirs fs name (own ++ indexed)

/-- `__has_include` and `__has_include_next`, [cpp.cond]/4, after macro replacement. -/
def resolveHasInclude (fs : FS m) (cfg : Config) (st : State) (fuel : Nat) (ts : List Token)
    (acc : List Token) : m (Except Err (List Token)) :=
  match fuel with
  | 0 => pure (.error "#if: limit exceeded")
  | fuel + 1 =>
    match ts with
    | [] => pure (.ok acc.reverse)
    | t :: rest =>
      if t.isIdent "__has_include" || (cfg.dialect.includeNext && t.isIdent "__has_include_next") then
        match rest with
        | lp :: rest' =>
          if lp.isPunct "(" then
            match balanced rest' 0 [] with
            | some (inner, after) =>
              match headerOf {} 0 inner with
              | .ok (name, angled) => do
                let r ← findHeader fs cfg st name angled (t.text == "__has_include_next")
                let v : Token := { t with kind := .number, text := if r.isSome then "1" else "0" }
                resolveHasInclude fs cfg st fuel after (v :: acc)
              | .error _ =>
                match inner, inner.getLast? with
                | f :: mid, some l =>
                  if f.isPunct "<" && l.isPunct ">" then do
                    let name := joinSpelling (setLead false false 0 mid.dropLast)
                    let r ← findHeader fs cfg st name true (t.text == "__has_include_next")
                    let v : Token := { t with kind := .number, text := if r.isSome then "1" else "0" }
                    resolveHasInclude fs cfg st fuel after (v :: acc)
                  else pure (.error "#if: malformed __has_include")
                | _, _ => pure (.error "#if: malformed __has_include")
            | none => pure (.error "#if: malformed __has_include")
          else pure (.error "#if: malformed __has_include")
        | [] => pure (.error "#if: malformed __has_include")
      else resolveHasInclude fs cfg st fuel rest (t :: acc)

/-- [cpp.cond]/10 to /13. -/
def evalCondition (fs : FS m) (cfg : Config) (st : State) (ts : List Token) : m (Except Err Bool) := do
  match condTokens (st.env cfg) cfg.limit ts with
  | .error e => pure (.error e)
  | .ok ts =>
    match ← resolveHasInclude fs cfg st (ts.length + 1) ts [] with
    | .error e => pure (.error e)
    | .ok ts => pure (condValue cfg.dialect ts)

/-- What the driver must do after a directive. -/
inductive Action where
  | none
  | include (shown path : String) (dirIdx : Nat)

/-- [cpp.pragma.op]: destringize the argument of `_Pragma`. -/
def destringize (s : String) : String :=
  let cs := s.toList
  let cs := match cs with | 'L' :: r => r | _ => cs
  let rec go : List Char → List Char
    | '\\' :: c :: r => if c == '"' || c == '\\' then c :: go r else '\\' :: c :: go r
    | c :: r => c :: go r
    | [] => []
  String.ofList (go ((cs.drop 1).dropLast))

/-- `#pragma`. Extensions: `once`, `push_macro`, `pop_macro`, `GCC system_header`.
Other pragmas pass through to the output ([cpp.pragma]: implementation-defined). -/
def pragma (d : Dialect) (st : State) (hash : Token) (ts : List Token) : Except Err State :=
  let nameArg : List Token → Option String
    | [lp, s, rp] =>
      if lp.isPunct "(" && rp.isPunct ")" && s.kind == .strLit then
        some (String.ofList ((s.text.toList.drop 1).dropLast))
      else none
    | _ => none
  match ts with
  | t :: rest =>
    if d.pragmaOnce && t.isIdent "once" && rest.isEmpty then
      match st.files with
      | f :: more =>
        -- whether the main file counts is implementation-defined
        if more.isEmpty && !d.onceInMainFile then .ok st
        else .ok { st with once := f.path :: st.once }
      | [] => .ok st
    else if d.pragmaOnce && (t.isIdent "GCC" || t.isIdent "clang") &&
        (match rest with
         | u :: _ => u.isIdent "system_header" || u.isIdent "deprecated" ||
                     u.isIdent "restrict_expansion" || u.isIdent "final"
         | [] => false) then .ok st
    else
      let pass : State :=
        { st with afterPragma := true,
                  out := ((ts.map fun u => { u with directive := true }).reverse ++
                          [{ hash with kind := .ident, text := "pragma", nl := false, directive := true },
                           { hash with nl := true, directive := true }]) ++ st.out }
      if d.pragmaPushPopMacro && t.isIdent "push_macro" then
        match nameArg rest with
        | some n =>
          .ok { st with saved := st.saved.insert n (st.macros.get? n :: (st.saved.getD n [])) }
        | none => .error "#pragma push_macro: expected (\"name\")"
      else if d.pragmaPushPopMacro && t.isIdent "pop_macro" then
        match nameArg rest with
        | some n =>
          match st.saved.getD n [] with
          | top :: more =>
            let ms := match top with
              | some mac => st.macros.insert n mac
              | none => st.macros.erase n
            .ok { st with macros := ms, saved := st.saved.insert n more }
          | [] => .ok st
        | none => .error "#pragma pop_macro: expected (\"name\")"
      else .ok pass
  | [] => .ok st

/-- One directive line, after its `#`. -/
def directive (fs : FS m) (cfg : Config) (st : State) (hash : Token) (ts : List Token) :
    m (Except Err (State × Action)) :=
  let line := hash.line
  let ok (s : State) : m (Except Err (State × Action)) := pure (.ok (s, .none))
  let err (e : String) : m (Except Err (State × Action)) :=
    let file := match st.files with | f :: _ => f.shown | [] => ""
    pure (.error s!"{file}:{line}: {e}")
  let lift (r : Except Err State) : m (Except Err (State × Action)) :=
    match r with
    | .ok s => ok s
    | .error e => err e
  match ts with
  | [] => ok st                                           -- [cpp.null]
  | d :: args =>
    let openFrame (cond : m (Except Err Bool)) : m (Except Err (State × Action)) :=
      if st.active then do
        match ← cond with
        | .ok c => ok { st with frames := { parentActive := true, taken := c, active := c, sawElse := false } :: st.frames }
        | .error e => err e
      else ok { st with frames := { parentActive := false, taken := true, active := false, sawElse := false } :: st.frames }
    let elseFrame (cond : m (Except Err Bool)) (isElse : Bool) : m (Except Err (State × Action)) :=
      match st.frames with
      | [] => err s!"#{d.text} without #if"
      | f :: fs' =>
        if f.sawElse then err s!"#{d.text} after #else"
        else if f.parentActive && !f.taken then do
          match ← cond with
          | .ok c => ok { st with frames := { f with taken := c, active := c, sawElse := isElse } :: fs' }
          | .error e => err e
        else ok { st with frames := { f with active := false, sawElse := isElse } :: fs' }
    let isDef (neg : Bool) : m (Except Err Bool) :=
      pure ((oneIdent cfg.dialect.extraTokens s!"#{d.text}" args).map fun n => (st.env cfg).isDefined n != neg)
    if d.kind != .ident then
      if st.active then err "invalid preprocessing directive" else ok st
    else
      match d.text with
      | "if" => openFrame (evalCondition fs cfg st args)
      | "ifdef" => openFrame (isDef false)
      | "ifndef" => openFrame (isDef true)
      | "elif" => elseFrame (evalCondition fs cfg st args) false
      | "elifdef" => elseFrame (isDef false) false
      | "elifndef" => elseFrame (isDef true) false
      | "else" =>
        if !args.isEmpty && !cfg.dialect.extraTokens &&
            (match st.frames with | f :: _ => f.parentActive | [] => true) then
          err "extra tokens after #else"
        else elseFrame (pure (.ok true)) true
      | "endif" =>
        match st.frames with
        | [] => err "#endif without #if"
        | f :: fs' =>
          if !args.isEmpty && !cfg.dialect.extraTokens && f.parentActive then
            err "extra tokens after #endif"
          else ok { st with frames := fs' }
      | other =>
        if !st.active then ok st
        else
          match other with
          | "define" => lift (define cfg.dialect st args)
          | "undef" => lift do
            let n ← oneIdent cfg.dialect.extraTokens "#undef" args
            if reserved.contains n || (!cfg.dialect.keywordMacro && forbiddenMacroName n true) then
              .error s!"#undef: '{n}' cannot be a macro name"
            else pure { st with macros := st.macros.erase n }                 -- [cpp.scope]/2
          | "error" => err s!"#error {textOf args}"                           -- [cpp.error]
          | "warning" => ok { st with warnings := s!"line {line}: #warning {textOf args}" :: st.warnings }
          | "pragma" => lift (pragma cfg.dialect st hash args)
          | "line" => ok { st with warnings := s!"line {line}: #line is ignored by the reference" :: st.warnings }
          | "ident" | "sccs" =>
            if cfg.dialect.identDirective then
              ok { st with afterPragma := true,
                           out := ((args.map fun u => { u with directive := true }).reverse ++
                                   [{ hash with kind := .ident, text := other, nl := false, directive := true },
                                    { hash with nl := true, directive := true }]) ++ st.out }
            else err s!"invalid preprocessing directive #{other}"
          | "assert" | "unassert" =>
            if cfg.dialect.assertDirective then ok st
            else err s!"invalid preprocessing directive #{other}"
          | "include" | "include_next" =>
            if other == "include_next" && !cfg.dialect.includeNext then
              err "invalid preprocessing directive #include_next"
            else
            match headerOf (st.env cfg) cfg.limit args with
            | .error e => err e
            | .ok (name, angled) => do
              match ← findHeader fs cfg st name angled (other == "include_next") with
              | some (shown, path, idx) => pure (.ok (st, .include shown path idx))
              | none => err s!"#{other}: file '{name}' not found"
          | "embed" | "import" | "module" | "export" => err s!"#{other} is not in the reference yet"
          | _ => err s!"invalid preprocessing directive #{other}"

def isDirective : List Token → Bool
  | t :: _ => t.nl && t.isHash
  | [] => false

/-- Lines still to process; `pop` marks the end of an included file. -/
inductive Work where
  | line : List Token → Work
  | pop : Work

/-- [cpp.pragma.op]: turn each `_Pragma("...")` in replaced text into a pragma. -/
def pragmaOps (d : Dialect) (st : State) (fuel : Nat) (ts : List Token) : Except Err State :=
  match fuel with
  | 0 => .error "limit exceeded"
  | fuel + 1 =>
    match ts with
    | [] => .ok st
    | t :: rest =>
      if t.isIdent "_Pragma" then
        match rest with
        | lp :: s :: rp :: rest' =>
          if lp.isPunct "(" && rp.isPunct ")" && s.kind == .strLit then
            match lex d (destringize s.text) with
            | .ok body => do
              let st ← pragma d st { t with kind := .punct, text := "#" } (body.map fun u => { u with nl := false, line := t.line })
              pragmaOps d st fuel (setLead true true t.line rest')
            | .error e => .error e
          else .error s!"line {t.line}: malformed _Pragma"
        | _ => .error s!"line {t.line}: malformed _Pragma"
      else
        -- text after a pragma line starts a new line
        let t := if st.afterPragma then { t with nl := true } else t
        pragmaOps d { st with out := t :: st.out, afterPragma := false } fuel rest

/-- Macro-replace a run of text lines and append it to the output. -/
def flush (cfg : Config) (st : State) (pendingRev : List (List Token)) : Except Err State := do
  if pendingRev.isEmpty then pure st
  else
    let ts := pendingRev.reverse.flatten
    let out ← (expand (st.env cfg) cfg.limit ts []).mapError fun e =>
      (match st.files with | f :: _ => f.shown | [] => "") ++ ": " ++ e
    pragmaOps cfg.dialect st (out.length + 1) out

/-- Phase 4. Text lines accumulate so that a macro invocation can span lines
([cpp.replace.general]/13); a directive or the end of a file ends the run. -/
def run (fs : FS m) (cfg : Config) (fuel : Nat) (items : List Work) (st : State)
    (pendingRev : List (List Token)) : m (Except Err State) :=
  match fuel with
  | 0 => pure (.error "line limit exceeded")
  | fuel + 1 =>
    match items with
    | [] => pure (flush cfg st pendingRev)
    | .pop :: rest =>
      match flush cfg st pendingRev with
      | .error e => pure (.error e)
      | .ok st =>
        match st.files with
        | f :: more =>
          if st.frames.length != f.frameDepth then
            pure (.error s!"{f.shown}: unterminated conditional directive")
          else run fs cfg fuel rest { st with files := more } []
        | [] => run fs cfg fuel rest st []
    | .line l :: rest =>
      if isDirective l then
        match flush cfg st pendingRev with
        | .error e => pure (.error e)
        | .ok st => do
          match l with
          | hash :: body =>
            match ← directive fs cfg st hash body with
            | .error e => pure (.error e)
            | .ok (st, .none) => run fs cfg fuel rest st []
            | .ok (st, .include shown path idx) =>
              if st.once.contains path then run fs cfg fuel rest st []
              else if st.files.length ≥ cfg.maxDepth then pure (.error "#include nested too deeply")
              else
                match ← fs.read path with
                | none => pure (.error s!"cannot read '{path}'")
                | some src =>
                  match lex cfg.dialect src with
                  | .error e => pure (.error s!"{shown}: {e}")
                  | .ok ts =>
                    let ctx : FileCtx := { shown := shown, path := path, dirIdx := idx, frameDepth := st.frames.length }
                    let lines := (splitLines ts [] []).map Work.line
                    run fs cfg fuel (lines ++ .pop :: rest) { st with files := ctx :: st.files } []
          | [] => run fs cfg fuel rest st []
      else if st.active then run fs cfg fuel rest st (l :: pendingRev)
      else run fs cfg fuel rest st pendingRev

structure Result where
  tokens : List Token
  warnings : List String

/-- Phases 1 to 4. `prelude` is processed first for its macro definitions (the
predefined macros are an input, DESIGN.md component 2); its text output is dropped. -/
def preprocess (fs : FS m) (cfg : Config) (prelude : Option String) (shown path : String) :
    m (Except Err Result) := do
  let load (st : State) (shown path src : String) : m (Except Err State) :=
    match lex cfg.dialect src with
    | .error e => pure (.error s!"{shown}: {e}")
    | .ok ts =>
      let ctx : FileCtx := { shown := shown, path := path, dirIdx := 0, frameDepth := 0 }
      run fs cfg cfg.lineLimit ((splitLines ts [] []).map Work.line ++ [.pop])
        { st with files := [ctx] } []
  let st0 : Except Err State ←
    match prelude with
    | some src => do
      match ← load {} "<predefined>" "<predefined>" src with
      | .ok st => pure (.ok { st with out := [], warnings := [] })
      | .error e => pure (.error e)
    | none => pure (.ok {})
  match st0 with
  | .error e => pure (.error e)
  | .ok st0 =>
    match ← fs.read path with
    | none => pure (.error s!"cannot read '{path}'")
    | some src =>
      let canonical := (← fs.resolve path).getD path
      match ← load st0 shown canonical src with
      | .error e => pure (.error e)
      | .ok st => pure (.ok { tokens := st.out.reverse, warnings := st.warnings.reverse })

end

end Cxx.PP
