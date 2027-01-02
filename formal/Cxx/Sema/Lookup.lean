import Cxx.Sema.Access
import Cxx.Sema.Events
import Cxx.Query
/-! Semantic analysis's declarations and its name lookup ([basic.lookup], [basic.lookup.unqual],
[basic.lookup.qual], [class.member.lookup] for non-virtual inheritance, [basic.scope.hiding]).

The declarations are events of the log (MODEL.md 2.1; DESIGN.md, "Translation state and
visibility"), whose types `schema/events.schema` generates (`Events.lean`): the parser appends
one at each point of declaration ([basic.scope.pdecl]): a declaration in a namespace, block or
enumeration scope (`declare`), a member (`declareMember`), a class (`declareClass`), the start of
its definition (`beginDefinition`) and its completion (`complete`); a scope is an event too, so a
declaration names the scope it binds its name in. The log only grows. A state is the log up to a
point, with the context there (MODEL.md 2.3): the chain of scopes, innermost first, and the access
context. So a declaration precedes a point exactly when it is in the log of the state there
([basic.lookup.general]/2), and a scope that has ended keeps its declarations in the log but is no
longer on the chain. A class scope binds no names: its names are the members of its class, so a
search in it from a point in the member-specification finds the members declared before that
point, and from a complete-class context, parsed once the class is complete, every member
([class.member.lookup]/3).

Every question the parser asks about a name is answered by `classify` (DESIGN.md, component 3), a
query (`Cxx/Query.lean`) that reads the log only through `Read`s: what it read, `classifyTraced`
records, and an event that answers none of those reads leaves its answer unchanged (MODEL.md 5,
tracked reuse; `Formal/Lookup.lean` proves it of `classify`). `Memo.valid` says when a remembered
answer may be reused. Mirrored by `src/lang/lookup.h`. -/
namespace Cxx.Lookup
open Cxx.Query (Query ask)

/-- A scope on the chain: the scope its event opened, with that event's region and guard. -/
structure Scope where
  id : ScopeId
  region : Region
  guard : Bool := false
  deriving DecidableEq, Repr

abbrev Log := List (EventId × Event)

/-- The declarations before a point and the context there: the log, latest first, each event with
its ID; the scope chain, innermost first, the last the namespace scope (the log's first event);
and the access context (MODEL.md 2.3, α): the classes of which the point occurs in a direct member
([class.access.base]/5), or `any` in a declaration whose access is checked again once the entity
it declares is known ([class.access.general]/5). -/
structure State where
  log : Log := [(⟨0⟩, .scope .ns false)]
  scopes : List Scope := [{ id := ⟨0⟩, region := .ns }]
  access : List ClassId := []
  any : Bool := false
  /-- The tables of classes and enumerations, entities whose IDs the parser decides from their keys
  before it stores them (MODEL.md 3, E1; `declareClassKey`, `declareEnumKey`). They grow with the
  log, and a scope that ends keeps what they gained (`after`). -/
  classes : Classes := #[]
  enums : Enums := #[]
  /-- The table of named namespaces, whose IDs the parser decides from their keys likewise
  (`introduceNamespace`, [namespace.def.general]/2). -/
  namespaces : Namespaces := #[]
  /-- The declarations of the members of anonymous unions, by their events ([class.union.anon]/1: their
  names are bound in the scope the union declaration inhabits): a class or an enumeration of the name of
  one corresponds to it and potentially conflicts with it ([basic.scope.scope]/4: "non-static data member
  other than of an anonymous union", /6). The log records them as declarations of non-types only. -/
  anonMembers : List EventId := []
  /-- The declarations of member functions, by their events: [namespace.udecl]/8 for a member function is
  semantic analysis's, after /11's hiding, which needs the functions' signatures (S32); the parser checks
  it for every other declaration a using-declarator names. The log records member functions as
  declarations of non-types only. -/
  memberFns : List EventId := []
  /-- S92: the tokens being parsed are in a linkage-specification of C language linkage ([dcl.link]/5: "the specified language
  linkage applies to the function types of all function declarators"): the function types the parser forms have C
  language linkage (`Ty.func`'s last field, [dcl.link]/1). Not part of the log. -/
  cLink : Bool := false

/-- The number of events in the log: the next event's ID. -/
def State.len (st : State) : Nat :=
  match st.log with
  | (i, _) :: _ => i.val + 1
  | [] => 0

/-- Appends an event. -/
def State.add (st : State) (e : Event) : State := { st with log := (⟨st.len⟩, e) :: st.log }

/-- The answer to a read: the events of the log that answer it, latest first (MODEL.md 5). -/
def answer (log : Log) (r : Read) : Log := log.filter fun p => r.matches p.2

def State.answer (st : State) (r : Read) : Log := Lookup.answer st.log r

abbrev Q := Query Read Log

/-! ### What is known of classes -/

/-- A member of a class ([class.mem.general]/3): its name, what it is, its declared access, and its
declaration; or, with `using`, a declaration a member using-declarator of the class names
([namespace.udecl]/3), which a search in the class's scope replaces it by ([basic.lookup.general]/3):
that declaration, a member of a base class or an enumerator, with the access of the using-declarator's
member-declaration ([namespace.udecl]/16), which access control applies to ([class.access.general]/4). -/
structure Member where
  name : String
  kind : Kind
  access : Access
  id : EventId
  viaUsing : Bool := false

/-- What the log says of a class: its name, the class-key `union` ([dcl.type.elab]/7), `final`
([class.pre]/1), its direct base classes in the order of their base-specifiers, each with the access
of its base-specifier ([class.derived.general]/1, [class.access.base]/2), the class it is a member of ([class.nest]),
whether its definition has begun, which declares its injected-class-name ([class.pre]/2), that
event, and `head`, the classes of which a point at its class-head occurs in a direct member
([class.access.base]/5): in its scope `R` occurs in a direct member of it and of those. -/
structure ClassRec where
  id : ClassId
  name : String
  isUnion : Bool := false
  final : Bool := false
  bases : List (ClassId × Access) := []
  /-- The indices of the base-specifiers that contain `virtual` ([class.mi]/4). -/
  virtualBases : List Nat := []
  outer : Option ClassId := none
  injected : Bool := false
  head : List ClassId := []
  defn : Option EventId := none

/-- The record of class `c` from the events that answer `.cls c`, latest first: its declaration and
the start of its latest definition. -/
def ClassRec.ofEvents (c : ClassId) (evs : Log) : Option ClassRec :=
  let decl := evs.findSome? fun p => match p.2 with
    | .classDecl _ n u o => some (n, u, o)
    | _ => none
  decl.map fun (n, u, o) =>
    let r : ClassRec := { id := c, name := n, isUnion := u, outer := o }
    match evs.findSome? (fun p => match p.2 with
      | .define _ b a v f h => some (p.1, b, a, v, f, h)
      | _ => none) with
    | some (i, b, a, v, f, h) =>
      { r with bases := b.zip a, virtualBases := v, final := f, injected := true, head := h, defn := some i }
    | none => r

/-- The members of a list after the first of those that come through a using-declarator, each declaration
once: a later one naming a declaration an earlier one names is left out. -/
def onceEach (seen : List EventId) : List Member → List Member
  | [] => []
  | m :: ms =>
    if m.viaUsing && seen.contains m.id then onceEach seen ms
    else m :: onceEach (if m.viaUsing then m.id :: seen else seen) ms

/-- The members of the events that answer `.member c n`, latest first: its members of the name, and
for each member using-declarator binding it, the declaration it names, by which a single search replaces
it ([basic.lookup.general]/3), each declaration once (`onceEach`; the result of a search is a set of
declarations). A class never names its own member by a using-declarator (/3: a member of a base class
or an enumerator), and two of its using-declarators name one declaration only if /11 hides it from both
(a base member function corresponding to one of the class, [namespace.udecl]/8, S32); the latest is
kept, with its access, which nothing asks of a hidden function. -/
def membersOf (evs : Log) : List Member :=
  onceEach [] (evs.filterMap fun p => match p.2 with
    | .member _ a n k => some { name := n, kind := k, access := a, id := p.1 }
    | .memberUsing _ a n k t => some { name := n, kind := k, access := a, id := t, viaUsing := true }
    | _ => none)

/-- The members `ms` of a name in one class scope after [basic.lookup.general]/4: "any declarations of
classes or enumerations are discarded if any other declarations are found", so a class or an enumeration
is hidden by a data member, a member function or an enumerator of its name in its scope (the note: "a
type (but not a type alias or template) is therefore hidden by any other entity in its scope"). [I] As
`declOf` does, every type is discarded, a type alias too, which differs only in programs that are
ill-formed (a type alias and a declaration of another kind of its name in one scope potentially
conflict, [basic.scope.scope]/4, /6). Latest first. Before S31 the lookup set was the members of the
latest one's kind, the same while a class scope never holds a type and a non-type of one name. -/
def keptMembers (ms : List Member) : List Member :=
  if ms.any (!·.kind.isType) then ms.filter (!·.kind.isType) else ms

/-- The member found among the events that answer `.member c n`: the latest of the lookup set
(`keptMembers`, [basic.lookup.general]/4), the latest member unless a class or an enumeration is
declared after a declaration of another kind of its name. -/
def memberOf (evs : Log) : Option Member := (keptMembers (membersOf evs)).head?

/-- The lookup set of a name in a class's own scope ([class.member.lookup]/3, [basic.lookup.general]/3,
/4): its members of that name after the replacement of member using-declarators (`membersOf`), the
classes and enumerations among them discarded if any other is found (`keptMembers`), latest first. More
than one only for overloaded member functions ([over.load]). -/
def memberSet (ms : List Member) : List EventId := (keptMembers ms).map (·.id)

/-- Where a lookup set's declarations were found ([class.member.lookup]/2: "the subobjects where
declarations of these members were found (possibly via using-declarations)"), as access control needs
it ([class.access.general]/4: applied to the using-declarator, not to the declarations that replace
it): the class in whose scope they were found, and the declarations of the set that a using-declarator
of that class names, each with the access of that using-declarator; every other one is a member of
that class, with its own declared access. -/
abbrev Home := ClassId × List (EventId × Access)

/-- The home of the members `ms` of the name in class `x`, the lookup set's declarations (`keptMembers`):
those a using-declarator gives with its access. -/
def homeOf (x : ClassId) (ms : List Member) : Home :=
  (x, (keptMembers ms).filterMap fun m => if m.viaUsing then some (m.id, m.access) else none)

/-- The members of the events that answer `.member c n` that a search considers: all, or with `typeOnly`
only those of types ([basic.lookup.general]/4: "if a lookup is type-only, only declarations of types ...
are considered"; [basic.lookup.elab]/1, /2, [basic.lookup.qual.general]/1), before the discarding. -/
def wantedMembers (evs : Log) (typeOnly : Bool) : List Member :=
  if typeOnly then (membersOf evs).filter (·.kind.isType) else membersOf evs

def readCls (c : ClassId) : Q (Option ClassRec) := do pure (ClassRec.ofEvents c (← ask (.cls c)))

/-- The member `n` declared in class `x` itself that a search finds (`memberOf`); with `typeOnly`, the
latest of its member types of the name. -/
def readOwn (x : ClassId) (n : String) (typeOnly : Bool := false) : Q (Option Member) := do
  pure ((keptMembers (wantedMembers (← ask (.member x n)) typeOnly)).head?)

/-- The member `n` declared in class `x` itself that a search finds, the latest of the lookup set of `n`
there, the lookup set, its home (`homeOf`), and every member the search considered with its kind, before
the discarding of [basic.lookup.general]/4 (`Found.named`); with `typeOnly`, only types are considered. -/
def readOwnSet (x : ClassId) (n : String) (typeOnly : Bool := false) :
    Q (Option (Member × List EventId × Home × List (EventId × Kind))) := do
  let ms := wantedMembers (← ask (.member x n)) typeOnly
  pure ((keptMembers ms).head?.map (·, memberSet ms, homeOf x ms, ms.map fun m => (m.id, m.kind)))

/-- The records of the classes of `cs` and of all their base classes, each read once: a class, then
its bases depth first in the order of their base-specifiers, before the next class of `cs`. -/
def readBases : Nat → List ClassId → List ClassRec → Q (List ClassRec)
  | 0, _, acc => pure acc
  | _ + 1, [], acc => pure acc
  | fuel + 1, c :: cs, acc =>
    if acc.any (·.id == c) then readBases fuel cs acc
    else do
      match ← readCls c with
      | none => readBases fuel cs acc
      | some r => readBases fuel (r.bases.map (·.1) ++ cs) (acc ++ [r])

/-- The records of class `c` and of its base classes. -/
def readChain (c : ClassId) : Q (List ClassRec) := readBases 100000 [c] []

/-- The records of the classes of `cs` and of their base classes. -/
def readChains (cs : List ClassId) : Q (List ClassRec) := readBases 100000 cs []

/-- The access rules' view ([class.access.base]) over records read from the log, which must hold
every class whose bases the rules ask for: the naming class and the classes of `inMember`, with
their base classes. -/
def viewOf (recs : List ClassRec) (inMember : List ClassId) (any : Bool) : Access.View :=
  { bases := fun x => ((recs.find? (·.id == x)).map (·.bases)).getD [],
    virtualBases := fun x => ((recs.find? (·.id == x)).map (·.virtualBases)).getD [], inMember := inMember, any := any }

def ClassRec.injectedName (r : ClassRec) : Option String :=
  if r.injected && r.name != "" then some r.name else none

/-! ### The context of a query and the classification query

Every question the parser asks about a name goes through `classify`: whether it names a type (and
whether that is a typedef-name), a namespace, something else, or nothing, as a given lookup finds
it from a given point (MODEL.md 2.3). Template names come with templates. -/

/-- Which declarations a search considers: all; only types, in a type-only lookup
([basic.lookup.general]/4, [basic.lookup.elab]/1); only namespaces and types, for a name followed by
`::` ([basic.lookup.qual.general]/1); or only namespaces, for the namespace-name of a using-directive
or a namespace-alias-definition and the names of its nested-name-specifier
([basic.lookup.udir]/1). -/
inductive Want where
  | all
  | types
  | nested
  | ns
  deriving DecidableEq, Repr

def Want.ok : Want → Kind → Bool
  | .all, _ => true
  | .types, k => k.isType
  | .nested, k => k.isType || k.isNamespace
  | .ns, k => k.isNamespace

/-- The lookups the parser asks for. -/
inductive Lookup where
  /-- Unqualified name lookup ([basic.lookup.unqual]): the first scope, from the innermost, that
  declares the name, a class scope with its base classes ([class.member.lookup]). -/
  | unqual
  /-- A lookup that considers only types: in an elaborated-type-specifier ([basic.lookup.elab]/1),
  for the name before `::` ([basic.lookup.qual.general]/1) and in a base-specifier
  ([class.derived.general]/2). -/
  | typeOnly
  /-- The innermost scope only: a declaration there that the new one would correspond to
  ([basic.scope.scope]/4). -/
  | innermost
  /-- Qualified lookup in class `c` ([class.qual]/1): a search in its scope, with the lookup sets
  of its base classes ([class.member.lookup]), where a base class's injected-class-name is a
  member. -/
  | member (c : ClassId)
  /-- Qualified lookup in class `c` that considers only types ([basic.lookup.general]/4): for the terminal
  name of an elaborated-type-specifier ([basic.lookup.elab]/2) and a name followed by `::`
  ([basic.lookup.qual.general]/1), which find a member class or enumeration that a data member, a member
  function or an enumerator of its name hides from `member`. -/
  | memberTypes (c : ClassId)
  /-- The scope of class `c` alone, its injected-class-name included ([class.pre]/2, /3,
  [class.mfct]/2). -/
  | own (c : ClassId)
  /-- Unqualified name lookup of a name followed by `::`, which considers only namespaces and types
  ([basic.lookup.qual.general]/1). -/
  | nested
  /-- Unqualified name lookup of the namespace-name of a using-directive or a
  namespace-alias-definition, or of the first name of its nested-name-specifier, which considers only
  namespace names ([basic.lookup.udir]/1). -/
  | nsName
  /-- Qualified name lookup in the namespace whose scope is `s` ([namespace.qual]/1): the searches of
  its scope and of the scopes of its inline namespace set ([namespace.def.general]/7), and if they
  find nothing the qualified lookups in the namespaces that the using-directives inhabiting those
  scopes nominate, each at most once; `w` restricts them to namespaces and types for a name followed
  by `::` ([basic.lookup.qual.general]/1), to namespaces in a using-directive or alias
  ([basic.lookup.udir]/1). -/
  | inNs (s : ScopeId) (w : Want)
  /-- The declarations nominable in the namespace whose scope is `s` ([basic.scope.scope]/7): the
  searches of its scope and of those of its inline namespace set, without using-directives; those a
  qualified declarator-id or class-head-name corresponds to ([dcl.meaning.general]/3, [class.pre]/3),
  and those a namespace-definition's identifier finds ([namespace.def.general]/2). -/
  | nominable (s : ScopeId)
  /-- The search of the namespace whose scope is `s` that argument-dependent lookup makes for a name
  ([basic.lookup.argdep]/4): every declaration of the name there that does not declare a type,
  whatever kind the latest has, so the functions among them (`Found.decls`; `Adl.lean`). -/
  | fnsIn (s : ScopeId)
  /-- Qualified name lookup in an enumeration whose scope is `s` ([basic.lookup.qual.general]/3): a search
  of its scope, for a using-declarator that names an enumerator through its enumeration ([namespace.udecl]/1). -/
  | inScope (s : ScopeId)
  /-- The enumerators of the enumeration whose scope is `s`, which a using-enum-declaration names, one
  using-declarator for each ([enum.udecl]/2): every declaration that binds a name in its scope
  ([basic.scope.enum]/1), in the order of the enumerator-list (`Found.enumerators`); the name asked is
  not read. -/
  | enumerators (s : ScopeId)
  deriving DecidableEq, Repr

/-- What a query may consult besides the log (MODEL.md 2.3): the scope chain σ, the access
context α, and the kind of lookup. -/
structure QCtx where
  scopes : List Scope
  access : List ClassId
  any : Bool
  lookup : Lookup
  deriving DecidableEq, Repr

structure Ctx where
  /-- The lookup point: the declarations before it, and the context there. -/
  st : State
  lookup : Lookup := .unqual

def Ctx.qctx (cx : Ctx) : QCtx :=
  { scopes := cx.st.scopes, access := cx.st.access, any := cx.st.any, lookup := cx.lookup }

/-- The scope chain at the lookup point, innermost first. -/
def Ctx.scopes (cx : Ctx) : List Region := cx.st.scopes.map (·.region)

structure Found where
  kind : Kind := .none
  /-- For a lookup in a class, the class whose scope declares the name. -/
  decl : Option ClassId := none
  /-- The declaration found: its event, a member's, or for an injected-class-name the start of
  its class's definition ([class.pre]/2). -/
  id : Option EventId := none
  /-- The lookup set ([basic.lookup.general]/3): the declarations of the name the search found in
  the scope or the class where it found it, of the kind of the one found, a type or not, since a
  class or enumeration is discarded beside a variable, function or enumerator of its scope
  ([basic.lookup.general]/4); latest first, `id` the first. More than one for overloaded functions
  and for redeclarations. Semantic analysis binds the name to these (MODEL.md 14). -/
  decls : List EventId := []
  /-- For a member found by a search in the scope of a class, that class: the naming class
  ([class.access.base]/5), whose scope the search found it in with its base classes'. -/
  naming : Option ClassId := none
  /-- Found by the innermost lookup in the parent scope of a guarded scope ([basic.scope.block]/2). -/
  parent : Bool := false
  /-- The name is an injected-class-name ([class.pre]/2) found as a member. -/
  injected : Bool := false
  /-- A member type found by a search in the scope of a class `d` from its base classes is not
  accessible as named there, `R` occurring in a direct member of `d` ([class.access.base]/5):
  naming it is ill-formed ([class.access.general]/4, access is checked after lookup). -/
  inaccessible : Bool := false
  /-- A search in the scope of a class whose lookup set has an invalid declaration set: the merge
  of the lookup sets of two base class subobjects found different declarations
  ([class.member.lookup]/5). The program is ill-formed where the result is used (/6); `kind` is
  `.nonType`, with no declarations. Also set with `nsAmbiguous`. -/
  ambiguous : Bool := false
  /-- The results of two or more searches (of a scope and the namespaces using-directives nominate,
  [basic.lookup.unqual]/2; of a namespace, its inline namespace set and the namespaces it nominates,
  [namespace.qual]/1) do not all denote one entity and are not all of declarations that are neither
  types nor namespaces: a type and something else, two types, a namespace and something else, or two
  namespaces ([basic.lookup.general]/1; classes are not discarded across searches, [namespace.qual]/4,
  note). Ill-formed where it is used; `kind` is `.nonType`, with no declarations. Declarations of
  neither kind found by several searches are all in `decls`: semantic analysis, which knows which are
  functions, decides between an overload set, one entity found twice and an ambiguity
  (`Env.ambiguousRef`). -/
  nsAmbiguous : Bool := false
  /-- Every declaration the search found, with its kind, latest first, before the classes and
  enumerations among them are discarded because of other declarations ([basic.lookup.general]/4):
  the set a using-declarator names, in which "class and enumeration declarations that would be
  discarded are merely ignored when checking for ambiguity" ([namespace.udecl]/1), from a namespace, a
  block or a class scope; and for the lookup of the declarations a new one corresponds to
  (`innermost`), the class or enumeration of the scope that a declaration of another kind of its name
  hides there, which a declaration of the class or enumeration corresponds to and so redeclares
  ([basic.scope.scope]/4; `Parse.hiddenType`). -/
  named : List (EventId × Kind) := []
  /-- For the lookup of the declarations a new one corresponds to (`innermost`), the declarations
  named by the using-declarators of the innermost scope, which correspond to no declaration
  ([basic.scope.scope]/4) but may potentially conflict with it ([namespace.udecl]/10). -/
  via : List (EventId × Kind) := []
  /-- For a search in the scope of a class, where the declarations of the lookup set were found
  (`Home`): each class of the subobject set in whose scope they were found, with the declarations a
  using-declarator of that class names and its access ([class.member.lookup]/2, [class.access.general]/4).
  One home unless the merge of [class.member.lookup]/5 shared the set of several subobjects. -/
  homes : List Home := []
  /-- For the lookup of the enumerators of an enumeration (`enumerators`), each enumerator's declaration in
  the enumeration's scope with its name, in the order of the enumerator-list ([enum.udecl]/2). -/
  enumerators : List (EventId × String) := []
  deriving BEq, Repr

/-- The message for a use of a name whose lookup is ambiguous. -/
def Found.ambiguityMessage (f : Found) (n : String) : String :=
  if f.nsAmbiguous then s!"'{n}' is ambiguous: lookup finds declarations of it that do not denote one entity ([basic.lookup.general]/1)"
  else s!"'{n}' is ambiguous: base class subobjects declare it differently"

/-- [namespace.udecl]/10: the messages for a declaration that potentially conflicts with one a
using-declaration of its scope names, and for a using-declarator that names one that potentially
conflicts with a declaration of its scope or with one an earlier using-declaration there names. -/
def usingConflictMessage (n : String) : String :=
  s!"'{n}' is declared in a scope where a using-declaration names a declaration of it that potentially conflicts with this one ([namespace.udecl]/10, [basic.scope.scope]/6)"
def usingNamesConflictMessage (n : String) : String :=
  s!"the using-declarator names a declaration of '{n}' that potentially conflicts with a declaration of the scope it inhabits ([namespace.udecl]/10, [basic.scope.scope]/6)"
def usingPairConflictMessage (n : String) : String :=
  s!"the using-declarator names a declaration of '{n}' that potentially conflicts with one an earlier using-declaration of the scope names, and they are not both functions ([namespace.udecl]/10)"
def usingMemberMessage (n : String) : String :=
  s!"a using-declaration that is not a member-declaration names the class member '{n}', which is not an enumerator ([namespace.udecl]/7)"

/-- [namespace.udecl]/7 for a using-declarator that names a constructor ([class.qual]/1), at namespace or
block scope: the message. -/
def usingCtorMessage (n : String) : String :=
  s!"a using-declaration that is not a member-declaration names the constructors of '{n}', class members that are not enumerators ([namespace.udecl]/7, [class.qual]/1)"

/-- [namespace.udecl]/3 and /8 for a using-declarator that names constructors ([class.qual]/1): the
messages. -/
def inheritNotDirect (n : String) : String :=
  s!"the using-declarator names the constructors of '{n}', which is not a direct base class of the current class ([namespace.udecl]/3)"
def inheritDuplicate (n : String) : String :=
  s!"the constructors of '{n}' are named by two using-declarators that inhabit the same class scope ([namespace.udecl]/8)"

/-- [namespace.udecl]/1, [over.assign]/1: a using-declarator naming `operator=` through a namespace or an
enumeration, whose search finds no assignment operator, a non-static member function. -/
def usingAssignNotMember : String :=
  "the lookup for the using-declarator finds no declaration of 'operator=': an assignment operator is a non-static member function, which no namespace or enumeration declares ([namespace.udecl]/1, [over.assign]/1)"

/-- [namespace.udecl]/3, /8: the messages. -/
def memberUsingNotBase (m : String) : String :=
  s!"the using-declarator names '{m}', which is not an enumerator, through a nested-name-specifier that does not name a base class of the current class ([namespace.udecl]/3)"
def memberUsingDuplicate (m : String) : String :=
  s!"a declaration of '{m}' is named by two using-declarators that inhabit the same class scope ([namespace.udecl]/8)"

/-- [namespace.udecl]/14: the message for a using-declarator naming a declaration that is not accessible. -/
def usingInaccessibleMessage (m : String) : String :=
  s!"the using-declarator names '{m}', which is not accessible here ([namespace.udecl]/14, [class.access.general]/4)"

/-! ### Lookup sets ([class.member.lookup]/2 to /5) -/

/-- [class.member.lookup]/6: the message for a search whose declaration set is invalid. -/
def ambiguousMessage (n : String) : String := s!"'{n}' is ambiguous: base class subobjects declare it differently"

/-- Whether two declaration sets are the same ([class.member.lookup]/5): type declarations (the
injected-class-names included) replaced by the types they designate (/2), so two of one type are
one (a type alias of `const T` designates `const T`, not `T`, [dcl.type.cv]/1); other declarations compared as sets of declarations, their events. -/
def Found.sameDecls (a b : Found) : Bool :=
  match a.kind, b.kind with
  | .type s _ c, .type t _ d => s == t && c == d
  | .type .., _ | _, .type .. => false
  | _, _ => a.decls.all b.decls.contains && b.decls.all a.decls.contains

/-- A lookup set `S(N, C)` ([class.member.lookup]/2): its declaration set, as what the search in
the class that declares the members found (`Found`), or `none` for the invalid declaration set; and
its subobject set, each a subobject of `C` (`Access.Sub`: `C` itself, a base class subobject by its
path of base-specifiers, or one in a virtual base class, which is one subobject however many paths
reach it, [class.mi]/6), so the two `L` subobjects of the [class.mi]/3 example are distinct and the
`V` of [class.member.lookup]/8's `D` is one. Empty when the subobject set is. -/
structure LSet where
  decls : Option Found := none
  subs : List Access.Sub := []

/-- The lookup set of a direct base class subobject, the base-specifier `k` of `C` (virtual or not)
of class `b`, as a set of subobjects of `C` (`Access.Sub.under`). -/
def LSet.under (s : LSet) (virt : Bool) (b : ClassId) (k : Nat) : LSet :=
  { s with subs := s.subs.map (Access.Sub.under virt b k) }

/-- [class.member.lookup]/5: merging the lookup set `b` of a base class subobject into the
intermediate `s`, `isBase x y` saying that subobject `x` is a base class subobject of subobject `y`
(`Access.View.isBaseSub`). If each subobject of `b` is a base class subobject of one of `s`, or `b`
is empty, `s` is unchanged; conversely `b` replaces `s`; otherwise, if the declaration sets differ,
the declaration set is invalid (an invalid one differs from any other), else it is shared, and the
subobject sets are united, a subobject of both once. A shared set of member types found through
several subobjects is inaccessible only if each is ([I], [class.paths]/1). -/
def LSet.merge (isBase : Access.Sub → Access.Sub → Bool) (s b : LSet) : LSet :=
  let union := s.subs ++ b.subs.filter (!s.subs.contains ·)
  if b.subs.isEmpty || b.subs.all (fun x => s.subs.any (isBase x ·)) then s
  else if s.subs.isEmpty || s.subs.all (fun x => b.subs.any (isBase x ·)) then b
  else match s.decls, b.decls with
    | some f, some g =>
      if f.sameDecls g then
        { decls := some { f with inaccessible := f.inaccessible && g.inaccessible,
                                 homes := f.homes ++ g.homes.filter (!f.homes.contains ·) }, subs := union }
      else { decls := none, subs := union }
    | _, _ => { decls := none, subs := union }

/-- Merges the lookup sets of the direct base class subobjects of class `c`, `(class, index of its
base-specifier)` in order, into `acc` ([class.member.lookup]/4), each computed by `sub`, over the
classes of `v`. -/
def mergeBases (sub : ClassId → Q LSet) (v : Access.View) (c : ClassId) : List (ClassId × Nat) → LSet → Q LSet
  | [], acc => pure acc
  | (b, k) :: bs, acc => do mergeBases sub v c bs (acc.merge (v.isBaseSub c) ((← sub b).under (v.isVirtual c k) b k))

/-- [class.member.lookup]/3, /4: the lookup set of a name in class `x`, over any records of the
classes (`v`, their bases and which are virtual): if the search in the scope of `x` finds
declarations (`find`), they, with `x` itself as the subobject; otherwise the lookup sets of its
direct base class subobjects merged in turn, in the order of their base-specifiers. An incomplete
class has the bases of its `define` event, all of its base-specifiers, which precede every point in
its scope ([basic.scope.class]/1), so only bases whose base-specifier precedes the point are
considered (/4, note). -/
def lookupSet (v : Access.View) (find : ClassId → Q (Option Found)) : Nat → ClassId → Q LSet
  | 0, _ => pure {}
  | fuel + 1, x => do
    match ← find x with
    | some f => pure { decls := some f, subs := [{}] }
    | none => mergeBases (lookupSet v find fuel) v x ((v.bases x).map (·.1)).zipIdx {}

/-- The result of a search in the scope of class `c` (/6): the declaration set of its lookup set,
`ambiguous` if it is invalid, `none` if it is empty; the naming class `c` ([class.access.base]/5). -/
def LSet.result (s : LSet) (c : ClassId) : Option Found :=
  if s.subs.isEmpty then none
  else match s.decls with
    | some f => some { f with naming := some c }
    | none => some { kind := .nonType, naming := some c, ambiguous := true }

/-- A search in the scope of class `c` for an unqualified name ([class.member.lookup]/3 to /6): in
each class, its own members, then its injected-class-name ([class.pre]/2); the lookup sets of its
base class subobjects merged where it declares neither. With `typeOnly`, only types are
considered, before the discarding of [basic.lookup.general]/4 (`readOwnSet`), so a type-only lookup finds
a class hidden by a data member of its name, and the injected-class-name of a class with a data member
of its name ([class.mem.general]/25 allows one without a user-declared constructor). -/
def searchClass (cx : QCtx) (c : ClassId) (n : String) (typeOnly : Bool) : Q (Option Found) := do
  let heads := ((← readCls c).map (·.head)).getD []
  let recs ← readChains (c :: heads ++ cx.access)
  let view := viewOf recs cx.access cx.any
  let v : Access.View := { view with inMember := c :: heads, any := false }
  let s ← lookupSet view (fun x => do
    let ok (acc : Access) := x == c || v.memberAccessible x acc 1000 c
    match ← readOwnSet x n typeOnly with
    | some (m, ds, h, all) =>
      pure (some { kind := m.kind, decl := some x, id := some m.id, decls := ds, naming := some c,
                   inaccessible := m.kind.isType && !ok m.access, homes := [h], named := all })
    | none =>
      let rx := recs.find? (·.id == x)
      if (rx.bind (·.injectedName)) == some n then
        pure (some { kind := .type (.classT x) false false, decl := some x, id := rx.bind (·.defn),
                     decls := (rx.bind (·.defn)).toList, naming := some c, injected := true,
                     inaccessible := !ok .pub })
      else pure none) 1000 c
  pure (s.result c)


/-- Removes the repeated declarations of a list, keeping the first of each. -/
def dedupDecls : List (EventId × Kind) → List (EventId × Kind)
  | [] => []
  | x :: xs => x :: (dedupDecls xs).filter (·.1 != x.1)

/-- The declarations among the events that answer `.names s n` that `w` considers, latest first, each
with its kind: the declarations of the name in the scope and, if `replace`, for each using-declarator
binding it there, the declaration it names, which a single search replaces it by
([basic.lookup.general]/3), each declaration once (`using A::x; using A::x;` name one, and a declaration
of the scope a using-declarator there names is found once). Without `replace` the using-declarators are
left out: for the declarations a new declaration corresponds to, which a using-declarator never is
([basic.scope.scope]/4), and for those nominable in a namespace, which a declaration a using-declarator
names is not unless the namespace is its target scope ([basic.scope.scope]/7). -/
def declsOf (evs : Log) (w : Want) (replace : Bool) : List (EventId × Kind) :=
  dedupDecls (evs.filterMap fun p => match p.2 with
    | .decl _ _ k => if w.ok k then some (p.1, k) else none
    | .usingDecl _ _ k t => if replace && w.ok k then some (t, k) else none
    | _ => none)

/-- The latest declaration among the events that answer `.names s n` that `w` considers, with the
lookup set ([basic.lookup.general]/3, /4): the declarations `declsOf` gives, those of types discarded if
any other is found, so a class or an enumeration is hidden by a variable, a function or an enumerator
(/4's note). [I] /4 discards the declarations of classes and enumerations, not those of
type aliases; a type alias and a declaration of another kind of its name in one scope correspond and
potentially conflict (/4, /6), so they are never both found in a program that is not ill-formed.
Before S26 the lookup set was the declarations of the latest one's kind, a type or not, which is the
same unless a class or an enumeration is declared after a declaration of another kind of its name in
one scope, which the parser accepts since S31; the class search applies /4 likewise since S31
(`keptMembers`). -/
def declOf (evs : Log) (w : Want) (replace : Bool := true) : Option Found :=
  let all := declsOf evs w replace
  let ds := if all.any (!·.2.isType) then all.filter (!·.2.isType) else all
  match ds with
  | (i, k) :: _ => some { kind := k, id := some i, decls := ds.map (·.1), named := all }
  | [] => none

/-- The declarations named by the using-declarators among the events that answer `.names s n`, latest
first, each once. -/
def usingTargets (evs : Log) : List (EventId × Kind) :=
  dedupDecls (evs.filterMap fun p => match p.2 with
    | .usingDecl _ _ k t => some (t, k)
    | _ => none)

/-- A search in one scope ([basic.lookup.general]/3); a class scope has no namespaces among its
members, so `nested` considers its types. -/
def searchScope (cx : QCtx) (s : Scope) (n : String) (w : Want) : Q (Option Found) := do
  match declOf (← ask (.names s.id n)) w with
  | some f => pure (some f)
  | none =>
    match s.region with
    -- a class has no namespaces among its members: a search that considers only namespaces
    -- ([basic.lookup.udir]/1) finds nothing there
    | .cls c | .complete c => if w == .ns then pure none else searchClass cx c n (w != .all)
    | _ => pure none

/-- The first scope of the chain, from the innermost, that declares the name: unqualified lookup
without using-directives, as it was before S25 (`Formal/Lookup.lean`, `unqual_no_directives`). -/
def searchChain (cx : QCtx) (n : String) (w : Want) : List Scope → Q Found
  | [] => pure {}
  | s :: rest => do
    match ← searchScope cx s n w with
    | some f => pure f
    | none => searchChain cx n w rest

/-! ### Using-directives and inline namespaces ([basic.lookup.unqual]/1, /2, [namespace.qual]/1)

A using-directive is an event of its own at its point (`usingDirective`), the one implicitly inserted
for an unnamed or an inline namespace included, and the read `.directives s` answers those that
inhabit scope `s`. So which directives are active, and the inline namespace set of a namespace, are
read from the log like its declarations, and an event that answers none of a lookup's reads leaves
it unchanged (MODEL.md 5). -/

/-- A namespace a using-directive nominates: its scope, and those of the namespaces enclosing it,
innermost first, the global scope last, which say which scopes contain it. -/
structure Nominated where
  scope : ScopeId
  encl : List ScopeId
  deriving DecidableEq, Repr

/-- Whether scope `s` contains the namespace ([basic.lookup.unqual]/2: "each namespace contained by
S"): it is its scope or that of a namespace enclosing it. -/
def Nominated.containedBy (d : Nominated) (s : ScopeId) : Bool := d.scope == s || d.encl.contains s

/-- The namespaces the using-directives among the events that answer `.directives s` nominate,
latest first, each with whether it is the directive of an inline namespace
([namespace.def.general]/6). -/
def directivesOf (evs : Log) : List (Nominated × Bool) :=
  evs.filterMap fun p => match p.2 with
    | .usingDirective _ _ t e i => some ({ scope := t, encl := e }, i)
    | _ => none

/-- [basic.lookup.unqual]/1: the namespaces nominated by the using-directives active in the scopes
`todo`, given those already found, `acc`, whose directives have been read: the directives that inhabit
each scope and, transitively, those that inhabit the scope of a namespace one of them nominates. Each
scope's directives are read once; a cycle of directives ends. -/
def activeFrom : Nat → List ScopeId → List Nominated → Q (List Nominated)
  | 0, _, acc => pure acc
  | _ + 1, [], acc => pure acc
  | fuel + 1, s :: rest, acc => do
    let ds := (directivesOf (← ask (.directives s))).map (·.1)
    let new := ds.foldl (fun l d => if (acc ++ l).any (·.scope == d.scope) then l else l ++ [d]) []
    activeFrom fuel (rest ++ new.map (·.scope)) (acc ++ new)

/-- Whether a scope of the chain can be inhabited by a using-directive ([namespace.udir]/2: a namespace
or a block scope); the others' directives are not read. -/
def Scope.directed (s : Scope) : Bool :=
  match s.region with
  | .ns | .namedNs _ | .block => true
  | _ => false

/-- The namespaces nominated by the using-directives active at a point in scope `s` of the chain, or in
one inside it (`pending`, [basic.lookup.unqual]/2: a scope U between the point and S): those of
`pending` and those `activeFrom` finds from `s`'s own directives. -/
def activeIn (s : Scope) (pending : List Nominated) : Q (List Nominated) :=
  if s.directed then activeFrom 1000 [s.id] pending else pure pending

/-- Whether two kinds denote one entity ([basic.lookup.general]/1) as far as the parser can tell: two
types that are the same type ([dcl.typedef]: a typedef-name denotes its type, its top-level const
included), two namespace-names of
one namespace (an alias denotes its namespace, [namespace.alias]/4). -/
def Kind.sameEntity : Kind → Kind → Bool
  | .type t _ c, .type u _ d => t == u && c == d
  | a, b => match a.nsOf?, b.nsOf? with
    | some (x, _), some (y, _) => x == y
    | _, _ => false

/-- Removes repeated declarations, keeping the first of each. -/
def dedupIds : List EventId → List EventId
  | [] => []
  | x :: xs => x :: (dedupIds xs).filter (· != x)

/-- The results of several searches as one lookup's ([basic.lookup.unqual]/2, [namespace.qual]/1),
the first that of the scope itself: nothing if none finds anything; one search's result alone;
otherwise their declarations together, without discarding a class or an enumeration because of a
declaration another search found ([namespace.qual]/4, note), if they all denote one entity or are all
of declarations neither of a type nor of a namespace (functions among them, which semantic analysis
tells: [basic.lookup.general]/1); else an ambiguous result (`nsAmbiguous`). -/
def unite (fs : List Found) : Option Found :=
  match fs with
  | [] => none
  | [f] => some f
  | f :: rest =>
    let decls := dedupIds (fs.flatMap (·.decls))
    if fs.all (·.kind == .nonType) || rest.all (·.kind.sameEntity f.kind) then
      some { f with decls := decls, id := decls.head?, named := dedupDecls (fs.flatMap (·.named)) }
    else some { kind := .nonType, ambiguous := true, nsAmbiguous := true }

/-- The search of the scope of a namespace ([basic.lookup.general]/3): what `declOf` finds there, its
using-declarators replaced unless `replace` is false (`nominable`). -/
def searchNs (s : ScopeId) (n : String) (w : Want) (replace : Bool := true) : Q (Option Found) := do
  pure (declOf (← ask (.names s n)) w replace)

/-- Unqualified name lookup ([basic.lookup.unqual]/1 to /3): for each scope `S` of the chain, from the
innermost, the unqualified search of `S`: the search of `S` and those of the namespaces contained by
`S` that are nominated by a using-directive active in a scope `U` between the point and `S` (the
directives of the scopes already passed, `pending`, with those of `S`), each searched once
(`searched`; the scope `S` itself is searched as `S`), united by `unite`; the parent scope's if it
finds nothing. With no using-directive in the log it is `searchChain` (`Formal/Lookup.lean`). -/
def unqualQ (cx : QCtx) (n : String) (w : Want) : List Scope → List Nominated → List ScopeId → Q Found
  | [], _, _ => pure {}
  | s :: rest, pending, searched => do
    let pending ← activeIn s pending
    let here ← searchScope cx s n w
    let nss := (pending.filter fun d => d.containedBy s.id && d.scope != s.id && !searched.contains d.scope).map (·.scope)
    let more ← nss.mapM fun x => searchNs x n w
    match unite (here.toList ++ more.filterMap id) with
    | some f => pure f
    | none => unqualQ cx n w rest pending (searched ++ nss)

/-- The inline namespace set of the namespace whose scope is the first of `todo` ([namespace.def.general]/7):
the transitive closure of its inline namespaces, by the directives of inline namespaces that inhabit
its scope and theirs (/6); `acc` holds the scopes already in the set, the namespace's own first. -/
def inlineSet : Nat → List ScopeId → List ScopeId → Q (List ScopeId)
  | 0, _, acc => pure acc
  | _ + 1, [], acc => pure acc
  | fuel + 1, s :: rest, acc => do
    let ins := ((directivesOf (← ask (.directives s))).filter (·.2)).map (·.1.scope)
    let new := ins.foldl (fun l x => if (acc ++ l).contains x then l else l ++ [x]) []
    inlineSet fuel (rest ++ new) (acc ++ new)

/-- The searches of the scopes `xs`, each made once: a scope already searched (`done`) gives its
earlier result. -/
def searchAll (n : String) (w : Want) (replace : Bool) : List ScopeId → List (ScopeId × Option Found) → Q (List (Option Found) × List (ScopeId × Option Found))
  | [], done => pure ([], done)
  | x :: xs, done => do
    let (r, done) ← match done.lookup x with
      | some r => pure (r, done)
      | none => do
        let r ← searchNs x n w replace
        pure (r, done ++ [(x, r)])
    let (rs, done) ← searchAll n w replace xs done
    pure (r :: rs, done)

/-- The state of a qualified lookup in a namespace: the namespaces in which a qualified lookup has been
made (`roots`: a using-directive that nominates one of them does not affect the result, [namespace.qual]/1,
note), and the result of each search made (`done`). -/
structure QualState where
  roots : List ScopeId := []
  done : List (ScopeId × Option Found) := []

/-- [namespace.qual]/1: qualified name lookup in the namespace whose scope is `s`: the searches of `s`
and of every element of its inline namespace set; if they find nothing, the qualified lookups in each
namespace nominated by a using-directive that inhabits `s` or an element of its inline namespace set
(the log up to the point holds only those that precede it), except those already made, so each
namespace is a root once and a cycle of directives ends (/3); the results of all those found. Each
scope is searched at most once (`searchAll`). -/
def qualNs (n : String) (w : Want) : Nat → ScopeId → QualState → Q (List Found × QualState)
  | 0, _, q => pure ([], q)
  | fuel + 1, s, q => do
    let set ← inlineSet 1000 [s] [s]
    let q := { q with roots := q.roots ++ [s] }
    let (rs, done) ← searchAll n w true set q.done
    let q := { q with done := done }
    let here := rs.filterMap id
    if !here.isEmpty then pure (here, q)
    else do
      let noms ← set.mapM fun x => do pure ((directivesOf (← ask (.directives x))).map (·.1.scope))
      qualEach n w fuel noms.flatten ([], q)
where
  qualEach (n : String) (w : Want) (fuel : Nat) : List ScopeId → List Found × QualState → Q (List Found × QualState)
    | [], acc => pure acc
    | m :: ms, (acc, q) =>
      if q.roots.contains m then qualEach n w fuel ms (acc, q)
      else do
        let (r, q) ← qualNs n w fuel m q
        qualEach n w fuel ms (acc ++ r, q)

/-- A declaration of `n` in the scope `s` alone, its class's own members for a class scope, which a new
declaration of `n` there would correspond to: the using-declarators that bind `n` there correspond to
none ([basic.scope.scope]/4), so they are left out; and the declarations they name, which
[namespace.udecl]/10 checks the new declaration against. -/
def inScope (s : Scope) (n : String) : Q (Option Found × List (EventId × Kind)) := do
  let evs ← ask (.names s.id n)
  let via := usingTargets evs
  match declOf evs .all false with
  | some f => pure (some f, via)
  | none =>
    match s.region with
    | .cls c | .complete c => do
      -- the class's own members; its member using-declarators correspond to none, the declarations
      -- they name reported beside them ([namespace.udecl]/8, /10)
      let ms := membersOf (← ask (.member c n))
      let own := ms.filter (!·.viaUsing)
      let named := (ms.filter (·.viaUsing)).map fun m => (m.id, m.kind)
      -- the class's own members after [basic.lookup.general]/4, and all of them (`Found.named`): a
      -- class or an enumeration a data member, a member function or an enumerator hides, which a
      -- declaration of the class or enumeration redeclares ([basic.scope.scope]/4)
      let found := (keptMembers own).head?.map fun m =>
        ({ kind := m.kind, decl := some c, id := some m.id, decls := memberSet own, naming := some c,
           homes := [homeOf c own], named := own.map (fun m => (m.id, m.kind)) } : Found)
      pure (found, via ++ named)
    | _ => pure (none, via)

/-- The scope of the enumeration `e`, which qualified lookup in it searches ([basic.lookup.qual.general]/3):
the enumeration scope its enum-specifier opens ([basic.scope.enum]/1), the first after the declaration of
the enumeration's name, which the enum-specifier commits before it ([basic.scope.pdecl]/3); `none` for an
unnamed enumeration, which no nested-name-specifier names. This holds while an enumeration has one
declaration of its name, its enum-specifier's (an opaque-enum-declaration is not in the reference yet). -/
def enumScopeOf (log : Log) (e : EnumId) : Option ScopeId :=
  let inOrder := log.reverse
  let isName (ev : Event) : Bool := match ev with
    | .decl _ _ (.type (.enumT x) false _) | .member _ _ _ (.type (.enumT x) false _) => x == e
    | _ => false
  match inOrder.dropWhile (fun p => !isName p.2) with
  | _ :: rest => rest.findSome? fun p => match p.2 with
    | .scope .enm _ => some ⟨p.1.val⟩
    | _ => none
  | [] => none

/-- The classification query. -/
def classifyQ (cx : QCtx) (n : String) : Q Found :=
  match cx.lookup with
  | .unqual => unqualQ cx n .all cx.scopes [] []
  | .typeOnly => unqualQ cx n .types cx.scopes [] []
  | .nested => unqualQ cx n .nested cx.scopes [] []
  | .nsName => unqualQ cx n .ns cx.scopes [] []
  | .inNs s w => do pure ((unite (← qualNs n w 1000 s {}).1).getD {})
  | .nominable s => do
    let set ← inlineSet 1000 [s] [s]
    let (rs, _) ← searchAll n .all false set []
    pure ((unite (rs.filterMap id)).getD {})
  | .fnsIn s => do
    -- a search: a using-declarator replaced by the declarations it names ([basic.lookup.general]/3)
    let ds := dedupIds ((← ask (.names s n)).filterMap fun p => match p.2 with
      | .decl _ _ .nonType => some p.1
      | .usingDecl _ _ .nonType t => some t
      | _ => none)
    pure (match ds with
      | i :: _ => { kind := .nonType, id := some i, decls := ds }
      | [] => {})
  | .inScope s => do pure ((← searchNs s n .all).getD {})
  | .enumerators s => do
    -- the declarations of the enumeration's scope, latest first: its enumerators ([basic.scope.enum]/1)
    let es := (← ask (.declsIn s)).filterMap fun p => match p.2 with
      | .decl _ m _ => some (p.1, m)
      | _ => none
    pure { enumerators := es.reverse }
  | .innermost =>
    match cx.scopes with
    | s :: rest => do
      let (here, via) ← inScope s n
      let f ← match here with
        | some f => pure f
        | none =>
          -- [basic.scope.block]/2: and the parent scope of a guarded one
          match s.guard, rest with
          | true, p :: _ => do pure ((((← inScope p n).1).map ({ · with parent := true })).getD {})
          | _, _ => pure {}
      pure (if via.isEmpty then f else { f with via := via })
    | [] => pure {}
  | .member c => memberQ cx c n false
  | .memberTypes c => memberQ cx c n true
  | .own c => do
    match ← readOwnSet c n with
    | some (m, ds, h, all) => pure { kind := m.kind, decl := some c, id := some m.id, decls := ds, naming := some c, homes := [h], named := all }
    | none =>
      let r ← readCls c
      if (r.bind (·.injectedName)) == some n then
        pure { kind := .type (.classT c) false false, decl := some c, id := r.bind (·.defn), decls := (r.bind (·.defn)).toList,
               naming := some c, injected := true }
      else pure {}
where
  /-- Qualified lookup in class `c` ([class.qual]/1, [class.member.lookup]), with `typeOnly` considering
  only types ([basic.lookup.general]/4). -/
  memberQ (cx : QCtx) (c : ClassId) (n : String) (typeOnly : Bool) : Q Found := do
    let recs ← readChain c
    let view := viewOf recs cx.access cx.any
    let s ← lookupSet view (fun x => do
      match ← readOwnSet x n typeOnly with
      | some (m, ds, h, all) => pure (some ({ kind := m.kind, decl := some x, id := some m.id, decls := ds, naming := some c, homes := [h], named := all } : Found))
      | none =>
        let rx := recs.find? (·.id == x)
        if x != c && (rx.bind (·.injectedName)) == some n then
          pure (some { kind := .type (.classT x) false false, decl := some x, id := rx.bind (·.defn),
                       decls := (rx.bind (·.defn)).toList, naming := some c, injected := true })
        else pure none) 1000 c
    pure ((s.result c).getD {})

/-- The single classification query, answered at the lookup point. -/
def classify (cx : Ctx) (n : String) : Found := Query.run cx.st.answer (classifyQ cx.qctx n)

/-- The classification and the reads it made. -/
def classifyTraced (cx : Ctx) (n : String) : Found × List Read := Query.runTraced cx.st.answer (classifyQ cx.qctx n)

/-- Whether member `n` of class `c`, designated in `c`, can be named here ([class.access.base]/5);
an injected-class-name is a public member ([class.pre]/2). With `typeOnly`, the member type a type-only
lookup finds ([basic.lookup.general]/4). -/
def memberAccessibleQ (cx : QCtx) (c : ClassId) (n : String) (typeOnly : Bool := false) : Q Bool := do
  let f ← classifyQ { cx with lookup := if typeOnly then .memberTypes c else .member c } n
  match f.decl with
  | some x =>
    -- in each class where the lookup set was found: the access of the using-declarator that names
    -- the declaration there, else of its member-declaration ([class.access.general]/4)
    let homes := if f.homes.isEmpty then [(x, [])] else f.homes
    let accs ← homes.mapM fun (y, us) => do
      let acc ← if f.injected then pure .pub else match f.id.bind (fun i => us.lookup i) with
        | some a => pure a
        | none => do pure (((← readOwn y n typeOnly).map (·.access)).getD .pub)
      pure (y, acc)
    let recs ← readChains (c :: cx.access)
    pure (accs.any fun (y, acc) => (viewOf recs cx.access cx.any).memberAccessible y acc 1000 c)
  | none => pure true

/-- The declarations of the lookup set of `n` in class `c`, designated in `c`, that cannot be named here
([class.access.base]/5), each as `memberAccessibleQ` judges the set's first: in each class where the set
was found, with the access of the using-declarator of that class that names it, else of its own
member-declaration ([class.access.general]/4). [namespace.udecl]/14 asks it of every declaration a member
using-declarator names, which only semantic analysis knows, /11 leaving out the base member functions that
correspond to a function of the class (`MemberUsing.inaccessible`). -/
def inaccessibleQ (cx : QCtx) (c : ClassId) (n : String) : Q (List EventId) := do
  let f ← classifyQ { cx with lookup := .member c } n
  match f.decl with
  | some x =>
    let homes := if f.homes.isEmpty then [(x, [])] else f.homes
    let recs ← readChains (c :: cx.access)
    let v := viewOf recs cx.access cx.any
    f.decls.filterM fun i => do
      let accs ← homes.mapM fun (y, us) => do
        let acc ← if f.injected then pure .pub else match us.lookup i with
          | some a => pure a
          | none => do pure ((((membersOf (← ask (.member y n))).find? (·.id == i)).map (·.access)).getD .pub)
        pure (y, acc)
      pure !(accs.any fun (y, acc) => v.memberAccessible y acc 1000 c)
  | none => pure []

/-! ### Completeness at a point (MODEL.md 2.3)

A class or an enumeration is complete at a point once its completion precedes the point
([basic.types.general]/5, [class.mem.general]/8, [dcl.enum]/6): its `complete` or `enumComplete`
event is in the log before it. A complete-class context is parsed once its classes are complete
([class.mem.general]/11, MODEL.md 2.4), so its point has them complete. Semantic analysis asks this
of the log at the point it has reached (`Elab.Env.complete`); it is a query like `classify`, so its
answer too depends only on what it read (`Formal/Lookup.lean`). -/

def completeQ (c : ClassId) : Q Bool := do pure !(← ask (.complete c)).isEmpty
def enumCompleteQ (e : EnumId) : Q Bool := do pure !(← ask (.enumComplete e)).isEmpty

/-- The log at point `p`: its events before `p`. -/
def upTo (log : Log) (p : Nat) : Log := log.filter (·.1.val < p)

/-- Whether class `c` is complete at point `p` of the log. -/
def isComplete (log : Log) (p : Nat) (c : ClassId) : Bool := Query.run (answer (upTo log p)) (completeQ c)

/-- Whether enumeration `e` is complete at point `p` of the log. -/
def isEnumComplete (log : Log) (p : Nat) (e : EnumId) : Bool := Query.run (answer (upTo log p)) (enumCompleteQ e)

/-! ### Lookups semantic analysis asks at the point it has reached

The lookup context of a member-qualified name is the type of its object expression
([basic.lookup.qual.general]/2), which semantic analysis knows only once it has analysed that
expression; so semantic analysis asks the lookup of the name after `.` and `->` itself, and so the
lookup of a name after a nested-name-specifier that nominates a class (`C::m`, `&C::m`,
[class.qual]/1) and of a designator's identifier in its aggregate ([dcl.init.aggr]/3.1). Each is a
qualified name lookup in a class from the point where the name appears
([basic.lookup.qual.general]/3, [class.member.lookup]): the same query as the parser's, `classifyQ`
with `.member c`, run over the log up to the point analysis has reached (`upTo`, `Elab.Env.point`).

That query reads neither the scope chain σ nor the access context: it reads the members of the name
in each class of the chain of base classes and what is known of those classes (`readOwnSet`,
`readCls`), and the view it builds of them answers only `chain`, which reads no access context
(`viewOf`). The search in a class scope from within it (`searchClass`, of an unqualified name) also
reads the class-heads (`ClassRec.head`), but only for the access of member types; `.member` and
`.own` do not. So the least context that gives the same answer is the log at the point with σ
empty; semantic analysis passes the access context of the construct as α, which the answer does not
depend on and the access checks after lookup use ([class.access.general]/4). -/

/-- The state at point `p` of the log as semantic analysis asks in it: the log up to `p`, no scope
chain, and the access context `access` (the classes of which the construct occurs in a direct
member, [class.access.base]/5). -/
def State.at (log : Log) (p : Nat) (access : List ClassId) : State :=
  { log := upTo log p, scopes := [], access := access, any := false }

/-- The classification query with lookup `l` (`.member c` or `.own c`) at point `p` of the log. -/
def classifyAt (log : Log) (p : Nat) (access : List ClassId) (l : Lookup) (n : String) : Found :=
  classify { st := State.at log p access, lookup := l } n

/-- And the reads it made. -/
def classifyAtTraced (log : Log) (p : Nat) (access : List ClassId) (l : Lookup) (n : String) : Found × List Read :=
  classifyTraced { st := State.at log p access, lookup := l } n

/-- What the log at point `p` says of class `c`, by the read `.cls c` (`readCls`): its declaration
and the start of its definition, so its base classes ([class.derived.general]/2). -/
def clsAt (log : Log) (p : Nat) (c : ClassId) : Option ClassRec := Query.run (answer (upTo log p)) (readCls c)

/-- The base classes as the access rules see them at point `p` ([class.access.base]): those the
`define` events before `p` give, as `viewOf` builds them from the records `readChains` reads; R
occurring in a direct member of each class of `inMember`. -/
def viewAt (log : Log) (p : Nat) (inMember : List ClassId) : Access.View :=
  { bases := fun x => ((clsAt log p x).map (·.bases)).getD [],
    virtualBases := fun x => ((clsAt log p x).map (·.virtualBases)).getD [], inMember := inMember }

/-! ### Reuse of a classification (MODEL.md 5, tracked)

A remembered answer may be given again at a later point with the same context when no event
committed since answers any read it made; `Formal/Lookup.lean` proves that the answer is then the
same. Drivers can check this as they translate (`lookup.h`, `--check-reuse`). -/

structure Memo where
  cx : QCtx
  name : String
  /-- The length of the log when it was computed. -/
  point : Nat
  reads : List Read
  found : Found

def Memo.make (cx : Ctx) (n : String) : Memo :=
  let (f, rs) := classifyTraced cx n
  { cx := cx.qctx, name := n, point := cx.st.len, reads := rs, found := f }

/-- The events committed since a point of the log. -/
def State.since (st : State) (p : Nat) : Log := st.log.takeWhile (·.1.val ≥ p)

/-- Whether the memo answers `n` in context `cx`, whose log extends the one it was made in: the
same context and name, and no event since answers a read it made. -/
def Memo.valid (m : Memo) (cx : Ctx) (n : String) : Bool :=
  m.cx == cx.qctx && m.name == n && (cx.st.since m.point).all fun p => m.reads.all fun r => !r.matches p.2

/-! ### Entering declarations

Each appends to the log; none removes from it (`Formal/Lookup.lean`, `ops_extend`). -/

/-- Declares `n` in the innermost scope. -/
def State.declare (st : State) (n : String) (k : Kind) : State :=
  match st.scopes with
  | s :: _ => st.add (.decl s.id n k)
  | [] => st.add (.decl ⟨0⟩ n k)

/-- Declares `n` as a member of class `c` with access `acc` ([class.mem.general]/3). -/
def State.declareMember (st : State) (c : ClassId) (acc : Access) (n : String) (k : Kind) : State :=
  st.add (.member c acc n k)

def State.cls? (st : State) (c : ClassId) : Option ClassRec := ClassRec.ofEvents c (st.answer (.cls c))

def State.isUnion (st : State) (c : ClassId) : Bool := ((st.cls? c).map (·.isUnion)).getD false
def State.isFinal (st : State) (c : ClassId) : Bool := ((st.cls? c).map (·.final)).getD false
def State.outerClass (st : State) (c : ClassId) : Option ClassId := (st.cls? c).bind (·.outer)

/-- Declares the class `c` named `n` (empty if unnamed) unless it is declared: with the class-key
`union`, and as a member of `outer`. -/
def State.declareClass (st : State) (c : ClassId) (n : String) (isUnion : Bool) (outer : Option ClassId := none) : State :=
  if (st.cls? c).isSome then st else st.add (.classDecl c n isUnion outer)

/-- The definition of class `c` begins: its direct base classes with the accesses of their
base-specifiers, `final`, its injected-class-name ([class.pre]/2), and the access context at its
class-head ([class.access.base]/5). -/
def State.beginDefinition (st : State) (c : ClassId) (bases : List (ClassId × Access)) (final : Bool)
    (virtualBases : List Nat := []) : State :=
  st.add (.define c (bases.map (·.1)) (bases.map (·.2)) virtualBases final st.access)

/-- Class `c` is complete ([class.mem.general]/8). -/
def State.complete (st : State) (c : ClassId) : State := st.add (.complete c)

/-- Enumeration `e` is complete ([dcl.enum]/6). -/
def State.completeEnum (st : State) (e : EnumId) : State := st.add (.enumComplete e)

/-- Opens a scope of the given kind; a class scope opens the access region of its class
([class.access.general]/2). -/
def State.enter (st : State) (r : Region) : State :=
  { st.add (.scope r false) with
    scopes := { id := ⟨st.len⟩, region := r } :: st.scopes,
    access := match r with | .cls c | .complete c => c :: st.access | _ => st.access }

/-- Enters again a scope that was opened earlier, a function parameter scope for the function's body
([basic.scope.param]/1): it is on the chain again, and no event is committed. -/
def State.reenter (st : State) (s : Scope) : State := { st with scopes := s :: st.scopes }

/-- The innermost scope, which `reenter` can enter again. -/
def State.innermost (st : State) : Scope := st.scopes.headD { id := ⟨0⟩, region := .ns }

/-- A using-declarator inhabiting the innermost scope binds `n` there to the declarations `named`, with
their kinds, at its locus ([basic.scope.pdecl]/4): one `usingDecl` event for each ([namespace.udecl]/1),
which a search replaces it by ([basic.lookup.general]/3). -/
def State.declareUsing (st : State) (n : String) (named : List (EventId × Kind)) : State :=
  let here := st.innermost.id
  named.foldl (fun st (x : EventId × Kind) => st.add (.usingDecl here n x.2 x.1)) st

/-- A using-declarator that is a member-declaration of class `c` with access `acc` binds `n` in the scope
of `c` to the declarations `named`, with their kinds, at its locus ([basic.scope.pdecl]/4): one
`memberUsing` event for each ([namespace.udecl]/1), which a search in the scope of `c` replaces it by
([basic.lookup.general]/3). It declares no member ([class.mem.general]/4). -/
def State.declareMemberUsing (st : State) (c : ClassId) (acc : Access) (n : String) (named : List (EventId × Kind)) : State :=
  named.foldl (fun st (x : EventId × Kind) => st.add (.memberUsing c acc n x.2 x.1)) st

/-! ### Classes and enumerations as entities (MODEL.md 3)

The parser decides the ID of a class or an enumeration from its key before it stores the ID
anywhere (E1): equal keys declare one entity ([basic.scope.scope]/4, [basic.link]/8), so a
declaration gets the entry of the table whose key it has, or else a new one. -/

/-- The key of a class or an enumeration named `n` whose target scope is the innermost scope
([basic.scope.scope]/2): a member of the class whose scope that is ([class.mem.general]/3), or of
that namespace or block scope; unnamed (`n` empty), by the event of its first declaration, the next
event committed here. -/
def State.keyHere (st : State) (n : String) : ClassKey :=
  if n == "" then .unnamed ⟨st.len⟩
  else match st.innermost.region with
    | .cls c | .complete c => .member c n
    | _ => .named st.innermost.id n

/-- The same key, for an enumeration. -/
def ClassKey.toEnum : ClassKey → EnumKey
  | .named s n => .named s n
  | .member c n => .member c n
  | .unnamed e => .unnamed e

/-- The class a declaration with key `k` declares, and the state with the table after it. -/
def State.declareClassKey (st : State) (k : ClassKey) : State × ClassId :=
  let (t, c) := st.classes.declare k
  ({ st with classes := t }, c)

/-- The enumeration a declaration with key `k` declares, and the state with the table after it. -/
def State.declareEnumKey (st : State) (k : EnumKey) : State × EnumId :=
  let (t, e) := st.enums.declare k
  ({ st with enums := t }, e)

/-- Whether a class has key `k`, as an enumeration would have it: they would be one entity
([basic.link]/8). -/
def State.classHasKey (st : State) (k : ClassKey) : Bool := st.classes.contains k
def State.enumHasKey (st : State) (k : EnumKey) : Bool := st.enums.contains k

/-- Opens the block scope of the substatement of a `for` statement, or of the compound-statement of
a function body, whose declarations also conflict with those of its parent scope, the
init-statement's or the function parameter scope ([basic.scope.block]/1, /2). -/
def State.enterGuarded (st : State) : State :=
  { st.add (.scope .block true) with scopes := { id := ⟨st.len⟩, region := .block, guard := true } :: st.scopes }

/-- After a scope that was entered from `outer` ends: the scopes and the access context of `outer`,
and the log and the tables of `inner`, which only grew. -/
def State.after (outer inner : State) : State :=
  { outer with log := inner.log, classes := inner.classes, enums := inner.enums, namespaces := inner.namespaces,
               anonMembers := inner.anonMembers, memberFns := inner.memberFns }

/-- The context without the innermost scope: for a lookup that ignores it, as that of a
mem-initializer-id ignores the constructor's parameters ([class.base.init]/2). -/
def State.withoutInnermost (st : State) : State := { st with scopes := st.scopes.drop 1 }

/-! ### Namespaces (MODEL.md 2.1, 3)

A named namespace is an entity whose ID the parser decides from its key, the scope of the namespace
its definition inhabits and its name ([namespace.def.general]/2). The definition that introduces
the name binds it there to a declaration of kind `nspace`, which records the namespace and its
scope, and opens that scope with the next event; a definition that extends the namespace enters
the same scope again without an event, as a function body enters its function parameter scope
again ([basic.scope.namespace]/1: the scope includes the namespace-body of every definition). So
the declarations of every part of a namespace are bound in one scope, and a search of it reads
one `names` read. The global namespace has no declaration ([basic.namespace.general]/3): its scope
is the one the log's first event opens. -/

/-- The region of scope `s`, from the event that opened it. -/
def State.regionOf (st : State) (s : ScopeId) : Option Region :=
  match st.log.lookup ⟨s.val⟩ with
  | some (.scope r _) => some r
  | _ => none

/-- The scope of the namespace `s` and those of the namespaces enclosing it, innermost first, the
global scope last; `s` is a namespace scope. -/
def State.nsScopes (st : State) : Nat → ScopeId → List Scope
  | 0, _ => []
  | fuel + 1, s =>
    match st.regionOf s with
    | some (.namedNs ns) =>
      { id := s, region := .namedNs ns } ::
        (match st.namespaces.get? ns with
         | some (.named p _) | some (.unnamed p) => st.nsScopes fuel p
         | none => [])
    | _ => [{ id := s, region := .ns }]

/-- The innermost namespace scope on the chain. -/
def State.innermostNs (st : State) : Scope :=
  (st.scopes.find? fun s => match s.region with | .ns | .namedNs _ => true | _ => false).getD { id := ⟨0⟩, region := .ns }

/-- Whether the innermost namespace scope of the chain contains the scope of the namespace `s`
([expr.prim.id.qual]/3: a declaration that uses a declarative nested-name-specifier inhabits a
scope that contains the entity it redeclares). -/
def State.encloses (st : State) (s : ScopeId) : Bool :=
  (st.nsScopes 1000 s).any (·.id == st.innermostNs.id)

/-- The scopes in which the portion of a declaration after a declarator-id or class-head-name that
names a member of the namespace `s` is looked up ([basic.scope.namespace]/1): the scope of `s`,
then those of the namespaces enclosing it, up to the innermost namespace scope of the chain, which
contains it ([expr.prim.id.qual]/3); each entered again, without an event. -/
def State.inNamespace (st : State) (s : ScopeId) : State :=
  let here := st.innermostNs.id
  ((st.nsScopes 1000 s).takeWhile (·.id != here)).reverse.foldl (fun st sc => st.reenter sc) st

/-- The namespace scope of class `c`'s key, through the classes it is a member of: the target scope
of the outermost of them, if that is a namespace scope (MODEL.md 3). -/
def State.classNsScope (st : State) : Nat → ClassId → Option ScopeId
  | 0, _ => none
  | fuel + 1, c =>
    match st.classes.get? c with
    | some (.member o _) => st.classNsScope fuel o
    | some (.named s _) =>
      match st.regionOf s with
      | some .ns | some (.namedNs _) => some s
      | _ => none
    | _ => none

/-- The scopes of the namespaces enclosing the namespace whose scope is `s`, innermost first, the
global scope last: the `encl` of a using-directive that nominates it. -/
def State.enclosingNs (st : State) (s : ScopeId) : List ScopeId := ((st.nsScopes 1000 s).drop 1).map (·.id)

/-- A using-directive inhabiting the innermost scope that nominates the namespace `ns` whose scope is
`s` ([namespace.udir]/1); `isInline` for the one implicitly inserted for an inline namespace
([namespace.def.general]/6). -/
def State.usingDirective (st : State) (ns : NsId) (s : ScopeId) (isInline : Bool := false) : State :=
  st.add (.usingDirective st.innermost.id ns s (st.enclosingNs s) isInline)

/-- Introduces `n` as a namespace-name into the innermost scope, a namespace scope, and enters the
namespace's scope ([namespace.def.general]/2): the namespace of key `named(scope, n)`, the
declaration binding `n` to it, then its scope, which the next event opens; an inline namespace
(/4), then the using-directive implicitly inserted into the enclosing namespace (/6), which records
that it is inline. -/
def State.introduceNamespace (st : State) (n : String) (isInline : Bool := false) : State × NsId :=
  let here := st.innermost.id
  let (t, ns) := st.namespaces.declare (.named here n)
  let st := { st with namespaces := t }
  let st := st.add (.decl here n (.nspace ns ⟨st.len + 1⟩))
  let sc : Scope := { id := ⟨st.len⟩, region := .namedNs ns }
  let st := st.add (.scope sc.region false)
  let st := if isInline then st.add (.usingDirective here ns sc.id (st.enclosingNs sc.id) true) else st
  ({ st with scopes := sc :: st.scopes }, ns)

/-- Introduces the unnamed namespace of the innermost scope, a namespace scope, and enters its scope
([namespace.unnamed]/1): the namespace of key `unnamed(scope)`, its scope, which the next event
opens, then the using-directive that nominates it in the enclosing namespace, `isInline` if the
definition is inline. No name is bound: the unique identifier is not a name of the program. -/
def State.introduceUnnamed (st : State) (isInline : Bool) : State × NsId :=
  let here := st.innermost.id
  let (t, ns) := st.namespaces.declare (.unnamed here)
  let st := { st with namespaces := t }
  let sc : Scope := { id := ⟨st.len⟩, region := .namedNs ns }
  let st := st.add (.scope sc.region false)
  let st := st.add (.usingDirective here ns sc.id (st.enclosingNs sc.id) isInline)
  ({ st with scopes := sc :: st.scopes }, ns)

/-- The directive the definition that introduced the namespace `ns` inserted in its enclosing
namespace whose scope is `p`, if it inserted one: whether `ns` is inline ([namespace.def.general]/4,
/6), by the read `.directives p`. -/
def State.insertedDirective (st : State) (p : ScopeId) (ns : NsId) : Option (ScopeId × Bool) :=
  (st.answer (.directives p)).findSome? fun e => match e.2 with
    | .usingDirective _ m t _ i => if m == ns then some (t, i) else none
    | _ => none

/-- Whether the namespace `ns` is inline: its first definition was ([namespace.def.general]/4), as the
directive it inserted into its enclosing namespace records. -/
def State.isInlineNs (st : State) (ns : NsId) : Bool :=
  match st.namespaces.get? ns with
  | some (.named p _) | some (.unnamed p) => ((st.insertedDirective p ns).map (·.2)).getD false
  | none => false

/-- S62: whether the scope `sc` is the scope of the namespace `std` of the global namespace ([namespace.std]), by the key of
its namespace (no read). -/
def State.isStdScope (st : State) (sc : Scope) : Bool :=
  match sc.region with
  | .namedNs ns => st.namespaces.get? ns == some (.named ⟨0⟩ "std")
  | _ => false

/-- S62: whether the namespace `std` of the global namespace has been declared, by its key (no read). -/
def State.stdDeclared (st : State) : Bool := (st.namespaces.find? (.named ⟨0⟩ "std")).isSome

/-- Whether the namespace whose scope is `s` has internal linkage ([basic.link]/4): it is an unnamed
namespace or declared, directly or indirectly, within one. -/
def State.internalNs (st : State) (s : ScopeId) : Bool :=
  (st.nsScopes 1000 s).any fun sc => match sc.region with
    | .namedNs ns => match st.namespaces.get? ns with
      | some (.unnamed _) => true
      | _ => false
    | _ => false

/-- The scope a declaration's event binds its name in. -/
def State.declScope (st : State) (e : EventId) : Option ScopeId :=
  match st.log.lookup e with
  | some (.decl s _ _) => some s
  | _ => none

/-- The classes enclosing `c`, from `c` outwards ([class.nest]). -/
def State.enclosing (st : State) : Nat → ClassId → List ClassId
  | 0, _ => []
  | fuel + 1, x => x :: ((st.outerClass x).map (st.enclosing fuel)).getD []

/-- The scopes in which the portion of a declaration after a declarator-id naming a member of class
`c` is looked up ([basic.scope.class]/1): the scope of `c`, then those of the classes it is nested
in, then those of the namespaces enclosing them ([basic.scope.namespace]/1, `inNamespace`); and
their private and protected members can be named ([class.access.nest]/1). -/
def State.inClass (st : State) (c : ClassId) : State :=
  let st := match st.classNsScope 1000 c with
    | some s => st.inNamespace s
    | none => st
  (st.enclosing 1000 c).reverse.foldl (fun s x => s.enter (.cls x)) st

/-- The access regions of a member of class `c`: those of the class and of the classes enclosing it
([class.access.nest]/1), without their scopes. -/
def State.accessOf (st : State) (c : ClassId) : State :=
  { st with access := st.enclosing 1000 c ++ st.access }

/-- Whether member `n` of class `c`, designated in `c`, can be named here. -/
def State.memberAccessible (st : State) (c : ClassId) (n : String) : Bool :=
  Query.run st.answer (memberAccessibleQ { scopes := st.scopes, access := st.access, any := st.any, lookup := .unqual } c n)

/-- Whether the member type `n` of class `c` that a type-only lookup finds can be named here. -/
def State.memberTypeAccessible (st : State) (c : ClassId) (n : String) : Bool :=
  Query.run st.answer (memberAccessibleQ { scopes := st.scopes, access := st.access, any := st.any, lookup := .unqual } c n true)

/-- S61: whether the member type `n` a type-only search in class `c` finds can be named at point `p` of the log in the
access context `access` ([class.access.base]/5), as `State.memberTypeAccessible` judges it for the parser. -/
def memberTypeAccessibleAt (log : Log) (p : Nat) (access : List ClassId) (c : ClassId) (n : String) : Bool :=
  (State.at log p access).memberTypeAccessible c n

/-- The declarations of the lookup set of `n` in class `c` that cannot be named here (`inaccessibleQ`). -/
def State.inaccessible (st : State) (c : ClassId) (n : String) : List EventId :=
  Query.run st.answer (inaccessibleQ { scopes := st.scopes, access := st.access, any := st.any, lookup := .unqual } c n)

/-- The log in its text form, one event a line, in the order of commit, with each event's ID. -/
def State.printLog (st : State) : String :=
  String.join (st.log.reverse.map fun p => s!"{p.1.val} {p.2.print}\n")

end Cxx.Lookup
