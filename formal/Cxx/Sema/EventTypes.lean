import Cxx.Syntax.Ast
/-! The types the event log's schema (`schema/events.schema`) names as written by hand, and the
printers its generated printer calls (`Events.lean`). Mirrored by `src/lang/eventtypes.h`. -/
namespace Cxx.Lookup

/-- What a name is, as far as the parser needs to know. -/
inductive Kind where
  | none
  /-- A type-name, whether it is a typedef-name ([dcl.typedef]), and for a typedef-name whether its type
  is const-qualified at the top level (`const int`, `int* const`, `const S`): the type a type alias
  denotes is `const` and `t` ([dcl.type.cv]/1). An array of const elements has its const in `t`
  ([basic.type.qualifier]/3: `.array true ..`), and a reference none ([dcl.ref]/1), so `const` is set only
  for other types; never for a class or an enumeration's own name. -/
  | type (t : Ty) (typedef : Bool) («const» : Bool)
  | nonType
  /-- A namespace-name ([namespace.def.general]/2): the namespace, and its scope, the one its first
  definition opened, which every definition extending it enters again ([basic.scope.namespace]/1). -/
  | nspace (ns : NsId) (scope : ScopeId)
  /-- A namespace alias ([namespace.alias]/3): the namespace it denotes, its underlying entity (/4),
  and that namespace's scope. An alias introduces no entity (MODEL.md 3). -/
  | nsAlias (ns : NsId) (scope : ScopeId)
  deriving BEq, Repr

def Kind.isType : Kind → Bool
  | .type .. => true
  | _ => false

/-- A namespace-name: a namespace's or a namespace alias's ([namespace.def.general]/1, the grammar). -/
def Kind.isNamespace : Kind → Bool
  | .nspace .. | .nsAlias .. => true
  | _ => false

/-- The namespace a namespace-name denotes, and its scope: the namespace of a namespace-definition, or
the underlying entity of an alias ([namespace.alias]/4). -/
def Kind.nsOf? : Kind → Option (NsId × ScopeId)
  | .nspace n s | .nsAlias n s => some (n, s)
  | _ => Option.none

/-- The kind of scope (MODEL.md 2.3, 2.4): the global scope, the namespace scope of the global
namespace ([basic.scope.namespace]/1), the scope of a named namespace, a block scope, the scope of a class
from a point in its member-specification that is not a complete-class context, a complete-class
context of a class ([class.mem.general]/7), whose scope is searched from after the class
([class.member.lookup]/3), an enumeration scope ([basic.scope.enum]/1), or the function parameter
scope of a parameter-declaration-clause ([basic.scope.param]/1), entered again for the function
body. -/
inductive Region where
  | ns
  /-- The scope of a namespace other than the global one, named or unnamed. -/
  | namedNs (ns : NsId)
  | block
  | cls (c : ClassId)
  | complete (c : ClassId)
  | enm
  | param
  deriving DecidableEq, Repr

/-- The ref-qualifier of a member function ([dcl.fct]/1): `some false` for `&`, `some true` for
`&&`, `none` for none. -/
abbrev RefQual := Option Bool

/-! ### Printers

The log's text form, the same in both implementations (`tests/run/events.sh` compares them): an
event is its alternative and its fields as `name=value`; an ID, a class's or an enumeration's
included, as its index (`printClassId` in `Ids.lean`). -/

def printBool (b : Bool) : String := if b then "true" else "false"
def printString (s : String) : String := s
def printNat (n : Nat) : String := toString n
def printOption {α : Type} (f : α → String) : Option α → String
  | some a => f a
  | none => "-"
def printList {α : Type} (f : α → String) (xs : List α) : String :=
  "[" ++ ",".intercalate (xs.map f) ++ "]"

def printAccess : Access → String
  | .pub => "public"
  | .prot => "protected"
  | .priv => "private"

def printBasic : Basic → String
  | .void => "void" | .bool => "bool" | .char => "char" | .schar => "signed char"
  | .uchar => "unsigned char" | .short => "short" | .ushort => "unsigned short" | .int => "int"
  | .uint => "unsigned int" | .long => "long" | .ulong => "unsigned long" | .llong => "long long"
  | .ullong => "unsigned long long" | .wchar => "wchar_t" | .char8 => "char8_t"
  | .char16 => "char16_t" | .char32 => "char32_t" | .float => "float" | .double => "double"
  | .longDouble => "long double" | .nullptrT => "nullptr_t"

def printTy : Ty → String
  | .basic b => printBasic b
  | .ptr c t => "ptr(" ++ (if c then "const " else "") ++ printTy t ++ ")"
  | .array c t n => "array(" ++ (if c then "const " else "") ++ printTy t ++ "," ++ toString n ++ ")"
  | .ref c t rv => (if rv then "rref(" else "ref(") ++ (if c then "const " else "") ++ printTy t ++ ")"
  | .enumT e => "enum" ++ printEnumId e
  | .classT c => "class" ++ printClassId c
  | .memPtr c k t => "memptr(class" ++ printClassId c ++ "," ++ (if k then "const " else "") ++ printTy t ++ ")"
  -- S92: the return type, the parameter types and `C` for C language linkage ([dcl.link]/1)
  | .func r ps cl rc => "func(" ++ (if rc then "const " else "") ++ printTy r ++ ";" ++ ",".intercalate (ps.map printTy) ++ (if cl then ";C" else "") ++ ")"

def printRefQual : RefQual → String
  | none => "none"
  | some false => "&"
  | some true => "&&"

def printKind : Kind → String
  | .none => "none"
  | .type t td c => (if td then "typedef(" else "type(") ++ (if c then "const " else "") ++ printTy t ++ ")"
  | .nonType => "nontype"
  | .nspace n s => "namespace(" ++ printNsId n ++ "," ++ printScopeId s ++ ")"
  | .nsAlias n s => "namespaceAlias(" ++ printNsId n ++ "," ++ printScopeId s ++ ")"

def printRegion : Region → String
  | .ns => "namespace"
  | .namedNs n => "namespace(" ++ printNsId n ++ ")"
  | .block => "block"
  | .cls c => "class(" ++ printClassId c ++ ")"
  | .complete c => "complete(" ++ printClassId c ++ ")"
  | .enm => "enumeration"
  | .param => "parameter"

end Cxx.Lookup
