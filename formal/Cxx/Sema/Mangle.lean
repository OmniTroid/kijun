import Cxx.Syntax.Ast
/-! The names of the `type_info` objects ([type.info]: `name()`, an implementation-defined NTBS): the
Itanium C++ ABI's mangling of the subset's types (<type>, 5.1.5), as Clang and GCC give it, a policy
entry of DESIGN.md component 12. A pure function of the type and of what semantic analysis knows of
the program's classes, enumerations, namespaces and functions (`Ctx`); mirrored by
`src/lang/mangle.h`. Every form here was checked against both compilers (MODEL.md 14); a form that
was not, or on which they differ, fails with the reason, and semantic analysis stops the program
that has a `type_info` object of such a type, so no name is ever wrong. -/
namespace Cxx.Mangle
open Cxx.Lookup (ClassId EnumId NsId FunId)

/-- Where a class, an enumeration, a namespace or a function is declared: the global namespace, a
namespace other than it, a class ([class.nest]), or the body of a function, for a local class or
enumeration ([class.local]). -/
inductive Parent where
  | global
  | ns (n : NsId)
  | cls (c : ClassId)
  | fn (f : FunId)
  deriving DecidableEq, Repr

/-- A class or an enumeration: its name and where it is declared. -/
structure Ent where
  name : String
  parent : Parent
  deriving Repr

/-- A function whose body declares a local class or enumeration, as its encoding needs it (<local-name>,
5.1.6): its name, where it is declared (the global namespace, a namespace or a class), its parameter
types unless it has none in its encoding (`main`, and a function with C language linkage), and the
cv- and ref-qualifiers of a member function. -/
structure FunEnc where
  name : String
  parent : Parent
  params : Option (List Ty)
  isConst : Bool := false
  refQual : Option Bool := none
  deriving Repr

/-- What semantic analysis knows of the program: each class and enumeration, or why its name is not
in the reference yet; each namespace, its name (none for an unnamed one) and where it is declared, and
whether it is the namespace `std` of the global namespace; each function a local class needs. -/
structure Ctx where
  cls : ClassId → Except String Ent
  enm : EnumId → Except String Ent
  ns : NsId → Except String (Option String × Parent)
  isStd : NsId → Bool
  fn : FunId → Except String FunEnc

/-- A substitution candidate (<substitution>, 5.1.10): a type other than a builtin type, a
const-qualified type, a class or an enumeration (as a type or as a prefix, one candidate) and a
namespace as a prefix. -/
inductive Key where
  | ty (t : Ty)
  | konst (t : Ty)
  | cls (c : ClassId)
  | enm (e : EnumId)
  | ns (n : NsId)

def Key.beq : Key → Key → Bool
  | .ty a, .ty b => a == b
  | .konst a, .konst b => a == b
  | .cls a, .cls b => a == b
  | .enm a, .enm b => a == b
  | .ns a, .ns b => a == b
  | _, _ => false

instance : BEq Key := ⟨Key.beq⟩

/-- The mangler's state: the substitution candidates met so far, in order. -/
abbrev M := StateT (List Key) (Except String)

/-- <builtin-type> (5.1.5.2). -/
def builtin : Basic → String
  | .void => "v" | .bool => "b" | .char => "c" | .schar => "a" | .uchar => "h" | .short => "s"
  | .ushort => "t" | .int => "i" | .uint => "j" | .long => "l" | .ulong => "m" | .llong => "x"
  | .ullong => "y" | .wchar => "w" | .char8 => "Du" | .char16 => "Ds" | .char32 => "Di"
  | .float => "f" | .double => "d" | .longDouble => "e" | .nullptrT => "Dn"

/-- A number in base 36, digits then capital letters (<seq-id>). -/
def base36 (n : Nat) : String :=
  let digit (d : Nat) : Char := if d < 10 then Char.ofNat (48 + d) else Char.ofNat (55 + d)
  let rec go : Nat → Nat → List Char → List Char
    | 0, _, acc => acc
    | fuel + 1, n, acc => if n < 36 then digit n :: acc else go fuel (n / 36) (digit (n % 36) :: acc)
  String.ofList (go 64 n [])

/-- The substitution of the candidate at index `i`: `S_`, then `S0_`, `S1_`, ... -/
def seqId (i : Nat) : String := if i == 0 then "S_" else "S" ++ base36 (i - 1) ++ "_"

/-- A candidate: its substitution if it was met before, else its mangling, after which it is met. -/
def sub (k : Key) (body : M String) : M String := do
  match (← get).findIdx? (· == k) with
  | some i => pure (seqId i)
  | none => do
    let s ← body
    modify (· ++ [k])
    pure s

/-- <source-name>: the length of the identifier and the identifier. -/
def source (n : String) : String := toString n.utf8ByteSize ++ n

def lift {α : Type} (x : Except String α) : M α := fun s => x.map (·, s)

/-- The function whose body the parent chain reaches, if any: a local entity's. -/
def localFn (C : Ctx) : Nat → Parent → Except String (Option FunId)
  | 0, _ => .error "a name nested too deeply"
  | _ + 1, .fn f => pure (some f)
  | fuel + 1, .cls c => do localFn C fuel (← C.cls c).parent
  | _ + 1, _ => pure none

mutual
/-- <prefix> for the entities declared in `p` (5.1.5.1): a namespace or a class, each a candidate; `St`
for the namespace `std`; within a <local-name>, a local class by its name alone. -/
def pfx (C : Ctx) : Nat → Parent → M String
  | 0, _ => throw "a name nested too deeply"
  | _ + 1, .global => pure ""
  | _ + 1, .fn _ => pure ""
  | fuel + 1, .ns n =>
    if C.isStd n then pure "St" else
    sub (.ns n) do
      let (name, p) ← lift (C.ns n)
      pure ((← pfx C fuel p) ++ source (name.getD "_GLOBAL__N_1"))
  | fuel + 1, .cls k => sub (.cls k) do
      let e ← lift (C.cls k)
      pure ((← pfx C fuel e.parent) ++ source e.name)

/-- The <name> of a class or an enumeration `key` named `n` declared in `p`: <unscoped-name> in the
global namespace or `std`, <nested-name> in another namespace or a class, <local-name> in a function's
body (`Z <encoding> E <entity name>`, without a discriminator: semantic analysis stops when one would be
needed). The whole name is the candidate. -/
def entName (C : Ctx) (fuel : Nat) (key : Key) (n : String) (p : Parent) : M String :=
  match fuel with
  | 0 => throw "a name nested too deeply"
  | fuel + 1 => sub key do
    match ← lift (localFn C 1000 p) with
    | some f => do
      let enc ← encoding C fuel f
      let rel ← match p with
        | .fn _ => pure (source n)
        | _ => do pure ("N" ++ (← pfx C fuel p) ++ source n ++ "E")
      pure ("Z" ++ enc ++ "E" ++ rel)
    | none =>
      match p with
      | .global => pure (source n)
      | .ns m => if C.isStd m then pure ("St" ++ source n) else do pure ("N" ++ (← pfx C fuel p) ++ source n ++ "E")
      | _ => do pure ("N" ++ (← pfx C fuel p) ++ source n ++ "E")

/-- <encoding> of a function (5.1.2): its name, nested with a member function's qualifiers, and its
parameter types (`v` for none) unless it has none in its encoding. -/
def encoding (C : Ctx) (fuel : Nat) (f : FunId) : M String :=
  match fuel with
  | 0 => throw "a name nested too deeply"
  | fuel + 1 => do
    let e ← lift (C.fn f)
    if (← lift (localFn C 1000 e.parent)).isSome then
      throw "a local class in a member function of a local class"
    let name ← match e.parent with
      | .global => pure (source e.name)
      | .ns m => if C.isStd m then pure ("St" ++ source e.name) else do pure ("N" ++ (← pfx C fuel e.parent) ++ source e.name ++ "E")
      | .cls _ => do
        let q := (if e.isConst then "K" else "") ++ (match e.refQual with | some false => "R" | some true => "O" | none => "")
        pure ("N" ++ q ++ (← pfx C fuel e.parent) ++ source e.name ++ "E")
      | .fn _ => throw "a local function"
    match e.params with
    | none => pure name
    | some ps => do pure (name ++ (← params C fuel ps))

/-- <bare-function-type>: the parameter types, `v` for none. -/
def params (C : Ctx) (fuel : Nat) (ps : List Ty) : M String :=
  match fuel with
  | 0 => throw "a name nested too deeply"
  | fuel + 1 =>
    if ps.isEmpty then pure "v" else do
      let ss ← ps.mapM (type C fuel)
      pure (String.join ss)

/-- A type `t`, const-qualified if `c` (<CV-qualifiers> `K`, the qualified type a candidate): an array's
qualification is its elements' ([basic.type.qualifier]/3), so `K` goes on the innermost element type. -/
def qual (C : Ctx) (fuel : Nat) (c : Bool) (t : Ty) : M String :=
  match fuel with
  | 0 => throw "a type nested too deeply"
  | fuel + 1 =>
    if !c then type C fuel t else
    match t with
    | .array _ e n => type C fuel (.array true e n)
    | _ => sub (.konst t) do pure ("K" ++ (← type C fuel t))

/-- <type> (5.1.5): builtin types, pointers `P`, lvalue references `R`, arrays `A <n> _`, function types
`F ... E`, pointers to members `M <class> <type>`, classes and enumerations by their names. -/
def type (C : Ctx) : Nat → Ty → M String
  | 0, _ => throw "a type nested too deeply"
  | _ + 1, .basic b => pure (builtin b)
  | fuel + 1, t@(.ptr c u) => sub (.ty t) do pure ("P" ++ (← qual C fuel c u))
  | fuel + 1, t@(.ref c u) => sub (.ty t) do pure ("R" ++ (← qual C fuel c u))
  | fuel + 1, t@(.array c u n) =>
    if n == 0 then throw "an array of unknown bound" else
    sub (.ty t) do pure ("A" ++ toString n ++ "_" ++ (← qual C fuel c u))
  | fuel + 1, t@(.memPtr k c u) => sub (.ty t) do
      let cl ← type C fuel (.classT k)
      pure ("M" ++ cl ++ (← qual C fuel c u))
  | fuel + 1, t@(.func r ps) => sub (.ty t) do
      pure ("F" ++ (← type C fuel r) ++ (← params C fuel ps) ++ "E")
  | fuel + 1, .enumT e => do
      let x ← lift (C.enm e)
      entName C fuel (.enm e) x.name x.parent
  | fuel + 1, .classT c => do
      let x ← lift (C.cls c)
      entName C fuel (.cls c) x.name x.parent
end

/-- The mangled name of type `t`, or why it is not in the reference yet. -/
def mangle (C : Ctx) (t : Ty) : Except String String := (type C 10000 t).run' []

end Cxx.Mangle
