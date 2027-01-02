import Cxx.Syntax.Ast
/-! Argument-dependent name lookup ([basic.lookup.argdep]): the associated entities of the types of a
call's arguments (/3) and their associated namespaces (/4), as one pure function of the types and of
what the tables of the program say of classes and enumerations. The search of each associated
namespace for the name is the classification query (`Lookup.Lookup.fnsIn`), so its reads are
recorded; semantic analysis adds the functions it finds to the candidates overload resolution ranks
(`Elab.lean`, MODEL.md 14). The subset has no templates, friends or modules, so the template
arguments of /3 and the friends and the module rule of /4 do not arise; inline namespaces do (since
S25): the associated namespaces are the innermost enclosing non-inline namespaces of the associated
entities and the elements of their inline namespace sets (/4). Mirrored by `src/lang/adl.h`. -/
namespace Cxx.Adl
open Cxx.Lookup (ClassId EnumId ScopeId)

/-- What the program's tables say of its classes and enumerations, as far as /3 and /4 ask: the class
a class or an enumeration is a member of ([class.nest], [class.mem.general]/3), a complete class's
direct base classes ([class.derived.general]/2), and the scope of the innermost enclosing namespace
of each, the global scope for the global namespace ([basic.scope.namespace]/1). -/
structure Tables where
  outer : ClassId → Option ClassId
  enumOuter : EnumId → Option ClassId
  /-- The direct base classes of a complete class; none for an incomplete one. -/
  bases : ClassId → List ClassId
  classNs : ClassId → ScopeId
  enumNs : EnumId → ScopeId
  /-- For the scope of an inline namespace, that of the namespace enclosing it; none for any other
  namespace ([namespace.def.general]/4, /6). -/
  inlineParent : ScopeId → Option ScopeId := fun _ => none
  /-- The scopes of the inline namespaces of a namespace, by its scope ([namespace.def.general]/7). -/
  inlines : ScopeId → List ScopeId := fun _ => []

/-- An associated entity ([basic.lookup.argdep]/3): a class or an enumeration. -/
inductive Entity where
  | cls (c : ClassId)
  | enm (e : EnumId)
  deriving DecidableEq, Repr

/-- The direct and indirect base classes of the classes `cs`, each once ([basic.lookup.argdep]/3). -/
def basesOf (tb : Tables) : Nat → List ClassId → List ClassId → List ClassId
  | 0, _, acc => acc
  | _ + 1, [], acc => acc
  | fuel + 1, c :: cs, acc =>
    let new := (tb.bases c).filter (!acc.contains ·)
    basesOf tb fuel (new ++ cs) (acc ++ new)

/-- [basic.lookup.argdep]/3: the associated entities of an argument of type `t`. A fundamental type
has none; a class (a union included) the class itself, the class of which it is a member, if any,
and, if it is complete, its direct and indirect base classes; an enumeration the enumeration and,
if it is a class member, the member's class; a pointer to `U` or an array of `U` those of `U`; a
function type those of its parameter types and its return type; a pointer to a data member of class
`X` those of the member type and of `X`. A reference is not the type of an argument, which is an
expression ([expr.type]/1); its referred type's are taken as those of the argument. -/
def entities (tb : Tables) : Ty → List Entity
  | .basic _ => []
  | .classT c =>
    .cls c :: ((tb.outer c).toList ++ basesOf tb 1000 [c] []).map .cls
  | .enumT e => .enm e :: (tb.enumOuter e).toList.map .cls
  | .ptr _ t | .array _ t _ | .ref _ t _ => entities tb t
  | .func r ps _ _ => entities tb r ++ entitiesList tb ps
  | .memPtr c _ t => entities tb t ++ entities tb (.classT c)
where
  entitiesList (tb : Tables) : List Ty → List Entity
    | [] => []
    | t :: ts => entities tb t ++ entitiesList tb ts

/-- The innermost enclosing namespace of an associated entity, by its scope. -/
def Entity.ns (tb : Tables) : Entity → ScopeId
  | .cls c => tb.classNs c
  | .enm e => tb.enumNs e

/-- Removes repeated elements, keeping the first of each. -/
def dedup {α : Type} [DecidableEq α] : List α → List α
  | [] => []
  | x :: xs => x :: (dedup xs).filter (· ≠ x)

/-- The innermost enclosing non-inline namespace of the namespace whose scope is `s`, by its scope: the
namespace itself, unless it is inline, and then that of the namespace enclosing it
([basic.lookup.argdep]/4). -/
def nonInline (tb : Tables) : Nat → ScopeId → ScopeId
  | 0, s => s
  | fuel + 1, s => match tb.inlineParent s with
    | some p => nonInline tb fuel p
    | none => s

/-- The scopes `acc` with the inline namespace sets of the namespaces of the scopes `todo`, the
transitive closure of their inline namespaces ([namespace.def.general]/7), each once. -/
def inlineSet (tb : Tables) : Nat → List ScopeId → List ScopeId → List ScopeId
  | 0, _, acc => acc
  | _ + 1, [], acc => acc
  | fuel + 1, s :: rest, acc =>
    let new := (tb.inlines s).foldl (fun l x => if (acc ++ l).contains x then l else l ++ [x]) []
    inlineSet tb fuel (rest ++ new) (acc ++ new)

/-- [basic.lookup.argdep]/4: the associated namespaces of a call, by their scopes: the innermost
enclosing non-inline namespaces of the associated entities of its arguments' types and every element
of their inline namespace sets, each once. -/
def namespaces (tb : Tables) (args : List Ty) : List ScopeId :=
  dedup ((dedup ((args.flatMap (entities tb)).map fun e => nonInline tb 1000 (e.ns tb))).flatMap fun s => inlineSet tb 1000 [s] [s])

/-- The declarations argument-dependent lookup finds, given what the search of each associated
namespace finds (`search`, the classification query `fnsIn` at the point of the call): those of
every associated namespace ([basic.lookup.argdep]/4, first bullet). -/
def found (search : ScopeId → List Nat) (nss : List ScopeId) : List Nat := nss.flatMap search

end Cxx.Adl
