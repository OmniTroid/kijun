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

/-- A class or an enumeration: its name and where it is declared; for an unnamed class or enumeration
that is a member of a class, its number among the unnamed classes and enumerations of that class in
lexical order (<unnamed-type-name>, 5.1.5.5), anonymous unions counted, as Clang and GCC count them. -/
structure Ent where
  name : String
  parent : Parent
  unnamed : Option Nat := none
  deriving Repr

/-- A function whose body declares a local class or enumeration, as its encoding needs it (<local-name>,
5.1.7): its name, where it is declared (the global namespace, a namespace or a class), whether its name
has internal linkage by `static` (`L`, <unscoped-name> and <nested-name> 5.1.5.1, as both compilers give
it), its parameter types unless it has none in its encoding (`main`, and a function with C language
linkage), and the cv- and ref-qualifiers of a member function. -/
structure FunEnc where
  name : String
  parent : Parent
  params : Option (List Ty)
  isConst : Bool := false
  refQual : Option Bool := none
  internal : Bool := false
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

/-- <unnamed-type-name> (5.1.5.5): `Ut_` for the first unnamed type of a class, `Ut <n-2> _` for the n-th. -/
def utName (k : Nat) : String := "Ut" ++ (if k == 0 then "" else toString (k - 1)) ++ "_"

/-- The <unqualified-name> of a class or an enumeration: its <source-name>, or its <unnamed-type-name>. -/
def unq (e : Ent) : String :=
  match e.unnamed with
  | some k => utName k
  | none => source e.name

/-- The <unqualified-name> of a function: its <source-name>, `aS` for `operator=` (<operator-name>,
5.1.3), the only operator function of the subset's member functions a body can declare a class in. -/
def funName (n : String) : Except String String :=
  if n == "operator=" then pure "aS"
  else if n.startsWith "operator" then .error "a local class of an operator function other than operator="
  else pure (source n)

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
      pure ((← pfx C fuel e.parent) ++ unq e)

/-- The <name> of a class or an enumeration `key` whose <unqualified-name> is `n` declared in `p`:
<unscoped-name> in the global namespace or `std`, <nested-name> in another namespace or a class,
<local-name> in a function's body (`Z <encoding> E <entity name>`, the entity's name relative to the
function as if it were the global scope; without a discriminator: semantic analysis stops when one
would be needed). The whole name is the candidate, after those of the encoding. -/
def entName (C : Ctx) (fuel : Nat) (key : Key) (n : String) (p : Parent) : M String :=
  match fuel with
  | 0 => throw "a name nested too deeply"
  | fuel + 1 => sub key do
    match ← lift (localFn C 1000 p) with
    | some f => do
      let enc ← encoding C fuel f
      let rel ← match p with
        | .fn _ => pure n
        | _ => do pure ("N" ++ (← pfx C fuel p) ++ n ++ "E")
      pure ("Z" ++ enc ++ "E" ++ rel)
    | none =>
      match p with
      | .global => pure n
      | .ns m => if C.isStd m then pure ("St" ++ n) else do pure ("N" ++ (← pfx C fuel p) ++ n ++ "E")
      | _ => do pure ("N" ++ (← pfx C fuel p) ++ n ++ "E")

/-- <encoding> of a function (5.1.2): its name, nested with a member function's qualifiers, `L` before
the unqualified name of one with internal linkage, and its parameter types (`v` for none) unless it has
none in its encoding. A member function of a local class has a <local-name> itself: `Z <encoding of the
enclosing function> E` and its nested name relative to that function (5.1.7, "perhaps recursively"). -/
def encoding (C : Ctx) (fuel : Nat) (f : FunId) : M String :=
  match fuel with
  | 0 => throw "a name nested too deeply"
  | fuel + 1 => do
    let e ← lift (C.fn f)
    let fname ← lift (funName e.name)
    let l := if e.internal then "L" else ""
    let name ← match e.parent with
      | .global => pure (l ++ fname)
      | .ns m => if C.isStd m then pure ("St" ++ l ++ fname) else do pure ("N" ++ (← pfx C fuel e.parent) ++ l ++ fname ++ "E")
      | .cls _ => do
        let q := (if e.isConst then "K" else "") ++ (match e.refQual with | some false => "R" | some true => "O" | none => "")
        let outer ← match ← lift (localFn C 1000 e.parent) with
          | some g => do pure ("Z" ++ (← encoding C fuel g) ++ "E")
          | none => pure ""
        pure (outer ++ "N" ++ q ++ (← pfx C fuel e.parent) ++ fname ++ "E")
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

/-- <type> (5.1.5): builtin types, pointers `P`, lvalue references `R`, rvalue references `O` (S90), arrays `A <n> _`, function types
`F ... E`, pointers to members `M <class> <type>`, classes and enumerations by their names. -/
def type (C : Ctx) : Nat → Ty → M String
  | 0, _ => throw "a type nested too deeply"
  | _ + 1, .basic b => pure (builtin b)
  | fuel + 1, t@(.ptr c u) => sub (.ty t) do pure ("P" ++ (← qual C fuel c u))
  | fuel + 1, t@(.ref c u rv) => sub (.ty t) do pure ((if rv then "O" else "R") ++ (← qual C fuel c u))
  | fuel + 1, t@(.array c u n) =>
    if n == 0 then throw "an array of unknown bound (its Itanium mangling not checked against Clang and GCC)" else
    sub (.ty t) do pure ("A" ++ toString n ++ "_" ++ (← qual C fuel c u))
  | fuel + 1, t@(.memPtr k c u) => sub (.ty t) do
      let cl ← type C fuel (.classT k)
      pure ("M" ++ cl ++ (← qual C fuel c u))
  -- S92: a function type with C language linkage would be `FY ... E` (5.1.5.3); Clang 21 and GCC 16 mangle no `Y`
  -- (`typeid(CF).name()` is `FiiE` for an `extern "C"` typedef `CF` of `int(int)`), so it stops
  | fuel + 1, t@(.func r ps cl rc) =>
    if cl then throw "a function type with C language linkage (Clang and GCC mangle no 'Y', 5.1.5.3)" else
    sub (.ty t) do
      -- S93: a const-qualified return type is `K <type>` (`FKivE`, `FK1SiE`, as Clang 21 and GCC 16)
      pure ("F" ++ (← qual C fuel rc r) ++ (← params C fuel ps) ++ "E")
  | fuel + 1, .enumT e => do
      let x ← lift (C.enm e)
      entName C fuel (.enm e) (unq x) x.parent
  | fuel + 1, .classT c => do
      let x ← lift (C.cls c)
      entName C fuel (.cls c) (unq x) x.parent
end

/-- The mangled name of type `t`, or why it is not in the reference yet. -/
def mangle (C : Ctx) (t : Ty) : Except String String := (type C 10000 t).run' []

end Cxx.Mangle
