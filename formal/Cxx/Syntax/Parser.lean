import Cxx.Syntax.Ast
import Cxx.Sema.Lookup
/-! Recursive-descent parser for the subset. Each function names the grammar production
it implements. -/
namespace Cxx.Parse

open Cxx.Lex (Token Tok)

abbrev Err := String
abbrev P (α : Type) := List Token → Except Err (α × List Token)

def lineOf : List Token → Nat
  | t :: _ => t.line
  | [] => 0

def fail {α : Type} (ts : List Token) (msg : String) : Except Err α :=
  .error s!"line {lineOf ts}: {msg}"

def isPunct (s : String) : List Token → Bool
  | { tok := .punct p, .. } :: _ => p == s
  | _ => false

def isKw (s : String) : List Token → Bool
  | { tok := .keyword k, .. } :: _ => k == s
  | _ => false

def expect (s : String) : P Unit := fun ts =>
  if isPunct s ts then .ok ((), ts.drop 1) else fail ts s!"expected '{s}'"

/-! ### Type specifiers, [dcl.type.simple] -/

def typeKeywords : List String :=
  ["void", "bool", "char", "short", "int", "long", "signed", "unsigned", "float", "double",
   "wchar_t", "char8_t", "char16_t", "char32_t"]

/-! ### Questions about names

The parser keeps no table of names. It holds semantic analysis's declarations as they are at the
point it has reached (`Lookup.State`, the lookup point of MODEL.md 2.3), tells semantic analysis of
each declaration at its point of declaration, and asks every question about a name through the one
classification query, `Lookup.classify` (DESIGN.md, component 3). The functions below are one-line
uses of it. -/

open Cxx.Lookup (State Region Ctx Found classify)

/-- What a lookup found, as the syntax tree records it for semantic analysis to bind the name to
(`Ref`, MODEL.md 14). -/
def refOf (f : Found) : Ref :=
  { decls := f.decls.map (·.val), naming := f.naming, parent := f.parent, via := f.via.map (·.1.val),
    homes := f.homes.map fun (c, us) => (c, us.map fun (i, a) => (i.val, a)) }

/-- The declarations an unqualified lookup of `n` finds ([basic.lookup.unqual]). -/
def lookupRef (st : State) (n : String) : Ref := refOf (classify { st := st } n)

/-- The declarations of `n` in the innermost scope, which a declaration of `n` there must not
conflict with ([basic.scope.scope]/4), and those of the parent scope of a guarded scope
([basic.scope.block]/2). -/
def priorRef (st : State) (n : String) : Ref := refOf (classify { st := st, lookup := .innermost } n)

/-- Declares `n` in the innermost scope; with the ID of its event. -/
def declareId (st : State) (n : String) (k : Lookup.Kind) : State × Nat := (st.declare n k, st.len)

/-- The type `n` names in an unqualified lookup, if it names one: the type, with the top-level const a
type alias of a const-qualified type gives it ([dcl.type.cv]/1). -/
def typeNamed (st : State) (n : String) : Option (Bool × Ty) :=
  match (classify { st := st } n).kind with
  | .type t _ c => some (c, t)
  | _ => none

/-- A type named by an unqualified lookup ([basic.lookup.unqual]) or by a type-only lookup
(`typeOnly`, [basic.lookup.elab]/1): the type, whether it is a typedef-name, and whether it is a
member type that is not accessible here. -/
def typeFound (st : State) (n : String) (typeOnly : Bool := false) : Option (Ty × Bool × Bool) :=
  let f := classify { st := st, lookup := if typeOnly then .typeOnly else .unqual } n
  match f.kind with
  | .type t td _ => some (t, td, f.inaccessible)
  | _ => none

/-- The type `n` names in a type-only lookup ([basic.lookup.elab]/1), and whether it is a
typedef-name. -/
def typeEntry (st : State) (n : String) : Option (Ty × Bool) :=
  (typeFound st n true).map fun (t, td, _) => (t, td)

def typeOnly (st : State) (n : String) : Option Ty := (typeEntry st n).map (·.1)

/-- The declaration of `n` in the innermost scope, if any: the type it names if it is a type name,
and whether it is a typedef-name. -/
def scopeEntry (st : State) (n : String) : Option (Option Ty × Bool) :=
  match (classify { st := st, lookup := .innermost } n).kind with
  | .none => none
  | .type t td _ => some (some t, td)
  | .nonType | .nspace .. | .nsAlias .. => some (none, false)

/-- The class or enumeration named `n` of the innermost scope that a declaration of another kind of its
name there hides ([basic.lookup.general]/4), which the innermost lookup reports among the declarations it
found (`Found.named`); a declaration of the class or enumeration there corresponds to it, and not to the
variable, data member, function or enumerator ([basic.scope.scope]/4). -/
def hiddenType (st : State) (n : String) : Option Ty :=
  let f := classify { st := st, lookup := .innermost } n
  if f.kind.isType || f.parent then none
  else f.named.findSome? fun (_, k) => match k with
    | .type t false _ => some t
    | _ => none

/-- Whether the innermost lookup of `n` finds a member of an anonymous union ([class.union.anon]/1), which
a class or an enumeration of its name corresponds to and potentially conflicts with ([basic.scope.scope]/4:
"non-static data member other than of an anonymous union", /6). -/
def anonMemberHere (st : State) (n : String) : Bool :=
  (classify { st := st, lookup := .innermost } n).decls.any st.anonMembers.contains

/-- [basic.scope.scope]/4, /6: the message for a class or an enumeration and a member of an anonymous union
of one name in one scope. -/
def anonConflictMessage (n : String) : String :=
  s!"a class or an enumeration named '{n}' and a member of an anonymous union of that name inhabit one scope: they correspond and potentially conflict ([basic.scope.scope]/4, /6)"

/-- [basic.scope.scope]/6: a declaration of `n` other than a namespace-definition corresponds to, and
conflicts with, a namespace-name `n` of the same scope ([namespace.def.general]/2). -/
def notNamespace (st : State) (n : String) (ts : List Token) : Except Err Unit :=
  match (classify { st := st, lookup := .innermost } n).kind with
  | .nspace .. => fail ts s!"'{n}' is declared as a namespace in this scope, a different entity ([basic.scope.scope]/6)"
  | .nsAlias .. => fail ts s!"'{n}' is declared as a namespace alias in this scope, a different entity ([basic.scope.scope]/6)"
  | _ => pure ()

/-- Qualified lookup of `n` in class `cls`: `some t` with the type it names if it is a type member,
`some none` for another member, `none` for no member. -/
def qualMember (st : State) (cls : Lookup.ClassId) (n : String) (typeOnly : Bool := false) : Option (Option Ty) :=
  let f := classify { st := st, lookup := if typeOnly then .memberTypes cls else .member cls } n
  match f.kind with
  | .type t _ _ => some (some t)
  | .nonType | .nspace .. | .nsAlias .. => some none
  | .none => none

/-- The private or protected member type that an unqualified lookup of the name at the head of
the tokens finds, which may not be named here ([class.access.general]/4). -/
def checkFound (st : State) (ts : List Token) (typeOnly : Bool := false) : Except Err Unit :=
  match ts with
  | { tok := .ident n, .. } :: _ =>
    match typeFound st n typeOnly with
    | some (_, _, true) => fail ts s!"'{n}' is a private or protected member"
    | _ => pure ()
  | _ => pure ()

/-- [class.member.lookup]/6: an unqualified lookup of the name at the head of the tokens whose search
in the scope of a class has an invalid declaration set, the merge of the lookup sets of its base
classes being ambiguous (/5), is ill-formed where its result is used. -/
def checkAmbiguous (st : State) (ts : List Token) (typeOnly : Bool := false) : Except Err Unit :=
  match ts with
  | { tok := .ident n, .. } :: _ =>
    let f := classify { st := st, lookup := if typeOnly then .typeOnly else .unqual } n
    if f.ambiguous then fail ts (f.ambiguityMessage n)
    else pure ()
  | _ => pure ()

/-- What a nested-name-specifier designates ([expr.prim.id.qual]/4): a namespace, by its scope (the
global namespace's for `::`), or a type. -/
inductive Nested where
  | ns (s : Lookup.Scope)
  | ty (t : Ty)

/-- The scope of the global namespace, which the log's first event opens
([basic.scope.namespace]/1). -/
def globalScope : Lookup.Scope := { id := ⟨0⟩, region := .ns }

/-- The namespace of a namespace scope, `none` for the global namespace's. -/
def nsOf (sc : Lookup.Scope) : Option Lookup.NsId :=
  match sc.region with
  | .namedNs n => some n
  | _ => none

/-- Whether the tokens start a nested-name-specifier: `::`, or an identifier and `::`. -/
def startsNested : List Token → Bool
  | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ => true
  | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _ => true
  | _ => false

/-- nested-name-specifier ([expr.prim.id.qual]): `::`, which designates the global namespace (/4), or
a first name found by a lookup that considers only namespaces and types
([basic.lookup.qual.general]/1), each later one a namespace or a type found in the namespace before
it ([namespace.qual]/1) or a member type of the class before it ([class.qual]/1), whose access is
checked ([class.access.general]/1). What it designates and the tokens after its last `::`; `none`
if the tokens do not start with `::` or a namespace or type name and `::`. -/
def nestedName (st : State) (ts : List Token) : Except Err (Option (Nested × List Token)) :=
  match ts with
  | { tok := .punct "::", .. } :: rest@({ tok := .ident _, .. } :: _) => (go (.ns globalScope) rest).map some
  | { tok := .ident n, .. } :: { tok := .punct "::", .. } :: rest =>
    let f := classify { st := st, lookup := .nested } n
    match f.kind with
    | .type t _ _ => if f.inaccessible then fail ts s!"'{n}' is a private or protected member" else (go (.ty t) rest).map some
    | .nspace ns sc | .nsAlias ns sc => (go (.ns { id := sc, region := .namedNs ns }) rest).map some
    | _ => if f.ambiguous then fail ts (f.ambiguityMessage n) else .ok none
  | _ => .ok none
where
  go (x : Nested) : List Token → Except Err (Nested × List Token)
    | ts@({ tok := .ident m, .. } :: { tok := .punct "::", .. } :: rest) =>
      match x with
      | .ty (.classT c) =>
        -- [basic.lookup.qual.general]/1: a name followed by `::` considers only types (and namespaces,
        -- which no class has as members)
        match qualMember st c m true with
        | some (some t') =>
          if st.memberTypeAccessible c m then go (.ty t') rest else fail ts s!"'{m}' is a private or protected member"
        | _ => .ok (x, ts)
      | .ns sc =>
        let f := classify { st := st, lookup := .inNs sc.id .nested } m
        match f.kind with
        | .type t _ _ => go (.ty t) rest
        | .nspace ns s | .nsAlias ns s => go (.ns { id := s, region := .namedNs ns }) rest
        | _ => if f.nsAmbiguous then fail ts (f.ambiguityMessage m) else .ok (x, ts)
      | _ => .ok (x, ts)
    | ts => .ok (x, ts)

/-- A qualified name of a type, `C::...::n` or `N::...::n` ([dcl.type.simple]): the type and the
tokens after it, whether it is a typedef-name, and the top-level const of a type alias of a
const-qualified type ([dcl.type.cv]/1). With `elaborated`, the terminal name of an
elaborated-type-specifier, whose lookup is type-only ([basic.lookup.elab]/2), so it finds a class or an
enumeration that a declaration of another kind of its name hides ([basic.lookup.general]/4). -/
def qualifiedType (st : State) (ts : List Token) (elaborated : Bool := false) : Except Err (Option ((Ty × Bool × Bool) × List Token)) := do
  match ← nestedName st ts with
  | some (.ty (.classT c), ts'@({ tok := .ident m, .. } :: rest)) =>
    match (classify { st := st, lookup := if elaborated then .memberTypes c else .member c } m).kind with
    | .type t td k =>
      -- the access of the member type found ([class.access.base]/5), hidden or not
      if !(if elaborated then st.memberTypeAccessible c m else st.memberAccessible c m) then
        fail ts' s!"'{m}' is a private or protected member"
      else pure (some ((t, td, k), rest))
    | _ => pure none
  | some (.ns sc, { tok := .ident m, .. } :: rest) =>
    match (classify { st := st, lookup := .inNs sc.id (if elaborated then .types else .all) } m).kind with
    | .type t td k => pure (some ((t, td, k), rest))
    | _ => pure none
  | _ => pure none

/-- The namespace a qualified-namespace-specifier ([namespace.alias]/1) or the namespace-name of a
using-directive ([namespace.udir]) denotes, with its scope, and the tokens after it:
nested-name-specifier(opt) namespace-name, the lookup of the namespace-name and of every name of the
nested-name-specifier considering only namespace names ([basic.lookup.udir]/1), qualified lookup in
the namespace before each `::` ([namespace.qual]/1), `::` designating the global namespace
([expr.prim.id.qual]/4). -/
def nsSpecifier (st : State) (ts : List Token) : Except Err ((Lookup.NsId × Lookup.ScopeId) × List Token) :=
  match ts with
  | { tok := .punct "::", .. } :: rest => go (some globalScope.id) 64 rest
  | _ => go none 64 ts
where
  go (sc : Option Lookup.ScopeId) (fuel : Nat) (ts : List Token) : Except Err ((Lookup.NsId × Lookup.ScopeId) × List Token) :=
    match fuel, ts with
    | 0, _ => fail ts "a nested-name-specifier too long"
    | fuel + 1, { tok := .ident m, .. } :: rest =>
      let f := match sc with
        | none => classify { st := st, lookup := .nsName } m
        | some s => classify { st := st, lookup := .inNs s .ns } m
      if f.ambiguous then fail ts (f.ambiguityMessage m) else
      match f.kind.nsOf?, rest with
      | some (_, s), { tok := .punct "::", .. } :: r => go (some s) fuel r
      | some x, _ => .ok (x, rest)
      | none, _ => match sc with
        | none => fail ts s!"no namespace named '{m}' is found: the lookup of a name in a using-directive or a namespace-alias-definition considers only namespaces ([basic.lookup.udir]/1)"
        | some _ => fail ts s!"no namespace named '{m}' is declared in the namespace before this point ([namespace.qual]/1, [basic.lookup.udir]/1)"
    | _, { tok := .punct "[:", .. } :: _ => fail ts "a splice-specifier is not in the reference yet"
    | _, _ => fail ts "expected the name of a namespace"

/-! ### Using-declarations ([namespace.udecl]) at namespace and block scope -/

/-- Whether a declaration of kind `a` and one of kind `b`, of one name, potentially conflict
([basic.scope.scope]/6) as far as their kinds tell: they correspond unless one declares a type that is not
a type alias and the other declares a variable, a function or an enumerator (/4), and then they denote
different entities unless they are types that are the same type (a type alias denotes its type, its
top-level const included, [dcl.typedef], [dcl.type.cv]/1) or namespace-names of one namespace ([namespace.alias]/4). `none` for two declarations
neither of a type nor of a namespace, which semantic analysis compares, knowing which are variables,
functions and enumerators (`Elab.Denot.conflicts`, `Elab.Env.usingDecl`, `Elab.Env.usingConflicts`). -/
def kindsConflict (a b : Lookup.Kind) : Option Bool :=
  match a, b with
  | .none, _ | _, .none => some false
  | .nonType, .nonType => none
  | .type t _ c, .type u _ d => some (t != u || c != d)
  | .type _ td _, .nonType | .nonType, .type _ td _ => some td
  | _, _ => match a.nsOf?, b.nsOf? with
    | some (x, _), some (y, _) => some (x != y)
    | _, _ => some true

/-- [namespace.udecl]/10: a declaration of `n` of kind `k` in the innermost scope, a namespace or block
scope where a using-declaration before it names a declaration of `n` that potentially conflicts with it,
is ill-formed (that declaration and the new one are each reachable from the other); by their kinds
(`kindsConflict`), those of two declarations neither of a type nor of a namespace left to semantic
analysis (`Ref.via`). -/
def notUsing (st : State) (n : String) (k : Lookup.Kind) (ts : List Token) : Except Err Unit :=
  let f := classify { st := st, lookup := .innermost } n
  if f.via.any fun (_, k') => kindsConflict k' k == some true then
    fail ts (Lookup.usingConflictMessage n)
  else pure ()

/-- namespace-alias-definition after `namespace` ([namespace.alias]/1), up to and including `;`, in a
namespace or a block scope: the identifier becomes a namespace-alias whose underlying entity is the
namespace the qualified-namespace-specifier denotes (/3, /4), bound in the innermost scope by a
declaration that introduces no entity (MODEL.md 3). Another declaration of the name in the scope
potentially conflicts with it unless it denotes the same namespace, an alias of it or the
namespace-definition of it, which has no effect ([basic.scope.scope]/6, example). -/
def namespaceAlias (st : State) : List Token → Except Err (State × List Token)
  | { tok := .ident n, .. } :: { tok := .punct "=", .. } :: rest => do
    let ((ns, sc), rest) ← nsSpecifier st rest
    let (_, rest) ← expect ";" rest
    let f := classify { st := st, lookup := .innermost } n
    match f.kind, f.kind.nsOf? with
    | .none, _ => do
      notUsing st n (.nsAlias ns sc) rest
      pure (st.declare n (.nsAlias ns sc), rest)
    | _, some (m, _) =>
      if m == ns then pure (st, rest)
      else fail rest s!"'{n}' is declared in this scope as a namespace-name of another namespace, a different entity ([basic.scope.scope]/6)"
    | _, none => fail rest s!"'{n}' is declared in this scope as other than a namespace-name, a different entity ([basic.scope.scope]/6)"
  | ts => fail ts "expected a namespace-alias-definition"

/-- using-directive after `using namespace` ([namespace.udir]), up to and including `;`, in a namespace
or a block scope (/2): an event that inhabits the innermost scope and nominates the namespace
([basic.lookup.unqual]/1). -/
def usingDirective (st : State) (ts : List Token) : Except Err (State × List Token) := do
  let ((ns, sc), rest) ← nsSpecifier st ts
  let (_, rest) ← expect ";" rest
  pure (st.usingDirective ns sc, rest)

/-- Whether the search in the class `c` for the terminal name `m` of a using-declarator whose
nested-name-specifier names `c` finds the injected-class-name of `c` ([class.pre]/2): the scope of `c`
alone, its own members of the name first. Then the name is instead considered to name the constructor of
`c` ([class.qual]/1; [namespace.udecl]/1: a terminal name that is not dependent), and the using-declarator
names the constructors of `c`. -/
def namesCtor (st : State) (c : Lookup.ClassId) (m : String) : Bool :=
  let f := classify { st := st, lookup := .own c } m
  f.injected && f.decl == some c

/-- One using-declarator at namespace or block scope, with terminal name `m`, after the lookup for it found
`f` (`member`: the class its nested-name-specifier names, if it names one): nothing found is ill-formed
([basic.lookup.general]/1), and so is a namespace ([namespace.udecl]/6). Each declaration it names is checked
against the declarations of the innermost scope and those its earlier using-declarators name (/10, by their
kinds; semantic analysis compares the others). At its locus, immediately after it ([basic.scope.pdecl]/4), it
binds `m` in the innermost scope to those declarations, fixed there (/9): one `usingDecl` event for each, which a
search replaces by it ([basic.lookup.general]/3). Errors are reported at `ts`. -/
def usingDeclarator (st : State) (m : String) (f : Found) (member : Option Lookup.ClassId) (ts : List Token) :
    Except Err (UsingDecl × State) := do
  if f.ambiguous then fail ts (f.ambiguityMessage m) else
  if f.kind == .none then fail ts s!"no declaration of '{m}' is found by the lookup for the using-declarator ([namespace.udecl]/1, [basic.lookup.general]/1)" else
  if f.kind.isNamespace then fail ts s!"a using-declaration names the namespace '{m}', which it shall not ([namespace.udecl]/6)" else
  let named := f.named
  -- [namespace.udecl]/10: a declaration it names that potentially conflicts with a declaration of
  -- the scope it inhabits (whose host scope that is, [basic.scope.scope]/2; MODEL.md 14 [I]), or
  -- with one that an earlier using-declaration there names, unless both are functions; a
  -- using-declarator corresponds to no parameter ([basic.scope.scope]/4, [basic.scope.block]/2)
  let prior := classify { st := st, lookup := .innermost } m
  let direct := if prior.parent then [] else prior.named
  if named.any fun (_, k) => direct.any fun (_, k') => kindsConflict k k' == some true then
    fail ts (Lookup.usingNamesConflictMessage m) else
  if named.any fun (i, k) => prior.via.any fun (j, k') => i != j && kindsConflict k k' == some true then
    fail ts (Lookup.usingPairConflictMessage m) else
  let u : UsingDecl := { name := m, named := named.map (·.1.val), found := refOf f, member := member,
                         prior := refOf prior }
  pure (u, st.declareUsing m named)

/-- using-declaration after `using` ([namespace.udecl]), up to and including `;`, in a namespace or a block
scope: each using-declarator of the using-declarator-list in turn, as a sequence of using-declarations
(/1, footnote). A using-declarator names the set of declarations that qualified lookup for it finds (/1):
in the namespace its nested-name-specifier nominates ([namespace.qual]/1), in the enumeration it names (a
search of its scope, [basic.lookup.qual.general]/3), or in the class it names ([class.qual]/1), of which it
may name only an enumerator here (/7), accessible (/14); the classes and enumerations that would be
discarded are among them (/1). Nothing found is ill-formed ([basic.lookup.general]/1), and so is a
namespace (/6). Each declaration it names is checked against the declarations of the innermost scope and
those its earlier using-declarators name (/10, by their kinds; semantic analysis compares the others).
At its locus, immediately after it ([basic.scope.pdecl]/4), it binds its terminal name in the innermost
scope to those declarations, fixed there (/9): one `usingDecl` event for each, which a search replaces
by it ([basic.lookup.general]/3). It introduces no entity (MODEL.md 3). -/
def usingDeclaration (st : State) (ts : List Token) : Except Err ((List UsingDecl × State) × List Token) :=
  go st 1000 [] ts
where
  go (st : State) (fuel : Nat) (acc : List UsingDecl) (ts : List Token) : Except Err ((List UsingDecl × State) × List Token) :=
    match fuel with
    | 0 => fail ts "a using-declaration too long"
    | fuel + 1 => do
    if isKw "typename" ts then fail ts "a using-declarator with 'typename' is not in the reference yet" else
    match ← nestedName st ts with
    | none => match ts with
      | { tok := .ident n, .. } :: _ =>
        fail ts s!"'{n}': a using-declarator has a nested-name-specifier ([namespace.udecl]/1)"
      | _ => fail ts "expected a nested-name-specifier"
    | some (x, ts') =>
    match ts' with
    | { tok := .ident m, .. } :: rest => do
      if isPunct "..." rest then fail rest "a pack expansion in a using-declarator is not in the reference yet" else
      -- [namespace.udecl]/5: a using-declaration shall not name a template-id
      if isPunct "<" rest then fail rest s!"a using-declaration names a template-id ('{m}<'), which it shall not ([namespace.udecl]/5)" else
      let (f, member) ← (match x with
        | .ns sc => pure (classify { st := st, lookup := .inNs sc.id .all } m, none)
        | .ty (.enumT e) =>
          match Lookup.enumScopeOf st.log e with
          | some s => pure (classify { st := st, lookup := .inScope s } m, none)
          | none => fail ts' "the enumeration of the nested-name-specifier has no scope here"
        | .ty (.classT c) => do
          -- [class.qual]/1: the constructors of the class, which are class members
          if namesCtor st c m then fail ts' (Lookup.usingCtorMessage m) else
          let f := classify { st := st, lookup := .member c } m
          if f.ambiguous then fail ts' (f.ambiguityMessage m) else
          if f.kind == .none then fail ts' s!"no member named '{m}' is declared in the class before this point ([class.qual]/1)" else
          -- [namespace.udecl]/7: a class member other than an enumerator is named only by a
          -- member-declaration; semantic analysis checks that a member that is not a type is an
          -- enumerator
          if f.injected || f.kind.isType then
            fail ts' (Lookup.usingMemberMessage m) else
          -- [namespace.udecl]/14: every declaration named shall be accessible
          if !st.memberAccessible c m then
            fail ts' s!"the using-declarator names '{m}', which is not accessible here ([namespace.udecl]/14, [class.access.general]/4)" else
          pure ({ f with named := f.decls.map (·, f.kind) }, some c)
        | .ty _ => fail ts' "the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)"
        : Except Err (Found × Option Lookup.ClassId))
      let (u, st) ← usingDeclarator st m f member ts'
      if isPunct "," rest then go st fuel (u :: acc) (rest.drop 1)
      else do
        let (_, rest) ← expect ";" rest
        pure ((((u :: acc).reverse), st), rest)
    | { tok := .keyword "operator", .. } :: { tok := .punct "=", .. } :: rest =>
      if isPunct "..." rest then fail rest "a pack expansion in a using-declarator is not in the reference yet" else
      if isPunct "<" rest then fail rest "a using-declaration names a template-id ('operator=<'), which it shall not ([namespace.udecl]/5)" else
      match x with
      -- [namespace.udecl]/7: the assignment operators of a class, its copy assignment operator at least
      -- ([class.copy.assign]/2), are class members that are not enumerators
      | .ty (.classT _) => fail ts' (Lookup.usingMemberMessage "operator=")
      -- [over.assign]/1: an assignment operator is a non-static member function, so a search in a namespace or
      -- an enumeration finds none
      | .ns _ | .ty (.enumT _) => fail ts' Lookup.usingAssignNotMember
      | .ty _ => fail ts' "the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)"
    | { tok := .keyword "operator", .. } :: _ =>
      fail ts' "a using-declarator naming an operator function or a conversion function is not in the reference yet"
    | _ => fail ts' "expected an unqualified-id after the nested-name-specifier of the using-declarator"

/-- Whether class `b` is a base class of class `d` ([class.derived.general]/2), by the log's `define`
events (`Lookup.viewOf` over the records `readChain` reads). -/
def isBaseOf (st : State) (d b : Lookup.ClassId) : Bool :=
  (Lookup.viewOf (Query.run st.answer (Lookup.readChain d)) [] false).derived d b

/-- One using-declarator that is a member-declaration of class `cid` with access `acc`, at `place` and `line`,
with terminal name `m`, after the lookup for it found `f` (`cls`: the class its nested-name-specifier names, if
it names one, `base` whether that is a base class of `cid`; `inaccessible`, the declarations found that cannot
be named at its point, [namespace.udecl]/14): nothing found, a namespace (/6) and, without a base class, a type
(/3) are ill-formed. Each declaration it names must not be named by an earlier using-declarator of the class
(/8), nor potentially conflict, as far as kinds tell, with a member of the class or a declaration an earlier
using-declarator of the class names (/10; `kindsConflict`, semantic analysis comparing the others). At its
locus, immediately after it ([basic.scope.pdecl]/4), it binds `m` in the scope of the class to those
declarations: one `memberUsing` event for each. Errors are reported at `ts`. -/
def memberUsingDeclarator (st : State) (cid : Lookup.ClassId) (acc : Access) (place : Nat × Nat) (line : Nat)
    (m : String) (f : Found) (cls : Option Lookup.ClassId) (base : Bool) (inaccessible : List Nat) (ts : List Token) :
    Except Err (MemberUsing × State) := do
  if f.ambiguous then fail ts (f.ambiguityMessage m) else
  if f.kind == .none then fail ts s!"no declaration of '{m}' is found by the lookup for the using-declarator ([namespace.udecl]/1, [basic.lookup.general]/1)" else
  if f.kind.isNamespace then fail ts s!"a using-declaration names the namespace '{m}', which it shall not ([namespace.udecl]/6)" else
  let named := f.named
  -- [namespace.udecl]/3: without a base class, only enumerators: a type is none
  if !base && named.any (·.2 != .nonType) then fail ts (Lookup.memberUsingNotBase m) else
  -- the class's own members of the name, and the declarations its earlier using-declarators name
  let prior := classify { st := st, lookup := .innermost } m
  let own := prior.decls.map (·, prior.kind)
  -- [namespace.udecl]/8: a declaration named by two using-declarators of the class scope; for a member
  -- function semantic analysis decides it at the closing brace, after /11's hiding (`checkUsingDuplicates`)
  if named.any fun (i, _) => !st.memberFns.contains i && prior.via.any (·.1 == i) then
    fail ts (Lookup.memberUsingDuplicate m) else
  -- [namespace.udecl]/10, by the kinds (semantic analysis compares the declarations that are neither
  -- types nor namespaces)
  if named.any fun (_, k) => own.any fun (_, k') => kindsConflict k k' == some true then
    fail ts (Lookup.usingNamesConflictMessage m) else
  if named.any fun (i, k) => prior.via.any fun (j, k') => i != j && kindsConflict k k' == some true then
    fail ts (Lookup.usingPairConflictMessage m) else
  let u : MemberUsing := { name := m, access := acc, named := named.map (·.1.val), found := refOf f, cls := cls,
                           base := base, line := line, place := place, inaccessible := inaccessible }
  pure (u, st.declareMemberUsing cid acc m named)

/-- using-declaration after `using` as a member-declaration of class `cid` with access `acc`
([namespace.udecl]/3, /16), up to and including `;`: each using-declarator of the using-declarator-list
in turn (/1, footnote). Its lookup is qualified lookup from its point (/1): in the class its
nested-name-specifier names ([class.qual]/1, [class.member.lookup]), which must be a base class of the
current class unless the using-declarator names an enumerator (/3), in the enumeration it names, or in the
namespace it nominates (only enumerators, /3, which semantic analysis checks of declarations that are not
types); every declaration named accessible (/14). Nothing found, a namespace (/6) and a template-id (/5)
are ill-formed. Each declaration it names must not be named by an earlier using-declarator of the class
(/8), nor potentially conflict, as far as kinds tell, with a member of the class or a declaration an
earlier using-declarator of the class names (/10; `kindsConflict`, semantic analysis comparing the
others). At its locus, immediately after it ([basic.scope.pdecl]/4), it binds its terminal name in the
scope of the class to those declarations: one `memberUsing` event for each, which a search in the class
replaces by it ([basic.lookup.general]/3). It declares no member ([class.mem.general]/4). -/
def memberUsingDeclaration (st : State) (cid : Lookup.ClassId) (acc : Access) (place : Nat × Nat)
    (inh : List InheritCtors) (asg : List AssignUsing) (ts : List Token) :
    Except Err ((List MemberUsing × List InheritCtors × List AssignUsing × State) × List Token) :=
  go st 1000 [] inh asg ts
where
  go (st : State) (fuel : Nat) (out : List MemberUsing) (inh : List InheritCtors) (asg : List AssignUsing) (ts : List Token) :
      Except Err ((List MemberUsing × List InheritCtors × List AssignUsing × State) × List Token) :=
    match fuel with
    | 0 => fail ts "a using-declaration too long"
    | fuel + 1 => do
    if isKw "typename" ts then fail ts "a using-declarator with 'typename' is not in the reference yet" else
    let line := lineOf ts
    match ← nestedName st ts with
    | none => match ts with
      | { tok := .ident n, .. } :: _ =>
        fail ts s!"'{n}': a using-declarator has a nested-name-specifier ([namespace.udecl]/1)"
      | _ => fail ts "expected a nested-name-specifier"
    | some (x, ts') =>
    match ts' with
    | { tok := .ident m, .. } :: rest => do
      if isPunct "..." rest then fail rest "a pack expansion in a using-declarator is not in the reference yet" else
      -- [namespace.udecl]/5: a using-declaration shall not name a template-id
      if isPunct "<" rest then fail rest s!"a using-declaration names a template-id ('{m}<'), which it shall not ([namespace.udecl]/5)" else
      -- [class.qual]/1: the search in the class finds its injected-class-name, so the using-declarator
      -- names the constructors of the class ([namespace.udecl]/1); the class inherits them (/2), which binds
      -- no name: no event. Its nested-name-specifier names a direct base class (/3), whose constructors no
      -- other using-declarator of the class names (/8); no access check is performed (/14).
      let ctorOf : Option Lookup.ClassId := match x with
        | .ty (.classT c) => if namesCtor st c m then some c else none
        | _ => none
      match ctorOf with
      | some c =>
        if !(((st.cls? cid).map (·.bases.any (·.1 == c))).getD false) then fail ts' (Lookup.inheritNotDirect m) else
        if inh.any (·.base == c) then fail ts' (Lookup.inheritDuplicate m) else
        let inh := { base := c, line := line : InheritCtors } :: inh
        if isPunct "," rest then go st fuel out inh asg (rest.drop 1)
        else do
          let (_, rest) ← expect ";" rest
          pure (((out.reverse, inh, asg, st)), rest)
      | none =>
      let (f, cls, base) ← (match x with
        | .ns sc => pure (classify { st := st, lookup := .inNs sc.id .all } m, none, false)
        | .ty (.enumT e) =>
          match Lookup.enumScopeOf st.log e with
          | some s => pure (classify { st := st, lookup := .inScope s } m, none, false)
          | none => fail ts' "the enumeration of the nested-name-specifier has no scope here"
        | .ty (.classT c) => do
          let f := classify { st := st, lookup := .member c } m
          if f.ambiguous then fail ts' (f.ambiguityMessage m) else
          if f.kind == .none then fail ts' s!"no member named '{m}' is declared in the class before this point ([class.qual]/1)" else
          if f.injected then fail ts' "a member using-declarator naming an injected-class-name is not in the reference yet" else
          -- every declaration the search found ([namespace.udecl]/1: "class and enumeration declarations
          -- that would be discarded are merely ignored when checking for ambiguity", [basic.lookup.general]/4)
          pure (f, some c, isBaseOf st cid c)
        | .ty _ => fail ts' "the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)"
        : Except Err (Found × Option Lookup.ClassId × Bool))
      -- [namespace.udecl]/14: every declaration named shall be accessible; which are named, /11 leaving out
      -- base member functions that correspond to one of the class, semantic analysis decides
      let inaccessible := match cls with
        | some c => (st.inaccessible c m).map (·.val)
        | none => []
      let (u, st) ← memberUsingDeclarator st cid acc place line m f cls base inaccessible ts'
      if isPunct "," rest then go st fuel (u :: out) inh asg (rest.drop 1)
      else do
        let (_, rest) ← expect ";" rest
        pure (((u :: out).reverse, inh, asg, st), rest)
    | { tok := .punct "~", .. } :: _ =>
      fail ts' "a using-declarator names a destructor, which has no name, so no lookup finds it ([namespace.udecl]/4, note; [class.dtor]/1)"
    -- an operator-function-id ([namespace.udecl]/1, [over.oper.general]/1): `operator=`, which names the
    -- assignment operators the search in the class finds, its implicitly declared ones included
    -- ([class.copy.assign]/2, /4), which have no events: no event, the set taken by semantic analysis from
    -- the complete class (`AssignUsing`); the nested-name-specifier names a base class (/3)
    | { tok := .keyword "operator", .. } :: { tok := .punct "=", .. } :: rest =>
      if isPunct "..." rest then fail rest "a pack expansion in a using-declarator is not in the reference yet" else
      if isPunct "<" rest then fail rest "a using-declaration names a template-id ('operator=<'), which it shall not ([namespace.udecl]/5)" else
      match x with
      | .ty (.classT c) =>
        if !isBaseOf st cid c then fail ts' (Lookup.memberUsingNotBase "operator=") else
        let asg := { base := c, access := acc, line := line : AssignUsing } :: asg
        if isPunct "," rest then go st fuel out inh asg (rest.drop 1)
        else do
          let (_, rest) ← expect ";" rest
          pure (((out.reverse, inh, asg, st)), rest)
      -- [over.assign]/1: an assignment operator is a non-static member function, so a search in a namespace or
      -- an enumeration finds none
      | .ns _ | .ty (.enumT _) => fail ts' Lookup.usingAssignNotMember
      | .ty _ => fail ts' "the nested-name-specifier of a using-declarator names a namespace, a class or an enumeration ([namespace.udecl]/1)"
    | { tok := .keyword "operator", .. } :: _ =>
      fail ts' "a member using-declarator naming an operator function or a conversion function is not in the reference yet"
    | _ => fail ts' "expected an unqualified-id after the nested-name-specifier of the using-declarator"

/-! ### Using-enum-declarations ([enum.udecl]) -/

/-- [enum.udecl]/1: the message for a using-enum-declarator whose type-only lookup finds no type. -/
def usingEnumNoType (m : String) : String :=
  s!"no type named '{m}' is found by the type-only lookup for the using-enum-declarator ([enum.udecl]/1, [basic.lookup.general]/1, /4)"

/-- using-enum-declarator after `using enum`, up to and including the `;` of its using-enum-declaration
([enum.udecl]): the enumeration it designates and that enumeration's scope. It names the set of declarations
type-only lookup finds for it (/1; [basic.lookup.general]/4: only types are considered): unqualified lookup
for an identifier ([basic.lookup.unqual]), qualified lookup in the namespace or class its
nested-name-specifier names for a qualified one ([basic.lookup.qual]: `inNs(s, types)`, `memberTypes(c)`,
the member's access checked, [class.access.general]/4), so a variable, function or data member of the name
does not hide the enumeration (/1's example `int E; using enum E;`), and a typedef-name designates the type
it denotes (`using F = E; using enum F;`). Nothing found is ill-formed ([basic.lookup.general]/1), and so is a
type that is not an enumeration (/1: "a non-dependent type with a reachable enum-specifier"; every
enumeration of the subset has its enum-specifier before any point that can name it, opaque-enum-declarations
not being in the reference yet). A simple-template-id and a splice-type-specifier stop. -/
def usingEnumDeclarator (st : State) (ts : List Token) : Except Err ((Lookup.EnumId × Lookup.ScopeId) × List Token) := do
  let templ := "a using-enum-declarator that is a simple-template-id is not in the reference yet"
  if isPunct "[:" ts then fail ts "a using-enum-declarator that is a splice-type-specifier is not in the reference yet" else
  let ((t, n), rest) ← (if startsNested ts then do
      match ← nestedName st ts with
      | some (x, ts'@({ tok := .ident m, .. } :: rest)) =>
        if isPunct "<" rest then fail rest templ else
        match x with
        | .ty (.classT c) =>
          let f := classify { st := st, lookup := .memberTypes c } m
          if f.ambiguous then fail ts' (f.ambiguityMessage m) else
          match f.kind with
          | .type t _ _ =>
            if !st.memberTypeAccessible c m then fail ts' s!"'{m}' is a private or protected member" else pure ((t, m), rest)
          | _ => fail ts' (usingEnumNoType m)
        | .ns sc =>
          let f := classify { st := st, lookup := .inNs sc.id .types } m
          if f.ambiguous || f.nsAmbiguous then fail ts' (f.ambiguityMessage m) else
          match f.kind with
          | .type t _ _ => pure ((t, m), rest)
          | _ => fail ts' (usingEnumNoType m)
        -- an enumeration's scope declares only enumerators
        | .ty _ => fail ts' (usingEnumNoType m)
      | some (_, ts') => fail ts' "expected an identifier after the nested-name-specifier of the using-enum-declarator"
      | none => fail ts "the nested-name-specifier of the using-enum-declarator names no namespace or type ([basic.lookup.qual.general]/1)"
    else match ts with
      | { tok := .ident m, .. } :: rest =>
        if isPunct "<" rest then fail rest templ else
        let f := classify { st := st, lookup := .typeOnly } m
        if f.ambiguous then fail ts (f.ambiguityMessage m) else
        match f.kind with
        | .type t _ _ => if f.inaccessible then fail ts s!"'{m}' is a private or protected member" else pure ((t, m), rest)
        | _ => fail ts (usingEnumNoType m)
      | _ => fail ts "expected a using-enum-declarator" : Except Err ((Ty × String) × List Token))
  match t with
  | .enumT e =>
    match Lookup.enumScopeOf st.log e with
    | some s => do
      let (_, rest) ← expect ";" rest
      pure ((e, s), rest)
    | none => fail ts "the enumeration of the using-enum-declarator has no scope here"
  | _ => fail ts s!"the using-enum-declarator '{n}' designates a type that is not an enumeration ([enum.udecl]/1: a non-dependent type with a reachable enum-specifier)"

/-- The enumerators of the enumeration whose scope is `s`, in the order of its enumerator-list, each with the
declaration that binds its name in that scope ([basic.scope.enum]/1): the log's answer to the read
`declsIn(s)`, through the classification query (`.enumerators`). -/
def enumeratorsOf (st : State) (s : Lookup.ScopeId) : List (Lookup.EventId × String) :=
  (classify { st := st, lookup := .enumerators s } "").enumerators

/-- using-enum-declaration after `using enum` ([enum.udecl]), up to and including `;`, in a namespace or a
block scope ([dcl.pre]/1: a block-declaration): equivalent to a using-declaration for each enumerator of the
enumeration its using-enum-declarator designates (/2), in the order of the enumerator-list: the
using-declarator `E::a` for the enumerator `a`, whose lookup is the search of the enumeration's scope
([basic.lookup.qual.general]/3, `inScope`), so the declaration it names is the enumerator's in that scope, with
the checks of [namespace.udecl]/10 (`usingDeclarator`). [I] Their loci are immediately after the
using-enum-declaration ([basic.scope.pdecl]/4 for each equivalent using-declarator; nothing is between them). -/
def usingEnumDeclaration (st : State) (ts : List Token) : Except Err ((List UsingDecl × State) × List Token) := do
  let ((_, s), rest) ← usingEnumDeclarator st ts
  let (us, st) ← (enumeratorsOf st s).foldlM (fun (acc, st) (_, m) => do
      let (u, st) ← usingDeclarator st m (classify { st := st, lookup := .inScope s } m) none ts
      pure (u :: acc, st)) ([], st)
  pure ((us.reverse, st), rest)

/-- using-enum-declaration after `using enum` as a member-declaration of class `cid` with access `acc`
([class.mem.general]/1), up to and including `;`: equivalent to a member using-declaration for each enumerator
(/2), each a using-declarator `E::a` naming an enumerator, which needs no base class ([namespace.udecl]/3), with
the access of the member-declaration (/16) and the checks of /8 and /10 (`memberUsingDeclarator`); the
enumerators are available via member lookup (/3, note). [I] /14: the enumerators are named through the
enumeration's scope, which no class search makes, so no access check applies to them beyond that of the
enumeration's name, checked by the declarator's lookup. -/
def memberUsingEnumDeclaration (st : State) (cid : Lookup.ClassId) (acc : Access) (place : Nat × Nat) (ts : List Token) :
    Except Err ((List MemberUsing × State) × List Token) := do
  let line := lineOf ts
  let ((_, s), rest) ← usingEnumDeclarator st ts
  let (us, st) ← (enumeratorsOf st s).foldlM (fun (acc', st) (_, m) => do
      let (u, st) ← memberUsingDeclarator st cid acc place line m (classify { st := st, lookup := .inScope s } m) none false [] ts
      pure (u :: acc', st)) ([], st)
  pure ((us.reverse, st), rest)

/-- Whether the tokens begin a namespace-alias-definition: `namespace identifier =`. -/
def isNamespaceAlias : List Token → Bool
  | { tok := .keyword "namespace", .. } :: { tok := .ident _, .. } :: { tok := .punct "=", .. } :: _ => true
  | _ => false

/-- The decl-specifiers ([dcl.spec.general]/1) the subset does not model yet outside the places
that take them (`static` and `inline` on members, `explicit` on constructors): a declaration that
starts with one is rejected as not in the reference yet, not read as an expression. -/
def laterSpecifiers : List String :=
  ["volatile", "static", "extern", "inline", "constexpr", "auto", "register", "thread_local", "decltype",
   "typename", "consteval", "constinit", "mutable", "virtual", "friend", "alignas"]

/-- The keywords a decl-specifier-seq may have before a `static` the subset takes ([dcl.spec.general]/1:
the decl-specifiers in any order; MODEL.md 14 [I]): `const`, the simple-type-specifiers that are keywords,
and the other storage-class-specifiers and `typedef`, which [dcl.stc]/1 then rejects beside it. -/
def staticScan : List String := typeKeywords ++ ["const", "extern", "mutable", "thread_local", "typedef"]

/-- A declaration whose leading keywords, all of `staticScan`, include `static` ([dcl.stc]/4): its tokens
without that `static`. A `static` after a type name or a class-key stays where it is (and stops). -/
def takeStatic : List Token → Option (List Token)
  | { tok := .keyword "static", .. } :: rest => some rest
  | t@{ tok := .keyword k, .. } :: rest => if staticScan.contains k then (takeStatic rest).map (t :: ·) else none
  | _ => none

/-- The leading keywords of a decl-specifier-seq that `takeStatic` reads past. -/
def leadingKeywords : List Token → List String
  | { tok := .keyword k, .. } :: rest => if k == "static" || staticScan.contains k then k :: leadingKeywords rest else []
  | _ => []

/-- [dcl.stc]/1, /4: what a declaration with `static` cannot have, after `takeStatic` took it: a second
storage-class-specifier other than `thread_local`, `typedef`, or a form that declares no variable, function
or anonymous union. -/
def staticChecks (ts : List Token) : Except Err Unit :=
  let ks := leadingKeywords ts
  if ks.any (["static", "extern", "mutable"].contains ·) then
    fail ts "at most one storage-class-specifier in a decl-specifier-seq, thread_local aside ([dcl.stc]/1)"
  else if ks.contains "typedef" then fail ts "a storage-class-specifier with the typedef specifier ([dcl.stc]/1)"
  else if isKw "using" ts || isKw "namespace" ts || isKw "inline" ts && isKw "namespace" (ts.drop 1) || isPunct ";" ts then
    fail ts "'static' applies only to the declaration of a variable, a function or an anonymous union ([dcl.stc]/4)"
  else pure ()

/-- [dcl.stc]/1: the message for `static` in a simple-declaration without init-declarators that is not an
anonymous union. -/
def staticNoDeclarator : String :=
  "'static' in a declaration without init-declarators, which only an anonymous union may be ([dcl.stc]/1, /4)"

/-- [class.static.general]/2: the message for `static` on a member declared outside its class. -/
def staticMemberOutside : String :=
  "'static' on a declaration of a member outside the member-specification of its class ([class.static.general]/2)"

/-- The keywords a decl-specifier-seq may have beside a `constexpr` or an `inline` the subset takes
([dcl.spec.general]/1: the decl-specifiers in any order): `static` and those of `staticScan`. -/
def specScan : List String := "static" :: staticScan

/-- The `constexpr` and `inline` specifiers among the leading keywords of a declaration, all of `specScan`
([dcl.constexpr]/1, [dcl.inline]/1): how many of each there are, and the tokens without them. A `constexpr` or
an `inline` after a type name or a class-key stays where it is (and stops). -/
def takeSpecs : List Token → Nat × Nat × List Token
  | t@{ tok := .keyword k, .. } :: rest =>
    if k == "constexpr" then let (c, i, r) := takeSpecs rest; (c + 1, i, r)
    else if k == "inline" then let (c, i, r) := takeSpecs rest; (c, i + 1, r)
    else if specScan.contains k then let (c, i, r) := takeSpecs rest; (c, i, t :: r)
    else (0, 0, t :: rest)
  | ts => (0, 0, ts)

/-- [dcl.constexpr]/1: the message for `constexpr` on a declaration that is neither the definition of a
variable nor the declaration of a function. -/
def constexprNotVariable : String :=
  "'constexpr' applies only to the definition of a variable or the declaration of a function ([dcl.constexpr]/1)"

/-- [dcl.inline]/1: the message for `inline` on a declaration of neither a function nor a variable. -/
def inlineNotVariable : String :=
  "'inline' applies only to the declaration of a function or a variable ([dcl.inline]/1)"

/-- [dcl.inline]/1: the message for `inline` on a block scope declaration. -/
def inlineInBlock : String :=
  "'inline' on a block scope declaration ([dcl.inline]/1)"

/-- The stop for an immediate function ([dcl.constexpr]/2, [expr.const.imm]), outside the subset (S51; before S51
every constexpr function stopped, "a constexpr function is not in the reference yet"). -/
def immediateFunction : String :=
  "an immediate function is not in the reference yet"

/-- [dcl.spec.general]/2: the message for two of `constexpr`, `consteval` and `constinit`. -/
def constexprTwice : String :=
  "at most one of 'constexpr', 'consteval' and 'constinit' in a decl-specifier-seq ([dcl.spec.general]/2)"

/-- [dcl.constexpr]/2, [dcl.spec.general]/2: a declaration whose leading keywords (those of `specScan`, `constexpr`,
`inline`, `explicit` and `virtual`) include `consteval`: ill-formed beside `constexpr`, otherwise an immediate function
or a misplaced `consteval`, which stops (S51). Nothing for the others. -/
def immediateCheck (ts : List Token) : Except Err Unit :=
  let rec keys : List Token → List String
    | { tok := .keyword k, .. } :: rest =>
      if specScan.contains k || ["constexpr", "consteval", "inline", "explicit", "virtual"].contains k then k :: keys rest else []
    | _ => []
  let ks := keys ts
  if !ks.contains "consteval" then pure ()
  else if ks.contains "constexpr" || ks.count "consteval" > 1 then fail ts constexprTwice
  else fail ts immediateFunction

/-- [dcl.spec.general]/2, [dcl.constexpr]/1, [dcl.inline]/1: what a declaration with `cx` `constexpr` and
`inl` `inline` specifiers among its leading keywords cannot have, after `takeSpecs` took them: a second
one, or `typedef`, which declares neither a variable nor a function. -/
def specChecks (cx inl : Nat) (ts : List Token) : Except Err Unit :=
  -- whether the declaration has an initializer: a `=` or a `{` before its `;`, outside parentheses
  let rec initialized : Nat → List Token → Bool
    | _, [] => false
    | d, { tok := .punct "(", .. } :: rest => initialized (d + 1) rest
    | d, { tok := .punct ")", .. } :: rest => initialized (d - 1) rest
    | d, { tok := .punct p, .. } :: rest =>
      if d == 0 && (p == "=" || p == "{") then true else if d == 0 && p == ";" then false else initialized d rest
    | d, _ :: rest => initialized d rest
  if cx > 1 then fail ts "at most one of 'constexpr', 'consteval' and 'constinit' in a decl-specifier-seq ([dcl.spec.general]/2)"
  else if inl > 1 then fail ts "at most one 'inline' in a decl-specifier-seq ([dcl.spec.general]/2)"
  else if (leadingKeywords ts).contains "typedef" then fail ts (if cx > 0 then constexprNotVariable else inlineNotVariable)
  -- [basic.def]/2: a declaration with `extern` and neither an initializer nor a function-body is not a
  -- definition (`extern constexpr int memsz;`, [dcl.constexpr]/1's example)
  else if cx > 0 && (leadingKeywords ts).contains "extern" && !initialized 0 ts then
    fail ts "'constexpr' on a declaration with 'extern' and no initializer, which is not a definition ([dcl.constexpr]/1, [basic.def]/2)"
  else pure ()

/-- The `constexpr` and `inline` of a declaration ([dcl.constexpr]/1, [dcl.inline]/1), taken from its
leading keywords by `takeSpecs` and checked by `specChecks` when what follows starts a type (`starts`), or
(`qualified`) a qualified name; otherwise neither, and the tokens as they were, which stop. -/
def leadingSpecs (starts : List Token → Bool) (ts : List Token) : Except Err (Bool × Bool × List Token) :=
  match takeSpecs ts with
  | (0, 0, _) => pure (false, false, ts)
  | (cx, inl, ts') => do
    specChecks cx inl ts'
    pure (if starts ts' then (cx > 0, inl > 0, ts') else (false, false, ts))

/-- [dcl.constexpr]/1, [dcl.inline]/1: a declaration with `constexpr` (`cx`) or `inline` (`inl`) whose
decl-specifier-seq defines a class or an enumeration declares a variable only by a declarator, at `ts` after
the specifier: without one (`;`), or as a typedef declaration (`td`, or `typedef` here), it declares neither a
variable nor a function; on an anonymous union variable (`anon`) either is not in the reference yet (Clang 21
rejects it, GCC 16 accepts it). -/
def definedSpecChecks (cx inl anon td : Bool) (ts : List Token) : Except Err Unit :=
  if !cx && !inl then pure ()
  else if td || isKw "typedef" ts then fail ts (if cx then constexprNotVariable else inlineNotVariable)
  else if isPunct ";" ts then
    if anon then fail ts "'constexpr' or 'inline' on an anonymous union is not in the reference yet"
    else fail ts (if cx then constexprNotVariable else inlineNotVariable)
  else pure ()

/-- The declarations the subset does not model yet, by the keyword they start with, and what to
call them ([dcl.pre]/1, [namespace.def], [temp.pre], [dcl.pre]/10, [dcl.asm], [module.interface]). -/
def laterDeclarations : List (String × String) :=
  [("template", "a template declaration"), ("asm", "an asm-declaration"),
   ("export", "an export-declaration"), ("concept", "a concept definition")]

/-- What the tokens start that the subset does not model yet at the start of a declaration or a
statement, if anything: a declaration of `laterDeclarations`, or an attribute ([dcl.attr.grammar]/1).
Namespace-definitions and namespace-alias-definitions, `inline namespace` included, are recognized
where they start, before it is asked. -/
def laterDeclaration : List Token → Option String
  | { tok := .keyword k, .. } :: rest =>
    if k == "extern" && isKw "template" rest then some "an explicit instantiation"
    else (laterDeclarations.lookup k)
  | { tok := .punct "[", .. } :: { tok := .punct "[", .. } :: _ => some "an attribute"
  | _ => none

/-- The text of an unevaluated-string ([lex.string.uneval]/2): its code units in the ordinary literal encoding,
without the terminating null, as UTF-8. -/
def unevaluatedText (s : Lex.StrLit) : String :=
  let bytes := (s.units.dropLast).map (fun u => UInt8.ofNat u)
  (String.fromUTF8? (ByteArray.mk bytes.toArray)).getD (String.ofList (s.units.dropLast.map Char.ofNat))

/-- [dcl.pre]/12: the message for a static_assert-message that is a string-literal with an encoding-prefix, not
an unevaluated-string ([lex.string.uneval]/1), so an expression `M`, of array type, without `M.size()`. -/
def staticAssertPrefix : String :=
  "a static_assert-message that is a string-literal with an encoding-prefix is not an unevaluated-string ([lex.string.uneval]/1), and as an expression it has no member 'size' ([dcl.pre]/12)"

/-- [stmt.pre]/1: the message for a static_assert-declaration as an init-statement. -/
def forInitStaticAssert : String :=
  "an init-statement is an expression-statement, a simple-declaration or an alias-declaration, not a static_assert-declaration ([stmt.pre]/1)"

def startsType (st : State) : List Token → Bool
  | { tok := .keyword k, .. } :: _ =>
    typeKeywords.contains k || k == "const" || k == "enum" || k == "struct" || k == "class" || k == "union" ||
    laterSpecifiers.contains k
  -- `C::n` and `N::n` start a type when they name one; otherwise it is a qualified-id
  | ts@({ tok := .ident _, .. } :: { tok := .punct "::", .. } :: _)
  | ts@({ tok := .punct "::", .. } :: { tok := .ident _, .. } :: _) =>
    match qualifiedType { st with any := true } ts with
    | .ok (some _) => true
    | _ => false
  | { tok := .ident n, .. } :: _ => (typeNamed st n).isSome
  | _ => false

/-- After a type name, possibly qualified, or a type keyword: whether a braced-init-list follows, so that the tokens
are an explicit type conversion in functional notation ([expr.type.conv]/1: `T{...}`, `N::T{...}`, `int{...}`). -/
def braceCastAt : List Token → Bool
  | { tok := .keyword k, .. } :: rest => typeKeywords.contains k && isPunct "{" rest
  | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: rest => braceCastAt.name rest
  | { tok := .ident _, .. } :: rest => braceCastAt.name rest
  | _ => false
where
  name : List Token → Bool
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: rest => name rest
    | ts => isPunct "{" ts

/-- [dcl.ambig.res]/1: whether the tokens after a declarator's `(` could be a parameter-declaration-clause, which
makes the declaration a function's: `)`, `...` or a decl-specifier, but not a type name followed by a
braced-init-list (`Q q(M{1});`, an explicit type conversion: no parameter-declaration has a `{` after its
decl-specifiers; before S44 called ill-formed, "expected ')'", a bug). -/
def startsParams (st : State) (ts : List Token) : Bool :=
  isPunct ")" ts || isPunct "..." ts || (startsType st ts && !braceCastAt ts)

/-- The type a combination of simple-type-specifiers designates ([dcl.type.simple]/3, table). -/
def basicOf (ks : List String) : Option Basic :=
  let n (k : String) := ks.count k
  let only (allowed : List String) := ks.all allowed.contains
  let sign := n "signed" + n "unsigned"
  if sign > 1 || n "signed" > 1 || n "unsigned" > 1 then none
  else
    let u := n "unsigned" == 1
    let s := n "signed" == 1
    if ks == ["void"] then some .void
    else if ks == ["bool"] then some .bool
    else if ks == ["float"] then some .float
    else if ks == ["double"] then some .double
    else if n "long" == 1 && n "double" == 1 && ks.length == 2 then some .longDouble
    else if ks == ["wchar_t"] then some .wchar
    else if ks == ["char8_t"] then some .char8
    else if ks == ["char16_t"] then some .char16
    else if ks == ["char32_t"] then some .char32
    else if n "char" == 1 && only ["char", "signed", "unsigned"] then
      some (if u then .uchar else if s then .schar else .char)
    else if n "short" == 1 && n "int" ≤ 1 && only ["short", "int", "signed", "unsigned"] then
      some (if u then .ushort else .short)
    else if n "long" == 2 && n "int" ≤ 1 && only ["long", "int", "signed", "unsigned"] then
      some (if u then .ullong else .llong)
    else if n "long" == 1 && n "int" ≤ 1 && only ["long", "int", "signed", "unsigned"] then
      some (if u then .ulong else .long)
    else if n "long" == 0 && n "int" ≤ 1 && only ["int", "signed", "unsigned"] && !ks.isEmpty then
      some (if u then .uint else .int)
    else none

/-- The top-level const of a declarator's type `t` whose decl-specifier-seq and ptr-operators give it `c`:
none for an array type, whose const is in its elements ([basic.type.qualifier]/3), or a reference type,
where a const a typedef-name introduces is ignored ([dcl.ref]/1). -/
def topConst (c : Bool) (t : Ty) : Bool :=
  match t with
  | .array .. | .ref .. => false
  | _ => c

/-- Whether the elements of an array type are const: an array of arrays has the const of its elements'
elements ([basic.type.qualifier]/3); false for other types. -/
def elemConst : Ty → Bool
  | .array c _ _ => c
  | _ => false

/-- [basic.type.qualifier]/3: `const` applied to an array type attaches to its elements, so `const` over an
array type is the array of const elements (each bound's, for an array of arrays); other types unchanged. -/
def constOver : Ty → Ty
  | .array _ e n => .array true (constOver e) n
  | t => t

/-- The type `const` (`c`) over `t` as a decl-specifier-seq gives it: the const of an array type in its
elements ([basic.type.qualifier]/3), so the top-level const is false there; S93: none over a function type, a
typedef-name's (`const F`), where "the cv-qualifiers are ignored" ([dcl.fct]/12); otherwise `(c, t)`. -/
def qualify (c : Bool) (t : Ty) : Bool × Ty :=
  match t with
  | .array .. => (false, if c then constOver t else t)
  | .func .. => (false, t)
  | _ => (c, t)

/-- [dcl.constexpr]/6: "A constexpr specifier used in an object declaration declares the object as const":
a variable declared `constexpr`, an object of non-reference type const as if `const` qualified it at its
top level, an array's const in its elements ([basic.type.qualifier]/3); a reference is not an object
([dcl.ref]/1, MODEL.md 14). -/
def constexprObj (d : VarDecl) : VarDecl :=
  match d.ty with
  | .ref .. => { d with constexpr := true }
  | .array .. => { d with constexpr := true, ty := constOver d.ty }
  | _ => { d with constexpr := true, const := true }

/-- A declared variable with the leading specifiers of its declaration: `static`, `constexpr` (`cx`,
`constexprObj`) and `inline`. -/
def withSpecs (stat cx inl : Bool) (d : VarDecl) : VarDecl :=
  let d := { d with static := stat, inline := inl }
  if cx then constexprObj d else d

/-- S77: [dcl.align]/1: the message for an alignment-specifier appertaining to `what` (`alignNotHere`'s text, for `declSpecs`). -/
def alignNotHereEarly (what : String) : String :=
  s!"an alignment-specifier appertains to {what}, but it may be applied only to a variable, a class data member that is not a bit-field, or a class ([dcl.align]/1)"

/-- decl-specifier-seq restricted to type specifiers and `const`: (const, type). The type
is a combination of keywords, or one type name ([dcl.type.simple]), or `enum` and the
name of an enumeration ([dcl.type.elab]). A type alias of a const-qualified type gives its const
(`nc`), with the `const` of the decl-specifier-seq or without it, redundant cv-qualifications being
ignored ([dcl.type.cv]/1), and `const` over an array type is in its elements (`qualify`). -/
def declSpecs (st : State) (ts : List Token) (ks : List String) (c : Bool) (named : Option Ty := none) (nc : Bool := false) :
    Except Err ((Bool × Ty) × List Token) :=
  let finish : Except Err ((Bool × Ty) × List Token) :=
    match named, basicOf ks with
    | some t, _ => if ks.isEmpty then .ok (qualify (c || nc) t, ts) else fail ts "invalid combination of type specifiers"
    | none, some b => .ok ((c, .basic b), ts)
    | none, none => fail ts "invalid combination of type specifiers"
  -- the name in an elaborated-type-specifier: type-only lookup ([basic.lookup.elab]/1), or a
  -- qualified name; a typedef-name there is ill-formed ([dcl.type.elab]/6)
  let elabName (ts : List Token) : Except Err (Option ((Ty × Bool) × List Token)) :=
    match ts with
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ => do
      -- [basic.lookup.elab]/2: a qualified terminal name is looked up type-only, and must find a type-name
      match ← qualifiedType st ts true with
      | some ((t, td, _), rest) => .ok (some ((t, td), rest))
      | none => fail ts "the qualified name of the elaborated-type-specifier names no type: its type-only lookup finds no previously declared type-name ([basic.lookup.elab]/2)"
    | { tok := .ident n, .. } :: rest => do checkFound st ts true; .ok ((typeEntry st n).map (·, rest))
    | _ => .ok none
  match _hts : ts with
  | { tok := .keyword "enum", line := l, .. } :: rest@({ tok := .punct "::", .. } :: { tok := .ident n, .. } :: _)
  | { tok := .keyword "enum", line := l, .. } :: rest@({ tok := .ident n, .. } :: _) =>
    match elabName rest with
    | .error e => .error e
    | .ok (some ((.enumT id, td), rest)) =>
      if td then .error s!"line {l}: a typedef-name after 'enum'"
      else if _h : ks.isEmpty && named.isNone && rest.length < ts.length then declSpecs st rest ks c (some (.enumT id))
      else .error s!"line {l}: invalid combination of type specifiers"
    | .ok _ => .error s!"line {l}: '{n}' does not name an enumeration"
  | { tok := .keyword k, line := l, .. } :: rest =>
    if k == "struct" || k == "class" || k == "union" then
      -- elaborated-type-specifier: the class-key agrees in kind with a class ([dcl.type.elab]/7):
      -- `union` for a union, `struct` or `class` for another class
      match _hr : rest with
      | { tok := .punct "::", .. } :: { tok := .ident n, .. } :: _
      | { tok := .ident n, .. } :: _ =>
        match elabName rest with
        | .error e => .error e
        | .ok (some ((.classT id, td), rest')) =>
          if td then .error s!"line {l}: a typedef-name after '{k}'"
          else if (k == "union") != st.isUnion id then .error s!"line {l}: the class-key '{k}' does not agree with the class"
          else if _h : ks.isEmpty && named.isNone && rest'.length < ts.length then declSpecs st rest' ks c (some (.classT id))
          else .error s!"line {l}: invalid combination of type specifiers"
        | .ok (some _) => .error s!"line {l}: '{n}' does not name a class"
        | .ok none => .error s!"line {l}: an elaborated type specifier that declares a class is not in the reference yet"
      -- S77: an elaborated-type-specifier with an attribute-specifier-seq other than `class-key attribute-specifier-seq
      -- identifier ;` ([dcl.type.elab]/3); a class-specifier's class-head is taken at the start of a declaration
      | { tok := .keyword "alignas", .. } :: _ =>
        .error s!"line {l}: an elaborated-type-specifier other than 'class-key attribute-specifier-seq identifier ;' shall not have an attribute-specifier-seq ([dcl.type.elab]/3)"
      | _ => .error s!"line {l}: a class defined other than at the start of a declaration is not in the reference yet"
    else if k == "const" then
      if c then .error s!"line {l}: duplicate 'const'" else declSpecs st rest ks true named nc
    else if typeKeywords.contains k then
      if named.isSome then .error s!"line {l}: invalid combination of type specifiers"
      else declSpecs st rest (ks ++ [k]) c named nc
    else if k == "enum" then
      -- S77: an enum-head's attribute-specifier-seq appertains to the enumeration ([dcl.enum]/1), which [dcl.align]/1 does not
      -- allow
      if isKw "alignas" rest || ((isKw "class" rest || isKw "struct" rest) && isKw "alignas" (rest.drop 1)) then
        .error s!"line {l}: {alignNotHereEarly "an enumeration ([dcl.enum]/1)"}"
      else .error s!"line {l}: an enumeration defined other than at the start of a declaration is not in the reference yet"
    else if k == "virtual" then
      -- [dcl.fct.spec]/2: `virtual` only in the first declaration of a non-static member function,
      -- which is in its class's member-specification; there, after other decl-specifiers, it is not
      -- in the reference yet
      match st.scopes.head? with
      | some { region := .cls _, .. } => .error s!"line {l}: 'virtual' after a type specifier is not in the reference yet"
      | _ => .error s!"line {l}: 'virtual' outside a member-specification"
    -- S77: an attribute-specifier-seq after decl-specifiers appertains to the type they determine ([dcl.spec.general]/1); at the
    -- start of a declaration the parser takes alignment-specifiers before `declSpecs` where they may appertain to an entity
    else if k == "alignas" then
      if ks.isEmpty && named.isNone && !c then .error s!"line {l}: {alignNotHereEarly "no variable, class data member or class declared here (after a decl-specifier, to the type, [dcl.spec.general]/1)"}"
      else .error s!"line {l}: {alignNotHereEarly "the type determined by the preceding decl-specifiers ([dcl.spec.general]/1)"}"
    else if laterSpecifiers.contains k || k == "typedef" then
      .error s!"line {l}: '{k}' is not in the reference yet"
    else finish
  | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
  | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ =>
    -- a qualified type name, [dcl.type.simple]; otherwise the declarator-id of a member
    if !ks.isEmpty || named.isSome then finish
    else match qualifiedType st ts with
      | .error e => .error e
      | .ok (some ((t, _, k), rest)) => if _h : rest.length < ts.length then declSpecs st rest ks c (some t) k else finish
      | .ok none => finish
  | { tok := .ident n, .. } :: rest =>
    match typeNamed st n with
    | some (k, t) =>
      if ks.isEmpty && named.isNone then
        match checkFound st ts with
        | .error e => .error e
        | .ok _ => declSpecs st rest ks c (some t) k
      else finish
    | none =>
      -- no type specifier yet: a name whose lookup set is invalid ([class.member.lookup]/6)
      if ks.isEmpty && named.isNone then
        match checkAmbiguous st ts with
        | .error e => .error e
        | .ok _ => finish
      else finish
  | _ => finish
termination_by ts.length
decreasing_by all_goals (simp_wf; try simp_all); all_goals omega

/-- [dcl.ref]/7: the type `&` over `c t` creates, `spec` when `t` is the type the decl-specifier-seq gives (a reference type
there is a typedef-name's, the subset having no decltype-specifier): a typedef-name denoting a reference type `TR` to `T`,
"an attempt to create the type 'lvalue reference to cv TR' creates the type 'lvalue reference to T'" (reference collapsing;
the cv-qualifiers ignored, [dcl.ref]/1). A `&` over a reference type a ptr-operator formed is a reference to a reference,
which `checkTy` rejects ([dcl.ref]/5). -/
def refOver (spec c : Bool) (t : Ty) : Ty :=
  match t with
  | .ref c' u _ => if spec then .ref c' u false else .ref c t false
  | _ => .ref c t false

/-- [dcl.ref]/7 for `&&` (S90): over a typedef-name's reference type `TR` (`spec`), "an attempt to create the type 'rvalue
reference to cv TR' creates the type TR"; otherwise the rvalue reference to `c t` ([dcl.ref]/2), a reference to a reference
over a ptr-operator's reference type, which `checkTy` rejects ([dcl.ref]/5). -/
def rrefOver (spec c : Bool) (t : Ty) : Ty :=
  match t with
  | .ref .. => if spec then t else .ref c t true
  | _ => .ref c t true

/-- ptr-operator sequence: `*` with optional `const` ([dcl.ptr]), `&` and (S90) `&&` ([dcl.ref]).
Returns the type and whether the outermost level is const. `spec`: no ptr-operator has been applied yet (`refOver`). -/
def ptrOps (st : State) (ts : List Token) (c : Bool) (t : Ty) (spec : Bool := true) : (Bool × Ty) × List Token :=
  match _hts : ts with
  | { tok := .punct "*", .. } :: { tok := .keyword "const", .. } :: rest => ptrOps st rest true (.ptr c t) false
  | { tok := .punct "*", .. } :: rest => ptrOps st rest false (.ptr c t) false
  | { tok := .punct "&", .. } :: rest => ptrOps st rest false (refOver spec c t) false
  | { tok := .punct "&&", .. } :: rest => ptrOps st rest false (rrefOver spec c t) false
  -- [dcl.mptr]/2: nested-name-specifier `*`, where it designates a class (an inaccessible
  -- member type in it leaves the tokens to fail as a declarator)
  | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
  | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ =>
    match nestedName st ts with
    | .ok (some (.ty (.classT id), { tok := .punct "*", .. } :: rest)) =>
      if _h : rest.length < ts.length then
        if isKw "const" rest then ptrOps st (rest.drop 1) true (.memPtr id c t) false
        else ptrOps st rest false (.memPtr id c t) false
      else ((c, t), ts)
    | _ => ((c, t), ts)
  | _ => ((c, t), ts)
termination_by ts.length
decreasing_by all_goals (simp_wf; try simp_all); all_goals omega

/-- A balanced group of tokens from an opening `o` to its matching `c`, both included. -/
def group (o c : String) (depth : Nat) (acc : List Token) : List Token → Except Err (List Token × List Token)
  | [] => .error s!"expected '{c}'"
  | t :: rest =>
    if isPunct o [t] then group o c (depth + 1) (t :: acc) rest
    else if isPunct c [t] then
      if depth ≤ 1 then .ok ((t :: acc).reverse, rest) else group o c (depth - 1) (t :: acc) rest
    else group o c depth (t :: acc) rest

/-- The tokens after balanced groups `( ... )` and `[ ... ]`, as many as there are. -/
def afterGroups : Nat → List Token → List Token
  | 0, ts => ts
  | fuel + 1, ts =>
    if isPunct "(" ts then match group "(" ")" 0 [] ts with
      | .ok (_, rest) => afterGroups fuel rest
      | .error _ => ts
    else if isPunct "[" ts then match group "[" "]" 0 [] ts with
      | .ok (_, rest) => afterGroups fuel rest
      | .error _ => ts
    else ts

/-- Policy: nesting limit for expressions and statements. -/
def depthLimit : Nat := 4000

/-! ### Shapes of declarators, for [dcl.ambig.res]

Purely syntactic recognizers of the grammar of [dcl.decl.general]/1, [dcl.fct]/1 and [dcl.name]/1: names are told
apart only as type names or not (`startsType`, [stmt.ambig]/3: "the meaning of the names ... beyond whether they are
type-names or not, is not generally used"), nothing is declared, looked up beyond that or checked, and no state
changes. Each gives every reading of the tokens as the tokens after it, so that a construct "could possibly be" one
([dcl.ambig.res]/1, /2) when one reading is followed by what must follow it. Every reading consumes at least one token;
where the grammar makes a declarator optional, the caller adds the empty one. -/

/-- The tokens after a cv-qualifier-seq ([dcl.decl.general]/5). -/
def skipCv : List Token → List Token
  | { tok := .keyword "const", .. } :: rest => skipCv rest
  | { tok := .keyword "volatile", .. } :: rest => skipCv rest
  | ts => ts

/-- A nested-name-specifier of names, `::` first or not (`C::`, `::N::C::`), and what follows it; at least one name. -/
def nestedNames (ts : List Token) : Option (List Token) :=
  go false (if isPunct "::" ts then ts.drop 1 else ts)
where
  go (seen : Bool) : List Token → Option (List Token)
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: rest => go true rest
    | ts => if seen then some ts else none

/-- [dcl.decl.general]/5, ptr-operator: `*` cv-qualifier-seq, `&`, `&&`, or a nested-name-specifier `*`
cv-qualifier-seq (`C::*`); the tokens after it. -/
def ptrOperatorRest (ts : List Token) : Option (List Token) :=
  match ts with
  | { tok := .punct "*", .. } :: rest => some (skipCv rest)
  | { tok := .punct "&", .. } :: rest => some rest
  | { tok := .punct "&&", .. } :: rest => some rest
  | _ => match nestedNames ts with
    | some ({ tok := .punct "*", .. } :: rest) => some (skipCv rest)
    | _ => none

/-- [dcl.decl.general]/1, declarator-id: `...` or not, then an id-expression of names, `::` first or not (`a`, `N::a`,
`::a`); the tokens after it. -/
def declaratorIdRest (ts : List Token) : Option (List Token) :=
  let ts := if isPunct "..." ts then ts.drop 1 else ts
  let ts := if isPunct "::" ts then ts.drop 1 else ts
  match ts with
  | { tok := .ident _, .. } :: rest => some (names rest)
  | _ => none
where
  names : List Token → List Token
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: rest => names rest
    | ts => ts

/-- The tokens after a type name, `::` first or not, and its nested names (`M`, `N::M`, `::N::M`). -/
def typeNameRest (ts : List Token) : List Token :=
  (declaratorIdRest (if isPunct "..." ts then [] else ts)).getD ts

/-- The tokens after the parts of a parameters-and-qualifiers that follow its `)` ([dcl.decl.general]/4): a
cv-qualifier-seq, a ref-qualifier, a noexcept-specifier. -/
def afterQualifiers (ts : List Token) : List Token :=
  let ts := skipCv ts
  let ts := if isPunct "&" ts || isPunct "&&" ts then ts.drop 1 else ts
  if isKw "noexcept" ts then
    if isPunct "(" (ts.drop 1) then match group "(" ")" 0 [] (ts.drop 1) with
      | .ok (_, r) => r
      | .error _ => ts
    else ts.drop 1
  else ts

/-- [dcl.fct]/11: the messages for a function declarator whose return type would be a function or an array type. -/
def functionReturnsFunction : String := "a function shall not have a return type of type function ([dcl.fct]/11)"
def functionReturnsArray : String := "a function shall not have a return type of type array ([dcl.fct]/11)"

/-- Whether the tokens begin a ptr-operator ([dcl.decl.general]/4): `*`, `&`, `&&`, or a
nested-name-specifier followed by `*`. -/
def startsPtrOp : List Token → Bool
  | { tok := .punct p, .. } :: _ => p == "*" || p == "&" || p == "&&"
  | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _ => true
  | _ => false

/-- [dcl.fct]/3, [dcl.decl.general]/1, [dcl.meaning.general]/3: a parameter's declarator in redundant parentheses, `( D )`
with `D` ptr-operators and a declarator-id or such a declarator again, which declares what `D` declares: its const, its
type and its name, and the tokens after the `)`; none where the parentheses hold anything else (a suffix, an rvalue
reference) or a type name first ([dcl.ambig.res]/3: a parameter-declaration-clause, `int(C)`). -/
def parenDeclarator (st : State) (spec : Bool := true) : Nat → Bool → Ty → List Token → Option ((Bool × Ty) × String × List Token)
  | 0, _, _, _ => none
  | fuel + 1, c, t, ts =>
    if !isPunct "(" ts || startsType st (ts.drop 1) then none else
    let ((c, t), r) := ptrOps st (ts.drop 1) c t spec
    match r with
    | { tok := .ident n, .. } :: { tok := .punct ")", .. } :: rest => some ((c, t), n, rest)
    | _ => match parenDeclarator st (spec && r.length + 1 == ts.length) fuel c t r with
      | some (ct, n, { tok := .punct ")", .. } :: rest) => some (ct, n, rest)
      | _ => none

/-! ### Function declarators in pointer, reference and array declarators and in type-ids (S92)

A pointer or reference to a function type, `T (*D)(P)`, `T (&D)(P)`, `T (&&D)(P)` ([dcl.meaning.general]/8, [dcl.fct]/1,
[dcl.ptr], [dcl.ref]), and the abstract `T(*)(P)`, `T(&)(P)` ([dcl.name]/1). The parameter-declaration-clause of such a
function declarator is parsed for the function type only: its parameters' names are not declared, no event records its
function parameter scope ([basic.scope.param]/1, MODEL.md 2.1's S92 [D]), since no construct of the subset looks a name up in
it (a default argument there is ill-formed, [dcl.fct.default]/3); two parameters of one name are ill-formed
([basic.scope.scope]/6), and a parameter name used again as a later parameter's type name stops. -/

/-- [dcl.fct]/6: the message for a cv-qualifier-seq or ref-qualifier on a function type that is not a member function's. -/
def fnQualifierHere : String :=
  "a function type with a cv-qualifier-seq or a ref-qualifier shall appear only as a non-static member function's, the one a pointer to member refers to, the top-level one of a function typedef declaration or alias-declaration, or in a template argument ([dcl.fct]/6)"

/-- [dcl.fct.default]/3: the message for a default argument in a parameter-declaration-clause that is no function
declaration's. -/
def defaultNotHere : String :=
  "a default argument shall be specified only in the parameter-declaration-clause of a function declaration, not within a declarator or abstract-declarator of a parameter-declaration ([dcl.fct.default]/3)"

/-- [dcl.fct]/1: the message for a const-qualified return type of a function type the subset forms. -/
def fnConstReturn : String := "a function type with a const-qualified return type is not in the reference yet"

/-- Whether a type is or has, as its array element, a pointer to member whose member type is a function type: a pointer to
member function, outside the subset. -/
def hasMemFn : Ty → Bool
  | .memPtr _ _ (.func ..) => true
  | .array _ t _ => hasMemFn t
  | _ => false

/-- Array bounds after a declarator name: `[N]`, with N an integer literal for now. An array whose
elements are arrays of const elements (`R x[3]` with `typedef const int R[2]`) is itself an array of const
elements ([basic.type.qualifier]/3), as `const int x[3][2]` is. -/
def arraySuffix (c : Bool) (t : Ty) : List Token → Except Err (Ty × List Token)
  | { tok := .punct "[", .. } :: { tok := .int l, .. } :: { tok := .punct "]", .. } :: rest => do
    let (inner, ts) ← arraySuffix c t rest
    pure (.array (c || elemConst inner) inner l.value, ts)
  | { tok := .punct "[", line := l, .. } :: _ => .error s!"line {l}: an array bound other than a literal is not in the reference yet"
  | ts => .ok (t, ts)

/-- S93, [dcl.array]/4: why an array type (of the declarator of a parameter, before [dcl.fct]/5's adjustment) is not a valid
type: its element type, or an element type of it, a reference type, cv `void` or a function type; `none` if it is valid by /4
(the bound is /1's, semantic analysis's by the dialect). -/
def arrayElemWhy : Ty → Option String
  | .array _ e _ => match e with
    | .ref .. => some "the element type of an array shall not be a reference type ([dcl.array]/4)"
    | .basic .void => some "the element type of an array shall not be cv void ([dcl.array]/4)"
    | .func .. => some "the element type of an array shall not be a function type ([dcl.array]/4)"
    | e => arrayElemWhy e
  | _ => none

/-- S93: the stop for a parameter whose adjusted type is a pointer to an array (`int a[][3]`, an array of arrays) or whose
declarator is a pointer or reference to an array (`int (&a)[2]`). -/
def paramPtrArray : String := "a parameter of type pointer to or reference to an array is not in the reference yet"

mutual
/-- S92, [dcl.fct]/3, /5: the parameter-declaration-clause of a function declarator parsed for the function type only,
after its `(` (`names`: the parameters' names so far; `acc`: their types, reversed): the parameter types after /5's
adjustments (top-level cv-qualifiers dropped; S93: a parameter of array or function type adjusted to a pointer,
`paramAdjust`, an array bound of zero stopping, since no parameter record carries it to semantic analysis). -/
def fnParams (st : State) : Nat → List String → List Ty → P (List Ty)
  | 0, _, _ => fun ts => fail ts "too many parameters"
  | fuel + 1, names, acc => fun ts =>
    if isPunct ")" ts && acc.isEmpty then .ok ([], ts.drop 1)
    else if isKw "void" ts && isPunct ")" (ts.drop 1) && acc.isEmpty then .ok ([], ts.drop 2)
    else if isPunct "..." ts then fail ts "a variadic function is not in the reference yet"
    else if isKw "alignas" ts then fail ts (alignNotHereEarly "a function parameter ([dcl.fct]/2)")
    else if (takeStatic ts).isSome then fail ts "a function parameter declared 'static' ([dcl.stc]/4)"
    else if (takeSpecs ts).1 > 0 then fail ts "a function parameter declared 'constexpr', which is not the definition of a variable ([dcl.constexpr]/1)"
    else if (takeSpecs ts).2.1 > 0 then fail ts "'inline' on the declaration of a function parameter ([dcl.inline]/1)"
    else if (match ts with | { tok := .ident n, .. } :: _ => names.contains n | _ => false) then
      fail ts "a parameter name of a function declarator in a pointer or reference declarator or a type-id that a later parameter's declaration names is not in the reference yet"
    else do
      let ((c, b), ts0) ← declSpecs st ts [] false
      let ((c1, t1), ts) := ptrOps st ts0 c b
      let ((c, t), name, ts) ← (match ptrFnInner st fuel c1 t1 ts with
        | some x => x
        | none => pure (match parenDeclarator st (ts.length == ts0.length) 64 c1 t1 ts with
          | some r => r
          | none => match ts with
            | { tok := .ident n, .. } :: rest => ((c1, t1), n, rest)
            | _ => ((c1, t1), "", ts)) : Except Err ((Bool × Ty) × String × List Token))
      if isKw "alignas" ts then fail ts (alignNotHereEarly "a function parameter ([dcl.fct]/2)") else
      if hasMemFn t then fail ts "a pointer to member function is not in the reference yet" else
      -- S93, [dcl.fct]/5: an array or function declarator, or such a type through a typedef-name, adjusted to a pointer
      let ((_, t, zero), ts) ← paramAdjust st fuel (t != t1) c t ts
      if zero then fail ts "a parameter of array type with a zero bound in a function declarator of a pointer, reference or array declarator or a type-id is not in the reference yet" else
      if isPunct "=" ts then fail ts defaultNotHere else
      -- [dcl.fct]/2: `void` only as the whole clause `( void )`
      if t == .basic .void then fail ts "a parameter of type void, other than the parameter-declaration-clause '(void)' ([dcl.fct]/2)" else
      -- [basic.scope.scope]/6: two parameters of one name in the function parameter scope
      if name != "" && names.contains name then fail ts s!"redeclaration of the parameter '{name}' ([basic.scope.scope]/6)" else
      if isPunct "..." ts then fail ts "a variadic function is not in the reference yet" else
      let names := if name == "" then names else name :: names
      if isPunct "," ts then fnParams st fuel names (t :: acc) (ts.drop 1)
      else do
        let (_, ts) ← expect ")" ts
        pure ((t :: acc).reverse, ts)
termination_by fuel _ _ => (fuel, 0)

/-- S93, [dcl.fct]/5, [dcl.array], [dcl.fct]/1: after a parameter's declarator-id (or where an abstract declarator's would be)
whose ptr-operators and parentheses gave `c`, `t` (`ptr`: parentheses around ptr-operators, `(*a)`, `(&a)`), the array
declarator `[N]` or `[]` or the parameters-and-qualifiers of a function declarator (`g(int)`, `int(C)`, `int()`;
[dcl.ambig.res]/1, /3), or an array or function type through a typedef-name: the parameter's own top-level const and its type
after the adjustment to a pointer (`Ty.adjustParam`), and whether the array bound is zero, which [dcl.array]/1 makes ill-formed
and a dialect may accept (semantic analysis's, `Param.zeroBound`). The array type is checked before the adjustment
([dcl.array]/4, `arrayElemWhy`); an array of arrays, adjusted to a pointer to an array, and a pointer or reference to an array
stop (`paramPtrArray`); a function type returning an array or a function is ill-formed ([dcl.fct]/16), one with a
const-qualified return type stops (`fnConstReturn`). Anything else is unchanged. -/
def paramAdjust (st : State) (fuel : Nat) (ptr : Bool) (c : Bool) (t : Ty) : P (Bool × Ty × Bool) := fun ts =>
  let arr (ty : Ty) (zero : Bool) (ts : List Token) : Except Err ((Bool × Ty × Bool) × List Token) :=
    match arrayElemWhy ty with
    | some why => fail ts why
    | none => match ty with
      | .array _ (.array ..) _ => fail ts paramPtrArray
      | _ => if isPunct "(" ts then fail ts "the element type of an array shall not be a function type ([dcl.array]/4)"
             else .ok ((false, Ty.adjustParam ty, zero), ts)
  if ptr && (isPunct "[" ts || isPunct "(" ts) then
    if isPunct "[" ts then fail ts paramPtrArray
    else fail ts "a parenthesized declarator or a function type in a parameter is not in the reference yet"
  else match ts with
  | { tok := .punct "[", .. } :: { tok := .punct "]", .. } :: rest => do
    let (inner, rest) ← arraySuffix c t rest
    arr (.array (c || elemConst inner) inner 0) false rest
  | { tok := .punct "[", .. } :: _ => do
    let (ty, rest) ← arraySuffix c t ts
    arr ty (match ty with | .array _ _ 0 => true | _ => false) rest
  | { tok := .punct "(", .. } :: _ => do
    if topConst c t then fail ts fnConstReturn else
    match t with
    | .array .. => fail ts functionReturnsArray
    | .func .. => fail ts functionReturnsFunction
    | _ => do
      let (f, rest) ← fnSuffix st fuel t ts
      if isPunct "(" rest then fail rest functionReturnsFunction else
      if isPunct "[" rest then fail rest functionReturnsArray else
      .ok ((false, Ty.adjustParam f, false), rest)
  | _ => match t with
    | .array _ _ n => arr t (n == 0) ts
    | .func .. => .ok ((false, Ty.adjustParam t, false), ts)
    | _ => .ok ((c, t, false), ts)
termination_by (fuel, 3)

/-- S92, [dcl.fct]/1: the parameters-and-qualifiers at `(` after a noptr declarator of a function type returning `r`, in a
declarator that is no function's own (a pointer, reference or array declarator, or a type-id): the function type, C's
language linkage in a linkage-specification ([dcl.link]/5, `State.cLink`); a cv-qualifier-seq or ref-qualifier ill-formed
(/6), a noexcept-specifier and a trailing-return-type stopping. -/
def fnSuffix (st : State) (fuel : Nat) (r : Ty) : P Ty := fun ts => do
  let (_, ts) ← expect "(" ts
  let (ps, ts) ← fnParams st fuel [] [] ts
  if isKw "const" ts || isKw "volatile" ts || isPunct "&" ts || isPunct "&&" ts then fail ts fnQualifierHere
  else if isKw "noexcept" ts || isKw "throw" ts then fail ts "a noexcept-specifier is not in the reference yet"
  else if isPunct "->" ts then fail ts "a trailing-return-type is not in the reference yet"
  else pure (.func r ps st.cLink, ts)
termination_by (fuel, 1)

/-- S92: `( ptr-operators declarator-id-or-nothing ) parameters-and-qualifiers` after a decl-specifier-seq and ptr-operators
giving `c`, `t`: a pointer or reference to a function type returning `t`, with the pointer's own const and the name (`""` for
an abstract declarator) and the tokens after it; none where the tokens have another shape (the caller parses them as before).
A function returning a function or an array ([dcl.fct]/11) is ill-formed. -/
def ptrFnInner (st : State) (fuel : Nat) (c : Bool) (t : Ty) (ts : List Token) :
    Option (Except Err ((Bool × Ty) × String × List Token)) :=
  if !(isPunct "(" ts && startsPtrOp (ts.drop 1)) then none else
  match group "(" ")" 0 [] ts with
  | .error _ => none
  | .ok (g, after) =>
    if !isPunct "(" after then none else
    let inner := (g.drop 1).dropLast
    let shape := (ptrOps st inner false (.basic .void) false).2
    let named : Option String := match shape with
      | [] => some ""
      | [{ tok := .ident n, .. }] => some n
      | _ => none
    match named with
    | none => none
    | some n => some do
      if topConst c t then fail ts fnConstReturn else
      let (f, after) ← fnSuffix st fuel t after
      if isPunct "(" after then fail after functionReturnsFunction else
      if isPunct "[" after then fail after functionReturnsArray else
      let ((c', t'), _) := ptrOps st inner false f false
      if hasMemFn t' then fail ts "a pointer to member function is not in the reference yet" else
      pure ((c', t'), n, after)
termination_by (fuel, 2)
end

/-- S93: the stop for a qualified declarator-id in a parenthesized declarator (`int (*S::h())(int)`, `int (S::h)();`). -/
def qualifiedInParens : String := "a qualified declarator-id in a parenthesized declarator is not in the reference yet"

/-- S93, [dcl.fct]/19: the message for a definition of a function through a typedef-name of function type. -/
def fnTypedefDefinition : String := "a typedef of function type shall not be used to define a function ([dcl.fct]/19)"

/-- S93: the stops for a declaration through a typedef-name of function type with an initializer (the draft names no rule
for it) and for one of a function type whose language linkage is not the declaration's. -/
def fnTypedefInit : String := "an initializer in the declaration of a function through a typedef-name of function type is not in the reference yet"
def fnTypedefLinkage : String := "a function declared through a typedef-name of a function type of another language linkage is not in the reference yet"

/-- S93, [dcl.typedef]/1, /2, [dcl.fct]/1: the parameters-and-qualifiers at `(` after the declarator-id of a typedef
declaration (`typedef int F(int);`) or after the type-specifiers of an alias-declaration's defining-type-id (`using F =
int(int);`), over the return type `t` (`c` its const): the function type the type alias denotes, the parameter types after
[dcl.fct]/5's adjustments (`fnParams`), C's language linkage in a linkage-specification ([dcl.link]/5, `State.cLink`). A
cv-qualifier-seq or ref-qualifier, which [dcl.fct]/11 allows here but the subset's function types do not hold, a
noexcept-specifier, a trailing-return-type and a const-qualified return type stop; a function returning a function or an
array is ill-formed ([dcl.fct]/16). -/
def fnAliasSuffix (st : State) (c : Bool) (t : Ty) : P Ty := fun ts => do
  if topConst c t then fail ts fnConstReturn else
  match t with
  | .array .. => fail ts functionReturnsArray
  | .func .. => fail ts functionReturnsFunction
  | _ =>
  let (_, ts) ← expect "(" ts
  let (ps, ts) ← fnParams st depthLimit [] [] ts
  if isKw "const" ts || isKw "volatile" ts || isPunct "&" ts || isPunct "&&" ts then
    fail ts "a function type with a cv-qualifier-seq or a ref-qualifier is not in the reference yet"
  else if isKw "noexcept" ts || isKw "throw" ts then fail ts "a noexcept-specifier is not in the reference yet"
  else if isPunct "->" ts then fail ts "a trailing-return-type is not in the reference yet"
  else if isPunct "(" ts then fail ts functionReturnsFunction
  else if isPunct "[" ts then fail ts functionReturnsArray
  else pure (.func t ps st.cLink, ts)

/-- type-id for the subset: specifiers and pointer operators; S92: or `T(*)(P)`, `T(&)(P)`, `T(&&)(P)`, a pointer or
reference to a function type ([dcl.name]/1). -/
def typeId (st : State) : P (Bool × Ty) := fun ts => do
  let ((c, b), ts) ← declSpecs st ts [] false
  let r := ptrOps st ts c b
  match ptrFnInner st depthLimit r.1.1 r.1.2 r.2 with
  | some x => do
    let (ct, n, rest) ← x
    if n != "" then fail r.2 "expected ')'" else pure (ct, rest)
  | none =>
  -- [dcl.name]/1: abstract declarators the subset does not model yet
  if isPunct "[" r.2 then fail r.2 "an array type in a type-id is not in the reference yet"
  else pure r

/-- Whether a type-id at the start of the tokens is followed by `)`. Otherwise what follows `(`
is an expression that starts with a simple-type-specifier, an explicit type conversion
`T(...)` or `T{...}` ([expr.type.conv]), not a type-id ([dcl.ambig.res]/2). -/
def typeIdInParens (st : State) (ts : List Token) : Bool :=
  match typeId st ts with
  | .ok (_, rest) => isPunct ")" rest
  | .error _ => true

/-- S92: whether the tokens are a type-id of a pointer or reference to a function type followed by `)` (`T(*)(P)`,
`T(&)(P)`), a nofun-type-id the subset's type-ids model, where `nofunTypeIdFollows` says a nofun-type-id with a
parenthesized declarator follows. -/
def ptrFnTypeIdFollows (st : State) (ts : List Token) : Bool :=
  match declSpecs st ts [] false with
  | .ok ((c, b), ts) =>
    let r := ptrOps st ts c b
    match ptrFnInner st depthLimit r.1.1 r.1.2 r.2 with
    | some (.ok (_, "", rest)) => isPunct ")" rest
    | _ => false
  | .error _ => false

/-- The tokens after an initializer-clause of a parameter's default argument ([dcl.fct.default]/1): up to a `,` or
a `)` outside brackets. -/
def skipInitializer (depth : Nat) : List Token → List Token
  | [] => []
  | t :: rest =>
    match t.tok with
    | .punct "(" | .punct "[" | .punct "{" => skipInitializer (depth + 1) rest
    | .punct ")" | .punct "]" | .punct "}" =>
      if depth == 0 then t :: rest else skipInitializer (depth - 1) rest
    | .punct "," => if depth == 0 then t :: rest else skipInitializer depth rest
    | _ => skipInitializer depth rest

/-- The decl-specifiers that are keywords and specify no type ([dcl.spec.general]/1; [dcl.stc]/1, [dcl.fct.spec]/1,
[dcl.typedef]/1, [dcl.friend], [dcl.constexpr]/1, [dcl.inline]/1, and the cv-qualifiers, [dcl.type.cv]/1). -/
def otherSpecifiers : List String :=
  ["const", "volatile", "static", "extern", "inline", "constexpr", "register", "thread_local", "consteval", "constinit",
   "mutable", "virtual", "friend", "explicit", "typedef"]

/-- [dcl.spec.general]/1, /3: a decl-specifier-seq, syntactically: the keywords of decl-specifiers, elaborated-type-specifiers
and `decltype ( … )`, and a type name only if no defining-type-specifier other than a cv-qualifier precedes it; the tokens
after it, if it has a decl-specifier, and whether it starts with `auto` ([dcl.ambig.res]/1). -/
def declSpecShape (st : State) (ts : List Token) : Option (List Token × Bool) :=
  match go 64 false ts with
  | (true, rest) => some (rest, isKw "auto" ts)
  | (false, _) => none
where
  go : Nat → Bool → List Token → Bool × List Token
    | 0, _, ts => (false, ts)
    | fuel + 1, saw, ts@(t :: rest) =>
      let more (saw : Bool) (r : List Token) : Bool × List Token := (true, (go fuel saw r).2)
      match t.tok with
      | .keyword k =>
        if otherSpecifiers.contains k then more saw rest
        else if typeKeywords.contains k || k == "auto" then more true rest
        else if k == "decltype" || k == "alignas" then
          if !isPunct "(" rest then (false, ts) else
          match group "(" ")" 0 [] rest with
          | .ok (_, r) => more (saw || k == "decltype") r
          | .error _ => (false, ts)
        else if ["struct", "class", "union", "enum", "typename"].contains k then
          -- an elaborated-type-specifier or a typename-specifier, `enum class E` and a class-specifier's braces included
          let r := if isKw "class" rest || isKw "struct" rest then rest.drop 1 else rest
          let r := typeNameRest r
          let r := if isPunct "{" r then (match group "{" "}" 0 [] r with | .ok (_, r) => r | .error _ => r) else r
          more true r
        else (false, ts)
      | .ident _ | .punct "::" => if !saw && startsType st ts then more true (typeNameRest ts) else (false, ts)
      | _ => (false, ts)
    | _ + 1, _, [] => (false, [])

mutual
/-- ptr-declarator, ptr-abstract-declarator and ptr-nofun-declarator ([dcl.decl.general]/1, [dcl.name]/1): ptr-operators,
then a noptr part, which may be empty after a ptr-operator only where no declarator-id is required. `idOk`: the innermost
part may be a declarator-id; `noFun`: [dcl.name]/1's nofun-declarator. Each reading: the tokens after it, and whether it
is a noptr-declarator ending in parameters-and-qualifiers, which a trailing-return-type may follow. -/
def ptrShapes (st : State) (idOk noFun : Bool) : Nat → List Token → List (List Token × Bool)
  | 0, _ => []
  | fuel + 1, ts =>
    match ptrOperatorRest ts with
    | some rest => (rest, false) :: (ptrShapes st idOk noFun fuel rest).map (·.1, false)
    | none => noptrShapes st idOk noFun fuel ts

/-- noptr-declarator, noptr-abstract-declarator and noptr-nofun-declarator: a declarator-id (if `idOk`), a parenthesized
ptr declarator, or nothing, then suffixes; nothing needs a suffix. [dcl.ambig.res]/3: a type name directly inside the
parentheses begins a parameter-declaration-clause, not a declarator. -/
def noptrShapes (st : State) (idOk noFun : Bool) : Nat → List Token → List (List Token × Bool)
  | 0, _ => []
  | fuel + 1, ts =>
    let ids := if idOk then (declaratorIdRest ts).toList else []
    let parens : List (List Token) :=
      if isPunct "(" ts && !startsType st (ts.drop 1) then
        (ptrShapes st idOk noFun fuel (ts.drop 1)).filterMap fun (r, _) => if isPunct ")" r then some (r.drop 1) else none
      else []
    (ids ++ parens).flatMap (suffixShapes st noFun true false fuel) ++ suffixShapes st noFun false false fuel ts

/-- The suffixes of a noptr declarator: parameters-and-qualifiers and `[ constant-expression ]`. `ne`: something precedes
them, which [dcl.name]/1's noptr-nofun-declarator needs before parameters-and-qualifiers; `fn`: the last is
parameters-and-qualifiers. Only readings with something in them. -/
def suffixShapes (st : State) (noFun ne fn : Bool) : Nat → List Token → List (List Token × Bool)
  | 0, _ => []
  | fuel + 1, ts =>
    let here := if ne then [(ts, fn)] else []
    let arr := if isPunct "[" ts then match group "[" "]" 0 [] ts with
        | .ok (_, r) => suffixShapes st noFun true false fuel r
        | .error _ => []
      else []
    let fns := if isPunct "(" ts && (ne || !noFun) then
        (clauseShapes st fuel (ts.drop 1)).flatMap fun r => suffixShapes st noFun true true fuel (afterQualifiers r)
      else []
    here ++ arr ++ fns

/-- [dcl.fct]/1, parameter-declaration-clause, then its `)`: the tokens after the `)`. -/
def clauseShapes (st : State) : Nat → List Token → List (List Token)
  | 0, _ => []
  | fuel + 1, ts =>
    if isPunct ")" ts then [ts.drop 1]
    else if isPunct "..." ts && isPunct ")" (ts.drop 1) then [ts.drop 2]
    else (paramShapes st fuel ts).flatMap fun r =>
      if isPunct ")" r then [r.drop 1]
      else if isPunct "..." r && isPunct ")" (r.drop 1) then [r.drop 2]
      else if isPunct "," r then
        if isPunct "..." (r.drop 1) && isPunct ")" (r.drop 2) then [r.drop 3]
        else if isPunct ")" (r.drop 1) then []
        else clauseShapes st fuel (r.drop 1)
      else []

/-- [dcl.fct]/1, parameter-declaration: a decl-specifier-seq, a declarator, an abstract declarator or nothing, then `=`
and an initializer-clause or not. [dcl.ambig.res]/1: one whose declarator would have a trailing-return-type is a
declaration only if it starts with `auto`: without it, no reading takes the `->`. -/
def paramShapes (st : State) : Nat → List Token → List (List Token)
  | 0, _ => []
  | fuel + 1, ts =>
    match declSpecShape st ts with
    | none => []
    | some (r, auto) =>
      let decls := r :: ((ptrShapes st true false fuel r).flatMap fun (u, fn) =>
        if fn && auto && isPunct "->" u then
          -- trailing-return-type: `->` type-id
          match declSpecShape st (u.drop 1) with
          | some (v, _) => [u, v] ++ (ptrShapes st false false fuel v).map (·.1)
          | none => [u]
        else [u])
      decls.map fun u => if isPunct "=" u then skipInitializer 0 (u.drop 1) else u
end

/-- [dcl.name]/1, [dcl.ambig.res]/2 after `sizeof (`, `alignof (`, `typeid (` or a cast's `(`: a type-specifier-seq with
ptr-operators, then a nofun-declarator that starts with `(`, a parenthesized ptr-nofun-declarator and its suffixes
(`T(*)()`, `T(&)[2]`, `T(*)`, `T(C::*)`), up to the closing `)`: a nofun-type-id the subset's type-ids do not model yet.
`T()`, `T(void)`, `T(int)` and `T(...)` are none: a noptr-nofun-declarator's parameters-and-qualifiers follow a
noptr-nofun-declarator, and `( ptr-nofun-declarator )` has a declarator inside. Nor is `T(*p)` (a name). -/
def nofunTypeIdFollows (st : State) (ts : List Token) : Bool :=
  match declSpecs st ts [] false with
  | .ok ((c, b), ts) =>
    let r := (ptrOps st ts c b).2
    isPunct "(" r && (noptrShapes st false true depthLimit r).any fun (u, _) => isPunct ")" u
  | .error _ => false

/-- [dcl.ambig.res]/2: the same with an abstract declarator whose first part is parameters-and-qualifiers directly after
the type-specifier-seq and its ptr-operators (`T()`, `T(void)`, `T(int)`, `T(...)`): a type-id of a function type, which
can be no nofun-type-id ([dcl.name]/1), so where only a nofun-type-id may be (`sizeof`, `alignof`, a cast) it is an
expression or nothing. -/
def funTypeIdFollows (st : State) (ts : List Token) : Bool :=
  match declSpecs st ts [] false with
  | .ok ((c, b), ts) =>
    let r := (ptrOps st ts c b).2
    isPunct "(" r && (suffixShapes st false false false depthLimit r).any fun (u, _) => isPunct ")" u
  | .error _ => false

/-- [dcl.ambig.res]/1: whether the tokens after a declarator's `(` could be a parameter-declaration-clause and its `)`
(`clauseShapes`), which makes the declaration a function's; otherwise the `(` begins an initializer, `( expression-list )`
([dcl.init.general]/1). Purely syntactic ([stmt.ambig]/3): `Q q(M(1));`, `Q q(M(n + 1));` and `Q r(M(4), 0);` are
objects (no parameter-declaration has a literal or an operator there), and so is `S a(B()->C);` (/1's last sentence),
while `S v(int(a));` and `Q g(M(m));` declare functions (redundant parentheses around a parameter's declarator-id). The
first token is one `startsParams` takes, so no initializer the parser took before S47 becomes a function declaration
(`Formal/AmbigRes.lean`); a type name followed by a braced-init-list is an explicit type conversion (S44). -/
def couldBeParams (st : State) (ts : List Token) : Bool :=
  startsParams st ts && !braceCastAt ts && !(clauseShapes st depthLimit ts).isEmpty

/-- [class.mem.general]/1: the message for a member-declarator whose declarator is followed by `(` that begins no
parameter-declaration-clause: a member-declarator has no initializer in parentheses. -/
def memberParenInit : String :=
  "a member-declarator has no initializer in parentheses ([class.mem.general]/1), and what follows the '(' is no parameter-declaration-clause ([dcl.fct]/1, [dcl.ambig.res]/1)"

/-- [dcl.ambig.res]/2 after `typeid (`, whose operand may be a type-id ([expr.typeid]): a type-specifier-seq with
ptr-operators, then `(` beginning an abstract declarator, up to the closing `)`: a type-id of a function type or with a
parenthesized abstract declarator, of which the subset's type-ids model only `T()` (`fnTypeId`). -/
def fnTypeIdFollows (st : State) (ts : List Token) : Bool :=
  funTypeIdFollows st ts || nofunTypeIdFollows st ts

/-- [expr.alignof]/1: the message for `alignof(T(...))` whose parenthesized tokens begin with a
parameter-declaration-clause, a type-id of a function type and no nofun-type-id ([dcl.name]/1). -/
def alignofNofun : String :=
  "the operand of alignof shall be a nofun-type-id ([expr.unary.general]/1, [expr.alignof]/1), and a type-id whose abstract declarator begins with a parameter-declaration-clause is none ([dcl.name]/1)"

/-- The type-id of a function type there, `T()`, `T(void)` or, S93, `T(P)` with a parameter-declaration-clause
(`typeid(void(int))`; before, a stop), its parameter types after [dcl.fct]/5's adjustments (`fnSuffix`), with C's language
linkage in a linkage-specification ([dcl.link]/5): for `typeid(T(P))`; whether `T` is const-qualified (`topConst`), which a
function type of the subset does not hold; with the tokens after it. None where no `(` follows the ptr-operators or a
ptr-operator follows it (a parenthesized abstract declarator); a function returning a function or an array ill-formed
([dcl.fct]/16). -/
def fnTypeId (st : State) (ts : List Token) : Option (Except Err ((Bool × Ty) × List Token)) :=
  match declSpecs st ts [] false with
  | .ok ((c, b), ts) =>
    let r := ptrOps st ts c b
    let k := topConst r.1.1 r.1.2
    if !isPunct "(" r.2 || startsPtrOp (r.2.drop 1) || isPunct "(" (r.2.drop 1) then none else
    some (do
      match r.1.2 with
      | .array .. => fail r.2 functionReturnsArray
      | .func .. => fail r.2 functionReturnsFunction
      | _ => pure ()
      let (f, rest) ← fnSuffix st depthLimit r.1.2 r.2
      if isPunct "(" rest then fail rest functionReturnsFunction else
      if isPunct "[" rest then fail rest functionReturnsArray else
      pure ((k, f), rest))
  | .error _ => none

/-- Whether the tokens, at a `[`, begin a lambda-expression ([expr.prim.lambda.general]/1): after
the lambda-introducer comes what can follow one, so `{[1] = 2}` is not a lambda. -/
def startsLambda (ts : List Token) : Bool :=
  match group "[" "]" 0 [] ts with
  | .ok (_, { tok := .punct p, .. } :: _) => ["(", "{", "<", "->", "["].contains p
  | .ok (_, { tok := .keyword k, .. } :: _) => ["mutable", "constexpr", "consteval", "static", "noexcept", "requires"].contains k
  | _ => false

/-- A braced-init-list as an expression operand. -/
def bracedExpr : Init → Expr
  | .list cs => .braced cs
  | i => .braced [i]

/-- An argument as an initializer-clause. -/
def clauseOf : Expr → Init
  | .braced cs => .list cs
  | e => .expr e

/-! ### Destructor names (S61, [expr.prim.id.dtor], [basic.lookup.qual.general]/4) -/

/-- S61: a nested-name-specifier's tokens (identifiers each followed by `::`) and then `~`, or `~` itself. -/
def nnsTilde : List Token → Bool
  | { tok := .punct "~", .. } :: _ => true
  | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: rest => nnsTilde rest
  | _ => false

/-- S61: the tokens start the id-expression of a destructor name: `~`, or a nested-name-specifier (`::` first or not) and
`~` ([expr.prim.id.unqual]; [expr.unary.op]/10's note: after `.`, `->` and `::` a `~` followed by a type-name is
unambiguously a destructor name). -/
def dtorShape : List Token → Bool
  | { tok := .punct "::", .. } :: rest => nnsTilde rest
  | ts => nnsTilde ts

/-- S61: `.` or `->` followed by a destructor name's tokens (`dtorShape`): whether it is `->`, and the tokens after it. -/
def dtorAccess : List Token → Option (Bool × List Token)
  | { tok := .punct p, .. } :: rest => if (p == "." || p == "->") && dtorShape rest then some (p == "->", rest) else none
  | _ => none

/-- S61: a nested-name-specifier as `nestedName` parses it, with what its own nested-name-specifier `S` designates, if it
has one ([basic.lookup.qual.general]/4: "If N has another nested-name-specifier S"): the nested-name-specifier without its
last name and `::`, the global namespace for `:: X ::`. -/
def nestedWithPrefix (st : State) (ts : List Token) : Except Err (Option (Option Nested × Nested × List Token)) := do
  match ← nestedName st ts with
  | none => pure none
  | some (x, rest) =>
    let pre := ((ts.take (ts.length - rest.length)).dropLast).dropLast
    if pre.isEmpty then pure (some (none, x, rest))
    else if pre.length == 1 then pure (some (some (.ns globalScope), x, rest))
    else match ← nestedName st (pre ++ rest) with
      | some (s, _) => pure (some (some s, x, rest))
      | none => pure (some (none, x, rest))

/-- S61: the type a lookup found, `none` if it found none or is ambiguous ([basic.lookup.qual.general]/4: "If it finds nothing
or is ambiguous, it is discarded"). -/
def foundType (f : Found) : Option Ty :=
  match f.kind with
  | .type t _ _ => if f.ambiguous then none else some t
  | _ => none

/-- S61: the lookup of the type-name `n` after `~` that the parser can make ([basic.lookup.qual.general]/4): in the lookup
context the nested-name-specifier's own nested-name-specifier `S` designates, if there is one (a class's member types, with
their access, or a namespace's types); otherwise unqualified lookup ([basic.lookup.unqual]/4: "possibly after ... `~`").
Each considers only types (no template is in the subset) and is discarded if it finds nothing or is ambiguous (`none`). -/
def dtorTypeLookup (st : State) (s : Option Nested) (n : String) (ts : List Token) : Except Err (Option Ty) :=
  match s with
  | some (.ty (.classT c)) =>
    match foundType (classify { st := st, lookup := .memberTypes c } n) with
    | some t => if st.memberTypeAccessible c n then pure (some t) else fail ts s!"'{n}' is a private or protected member"
    | none => pure none
  | some (.ns sc) => pure (foundType (classify { st := st, lookup := .inNs sc.id .types } n))
  -- /3: only a class (or a namespace) is searched
  | some (.ty _) => pure none
  | none =>
    let f := classify { st := st, lookup := .typeOnly } n
    match foundType f with
    | some t => if f.inaccessible then fail ts s!"'{n}' is a private or protected member" else pure (some t)
    | none => pure none

/-- S61: the id-expression of a destructor name (`dtorShape`), `~ type-name` or `nested-name-specifier ~ type-name`
([expr.prim.id.unqual], [expr.prim.id.qual]), for the object expression `obj`: `memberAccess` for one after `.` or `->`,
whose type-name and nested-name-specifier's last name are member-qualified names ([basic.lookup.qual.general]/2), otherwise a
qualified-id. The nested-name-specifier nominates a type (/4's second bullet); a `~` followed by neither a type-name nor a
computed-type-specifier is not an unqualified-id; `~decltype(...)` and a splice-type-specifier stop. -/
def dtorName (st : State) (obj : Expr) (arrow memberAccess : Bool) (ts : List Token) : Except Err (Expr × List Token) := do
  let (q, s, after) ← (match ts with
    | { tok := .punct "~", .. } :: _ => pure (none, none, ts)
    | _ => do
      match ← nestedWithPrefix st ts with
      | some (s, .ty t, after@({ tok := .punct "~", .. } :: _)) => pure (some t, s, after)
      | some (_, .ns _, { tok := .punct "~", .. } :: _) | none =>
        fail ts "the nested-name-specifier of a destructor name does not nominate a type ([basic.lookup.qual.general]/4)"
      | some (_, _, ts') => match ts' with
        | { tok := .ident m, .. } :: _ => fail ts' s!"'{m}' is not a type or a namespace that the nested-name-specifier of a destructor name can name ([basic.lookup.qual.general]/1)"
        | _ => fail ts' "expected a nested-name-specifier and '~'" : Except Err (Option Ty × Option Nested × List Token))
  match after.drop 1 with
  | { tok := .ident n, .. } :: rest => do
    let found ← dtorTypeLookup st s n after
    -- /4: with no nested-name-specifier, or one without its own whose last name is member-qualified, the type-name is
    -- member-qualified too; a qualified-id's is looked up by unqualified lookup only
    pure (.dtorName obj arrow q n found (memberAccess && s.isNone), rest)
  | rest@({ tok := .keyword "decltype", .. } :: _) =>
    -- [expr.prim.id.qual]/5: not `nested-name-specifier ~ computed-type-specifier`
    if q.isSome then fail rest "a qualified-id is not of the form nested-name-specifier ~ computed-type-specifier ([expr.prim.id.qual]/5)"
    else fail rest "a destructor name with a computed-type-specifier ('~decltype(...)') is not in the reference yet"
  | rest@({ tok := .punct "[:", .. } :: _) => fail rest "a destructor name with a splice-type-specifier is not in the reference yet"
  | rest => fail rest "'~' is followed by a type-name or a computed-type-specifier in a destructor name ([expr.prim.id.unqual], [expr.unary.op]/10)"

/-- S62: the names of [new.syn] the implementation's <new> does not declare, which the subset cannot express
(DESIGN.md component 12): `new_handler` (a pointer to function type) with `get_new_handler` and `set_new_handler`, and
`launder` (a function template). S65: `nothrow` is declared, an inline const variable (component 12's [D]), so a program
that names it without <new> (with only <typeinfo>, which does not include <new>) names nothing, as for any other name. -/
def newOmitted : List String := ["new_handler", "get_new_handler", "set_new_handler", "launder"]

/-- S62: the stop for a use of one of them, which a lookup did not find: whether it names the library's entity, which
the header leaves out (or, with only <typeinfo> included, which [res.on.headers]/1 lets a header declare), is not
decided. -/
def newOmittedStop (n : String) : String :=
  s!"'std::{n}' of <new> ([new.syn]), which the implementation's header does not declare, is not in the reference yet"

/-- S67: the id-expression of the operator-function-id `operator k` ([over.oper.general]/1: `new`, `delete`, `new[]`, `delete[]`;
the empty brackets after the keyword are part of it), the tokens after the keyword `k` being `ts`, at the parser's point
(`Expr.allocFn`): the name as the declarations write it, and the tokens after it. -/
def allocFnId (st : State) (k : String) (ts : List Token) : Expr × List Token :=
  match ts with
  | { tok := .punct "[", .. } :: { tok := .punct "]", .. } :: rest => (.allocFn s!"operator {k}[]" st.len, rest)
  | _ => (.allocFn s!"operator {k}" st.len, ts)

mutual

/-- primary-expression, [expr.prim]. -/
def primary (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    match ts with
    | { tok := .int l, .. } :: rest => .ok (.int l, rest)
    | { tok := .float l, .. } :: rest => .ok (.float l, rest)
    | { tok := .char l, .. } :: rest => .ok (.char l, rest)
    | { tok := .string l, .. } :: rest => .ok (.string l, rest)
    | { tok := .bool b, .. } :: rest => .ok (.bool b, rest)
    | { tok := .nullptr, .. } :: rest => .ok (.nullptr, rest)
    -- a qualified-id: a nested-name-specifier and the name of a member of the class, or of an
    -- enumerator of the enumeration, it designates ([expr.prim.id.qual])
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ =>
      -- S61: a qualified-id `N::~T` naming a destructor, in a member function the class member access `(*this).N::~T`
      -- ([expr.prim.id.general]/2); its type-name is not member-qualified ([basic.lookup.qual.general]/4)
      if dtorShape ts then dtorName st (.unary "*" .this) false false ts else
      match nestedName st ts with
      | .error e => .error e
      | .ok (some (.ty (.classT id), { tok := .ident m, .. } :: rest)) => .ok (.memberName id m false, rest)
      | .ok (some (.ty (.enumT id), { tok := .ident m, .. } :: rest)) => .ok (.qual id m, rest)
      -- a name of a namespace, found by qualified lookup in it ([namespace.qual]/1); finding nothing is
      -- ill-formed ([basic.lookup.general]/1)
      | .ok (some (.ns sc, ts'@({ tok := .ident m, .. } :: rest))) =>
        if isPunct "::" rest then fail ts' s!"'{m}' is not a namespace, a class or an enumeration ([basic.lookup.qual.general]/1)" else
        let f := classify { st := st, lookup := .inNs sc.id .all } m
        if f.ambiguous then fail ts' (f.ambiguityMessage m) else
        match f.kind with
        | .none =>
          -- S62: a name of <new> the implementation's header does not declare (component 12, `newOmitted`)
          if newOmitted.contains m && st.isStdScope sc then fail ts' (newOmittedStop m)
          else fail ts' s!"no member named '{m}' is declared in the namespace before this point ([namespace.qual]/1)"
        | .nspace .. | .nsAlias .. => fail ts' s!"the namespace '{m}' is not an expression"
        | _ => .ok (.ident m { refOf f with qualified := true }, rest)
      -- S67: an allocation or deallocation function's operator-function-id after a nested-name-specifier that nominates a
      -- namespace or a class: the qualified lookup finds nothing, since such a function is declared in the global scope
      -- only ([basic.stc.dynamic.general]/1; a program's declarations of operator functions stop, and no class of the subset
      -- declares a class-specific one, [class.free]): ill-formed ([basic.lookup.general]/1)
      | .ok (some (x, ts'@({ tok := .keyword "operator", .. } :: { tok := .keyword k, .. } :: _))) =>
        if k == "new" || k == "delete" then
          match x with
          | .ns _ => fail ts' s!"no member named 'operator {k}' is declared in the namespace before this point ([namespace.qual]/1; an allocation or deallocation function is declared in the global scope only, [basic.stc.dynamic.general]/1)"
          | .ty _ => fail ts' s!"no member named 'operator {k}' is declared in the class or enumeration before this point ([class.qual]/1, [basic.lookup.general]/1)"
        else fail ts "expected a member name after '::'"
      | .ok (some _) => fail ts "expected a member name after '::'"
      | .ok none => match ts with
        | { tok := .ident n, .. } :: _ => fail ts s!"'{n}' is not a class or an enumeration"
        | _ => fail ts "expected a name after '::'"
    | { tok := .ident n, .. } :: rest => do
      checkAmbiguous st ts
      let f := classify { st := st } n
      -- [basic.lookup.qual.general]/1: a namespace-name is followed by `::`
      if f.kind.isNamespace then fail ts s!"the namespace '{n}' is not an expression" else
      -- S62: a name of <new> the implementation's header does not declare, which a using-directive could make visible
      if (match f.kind with | .none => true | _ => false) && newOmitted.contains n && st.stdDeclared then fail ts (newOmittedStop n) else
      .ok (.ident n { refOf f with point := st.len }, rest)
    | { tok := .keyword "this", .. } :: rest => .ok (.this, rest)       -- [expr.prim.this]
    | { tok := .punct "[", .. } :: _ =>
      if startsLambda ts then fail ts "a lambda-expression is not in the reference yet"   -- [expr.prim.lambda]
      else fail ts "expected an expression"
    -- S67: `::` and the operator-function-id of an allocation or deallocation function ([expr.prim.id.qual]: a qualified-id
    -- whose nested-name-specifier `::` nominates the global namespace, [basic.lookup.qual.general]/3)
    | { tok := .punct "::", .. } :: { tok := .keyword "operator", .. } :: { tok := .keyword k, .. } :: rest =>
      if k == "new" || k == "delete" then .ok (allocFnId st k rest) else fail ts "a name qualified by '::' alone is not in the reference yet"
    | { tok := .punct "::", .. } :: _ => fail ts "a name qualified by '::' alone is not in the reference yet"
    -- S62: the global allocation and deallocation functions, implicitly declared in every translation unit
    -- ([basic.stc.dynamic.general]/2), named by their operator-function-ids (before S62 "expected an expression", a bug); S67:
    -- an id-expression (before, a stop), whose use semantic analysis decides (`Expr.allocFn`)
    | { tok := .keyword "operator", .. } :: { tok := .keyword k, .. } :: rest =>
      if k == "new" || k == "delete" then .ok (allocFnId st k rest)
      else fail ts "expected an expression"
    | { tok := .keyword "requires", .. } :: _ => fail ts "a requires-expression is not in the reference yet"
    | { tok := .punct "(", .. } :: rest => do
      let (e, ts) ← expression st fuel rest
      let (_, ts) ← expect ")" ts
      match e with
      | .memberName id m _ => pure (.memberName id m true, ts)
      -- [basic.lookup.argdep]/1: a parenthesized name is not the unqualified-id of a call
      | .ident n r => pure (.ident n { r with paren := true }, ts)
      | e => pure (e, ts)
    | { tok := .udl _ _ _, .. } :: _ => fail ts "user-defined literals are not in the reference yet"
    | { tok := .badNumber s, .. } :: _ => fail ts s!"'{s}' is not a valid literal"
    | _ => fail ts "expected an expression"

/-- expression-list, [expr.post.general]. -/
def argList (st : State) (fuel : Nat) (acc : List Expr) : P (List Expr) := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    if isPunct ")" ts then .ok (acc.reverse, ts.drop 1)
    else do
      -- an initializer-clause: an assignment-expression or a braced-init-list
      let (e, ts) ← (if isPunct "{" ts then do
          let (i, ts) ← bracedInit st fuel [] (ts.drop 1)
          pure (bracedExpr i, ts)
        else assignment st fuel ts : Except Err (Expr × List Token))
      if isPunct "," ts then argList st fuel (e :: acc) (ts.drop 1)
      else do
        let (_, ts) ← expect ")" ts
        pure ((e :: acc).reverse, ts)

/-- The suffixes of a postfix-expression, [expr.post]. -/
def postfixRest (st : State) (fuel : Nat) (e : Expr) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    -- S61: a class member access whose id-expression is a destructor name, `E.~T`, `E->N::~T` ([expr.ref]/1,
    -- [expr.prim.id.dtor]/1); taken only after `.` or `->` followed by `~` or a nested-name-specifier and `~`
    -- (`Formal/DtorCall.lean`, `postfixRest_old`)
    if let some (arrow, rest) := dtorAccess ts then do
      let (d, ts) ← dtorName st e arrow true rest
      postfixRest st fuel d ts
    else
    match ts with
    | { tok := .punct "[", .. } :: rest => do
      let (i, ts) ← expression st fuel rest
      let (_, ts) ← expect "]" ts
      postfixRest st fuel (.index e i) ts
    | { tok := .punct "(", .. } :: rest => do
      let (args, ts) ← argList st fuel [] rest
      postfixRest st fuel (.call e args) ts
    | { tok := .punct "++", .. } :: rest => postfixRest st fuel (.postfix "++" e) rest
    | { tok := .punct "--", .. } :: rest => postfixRest st fuel (.postfix "--" e) rest
    -- class member access by a qualified-id, [expr.ref]: [I] the nested-name-specifier's first name
    -- is found by the lookup that finds it outside the member access
    | { tok := .punct p, .. } :: rest@({ tok := .ident _, .. } :: { tok := .punct "::", .. } :: _) =>
      if p != "." && p != "->" then .ok (e, ts) else
      match nestedName st rest with
      | .error err => .error err
      | .ok (some (.ty (.classT c), { tok := .ident m, .. } :: rest')) => postfixRest st fuel (.memberQ e c m (p == "->")) rest'
      | .ok _ => fail ts "this member access is not in the reference yet"
    -- class member access, [expr.ref]
    | { tok := .punct ".", .. } :: { tok := .ident n, .. } :: rest => postfixRest st fuel (.member e n false) rest
    | { tok := .punct "->", .. } :: { tok := .ident n, .. } :: rest => postfixRest st fuel (.member e n true) rest
    | { tok := .punct ".", .. } :: _ | { tok := .punct "->", .. } :: _ =>
      fail ts "this member access is not in the reference yet"
    | _ => .ok (e, ts)

/-- postfix-expression, [expr.post]. -/
def postfixExpr (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    -- static_cast < type-id > ( expression ), dynamic_cast < type-id > ( expression ),
    -- const_cast < type-id > ( expression ), [expr.post.general]
    if isKw "static_cast" ts || isKw "dynamic_cast" ts || isKw "const_cast" ts then do
      let kind := if isKw "static_cast" ts then CastKind.static
        else if isKw "dynamic_cast" ts then CastKind.dynamic else CastKind.const
      let (_, ts) ← expect "<" (ts.drop 1)
      let ((c, t), ts) ← typeId st ts
      -- S93: the type-id of a function type (`static_cast<int(int)>(g)`; before, "expected '>'"), which semantic analysis
      -- rejects: no cast converts to a function type
      let ((c, t), ts) ← (if isPunct "(" ts && !startsPtrOp (ts.drop 1) && !isPunct "(" (ts.drop 1) then do
          let (f, ts) ← fnAliasSuffix st c t ts
          pure ((false, f), ts)
        else pure ((c, t), ts) : Except Err ((Bool × Ty) × List Token))
      let (_, ts) ← expect ">" ts
      let (_, ts) ← expect "(" ts
      let (e, ts) ← expression st fuel ts
      let (_, ts) ← expect ")" ts
      postfixRest st fuel (.cast kind c t e) ts
    else if isKw "reinterpret_cast" ts then
      fail ts "a reinterpret_cast is not in the reference yet"
    -- typeid ( type-id ), typeid ( expression ), [expr.post.general]; [dcl.ambig.res]/2: what could
    -- be a type-id is one, a function type's included (`typeid(T())`; sizeof's operand is a nofun-type-id)
    else if isKw "typeid" ts then do
      let (_, ts) ← expect "(" (ts.drop 1)
      if startsType st ts && fnTypeIdFollows st ts && !ptrFnTypeIdFollows st ts then
        match fnTypeId st ts with
        | some x => do
          let ((k, t), rest) ← x
          -- [dcl.fct]/1: the return type, its const included, is part of the function type
          if k then fail ts "a function type with a const-qualified return type is not in the reference yet" else
          let (_, ts) ← expect ")" rest
          postfixRest st fuel (.typeidType t) ts
        | none => fail ts "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet"
      else if startsType st ts && typeIdInParens st ts then do
        let ((_, t), ts) ← typeId st ts
        let (_, ts) ← expect ")" ts
        postfixRest st fuel (.typeidType t) ts
      else do
        let (e, ts) ← expression st fuel ts
        let (_, ts) ← expect ")" ts
        postfixRest st fuel (.typeidExpr e) ts
    else if startsType st ts then do
      -- simple-type-specifier ( expression-list ): function-style cast, [expr.type.conv]
      let ((c, b), ts) ← declSpecs st ts [] false
      if isPunct "{" ts then do
        let (i, ts) ← bracedInit st fuel [] (ts.drop 1)
        match i with
        | .list cs => postfixRest st fuel (.braceCast c b cs) ts
        | _ => fail ts "expected a braced-init-list"
      else if isPunct "(" ts && isPunct ")" (ts.drop 1) then postfixRest st fuel (.valueInit c b) (ts.drop 2)
      else
      let (_, ts) ← expect "(" ts
      let (args, ts) ← argList st fuel [] ts
      match args with
      | [e] => postfixRest st fuel (.cast .functional c b e) ts
      -- [expr.type.conv]/2: with several initializer-clauses, a direct-initialization
      | _ => postfixRest st fuel (.ctorCall c b (args.map clauseOf)) ts
    else do
      let (e, ts) ← primary st fuel ts
      postfixRest st fuel e ts

/-- unary-expression, [expr.unary]. -/
def unary (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    match ts with
    | { tok := .punct "::", .. } :: { tok := .keyword "new", .. } :: rest => newExpr st fuel true rest
    -- S63: a delete-expression ([expr.unary.general]/1, [expr.delete]/1), taken only at the keyword `delete`, after `::` or
    -- not (`Formal/NewDelete.lean`, `unary_delete`)
    | { tok := .punct "::", .. } :: { tok := .keyword "delete", .. } :: rest => deleteExpr st fuel true rest
    | { tok := .punct p, .. } :: rest =>
      if ["++", "--", "*", "&", "+", "-", "!", "~"].contains p then do
        let (e, ts) ← castExpr st fuel rest
        pure (.unary p e, ts)
      else postfixExpr st fuel ts
    | { tok := .keyword "sizeof", .. } :: rest =>
      if isPunct "..." rest then fail rest "'sizeof...' is not in the reference yet" else
      -- [expr.unary.general]/1: `sizeof ( nofun-type-id )`; [dcl.ambig.res]/2 and its note: what could be a
      -- nofun-type-id is one, and no expression could be, so `sizeof(T{...})` and `sizeof(T(...))` are expressions
      -- unless the parenthesized tokens are a nofun-type-id: `sizeof(X())` is the size of a value-initialized `X`, an
      -- unevaluated operand ([dcl.name]/1: `X()` is a type-id of a function type, never a nofun-type-id; S34 took it
      -- for the type-id, a bug)
      if isPunct "(" rest && startsType st (rest.drop 1) && nofunTypeIdFollows st (rest.drop 1) && !ptrFnTypeIdFollows st (rest.drop 1) then
        fail (rest.drop 1) "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet"
      else if isPunct "(" rest && startsType st (rest.drop 1) && typeIdInParens st (rest.drop 1) then do
        let ((_, t), ts) ← typeId st (rest.drop 1)
        let (_, ts) ← expect ")" ts
        pure (.sizeofType t, ts)
      else do
        let (e, ts) ← unary st fuel rest
        pure (.sizeofExpr e, ts)
    | { tok := .keyword "alignof", .. } :: rest => do
      -- [expr.alignof]; [expr.unary.general]/1: `alignof ( nofun-type-id )`, with no expression form
      let (_, ts) ← expect "(" rest
      if startsType st ts && nofunTypeIdFollows st ts && !ptrFnTypeIdFollows st ts then
        fail ts "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet" else
      if startsType st ts && funTypeIdFollows st ts then fail ts alignofNofun else
      let ((_, t), ts) ← typeId st ts
      let (_, ts) ← expect ")" ts
      pure (.alignofType t, ts)
    -- [expr.throw]: a throw-expression is an assignment-expression ([expr.assign]/1), not the operand
    -- of a unary or binary operator
    | { tok := .keyword "throw", .. } :: _ => fail ts "a throw-expression is an assignment-expression, not the operand of this operator ([expr.assign]/1)"
    -- S62: a new-expression ([expr.unary.general]/1, [expr.new]/1), taken only at the keyword `new`, after `::` or not
    -- (`Formal/PlacementNew.lean`, `unary_new`)
    | { tok := .keyword "new", .. } :: rest => newExpr st fuel false rest
    | { tok := .keyword "delete", .. } :: rest => deleteExpr st fuel false rest
    | { tok := .keyword k, .. } :: _ =>
      -- [expr.unary.noexcept]
      if k == "noexcept" then fail ts "the noexcept operator is not in the reference yet"
      else if ["co_await", "co_yield"].contains k then
        fail ts s!"'{k}' is not in the reference yet"
      else postfixExpr st fuel ts
    | _ => postfixExpr st fuel ts

/-- S62: the rest of a new-expression after `new` ([expr.new]/1), `global` after `::`. A `(` after `new` begins a
new-placement unless the parenthesized tokens are a nofun-type-id: [dcl.ambig.res]/2's note, no construct could be both an
expression and a nofun-type-id (`new (int)`, `new (p) int`, `new (S(1)) int`). Then the parenthesized nofun-type-id, or a
new-type-id: a type-specifier-seq and ptr-operators, the longest sequence of new-declarators (/3: `new int*`); a
placeholder type stops. Then the new-initializer, if any: a parenthesized expression-list, possibly empty, or a
braced-init-list. S64: a noptr-new-declarator after the ptr-operators, `[ expression ]` or `[ ]` (an array of unknown bound,
/7), the `expression` of the grammar (a comma expression in `new int[a, b]`), then `[ constant-expression ]`s, literals only
(`arraySuffix`, others stop); and a parenthesized nofun-type-id of an array type (`new (int[2])`, `new (int[])`), its bounds
literals: an array new-expression (`Expr.newArr`, /11). -/
def newExpr (st : State) (fuel : Nat) (global : Bool) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 => do
    let point := st.len
    let typeParens (ts : List Token) : Bool := isPunct "(" ts && startsType st (ts.drop 1) &&
      (nofunTypeIdFollows st (ts.drop 1) || typeIdInParens st (ts.drop 1))
    -- the new-placement, `( expression-list )`
    let (place, ts) ← (if isPunct "(" ts && !typeParens ts then do
        let (args, ts) ← argList st fuel [] (ts.drop 1)
        if args.isEmpty then fail ts "the new-placement of a new-expression is a parenthesized expression-list, which is not empty ([expr.new]/1)"
        else pure (some args, ts)
      else pure (none, ts) : Except Err (Option (List Expr) × List Token))
    let placeholder (ts : List Token) : Bool := isKw "auto" ts || isKw "decltype" ts
    -- S64: the later bounds and the result of a noptr-new-declarator or an array type-id: the element type `T` of "array of
    -- N T" with their const ([basic.type.qualifier]/3: an array of const elements' elements are const)
    let laterBounds (c : Bool) (t : Ty) (ts : List Token) : Except Err ((Bool × Ty) × List Token) := do
      let (et, ts) ← arraySuffix c t ts
      pure ((c || elemConst et, et), ts)
    let ((c, t), arr, ts) ← (if isPunct "(" ts then do
        let inner := ts.drop 1
        if placeholder inner then fail inner "a placeholder type in a new-expression ([expr.new]/2) is not in the reference yet" else
        if !startsType st inner then fail inner "expected the parenthesized nofun-type-id of a new-expression ([expr.new]/1)" else
        if nofunTypeIdFollows st inner && !ptrFnTypeIdFollows st inner then
          fail inner "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet" else
        -- [dcl.name]/1: a type-id of a function type is no nofun-type-id
        if funTypeIdFollows st inner then
          fail inner "the parenthesized type-id of a new-expression shall be a nofun-type-id ([expr.new]/1, [dcl.name]/1), and a function type is none" else
        -- S64: a nofun-type-id of an array type ([dcl.name]/1's noptr-abstract-declarator `[ constant-expression opt ]`):
        -- the first bound a literal or omitted (an array of unknown bound), the later ones literals
        let arrayTypeId : Option (Except Err ((Bool × Ty) × Option (Option Expr × Bool) × List Token)) :=
          match declSpecs st inner [] false with
          | .ok ((c0, b), ts1) =>
            let r := ptrOps st ts1 c0 b
            if !isPunct "[" r.2 then none else some (do
              let (bound, ts2) ← (match r.2 with
                | _ :: { tok := .punct "]", .. } :: rest => pure (none, rest)
                | _ :: { tok := .int l, .. } :: { tok := .punct "]", .. } :: rest => pure (some (Expr.int l), rest)
                | { line := l, .. } :: _ => .error s!"line {l}: an array bound other than a literal is not in the reference yet"
                | [] => .error "internal: an array bound"
                : Except Err (Option Expr × List Token))
              let (ct, ts3) ← laterBounds r.1.1 r.1.2 ts2
              let (_, ts4) ← expect ")" ts3
              pure (ct, some (bound, true), ts4))
          | .error _ => none
        match arrayTypeId with
        | some r => r
        | none => do
          let (ct, ts) ← typeId st inner
          let (_, ts) ← expect ")" ts
          pure (ct, none, ts)
      else do
        if placeholder ts then fail ts "a placeholder type in a new-expression ([expr.new]/2) is not in the reference yet" else
        if !startsType st ts then fail ts "expected the new-type-id of a new-expression ([expr.new]/1)" else
        let ((c, b), ts) ← declSpecs st ts [] false
        let r := ptrOps st ts c b
        if isPunct "[" r.2 then do
          -- S64: a noptr-new-declarator: `[ expression opt ]`, then `[ constant-expression ]`s
          let (bound, ts) ← (if isPunct "]" (r.2.drop 1) then pure (none, r.2.drop 2) else do
              let (e, ts) ← expression st fuel (r.2.drop 1)
              let (_, ts) ← expect "]" ts
              pure (some e, ts) : Except Err (Option Expr × List Token))
          let (ct, ts) ← laterBounds r.1.1 r.1.2 ts
          pure (ct, some (bound, false), ts)
        else pure (r.1, none, r.2) : Except Err ((Bool × Ty) × Option (Option Expr × Bool) × List Token))
    let mk (init : Option Init) (paren : Bool) : Expr := match arr with
      | some (bound, typeIdForm) => .newArr global place c t bound typeIdForm init paren point
      | none => .newE global place c t init paren point
    -- the new-initializer
    if isPunct "(" ts then do
      let (args, ts) ← argList st fuel [] (ts.drop 1)
      pure (mk (some (.list (args.map clauseOf))) true, ts)
    else if isPunct "{" ts then do
      let (i, ts) ← bracedInit st fuel [] (ts.drop 1)
      pure (mk (some i) false, ts)
    else pure (mk none false, ts)

/-- S63: the rest of a delete-expression after `delete` ([expr.delete]/1), `global` after `::`: "Whenever the delete keyword
is immediately followed by empty square brackets, it shall be interpreted as the second alternative", an array delete
expression (S64: `Expr.deleteArr`, its operand a cast-expression; before, a stop); otherwise a single-object delete
expression, its operand a cast-expression (a `[` not followed by `]` begins a lambda-expression, the footnote's, which
`castExpr` stops on). -/
def deleteExpr (st : State) (fuel : Nat) (global : Bool) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 => do
    let point := st.len
    if isPunct "[" ts && isPunct "]" (ts.drop 1) then do
      let (e, ts) ← castExpr st fuel (ts.drop 2)
      return (.deleteArr global e point, ts)
    let (e, ts) ← castExpr st fuel ts
    pure (.deleteE global e point, ts)

/-- cast-expression, [expr.cast]. -/
def castExpr (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    -- [expr.cast]/2: `( nofun-type-id ) cast-expression`; [dcl.ambig.res]/2 (note): no construct could be both a
    -- nofun-type-id and an expression, so `(int())+1` and `(int(a))+1` are expressions ([dcl.name]/1: `int()` is no
    -- nofun-type-id, and `int(a)` no type-id)
    if isPunct "(" ts && startsType st (ts.drop 1) && nofunTypeIdFollows st (ts.drop 1) && !ptrFnTypeIdFollows st (ts.drop 1) then
      fail (ts.drop 1) "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet"
    else if isPunct "(" ts && startsType st (ts.drop 1) && typeIdInParens st (ts.drop 1) then do
      let ((c, t), ts) ← typeId st (ts.drop 1)
      let (_, ts) ← expect ")" ts
      let (e, ts) ← castExpr st fuel ts
      pure (.cast .cstyle c t e, ts)
    else unary st fuel ts

/-- The binary operators from multiplicative-expression up to logical-or-expression,
as precedence levels ([expr.mul] to [expr.log.or]). Level 0 binds loosest. -/
def binary (st : State) (fuel : Nat) (lvl : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    if lvl ≥ 12 then castExpr st fuel ts
    else do
      let (l, ts) ← binary st fuel (lvl + 1) ts
      binaryRest st fuel lvl l ts

def binaryRest (st : State) (fuel : Nat) (lvl : Nat) (l : Expr) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    let ops : List String :=
      match lvl with
      | 0 => ["||"] | 1 => ["&&"] | 2 => ["|"] | 3 => ["^"] | 4 => ["&"] | 5 => ["==", "!="]
      | 6 => ["<", ">", "<=", ">="] | 7 => ["<=>"] | 8 => ["<<", ">>"] | 9 => ["+", "-"]
      | 10 => ["*", "/", "%"]
      | _ => [".*", "->*"]   -- pm-expression, [expr.mptr.oper]/1
    match ts with
    | { tok := .punct p, .. } :: rest =>
      if ops.contains p then do
        let (r, ts) ← binary st fuel (lvl + 1) rest
        binaryRest st fuel lvl (.binary p l r) ts
      else .ok (l, ts)
    | _ => .ok (l, ts)

/-- conditional-expression and assignment-expression, [expr.cond], [expr.assign]. -/
def assignment (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    match ts with
    -- throw-expression ([expr.throw]): `throw` and an optional assignment-expression, absent where
    -- what follows cannot begin one
    | { tok := .keyword "throw", .. } :: rest =>
      match rest with
      | [] => .ok (.throw none, rest)
      | { tok := .punct p, .. } :: _ =>
        if [";", ")", "]", "}", ",", ":"].contains p then .ok (.throw none, rest)
        else do
          let (e, ts) ← assignment st fuel rest
          pure (.throw (some e), ts)
      | _ => do
        let (e, ts) ← assignment st fuel rest
        pure (.throw (some e), ts)
    | _ => do
    let (c, ts) ← binary st fuel 0 ts
    match ts with
    | { tok := .punct "?", .. } :: rest => do
      let (a, ts) ← expression st fuel rest
      let (_, ts) ← expect ":" ts
      let (b, ts) ← assignment st fuel ts
      pure (.cond c a b, ts)
    | { tok := .punct p, .. } :: rest =>
      if p == "=" && isPunct "{" rest then do
        -- [expr.assign]/8: a braced-init-list on the right of an assignment
        let (i, ts) ← bracedInit st fuel [] (rest.drop 1)
        pure (.assign p c (bracedExpr i), ts)
      else if ["=", "*=", "/=", "%=", "+=", "-=", ">>=", "<<=", "&=", "^=", "|="].contains p then do
        let (r, ts) ← assignment st fuel rest
        pure (.assign p c r, ts)
      else pure (c, ts)
    | _ => pure (c, ts)

/-- conditional-expression ([expr.cond]): a logical-or-expression, or one followed by
`? expression : assignment-expression`. The width of a bit-field is the longest one
([class.mem.general]/14). -/
def conditional (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 => do
    let (c, ts) ← binary st fuel 0 ts
    if isPunct "?" ts then do
      let (a, ts) ← expression st fuel (ts.drop 1)
      let (_, ts) ← expect ":" ts
      let (b, ts) ← assignment st fuel ts
      pure (.cond c a b, ts)
    else pure (c, ts)

/-- expression, [expr.comma]. -/
def expression (st : State) (fuel : Nat) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 => do
    let (e, ts) ← assignment st fuel ts
    commaRest st fuel e ts

def commaRest (st : State) (fuel : Nat) (e : Expr) : P Expr := fun ts =>
  match fuel with
  | 0 => fail ts "expression too deeply nested"
  | fuel + 1 =>
    if isPunct "," ts then do
      let (r, ts) ← assignment st fuel (ts.drop 1)
      commaRest st fuel (.comma e r) ts
    else .ok (e, ts)

/-- initializer-clause ([dcl.init.general]/1). -/
def initClause (st : State) (fuel : Nat) : P Init := fun ts =>
  match fuel with
  | 0 => fail ts "initializer nested too deeply"
  | fuel + 1 =>
    if isPunct "{" ts then bracedInit st fuel [] (ts.drop 1)
    else do
      let (e, ts) ← assignment st (min fuel depthLimit) ts
      pure (.expr e, ts)
/-- The rest of a braced-init-list after `{`; a trailing comma is allowed. A clause that
starts with `.` and an identifier is a designated-initializer-clause ([dcl.init.general]/1). -/
def bracedInit (st : State) (fuel : Nat) (acc : List Init) : P Init := fun ts =>
  match fuel with
  | 0 => fail ts "initializer too long"
  | fuel + 1 =>
    if isPunct "}" ts then pure (.list acc.reverse, ts.drop 1)
    else do
      let (c, ts) ← (match ts with
        | { tok := .punct ".", .. } :: { tok := .ident n, .. } :: rest =>
          -- designator brace-or-equal-initializer
          if isPunct "=" rest then do
            let (i, ts) ← initClause st fuel (rest.drop 1)
            pure (.desig n i, ts)
          else if isPunct "{" rest then do
            let (i, ts) ← bracedInit st fuel [] (rest.drop 1)
            pure (.desig n i, ts)
          else fail rest "expected '=' or '{' after a designator"
        | _ => initClause st fuel ts : Except Err (Init × List Token))
      if isPunct "," ts then bracedInit st fuel (c :: acc) (ts.drop 1)
      else do
        let (_, ts) ← expect "}" ts
        pure (.list (c :: acc).reverse, ts)
end

/-! S77: alignment-specifiers ([dcl.attr.grammar]/1, [dcl.align]). -/

/-- S77: the alignment-specifiers of an attribute-specifier-seq at the start of `ts` ([dcl.attr.grammar]/1): `alignas (
nofun-type-id )`, whose effect is `alignas ( alignof ( nofun-type-id ) )`'s ([dcl.align]/3), so held as that expression, taken as
`sizeof` takes its type-id ([dcl.ambig.res]/2: a nofun-type-id when the parenthesized tokens are one, `typeIdInParens`; one with a
parenthesized abstract declarator stops, `nofunTypeIdFollows`; `T()` is none, [dcl.name]/1, but the expression `T()`), and `alignas
( constant-expression )` (a conditional-expression, [expr.const.core]/1). An ellipsis makes a pack expansion (/1, [temp.variadic]),
and an attribute-specifier `[[ ... ]]` among them is an attribute: both stop. None but where the tokens start with `alignas`, so the
parse of every declaration without one is unchanged (`Formal/AlignSpec.lean`). -/
def alignSpecs (st : State) : Nat → List Token → Except Err (List AlignSpec × List Token)
  | 0, ts => fail ts "attribute-specifier-seq too long"
  | fuel + 1, ts@({ tok := .keyword "alignas", .. } :: rest) => do
    let line := lineOf ts
    let (_, r) ← expect "(" rest
    let (e, r) ← (if startsType st r && nofunTypeIdFollows st r && !ptrFnTypeIdFollows st r then
        fail r "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet"
      else if startsType st r && typeIdInParens st r then do
        let ((_, t), r) ← typeId st r
        pure (Expr.alignofType t, r)
      else match typeId st r with
        | .ok (_, { tok := .punct "...", .. } :: _) => fail r alignasPack
        | _ => conditional st depthLimit r : Except Err (Expr × List Token))
    if isPunct "..." r then fail r alignasPack else
    let (_, r) ← expect ")" r
    let (more, r) ← alignSpecs st fuel r
    pure ({ line := line, e := e } :: more, r)
  | _ + 1, ts@({ tok := .punct "[", .. } :: { tok := .punct "[", .. } :: _) => fail ts "an attribute is not in the reference yet"
  | _ + 1, ts => pure ([], ts)
where
  alignasPack : String := "an alignment-specifier with an ellipsis, a pack expansion ([dcl.align]/1, [temp.variadic]), is not in the reference yet"

/-- S77: `alignSpecs` where the tokens start with `alignas`, else none and the tokens unchanged. -/
def alignsAt (st : State) (ts : List Token) : Except Err (List AlignSpec × List Token) :=
  if isKw "alignas" ts then alignSpecs st 64 ts else pure ([], ts)

/-- S77: the tokens after the alignment-specifiers at their start, without parsing them (`alignas` and a balanced parenthesized
group each): the shapes of a class-head and of `class-key attribute-specifier-seq identifier ;` ([class.pre]/1, [dcl.type.elab]/2)
are those of the tokens after the class-key and its attribute-specifier-seq. -/
def skipAligns : Nat → List Token → List Token
  | fuel + 1, ts@({ tok := .keyword "alignas", .. } :: rest@({ tok := .punct "(", .. } :: _)) =>
    match group "(" ")" 0 [] rest with
    | .ok (_, r) => skipAligns fuel r
    | .error _ => ts
  | _, ts => ts

/-- S77: [dcl.align]/1: the message for an alignment-specifier appertaining to an entity of which `what` says what it is. -/
def alignNotHere (what : String) : String := alignNotHereEarly what

/-- S77: the alignment-specifiers at the start of a declaration (`lead`) appertain to each entity its declarators declare
([dcl.pre]/4, [class.mem.general]/18): when it has none, or declares a function, a typedef-name or anything else, the
declaration is ill-formed with `why`. -/
def leadNone (lead : List AlignSpec) (ts : List Token) (why : String) : Except Err Unit :=
  if lead.isEmpty then pure () else fail ts why

/-- S77: the messages for an attribute-specifier-seq with alignment-specifiers at the start of a declaration that is no
simple-declaration with an init-declarator-list ([dcl.pre]/1: `attribute-specifier-seq decl-specifier-seq init-declarator-list ;`)
or member-declaration with a member-declarator-list ([class.mem.general]/18). -/
def leadNoDeclarator : String :=
  "an attribute-specifier-seq at the start of a simple-declaration needs an init-declarator-list, whose entities it appertains to ([dcl.pre]/1, /4)"
def leadNoMemberDeclarator : String :=
  "the attribute-specifier-seq of a member-declaration shall not appear if its member-declarator-list is omitted ([class.mem.general]/18)"
def leadOther : String :=
  "an attribute-specifier-seq with an alignment-specifier at the start of a declaration that declares no variable or class data member ([dcl.pre]/1, [dcl.align]/1)"

/-- S77: the alignment-specifiers `lead` at the start of the declaration, before those after its declarator-id. -/
def withAligns (lead : List AlignSpec) (d : VarDecl) : VarDecl :=
  if lead.isEmpty then d else { d with aligns := lead ++ d.aligns }

/-- declarator for the subset: pointer operators, a name, array bounds ([dcl.decl]), and
parentheses around a declarator. The last component says that the outermost bound is omitted
([dcl.array]). -/
def declaratorAN (fuel : Nat) (st : State) (c : Bool) (b : Ty) (spec : Bool := true) (fnOk : Bool := false) : P ((String × Bool × Ty × Bool) × List AlignSpec) := fun ts0 =>
  let ((c, t), ts) := ptrOps st ts0 c b spec
  let spec := spec && ts.length == ts0.length
  match fuel, ts with
  | 0, _ => fail ts "declarator too deeply nested"
  -- [dcl.meaning.general]/8: in `T ( D1 )` the declarator-id has the type it has in `T D1`. With a
  -- ptr-operator in front of D1, an array or function suffix after the parentheses makes a pointer
  -- or reference to an array or a function. Without one, the parentheses do not alter the binding:
  -- the array bounds after them apply to `T` first ([dcl.array]/3), then D1, which fills them
  | fuel + 1, lp@{ tok := .punct "(", .. } :: rest =>
    if startsPtrOp rest then
      match group "(" ")" 0 [] (lp :: rest) with
      -- S92: `T ( ptr-operator D1 ) parameters-and-qualifiers`: in `T D1`'s place, the declarator-id has the type D1 gives a
      -- function type returning `T` ([dcl.meaning.general]/8, [dcl.fct]/1): a pointer or reference to a function, an array of
      -- pointers to functions
      | .ok (g, after@({ tok := .punct "(", .. } :: _)) => do
        if topConst c t then fail ts fnConstReturn else
        let (f, after) ← fnSuffix st fuel t after
        if isPunct "(" after then fail after functionReturnsFunction else
        if isPunct "[" after then fail after functionReturnsArray else
        let (d, left) ← declaratorAN fuel st false f false fnOk ((g.drop 1).dropLast)
        -- a function declarator inside: a function returning a pointer or reference to a function (`int (*h())(int)`); S93:
        -- where the caller declares a function (`fnOk`), the declarator-id's type is that of its declarator-id in `T D1`
        -- ([dcl.meaning.general]/8), the function type's return type, and the function declarator's parameters-and-qualifiers
        -- come next, before the tokens after the outer suffix, for the caller to parse as the function's own (its parameters
        -- declared in its function parameter scope; the outer parameter-declaration-clause for the type only, MODEL.md 2.1)
        if isPunct "(" left && fnOk && couldBeParams st (left.drop 1) then
          if hasMemFn d.1.2.2.1 then fail ts "a pointer to member function is not in the reference yet" else
          pure (d, left ++ after)
        else
        if isPunct "(" left then fail left "a function returning a pointer or reference to a function is not in the reference yet" else
        -- S93: a qualified declarator-id in parentheses (`int (*S::h())(int)`; before, "expected ')'", a false ill-formed report)
        if isPunct "::" left then fail left qualifiedInParens else
        if !left.isEmpty then fail left "expected ')'" else
        if hasMemFn d.1.2.2.1 then fail ts "a pointer to member function is not in the reference yet" else
        pure (d, after)
      | _ => do
      let (d, after) ← declaratorAN fuel st c t spec false rest
      let (_, after) ← expect ")" after
      if isPunct "[" after || isPunct "(" after then
        fail after "a declarator of a pointer or reference to an array is not in the reference yet"
      else pure (d, after)
    else match group "(" ")" 0 [] (lp :: rest) with
      | .ok (g, after) => do
        let (t', after') ← arraySuffix c t after
        let (d, left) ← declaratorAN fuel st c t' (spec && t' == t) fnOk ((g.drop 1).dropLast)
        -- S92: a function declarator in the parentheses (`int (h());`, [dcl.meaning.general]/8; called ill-formed before,
        -- "expected ')'", a bug): a function returning a function or an array if a suffix follows them ([dcl.fct]/16); S93:
        -- where the caller declares a function (`fnOk`), the function declarator's parameters-and-qualifiers come next, for the
        -- caller to parse as the function's own; else a function declaration the subset does not model in this form
        if isPunct "(" left then
          if isPunct "(" after then fail after functionReturnsFunction
          else if isPunct "[" after then fail after functionReturnsArray
          else if fnOk && couldBeParams st (left.drop 1) then pure (d, left ++ after')
          else fail left "a function declarator in parentheses is not in the reference yet"
        else if isPunct "::" left then fail left qualifiedInParens
        else if !left.isEmpty then fail left "expected ')'" else pure (d, after')
      | .error e => .error e
  | _, _ =>
  match ts with
  | { tok := .ident n, .. } :: rest => do
    -- S77: the attribute-specifier-seq after the declarator-id appertains to the entity declared ([dcl.meaning.general]/1);
    -- one after an array declarator's `]` to the array type ([dcl.array]/3), which [dcl.align]/1 does not allow
    let (al, rest) ← alignsAt st rest
    let ((d, ts) : (String × Bool × Ty × Bool) × List Token) ← (match rest with
      | { tok := .punct "[", .. } :: { tok := .punct "]", .. } :: rest => do
        let (inner, ts) ← arraySuffix c t rest
        pure ((n, false, .array (c || elemConst inner) inner 0, true), ts)
      | rest => do
        let (t', ts) ← arraySuffix c t rest
        pure ((n, (match t' with | .array .. => false | _ => c), t', false), ts))
    if isKw "alignas" ts then fail ts (alignNotHere "the array type of an array declarator ([dcl.array]/3)") else
    pure ((d, al), ts)
  -- S77: an attribute-specifier-seq after a ptr-operator appertains to the pointer, reference or pointer-to-member type; at the
  -- start of a declarator, after the decl-specifier-seq, to the type it determines ([dcl.spec.general]/1)
  | { tok := .keyword "alignas", .. } :: _ =>
    if ts.length == ts0.length then fail ts (alignNotHere "the type determined by the preceding decl-specifiers ([dcl.spec.general]/1)")
    else fail ts (alignNotHere "the pointer, reference or pointer-to-member type of a ptr-operator ([dcl.ptr]/1, [dcl.ref]/1, [dcl.mptr]/2)")
  -- operator-function-id for the assignment operator ([over.oper.general]/1, [over.assign])
  | { tok := .keyword "operator", .. } :: { tok := .punct "=", .. } :: rest => pure ((("operator=", c, t, false), []), rest)
  -- `operator==`, declared only by the implementation's `type_info` ([type.info]; component 12): a
  -- member function no expression of the subset calls, `==` on its class stopping (`Env.laterOperator`)
  | { tok := .keyword "operator", origin := .impl, .. } :: { tok := .punct "==", .. } :: rest => pure ((("operator==", c, t, false), []), rest)
  -- S62: the global allocation and deallocation functions, declared only by the implementation's <new> ([new.syn];
  -- component 12): `operator new`, `operator new[]`, `operator delete`, `operator delete[]` ([over.oper.general]/1)
  | { tok := .keyword "operator", origin := .impl, .. } :: { tok := .keyword k, .. } :: { tok := .punct "[", .. } :: { tok := .punct "]", .. } :: rest =>
    if k == "new" || k == "delete" then pure (((s!"operator {k}[]", c, t, false), []), rest)
    else fail ts "an operator function other than the assignment operator, or a conversion function, is not in the reference yet"
  | { tok := .keyword "operator", origin := .impl, .. } :: { tok := .keyword k, .. } :: rest =>
    if k == "new" || k == "delete" then pure (((s!"operator {k}", c, t, false), []), rest)
    else fail ts "an operator function other than the assignment operator, or a conversion function, is not in the reference yet"
  | { tok := .keyword "operator", .. } :: _ =>
    fail ts "an operator function other than the assignment operator, or a conversion function, is not in the reference yet"
  | { tok := .punct "...", .. } :: _ => fail ts "a pack is not in the reference yet"
  | _ => fail ts "expected a declarator name"

/-- S77: a declarator and the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1), for the declarations of
variables and data members, which take them. -/
def declaratorA (st : State) (c : Bool) (b : Ty) (fnOk : Bool := false) : P ((String × Bool × Ty × Bool) × List AlignSpec) :=
  declaratorAN 64 st c b true fnOk

/-- A declarator whose declarator-id has no alignment-specifier after it: a typedef-name's, a function's in a
linkage-specification (S77: one with them is ill-formed, [dcl.align]/1). -/
def declarator (st : State) (c : Bool) (b : Ty) : P (String × Bool × Ty × Bool) := fun ts => do
  let ((d, al), r) ← declaratorA st c b false ts
  if !al.isEmpty then fail ts (alignNotHere "the entity declared, which is not a variable or a class data member") else
  pure (d, r)


/-- [basic.scope.scope]/4, /6: a declaration of a variable, function or enumerator `n`
corresponds to, and conflicts with, a typedef-name `n` declared in the same scope. -/
def notTypedef (st : State) (n : String) (ts : List Token) : Except Err Unit := do
  notNamespace st n ts
  notUsing st n .nonType ts
  match scopeEntry st n with
  | some (_, true) => fail ts s!"'{n}' is declared as a typedef-name in this scope"
  | _ => pure ()

/-- Whether the tokens begin an enum-specifier or an opaque-enum-declaration rather than
a use of an enumeration's name. -/
def startsEnumDef : List Token → Bool
  | { tok := .keyword "enum", .. } :: rest =>
    let rest := if isKw "class" rest || isKw "struct" rest then rest.drop 1 else rest
    let rest := match rest with
      | { tok := .ident _, .. } :: r => r
      | r => r
    isPunct "{" rest || isPunct ":" rest
  | _ => false

/-- Whether the tokens begin a class-specifier or a declaration `class-key identifier ;`
rather than a use of a class name ([class.pre]/1, [dcl.type.elab]/2). The class-head-name may
be qualified ([class.pre]/3). -/
def startsClassDef : List Token → Bool
  | { tok := .keyword k, .. } :: rest =>
    (k == "struct" || k == "class" || k == "union") &&
    -- S77: after the class-key's attribute-specifier-seq ([class.pre]/1, [dcl.type.elab]/1)
    classHeadShape (skipAligns 64 rest)
  | _ => false
where
  qualHead : List Token → Bool
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: r => qualHead r
    | { tok := .ident _, .. } :: { tok := .ident "final", .. } :: r => isPunct "{" r || isPunct ":" r
    | { tok := .ident _, .. } :: r => isPunct "{" r || isPunct ":" r
    | _ => false
  /-- The tokens after the class-key (and, S77, its attribute-specifier-seq): a class-head-name, perhaps qualified, and `final`,
  then `{` or `:`, or `;` for an unqualified one; or `{` alone. -/
  classHeadShape : List Token → Bool
    | rest@({ tok := .ident _, .. } :: { tok := .punct "::", .. } :: _) => qualHead rest
    | { tok := .punct "::", .. } :: r@({ tok := .ident _, .. } :: { tok := .punct "::", .. } :: _) => qualHead r
    | { tok := .ident _, .. } :: { tok := .ident "final", .. } :: r => isPunct "{" r || isPunct ":" r
    | { tok := .ident _, .. } :: r => isPunct "{" r || isPunct ";" r || isPunct ":" r
    | r => isPunct "{" r

def isClassFwd : List Token → Bool
  | _ :: rest => fwdShape (skipAligns 64 rest)
  | _ => false
where
  /-- S77: an identifier and `;` after the class-key and its attribute-specifier-seq ([dcl.type.elab]/2). -/
  fwdShape : List Token → Bool
    | { tok := .ident _, .. } :: { tok := .punct ";", .. } :: _ => true
    | _ => false

/-- Whether the tokens begin the class-specifier of an unnamed class with a base-clause, `class-key :`
([class.pre]/1), taken only after `typedef` (`typedefDefines`): elsewhere it stops as a class defined
other than at the start of a declaration. -/
def startsUnnamedBase : List Token → Bool
  | { tok := .keyword k, .. } :: rest => (k == "struct" || k == "class" || k == "union") && isPunct ":" (skipAligns 64 rest)
  | _ => false

/-- The type a type alias of `t` with top-level const `c` denotes, as its declaration holds it
(`Kind.type`): `(c, t)`, except that an array type has its const in its elements already
([basic.type.qualifier]/3, `qualify`) and a reference type none, cv-qualifiers introduced through a
typedef-name on a reference type being ignored ([dcl.ref]/1). -/
def aliasType (c : Bool) (t : Ty) : Bool × Ty := (topConst c t, t)

/-- One type alias `n` of type `t` (`c` its top-level const) that a typedef declaration or an
alias-declaration declares, with the type it denotes (`aliasType`): none for a redeclaration in the same
scope, which must denote the same type, its const included ([basic.scope.scope]/6, [dcl.type.cv]/1), and
declares nothing new; in a class not even that ([class.mem.general]/8). -/
def aliasOne (st : State) (inClass : Bool) (n : String) (c : Bool) (t : Ty) (ts : List Token) : Except Err (Option (String × Bool × Ty)) := do
  let q := aliasType c t
  notNamespace st n ts
  notUsing st n (.type q.2 true q.1) ts
  match (classify { st := st, lookup := .innermost } n).kind with
    | .none => pure (some (n, q))
    | .type t' _ c' =>
      -- [class.mem.general]/8: in a class, not even as the same type
      if (c', t') == q && !inClass then pure none else fail ts s!"'{n}' is redeclared as a type alias"
    | .nonType | .nspace .. | .nsAlias .. => fail ts s!"redeclaration of '{n}'"

/-- The declarators of a typedef declaration over the decl-specifier-seq's type `b` (`c` its const), up
to and including `;` ([dcl.typedef]/1): the type aliases it declares, each with the line of its
declarator, in order. -/
def aliasDeclarators (st : State) (fuel : Nat) (inClass : Bool) (c : Bool) (b : Ty) (acc : List (String × (Bool × Ty) × Nat) := []) :
    P (List (String × (Bool × Ty) × Nat)) := fun ts =>
  match fuel with
  | 0 => fail ts "declaration too long"
  | fuel + 1 => do
    let l := lineOf ts
    let ((n, dc, t, unknown), ts) ← declarator st c b ts
    if unknown then fail ts "a type alias of an array of unknown bound is not in the reference yet" else
    -- S93: a type alias of a function type (`typedef int F(int);`; before, "a type alias of a function type is not in the
    -- reference yet")
    let ((dc, t), ts) ← (if isPunct "(" ts then do
        let (f, ts) ← fnAliasSuffix st dc t ts
        pure ((false, f), ts)
      else pure ((dc, t), ts) : Except Err ((Bool × Ty) × List Token))
    let a ← aliasOne st inClass n dc t ts
    let acc := (a.map fun (n, q) => (n, q, l)).toList ++ acc
    let st := match a with | some (n, k, t) => st.declare n (.type t true k) | none => st
    if isPunct "," ts then aliasDeclarators st fuel inClass c b acc (ts.drop 1)
    else do
      let (_, ts) ← expect ";" ts
      pure (acc.reverse, ts)

/-- [dcl.typedef]/4: the typedef name for linkage purposes of an unnamed class or enumeration of type `b`
defined in a typedef declaration whose type aliases are `ns`: the first typedef-name the declaration
declares to be of type `b`, with the line of its declarator; none if every declarator gives another type
(`typedef struct { } *P;`), `const b` among them (`typedef const struct { } CT;`: `const C` is not of type
C, [basic.type.qualifier]/1). -/
def linkageName (b : Ty) (ns : List (String × (Bool × Ty) × Nat)) : Option (String × Nat) :=
  (ns.find? (·.2.1 == (false, b))).map fun (n, _, l) => (n, l)

/-- Whether the tokens begin an alias-declaration `using identifier =` ([dcl.pre]/1). -/
def isAliasDecl : List Token → Bool
  | { tok := .keyword "using", .. } :: { tok := .ident _, .. } :: { tok := .punct "=", .. } :: _ => true
  -- S77: `using identifier attribute-specifier-seq = defining-type-id ;` ([dcl.pre]/1), its alignment-specifiers ill-formed
  | { tok := .keyword "using", .. } :: { tok := .ident _, .. } :: rest@({ tok := .keyword "alignas", .. } :: _) => isPunct "=" (skipAligns 64 rest)
  | _ => false

/-- Whether the tokens begin a using-declaration rather than an alias-declaration, a using-directive or a
using-enum-declaration ([dcl.pre]/1). -/
def isUsingDeclaration (ts : List Token) : Bool :=
  isKw "using" ts && !isAliasDecl ts && !isKw "namespace" (ts.drop 1) && !isKw "enum" (ts.drop 1)

/-- A typedef declaration or an alias-declaration ([dcl.typedef]/1, /2), up to and including
`;`: the type aliases it declares. A redeclaration in the same scope must denote the same type
([basic.scope.scope]/6) and declares nothing new. A class-specifier or enum-specifier at the start of a
typedef declaration's decl-specifier-seq is the caller's (`typedefDefines`); one in an alias-declaration
stops: whether its class or enumeration has a typedef name for linkage purposes is unsettled (MODEL.md 14
[I]). -/
def aliasDecl (st : State) (fuel : Nat) (inClass : Bool) : P (List (String × Bool × Ty)) := fun ts =>
  if isAliasDecl ts then
    -- S77: an alias-declaration's attribute-specifier-seq appertains to its typedef-name ([dcl.pre]/1, [dcl.typedef]/2)
    if isKw "alignas" (ts.drop 2) then fail (ts.drop 2) (alignNotHere "a typedef-name ([dcl.typedef]/1, /2)") else
    match ts with
    | _ :: { tok := .ident n, .. } :: _ :: rest => do
      -- [dcl.typedef]/2, /4: an alias-declaration "has the same semantics as if it were introduced by the
      -- typedef specifier", but /4 and [basic.link]/4 speak of a class "defined in a typedef declaration"
      -- after `const` too ([dcl.spec.general]/1)
      let spec := if isKw "const" rest then rest.drop 1 else rest
      if (startsClassDef spec && !isClassFwd spec) || startsEnumDef spec then
        if (match spec.drop 1 with | { tok := .ident _, .. } :: _ => true | _ => false) &&
           !(startsEnumDef spec && (isKw "class" (spec.drop 1) || isKw "struct" (spec.drop 1)))
        then fail rest "a class or enumeration defined in an alias-declaration is not in the reference yet"
        else fail rest "an unnamed class or enumeration defined in an alias-declaration is not in the reference yet: whether it has a typedef name for linkage purposes is unsettled ([dcl.typedef]/2, /4; Clang names it by the alias, GCC does not)"
      else
      -- [dcl.typedef]/2: the identifier is not looked up; the defining-type-id follows
      let ((c, b), rest) ← declSpecs st rest [] false
      let ((c, t), rest) := ptrOps st rest c b
      -- S92: a pointer or reference to a function type, `using F = int(*)(int);`
      let ((c, t), rest) ← (match ptrFnInner st depthLimit c t rest with
        | some x => do
          let (ct, n, r) ← x
          if n != "" then fail rest "expected ';'" else pure (ct, r)
        | none => pure ((c, t), rest) : Except Err ((Bool × Ty) × List Token))
      let (t', rest) ← arraySuffix c t rest
      -- S93: a defining-type-id of a function type (`using F = int(int);`, `using G = int();`; before, "a function type or a
      -- parenthesized abstract declarator in a type-id is not in the reference yet"); [dcl.name]/1: a parenthesized abstract
      -- declarator stops still
      let ((c, t'), rest) ← (if isPunct "(" rest then
          if startsPtrOp (rest.drop 1) || isPunct "(" (rest.drop 1) then
            fail rest "a function type or a parenthesized abstract declarator in a type-id is not in the reference yet"
          else if (match t' with | .array .. => true | _ => false) then
            fail rest "the element type of an array shall not be a function type ([dcl.array]/4)"
          else do
            let (f, rest) ← fnAliasSuffix st c t' rest
            pure ((false, f), rest)
        else pure ((c, t'), rest) : Except Err ((Bool × Ty) × List Token))
      let (_, rest) ← expect ";" rest
      let a ← aliasOne st inClass n (match t' with | .array .. => false | _ => c) t' rest
      pure (a.toList, rest)
    | _ => fail ts "expected an alias-declaration"
  else if isKw "using" ts && isKw "namespace" (ts.drop 1) then fail ts "internal: a using-directive taken for an alias-declaration"
  else if isKw "using" ts then fail ts "internal: a using-declaration taken for an alias-declaration"
  else do
    let ((c, b), ts) ← declSpecs st (ts.drop 1) [] false
    -- [dcl.typedef]/1: at least one declarator
    if isPunct ";" ts then fail ts "a typedef declaration without a declarator" else
    let (ns, ts) ← aliasDeclarators st fuel inClass c b [] ts
    pure (ns.map fun (n, q, _) => (n, q), ts)

/-- Whether the tokens begin a class-specifier or an enum-specifier that defines a class or an enumeration,
the class-specifier of an unnamed class with a base-clause only after `typedef` (`td`, `startsUnnamedBase`). -/
def definesHere (td : Bool) (ts : List Token) : Bool :=
  (startsClassDef ts && !isClassFwd ts) || (td && startsUnnamedBase ts) || startsEnumDef ts

/-- The decl-specifiers `typedef` and `const` before a class-specifier or an enum-specifier that defines a
class or an enumeration, in either order ([dcl.spec.general]/1: decl-specifiers in any order; at most one
of each, /2 and [dcl.type.general]/2): whether `typedef` and `const` are among them, and the tokens at the
specifier; none if the tokens do not begin such a decl-specifier-seq. `const` combines with a
class-specifier or an enum-specifier ([dcl.type.general]/2: "const can be combined with any type
specifier except itself"; [dcl.type.cv]/1 presupposes it). -/
def leadingDefines (ts : List Token) : Option (Bool × Bool × List Token) :=
  match ts with
  | { tok := .keyword "typedef", .. } :: { tok := .keyword "const", .. } :: r
  | { tok := .keyword "const", .. } :: { tok := .keyword "typedef", .. } :: r =>
    if definesHere true r then some (true, true, r) else none
  | { tok := .keyword "typedef", .. } :: r => if definesHere true r then some (true, false, r) else none
  | { tok := .keyword "const", .. } :: r => if definesHere false r then some (false, true, r) else none
  | _ => none

/-- Whether the tokens begin a typedef declaration whose decl-specifier-seq starts with a class-specifier
or an enum-specifier, which defines the class or enumeration ([dcl.typedef]/4), `const` before or after
`typedef` (`leadingDefines`). -/
def typedefDefines (ts : List Token) : Bool :=
  match leadingDefines ts with
  | some (td, _, _) => td
  | none => false

/-- The leading decl-specifiers of a declaration (`leadingDefines`): `typedef`, `const` and the tokens at
the specifier; none of them, and the tokens as they are, if they do not begin with such a
decl-specifier-seq. -/
def leading (ts : List Token) : Bool × Bool × List Token :=
  (leadingDefines ts).getD (false, false, ts)

/-- The tokens a decl-specifier-seq may have before a `typedef` that `typedefFirst` moves: the keywords of
`staticScan`, the class-keys and `enum` of an elaborated-type-specifier, and the identifiers and `::` of a
type name. -/
def typedefScan (t : Token) : Bool :=
  match t.tok with
  | .keyword k => staticScan.contains k || ["struct", "class", "union", "enum"].contains k
  | .ident _ => true
  | .punct "::" => true
  | _ => false

/-- [dcl.spec.general]/1: the decl-specifiers in any order, so a `typedef` after other leading decl-specifiers
(`const typedef int CI;`, `int typedef I;`, `S const typedef CS;`), among the tokens `typedefScan` reads past,
makes the declaration the typedef declaration with `typedef` first ([dcl.typedef]/1); otherwise the tokens are
unchanged. -/
def typedefFirst (ts : List Token) : List Token :=
  let rec go : List Token → List Token → Option (List Token)
    | acc, t@{ tok := .keyword "typedef", .. } :: rest => if acc.isEmpty then none else some (t :: acc.reverse ++ rest)
    | acc, t :: rest => if typedefScan t then go (t :: acc) rest else none
    | _, [] => none
  (go [] ts).getD ts

/-- The `const` right after a class-specifier or an enum-specifier ([dcl.spec.general]/1), with `lc`, a
`const` before it: the decl-specifier-seq's const, and the tokens after it; a second `const` is ill-formed
([dcl.type.general]/2: `const` combines with any type specifier except itself). -/
def trailingConst (lc : Bool) (ts : List Token) : Except Err (Bool × List Token) :=
  if isKw "const" ts then
    if lc then fail ts "duplicate 'const'" else pure (true, ts.drop 1)
  else pure (lc, ts)

/-- [dcl.type.cv]/1: the message for a simple-declaration or a member-declaration whose decl-specifier-seq
has `const` and that has no init-declarator or member-declarator (`const struct S { };`, `struct S { }
const;`, `const union { int a; };`). -/
def cvNoDeclarator : String :=
  "a declaration with 'const' in its decl-specifier-seq declares no declarator ([dcl.type.cv]/1: its init-declarator-list or member-declarator-list shall not be empty)"

/-- The rest of a typedef declaration whose decl-specifier-seq defines the class or enumeration `b`, after
the class-specifier or enum-specifier and the `const` before or after it (`c`): the type aliases its
declarators declare, and for an unnamed class or enumeration (`unnamed`) its typedef name for linkage purposes
([dcl.typedef]/4, `linkageName`). `td` says whether `typedef` came before the specifier; otherwise it
comes here (`struct { } typedef T;`, [dcl.spec.general]/1: decl-specifiers in any order), with `const`
after it if none came before (`struct { } typedef const T;`), and none other (/2). -/
def typedefDefinition (st : State) (inClass : Bool) (td : Bool) (c : Bool) (b : Ty) (unnamed : Bool) :
    P (List (String × Bool × Ty) × Option (String × Nat)) := fun ts => do
  let (c, ts) ← (if isKw "typedef" ts then
      if td then fail ts "duplicate 'typedef' ([dcl.spec.general]/2)" else trailingConst c (ts.drop 1)
    else pure (c, ts) : Except Err (Bool × List Token))
  if isKw "typedef" ts then fail ts "duplicate 'typedef' ([dcl.spec.general]/2)" else
  -- [dcl.typedef]/1: at least one declarator
  if isPunct ";" ts then fail ts "a typedef declaration without a declarator" else
  let (ns, ts) ← aliasDeclarators st 100000 inClass c b [] ts
  pure ((ns.map fun (n, q, _) => (n, q), if unnamed then linkageName b ns else none), ts)

/-- Declares names in the innermost scope, in order. -/
def declareAll (st : State) (ns : List (String × Lookup.Kind)) : State := ns.foldl (fun st (n, k) => st.declare n k) st

/-- The names a list of type aliases declares, in order: typedef-names. -/
def aliasNames (ns : List (String × Bool × Ty)) : List (String × Lookup.Kind) := ns.map fun (n, c, t) => (n, .type t true c)

/-- enumerator-list after `{`, up to and including `}` ([dcl.enum]), in the enumeration's scope
([basic.scope.enum]/1): each enumerator is declared there immediately after its
enumerator-definition ([basic.scope.pdecl]/5), so earlier enumerators are in scope in later ones. -/
def enumerators (st : State) (fuel : Nat) (acc : List ((String × Option Expr) × Nat)) :
    P (List ((String × Option Expr) × Nat) × State) := fun ts =>
  match fuel with
  | 0 => fail ts "too many enumerators"
  | fuel + 1 =>
    match ts with
    | { tok := .punct "}", .. } :: rest => .ok ((acc.reverse, st), rest)
    | { tok := .ident n, .. } :: rest => do
      let (init, ts) ← (
        if isPunct "=" rest then do
          let (e, ts) ← assignment st depthLimit (rest.drop 1)
          pure (some e, ts)
        else pure (none, rest) : Except Err (Option Expr × List Token))
      let acc := ((n, init), st.len) :: acc
      let st := st.declare n .nonType
      if isPunct "," ts then enumerators st fuel acc (ts.drop 1)
      else do
        let (_, ts) ← expect "}" ts
        pure ((acc.reverse, st), ts)
    | _ => fail ts "expected an enumerator"

/-- enum-specifier ([dcl.enum]), at `enum`, in the class `enc` (with the access of the
member-declaration, and the class's name) for a member enumeration. The enumeration is the entity of
its key (MODEL.md 3), decided before its ID is stored: of its name and the scope the specifier
inhabits, the class for a member enumeration ([basic.scope.scope]/4, [basic.link]/8), or for an
unnamed one the first event the specifier commits. Its name is declared at the end of its enum-head
([basic.scope.pdecl]/3), a member in a class ([class.mem.general]/5); the declarations after the
specifier and the enumerators it binds in the enclosing scope are left to the caller
(`enumeratorNames`). -/
def enumSpec (st : State) (enc : Option (Lookup.ClassId × Access × String) := none) : P (EnumDef × State) := fun ts => do
  let line := lineOf ts
  let ts := ts.drop 1
  let (isScoped, ts) := if isKw "class" ts || isKw "struct" ts then (true, ts.drop 1) else (false, ts)
  let (name, ts) := match ts with
    | { tok := .ident n, .. } :: rest => (n, rest)
    | _ => ("", ts)
  -- [dcl.enum]/2: a scoped enumeration has a name
  if isScoped && name == "" then fail ts "a scoped enumeration needs a name" else
  let (base, ts) ← (
    if isPunct ":" ts then do
      let ((_, b), ts) ← declSpecs st (ts.drop 1) [] false
      pure (some b, ts)
    else pure (none, ts) : Except Err (Option Ty × List Token))
  if isPunct ";" ts then fail ts "an opaque enumeration declaration is not in the reference yet" else
  -- the enumeration its key gives (no event has been committed since its first token)
  let key : Lookup.ClassKey := match enc with
    | some (cid, _, _) => if name == "" then .unnamed ⟨st.len⟩ else .member cid name
    | none => st.keyHere name
  let (st, id) := st.declareEnumKey key.toEnum
  let prior := priorRef st name
  let nameId := if name == "" then none else some st.len
  -- [basic.scope.scope]/4: the enumeration does not correspond to a variable, a data member, a function or
  -- an enumerator of its name, which hide it ([basic.lookup.general]/4); it does to an enumeration of its
  -- name they hide, defined once ([basic.def.odr]/2), and to a member of an anonymous union of its name (/6)
  let besideOthers : Except Err Unit := do
    if (match hiddenType st name with | some (.enumT _) => true | _ => false) then
      fail ts s!"redeclaration of '{name}': an enumeration is defined once in a translation unit ([basic.def.odr]/2)"
    if anonMemberHere st name then fail ts (anonConflictMessage name)
  let st ← (if name == "" then pure st else match enc with
    | none => do
      notTypedef st name ts
      -- [basic.link]/8, /11: a class of its key is the same entity, a type of another kind
      if st.classHasKey key then fail ts s!"'{name}' is declared as a class in this scope, a type of another kind" else
      besideOthers
      pure (st.declare name (.type (.enumT id) false false))
    | some (cid, acc, cls) => do
      -- [class.mem.general]/25: not named as the class; /8: a member is declared once
      if name == cls && cls != "" then fail ts s!"a member type or enumerator named '{name}' as its class" else
      if (match scopeEntry st name with | some (some _, _) => true | _ => false) then fail ts s!"redeclaration of '{name}'" else
      -- [basic.link]/8, /11: a member class of its key, hidden by a member of its name
      if st.classHasKey key then fail ts s!"'{name}' is declared as a class in this scope, a type of another kind" else
      besideOthers
      notUsing st name (.type (.enumT id) false false) ts
      pure (st.declareMember cid acc name (.type (.enumT id) false false)) : Except Err State)
  -- [dcl.enum]/5, /6: one whose underlying type is fixed, given or scoped, is complete here
  let fixed := isScoped || base.isSome
  let early := st.len
  let st := if fixed then st.completeEnum id else st
  let (_, ts) ← expect "{" ts
  let ((es, inner), ts) ← enumerators (st.enter .enm) 1000000 [] ts
  let st := st.after inner
  -- otherwise at its closing brace
  let done := if fixed then early else st.len
  let st := if fixed then st else st.completeEnum id
  pure (({ id := id, name := name, isScoped := isScoped, base := base, enumerators := es.map (·.1), line := line,
           nameId := nameId, namePrior := if enc.isSome then {} else prior, ids := es.map (·.2), done := done }, st), ts)

/-- The names an enum-specifier declares: the enumeration, and its enumerators if it is
unscoped ([dcl.enum]/12). -/
def enumNames (d : EnumDef) : List (String × Lookup.Kind) :=
  (if d.name == "" then [] else [(d.name, .type (.enumT d.id) false false)]) ++ enumeratorNames d
where
  /-- The enumerators an unscoped enumeration also binds in the scope that contains its
  enum-specifier ([dcl.enum]/12). -/
  enumeratorNames (d : EnumDef) : List (String × Lookup.Kind) :=
    if d.isScoped then [] else d.enumerators.map fun (n, _) => (n, .nonType)

/-- Declares the enumerators of an unscoped enumeration in the scope that contains its
enum-specifier, as members of the class `mem` if it is a member enumeration ([dcl.enum]/12),
recording in the enumeration each one's event and what the innermost lookup found of it before. -/
def declareEnumerators (st : State) (d : EnumDef) (mem : Option (Lookup.ClassId × Access) := none) : EnumDef × State :=
  let (ids, priors, st) := (enumNames.enumeratorNames d).foldl (fun (ids, priors, st) (n, k) =>
    match mem with
    | some (cid, acc) => (st.len :: ids, ({} : Ref) :: priors, st.declareMember cid acc n k)
    | none => (st.len :: ids, priorRef st n :: priors, st.declare n k)) ([], [], st)
  ({ d with outerIds := ids.reverse, outerPriors := priors.reverse }, st)

/-- The class lookup found as the one a declaration of a class declares, when its key `k` gives
that class too: lookup in the scope it inhabits, or in the class its nested-name-specifier
designates ([class.pre]/3, [dcl.type.elab]/2), and equality of keys ([basic.link]/8) decide it each,
and they must agree. -/
def keyedClass (st : State) (k : Lookup.ClassKey) (id : Lookup.ClassId) (ts : List Token) :
    Except Err (Lookup.ClassId × State) :=
  let (st', id') := st.declareClassKey k
  if id' == id then pure (id, st')
  else fail ts s!"internal: lookup finds class {id.val} where the key {k.print} gives class {id'.val}"

/-- The class a declaration of a class named `n` in the innermost scope redeclares, `none` for a new one
([class.pre]/1, [dcl.type.elab]/2, [basic.scope.scope]/4): the class of that name declared there, also when a
variable, a data member, a function or an enumerator of its name hides it ([basic.lookup.general]/4,
`hiddenType`), whose class-key agrees with it in kind ([dcl.type.elab]/7). A typedef-name ([dcl.typedef]/3)
and a member of an anonymous union of the name ([basic.scope.scope]/4, /6) conflict with it; an enumeration
of its key is [basic.link]/11's, checked before. -/
def classRedeclared (st : State) (n : String) (isUnion : Bool) (ts : List Token) : Except Err (Option Lookup.ClassId) :=
  let agree (id : Lookup.ClassId) : Except Err (Option Lookup.ClassId) :=
    if isUnion != st.isUnion id then fail ts "the class-key does not agree with the class"   -- [dcl.type.elab]/7
    else pure (some id)
  match scopeEntry st n with
  | some (some (.classT id), false) => agree id
  | none => pure none
  | some (_, true) => fail ts s!"'{n}' is a typedef-name"   -- [dcl.typedef]/3
  | some (none, _) =>
    match hiddenType st n with
    | some (.classT id) => agree id
    | _ => if anonMemberHere st n then fail ts (anonConflictMessage n) else pure none
  | some (some _, false) => fail ts s!"'{n}' is declared as an enumeration in this scope, a type of another kind"

/-- S79: [class.mem.general]/8: the message for a member class declaration `class-key identifier ;` of a class the
member-specification has declared before. -/
def memberClassTwice : String :=
  "a member class declared twice in the member-specification ([class.mem.general]/8: a nested class can be declared and then later defined, not declared again)"

/-- The tokens of a compound-statement from its `{` to the matching `}`, both included, and
the tokens after it. A member function body is kept as tokens until the class is complete
([class.mem.general]/11). -/
def balanced (depth : Nat) (acc : List Token) : List Token → Except Err (List Token × List Token)
  | [] => .error "expected '}'"
  | t :: rest =>
    match t.tok with
    | .punct "{" => balanced (depth + 1) (t :: acc) rest
    | .punct "}" =>
      if depth ≤ 1 then .ok ((t :: acc).reverse, rest) else balanced (depth - 1) (t :: acc) rest
    | _ => balanced depth (t :: acc) rest

/-- The decl-specifiers `specsFirst` moves to the front of a decl-specifier-seq. -/
def movedSpecifiers : List String := ["static", "constexpr", "inline"]

/-- The decl-specifiers `specsFirst` moves with them, so that the checks of [dcl.stc]/1 and [dcl.spec.general]/2
see them among the leading keywords: the other storage-class-specifiers and `typedef`. -/
def movedWith : List String := ["typedef", "extern", "mutable", "thread_local"]

/-- The tokens of a type name or a qualified name at the start of `ts`: an identifier, optionally after `::`, then
`::` and identifiers; and the tokens after it. -/
def qualNameTokens (ts : List Token) : List Token × List Token :=
  let rec tail : List Token → List Token × List Token
    | t@{ tok := .punct "::", .. } :: u@{ tok := .ident _, .. } :: rest => let (a, b) := tail rest; (t :: u :: a, b)
    | ts => ([], ts)
  match ts with
  | t@{ tok := .punct "::", .. } :: u@{ tok := .ident _, .. } :: rest => let (a, b) := tail rest; (t :: u :: a, b)
  | u@{ tok := .ident _, .. } :: rest => let (a, b) := tail rest; (u :: a, b)
  | ts => ([], ts)

/-- The tokens of a class-specifier, an enum-specifier or an elaborated-type-specifier at its class-key or `enum`
([class.pre]/1, [dcl.enum]/1, [dcl.type.elab]/1): the key (`enum class` and `enum struct` too), the name, `final`, a
base-clause or an enum-base up to the `{` and the braces; and the tokens after it. `none` where they do not end so. -/
def typeSpecifierTokens (ts : List Token) : Option (List Token × List Token) :=
  match ts with
  | [] => none
  | k :: rest =>
    let (k2, rest) := match k.tok, rest with
      | .keyword "enum", t@{ tok := .keyword "class", .. } :: r | .keyword "enum", t@{ tok := .keyword "struct", .. } :: r => ([t], r)
      | _, r => ([], r)
    let (nm, rest) := qualNameTokens rest
    let (fin, rest) := match rest with
      | t@{ tok := .ident "final", .. } :: r => ([t], r)
      | r => ([], r)
    let pre := k :: k2 ++ nm ++ fin
    -- a base-clause or an enum-base, up to its `{`
    let rec upTo : List Token → List Token → Option (List Token × List Token)
      | _, [] => none
      | acc, t :: r => match t.tok with
        | .punct "{" => some (acc.reverse, t :: r)
        | .punct ";" => none
        | _ => upTo (t :: acc) r
    match (if isPunct ":" rest then upTo [] rest else some ([], rest)) with
    | none => none
    | some (mid, rest) =>
      if isPunct "{" rest then
        match balanced 0 [] rest with
        | .ok (body, after) => some (pre ++ mid ++ body, after)
        | .error _ => none
      else if mid.isEmpty && !nm.isEmpty then some (pre, rest)
      else none

/-- [dcl.spec.general]/1: a decl-specifier-seq is decl-specifiers in any order, so `static`, `constexpr` and `inline`
after a type name, a qualified name or a class-specifier, an enum-specifier or an elaborated-type-specifier
(`S constexpr s{1};`, `struct S { int a; } static constexpr s{1};`, `N::T static inline t{};`), among the keywords
of `staticScan`, make the declaration the one with them written first, in their order, the other tokens in theirs;
the classes and enumerations defined keep their tokens, so their events, keys and conflicts; `typedef` and the other
storage-class-specifiers there move with them (`movedWith`: `S static typedef T;` is `static typedef S T;`, ill-formed
by [dcl.stc]/1). Otherwise, a declaration none of whose `static`, `constexpr` and `inline` follows a type name or a
class-key (they are taken among its leading keywords: `takeStatic`, `takeSpecs`), the tokens are unchanged. In a member-declaration
(`member`), whose `static`, `inline` and `constexpr` are taken only first (`memberSpec`'s `specs`), they are moved
from after the other keywords too (`int static m;`, `const static int k = 1;`). -/
def specsFirst (ts : List Token) (member : Bool := false) : List Token :=
  -- `named`: a type name or a class-key's specifier read; `seen`: a moved specifier here is moved
  let rec go : Nat → Bool → Bool → List Token → List Token → List Token → List Token × List Token × List Token
    | 0, _, _, kept, moved, rest => (kept, moved, rest)
    | fuel + 1, named, seen, kept, moved, ts => match ts with
      | t@{ tok := .keyword k, .. } :: rest =>
        if movedSpecifiers.contains k || movedWith.contains k then
          if seen then go fuel named seen kept (t :: moved) rest else go fuel named seen (t :: kept) moved rest
        else if staticScan.contains k then go fuel named (seen || member) (t :: kept) moved rest
        else if !named && ["struct", "class", "union", "enum"].contains k then
          match typeSpecifierTokens ts with
          | some (spec, rest') => go fuel true true (spec.reverse ++ kept) moved rest'
          | none => (kept, moved, ts)
        else (kept, moved, ts)
      | { tok := .ident _, .. } :: _ | { tok := .punct "::", .. } :: _ =>
        if named then (kept, moved, ts) else
        let (nm, rest) := qualNameTokens ts
        if nm.isEmpty then (kept, moved, ts) else go fuel true true (nm.reverse ++ kept) moved rest
      | _ => (kept, moved, ts)
  match go (ts.length + 1) false false [] [] ts with
  | (kept, moved, rest) =>
    if moved.any (fun t => match t.tok with | .keyword k => movedSpecifiers.contains k | _ => false)
    then moved.reverse ++ kept.reverse ++ rest else ts

/-- parameter-declaration-clause, after `(` ([dcl.fct]). With `defaults`, a parameter-declaration
may have a default argument ([dcl.fct.default]/1), parsed with the parameters declared before it
in scope ([basic.scope.param]); the subset accepts them in declarations of functions that are not
members. -/
def params (st : State) (fuel : Nat) (acc : List Param) (defaults : Bool) : P (List Param × State) := fun ts =>
  match fuel with
  | 0 => fail ts "too many parameters"
  | fuel + 1 =>
    if isPunct ")" ts && acc.isEmpty then .ok (([], st), ts.drop 1)
    else if isKw "void" ts && isPunct ")" (ts.drop 1) && acc.isEmpty then .ok (([], st), ts.drop 2)
    else if isPunct "..." ts then fail ts "a variadic function is not in the reference yet"
    -- S77: an attribute-specifier-seq of a parameter-declaration appertains to the parameter ([dcl.fct]/2)
    else if isKw "alignas" ts then fail ts (alignNotHere "a function parameter ([dcl.fct]/2)")
    -- [dcl.stc]/4: no static function parameters, the specifiers after a type name too ([dcl.spec.general]/1)
    else if (takeStatic (specsFirst ts)).isSome then fail ts "a function parameter declared 'static' ([dcl.stc]/4)"
    -- [dcl.constexpr]/1 (note: function parameters cannot be declared constexpr), [dcl.inline]/1
    else if (takeSpecs (specsFirst ts)).1 > 0 then fail ts "a function parameter declared 'constexpr', which is not the definition of a variable ([dcl.constexpr]/1)"
    else if (takeSpecs (specsFirst ts)).2.1 > 0 then fail ts "'inline' on the declaration of a function parameter ([dcl.inline]/1)"
    else do
      let ((c, b), ts0) ← declSpecs st ts [] false
      let ((c1, t1), ts) := ptrOps st ts0 c b
      -- [dcl.fct]/3, [dcl.meaning.general]: redundant parentheses around the declarator-id and its ptr-operators
      -- (`int(a)`, `M((m))`, `int(*p)`, `int(&r)`) declare what the declarator in them declares; S92: `int (*f)(int)` a
      -- pointer to a function, `int (*)(int)` too without a name
      let ((c, t), name, ts) ← (match ptrFnInner st 64 c1 t1 ts with
        | some x => x
        | none => pure (match parenDeclarator st (ts.length == ts0.length) 64 c1 t1 ts with
          | some r => r
          | none => match ts with
            | { tok := .ident n, .. } :: rest => ((c1, t1), n, rest)
            | _ => ((c1, t1), "", ts)) : Except Err ((Bool × Ty) × String × List Token))
      -- S77: after its declarator-id ([dcl.meaning.general]/1)
      if isKw "alignas" ts then fail ts (alignNotHere "a function parameter ([dcl.fct]/2)") else
      -- S93, [dcl.fct]/5: an array declarator or the parameters-and-qualifiers of a function declarator (`int a[2]`, `int a[]`,
      -- `int g(int)`, `int(C)`; [dcl.ambig.res]/3), or an array or function type through a typedef-name, adjusted to a pointer
      -- (before S93 each stopped, "a parameter of array type ...", "a parenthesized declarator or a function type ...")
      let ((c, t, zero), ts) ← paramAdjust st 64 (t != t1) c t ts
      -- what else a parameter-declaration can have ([dcl.fct]/3, [dcl.fct.default]/1)
      if isPunct "=" ts && !defaults then fail ts "a default argument of a member function is not in the reference yet" else
      -- declared in the function parameter scope at its locus, after its declarator
      -- ([basic.scope.pdecl]/1): the parameters before it and the parameter itself are in scope in
      -- its default argument
      let (id, st) := if name == "" then (none, st) else (some st.len, st.declare name .nonType)
      let (dflt, ts) ← (if isPunct "=" ts then
          if isPunct "{" (ts.drop 1) then do
            let (i, ts) ← bracedInit st depthLimit [] (ts.drop 2)
            pure (some (bracedExpr i), ts)
          else do
            let (e, ts) ← assignment st depthLimit (ts.drop 1)
            pure (some e, ts)
        else pure (none, ts) : Except Err (Option Expr × List Token))
      if isPunct "..." ts then fail ts "a variadic function is not in the reference yet" else
      let p : Param := { name := name, const := c, ty := t, dflt := dflt, id := id, zeroBound := zero }
      if isPunct "," ts then params st fuel (p :: acc) defaults (ts.drop 1)
      else do
        let (_, ts) ← expect ")" ts
        pure (((p :: acc).reverse, st), ts)

/-- A parameter-declaration-clause after `(`, in a function parameter scope of its own opened in
`st` ([basic.scope.param]/1): the parameters, the state after the clause (with `st`'s scopes), and
the parameter scope, which the function body enters again. -/
def paramClause (st : State) (defaults : Bool) : P (List Param × State × Lookup.Scope) := fun ts => do
  let pst := st.enter .param
  let ((ps, inner), ts) ← params pst depthLimit [] defaults ts
  pure ((ps, st.after inner, pst.innermost), ts)

/-- The block scope of a function body's compound-statement, whose declarations also conflict with
the parameters' ([basic.scope.block]/2): in the function parameter scope `ps`, entered again. -/
def bodyScope (st : State) (ps : Lookup.Scope) : State := (st.reenter ps).enterGuarded

/-- [class.union.anon]/1: an anonymous union has only public non-static data members, no
nested types and no functions; its members' names are bound in the scope it is declared in. -/
def anonUnionOk (d : ClassDef) (ts : List Token) : Except Err (List String) :=
  if !d.methods.isEmpty || !d.nested.isEmpty then fail ts "an anonymous union with a member function or a nested type"
  else if d.members.any fun m => m.static || m.name == "" || m.access != .pub then
    fail ts "an anonymous union with a member that is not a public non-static data member"
  else pure (d.members.map (·.name))

/-- The anonymous union variable that the anonymous union `d` defines in the innermost scope of `st`, a
block or a namespace scope ([class.union.anon]/1), `static` as written: its members' names are bound
there, as non-types, after the checks that they conflict with no declaration of the scope
([basic.scope.scope]/4, /6), and recorded as anonymous union members (`anonMembers`). -/
def anonUnionVar (st : State) (d : ClassDef) (static : Bool) (ts : List Token) : Except Err (VarDecl × State) := do
  let names ← anonUnionOk d ts
  names.forM fun n => do
    notTypedef st n ts
    -- [namespace.udecl]/10: a declaration a using-declarator of the scope names potentially conflicts
    -- with the member, which corresponds to every declaration of its name ([basic.scope.scope]/4: not a
    -- function, and a data member of an anonymous union beside a type) and is a new entity (/6)
    if !(classify { st := st, lookup := .innermost } n).via.isEmpty then fail ts (Lookup.usingConflictMessage n) else
    match scopeEntry st n with
    -- [basic.scope.scope]/4, /6: a class or an enumeration of its name corresponds to it
    | some (some _, false) => fail ts (anonConflictMessage n)
    | some _ => fail ts s!"redeclaration of '{n}'"
    | none => pure ()
  let ids := (List.range names.length).map (st.len + ·)
  let v : VarDecl := { name := "", const := false, ty := .classT d.id, init := none, anon := true, anonIds := ids,
                       static := static }
  let st := declareAll st (names.map (·, .nonType))
  pure (v, { st with anonMembers := ids.map (⟨·⟩) ++ st.anonMembers })

/-- [dcl.spec.general]/1: `static`, `inline` and `constexpr` among the `const` and `typedef` before a class-specifier
or an enum-specifier in a member-declaration (`static constexpr struct S { int a; } s{1};`, and so after the
specifier, `specsFirst`): which there are, and the tokens without them, at most one of each ([dcl.spec.general]/2);
none, and the tokens as they are, before anything else. -/
def memberDefSpecs (ts : List Token) : Except Err (Bool × Bool × Bool × List Token) :=
  let rec scan : List Token → List Token × List Token
    | t@{ tok := .keyword k, .. } :: rest =>
      if ["static", "inline", "constexpr", "const", "typedef"].contains k then let (a, b) := scan rest; (t :: a, b)
      else ([], t :: rest)
    | ts => ([], ts)
  let (pre, rest) := scan ts
  let kw (t : Token) : Option String := match t.tok with
    | .keyword k => some k
    | _ => none
  let count (k : String) : Nat := (pre.filter (kw · == some k)).length
  let moved (t : Token) : Bool := (kw t).any (["static", "inline", "constexpr"].contains ·)
  if !((startsClassDef rest && !isClassFwd rest) || startsEnumDef rest) || !pre.any moved then pure (false, false, false, ts)
  else if count "static" > 1 then fail ts "duplicate 'static'"
  else if count "inline" > 1 then fail ts "duplicate 'inline'"
  else if count "constexpr" > 1 then
    fail ts "at most one of 'constexpr', 'consteval' and 'constinit' in a decl-specifier-seq ([dcl.spec.general]/2)"
  else pure (count "static" > 0, count "inline" > 0, count "constexpr" > 0, pre.filter (!moved ·) ++ rest)

/-- [dcl.stc]/1, [dcl.constexpr]/1, [dcl.inline]/1, [class.union.anon]/2: what a member-declaration whose `static`
(`stc`), `inline` (`inl`) or `constexpr` (`cx`) comes before a class-specifier or an enum-specifier cannot be, at `ts`
after the specifier: a typedef declaration (`td`, or `typedef` here), or one without a member-declarator (an anonymous
union, `anon`, with a storage-class-specifier). -/
def memberDefChecks (stc inl cx anon td : Bool) (ts : List Token) : Except Err Unit :=
  if !stc && !inl && !cx then pure ()
  else if td || isKw "typedef" ts then
    fail ts (if stc then "a storage-class-specifier with the typedef specifier ([dcl.stc]/1)" else if cx then constexprNotVariable else inlineNotVariable)
  else if isPunct ";" ts then
    if anon && stc then fail ts "an anonymous union declaration at class scope has a storage-class-specifier ([class.union.anon]/2)"
    else if anon then fail ts "'constexpr' or 'inline' on an anonymous union is not in the reference yet"
    else fail ts (if stc then staticNoDeclarator else if cx then constexprNotVariable else inlineNotVariable)
  else pure ()

/-- What follows the parameters of a member function declarator: the cv-qualifier-seq (only `const`
in the subset) and the ref-qualifier, `some false` for `&` and `some true` for `&&` ([dcl.fct]/1).
In a `member` declaration of the member-specification, a virt-specifier-seq and a pure-specifier may
follow (`virtSpecifiers`, `pureSpecifier`); elsewhere neither may ([class.mem.general]/1, /19). -/
def cvQualifiers (ts : List Token) (member : Bool := false) : Except Err (Bool × Option Bool × List Token) :=
  let (c, ts) := if isKw "const" ts then (true, ts.drop 1) else (false, ts)
  let (rq, ts) := if isPunct "&" ts then (some false, ts.drop 1) else if isPunct "&&" ts then (some true, ts.drop 1) else (none, ts)
  match ts with
  | { tok := .keyword k, origin := o, .. } :: _ =>
    -- [dcl.fct]/1: the cv-qualifier-seq comes before the ref-qualifier
    if rq.isSome && (k == "const" || k == "volatile") then fail ts "a cv-qualifier after the ref-qualifier"
    -- [except.spec]/1; only the implementation's headers have one (`implNoexcept`)
    else if k == "noexcept" && (o != .impl || isPunct "(" (ts.drop 1)) then fail ts "a noexcept-specifier is not in the reference yet"
    else if ["volatile", "throw", "const"].contains k then fail ts s!"'{k}' after a function declarator is not in the reference yet"
    else .ok (c, rq, ts)
  | { tok := .punct p, .. } :: _ =>
    if p == "&" || p == "&&" then fail ts "a second ref-qualifier"
    else if p == "->" then fail ts "a trailing return type is not in the reference yet"
    else if p == "=" && !member && !(isKw "delete" (ts.drop 1) || isKw "default" (ts.drop 1)) then
      fail ts "a pure-specifier outside a member declaration"   -- [class.mem.general]/1
    else .ok (c, rq, ts)
  | { tok := .ident n, .. } :: _ =>
    -- [class.mem.general]/19: a virt-specifier-seq only in the first declaration of a virtual member
    -- function, which is in its class's member-specification
    if (n == "override" || n == "final") && !member then fail ts "a virt-specifier outside the first declaration of a virtual member function"
    else .ok (c, rq, ts)
  | _ => .ok (c, rq, ts)

/-- The noexcept-specifier `noexcept`, without a constant-expression, of a member function declared in a
header of the implementation ([except.spec]/1, /2: `noexcept(true)`, a non-throwing exception
specification), which its token's origin says (`PP.Origin.impl`, component 12): programs have no
noexcept-specifier in the subset yet. -/
def implNoexcept (ts : List Token) : Bool × List Token :=
  match ts with
  | { tok := .keyword "noexcept", origin := .impl, .. } :: rest => if isPunct "(" rest then (false, ts) else (true, rest)
  | _ => (false, ts)

/-- The virt-specifier-seq after a member function declarator ([class.mem.general]/1): `override`
and `final`, each at most once (/19). -/
def virtSpecifiers (ts : List Token) : Except Err (Bool × Bool × List Token) :=
  let rec go (o f : Bool) : Nat → List Token → Except Err (Bool × Bool × List Token)
    | 0, ts => .ok (o, f, ts)
    | n + 1, ts@({ tok := .ident "override", .. } :: rest) =>
      if o then fail ts "duplicate 'override'" else go true f n rest
    | n + 1, ts@({ tok := .ident "final", .. } :: rest) =>
      if f then fail ts "duplicate 'final'" else go o true n rest
    | _ + 1, ts => .ok (o, f, ts)
  go false false 2 ts

/-- A pure-specifier `= 0` after a member function declarator ([class.mem.general]/1), the token `0`
as spelled; `= delete` and `= default` are function-bodies ([dcl.fct.def.general]/1), and anything
else after `=` is neither. -/
def pureSpecifier (ts : List Token) : Except Err (Bool × List Token) :=
  match ts with
  | { tok := .punct "=", .. } :: { tok := .int l, .. } :: rest =>
    if l.zero then .ok (true, rest) else fail ts "a function is initialized by something other than a pure-specifier"
  | { tok := .punct "=", .. } :: rest =>
    if isKw "delete" rest || isKw "default" rest then .ok (false, ts)
    else fail ts "a function is initialized by something other than a pure-specifier"
  | _ => .ok (false, ts)

/-- The tokens of an initializer-clause after `=`, up to the `,` or `;` that ends the
member-declarator, outside parentheses, brackets and braces. -/
def clauseTokens (depth : Nat) (acc : List Token) : List Token → Except Err (List Token × List Token)
  | [] => .error "expected ';'"
  | t :: rest =>
    match t.tok with
    | .punct "(" | .punct "[" | .punct "{" => clauseTokens (depth + 1) (t :: acc) rest
    | .punct ")" | .punct "]" | .punct "}" =>
      if depth == 0 then .ok (acc.reverse, t :: rest) else clauseTokens (depth - 1) (t :: acc) rest
    | .punct "," | .punct ";" =>
      if depth == 0 then .ok (acc.reverse, t :: rest) else clauseTokens depth (t :: acc) rest
    | _ => clauseTokens depth (t :: acc) rest

/-- The tokens of a constructor's ctor-initializer and compound-statement
([class.base.init]/1), from the `:` or `{` to the `}` that ends the body. -/
def ctorTokens (fuel : Nat) (acc : List Token) : List Token → Except Err (List Token × List Token)
  | ts =>
    match fuel with
    | 0 => fail ts "ctor-initializer too long"
    | fuel + 1 =>
      match ts with
      | { tok := .punct "{", .. } :: _ => do
        let (body, rest) ← balanced 0 [] ts
        pure (acc ++ body, rest)
      | sep :: { tok := .ident n, line := l, .. } :: rest =>
        if isPunct ":" [sep] || isPunct "," [sep] then do
          -- a qualified mem-initializer-id, a class-or-decltype ([class.base.init]/1)
          let rec qual : Nat → List Token → List Token × List Token
            | 0, ts => ([], ts)
            | k + 1, ts@(c :: m :: r) =>
              if isPunct "::" [c] && (match m.tok with | .ident _ => true | _ => false) then
                let (q, r) := qual k r
                (c :: m :: q, r)
              else ([], ts)
            | _ + 1, ts => ([], ts)
          let (q, rest) := qual 100 rest
          let (g, rest) ← (if isPunct "(" rest then group "(" ")" 0 [] rest
            else if isPunct "{" rest then group "{" "}" 0 [] rest
            else fail rest "expected '(' or '{' after a mem-initializer-id")
          ctorTokens fuel (acc ++ [sep, { tok := .ident n, line := l, .. }] ++ q ++ g) rest
        else fail ts "expected a function body"
      | _ => fail ts "expected a function body"

/-- A function body left to be parsed later: the tokens from its start to the end of the
translation unit, and how many follow its end, which is where the body ends. A class or enumeration
declared in it is the entity of its key, of the block scope the body opens when it is parsed
(MODEL.md 3), so where its tokens are does not matter. -/
abbrev Body := List Token × Nat

/-- What a class-specifier leaves to be parsed once the outermost class enclosing it is
complete, since its default member initializers and member function bodies are complete-class
contexts of every class enclosing it ([class.mem.general]/10): each data member's default member
initializer as tokens (and whether braced), each member function's body as tokens with its
function parameter scope (none for a destructor's), and the same for its nested classes. The
class's scope is its class record, complete by then. -/
structure Pending where
  dmis : List (Option (List Token × Bool))
  bodies : List (Option (Option Lookup.Scope × Body))
  nested : List Pending

/-- S86: the optional `( unevaluated-string )` of a deleted-function-body after `= delete` ([dcl.fct.def.general]/1): the
unevaluated-string without an encoding-prefix ([lex.string.uneval]/1) and without numeric or conditional escape sequences
(/2), as a static_assert-message's. What follows is the `;`, which the caller expects. -/
def deleteReason (ts : List Token) : Except Err (List Token) :=
  match ts with
  | { tok := .punct "(", .. } :: rest =>
    match rest with
    | { tok := .string s, .. } :: r@({ tok := .punct ")", .. } :: _) =>
      if s.kind != Lex.CharKind.ordinary then
        fail rest "the unevaluated-string of a deleted-function-body has an encoding-prefix ([lex.string.uneval]/1)"
      else if s.escapes then
        fail rest "an unevaluated-string contains a numeric-escape-sequence or a conditional-escape-sequence ([lex.string.uneval]/2)"
      else pure (r.drop 1)
    | _ => fail rest "the parenthesized operand of a deleted-function-body is an unevaluated-string ([dcl.fct.def.general]/1)"
  | _ => pure ts

/-- S89: the text of the unevaluated-string of a deleted-function-body, from the tokens after `= delete`, for the diagnostics of
[dcl.fct.def.delete]/2's recommended practice ("should include the text of the unevaluated-string"): its code units as
`unevaluatedText` gives them, as the static_assert-message's; `none` without one. -/
def deleteText (ts : List Token) : Option String :=
  match ts with
  | { tok := .punct "(", .. } :: { tok := .string s, .. } :: _ => some (unevaluatedText s)
  | _ => none

/-- S86: a function-body `= default ;` or a deleted-function-body `= delete ;`, `= delete ( unevaluated-string ) ;`
([dcl.fct.def.general]/1) after a declarator: whether it is defaulted and whether deleted, and what follows the `;`; `none`
where the function-body is another or there is none. -/
def specialBody (ts : List Token) : Except Err (Option ((Bool × Bool) × List Token)) :=
  match ts with
  | { tok := .punct "=", .. } :: { tok := .keyword "default", .. } :: rest => do
    let (_, r) ← expect ";" rest
    pure (some ((true, false), r))
  | { tok := .punct "=", .. } :: { tok := .keyword "delete", .. } :: rest => do
    let (_, r) ← expect ";" (← deleteReason rest)
    pure (some ((false, true), r))
  | _ => pure none

/-- S86: [dcl.fct.def.default]/1: only a special member function, a comparison operator function or a postfix increment or
decrement operator function is explicitly defaulted. -/
def defaultedNotMember : String :=
  "a function that is not a member is explicitly defaulted: only special member functions, comparison operator functions and postfix increment and decrement operator functions are ([dcl.fct.def.default]/1)"

/-- S86: the deleted definition of a function that is not a member, or `= default` on one (`defaultedNotMember`), after its
declarator: the `;`'s rest and whether it is one. -/
def freeSpecialBody (ts : List Token) : Except Err (Option (List Token)) := do
  match ← specialBody ts with
  | some ((true, _), _) => fail ts defaultedNotMember
  | some (_, r) => pure (some r)
  | none => pure none

/-- static_assert-declaration after its keyword ([dcl.pre]/1): `( constant-expression )` or `( constant-expression
, static_assert-message )`, then `;`. A static_assert-message that matches the syntactic requirements of an
unevaluated-string is one ([dcl.pre]/12): a string-literal (after the concatenation of phase 6) before the `)`;
without an encoding-prefix ([lex.string.uneval]/1; otherwise it is an expression, ill-formed, `staticAssertPrefix`)
and without numeric or conditional escape sequences (/2). Any other message is an expression `M`, not in the
reference yet. -/
def staticAssertDecl (st : State) (line : Nat) : P StaticAssert := fun ts => do
  let (_, ts) ← expect "(" ts
  let (e, ts) ← conditional st depthLimit ts
  if isPunct ")" ts then do
    let (_, ts) ← expect ";" (ts.drop 1)
    pure ({ line := line, cond := e }, ts)
  else do
    let (_, ts) ← expect "," ts
    match ts with
    | { tok := .string s, .. } :: rest@({ tok := .punct ")", .. } :: _) =>
      if s.kind != Lex.CharKind.ordinary then fail ts staticAssertPrefix
      else if s.escapes then
        fail ts "an unevaluated-string contains a numeric-escape-sequence or a conditional-escape-sequence ([lex.string.uneval]/2)"
      else do
        let (_, ts) ← expect ";" (rest.drop 1)
        pure ({ line := line, cond := e, msg := some (unevaluatedText s) }, ts)
    | _ => fail ts "a static_assert-message that is an expression is not in the reference yet"

/-- The members a member-specification declares so far: data members with their default
member initializers as tokens (and whether braced), member functions with their bodies
as tokens, and the nested classes and enumerations, each after as many data members as were
declared before it, with what nested classes leave to parse. -/
structure MemberAcc where
  data : List (MemberDecl × Option (List Token × Bool)) := []
  methods : List (MethodDef × Option (Option Lookup.Scope × Body)) := []
  nested : List (Nat × NestedDef) := []
  pending : List Pending := []
  usings : List MemberUsing := []
  inherits : List InheritCtors := []
  assignUsings : List AssignUsing := []
  /-- The names of the member type aliases declared so far, latest first (`ClassDef.typeAliases`). -/
  aliases : List String := []
  /-- The static_assert-declarations so far, latest first, with their places (`ClassDef.asserts`). -/
  asserts : List ((Nat × Nat) × StaticAssert) := []
  /-- S79: the member class declarations with alignment-specifiers so far, latest first (`ClassDef.fwds`). -/
  fwds : List ((Nat × Nat) × Lookup.ClassId × Nat × List AlignSpec) := []

/-- A member named `n` that is not a type: [class.mem.general]/8, a member is not declared twice, and a
typedef-name of its name conflicts with it ([basic.scope.scope]/4, /6). A member class or enumeration of its
name does not correspond to a data member or a member function, which hides it ([basic.scope.scope]/4,
[basic.lookup.general]/4), but does to a member of an anonymous union (`anon`). -/
def freshMember (st : State) (n : String) (ts : List Token) (anon : Bool := false) : Except Err Unit := do
  notUsing st n .nonType ts
  match scopeEntry st n with
  | some (some _, true) => fail ts s!"redeclaration of '{n}'"
  | some (some _, false) => if anon then fail ts (anonConflictMessage n) else pure ()
  | _ => pure ()

/-- Whether the tokens, after leading `explicit` and `virtual`, begin a constructor of the class named `cls` (its name
and `(`) or a destructor (`~`). -/
def ctorSpecial (cls : String) (ts : List Token) : Bool :=
  let rest := ts.dropWhile fun t => match t.tok with
    | .keyword k => k == "explicit" || k == "virtual"
    | _ => false
  isPunct "~" rest || match rest with
    | { tok := .ident c, .. } :: { tok := .punct "(", .. } :: _ => c == cls && cls != ""
    | _ => false

/-- [class.ctor.general]/1, [class.dtor]/1: the `constexpr` specifiers among the leading `constexpr`, `explicit` and
`virtual` of a member-declaration that declares a constructor of the class named `cls` (its name and `(`) or a
destructor (`~`): how many, and the tokens without them; none, and the tokens as they are, for any other
member-declaration (S51). -/
def ctorConstexpr (cls : String) (ts : List Token) : Nat × List Token :=
  let rec go : List Token → Nat × List Token
    | t@{ tok := .keyword k, .. } :: rest =>
      if k == "constexpr" then let (n, r) := go rest; (n + 1, r)
      else if k == "explicit" || k == "virtual" then let (n, r) := go rest; (n, t :: r)
      else (0, t :: rest)
    | ts => (0, ts)
  let (n, ts') := go ts
  if n > 0 && ctorSpecial cls ts' then (n, ts') else (0, ts)

/-- member-declarator-list after the decl-specifier-seq, up to and including `;`
([class.mem.general]). Each member's name is declared in the class scope. -/
def memberDeclarators (st : State) (cid : Lookup.ClassId) (fuel : Nat) (c : Bool) (b : Ty) (acc : Access) (out : MemberAcc) (first : Bool)
    (stc : Bool := false) (inl : Bool := false) (virt : Bool := false) (cx : Bool := false) (lead : List AlignSpec := []) :
    P (MemberAcc × State) := fun ts =>
  match fuel with
  | 0 => fail ts "member declaration too long"
  | fuel + 1 => do
    let line := lineOf ts
    -- an unnamed bit-field: no identifier before the `:` ([class.bit]/2); not a member, and
    -- it cannot be initialized
    if isPunct ":" (ptrOps st ts c b).2 && !(ptrOps st ts c b).2.isEmpty then do
      let ((dc, t), ts) := ptrOps st ts c b
      if virt then fail ts "'virtual' in the declaration of a data member" else   -- [dcl.fct.spec]/1
      if stc then fail ts "a bit-field shall not be a static member" else   -- [class.bit]/1
      if cx then fail ts "'constexpr' on a non-static data member, which is not a variable ([dcl.constexpr]/1)" else
      if !lead.isEmpty then fail ts (alignNotHere "a bit-field ([class.bit]/1)") else
      let (w, ts) ← conditional st depthLimit (ts.drop 1)
      if isPunct "=" ts || isPunct "{" ts then fail ts "an unnamed bit-field cannot be initialized" else
      let m : MemberDecl := { name := "", const := dc, ty := t, access := acc, line := line, width := some w }
      let out := { out with data := (m, none) :: out.data }
      if isPunct "," ts then memberDeclarators st cid fuel c b acc out false stc inl virt cx lead (ts.drop 1)
      else do
        let (_, ts) ← expect ";" ts
        pure ((out, st), ts)
    else
    -- S77: with the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1), after those at the start
    let (((n, dc, t, unknown), al), ts) ← declaratorA st c b true ts
    let al := lead ++ al
    freshMember st n ts
    if isPunct "(" ts then do
      -- [class.mem.general]/1: no initializer in parentheses, so the `(` begins parameters-and-qualifiers or nothing
      if !couldBeParams st (ts.drop 1) then fail ts memberParenInit else
      if !al.isEmpty then fail ts (alignNotHere "a function") else
      -- a member function, [class.mfct]; a constexpr one ([dcl.constexpr]/2, S51)
      if unknown then fail ts "a function cannot return an array" else   -- [dcl.fct]/11
      if virt && n == "operator=" then fail ts "a virtual assignment operator is not in the reference yet" else
      let ((ps, st, psc), ts) ← paramClause st false (ts.drop 1)
      let (cq, rq, ts) ← cvQualifiers ts true
      let (nx, ts) := implNoexcept ts
      -- member-declarator: declarator virt-specifier-seq? pure-specifier? ([class.mem.general]/1);
      -- whether the function is virtual, which they need (/17, /19), is decided with the class
      let (ovr, fin, ts) ← virtSpecifiers ts
      let (isPure, ts) ← pureSpecifier ts
      -- [except.pre]/1
      if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
      -- [class.abstract]/2 (note): no declaration has both a pure-specifier and a definition
      if isPure && isPunct "{" ts then fail ts "a function declaration with both a pure-specifier and a definition" else
      -- function-body `= delete ;` or `= default ;` ([dcl.fct.def.general]/1)
      let (del, dft, ts) :=
        if isPunct "=" ts && isKw "delete" (ts.drop 1) then (true, false, ts.drop 2)
        else if isPunct "=" ts && isKw "default" (ts.drop 1) then (false, true, ts.drop 2)
        else (false, false, ts)
      -- S86: `= delete ( unevaluated-string )` too (before, "expected ';'", a false ill-formed report)
      let ts0 := ts
      let ts ← if del then deleteReason ts else pure ts
      let m : MethodDef := { name := n, ret := t, retConst := topConst dc t, params := ps, const := cq, access := acc, body := none, line := line,
                             deleted := del, deleteText := if del then deleteText ts0 else none, defaulted := dft, static := stc,
                             refQual := rq, id := some st.len,
                             virt := virt, pure := isPure, override := ovr, final := fin, noexcept := nx,
                             place := (out.data.length, out.nested.length), constexpr := cx }
      -- a member function's event, for [namespace.udecl]/8 (`State.memberFns`)
      let st := { st.declareMember cid acc n .nonType with memberFns := ⟨st.len⟩ :: st.memberFns }
      if isPunct "{" ts then
        -- function-definition: a member-declaration of its own ([class.mem.general]/1)
        if !first then fail ts "a function definition cannot follow other declarators"
        else do
          let (_, rest) ← balanced 0 [] ts
          pure (({ out with methods := (m, some (some psc, (ts, rest.length))) :: out.methods }, st), rest)
      else
        let out := { out with methods := (m, none) :: out.methods }
        if isPunct "," ts then memberDeclarators st cid fuel c b acc out false stc inl virt cx lead (ts.drop 1)
        else do
          let (_, ts) ← expect ";" ts
          pure ((out, st), ts)
    -- S93, [dcl.fct]/11's example, [dcl.fct]/19: a member function declared through a typedef-name of function type (`F m;`),
    -- not defined there
    else if let .func r fps _ := t then do
      if !al.isEmpty then fail ts (alignNotHere "a function") else
      if n == "operator=" then fail ts "an assignment operator declared through a typedef-name of function type is not in the reference yet" else
      if isPunct "{" ts then fail ts fnTypedefDefinition else
      if !(isPunct ";" ts || isPunct "," ts) then
        fail ts "a member function declared through a typedef-name of function type with a virt-specifier, a pure-specifier or an initializer is not in the reference yet" else
      let m : MethodDef := { name := n, ret := r, params := fps.map fun p => { name := "", const := false, ty := p }, const := false, access := acc,
                             body := none, line := line, static := stc, id := some st.len, virt := virt,
                             place := (out.data.length, out.nested.length), constexpr := cx }
      let st := { st.declareMember cid acc n .nonType with memberFns := ⟨st.len⟩ :: st.memberFns }
      let out := { out with methods := (m, none) :: out.methods }
      if isPunct "," ts then memberDeclarators st cid fuel c b acc out false stc inl virt cx lead (ts.drop 1)
      else do
        let (_, ts) ← expect ";" ts
        pure ((out, st), ts)
    else if n == "operator=" then fail ts "an operator function is a function"   -- [over.oper.general]/1
    else if virt then fail ts "'virtual' in the declaration of a data member"   -- [dcl.fct.spec]/1
    else if unknown then fail ts s!"the member '{n}' has an incomplete array type"   -- [class.mem.general]/20
    else if isPunct ":" ts && stc then fail ts "a bit-field shall not be a static member"   -- [class.bit]/1
    -- [dcl.inline]/5: `inline` on a variable that is not a static data member here
    else if inl && !stc then fail ts "an inline non-static data member"
    -- [dcl.constexpr]/1: a non-static data member is not a variable ([basic.pre]/7)
    else if cx && !stc then fail ts "'constexpr' on a non-static data member, which is not a variable ([dcl.constexpr]/1)"
    else if stc then do
      -- a static data member: its initializer is not a complete-class context
      -- ([class.mem.general]/10), so it is parsed here, after the name ([basic.scope.pdecl]/1)
      let mid := st.len
      let st := st.declareMember cid acc n .nonType
      let ((init, direct), ts) ← (
        if isPunct "=" ts then do
          let (i, ts) ← initClause st 1000000 (ts.drop 1)
          pure ((some i, false), ts)
        else if isPunct "{" ts then do
          let (i, ts) ← initClause st 1000000 ts
          pure ((some i, true), ts)
        else pure ((none, false), ts) : Except Err ((Option Init × Bool) × List Token))
      -- [dcl.constexpr]/1: one declared `constexpr` is implicitly inline; /6: the object is const
      let (dc, t) := if cx then (match t with
          | .ref .. => (dc, t)
          | .array .. => (false, constOver t)
          | _ => (true, t)) else (dc, t)
      let m : MemberDecl := { name := n, const := dc, ty := t, access := acc, line := line, init := init,
                              direct := direct, static := true, inline := inl || cx, constexpr := cx, id := some mid, aligns := al }
      let out := { out with data := (m, none) :: out.data }
      if isPunct "," ts then memberDeclarators st cid fuel c b acc out false stc inl virt cx lead (ts.drop 1)
      else do
        let (_, ts) ← expect ";" ts
        pure ((out, st), ts)
    else do
      -- a bit-field: its width is the longest constant-expression after `:`
      -- ([class.mem.general]/14), and a default member initializer may follow
      let (width, ts) ← (if isPunct ":" ts then do
          if !al.isEmpty then fail ts (alignNotHere "a bit-field ([class.bit]/1)") else
          let (w, ts) ← conditional st depthLimit (ts.drop 1)
          pure (some w, ts)
        else pure (none, ts) : Except Err (Option Expr × List Token))
      -- a default member initializer, kept as tokens: it is a complete-class context
      -- ([class.mem.general]/10)
      let (init, ts) ← (
        if isPunct "=" ts then do
          let (toks, ts) ← clauseTokens 0 [] (ts.drop 1)
          pure (some (toks, false), ts)
        else if isPunct "{" ts then do
          let (toks, ts) ← balanced 0 [] ts
          pure (some (toks, true), ts)
        else pure (none, ts) : Except Err (Option (List Token × Bool) × List Token))
      let m : MemberDecl := { name := n, const := dc, ty := t, access := acc, line := line, width := width, id := some st.len, aligns := al }
      let st := st.declareMember cid acc n .nonType
      let out := { out with data := (m, init) :: out.data }
      if isPunct "," ts then memberDeclarators st cid fuel c b acc out false stc inl virt cx lead (ts.drop 1)
      else do
        let (_, ts) ← expect ";" ts
        pure ((out, st), ts)

/-- One base-specifier ([class.derived.general]/1): `virtual` before or after the access-specifier, at
most once; its class-or-decltype is found by a type-only lookup (/2). The class, the access of the
base-specifier, private by default after `class` and public after `struct` ([class.access.base]/2),
and whether it specifies a virtual base class ([class.mi]/4). -/
def baseSpecifier (st : State) (isClass : Bool) (ts : List Token) : Except Err ((Lookup.ClassId × Access) × Bool × List Token) := do
  let virt1 := isKw "virtual" ts
  let ts := if virt1 then ts.drop 1 else ts
  let (acc, ts) : Option Access × List Token := match ts with
    | { tok := .keyword "public", .. } :: r => (some .pub, r)
    | { tok := .keyword "protected", .. } :: r => (some .prot, r)
    | { tok := .keyword "private", .. } :: r => (some .priv, r)
    | r => (none, r)
  -- /1: `virtual access-specifier?` or `access-specifier virtual?`
  let virt2 := !virt1 && acc.isSome && isKw "virtual" ts
  let ts := if virt2 then ts.drop 1 else ts
  if isKw "virtual" ts then fail ts "duplicate 'virtual' in a base-specifier" else
  let (t, ts) ← (match ts with
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ => do
      -- [class.derived.general]/2: a (possibly cv-qualified) class type, its cv-qualifiers ignored
      match ← qualifiedType st ts with
      | some ((t, _, _), rest) => pure (t, rest)
      | none => fail ts "expected the name of a class"
    | { tok := .ident n, .. } :: rest =>
      match typeOnly st n with
      | some t => do checkFound st ts true; pure (t, rest)
      | none => do checkAmbiguous st ts true; fail ts s!"'{n}' does not name a type"
    | { tok := .punct "::", .. } :: _ => fail ts "a name qualified by '::' alone is not in the reference yet"
    | _ => fail ts "expected a base-specifier" : Except Err (Ty × List Token))
  if isPunct "..." ts then fail ts "a pack expansion outside a template"   -- [temp.variadic]/5
  else match t with
    | .classT b => pure ((b, acc.getD (if isClass then .priv else .pub)), virt1 || virt2, ts)
    | _ => fail ts "a base-specifier does not denote a class"     -- [class.derived.general]/2

/-- base-clause after the class-head-name ([class.derived.general]/1), at its `:`: a
base-specifier-list, each base-specifier with its own access, whose classes are complete, not
unions and not `final` ([class.derived.general]/2, [class.union.general]/4, [class.pre]/6), and
none named twice ([class.mi]/3: by the class, so also through a typedef-name). The bases in the
order of their base-specifiers. -/
def baseClause (st : State) (isClass : Bool) (fuel : Nat) (acc : List (Lookup.ClassId × Access)) (virt : List Nat)
    (ts : List Token) : Except Err ((List (Lookup.ClassId × Access) × List Nat) × List Token) := do
  match fuel with
  | 0 => fail ts "too many base-specifiers"
  | fuel + 1 =>
    let ((b, a), v, ts) ← baseSpecifier st isClass (ts.drop 1)
    let virt := if v then virt ++ [acc.length] else virt
    let acc := acc ++ [(b, a)]
    if isPunct "," ts then baseClause st isClass fuel acc virt ts else pure ((acc, virt), ts)

mutual
/-- member-specification after `{`, up to and including `}` ([class.mem.general]): data
member and member function declarations, access-specifiers ([class.access.spec]) and
empty-declarations, each member declared in the class's record as its member-declarator ends.
Returns the members and the declarations after the closing brace. -/
def memberSpec (st : State) (cls : String) (cid : Lookup.ClassId) (fuel : Nat) (acc : Access) (out : MemberAcc) :
    P (MemberAcc × State) := fun ts =>
  match fuel with
  | 0 => fail ts "class too long"
  | fuel + 1 =>
    match ts with
    | { tok := .punct "}", .. } :: rest =>
      .ok (({ data := out.data.reverse, methods := out.methods.reverse, nested := out.nested.reverse,
              pending := out.pending.reverse, usings := out.usings.reverse, inherits := out.inherits.reverse,
              assignUsings := out.assignUsings.reverse, aliases := out.aliases.reverse, asserts := out.asserts.reverse,
              fwds := out.fwds.reverse }, st), rest)
    | { tok := .punct ";", .. } :: rest => memberSpec st cls cid fuel acc out rest
    | { tok := .keyword "public", .. } :: { tok := .punct ":", .. } :: rest => memberSpec st cls cid fuel .pub out rest
    | { tok := .keyword "private", .. } :: { tok := .punct ":", .. } :: rest => memberSpec st cls cid fuel .priv out rest
    | { tok := .keyword "protected", .. } :: { tok := .punct ":", .. } :: rest => memberSpec st cls cid fuel .prot out rest
    | _ => do
      -- S77: the attribute-specifier-seq of alignment-specifiers at the start of a member-declaration appertains to each entity
      -- its member-declarators declare ([class.mem.general]/18)
      let (lead, ts) ← alignsAt st ts
      if !lead.isEmpty && (isPunct ";" ts || isPunct "}" ts || isKw "static_assert" ts || isKw "using" ts || isKw "namespace" ts ||
          isKw "public" ts || isKw "private" ts || isKw "protected" ts) then fail ts leadOther else
      -- [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name, a class-specifier or another
      -- keyword
      let ts := specsFirst ts true
      -- [class.mem.general]/1: a member-declaration is not a namespace-definition, which inhabits a
      -- namespace scope ([namespace.def.general]/1), nor a namespace-alias-definition
      if isKw "namespace" ts || (isKw "inline" ts && isKw "namespace" (ts.drop 1)) then fail ts "a namespace-definition or namespace alias in a class, whose scope is not a namespace scope ([namespace.def.general]/1, [class.mem.general]/1)" else
      -- [namespace.udir]/2: a using-directive shall not appear in class scope
      if isKw "using" ts && isKw "namespace" (ts.drop 1) then fail ts "a using-directive in a class scope ([namespace.udir]/2)" else
      -- a static_assert-declaration as a member-declaration ([class.mem.general]/1), at its place
      if isKw "static_assert" ts then do
        let (a, ts) ← staticAssertDecl st (lineOf ts) (ts.drop 1)
        memberSpec st cls cid fuel acc { out with asserts := ((out.data.length, out.nested.length), a) :: out.asserts } ts
      else
      match laterDeclaration ts with
      | some what => fail ts s!"{what} is not in the reference yet"
      | none =>
      -- [dcl.constexpr]/2: `consteval` stops (an immediate function), beside `constexpr` it is ill-formed (S51)
      match immediateCheck ts with
      | .error e => .error e
      | .ok () =>
      -- [class.ctor.general]/1, [class.dtor]/1: `constexpr` among the decl-specifiers of a constructor or a
      -- destructor (S51; before, a stop), at most once ([dcl.spec.general]/2)
      let (ncx, ts) := ctorConstexpr cls ts
      if ncx > 1 then fail ts constexprTwice else
      let scx := ncx > 0
      -- the function-specifier `virtual`, at most once, only in a function declaration
      -- ([dcl.fct.spec]/1), and that of a non-static member function (/2)
      let virt := isKw "virtual" ts
      let ts := if virt then ts.drop 1 else ts
      if virt && isKw "virtual" ts then fail ts "duplicate 'virtual'" else
      if virt && (isKw "typedef" ts || isAliasDecl ts || isKw "using" ts || startsClassDef ts || startsEnumDef ts ||
          (leadingDefines ts).isSome) then
        fail ts "'virtual' outside the declaration of a function" else
      let explicit := isKw "explicit" ts
      let ts' := if explicit then ts.drop 1 else ts
      -- a conversion function ([class.conv.fct]/1)
      if isKw "operator" ts' then fail ts' "a conversion function is not in the reference yet" else
      let ctor := match ts' with
        | { tok := .ident n, .. } :: { tok := .punct "(", .. } :: _ => n == cls && cls != ""
        | _ => false
      -- [class.mem.general]/25: a member type, or an enumerator of a member enumeration, is not
      -- named as the class
      let notClassName (n : String) : Except Err Unit :=
        if n == cls && cls != "" then fail ts s!"a member type or enumerator named '{n}' as its class" else pure ()
      let pos := out.data.length
      -- a member typedef or alias-declaration ([class.mem.general]/5); [class.mem.general]/8: a
      -- member is declared once
      let rec decl (st : State) : List (String × Bool × Ty) → Except Err State
        | [] => pure st
        | (n, c, t) :: rest => do
          notClassName n
          if (scopeEntry st n).isSome then fail ts s!"redeclaration of '{n}'"
          decl (st.declareMember cid acc n (.type t true c)) rest
      let aliased (out : MemberAcc) (ns : List (String × Bool × Ty)) : MemberAcc :=
        { out with aliases := (ns.map (·.1)).reverse ++ out.aliases }
      -- `static`, `inline` and `constexpr` before a class-specifier or an enum-specifier ([dcl.spec.general]/1)
      match memberDefSpecs ts with
      | .error e => .error e
      | .ok (mstc, minl, mcx, ts) =>
      -- [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration; a
      -- `const` before the specifier (`lc`, [dcl.spec.general]/1)
      let (td, lc, ts) := leading (typedefFirst ts)
      if !td && (isKw "typedef" ts || isAliasDecl ts) then do
        leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1, /2)")
        let (ns, ts') ← aliasDecl st 100000 true ts
        memberSpec (← decl st ns) cls cid fuel acc (aliased out ns) ts'
      else if isKw "using" ts && isKw "enum" (ts.drop 1) then do
        -- a using-enum-declaration as a member-declaration ([class.mem.general]/1, [enum.udecl])
        let ((us, st), ts) ← memberUsingEnumDeclaration st cid acc (out.data.length, out.nested.length) (ts.drop 2)
        memberSpec st cls cid fuel acc { out with usings := us.reverse ++ out.usings } ts
      else if isKw "using" ts && isKw "typename" (ts.drop 1) then fail ts "a using-declarator with 'typename' is not in the reference yet"
      else if isKw "using" ts then do
        -- a using-declaration as a member-declaration ([namespace.udecl]/3)
        let ((us, inh, asg, st), ts) ← memberUsingDeclaration st cid acc (out.data.length, out.nested.length) out.inherits
          out.assignUsings (ts.drop 1)
        memberSpec st cls cid fuel acc { out with usings := us.reverse ++ out.usings, inherits := inh, assignUsings := asg } ts
      else if startsClassDef ts && isClassFwd ts then
        if !lead.isEmpty then fail ts leadNoMemberDeclarator else
        -- S77, S79: with an attribute-specifier-seq after the class-key ([dcl.type.elab]/2), whose alignment-specifiers appertain to
        -- the member class (/3) and which [dcl.align]/6 compares with its definition's (`ClassDef.fwds`; S77 stopped)
        let line := lineOf ts
        let (aligns, r) ← alignsAt st (ts.drop 1)
        let ts := (ts.take 1) ++ r
        let withFwd (id : Lookup.ClassId) : MemberAcc :=
          if aligns.isEmpty then out else { out with fwds := ((out.data.length, out.nested.length), id, line, aligns) :: out.fwds }
        -- a nested class declared, to be defined later in the class or outside it ([class.nest]/2)
        match ts with
        | _ :: { tok := .ident n, .. } :: _ :: rest => do
          notClassName n
          -- [basic.link]/8, /11: a member enumeration of its name is the same entity
          if st.enumHasKey (.member cid n) then fail ts s!"'{n}' is declared as an enumeration in this scope, a type of another kind" else
          match ← classRedeclared st n (isKw "union" ts) ts with
          -- [class.mem.general]/8: a member is not declared twice in the member-specification, a nested class being declared
          -- and then defined only (S79; before, `struct U { }; struct U;` and `struct U; struct U;` in a class were accepted)
          | some _ => fail ts memberClassTwice
          | none => do
            let (st, id) := st.declareClassKey (.member cid n)
            notUsing st n (.type (.classT id) false false) ts
            memberSpec ((st.declareClass id n (isKw "union" ts) (some cid)).declareMember cid acc n (.type (.classT id) false false))
              cls cid fuel acc (withFwd id) rest
        | _ => fail ts "expected a class declaration"
      else if startsClassDef ts || (td && startsUnnamedBase ts) then do
        -- a nested class defined in the class ([class.nest]), optionally declaring members of it
        let ((d, st, _, p), ts) ← classSpec st (some (cid, acc)) fuel ts
        notClassName d.name
        let (c, ts) ← trailingConst lc ts
        memberDefChecks mstc minl mcx (d.isUnion && d.name == "") td ts
        if td || isKw "typedef" ts then do
          leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
          -- the member type aliases of a typedef declaration that defines the class ([dcl.typedef]/4)
          let ((ns, link), ts) ← typedefDefinition st true td c (.classT d.id) (d.name == "") ts
          let out := { out with nested := (pos, .cls { d with linkName := link }) :: out.nested, pending := p :: out.pending }
          memberSpec (← decl st ns) cls cid fuel acc (aliased out ns) ts
        else
        -- [dcl.type.cv]/1: `const` needs a declarator
        if c && isPunct ";" ts then fail ts cvNoDeclarator else
        let out := { out with nested := (pos, .cls d) :: out.nested, pending := p :: out.pending }
        -- S77: an anonymous union member too: no member-declarator-list ([class.mem.general]/18; catalogue
        -- `alignas-member-without-declarator`)
        if isPunct ";" ts && !lead.isEmpty then fail ts leadNoMemberDeclarator else
        -- [class.mem.general]/4: a member-declaration declares a member name
        if isPunct ";" ts && d.name == "" then
          if d.isUnion then do
            -- an anonymous union member: its members are named in the class scope, with the
            -- access of its member-declaration ([class.union.anon]/1)
            let names ← anonUnionOk d ts
            names.forM fun n => do notClassName n; freshMember st n ts true
            let ids := (List.range names.length).map (st.len + ·)
            let st := names.foldl (fun st n => st.declareMember cid acc n .nonType) st
            let st := { st with anonMembers := ids.map (⟨·⟩) ++ st.anonMembers }
            let m : MemberDecl := { name := "", const := false, ty := .classT d.id, access := acc, line := lineOf ts, anon := true,
                                    anonIds := ids }
            memberSpec st cls cid fuel acc { out with data := (m, none) :: out.data } (ts.drop 1)
          else fail ts "a member declaration of an unnamed class that declares nothing"
        else if isPunct ";" ts then memberSpec st cls cid fuel acc out (ts.drop 1)
        else do
          let ((out, st), ts) ← memberDeclarators st cid 100000 c (.classT d.id) acc out true mstc minl false mcx lead ts
          memberSpec st cls cid fuel acc out ts
      else if startsEnumDef ts then do
        -- a member enumeration: its name and, if unscoped, its enumerators are members
        -- ([class.mem.general]/5, [dcl.enum]/12)
        let ((d, st), ts) ← enumSpec st (some (cid, acc, cls)) ts
        let ns := enumNames.enumeratorNames d
        ns.forM fun (n, _) => notClassName n
        -- [basic.scope.scope]/4, /6: an enumerator and a typedef-name of its name conflict; a member class or
        -- enumeration of its name, its own enumeration's included ([dcl.enum]/2), does not correspond to it
        ns.forM fun (n, _) => match scopeEntry st n with
          | some (_, true) => fail ts s!"'{n}' is declared as a typedef-name in this scope"
          | _ => pure ()
        (enumNames.enumeratorNames d).forM fun (n, _) => notUsing st n .nonType ts
        let (d, st) := declareEnumerators st d (some (cid, acc))
        let (c, ts) ← trailingConst lc ts
        memberDefChecks mstc minl mcx false td ts
        if td || isKw "typedef" ts then do
          leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
          -- the member type aliases of a typedef declaration that defines the enumeration ([dcl.typedef]/4)
          let ((ns, link), ts) ← typedefDefinition st true td c (.enumT d.id) (d.name == "") ts
          let out := { out with nested := (pos, .enm { d with linkName := link.map (·.1) } acc) :: out.nested }
          memberSpec (← decl st ns) cls cid fuel acc (aliased out ns) ts
        else
        -- [dcl.type.cv]/1: `const` needs a declarator
        if c && isPunct ";" ts then fail ts cvNoDeclarator else
        let out := { out with nested := (pos, .enm d acc) :: out.nested }
        if isPunct ";" ts && !lead.isEmpty then fail ts leadNoMemberDeclarator else
        if isPunct ";" ts && (enumNames d).isEmpty then fail ts "a member declaration that declares nothing"   -- [class.mem.general]/4
        else if isPunct ";" ts then memberSpec st cls cid fuel acc out (ts.drop 1)
        else do
          let ((out, st), ts) ← memberDeclarators st cid 100000 c (.enumT d.id) acc out true mstc minl false mcx lead ts
          memberSpec st cls cid fuel acc out ts
      else if ctor && virt then fail ts "a constructor cannot be virtual"   -- [class.ctor.general]/1
      else if !lead.isEmpty && (ctor || isPunct "~" ts) then fail ts (alignNotHere "a function")
      else if ctor then do
        -- a constructor: its declarator-id is the injected-class-name ([class.ctor.general]/1)
        let line := lineOf ts'
        let ((ps, st, psc), ts) ← paramClause st false (ts'.drop 2)
        let (nx, ts) := implNoexcept ts
        let m : MethodDef := { name := cls, ret := .basic .void, params := ps, const := false, access := acc,
                               body := none, line := line, ctor := true, explicit := explicit, noexcept := nx,
                               place := (out.data.length, out.nested.length), constexpr := scx }
        if isPunct "=" ts && isKw "default" (ts.drop 1) then do
          let (_, ts) ← expect ";" (ts.drop 2)
          memberSpec st cls cid fuel acc { out with methods := ({ m with defaulted := true }, none) :: out.methods } ts
        else if isPunct "=" ts && isKw "delete" (ts.drop 1) then do
          let (_, ts') ← expect ";" (← deleteReason (ts.drop 2))
          memberSpec st cls cid fuel acc { out with methods := ({ m with deleted := true, deleteText := deleteText (ts.drop 2) }, none) :: out.methods } ts'
        else if isPunct ";" ts then memberSpec st cls cid fuel acc { out with methods := (m, none) :: out.methods } (ts.drop 1)
        else if isKw "try" ts then fail ts "a function-try-block is not in the reference yet"
        else if isPunct ":" ts || isPunct "{" ts then do
          let (_, rest) ← ctorTokens 100000 [] ts
          memberSpec st cls cid fuel acc { out with methods := (m, some (some psc, (ts, rest.length))) :: out.methods } rest
        else fail ts "expected a constructor body"
      -- [dcl.fct.spec]/3: `explicit` only in the declaration of a constructor
      else if explicit then fail ts "'explicit' outside the declaration of a constructor"
      else if isPunct "~" ts then
        -- a prospective destructor ([class.dtor]/1): `~` and the class name, no parameters
        match ts with
        | _ :: { tok := .ident n, line := l, .. } :: { tok := .punct "(", .. } :: rest => do
          if n != cls then fail ts "the name after '~' is not the class's name"
          else
          let rest := if isKw "void" rest && isPunct ")" (rest.drop 1) then rest.drop 1 else rest
          if !isPunct ")" rest then fail rest "a destructor has no parameters" else
          let ts := rest.drop 1
          -- [class.dtor]/11: it may be declared virtual and with a pure-specifier, after a
          -- virt-specifier-seq ([class.mem.general]/1)
          let (ovr, fin, ts) ← virtSpecifiers ts
          let (isPure, ts) ← pureSpecifier ts
          if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
          if isPure && isPunct "{" ts then fail ts "a function declaration with both a pure-specifier and a definition" else
          let m : MethodDef := { name := "~" ++ cls, ret := .basic .void, params := [], const := false, access := acc,
                                 body := none, line := l, dtor := true, virt := virt, pure := isPure, override := ovr, final := fin,
                                 place := (out.data.length, out.nested.length), constexpr := scx }
          if isPunct "=" ts && isKw "default" (ts.drop 1) then do
            let (_, ts) ← expect ";" (ts.drop 2)
            memberSpec st cls cid fuel acc { out with methods := ({ m with defaulted := true }, none) :: out.methods } ts
          else if isPunct "=" ts && isKw "delete" (ts.drop 1) then do
            -- [dcl.fct.def.delete]/1: a deleted definition
            let (_, ts') ← expect ";" (← deleteReason (ts.drop 2))
            memberSpec st cls cid fuel acc { out with methods := ({ m with deleted := true, deleteText := deleteText (ts.drop 2) }, none) :: out.methods } ts'
          else if isPunct ";" ts then memberSpec st cls cid fuel acc { out with methods := (m, none) :: out.methods } (ts.drop 1)
          else if isPunct "{" ts then do
            let (_, rest) ← balanced 0 [] ts
            memberSpec st cls cid fuel acc { out with methods := (m, some (none, (ts, rest.length))) :: out.methods } rest
          else fail ts "expected a destructor body"
        | _ => fail ts "expected a destructor"
      else if isKw "friend" ts || isKw "mutable" ts then
        fail ts s!"this member declaration is not in the reference yet"
      else do
        -- `static` ([class.static]), `inline` ([dcl.inline]), `constexpr` ([dcl.constexpr]) and `virtual`
        -- ([dcl.fct.spec]) before the type specifiers
        let rec specs (stc inl cx virt : Bool) (n : Nat) (ts : List Token) : Except Err (Bool × Bool × Bool × Bool × List Token) :=
          match n with
          | 0 => pure (stc, inl, cx, virt, ts)
          | n + 1 =>
            if isKw "static" ts then
              if stc then fail ts "duplicate 'static'" else specs true inl cx virt n (ts.drop 1)   -- [dcl.spec.general]/2
            else if isKw "inline" ts then
              if inl then fail ts "duplicate 'inline'" else specs stc true cx virt n (ts.drop 1)
            else if isKw "constexpr" ts then
              if cx then fail ts constexprTwice
              else specs stc inl true virt n (ts.drop 1)
            else if isKw "virtual" ts then
              if virt then fail ts "duplicate 'virtual'" else specs stc inl cx true n (ts.drop 1)   -- [dcl.fct.spec]/1
            else pure (stc, inl, cx, virt, ts)
        let (stc, inl, cx, virt, ts) ← specs false false false virt 5 ts
        -- [dcl.fct.spec]/2: `virtual` only on a non-static member function
        if stc && virt then fail ts "a static member function cannot be virtual" else
        -- [dcl.constexpr]/1: a member declaration with `constexpr` declares a static data member or a
        -- member function; a constexpr member function is not in the reference yet
        if cx && (isKw "typedef" ts || isKw "using" ts) then fail ts constexprNotVariable else
        -- [class.union.anon]/2: an anonymous union at class scope has no storage-class-specifier
        if stc && isKw "union" ts && isPunct "{" (ts.drop 1) &&
            (match balanced 0 [] (ts.drop 1) with | .ok (_, rest) => isPunct ";" rest | .error _ => false) then
          fail ts "an anonymous union declaration at class scope has a storage-class-specifier ([class.union.anon]/2)"
        else
        if (stc || inl || cx) && (startsClassDef ts || startsEnumDef ts || isPunct "~" ts ||
            match ts with | { tok := .ident n, .. } :: { tok := .punct "(", .. } :: _ => n == cls | _ => false) then
          fail ts "'static' or 'inline' here is not in the reference yet"
        else
        let ((c, b), ts) ← declSpecs st ts [] false
        -- [class.mem.general]/17: the member-declarator-list is omitted only after a
        -- class-specifier or an enum-specifier
        if isPunct ";" ts then fail ts "a member declaration that declares nothing"
        else do
          let ((out, st), ts) ← memberDeclarators st cid 100000 c b acc out true stc inl virt cx lead ts
          memberSpec st cls cid fuel acc out ts

/-- class-specifier, at its class-key ([class.pre]), in the class `enc` (with the access of
the member-declaration) for a nested class. A class of the same name declared in the same scope
is the one defined, as is a class named by a nested-name-specifier and an identifier declared in
the class it designates ([class.pre]/3); otherwise it is a new class. Which class it is, its key
also says (MODEL.md 3): the two decisions are checked to agree (`keyedClass`). Returns the class, the declarations after it, the scopes its members' scope is in,
and what is left to parse at the end of the outermost class. -/
def classSpec (st : State) (enc : Option (Lookup.ClassId × Access)) (fuel : Nat) : P (ClassDef × State × State × Pending) := fun ts =>
  match fuel with
  | 0 => fail ts "classes nested too deeply"
  | fuel + 1 => do
  let line := lineOf ts
  let isClass := isKw "class" ts
  let isUnion := isKw "union" ts
  -- defined in a header of the implementation (component 12), as its class-key's origin says
  let impl := match ts with | t :: _ => t.origin == .impl | [] => false
  let ts := ts.drop 1
  -- S77: the class-head's attribute-specifier-seq after the class-key appertains to the class ([class.pre]/2)
  let (aligns, ts) ← alignsAt st ts
  -- a qualified class-head-name: the class or namespace it designates, the name, the class, the rest
  let qualified ← (match ts with
    | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
    | { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ => do
      if enc.isSome then fail ts "a class-specifier with a nested-name-specifier in a class"   -- [class.pre]/3
      else match ← nestedName { st with any := true } ts with
        | some (.ty (.classT o), { tok := .ident n, .. } :: rest) =>
          -- [expr.prim.id.qual]/3: in a scope that contains the class
          if (match st.classNsScope 1000 o with | some sc => !st.encloses sc | none => false) then
            fail ts s!"the class '{n}' is defined in a scope that does not contain it ([expr.prim.id.qual]/3)" else
          let f := classify { st := st, lookup := .own o } n
          match f.kind with
          | .type (.classT id) td _ =>
            if f.injected then fail ts s!"no class '{n}' is declared in the class the nested-name-specifier designates"
            else if td then fail ts s!"'{n}' is a typedef-name"   -- [dcl.typedef]/3
            else pure (some (Nested.ty (.classT o), n, id, rest))
          | _ => fail ts s!"no class '{n}' is declared in the class the nested-name-specifier designates"
        | some (.ns sc, { tok := .ident n, .. } :: rest) =>
          -- [class.pre]/3: the class of that name declared in the namespace, by a declaration that
          -- inhabits a scope that contains it ([expr.prim.id.qual]/3)
          if !st.encloses sc.id then fail ts s!"the class '{n}' is defined in a scope that does not contain it ([expr.prim.id.qual]/3)" else
          -- the declarations nominable in the namespace: of its scope or of an element of its inline
          -- namespace set ([basic.scope.scope]/7), whose scope is the target scope
          let f := classify { st := st, lookup := .nominable sc.id } n
          let tsc := ((f.id.bind st.declScope).bind fun t => (st.nsScopes 1000 t).head?).getD sc
          match f.kind with
          | .type (.classT id) td _ =>
            if td then fail ts s!"'{n}' is a typedef-name"   -- [dcl.typedef]/3
            else pure (some (Nested.ns tsc, n, id, rest))
          | _ => fail ts s!"no class '{n}' is declared in the namespace the nested-name-specifier designates ([class.pre]/3)"
        | _ => fail ts "expected a class name"
    | _ => pure none : Except Err (Option (Nested × String × Lookup.ClassId × List Token)))
  let (name, ts) := match qualified, ts with
    | some (_, n, _, rest), _ => (n, rest)
    | none, { tok := .ident n, .. } :: rest => (n, rest)
    | none, _ => ("", ts)
  -- class-property-specifier ([class.pre]/1)
  let (final, ts) := match ts with
    | { tok := .ident "final", .. } :: rest => (true, rest)
    | _ => (false, ts)
  -- the class defined and the names after its identifier ([basic.scope.pdecl]/3)
  -- its key: a member of the class the nested-name-specifier designates or of the class it is in,
  -- or of the scope it inhabits ([class.pre]/3, [basic.scope.scope]/2)
  let key : Lookup.ClassKey := match qualified, enc with
    | some (.ty (.classT o), n, _, _), _ => .member o n
    | some (.ns sc, n, _, _), _ => .named sc.id n
    | some (_, n, _, _), _ => .named ⟨0⟩ n
    | none, some (cid, _) => if name == "" then .unnamed ⟨st.len⟩ else .member cid name
    | none, none => st.keyHere name
  let (id, st) ← (match qualified with
    | some (_, _, id, _) => keyedClass st key id ts
    | none =>
      if name == "" then pure (st.declareClassKey key).swap else do
      notNamespace st name ts
      -- [basic.link]/8, /11: an enumeration of its key is the same entity, a type of another kind
      if st.enumHasKey key.toEnum then fail ts s!"'{name}' is declared as an enumeration in this scope, a type of another kind" else
      match ← classRedeclared st name isUnion ts with
      | some id => keyedClass st key id ts
      | none => do
        let (st, id) := st.declareClassKey key
        notUsing st name (.type (.classT id) false false) ts
        let st := st.declareClass id name isUnion (enc.map (·.1))
        pure (id, match enc with
          | some (cid, acc) => st.declareMember cid acc name (.type (.classT id) false false)
          | none => st.declare name (.type (.classT id) false false))
    : Except Err (Lookup.ClassId × State))
  let st := st.declareClass id name isUnion (enc.map (·.1))
  -- the scope of the members: of the class, inside that of the class it is a member of
  let base := match qualified with
    | some (.ty (.classT o), _, _, _) => st.inClass o
    -- [basic.scope.namespace]/1: after the class-head-name, in the scope of the namespace
    | some (.ns sc, _, _, _) => st.inNamespace sc.id
    | _ => st
  -- the base-clause, its names checked as part of the declaration of the class
  -- ([class.access.general]/5)
  let ((baseSpec, virtualBases), ts) ← (if isPunct ":" ts then do
      let ((bs, vs), ts) ← baseClause base isClass 10000 [] [] ts
      if isUnion then fail ts "a union has no base classes"   -- [class.union.general]/4
      let rec check : List (Lookup.ClassId × Access) → List Lookup.ClassId → Except Err Unit
        | [], _ => pure ()
        | (b, _) :: rest, seen =>
          if st.isUnion b then fail ts "a union is not a base class"
          else if st.isFinal b then fail ts "a class marked final is a base class"   -- [class.pre]/6
          else if seen.contains b then fail ts "a class is a direct base class more than once"   -- [class.mi]/3
          else check rest (b :: seen)
      check bs []
      pure ((bs, vs), ts)
    else pure (([], []), ts) : Except Err ((List (Lookup.ClassId × Access) × List Nat) × List Token))
  let (_, ts) ← expect "{" ts
  if qualified.isSome && isUnion != st.isUnion id then fail ts "the class-key does not agree with the class" else
  -- its definition begins: its base class, `final`, and its injected-class-name ([class.pre]/2);
  -- the members of the base classes are found in its scope after its own ([class.member.lookup]/4)
  let base := base.beginDefinition id baseSpec final virtualBases
  -- [class.access.general]/3: private by default after `class`, public after `struct` and `union`
  let ((ms, scope), ts) ← memberSpec (base.enter (.cls id)) name id fuel (if isClass then .priv else .pub) {} ts
  -- [class.mem.general]/8: complete at the closing brace
  let done := scope.len
  let scope := scope.complete id
  let p : Pending := { dmis := ms.data.map (·.2), bodies := ms.methods.map (·.2), nested := ms.pending }
  let d : ClassDef := { id := id, name := name, isClass := isClass, members := ms.data.map (·.1), methods := ms.methods.map (·.1),
                        line := line, nested := ms.nested, isUnion := isUnion, bases := baseSpec, virtualBases := virtualBases, final := final,
                        done := done, usings := ms.usings, inherits := ms.inherits, assignUsings := ms.assignUsings,
                        impl := impl, typeAliases := ms.aliases, asserts := ms.asserts, aligns := aligns, fwds := ms.fwds,
                        outer := match qualified with
                          | some (.ty (.classT o), _, _, _) => some o
                          | some _ => none
                          | none => enc.map (·.1) }
  pure ((d, st.after scope, base.after scope, p), ts)
end

/-- `class-key identifier ;`, at the class-key: declares the class unless one of that name
is declared in the same scope ([dcl.type.elab]/2, [basic.scope.pdecl]/7). -/
def classFwd (st : State) : P (((String × Lookup.ClassId) × List AlignSpec) × State) := fun ts => do
  let union := isKw "union" ts
  -- S77: `class-key attribute-specifier-seq identifier ;`: its alignment-specifiers appertain to the class ([dcl.type.elab]/2)
  let (aligns, r) ← alignsAt st (ts.drop 1)
  let ts := (ts.take 1) ++ r
  let ((ni, st), r) ← classFwdName st union ts
  pure (((ni, aligns), st), r)
where
  classFwdName (st : State) (union : Bool) : P ((String × Lookup.ClassId) × State) := fun ts =>
  match ts with
  | _ :: { tok := .ident n, .. } :: { tok := .punct ";", .. } :: rest => do
    notNamespace st n ts
    -- [basic.link]/8, /11: an enumeration of its key is the same entity, a type of another kind
    if st.enumHasKey (st.keyHere n).toEnum then fail ts s!"'{n}' is declared as an enumeration in this scope, a type of another kind" else
    match ← classRedeclared st n union ts with
    | some id => do
      let (_, st) ← keyedClass st (st.keyHere n) id ts
      .ok (((n, id), st), rest)
    | none => do
      -- [dcl.type.elab]/2: it declares the class in the scope it inhabits
      let (st, id) := st.declareClassKey (st.keyHere n)
      notUsing st n (.type (.classT id) false false) ts
      .ok (((n, id), (st.declareClass id n union).declare n (.type (.classT id) false false)), rest)
  | _ => fail ts "expected a class declaration"

/-- init-declarator-list ending in `;` ([dcl.pre]). `first` is an already parsed declarator. Each
name is declared at its point of declaration, before its initializer ([basic.scope.pdecl]/1);
returns the declarations after the last. -/
def initDeclarators (st : State) (fuel : Nat) (c : Bool) (b : Ty) (first : Option ((String × Bool × Ty × Bool) × List AlignSpec))
    (acc : List VarDecl) : P (List VarDecl × State) := fun ts =>
  match fuel with
  | 0 => fail ts "declaration too long"
  | fuel + 1 => do
    -- S77: with the alignment-specifiers after its declarator-id ([dcl.meaning.general]/1)
    let (((n, dc, t, unknown), al), ts) ← match first with
      | some d => pure (d, ts)
      | none => declaratorA st c b false ts
    notTypedef st n ts
    let prior := priorRef st n
    -- [basic.scope.pdecl]/1: the name is declared before its initializer
    let (st, id) := declareId st n .nonType
    -- brace-or-equal-initializer or `( expression-list )`, [dcl.init.general]/1
    let ((init, direct, paren), ts) ← (
      if isPunct "=" ts then do
        let (i, ts) ← initClause st 1000000 (ts.drop 1)
        pure ((some i, false, false), ts)
      else if isPunct "{" ts then do
        let (i, ts) ← initClause st 1000000 ts
        pure ((some i, true, false), ts)
      else if isPunct "(" ts then
        -- [dcl.ambig.res]/1: what can be a parameter-declaration-clause makes a function declaration
        if couldBeParams st (ts.drop 1) then
          fail ts "a declaration of a function in this form is not in the reference yet"
        else do
          let (args, ts) ← argList st 1000000 [] (ts.drop 1)
          pure ((some (.list (args.map clauseOf)), false, true), ts)
      else pure ((none, false, false), ts) : Except Err ((Option Init × Bool × Bool) × List Token))
    let d : VarDecl := { name := n, const := dc, ty := t, init := init, unknownBound := unknown, direct := direct, paren := paren,
                         id := some id, prior := prior, aligns := al }
    if isPunct "," ts then initDeclarators st fuel c b none (d :: acc) (ts.drop 1)
    else do
      let (_, ts) ← expect ";" ts
      pure (((d :: acc).reverse, st), ts)

/-- S79: the readings of a declarator with a declarator-id ([dcl.decl.general]/1), syntactically as `ptrShapes` reads
them (names only as type names or not, [stmt.ambig]/3): ptr-operators, then a declarator-id or a parenthesized declarator
(not one whose `(` a type name follows, [dcl.ambig.res]/3), then suffixes; the tokens after each. -/
def condDeclarators (st : State) : Nat → List Token → List (List Token)
  | 0, _ => []
  | fuel + 1, ts =>
    match ptrOperatorRest ts with
    | some rest => condDeclarators st fuel rest
    | none =>
      -- with the alignment-specifiers after the declarator-id ([dcl.meaning.general]/1)
      let ids := (declaratorIdRest ts).toList.map (skipAligns 64)
      let parens : List (List Token) :=
        if isPunct "(" ts && !startsType st (ts.drop 1) then
          (condDeclarators st fuel (ts.drop 1)).filterMap fun r => if isPunct ")" r then some (r.drop 1) else none
        else []
      (ids ++ parens).flatMap fun r => (suffixShapes st false true false fuel r).map (·.1)

/-- S79: the tokens after the decl-specifier-seq of a condition that starts with one, after its attribute-specifier-seq of
alignment-specifiers (`skipAligns`; `[[ ]]` stops where it is parsed). -/
def condSpecRest (st : State) (ts : List Token) : Option (List Token) :=
  (declSpecShape st (skipAligns 64 ts)).map (·.1)

/-- S79: [stmt.pre]/7, "If a condition can be syntactically resolved as either an expression or a condition-declaration,
it is interpreted as the latter": whether the condition is a condition-declaration by its syntactic shape, a
decl-specifier-seq (`declSpecShape`), a declarator with a declarator-id (`condDeclarators`) and a brace-or-equal-initializer's
`=` or `{` after it, or a structured-binding-declaration's `[`. Purely syntactic, never by trying an expression ([stmt.ambig]/3): `S(x) = S{2}` for a type name `S`
declares `x`; a condition that starts with a literal, an operator or a name that is not a type name is an expression
(`Formal/CondDecl.lean`). -/
def condDeclFollows (st : State) (ts : List Token) : Bool :=
  match condSpecRest st ts with
  | some r =>
    -- a structured-binding-declaration ([dcl.pre]/1): `[` after the decl-specifier-seq and a ref-qualifier, which stops
    isPunct "[" r || ((isPunct "&" r || isPunct "&&" r) && isPunct "[" (r.drop 1)) ||
    (condDeclarators st depthLimit r).any fun u => isPunct "=" u || isPunct "{" u
  | none => false

/-- S79: whether the tokens after the `(` of an `if` or `switch` statement begin with an init-statement ([stmt.pre]/1): a
`;` outside brackets before the `)` that closes the condition. -/
def initFollows (depth : Nat) : List Token → Bool
  | [] => false
  | t :: rest =>
    match t.tok with
    | .punct "(" | .punct "[" | .punct "{" => initFollows (depth + 1) rest
    | .punct ")" | .punct "]" | .punct "}" => if depth == 0 then false else initFollows (depth - 1) rest
    | .punct ";" => depth == 0 || initFollows depth rest
    | _ => initFollows depth rest

/-- S79: [stmt.pre]/8: the decl-specifiers a condition's decl-specifier-seq may not have, being neither type-specifiers nor
`constexpr`. -/
def condNotSpecifiers : List String :=
  ["static", "extern", "inline", "register", "thread_local", "consteval", "constinit", "mutable", "virtual", "friend",
   "explicit", "typedef"]

/-- S79: [stmt.pre]/8: the message for one of them. -/
def condSpecifierMsg (k : String) : String :=
  s!"'{k}' in the decl-specifier-seq of a condition, whose decl-specifiers are type-specifiers or 'constexpr' ([stmt.pre]/8)"

/-- S79: the messages of [stmt.pre]/1 and /4 for a condition-declaration. -/
def condDefinesMsg : String :=
  "the decl-specifier-seq of a condition defines a class or enumeration ([stmt.pre]/4)"
def condFunctionMsg : String :=
  "the declarator of a condition specifies a function ([stmt.pre]/4)"
def condArrayMsg : String :=
  "the declarator of a condition specifies an array ([stmt.pre]/4)"
def condParenMsg : String :=
  "the initializer of a condition-declaration is a brace-or-equal-initializer, not a parenthesized expression-list ([stmt.pre]/1)"
def condNoInitMsg : String :=
  "a condition-declaration has a brace-or-equal-initializer ([stmt.pre]/1)"
def condTwoMsg : String :=
  "a condition-declaration has one declarator ([stmt.pre]/1)"

/-- S79: whether the tokens from a class-key or `enum` among `ks` begin a class-specifier or an enum-specifier. -/
def definesType : List Token → Bool
  | [] => false
  | ts@(_ :: rest) => startsClassDef ts || startsEnumDef ts || definesType rest

/-- S79: a condition-declaration ([stmt.pre]/1) after the `(` of its statement or the `;` of a for statement's init-statement,
in the scope it is declared in (the statement's own block scope, [basic.scope.block]/1): its alignment-specifiers ([dcl.align]/1;
at the start, [I] MODEL.md 14, appertaining to the decision variable), a decl-specifier-seq of type-specifiers and `constexpr`
([stmt.pre]/8) that defines no class or enumeration (/4), one declarator that specifies no function or array (/4), declared at its
locus after the declarator ([basic.scope.pdecl]/1), and a brace-or-equal-initializer (/1: `=` copy-initialization, a braced-init-list
direct-list-initialization, [dcl.init.general]/15, [dcl.init.list]/1). Stops: a structured binding declaration, `auto` (`declSpecs`), an
array or function type through a typedef-name ([I], docs/UNCLEAR.md). The decision variable is named by an id-expression whose
lookup set is its declaration's event. -/
def condDeclaration (st : State) (ts : List Token) : Except Err ((VarDecl × Expr × State) × List Token) := do
  let (lead, ts) ← alignsAt st ts
  let some (r, _) := declSpecShape st ts | fail ts "expected a condition"
  -- [stmt.pre]/1: a structured-binding-declaration ([dcl.pre]/1) has `[` after its decl-specifier-seq and ref-qualifier
  if isPunct "[" r || ((isPunct "&" r || isPunct "&&" r) && isPunct "[" (r.drop 1)) then
    fail ts "a structured binding declaration in a condition is not in the reference yet" else
  let specToks := ts.take (ts.length - r.length)
  -- [stmt.pre]/8
  match specToks.find? fun t => match t.tok with | .keyword k => condNotSpecifiers.contains k | _ => false with
  | some { tok := .keyword k, .. } => fail ts (condSpecifierMsg k)
  | _ =>
  -- [stmt.pre]/4
  if definesType specToks then fail ts condDefinesMsg else
  let ts := specsFirst ts
  let (cx, _, ts) ← leadingSpecs (startsType st) ts
  let ((c, b), ts) ← declSpecs st ts [] false
  let declStart := ts
  let (((n, dc, t, unknown), al), ts) ← declaratorA st c b false ts
  let declToks := declStart.take (declStart.length - ts.length)
  if isPunct "(" ts then
    fail ts (if couldBeParams st (ts.drop 1) then condFunctionMsg else condParenMsg) else
  if unknown || declToks.any (fun x => isPunct "[" [x]) then fail ts condArrayMsg else
  match t with
  | .array .. => fail ts "a condition-declaration of an array type through a typedef-name is not in the reference yet"
  -- S93: whether a declarator whose type is a function type through a typedef-name "specifies a function", as for arrays
  | .func .. => fail ts "a condition-declaration of a function type through a typedef-name is not in the reference yet"
  | _ =>
  notTypedef st n ts
  let prior := priorRef st n
  -- [basic.scope.pdecl]/1: the name is declared before its initializer
  let (st, id) := declareId st n .nonType
  let ((init, direct), ts) ← (
    if isPunct "=" ts then do
      let (i, ts) ← initClause st 1000000 (ts.drop 1)
      pure ((i, false), ts)
    else if isPunct "{" ts then do
      let (i, ts) ← initClause st 1000000 ts
      pure ((i, true), ts)
    else fail ts condNoInitMsg : Except Err ((Init × Bool) × List Token))
  if isPunct "," ts then fail ts condTwoMsg else
  let d : VarDecl := withAligns lead (withSpecs false cx false
    { name := n, const := dc, ty := t, init := some init, direct := direct, id := some id, prior := prior, aligns := al })
  pure ((d, .ident n { decls := [id], point := st.len }, st), ts)

/-- The condition of an `if`, `while`, `switch` or `for` statement ([stmt.pre]/1), after its `(` or the for statement's
init-statement, in `st`: a condition-declaration when its syntactic shape is one (`condDeclFollows`, [stmt.pre]/7; S79), with
the state after its declaration, else an expression. Where the expression is ill-formed, a condition whose shape begins a
declaration gets the condition-declaration's message instead (one without a brace-or-equal-initializer: `int x)`, `int
x(3))`). -/
def condition (st : State) (ts : List Token) : Except Err (Cond × State × List Token) :=
  if isPunct "[" ts && isPunct "[" (ts.drop 1) then fail ts "an attribute is not in the reference yet" else
  if isKw "alignas" ts || condDeclFollows st ts then do
    let ((d, x, st), ts) ← condDeclaration st ts
    pure (.decl d x, st, ts)
  else match expression st depthLimit ts with
  | .ok (c, rest) => .ok (.expr c, st, rest)
  | .error e =>
    if isNotYet e then .error e else
    match condSpecRest st ts with
    | some r =>
      if (condDeclarators st depthLimit r).isEmpty then .error e
      else match condDeclaration st ts with
        | .error e' => .error e'
        | .ok _ => .error e
    | none => .error e

/-- S79: [stmt.pre]/1: the message for an init-statement that starts with `using` and is not an alias-declaration, of a
selection statement. -/
def selInitUsing : String :=
  "the init-statement of a selection statement is an expression-statement, a simple-declaration or an alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive ([stmt.pre]/1)"

/-- [stmt.pre]/1: the message for a for-init-statement that starts with `using` and is not an alias-declaration. -/
def forInitUsing : String :=
  "the init-statement of a for statement is an expression-statement, a simple-declaration or an alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive ([stmt.pre]/1)"

/-- Whether what follows the `(` of a `for` statement is a for-range-declaration and its `:`
([stmt.ranged]/1): a `:` outside brackets, not that of a conditional operator, before any `;`. -/
def rangeFor (depth q : Nat) : List Token → Bool
  | [] => false
  | t :: rest =>
    match t.tok with
    | .punct "(" | .punct "[" | .punct "{" => rangeFor (depth + 1) q rest
    | .punct ")" | .punct "]" | .punct "}" => if depth == 0 then false else rangeFor (depth - 1) q rest
    | .punct ";" => if depth == 0 then false else rangeFor depth q rest
    | .punct "?" => rangeFor depth (q + 1) rest
    | .punct ":" => if q > 0 then rangeFor depth (q - 1) rest else depth == 0 || rangeFor depth q rest
    | _ => rangeFor depth q rest

/-- What may follow the parameters of the declarator of a function that is not a member, which the
subset does not model yet: a noexcept-specifier ([except.spec]), a requires-clause
([dcl.decl.general]/4), a trailing return type ([dcl.fct]/2), an attribute (S86: `= delete` is a deleted definition,
`specialBody`). -/
def funTail (ts : List Token) : Except Err Unit :=
  match ts with
  -- [except.pre]/1
  | { tok := .keyword "try", .. } :: _ => fail ts "a function-try-block is not in the reference yet"
  | { tok := .keyword k, .. } :: _ =>
    -- [except.spec]/1
    if k == "noexcept" then fail ts "a noexcept-specifier is not in the reference yet"
    else if ["throw", "requires"].contains k then fail ts s!"'{k}' after a function declarator is not in the reference yet"
    else pure ()
  | { tok := .punct "->", .. } :: _ => fail ts "a trailing return type is not in the reference yet"
  | { tok := .punct "[", .. } :: { tok := .punct "[", .. } :: _ => fail ts "an attribute is not in the reference yet"
  | _ => pure ()

mutual

/-- statement, [stmt.pre]. -/
def statement (st : State) (fuel : Nat) : P (Stmt × State) := fun ts =>
  match fuel with
  | 0 => fail ts "statements too deeply nested"
  | fuel + 1 =>
    let line := lineOf ts
    -- [basic.scope.block]/1: a substatement of a selection or iteration statement has its own block
    -- scope; one that is a compound-statement has only that one (the note)
    let sub (st : State) (ts : List Token) : Except Err ((Stmt × State) × List Token) :=
      if isPunct "{" ts then statement st fuel ts
      else do
        let ((s, inner), ts) ← statement (st.enter .block) fuel ts
        pure ((s, st.after inner), ts)
    -- S79: [basic.scope.block]/2: the substatement of a statement with its own block scope, whose declarations also conflict
    -- with that scope's (the init-statement's and the condition's); a substatement that is a block has only that scope (/1)
    let subG (st : State) (ts : List Token) : Except Err ((Stmt × State) × List Token) :=
      match ts with
      | { tok := .punct "{", .. } :: rest => do
        let (ss, inner, ts) ← block st.enterGuarded fuel [] rest
        pure ((.block ss, st.after inner), ts)
      | _ => do
        let ((s, inner), ts) ← statement st.enterGuarded fuel ts
        pure ((s, st.after inner), ts)
    -- S79: the init-statement of an `if` or `switch` statement ([stmt.pre]/1, [stmt.if]/3, [stmt.switch]/7), in the
    -- statement's own block scope, if a `;` closes one before the condition (`initFollows`)
    let selInit (st : State) (ts : List Token) : Except Err ((Option Stmt × State) × List Token) :=
      if !initFollows 0 ts then pure ((none, st), ts)
      else if isPunct ";" ts then pure ((some (.expr (lineOf ts) none), st), ts.drop 1)
      -- [stmt.pre]/1: an expression-statement, a simple-declaration or an alias-declaration
      else if isKw "using" ts && !isAliasDecl ts then fail ts selInitUsing
      else if isKw "static_assert" ts then fail ts forInitStaticAssert
      else do
        let ((s, st), ts) ← simple st fuel ts
        pure ((some s, st), ts)
    -- S79: whether the statement whose `(` the tokens follow has its own block scope ([D] MODEL.md 2.1): an init-statement
    -- (`init`) or a condition-declaration
    let ownScope (init : Bool) (st : State) (ts : List Token) : Bool :=
      (init && initFollows 0 ts) || isKw "alignas" ts || condDeclFollows st ts
    -- [namespace.def.general]/1: a namespace-definition inhabits a namespace scope; a namespace alias
    -- is a block-declaration ([dcl.pre]/1)
    if (isKw "namespace" ts && !isNamespaceAlias ts) || (isKw "inline" ts && isKw "namespace" (ts.drop 1)) then
      fail ts "a namespace-definition in a block scope, not a namespace scope ([namespace.def.general]/1)" else
    -- a namespace-alias-definition and a using-directive are block-declarations ([dcl.pre]/1;
    -- [namespace.udir]/2)
    if isNamespaceAlias ts then do
      let (st, ts) ← namespaceAlias st (ts.drop 1)
      pure ((.alias line, st), ts) else
    if isKw "using" ts && isKw "namespace" (ts.drop 1) then do
      let (st, ts) ← usingDirective st (ts.drop 2)
      pure ((.alias line, st), ts) else
    -- a static_assert-declaration is a block-declaration ([dcl.pre]/1, [stmt.dcl]/1)
    if isKw "static_assert" ts then do
      let (a, ts) ← staticAssertDecl st line (ts.drop 1)
      pure ((.staticAssert a, st), ts) else
    match laterDeclaration ts with
    | some what => fail ts s!"{what} is not in the reference yet"
    | none =>
    match ts with
    | { tok := .punct "{", .. } :: rest => do
      let (ss, inner, ts) ← block (st.enter .block) fuel [] rest
      pure ((.block ss, st.after inner), ts)
    | { tok := .punct ";", .. } :: rest => .ok ((.expr line none, st), rest)
    | { tok := .keyword "if", .. } :: rest => do
      -- [stmt.if]/2, /4: `if constexpr` and `if consteval`
      if isKw "constexpr" rest || isKw "consteval" rest || isPunct "!" rest then
        fail rest "this if statement is not in the reference yet" else
      let (_, ts) ← expect "(" rest
      let own := ownScope true st ts
      let outer := st
      let st := if own then st.enter .block else st
      let ((init, st), ts) ← selInit st ts
      let (c, st, ts) ← condition st ts
      let (_, ts) ← expect ")" ts
      let ((t, st), ts) ← if own then subG st ts else sub st ts
      if isKw "else" ts then do
        let ((e, st), ts) ← if own then subG st (ts.drop 1) else sub st (ts.drop 1)
        pure ((.ifS line init c t (some e), if own then outer.after st else st), ts)
      else pure ((.ifS line init c t none, if own then outer.after st else st), ts)
    | { tok := .keyword "while", .. } :: rest => do
      let (_, ts) ← expect "(" rest
      let own := ownScope false st ts
      let outer := st
      let st := if own then st.enter .block else st
      let (c, st, ts) ← condition st ts
      let (_, ts) ← expect ")" ts
      let ((b, st), ts) ← if own then subG st ts else sub st ts
      pure ((.whileS line c b, if own then outer.after st else st), ts)
    | { tok := .keyword "do", .. } :: rest => do
      let ((b, st), ts) ← sub st rest
      if !isKw "while" ts then fail ts "expected 'while'" else
      let (_, ts) ← expect "(" (ts.drop 1)
      let (c, ts) ← expression st depthLimit ts
      let (_, ts) ← expect ")" ts
      let (_, ts) ← expect ";" ts
      pure ((.doS line b c, st), ts)
    | { tok := .keyword "for", .. } :: rest => do
      let (_, ts) ← expect "(" rest
      if rangeFor 0 0 ts then fail ts "a range-based for statement is not in the reference yet" else
      -- init-statement: an expression-statement or a simple-declaration, in the for statement's
      -- own block scope ([basic.scope.block]/1)
      let outer := st
      let st := st.enter .block
      let ((init, st), ts) ← (
        if isPunct ";" ts then pure ((none, st), ts.drop 1)
        -- [stmt.pre]/1: an init-statement is an expression-statement, a simple-declaration or an
        -- alias-declaration, not a using-declaration, a using-enum-declaration or a using-directive
        else if isKw "using" ts && !isAliasDecl ts then fail ts forInitUsing
        else if isKw "static_assert" ts then fail ts forInitStaticAssert
        else do
          let ((s, st), ts) ← simple st fuel ts
          pure ((some s, st), ts) : Except Err ((Option Stmt × State) × List Token))
      -- S79: a condition-declaration in the for statement's block scope, the init-statement's ([stmt.for]/1; before S79 the
      -- condition was parsed as an expression only, so `int k = 3 - i` there was called ill-formed, "expected '('")
      let (c, st, ts) ← (
        if isPunct ";" ts then pure (none, st, ts)
        else do
          let (c, st, ts) ← condition st ts
          pure (some c, st, ts) : Except Err (Option Cond × State × List Token))
      let (_, ts) ← expect ";" ts
      let (it, ts) ← (
        if isPunct ")" ts then pure (none, ts)
        else do
          let (e, ts) ← expression st depthLimit ts
          pure (some e, ts) : Except Err (Option Expr × List Token))
      let (_, ts) ← expect ")" ts
      -- the substatement's block scope, whose declarations also conflict with the init-statement's
      -- ([basic.scope.block]/2); a substatement that is a block has only that scope (/1, note)
      let body := st.enterGuarded
      let ((b, inner), ts) ← (match ts with
        | { tok := .punct "{", .. } :: rest => do
          let (ss, inner, ts) ← block body fuel [] rest
          pure ((.block ss, inner), ts)
        | _ => statement body fuel ts : Except Err ((Stmt × State) × List Token))
      pure ((.forS line init c it b, outer.after inner), ts)
    | { tok := .keyword "return", .. } :: rest =>
      if isPunct ";" rest then .ok ((.ret line none, st), rest.drop 1)
      else if isPunct "{" rest then do
        -- [stmt.return]/2: copy-list-initialization of the returned object
        let (i, ts) ← bracedInit st 1000000 [] (rest.drop 1)
        let (_, ts) ← expect ";" ts
        pure ((.ret line (some (bracedExpr i)), st), ts)
      else do
        let (e, ts) ← expression st depthLimit rest
        let (_, ts) ← expect ";" ts
        pure ((.ret line (some e), st), ts)
    | { tok := .keyword "switch", .. } :: rest => do
      let (_, ts) ← expect "(" rest
      let own := ownScope true st ts
      let outer := st
      let st := if own then st.enter .block else st
      let ((init, st), ts) ← selInit st ts
      let (c, st, ts) ← condition st ts
      let (_, ts) ← expect ")" ts
      let ((b, st), ts) ← if own then subG st ts else sub st ts
      pure ((.switchS line init c b, if own then outer.after st else st), ts)
    | { tok := .keyword "case", .. } :: rest => do
      -- labeled-statement, [stmt.label]
      let (e, ts) ← assignment st depthLimit rest
      let (_, ts) ← expect ":" ts
      -- a label does not open a scope: what the statement declares is in the enclosing one
      let ((s, st), ts) ← statement st fuel ts
      pure ((.caseS line e s, st), ts)
    | { tok := .keyword "default", .. } :: rest => do
      let (_, ts) ← expect ":" rest
      let ((s, st), ts) ← statement st fuel ts
      pure ((.defaultS line s, st), ts)
    | { tok := .keyword "break", .. } :: rest => do
      let (_, ts) ← expect ";" rest
      pure ((.brk line, st), ts)
    | { tok := .keyword "continue", .. } :: rest => do
      let (_, ts) ← expect ";" rest
      pure ((.cont line, st), ts)
    | { tok := .keyword "try", .. } :: rest => do
      -- try-block ([except.pre]/1): a compound-statement, a block of its own, and a handler-seq
      let (_, ts) ← expect "{" rest
      let (body, inner, ts) ← block (st.enter .block) fuel [] ts
      let ((hs, st), ts) ← handlers (st.after inner) fuel [] ts
      if hs.isEmpty then fail ts "expected 'catch'" else
      pure ((.tryS line body hs, st), ts)
    | { tok := .keyword k, .. } :: _ =>
      if ["goto", "co_return"].contains k then
        fail ts s!"'{k}' is not in the reference yet"
      else simple st fuel ts
    -- labeled-statement with an identifier ([stmt.label]/1), for `goto`
    | { tok := .ident _, .. } :: { tok := .punct ":", .. } :: _ => fail ts "a labeled statement is not in the reference yet"
    | _ => simple st fuel ts

/-- An expression-statement or a simple-declaration. [stmt.ambig]: a statement that can
be a declaration is one, so the declaration is tried first. -/
def simple (st : State) (fuel : Nat) : P (Stmt × State) := fun ts =>
  match fuel with
  | 0 => fail ts "statements too deeply nested"
  | fuel + 1 => do
    let line := lineOf ts
    -- S77: an attribute-specifier-seq of alignment-specifiers at the start of a simple-declaration appertains to each entity its
    -- init-declarators declare ([dcl.pre]/1, /4); no expression-statement begins with one
    let (lead, ts) ← alignsAt st ts
    if !lead.isEmpty && (isPunct ";" ts || isKw "namespace" ts || (isKw "using" ts && isKw "namespace" (ts.drop 1)) ||
        isKw "static_assert" ts) then fail ts leadOther else
    -- [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name or a class-specifier
    let ts := specsFirst ts
    -- [dcl.constexpr]/2: `consteval` (S51)
    immediateCheck ts
    let asExpr : Except Err ((Stmt × State) × List Token) := do
      let (e, ts) ← expression st depthLimit ts
      let (_, ts) ← expect ";" ts
      pure ((.expr line (some e), st), ts)
    -- [dcl.constexpr]/1, [dcl.inline]/1: `constexpr` and `inline` among the leading decl-specifiers; `inline`
    -- on no block scope declaration
    let (cx, inl, ts) ← leadingSpecs (startsType st) ts
    if inl then fail ts inlineInBlock else
    -- [dcl.stc]/4: `static` among the leading decl-specifiers of a declaration of a block variable or an
    -- anonymous union ([class.union.anon]/2); before anything that starts no type it stays and stops
    let (stat, ts) ← (match takeStatic ts with
      | some ts' => do staticChecks ts'; pure (if startsType st ts' then (true, ts') else (false, ts))
      | none => pure (false, ts) : Except Err (Bool × List Token))
    if isKw "using" ts && isKw "enum" (ts.drop 1) then do
      -- a using-enum-declaration ([enum.udecl], [dcl.pre]/1)
      leadNone lead ts leadOther
      let ((us, st), ts) ← usingEnumDeclaration st (ts.drop 2)
      pure ((match us with
        | [u] => .usingD line u
        | us => .seq (us.map (.usingD line ·)), st), ts)
    else
    if isUsingDeclaration ts then do
      -- a using-declaration ([namespace.udecl])
      leadNone lead ts leadOther
      let ((us, st), ts) ← usingDeclaration st (ts.drop 1)
      pure ((match us with
        | [u] => .usingD line u
        | us => .seq (us.map (.usingD line ·)), st), ts)
    else
    -- [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration; a
      -- `const` before the specifier (`lc`, [dcl.spec.general]/1)
    let (td, lc, ts) := leading (typedefFirst ts)
    if !td && (isKw "typedef" ts || isKw "using" ts) then do
      -- a type alias ([dcl.typedef])
      leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1, /2)")
      let (ns, ts) ← aliasDecl st 100000 false ts
      pure ((.alias line, declareAll st (aliasNames ns)), ts)
    else if startsClassDef ts || (td && startsUnnamedBase ts) then
      if isClassFwd ts then do
        if stat then fail ts staticNoDeclarator else
        if cx then fail ts constexprNotVariable else
        leadNone lead ts leadNoDeclarator
        let ((((n, id), al), st), ts) ← classFwd st ts
        pure ((.classFwd line n id al, st), ts)
      else match ts with
      | _ :: { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _
      | _ :: { tok := .punct "::", .. } :: { tok := .ident _, .. } :: _ =>
        fail ts "a class-specifier with a nested-name-specifier in a block scope, which contains no member of a class or namespace ([expr.prim.id.qual]/3)"
      | _ => do
        -- a simple-declaration whose decl-specifier-seq is a class-specifier; its default member
        -- initializers and member function bodies are parsed once it is complete
        let ((d, st, base, p), ts) ← classSpec st none 1000000 ts
        let (d, resolved) ← resolveClass fuel base d p
        let st := st.after resolved
        let (c, ts) ← trailingConst lc ts
        definedSpecChecks cx false (d.isUnion && d.name == "") td ts
        if td || isKw "typedef" ts then do
          leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
          let ((ns, link), ts) ← typedefDefinition st false td c (.classT d.id) (d.name == "") ts
          pure ((.seq [.classS line { d with linkName := link }, .alias line], declareAll st (aliasNames ns)), ts)
        else
        -- [dcl.type.cv]/1: `const` needs a declarator
        if c && isPunct ";" ts then fail ts cvNoDeclarator else
        if isPunct ";" ts && !lead.isEmpty then fail ts leadNoDeclarator else
        -- [dcl.pre]/6: a declaration without declarators introduces a name
        if isPunct ";" ts && d.name == "" then
          if d.isUnion then do
            -- an anonymous union variable: its members are named in the block scope
            -- ([class.union.anon]/1); `static`, a storage-class-specifier a block variable may have
            -- (/2; [dcl.stc]/1 allows no init-declarator-list to be empty there, MODEL.md 14 [I])
            let (v, st) ← anonUnionVar st d stat ts
            pure ((.seq [.classS line d, .decl line [v]], st), ts.drop 1)
          else if stat then fail ts staticNoDeclarator
          else fail ts "a declaration of an unnamed class that declares nothing"
        else if isPunct ";" ts then
          if stat then fail ts staticNoDeclarator else pure ((.classS line d, st), ts.drop 1)
        else do
          let ((ds, st), ts) ← initDeclarators st depthLimit c (.classT d.id) none [] ts
          pure ((.seq [.classS line d, .decl line (ds.map (withAligns lead ∘ withSpecs stat cx false))], st), ts)
    else if startsEnumDef ts then do
      -- a simple-declaration whose decl-specifier-seq is an enum-specifier
      let ((d, st), ts) ← enumSpec st none ts
      (enumNames.enumeratorNames d).forM fun (n, _) => notTypedef st n ts
      let (c, ts) ← trailingConst lc ts
      definedSpecChecks cx false false td ts
      if td || isKw "typedef" ts then do
        leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
        let (d, st) := declareEnumerators st d
        let ((ns, link), ts) ← typedefDefinition st false td c (.enumT d.id) (d.name == "") ts
        pure ((.seq [.enumS line { d with linkName := link.map (·.1) }, .alias line], declareAll st (aliasNames ns)), ts)
      else
      -- [dcl.type.cv]/1: `const` needs a declarator
      if c && isPunct ";" ts then fail ts cvNoDeclarator else
      if isPunct ";" ts && !lead.isEmpty then fail ts leadNoDeclarator else
      if isPunct ";" ts && (enumNames d).isEmpty then fail ts "a declaration that declares nothing"   -- [dcl.pre]/6
      else
      if isPunct ";" ts && stat then fail ts staticNoDeclarator else
      let (d, st) := declareEnumerators st d
      if isPunct ";" ts then pure ((.enumS line d, st), ts.drop 1)
      else do
        let ((ds, st), ts) ← initDeclarators st depthLimit c (.enumT d.id) none [] ts
        pure ((.seq [.enumS line d, .decl line (ds.map (withAligns lead ∘ withSpecs stat cx false))], st), ts)
    else if stat then do
      -- [dcl.stc]/4: a block variable declared `static` has static storage duration
      -- ([basic.stc.static]/1); there are no static function declarations in a block
      let ((c, b), ts) ← declSpecs st ts [] false
      match declaratorA st c b false ts with
      | .ok (((_, _, _, false), _), r@({ tok := .punct "(", .. } :: r1)) =>
        if couldBeParams st r1 then
          fail r "a function declaration within a block declared 'static' ([dcl.stc]/4)"
        else pure ()
      -- S93: through a typedef-name of function type too
      | .ok (((_, _, .func .., false), _), r) => fail r "a function declaration within a block declared 'static' ([dcl.stc]/4)"
      | _ => pure ()
      let ((ds, st), ts) ← initDeclarators st depthLimit c b none [] ts
      pure ((.decl line (ds.map (withAligns lead ∘ withSpecs true cx false)), st), ts)
    else if startsType st ts then
      let asDecl : Except Err ((Stmt × State) × List Token) := do
        let ((c, b), ts) ← declSpecs st ts [] false
        -- [dcl.meaning.general]/3: a function declaration at block scope, whose name is bound in the
        -- block scope and whose target scope is the innermost enclosing namespace scope
        let fn ← (match declaratorA st c b true ts with
          | .ok (((n, dc, t, false), al), r@({ tok := .punct "(", .. } :: r1)) =>
            -- [dcl.ambig.res]/1
            if couldBeParams st r1 then do
              leadNone (lead ++ al) r (alignNotHere "a function")
              notTypedef st n r
              let ((ps, st', _), ts) ← paramClause st true r1
              funTail ts
              if ps.any (·.dflt.isSome) then fail r "a default argument in a function declaration at block scope is not in the reference yet" else
              if isPunct "{" ts then fail ts "a function definition at block scope ([dcl.fct.def.general]/2)" else
              -- S86: a deleted or explicitly-defaulted definition is a function definition too
              if isPunct "=" ts && (isKw "delete" (ts.drop 1) || isKw "default" (ts.drop 1)) then
                fail ts "a function definition at block scope ([dcl.fct.def.general]/2)" else
              if isPunct "," ts then fail ts "a declaration of a function with other declarators is not in the reference yet" else
              let (_, ts) ← expect ";" ts
              let prior := priorRef st' n
              let (st', id) := declareId st' n .nonType
              pure (some ((Stmt.funDecl line (topConst dc t) t n ps id prior (nsOf st.innermostNs) cx, st'), ts))
            else if (match t with | .func .. => true | _ => false) then
              fail r fnTypedefInit
            else pure none
          -- S93, [dcl.fct]/19: a function declared through a typedef-name of function type (`F k;`), no definition
          | .ok (((n, _, .func r fps cl, false), al), ts) => do
            leadNone (lead ++ al) ts (alignNotHere "a function")
            if isPunct "{" ts then fail ts fnTypedefDefinition else
            if isPunct "=" ts || isPunct "(" ts then fail ts fnTypedefInit else
            if cl != st.cLink then fail ts fnTypedefLinkage else
            notTypedef st n ts
            if isPunct "," ts then fail ts "a declaration of a function with other declarators is not in the reference yet" else
            let (_, ts) ← expect ";" ts
            let prior := priorRef st n
            let (st', id) := declareId st n .nonType
            pure (some ((Stmt.funDecl line false r n (fps.map fun p => { name := "", const := false, ty := p }) id prior (nsOf st.innermostNs) cx, st'), ts))
          | _ => pure none : Except Err (Option ((Stmt × State) × List Token)))
        match fn with
        | some r => pure r
        | none =>
        let ((ds, st), ts) ← initDeclarators st depthLimit c b none [] ts
        pure ((.decl line (ds.map (withAligns lead ∘ withSpecs false cx false)), st), ts)
      match asDecl with
      | .ok r => .ok r
      -- [stmt.ambig]/3: disambiguation is syntactic; a declaration whose form the reference does
      -- not model yet may still be one, so it is not read as an expression instead
      | .error e => if isNotYet e || !lead.isEmpty then .error e else
        match asExpr with
        | .ok r => .ok r
        | .error _ => .error e
    else if !lead.isEmpty then fail ts leadOther
    else asExpr

/-- handler-seq ([except.pre]/1): each handler in a block scope of its own, entered from `st`, which its
exception-declaration and the statements of its compound-statement inhabit ([basic.scope.block]/1). -/
def handlers (st : State) (fuel : Nat) (acc : List Handler) : P (List Handler × State) := fun ts =>
  match fuel with
  | 0 => fail ts "statements too deeply nested"
  | fuel + 1 =>
    match ts with
    | { tok := .keyword "catch", line := l, .. } :: rest => do
      let (_, ts) ← expect "(" rest
      let hst := st.enter .block
      let scope := st.len
      let ((decl, hst), ts) ← (if isPunct "..." ts then pure ((none, hst), ts.drop 1) else do
          -- S77: its attribute-specifier-seq, and one after its declarator-id, appertain to the variable of the handler, an
          -- exception-declaration ([except.pre]/1, [dcl.align]/1)
          if isKw "alignas" ts then fail ts (alignNotHere "the variable of an exception-declaration ([except.pre]/1)") else
          -- exception-declaration: a type-specifier-seq with a declarator or an abstract-declarator
          let ((c, b), ts) ← declSpecs hst ts [] false
          let ((c, t), ts) := ptrOps hst ts c b
          -- [except.handle]/1 (through a typedef-name too, S90)
          if (match t with | .ref _ _ true => true | _ => false) then fail ts "the exception-declaration of a handler denotes an rvalue reference type ([except.handle]/1)" else
          -- S92: a pointer or reference to a function (`int (*f)(int)`, `int (*)(int)`)
          let ((c, t), name, ts) ← (match ptrFnInner hst 64 c t ts with
            | some x => x
            | none => pure (match ts with
              | { tok := .ident n, .. } :: rest => ((c, t), n, rest)
              | _ => ((c, t), "", ts)) : Except Err ((Bool × Ty) × String × List Token))
          if isKw "alignas" ts then fail ts (alignNotHere "the variable of an exception-declaration ([except.pre]/1)") else
          if isPunct "(" ts then fail ts "a parenthesized declarator or a function type in an exception-declaration is not in the reference yet" else
          let (t, ts) ← arraySuffix c t ts
          -- declared in the handler's block scope, at its locus after the declarator ([basic.scope.pdecl]/1)
          let (id, hst) := if name == "" then (none, hst) else (some hst.len, hst.declare name .nonType)
          pure ((some ({ name := name, const := c, ty := t, id := id } : Param), hst), ts) :
          Except Err ((Option Param × State) × List Token))
      let (_, ts) ← expect ")" ts
      let (_, ts) ← expect "{" ts
      let (body, inner, ts) ← block hst fuel [] ts
      handlers (st.after inner) fuel ({ line := l, decl := decl, scope := scope, body := body } :: acc) ts
    | _ => .ok ((acc.reverse, st), ts)

/-- The statements of a compound-statement, after its `{` ([stmt.block]). -/
def block (st : State) (fuel : Nat) (acc : List Stmt) : List Token → Except Err (List Stmt × State × List Token) := fun ts =>
  match fuel with
  | 0 => fail ts "statements too deeply nested"
  | fuel + 1 =>
    match ts with
    | { tok := .punct "}", .. } :: rest => .ok (acc.reverse, st, rest)
    | [] => fail ts "expected '}'"
    | _ => do
      let ((s, st), ts) ← statement st fuel ts
      block st fuel (s :: acc) ts

/-- A constructor's ctor-initializer and compound-statement ([class.base.init]/1), from the
`:` or `{` to the end of the body. -/
def ctorBody (st : State) (fuel : Nat) (toks : List Token) (endLen : Nat) : Except Err ((List MemInit × List Stmt) × State) :=
  match fuel with
  | 0 => .error "statements too deeply nested"
  | fuel + 1 =>
    match toks with
    | { tok := .punct "{", .. } :: rest => do
      -- the compound-statement's block scope, in the function parameter scope ([basic.scope.block]/2)
      let (body, inner, rest) ← block st.enterGuarded fuel [] rest
      if rest.length == endLen then pure (([], body), inner) else fail rest "expected the end of the constructor body"
    | sep :: idt@{ tok := .ident n0, line := l, .. } :: rest0 =>
      if isPunct ":" [sep] || isPunct "," [sep] then do
        -- [class.base.init]/2: the mem-initializer-id is looked up in the scope of the class, then
        -- in the enclosing scope, not among the parameters; a qualified one is a
        -- class-or-decltype (/1), whose access is checked
        let outer := st.withoutInnermost
        let (n, ty, ref, rest) ← (if isPunct "::" rest0 then do
            -- a class-or-decltype denoting a cv-qualified class type denotes the class, its cv-qualifiers
            -- ignored ([class.derived.general]/2); so does an unqualified type alias of one
            match ← qualifiedType outer (idt :: rest0) with
            | some ((t, _, _), rest) =>
              let last := match (idt :: rest0).take ((idt :: rest0).length - rest.length) |>.getLast? with
                | some { tok := .ident m, .. } => m
                | _ => n0
              pure (last, some t, {}, rest)
            | none => fail rest0 "the qualified mem-initializer-id does not name a type"
          else do
            checkFound outer (idt :: rest0)
            checkAmbiguous outer (idt :: rest0)
            pure (n0, (typeNamed outer n0).map (·.2), lookupRef outer n0, rest0) : Except Err (String × Option Ty × Ref × List Token))
        let (mi, rest) ← (if isPunct "(" rest then do
            let (args, rest) ← argList st depthLimit [] (rest.drop 1)
            pure ({ name := n, init := args.map clauseOf, paren := true, line := l, ty := ty, ref := ref }, rest)
          else do
            let (i, rest) ← bracedInit st depthLimit [] (rest.drop 1)
            let cs := match i with | .list cs => cs | i => [i]
            pure ({ name := n, init := cs, paren := false, line := l, ty := ty, ref := ref }, rest) : Except Err (MemInit × List Token))
        let ((more, body), st) ← ctorBody st fuel rest endLen
        pure ((mi :: more, body), st)
      else fail toks "expected a constructor body"
    | _ => fail toks "expected a constructor body"

/-- The bodies of a class's member functions, parsed once the class is complete: each is a
complete-class context ([class.mem.general]/11), in its function parameter scope entered again
([basic.scope.param]/1), at a point of the log recorded for semantic analysis (`bodyPoint`). `st`
is the state in the class's complete-class context; returns it after them. -/
def methodBodies (fuel : Nat) (st : State) (ms : List MethodDef) (raw : List (Option (Option Lookup.Scope × Body))) :
    Except Err (List MethodDef × State) :=
  match fuel with
  | 0 => .error "statements too deeply nested"
  | fuel + 1 =>
    match ms, raw with
    | m :: ms, r :: raw => do
      let (m, st) ← (match r with
        | some (psc, (toks, endLen)) =>
          let m := { m with bodyPoint := st.len }
          if m.ctor then do
            -- the ctor-initializer is in the function parameter scope ([basic.scope.param]/1)
            let pst := match psc with | some sc => st.reenter sc | none => st.enter .block
            let ((inits, body), inner) ← ctorBody pst fuel toks endLen
            pure ({ m with body := some body, memInits := inits }, st.after inner)
          else match toks with
            | _ :: toks => do
              let bst := match psc with | some sc => bodyScope st sc | none => st.enter .block
              let (body, inner, rest) ← block bst fuel [] toks
              if rest.length == endLen then pure ({ m with body := some body }, st.after inner) else fail rest "expected the end of the function body"
            | [] => fail toks "expected a function body"
        | _ => pure (m, st) : Except Err (MethodDef × State))
      let (rest, st) ← methodBodies fuel st ms raw
      pure (m :: rest, st)
    | _, _ => pure (ms, st)

/-- What a class-specifier left to parse, once the outermost class enclosing it is complete:
its default member initializers and member function bodies, with every member of the class
and of the classes enclosing it in scope ([class.mem.general]/10, [class.member.lookup]/3), and
the same for its nested classes. `outer` holds the scopes its own scope is in, and every class
declared so far, this one complete. Returns the class, and `outer` with the log after them. -/
def resolveClass (fuel : Nat) (outer : State) (d : ClassDef) (p : Pending) : Except Err (ClassDef × State) :=
  match fuel with
  | 0 => .error "classes nested too deeply"
  | fuel + 1 => do
    let scope := outer.enter (.complete d.id)
    let members ← (d.members.zip p.dmis).mapM fun (m, raw) =>
      match raw with
      | none => pure m
      | some (toks, direct) => do
        if toks.isEmpty then fail toks "expected an initializer" else
        let (i, rest) ← initClause scope 1000000 toks
        if !rest.isEmpty then fail rest "expected the end of the default member initializer"
        else pure { m with init := some i, direct := direct, initPoint := scope.len }
    let (methods, scope) ← methodBodies fuel scope d.methods p.bodies
    let (nested, scope) ← resolveNested fuel scope d.nested p.nested
    pure ({ d with members := members, methods := methods, nested := nested }, outer.after scope)

def resolveNested (fuel : Nat) (scope : State) (ns : List (Nat × NestedDef)) (ps : List Pending) :
    Except Err (List (Nat × NestedDef) × State) :=
  match fuel with
  | 0 => .error "classes nested too deeply"
  | fuel + 1 =>
    match ns, ps with
    | [], _ => pure ([], scope)
    | (k, .enm e a) :: rest, ps => do
      let (rest, scope) ← resolveNested fuel scope rest ps
      pure ((k, .enm e a) :: rest, scope)
    | (k, .cls c) :: rest, p :: ps => do
      let (c, scope) ← resolveClass fuel scope c p
      let (rest, scope) ← resolveNested fuel scope rest ps
      pure ((k, .cls c) :: rest, scope)
    | (_, .cls _) :: _, [] => .error "internal: a nested class without its pending parts"

end

/-- What a `}` at namespace scope closes: the braced declaration-seq of a linkage-specification
([dcl.link]/2), or a namespace-body ([namespace.def.general]), entered from the state `outer`. -/
inductive Brace where
  | linkage
  | ns (outer : State)

def Brace.isLinkage : Brace → Bool
  | .linkage => true
  | .ns _ => false

/-- [namespace.std]/1: whether a namespace-definition of the identifier `n` (a token of origin `o`) in the
scope `here` stops as not in the reference yet: one of `std` at global scope, but in the implementation's
headers (component 12; `Formal/Headers.lean`, `stdStop_program`). -/
def stdStop (n : String) (here : Lookup.ScopeId) (o : PP.Origin) : Bool :=
  n == "std" && here == ⟨0⟩ && o != .impl

/-- named-, unnamed- and nested-namespace-definition after `namespace`, up to and including `{`
([namespace.def.general]), `isInline` if `inline` precedes it (or the identifier, after `::`): the state
in the scope of the namespace whose body follows. The identifier is looked up by the searches of the
namespace A in which the definition appears and of every element of A's inline namespace set (/2,
`nominable`): a namespace-definition found makes the definition extend that namespace, whose scope it
enters again, the scopes of the namespaces between it and A included ([basic.scope.namespace]/1: the
target scope is the scope to which the namespace belongs); nothing found introduces the name in A;
anything else is another entity of the name in A ([basic.scope.scope]/6), or not a
namespace-definition (/2). `inline` on an extension requires that the namespace's first definition was
inline (/4). `namespace A::B { }` is `namespace A { namespace B { } }`, `namespace A::inline B { }`
`namespace A { inline namespace B { } }` (/8). An unnamed-namespace-definition is `inline`(opt)
`namespace unique { }`, `using namespace unique;`, `namespace unique { body }` ([namespace.unnamed]/1):
the unnamed namespace of A, whose first definition introduces it with its using-directive. -/
def namespaceDef (st : State) (isInline : Bool) (fuel : Nat) (nested : Bool := false) : P State := fun ts =>
  match fuel with
  | 0 => fail ts "namespaces nested too deeply"
  | fuel + 1 =>
  match ts with
  | { tok := .punct "{", .. } :: r =>
    if nested then fail ts "expected the name of a namespace" else
    let here := st.innermost.id
    match st.namespaces.find? (.unnamed here) with
    | some ns =>
      match st.insertedDirective here ns with
      | some (sc, wasInline) =>
        if isInline && !wasInline then
          fail ts "'inline' on an unnamed-namespace-definition extending the unnamed namespace, which its first definition did not declare inline ([namespace.unnamed]/1, [namespace.def.general]/4)"
        else pure (st.inNamespace sc, r)
      | none => fail ts "internal: an unnamed namespace without its using-directive"
    | none => pure ((st.introduceUnnamed isInline).1, r)
  | { tok := .punct "[", .. } :: { tok := .punct "[", .. } :: _ =>
    fail ts "an attribute-specifier-seq in a namespace-definition is not in the reference yet"
  | { tok := .ident n, origin := o, .. } :: rest => do
    -- [namespace.std]/1: namespace std is the library's; only the implementation's headers define it
    -- (component 12), which their tokens' origin says (`PP.Origin`)
    if stdStop n st.innermost.id o then
      fail ts "a namespace-definition of std is not in the reference yet: std is the library's namespace ([namespace.std]/1)" else
    let here := st.innermost.id
    let f := classify { st := st, lookup := .nominable here } n
    if f.nsAmbiguous then fail ts (f.ambiguityMessage n) else
    let inner ← (match f.kind with
      | .nspace ns sc =>
        -- the key gives the namespace lookup found (MODEL.md 3): its name in the scope that binds it
        if (f.id.bind st.declScope).map (fun p => st.namespaces.find? (.named p n)) != some (some ns) then
          fail ts s!"internal: lookup finds namespace {ns.val} where its key gives another"
        else if isInline && !st.isInlineNs ns then
          fail ts s!"'inline' on a namespace-definition extending the namespace '{n}', which the definition that first declared it did not declare inline ([namespace.def.general]/4)"
        else pure (st.inNamespace sc)
      | .none => do
        let (st', ns) := st.introduceNamespace n isInline
        notUsing st n (.nspace ns ⟨0⟩) ts
        pure st'
      | .nsAlias .. => fail ts s!"'{n}' is declared in this scope as a namespace alias, a different entity ([basic.scope.scope]/6)"
      | _ =>
        if (classify { st := st, lookup := .innermost } n).kind != .none then
          fail ts s!"'{n}' is declared in this scope as other than a namespace, a different entity ([basic.scope.scope]/6)"
        else fail ts s!"the lookup of '{n}' in an inline namespace of the enclosing namespace finds a declaration that is not a namespace-definition ([namespace.def.general]/2)"
      : Except Err State)
    match rest with
    | { tok := .punct "{", .. } :: r => pure (inner, r)
    | { tok := .punct "::", .. } :: r =>
      if isInline && !nested then fail ts "'inline' before a nested-namespace-definition: only an identifier after '::' may be inline ([namespace.def.general]/1, the grammar)" else
      match r with
      | { tok := .keyword "inline", .. } :: r' => namespaceDef inner true fuel true r'
      | _ => namespaceDef inner false fuel true r
    | _ => fail rest "expected '{'"
  | _ => fail ts "expected the name of a namespace"

/-- translation-unit: function definitions and declarations, and variable declarations
([basic.link], [dcl.pre], [dcl.fct.def]), one declaration at a time: each declaration of namespace
scope goes to `emit` as soon as it is parsed, a class once its complete-class contexts are parsed, so
semantic analysis of it can run before the next one is parsed (DESIGN.md, component 3); a
namespace-definition's declarations each so ([namespace.def.general]). `braces` are what the `}`s to
come close, innermost first. Returns what `emit` made and the lookup state at the end, whose log
holds every declaration. -/
def topLevel {σ : Type} (emit : σ → TopDecl → State → Except Err σ) (st : State) (fuel : Nat) (out : σ) (braces : List Brace := []) :
    List Token → Except Err (σ × State)
  | [] => match braces with
    | .linkage :: _ => .error "expected '}' to close the linkage-specification"
    | .ns _ :: _ => .error "expected '}' to close the namespace-body"
    | [] => .ok (out, st)
  | ts =>
    match fuel with
    | 0 => fail ts "translation unit too long"
    | fuel + 1 => do
      let line := lineOf ts
      let inC := braces.any (·.isLinkage)
      -- S92, [dcl.link]/5: the function types of the declarators in a linkage-specification have its language linkage
      let st := { st with cLink := inC }
      -- linkage-specification, [dcl.link]: `extern "C"` before a declaration or a braced group
      let isC (s : Lex.StrLit) : Bool := s.kind == .ordinary && s.units == [67, 0]
      match ts with
      | { tok := .punct "}", .. } :: rest =>
        match braces with
        | .linkage :: bs => topLevel emit st fuel out bs rest
        -- the namespace-body ends: the scopes of the definition's own scope again
        | .ns outer :: bs => topLevel emit (outer.after st) fuel out bs rest
        | [] => fail ts "unexpected '}'"
      -- [using.headers]/3: a header of the library is included outside of any declaration (no diagnostic
      -- is required; the reference gives one): its namespace-definitions are at global scope
      | { tok := .keyword "namespace", origin := .impl, .. } :: _ =>
        if inC || st.innermost.id != ⟨0⟩ then
          fail ts "a header of the standard library is included inside a declaration ([using.headers]/3)"
        else do
          let (inner, ts) ← namespaceDef st false 1000 false ts.tail
          topLevel emit inner fuel out (.ns st :: braces) ts
      | { tok := .keyword "namespace", .. } :: rest =>
        if isNamespaceAlias ts then do
          -- a namespace-alias-definition ([namespace.alias])
          let (st, ts) ← namespaceAlias st rest
          topLevel emit st fuel out braces ts
        else do
          let (inner, ts) ← namespaceDef st false 1000 false rest
          topLevel emit inner fuel out (.ns st :: braces) ts
      -- an inline namespace-definition ([namespace.def.general]/4)
      | { tok := .keyword "inline", .. } :: { tok := .keyword "namespace", .. } :: rest => do
        let (inner, ts) ← namespaceDef st true 1000 false rest
        topLevel emit inner fuel out (.ns st :: braces) ts
      -- a using-directive at namespace scope ([namespace.udir]/2)
      | { tok := .keyword "using", .. } :: { tok := .keyword "namespace", .. } :: rest => do
        let (st, ts) ← usingDirective st rest
        topLevel emit st fuel out braces ts
      | { tok := .keyword "extern", .. } :: { tok := .string s, .. } :: { tok := .punct "{", .. } :: rest =>
        if isC s then topLevel emit st fuel out (.linkage :: braces) rest
        else fail ts "a language linkage other than \"C\" is not in the reference yet"
      | { tok := .keyword "extern", .. } :: { tok := .string s, .. } :: rest =>
        if !isC s then fail ts "a language linkage other than \"C\" is not in the reference yet" else do
        let st := { st with cLink := true }
        -- [dcl.spec.general]/1, [dcl.inline]/1: `inline` (and `constexpr`) among the decl-specifiers
        let rest := specsFirst rest
        let (cx, inl, rest) ← leadingSpecs (startsType st) rest
        -- [dcl.link]/8: a declaration directly contained in a linkage-specification has no
        -- storage-class-specifier
        if (takeStatic rest).isSome then fail rest "a declaration directly contained in a linkage-specification has a storage-class-specifier ([dcl.link]/8)" else do
        let ((c, b), ts) ← declSpecs st rest [] false
        let ((n, dc, t, _), ts) ← declarator st c b ts
        notTypedef st n ts
        -- [dcl.link]/8: a variable so declared is treated as if declared `extern`, which the subset does not model
        if !isPunct "(" ts then fail ts "a variable declaration directly contained in a linkage-specification is not in the reference yet" else
        let (_, ts) ← expect "(" ts
        let ((ps, st, psc), ts) ← paramClause st true ts
        funTail ts
        let prior := priorRef st n
        let (st, id) := declareId st n .nonType
        -- S86: a deleted definition ([dcl.fct.def.delete]/1)
        if let some rest ← freeSpecialBody ts then
          let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := some [], cLinkage := true, id := some id,
                              prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id, inline := inl, constexpr := cx, deleted := true, deleteText := deleteText (ts.drop 2) }
          topLevel emit st fuel (← emit out (.func f) st) braces rest
        else
        if isPunct "{" ts then do
          -- [dcl.link]/2: the declaration of a linkage-specification is a function definition too
          let (body, inner, ts) ← block (bodyScope st psc) depthLimit [] (ts.drop 1)
          let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := some body, cLinkage := true, id := some id,
                              prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id, inline := inl, constexpr := cx }
          topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
        else do
        let (_, ts) ← expect ";" ts
        let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := none, cLinkage := true, id := some id, prior := prior,
                            ns := nsOf st.innermostNs, nsScope := st.innermostNs.id, inline := inl, constexpr := cx }
        topLevel emit st fuel (← emit out (.func f) st) braces ts
      -- empty-declaration, [dcl.pre]
      | { tok := .punct ";", .. } :: rest => topLevel emit st fuel out braces rest
      -- [class.union.anon]/2: an anonymous union in a namespace with external linkage uses `static`, not
      -- `extern`; `extern` elsewhere is not in the reference yet
      | { tok := .keyword "extern", .. } :: rest@({ tok := .keyword "union", .. } :: { tok := .punct "{", .. } :: _) =>
        if st.internalNs st.innermost.id then fail ts "'extern' is not in the reference yet" else do
        let ((d, _, _, _), ts') ← classSpec st none 1000000 rest
        if isPunct ";" ts' && d.name == "" then
          fail ts' "an anonymous union at namespace scope must be static, not extern ([class.union.anon]/2)"
        else fail ts "'extern' is not in the reference yet"
      | _ =>
      -- S77: an attribute-specifier-seq of alignment-specifiers at the start of the declaration: of a simple-declaration, it
      -- appertains to each entity its init-declarators declare ([dcl.pre]/1, /4); before an attribute-declaration's `;`, a
      -- namespace-definition, a using-directive or a linkage-specification it appertains to no variable or class
      let (lead, ts) ← alignsAt st ts
      if !lead.isEmpty && (isPunct ";" ts || isPunct "}" ts || isKw "namespace" ts || isKw "extern" ts ||
          (isKw "inline" ts && isKw "namespace" (ts.drop 1)) || (isKw "using" ts && isKw "namespace" (ts.drop 1))) then
        fail ts leadOther else
      -- [dcl.stc]/4: `static` among the leading decl-specifiers of a declaration of a variable, a function
      -- or an anonymous union; before anything that starts no type it stays and stops
      let qualified : List Token → Bool
        | { tok := .ident _, .. } :: { tok := .punct "::", .. } :: _ | { tok := .punct "::", .. } :: _ => true
        | _ => false
      -- [dcl.spec.general]/1: `static`, `constexpr` and `inline` after a type name or a class-specifier
      let ts := specsFirst ts
      -- [dcl.constexpr]/2: `consteval` (S51)
      immediateCheck ts
      -- [dcl.constexpr]/1, [dcl.inline]/1: `constexpr` and `inline` among the leading decl-specifiers of a
      -- declaration of a variable or a function
      let (cx, inl, ts) ← leadingSpecs (fun ts' => startsType st ts' || qualified ts') ts
      let (stat, ts) ← (match takeStatic ts with
        | some ts' => do
          staticChecks ts'
          -- a type, or the qualified declarator-id of a constructor or destructor defined outside its class
          pure (if startsType st ts' || qualified ts' then (true, ts') else (false, ts))
        | none => pure (false, ts) : Except Err (Bool × List Token))
      -- a static_assert-declaration ([dcl.pre]/1)
      if isKw "static_assert" ts then do
        leadNone lead ts leadOther
        let (a, ts) ← staticAssertDecl st (lineOf ts) (ts.drop 1)
        topLevel emit st fuel (← emit out (.staticAssert a) st) braces ts
      else
      match laterDeclaration ts with
      | some what => fail ts s!"{what} is not in the reference yet"
      | none =>
      if isKw "using" ts && isKw "enum" (ts.drop 1) then do
        -- a using-enum-declaration ([enum.udecl], [dcl.pre]/1)
        let line := lineOf ts
        leadNone lead ts leadOther
        let ((us, st), ts) ← usingEnumDeclaration st (ts.drop 2)
        let out ← us.foldlM (fun out u => emit out (.usingD line u) st) out
        topLevel emit st fuel out braces ts
      else
      if isUsingDeclaration ts then do
        -- a using-declaration ([namespace.udecl])
        let line := lineOf ts
        leadNone lead ts leadOther
        let ((us, st), ts) ← usingDeclaration st (ts.drop 1)
        let out ← us.foldlM (fun out u => emit out (.usingD line u) st) out
        topLevel emit st fuel out braces ts
      else
      -- [dcl.typedef]/4: a typedef declaration whose decl-specifier-seq defines a class or an enumeration; a
      -- `const` before the specifier (`lc`, [dcl.spec.general]/1)
      let (td, lc, ts) := leading (typedefFirst ts)
      if !td && (isKw "typedef" ts || isKw "using" ts) then do
        -- a type alias ([dcl.typedef])
        leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1, /2)")
        let (ns, ts) ← aliasDecl st 100000 false ts
        topLevel emit (declareAll st (aliasNames ns)) fuel out braces ts
      else if startsClassDef ts || (td && startsUnnamedBase ts) then
        if isClassFwd ts then do
          if stat then fail ts staticNoDeclarator else
          if cx || inl then fail ts (if cx then constexprNotVariable else inlineNotVariable) else
          leadNone lead ts leadNoDeclarator
          let ((((_, id), al), st), ts) ← classFwd st ts
          -- S77: one with alignment-specifiers is in the tree, for [dcl.align]/6
          if al.isEmpty then topLevel emit st fuel out braces ts
          else topLevel emit st fuel (← emit out (.classFwd line id al) st) braces ts
        else do
          let ((d, st, base, p), ts) ← classSpec st none 1000000 ts
          let (d, resolved) ← resolveClass depthLimit base d p
          let st := st.after resolved
          let (c, ts) ← trailingConst lc ts
          definedSpecChecks cx inl (d.isUnion && d.name == "") td ts
          if td || isKw "typedef" ts then do
            leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
            let ((ns, link), ts) ← typedefDefinition st false td c (.classT d.id) (d.name == "") ts
            let st := declareAll st (aliasNames ns)
            topLevel emit st fuel (← emit out (.classD line { d with linkName := link }) st) braces ts
          else
          -- [dcl.type.cv]/1: `const` needs a declarator
          if c && isPunct ";" ts then fail ts cvNoDeclarator else
          if isPunct ";" ts && !lead.isEmpty then fail ts leadNoDeclarator else
          -- [dcl.pre]/6: a declaration without declarators introduces a name; [class.union.anon]/2:
          -- an anonymous union in a namespace with external linkage is static
          if isPunct ";" ts && d.name == "" then
            -- [class.union.anon]/2: static in a namespace with external linkage; one of a namespace
            -- with internal linkage ([basic.link]/4) need not be. It is a namespace-scope anonymous
            -- union variable, its members' names bound in the namespace scope (/1)
            if d.isUnion && (stat || st.internalNs st.innermost.id) then do
              let (v, st) ← anonUnionVar st d stat ts
              topLevel emit st fuel (← emit (← emit out (.classD line d) st) (.vars line [v]) st) braces (ts.drop 1)
            else if d.isUnion then fail ts "an anonymous union at namespace scope must be static"
            else if stat then fail ts staticNoDeclarator
            else fail ts "a declaration of an unnamed class that declares nothing"
          else if isPunct ";" ts then
            if stat then fail ts staticNoDeclarator else
            topLevel emit st fuel (← emit out (.classD line d) st) braces (ts.drop 1)
          else do
            let ((ds, st), ts) ← initDeclarators st depthLimit c (.classT d.id) none [] ts
            let ds := ds.map (withAligns lead ∘ withSpecs stat cx inl)
            topLevel emit st fuel (← emit (← emit out (.classD line d) st) (.vars line ds) st) braces ts
      else if startsEnumDef ts then do
        let ((d, st), ts) ← enumSpec st none ts
        (enumNames.enumeratorNames d).forM fun (n, _) => notTypedef st n ts
        let (c, ts) ← trailingConst lc ts
        definedSpecChecks cx inl false td ts
        if td || isKw "typedef" ts then do
          leadNone lead ts (alignNotHere "a typedef-name ([dcl.typedef]/1)")
          let (d, st) := declareEnumerators st d
          let ((ns, link), ts) ← typedefDefinition st false td c (.enumT d.id) (d.name == "") ts
          let st := declareAll st (aliasNames ns)
          topLevel emit st fuel (← emit out (.enumD line { d with linkName := link.map (·.1) }) st) braces ts
        else
        -- [dcl.type.cv]/1: `const` needs a declarator
        if c && isPunct ";" ts then fail ts cvNoDeclarator else
        if isPunct ";" ts && !lead.isEmpty then fail ts leadNoDeclarator else
        if isPunct ";" ts && (enumNames d).isEmpty then fail ts "a declaration that declares nothing" else   -- [dcl.pre]/6
        if isPunct ";" ts && stat then fail ts staticNoDeclarator else
        let (d, st) := declareEnumerators st d
        if isPunct ";" ts then topLevel emit st fuel (← emit out (.enumD line d) st) braces (ts.drop 1)
        else do
          let ((ds, st), ts) ← initDeclarators st depthLimit c (.enumT d.id) none [] ts
          let ds := ds.map (withAligns lead ∘ withSpecs stat cx inl)
          topLevel emit st fuel (← emit (← emit out (.enumD line d) st) (.vars line ds) st) braces ts
      else
      -- the declarator-id of a constructor or destructor defined outside its class: a
      -- nested-name-specifier and the class's injected-class-name ([class.mfct]/2, [class.qual]/2)
      let special : Option (Lookup.ClassId × String × Bool × List Token) := match nestedName { st with any := true } ts with
        | .ok (some (.ty (.classT id), rest)) => match rest with
          | { tok := .ident m, .. } :: { tok := .punct "(", .. } :: r =>
            if (classify { st := st, lookup := .own id } m).injected then some (id, m, false, r) else none
          | { tok := .punct "~", .. } :: { tok := .ident m, .. } :: { tok := .punct "(", .. } :: { tok := .punct ")", .. } :: r =>
            if (classify { st := st, lookup := .own id } m).injected then some (id, m, true, r) else none
          | _ => none
        | _ => none
      -- [expr.prim.id.qual]/3: a declaration with a declarative nested-name-specifier inhabits a scope
      -- that contains the entity it redeclares: the namespace of a class's members
      let notEnclosing (id : Lookup.ClassId) : Bool := match st.classNsScope 1000 id with
        | some sc => !st.encloses sc
        | none => false
      let enclosingMsg := "the member is redeclared in a scope that does not contain it ([expr.prim.id.qual]/3)"
      if (match special with | some (id, _, _, _) => notEnclosing id | none => false) then fail ts enclosingMsg else
      if special.isSome && stat then fail ts staticMemberOutside else
      if special.isSome && !lead.isEmpty then fail ts (alignNotHere "a function") else
      match special with
      | some (id, n, true, ts) => do
        -- a destructor defined outside its class ([class.mfct]/2)
        let ctn := st.inClass id
        -- S86: explicitly defaulted ([dcl.fct.def.default]/1) or deleted ([dcl.fct.def.delete]/1) here, a definition without a
        -- compound-statement, so without a block scope
        match ← specialBody ts with
        | some ((dft, del), ts) =>
          let f : FunDef := { line := line, ret := .basic .void, name := "~" ++ n, params := [],
                              body := some [], member := some id, dtor := true, constexpr := cx, defaulted := dft, deleted := del }
          topLevel emit (st.after ctn) fuel (← emit out (.func f) (st.after ctn)) braces ts
        | none =>
        if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
        let (_, ts) ← expect "{" ts
        let (body, inner, ts) ← block (ctn.enter .block) depthLimit [] ts
        let f : FunDef := { line := line, ret := .basic .void, name := "~" ++ n, params := [],
                            body := some body, member := some id, dtor := true, constexpr := cx }
        topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
      | some (id, n, false, ts) => do
        -- a constructor defined outside its class ([class.mfct]/2), without a return type
        let ctn := st.inClass id
        let ((ps, ctn, psc), ts) ← paramClause ctn false ts
        -- S86: explicitly defaulted or deleted here
        match ← specialBody ts with
        | some ((dft, del), ts) =>
          let f : FunDef := { line := line, ret := .basic .void, name := n, params := ps, body := some [],
                              member := some id, ctor := true, constexpr := cx, defaulted := dft, deleted := del }
          topLevel emit (st.after ctn) fuel (← emit out (.func f) (st.after ctn)) braces ts
        | none =>
        if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
        let (_, rest) ← ctorTokens 100000 [] ts
        let ((inits, body), inner) ← ctorBody (ctn.reenter psc) depthLimit ts rest.length
        let ts := rest
        let f : FunDef := { line := line, ret := .basic .void, name := n, params := ps, body := some body,
                            member := some id, ctor := true, memInits := inits, constexpr := cx }
        topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
      | none => do
      -- names in the decl-specifier-seq and the declarator before the declarator-id have their
      -- access checked as part of the declaration of the entity, a member if the declarator-id
      -- is qualified ([class.access.general]/5): they are parsed first without access checks
      let ((c, b), ts1) ← declSpecs { st with any := true } ts [] false
      let ((qc, qt), qts) := ptrOps { st with any := true } ts1 c b
      -- a declarator-id `C::name` declares a member of class C outside its class
      let qual : Option (Lookup.ClassId × List Token) := match nestedName { st with any := true } qts with
        | .ok (some (.ty (.classT id), rest)) => some (id, rest)
        | _ => none
      -- a declarator-id `N::name` redeclares a member of namespace N outside it ([dcl.meaning.general]/3)
      let qualNs : Option (Lookup.Scope × List Token) := match nestedName { st with any := true } qts with
        | .ok (some (.ns sc, rest)) => some (sc, rest)
        | _ => none
      if (match qual with | some (id, _) => notEnclosing id | none => false) then fail qts enclosingMsg else
      match qualNs with
      | some (sc, { tok := .ident m, .. } :: rest) =>
        if !st.encloses sc.id then fail qts "the declaration is in a scope that does not contain the namespace its qualified name nominates ([expr.prim.id.qual]/3)" else
        -- [dcl.meaning.general]/3: the terminal name is not looked up; the declarator corresponds to
        -- declarations nominable in the namespace, of its scope or of an element of its inline
        -- namespace set ([basic.scope.scope]/7), among which semantic analysis finds the function by
        -- its key
        let prior := classify { st := st, lookup := .nominable sc.id } m
        -- [I] the target scope, for the scope chain: that of the first nominable declaration found
        let tsc := ((prior.id.bind st.declScope).bind fun t => (st.nsScopes 1000 t).head?).getD sc
        if isPunct "(" rest then do
          leadNone lead ts (alignNotHere "a function")
          -- [basic.scope.namespace]/1: after the declarator-id, in the scope of the target namespace
          -- and of those enclosing it
          let nst := st.inNamespace tsc.id
          let ((ps, nst, psc), ts) ← paramClause nst true (rest.drop 1)
          funTail ts
          if isPunct ";" ts then fail ts "a redeclaration by a qualified name that is not a definition is not in the reference yet" else
          -- S86: a deleted definition ([dcl.fct.def.delete]/1), which redeclares the function (/4 in semantic analysis)
          if let some rest ← freeSpecialBody ts then
            let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := m, params := ps, body := some [], cLinkage := inC,
                                prior := refOf prior, ns := nsOf sc, nsScope := sc.id, qualified := true, static := stat,
                                inline := inl, constexpr := cx, deleted := true, deleteText := deleteText (ts.drop 2) }
            topLevel emit (st.after nst) fuel (← emit out (.func f) (st.after nst)) braces rest
          else
          let (_, ts) ← expect "{" ts
          let (body, inner, ts) ← block (bodyScope nst psc) depthLimit [] ts
          let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := m, params := ps, body := some body, cLinkage := inC,
                              prior := refOf prior, ns := nsOf sc, nsScope := sc.id, qualified := true, static := stat,
                              inline := inl, constexpr := cx }
          topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
        else
          -- a variable of the subset's namespace scope is declared by its definition (an extern
          -- declaration is not in the reference yet), so a definition by a qualified name redeclares
          -- no variable that is not defined
          fail rest s!"the definition of '{m}' by a qualified name redeclares no declaration of a variable that is not a definition in the namespace ([dcl.meaning.general]/3, [basic.def.odr]/1)"
      | some (_, rest) => fail rest "expected the name of a member of the namespace"
      | none =>
      let atn := match qual with
        | some (id, _) => st.accessOf id
        | none => st
      let ((c2, b2), ts2) ← declSpecs atn ts [] false
      let (_, qts2) := ptrOps atn ts2 c2 b2
      if qts2.length != qts.length then fail qts "a private or protected member is named here" else
      if qual.isSome && stat then fail ts staticMemberOutside else
      match qual with
      | some (id, { tok := .ident m, .. } :: rest) =>
        let ctn := st.inClass id
        if isPunct "(" rest then do
          leadNone lead ts (alignNotHere "a function")
          -- the definition of a member function ([class.mfct]/2); after the declarator-id the
          -- names of the class scope are found ([basic.scope.class]/1)
          let ((ps, ctn, psc), ts) ← paramClause ctn false (rest.drop 1)
          let (cq, rq, ts) ← cvQualifiers ts
          -- [class.mem.general]/9: a redeclaration outside the class is a definition
          if isPunct ";" ts then fail ts "a member function is redeclared outside its class only by its definition" else
          -- S86: explicitly defaulted or deleted here
          match ← specialBody ts with
          | some ((dft, del), ts) =>
            let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := m, params := ps, body := some [],
                                member := some id, const := cq, refQual := rq, inline := inl, constexpr := cx, defaulted := dft, deleted := del }
            topLevel emit (st.after ctn) fuel (← emit out (.func f) (st.after ctn)) braces ts
          | none =>
          if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
          let (_, ts) ← expect "{" ts
          let (body, inner, ts) ← block (bodyScope ctn psc) depthLimit [] ts
          let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := m, params := ps, body := some body,
                              member := some id, const := cq, refQual := rq, inline := inl, constexpr := cx }
          topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
        else do
          -- `T C::name` not followed by `(`: the definition of a static data member at namespace
          -- scope; its initializer is in the scope of the class ([class.static.data]/3); S77: the alignment-specifiers after its
          -- declarator-id ([dcl.meaning.general]/1)
          let (al, rest) ← alignsAt st rest
          let (qt, rest) ← arraySuffix qc qt rest
          if isKw "alignas" rest then fail rest (alignNotHere "the array type of an array declarator ([dcl.array]/3)") else
          let qc := match qt with | .array .. => false | _ => qc
          let ((ds, inner), ts) ← initDeclarators ctn depthLimit qc qt (some ((m, qc, qt, false), [])) [] rest
          match ds with
          -- it declares the member again, which it does not conflict with ([class.static.data]/3)
          | [d] => topLevel emit (st.after inner) fuel (← emit out (.vars line [withAligns lead (withSpecs false cx inl { d with member := some id, prior := {}, aligns := al })]) (st.after inner)) braces ts
          | _ => fail ts "a definition of a static data member with other declarators is not in the reference yet"
      | some (id, { tok := .keyword "operator", .. } :: { tok := .punct "=", .. } :: { tok := .punct "(", .. } :: rest) => do
        leadNone lead ts (alignNotHere "a function")
        let ctn := st.inClass id
        let ((ps, ctn, psc), ts) ← paramClause ctn false rest
        let (cq, rq, ts) ← cvQualifiers ts
        if isPunct ";" ts then fail ts "a member function is redeclared outside its class only by its definition" else
        -- S86: explicitly defaulted or deleted here
        match ← specialBody ts with
        | some ((dft, del), ts) =>
          let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := "operator=", params := ps, body := some [],
                              member := some id, const := cq, refQual := rq, inline := inl, constexpr := cx, defaulted := dft, deleted := del }
          topLevel emit (st.after ctn) fuel (← emit out (.func f) (st.after ctn)) braces ts
        | none =>
        if isKw "try" ts then fail ts "a function-try-block is not in the reference yet" else
        let (_, ts) ← expect "{" ts
        let (body, inner, ts) ← block (bodyScope ctn psc) depthLimit [] ts
        let f : FunDef := { line := line, ret := qt, retConst := topConst qc qt, name := "operator=", params := ps, body := some body,
                            member := some id, const := cq, refQual := rq, inline := inl, constexpr := cx }
        topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
      | some (_, rest) =>
        if isKw "operator" rest then
          fail rest "an operator function other than the assignment operator, or a conversion function, is not in the reference yet"
        else fail rest "expected the name of a member"
      | none =>
      let (((n, dc, t, unknown), al), ts) ← declaratorA st c b true ts1
      -- [dcl.ambig.res]/1: a parenthesized list that cannot be a parameter-declaration-clause
      -- is an initializer
      let function := isPunct "(" ts && (couldBeParams st (ts.drop 1))
      if isPunct "(" ts && unknown then fail ts "a function cannot return an array"   -- [dcl.fct]
      else if function then do
        leadNone (lead ++ al) ts (alignNotHere "a function")
        -- [basic.start.main]/3: a program that declares main constexpr is ill-formed
        if cx && n == "main" && (nsOf st.innermostNs).isNone then fail ts "'main' is declared constexpr ([basic.start.main]/3)" else
        notTypedef st n ts
        let ((ps, st, psc), ts) ← paramClause st true (ts.drop 1)
        -- S62: `noexcept` of the implementation's <new> (`implNoexcept`)
        let (nx, ts) := implNoexcept ts
        funTail ts
        -- [basic.start.main]/3: a program that defines main as deleted is ill-formed (S86)
        if n == "main" && (nsOf st.innermostNs).isNone && isPunct "=" ts && isKw "delete" (ts.drop 1) then
          fail ts "'main' is defined as deleted ([basic.start.main]/3)" else
        -- [basic.scope.pdecl]/1: the function's name is declared after its declarator
        let prior := priorRef st n
        let (st, id) := declareId st n .nonType
        -- S86: a deleted definition ([dcl.fct.def.delete]/1)
        if let some rest ← freeSpecialBody ts then
          let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := some [],
                              cLinkage := inC, id := some id, prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id,
                              static := stat, inline := inl, constexpr := cx, noexcept := nx, deleted := true, deleteText := deleteText (ts.drop 2) }
          topLevel emit st fuel (← emit out (.func f) st) braces rest
        else
        if isPunct ";" ts then
          let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := none,
                              cLinkage := inC, id := some id, prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id,
                              static := stat, inline := inl, constexpr := cx, noexcept := nx }
          topLevel emit st fuel (← emit out (.func f) st) braces (ts.drop 1)
        else do
          let (_, ts) ← expect "{" ts
          -- the body is in the function parameter scope
          let (body, inner, ts) ← block (bodyScope st psc) depthLimit [] ts
          let f : FunDef := { line := line, ret := t, retConst := topConst dc t, name := n, params := ps, body := some body,
                              cLinkage := inC, id := some id, prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id,
                              static := stat, inline := inl, constexpr := cx, noexcept := nx }
          topLevel emit (st.after inner) fuel (← emit out (.func f) (st.after inner)) braces ts
      else if let .func r fps cl := t then do
        -- S93, [dcl.fct]/19: "A typedef of function type may be used to declare a function but shall not be used to define a
        -- function" (`F f;` with `typedef int F(int);`: a function declaration, its parameters unnamed, no function parameter
        -- scope, [basic.scope.param]/1, since no parameter-declaration-clause is written)
        leadNone (lead ++ al) ts (alignNotHere "a function")
        if isPunct "{" ts then fail ts fnTypedefDefinition else
        if isPunct "=" ts || isPunct "(" ts then fail ts fnTypedefInit else
        if cl != inC then fail ts fnTypedefLinkage else
        if cx && n == "main" && (nsOf st.innermostNs).isNone then fail ts "'main' is declared constexpr ([basic.start.main]/3)" else
        notTypedef st n ts
        if isPunct "," ts then fail ts "a declaration of a function through a typedef-name with other declarators is not in the reference yet" else
        let (_, ts) ← expect ";" ts
        let prior := priorRef st n
        let (st, id) := declareId st n .nonType
        let f : FunDef := { line := line, ret := r, name := n, params := fps.map fun p => { name := "", const := false, ty := p }, body := none,
                            cLinkage := inC, id := some id, prior := prior, ns := nsOf st.innermostNs, nsScope := st.innermostNs.id,
                            static := stat, inline := inl, constexpr := cx }
        topLevel emit st fuel (← emit out (.func f) st) braces ts
      else do
        let ((ds, st), ts) ← initDeclarators st depthLimit c b (some ((n, dc, t, unknown), al)) [] ts
        topLevel emit st fuel (← emit out (.vars line (ds.map (withAligns lead ∘ withSpecs stat cx inl))) st) braces ts

def translationUnit (ts : List Token) : Except Err (List TopDecl) :=
  (topLevel (fun acc d _ => pure (d :: acc)) {} (ts.length + 1) [] [] ts).map (·.1.reverse)

end Cxx.Parse
