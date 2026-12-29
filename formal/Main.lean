import Cxx
open Cxx.PP

def render (ts : List Token) (oneLine : Bool) : String :=
  if oneLine then String.join (ts.map fun t => t.text ++ "\n")
  else
    String.join (ts.map fun t => (if t.nl then "\n" else " ") ++ t.text) ++ "\n"

def kindName : Kind → String
  | .ident => "ident" | .number => "number" | .charLit => "char" | .strLit => "string"
  | .headerName => "header" | .punct => "punct" | .other => "other" | .placemarker => "placemarker"

def renderFull (ts : List Token) : String :=
  String.join (ts.map fun t =>
    s!"{kindName t.kind} {if t.ws then 1 else 0} {if t.nl then 1 else 0} {t.line} {t.text}\n")

def ioFS : FS IO where
  resolve p := do
    let fp : System.FilePath := p
    if (← fp.pathExists) && !(← fp.isDir) then
      return some (← IO.FS.realPath fp).toString
    else return none
  read p := do
    try
      return some (← IO.FS.readFile p)
    catch _ => return none

structure Opts where
  mode : String := "pp"
  dirs : List String := []
  predef : Option String := none
  answers : Option String := none
  dialect : String := "standard"
  /-- The order of the evaluations the draft leaves open (`Cxx.Policy`): `ltr` or `rtl`. -/
  order : String := "ltr"
  /-- How often an implicit assignment assigns a virtual base class subobject (`Cxx.Policy`): `each` or `once`. -/
  vbaseAssign : String := "each"
  terminateUnwind : String := "itanium"
  /-- When a parameter is destroyed (`Cxx.Policy`, [expr.call]/7): `itanium` or `exit`. -/
  paramEnd : String := "itanium"
  /-- The limits of constant evaluation (`Cxx.Policy`, [implimits]; S52): the depth of constexpr invocations and the
  full-expressions evaluated. -/
  constexprDepth : Option String := none
  constexprSteps : Option String := none
  /-- The directory of the implementation's headers (component 12); by default `lib/include` of the
  repository, found from the executable's location (`formal/.lake/build/bin/kijunref`). -/
  lib : Option String := none
  file : Option String := none

def parseArgs : List String → Opts → Except String Opts
  | [], o => .ok o
  | "-I" :: d :: r, o => parseArgs r { o with dirs := o.dirs ++ [d] }
  | "--predef" :: f :: r, o => parseArgs r { o with predef := some f }
  | "--answers" :: f :: r, o => parseArgs r { o with answers := some f }
  | "--dialect" :: n :: r, o => parseArgs r { o with dialect := n }
  | "--order" :: n :: r, o => parseArgs r { o with order := n }
  | "--vbase-assign" :: n :: r, o => parseArgs r { o with vbaseAssign := n }
  | "--terminate-unwind" :: n :: r, o => parseArgs r { o with terminateUnwind := n }
  | "--param-end" :: n :: r, o => parseArgs r { o with paramEnd := n }
  | "--constexpr-depth" :: n :: r, o => parseArgs r { o with constexprDepth := some n }
  | "--constexpr-steps" :: n :: r, o => parseArgs r { o with constexprSteps := some n }
  | "--lib-include" :: d :: r, o => parseArgs r { o with lib := some d }
  | a :: r, o =>
    if a.startsWith "-" then .error s!"unknown option {a}"
    else if o.file.isSome then .error "more than one input file"
    else parseArgs r { o with file := some a }

def usage : String :=
  "usage: kijunref (pp | pp-tokens | pp-full | tokens | run | events | lex | lex-full | catalogue | floats) [--dialect standard|clang|gcc|msvc]\n" ++
  "              [--order ltr|rtl] (run: the order of evaluations the draft leaves open)\n" ++
  "              [--vbase-assign each|once] (run: how often an implicit assignment assigns a virtual base)\n" ++
  "              [--terminate-unwind itanium|full] (run: how far the stack is unwound before std::terminate)\n" ++
  "              [--param-end itanium|exit] (run: when a parameter is destroyed)\n" ++
  "              [--constexpr-depth N] [--constexpr-steps N] (run, events: the limits of constant evaluation)\n" ++
  "              (events: the event log of phase 7, one event a line, then the functions)\n" ++
  "              [--lib-include dir] (run, events: the implementation's headers; by default lib/include beside formal/)\n" ++
  "              [-I dir]... [--predef file] [--answers file] FILE"

def statusText : Cxx.Status → String
  | .has .probed => "has:probed" | .has .recalled => "has:recalled"
  | .lacks .probed => "lacks:probed" | .lacks .recalled => "lacks:recalled"
  | .unknown => "unknown"

def kindText : Cxx.Kind → String
  | .extension => "extension" | .noDiagnosticRequired => "no-diagnostic-required"
  | .unspecified => "unspecified" | .implementationDefined => "implementation-defined"
  | .missing => "missing" | .nonconforming => "nonconforming"

/-- The catalogue as tab-separated lines, for the test harness. -/
def catalogueText : String :=
  String.join (Cxx.catalogue.map fun e =>
    "\t".intercalate [e.id, kindText e.kind, if e.switch.isSome then "modelled" else "not-modelled",
      statusText e.clang, statusText e.gcc, statusText e.msvc, " ".intercalate e.rules,
      e.standard, e.behavior] ++ "\n")

/-! `floats FILE`: one operation of the floating-point kernel per line, for
tests/floats (DESIGN.md "Testing": reference agreement). A line is `OP FMT X [Y | FMT2 | TYPE]`
with encodings in hexadecimal and integers in decimal; see tests/floats/run.py. -/

def hexVal (s : String) : Option Nat :=
  if s.isEmpty then none else s.toList.foldlM (fun acc c => (Cxx.Lex.digitVal c).map (acc * 16 + ·)) 0

def floatBasic : String → Option Cxx.Basic
  | "f32" => some .float | "f64" => some .double | _ => none

def intBasic : String → Option Cxx.Basic
  | "bool" => some .bool | "char" => some .char | "schar" => some .schar | "uchar" => some .uchar
  | "short" => some .short | "ushort" => some .ushort | "int" => some .int | "uint" => some .uint
  | "long" => some .long | "ulong" => some .ulong | "llong" => some .llong | "ullong" => some .ullong
  | _ => none

def hexOut (f : Cxx.FloatFormat) (v : Nat) : String :=
  let digits := String.ofList (Nat.toDigits 16 v)
  String.ofList (List.replicate (f.width / 4 - digits.length) '0') ++ digits

def floatLine (line : String) : String :=
  let t := Cxx.Target.lp64
  let ws := (line.splitOn " ").filter (· != "")
  let res : Option String := do
    let op :: fmt :: x :: rest := ws | none
    let b ← floatBasic fmt
    let f := b.format t
    let arith (o : Cxx.FloatOp) : Option String := do
      let [y] := rest | none
      let xv ← hexVal x
      let yv ← hexVal y
      match Cxx.FloatArith.arith f o xv yv with
      | .ok r => pure s!"{hexOut f r} {if Cxx.FloatArith.constantOk f [xv, yv] r then 1 else 0}"
      | .error _ => pure "ub"
    let cmp (o : Cxx.CmpOp) : Option String := do
      let [y] := rest | none
      pure (if Cxx.FloatArith.cmp f o (← hexVal x) (← hexVal y) then "1" else "0")
    match op with
    | "add" => arith .add | "sub" => arith .sub | "mul" => arith .mul | "div" => arith .div
    | "lt" => cmp .lt | "gt" => cmp .gt | "le" => cmp .le | "ge" => cmp .ge | "eq" => cmp .eq
    | "ne" => cmp .ne
    | "neg" => do let r := Cxx.FloatArith.neg f (← hexVal x); pure (hexOut f r)
    | "conv" => do
      let [g] := rest | none
      let to ← floatBasic g
      match Cxx.FloatArith.conv t to b (Int.ofNat (← hexVal x)) with
      | .ok r => pure (hexOut (to.format t) r.toNat)
      | .error _ => pure "ub"
    | "toint" => do
      let [ty] := rest | none
      let to ← intBasic ty
      match Cxx.FloatArith.conv t to b (Int.ofNat (← hexVal x)) with
      | .ok r => pure (toString r)
      | .error _ => pure "ub"
    | "fromint" => do
      let [ty] := rest | none
      let from' ← intBasic ty
      let v ← x.toInt?
      match Cxx.FloatArith.conv t b from' v with
      | .ok r => pure (hexOut f r.toNat)
      | .error _ => pure "ub"
    | _ => none
  res.getD "bad"

def main (args : List String) : IO UInt32 := do
  match args with
  | ["catalogue"] => IO.print catalogueText; return 0
  | ["floats", path] =>
    let lines := (← IO.FS.readFile path).splitOn "\n" |>.filter (· != "")
    IO.print (String.join (lines.map fun l => floatLine l ++ "\n"))
    return 0
  | mode :: rest =>
    match parseArgs rest { mode := mode } with
    | .error e => IO.eprintln s!"{e}\n{usage}"; return 2
    | .ok o =>
      let some path := o.file | (do IO.eprintln usage; return 2)
      let some dialect := Cxx.Dialect.byName o.dialect
        | (do IO.eprintln s!"unknown dialect '{o.dialect}'"; return 2)
      let some order := Cxx.Order.byName o.order
        | (do IO.eprintln s!"unknown order '{o.order}'"; return 2)
      let some vbaseAssign := Cxx.VBaseAssign.byName o.vbaseAssign
        | (do IO.eprintln s!"unknown virtual base assignment '{o.vbaseAssign}'"; return 2)
      let some terminateUnwind := Cxx.TerminateUnwind.byName o.terminateUnwind
        | (do IO.eprintln s!"unknown unwinding before std::terminate '{o.terminateUnwind}'"; return 2)
      let some paramEnd := Cxx.ParamEnd.byName o.paramEnd
        | (do IO.eprintln s!"unknown end of parameters '{o.paramEnd}'"; return 2)
      let some constexprDepth := (o.constexprDepth.map String.toNat?).getD (some 512)
        | (do IO.eprintln s!"not a depth of constexpr invocations '{o.constexprDepth.getD ""}'"; return 2)
      let some constexprSteps := (o.constexprSteps.map String.toNat?).getD (some 1048576)
        | (do IO.eprintln s!"not a number of full-expressions '{o.constexprSteps.getD ""}'"; return 2)
      if mode == "lex" || mode == "lex-full" then
        -- [lex.phases]/1, phase 1: a UTF-8 file shall be well-formed
        let some src ← ioFS.read path
          | (do IO.eprintln s!"error: cannot read '{path}' as well-formed UTF-8"; return 1)
        match lex dialect src with
        | .ok ts => IO.print (if mode == "lex" then render ts true else renderFull ts); return 0
        | .error e => IO.eprintln s!"error: {e}"; return 1
      else
        let prelude ← match o.predef with
          | some f => pure (some (← IO.FS.readFile f))
          | none => pure none
        let mut answers : Std.HashMap String String := {}
        let mut absent : List String := []
        if let some f := o.answers then
          for l in (← IO.FS.readFile f).splitOn "\n" do
            match l.splitOn " " with
            | ["absent", k] => absent := k :: absent
            | [k, v] => answers := answers.insert k v
            | _ => pure ()
        -- the phase-7 modes search the implementation's headers last (`Config.forMode`)
        let phase7 := mode == "run" || mode == "events"
        let lib ← match o.lib with
          | some d => pure d
          | none => do
            let app ← IO.appPath
            let root := ((((app.parent.bind (·.parent)).bind (·.parent)).bind (·.parent)).bind (·.parent)).getD "."
            pure (root / "lib" / "include").toString
        let cfg : Config := Config.forMode { dialect := dialect, dirs := o.dirs, answers := answers, absent := absent } phase7 lib
        -- the library's unit of <typeinfo> (component 12), preprocessed on its own, with the implementation's
        -- headers only: added to a translation unit whose dynamic_cast to a reference type needs
        -- std::bad_cast and which has not included it (`translateWithLog`)
        let libTokens : List Cxx.Lex.Token ← if !phase7 then pure [] else do
          let lcfg := Config.forMode { dialect := dialect, answers := answers, absent := absent } true lib
          let lpath := lib ++ "/typeinfo"
          match ← preprocess ioFS lcfg prelude lpath lpath .impl with
          | .ok lr => pure ((Cxx.Lex.convert Cxx.Target.lp64 dialect lr.tokens).toOption.getD [])
          | .error _ => pure []
        match ← preprocess ioFS cfg prelude path path with
        | .ok r =>
          if mode == "events" then
            -- the event log of phase 7 (`Sema/Lookup.lean`), one event a line
            let t := Cxx.Target.lp64
            match (do Cxx.translateWithLog t dialect (← Cxx.Lex.convert t dialect r.tokens) { order := order, vbaseAssign := vbaseAssign, terminateUnwind := terminateUnwind, paramEnd := paramEnd, constexprDepth := constexprDepth, constexprSteps := constexprSteps } libTokens) with
            | .error e =>
              if Cxx.isNotYet e then IO.eprintln s!"not in the reference yet: {e}"; return 4
              else IO.eprintln s!"ill-formed: {e}"; return 1
            -- then the tables of classes and enumerations, whose IDs the parser decided, and the
            -- table of functions (`Sema/Entities.lean`), one entity a line
            | .ok (prog, st) => IO.print (st.printLog ++ st.namespaces.print ++ st.classes.print ++ st.enums.print ++ prog.functions.print ++ prog.vars.print); return 0
          else if mode == "run" then
            -- phases 5 to 7 and execution in the abstract machine
            let t := Cxx.Target.lp64
            let result : Except String Cxx.Eval.Result := do
              let ts ← Cxx.Lex.convert t dialect r.tokens
              let prog ← Cxx.translate t dialect ts { order := order, vbaseAssign := vbaseAssign, terminateUnwind := terminateUnwind, paramEnd := paramEnd, constexprDepth := constexprDepth, constexprSteps := constexprSteps } libTokens
              pure (Cxx.Eval.run t prog)
            -- the program's output goes to stdout, the outcome line to stderr
            match result with
            | .error e =>
              -- a construct the subset does not model is not an ill-formed program
              if Cxx.isNotYet e then IO.eprintln s!"not in the reference yet: {e}"; return 4
              else IO.eprintln s!"ill-formed: {e}"; return 1
            | .ok res =>
              let out ← IO.getStdout
              out.write (ByteArray.mk res.output.toArray)
              out.flush
              match res.outcome with
              | .exit v => IO.eprintln s!"exit {v}"; return 0
              | .stopped (.undefined m) => IO.eprintln s!"undefined: {m}"; return 1
              | .stopped (.erroneous m) => IO.eprintln s!"erroneous: {m}"; return 1
              | .stopped (.unspecified m) => IO.eprintln s!"unspecified: {m}"; return 1
              | .stopped (.limit m) => IO.eprintln s!"limit: {m}"; return 1
              | .stopped (.internal m) => IO.eprintln s!"internal: {m}"; return 3
              | .stopped (.notYet m) => IO.eprintln s!"not in the reference yet: {m}"; return 4
              | .stopped (.terminate m) => IO.eprintln s!"terminate: {m}"; return 1
              | .stopped (.thrown ..) => IO.eprintln "internal: an exception outside the program"; return 3
              -- only the constant mode stops so (S52)
              | .stopped (.notConst _) => IO.eprintln "internal: a constant-mode stop outside a constant evaluation"; return 3
              -- [except.terminate]: std::terminate, which ends the program ([support.start.term]: abort)
              | .terminate m => IO.eprintln s!"terminate: {m}"; return 1
          else if mode == "tokens" then
            -- phases 5 and 6
            match Cxx.Lex.convert Cxx.Target.lp64 dialect r.tokens with
            | .ok ts =>
              IO.print (String.join (ts.map fun t => Cxx.Lex.describe Cxx.Target.lp64 t.tok ++ "\n"))
              return 0
            | .error e => IO.eprintln s!"error: {e}"; return 1
          else
          for w in r.warnings do IO.eprintln s!"warning: {w}"
          IO.print (if mode == "pp-full" then renderFull r.tokens else render r.tokens (mode == "pp-tokens"))
          return 0
        | .error e =>
          -- a header of the standard library the implementation does not provide yet
          if phase7 && Cxx.isNotYet e then IO.eprintln s!"not in the reference yet: {e}"; return 4
          else IO.eprintln s!"error: {e}"; return 1
  | [] => IO.eprintln usage; return 2
