# kijun: mathematical model

The definitions that `DESIGN.md` relies on, stated as mathematics. Each block is
tagged:

- **[D]** the draft says this; the rule is cited.
- **[I]** our interpretation where the draft is silent or ambiguous. Each is a
  policy entry.
- **[P]** taken from a published formal model, named in "Prior models".

Lemmas marked **(proved)** are machine-checked in Lean 4 under `formal/`
(`lake build`). A proof covers the abstract statement only: that the C++ rules
are instances of it is still a claim made here in prose. Any other lemma is a
proof obligation.

## 1. What a conforming compiler is

**[D]** [intro.abstract], [intro.compliance.general]. A policy `π` fixes every
implementation-defined parameter and so one instance `M_π` of the abstract
machine. For program `P` and input `i`:

```
Exec(M_π, P, i)   set of executions (nondeterministic: unspecified behavior)
UB(e)             undefined operations in execution e
CP(e)             observable checkpoints in e
hb                happens-before on the operations of e
dp(e) = { O | for all U in UB(e): exists C in CP(e). O hb C and C hb U }     defined prefix
obs(x)            observable behavior: volatile accesses, file data, interactive I/O order
```

Execution requirement, for a program with no rule violations:

```
Conf(Impl, P) iff for all i, for all b in Obs(Impl(P), i):
    exists e in Exec(M_π, P, i).
        (UB(e) = {} and b = obs(e))
     or (UB(e) != {} and exists b'. b = obs(dp(e)) ++ b')
```

Translation requirement. Partition programs by the rules they violate:

```
V_ndr(P)   P violates a rule marked "no diagnostic required"
V_diag(P)  P violates a diagnosable rule
            V_ndr(P)                  => no requirement at all
not V_ndr(P) and V_diag(P)            => at least one diagnostic
not V_ndr(P) and not V_diag(P)        => accept and satisfy Conf, unless a limit is exceeded
never accept: #error, a failed static_assert, a terminating contract violation in a
              manifestly constant-evaluated context
```

**[P]** This is CompCert's `behavior_improves` with the prefix taken in `hb`
order instead of trace order.

## 2. Translation state

### 2.1 Points, events, state

```
Pt   = (Unit x Nat) u Syn          program points; Syn = synthesized points   [expr.const.reflect]/1
Ev   = kind x Pt x payload         kind in {decl, complete, implicit-def, inst, def-answer, inject, import}
Log  = e_1 e_2 ... e_n             append-only
S(t) = {e_1, ..., e_t}             t1 <= t2  =>  S(t1) subset of S(t2)                 (monotone)
```

The order of the log is commit order. It is unrelated to the order of points:
an event can carry a point earlier than events committed before it
([temp.point]/4).

**[I]** The language subset's log (`schema/events.schema`) refines `decl` and `complete` into the
events the parser commits, and adds the scopes they name:

```
scope(region, guard)            a scope is entered; its ID is the event's    [basic.scope.scope]/1
decl(scope, name, kind)         a name is bound in a namespace, block or enumeration scope, at its locus
member(class, access, name, kind)   a member is declared                         [class.mem.general]/3
classDecl(class, name, union, outer) a class is declared                         [class.pre]/1
define(class, base, final, head)    its definition begins, declaring its injected-class-name [class.pre]/2
complete(class)                 its closing brace                            [class.mem.general]/8
enumComplete(enum)              after its enum-base if the underlying type is fixed, else its
                                closing brace                                [dcl.enum]/6
usingDecl(scope, name, kind, target)
                                a using-declarator inhabits scope and binds name there, at its locus,
                                naming the declaration target, of kind kind; one for each declaration it
                                names                                      [namespace.udecl]/1
memberUsing(class, access, name, kind, target)
                                a member using-declarator of class, with access, binds name in its
                                scope, naming the declaration target, of kind kind; one for each
                                declaration it names                        [namespace.udecl]/3
usingDirective(scope, ns, nsScope, encl, isInline)
                                a using-directive inhabits scope and nominates the namespace ns,
                                whose scope is nsScope, inside the namespaces whose scopes are
                                encl (innermost first, the global scope last) [namespace.udir]/1
```

A scope's region is the namespace scope of the global namespace, that of a named namespace, a block
scope, a class scope, a complete-class context, an enumeration scope, or a function parameter scope
([basic.scope.param]/1), which the function body enters again without a new event.

**[I]** (S24) Namespaces follow the second of the two patterns the log has for a scope that a
construct enters more than once, that of the function parameter scope, not that of the class scope
(which the parser opens anew, a `scope` event each time, for each complete-class context and each
out-of-class definition, and names by its class): the namespace scope of a named namespace includes
the namespace-body of every definition of the namespace ([basic.scope.namespace]/1), so it is one
scope with one `ScopeId`, the event its first definition commits, and each later definition enters
that same scope again without an event (`State.reenter`). The definition that introduces the name
([namespace.def.general]/2) commits two events:

```
decl(A, N, namespace(ns, s))    N is bound in the scope A of the enclosing namespace to the
                                namespace ns, whose scope is s, the next event  [basic.scope.pdecl]/15
scope(namespace(ns), false)     its namespace scope opens (event s)              [basic.scope.namespace]/1
```

so the declarations of every part of a namespace are `decl` events of one scope, a search of the
namespace is one `names` read, and the keys that name a target scope by its `ScopeId` (section 3)
give one entity for declarations in two parts. The parser finds the scope to enter again by the
lookup of the identifier in the enclosing namespace's scope, whose answer, the `decl` event, records
it; nothing else records which definitions a namespace has. The global namespace has no declaration
([basic.namespace.general]/3): its scope is the one the log's first event opens, with the region
`namespace` as before, so the logs of programs without a namespace-definition are unchanged.

**[I]** (S25) A using-directive is an event of its own at its point, `usingDirective`, which inhabits the
innermost scope (a namespace or a block scope, [namespace.udir]/2), so which directives precede a point
and which scope each inhabits are read from the log as declarations are, by the read `directives(s)`
(section 5). The directives the draft inserts implicitly are such events too, committed by the
definition that introduces the namespace: an unnamed-namespace-definition is `inline`(opt) `namespace
unique { }`, `using namespace unique;`, `namespace unique { body }` ([namespace.unnamed]/1), so its first
definition commits `scope(namespace(ns))`, then `usingDirective(A, ns, s, ...)` in the enclosing
namespace A, and binds no name (the unique identifier is not a name of the program); an inline
namespace's directive "is implicitly inserted into the enclosing namespace as for an unnamed namespace"
([namespace.def.general]/6), so an inline named namespace's first definition commits its `decl`, its
`scope`, then the directive, with `isInline`. A directive records the scopes of the namespaces
enclosing the one it nominates (`encl`), which say which scopes contain that namespace
([basic.lookup.unqual]/2: "each namespace contained by S"), so the search reads no table; the parser
computes them from the table of namespaces when it commits the event, and they never change. A later
unnamed-namespace-definition of the same scope commits no second directive: the first precedes every
point the second's would, inhabits the same scope and nominates the same namespace, so no lookup
changes. The inline namespace set of a namespace ([namespace.def.general]/7) is then the transitive
closure of the namespaces its scope's directives with `isInline` nominate. A namespace alias is a `decl`
of the kind `namespaceAlias(ns, s)`, the namespace it denotes and its scope ([namespace.alias]/3, /4),
which introduces no entity (section 3).

**[I]** (S26) A using-declarator ([namespace.udecl]) is a declaration that binds its terminal name in the
scope it inhabits, at its locus, immediately after it ([basic.scope.pdecl]/4), and introduces no entity
(section 3): the name "is bound to the using-declarator, which is replaced during name lookup with the
declarations it names" (/2, note; [basic.lookup.general]/3). It commits one event of its own for each
declaration it names, `usingDecl(scope, name, kind, target)`: the scope it inhabits, its name, and the
named declaration's event and kind, the set being fixed at the using-declarator (/9: "does not name
declarations added to the namespace after it"). The read `names(s, n)` is answered by these events as by
the `decl`s of `n` in `s` (the schema lists both alternatives for the read, so `matches` is generated with
them), so no new read is needed and a search of a scope reads its using-declarators where it reads its
declarations. An event of its own rather than a `decl` with a new kind because the kind would have to
hold the declarations it names with their kinds, a list of kinds inside a kind (the hand-written `Kind`
has no lists, and a nested list has no flat C++ record), and because a `decl` binds a name to the
declaration that event is, which every reader of `decl` assumes (`declScope`, the keys of variables, the
binding of `Ref`s); one event per named declaration rather than one with a list so that the search reads
each named declaration's kind where it reads a declaration's, the replacement being the event's `target`
in place of its own ID. Every other event prints as before, and the log of a program without a
using-declaration is unchanged.

**[I]** (S27) A using-declarator that is a member-declaration ([namespace.udecl]/3) commits one event of its
own for each declaration it names, `memberUsing(class, access, name, kind, target)`: the class, the access
of its member-declaration (/16), its name, and the named declaration's event and kind, at its locus
([basic.scope.pdecl]/4). The read `member(class, name)`, which a search in the class's scope makes, is
answered by these events as by the class's `member` events of the name (the schema lists both alternatives
for the read), so a class search reads its using-declarators where it reads its members, and no new read
is needed. Keyed by the class, not by a `ScopeId` as `usingDecl` is, because a class's members are keyed by
its `ClassId` (a class scope is opened anew, with a new `scope` event, for each complete-class context and
each out-of-class definition, so its scopes are many and its members one set), and a separate event rather
than a `member` with a new kind because a using-declaration declares no member ([class.mem.general]/4):
every reader of `member` takes the event for a member of the class (`declaredAccess`, the binding of member
entities, `enumScopeOf`). The log of a program without a member using-declaration is unchanged.

**[I]** (S29) A using-declarator that names a constructor ([class.qual]/1: the search in the class `C` its
nested-name-specifier names finds `C`'s injected-class-name, the parser's `namesCtor` with the lookup `.own C`)
commits no event. It "declares that the class inherits the named set of constructor declarations"
([namespace.udecl]/2) and binds no name (/2's note binds the unqualified-id only "otherwise"), so no search
may find it, and no read needs answering: constructors themselves have no events (section 3), the set named
is that of the nominated base class's constructors when the class is complete (/13 with [class.qual]/1), and
semantic analysis takes the using-declarator from the class's definition (`ClassDef.inherits`) at its closing
brace. A search for `B` in `D` after `using B::B;` finds `B`'s injected-class-name through the base class, as
before. The log of every program is unchanged.

**[I]** (S30) A using-declarator that names `operator=` ([namespace.udecl]/1: its unqualified-id is that
operator-function-id) commits no event either, though it binds the name (/2, note). The set it names is the
result of the search for `operator=` in its base class `B` ([class.member.lookup]), and that search finds `B`'s
implicitly declared copy and move assignment operators ([class.copy.assign]/2, /4; [special]/1), which have no
events (the table of functions holds them, section 3), so the log cannot answer it: a `memberUsing` event for
each declared `operator=` of `B` the log has (option (a) of the plan) would record a part of the set, nothing
for a `B` that declares none, and the parser's class search would there go on to `B`'s base classes, whose
operators `B`'s implicit ones hide. Nothing in the subset searches `operator=` in the log: `x = y` takes its
candidates from semantic analysis's records of complete classes ([over.match.oper]/3, section 7), `operator=`
named explicitly is not in the subset, and the out-of-class definition of an assignment operator finds its
declaration by its key (section 3). So the parser records the using-declarator on the class's definition
(`ClassDef.assignUsings`, `AssignUsing`: the base class, the access, the line), after checking that its
nested-name-specifier names a base class (/3); semantic analysis takes the set from the complete base class at
the closing brace (`ClassInfo.assignSet`, `namedAssigns`) and checks /8, /11 and /14 there. Events for implicitly
declared members (option (c)) would change every program's log. The log of every program is unchanged.

**[I]** (S35) A using-enum-declaration ([enum.udecl]) "is equivalent to a using-declaration for each
enumerator" (/2), so it commits what those using-declarations would: for each enumerator `a` of the
enumeration its using-enum-declarator designates, in the order of the enumerator-list, the events of the
using-declarator `E::a`, whose lookup is the search of the enumeration's scope (`inScope`), so it names the
enumerator's declaration in that scope: one `usingDecl` event at namespace or block scope, one `memberUsing`
event with the access of its member-declaration in a class. No event kind or field is new: nothing tells these
using-declarators from those of a using-declaration, and none needs to (/8 counts them alike, the messages are
those of the equivalent using-declarators). Their loci are immediately after the using-enum-declaration
([basic.scope.pdecl] gives a using-enum-declaration no locus of its own; [I] each equivalent using-declarator's,
/4, there, nothing being between them). The parser keeps no table of names, so the enumerators come from the
log through a new read, `declsIn(s)`, answered by the `decl` events of the enumeration's scope `s` (section 5),
which the lookup `enumerators(s)` makes (section 2.3). An enumeration without enumerators commits nothing. The
log of a program without a using-enum-declaration is unchanged.

**[D]** (S41) A static_assert-declaration ([dcl.pre]/1, /13) commits no event: it declares no name and no entity,
no lookup can find it, and nothing later depends on it except through the program being ill-formed when it fails.
Its constant-expression's names are classified at its point as any expression's (their reads are recorded), and in
a class it is checked by semantic analysis at its place among the members (`ClassDef.asserts`, as
`MethodDef.place`), so it sees the members declared before it (it is not a complete-class context,
[class.mem.general]/8). Every log of a program without one is unchanged, and one with one gets the reads of its
expression only.

**[D]** (S79) A selection or iteration statement introduces a block scope ([basic.scope.block]/1); the parser enters it as an
event of its own only where something can inhabit it: a `for` statement (as before), and an `if`, `while` or `switch` statement
with an init-statement or a condition-declaration (`ownScope`, decided before the `(`'s tokens are parsed: a `;` closing an
init-statement before the condition's `)`, `initFollows`, or a condition-declaration's shape, `condDeclFollows`). Its substatements
are then entered as guarded scopes (`subG`, `enterGuarded`: [basic.scope.block]/2, the draft's `if (int x = f()) { int x; }`, the
else branch too), a substatement that is a block having only that scope. An `if`, `while` or `switch` statement without them keeps
S78's scopes, so the log of every earlier program is unchanged (the snapshot: no log differs but those of the programs S79 lifts);
considered: entering the scope for every such statement, which changes every log with an `if`, `while` or `switch` and gives the
substatements a parent scope nothing inhabits. A condition-declaration ([stmt.pre]/1) is one variable's declaration in that scope:
its `decl` event at its locus after the complete declarator ([basic.scope.pdecl]/1), as any block variable's, no new event, read or
schema field. The parser chooses it by shape ([stmt.pre]/7: `condDeclFollows`, a decl-specifier-seq, a declarator with a
declarator-id and a brace-or-equal-initializer's `=` or `{`; S47's machinery, names only as type names or not, [stmt.ambig]/3),
never by trying an expression and catching its error; where the expression is ill-formed and a declarator follows a
decl-specifier-seq, the condition-declaration's message is given instead (`int x)`, `int x(3))`). It is a `Cond` of the syntax tree
([D]: `Cond.expr` or `Cond.decl` with the `VarDecl` and an id-expression naming the variable, whose lookup set is the
declaration's event, built by the parser without a lookup; considered: an `Option VarDecl` beside the expression, which allows a
declaration without its name, and the parser's desugaring of every statement into a block, which cannot express a loop's
per-iteration scope).

A scope is an event so that a declaration can name the scope it inhabits without a second
counter. In the subset every point is in one unit and no event carries an earlier point, so
`precedes(X, p)` is `X` before `p` in the log, the state at `p` is `S(p)`, and the scope chain σ at
`p` says which scopes a search visits. A parse hypothesis that fails commits nothing
(DESIGN.md, "Speculation").

### 2.2 Declaration properties carried by events

```
attach(D)   module D is attached to                          [module.unit]/7
link(D)     in {none, internal, module, external}            [basic.link]
tulocal(D)  bool                                             [basic.link]/15, /16
disc(D)     bool, D is discarded                             [module.global.frag]/3
priv(D)     bool, D is in a private-module-fragment
```

### 2.3 Contexts and the three visibility relations

```
C = (p0, Π, σ, α, τ)      lookup point, point set, scope chain, access context, template context
```

**[D]** `Π` is the instantiation context: the least set of points closed under
the rules of [module.context]/2 to /7. Outside instantiation, `Π = {p0}`.

**[D]** Three different relations; no single "visible" exists.

```
precedes(X, p)        [basic.lookup.general]/2, p in unit L:
     locus(X) before p in L
  or (X inhabits a class scope and reach_from(X, p))
  or X is in a unit D imported before p, X is after D's module-declaration and not priv(X),
     and (X is exported, or (D and L are in the same module and link(X) != internal
                             and X is not in an internal-linkage namespace))

reach_from(D, p)      [module.reach]/3:
     (p not in Syn and (D before p in the same unit
                        or (not disc(D) and unit(D) reachable from p and not priv(D))))
  or (D is the injected declaration whose synthesized point is p)

reach(D, C)   = exists p in Π. reach_from(D, p)                    [module.reach]/4
adl_vis(D, C) = union over p in Π of the rule of [basic.lookup.argdep]/4, with its exclusions
```

**[D]** Lookup is a search from one point ([basic.lookup.general]/3):

```
search(S, N, p) = { X | precedes(X, p) and N is bound to X in scope S }
unqual(S, p)    = search(S, N, p) u (searches of namespaces contained by S nominated by
                  using-directives active in a scope between p and S)
                  if nonempty, else unqual(parent(S), p)           [basic.lookup.unqual]/2
```

**[I]** (S24, S25) In the subset the chain σ holds the scopes the point is in, from the innermost: block,
function parameter and class scopes, the scope of each enclosing namespace, the global scope last.
Unqualified lookup is `unqualQ` (`Lookup.lean`), [basic.lookup.unqual]/1 and /2 as written: for each
scope S of the chain from the innermost, the unqualified search of S is the search of S and the
searches of each namespace contained by S (its scope is S or `encl` of the directive holds S) that is
nominated by a using-directive active in a scope U between the point and S; a directive is active in U
at the point if it precedes the point and inhabits U or the scope of a namespace nominated by a
directive active in U (/1), which `activeFrom` closes transitively from the `directives(U)` reads, each
scope's read once, so a cycle of directives ends. The directives of the scopes passed accumulate
(`pending`), only namespace and block scopes being read (no directive inhabits another,
[namespace.udir]/2); a namespace searched for an inner S, having found nothing, is not searched again
for an outer one, nor is S searched again when a directive nominates it. If the searches find nothing
the lookup goes on to the parent scope. The note of [namespace.udir]/3 ("as if declared in the nearest
enclosing namespace which contains both the using-directive and the designated namespace") follows from
/2 for a directive that inhabits a scope of the chain; for one active transitively, /2 searches the
nominated namespace with the innermost scope of the chain that contains it, whatever the scope of the
directive that made it active, and so do Clang and GCC (`udir-nominated-not-contained.cpp`). The
results of the searches of one unqualified search are united (`unite`) without discarding across
searches: [basic.lookup.general]/4 discards classes and enumerations within a search (`declOf`), and
"class and enumeration declarations are not discarded because of other declarations found in other
searches" ([namespace.qual]/4, note). By [basic.lookup.general]/1 the declarations found are an overload
set if they all denote functions, and otherwise ambiguous unless they all denote one entity: the parser
decides what it can tell from the kinds (two types are one entity when they are one type, a typedef-name
denoting its type; two namespace-names when they denote one namespace, an alias its namespace; a type
or a namespace with anything else, two others, are ambiguous: `Found.nsAmbiguous`, ill-formed where the
name is used); declarations of neither kind found by several searches are all handed to semantic
analysis, which knows which are functions (`Env.ambiguousRef`: a variable, an enumerator or a parameter
with any other declaration is ambiguous). With no using-directive in the log, `unqualQ` is S24's
`searchChain`, the search of each scope in turn (`Formal/Lookup.lean`, `unqualQ_none`,
`classify_unqual_none`: S24's [I] as a theorem).

Qualified lookup in a namespace N is `qualNs` ([namespace.qual]/1): the searches of N's scope and of the
scope of every element of N's inline namespace set (`inlineSet`, by the directives with `isInline`,
[namespace.def.general]/6, /7: "will include members of the inline namespace even if there are
declarations of that name in the enclosing namespace", so `N::x` finding `N::x` and `N::I::x` is
ambiguous), and if they find nothing the qualified lookups in each namespace nominated by a directive
that inhabits N or an element of its inline namespace set (in the log up to the point, so preceding it),
the results of all united. A namespace in which a qualified lookup has already been made is not entered
again ("if a using-directive refers to a namespace that has already been considered, it does not affect
the result", the note; /3's cycle of A and B), and every scope's search is made once, a second request
taking its recorded result (`searchAll`), so the semantics is that of the recursion of /1 with each
namespace searched at most once (`Formal/Lookup.lean`, `qualNs_ok`); with no directives it is S24's
search of N's scope (`classify_inNs_none`). The lookup `nominable(s)` is the searches of N and of its
inline namespace set without directives: the declarations nominable in N ([basic.scope.scope]/7), to
which a qualified declarator-id or class-head-name corresponds ([dcl.meaning.general]/3, [class.pre]/3)
and in which a namespace-definition's identifier is looked up ([namespace.def.general]/2). In a
using-directive and a namespace-alias-definition the lookups of the namespace-name and of the names of
its nested-name-specifier consider only namespace names ([basic.lookup.udir]/1): the lookup `nsName`,
unqualified, and `inNs(s, ns)`, the filter `Want.ns` beside `nested`. After the declarator-id of a
declaration whose declarator-id is qualified, or the class-head-name of a class-specifier whose
class-head-name is, the declaration is in the scope of its target namespace or class
([basic.scope.namespace]/1, [basic.scope.class]/1: "whose target scope is or is contained by the scope"),
so the chain there is that scope, the scopes of the namespaces (and classes) enclosing it up to the
innermost namespace of the chain at the declaration, then the rest of the chain (`State.inNamespace`,
`State.inClass`); the namespace scopes are entered again, without events. **[I]** For a function defined
by a qualified name, the target namespace is the one whose declaration its declarator corresponds to,
which semantic analysis decides; the parser takes for the chain the scope of the first nominable
declaration it found, which differs only when N and an inline namespace of N both declare functions of
the name. The search argument-dependent lookup makes of an associated namespace is the query too, the
lookup `fnsIn(s)`, with the one read `names(s, n)`, from the point of the call (MODEL 14): a search,
which follows no directive ([basic.lookup.argdep]/4).

**[I]** (S26) Using-declarators in a single search. "If any such declaration is a using-declarator whose
terminal name is not dependent, it is replaced by the declarations named by the using-declarator"
([basic.lookup.general]/3): the search of a scope (`declsOf`, `declOf`) takes the `decl` events of the name
there and, for each `usingDecl` event, its `target` with its kind, each declaration once (two
using-declarators naming one declaration, or one naming a declaration of its own scope, give it once),
before the restriction to the declarations a lookup considers (`Want`) and the discarding of /4. So every
lookup that searches a scope sees the replacement: unqualified lookup (`unqualQ`, its searches of the
nominated namespaces included), qualified lookup in a namespace (`qualNs`: `M::x` where `M` has
`using N::x;` finds `N::x`, and [namespace.qual]/2's `BD::a`, S = {A::a, A::a}, is one declaration,
`udecl-ns-qual-bd.cpp`) and argument-dependent lookup's search of an associated namespace (`fnsIn`, a
search, [basic.lookup.argdep]/4). The declarations a using-declarator names are what a search found, so
none is a using-declarator, and the replacement is idempotent (`Formal/Lookup.lean`, `declsOf_not_using`,
`namesDecls_add`). Since S26 the discarding is /4 as written: "any declarations of classes or enumerations
are discarded if any other declarations are found", so after `using B::x; using A::x;` (a class and a
variable) the variable is found and `struct x` finds the class, in either order ([namespace.udecl]/10,
example; `udecl-var-class.cpp`); before S26 the lookup set was the declarations of the latest one's kind, a
type or not, which is the same unless a class or an enumeration is declared after a declaration of another
kind of its name in one scope, which the parser accepts since S31 (below). [I] /4 discards
classes and enumerations, not type aliases; a type alias and a declaration of another kind of its name in
one scope potentially conflict ([basic.scope.scope]/4, /6), so the reference discards every type, which
differs only in programs that are ill-formed. With no using-declarator in the log every search is S25's
(`declOf_none`, `declsOf_none`, `usingTargets_none`, in a log of distinct IDs with no class declared after
another declaration of its name in one scope). Two lookups leave the using-declarators out instead of
replacing them: the lookup of the declarations a new declaration corresponds to (`innermost`, for which
"two declarations correspond ... unless either is a using-declarator", [basic.scope.scope]/4), which reports
the declarations they name beside its answer (`Found.via`) for the checks of [namespace.udecl]/10; and the
lookup of the declarations nominable in a namespace (`nominable`), since the declaration a using-declarator
names inhabits its own target scope and the using-declarator corresponds to nothing, so `int N::f() { }`
where `N` has only `using A::f;` corresponds to no declaration nominable in N ([dcl.meaning.general]/3,
[basic.scope.scope]/7; `ill-udecl-qualified-definition.cpp`). The lookup for a using-declarator itself is
qualified lookup ([basic.lookup.qual.general]/3, [namespace.udecl]/1) in the namespace its
nested-name-specifier nominates (`inNs`), the global namespace for `::`, the class it names (`member`), or
the enumeration it names, a search of the enumeration's scope (the lookup `inScope(s)`; the scope is the
enumeration scope its enum-specifier opened after declaring its name, `enumScopeOf`, read from the log as
`regionOf` reads it, not a name lookup); its answer keeps the classes and enumerations that /4 would
discard (`Found.named`), which the using-declarator names too: "class and enumeration declarations that
would be discarded are merely ignored when checking for ambiguity" (/1), so `using B::g;` where B declares
`struct g` and `void g(char)` names both (`udecl-example-10.cpp`: `g('a')` and `struct g g1`).

**[I]** (S27) Member using-declarators in a class search. The search in the scope of a class `C`
([class.member.lookup]/3, a single search) replaces each of its member using-declarators of the name by the
declaration it names (`membersOf`: the `memberUsing` event's `target`, marked `viaUsing`, with the
using-declarator's access), so the declaration set of `S(N, C)` holds the named base class members with `C`
itself as the subobject: the subobjects "where declarations of these members were found (possibly via
using-declarations)" (/2). So `using B1::x;` in `D : B1, B2` decides a name the merge of the two bases would
make invalid (`mudecl-decides-ambiguity.cpp`), a class derived from `D` finds `D`'s using-declarator
(`mudecl-further-derived.cpp`), and the merge of /5 compares the declaration sets after the replacement:
`using A::s;` in two bases found through both is the one set `{A::s}` (`mudecl-same-through-two.cpp`;
`Found.sameDecls` compares sets, and the C++ mirror, whose lookup sets without using-declarators are the
members of one class, compares the sets when a using-declarator gave either, `sameDeclsOf`). Since S31 the
lookup set is [basic.lookup.general]/4's after the replacement (`keptMembers`; section 2.3, S31): a
using-declarator naming a member class beside a data member of the class, or a data member beside a member
class, in either order, gives the data member to the search and the class to a type-only one
(`mudecl-type-beside-member.cpp`, `mudecl-data-beside-class.cpp`); before S31 it kept the kind of the latest
member and the reference did not accept a type beside a non-type in a class scope. The lookup for a member
using-declarator names every declaration its search found, the classes and enumerations /4 would discard
included (`Found.named` of the class search, [namespace.udecl]/1: "merely ignored when checking for
ambiguity"), so `using B::g;` where `B` declares `struct g` and `int g(int)` names both
(`mudecl-class-and-function.cpp`). Where the declarations were found is recorded beside the set
(`Found.homes`, `Home`: each class of the subobject set in whose scope the set was found, with the
declarations a using-declarator of that class names and its access), since access control is applied to the
using-declarator, not to the declarations that replace it ([class.access.general]/4); a merge that shares a
set keeps the homes of both. The lookup of the declarations a new declaration corresponds to (`innermost`)
leaves a class's member using-declarators out, as it leaves out those of a namespace or block scope
([basic.scope.scope]/4), and reports the declarations they name (`Found.via`) for the checks of
[namespace.udecl]/8 and /10. With no member using-declarator in the log every class search is S26's
(`Formal/MemberLookup.lean`: `membersOf_none`, `homeOf_none`, `readOwnSet_none`), and a member using-declarator
contributes only the declaration it names, never itself (`membersOf_using`, `membersOf_using_only`). The
lookup for a member using-declarator is qualified lookup from its point: in the class its
nested-name-specifier names (`member`), which must be a base class of the current class unless the
declarations named are enumerators (/3: "shall either name an enumerator or have a nested-name-specifier
naming a base class"), in the enumeration it names (`inScope`; /3's `using button::up;`), or in a namespace
(`inNs`, only enumerators); every declaration named accessible (/14).

**[I]** (S31) [basic.lookup.general]/4 in every single search. "After any such restriction, any declarations
of classes or enumerations are discarded if any other declarations are found"; the note: "a type (but not a
type alias or template) is therefore hidden by any other entity in its scope". A class or an enumeration
does not correspond to a variable, a non-static data member other than of an anonymous union, an enumerator
or a function of its name ([basic.scope.scope]/4), so they may inhabit one scope in either order, in
namespace, block and class scopes. Every single search applies /4 to the declarations it found after the
replacement of using-declarators (/3) and after the restriction a lookup makes: `declOf` in namespace and
block scopes (S26), and since S31 the search in a class scope ([class.member.lookup]/3 is a single search):
`keptMembers` keeps the members of the name that are not types if there is one, else all, and `memberSet`,
`homeOf` and the member found (`memberOf`, `readOwnSet`) are those, latest first; with members of one kind
they are S30's (`Formal/Lookup.lean`, `memberSet_same`, `homeOf_same`), and the lookup set never holds both
(`Formal/MemberLookup.lean`, `keptMembers_one_kind`). A type-only lookup restricts first
([basic.lookup.general]/4: "only declarations of types ... are considered"): the class search with `typeOnly`
(`wantedMembers`) for an elaborated-type-specifier's identifier ([basic.lookup.elab]/1) and a name before
`::` ([basic.lookup.qual.general]/1), and the qualified lookups `memberTypes(c)` and `inNs(s, types)` for a
qualified terminal name of an elaborated-type-specifier ([basic.lookup.elab]/2), which finds a class or an
enumeration that a declaration of another kind hides, or nothing, which is ill-formed ("if the name lookup
does not find a previously declared type-name, the elaborated-type-specifier is ill-formed"); a name before
`::` in a class uses `memberTypes` too. So `struct x`, `struct A::x`, `struct D::x` and `x::v` find the hidden
class, and a type-only search in a class whose members of the name are all non-types goes on to its
injected-class-name and to its base classes, as /4 of [class.member.lookup] says of an empty declaration
set (`struct D::T` finds the base class's member class where `D` declares a data member `T`;
`struct S` in `S`'s scope finds the injected-class-name beside a data member `S`, [class.mem.general]/25
allowing one in a class without a user-declared constructor). The lookup of the declarations a new one
corresponds to (`innermost`) reports every declaration of the scope it found, the hidden classes and
enumerations among them (`Found.named`, in class scopes too), so a declaration of the class or enumeration
redeclares it (`hiddenType`): `struct S;` after `int S;` redeclares the class of the scope ([class.name]/2,
note; [dcl.type.elab]/2), a class-specifier defines it (once, [basic.def.odr]/2), and an enum-specifier of a
hidden enumeration's name defines it again, which is ill-formed; with no hidden class, it declares a new one.
With the class's own members of one kind its answer is S30's (`inScope_class_same`). [I] A type alias is never
legitimately hidden: it corresponds to any other declaration of its name, so none is reported. No event and
no read is new: the reads `names(scope, name)` and `member(cls, name)` answer the same events, so the reuse
theorem is unchanged (`--check-reuse`).

**[I]** (S35) The lookup for a using-enum-declarator ([enum.udecl]/1: "the set of declarations found by type-only
lookup ... for the using-enum-declarator") is type-only: `typeOnly` for an identifier, `inNs(s, types)` and
`memberTypes(c)` for a qualified one, the member enumeration's access checked as S31's elaborated-type-specifiers
check it (`State.memberTypeAccessible`), so a variable, function or data member of the enumeration's name does not
hide it (/1's example, `enum-udecl-*`; catalogue `using-enum-type-only-lookup`: GCC finds the hiding declaration),
and a typedef-name designates the type it denotes. Nothing found is ill-formed ([basic.lookup.general]/1), so is a
type that is not an enumeration (/1); a simple-template-id and a splice-type-specifier stop. Then the lookup
`enumerators(s)` of the classification query gives the enumerators of the enumeration whose scope is `s`
(`enumScopeOf`, as for `using E::a;`) with their names, in the order of the enumerator-list (`Found.enumerators`;
C++ `Found.named`, the names read from the events): every `decl` event of `s`, the one read `declsIn(s)`
(`Formal/Lookup.lean`, `enumerators_found`, `enumerators_mem`, `enumerators_complete`). The name asked is not
read. Each enumerator is then looked up as the using-declarator `E::a` (`inScope`), so every search afterwards
sees the using-declarators as S26's and S27's (`declsOf_usings_only`).

**[D]** Completeness: `complete(K, p) iff reach_from(def(K), p) or p is in a
complete-class context of K` ([class.mem.general]/11).

**[I]** [module.reach]/2 lets an implementation treat more units as reachable.
Policy: only the necessarily reachable ones.

### 2.4 Points used by a construct in a complete-class context

**[D]** For a construct at lexical point `p`, inside classes `K_1 ... K_n` of
which it is a complete-class context, outermost `K_1`:

```
search in the scope of K_j        from after(K_j)                  [class.member.lookup]/3
complete(K_j, .)                  true                             [class.mem.general]/11
completed consteval-block effects judged from after(K_1)           [lex.phases]/1, phase 7
evaluation of a default argument or default member initializer:
                                  point of the using call          [expr.const.reflect]/5
every other question              p
```

### 2.5 Evaluation contexts

**[D]** [expr.const.reflect]/5. Evaluation contexts form a stack. Each manifestly
constant-evaluated evaluation `V` starts with

```
ctx(V) = { point of evaluation of V } u { synthesized points in that point's instantiation context }
```

and grows only by the synthesized points of declarations `V` itself injects.
An inner manifestly constant-evaluated evaluation gets its own context.

## 3. Entities

**[D]** `correspond(A, B)` ([basic.scope.scope]/6) is not transitive: a
namespace `S` corresponds with both `struct S` and `int S`, which do not
correspond with each other. So "same entity" is defined on keys, not as the
closure of `correspond`.

```
key(D) =
    (attach(D), target scope entity, name, signature)       link(D) in {module, external}
    (C-linkage name)                                        [dcl.link]/7
    (unit, D)                                               link(D) in {internal, none}, unless next line
    (key(enclosing definition), ordinal of the construct    entities inside a definition that the ODR
     in that definition's token sequence)                   merges, incl. closure types  [basic.def.odr]/18

closure types additionally carry the canonical arguments of every enclosing templated
entity or alias template specialization                     [temp.alias]/5

Entity = Decl / (key equality), after the consistency checks of [basic.scope.scope]/6 pass
```

Invariant **E1**: `key(D)` is known before any ID that names `D` is stored
anywhere else. Consequence: no two entity IDs are ever unified.

**[I]** For `typedef struct { ... } T;` the key depends on `T` across translation units
([basic.link]/8: declarations of unnamed types are considered to introduce their names for linkage
purposes, [dcl.typedef]/4, [dcl.enum]/12), and the declarators follow the class body. Within one
translation unit the key does not need `T` (S38, below): every typedef declaration that defines an unnamed
class defines a new one, so `unnamed(first event)` gives exactly the entities [basic.link]/8 gives, and the
parser creates the entity at the class-head, as for every class, and decides the typedef name for linkage
purposes after the declarators, recording it beside the entity, not in its key. A second translation unit
(modules, or the linking of several) would need `T` in the key; only then must the parser read ahead over
the balanced body to the declarators, or the key be decided at the closing brace with the ID published
only then (E1). Likewise for an unnamed enumeration and its first enumerator.

**[I]** In the language subset the entities with IDs are the functions (S8), the classes and
enumerations (S10), and the variables (S11), the last two below. The table of functions,
whose entries are the keys of the schema's `Fun` node (`schema/events.schema`), indexed by `FunId`
(`formal/Cxx/Sema/Entities.lean`, `src/lang/entities.h`). The subset has one translation unit and no
modules, so a key is

```
free(name, parameter-type-list, cLinkage, ns)     a function that is not a member, of the namespace
                                                  ns, none for the global namespace ([dcl.fct]/5 for
                                                  the list; ns since S24)
method(class, name, parameter-type-list,          a member function other than a constructor or
       cv, ref-qualifier, static, move)           destructor, assignment operators included
ctor(class, parameter-type-list)                  a constructor
dtor(class)                                       the destructor
```

and two keys are of one function (`Fun.same`) when the declarations correspond
([basic.scope.scope]/4: the same parameter-type-list and, for two non-static member functions,
corresponding object parameters, /3), their target scope being the key's class or its namespace
([basic.link]/8), or when both give the name C language linkage, in whatever namespaces
([dcl.link]/7; the types must then be the same, [basic.link]/11). **[I]** (S24) `ns` is printed only
when it is present (the schema's `?~`, an optional printed only when present, as `*~` is a list
printed only when not empty), so the table of functions of a program without a namespace-definition
prints as before. The global namespace is `none` rather than an ID because it has no declaration and
so no key ([basic.namespace.general]/3); the keys of classes, enumerations and variables name it by
the `ScopeId` of its scope instead, as they name every target scope. A function's target scope is the
namespace whose scope its declaration inhabits; a function declared at block scope belongs to the
innermost enclosing namespace ([dcl.meaning.general]/3), and a definition by a qualified name
(`void N::f() { }`) to the namespace it nominates, and must have the key of a declaration nominable
there, one that precedes it and does not inhabit a block scope ([dcl.meaning.general]/3,
[basic.scope.scope]/7; catalogue `qualified-definition-block-declaration`: Clang and GCC accept one
declared only at block scope). A function with C language linkage in a named namespace and a
variable of the global scope with its name would be one entity ([dcl.link]/7): semantic analysis
rejects them in either order (catalogue `c-linkage-global-variable`, GCC). `main` is the function
`free("main", [], _, none)` ([basic.start.main]/3: the function of the global scope; `N::main` is an
ordinary function). `cLinkage` is that of the first declaration, which a
redeclaration without a linkage specification keeps ([dcl.link]/6). `move` marks the implicitly
declared move assignment operator, whose parameter `X&&` the subset has no type for. Semantic
analysis decides each declaration's function from its key before it stores the ID (E1): the first
entry whose key it has, or else a new entry at the end (`Funs.declare`). A class's member functions
that it declares get theirs at their points of declaration ([basic.scope.pdecl]/1), as analysis
reaches them among its members (`Env.declareMethod`; C++ `declareMethod`), constructors, destructors
and assignment operators included; the parser records each one's place among the data members and
nested definitions (`MethodDef.place`), since a constructor or destructor has no event. Those it
declares implicitly get theirs at its completion: the default constructor, the copy constructor, the
copy and move assignment operators and the destructor ([class.default.ctor]/1, [class.copy.ctor]/6,
[class.copy.assign]/2, /4, [class.dtor]/2). **[D]** (S21) The table is therefore in the order of the
member-specification, the functions of a nested class, declared and implicit, where that class is.
Until S20 a class decided its declared functions' IDs at its closing brace, after the functions of
the classes nested in it; a member function's record now carries its `FunId` from its point of
declaration, for calls in the class's own definition (MODEL 14), so where a member function precedes
a nested class the table's entries come in another order and the IDs printed in it (and in the
variables' `param` keys) differ. Nothing orders the IDs, and no outcome, message or event of the log
changed: in S21 the `events` output of nine programs of `tests/run` changed only in that order
(`base-access`, `base-lookup`, `base-scopes`, `complete-nested-defined-later-in-body`,
`entity-class-in-member-body`, `lookup-ccc-nested-class-later`, `nest-basic`, `nest-lookup`,
`translate-class-then-use`), identically in both implementations. `Fun.same` is not transitive (C language linkage,
ref-qualifiers), as `correspond` is not; the table only gets an entry that no earlier entry's key
corresponds to (`Reduced`), and where corresponding is not transitive the program is ill-formed or
not in the reference before an ID matters. `Formal/Entities.lean` proves that a declaration's ID names
an entry with its key and no earlier one does, that a redeclaration gets the same ID and adds no
entry, that entries never change, that the table stays reduced, and that the definition the machine
runs for a call of `f` is a definition of `f`. The table is printed after the event log
(`events` mode), and both implementations must print the same (`tests/run/events.sh`).

**[I]** Classes and enumerations are entities with IDs too (S10): the entries of the tables of the
schema's `ClassKey` and `EnumKey` nodes (`schema/events.schema`), equality-keyed tables the
generator writes (`formal/Cxx/Table.lean`, `Classes` and `Enums` in `Events.lean`; `src/lang/events.h`),
indexed by `ClassId` and `EnumId`. The parser decides each ID from the key before it stores the ID
anywhere (E1): the entry whose key equals the declaration's, or else a new entry at the end
(`State.declareClassKey`, `declareEnumKey` in `Lookup.lean`). It keeps the tables with the log in its
lookup state, so a parse hypothesis that fails drops what it declared with its events. With one
translation unit, no modules and no templates, a key is

```
named(scope, name)    a class or enumeration whose target scope is a namespace or block scope,
                      identified by the ScopeId of the event that opened it ([basic.scope.scope]/2):
                      for a named namespace, its first definition's, which every part shares
                      (section 2.1), so a class declared in one part and defined in another, or by
                      `struct N::C { ... };` ([class.pre]/3), is one class
member(class, name)   a member class or enumeration, whose target scope is the scope of `class`
                      ([class.mem.general]/3), one defined by `struct A::B { ... };` included
                      ([class.pre]/3: the target scope is the class the nested-name-specifier names)
unnamed(event)        an unnamed class or enumeration, by the event of its first declaration
```

and two declarations declare one class, or one enumeration, exactly when their keys are equal: they
then (re)introduce one name, both declaring a type, so they correspond, and have one target scope
([basic.scope.scope]/4, [basic.link]/8). A class scope is named by its class rather than by a
`ScopeId`, since the parser opens a class's scope anew for each complete-class context and each
out-of-class definition (`State.inClass`), while it opens a namespace or block scope once. The target
scope of `class-key identifier ;` is the scope it inhabits ([basic.scope.scope]/2; [dcl.type.elab]/2:
it declares the identifier as a class-name), by where it appears; an elaborated-type-specifier that
declares a class by finding nothing, whose target scope is the nearest enclosing namespace or block
scope ([dcl.type.elab]/3), stops as not in the reference yet. The event of an unnamed class's first
declaration is its `classDecl`; that of an unnamed enumeration is the first event its enum-specifier
commits, which every enum-specifier has (its `enumComplete`), so two never share it. Since S38 an unnamed
class or enumeration defined in a typedef declaration has a typedef name for linkage purposes
([dcl.typedef]/4), and its key is still `unnamed(first event)`: an unnamed class has a single definition and
so a single declaration, and two typedef declarations that would give two unnamed classes one typedef name
in one scope are ill-formed by [basic.scope.scope]/6 (two typedef-names of one name denoting different
types; `ill-typedef-linkage-retypedef.cpp`), so considering the typedef name the class's name for linkage
purposes, as [basic.link]/8 does, identifies no two classes the key keeps apart and separates none it
identifies (the [I] above). The typedef name is kept beside the entity: the parser decides it from the
declarators (`Parse.linkageName`: the first typedef-name of the declaration whose type is the class or
enumeration itself, not a pointer, array or function of it, nor since S39 `const C` (`typedef const struct {
} CT;`, `typedef struct { } const T;`: [basic.type.qualifier]/1 makes `const C` a distinct type, so /4 gives
the class none, as Clang 21 and GCC 16 do: `3$_0`, `8._anon_0`), none if there is no such declarator; C++
`Parser::aliasDeclarators`) and records it on the definition (`ClassDef.linkName` with the line of its
declarator, `EnumDef.linkName`), and semantic analysis on the entity (`ClassInfo.linkName`,
`EnumInfo.linkName`); no event, read or schema field records it, so every log is unchanged. An unnamed
enumeration with a typedef name for linkage purposes has no enumerator as one ([dcl.enum]/12). An unnamed enumeration with a first
enumerator has a name for linkage purposes, its underlying type and its first enumerator
([dcl.enum]/12), by which it is one entity across translation units; within one translation unit two
unnamed enumerations of one scope with one first enumerator are ill-formed, those enumerators being
bound in that scope to two declarations that potentially conflict ([basic.scope.scope]/6), so keying
an unnamed enumeration by its first event gives the same entities in every program the subset
accepts. A class and an enumeration with equal keys would be one entity that is a type of two kinds,
which [basic.link]/11 forbids: the parser rejects that. Where the parser also finds by lookup the
class a declaration declares (a class of the name in the scope a class-specifier or
`class-key identifier ;` inhabits, [class.pre]/3, [dcl.type.elab]/2; or the class a qualified
class-head-name designates, [class.pre]/3), the key must give that class: it checks that the two
decisions agree (`keyedClass`) and stops with an internal error if they do not. IDs grow in the order
of first declarations; nothing compares, orders or takes a minimum of them. `Formal/Entities.lean`
proves, once for all equality-keyed tables, that a declaration whose key equals an entry's gets that
entry's ID and adds no entry, that the ID a declaration gets names an entry with its key, that entries
never change, so that an ID stays valid as the table grows, and that no two entries have equal keys.
Both tables are printed after the event log (`events` mode), and both implementations must print the
same (`tests/run/events.sh`).

**[I]** (S37) The function of a local class or enumeration ([class.local]/1) is not part of its key, whose
`named(scope, name)` gives the block scope, and the log does not say which function a block scope belongs to
(a `scope` event has no parent). Semantic analysis records it where it analyzes the declaration: each class
or enumeration a statement of a function body declares (a class-specifier, `class-key identifier ;`, an
enum-specifier, unnamed ones included) and each block variable with static storage duration, with its
name, by `ClassId`, `EnumId` or the variable's event, together with the `FunId` of the function whose body
analysis is in (`Env.fnHere`, set for the bodies of functions and member functions, so for a member
function of a local class it is that member function), in the order of the declarations (`Env.locals`,
`LocalEnt`; C++ `Sema::locals`, `fnHere`). A nested class of a local class is local through its key's
`member` chain. Nothing outside a function body is recorded (`addLocal_none`). The table answers which
function's encoding begins a local entity's <local-name> and how many local entities of one name a function
has (MODEL 14, the names of `type_info` objects); nothing else reads it, and no event, read or key changed.

**[I]** Named namespaces are entities with IDs too (S24): the entries of the table of the schema's
`NsKey` node, `Namespaces`, an equality-keyed table indexed by `NsId` (`schema/events.schema`), which
the parser keeps with the log in its lookup state, as it keeps the tables of classes and
enumerations, and decides from the key before it stores the ID (E1; `State.introduceNamespace`). A
key is

```
named(scope, name)    the namespace named `name` of the namespace whose scope is `scope` (the global
                      scope for one of the global namespace)       [namespace.def.general]/2
unnamed(scope)        (S25) the unnamed namespace of the namespace whose scope is `scope`: every
                      unnamed-namespace-definition there names it   [namespace.unnamed]/1
```

The definition that introduces the name gets the entry of its key, a new one; a definition that
extends the namespace finds its declaration by the lookup of [namespace.def.general]/2 (the search of
the enclosing namespace's scope, the `innermost` classification), which records the namespace and its
scope, and the parser checks that the key gives the same namespace (`Parse.namespaceDef`, an internal
error otherwise, as `keyedClass` does for classes). The global namespace has no key and no ID
([basic.namespace.general]/3). `Formal/Entities.lean` proves that a namespace extended by a later
definition gets the ID of its first one (`namespace_extend_id`) and that a declaration in a later part
of a namespace has the key of a corresponding one in an earlier part, so gets its entity
(`later_part_class`, `later_part_fun`). The table is printed after the event log, before the tables
of classes and enumerations, only when it is not empty, by both implementations alike.

**[I]** (S25) [namespace.unnamed]/1 replaces every unnamed-namespace-definition by `namespace unique`
with one identifier `unique` per translation unit, so all those of one scope extend one namespace: its
key is the scope, `unnamed(scope)`, and the first definition there gets a new entry, each later one the
entry `find?` gives (`Formal/Entities.lean`, `unnamed_extend_id`); the subset has one translation unit,
so the unique identifier "differs from all other identifiers in the program" by having no name at all.
Whether a namespace is inline is decided by the definition that introduces it ([namespace.def.general]/4)
and recorded by the using-directive that definition inserts into the enclosing namespace (`isInline`,
section 2.1), not in the key or the table, which must not distinguish an inline definition from the
extension of one (both have one key), nor in the `decl` event, which an unnamed namespace does not
have: the directive is what makes the inline namespace's members usable in the enclosing namespace (/6)
and what the inline namespace set (/7), qualified lookup and argument-dependent lookup read, so one
event carries the fact and its effect. A definition with `inline` that extends a namespace whose
first definition had none is ill-formed (/4), checked against that directive (`State.isInlineNs`,
`State.insertedDirective`); one without `inline` extends an inline namespace and it stays inline. A
namespace alias ([namespace.alias]) is a declaration that introduces no entity: its `decl` binds the
name to the namespace it denotes, its underlying entity (/4), by that namespace's `NsId`, and the table
is unchanged by it (`namespaceAlias_table`), as by a using-directive (`usingDirective_table`). Two
declarations of a name in one scope that are a namespace-definition or alias and an alias denote one
entity when their `NsId`s are equal, and then do not potentially conflict ([basic.scope.scope]/6, its
example: `namespace B = A; namespace B = A; namespace B = B; namespace A = B;` have no effect, so the
parser commits no event for them); an alias of another namespace, a namespace-definition of an alias's
name, or a variable, function, class or enumeration of an alias's name conflicts, in either order
(`Parse.namespaceAlias`, `Parse.notNamespace`). Catalogue `namespace-alias-own-name`: Clang rejects
`namespace A = B;`.

**[I]** (S25) Linkage. An unnamed namespace and every namespace declared in it have internal linkage, and
so do the names of their members that would otherwise have external linkage ([basic.link]/4). In one
translation unit linkage is observed only through the rules that use it, and in the subset those are:
[dcl.link]/5, a linkage-specification gives C language linkage only to functions and variables whose
names have external linkage, so a function declared with `extern "C"` in an unnamed namespace has no
language linkage, its key has `cLinkage` false (`Env.internalNs`), and by [dcl.link]/7 it is not one
entity with a function with C language linkage of its name in another namespace, nor with a global
variable of its name (catalogue `c-linkage-internal`: Clang and GCC give it C language linkage, and
reject the program; possibly a Core issue); [basic.start.main]/3, an entity named `main` with C language
linkage in any namespace makes the program ill-formed, which such a function is not, and `main` in an
unnamed or inline namespace does not belong to the global scope, so it is not the main function (a
program with no other has no `main`, `ill-ns-unnamed-main.cpp`); and [class.union.anon]/2, an anonymous
union in a namespace with external linkage must be `static`, which one of an unnamed namespace need not
be: it stopped as not in the reference yet until S36, and is a namespace-scope anonymous union variable
since (section 14; catalogue `anonymous-union-unnamed-namespace`, GCC, and
`anonymous-union-internal-named-namespace` for a named namespace within an unnamed one, Clang and GCC).
Since S36 a function explicitly declared `static` has internal linkage too ([basic.link]/3), with the same
effect on [dcl.link]/5 and /7 (catalogue `c-linkage-internal-static`, GCC), and the linkage of a function
is that of its first declaration (`FunSig.internal`, [dcl.stc]/6; section 14).

**[I]** (S26) A using-declaration introduces no entity: "the unqualified-id in the using-declarator is
bound to the using-declarator, which is replaced during name lookup with the declarations it names"
([namespace.udecl]/2, note), and its names have no linkage ([basic.lookup.general]/2, note). Its events
(section 2.1) add no entry to any table (`Formal/Entities.lean`, `declareUsing_tables`), semantic analysis
of it leaves its environment unchanged (`usingDecl_env`), and a name found through it is bound to the
entity of a declaration it names, by that declaration's event (`Env.decls`, the table of functions'
`ids`; `Formal/Binding.lean`, `declOf_decls_origin`, `declOf_using_found`): a variable, function, class or
enumerator named by a using-declaration is that same entity everywhere, with its `VarId`, `FunId`,
`ClassId` or the value of its enumeration. The set is fixed at its locus (/9), by the event IDs the lookup
for it found there: overloads added to the namespace later are not named (`udecl-example-9.cpp`), but the
default arguments a later redeclaration in the namespace adds are, those of the function's declarations
whose host scope is the namespace being available to a call ([dcl.fct.default]/12, note; the subset keeps a
function's default arguments with its entry, `FunSig.defaults`; catalogue
`using-declaration-later-default-argument`: Clang rejects such a call). An enumerator named through its
enumeration (`using E::a;`, `using S::E::a;`) is named by its declaration in the enumeration's scope, which
semantic analysis binds after the enumeration's closing brace with the enumeration's type ([dcl.enum]/5;
before S26 those events were bound only inside the enumerator-list, with the enumerators' types there), so
an unscoped enumerator named through its enumeration and through the enclosing scope is one entity, the
enumerator of that name of that enumeration (`Env.oneEntity`). `extern "C"`: a using-declaration declares
no function, so [dcl.link]/7 does not see it; the declaration it names keeps its key, and a
using-declarator naming `N::f` with C language linkage beside the global `f` with C language linkage names
that one function (`udecl-c-linkage.cpp`).

**[I]** (S35) Nor does a using-enum-declaration: its using-declarators (section 2.1) name the enumerators by their
declarations in the enumeration's scope, so a name found through one is bound to the enumerator, the same entity
as through the enumeration (`E::a`) or, for an unscoped one, through the scope its name is also bound in
(`Env.oneEntity`); no table gains an entry (`Formal/Entities.lean`, `usingEnumDeclaration_tables`,
`memberUsingEnumDeclaration_tables`).

**[I]** (S27) A member using-declaration introduces no entity either and declares no member
([class.mem.general]/4): its events add no entry to any table (`Formal/Entities.lean`,
`declareMemberUsing_tables`), and a name found through it is bound to the named member's entity, with that
member's own class (`MemberFound.decl`, the entity's `owner`: `Formal/Binding.lean`, `lookupMember_bound`),
its place among that class's subobjects and its type, no new `VarId` or `FunId`. A non-static data member is
reached through the path from the class it is named in to the base class subobject that declares it, which
must be unique ([expr.ref]/9; [namespace.udecl]/15: a using-declarator designates a base class member, not a
subobject, so `using D1::i;` naming `C::i` through an ambiguous `C` makes `d.i` ill-formed,
`ill-mudecl-ambiguous-base-data.cpp`). `&D::m` has the type `int B::*` of the class of which `m` is a member
([expr.unary.op]/3; `mudecl-member-pointer.cpp`). A class's aggregate-ness and layout do not see its
using-declarations (`mudecl-aggregate.cpp`). A designator `.x` for a member a using-declarator of the class
names designates it ([dcl.init.aggr]/4: the lookup set is the one non-static data member with the one
subobject, the class, an aggregate base of itself), and its associated element is the base class subobject
on the path to the member's class (/3; catalogue `designator-base-member`, probe 3). **[I]** When that path
is not unique ("the element of T that contains M" is not one), the designator is ill-formed, as one naming
a member of more than one base class subobject; candidate Core issue.

**[I]** (S28) A member function a member using-declarator names keeps its `FunId`, its record and its
definition: a call selecting it through the using-declarator carries that ID (`Cand.m.fn`), the machine runs
that function's definition with `this` converted to its class's subobject, and no table gets an entry
(`Formal/Binding.lean`, `candidates_in_set`; `Formal/Entities.lean`, `pastUsings_point`).

**[I]** (S29) An inherited constructor is no entity of the class that inherits it: [namespace.udecl]/13 treats
the constructors a using-declarator names "as though they were constructors of the derived class" only when
looking up the derived class's constructors and forming candidates, and [class.inhctor.init]/1 speaks of "a
constructor for type `B`" invoked to initialize a `D`. The class's record lists it among its constructors
(`ClassInfo.ctors`, after its own, so their indices are unchanged) with the base class constructor's `FunId`,
parameters, `explicit`, deletedness and access and how it was inherited (`CtorInfo.inh`, `Inherited`); an
initialization selecting it carries that ID (`TExpr.inherit`, `TExpr.inherited`), the machine runs the base
class constructor's definition, and the table of functions gets no entry (`Formal/Entities.lean`:
`inheritCtors_tables`, `inheritCtors_none`, `inheritedRaw_from_base`, `inheritedOf_from_base`).

**[I]** (S30) An assignment operator a using-declarator names is no entity of the class either: it keeps its
`FunId`, its record (`AssignInfo`) and its class, and the class lists it apart from its own assignment
operators (`ClassInfo.usingAssigns`, `AssignCand` with `via`), not in `ClassInfo.assigns`, which stays what the
class declares and implicitly declares ([class.mem.general]/4: a using-declaration declares no member), so the
implicit declarations ([class.copy.assign]/2, /4), their deletedness (/7) and triviality (/9) and the memberwise
definitions (/12) read what they read before. A call selecting it carries its `FunId` with the object converted
to its class (`Formal/Entities.lean`: `usingAssigns_from_base`, `assignSet_own`).

**[I]** Variables are entities with IDs too (S11): the entries of the table of the schema's `VarKey`
node, `Vars`, an equality-keyed table indexed by `VarId` (`schema/events.schema`, `Events.lean`,
`src/lang/events.h`). "A variable is introduced by an object declaration that is not the
parameter-declaration of a template-parameter and does not declare a non-static member"
([basic.pre]/7), so a non-static data member gets no entry; a variable need not have a name (an
unnamed parameter of a definition, [dcl.fct]/20; an anonymous union variable, "an unnamed object",
[class.union.anon]/1). With one translation unit and no `extern` (`later-extern-var.cpp`,
`later-ns-extern-var.cpp`), a key is

```
named(scope, name)    a variable that belongs to a namespace scope: its name has linkage
                      ([basic.link]/3, /4), and the subset has one declaration of each
member(class, name)   a static data member, whose name has its class's linkage ([basic.link]/5): its
                      declaration in the class and its definition at namespace scope, whose target
                      scope is the class's ([dcl.meaning.general]/3), declare it ([basic.link]/8)
local(event)          a variable without linkage that a declaration binds a name to, by that
                      declaration's event: a variable of block scope ([basic.link]/7) or a named
                      parameter; a function parameter scope gives no two declarations one entity
                      ([basic.link]/8), so the parameters of a declaration and of the definition
                      are distinct variables
param(function, k)    a parameter of the definition of `function` that no event declares, by its
                      position: an unnamed one, still a parameter of the definition ([dcl.fct]/20:
                      "if present in a function definition, it names a parameter"; the note: names
                      are optional in definitions), or the parameter of an implicitly defined copy
                      constructor or copy or move assignment operator ([class.copy.ctor]/15: "the
                      parameter of the constructor"; [class.copy.assign]/12)
anon(class)           the anonymous union variable that the anonymous union `class` defines, an
                      unnamed object ([class.union.anon]/1), one per anonymous union: of a block,
                      of a block declared `static`, or (S36) of a namespace scope, the last two
                      with static storage duration ([basic.stc.static]/1)
handler(scope)        (S23) the variable of a handler whose exception-declaration has no
                      declarator-id, an unnamed object the exception object initializes
                      ([except.handle]/15), by the event of the block scope the handler introduces
                      ([basic.scope.block]/1); a named one is local(event)
```

The unnamed parameters and those of implicitly defined functions are variables with keys of their own,
rather than objects of the call that no name denotes, because the draft calls each a parameter of the
definition, which is introduced by an object declaration ([basic.pre]/7; the implicit declaration of
the function declares its parameter). The schema's field type `Nat` was added to the generator for the
position. `param` is used only where there is no event: the definition is unique ([basic.def.odr]/2),
so its function and a position identify the parameter-declaration, (unit, D) of the formula above; a
named parameter, like every other declaration with an event, is keyed by it. A parameter of a
declaration that is not a definition gets an entry only if it is named, since a default argument may
name it in an unevaluated operand ([dcl.fct.default]/9); an unnamed one there is never named and gets
none. The temporary a reference with static or automatic storage duration is bound to
([class.temporary]/6) is not a variable and gets no key: it is an object, named in the typed tree by a
`TempId` from a counter of its own (`Env.nextTemp`). Semantic analysis decides each variable's ID from
its key before it stores the ID anywhere (E1; `Env.declareVar`, `declare` in `Elab.lean`), as it does
for functions, since only it knows the function a parameter belongs to: the entry whose key equals the
declaration's, or else a new entry at the end. IDs grow in the order in which semantic analysis meets
first declarations; nothing compares or orders them. Every entry it adds stays in the table, those of
the named parameters of a declaration checked for its default arguments included, so no ID a stored
tree holds is ever given again. `Formal/Entities.lean` proves the generic table lemmas of the table of
variables, that the definition of a static data member whose key `find?` found gets that entry's
variable and adds no entry (`vars_static_def`), and that two `local` keys of distinct events are
distinct entries (`vars_local_ne`). The table is printed after the table of functions (`events` mode),
and both implementations must print the same (`tests/run/events.sh`).

**[D]** (S62) The global allocation and deallocation functions ([basic.stc.dynamic.general]/2). The implementation's `<new>`
declares them as functions of the global namespace with events and `FunId`s as any function's (keys `free("operator new", ...)`
and the others, by their parameter-type-lists), the implicitly declared ones among them, which those declarations redeclare. The
implicit declarations of a translation unit that has not included `<new>` get no event and no entry: a new-expression whose
search finds no declaration (`Env.globalFns`) is decided as if it had found `operator new(std::size_t)` and `operator
new(std::size_t, std::align_val_t)`, a non-placement one selecting the first (an allocating form, a stop) and a placement one
having no viable function (ill-formed), since no placement argument converts to `std::align_val_t`, a scoped enumeration no
declaration before the point declares ([conv.integral]/1). Considered: entries the table gets at the start of every unit;
rejected because the functions' parameter types name `std::align_val_t`, an enumeration that would need an entity no event
declares, and every log and table of a program without a new-expression would change.

**[D]** (S63) The implicitly declared allocation and deallocation functions keep S62's representation: no event, no entry, no
`FunId`. A non-placement new-expression whose search finds nothing selects the implicit `operator new(std::size_t)` (no viable
alternative for a type without new-extended alignment: `operator new(std::size_t, std::align_val_t)` takes two arguments; S78:
for a type with one the aligned form, below), recorded as `none` on
`TExpr.newObj` (C++ `TK::NewObj`'s `fn` NONE); the deallocation functions of [basic.stc.dynamic.general]/2 likewise:
`Env.usualDealloc` gives `operator delete(void*, std::size_t)` by its `FunId` where `<new>` declares it before the point, `none`
for its implicit declaration ([expr.delete]/9's selection, DESIGN.md component 1). The machine performs both functions itself
(DESIGN.md component 7's S63 [D]), so nothing reads the `FunId`s but the record of what was selected.

**[D]** (S64) The array forms likewise: without `<new>` the search for `operator new[]` finds nothing, and an array
new-expression selects the implicit `operator new[](std::size_t)` (`operator new[](std::size_t, std::align_val_t)` takes two
arguments; S78: for elements with new-extended alignment the aligned form, below), recorded as `none` on `TExpr.newArray` (C++ `TK::NewArray`'s `fn`
NONE); where `<new>` declares the four forms before the point, overload resolution on `(std::size_t)` selects `operator
new[](std::size_t)` by its `FunId` (`Formal/NewArray.lean`'s `header_one_param`). The deallocation function of an array delete
expression and of an array new-expression's exception path is `Env.usualDeallocArray`'s: `operator delete[](void*,
std::size_t)` for elements of a class with a non-trivial destructor ([expr.delete]/9), otherwise `operator delete[](void*)`,
the policy's choice of the unspecified case (DESIGN.md component 1), by its `FunId` where `<new>` declares it, `none` for its
implicit declaration. The machine performs both (DESIGN.md component 7's S64 [D]).

**[D]** (S65) The nothrow and alignment forms: where `<new>` declares them before the point, [expr.new]/20's overload resolution
on the size and the new-placement's arguments (`Env.selectAlloc`, S62's resolution factored out) selects one of `operator
new(std::size_t, const std::nothrow_t&)`, `operator new(std::size_t, std::align_val_t)`, `operator new(std::size_t,
std::align_val_t, const std::nothrow_t&)` or their `operator new[]` counterparts (`replaceableForm`, by the parameter-type-list:
only `<new>` declares allocation functions), recorded by its `FunId`; without `<new>` neither `std::nothrow_t` nor
`std::align_val_t` can be named, so the implicit declarations ([basic.stc.dynamic.general]/2) are never selected with a
new-placement. The deallocation function of the exception path: for a nothrow form the matching placement one /30 selects
(`Env.placementDealloc`: `operator delete(void*, const std::nothrow_t&)` and the others with the nothrow parameter, none of them
usual), for the aligned form the normal lookup's (/29, `Env.usualDealloc`, `Env.usualDeallocArray`: 14's S65 [I]).

**[D]** (S78) New-expressions of types with new-extended alignment ([basic.align]/3: beyond the policy's default new alignment,
16): [expr.new]/20's argument lists (`Env.selectAllocNew`, C++ `Sema::selectAllocNew`, over `Env.allocResolve`, S65's resolution
returning `none` where no function is viable): the size, then for such an allocated type (an array's element type) its
alignment, of type `std::align_val_t`, then the new-placement's arguments; where no function is viable, again with the alignment
argument removed for such a type, added immediately after the size otherwise (an ambiguous call is ill-formed, not "no matching
function"). The alignment argument `std::align_val_t(alignof(T))` is synthesized as the literal of its value (`alignArgLit`, C++
`intLit` of `unsigned long`): the tree has no literal of an enumeration type, the machine and the constant evaluators read only
the value, and for overload resolution among <new>'s functions it is given the type of their alignment parameter (`alignValTy`,
`alignArgR`). Without <new> the search finds nothing and the implicit declarations decide as before, by shape: a non-placement
new-expression of such a type selects `operator new(std::size_t, std::align_val_t)` (or `operator new[]`'s), recorded as `none`
with the synthesized argument, so `struct alignas(32) S {}; S* p = new S;` is well-formed without <new> as
[basic.stc.dynamic.general]/2's note says, although no declaration of `std::align_val_t` precedes it; the program still cannot
name the type (S67's `implicitAllocParams` unchanged). Considered: an entity for `std::align_val_t` the implicit declarations
would introduce (rejected: the note says they introduce only the function names, and every log and table would change), a type
of the argument recorded on the node (rejected: nothing reads it). docs/UNCLEAR.md's [basic.stc.dynamic.general]/2 entry. The
second argument list for a type without new-extended alignment never selects one of <new>'s functions where the first selected
none (S65's observation: those whose second parameter is `std::align_val_t` take after it what another takes after its first),
but it is run as the draft says; with no candidate it needs none. For such a type whose first list matches a function the
selection is S77's (`Formal/NewExtended.lean`'s `selectAllocNew_old`), so every earlier new-expression elaborates as before. The
deallocation functions ([expr.delete]/9, `Env.usualDeallocWith`, C++ `usualDeallocWith`) are recorded as a `Dealloc` (C++
`Dealloc`; on the nodes `value2`'s spare bits and `NewArr::deallocAlign`): the `FunId` (`none` for an implicit declaration, as
S63's) and the alignment argument /10 passes, `none` unless the function has a `std::align_val_t` parameter, preferred for a type
with new-extended alignment; both kinds are always declared (implicitly or by <new>), so the preference always eliminates the
other kind.
`std::nothrow` is the header's inline const variable (DESIGN.md component 12's S65 [D]), an entity of the table of variables as
any other.

**[D]** (S66) The non-allocating form `operator new[](std::size_t, void*)`: where `<new>` declares it before the point, /20's
overload resolution on the size and the placement argument selects it by its parameter-type-list (`placementParams`, S62's),
recorded by its `FunId`; the placement argument copy-initialized to `void*` ([expr.call]/7). The deallocation function of the
exception path is the matching placement one /30 selects (`Env.placementDealloc`: `operator delete[](void*, void*)`,
[new.delete.placement]/9, /10, which is no usual deallocation function). The other array new-placements keep S64's stop.

**[D]** (S67) An id-expression whose unqualified-id is the operator-function-id `operator new`, `operator new[]`, `operator delete`
or `operator delete[]` ([over.oper.general]/1), unqualified or after `::`, is `Expr.allocFn` (C++ `EKind::AllocFn`) with its point,
and the parser classifies the name as the global scope's declarations of it: <new>'s where it precedes the point (events and
`FunId`s as S62's), and otherwise nothing, which stands for the implicit declarations of [basic.stc.dynamic.general]/2 ("These
implicit declarations introduce only the function names ..."; no event, no entry, no `FunId`, as S62 to S66's): semantic analysis
takes them as candidates by their parameter-type-lists (`implicitAllocParams`: `operator new(std::size_t)`, `operator
delete(void*)`, `operator delete(void*, std::size_t)` and the array counterparts; those with a parameter of type
`std::align_val_t` are never viable without a declaration of that name, /2's note) and records `none`. No other scope can declare
these names in the subset: a program's declaration of an operator function other than `operator=` stops at its declarator, so a
replacement function ([replacement.functions]) at namespace scope and a class-specific one ([class.free]) are stops, and a
using-declarator naming an operator function too; so the unqualified lookup, argument-dependent lookup (whose associated
namespaces hold none, /1) and `::`'s qualified lookup find one set, and a nested-name-specifier nominating a named namespace or
a class before the operator-function-id finds nothing (ill-formed, [basic.lookup.general]/1; `std::operator new` too). The name
is used only as the postfix-expression of a call (its address and references to it stop). No event, read or schema field: every
log of a program without such a call is unchanged.

**[D]** (S86) Special member functions explicitly defaulted after their first declaration, and deleted definitions
([dcl.fct.def.default]/5, [dcl.fct.def.delete]/4). A definition `S::S() = default;`, `S::S(const S&) = default;`, `S& S::operator=(const
S&) = default;`, `S::~S() = default;` (also `S(S&)`, `S& operator=(S&)`, `constexpr` on both declarations) is a `FunDef` with `body :=
some []` and `defaulted` (`deleted` for `= delete`; C++ `FunDef::defaulted`, `::deleted`), parsed where the `{}` body would be, without a
block scope (so its log is the declarator's events only: the function parameter scope of its parameter-declaration-clause); it names
the function its declaration in the class is (`elabMethod`'s key lookup by `Fun.same`'s correspondence, as a `{}` definition's), no new
`FunId`. Whether it is user-provided is a property of the first declaration, decided at the class's closing brace
(`CtorInfo.user`, `AssignInfo.user`, `ClassInfo.userDtor`, so triviality, aggregates, implicit-lifetime, the value-initialization marks
of S83, S65's `Env.userInit` and vacuous initialization are what the declaration gives). The definition is the implicit one, at its
point ([dcl.fct.def.default]/5): a default constructor and a destructor as user-written ones with empty bodies ([class.default.ctor]/4,
[class.dtor]/13; `elabMethod`'s normal path with no mem-initializers and no statements), a copy constructor and a copy assignment
operator by `copyCtorDef` and `assignDef`, the definitions `elabClass` gives implicitly declared and in-class defaulted ones (moved out of
`elabClass` unchanged; C++ `synthCopyCtor`, `synthAssign`), their parameter the variable `param(fn, 0)` as theirs (the definition binds
no names). Ill-formed where that definition would be deleted (the class's `outDefaultDeleted`, `outDtorDeleted`, `outCopyDeleted`,
`outAssignDeleted`, computed at the closing brace by the rules of [class.default.ctor]/2, [class.dtor]/7, [class.copy.ctor]/10 and
[class.copy.assign]/7 with S60's variant-member rules, those for `X&` only where the class declares such a function), where the parameter
is `const X&` and the implicitly declared one's `X&` ([dcl.fct.def.default]/2's last bullet; `copyConst`, `assignConst`), for a function
that is not a special member (/1) and for a copy assignment operator of another type (/2); `Env.defined` gets it at the end of the
definition. A deleted definition of a member function outside its class is never its first declaration (ill-formed, /4); one of a
function that is not a member is the first declaration or ill-formed (`FunSig.deleted`, kept by its redeclarations, implicitly inline;
a later definition is [basic.def.odr]/1's redefinition). No event, read or schema field.

## 4. Types and expressions: three relations

```
=_T    type identity                     [temp.type]         decidable, by interning
~_S    signature equivalence             [temp.over.link]/5  decidable, on as-written trees
~_F    functional equivalence            [temp.over.link]/5  undecidable
```

**[D]** `~_S` compares template parameters by depth and index, dependent names
by name only, and never equates two lambda-expressions.

**[D]** `~_S` is a subset of `~_F`. A program whose meaning depends on a pair in
`~_F` minus `~_S` is ill-formed, no diagnostic required ([temp.over.link]/7).
This cannot be detected.

**[D]** `=_T` does not determine substitution. `void_t<typename T::foo>` is `=_T`
to `void`, yet substituting `T = int` must fail ([temp.alias]/3). So:

```
subst(θ, x) is defined on the as-written tree of x, never on canon(x),
whenever x is instantiation-dependent.
```

**[I]** Instantiation-dependent is the Itanium ABI's term: type-dependent, or
value-dependent, or having a subexpression that is. We extend it to anything
naming a template parameter or templated entity.

## 5. Queries and when a result may be reused

A query is a function `q(a, C, S)`. Let `R(q, a, C, S)` be the set of
**reads** it performs: each evaluation of `precedes`, `reach`, `adl_vis`,
`complete`, each read (or observed absence) of an event, and each use of
`σ`, `α`, `τ`.

**Lemma Q1 (tracked reuse) (proved, `Formal/Reuse.lean`).** If the implementation of `q` consults `S` and `C`
only through reads, and every read in `R(q, a, C, S)` returns the same answer in
`(C', S')`, then `q(a, C', S') = q(a, C, S)`. Proof obligation: the
"only through reads" discipline, enforced by the query interface.

In the reference the discipline holds by construction for a query written in `Cxx.Query`: it is
a tree of reads, so it can consult the state no other way, and the lemma is proved about that
type. The language subset's name lookup, `classify`, is such a query; its reads are those of the
schema (`Read` in `Events.lean`): the declarations of a name in a scope, the members of a name a
class declares, and what is known of a class. A read's answer is the events that answer it
(`Read.matches`), so an appended event that answers none of the recorded reads leaves the
classification unchanged, given the same σ, α and kind of lookup (`classify_reuse`, proved in
`Formal/Lookup.lean`, with `memo_valid` for a remembered answer). C++ has no such guarantee by
construction; its reads are recorded by hand, and `--check-reuse` tests them (DESIGN.md,
"Query reuse"). The lookups S24 added (`nested`, `inNs`, `fnsIn`) are kinds of lookup of the same query
and read the log only through the same reads, so `classify_reuse` covers them with no new read and no
change to `matches`: a namespace scope is a scope whose declarations are `decl` events, which the
`names` read answers, in every part of the namespace. S25 adds one read, `directives(s)`, answered by
the `usingDirective` events that inhabit `s` (`Formal/Lookup.lean`, `directives_matches`), which the
unqualified search reads for each namespace and block scope of the chain and for the scope of each
nominated namespace, and qualified lookup for each namespace it enters and the elements of its inline
namespace set; `matches` is generated with it, so `classify_reuse` covers the new lookups unchanged, and
a directive invalidates exactly the classifications that read the directives of its scope. S26 adds no
read: the read `names(s, n)` is also answered by the `usingDecl` events that bind `n` in `s`
(`Formal/Lookup.lean`, `names_matches`), so `classify_reuse` covers the lookups that find a
using-declarator, and a using-declarator invalidates exactly the classifications that searched its scope
for its name. S27 adds no read either: the read `member(c, n)` is also answered by the `memberUsing` events of
class `c` that bind `n` (the generated `matches`), so a member using-declarator invalidates exactly the
classifications that searched its class for its name, `classify_reuse` covering them unchanged.
S35 adds one read, `declsIn(s)`, answered by the `decl` events that bind a name in scope `s`
(`Formal/Lookup.lean`, `declsIn_matches`), which the lookup of an enumeration's enumerators makes for the
enumeration's scope and nothing else (`enumerators_reads`); `matches` is generated with it, so `classify_reuse`
covers that lookup unchanged, and a declaration invalidates exactly the remembered enumerator lists of its scope
(an enumeration scope gains declarations only in its own enumerator-list, before any using-enum-declaration can
name it, so in the subset none is invalidated).

Reuse categories:

| Category | Condition | Why it is sound |
|---|---|---|
| Tracked | the hypothesis of Q1 | Q1 |
| Sealed | every point of `Π` is sealed | no read can change; special case of Q1 |
| Point-free | the query is `~_S` | definition does not mention `C` or `S` |
| Licensed | see below | a differing answer makes the program ill-formed, no diagnostic required |
| Definitional | see below | the answer is a fact about the entity, read through `reach` |

**Sealed.** **[I]** A specialization is *pending* if it has been referenced and
neither instantiated nor found to have no definition in the unit. A point `p` is
sealed when the namespace-scope declaration containing `p` and its deferred
complete-class contexts are finished and no pending specialization has a point
at or before `p`. All points of a finished unit are sealed.

**Licensed.** **[D]**

```
[temp.point]/7          meaning of a function, member function or static data member
                        specialization at two of its points of instantiation
[temp.constr.atomic]/3  sat(atom, args) at two points of the program
```

**Definitional.** **[I]** Only a successful computation commits. Each kind has
one canonical context:

```
class specialization definition         its point of instantiation ([temp.point]/7: one per unit)
variable (template specialization) value  its initializing declaration
deduced return type                     the function definition
defaulted function deleted / noexcept   the class completion context
```

"Not yet available" is an ordinary point-dependent answer and falls under
Tracked. A variable's type is a property of each declaration
([basic.link]/11: array bounds may differ), not of the entity. A second
definitional event for one entity, arriving through another import, is compared
under [basic.def.odr] and dropped.

**[I]** The draft gives variable template specializations no point of
instantiation, and gives no context for an instantiation needed before its
point ([lex.phases]/1, phase 7, note). Policy: both use the context of the
point of need, and the result is definitional.

## 6. Substitution failure

**[D]** [temp.deduct.general]/8, [expr.prim.req.general]/5,
[temp.constr.atomic]/3. Let the substitution transform maintain a stack
`w in {T, B}*`:

```
push T   entering deduction substitution, or substitution into a requirement or atomic constraint
push B   entering a lambda body, a separately instantiated construct ([temp.decls.general]/3),
         or the implicit instantiation of any definition (class, function, variable)
no push  alias template, default template argument, deduction guide, concept-id
```

A failure `f` raised with stack `w`:

```
absorbed(f, w) iff kind(f) != hard and w is nonempty and top(w) = T
```

Otherwise the program is ill-formed. `hard` covers an atomic constraint whose
substituted expression is not a `bool` constant expression, and anything
detected under a no-diagnostic-required rule.

Overload viability is not a failure. Access and deletedness are checked on the
selected function only ([basic.lookup.general]/1, [over.best.ics.general]/2).

## 7. Overload resolution

**[D]** [over.match.best.general]/2. For viable candidates `F`, `G`:

```
nw(F, G) iff for all i. ICS_i(F) is not worse than ICS_i(G)
r_1 ... r_13    the tie-breakers of /2, in order (r_1: some ICS_j(F) better than ICS_j(G))
```

**[I]** The draft says "or, if not that". Read literally, `F` can be better
than `G` by `r_4` while `G` is better than `F` by `r_8`. We read the ladder as
lexicographic, as the implementations do:

```
F > G iff nw(F, G) and exists k. r_k(F, G) and for all j < k. not r_j(F, G) and not r_j(G, F)
```

**Lemma O1 (proved, `Formal/Overload.lean`).** Under this reading `>` is
asymmetric, provided no single rule favours both of two mutually not-worse
candidates. Rule `r_1` meets that condition (proved); for `r_2` to `r_13` it is
read off the draft's wording.

**[D]** (S28) [namespace.udecl]/12 (a note) and [over.match.funcs.general]/4: "for non-conversion functions
that are implicit object member functions nominated by a using-declaration in a derived class, the function
is considered to be a member of the derived class for the purpose of defining the type of the implicit
object parameter". Each candidate of a member call records the class of which it is a direct member and the
class of its implicit object parameter (`Cand.cls`, `Cand.obj`; C++ `Cand`): for a non-static function a
member using-declarator of a class `x` names, `x`, the class in whose scope the search found the
using-declarator (`Found.homes`), so `icsObject` compares the implied object argument with `cv x&`; for every
other candidate its own class; a static member function's matches any object, as before. Otherwise the
function stays the base's ("in all other respects the function remains part of the base class"): its type,
its `FunId` and its definition, and once it is selected `this` is converted from the object's class to the
designating class and from there to the class of which the function is a direct member, along the unique
path ([expr.call]/7; [expr.ref]/9: ill-formed if that class is an ambiguous base of the designating class, so
a using-declarator, which designates a base class member and not a subobject, does not resolve an inherited
ambiguity, [namespace.udecl]/15's note: `ill-mudecl-example-15.cpp`, `ill-mudecl-lookup-example-11-this.cpp`).
The implicit object parameter decides overloads as for the class's own functions (`mudecl-fn-tie-derived.cpp`:
`B::g()` beats `D::g() const` for a non-const `D`; `mudecl-fn-tie-further.cpp`: for an `E` derived from `D`,
`B::f()` named in `D` beats `D::f() const` by [over.ics.rank]/3.2.6, where `B&` would have lost by /4.4).
**[I]** A function named by member using-declarators of two classes whose lookup sets the merge of
[class.member.lookup]/5 shares (two classes `D1`, `D2` with `using A::f;`, `A` a virtual base) takes the first
home's class as its implicit object parameter's; the draft says only "a derived class", and the call converts
`this` to `A` either way.

**[D]** (S29) [namespace.udecl]/13: "constructors that are named by a using-declaration are treated as though
they were constructors of the derived class when looking up the constructors of the derived class
([class.qual]) or forming a set of overload candidates ([over.match.ctor], [over.match.copy],
[over.match.list])": the candidates of every initialization of a class `D` by a constructor (`ctorCands`, C++
`ctorCand`) are its own and those it inherits (`ClassInfo.ctors`), in direct-, copy- and list-initialization
and in the user-defined conversion sequences by a converting constructor (`userByCtor`), `explicit` keeping its
meaning, a deleted one a candidate, ill-formed if selected. [over.match.funcs.general]/9 excludes "a
constructor inherited from class type `C` that has a first parameter of type 'reference to cv1 `P`' ... when
constructing an object of type cv2 `D` if the argument list has exactly one argument and `C` is
reference-related to `P` and `P` is reference-related to `D`" (`Inherited.exclSingle`, decided at `D`'s closing
brace): so `B(const B&)` never initializes a `D` from one argument (`ill-inhctor-copy-base.cpp`). **[I]** For a
constructor inherited through a chain (`C : B { using B::B; }`, `B : A { using A::A; }`), `C` is the class whose
constructor it is, `A` ([class.inhctor.init]/1's "a constructor for type `B`"), not the intermediate class
`B`, which is not reference-related to `A`: `C c(a);` for an `A a` is ill-formed, as Clang and GCC decide
(`ill-inhctor-chain-copy.cpp`).

**[D]** (S29) [over.match.best.general]/2's tie-breaker "`F1` is a constructor for a class `D`, `F2` is a
constructor for a base class `B` of `D`, and for all arguments the corresponding parameters of `F1` and `F2`
have the same type", read as written: `D` is the class of `F1`, not the class initialized. It is reachable
without default arguments, between two inherited constructors: for `D : C, E` with `C : A { C(int); }` and
`E : A { using A::A; }`, `D`'s `using C::C; using E::E;` give `C(int)` and `A(int)`, and `C(int)` is better
(`inhctor-tie-break.cpp`; Clang and GCC agree). Between one of `D`'s own constructors and an inherited one it
cannot apply in the subset: parameters of the same type for all arguments, with no default arguments, make
the two correspond, and /11 has hidden the inherited one. Each inherited candidate carries its class, the
classes it derives from, its height in the graph of base classes and its parameter types
(`Overload.CtorOrigin`, `Inherited.tie`); `Overload.betterCtor` is /2 by the conversion sequences or, if no
sequence is worse either way, by this tie-breaker (the ones between them in /2 concern conversion functions,
templates and constraints, which no constructor of the subset has), and the choice is the tournament of O3 with
it (`chooseCtorOf`; C++ `chooseCtor`). It is asymmetric (`Formal/Overload.lean`, `betterCtor_asymm`, the height
strictly smaller for a base class), so `selectCtor_correct` holds, and without inherited candidates the choice
is S28's (`betterCtor_none`; `Formal/Binding.lean`, `chooseCtorOf_none`, `ctorCands_no_inherited`,
`ctorCands_sublist`). With default arguments of constructors (not in the subset) it decides between a class's
own constructor and an inherited one, the draft's example (`A(int = 0)` against `B()`). Catalogue
`inherited-constructor-tie-break-types` (Clang prefers `D(long)` to an inherited `B(short)` for an `int`,
ignoring the condition on the parameter types; the draft and GCC: ambiguous).

**[D]** (S30) The member candidates of `x = y` for `x` of class type `T1` are "the result of a search for
`operator=` in the scope of `T1`" ([over.match.oper]/3), not only `T1`'s own assignment operators: the class
search of [class.member.lookup], which ends in `T1`'s scope, since `T1` always declares a copy assignment
operator ([class.copy.assign]/2; /8: a base class's are hidden by them), with each using-declarator of `T1`
replaced by the declarations it names ([basic.lookup.general]/3) less those /11 hides (section 11):
`ClassInfo.assignSet`, the class's `assigns` then its `usingAssigns`, the candidates `assignCands` (C++
`assignSetN`, `assignAt`). [over.match.funcs.general]/9 excludes a defaulted move assignment operator defined
as deleted "in all contexts", so also one a using-declarator names (`mudecl-assign-deleted-move-excluded.cpp`).
The implicit object parameter of one named by a using-declarator is a reference to cv `T1` (/4, "considered
to be a member of the derived class"; [namespace.udecl]/12), so `icsObject` compares the object with `T1` for
every candidate, and its parameter stays its own: the implicitly declared move assignment operator of `B` takes
`B&&`. The object is converted to the selected operator's class along the unique path ([expr.ref]/9;
ambiguous: /15's message, `ill-mudecl-assign-two-paths.cpp`), a trivial one assigning the cells of that
subobject only, and the result is that operator's (`B&`, an lvalue of `B`, [expr.call]/15). `D`'s own copy
assignment operator beats `B`'s for a `D` argument by [over.ics.rank]/3.2 (identity against a derived-to-base
Conversion), deleted or not (`ill-mudecl-assign-own-deleted.cpp`); two using-declarators naming operators with
one parameter type through two bases make `x = y` ambiguous (`ill-mudecl-assign-two-bases-same.cpp`; /10 lets
functions named by two using-declarators coexist). The same `selectAssign` decides the deletedness of a
defaulted assignment operator for a member or base class of class type `M` ([class.copy.assign]/7: "overload
resolution ..., as applied to find `M`'s corresponding assignment operator"), so it sees `M`'s
using-declarators' candidates (`ill-mudecl-assign-member-deleted.cpp`, and the deviation probes
`trivial-assignment-*-using-declarator`, where only `B`'s operator named by `M`'s using-declarator is viable).
Without such a using-declarator the candidates are S29's (`Formal/Binding.lean`: `assignCands_none`,
`assignCands_in_set`).

**Fact O2.** `>` is not transitive. That the lexicographic ladder permits a
cycle even when every rule is asymmetric is proved (`Formal/Overload.lean`).
The C++ instance: verified with Apple clang 21, each pair below has a winner and the three
together are ambiguous.

```cpp
struct A{}; struct B:A{}; struct X{}; struct C:B,X{}; struct S{};
bool operator==(S, X*);                           // F1, viable only reversed
template<class T = void> bool operator==(B*, S);  // F2
bool operator==(A*, S);                           // F3
void t(C* p, S s) { p == s; }   // F1 > F2, F2 > F3, F3 > F1
```

**[D]** /3: `best(V) = F` if `F` is the unique element with `F > G` for every
other `G` in `V`; otherwise the call is ill-formed.

**Lemma O3 (proved, `Formal/Overload.lean`).** Given O1, this algorithm computes `best(V)` in at most `2|V|`
comparisons: one pass keeping a champion `W` (replace `W` by `G` when
`G > W`), then check `W > G` for every other `G`. No ordering property beyond
asymmetry is used. Candidates are distinct elements of `V` keyed by (entity,
rewritten, reversed, found-through declaration).

**[D]** [over.ics.rank]. Implicit conversion sequences are values (`formal/Cxx/Sema/Overload.lean`,
mirrored by `src/lang/overload.h`): a standard conversion sequence is the type after the Lvalue
Transformation, its conversions in canonical order, each with the types it converts from and to,
and the reference binding it includes; a user-defined one adds the constructor (or the aggregate
initialization of a class) and has its second standard conversion sequence. Each rule of /3.2 and
/4 is one function, and comparison is a value `better | worse | same`. Two more forms: the ambiguous
conversion sequence of an argument that several user-defined conversions convert, none of them best
([over.best.ics.general]/12), which ranks as a user-defined sequence indistinguishable from any
other and makes the call ill-formed if its function is selected; and the sequence for the implicit
object parameter of a static member function, a standard conversion sequence neither better nor
worse than any other (/7). `compare_flip` covers both.

**[I]** The rules of /3.2 are joined by "or, if not that", like the tie-breakers of
[over.match.best.general]/2, and are read the same way: the first rule that favours one of the two
sequences decides. A pair that one rule would favour both ways is indistinguishable, which the
rules never produce.

**Lemma O4 (proved, `Formal/Overload.lean`).** Comparing two sequences the other way round gives
the converse (`compare_flip`), so the comparison of viable functions by /2.1 is asymmetric
(`betterFunction_asymm`), and by O3 the reference's tournament (`Cxx.Overload.best`, the
definition semantic analysis runs) returns exactly the viable function better than every other,
when there is one (`select_correct`).

## 8. Constraints

**[D]** [temp.constr.normal], [temp.constr.atomic], [temp.constr.order].

```
K ::= K /\ K | K \/ K | Atom(E, m) | Fold(K, op) | ConceptDependent        no negation
N(E1 && E2) = N(E1) /\ N(E2)        N(E1 || E2) = N(E1) \/ N(E2)        N((E)) = N(E)
N(C<A...>)  = N(body of C) with each parameter mapping composed with A...
N(E)        = Atom(E, identity)     otherwise

Atom(E1, m1) = Atom(E2, m2) iff E1 and E2 are the same appearance of the same expression
                                and the targets of m1 and m2 are equivalent     [temp.constr.atomic]/2
a <= b  on clause elements:  atoms: a = b
                             folds: same op, compatible packs, pattern(a) subsumes pattern(b)

P subsumes Q iff for all Pi in DNF(P). for all Qj in CNF(Q). exists a in Pi, b in Qj. a <= b
```

**Lemma C1 (proved, `Formal/Constraints.lean`, without fold expanded constraints).** With atoms as propositional variables ordered by `<=`,
`P subsumes Q` iff `P` entails `Q`. Both sides are monotone formulas.

**Consequences.**
- Subsumption is a preorder, not a partial order: `A /\ B` and `B /\ A` subsume
  each other (both proved). "More constrained" is its strict part.
- Entailment can be decided clause by clause without building both normal
  forms. Deciding entailment between monotone formulas is coNP-hard in general
  (stated from memory, no source), so a policy limit is unavoidable.

**[D]** `sat(Atom(E, m), args)`: substitute `args` through `m` into `E`. A
substitution failure gives false; the result must be a `bool` constant
expression, else the program is ill-formed. The value must be the same at every
point of the program (licensed, section 5).

## 9. Abstract machine

### 9.1 State

```
Mode    = { ref, const-mce, const-other }        mce = manifestly constant-evaluated  [expr.const]
Alloc   = (id, size, align, kind, live, readable-in-this-evaluation, addr?)
Bit     = (state, payload)     state in {init, indet, err}                   [basic.indet]
                               payload in {0, 1} u PtrFrag(pointer, k) u ReflFrag(reflection, k)
Mem     = Alloc.id -> Bit*
ObjMap  = Alloc.id -> forest of (type, extent, cstate, active member?, dynamic type?)

Ptr     = null | fn(f)
        | obj(a or unk(type), path, offset, past-the-end)                    [basic.compound]/3
        | amb(finite set of obj pointers sharing one address)
MemPtr  = null | (cls, member, up | down)                     [conv.mem]/2, [expr.static.cast]/11, [expr.eq]/5
```

`unk(type)` is the unspecified object a reference binds to when it is not usable
in constant expressions ([expr.const.core]). `err` bits carry a concrete
payload; `indet` bits do not.

**[D]** (S52) The subset's machine has `Mode` as `State.cmode` (C++ `Machine::cq`): none in reference execution, the
constant mode's query otherwise (`ConstMode`, section 9.2's S52 [D]; both constant modes are one until
`std::is_constant_evaluated` enters the subset). In the constant mode the state also counts the full-expressions
evaluated (`State.cexprs`, [implimits]) and holds the objects whose lifetime did not begin within the evaluation, each
an allocation made the first time the evaluation names it with whether it is usable in constant expressions
(`State.outside`): "readable-in-this-evaluation" above. Reference execution never sets them, and every check they feed
is a no-op there (`outside` is empty, `cmode` none). S53: each outside object is an `OutsideObj` (its object, allocation,
usability and the static storage duration its name gave, for the boundary); the state also holds the constant mode's
string literal objects (`State.cstrs`, `ConstStr`: one per evaluation of a string-literal, or per conversion of a value
from outside, `outside`) and the allocations of the temporaries created within the evaluation (`State.ctemps`) and of
those a reference extends (`State.cextends`), which the boundary reads (section 9.2's S53 [D]); all empty in reference
execution. Its string literal objects are not shared, so the policy "they do" (section 14) is the run-time machine's
only.

**[I]** (S18, `MemPtrV` in `formal/Cxx/Sema/MemPtr.lean`, mirrored by `src/lang/memptr.h`) A pointer to
data member value of type `T X::*` that is not null is the class `cls` of which the original member is
a direct member, the member's path there (`[k]`, or `[k, j]` for the member `j` of an anonymous union
member), and at most one of two paths of base-specifiers relating `X` to `cls`: `down`, from `X` to its
base class subobject of class `cls`, after implicit conversions to derived classes ([conv.mem]/2), or
`up`, from `cls` to its base class subobject of class `X`, after `static_cast` to base classes
([expr.static.cast]/11). The steps are never virtual ([class.mi]/4: transitively virtual bases are
excluded), so no canonical-path question arises. Section 14 says how each operation uses the value.

**[D]** (S19) `cstate` is Ramananandro's construction-state chain, compared with the draft:

```
Unconstructed < StartedConstructing < BasesConstructed < Constructed
             < StartedDestructing < DestructingBases < Destructed
```

(`CState` in `formal/Cxx/Sema/Elab.lean`, mirrored in `src/lang/lang.h`). The draft's words map onto it:
"before the constructor begins execution" ([class.cdtor]/1) is Unconstructed, "after the destructor
finishes execution" is Destructed; "the construction of X ... shall have started and the destruction ...
shall not have completed" ([class.cdtor]/3) is the states from StartedConstructing to DestructingBases
(Constructed included); "before all the mem-initializers for base classes have completed"
([class.base.init]/18) is StartedConstructing, the virtual base class subobjects' and the base class
subobjects' initializations ([class.base.init]/15); "under construction or destruction" ([class.cdtor]/4,
[basic.life]/7, /8) is StartedConstructing, BasesConstructed, StartedDestructing and DestructingBases
(`CState.underway`); the lifetime ([basic.life]/2: "its initialization ... is complete"; for a class type
it ends "when the destructor call starts") is Constructed. StartedDestructing is the destructor's body,
DestructingBases the destruction of the base class subobjects after the members ([class.dtor]/13). The
chain's invariants become checks where the draft makes their violation undefined (section 14).

**[D]** Which objects have one: every class object, complete or a subobject, may; the machine's object map
holds entries only where a step of semantic analysis set one, and a subobject without one has the state
its enclosing object's gives it (below). The objects that get entries are those a constructor that is not
trivial initializes (user-provided, implicitly defined, inline default constructors that are not trivial,
member-by-member copy constructors, delegating ones through their targets) and those a destructor that is
not trivial destroys (`DtorPlan`); [class.cdtor]/1 speaks of exactly those ("an object with a non-trivial
constructor", "... destructor"), while /3 and [basic.life] speak of all classes, which the inheritance
below covers.

**[D]** Where it lives: in the machine's object map, a list per allocation from the canonical path of the
subobject (`Layouts.canon`, so one entry for a shared virtual base class subobject) to its state
(`Alloc.states`, C++ `Alloc::states` and `StateEntry`), beside the cells. It is not a cell: `cellIndex`,
the layouts, the events and the records of the dynamic type do not change. `Val.dyn` stays the Itanium
virtual table pointer's role: its phases are not the object's state (section 14 [I]), and merging the two
is not done.

**[D]** Semantic analysis sets the states and the machine only follows them (DESIGN.md component 7): the
steps `TExpr.setState state paths` (C++ `TK::SetState`) in a constructor's list of initializations, next to
`withDynamic`'s (`withStates`): StartedConstructing for the object and Unconstructed for the subobjects the
list initializes by constructors (`startSteps`, `stateResets`, `TExpr.byCtor`) before the virtual base class
subobjects' (in `vinits`, for a most derived object) and the base class subobjects' initializations;
BasesConstructed after them and before the members'; Constructed after the body, which is not in the list
but runs after it, in `TFun.finish` (an inline default constructor, whose body is empty, ends its list with
it). A plan of destruction records StartedDestructing before the body, DestructingBases after the members
(`DtorPlan.members` of its parts) and Destructed at its end, after the virtual base class subobjects for a
most derived object (`destructionStates`). A union member made active by an assignment or an initialization
is a new object: the entries inside it go ([class.union.general]/5).

**[D]** Delegating constructors ([class.base.init]/6, /11): "an object's initialization is considered
complete when a non-delegating constructor for that object returns". The target constructor records
StartedConstructing and BasesConstructed; a delegating constructor's initialization by its target
(`TExpr.target`, `targetInits`) leaves the step after the target's body to the delegating constructor,
which records Constructed after its own body. **[I]** So the object stays in BasesConstructed while a
delegating constructor's body runs: its lifetime has begun (/11's note), but it is still under construction
for [class.cdtor]/4 and [class.base.init]/18 (the call is "from a constructor", and the object's own
mem-initializers for its bases have completed); no check distinguishes within the lifetime from under
construction after the bases, so the earlier start of the lifetime is not lost.

**[I]** (S29) Initialization by an inherited constructor ([class.inhctor.init]). "When a constructor for type `B`
is invoked to initialize an object of a different type `D` ..., initialization proceeds as if a defaulted
default constructor were used to initialize the `D` object and each base class subobject from which the
constructor was inherited, except that the `B` subobject is initialized by the inherited constructor if the
base class subobject were to be initialized as part of the `D` object" (/1). Semantic analysis decides it at
`D`'s closing brace, and again once `D`'s default member initializers are elaborated (`elabDmis`), as a plan for
each inherited constructor (`Inherited.plan`, `inheritInits`): the list of initializations of a most derived
`D` and the list of a `D` base class subobject (without its virtual base class subobjects), each as
`dmiInits.members` writes a defaulted default constructor's, with its construction states and records of the
dynamic type and, since S32, its default member initializers each a full-expression of its own, except that the `B` subobject (by its canonical path, the last of each way the constructor was
inherited, `Env.inheritPath`) is `TExpr.inherited` and each base class subobject on a way is initialized so, as
a base class subobject, recursively (the example's `X() = delete` not invoked: `inhctor-example-wxyz.cpp`). The
parts initialized as a defaulted default constructor would must not make it deleted
([class.default.ctor]/2; `ClassInfo.defaultBlocked`, `defaultBlockedV`, `dtorBlocked`, the subobjects that do,
less those the plan initializes otherwise): `D2 f(1.0)` of the example is ill-formed
(`ill-inhctor-member-no-default.cpp`), and an intermediate class's virtual base class that is the `B` subobject
does not count (`W` in the example). An initialization by an inherited constructor is `TExpr.inherit`
(C++ `TK::Inherit`): "the complete initialization is considered to be a single function call; in particular,
unless omitted, the initialization of the inherited constructor's parameters is sequenced before the
initialization of any part of the `D` object", so the machine initializes the base class constructor's
parameters from the arguments first, in the order the sequencing step recorded ([expr.call]/8), then runs the
list, where `TExpr.inherited` runs the constructor on those parameters, once (no second copy:
`inhctor-params.cpp`), and they end as a call's do ([expr.call]/7: those of a class with a non-trivial
destructor at the end of the full-expression, the others when the initialization ends, not when `B`'s
constructor returns; `call`'s `keep`). "The invocation of the inherited constructor, including the evaluation
of any arguments, is omitted if the `B` subobject is not to be initialized as part of the `D` object": a `D`
initialized as a base class subobject (`TExpr.asBase`) whose `B` subobject is within a virtual base class
subobject (`omits`) runs the second list, which does not reach `B`, and evaluates no argument
(`Formal/Construction.lean`, `inherit_omitted`; `inhctor-vbase-modes.cpp`, `inhctor-example-vbase.cpp`;
catalogue `inherited-constructor-omitted-arguments`, Clang evaluating them). [class.inhctor.init]/3: "the
initialization of the object is complete when the initialization of all subobjects is complete": the list's
last step records `D` constructed (`inheritInits_last`); there is no body of `D`'s. The states and the records
behave as for `D`'s own constructor calling `B`'s: `D`'s construction begins after the parameters'
initializations (so `D d(d.get())` is undefined by [class.cdtor]/1, `ub-inhctor-own-init.cpp`), `B`'s constructor
runs with `B` as the dynamic type ([class.cdtor]/4, /6: `inhctor-virtual.cpp`, `inhctor-dynamic-cast.cpp`), and
[except.ctor]/3 destroys the subobjects known to be initialized when an exception ends the initialization
(`inhctor-throw-base.cpp`, `inhctor-throw-member.cpp`). A delegating constructor whose target is an inherited
constructor ([class.base.init]/6) has the plan without its last step (`dropConstructed`), its own body after it
(`inhctor-delegating.cpp`). /2: "if the constructor was inherited from multiple base class subobjects of type
`B`, the program is ill-formed": **[I]** checked when the constructor is selected, not when it is named: /2
speaks of "the constructor" invoked in /1, the example's error is at `D1 d1(0)`, and the class `D1` itself is
well-formed (Clang and GCC agree); `Inherited.subs`, the `B` subobjects its ways reach, one for `D2` of the
example, whose `B` is a virtual base class (`ill-inhctor-example-2.cpp`, `inhctor-example-2.cpp`).

**[I]** Objects no constructor initializes: aggregate initialization, value- and zero-initialization, vacuous
initialization, copies of trivially copyable classes and union members made active by assignment get no
entry and so are within their lifetime as far as the states say (that of their allocation, or the one their
enclosing object's state gives them). An aggregate being aggregate-initialized may be used in its own
initializer (`S s{1, s.a}`, `T t{1, t.g()}`), as Clang's and GCC's constant evaluators accept: no
constructor runs, so [class.cdtor] does not apply, and reading a member not yet initialized is an erroneous
value, which the cells say. One constant-initialized, or initialized otherwise (an aggregate with a
dynamic initializer, a call), is within its lifetime from the start, as [basic.start.static]/3's example
reads a zero-initialized object before its dynamic initialization ("dynamically initialized to 0.0 if `d1`
is dynamically initialized"; the deviation probe `member-access-in-class-definition.11.sem.cpp` depends on
it).

**[D]** (S20) Which objects start Unconstructed: a variable's locus is before its initializer
([basic.scope.pdecl]/1, its example: "the initializer accesses the second `x` outside its lifetime"), so
the initializer can name it while its storage is obtained and its construction has not begun
([basic.life]/7). Semantic analysis records Unconstructed, for each declared object, every subobject its
initializations initialize by a constructor (`TExpr.byCtor`) that is not within another one
(`declUnconstructed`): the object itself when a constructor initializes it as a whole (`S s(1);`), else
each element of an array of class type ([dcl.init.aggr]/2: in increasing subscript order, /8: each
element's initialization sequenced before the next's) and each member of an aggregate that a constructor
initializes, at any depth (`T t = {1, S(2)}`; an array member's elements). For a variable with automatic
storage duration it is the first step of its declaration's initializations (`declSteps`, the step
`TExpr.setState .unconstructed paths` the constructors' lists use; C++ `declSteps`), run when the
declaration runs and its storage is obtained ([basic.stc.auto]/1); for an object with static storage
duration, the program's start until its dynamic initialization reaches the constructors
(`TGlobal.unconstructed`, now those paths; [basic.life]/7, its note: "before the dynamic initialization of an
object with static storage duration"; [class.cdtor]/1's first example), a block variable with static storage
duration included, until control first passes through its declaration ([stmt.dcl]/3). Each constructor then
records its own states. So `S s(s.f());` ([basic.life]/7), `S s(s.a);` and `S s(&s.a);` ([class.cdtor]/1, S
with a non-trivial constructor), `S a[2] = {S(1), S(a[1].f())};` ([basic.life]/7 for `a[1]`), a member of
an aggregate used in an earlier member's initializer, a global array whose element an earlier variable's
dynamic initializer uses, and `static S s(s.f());` are undefined (`ub-cstate-local-*.cpp`,
`ub-cstate-global-array-*.cpp`, `ub-cstate-aggregate-member-call.cpp`, `ub-cstate-static-local-own-init.cpp`),
while a later element's constructor may read earlier elements (`cstate-array-earlier-elements.cpp`) and
`S s(t.f())`, `&s` and `sizeof(s)` stay defined (`cstate-local-own-init-ok.cpp`). Proved in
`Formal/Construction.lean`: only constructor-initialized subobjects are recorded, the declared object only when
a constructor initializes it as a whole, as for the static objects of S19 (`declUnconstructed_byCtor`,
`declUnconstructed_whole`); an array's elements get one entry each, in order (`declUnconstructed_elements`);
the step is only inserted, and a declaration nothing in which a constructor initializes is unchanged
(`declSteps_sublist`, `declSteps_none`).

**[D]** (S20) Temporaries and parameters need no initial state: neither can be referred to before its
constructor begins. A temporary has no name; the only expression that could designate one in its own
initializer is the reference it binds, which is declared before it and named there, but whose lifetime begins
only when its initialization, after the temporary's, is complete ([basic.life]/3; /5: properties apply only
during the lifetime): `const S& r = S(r.a);` for a local is undefined as the use of a reference outside its
lifetime (`ub-ref-own-init-temporary.cpp`; before S20 both tools stopped with an internal error, the reference
having no object yet). Since S43 the temporary is created by the reference's own initialization (`TExpr.extend`,
below), so the reference's object exists but its cell holds no value yet: the machine reads a reference with an
empty cell as one used before its initialization is complete (`readAt`, the message unchanged); before, the
temporary was declared first and the reference's name was not yet in the frame. At namespace scope the
reference's cell is zero-initialized, and its use there is an indirection through a null pointer value. A prvalue whose result object is a variable is that variable's initializer
(above). A parameter cannot be named in a default argument ([dcl.fct.default]/9: "A parameter shall not appear
as a potentially evaluated expression in a default argument", ill-formed, `ill-over-default-parameter.cpp`), is
not in scope at the call where its argument is evaluated, and is initialized before the function's body runs.

**[D]** (S43) The temporaries a reference extends ([class.temporary]/6) are created where the reference's initializer
evaluates them: semantic analysis replaces each temporary of [class.temporary]/6's forms in the glvalue the reference
binds by `TExpr.extend tmp static ty v` (C++ `TK::Extend`; `Elab.extendRoots`), which the machine evaluates as `temp`
(its allocation zero-initialized first with static storage duration, as the variable of its own it was before), but
lists in `State.extended` (C++ `Machine::extended`) instead of the full-expression's temporaries. The declaration
whose initialization made them owns them: a block's declaration puts them before the reference in the list of the
block's objects (destroyed with it, after the objects declared later and before those declared earlier,
[class.temporary]/11; also when an exception leaves the initialization after one was created, `temp-extend-exception.cpp`),
a variable with static storage duration records them (`State.extendedBy`, C++ `extendedBy`) and they are destroyed
just after it at termination ([basic.start.term]/4). Of a glvalue conditional's two operands only the evaluated one's
temporary exists, so only it is destroyed (`temp-extend-cond.cpp`). Before S43 the temporary was declared first, a
declaration and a full-expression of its own: what the initializer evaluated after the temporary (a subscript's
`f()`) came after the destruction of the initializer's other temporaries, a bug (`temp-extend-order-subscript.cpp`),
and a comma's left operand and a conditional could not be represented.

**[D]** (S44) The temporaries an aggregate variable's reference members extend (`extendInits`, section 14) are
`TExpr.extend` in its initializations, owned by its declaration exactly as a reference's: listed after the variable in
the block's objects, so destroyed just after it and before the objects declared earlier (`temp-extend-aggregate-block.cpp`,
`-array.cpp`, `-two-members.cpp`; [class.temporary]/11, MODEL 14 [I]), also when an exception leaves its initialization
(`temp-extend-aggregate-exception.cpp`); at namespace scope recorded with it (`State.extendedBy`) and destroyed just
after it at termination (`temp-extend-aggregate-namespace.cpp`); and for a block variable with static storage duration
its `staticInit` now owns them as `run`'s `owning` does for the others (`State.extended` emptied around its dynamic
initialization, the temporaries put after it in `State.constructed`, or those `owning` recorded at the program's start
for a constant-initialized one; destroyed if an exception leaves the initialization;
`temp-extend-aggregate-block-static.cpp`). A temporary a reference member of an extended temporary binds is created
during that temporary's initialization, so before it, and destroyed after it ([class.temporary]/11:
`temp-extend-aggregate-note.cpp` prints `t2`).

**[D]** (S45) The temporaries a by-value parameter's or the exception object's reference members extend (`ownedExtends`,
section 14) are `TExpr.extend` in its initialization, owned by the object whose initialization creates them, which is
not a variable. `initParams` (C++ `initParams`) empties `State.extended` around each parameter's initialization and
gives the parameter what it collected: a parameter destroyed at the end of the full-expression (the policy's record,
`paramAtEnd`) has them just after it among the full-expression's temporaries (`temps := p :: ext ++ temps`, so
destroyed just after it and before the temporaries created before them, `temp-extend-aggregate-parameter-order.cpp`
prints `fh1|ght2`); one destroyed when its function exits has an entry in `State.ownedBy` (C++ `ownedBy`), keyed by its
allocation, which `endParams` reads where the function, or an inherited constructor's initialization (`inheritInto`,
`call`'s `keep`), ends: each such parameter in the reverse order of the construction, its temporaries just after it.
Under the default policy every parameter with a reference member is destroyed at the end of the full-expression (the
policy entry, section 14), so `ownedBy`'s parameter entries only matter for another policy; both ends were checked by
hand with the policy's new clause disabled (`f1h` for `h(f(T0{M{1}}))`). An exception leaving a parameter's initialization
destroys the temporaries that initialization extended, the parameter not being constructed, as a reference variable's
path does ([except.ctor]/3); the earlier parameters keep theirs (`temp-extend-aggregate-parameter-exception.cpp`).
`.throwE` collects the temporaries the exception object's initialization extends into `State.ownedBy` under the
exception object's allocation; `handle` destroys them just after the exception object at its last point of potential
destruction ([except.throw]/4), a rethrow keeps them (the allocation is the same), a handler's copy refers to them, an
exception leaving the initialization destroys them, the exception object not being constructed
(`temp-extend-aggregate-exception-object-init.cpp`), and `std::terminate` destroys neither the exception object nor
them, whatever the policy's unwinding (`terminate-temp-extend-aggregate-exception-object.cpp`). Such a temporary is
allocated as an automatic one (not zero-initialized first; [I] [basic.stc.general]/2 gives temporaries static, thread or
automatic storage duration and says nothing of one a reference member of an object with dynamic storage duration binds).

**[I]** A subobject without an entry inherits from the object it is a direct subobject of (`inheritState`):
Unconstructed and Destructed pass down; a member or an element of an object in StartedConstructing is
Unconstructed (members are initialized after the bases, [class.base.init]/15); every other state gives
Constructed, the subobject's own initialization or destruction not being tracked (an aggregate member during
the members' initializations, a trivially destructible member after the members' destruction): those
undefined cases are not detected, and no defined program is called undefined.

**[I]** Which object is "the object under construction or destruction" `x` of [class.cdtor]/4 and of the
[I] below: constructors and destructors of the subobjects of one object run nested, each inside those of
the objects it is a base class subobject of, so `x` is the object under construction or destruction with
the fewest base class subobjects among those of the lattice of the object the call's object expression
refers to (`innermost`), whose root is the object of which it is a base class subobject and which is not
one itself (`latticeRoot`): a complete object or a member subobject. [intro.object]/5's "complete object of
`x`" is the complete object containing members too; read literally, /4 would make undefined a call through a
base class subobject, long constructed, of an object of which `x`'s object is a member; the reference reads
it as that lattice's root (candidate wording issue).

**[D]** (S22) `dynamic_cast` ([class.cdtor]/6, [class.base.init]/18) among the checks of the states, after
[expr.dynamic.cast]/7's (section 14): if the lattice of the object the operand points to has an object under construction or
destruction, the innermost `x` (`innermost`, the [I] above, as for /4), the operand "refers to the object
under construction or destruction" ([I]: as /4's sibling case, any base class subobject of that lattice
does, the draft's example's `a` pointing to `B`'s sibling `A`), and: if `x` is in StartedConstructing,
the cast is performed during its ctor-initializer before all the mem-initializers for its base classes
have completed, undefined by [class.base.init]/18 ("a dynamic_cast performed before the mem-initializers
for base classes have completed", `ub-dyncast-base-init.cpp`; read, as for member function calls, of the
object the operation is for, not of every function called from a ctor-initializer); else if the operand's
static class is neither `x`'s class nor one of its base classes, undefined by [class.cdtor]/6's second
sentence (its example's `dynamic_cast<B*>(a)`, `ub-dyncast-cdtor-example.cpp`; `ub-dyncast-cdtor-sibling.cpp`,
`-dtor-sibling.cpp`, `-derived.cpp`, the operand of the most derived class's type); else **[I]** if the
object pointed to is not `x` or one of its base class subobjects, which only a repeated base class allows
(an `A*` to `L`'s `A` in `R`'s constructor, `D : L, R`, both derived from `A`), undefined too: the first
sentence considers `x` a most derived object of its class, which does not contain the object, so the draft
defines no result ([defns.undefined]; Clang and GCC give `L`'s subobject, whose record holds `L`;
`ub-dyncast-cdtor-repeated.cpp`). Otherwise `x` is considered a most derived object of its constructor's or
destructor's class (/6's first sentence): the record of the dynamic type of the subobject holds exactly
that class at `x`'s place, in every mode (a base class subobject constructed or destroyed as such, with
virtual base classes the records of S17: the shared `V` holds `B` at the place of `D`'s `B`), which the
machine checks (an internal error otherwise), so the run-time check runs on `x`'s class and table:
`dyncast-cdtor-example.cpp` (the example's defined casts: `dynamic_cast<B*>(v)` gives `B`'s subobject, a cast
to `D` or `A` fails), `dyncast-cdtor-base.cpp` (a downcast of `this` from a base class's constructor and
destructor fails, and `void*` gives the base class subobject, also at a nonzero offset),
`dyncast-cdtor-called.cpp` (from a function the constructor calls), `dyncast-cdtor-virtual-dtor.cpp` (in a
destructor run for a base class subobject with a shared virtual base), `dyncast-cdtor-delegating.cpp` (a
delegating constructor's body, BasesConstructed), `dyncast-cdtor-member.cpp` (from a member's constructor,
the enclosing object after its bases), `dyncast-base-init-ok.cpp` (a member's mem-initializer). Clang and GCC
agree on every defined case.

Proved in `formal/Formal/Construction.lean`: the steps are only inserted (`withDynamic`'s list is a sublist
of `withStates`'s); BasesConstructed comes after every base class subobject's initialization and before every
member's; the states a constructor's list records for its object are StartedConstructing, then
BasesConstructed, each once (an inline default constructor's, with its last step, `constructionStates`); a
plan of destruction's states are construction's in the reverse order, each at the mirrored place, the ranks
increasing through both.

What the subset's machine has of the dynamic type besides (S14 to S17, section 14): for an object of a dynamic class (polymorphic, or with a virtual base class) its "dynamic type?", one record for
each of its subobjects with a virtual table pointer of its own (its virtual base class subobjects'
included, which the constructor of the most derived object records too, and a base class subobject's
constructor once its own bases are initialized), shared by the primary bases above it, each with the path to it from an
object of the recorded class (its canonical path in a most derived object of that class) and where that object is (S17:
for one constructed or destroyed as a base class subobject, its place in the most derived object, as the Itanium
construction virtual tables give), which semantic analysis's constructors and destructors set: the class whose base class
subobject is being initialized (between StartedConstructing and BasesConstructed), the class whose
members and body run (BasesConstructed to Constructed), the class whose destructor runs
(StartedDestructing to DestructingBases), and none outside the lifetime.

**[D]** (S23) Exceptions ([except]; `Machine.lean`: `Stop.thrown`, `Unwind`, `Guard`, `raise`, `handle`,
`State.guards`, `State.caught`; C++ `Machine::Exc`, `Guard`, `raise`, `handle`). An exception in flight is a
result of the machine's monad distinct from every stop, `Stop.thrown a u`: `a` is the allocation of its
exception object, an object with dynamic storage duration of its own ([except.throw]/3), and `u` where it
goes. It is caught only by the cleanup points and by the try block whose handler the search found; every
other construct passes it on unchanged.

- The search for a handler happens at the throw, before anything is destroyed, as the Itanium C++ ABI's two
  phases do: `State.guards` holds, newest first, the try blocks whose compound-statement control is in, with
  their handlers' types ([except.throw]/2: "most recently entered ... and not yet exited"), the bodies of the
  functions with a non-throwing exception specification being executed (`TFun.nothrow`, with their call
  depth), the dynamic initialization of a non-block variable ([basic.start.dynamic]/8) and the
  initialization of a handler's variable ([except.throw]/9). `raise` takes the first guard that ends the
  search: a try block with a handler that matches (`Catch.select`), or any other guard; none at all is the
  case of [except.handle]/8. That guard is recorded in the exception (`Unwind.guard`), with the call depth
  from which the frames' objects are destroyed on the way (`Unwind.depth`) and, for a guard that invokes
  `std::terminate`, its situation (`Unwind.term`). When the policy recorded that the stack is not unwound
  (no handler found; the initialization of a non-block variable with no handler), `raise` stops at once with
  `std::terminate`.
- Unwinding ([except.ctor]/1, /2): the cleanup points catch the exception, destroy what they own if the
  frame's call depth is at least `Unwind.depth` (`unwinds`), and throw it on: a full-expression its
  temporaries (`fullExprD`, the reverse order of the completion of their initialization, as when it
  completes), a block its variables constructed and not yet destroyed (`execSeq`; one whose own
  initialization the exception left is not constructed: its allocation ends, nothing is destroyed), a call
  the parameters whose lifetime ends when it exits ([expr.call]/7, by the policy's per-parameter record; the
  others are temporaries of the caller's full-expression), a handler its variable and the exception object
  (below). A temporary, a parameter or an exception object whose initialization the exception left is not
  constructed. Every destructor runs as at any other time, so its construction states, the records of the
  dynamic type and all the checks of [basic.life] and [class.cdtor] hold during unwinding (the virtual call
  from a base class's destructor runs the base class's overrider).
- A guard that invokes `std::terminate` receives the exception after the unwinding it allows and stops
  with `Stop.terminate`, an outcome of its own (`Outcome.terminate`, printed `terminate: <situation>`): the
  body of a non-throwing function after the objects of the functions it called and, as the policy recorded,
  its own; the initialization of a handler's variable after the copy constructor's frames, which exit via
  the exception (as Clang and GCC do); the program itself, when the policy unwinds the stack with no handler.
  `std::terminate` also ends a `throw;` with no handled exception ([expr.throw]/3). Output written before it
  stays; the objects with static storage duration are not destroyed ([support.start.term]: `std::abort`).
- A try block whose handler the search found (`Catch.select` gives the handler and the match's conversion,
  `Catch.Conv`) runs it (`handle`): its variable, a block variable of the handler's block scope, is allocated
  and initialized from the exception object or its base class subobject ([except.handle]/15: `TExpr.caught`,
  `TExpr.caughtValue`, in the context `Ctx.caught`) under the guard of [except.throw]/9; then the handler is
  active and its exception object is pushed on `State.caught`, whose first is the currently handled
  exception ([except.handle]/9, /10), which `throw;` raises again with the same exception object
  ([expr.throw]/3). When the handler exits, its compound-statement's objects are destroyed, then its
  variable, then it leaves `State.caught`, and then, unless it exits by rethrowing its own exception object
  and while no other active handler has it (a nested handler of the same rethrown exception), the exception
  object is destroyed ([except.throw]/4: the last of its points of potential destruction).
- [stmt.dcl]/3: a block variable with static storage duration whose initialization exits via an exception is
  not initialized: `staticBusy` loses it and the paths `TGlobal.unconstructed` return to Unconstructed, so the
  next pass through its declaration tries again (`except-static-retry.cpp`).
- **[D]** (S23) [except.ctor]/3: "If the initialization of an object other than by delegating constructor is
  terminated by an exception, the destructor is invoked for each of the object's subobjects that were known
  to be initialized by the object's initialization and whose initialization has completed", in the reverse
  order of that completion. Semantic analysis records it, not the machine: in each list of initializations,
  after the initializations of each subobject known to be initialized, a step `TExpr.done ty complete` (C++
  `TK::Done`) at the subobject's path, for a type with a destructor to run (`Env.doneAt`, `Env.memberDone`):
  each base class subobject and member a constructor's list initializes ([class.base.init]), the virtual base
  class subobjects of a most derived object included (/3's note), those of an implicitly defined copy
  constructor ([class.copy.ctor]) and of an implicitly defined default constructor whose list is inlined,
  each member of an aggregate initialization ([dcl.init.aggr]), designated ones and those from default member
  initializers or `{}` included, and each element of an array ([dcl.init.general]: default-, value- and
  copy-list-initialization), also within a member. Not an anonymous union member or a union's variant member
  (the subset has no union member with a destructor to run), nor the place of a virtual base class in a
  base class subobject. A subobject destroyed as a base class subobject of a class with a virtual base class
  is marked so (`complete` false), as its plan of destruction destroys it. The machine keeps, for each
  initialization of an object by a list in progress, the subobjects whose steps it has passed
  (`State.known`, C++ `Machine::known`; `initKnown` around a constructor's list and body, a declared object's
  list, `initObject`, and a `build` prvalue's), a subobject's step superseding those within it (an aggregate
  member's own members are destroyed by its destruction, its user-provided destructor first: GCC destroys
  the members without it, catalogue `aggregate-member-destructor-unwind`), and when an exception that unwinds
  that frame terminates the initialization, destroys them, the last completed first, by their plans
  (`except-ctor-*.cpp`). A member default-initialized by a trivial default constructor, which has no
  initialization of its own in the list, is still known to be initialized (`except-ctor-no-own-init.cpp`):
  the machine could not infer it from the paths of a flattened list. The object itself is not destroyed,
  its storage ending with it (a block static's is tried again, below). [except.ctor]/4: the
  compound-statement of a delegating constructor exiting via an exception destroys the object by its plan of
  destruction (`except-ctor-delegating.cpp`); its target, a constructor of the object, destroys what it
  initialized.

**[D]** (S42) Const objects ([basic.type.qualifier]/1: "an object of type `const T` or a non-mutable subobject of
a const object"; the subset has no `mutable`, so every subobject of a const object is one) and [dcl.type.cv]/4:
"Any attempt to modify ([expr.assign], [expr.post.incr], [expr.pre.incr]) a const object during its lifetime
results in undefined behavior". Semantic analysis decides which objects are const and the machine only follows
(DESIGN.md component 7):

- complete objects: semantic analysis records them in `Program.constObjs` (C++ `Program::constObjs`; `Env.markConst`,
  `constObject`): the variables of a const-qualified type or of an array type of const elements (the parser puts an
  array's const in its elements, [basic.type.qualifier]/3), at namespace and block scope, block statics, static
  data members, parameters of definitions and handlers' variables included; the temporaries a reference to const
  binds that it extends (`Obj.temp`; [dcl.init.ref]/5: "the temporary materialization conversion is applied,
  considering the type of the prvalue to be cv1 T4", a const type for the subset's references to const, or a
  temporary of a const class prvalue of which a reference binds a subobject, `extendRoots`; since S43 also the
  temporary of a class prvalue a reference to const binds through its conversion to a base class, `refPrvalue`,
  before a bug of S42) and the one a
  handler of a reference to const of a pointer type binds; the `type_info` objects ([expr.typeid]/1: an lvalue of
  type `const std::type_info`). The temporaries of full-expressions that are const objects are `TExpr.constObj`
  around their `temp` (C++ `TK::ConstObj`; `tempOf`): the temporary a parameter of reference to const type binds
  ([dcl.init.ref]/5) and the temporary materialized from a class prvalue of type `const T` ([expr.type]/2, S39).
  A string literal object is an array of const elements ([lex.string]/1), const from its creation. The exception
  object is never one ([except.throw]/3: its type has no top-level cv-qualifiers), so a handler of a reference to
  const may modify it through a const_cast and `throw;` rethrows it modified (`const-cast-exception-object.cpp`).
  The machine makes the allocation of such an object const (`Alloc.const`, C++ `Alloc::isConst`; `markConst`,
  `setConst`) at the end of its initialization: after a declaration's, a global's constant or dynamic
  initialization, a block static's dynamic initialization, a handler's variable's, before a function's body for
  its parameters, and after a `constObj`'s temporary is initialized;
- subobjects: the members of a class of a const-qualified type or of an array type of const elements, by their
  indices, once per class in its layout (`ClassLayout.constMembers`, C++ `Layouts::constIdx`): const objects in
  every object of the class;
- the check (`constInEffect`, C++ `Machine::constInEffect`), in `writeAt`, the one path of every modification
  (`TExpr.assign`, `compound` for compound assignment and prefix `++`/`--`, `postIncr`; the copy of cells by a
  trivial or defaulted assignment operator, the assignments of a user-provided one, and an assignment that makes a
  union member active): undefined ("modification of a const object during its lifetime [dcl.type.cv]/4") when the
  scalar or object written is within the complete object of a const allocation, or below a const member on its
  path, and that const object's const semantics are in effect: [class.ctor.general]/4, "const and volatile
  semantics are not applied on an object under construction. They come into effect when the constructor for the
  most derived object ends", and [class.dtor]/5, "They stop being in effect when the destructor for the most
  derived object starts", by the construction state (S19) of the most derived object of the const object
  containing the written subobject (`mostDerivedAt`: the const object itself, or the element of an array of class
  type on the way, each a most derived object, [intro.object]/6): in effect where it is Constructed or has no
  state, not in StartedConstructing to BasesConstructed nor StartedDestructing to Destructed (`constSettled`). A
  complete object is const only from the end of its initialization, so during a constructor of a const object,
  its delegating constructor's body ([I] consistent with the delegating-constructor [I] above: the object's
  initialization by the constructor of the most derived object ends with the delegating constructor) and the
  functions they call, it may be modified through `this` or a pointer from it (`const-cast-construction.cpp`), as
  in its destructor and each element's of a const array (`const-cast-destruction.cpp`); after the constructor, a
  pointer it saved modifies a const object (`ub-const-object-after-construction.cpp`). Initialization is never a
  modification (`storeVal` from an initialization, constructors' mem-initializers, the records of the dynamic
  type, construction states).

**[I]** (S42) A const member of non-class type is a const object within its lifetime from the end of its own
initialization, though the object it is a member of is under construction: [class.ctor.general]/4 exempts "an
object under construction", which the member is not, and its "most derived object" ([intro.object]/6) is itself.
So `struct S { const int a; S() : a(1) { const_cast<int&>(a) = 2; } };` is undefined
(`ub-const-object-member-in-constructor.cpp`), as Clang's and GCC's constant evaluators find; a const member of
class type is under construction only while its own constructor runs (`const-cast-member-construction.cpp`,
`ub-const-object-member-object.cpp`). A write to a const member before or during its own initialization is
flagged by [dcl.type.cv]/4 too; it is undefined anyway ([basic.life]/8: the glvalue accesses an object whose
lifetime has not begun), so no defined program is called undefined.

**[I]** (S42) An object with no construction state (an aggregate during aggregate initialization, MODEL 9.1's
untracked objects): its const semantics come into effect at the end of its initialization, where its lifetime
begins ([basic.life]/2), so a member of a const aggregate modified through the variable during the aggregate
initialization of a later member is defined (`const-cast-aggregate-initialization.cpp`: Clang's constant evaluator
accepts it, GCC's rejects it, catalogue `const-aggregate-initialization-modification-constant`); a member declared
const is const from its own initialization (`ub-const-object-aggregate-const-member.cpp`, both compilers agree).

**[D]** (S42) Before S42 no program could reach the check: every modification of a const object needed a
glvalue of a const-qualified type to be converted to a non-const one, which only a const_cast or a cast in C-style
or functional notation that casts away constness performs, and those stopped (S40) or were not parsed; the
snapshot of every program of `tests/run` and of `tests/deviations`, both tools, all dialects, orders and
policies, is unchanged but `later-cast-away-const.cpp`'s (now `cast-away-const.cpp`).

**[D]** (S54) Indirections and reference glvalues. The typed tree tells them apart: `TExpr.deref` (C++ `TK::Deref`) is
the draft's indirection, unary `*` ([expr.unary.op]/1), a subscript `E1[E2]` (`*((E1)+(E2))`, [expr.sub]/1), `->` and
`->*` (`(*(E1)).E2`, [expr.ref]/1), `*this`, and the operand of `typeid(*p)`; `TExpr.refGlv` (C++ `TK::RefGlv`, S54's
first commit, behaviour-preserving) is the glvalue a reference designates, from the pointer value that stands for it: an
id-expression or a member naming a reference (variables, static data members, reference members), a call of a function
returning an lvalue reference (functions, member functions, operator and assignment operator calls), the reference
parameter of the implicitly defined copy functions and their trivial forms, and `dynamic_cast` and `static_cast` to
reference types (`dynCastRef`, `downcastRef`, and the identity form of `dynCastRef`). An indirection checks the storage of
the object pointed to (`derefPtr`, `liveAlloc`: undefined for the null pointer value, past the end, and, [basic.compound]/6,
through a pointer value not valid in the context of the evaluation, whose region of storage has ended; the message stays
`[basic.life]`'s "use of an object outside its lifetime"); a reference's glvalue checks nothing (`refLoc`): [dcl.ref]/6's
note, "The object designated by such a glvalue can be outside its lifetime", and binding ([dcl.init.ref]/5), naming,
returning ([stmt.return]/6) and passing on a reference perform no indirection. What uses the object checks it, with the
messages it had: the lvalue-to-rvalue conversion (`readAt`), modifications (`writeAt`), member access (`memberStep`),
member function calls, `.*` (`memAccess`), `dynamic_cast` and `typeid` ([basic.life]/7, /8, [expr.dynamic.cast]/7,
[expr.typeid]/4), conversions to virtual bases (`checkVirtual`); S43's check of [dcl.ref]/6's evaluation of a reference
before its initialization is `readAt`'s, unchanged. `Alloc.live` is the storage, not the lifetime: it ends where the
storage does (`kill`: a block's exit, a full-expression's end, a parameter's end by [expr.call]/7's policy, program
termination); lifetimes end earlier through the construction states (a destructor's plan), union members (`setActive`)
and the policy's parameter ends, so "an object outside its lifetime whose storage remains" is what those record, and a
model of storage without objects is not needed by any program both compilers run. [I] (candidate Core issue) The draft is
silent on a glvalue whose region of storage has ended: [basic.life]/8 speaks of the time "before the storage which the
object occupied is reused or released", [basic.compound]/6 of pointer values only, and [dcl.ref]/6 makes binding undefined
only where the object is not type-accessible. The subset binds, names, returns and passes on such a reference without
undefined behavior, and makes any access to the object undefined (there is no object: [defns.undefined]'s omission), as
it does for an object outside its lifetime; Clang's and GCC's constant evaluators agree (below). Bug found and fixed (both
tools, present since references were evaluated as `deref`): a reference result designating a local of a function whose
call has ended was called undefined where nothing accessed it (`int& r = f();` never read, `f();` discarded, `&r == &r`,
`g(f())` bound; `ref-dangling-result-bound.cpp`, `-address-compare.cpp`, `param-reference-result-bound.cpp`), also in
the constant mode (`constexpr-fn-dangling-reference-unused.cpp`). `Formal/RefGlv.lean`: `derefPtr_refLoc` (an indirection
is a reference's glvalue followed by `liveAlloc`), `derefPtr_live` (they agree on live allocations, so every program whose
reference glvalues designate live objects evaluates as before), `refLoc_state`, `refLoc_dead`, `evalL_refGlv`,
`evalL_deref`.

**[D]** (S55) Constructors and destructors in the constant mode. Since S55 the constant mode invokes constructors and
destructors of classes that are neither polymorphic nor have a virtual base class as reference execution does: `ctorInto`,
`inheritInto` and `inheritedInto` run the constructor's list and body, with `this` the object's address, and `destroyObj` runs
a destructor's plan ([class.dtor]/13), the snapshot carrying the plans of the classes complete at the point
(`Env.dtorPlans`, step 1). Before any step, the invocation is checked (`constCtor`, `constDtor`): `Env.callWhy` at the point
through `Env.constCallWhy` (a member function of the implementation's library is not in the reference yet), an implicitly
defined or defaulted constructor or destructor (`unknown`) is constexpr and invoked; a constructor of an object of a class
with records of the dynamic type stops (`dynSlice`, slice 3b). The construction states are those reference execution sets:
the steps semantic analysis wrote into the constructors' lists (`setState`, `finish`, `TExpr.done`) and the plans, and the
checks of [class.cdtor]/1, /3, [class.base.init]/18 and [basic.life]/7 read them; `State.constPhase` (S46) is set only by the
run-time constant phase at the program's start and never in the constant mode, so the checks are made there. An object
whose lifetime did not begin within the evaluation (`outsideVarF`) has no construction states, which is "within its
lifetime" (`stateOf` none), as [expr.const.core]/9 says of it. The result object of a class prvalue whose initialization is
evaluated for a variable or a temporary a reference extends (`constEvalObj`, `State.cresult`) begins unconstructed when a
constructor initializes it, as `declUnconstructed` makes a variable at run time, so `constexpr S s(&s.a);` is
[class.cdtor]/1's undefined behavior there as at run time.

**[D]** (S56) Records of the dynamic type, member calls and outside polymorphic objects in the constant mode. Since S56 the
constant mode creates and destroys objects of polymorphic classes and of classes with virtual base classes as reference
execution does: the `.setDynamic` steps of their constructors' lists (`withDynamic`) set the records (`Val.dyn`) in the
evaluation's allocations, and the plans' `dynamic` and `vdynamic` steps set and end them during destruction
([class.cdtor]/4), in complete-object and base-subobject modes (`TFun.vinits`, `TExpr.asBase`, `DtorPlan.vparts`), so
`dynSlice` and its stops are gone. Member function calls (`invoke`'s `.mcall`) run as at run time: the object expression's
glvalue, `peelBases`, the records' checks of [basic.life]/7 and [class.base.init]/18, for a virtual call the final overrider
from the snapshot's tables (`Program.vtables`, step 1) with `recordSub`, `overriddenEntry` and `upcastPtr`, [class.cdtor]/4
and [class.abstract]/6, the construction states' checks; the invocation of the function the machine calls, for a virtual call
its final overrider, is checked by `Env.callWhy` at the point before its body (`constMember`), and counted in the depth by
`call`; `this` is the object expression's address ([expr.const.core]/2's "in a constexpr function that is being evaluated as
part of E"). `dynamic_cast` and polymorphic `typeid` run `dynCastPtr`, `dynCastRef` and `typeidClass` on the snapshot's
`dynClasses`; their failures that throw are `NotConstant.badCast` (`badCastUnreachable` where `std::bad_cast` is not yet
defined, `Consts.badCast`) and `badTypeid`. The `type_info` objects of the constant mode are allocations of the
implementation's `std::type_info` made on demand, one per type (`State.ctinfos`, `constTypeInfo`; MODEL 9.2's S56 [D]), and
`type_info::operator==` compares the types they describe (`constTypeInfoEq`). An object whose lifetime did not begin within
the evaluation (`State.outside`) that is usable in constant expressions gets, after its cells, the records of its completed
construction (`dynRecords`: each most derived object of a dynamic class within it, `Layouts.dynObjs`, its class at each record
of `Layouts.ownersComplete`), the dynamic type constant evaluation knows (`Consts.dynKnown`); one not usable has none, and its
dynamic type is constexpr-unknown (/9): a virtual call on it is `NotConstant.virtualUnknown` (new: "an invocation of a virtual
function for an object whose dynamic type is constexpr-unknown"), a `dynamic_cast` or `typeid` on a glvalue referring to it
`dynUnknown`, where an id-expression of the evaluation named it (`OutsideObj.named`); reached only through a pointer value or a
reference usable in constant expressions, or by a pointer operand of `dynamic_cast`, S50's [I] (`dynUnknownVia`, a stop; a
virtual call, a stop naming the case), `dynUnknownAt`. A non-virtual member function called on such an object is invoked, its
lifetime including the evaluation (/9). **[I]** A reference not usable in constant expressions whose lifetime did not begin
within the evaluation is treated as binding to an unspecified object (/9) of the referenced type, one per reference
(`State.cunspec`, `unspecObj`), whose dynamic type is constexpr-unknown: reading the reference gives that object's address,
so naming, binding and passing the reference on are constant, as /9's example has it (`swam.phelps()`, `how_many(swam)`;
before S56 every read of the reference was `unknownRef`, and its member calls stopped); a read or modification of the object, a
comparison of its address and a result into it are `unknownRef` (S41's reading of such a reference), a virtual call on it
`virtualUnknown` (/9's `swam.lochte()`); a static_cast of it to a derived class, and such an object of a class with a virtual
base class, stop, since their results depend on its unknown dynamic type.

**[D]** (S60) Variant members of class type with non-trivial special members. A member becomes active by its initialization
(a mem-initializer, a default member initializer, aggregate initialization, `initSub`'s `setActive`) or by an assignment that
creates it ([class.union.general]/5: built-in or trivial, of a member of a class type with a trivial default constructor that is
not deleted); making another member active ends the lifetime of the one before without running its destructor
([basic.life]/1, /5: `setActive` empties its cells, so its records of the dynamic type, and removes the construction states
within it), as it always did; a union's destructor, user-provided or not, destroys no variant member, and a non-union class's
destroys no anonymous union member ([class.dtor]/13, `DtorPlan`), so nothing destroys them but [except.ctor]/3 (below). A
member function called for an object within a member that is not the union's active member, or of a union without one, is
undefined ([basic.life]/7, /8; `checkLifetimeCall`, C++ the same: "a member function called for a member of a union that is
not its active member"), checked before the construction states, a check that reads no record (the call accesses no member);
before S60 a non-virtual call there ran when its function read no member, and so did a user-provided assignment operator called
on a member that is not active (`u.s = S()` creates no member, the operator not being trivial). A virtual call, `dynamic_cast`
or `typeid` on such a member reads its record, gone with its cells: [basic.life]/7 as for any object outside its lifetime.
[except.ctor]/3: the variant members a constructor's initialization knows to be initialized (`Env.knownVariants`: the member a
mem-initializer nominates, else the one with a default member initializer; for an anonymous union member of a non-union class
its member so chosen) and, in aggregate initialization, the variant member an anonymous union element's initialization
initializes (`Env.anonDone`, [I] below in 14) get `TExpr.done` steps, so an exception that terminates the initialization
destroys them (`initKnown`), as Clang and GCC do for the constructor's cases.

**[D]** (S57) Union states in the constant mode's objects, at the boundary, in the folded form and in outside objects. The
machine keeps a union's active member in the union's first cell (`.int k`, none without an active member: the section on
unions in 14), and so does the constant mode, whose objects created within the evaluation change it as at run time
(`setActive`). What crosses into semantic analysis and back carries it too, as a record at the union's own path among an
object's values (`CVal.unionRec`: the member's index, `-1` for none; MODEL 9.2's S57 [D]): at the boundary `objVals` gives each
union's record before its active member's constituent values, and a union without an active member its record only
([intro.object]/11, /12: inactive union elemental subobjects have no constituent values; before S57 a stop); the folded form
(`Env.foldLits`, `unionFold`) turns each record into a step at its place, the member zero-initialized (`(q ++ [k], .zero mt)`,
which `initSub` makes active) or `TExpr.endActive` (new, C++ `TK::EndActive`: the machine's `endActive` ends the active
member, its record and cells without a value and the construction states within it gone, as `setActive` leaves the member
before), so at run time a folded object's union without an active member is what a constructor that initializes no variant
member leaves: a read of a member is undefined ([basic.life]/8, `checkActive`), an assignment makes it active
([class.union.general]/5). An outside object usable in constant expressions (`outsideCells`) is made with each record's
member active (`activeCells`) or none (`inactiveCells`), so `constEvalDestroy`'s object is too. The termination pass (S57):
the temporaries with static storage duration that references extend are recorded with their objects (`State.staticTemps`, C++
`staticTemps`), and those `Program.constDestruction` names (a constexpr reference's temporary whose destruction invokes a
user-provided constexpr destructor, S55's constant destruction) are destroyed with the constexpr variables there, after every
other object with static storage duration ([basic.start.term]/3; before, just after their reference, /4's order); among
themselves in the reverse order of their construction (/3 leaves it open: their destructions have no effect beyond
themselves).

**[D]** (S58) The start of termination. After `main` returns and before any destruction ([basic.start.term]/1), the
termination pass decides which of the other constructed objects with static storage duration have constant destruction
(MODEL 9.2's S58 [D]): each one within its lifetime whose destruction is not trivial and invokes no function that is not
constexpr (`termCandidates`: variables, static data members, block variables whose initialization completed, [stmt.dcl]/4,
and the temporaries references extend to static storage duration, `State.staticTemps`; not `Program.constDestruction`'s,
decided at translation) gets [expr.const.defns]/3's hypothetical destruction in the constant mode on a copy of its cells
(`constEvalDestroyCells`: a fresh state from the query of the end of translation, `ConstQuery.ofProgram`; the copy an
allocation created within the evaluation, its name designating it, `State.cresult`; its pointer values converted by
`termTarget`), the run-time state unchanged. The pass then destroys the objects without constant destruction in /4's order,
then those found to have it that are not usable in constant expressions, then the usable ones with `Program.constDestruction`'s
(`termOrder`), each group in the reverse order of deemed construction, each by the machine's ordinary `destroyObj`; an
object whose destruction is trivial is not among them, its lifetime ending after every destruction (`kill`) as before. A
stop of the evaluation stops the program, not in the reference yet ("the constant destruction at termination of an object
with static storage duration ...").

**[D]** (S59) Block variables with static storage duration of reference type, and those first initialized during termination.
A block variable of reference type declared `static` is elaborated as one of another type (`elabVars`, C++ the `isStatic`
branch): a `TGlobal` with `block` set, classified where it is declared (constant initialization when `Env.classify` says so,
[basic.start.static]/2, [expr.const.init]/4, /5: bound to an object with static storage duration or to a temporary whose
initialization is constant), potentially-constant and so usable in constant expressions in its scope when constant-initialized
([expr.const.init]/6, /7, `Env.potentialRef`, `Env.storeConst`; [dcl.constexpr]/6 for a constexpr one, `Env.constexprVar`), the
temporaries it extends of static storage duration (`TExpr.extend`, [class.temporary]/6), owned by it as a namespace-scope
reference's are (`State.extendedBy`, `State.extended` for a dynamic initialization) and destroyed just after it, at its deemed
construction ([class.temporary]/11, [basic.start.term]/4; a constant-initialized one's temporary created at the program's start
and destroyed as if the reference were dynamically initialized, S20's [I]); an exception leaving its initialization destroys the
temporaries it extended and the next pass retries ([stmt.dcl]/3, as for S44's reference members); in the constant mode control
passing through its declaration is [expr.const.core]/2.2's unless it is usable (`NotConstant.staticVar`). A constexpr one whose
temporary's destruction invokes a user-provided constexpr destructor joins `Program.constDestruction` (S55), destroyed last only
if constructed ([stmt.dcl]/4). After a body semantic analysis keeps, with its block variables, the temporaries they extend that
constant evaluation reaches (`Env.keepStatics`, `Env.blockTemps`). The termination pass is a worklist (`termPass`; C++ the loop over
`TItem`s): each object destroyed in turn (a block variable's destruction marked begun first, [basic.start.term]/5), then the objects
whose construction completed during that destruction (block variables first initialized then, with the temporaries they extend;
`State.constructed`'s new entries, newest first) merged into the rest by groups (`termMerge`: each before every object of its group
and of the later groups whose destruction has not begun, so destroyed after the destruction in progress, in the reverse order of
deemed construction within each group; MODEL 14's S59 [I]). Their constant destruction is decided when their initialization
completes (`termDecide`, through `Ctx.termEval`, which `run` sets to `constEvalDestroyCells` on the query of the end of translation
for the pass only; C++ `termConsiderAll` in `StaticInit` while `termQ` is set; 9.2's S59 [I]); found ones are in
`State.termFoundL` (C++ `termFound`) with those found at the start, and join the groups by usability (`termGroup`). One whose
destruction is trivial keeps its lifetime until `kill`. Unchanged: a second pass does nothing ([stmt.dcl]/3), a pass after its
destruction is [basic.start.term]/5's undefined behavior, and an exception leaving its initialization within a destructor leaves a
body with a non-throwing exception specification (std::terminate, [except.handle]/7, either `--terminate-unwind`).

**[D]** (S61) Lifetimes ended by explicit destructor calls and pseudo-destructor calls. An explicit destructor call
(`TExpr.dtorCall`, C++ `TK::DtorCall`) evaluates its object expression as a member call does (`peelBases`, `memberStep`), and:
the object is of the destructor's class ([class.dtor]/16, else undefined; through a null pointer value indirection's
[expr.unary.op]/1 first); in the constant mode, an object whose lifetime did not begin within the evaluation is
`NotConstant.destruction` (9.2); one whose lifetime ended ([class.dtor]/18: an entry of `Alloc.ended` at or above it, or its
destruction begun or complete by its construction states) is undefined; then the usual rules for member functions
(`checkBaseInit`, `checkLifetimeCall`: a union member that is not active, an object whose construction has not begun). For a
virtual call the record of the dynamic type gives the final overrider's object (`virtualFinal`, factored out of `.mcall`'s
evaluation, with [class.cdtor]/4 and `checkSibling`), [class.dtor]/16's example's `B_ptr->~B()` destroying `D`'s object. The
object is destroyed by its class's plan (`destroyObj`), in complete-object mode exactly when it is not a base class subobject
(`latticeRoot`; [class.dtor]/13), its states set as an implicit destruction sets them; then `endLifetime`: a member of a union
that is its active member leaves the union without one (`endActive`), so a later assignment can make a member active
([class.union.general]/5); any other object gets an entry in `Alloc.ended` (C++ `Machine::endedEntries` from `Alloc::ended`), a
list beside the construction states ([D]: considered, a construction state `destructed` set without a plan; rejected because an
object without tracked states is within its allocation's lifetime by `stateOf`, and states inherit into subobjects as the plans
need, while an ended lifetime must reach scalars too). A pseudo-destructor call (`TExpr.pseudoDtor`) ends its scalar's lifetime the
same way; a prvalue object expression is evaluated, with no effect ([expr.prim.id.dtor]/3). Uses: an access through a glvalue to
an object at or within an `ended` entry is undefined ([basic.life]/8: `checkEnded` in `readAt`, `readUChar`, `writeAt`, so
`++`, compound assignment and trivial copies too), a member function call for one too ([basic.life]/7, `checkLifetimeCall`);
`setActive` and `endActive` remove the entries within a union's members with their states. Implicit destruction
(`checkDestroyEnded` in `destroyObj`, before its plan's body and after it for its subobjects, in `destroyAll`, the termination
pass, and the C++ `full()`'s loops) of an object of class type at or within which an `ended` entry is, not within a union member,
is undefined: [class.dtor]/18, and [basic.life]/11 for a non-trivial destructor ("even if the block is exited with an
exception"). [I] (docs/UNCLEAR.md) For a trivial destructor too: [class.dtor]/14 invokes it implicitly, /18 makes that undefined,
as [expr.prim.id.dtor]/3's `C().C::~C()` with `struct C { };` and /18's example (no triviality condition) have it, against
[basic.life]/11's "if T has a non-trivial destructor" (candidate Core issue; Clang's and GCC's constant evaluators agree). [I]
(docs/UNCLEAR.md) An object of scalar type whose lifetime a pseudo-destructor call ended is destroyed again at its block's exit
with no effect: no destructor is invoked and no rule makes it undefined (candidate Core issue; Clang's and GCC's constant
evaluators call it undefined, catalogue `pseudo-destructor-block-exit-constant`). The hypothetical destruction at termination
copies the entries with the states (`termCopy`). An allocation without entries, every allocation of a program without explicit
destructor calls and pseudo-destructor calls, behaves exactly as before (`Formal/DtorCall.lean`: `endedAlong_nil`,
`endedWithin_nil`, `stateOf_ended`).

**[D]** (S62) The reuse of storage by placement new-expressions (`TExpr.placementNew`, C++ `TK::PlacementNew`). The machine
evaluates the placement argument, performs `operator new(std::size_t, void*)` itself (it returns its argument,
[new.delete.placement]/2, /3; DESIGN.md component 7), and a null pointer value is undefined ([expr.new]/22). The object `o` the
argument points to (`placeTarget`) must be of the allocated type ignoring cv-qualification, a complete object or a subobject that
is not potentially-overlapping (a member, an element, a member of a union, active or not) whose containing object is within its
lifetime ([intro.object]/2: no `Alloc.ended` entry at or above it, the unions above it active, its construction state
constructed or untracked), and not under construction or destruction: then the new object is `o`'s complete object or its
corresponding direct subobject, at the same allocation and path, and `o` is transparently replaceable by it ([basic.life]/9),
so names, pointers and references to `o` designate it (/10) with no change to them ([D]: the machine reuses the path; considered:
a new allocation with a forwarding entry, rejected as every glvalue and pointer would need it). Every other case stops, naming
it (another type, storage of `unsigned char` arrays, a base class subobject, past the end, storage whose duration has ended, a
subobject of an object outside its lifetime, an object under construction or destruction, a const object a placement
new-expression created, a const-qualified allocated type in a subobject's storage); a const complete object with static or
automatic storage duration (`Alloc.const` without `Alloc.constNew`: variables, parameters, temporaries a reference to const
binds, string literal objects), or a subobject of one, is undefined ([basic.life]/12; the subset has no `mutable`). Then the
storage is reused, after the allocation function returns and before the new-initializer is evaluated ([basic.life]/2,
`reuseAt`): a member of a union becomes its active member (`setActive`, which ends the lifetime of the member active before
without its destructor, [class.union.general]/5, /6); `o`'s lifetime ends with no destructor run ([basic.life]/6); its cells
lose their values and are marked indeterminate (`Alloc.indet`, C++ `Cell::indet`), and the construction states, `Alloc.ended`
and `Alloc.vacant` entries at or below it are gone. The initialization runs in place as a declaration's (`declSteps`, `initList`
item by item, `initKnown`), its zero-initialization first keeping the marks so that a read of the storage before the
new-initializer writes it is undefined ([basic.life]/2's example `new(&x) S(x.m)`, /10's "once the lifetime of the new object
has started"); the marks of the cells it leaves unwritten go when it is complete if it zero-initialized, and stay otherwise.
**[I]** (docs/UNCLEAR.md) An object a placement new-expression default-initializes has dynamic storage duration
([expr.new]/10), so its bytes have indeterminate values ([basic.indet]/1's first bullet), not the values the old object left
("retains its initial value": no storage was obtained): a read is undefined ([basic.indet]/2; GCC at -O2 and both constant
evaluators agree, Clang's binaries keep the old value); a copy of a class object with such cells and an unsigned char read of
one, which the cells cannot tell from erroneous values, stop (until S72, whose [D] below carries them). **[I]** (docs/UNCLEAR.md) The object created in the storage of a
const member keeps the member's constness (`ClassLayout.constMembers`): a modification through the new-expression's result is
undefined ([dcl.type.cv]/4; GCC's constant evaluator agrees). **[I]** (docs/UNCLEAR.md) An object created in the storage of a
member of an object under construction is not its subobject, the containing object's lifetime not having begun
([intro.object]/2, [basic.life]/2): a stop at run time, not a constant expression (Clang and GCC take it for the member). A const
complete object created by a placement new-expression is const from the end of its initialization (`Alloc.const` with
`Alloc.constNew`: dynamic storage duration, so [basic.life]/12 does not apply to its storage), and the name of the object it
replaced designates it, so a modification is undefined. When the initialization ends by an exception, the subobjects known to
be initialized are destroyed ([except.ctor]/3), the deallocation function `operator delete(void*, void*)` is called with no
effect ([expr.new]/27, [new.delete.placement]/7), and the storage holds no object (`vacate`): a member of a union leaves its
union without an active member, any other place gets an `Alloc.ended` entry and an `Alloc.vacant` one ([D]: considered, the
construction states; rejected as untracked objects inherit their states and scalars have none, as for S61's entries), so an
access is undefined ([basic.life]/8, `checkEnded` naming the placement new-expression) and so is an implicit destruction of an
object of class type there ([basic.life]/11, "another object of the original type does not occupy that same storage location";
for a trivial destructor [class.dtor]/18, S61's [I]). Afterwards block exit, full-expressions, termination and plans of
destruction destroy the new object as the original (`checkDestroyEnded` finds no entry). An allocation untouched by a placement
new-expression has no `vacant` or `indet` entry and behaves exactly as before (`Formal/PlacementNew.lean`: `vacantAlong_nil`,
`indet_nil`, `stateOf_new`, `clearRange_outside`, `filterBelow_keeps`).

**[D]** (S63) Objects with dynamic storage duration (`TExpr.newObj`, `TExpr.deleteObj`; C++ `TK::NewObj`, `TK::DeleteObj`). A
non-placement new-expression whose allocation function is `operator new(std::size_t)` makes a new allocation of the allocated
type (`allocRaw`), marked `Alloc.dynamic` (C++ `Alloc::dynamic`): its key is its index among the allocations, the counter every
allocation shares, never reused ([basic.stc.dynamic.allocation]/2: a new value while the old is not deallocated; [D] considered:
a counter of its own, rejected as every pointer value already names an allocation by its index); the allocation function's
invocation precedes the new-initializer's evaluations ([expr.new]/25). Its cells have indeterminate values (`Alloc.indet`,
[basic.indet]/1: storage for an object with dynamic storage duration obtained), but for a zero-initialization first
([dcl.init.general]/9: `new S()`, `new int()`), which writes every cell; the initialization runs in place as a declaration's
(`declSteps`, `initList` item by item, `initKnown`, the construction states and records of the dynamic type as a variable's), a
const allocated type const from its end (`setConst`; [basic.life]/12 is about static, thread and automatic storage duration).
When the initialization ends by an exception, the subobjects known to be initialized are destroyed ([except.ctor]/3), the
storage is deallocated (`kill`: [expr.new]/27, the deallocation function /29 selects, [expr.delete]/9's `operator delete(void*,
std::size_t)`), and the exception goes on. The result is a pointer to the object. No block exit, full-expression, plan of
destruction or termination pass knows the allocation: an object with dynamic storage duration is destroyed only by a
delete-expression ([basic.stc.dynamic.general]/1; `Formal/NewDelete.lean`'s `termCandidates_constructed`), so a leak at
termination runs no destructor (Clang and GCC agree, `new-leak-termination.cpp`). A single-object delete expression evaluates
its operand; the null pointer value does nothing (no destructor, [expr.delete]/5; the policy calls no deallocation function,
DESIGN.md component 1). Otherwise, each case undefined with its rule in the message: a pointer into an allocation that is not of
dynamic storage duration (an automatic, static, temporary or member object, or one a placement new-expression created in such
storage; [expr.delete]/2), into storage a delete-expression already deallocated ([new.delete.single]/10's precondition,
[structure.specifications]/3.4), past the end or to an array element, or to a subobject that is neither the object nor a base
class subobject of it (/2); a base class subobject whose class has no virtual destructor (/3: the static type not similar to
the dynamic type). An operand pointing to an object of another type than its static type (a pointer from `void*` by
`static_cast`) stops. **[I]** (docs/UNCLEAR.md) "A pointer value that resulted from a previous non-array new-expression" is read
as a pointer to the object of an allocation a non-placement new-expression made, whatever new-expression created the object now
there: after `p->~S(); new (p) S;` the delete-expression of `p`, or of the placement new-expression's result, is defined (Clang
and GCC agree), and one of a pointer into automatic storage is undefined under either reading. For a class, the destructor is
invoked with [class.dtor]/16's member-call checks ([class.dtor]/18: an object whose lifetime an explicit destructor call ended,
or whose destruction has begun; [basic.life]/7), a virtual destructor by the record of the dynamic type to its final overrider
(`virtualFinal`, /10: the deleted object the most derived one), the destruction in complete-object mode for the most derived
object ([class.dtor]/13); a destructor that throws calls `std::terminate` (destructors are non-throwing). Then the storage is
deallocated (`kill`, `Alloc.live` false; [new.delete.single]/15, [basic.stc.dynamic.deallocation]/5): an indirection through a
pointer into it is undefined ([basic.compound]/6, `liveAlloc`'s message for an allocation of dynamic storage duration), and
its boolean conversion and comparisons treat it as the pointer to its object (S53's [I], a policy entry of DESIGN.md component
1). A placement new-expression into storage of dynamic storage duration reuses it as S62 reuses any storage, and the
delete-expression destroys the new object. An allocation not of dynamic storage duration behaves exactly as before
(`Formal/NewDelete.lean`: `killOne_other`, `killOne_live`, `leaked_none`).

**[D]** (S64) Array objects with dynamic storage duration (`TExpr.newArray`, `TExpr.deleteArray`; C++ `TK::NewArray`,
`TK::DeleteArray` with `Program.newArrs`). An array new-expression whose allocation function is `operator new[](std::size_t)`
evaluates its bound first when it is not a core constant expression ([expr.new]/8, the allocation function's argument): a value
less than zero before its conversion to std::size_t, a size of the allocated object over the implementation-defined maximum
(DESIGN.md component 1's `maxObjectSize`, 2^63 - 1 bytes), or a new-initializer providing for more elements than the value
is invalid (`newArrayValid`), and the new-expression then allocates nothing and evaluates `Program.badArrayNewLength`, the
`throw std::bad_array_new_length()` semantic analysis elaborated at the end (`badCast`'s pattern; without `<new>` none, and an
invalid value stops, DESIGN.md component 12). Otherwise it makes one allocation of the type "array of n T" with the value `n`
(the machine's `Ty.array`; one larger than the machine's capacity, `newArrayCellLimit` cells, is a `limit`, never attempted),
marked `Alloc.dynamic` and `Alloc.arrayNew` (C++ `Alloc::arrayNew`), its cells indeterminate; then the first `k` elements, those
the new-initializer provides for, are initialized by its initializations (zeroed first where a declaration's would be), and
every later element as [expr.new]/9's hypothetical element: copy-initialized from an empty initializer list for a
braced-init-list (zero, then default member initializers, as aggregate initialization initializes an element without a
clause, [dcl.init.aggr]/6.2), value-initialized for `()`, default-initialized without a new-initializer, each recorded known to
be initialized once complete (`TExpr.done`), the later elements of a class with constructors unconstructed until theirs
([class.cdtor]/1). An exception leaving an element's initialization destroys the completed elements in the reverse order of
their construction ([except.ctor]/3), deallocates the storage ([expr.new]/27) and goes on. An array of const elements is a const
object from the end of its initialization. The result is the pointer to element 0 (`Ptr.elem a [] 0 n`), and for `n` 0 the
pointer past the end of the array object of no elements. **[D]** An array of no elements is no type of the language
([dcl.array]/1: a bound greater than zero), but an array new-expression creates such an array object ([expr.new]/8): the machine
represents it as an allocation of type "array of 0 T" with no cells, so every indirection through its result is past the end
(undefined, [basic.compound]/3), pointer arithmetic gives only `p + 0`, and an array delete expression deletes it. **[I]**
(docs/UNCLEAR.md) Two such results compare by [expr.eq]/4.1: each pointer represents the address one past the end of its array
object and, by the letter, the address of that complete object too, so `new int[0] != new int[0]` is unspecified (a stop at run
time, not constant in a constant evaluation), though Clang's and GCC's binaries give unequal addresses
([basic.stc.dynamic.allocation]/2). Never destroyed implicitly, as S63's objects. An array delete expression evaluates its
operand; the null pointer value does nothing; otherwise, undefined with the rule in the message: a pointer into an allocation not
of dynamic storage duration, into one a non-array new-expression made, or to anything but the initial element of the array
object a previous array new-expression gave (another element, a member's or a variable's array: [expr.delete]/2; a placement
new-expression's result is excluded by /2 itself, "whose allocation function was not a non-allocating form"), into storage
already deallocated ([new.delete.array]/9), or a pointer to a base class subobject of the initial element (/3: the static type
of the elements not similar to their dynamic type, a virtual destructor notwithstanding). Then each element is destroyed in
order of decreasing address (/5: `destroyObj` on the array type, S61's checks included: an element an explicit destructor call
ended is [class.dtor]/18's, `Formal/NewArray.lean`'s `destroy_reverse`), a destructor that throws calls `std::terminate`, and
the storage is deallocated (`kill`). A single-object delete expression of an array new-expression's pointer is undefined with
/2's own message (`Alloc.arrayNew`; before S64 no allocation had the mark, `Formal/NewArray.lean`'s `alloc_not_arrayNew`).

**[D]** (S65) The nothrow and alignment forms (14's S65 [D]): the alignment argument, the `const std::nothrow_t&` argument and,
for an array, the bound are evaluated in the order semantic analysis recorded ([expr.call]/8: indeterminately sequenced; the
sequencing step's `Seq`; Clang and GCC evaluate the bound, then the new-placement as written, the policy's `ltr`); then, for an
array with an invalid bound, a nothrow form's value is the null pointer value of the result type, no allocation function called,
no initialization, no exception ([expr.new]/8.2.1), otherwise S64's throw; then the allocation function is called: an alignment
value that is not a valid alignment value is undefined ([new.delete.general]/1; the policy's valid alignments, every power of two
std::size_t represents, DESIGN.md component 1), and the allocation records it (`Alloc.align`, C++ `Alloc::aligned`, `align`). A
nothrow form never fails (component 1), so it never returns null and [expr.new]/22's null result is reached only through the
invalid bound. An exception leaving the initialization calls the nothrow form's matching placement deallocation function
([new.delete.single]/19, [new.delete.array]/17), which deallocates as S63's; for the aligned form without nothrow the normal
lookup's function has no alignment parameter, and its precondition fails: undefined ([new.delete.single]/11,
[new.delete.array]/10; 14's S65 [I]). A delete-expression or array delete expression whose operand's storage an aligned form
returned is undefined at the call of its deallocation function, after the destructors ([expr.delete]/9 selects one without an
alignment parameter for a type without new-extended alignment: `Alloc.deletable`, `Formal/NothrowNew.lean`'s `deletable_aligned`;
S78: for a type with new-extended alignment one with it, checked against the storage's argument, `deallocAlignWhy`, 9.1's S78
[D]); a nothrow form's storage
is released as `operator new(std::size_t)`'s (the "corresponding non-placement function", [new.delete.single]/6). The size
parameter's equality ([new.delete.single]/11) holds for every delete-expression of the subset (DESIGN.md component 1).

**[I]** (S65, docs/UNCLEAR.md) [expr.new]/7: `new T[]()` allocates an array of no elements: `()` supplies no initial element,
and "the number of initial elements supplied in the new-initializer" is zero. **[I]** (S65, docs/UNCLEAR.md) [expr.new]/8 for a
bound of a floating-point type: its value before the conversion to std::size_t is judged by the bullets (`FloatArith.boundValue`,
C++ `boundValueFloat`): less than zero (`-0.5` too) or such that the size of the allocated object would exceed the maximum
(`1e30`, a positive infinity) is invalid, before [conv.fpint]/1's undefined conversion, whose result is used for nothing; a NaN is
undefined by [conv.fpint]/1; otherwise the bound is the truncated value. The node records the bound's floating-point type
(`TExpr.newArray`'s last field, C++ `NewArr::boundFloat`), the machine holding floating-point values by their encodings.

**[D]** (S66) Array placement new-expressions whose allocation function is `operator new[](std::size_t, void*)` (DESIGN.md
component 7's S66 [D]): the placement argument and a run-time bound are evaluated in the order semantic analysis recorded
([expr.call]/8; Clang and GCC evaluate the bound first, the policy's `ltr`); an invalid bound gives the null pointer value, no
allocation function called, no initialization, no exception, the form's exception specification being non-throwing
([expr.new]/8.2.1, [new.delete.placement]/5; also with a null placement argument, which no allocation function is then given;
catalogue `placement-new-array-invalid-length`: Clang's binaries do not check the bound, GCC's throw); a null placement
argument is undefined (/22). No allocation, no array allocation overhead (/17, /21's example; DESIGN.md component 1): the new
array object "array of n T" is created in place of the array object of that type (cv ignored, [basic.life]/9) whose first
element, or which, the placement argument points to (`placeArrayTarget`: a complete array object or an array member or element,
a union's array member included, with S62's checks on it, `placeAt`: storage whose duration has not ended, [basic.life]/12's
const complete object undefined, a const object a placement new-expression created, a containing object outside its lifetime and
an object under construction or destruction stops); its storage reused before the new-initializer (`reuseAt`: the old elements'
lifetimes end without destructor calls, /6; their cells indeterminate; a union's array member made active,
[class.union.general]/6), the elements initialized as the allocating form's (the first `k` by the new-initializer, then each
later one), a complete array of const elements const from the end of its initialization (`Alloc.constNew`, as S62's), one in a
subobject's storage a stop. The names, pointers and references of the old array and its elements designate the new ones
([basic.life]/10), the records of the dynamic type of polymorphic elements set by their constructors. On an exception the
completed elements are destroyed in reverse order ([except.ctor]/3), `operator delete[](void*, void*)` does nothing, and the
storage holds no object: [D] the array object's place and each of its innermost elements' get entries in `Alloc.ended` and
`Alloc.vacant` (`vacateArray`; a union's array member leaves its union without an active member instead), so a later access is
undefined ([basic.life]/8) and so is the implicit destruction of an element of class type there ([basic.life]/11,
`checkDestroyEnded`, which finds entries at or below the object destroyed; with the array's entry alone the element destructors
would run). The result is the pointer to the initial element, the placement argument's. Any other placement argument (an array
of another bound or element type, a non-array object, an element other than the first, past the end) needs an object of another
type in an object's storage and stops, naming its case. **[I]** (S66, docs/UNCLEAR.md) An array of no elements (`new (buf)
int[n]` with `n == 0`) occupies no storage, so it reuses none ([basic.life]/2) and ends no lifetime: the value is the placement
argument, the elements of the array it points into keep their lifetimes and values; a placement argument not pointing to an
object of the element type or into an array of them, or into storage whose duration has ended, stops. **[I]** (S66,
docs/UNCLEAR.md, candidate Core issue) [expr.delete]/2's array sentence is about the pointer value: after an array placement
new-expression in place of the array object an array new-expression created, its result and the array new-expression's pointer
are one value, a pointer to the first element of the array object that occupies the allocating new-expression's storage
(`Alloc.arrayNew`), so an array delete expression of either destroys the new elements and deallocates the storage; of one into
storage that is not an array new-expression's own array object (automatic, static, a member of a dynamic object) it is
undefined by /2 (`Alloc.dynamic`, `Alloc.arrayNew` kept by the reuse: `Formal/ArrayPlacement.lean`'s `reusedAlloc_*`).

**[D]** (S67) Storage that holds no object (`TExpr.allocCall`, C++ `TK::AllocCall`; DESIGN.md component 7's S67 [D]). A call of
a replaceable allocation function by its operator-function-id evaluates its arguments in the order recorded ([expr.call]/8), an
alignment argument that is not a valid alignment value undefined ([new.delete.general]/1, S65's policy), a size beyond the
maximum size of an object a `limit` (DESIGN.md component 1), and makes a new allocation (`allocStorage`): of type `void` with no
cells, holding no object (`Alloc.noObj`, C++ `Alloc::noObj`), with the size argument and the family (`Alloc.call`, `operator new` or
`operator new[]`) and the alignment argument if any (S65's `Alloc.align`), live, never reused; its value is a pointer to its start
(`Ptr.whole a [] false`), distinct for every call, a request for zero size included ([basic.stc.dynamic.allocation]/2). [D]
Considered: an allocation of type "array of n unsigned char" (an object, which the storage is not, and every access through it
would be defined); a field `Alloc.storage` with the size only, the family in `Alloc.arrayNew` (rejected: `arrayNew` says an array
new-expression's array object, which [expr.delete]/2 tests). That pointer compares (`ptrCmp`: by allocation and offset, so equal
to itself and to the placement new-expression's result converted to `void*`), converts to and from `void*` and is passed on;
`fromVoid` to an object type stops (the choice of the "suitable created object", MODEL 9.4's S67 [I]), and so does every access
to such storage (`liveAlloc`'s stop, `noObjStop`). A placement new-expression, single (S62) or array (S66), whose placement
argument points to the start of such storage creates its first object there when it fits (`placeFirst`, `firstObj`: its size at
most the size requested, its alignment at most the storage's, `Alloc.storageAlign`, DESIGN.md component 1's default new
alignment): the allocation takes the allocated type and its cells, indeterminate ([basic.indet]/1), and holds an object of dynamic
storage duration ([expr.new]/10) that nothing destroys implicitly; one that does not fit stops (docs/UNCLEAR.md: the draft names
no rule for an object larger than the storage; both compilers' AddressSanitizer report an overflow). When its initialization ends
by an exception, the storage holds no object again (`emptyAgain`, [expr.new]/27: `operator delete(void*, void*)` does nothing).
Afterwards the allocation behaves as one S62's placement made: an explicit destructor call ends the object's lifetime (S61's
`Alloc.ended`), a second placement new-expression of the same type transparently replaces it (S62's `placeTarget`), one of another
type stops, pointer arithmetic from the object at the start that leaves it stops (`inCallStorage` in `ptrAdd`: implicit object
creation may have made it an element of an array, [intro.object]/2, docs/UNCLEAR.md), arithmetic within its subobjects is as
anywhere. A call of a replaceable deallocation function (`deallocCall`): the null pointer value does nothing
([basic.stc.dynamic.deallocation]/4); otherwise undefined, with the precondition in the message ([new.delete.single]/10, /11, /17,
/18, [new.delete.array]/9, /10, /15, /16, [structure.specifications]/3.4), for a pointer into storage no allocation function
allocated (automatic, static, temporaries, a non-allocating form's), storage already deallocated, storage of the other family
(`operator new` storage, a call's or a single-object new-expression's, `Alloc.dynamic`; `operator new[]` storage, a call's or an
array new-expression's, `Alloc.arrayNew`), a pointer that does not represent the block's start (an interior address; an array
new-expression's elements after the policy's Itanium array cookie, `arrayCookie`, DESIGN.md component 1), a missing, unexpected or
different alignment argument (`Alloc.align`), a size argument other than the one the allocation function was passed (a call's, the
allocated type's size for a single-object new-expression's, n times the element size plus the cookie for an array
new-expression's). Then the storage is deallocated (`kill`, `Alloc.callFreed` for the messages of later uses): the lifetimes of the
objects in it end without destructor calls ([basic.life]/1.4, /5), later indirections are [basic.compound]/6's (`liveAlloc`),
comparisons S53's [I]. A delete-expression of a pointer into storage an allocation function call returned: holding no object, a stop
(whether a new-expression's pointer value is there depends on implicit object creation; one converted from the call's `void*` stops
before anyway); holding the object a placement new-expression created at its start, **[I]** (docs/UNCLEAR.md, [expr.delete]/2's
entry, reading (a)) "a pointer value that resulted from a previous non-array new-expression" (the placement new-expression is
one), so the destructor runs as for S63's and then [expr.delete]/9's `operator delete(void*, std::size_t)` with the block's
address and the size of the deleted object, undefined unless the storage is `operator new`'s, requested for that size
([new.delete.single]/10, /11; **[I]** docs/UNCLEAR.md: "the allocation function that returned ptr" is the replaceable one, not
the non-allocating form the placement new-expression called); an array delete expression of any pointer into such storage is
undefined by [expr.delete]/2 (no array new-expression whose allocation function was not a non-allocating form gave it). **[I]**
(docs/UNCLEAR.md) A pointer the allocation function returned, converted after a placement new-expression created an object at the
start of the storage, points to that object, as [basic.life]/9 has it for an implicitly created object of its type the new one
transparently replaces ([intro.object]/14, /16): the machine's pointer to the storage's start and to the object are one value; a
conversion to a type of which no object pointer-interconvertible with it exists there stops. An allocation that no such call made
behaves exactly as before (`Formal/AllocCall.lean`: `allocStorage_spec`, `allocStorage_noObj`, `liveAlloc_noObj`,
`deallocCall_null`, `deallocCall_size`, `firstObj_spec`, `firstObj_large`; `Formal/RefGlv.lean`'s `derefPtr_live` restated with
`noObj` false).

**[D]** (S68) Implicit object creation in the storage an allocation function call returned, chosen at the first operation whose
definedness depends on the objects created (DESIGN.md component 7's S68 [D]; 9.4's S68 [I]). [intro.object]/16 makes the call
create the objects that give the program defined behaviour ([intro.object]/13) and return a pointer to one at the storage's start
(/14); the machine makes that choice lazily, as the program's operations reveal what is needed. Until then the storage holds no
object (S67's `Alloc.noObj`), and a pointer converted from the call's `void*` to a pointer to an object type designates the
storage's start (`fromVoid`: no stop any more, the storage's alignment checked; `derefPtr`: an lvalue for the start, no check,
except "indirecting through a pointer returned from a request for zero size", undefined, [basic.stc.dynamic.allocation]/2). The
choice (`implicitChoose`, C++ the same) is made at the first access, member access, member function call, explicit destructor or
pseudo-destructor call, pointer-to-member access or derived-to-base conversion through a glvalue or pointer of type `T` designating
the start (`resolveAt` in `readAt`, `readUChar`, `writeAt`, `memberStep`, `.base`, `.memAccess`, `.mcall`, `.dtorCall`,
`.pseudoDtor`; `startPtrAs` in `.upcast`), or pointer arithmetic by a nonzero amount on a pointer to `T` there (`startForArith` in
`ptrAdd`, which now takes the element type, C++ `TExpr::value` with its top bit): the allocation becomes the maximal array of `T`
that fits, `n / sizeof(T)` elements (`Alloc.implicit`, C++ `Alloc::implicit`), its cells indeterminate ([basic.indet]/1: dynamic
storage duration), within their lifetime, without construction states or records of the dynamic type, for a type whose creation
starts the lifetime of every subobject (`createsAlive`: an implicit-lifetime type, [basic.types.general]/8, [class.prop]/8,
`ClassLayout.implicitLifetime`, all of whose subobjects are of such types, no reference member). [D] The maximal array, not one
object: every pointer arithmetic on such pointers that some choice makes defined is defined in it (an array of `T` at the start
has at most that many elements, and an array of arrays only shortens the range of `T*` arithmetic), and an element is what an
object of type `T` at the start can be; a program can tell only by pointer arithmetic, which a smaller array would make
undefined. Considered: one object of `T` (rejected: `q + 1` past the end, `q[1]` undefined for storage of two `T`s), and choosing
at the conversion from `void*` (rejected: two conversions to different types of which only one is used, `implicit-object-two-
pointers.cpp`, would stop or be called undefined). Undefined at the choice where no choice is defined: an access through a type
too large for the storage ([intro.object]/13: "in its specified region of storage"), arithmetic there or on a zero-size request's
pointer ([expr.add]/4), an access through a class that is not an implicit-lifetime class (none can be created, so none is within
its lifetime, [basic.life]/8); a stop for an implicit-lifetime class with a subobject that is not of an implicit-lifetime type
(/13's note: its lifetime does not begin, which the machine's objects cannot say) and for pointer arithmetic on a pointer to a class
that is not an implicit-lifetime class (an array of it is an implicit-lifetime type whose elements' lifetimes do not begin). After
the choice, the start of the storage designates, by the type of the glvalue or pointer used (`resolveAt`, `fromVoid`,
`startForArith`): the array itself, its first element, or an object pointer-interconvertible with that element ([basic.compound]/5,
[expr.static.cast]/12), so pointers converted before the choice to the type chosen designate its first element; a use through
another type is undefined where no object of a type it is type-accessible through can be within its lifetime at the start beside
the chosen one (`unrelatedAt`: neither type that of a subobject of the other, counting the signed and unsigned counterparts, no
character type, no empty class: [intro.object]/9, [basic.lval]/11; `ub:intro.object.implicit.create`'s int-then-float example),
else a stop. Comparisons and differences read the start as the first element (`normStart`). A member of a union implicitly created
there, before any member is made active: a read of a scalar other than `unsigned char` is undefined under both readings of
docs/UNCLEAR.md's [intro.object]/13, [basic.life]/2 entry, anything else a stop (`implicitActive`); an assignment nominating the
member makes it active as anywhere ([class.union.general]/5). A placement new-expression: of the element type at the storage's
start, into the first element (`implicitPlaceArg`: [intro.object]/2, the array within its lifetime, the corresponding direct
subobject, transparently replaced, [basic.life]/9, /10); of the scalar a placement new-expression created first there, arithmetic
from it makes it the first element of the maximal array of its type (`implicitAround`, the choice in hindsight: the call created
that array, the new scalar its first element by /2; only for a scalar, whose pointers all point to its start, so no path into it
changes; a class object stops as in S67); of another type over a live object there a stop; of another type after the lifetime of
the object a placement new-expression created there ended (an explicit destructor or pseudo-destructor call, or an exception's
`vacant`), the first object anew (`reuseAnew`): a new allocation for the new objects (`Alloc.reuses`), the old one dead
(`Alloc.reusedBy`, [basic.life]/1.5), so a pointer into the old objects keeps pointing to them (/10: not transparently replaceable)
and its use is undefined (`liveAlloc`'s message, [basic.life]/7, /8), while the pointer to the start designates what is there now
(`canonStart`, in `derefPtr`, `refLoc`, `fromVoid`, `ptrAdd`, `ptrDiff`, `ptrCmp`, the placement new-expressions, the
delete-expression and `deallocCall`), comparisons of the two allocations by offset (`storageRoot`). [D] Considered: retyping the one
allocation (rejected: a pointer into the old object, of a path that is a path of the new type too, would designate the new object;
[basic.life]/10 makes it point to the old). A delete-expression: holding no object, undefined ([expr.delete]/2: no new-expression
gave the value, whatever was implicitly created); holding an implicitly created array, a stop (whether a placement new-expression's
object there needed the array is the choice's). A deallocation function ends the created objects' lifetimes without destructors
(S67's `deallocCall`, unchanged). An allocation no such call made, and a location other than the start of such storage, are
untouched (`Formal/ImplicitObj.lean`: `resolveAt_path`, `resolveAt_noCall`, `canonStart_noReuse`, `startForArith_zero`,
`startForArith_noCall`, `implicitActive_explicit`), and every earlier outcome, message, layout and log of both tools is unchanged
but those of the programs that stopped on these operations.

**[D]** (S69) Objects of another type and at offsets in an object's storage: regions of storage (DESIGN.md component 7's S69 [D]).
A single or array placement new-expression whose placement argument points past the end of an object, to an element other than
an array's first (an array), to an object of another type, or to a subobject of an object whose lifetime a reuse ended
(`regionWanted`; at run time only, in an allocation that is live, not const and no part of S68's reuse chains) creates its object
in a region of an object's storage (`placeRegion`): the bytes of the storage root (an allocation that is no region: a variable, a
temporary, a non-placement new-expression's or an allocation function call's storage) from the address the argument represents
(`regionBase` plus `ptrOffset`), the new object's size. In order: a region beyond the root's storage stops (`regionFits`; as S67's
object larger than the storage, the draft naming no rule); a const complete object with static or automatic storage duration is
undefined ([basic.life]/12, S62's check), a const object a placement new-expression created stops; then, if an object of the new
object's type has exactly that storage in an allocation of the root (`exactObjs`, within its lifetime or not, an inactive member of a
union included: [intro.object]/2's "which may or may not be within its lifetime"), a complete object or a subobject whose containing
object is within its lifetime, the new object is that object, S62's or S66's reuse there (`placeAt`, `reuseAt`; [intro.object]/2's
corresponding direct subobject, or [basic.life]/9's transparent replacement of a complete object, so names, pointers and references
to it designate the new object, /10); two such a stop. Otherwise the new object is a complete object with dynamic storage duration
([expr.new]/10): [basic.align]/1 ("Attempting to create an object in storage that does not meet the alignment requirements of the
object's type is undefined behavior") is checked against the policy's alignment of the root's start (DESIGN.md component 1's S69
entry, `storageBaseAlign`, `alignCase`): undefined where the address is misaligned whatever the root's address, a stop where that
depends on it; then an allocation of its own (`Alloc.region`: the root and the offset; the root's `Alloc.regions` lists it), its
cells indeterminate ([basic.indet]/1). Before the new-initializer ([basic.life]/2, "storage is considered reused after it is returned
from the allocation function"), every object within its lifetime in an allocation of the root whose storage overlaps the region ends
its lifetime, no destructor run ([basic.life]/2's "is reused by an object that is not nested within o", /6; `endOverlapping`), but
those the new object is nested within ([intro.object]/4: as a subobject, the objects at or above the place it replaces, and the arrays
of unsigned char within their lifetime that contain the storage of the complete object it is, or is a subobject of, which provide it
storage, [intro.object]/3, with the objects they are subobjects of; `regionSurvives`): each ending is an `Alloc.ended` entry and an
`Alloc.reused` one, and an `Alloc.partly` one where a subobject within its lifetime of the object lies outside the region; overlapped
elements of a providing array end ([intro.object]/3's note), the array does not; an object under construction or destruction there
stops. S62's and S66's own targets end the other allocations' overlapping objects the same way (`endOthers`; nothing where the root
has no region allocation, so every earlier program is unchanged). Afterwards: an access to an object a reuse ended, or within one, is
undefined (`checkEnded`: [basic.life]/2, /8; a glvalue of a character type a stop, which may access the new object's representation,
[basic.lval]/11), a member function call too ([basic.life]/7), a delete-expression of a pointer to one ([basic.life]/7's first
bullet), and its implicit destruction where it is of class type ([basic.life]/11 for a non-trivial destructor, [class.dtor]/18 for a
trivial one as S61's [I]); a copy of an object part of whose storage was reused stops. Addresses are the root's: [expr.eq]/4 compares
the offsets in the root's storage, so the old and the new object's pointers at one address compare equal (`storageRoot`, `ptrCmp`),
while relational comparisons and differences between two allocations stay unspecified and undefined as between any two complete
objects; arithmetic is within the new object ([expr.add]/4). The root's storage ends its region allocations' (`killOne`, C++
`killAlloc`), no destructor run. A delete-expression of an object in a region: the root decides, as S67's placement (reading (a) of
docs/UNCLEAR.md's [expr.delete]/2 entry): of a single-object new-expression's or an operator new call's storage, the destructor and
then `operator delete(void*, std::size_t)` with the block's address and the deleted object's size, undefined where the object is not
at the block's start or its size is not the one the allocation function was passed ([new.delete.single]/10, /11; `deleteSize`),
otherwise the root's storage deallocated with every object in it; of automatic, static or temporary storage undefined by /2; of an
array new-expression's or operator new[]'s storage a stop (`deleteRegion`, `deleteArrayReuse`). A deallocation function called with a
pointer into a region at its root's start deallocates the root (`deallocCall`). [D] Considered: S68's allocation of its own for the
same storage, generalized (taken: a region allocation is that, at any offset, `reuseAnew` kept for its case at the start of an
allocation function call's storage, where no region allocation exists); retyping the old allocation (rejected as S68 did: a pointer
into the old object, of a path that is a path of the new type too, would designate the new object, against [basic.life]/10, and one
allocation cannot hold two objects' cells where an array of unsigned char provides storage); byte-level cells (deferred with DESIGN.md
step 4: the objects keep one cell per scalar, and no access through another type than an object's own reads bytes). **[I]**
(docs/UNCLEAR.md) [basic.life]/10's window is not closed by the reuse that ends the lifetime, nor by an intervening object of another
type: `int i; new (&i) float(1); new (&i) int(2);` and `i` designates the new int (the [ptr.launder] example's reading; Clang and GCC
agree). **[I]** (docs/UNCLEAR.md, not decided) whether a subobject whose own storage was not reused is within its lifetime after a
reuse ended its complete object's (`p.a` after `new (&p.b) float`; `buf[0]` after `new (buf + 1) int[1]`): an access to it, a member
function call for it and a delete-expression of it stop (`Alloc.partly`, `endedCase`, `partlyStop`). **[I]** (docs/UNCLEAR.md) a
placement argument past the end of a subobject that represents the address of the next one creates the object in that one's storage
([intro.object]/2 is about storage): `new (s.a + 2) int` for `struct S { int a[2]; int b; }` is `s.b`'s corresponding direct
subobject (Clang and GCC agree); in a constant expression it is [expr.const.core]/2's bullet, whose condition is about the pointer.
[D] By [intro.object]/2 an object created exactly in the storage of an inactive member of a union of its type is that member, so
`new (u.c) int` for `union { unsigned char c[8]; int i; }` with `c` active makes `i` the active member, not an object `c` provides
storage for; an array of unsigned char provides storage where no object of the new object's type has exactly that storage. Not
modelled (stops, each naming its case): classes with base classes or bit-fields in the storage reused (since S74 modelled, 9.1's S74 [D]), a region beyond the root's
storage, an address whose alignment depends on the root's, an object under construction or destruction in it, storage of S68's reuse
chains, a const object a placement new-expression created there, object representations, `std::launder`, implicit object creation
in arrays of unsigned char and in existing storage. An allocation without region allocations and without `Alloc.reused` entries
behaves exactly as before (`Formal/StorageReuse.lean`).

**[D]** (S70) [basic.lval]/11 for scalar accesses (a bug since the first commit: `checkAccess` accepted every scalar glvalue on every
scalar object, and the cell was read and written unconverted, so an `int` read through `unsigned char` gave 257 and `-1` through
`unsigned int` was not 4294967295). An access ([defns.access]: a read or a modification) through a glvalue of scalar type `T_ref`
to an object of scalar type `T_obj` (`typeAccess`): `T_ref` similar to `T_obj` ([conv.qual]/2, `Overload.similar`) reads and writes
the value as it is; the signed or unsigned type corresponding to `T_obj` ([basic.fundamental]/2: the standard integer types' pairs,
`correspondingB`), and `char` or `unsigned char` on a narrow character type ([basic.fundamental]/7: `char`, `signed char`,
`unsigned char`, `char8_t`, one byte whose value representation is the object representation, /6, /9), are type-accessible by value:
a read gives the value of `T_ref` with the object's representation, a write stores the value of `T_obj` with the written value's
representation ([basic.fundamental]/3: congruent modulo 2^N, `accessValue` by `convertInt`; `char`'s signedness the target's,
DESIGN.md component 1); `char` or `unsigned char` on any other scalar type accesses its object representation, a stop (build order
step 4); anything else is undefined with the rule in the message. `std::byte` is outside the subset; a reference's cell, which is
no object ([dcl.ref]/1), is read as before; S68's `resolveAt` also takes a scalar object at the start of an allocation function
call's storage type-accessible by value. [expr.add]/6 (`addSimilar`, a bug of the same age): arithmetic on a pointer to `T` into
or past an array whose element type, or an object whose type, is not similar to `T` is undefined, a pointer to `char` or `unsigned
char` a stop (stepping through an object representation, docs/UNCLEAR.md), the start of an allocation function call's storage exempt
(S68 resolves it). [expr.const.core]/2's conversion from `void*` (`voidPtrOk`, `NotConstant.voidPtr`; before S70 not checked, so a
constant evaluation read an `int` through `unsigned*`): in the constant mode the operand is the null pointer value or points to an
object whose type is similar to the target's (the object it points to, before [expr.static.cast]/12's pointer-interconvertible
step: GCC accepts the member's type, catalogue `constexpr-void-pointer-interconvertible-member`). **[I]** (docs/UNCLEAR.md) No type
corresponds to `char` ([basic.fundamental]/2 defines "corresponding" for the signed and unsigned integer types; `char` is neither,
/7), so a `char` is not type-accessible through `signed char` (`ub-type-access-char-as-signed-char.cpp`); Clang's and GCC's
binaries cannot tell.

**[D]** (S70) Implicit object creation by an explicit call of the non-allocating `operator new(std::size_t, void*)` or `operator
new[](std::size_t, void*)` (DESIGN.md component 7's S70 [D]). Semantic analysis makes the call `TExpr.allocCall` with the form's
parameter list (before S70 a stop; C++ `TK::AllocCall` with the kinds `Size`, `Ptr`), sequenced as a call ([expr.call]/8), and
`whyNot` gives the invocation's rule of the header's constexpr definition (`Env.callWhy`), so constant expressions reach the
machine. The machine (`nonAllocCall`, `nonAllocAt`): in the constant mode the call returns its argument and creates nothing
([intro.object]/16: "Except during constant evaluation"; [new.delete.placement]/2: "Returns: ptr"), [expr.const.core]/2's
conversion bullet deciding the conversion of the result. At run time, after `canonStart`: the null pointer value gives itself
([I] below); the start of storage an allocation function call returned holding no object, the region within it, gives the pointer,
S68's lazy choice unchanged; a pointer to an object within its lifetime, the region (the size argument's bytes there, [I] below)
within its storage root's storage, gives a pointer to the start of a new allocation standing for the region (`Alloc.viewOf` with
the argument, `Alloc.region` at the argument's offset in its root, `call` with the size, `noObj`; the root's `regions` lists it,
so it ends with the root's storage, and `rootFamily` skips it, so no reuse sees it), whose objects are chosen at the first operation
whose definedness depends on them, as S68 chooses (`viewChoose` from `resolveAt`, `startForArith`; `startPtrAs` through
`resolveAt`): where the object the argument points to, or an object of the operation's type pointer-interconvertible with it, gives
the operation defined behavior (`viewTarget`: type-accessible by [basic.lval]/11, or for arithmetic similar to the pointer's type,
[expr.add]/6), the empty set: the result is the argument from then on (`Alloc.viewOf`'s second field, `canonStart`), no lifetime
ends; otherwise, for a type that implicit object creation can create there (`createsAlive`) and that fits the region, the maximal
array of it within the region, where the region lies within an array of unsigned char within its lifetime that can provide storage
for it ([intro.object]/3: not const, no allocation function's, no new-expression's, not within a union, constructed, no element
ended, no region object in it) and every byte of the region is an element with an indeterminate value or every one an element with
an erroneous value ([basic.indet]/1: the bytes keep their values, so the created objects' values are indeterminate or erroneous):
the allocation becomes a region allocation holding it (S69's), its cells indeterminate or erroneous, aligned by S69's `alignCase`
(misaligned whatever the root's address undefined, depending on it a stop), the elements it overlaps ending their lifetimes
(`Alloc.ended`, `Alloc.reused`; [basic.life]/2), the array and the objects it is within keeping theirs (nested, [intro.object]/4);
undefined where no choice makes the operation defined (a type that does not fit the region, a class that is not an implicit-lifetime
class, a misaligned start); every other case a stop naming it (the bytes have values, whose objects' values would come from their
representations; the region elsewhere than in such an array; a base class subobject, an object under construction or destruction,
storage whose duration ended, an allocation function call's storage holding objects, a region beyond the root's storage). A
placement new-expression whose placement argument is the start of such a region before the choice takes the empty set
(`commitView`), its own invocation creating no object (9.4's S70 [I]). A deallocation function or delete-expression on such a pointer
sees its root (S69's `regionBase`). **[I]** (docs/UNCLEAR.md) "The returned region of storage" of a non-allocating form is the size
argument's bytes at its pointer argument, and with no object created the result is the argument ("Returns: ptr"), pointing to what
it points to (S67's [I] for zero objects, the pointer value the argument's). **[I]** (docs/UNCLEAR.md) The null pointer value as the
argument: no precondition is stated, so the call returns it and creates nothing, at run time and in constant evaluation (an explicit
call; a placement new-expression's null result is [expr.new]/22's undefined behavior as before). [D] Considered: a choice at the
call (rejected: the objects the operations after it need are known only then, and the call's own effect on lifetimes would have to be
undone); marking the storage with the regions of such calls and stopping wherever a type mismatch occurs in them (rejected: every
check of a later use, not only the result's, would need the marks, while only the result's pointer can point to a created object,
[intro.object]/14, so a pointer standing for the region is exact).

**[D]** (S71) Implicit object creation's choice beyond the first maximal array (DESIGN.md component 7's S71 [D]; 9.4's S71 [I]).
*Subobjects whose lifetimes the creation does not start* ([intro.object]/13's note; [basic.life]/3 for references): the
outermost subobjects of an object implicit object creation creates that are not of implicit-lifetime types, and its reference
members, get entries in `Alloc.ended` and in the new `Alloc.unbegun` (C++ `Alloc::unbegun`, a list in `endedEntries`), a sublist of
`ended` as S62's `vacant` and S69's `reused` are (`unbegunPaths`, `unbegunIn`; not below a union, whose members' lifetimes the
creation never begins, S69's reading). So `ended`'s prefix rule makes them and everything within them outside their lifetime: an
access (`checkEnded`), a member function call (`checkLifetimeCall`), a destructor call (`.dtorCall`, before [class.dtor]/18's check),
the destruction of an enclosing object (`checkDestroyEnded`) and a copy reading one with scalars (`readAt`'s class case) are undefined
by [basic.life]/3, /7, /8, with messages of their own; a placement new-expression in the storage of one, its containing object within
its lifetime, creates it ([intro.object]/2: S62's `placeTarget` and `reuseAt`, whose `reusedAlloc` drops the entries at or below
it). `createsAlive` is no longer the test of what the choice can create: an implicit-lifetime class with such members, an
aggregate with a reference member, and, for pointer arithmetic, an array of a class that is not an implicit-lifetime class (an array
type is an implicit-lifetime type whatever its element type, [basic.types.general]/8; `elemUnbegun`: each element not begun) are
created; a class with a record of the dynamic type never is (none is an implicit-lifetime class), and an access through a class that
is not an implicit-lifetime class stays undefined (S68). [D] Considered: construction states (`.unconstructed`), rejected: they are
the constructors' chain, their checks name [class.cdtor]/1, /3 and a member access forming an lvalue, while [basic.life]/7, /8 are
about the uses, and `stateOf` inherits from the enclosing object; a field of its own beside `ended`, rejected: every check of
`ended` (accesses, calls, destruction, placement's containing object, `reusedAlloc`, S69's overlap) applies unchanged.
*A placed class object becomes an array's first element* (`classAround`, C++ the same): pointer arithmetic by a nonzero amount on a
pointer of its type to the object of class type a placement new-expression created first at the start of an allocation function
call's storage (S67's `placeFirst`) makes the maximal array of its class the choice, as `implicitAround` does for a scalar, but as an
allocation of its own (`Alloc.aroundOf`, the placed object's `Alloc.around`): its elements but the first are the new allocation's,
with indeterminate values and, for a class that is not an implicit-lifetime class, not begun; the first element is the placed
object's own allocation, unchanged, so every pointer and lvalue into it, stored in cells or held by an evaluation in progress, its
construction states, records of the dynamic type and ends of lifetimes keep their meaning. Pointers relate the two: arithmetic
results to the first element are the pointer to the storage's start (`aroundPtr` in `ptrAdd`), subtraction and comparison read a
pointer into the placed object as one into the array's first element (`aroundNorm` in `normStart`), the storage's release ends the
array (`killOne`, C++ `killAlloc`; `liveAlloc` names the root's release), and a reuse of the storage by another type, a region or
`reuseAnew`, stopped (since S73 a region of the call's storage, 9.1's S73 [D]). Not for an object whose lifetime ended, under construction or destruction, const, or in storage reused or a
region (the inCallStorage stop stays). [D] Considered: retyping the allocation in place and rewriting every stored pointer into it
(rejected: a pointer or lvalue held by an evaluation in progress, `f(&q->v, q + 1)`, cannot be rewritten and would designate element
0's subobject of another path); a prefix the allocation records and every use of a pointer or location applies (rejected: every
consumer of a location, hundreds, would need it).
*The choice revised* (`implicitRevise`, C++ the same): where an operation through type `U` at the start of storage whose array of a
scalar type `E` implicit object creation chose gives no object (`resolveAt0`, after `unrelatedAt`'s undefined case; `startForArith`
for arithmetic), the allocation is retyped in place to the maximal array of `U` when the first choice's array was used only through
the start (`Alloc.arith` false: no arithmetic on it and no pointer to an element other than the start, `markArith` in
`startForArith` and `fromVoid`), its first element no placement new-expression's (`Alloc.placedFirst` false), no construction state,
vacant place, region, reuse or other end of lifetime but the first element's, and an object of `E`, or one type-accessible through
`E` by its value, is pointer-interconvertible with the new first element, its lifetime begun and not within a union: that object
takes the old first element's value (`accessValue`: the same representation), indeterminate mark and end of lifetime, every other
cell indeterminate. In place is sound because only the start pointer can designate the old array then, and the start is resolved by
type at each use. Otherwise a stop, named for `char` or `unsigned char` (the object representation, build order step 4). [D]
Considered: a revision after arithmetic carrying the touched elements to subobjects at their offsets (rejected for now: the elements'
pointers `.elem a [] i m` would need rewriting, step 4's question, and the cases where it is defined are rare: under an `S`, `q + 1`
from `s.a` is past its end, not `s.b`).
*Delete-expressions*: of a pointer to the start (or the first element) of an implicitly created array whose first element a placement
new-expression created (`Alloc.placedFirst`, set by `implicitPlaceArg` and `implicitAround`, and on `classAround`'s array), the
element is deleted as S67's object at the start (`viaElem`: the destructor at `[0]`, [expr.delete]/9's size the element's,
[new.delete.single]/11 against the call's size); of the start holding an implicitly created first element, or of another pointer into
such storage, undefined ([expr.delete]/2, [new.delete.single]/10). *A static_cast to a derived class* of a pointer to the start of
storage holding no object (`startPtrAs` with the derived class, both tools): implicit object creation's choice for the derived class,
undefined for one that is not an implicit-lifetime class ([expr.static.cast]/11). *[basic.indet]/2*: a read through an `unsigned
char` glvalue of an indeterminate value stops for every object (before S71 undefined for those of dynamic storage duration and
placement new-expressions, a false report where the use is one /2 makes defined: `unsigned char c = *p;`, bug fixed in both tools),
the machine not carrying indeterminate values through those uses (S72 carries them, the entry below). An allocation no allocation
function call made is untouched (`Formal/ImplicitChoice.lean`), and every earlier outcome, message, layout and log is unchanged but
those of the programs that stopped on these operations.

**[D]** (S72) Indeterminate and erroneous values of an unsigned ordinary character type through [basic.indet]/2's defined uses (a
bug of the erroneous case since erroneous values entered the machine: only `d = c;` was handled, by `readUChar`; `unsigned char d =
c;`, `true ? c : c`, `(1, c)`, `(unsigned char)c`, a parameter, a member and a returned value were erroneous behavior; the
indeterminate case stopped since S62 and S71). *Representation*: a prvalue whose value is indeterminate or erroneous is `Val.unset
true` or `Val.unset false` (C++ `VK::Unset` with `i` 1 or 0). Considered: S71's `.obj [none]` generalised with a flag (a one-cell
class prvalue standing for a scalar: every consumer of `.obj` would have to tell the two apart), and a flag on `Val.int` (every
arithmetic consumer would carry it). Stored, it is a cell without a value (`place`), marked in `Alloc.indet` for an indeterminate
one and unmarked for an erroneous one (`storeVal`'s `indetCells`; C++ `Cell{false, _, indet}`), so a later read tells them apart;
in a class prvalue's cells an indeterminate value is `some (.unset true)` (C++ an `objCells` entry with `indet`), an erroneous one
`none` as before. *The uses*: semantic analysis marks them, the machine follows: `TExpr.ucharValue` (C++ `TK::UCharValue`, a
behaviour-preserving node of its own first) wraps each lvalue-to-rvalue conversion and call of an unsigned ordinary character type
evaluated in a position /2 allows (`Elab.carry`, top-down from the initialization of an object of the type, `convertTo`'s and
`argStd`'s conversions to it, the implicit memberwise copy constructors' and assignments' members, a handler's variable, the right
operand of a simple assignment to an lvalue of the type, a discarded-value expression, `discard`; through the second and third
operands of a prvalue conditional of the type, the right operand of a prvalue comma, and a cast to the type of an operand of the
type, an identity conversion with no node, `convertDirect`'s `carried` false for the cast itself). Considered: the machine
recognising the uses from the consumers' types (as `.assign` did with `readUChar`): it would report every other use at the consumer,
changing the point and message of erroneous behavior in existing programs, and put a rule of the language in the machine. The
machine: `readCarry` (the checks of `readAt`, then `carryCell`) for a marked read, `invoke` unchecked for a marked call, and
`noUnset` on an unmarked call's value; `readAt` of an indeterminate value of the type is undefined (`indetUCharRead`), of an
erroneous one erroneous as before; any other consumer meeting a carried value (`asInt`, C++ `evalInt`) is undefined or erroneous
(`unsetStop`). The draft's conversion sentence ("Converting an indeterminate or erroneous value ... produces an indeterminate or
erroneous value") is the reason a promotion, a conversion to `bool`, `int` or `signed char`, a comparison, an arithmetic operand
and a condition are undefined (indeterminate) or erroneous (erroneous) at the read: `int e = d;` and `b ? d : 0` of /2's example
`f`. *Copies of class objects* ([class.copy.ctor]/14, /15, [class.copy.assign]/12, /13; `copyCells`): memberwise, an unsigned
ordinary character type's indeterminate value carried, a union's cells copied as they are with their marks (its object
representation), a `std::nullptr_t` not read, an indeterminate value of another scalar type undefined (an erroneous one
erroneous, as before); trivial copies are not told apart. **[I]** (docs/UNCLEAR.md) An unsigned ordinary character type is `unsigned
char`, and `char` where its underlying type is `unsigned char` (`Elab.ucharLike`; [basic.fundamental]/7 says which ordinary character
types are unsigned nowhere; Clang reads it so, GCC takes `unsigned char` only); the policy's `char` is signed (`Target.charSigned`), so
no program of the subset depends on it; `std::byte` is outside the subset. **[I]** (docs/UNCLEAR.md) The return statement of a
function returning such a type initializes the call's result ([stmt.return]/2), whatever the call's use: the call carries the value
and its use decides, so `f() + 1` is undefined (or erroneous) at the promotion, not at the return; the readings differ in no outcome
but `(unsigned char)f()` and `b ? f() : x` initializing an unsigned char, defined here. **[I]** (docs/UNCLEAR.md, CWG2264, drafting)
The memberwise copy of a non-union class reads every member, so an indeterminate `int` member makes it undefined, as the letter says,
though Clang and GCC copy the bytes of a trivially copyable class. No event, read or schema field. Every earlier outcome, message,
layout and log is unchanged but that of `later-indeterminate-unsigned-char-initialization.cpp` (now
`indeterminate-unsigned-char-initialization.cpp`, exit 0). `Formal/IndetValue.lean`.

**[D]** (S73) S68's remaining stops: the array-to-pointer conversion at the start of storage an allocation function call returned,
the revision of the choice after arithmetic or of a class chosen first, another type after a placed class (DESIGN.md component 7's
S73 [D]; 9.4's S73 [I]). *The conversion's type*: `TExpr.decay` carries the type of its operand (C++ `TK::Decay`'s `value`, its
first commit behaviour-preserving), so the machine checks [conv.array]/1, "If the result of E (possibly converted) is an object
whose type is similar to the type of E, the result is a pointer to the first element of the array; otherwise, the behavior is
undefined" (CWG3067): off the start of such storage, against the object the glvalue designates (`decayAt`: undefined where it is
not of a similar type; before S73 not checked, so a glvalue of type `int[2]` designating an `int` gave a pointer into an array of
one element, a bug since the first commit, `ub-array-to-pointer-not-similar.cpp`; storage whose duration ended unchanged). *At the
start* (`decayStart`, C++ the same): (a) holding no object, implicit object creation's choice for the glvalue's array type
`T[n]` (`decayChoose`: `implicitChoose`), the maximal array of `T[n]`, the result the pointer to the first element of its first
element (`.elem a [0] 0 n`, `markArith`); undefined where no `T[n]` fits. [D] The maximal array of `T[n]`, not `T[n]` alone (pointer
arithmetic on the `T(*)[n]` would then be past the end at one, where some member of `K` allows more) nor the maximal array of `T` (no
object of type `T[n]` would be there, so the conversion would be undefined): arithmetic from the result is limited to the `n`
elements of the first element under every member with an object of `T[n]` at the start ([expr.add]/4), so nothing else is lost.
(b) holding objects, those of a type similar to `T[n]` at the start (`startObjs`, below), the pointer to the first element of the
first one; none there, the choice revised (`implicitRevise`, to the maximal array of `T[n]`, the object used at the start the first
element of its first element) or, for the scalar a placement new-expression created first whose maximal array is `T[n]`, that array
(S68's `implicitAround`), for the object of class type placed first whose maximal array is `T[n]`, S71's array (`classAround`, the
result the pointer to the object, `aroundPtr`'s form); otherwise undefined where `kEmpty` says no member of `K` can have an object of
`T[n]` at the start, else a stop naming the case (`reviseCase`). (c) reused by a placement new-expression of another type after the
first object's lifetime ended (`Alloc.reusedBy`), (b) for the object there now (the glvalue's location is already that allocation's,
`canonStart`). *The objects at the start* (`startObjs`, C++ `startObjs`, `findStart`): the object, the objects pointer-interconvertible
with one of these ([basic.compound]/7), and the first element of an array among them, transitively, in that order; before S73 only
the object, an array's first element and the objects pointer-interconvertible with that, which the list begins with
(`Formal/ImplicitRest.lean`'s `startObjs_find_old`, `startObjs_find_revise`), so every operation S68 to S72 resolved, and every
revision S71 made, is unchanged; `resolveAt0`, `fromVoid`, `startForArith`, `implicitRevise` and the decay search it, so an `int`
access at the start of an implicitly created `T { int a[2]; }` or `int[2][k]` reaches the `int` there (before, a stop).
*`Alloc.need`* (C++ `Alloc::need`, `markNeed`): of an implicitly created array, the elements the operations needed through pointers
at its own level: `j` for an arithmetic result to element `j` or past the end, `i + 1` for an indirection through element `i`
(`ptrAdd`, `derefPtr`). *The revision after arithmetic*: where an access (`resolveAt0`), pointer arithmetic (`startForArith`'s
`arithNone`) or an array-to-pointer conversion through a type `U` finds no object at the start and no revision applies, undefined where
`kEmpty` holds (9.4's S73 [I]: the object the earlier operations used, of type `H`, an element of an array of `need` of them, cannot
be at the start beside an object of `U`), e.g. `later-implicit-object-revision-after-arithmetic.cpp` (`q[1] = 1; s->b = 2;`, now
`ub-implicit-object-revision-after-arithmetic.cpp`); otherwise a stop naming why the machine does not revise (`reviseCase`): after
arithmetic or a pointer to an element (`Alloc.arith`), or for a class or array chosen first. [D] Considered: a revision after
arithmetic reading the old array's element pointers at each use as the corresponding subobjects of the new choice, as S71's
`aroundNorm` reads pointers into a placed object (rejected for now: `.elem a [] i m` carries the old bound `m`, which every
arithmetic, comparison and indirection checks, and a location `{a, [i]}` an evaluation in progress holds would need the same reading
at every consumer of locations, hundreds; the cases it would cover are rare: `q[1]` then an access through `T { int a[2]; int c; }`,
`later-implicit-object-revision-after-arithmetic-array.cpp`), a separate allocation as `classAround`'s (rejected: the old array's
first elements would have to be an element of the new object, not its whole first element, so no allocation boundary falls where
`aroundPtr` puts one), and revising a class chosen first in place as S71 revises a scalar (rejected: a member function call's object
expression is evaluated before its arguments, which may revise, so its location would then designate another object;
`later-implicit-object-revision-class.cpp`). *Arithmetic at the start of a placed object of another type*: an object of the
pointer's type among the placed object's `startObjs` (its first member) is what the pointer points to under every member
(`startForArith`'s class branch: `q + 1` past `s.a`'s end, `q + 2` undefined, `ub-implicit-object-placed-class-member-arithmetic.cpp`;
before, `inCallStorage`'s stop); none there, `arithNone`. *After a reuse* (`Alloc.reuses`): the object a placement new-expression
created anew after the first object's lifetime ended is no element of an array implicit object creation created, the first object's
creation having ended those ([basic.life]/2, [intro.object]/2), so S68's `implicitAround` and `inCallStorage` no longer apply to it
(a bug since S68: `new (p) int(1)` after a float's lifetime ended there became an implicitly created array's first element, so
`q[1]` was defined, `ub-implicit-object-reused-arithmetic.cpp`). *Another type after a placed class*: a placement new-expression of
another type, or at an offset, in the storage of S71's array (`Alloc.around`) or of the object at its start creates its object as
S69's regions do: the storage root is the call's allocation (`placeBase`: the array's storage is at the start of the call's), its
family holds the array (`rootFamily`), whose own first element, the placed object, is left out of the walks (`familyPaths`); so the
overlapped elements, the array itself (partly reused: S69's `Alloc.partly`, its other elements stopping, docs/UNCLEAR.md) and, where
overlapped, the placed object end their lifetimes, old pointers giving [basic.life]/7, /8's outcomes and [basic.life]/10's window as
S69 does, and the release of the storage ends every allocation (`killOne` with `regions` and `around`). A placement new-expression of
the class's own type into a later element is S62's replacement of that element (unchanged, `implicit-object-placement-class-later-
element.cpp`). No event, read or schema field. Every earlier outcome, message, layout and log is unchanged but those of the two
programs that stopped on these cases (`later-implicit-object-decay.cpp`, now `implicit-object-decay.cpp`, rewritten with an alias
of the array type since the subset has no declarator of a pointer to an array, exit 0; `later-implicit-object-revision-after-
arithmetic.cpp`, now `ub-implicit-object-revision-after-arithmetic.cpp`, undefined). `Formal/ImplicitRest.lean`.

**[D]** (S74) Storage reuse over base class subobjects and bit-fields, placement new-expressions into a base class subobject, and
the array-to-pointer conversion at a non-allocating call's region (DESIGN.md component 7's S74 [D]; 9.4's S74 [I]). *The walks*
(`overlapObjs`, `exactObjs`, C++ the same): each object is reached as a `Part` (C++ `WalkPart`): a complete object, a member
subobject or an array element (`obj`, its type's size, a most derived object, [intro.object]/6), a base class subobject (`base`, the
non-virtual part of its class: its size `ClassLayout.dsize`, Itanium's nvsize, zero for an empty class, `partSize`; its own virtual
base classes not walked), or a bit-field of width `w` from bit `sh` of the byte at its offset (`bits`: `(sh + w + 7) / 8` bytes,
those its bits are in, [intro.memory]/3's shared bytes included; `sh` is the new `ClassLayout.bitShifts`, C++ `Layouts::memberShifts`,
`fieldStep`'s start modulo 8, computed beside it by `shiftStep`; unnamed bit-fields are no members, so no objects). A class's kids
(`classKids`): its base class subobjects but the places of its virtual base classes (no storage of their own), at their offsets;
its members, a bit-field as `bits`; and as a most derived object its virtual base class subobjects once each, at their canonical
paths (`members.length + j`, `Layouts.canon`) and offsets (`vbaseOffsets`); a union's active member, a bit-field as `bits`
(`unionKid`). Before S74 a class with base classes or bit-fields was an error of both walks, a stop; on a type without them both give
S69's results (`Formal/ReuseBases.lean`'s `overlapObjs_plain`, `exactObjs_plain`), so every earlier region is unchanged. A base class
subobject is never an object a new object of its type replaces (`exactObjs` yields only `obj` paths: [intro.object]/2's "e is not
a potentially-overlapping subobject", /7; [basic.life]/9: not a complete object, no corresponding direct subobject;
`exactObjs_base`), nor is a bit-field (no address, [class.bit]/3); a subobject of a base class subobject may be one (`new (&d.a +
1) int` is `d.b` of `struct B { int a, b; }`, S69's past-the-end [I]). *Placement new-expressions into a base class subobject*
(`regionWanted`, now the pure `regionWantedAt` with `placePath` and `baseLast`): a placement argument pointing to a base class
subobject, of the single-object or the array form, at run time in a live allocation that is not const and no part of S68's reuse
chains, is a region of the derived object's storage (`placeRegion`; before, `placeAt`'s stop, which the constant mode keeps as
[expr.const.core]/2.20.2.1's bullet); off base class subobjects the decision is S69's (`regionWantedAt_old`). The new object is a
complete object of its type's size ([expr.new]/10), so a member of the derived class in the base class's tail padding ends with the
derived object (`placement-new-base-subobject-tail-padding.cpp`), and [basic.life]/7's example (`new (this) D2` in a member function
of the base class of a placed `D1`) runs as the draft says (`placement-new-base-subobject-mutate.cpp`, its undefined calls
`ub-placement-new-base-subobject-mutate.cpp`). *The records of the dynamic type*: a reuse of any byte of an object of a dynamic
class ends it and so its records; the cells stay, but every reader checks the lifetime first: a virtual call (`checkLifetimeCall`, as
before), and now `dynamic_cast` (`dynCastPtr`) and polymorphic `typeid` (`typeidClass`) through `endedCase` ([basic.life]/7's and
/8's fourth bullets; a bug since S69, for classes without base classes too: both read the old record, `ub-storage-reuse-typeid.cpp`,
`ub-storage-reuse-dynamic-cast-void.cpp`), and a conversion to a virtual base class (`checkVirtual`, [basic.life]/7's third bullet,
[conv.ptr]/3); a subobject of a partly reused object stops there too (`partlyStop`). A later object of the class there is either a
region allocation of its own, with fresh cells, or S62's replacement, which leaves the cells without values (`reusedAlloc`), so no
record survives into it without its constructor. *Block exit*: `endedWithin` gives the destroyed object's own entry first (C++ the
same), so the implicit destruction of a reused derived object with a non-trivial destructor cites [basic.life]/11, not the trivial
destructor of its base class subobject's entry, which came first in `Alloc.ended` (no earlier program had both entries, the snapshot
is unchanged). *The decay at a non-allocating call's region* (`decayStart`, now `viewDecay` then S73's body, `decayStartAt`; C++ the
same; before, a stop): a glvalue of array type `T[n]` designating the start of the region (`Alloc.viewOf` not yet chosen) makes the
view's choice for `T[n]`: the empty set where the object the pointer argument points to, or one of a type similar to `T[n]`
pointer-interconvertible with it, is there ([expr.static.cast]/12, the conversion from `void*` that formed the glvalue's pointer;
`interconvertible`, as `viewTarget`; [D] not `startObjs`: an array's first element is not pointer-interconvertible with the array,
[basic.compound]/5, so under the empty set the glvalue would designate the element, of another type), the result its first element;
the argument the start of an allocation function call's storage, that storage's own choice (S73's case (a) or (b), `.inr`); otherwise
`viewChoose`'s choice for `T[n]`: the maximal array of `T[n]` in the array of unsigned char providing storage, the result the first
element of its first element (S73's case (b) on the region allocation, `startObjs`), undefined where no object of `T[n]` fits, can
be created (an implicit-lifetime type) or is aligned there, S70's stops otherwise. After the empty set was chosen for an earlier operation the view's
start reads as the argument (`canonStart`), so a conversion there is `decayAt`'s on the argument's object (undefined where it is not
of a similar type, `ub-operator-new-non-allocating-decay-after-float-access.cpp`); `viewDecay`'s own branch for it (undefined where
`kEmpty` holds of the argument's object, else a stop) is defensive. After objects were chosen the region allocation is read as S73's
case (b) (`operator-new-non-allocating-decay-after-access.cpp`). Off a view's start nothing changed (`decayStart_noView`). *A bug of
the C++ tool found and fixed*: `viewTarget` searched the objects pointer-interconvertible with the argument's going down only, the
reference up first ([basic.compound]/5: a standard-layout class and its first member), so an access through `S*` on a region whose
argument is `&s.a` stopped in the C++ tool and ran in the reference (`interconvertibleAll`; no test had it). No event, read or schema
field. Every earlier outcome, message, layout and log is unchanged but those of the two programs that stopped on these cases
(`later-storage-reuse-base-class.cpp`, now `ub-storage-reuse-base-class-block-exit.cpp`, and `later-placement-new-base-subobject.cpp`,
now `ub-placement-new-base-subobject-trivial-block-exit.cpp`: both undefined at block exit, `d`'s trivial destructor invoked for an
object whose lifetime ended, S61's [I]; their run forms, which create a `D` at `&d` before it, are `storage-reuse-base-class.cpp` and
`placement-new-base-subobject.cpp`). **[I]** (docs/UNCLEAR.md) A base class subobject of zero size occupies no byte
([intro.object]/8 asks bytes of objects of nonzero size), so no reuse ends its lifetime ([basic.life]/2: "the storage which the object
occupies"): it never overlaps a region, and counts as a subobject outside it, its containing object `Alloc.partly`, so an access to
it or a member function call for it stops (S69's undecided question; reading it as ending with its containing object would make those
calls undefined, which the letter does not give); the containing object ends wherever a byte of it is reused. **[I]**
(docs/UNCLEAR.md) A base class subobject occupies its class's non-virtual size, the tail padding a derived class's members use being
theirs ([class.derived.general]/5 leaves the layout unspecified, the policy's Itanium layout decides it; [intro.object]/8 asks nothing of
padding): a reuse of a derived member there ends the derived object but not the base class subobject (a stop on its members, S69's
question), while a complete object of the base class created in its storage takes `sizeof` bytes and ends that member (CWG2676's
note). `Formal/ReuseBases.lean`.

**[D]** (S75) A `dynamic_cast` whose result is the operand or its implicit conversion ([expr.dynamic.cast]/3, /4), checked
(DESIGN.md component 7's S75 [D]; 9.4's S75 [I]). Before S75 semantic analysis elaborated such a cast as the implicit conversion
itself (`convertStd`, `bindRefWith`: S22's "equivalent to `B* bp = dp;`"), so the machine never saw a dynamic_cast there and
[basic.life]/7's "the pointer is used as the operand of a dynamic_cast" and /8's glvalue bullet were never checked for it (S74's
found, not fixed: `B d; B* p = &d; p->~B(); dynamic_cast<B*>(p);` exited 0). *The node*: `TExpr.dynCheck cls glv p` (C++
`TK::DynCheck`, `cls`, `flag`), a prvalue of type pointer to the operand's class wrapping the operand converted to a prvalue, or for
a cast to a reference type the address of the lvalue operand (`.refGlv (.dynCheck d true (.addr e))`); the implicit conversion is
applied on top exactly as before, so access, ambiguity, the `base`/`upcast` steps and every message stay where they were. Every
walker but the machine treats it as its operand (`kids`, the sequencing step, `constPtr`, `constPath`, `whyNot`, `numberExt`,
`odrUses` with its mode passed through, and [class.temporary]/6's dynamic_cast bullet in `extendRoots`, `reachedExtends`,
`foldExtends`; `Formal/CastLife.lean`), committed first with every snapshot unchanged. Considered and rejected: a field on
`TExpr.dynCast`/`dynCastRef` with the implicit conversion's steps inside them (every walker that reads those nodes as the run-time
check, `Consts.dynCastPtr` and S50's `dynUnknown` among them, would need a second meaning, and the conversion's base steps, access
and the composite-type code would be duplicated); a glvalue wrapper for the reference form (a second evaluation site, `evalL`, for
one check). *The check* (`dynOperand`, the pure decision `dynLife`; C++ `Machine::dynOperand`): the null pointer value passes (/4,
/6); otherwise the pointer points to an object of class `cls` within its lifetime or its period of construction or destruction,
else undefined with its rule: storage that has ended (a delete-expression, the end of its duration), no object of the class there
(past the end, another type, storage holding no object; [expr.dynamic.cast]/7), its lifetime not begun (a construction not begun,
`ub-dynamic-cast-before-construction.cpp`; a union member that is not active) or ended (an explicit destructor or
pseudo-destructor call, a reuse, an exception that left the storage without an object: `endedCase`, `Alloc.vacant`, the
construction states), S69's partly reused subobject a stop; under construction or destruction, [class.base.init]/18 and
[class.cdtor]/6 for the innermost object of its lattice, as `dynCastPtr` checks them (`ub-dynamic-cast-same-class-base-init.cpp`,
`-cdtor.cpp`; a constructor body's and a destructor's casts of `this` run, `dynamic-cast-same-class-under-construction.cpp`). At
the start of storage an allocation function call returned holding no object, the object implicit object creation chooses there
for `cls` (`startPtrAs`, S68's choice; 9.4's S75 [I]), undefined for a class that is not an implicit-lifetime class. Nothing is
checked during the constant initializations at the program's start (`State.constPhase`, as S46's conversions), so every
namespace-scope dynamic_cast that was constant initialization still is (the snapshot). The constant mode runs the same check: an
object outside its lifetime within an evaluation is [expr.const.core]/2's undefined operation (`NotConstant.operation`; catalogue
`constexpr-dynamic-cast-same-class-outside-lifetime`, Clang and GCC accept). **[I]** (docs/UNCLEAR.md) [expr.dynamic.cast]/7
(CWG2861) applies to every dynamic_cast, not only to those /5's "Otherwise" introduces: it says no "Otherwise", and the annex's
[ub:expr.dynamic.cast.pointer.lifetime] example `dynamic_cast<B*>(bs+1)` is a cast to the operand's own class; so a pointer past the
end, to an object of another type or into released storage is undefined too (`ub-dynamic-cast-same-class-past-the-end.cpp`,
`-deallocated.cpp`), not only [basic.life]/7's window. **[I]** (docs/UNCLEAR.md) `typeid` of a glvalue of a class type that is
not polymorphic, referring to an object outside its lifetime, is defined: its operand is an unevaluated operand
([expr.typeid]/5), not "used" in [basic.life]/8's sense, and the result depends only on the static type, a property of the glvalue
"that does not depend on its value" (/8); `TExpr.typeInfo` evaluates nothing, unchanged (Clang and GCC agree, at run time and in
constant evaluation).

**[D]** (S75) Objects in the storage of array new-expressions of unsigned char (DESIGN.md component 1's and component 7's S75
entries). *Alignment*: an array new-expression's array object starts at the allocation function's result plus the policy's array
allocation overhead, recorded at the allocation (`Alloc.cookie`, C++ `Alloc::cookie`: `arrayCookie` of the element type, the
Itanium cookie, none unless the elements have a non-trivial destructor), so `storageBaseAlign` gives it the default new alignment
or the alignment argument (`Alloc.storageAlign`) without a cookie, and the greatest power of two dividing that and the cookie with
one; before S75 only its type's alignment (1 for unsigned char), so every placement new-expression and non-allocating call in such
storage stopped on alignment. For arrays of char and unsigned char that is at least the draft's guarantee, the strictest
fundamental alignment of an object type of the array's size or less ([expr.new]'s amount-of-space paragraph with
[basic.stc.dynamic.allocation]/3; `draftCharArrayAlign`), on every implementation whose strictest fundamental alignment is at most
the default new alignment (`Formal/CastLife.lean`: `draftCharArrayAlign_dvd`), and for every object with fundamental alignment that
fits in the array the policy's verdict is the draft's (`alignCase_draft`): no program's definedness rests on the policy where the
draft guarantees it. The policy decides only what the draft leaves to the implementation: a pointer converted from `void*` to a
type more aligned than the guarantee for an array too small to hold an object of it (`new-array-unsigned-char-policy-alignment.cpp`:
`double*` to `new unsigned char[4]`, not unspecified), and the start of arrays of other element types. `fromVoid` uses the same
alignment for an array new-expression's array (`new-array-unsigned-char-static-cast.cpp`). *Placement new-expressions* in such
storage are S69's regions (`new-array-unsigned-char-placement.cpp`: an int, an array of ints, an int at offset 4); the array of
unsigned char provides storage and stays within its lifetime, the elements the objects overlap ending theirs ([intro.object]/3,
/4, [basic.life]/2). An array of char provides none ([intro.object]/3; CWG2489 removed char from /13), so a placement there ends
the array's lifetime (`new-array-char-placement.cpp`, its storage released by `operator delete[]`). *Delete-expressions*
(`deleteArrayReuse`): **[I]** (docs/UNCLEAR.md) an array delete expression of an array of unsigned char whose elements' storage
the created objects reuse, the array itself within its lifetime, is defined: its operand is the pointer value its new-expression
resulted in ([expr.delete]/2, its footnote), the object to be deleted the array, its elements without destructors; the objects
nested within it end with its storage ([basic.life]/1.4, `kill`'s regions); so is one of an array whose elements are within their
lifetimes, every ended object within them (a member array of unsigned char providing the storage,
`new-array-class-member-storage-placement.cpp`, the elements' destruction checking what is ended within them); of an array of char
whose lifetime a placement ended it stays S69's [basic.life]/7 (`ub-new-array-char-placement-delete.cpp`). *Non-allocating calls*
(`viewChoose`, `nonAllocAt`; S70's [D]): an array new-expression's array of unsigned char (`Alloc.dynamic`) and the array of
unsigned char a placement new-expression created at the start of storage an allocation function call returned (`callUCharArray`:
not implicitly created, no S68 reuse) are arrays the region may lie in (`viewArrayBad`; before, stops), with the alignment above
(the call's storage: `Alloc.storageAlign`); the other refusals stay (const, not within its lifetime, a union, under construction,
ended elements, objects already placed in regions of the array, S68's reuses). The bytes of `new unsigned char[n]` are indeterminate
([basic.indet]/1), of `new unsigned char[n]()` zero, so values the created objects would take their object representations from:
S70's stop (`later-operator-new-non-allocating-array-new-value-init.cpp`). The constant mode reaches neither regions nor views
(`regionWanted` is false there, a non-allocating call returns its argument). `Formal/CastLife.lean`: `storageBaseAlign_old`
(every allocation that is not an array new-expression's array as before), `viewArrayBad_old` (off allocation function calls'
storage and array new-expressions' arrays the same refusals).

**[D]** (S76) Non-allocating calls at base class subobjects, beside placed objects and over bytes with values (DESIGN.md
component 7's S76 entry; 9.4's S76 [I]). S70's choice (`viewChoose`) created objects only within an array of unsigned char that was
the pointer argument's allocation, holding no object a placement new-expression created, every byte of the region indeterminate or
every one erroneous, and `nonAllocAt` refused a base class subobject as the argument and storage an allocation function call returned
holding objects; each a stop. Now: *the argument* may point to a base class subobject, virtual ones included (the region is S70's,
the size argument's bytes at its address, `regionBase`, `ptrOffset`; tail padding among them where the size covers it, docs/UNCLEAR.md's
[intro.object]/14 entry; the empty set where the base class subobject or an object pointer-interconvertible with it, a standard-layout
derived object among them, [basic.compound]/5, gives the operation defined behavior), and into storage an allocation function call
returned holding objects implicit object creation or a placement new-expression created (but S71's and S73's arrays around an object
of class type, `Alloc.around`, `aroundOf`, which stop; at that storage's start the empty set is S68's reading of the start by each
use's type, `startObjs`). *The empty set* (`viewTarget`) requires the object it designates to be within its lifetime (`viewLife`:
`endedCase`, `Alloc.vacant`, the active members of the unions on its path, the construction states; a subobject of a partly reused
object stops): **bug fixed**, since S70 an object a pseudo-destructor or explicit destructor call had ended was taken as the empty
set's object, so `int x = 1; x.~I(); int* q = static_cast<int*>(operator new(sizeof(int), &x)); *q = 3; return x - 3;` was called
undefined, where an int created in `x`'s storage, which `x` is transparently replaceable by ([basic.life]/9, /10), gives it defined
behavior (both tools; `operator-new-non-allocating-after-pseudo-destructor.cpp`, `-member.cpp`, Clang and GCC exit 0). *The choice*
otherwise is made in the region of the storage root (`al.region`) whatever objects are there: the arrays of unsigned char within
their lifetime the first object of the type fits in provide storage ([intro.object]/3), the innermost bounding the maximal array (S70's
`min n (m - i)`), and keep their lifetimes with the objects they are within (nested, [intro.object]/4); S70's conditions on such an
array stay (`viewArrayBad`, not within a union, no construction under way), its elements a reuse ended (`Alloc.reused`, a placement
new-expression's objects over them) no longer stopping, those a destructor or pseudo-destructor call ended still stopping; every other
object within its lifetime the created objects overlap ends its lifetime ([basic.life]/2, S69's `endOverlapping`, `Alloc.partly` where a
subobject lies outside; a region object a placement new-expression created elsewhere in the array, its bytes disjoint, is untouched:
`overlapObjs`, S69's `overlapObjs_disjoint`), and [basic.life]/12 makes a region within a const complete object with static or
automatic storage duration undefined (`ub-operator-new-non-allocating-const-object.cpp`). *An object of the type with exactly the first
created object's storage* (S69's `exactObjs`: a complete object, or a subobject whose containing object is within its lifetime, within
its lifetime or not) is what the created object becomes or transparently replaces ([intro.object]/2, [basic.life]/9, /10): the creation
is one object there, S62's reuse at its place (`reusedAlloc`, its ends of lifetimes and construction states gone), the result pointing
to it (`Alloc.viewOf`'s pointer, `canonStart`), so old pointers and names refer to it (`operator-new-non-allocating-array-region-replace.cpp`:
the argument `b`, an int placed at `b`, the write through the result seen through the old pointer; the S70 bug above;
`operator-new-non-allocating-decay-outside-unsigned-char.cpp`: `x[0]` of `int[2] x[1]` for the array-to-pointer conversion, S74's stop).
Otherwise the maximal array of the type is the view's region allocation, as in S70. *Stops* (MODEL.md 9.4's S76 [I] on why): an object
the maximal array would end that lies beyond its first element's storage and is no element of the array providing storage (a set of
fewer objects keeps it: `later-operator-new-non-allocating-beyond-first-element.cpp`); a union or an object within one among those
ending, and a member of a union as the exact object (implicit object creation begins no union member's lifetime, 9.4's S69 [I],
`later-operator-new-non-allocating-union-member.cpp`); two exact objects, or one with room for more created objects after it; an object
under construction or destruction there; the alignment depending on the root's address; a region beyond the complete object, an
argument past the end of an object or into an object under construction, S68's reuse chains (all as before). Considered and rejected:
keeping S70's stop at the choice for bytes with values (it stopped every program that writes first, which every reading defines);
choosing a smaller array where the maximal one would end objects beyond its first element (arithmetic beyond it would then be
undefined where the maximal array makes it defined: a false report either way, so a stop); creating the replaced exact object as a
region allocation (old pointers would not refer to it, against [basic.life]/10). **[I]** (S76, docs/UNCLEAR.md's [intro.object]/13,
[obj.lifetime], [basic.indet]/1 entry, not decided) The values of the objects implicit object creation creates over bytes with values:
[intro.object]/13 does not give them, [obj.lifetime]/5 gives `start_lifetime_as`'s by `bit_cast` of the storage's contents, and
[basic.indet]/1 only those of storage obtained without values. kijun creates the objects (their creation does not depend on the values)
and marks their cells as holding a value it does not know (`Alloc.repr`, within `Alloc.indet`, C++ `Cell::repr`; `bytesState`: every
byte one of a scalar within its lifetime, no bit-field or reference, indeterminate gives indeterminate values, every one erroneous
erroneous values, S70's two cases; anything else, values in the bytes, padding, ended objects, bit-fields, the mark): a read of a marked
cell stops (`readAt`, `readCarry`, a copy of a class object with one, `reprStop`; build order step 4), a write ends the mark
(`storeVal`, `reusedAlloc`: `writeRepr`; C++ every write replaces the cell), so programs that write first run under every reading
(`operator-new-non-allocating-write-first.cpp`, `-array-new-value-init-write-first.cpp`, `-class-member-write-first.cpp`), and
`later-operator-new-non-allocating-other-type.cpp`, `-zero-bytes.cpp`, `-array-new-value-init.cpp` stop at the read now. The messages
of an access to an object such a creation ended, and of its implicit destruction, name "a placement new-expression" as S69's do (the
same lists, `Alloc.reused`), which is imprecise for an implicit object creation. Definitions S69 placed after `viewChoose` (the
storage walks, `endOverlapping`, `reusedAlloc`, `stateOf`, `endedCase`, `viewNope`) moved before it, unchanged. `Formal/ViewRest.lean`.

**[I]** (S77, docs/UNCLEAR.md's [intro.object]/2, [basic.compound]/3 entry) A pointer argument of a non-allocating call past the end
of an object (S76's stop): the region is S70's, the size argument's bytes at the address the pointer represents ([basic.compound]/3),
within the storage root's storage (`nonAllocAt`, `nonAllocRest`, `regionBase`, `ptrOffset`; beyond the complete object a stop as
before, `later-operator-new-non-allocating-past-end-beyond-object.cpp`: where objects lie relative to one another is unspecified, and
the draft names no rule for the objects created there), the construction states checked those of the objects containing the bytes
after it (`nonAllocPath`: the array for an array's past-the-end pointer, else the object containing the one it is past the end of).
A past-the-end pointer points to no object, so the empty set never gives an operation through the result defined behavior
(`viewTarget`, `Formal/ViewRest.lean`'s `viewTarget_past`), and the choice is `viewChoose`'s in the region: S69's past-the-end [I]
for placement new-expressions (reading (a): an object created exactly over the next member's or element's storage, of its type, is
its corresponding direct subobject, [intro.object]/2) extends to it through S76's `exactObjs`, so in `struct P { int a; int b; } p{1, 2};
int* q = static_cast<int*>(operator new(sizeof(int), &p.a + 1)); *q = 5;` the int created is `p.b`, which then reads 5
(`operator-new-non-allocating-past-end-member.cpp`, `-past-end-element.cpp`; Clang 21.1.8 and GCC 16.2.0 exit 5, no sanitizer report);
an object of another type there ends `p.b`'s lifetime (`ub-operator-new-non-allocating-past-end-other-type.cpp`). On a pointer that is
not past the end `nonAllocAt` is S76's (`nonAllocPath_some`, `nonAllocTail_s76`).

**[D]** (S77) The alignment of a variable with alignment-specifiers (DESIGN.md component 1's S69 entry, extended): semantic analysis
records the alignment its specifiers give ([dcl.align]/4; `Program.objAligns`, C++ `Program::alignObjs`), and the machine puts it in
the variable's allocation where it records whether the object is const, at the end of its initialization (`markConst`, `Alloc.declAlign`;
C++ `Machine::markConst`, `Alloc::declAlign`), automatic, static, block static and static data member alike; the start of such a
storage root is aligned to the larger of its type's alignment and it (`storageBaseAlign`), so S69's `alignCase` gives placement
new-expressions and S70's non-allocating calls in it their verdicts: `alignas(int) unsigned char buf[4]; new (buf) int(3)` runs
(`alignas-variable-placement.cpp`), at an offset no multiple of the smaller alignment undefined (`ub-alignas-placement-misaligned.cpp`,
`ub-alignas-static-placement-misaligned.cpp`), a pointer from `void*` there unspecified ([expr.static.cast]/12,
`unspecified-alignas-non-allocating-misaligned.cpp`), and a weaker alignment than the object's a stop as before. A class's own and its
members' alignment-specifiers are in its layout (MODEL 10), so temporaries, new-expressions' objects and subobjects follow without
change. Considered: setting it where the allocation is made (the allocations do not know their objects there) and an `Obj` field on
`Alloc`. `Formal/CastLife.lean`'s `storageBaseAlign_old` restated for allocations without `Alloc.declAlign`.

**[D]** (S78) The aligned allocation and deallocation of new-expressions and delete-expressions of types with new-extended
alignment (3's S78 [D]). The machine allocates for `operator new(std::size_t, std::align_val_t)` and its array and nothrow
counterparts as for S65's aligned forms: `Alloc.align` the synthesized alignment argument, so `Alloc.storageAlign` and
`storageBaseAlign` give the storage the type's alignment and S69's verdicts on placement new-expressions in it stay right
(`new-extended-alignment-placement-offset.cpp`); an array's elements follow the policy's array cookie, `max(sizeof(std::size_t),
alignof(T))` bytes for elements with a non-trivial destructor (S67's `arrayCookie`, unchanged; the gcd in `storageBaseAlign`
keeps them aligned to the type, `new-extended-alignment-cookie.cpp`; probed, DESIGN.md component 1). A delete-expression and a
new-expression's exception path check [new.delete.single]/11's and [new.delete.array]/10's alignment precondition by the
deallocation function's recorded alignment argument (`Dealloc.align`) against the storage's (`deallocAlignWhy`, C++ the same):
none on aligned storage S65's messages (kept), an argument on unaligned storage or a different argument undefined with the rule
(`ub-new-extended-alignment-wrong-alignment.cpp`, `-exception-path.cpp`; the former unreachable by a delete-expression in the
subset: an object of a type with new-extended alignment cannot be placed in storage aligned to 16, the address check stopping
first). For a single-object delete expression through a class with a virtual destructor the deallocation function is the one
selected at the point of definition of the dynamic type's virtual destructor ([expr.delete]/8, [class.dtor]/15: as for `delete
this` in its class): semantic analysis decides it at each class's closing brace for a class with a virtual destructor
(`ClassInfo.vdealloc`, by `Env.usualDeallocWith` with the class's alignment; C++ `ClassInfo::vdeallocFn`, `vdeallocAlign`),
collected in `Program.vdeallocs` (C++ `Program::vdeallocs`, built at each closing brace; the snapshot of the constant mode has the
classes complete at the point, `Env.vdeallocs`), and the machine takes the most derived object's class's (`.deleteObj` with a
virtual destructor). [D] The closing brace stands for the point of definition: the function selected there is the same entity
wherever the destructor is defined (the implicit declarations and <new>'s redeclarations are one function each), only its
`FunId` could differ, and nothing reads it. Considered: deciding it in the machine from the dynamic type's alignment (rejected:
selections are semantic analysis's, the machine follows them). Bug of S77 found and fixed in both tools: `B* pb = new (operator
new(sizeof(D), std::align_val_t(32))) D; delete pb;` for `struct alignas(32) D : B` with a virtual destructor in `B` was called
undefined ([new.delete.single]/11: the static type's unaligned function), where the dynamic type's aligned one is called and the
program is defined (`new-extended-alignment-virtual-destructor.cpp`; Clang and GCC agree). [I] (docs/UNCLEAR.md's [expr.delete]/9
entry) "the type" of /9's "If the type has new-extended alignment" is the static type, but at a virtual destructor's point of
definition the class of `*this`. The constant mode is the machine's: new-expressions and delete-expressions of such types within a
constant evaluation are S63's and S64's (`constexpr-new-extended-alignment.cpp`, `-nothrow.cpp`; a leak and a mismatched form
ill-formed). `Formal/NewExtended.lean`.

**[D]** (S65) Zero-initialization before aggregate initialization (S64's found, not fixed, now fixed): an element or member
copy-initialized from `{}` whose class has a user-provided default constructor, or initialized by an initializer-clause through
a user-provided constructor, is not zero-initialized ([dcl.init.general]/9.1): the step `TExpr.uninit` marks it (C++ `TK::Uninit`),
and the zero-initialization of the object before its list zeroes only the largest subobjects containing no marked one
(`Env.zeroOutside`, `Env.zeroSplit`, `buildZeroes`); the marked subobject's bytes keep the storage's values ([basic.indet]/1:
erroneous for automatic storage, indeterminate for dynamic storage; zero for static storage, [basic.start.static]/2).

**[D]** (S79) Conditions that declare variables and the init-statements of selection statements in the typed tree and the
machine. An `if` or `switch` statement with an init-statement or a condition-declaration is elaborated as the draft's
equivalence ([stmt.if]/3, [stmt.switch]/7): `TStmt.block` of the init-statement's statements, the condition-declaration's and
the `ifS` or `switchS` statement, whose condition is the decision variable contextually converted to bool ([stmt.pre]/6) or, for
`switch`, its value converted and promoted ([stmt.switch]/2); so the variable is destroyed when the statement ends, after the
substatement that executed, and the else branch and the case labels see it. A `while` or `for` statement's condition-declaration
is a list of statements on the loop (`TStmt.whileS ds c b`, `TStmt.forS i ds c e b`; C++ `TStmt::dFrom`, `dN`), empty without
one, so a loop without it is S78's (`exec_whileS_nil`, `exec_forS_nil`). The machine runs such a loop by `loopDecl`: each
iteration a scope of its own, in which `ds` creates the variable before the condition is evaluated, then the substatement and
(for `for`, after `continue` too, [stmt.for]/1) the expression are executed, and which ends by destroying what `ds` made
(`destroyAll`, the reverse order of construction, a reference's extended temporaries included, [class.temporary]/6) after them,
after the condition yields false, and on `break`, `return` and an exception that unwinds ([stmt.while]/2 and its note: "destroyed
and created with each iteration"; [stmt.jump.general]/2); `for (; const int& r = S{i}.v; ++i)` destroys the `S` after `++i`
(Clang 21 and GCC 16 binaries agree, `cond-decl-for-destroy-order.cpp`, `cond-decl-while.cpp`). Considered: `while` desugared with
a label and `goto` as [stmt.while]/2 writes it, which the subset does not have. A jump from a switch into such a statement is
ill-formed by [stmt.dcl]/2 (a condition always has an initializer, so never vacuous initialization; semantic analysis counts the
declaration in `Env.initSinceSwitch`), so the seek path of a switch meeting a label inside a loop with `ds`, or past a declaration
whose initialization is not vacuous in a block (`execSeq`'s `passed`, C++ the same), is an internal error, never a silent path. The
constant mode is the machine's: `while (int k = n--)` in a constexpr function runs in `static_assert`, and a class temporary a
condition's reference extends is destroyed by its constexpr destructor each iteration (`cond-decl-constexpr.cpp`; Clang's constant
evaluator omits the last destruction of a while statement's, catalogue `constexpr-while-condition-variable-destruction`).

**[D]** (S80) Object representations of scalar objects computed on demand (DESIGN.md components 1, 7 and 9; `formal/Cxx/Sema/Repr.lean`,
mirrored by `src/lang/repr.h`). The machine keeps one cell per scalar; the bytes of an object representation ([basic.types.general]/2)
are computed from the cells when something needs them: `Repr.encode` gives a scalar's `sizeof` bytes from its cell by the policy's
encodings (an integer's base-2 representation modulo 2^N, [basic.fundamental]/3, /5; an enumeration its underlying type's; `bool`
unsigned char's, false 0 and true 1; a floating-point value its encoding; an indeterminate or erroneous cell indeterminate or erroneous
bytes), `Repr.regionBytes` the bytes of a region from the scalar objects within their lifetime that occupy it (`regionLeaves`, from the
storage walk `overlapObjs`), opaque where none does (padding, the storage of objects outside their lifetime) or for a bit-field, a
reference, a pointer, a pointer to member, `std::nullptr_t` or a record of the dynamic type (their bytes need provenance), and
`Repr.decode` the value of a scalar type with given bytes ([bit.cast]/2's rule). Considered: byte-level cells, an array of bytes per
allocation, deferred with build order step 4 (pointers' provenance, bit-fields, and the memory locations the detection of unsequenced
accesses uses would all have to be bytes; nothing in the subset writes a byte of another object's representation, the one operation
that would need them). *Reads* (`reprRead`, `byteAt`, `reprWanted`; checked by `checkAccess` as before): a glvalue of type `char` or
`unsigned char` designating an object of a class, array or scalar type other than a narrow character type ([expr.static.cast]/12: the
pointer converted from `void*` still points to it; [basic.lval]/11: type-accessible) reads byte 0 of its object representation (S70:
a stop); at the start of storage an allocation function call returned it designates the object at the start, whose first byte is the
storage's (`resolveAt0`; S68: a stop). An indeterminate byte is carried as S72's `Val.unset` where semantic analysis marked the read
(`readCarry`), undefined otherwise, through `char` (signed) always ([basic.indet]/2); an erroneous byte erroneous; an opaque byte a stop
naming why. **[I]** (docs/UNCLEAR.md's [conv.lval]/3 entry) [conv.lval]/3.4 (CWG2901) gives "the value of type T congruent to V": for an
integer or enumeration object kijun reads that value, which is byte 0 of the representation under the policy's little-endian byte order
(`Formal/ObjRepr.lean`'s `encode_byte0`, `byteValue_congruent`); for a floating-point, `bool`, class or array object, where congruence is
not defined (no integer is congruent to 1.5f, and 1.0f's congruent value 1 is not its byte 0), byte 0 of the object representation, as
P1839 (not in the draft) and Clang and GCC read it. **[I]** (the same entry) a *modification* through such a glvalue stops
(`reprWriteStop`): [expr.assign]/2's congruence replaces the whole value (`int x = 257;` written 0 through unsigned char becomes 0), where
CWG2901 itself leaves object representations to P1839 and Clang's and GCC's binaries replace byte 0 (256): the readings differ for every
object wider than a byte. **[I]** (docs/UNCLEAR.md's [basic.life]/2, [intro.object]/3, /4 entry) an element of an array of unsigned char
providing storage for an object ends its lifetime when that object reuses its storage (the object is nested within the array, not within
the element), so `w.c[0]` after `new (w.c) int(3)` is S69's undefined access to an object whose storage was reused (S69 stopped on a
character-type glvalue there; `ub-storage-reuse-unsigned-char-representation.cpp`). **[I]** (docs/UNCLEAR.md's entry on the storage of an
ended object, not decided) the storage of an object whose lifetime a destructor or pseudo-destructor call ended gives no byte values
(only objects within their lifetime are leaves), so an object created over it and read before a write stops; GCC 16's binary at -O2
treats that storage as dead. A `bool` cell holding a value other than 0 and 1 (only `createdCells` makes one) is undefined to read
([conv.lval]/3.3: `invalidBool`, `invalidBoolRead`, in `readAt` and `copyCells`).

**[D]** (S81) The bits of bytes, the bit-fields' and the padding's (DESIGN.md components 1, 7 and 9; `Repr.lean`'s S81 part, mirrored by
`repr.h`). A byte not wholly in a scalar's object representation is computed as its eight bits, least significant first (`Repr.Bit`: a
known bit, indeterminate, erroneous, not known; `Repr.regionBytesP`, `Repr.regionBits`): a bit-field's bits from its cell (`Leaf.field`,
`fieldBits`: its value modulo 2^width from bit `ClassLayout.bitShifts` of its first byte, the policy entry of DESIGN.md component 1), every
other bit the padding state's (`Pad.bit`); the byte read by `bitsState` ([basic.indet]/1's rule: any indeterminate bit makes it
indeterminate, else a bit not known not known, else any erroneous bit erroneous), a bit-field implicit object creation creates by
`decodeField` of its bits. `Repr.decode` follows the same rule over bytes (before S81 a mix of states was opaque; `Formal/ObjRepr.lean`'s
`decode_indet`, `decode_opaque` restated). Considered: a value with masks of its indeterminate, erroneous and unknown bits, which says the
same less directly, and bytes kept in the allocations (deferred with build order step 4). **[I]** (docs/UNCLEAR.md's [basic.indet]/1,
[conv.lval]/3 entry on mixed bytes) the rule of [basic.indet]/1, stated for an object's value representation, gives the value of a byte
read through `char` or `unsigned char` (S80's byte-0 [I]), so byte 0 of an automatic `B b{5}` (`unsigned a : 3`) is erroneous.

**[D]** (S81) The padding state of an allocation (`Alloc.pad`, `Alloc.pads`, `padKnown`, `padAt`, `setPads`, `padMaybeZero`; C++
`Alloc::pad`, `Alloc::pads`, `Machine::padEntries`): the state of its storage's padding bits when obtained, by storage duration (zero for
static, [basic.start.static]/2 and the note of [basic.indet]/1; erroneous for a variable, a parameter or a handler's variable with
automatic storage duration and indeterminate for a new-expression's or an allocation function call's storage, [basic.indet]/1; not known
for every other allocation: temporaries, whose storage duration CWG1634 leaves open, the exception object, region allocations (S84:
with a padding state of their own from then on, the S84 [D] below), the constant mode's), and the byte ranges changed since, the latest first: zero where a zero-initialization zeroed them
([dcl.init.general]/5: "its padding bits are initialized to zero bits"), not known where the machine cannot tell what replaced them. A
byte is padding to a read when no scalar of the object within its lifetime holds it (an empty class's byte, a union's bytes beyond its
active member, a union without one, an unnamed bit-field's bits), and its state is known only while no object of the allocation ended its
lifetime (`Alloc.ended`; S80's ended-storage question) and the allocation is no region or view. Considered: a list of the paths of the
subobjects zero-initialized as a whole since, which the reads would have to turn into byte ranges each time. What changes it: the
zero-initialization of a value-initialization, which semantic analysis marks as the first step of its `build`
(`TExpr.build ty (([], .zero ty) :: inits)`, `Elab`'s `.valueInit`; `zeroInitMarked`), zero; the machine's zero-initialization before an
aggregate initialization (the cells' trick for the members' value-initialization, `buildZeroes`, a declaration's `zero` flag, a
new-expression's), which [dcl.init.aggr] does not perform for the aggregate (`trickPad`: an aggregate's padding as it was, a class that is
not an aggregate and that no item initializes as a whole zero, value-initialized from `{}`, a union's `padMaybeZero`'s; S87: no change at
all, `trickPad` removed); every other zero
step of the machine (S65's split steps, mem-initializers' `m()`, a base class subobject's), which may or may not be a zero-initialization,
`padMaybeZero` (zero stays zero, any other not known; S83 replaced this by the marks below); a union's active member changing from another (`setActive`), its member ended
(`endActive`), a copy of a class value with a union (`storeVal`: the copy of a union copies its object representation,
[class.copy.ctor]/15, which the cells do not carry), a placement new-expression's reuse (`reuseAt`) and the object an implicit creation
makes of an exact one: not known (S87: a union's active member changing by an assignment gives the new member's padding bytes the
storage's before its creation and leaves a byte outside both members as it was, the S87 [D] below); the machine's own union steps in an
initialization (`setActive`'s `init`, `endActive`'s `fold`) `padMaybeZero` (S87: the padding state kept). A non-union class's memberwise copy ([class.copy.ctor]/14, [class.copy.assign]/12) leaves the destination's padding
(docs/UNCLEAR.md's entry: GCC 16 at -O0 copies the bytes). `termCopy` copies the state. **[I]** (docs/UNCLEAR.md's [basic.start.static]/2
entry) the padding bits of a constant-initialized object with static storage duration, which [basic.start.static]/2 does not
zero-initialize ("If constant initialization is not performed"), are zero, as [basic.indet]/1's note says and the implementations do.
**[I]** (docs/UNCLEAR.md's [basic.indet]/1 entry on initialized padding) initializing an object's members performs no initialization of its
padding bytes, which retain the storage's initial value: an automatic `B b{5}`'s padding stays erroneous. **[I]** (docs/UNCLEAR.md's
[dcl.init.list]/3 entry) `B b{}` for an aggregate is aggregate initialization ([dcl.init.list]/3.4), its padding erroneous, while
`B b = B();` and `new B()` zero it. **[I]** (docs/UNCLEAR.md's ended-storage entry, not decided) padding in storage a placement
new-expression reused, which is not obtained, stays not known (`later-repr-read-padding-reused-storage.cpp`).

**[D]** (S83) The zero-initializations the draft performs are marked by semantic analysis, beside the zero steps that stand for
other initializations: a mark of its own in the lists of initializations, `TExpr.padding true` at the path of the object zero-initialized
(C++ `TK::Padding` with its flag), written before its zero step by `Elab.markZero` (a value-initialization, [dcl.init.general]/8: `T()`'s
`build`, `.valueInit`; a mem-initializer `m()` of a class, a base class subobject's `B()`, virtual ones included, and an array's, whose
elements are each value-initialized, `Env.valueInitSub`; where the constructor selected to default-initialize it is user-provided there is
no zero-initialization and no mark) and, for a class that is not an aggregate with a default constructor that is not user-provided,
value-initialized from `{}` ([dcl.init.list]/3.5), by `initBraced` for a direct-list-initialization and by `dmiInits` for a
copy-initialization from `{}` (an element of an aggregate, of an array new-expression, a default member initializer). The machine reads a
mark as a step (`padMark`): the padding state of the object's bytes (`subRange`, a base class subobject's non-virtual part) zero
([dcl.init.general]/5: "its padding bits are initialized to zero bits"), also for a union, whose bytes beyond its first member are padding
(docs/UNCLEAR.md's [dcl.init.general]/5, [basic.types.general]/4 entry); S81's `zeroInitMarked` is gone. Every unmarked zero step now
stands for an aggregate initialization's subobjects (the zero-initialization before an aggregate initialization, S65's split steps,
`Env.zeroOutside`, a braced mem-initializer or default member initializer of an aggregate, an array new-expression's elements from `{}`),
all `trickPad`'s: an aggregate's padding as it was, a class that is not one as it was too (initialized as a whole by an item, or
value-initialized from `{}`, then marked; S81's zeroing of such a class without an item is the marks' now), a union's `padMaybeZero`
(S87: kept too, so `trickPad` changes nothing and is gone). `padMaybeZero` remained (until S87) only for the machine's own steps whose padding the draft's initialization does not settle in the padding state's
vocabulary: a union in `trickPad` (its members' initialization from `{}` not modelled for padding), the member the machine's zero step made
active in an initialization (`setActive`'s `init`) or a folded form ended (`endActive`'s `fold`), and a folded form's padding bits
where the constant mode does not give them (S83: `TExpr.padding false`, the first step of `Env.foldObject`'s `build`, zero where they
were zero, else not known; S85: `PadStep.maybeZero`, only where the result object's padding state is not known, the S85 [D] below; before
S83 the folded form was taken for an aggregate initialization, a bug: `constexpr E e = g();` for `constexpr E g() { return E(); }` read
an erroneous byte, `constexpr W w;` for `W { E e; constexpr W() {} }` a zero one where it is erroneous). A mark is no initialization of the object as a
whole (`wholeInit`, C++ `wholeIn`: a list may be the mark alone). Considered: a node `.zeroInit ty` beside `.zero ty`, which every walker of
the typed tree (the constant evaluators, the sequencing step, `odrUses`, `numberExt`, both mirrors) would have to treat as `.zero`; S81's
first step of a `build` extended to every position, which a mem-initializer's list (no `build`) cannot hold; the mark beside the step
leaves every zero step as it was, so removing the marks gives the tree without them (`Formal/PadZero.lean`'s `markZero_unmark`), and the
snapshot of both tools was unchanged with the marks written and not read. S83 also fixed `m()` of an array member, which zeroed the array
and initialized no element by its constructor (since the first commit; `Env.valueInitSub`).

**[D]** (S85) The padding of folded forms. The mark's payload is `PadStep` (`TExpr.padding`; C++ `TK::Padding` with `flag` and
`op`): `zero` (S83's `true`), `maybeZero` (S83's `false`) and `fold rs`, the ranges `[lo, hi)` by their offsets from the subobject with
the padding state the initialization the folded form stands for gave them in the constant mode (`Eval.foldedPads`, 9.2's S85 [D];
C++ ranges in `Program::padRanges`). `Env.foldObject` writes `fold rs` as the form's **last** step, after the literals, the union steps
and the records (C++ `Sema::foldObject`), where the constant mode gives the padding; S83's `maybeZero` first step where it does not
(the result object's padding not known: an object in it ended its lifetime, a reuse, beyond 65536 bytes). The machine's `.build` of such
a list (`Eval.foldLast`; C++ `TK::Build`) runs the other steps, then restores the allocation's padding ranges to what they were before
the form (the padding ranges its own steps set, `trickPad`'s union, `setActive`'s `init`, `endActive`'s `fold`, a wide bit-field's
store, stand for no step of the initialization) and writes the ranges (`padMark`, `setFoldPads`): a byte in a range gets its state, a
byte in none keeps the state the storage had before the form ([basic.indet]/1: "until that value is replaced"), so a folded subobject
after a value-initialization's mark keeps its zero. `padMaybeZero`'s remaining uses (until S87): a union in `trickPad` (an aggregate
initialization's union members from `{}`), `setActive`'s `init` and `endActive`'s `fold`, observable then only outside folded forms with
`fold` and in the `maybeZero` forms; since S87 only `PadStep.maybeZero` (the S87 [D] below). Considered: the brief's full state of the subobject's bytes at the boundary, which needs the state
the storage has at run time before the subobject's initialization exactly (a folded subobject after `T()`'s mark starts zero, not
erroneous), and a `CVal` case per padding byte, which every consumer of a `CVal` (`Consts`, `constInit`, `Env.storeConst`, `termCopy`,
the pure evaluators) would have to learn; `Bool` with a second constructor beside `padding`, which every walker would learn. Step 3a
(the payload) was its own commit with both tools' binaries byte-identical to the snapshot's. **Bug fixed** (since S81, its own
commit): the storage walks gave a record of the dynamic type's bytes (the first 8 of each subobject with a record of its own,
`ClassLayout.vptr`) no leaf, so they read as padding, where DESIGN.md component 1's S80 entry makes them opaque: byte 0 of an automatic
`P p;` of a polymorphic class was called erroneous, of a static one read 0 (Clang and GCC read the virtual table address's low byte),
an unsigned char created over it erroneous; `recordLeaves` (C++ `Machine::recordLeaves`) gives them opaque leaves in `byteAt` and
`regionLeaves`, the stop naming a record of the dynamic type (`later-repr-read-record-*.cpp`).

**[D]** (S84) Region allocations have a padding state of their own, by their own offsets (`padKnown` no longer excludes `Alloc.region`;
C++ the same): not known when made (`Alloc.pad` opaque, `Formal/CreatedPad.lean`'s `padAt_fresh`), known per range where the machine
sets it (a value-initialization's zero padding, `padMark`; the padding implicit object creation gives the objects it creates,
`viewChoose`; S82's and S81's not-known ranges); `byteAt` reads a region allocation's own state (before S84 not known). What stays
excluded from `padKnown` and why: ended objects, vacant places and reuses (`Alloc.ended`, `vacant`, `reused`, `partly`, `unbegun`: the
ended-storage question, docs/UNCLEAR.md, not decided), S68's reuse of an allocation function call's storage (`reuses`, `reusedBy`), S71's
arrays around an object at such storage's start (`around`, `aroundOf`: one allocation's cells seen as two), and views until implicit object
creation chose (`viewOf`). The padding state of a byte of a storage root is read from the allocation of its family that holds it
(`familyPadAt`; C++ `Machine::familyPadAt`): the newest region allocation whose storage holds the byte and whose state is known, else the
root's (`padAt`), so nested creations read the padding of the region that holds the byte; without region allocations the root's
(`familyPadAt_root`). Step 2 of S84, its own commit, changed no outcome (no region allocation's padding was read before step 3).

**[D]** (S84) Padding bits with the values of a byte: `Repr.Pad.byte v` (C++ `repr::Pad` became a struct of a `PadK` and the byte
`v`), the bits of `v` at the padding positions of their byte (`Pad.bit` takes the bit's index; `Pad.ofByte v` is `zero` for 0, so
`padAllZero` and `padMaybeZero` are unchanged for every earlier state: `Formal/CreatedPad.lean`'s `bit_old`, `ofByte_zero`,
`ofBits_byte`). Written only by implicit object creation (9.4's S84 [I]): a created object's padding byte over a byte the storage held
with a value (`later-operator-new-non-allocating-class-padding-over-nonzero-byte.cpp` of S83, now running: 5, as Clang and GCC read).
Considered: (b) keeping such a byte not known, a stop naming the case; (a) stays within the padding state's functions (`regionBytesP`,
`regionBits`, `padAllZero`, `padMaybeZero`, `termCopy` unchanged but for the bit's index) and never reaches a value representation:
the class's members are read from their cells, never from padding, and a memberwise copy ([class.copy.ctor]/14) leaves the
destination's padding its own (S81's [D]); a union's copy makes it not known. **[D]** (S84) `Repr.Pad.wideStore`, not known as `opaque`,
for the extra bits of a bit-field wider than its type after a store to it or a copy of a class with one (`storeVal`; S82's [I] kept):
a created object's cell whose bytes hold such a byte is marked (`Alloc.reprWide`, C++ `Cell::reprWide`, `createdWide`, `markWide`), so
`reprStop` names the case ("... created over the extra bits of a bit-field wider than its type after a store to it, which the draft gives
no value ..."); every other not-known cell keeps S76's message (`reprStopMsg`, `reprStop_kind`: the same stop, another message).
Considered: a reason on every not-known range (after a union copy, ended storage, a pointer's byte), which no other stop needs yet.

**[D]** (S87) A union's padding after the machine's own union steps. (1) The zero-initialization the machine performs before an
aggregate initialization (`buildZeroes`, a declaration's or new-expression's `zero`, S65's split steps, a braced mem-initializer's) stands
for the initialization of the aggregate's elements ([dcl.init.aggr]/5, /6), which zero-initializes no union: a union's member (the one
with a default member initializer, else the first) copy-initialized from `{}` is an aggregate initialization of an aggregate class, whose
padding keeps its state, a value-initialization of a class that is not one, which semantic analysis marks (S83, `dmiInits`), or a
scalar's, with no padding bits; so the union's bytes keep the state they had ([basic.indet]/1: "until that value is replaced"; S81's [I]
on initialized padding). S81's `trickPad`, whose only effect was its union case's `padMaybeZero`, is gone (both tools;
`Formal/UnionPad.lean`'s `trickPad_unionFree`: on a type without unions it changed no state). (2) The member the machine's zero step made
active, replaced by the one an initialization initializes (`setActive`'s `init`: a designator, a default member initializer), and the
union a folded form leaves without an active member (`endActive`'s `fold`) stand for no step of the draft's: the padding state is kept
(`switchPads_init`, `endPads_fold`). (3) An assignment that changes the active member ([class.union.general]/5; 9.4's S87 [I]): before
the switch, the new member's padding bytes are computed from the storage (`memberPads`: S84's `createdPads` over the old member's leaves
and the allocation's `padAt`; C++ `memberPadsOf`, S84's `createdPadsOf` factored into `createdPadsLv`), then the old member's bytes are
made not known (the ended-storage question, docs/UNCLEAR.md, not decided) and the new member's padding ranges written (`switchPads`,
`setPadsAll`); a byte of the union outside both members keeps its state (`switchPads_outside`). A placement new-expression into a union
member (`reuseAt`) still makes the member's range not known after the switch. So `padMaybeZero` remains only for `PadStep.maybeZero`
(a folded form's padding where the constant mode does not give it). (4) Not done: a union's copy ([class.copy.ctor]/16,
[class.copy.assign]/13: "copies the object representation") still makes the destination's bytes not known (`storeVal`), since the
machine's class prvalue (`Val.obj`) carries cells, not the source's padding states; carrying them (a padding payload on `Val.obj`, or the
copy evaluated from the source's location) is S87's open item (`later-union-pad-copy*.cpp`). Considered: keeping the old member's bytes as
values in the cells (every read of a union's cells, `copyCells` and the constant mode's `objVals` would learn the ended member's values,
which [class.union.general]/2 says no member holds); one padding state for the whole union (wrong for a byte of the new member over a
value byte of the old one, and for a byte outside both).

**[I]** (S82, docs/UNCLEAR.md's [class.bit]/1, [basic.types.general]/2 entry on the extra bits after a store) The extra bits of a
bit-field wider than its type are padding bits of the bit-field object ([class.bit]/1, [basic.types.general]/2): no leaf holds them
(`Repr.leafBit` gives its value bits only, `Formal/WideBits.lean`'s `leafBit_extra`), so a byte holding them reads the padding state
of its allocation (S81's [D]): zero for static storage duration and after a zero-initialization ([dcl.init.general]/5), erroneous or
indeterminate by storage duration, as long as no store wrote the bit-field. The draft gives them no value after a store (reading (a):
they keep theirs; (b): any set represents the value, [basic.fundamental]/4, so they are unspecified), and the implementations differ
(Clang 21 writes zero bits at every store, GCC 16 keeps them at an assignment): after a store to one (`storeVal`: its extra bits'
bytes), or a copy of a class with one (the copy's range), the padding state there is not known, and a read of such a byte stops naming
the case (`byteAt`'s reason); the machine's zero steps (`storeValRaw` with `padMaybeZero`, a value-initialization's marked zero) are no
such store. Objects created over such bytes decode a wide bit-field from its value bits (`createdObjCells.partDecoded`, C++
`createdParts`; `Formal/WideBits.lean`'s `decodeField_wide_unsigned`, `decodeField_wide_signed`), its extra bits padding.

### 9.2 Constant evaluation

**[D]** [expr.const.core]/2: `E` is a core constant expression unless its
evaluation in the abstract machine performs one of a list of operations. Each
list entry is one check. Undefined or erroneous behavior is a single entry;
the others restrict defined operations (for example `reinterpret_cast`, a
comparison whose result is unspecified, an allocation not freed within `E`).

`std::is_constant_evaluated()` is true iff `Mode = const-mce`. The third mode
exists because trial evaluations (narrowing checks, value-dependence) are not
manifestly constant-evaluated.

**[D]** (S40) The initialization of a constexpr variable ([dcl.constexpr]/6) is classified by one function,
`constexprVerdict` (`Elab.lean`; C++ `Sema::constexprVerdict`), into three outcomes:

- *constant*: every expression of the initialization is one the subset's constant evaluation finds constant
  (`constInit`, the test of constant initialization of [basic.start.static]/2 since S7), or (`constInitCx`) a
  copy of an object of a constant variable whose values it represents (an implicitly defined copy
  constructor is constexpr, [class.copy.ctor]/12), or, for a variable with automatic storage duration, the
  address of an object with automatic storage duration, constexpr-representable there ([expr.const.init]/2,
  /3: the smallest scopes enclosing both that are not block scopes are one function parameter scope; the
  subset has no lambdas or requires-expressions);
- *ill-formed*, with the rule in the message, where the first expression that is not constant meets one of
  the rules `NotConstant` lists, by `whyNot`, which follows `constEval`'s order of evaluation (an operand
  that is not constant first, then the node itself; only the branch a constant condition selects): an
  invocation of a function the program declares ([expr.const.core]/2: before S51 no such function was constexpr in
  the subset, `Env.userFn`; since S51 one not declared constexpr, and an undefined constexpr one, `Env.callWhy`,
  below), the lvalue-to-rvalue conversion of a variable that is not usable in constant
  expressions ([expr.const.init]/7: one that is not potentially-constant, or one whose initialization a rule
  of this list makes not constant, `Env.potential`), the construction of an exception object or a rethrow, a
  modification of an object, an operation with undefined behavior (arithmetic `constEval` refuses on
  constant operands, a subscript out of bounds, an out-of-range enumeration conversion) or a finite
  arithmetic operation whose result is not, the lvalue-to-rvalue conversion of a non-active union member,
  and, for a variable with static storage duration, the address of an object with automatic storage
  duration ([expr.const.init]/4, which asks representability at the next point of namespace scope);
- *not in the reference yet* (`unknown`) everywhere else: where the subset's constant evaluation cannot
  decide (a pointer, reference or pointer to member read in a constant expression, an implicitly defined
  constructor that is not performed in place, the implementation's library through `Env.constImpl`).

**[D]** (S42) A const_cast ([expr.const.cast]) and a cast in C-style or functional notation that is one
([expr.cast]/4) leave the typed tree as it is: the result is the operand's prvalue (a pointer or pointer to member
value unchanged, /3) or glvalue (the same object, /4) with the target's type and const (`Elab.constCast`,
`Formal/ConstCast.lean`'s `constCast_value`), so `constPtr`, `constPath`, `constMemPtr` and `constInit` see the
operand's value or object, no rule of [expr.const.core]/2 names a const_cast, and `int* g = const_cast<int*>(&c);`
is constant initialization ([basic.start.static]/2; `const-cast-order-of-initialization.cpp`,
`cast-away-const-order-of-initialization.cpp`); a modification through the result in a constant expression is
the existing rule's (`ill-const-cast-constant-modification.cpp`).

`constexprVerdict_constInit` (`Formal/ConstexprVar.lean`) proves that every initialization `constInit`
accepts is constant, and `constexprVerdict_some` that a rule is named only for one it does not; `whyNot_call`,
`whyNot_read` and `whyNot_throw` that the rules named are the ones the nodes meet. A constexpr variable is
constant-initialized, so its initialization is constant initialization (`Env.classify`, `Env.cxVars`). Its
values are in `Env.consts` where the evaluator represents them (`constVals`: integers, `bool`,
enumerations and floating-point values, and arrays and classes of them, by the paths of their scalars, a
union's active member the one written last, `constCell`), so every use of it in a constant expression
reads them; the others are in `Env.unread`, and an expression that reads one where a constant expression
is needed stops as not in the reference yet (`Env.constImpl`), never as not constant. The [I]s of section 14
that rest on "no function is constexpr in the subset" still hold: S40 adds constexpr variables, no constexpr
function or constructor.

**[D]** (S41) Constant values of pointers, references and pointers to data members. The subset's constant evaluation
(`constEval` for integers, `bool`, enumerations and floating-point values; beside it, mutually, `constPtr`,
`constMemPtr` and `constPath`, `Elab.lean`; C++ `Sema::constEval`, `constPtr`, `constMemPtr`, `constPath`) has these
values:

- a glvalue designates a `CLoc`: a root, a variable or a temporary a reference extends (`Obj`, with whether it has
  static storage duration), a string literal object (its element type and code units, [lex.string]/9) or a
  `type_info` object ([expr.typeid]/1), and the path of a subobject or element in it, as `Layouts` counts
  subobjects (base class subobjects first). `constPath` follows variables, string literals, `typeid`, member and
  non-virtual base class subobjects ([expr.ref]/8), indirection through a constant pointer ([expr.unary.op]/1: not
  the null pointer value nor a pointer past the end, which are undefined), so references (kept, as the machine keeps
  them, as the pointer to what they refer to), `*p`, `p[i]`, `p->m`, and `E1.*E2` through a constant pointer to data
  member (`MemPtr.apply`, the null member pointer value undefined, [expr.mptr.oper]/6);
- a pointer value is a `CPtr`: the null pointer value, or `elem a i n single`, a pointer to the (possibly
  hypothetical) element `i` of the array object at `a` of `n` elements, an object that is not an array element being
  the only element of a single-element array ([expr.add]/4 and its footnote; `i = n` past the end);
- a pointer to data member value is S18's `MemPtrV`, through `constMemPtr`, which now also reads one from an object.

A constant object's scalars are `CVal`s (an integer, a pointer, a member pointer value) by their paths in
`Env.consts` (`Consts.vals`, keyed by `Obj`, so the temporaries references extend are there too); `Consts.types` holds
the types of every variable and temporary declared so far, which pointer arithmetic, comparisons and pointers to
members need of the objects they point into. Operations: the copy of a pointer, `==`/`!=` and the relational
operators (`cmpPtr`: within one complete object by the byte offsets the layout gives, [expr.eq]/4.2, and by the
order of [expr.rel]/4 where they differ: the subscripts of one array, or two non-static data members of a class that
is not a union; between two complete objects unequal, unless one points to the start of one and the other past the
end of another, [expr.eq]/4.1), the conversion to `bool` ([conv.bool]) and `!`, pointer arithmetic within an array
object and the difference of two pointers into one ([expr.add]/4, /5), `E1.*E2`, and the equality of member pointer
values by S18's `memPtrEq`.

**[D]** (S43) A temporary a reference extends is `TExpr.extend` in the reference's initializer; `constPath` designates
its root (`.obj (.temp tmp) static`), and the temporaries constant evaluation reaches through the glvalue
(`reachedExtends`: through members, bases, subscripts, `.*`, a comma's right operand, the operand of a glvalue
conditional its constant condition selects) have their initializations judged with the reference's
(`extendedInits`: in `constexprVerdict` for a constexpr or potentially-constant reference, and in
`TGlobal.classify`, which before judged the temporary's own `TGlobal`). Of those, a temporary of a const-qualified type
is potentially usable in constant expressions ([expr.const.init]/8) and its values are kept (`storeConst`); the others
are `Consts.unusable`, and reading one is `NotConstant.readTemp` (ill-formed with the rule in the message; before S43
their values were read, a bug of S41: `ill-constexpr-reference-nonconst-temporary.cpp`). A scalar temporary created
within the evaluation, a cast's to a reference type (`static_cast<const int&>(2) == 2`, `CR{4}`), is the value of its
prvalue (`constEval` of `load (temp (basic _) v)`; [expr.const.core]/2: its lifetime began within the evaluation); a
class temporary within a constant expression is S48's `CRoot.temp` (below; before S48 it stopped).

**[D]** (S44) `reachedExtends` goes on into the value of each extended temporary it reaches and into the class
prvalues' initializations there (`build`), so the temporaries an aggregate's reference members extend, and recursively
theirs, are judged with the variable's initialization (`extendedInits`, `TGlobal.classify`) and their values kept
(`storeConst`): `constexpr T t{1}; static_assert(t.m == 1);`, `constexpr const T& r = T{1}; static_assert(r.m == 1);`,
and `T t{1};` at namespace scope is constant initialization (`temp-extend-aggregate-constexpr.cpp`,
`temp-extend-aggregate-constant-order.cpp`); one of a type that is not const-qualified is `Consts.unusable`, reading it
`NotConstant.readTemp` (`ill-temp-extend-aggregate-nonconst-temporary-constant.cpp`); a class temporary a constexpr
aggregate's reference member binds is read as S43 reads one a reference extends (`constexpr-reference-class-temporary`
probes 3, 4: GCC rejects).

`NotConstant` has two more rules, found by `whyNot` so that the program is ill-formed with the rule named:
`unspecified` (an equality or relational operator whose result is unspecified, [expr.const.core]/2: [expr.eq]/4.1,
/5's unspecified case, and the relational comparisons [expr.rel]/5 leaves unspecified: pointers into different
complete objects, to a null pointer value, to two base class subobjects, to a base class subobject and a member, to
two members of a union at different addresses), and `unknownRef` (a reference that is not usable in constant
expressions is treated as binding to an unspecified object, [expr.const.core]/9, so reading it or comparing or keeping
its address is not constant, [expr.const.const]/5's note). Pointer arithmetic out of the array object, indirection
through the null pointer value or past the end, `E1.*E2` with the null member pointer value and the difference of
pointers into different arrays are `undefined`; the read of an object through a pointer, a reference or `.*` is
`read` when the object is not usable in constant expressions.

[I] Still `unknown` (not in the reference yet, never ill-formed): (lifted by S54, section 9.2's S54 [D]: constant
evaluation records the evaluation; pointers into string literal objects of different element types still stop) comparisons of two pointers into string literal
objects, which are potentially non-unique objects ([expr.const.core]/2's bullet on them needs the evaluations their
values come from, which constant evaluation does not track; `p == p` included), and of pointers to `type_info`
objects (whether `typeid(T)` gives one object is the implementation's, component 12); a value that points to or past an object with
automatic storage duration, which is not kept: whether it is constexpr-representable ([expr.const.init]/3) depends
on the point of the use (a local class's member function is another function parameter scope), so a variable holding
one stays in `Env.unread` and its uses in constant expressions stop (Clang and GCC reject such variables anyway,
catalogue `constexpr-automatic-reference`). Narrowed by S53 (the S53 [D] below): within an evaluation of the machine's
constant mode a pointer into a string literal object is associated with the evaluation of its string-literal, so `p == p`
there is determinate and two evaluations are [expr.const.core]/2's bullet; a pointer to an outside object with automatic
storage duration is represented within the evaluation and judged at the boundary by `constInitCx` as `&x` is. Without a
call (the pure evaluators) this [I] was unchanged until S54: `static_assert(p == p)` for a constexpr `p` into a string
literal object stopped; since S54 it holds.

**[D]** (S46) Conversions between pointers to base and derived classes are constant ([conv.ptr]/3,
[expr.static.cast]/10, /2): `constPtr` of `TExpr.upcast cls n p` gives the null pointer value for the null pointer
value, and for a pointer to an object of class `cls` (`CPtr.target`, the type of the root's object known) the pointer
to its base class subobject at the path of base-specifiers `n` (`Consts.upcast`, `upcastPath`): each step appended,
a step through a virtual base class going to that virtual base class subobject of the most derived object containing
it (`Layouts.canon`), as the machine's `stepTo` steps, so constant evaluation gives the machine's path for path;
`constPath` of `TExpr.base` through a virtual base class the same (before, none). `TExpr.downcast` and
`TExpr.downcastRef` give the null pointer value for the null pointer value, and for a pointer to the base class
subobject at `n` of an object of class `cls` (the path ends with `n`) the pointer to that object (`Consts.downcast`, the
machine's test), so `*static_cast<D*>(p)`, `static_cast<const D&>(rb)` and the reference downcast of an extended
temporary (`reachedExtends` enters it since S44) are constant. A pointer past the end of an object, or to an object
of another class, converted to a base class, and a downcast of a pointer that does not point to such a base class
subobject, are undefined ([conv.ptr]/3 gives a result only for a pointer to an object of the derived class,
[defns.undefined]; [expr.static.cast]/10, /2): `NotConstant.upcast`, `NotConstant.downcast`, whose messages name the
rules, so a constexpr variable so initialized is ill-formed (GCC accepts them: catalogue
`constexpr-base-conversion-past-the-end`, `constexpr-downcast-wrong-object`) and a variable with static storage
duration is dynamically initialized. **[I]** (S46) A conversion to a virtual base class is a core constant expression
for an object constant evaluation designates: [expr.const.core]/2 lists no conversion to a base class (only virtual
calls, `dynamic_cast` and `typeid` need the dynamic type), and an object whose lifetime did not begin within the
evaluation is treated as within its lifetime throughout it (/9), so [conv.ptr]/3's condition holds; its most derived
object is the root's object or the member or element of it the path names, which constant evaluation knows (Clang and
GCC accept `constexpr A* p = &d;`; GCC rejects the conversion of a constexpr pointer to a base class subobject,
catalogue `constexpr-virtual-base-conversion-through-subobject`). A reference not usable in constant expressions is
`unknownRef` as before (/9's unspecified object), so its dynamic type never matters. Comparisons of converted pointers
are S41's (`cmpPtr` by byte offsets in one complete object): `&d == static_cast<B*>(&d)` after the conversion to the
composite pointer type, `static_cast<B*>(&d) != static_cast<B*>(&e)` (`constexpr-pointer-base-assert.cpp`).
`constInit` is unchanged: it accepts every pointer value `constPtr` finds that `staticPtr` accepts, so `B* p = &d;`,
`const B& r = d;`, `B* S::p = &S::s;`, `B* q = static_cast<B*>(&d) + 0;`, `A* p = &d;` for a virtual base class `A`,
`int* q = &d.a;` for a member of one, and a downcast of an address of a static object are constant initialization
([basic.start.static]/2; before S46 dynamic, MODEL 14's [I] of S21), and constexpr pointers and usable references of
these forms keep their values in `Consts`. `dynamic_cast` is not evaluated (MODEL 14). `Formal/BaseConst.lean`.
S46 is monotone (proved in S48, `Formal/ConstMono.lean`): `mono_all`, wherever S45's `constEval`, `constPtr`,
`constMemPtr` or `constPath` (copied from `5deac27` as `S45.*`) gives a value, today's gives the same, by their mutual
functional induction with the hypothesis `old = some v → new = some v`; `constAddr_static`, a glvalue `constAddr`
accepts designates by today's `constPath` an object with static storage duration, so where today's `constPtr` finds
an address S45's did not, `staticPtr` holds; and `constInit_mono`, `S45.constInit fuel e = true → constInit fuel e =
true`. It is stated for today's evaluators, so S48's additions keep it.

**[D]** (S48) Temporaries of class type created within a constant evaluation. The temporary materialization conversion
of a class prvalue that no reference extends (`TExpr.temp (.classT c) v`, a const object or not: `constObj`; [conv.rval],
[class.temporary]/1, /2's note: member access and `.*` on a class prvalue, [expr.ref]/2, [expr.mptr.oper], a cast to a
reference type, a discarded-value expression) creates an object whose lifetime begins within the evaluation
([expr.const.core]/2) and ends as the last step of the full-expression ([class.temporary]/4). `constPath` gives it a root
of its own, `CRoot.temp ty vals` (C++ `RootK::Temp`, the TK::Temp node, whose values are computed again when read):
its type and the values of its scalars by their paths, last write first, as `Consts.vals` keeps a constant object's, so
`constRead` is `constCell` on them (a union's active member the one written last; a non-active member `inactive`,
[expr.const.core]/2, by `cellWhy`). The values are those its prvalue's initialization gives (`tempVals`, `tempValsL`,
in the evaluators' mutual block, structural on the tree): aggregate initialization with brace elision, designators,
aggregate base classes and constant default member initializers (`build`, `inThis`), value-initialization (`zero`
first, [dcl.init.general]/8), a copy of a constant object or of another such temporary by a trivial copy constructor
(`load (classT _)`, `Consts.copyOf`), the operand a constant condition selects of a prvalue conditional ([expr.cond]/7)
and a comma's right operand ([expr.comma]/1); a user-provided constructor gives none, and `whyNot` finds `call` as
before. So `S{3}.v`, `S{}.w`, `N{{1, 2}, 3}.m.b`, `D{{4}, 2}.u`, `U{.b = 5}.b`, `(c ? S{1} : S{2}).v`, `(S{1}, S{2}).v`,
`S{1, 6}.*pm`, `A{{1, 2}}.a[1]`, `S(s).v` for a constexpr `s`, `(&static_cast<const S&>(S{1, 2}))->w` and a discarded
`(S{1}, 4)` are constant. Every caller that requires a constant expression reads them: static_assert, constexpr
variables and the const integer variables usable in constant expressions, enumerators ([dcl.enum]/5), bit-field widths
([class.bit]/1), case labels ([stmt.label]/2), the constant sources that do not narrow ([dcl.init.list]/7), static data
members' in-class initializers, constant initialization ([basic.start.static]/2: `int x = S{5}.v;` at namespace scope,
before S48 dynamic) and folded block statics; a constexpr variable copied from one (`constexpr M m = N{{1, 2}, 3}.m;`,
`constInitCx`, `constVals` through `Consts.copyOf`). Not constant, by `whyNot`: a temporary whose destruction invokes a
non-constexpr function, a user-provided destructor or the destructor of a base class or a non-variant member with one
([class.dtor]/9: "A defaulted destructor is a constexpr destructor", /13; `Consts.userDtors`, kept with the complete
classes across `Env.after`), `NotConstant.call` after its initialization's own rule ([intro.execution]/5's example: the
full-expression includes the destruction of temporaries; Clang and GCC reject `constexpr int x = T{5}.v;` for `struct T
{ int v; ~T() {} };` and initialize `int x = T{5}.v;` dynamically); a read of a non-active member; undefined operations
(a subscript out of bounds). Where a constant expression is required and the expression has a class temporary whose
evaluation the subset cannot decide (`whyNot` gives `unknown`), `Env.constStop` stops instead of calling the program
ill-formed (enumerators, bit-field widths, case labels, narrowing, static data members, and `Env.classify` for a
variable left to dynamic initialization). Bugs of earlier steps found and fixed, in both tools, present since class
prvalues' member access and these contexts were in the subset (before S1): `enum E { a = S{5}.v };`, `struct Q { int b
: S{3}.w; };` and `case S{1}.w:` were called ill-formed, `char c{S{1}.w};` was called narrowing, and `int x = S{5}.v;`
at namespace scope was dynamic initialization (a `y = f()` defined before it read 0; Clang and GCC read 5);
`static_assert(S{3}.v == 3)` stopped (S41's case); and, since S40, a copy by a trivial copy constructor of a constexpr
object (`M m = cm;` at namespace scope) was dynamic initialization: `constInit` now accepts a copy of a constant object
or of such a temporary (`load (classT _)` through `Consts.copyOf`; [class.copy.ctor]/12, /13: "The implicitly-defined
constructor is constexpr", /15), so `M m = cm;` and `M n = N{{3, 4}, 5}.m;` are constant initialization
(`constexpr-class-copy-order.cpp`). `Formal/ClassTemp.lean`.

**[I]** (S48) Identity ([intro.object]/9): a temporary created within the evaluation is never one object with another
root, and two such roots are two objects whatever their values (`cmpPtr`: `a.root != b.root || a.root.isTemp`; `CPtr.diff`
not constant; C++ `sameRoot` false for `RootK::Temp`). The subset has no way to form two pointers into one such
temporary within one evaluation (no function is constexpr, and no variable keeps a pointer to one), so every two
pointers into such roots that one comparison meets come from two materializations (still so after S51: no call of a
constexpr function is evaluated; DESIGN.md component 7's constant mode of the machine gives each materialization an
allocation of its own); Clang and GCC agree
(`&static_cast<const S&>(S{1}) != &static_cast<const S&>(S{1})`, `constexpr-class-temporary-identity.cpp`). Constexpr
functions would need an identity per materialization (a counter threaded through the evaluation).

**[I]** (S48, rewritten by S49) A temporary's scalar that is a pointer into another temporary created within the
evaluation is not represented (`CScalar`: integers, member pointer values and, since S49, pointer values whose root is
a `CBase`, a root that is not such a temporary; the roots are not mutually defined with `CVal`, whose equality Lean does
not derive for mutual nested types): its temporary has no root and its constant evaluation stops, naming the case
(`NotConstant.tempPtr`, which `Env.constStop`, static_assert, constexpr variables and potentially-constant variables and
references treat as `unknown`; `later-constexpr-class-temporary-pointer-into-temporary.cpp`, `S{&static_cast<const
T&>(T{1}).v}`, which Clang and GCC accept). Without the constant evaluation of calls of constexpr functions (S51 declares
them, evaluates none) no other form the subset can write gives one.
Before S49 every pointer scalar stopped (`constexpr-class-temporary-pointer-member.cpp`, `S{&g}.p == &g`), and so did a
bit-field of a temporary (now read, below). Lifted by S53: where `whyNot` names `tempPtr` the machine's constant mode
evaluates the expression (`NotConstant.machine`), which represents temporaries as it represents every object
(`constexpr-class-temporary-pointer-into-temporary.cpp`); `CScalar` keeps its representation for the pure evaluators.

**[D]** (S49) Bit-fields in constant evaluation. A constant object's or a temporary's scalars are kept by their paths
(`Consts.vals`, `CRoot.temp`), a bit-field's at the path of its member ([class.bit]/1: a bit-field is a non-static data
member; an unnamed one, of width zero or not, is not a member and no initializer writes it, /2). Its value is the
value its store gives it: `bitValue`, the [I] of MODEL 14 ([class.bit]/4, [expr.assign]/4, [dcl.init.general]/15.9),
moved from `Machine.lean` to `Types.lean` (C++ `Layouts::bitValue`) so that the machine's stores and constant
evaluation share one definition (`Formal/BitConst.lean`'s `bitValue_moved`). Constant evaluation keeps an object's
values only through `bitVals` (the write to a path whose last step is a bit-field, `Layouts.bitFieldAt`, reduced at its
width and type): `Env.storeConst` (constexpr variables, potentially-constant references and the temporaries they
extend), `constPath` of a class temporary (C++ `tempRootVals` where its values are read), and `Env.foldInit` (the
literals of folded block statics); a copy (`Consts.copyOf`) copies the values held, which are already reduced.
`constCell` and `cellWhy` read a bit-field as any other member (before, none and `unknown`); the tree already applies
[conv.prom]/5's promotion to the value read (`intConv`) and [dcl.init.list]/7.4's bit-field rule (`narrowing`).
Clang 21 and GCC 16 compute the same values in their constant evaluators: `constexpr S s{1, 9, true, y, 4};` with
`unsigned b : 3; bool f : 1; E e : 2; int s : 3;` and `enum E : unsigned char { x = 1, y = 6 };` gives `s.b == 1`,
`s.f`, `s.e == 2`, `s.s == -4`; an enumeration without a fixed underlying type in a bit-field narrower than its values
(`enum E { e0 = 0, e5 = 5, e6 = 6 }; E e : 2` from `e5`) gives 1; and an enumeration whose values all fit the width
compares equal ([class.bit]/4: `enum E2 { e0, e1, e2, e3 }; E2 g : 2` from `e3` reads `e3`, the underlying type being
unsigned, [dcl.enum]/8). `Formal/BitConst.lean` proves that `bitValue` keeps every value /4 requires to compare equal
(`bitValue_unsigned`, `bitValue_signed`, `bitValue_bool`) and that reads of paths S48 read are unchanged
(`constCell_old`). Every caller sees them: static_assert, constexpr variables, const integer variables usable in
constant expressions, enumerators ([dcl.enum]/5), case labels ([stmt.label]/2), bit-field widths ([class.bit]/1), the
constant sources that do not narrow ([dcl.init.list]/7.4: `signed char d{s.i};` for a 20-bit `int i` holding 100),
static data members' in-class initializers, constant initialization ([basic.start.static]/2) and folded block statics;
in a union as the active member, in a base class of an aggregate, in array elements and in class temporaries
(`S{1, 5}.b`). `constInit` needed no new case: it asks only whether each write is a constant expression. Bugs of
earlier steps found and fixed, in both tools: since S40, `enum E { a = s.b };`, `case s.b:` and `struct Q { int w :
s.b; };` for `constexpr S s{1, 5};` were called ill-formed, `signed char d{s.i};` was called narrowing, `int z = s.b;`
at namespace scope was dynamic initialization (a `y = f()` defined before it read 0; Clang and GCC read 5), and
`static_assert(s.b == 5)`, `const int x = s.b;` read in a constant expression, and constexpr copies stopped; since S48,
`static_assert(S{1, 5}.b == 5)` stopped (`constexpr-bit-field-*.cpp`, `constexpr-class-temporary-bit-field-member.cpp`).
GCC rejects a union whose first or designated member is a bit-field list-initialized from a constant that fits the
bit-field's type but not its width, calling it narrowing (catalogue `union-bit-field-narrowing`).

**[D]** (S49) Class prvalue conditionals and commas as constant initializers. A prvalue of the object's class initializes
the object itself ([dcl.init.general]/15.6.1), through a conditional's operand the condition selects ([expr.cond]/7) or
a comma's right operand ([expr.comma]/1), so the initializer `c ? S{1} : S{2}` (`TExpr.cond false`) or `(S{1}, S{2})`
(`TExpr.comma` whose left operand is the discarded temporary of `S{1}`, `TExpr.temp`) of a variable, of an aggregate's
member or of a default member initializer is no copy: its values are those `tempVals` gives, as for a class temporary
(S48). `constInit` accepts it where `tempVals` is some and every pointer value is constexpr-representable at namespace
scope (`staticPtr`), `constInitCx` also with addresses of objects with automatic storage duration for an automatic
variable, `constVals` gives those values at the variable's or subobject's path, and `tempValsL` does the same within a
temporary (`T{c ? S{3} : S{4}, 2}`, `D{}` with `S s = true ? S{1} : S{2};`, and a default member initializer copying a
constexpr object). Not constant, by `whyNot`: a condition that is not constant (`read` for a variable not usable in
constant expressions), a selected operand's own rule (`call` for a user-provided constructor, or a temporary in it whose
class has a user-provided destructor), and a discarded left operand whose temporary's destruction invokes a
non-constexpr function (`call`, [class.temporary]/4, [expr.const.core]/2: `S s = (T{1}, S{2});` with `~T() {}` is
dynamic initialization, a constexpr one ill-formed; Clang and GCC agree). Constant destruction is unchanged. Before S49
the conditional (in the subset since the first commit, `38fa021`) was dynamic initialization: `constInit` did not look
through it, and `Env.constStop` found no class temporary in it; the comma was dynamic until S48 and stopped since,
`Env.constStop` finding the discarded temporary and `whyNot` no rule. Bugs fixed, in both tools: `S s = true ? S{1} :
S{2};`, `S t = false ? S{3} : S{4};`, `T u = { true ? S{3} : S{4}, 2 };` and `struct T { S s = true ? S{1} : S{2}; };
T t;` at namespace scope were dynamic initialization (a `y = f()` defined before them read 0; Clang and GCC read the
values), and `S t = (S{3}, S{4});`, `constexpr S s = (S{1}, S{2});` and `constexpr S s = c ? S{1} : S{2};` stopped.
`Formal/BitConst.lean`'s `constInit_cond` and `constInit_comma`.

**[I]** (S48) A result that points into such a temporary after the full-expression ended (`constexpr const int* p =
&static_cast<const S&>(S{1}).v;`, `const int* p = ...` at namespace scope): its lifetime ended ([class.temporary]/4), and
whether the pointer value is then invalid ([basic.compound]/3, /6: a pointer is valid in the context of an evaluation
only before the end of the duration of the region of storage of its object; not a constant expression by
[expr.const.const]/4) or points to an object that is not constexpr-referenceable ([expr.const.init]/2, /3) depends on the
temporary's storage duration, which the draft does not specify ([basic.stc.general]/2 associates static, thread and
automatic storage duration with temporaries without saying which; CWG1634). `NotConstant.tempResult` and
`Env.constStop` stop, naming the case; `constInit` never accepts it (`CRoot.static` is false for such a root, so
`staticPtr` fails, `Formal/ClassTemp.lean`'s `constInit_addr_temp`), and no value pointing into one is kept. Clang and GCC
reject the constexpr variable and initialize the other dynamically (`later-constexpr-class-temporary-dangling-order.cpp`).

Potentially-constant references ([expr.const.init]/6: "it has reference ... type"): a reference declared with an
initializer is classified as a constexpr variable's initialization is (`Env.potentialRef` with `constexprVerdict`):
constant-initialized, then usable in constant expressions (/7) with its value kept; not where a rule makes the
initialization not constant (`Env.potential` false, its uses `unknownRef`); `unknown` otherwise, its uses stopping.
A reference usable in constant expressions is not odr-used ([basic.def.odr]/5: "x is a reference that is usable in
constant expressions"), through `TExpr.odrUses`' `usable`, which reads `Env.consts`.

Constant initialization ([basic.start.static]/2): `constInit` accepts every pointer value `constPtr` finds that is
null or points to or past an object with static storage duration (constexpr-representable at namespace scope,
[expr.const.init]/3, /4), so reads of constexpr pointers and of references usable in constant expressions, pointer
arithmetic and `&*p` initialize variables with static storage duration by constant initialization; where constant
evaluation does not know the type of the root's object it keeps S40's syntactic test. A block variable with static
storage duration whose constant initializer reads an automatic variable gets its values as expressions
(`Env.litOfVal`: a pointer as the address of the subobject or the subscript's pointer, none for a pointer into a
string literal object, whose evaluation again could give another object). **[D]** (S47) The subobject's glvalue
(`glvAt`) follows its canonical path: members and non-virtual bases by `TExpr.member`, and the index of a virtual base
class after a most derived object's members (`Layouts.canon`) by `TExpr.base` along base-specifiers to it, the last
through the place of the virtual base class among a class's bases (`vbaseSteps`, `baseChain`), which `constPath`
(S46) and the machine take to that subobject; before S47 such a pointer had no expression and the declaration stopped
(`constexpr-block-static-virtual-base-pointer.cpp`: a most derived object, a member, an array element, a virtual base
of a virtual base). `Formal/FoldVirtual.lean`: `glvAt_old` (where S46's `glvAt` gave an expression the new one gives
the same).

**[D]** (S41) A static_assert-declaration ([dcl.pre]/13): its constant-expression, contextually converted to `bool`
([conv.general]/4, `toBool`; narrowing allowed, /14's example), is classified as a constexpr initializer is
(`staticAssertVerdict`): a value (`constEval`), the declaration failing and the program ill-formed if it is false,
the diagnostic with the text of the static_assert-message (/14); ill-formed with the rule where `whyNot` names one;
not in the reference yet where it is `unknown`. `staticAssertVerdict_ok` and `staticAssertVerdict_error`
(`Formal/ConstValue.lean`) prove that a condition `constEval` finds nonzero is never ill-formed. [I] The expression is
manifestly constant-evaluated ([expr.const.defns]) and is not evaluated at run time; nothing of it is kept, so the
variables it names are not counted as odr-used: where that matters ([basic.def.odr]/12, a static data member named
only in a static_assert-declaration and never defined) no diagnostic is required. The [I]s of section 14 that rest
on "no function is constexpr in the subset" still hold: S41 adds constant values and static_assert-declarations, no
constexpr function or constructor.

**[D]** (S50) `dynamic_cast` and polymorphic `typeid` in constant evaluation. `constPtr` evaluates `TExpr.dynCast`,
`TExpr.dynCastRef` (on the operand's address; `deref` of it is the glvalue) and `TExpr.typeidDyn` (on the glvalue's
address, or with /3's `*e` form on the pointer `e`), where the dynamic type of the object pointed to is known
(`Consts.dynKnown`, the [I] below): `Consts.dynObj` finds the object as the machine's record does, its root's type,
the path of the most derived object containing it (`Layouts.latticeRoot`, moved from the machine to `Types.lean` with
`baseStepAt`, `Formal/DynConst.lean`'s `latticeRoot_moved`; [intro.object]/6) and the canonical path of the subobject in
it, and checks that the object is of the operand's class ([expr.dynamic.cast]/7, [expr.typeid]/4; undefined otherwise,
and for a pointer to no object). `Consts.dynCastPtr` is the machine's `dynCastPtr` without the records: the null
pointer value to the null pointer value (/6), the most derived object for cv void (/8), else S22's `DynCast.cast` on the
table of the most derived object's class (/9), the result formed through it (`Layouts.canon`), or the null pointer value
(/10). The tables are `Consts.dyn`, one per polymorphic class written at its closing brace by `Env.dynClassOf`, the
function `Elab.finish` writes `Program.dynClasses` with (C++: `dynTable` already wrote `Program::dynClasses` at the
closing brace; `dynClassOf_cls`, `dynTable_added`). `Consts.dynCastRefPtr` makes a failed check not constant (below);
`Consts.typeidPtr` gives the `type_info` object of the most derived object's class (`CRoot.typeInfo`, the object the
machine's `typeInfoLoc` gives: `Program.typeInfos` has one for every polymorphic class when a polymorphic `typeid` is in
the program, and a folded block static's `.typeInfo` is in it too). `constInit` is unchanged: it accepts what
`constPtr` finds, a `type_info` object having static storage duration. A folded block static writes a `type_info`
object's address as `&typeid(T)` (`Env.litOfVal`, C++ `litOfVal`). Not constant, by `whyNot` (C++ `whyNot`), with the
rule: [expr.dynamic.cast]/10's throw of a failed cast to a reference type, "a construction of an exception object,
unless the exception object ... [is] destroyed within the evaluation of E" ([expr.const.core]/2: `badCast`; a constant
evaluation of the subset has no handler), or, where the implementation's `std::bad_cast` is not defined before it
(`Consts.badCast`; the `<typeinfo>` not included, the library's unit of S33 translated after the program), "a
dynamic_cast ... expression ... that would throw an exception where no definition of the exception type is reachable"
(`badCastUnreachable`); [expr.typeid]/3's throw of `std::bad_typeid` for `typeid(*p)` of the null pointer value, the
exception bullet (`badTypeid`: [expr.typeid]/8 requires `<typeinfo>`, which defines it, before any typeid); and /2's
bullet "a dynamic_cast or typeid expression on a glvalue that refers to an object whose dynamic type is
constexpr-unknown" where the glvalue is designated by an id-expression naming a variable not usable in constant
expressions, with member, base class and constant subscript steps (`constPathVar`; `dynUnknown`: `dynamic_cast<D&>(
static_cast<B&>(d))`, `typeid(d)` for `D d;`, `ill-constexpr-dyncast-unusable.cpp`). Each makes a constexpr variable or
a static_assert-declaration ill-formed; a reference not usable in constant expressions is `unknownRef`, as before
(`static_assert(typeid(br) == typeid(B))` for a reference parameter `br`, /9's `typeid(trident)`). [type.info]'s
`operator==` is constexpr: `TExpr.opCall` of the implementation's `type_info::operator==` (`Consts.typeInfoEq`, its
`FunId` once `std::type_info` is complete; `!=` is `!(x == y)`, [over.match.oper]/10) on two glvalues designating
`type_info` objects compares the types they describe (`typeInfoSame`: `typeidTy` normalized them; never their
addresses, one object per type being a policy entry of component 12), and `Env.callsImpl` (C++ `callsImpl`) no longer
stops on it; every other function of the library still stops. `cmpPtr` keeps `unknown` for `type_info` addresses
(`&typeid(d) == &typeid(D)`, which Clang and GCC accept). Before S50 none of these was evaluated (MODEL 14's S22 and S34
[I]s). Bugs of earlier steps found and fixed, in both tools: since S22, `const void* v = dynamic_cast<const
void*>(pb);`, `const D* q = dynamic_cast<const D*>(pb);` and a cross-cast at namespace scope for `constexpr const B* pb
= &d;` were dynamic initialization (a `y = f()` defined before them read null; Clang and GCC read the results,
`constexpr-dyncast-order.cpp`), and since S33 `const D& rd = dynamic_cast<const D&>(*pb);` was too, so that `y = f()`
reading `&rd` was undefined behaviour ([expr.unary.op]/1; `constexpr-dyncast-ref-order.cpp`, exit 3 in Clang and GCC);
since S34, `const std::type_info& r = typeid(*pb);` and `const std::type_info* p = &typeid(d);` for a constexpr `d` were
dynamic initialization, `bool b = typeid(*pb) == typeid(D);` and every `==`/`!=` on `type_info` in a constant
expression (static_assert, enumerators, case labels) stopped, and `constexpr const std::type_info& r = typeid(*pb);`
stopped (`constexpr-typeid-*.cpp`); constexpr variables and static_assert-declarations with these casts and typeids
stopped (`later-dyncast-constexpr.cpp`, now `dyncast-constexpr-object.cpp`), the ill-formed ones too. And, found by
the probes of this step, in both tools: since S41 and S46, a constexpr pointer at block scope to an automatic object of
the same function formed by pointer arithmetic (`constexpr const int* p = a + 1;`) or by a conversion to a base class
(`constexpr const P* p = &lq;`) was called ill-formed (undefined, and the conversion's message): `constInitCx` accepted
only `&x` forms for automatic storage duration and `whyNot` then named the node's rule; it accepts every pointer value
`constPtr` finds that does not point into a temporary created within the evaluation now ([expr.const.init]/2, /3;
`Formal/DynConst.lean`'s `constInitCx_ptr`; catalogue `constexpr-automatic-reference`, probes 5 to 7, Clang and GCC
rejecting these as they reject probe 2).

**[I]** (S50) Which dynamic types constant evaluation knows (`Consts.dynKnown`): those of a temporary created within the
evaluation (`CRoot.temp`, [expr.const.core]/2) and of an object usable in constant expressions whose values constant
evaluation represents (`Consts.vals`: a constexpr variable, a temporary of a const-qualified type that a reference
usable in constant expressions extends, [expr.const.init]/8, not one in `Consts.unusable`), with their subobjects. The
subset has no constexpr constructor or destructor that is user-provided, so no object is under construction or
destruction within a constant evaluation and the class of such a most derived object is its dynamic type
([defns.dynamic.type]); a variable is in `Consts.vals` only after its initialization, so one used in its own
initializer is not known (it is not yet usable, [expr.const.init]/7). The machine agrees: S46's constant phase runs the
constant initializations in their order without the checks of construction states and records, and each constexpr
variable's initialization records its dynamic type (`setDynamic`) before a later constant initialization reads it, so
the machine's run-time `dynamic_cast` and `typeid` in a constant initialization give what constant evaluation gave
(every new program runs alike in both). Every other object's dynamic type is constexpr-unknown ([expr.const.core]/9),
however it is designated: [I] /9 makes the dynamic type of "such an object" (one an id-expression refers to)
constexpr-unknown when it is not usable in constant expressions, and says nothing of an object not usable reached
through a pointer value or a reference usable in constant expressions (`constexpr B* pb = &d;`, `constexpr B& rb =
d;`, `B& rb = d;` constant-initialized, for `D d;`); and /2's bullet names "a dynamic_cast ... on a glvalue", not a
pointer operand (`dynamic_cast<void*>(&d)`). The subset reads both as constexpr-unknown (`NotConstant.dynUnknownVia`, a
candidate Core issue for each): not a core constant expression, so a variable with static storage duration so
initialized is initialized dynamically, as before S50 (`constexpr-dyncast-dynamic-order.cpp`,
`constexpr-typeid-dynamic-order.cpp`), and a constexpr variable, a static_assert-declaration or an expression where a
constant expression is required (`Env.constStop` with `required`, not `Env.classify`) stops, naming the case, never
ill-formed; a reference so initialized is potentially usable, its uses stopping (`Env.potentialRef`, as `unknown`).
Probed with Clang 21 and GCC 16: `dynamic_cast<D*>(pb)` and `dynamic_cast<void*>(pb)` for a constexpr `pb` to a static
`D d;` are rejected by both; `dynamic_cast<void*>(&d)` in a constexpr variable is rejected by Clang and accepted by GCC,
which also initializes `void* v = dynamic_cast<void*>(&d);` statically (catalogue
`constexpr-dynamic-cast-pointer-static-object`, rewritten: GCC has it, Clang not; `dynamic-cast-pointer-static-object-order`,
GCC); `typeid(rb)` and `typeid(*pb)` through a usable reference or pointer to `d` are accepted by Clang and rejected
by GCC (catalogue `typeid-unknown-object-through-usable-reference`, Clang). **[D]** For a glvalue an id-expression
designates the draft is plain (/2, /9: `typeid(d)`, `dynamic_cast<D&>(static_cast<B&>(d))` are not constant
expressions, `dynUnknown` above), but /9's example says `typeid(dc)` for an `extern Swim dc;` is "OK, can only be
typeid(Swim)", against the definition: a candidate Core issue; the subset follows the normative text. Clang and GCC
follow the example: they accept `constexpr const std::type_info& r = typeid(d);` and `static_assert(typeid(h.d) ==
typeid(D));` for variables not usable in constant expressions and initialize `const std::type_info* p = &typeid(d);`
statically (catalogue `typeid-constexpr-unknown-variable`, Clang and GCC, 3 probes), and Clang also accepts
`typeid(static_cast<B&>(d))` (`typeid-constexpr-unknown-variable-converted`, Clang), while both reject
`dynamic_cast<D&>(static_cast<B&>(d))`. Literal classes with a virtual base class (Clang rejects them, catalogue
`constexpr-virtual-base`, probes 3 and 4: [expr.dynamic.cast]/10's example as constant expressions) and every form of
[expr.dynamic.cast]/9 (downcasts, cross-casts, the null result for a cast from a private or ambiguous base class
subobject or to an ambiguous base, member subobjects and array elements as most derived objects, temporaries) agree
with the draft in both compilers.

**[D]** (S51) Constexpr functions in constant evaluation, without evaluating a body. Functions, member functions,
constructors, destructors and assignment operators are declared `constexpr` (`FunSig.constexpr`, `MethodInfo.constexpr`,
`CtorInfo.constexpr`, `AssignInfo.constexpr`, `ClassInfo.dtorConstexpr`; C++ `isConstexpr`, `dtorConstexpr`; section 14,
S51), and `whyNot` takes, for the invocation of a function, what `Env.callWhy f virt` says of it (C++ `callWhy`):

- `call`, "an invocation of a non-constexpr function": a function the program declares (`Env.userFn`) none of whose
  possible targets is constexpr (S50's rule, now only for these; `Formal/ConstexprFn.lean`'s `callWhy_not_constexpr`,
  `callWhy_none`: in a program without constexpr functions `callWhy` is that rule, so every earlier verdict stands);
- `undefinedConstexpr`, "an invocation of an undefined constexpr function": a constexpr function, by a call that is not
  virtual, no definition of which has ended before the point (`Env.defined`; `callWhy_undefined`); ill-formed with the
  rule in the message wherever a constant expression is required (static_assert, constexpr variables, and through
  `Env.constStop` enumerators, bit-field widths, case labels, narrowing and static data members' in-class initializers),
  and a variable's initialization is then dynamic (`constexpr-fn-undefined-dynamic-order.cpp`, which Clang and GCC run
  alike);
- `constexprCall`, the invocation of a defined constexpr function: its constant evaluation, which [dcl.constexpr]/4 makes
  that of an equivalent non-constexpr function, was not in the reference in S51 (`NotConstant.stops`); since S52 it is
  the machine's constant mode's (the S52 [D] below), and what follows describes S51. Where a constant expression is required it stops ("the constant
  evaluation of a call of a constexpr function is not in the reference yet"), and so does a variable with static storage
  duration whose initializer has one (`Env.classify` through `Env.constStop`: the draft may make it constant
  initialization, `later-constexpr-fn-namespace-init.cpp`, where Clang and GCC return 5), a constexpr variable or
  reference, a static_assert; a potentially-constant variable is usable with its reads in constant expressions stopping
  (`Env.unread`, `Env.potentialRef`); everywhere else the call runs at run time as before.

The same for user-provided constructors and destructors (the constructor's invocation is `TExpr.ctor`'s or
`TExpr.inherit`'s; the destruction of a temporary created within the evaluation invokes those of `Consts.cxDtors`, the
classes whose destruction invokes user-provided constexpr destructors and no non-constexpr one, `Env.dtorConstexprFns`;
`Consts.userDtors` keeps the others, a user-provided destructor counting there only when not declared `constexpr`), and
`constPath` gives no root to a temporary of a class of `Consts.cxDtors`. A constexpr variable whose destruction invokes a
user-provided constexpr destructor stops after its initialization ([dcl.constexpr]/6's constant destruction,
`later-constexpr-fn-constant-destruction.cpp`). Every earlier outcome is unchanged: the snapshot of both tools on every
earlier program and probe differs only where a constexpr function stopped before.

**[I]** (S51) "Undefined" ([expr.const.core]/2) is read at the point where the expression is evaluated, in one
translation unit: a constexpr function is defined from the end of its definition, a member function defined in its
class from the class's closing brace, where its body is analyzed. [dcl.constexpr]/1's example is the reading's check:
"`constexpr pixel small(2); // error: square not defined, so small(2) not constant`" and, after `square`'s definition,
"`constexpr pixel large(4); // OK, square defined`"; the subset meets the rule on the call it evaluates first (here
`pixel::pixel`'s, whose body calling `square` is not evaluated, so both stop), so the tests call the undefined function
directly (`ill-constexpr-fn-undefined-static-assert.cpp`, `-variable`, `-enumerator`, `-case-label`, `-member`,
`-destructor`). In its own body a constexpr function is undefined (`ill-constexpr-fn-undefined-own-body.cpp`), and so is
a member function defined in its class within the class, a static data member's initializer there among others
(`ill-constexpr-fn-undefined-in-class.cpp`); Clang 21 and GCC 16 agree on every one ("undefined function 'f' cannot be
used in a constant expression", "'constexpr int f()' used before its definition", "called in a constant expression
before its definition is complete").

**[I]** (S51) A virtual call's target is the final overrider for the dynamic type, which only an evaluation knows: a
virtual call is `constexprCall` if the virtual function or any of its final overriders in the complete classes
(`Env.overriders`, the tables `ClassInfo.virtuals`) is constexpr, `call` only if none is (the simpler of the two
readings, chosen: a constexpr target is never ruled out without evaluating; [expr.const.core]/2's virtual-function bullet
needs the evaluation too). Overriding is unaffected: a constexpr virtual function may be overridden by a non-constexpr
one and the reverse ([class.virtual] asks nothing of it; `constexpr-fn-virtual.cpp`).

**[I]** (S51, rewritten by S52) Where the first operand `whyNot` meets that is not constant is a call of a defined
constexpr function, S51 stopped. Since S52 the whole expression is evaluated by the machine's constant mode in lexical
order ([intro.execution]/16), so the rule named is the one its evaluation meets first: `f() + g()` with `g` not constexpr
is ill-formed by "an invocation of a non-constexpr function" after `f()`'s evaluation (or by the first rule `f`'s body
meets). Where the first operand `whyNot` meets is not constant for another rule (`n + f()` with `n` not usable), that
rule is named without evaluating the call: the operand is evaluated in every order, so the expression is not constant
whatever the call gives. No expression is called ill-formed for a rule its evaluation does not reach.

[dcl.constexpr]/3: a constexpr function is constexpr-suitable unless it is a coroutine, which the subset cannot write
(no coroutine keyword is parsed), so there is nothing to check. /5: the specifier is not part of the function's type, so
`Fun.same` and the table of functions are unchanged and `int bar(int, int) {}` after `constexpr int bar(int, int) {}` is
a redefinition ([basic.def.odr]/2, "redefinition of 'bar'", as the example's comment and GCC 16 say; Clang 21 names /1,
"non-constexpr declaration of 'bar' follows constexpr declaration"; `ill-constexpr-fn-redefinition.cpp`). A body that is
not a constant expression (`constexpr int f() { return h(); }` with `h` not constexpr, in a static_assert) stopped in
S51; since S52 it is ill-formed, as Clang and GCC diagnose it at the call (`ill-constexpr-fn-body-non-constexpr-call.cpp`).

**[D]** (S52) The constant evaluation of calls of constexpr functions, slice 1: the machine's constant mode (DESIGN.md
component 7) on bodies over scalars.
- Entry. `Eval.constEvalCall q e` (`Cxx/Eval/Const.lean`; C++ `lang::constEvalCall` in `machine.cpp`, declared in
  `lang.h`) evaluates `e` as a core constant expression and gives `Except NotConstant CVal`. Semantic analysis reaches it
  through `Env.constHook` (a field whose type is `ConstQuery → TExpr → Except NotConstant CVal`, `Elab.ConstQuery`
  mentioning no `Env`), which `translateWithLog` sets; its default answers `constexprCall`, S51's stop
  (`constCall_default`). `Env.constCall e` passes the query at the point: the target, the program's snapshot
  (`Env.snapshot`: the definitions that have ended, `Env.bodies`, kept with `Env.defined` at the end of each function
  definition, and `Env.methods`; the tables of functions and variables, the layouts, the const objects; no globals), what
  constant evaluation knows (`Env.consts`), `Env.callWhy`, `Env.notUsable`, and the policy's limits. C++ `Sema::Query`
  implements `lang::ConstQuery` over `Sema`'s state, its snapshot `prog` as analysis has built it (`prog.funs`, the
  definitions that have ended).
- A fresh state: no output, no program start, `constPhase` unset, `State.cmode` set (`ConstMode`: `Consts`, `callWhy`,
  `notUsable`, the limits), `State.cexprs` the full-expressions evaluated, `State.outside` the objects whose lifetime did
  not begin within the evaluation (C++ `Machine::cq`, `cexprs`, `outside`). The expression is evaluated as one
  full-expression (`fullExprD`), the machine's fuel `constFuel` and step limit (64 per full-expression the policy allows,
  plus 1,000,000) larger than the policy's limits allow, so the policy decides (DESIGN.md "Termination").
- Orders: the snapshot is not sequenced yet (the sequencing step runs at the end of translation); the constant mode
  reads every `unset` order as written ([intro.execution]/16, `unsequenced`, `inOrder`, the parameters' `initParams`;
  `unsequenced_unset_const`, `inOrder_unset_const`), what `Sequencing.fix .written` records, whatever `--order` says;
  parameters not yet given a point of destruction end when their function exits (`paramEnds`; every parameter the
  constant mode creates is of scalar type, for which `Sequencing.paramAtEnd` gives that under either choice).
- Checks, each a cited step where the machine meets it ([expr.const.core]/2's bullets, in this draft's order):
  - control passing through a block variable with static storage duration not usable in constant expressions
    (`exec`'s `staticInit`: `NotConstant.staticVar`; one usable is not initialized again, its values those `Consts`
    has: the draft's example `test()`, `constexpr-fn-static-local.cpp`); `Env.keepStatics` keeps a function body's block
    statics in `Env.consts`, `potential`, `unread`, `cxVars` after the body (C++ never drops them);
  - an invocation (`invoke`'s `.call`, `constInvoke`): `Env.callWhy` at the point (`call` for a non-constexpr function,
    `undefinedConstexpr` for one not defined there, the implementation's library a stop); a member function call
    (`.mcall`) stops (slice 4, `this`; a virtual call slice 3);
  - the limits ([implimits]): `call` counts the depth of constexpr invocations against `Policy.constexprDepth`
    (`NotConstant.limit "recursive constexpr function invocations [512]"`), `fullExprD` the full-expressions against
    `Policy.constexprSteps` (`"full-expressions evaluated within a core constant expression [1048576]"`);
  - undefined or erroneous operations: every `.undefined` and `.erroneous` stop of the machine is the bullet, with its
    message (`stopWhy`, `NotConstant.operation`): division by zero, signed overflow, shifts, a past-the-end
    indirection, a read of an erroneous value ([basic.indet]/1: a local without an initializer has an erroneous value in
    this draft, and its read is erroneous behavior);
  - the arithmetic bullet on floating point: `fneg` and `farith` check `FloatArith.constantOk` on their operands and
    result, as `constEval` does (`NotConstant.undefined`); results of floating type are free (the encodings `CVal.int`
    holds);
  - the lvalue-to-rvalue conversion (`readAt`, `readUChar`, `checkConstRead`): an object whose lifetime did not begin
    within the evaluation is read only if usable in constant expressions (`read`; a reference not usable `unknownRef`, a
    temporary not usable `readTemp`); `std::nullptr_t` glvalues are not read;
  - a modification (`writeAt`): of an object whose lifetime did not begin within the evaluation, `modification`;
  - a throw-expression or a rethrow (`constThrow`): `exception`, no handler being within an evaluation of slice 1 (one
    within a try block of the evaluation stops, slice 4);
  - the machine's `.limit`, `.internal` and `.notYet` stops are `NotConstant.notYet` (a stop, never ill-formed), its
    `.unspecified` `unspecified`, `std::terminate` `exception`.
- Objects with static storage duration (and those of enclosing blocks a static_assert-declaration names) are allocations
  made on demand (`outsideVar`, [expr.const.core]/9's "specific instance"): of a variable usable in constant expressions
  from `Consts.vals`, its scalars by their paths (members and elements by the machine's paths: `a[i]` of a constexpr
  array, `constexpr-fn-global-read.cpp`), of any other one without values, its reads and modifications not constant. An
  object of class type, a value of pointer or pointer to member type, or a usable variable whose value `Consts` does not
  represent stops (slice 2).
- The boundary (`resultVal`, C++ in `constEvalCall`): an integer, `bool`, enumeration or floating-point result converts
  to `CVal.int` of the same value or encoding (`resultVal_int`); in S52 a pointer, pointer to member or class result
  stopped, naming the slice that lifts it, and so did a parameter or result of pointer or reference type (`constInvoke`)
  and an object of class type created within the evaluation (`alloc`); S53 (below) lifts these but the class results
  (`noResult`, `resultVal_obj`, slice 3).
- Semantic analysis (`Elab.lean`, C++ `sema.cpp`): `Env.constValue` is today's `constEval`, `constPtr`, `constMemPtr`
  where one gives a value, the constant mode only where they give none and `whyNot` names `constexprCall`
  (`constValue_constEval`, `constValue_not_call`); `Env.constInt` its integer. Its sites: static_assert's condition
  (`Env.assertVerdict`, `assertVerdict_old`), enumerators, bit-field widths, case labels and [dcl.init.list]/7's narrowing
  (`Env.constInt`), and `Env.constStop` (a rule ill-formed where a constant expression is required with the rule in the
  message, a stop a stop, otherwise nothing: dynamic initialization); and `elabVar`'s folding (`Env.foldStep`,
  `Env.foldCalls`, C++ `foldCalls`) for a constexpr variable, a potentially-constant one and every variable with static
  storage duration (namespace scope, block statics, static data members): each initialization expression whose first rule
  is `constexprCall` is replaced by the literal of the value the constant mode gives (`Env.litOfVal` of its scalar's type),
  so `constexprVerdict`, `Env.storeConst`, `TGlobal.classify` (constant initialization, [basic.start.static]/2),
  `Env.foldInit` and the machine's constant phase never invoke the function; a rule makes a constexpr variable ill-formed
  ([dcl.constexpr]/6, `Env.constexprError`), a potentially-constant one not usable, and a variable with static storage
  duration dynamically initialized (where the machine then runs the call: `constexpr-fn-dynamic-order.cpp`,
  `-modification-dynamic-order`, `-unusable-dynamic-order`, `-throw-dynamic.cpp` (std::terminate),
  `ub-constexpr-fn-division-dynamic.cpp`); a stop stays a stop. An initialization without such a call is unchanged
  (`foldCalls_old`), so `constInit_mono` holds as it was. [I] The folded literal stands for the value [dcl.constexpr]/4
  gives the call at run time too: within a constant evaluation the open orders are lexical, and a constant evaluation's
  side effects are on objects created within it, so no order the policy chooses at run time could give another value.
- What stops, and which slice of CLAUDE.md "Next" lifts it (rewritten by S53, whose [D] below lifts slice 2, by S54, by
  S55, whose [D] below lifts slice 3a, by S56, whose [D] below lifts slice 3b and slice 4's member calls, and by S57, whose
  [D] below lifts the union without an active member): handlers within the evaluation, the static_assert-message that is an
  expression, the other `type_info` members (slice 4); (until S60, whose [D] below lifts it: a union member of a polymorphic
  class or of a class with a virtual base class in a folded initialization or an outside object usable in constant
  expressions); a
  virtual call, `dynamic_cast` or `typeid` on an object not usable in constant expressions reached only through a pointer
  value or a reference usable in constant expressions, or a `dynamic_cast` with a pointer operand to one (S50's [I]); a
  comparison of the addresses of `type_info` objects (S41's [I]); the unspecified object of a non-usable reference of a class
  with a virtual base class, and a static_cast of one to a derived class (section 9.1's S56 [I]); a result pointing into a
  temporary created within the evaluation (`tempResult`, CWG1634); a loop without a full-expression that never ends meets the
  machine's step limit (a stop, not [implimits]'s; Clang and GCC reject `for (;;) {}` by their step limits).
- No bug of earlier steps was found: every earlier outcome, message, layout and log is unchanged but those of programs
  whose constant expressions or constant initializers call constexpr functions (section 14, S52).

**[D]** (S53) The constant evaluation of calls of constexpr functions, slice 2: pointers, references and class objects
without constructors in the machine's constant mode (DESIGN.md component 7).
- Parameters and results of pointer, reference and pointer to member type (`constInvoke`; C++ the same): passed and
  returned as the machine passes them. A reference parameter binds an outside object, an object created within the
  evaluation, or the temporary its argument materializes ([dcl.init.ref]/5), whose lifetime began within the evaluation
  (its reads constant) and ends at the end of the full-expression containing the call ([class.temporary]/6's first
  exception: `twice(1 + 2)`, `constexpr-fn-reference-parameter.cpp`). `paramEnds`: every parameter of the snapshot ends
  when its function exits, which `Sequencing.paramAtEnd` gives for a type that is not a class under either choice; for a
  class parameter it is `ParamEnd.atExit`'s, unobservable within the evaluation (only classes with trivial destructors are
  created, below) and not at the boundary either ([expr.const.init]/2: a pointer to a parameter is not
  constexpr-referenceable after the call either way).
- Outside objects (`outsideVarF`, C++ `outsideVarF`): an object whose lifetime did not begin within the evaluation, of
  any type, is an allocation made the first time the evaluation names it, registered (`State.outside`, now `OutsideObj`
  with its static storage duration, for the boundary) before its values are converted, so a value pointing into its own
  object finds it (`n.self->v`). A usable one's cells are `Consts.vals`' by `L.cellIndex` of each path, oldest write first
  (`outsideCells`): members, base class subobjects, array elements, and each union on a write's path made to have the
  member the write goes through active, its scalars zero (`activeCells`), so the active member is the one of the last
  write below it, as `constCell` reads it; the values of pointer and pointer to member type convert by `valOfC` (C++
  `valOfC` over the interface's `ConstScalar`): `CVal.memPtr` is `Val.memPtr`; `CPtr.elem loc i n single` is `Ptr.ofC`
  of the allocation of its root, `.elem` of the array or `.whole` of an object that is not an array element; the root
  `CRoot.obj` is the outside object (one allocation per evaluation, so `&a == &a`), `CRoot.str` a string literal object
  of the evaluation (`constStr`, `ConstStr.outside`), `CRoot.typeInfo` a stop (the snapshot has no `Program.typeInfos`,
  decided at the end). An object of a polymorphic class or of a class with a virtual base class (`hasDynamic`: cells that
  hold records of the dynamic type) stops, slice 3; writing the most derived object's record from `Consts.dynKnown` was
  not free (the records' paths are the constructors' plans), so it is left to slice 3. A reference variable usable in
  constant expressions designates its referent by the pointer `Consts` keeps for it, the cell of its allocation.
- Objects of class type created within the evaluation (`alloc`, C++ `alloc`, which no longer stops): locals,
  temporaries, parameters by value and array elements of any class type are allocations; what their creation and
  destruction invoke is checked where the machine meets it: `ctorInto`, `inheritInto`, `inheritedInto` (an invocation of
  a constructor that is not trivial or of an inherited constructor, the machine's `.ctor`, `.inherit`, `.inherited`), a
  `.setDynamic` step (an object of a polymorphic class or of a class with a virtual base class: the implicitly defined
  default constructor performed in place sets its records), `destroyAll` and C++ `full`'s loops (a destructor that is
  not trivial, `ConstMode.nontrivialDtor` from `ClassInfo.trivialDtor`, since the snapshot has no plans of
  destruction), each not in the reference yet (slice 3). What runs: aggregate initialization (brace elision,
  designators, default member initializers evaluated in the constant mode), value- and zero-initialization, implicitly
  defined default constructors performed in place, and copies and assignments by trivial copy/move constructors and
  assignment operators (cells copied); these are constexpr ([class.default.ctor]/4: "The implicitly-defined default
  constructor is constexpr"; [class.copy.ctor]/12, [class.copy.assign]/10; [class.dtor]/9: "A defaulted destructor is a
  constexpr destructor"), and the machine invokes no function for them. Writes to these objects are constant (their
  lifetime began within the evaluation); a union's active member changes as the machine changes it, and a read of an
  inactive one is the machine's `.undefined` stop. [I] (MODEL 14) the classes so created are literal types
  ([basic.types.general]/9: a constexpr destructor, and an aggregate or an implicitly declared constexpr constructor),
  so the lvalue-to-rvalue and modification bullets' "of literal type" holds without a check.
- Comparisons ([expr.const.core]/2's comparison bullet): `ptrCmp`'s `.unspecified` stops are `NotConstant.unspecified`;
  compared with `cmpPtr` case by case: equality of two complete objects' pointers is unspecified only where one
  represents the address of a complete object and the other the address past the end of another ([expr.eq]/4.1, now in
  `ptrCmp` too, below); relational comparisons of pointers into two objects (an outside object against one created within
  the evaluation among them), and of pointers not ordered by [expr.rel]/4 (base class subobjects, union members), are
  unspecified in both. Bug found and fixed (the machine, both tools, also at run time): `ptrCmp` called every past-the-end
  pointer against a pointer into another object unspecified, where [expr.eq]/4.3 makes `a + 2 == b + 1` for `int a[2],
  b[2];` unequal (`constexpr-fn-past-end-compare.cpp`; Clang and GCC agree; GCC also accepts the unspecified `a + 2 == b`,
  catalogue `past-the-end-complete-object-comparison-constant`).
- String literal objects ([lex.string]/9, [intro.object]/9, [basic.compound]/4): in the constant mode each evaluation of
  a string-literal is an object of its own (`constStr`; the run-time policy "they do" applies outside the constant mode
  only), and `ptrCmp`'s equality of pointers into two of them is [expr.const.core]/2's bullet on potentially non-unique
  objects (`nonUnique`, `NotConstant.nonUnique`) where one string literal object could hold both at one offset
  (`couldOverlap`: the units agree wherever they overlap so placed; the draft's `b1`, `b2`, `b4` not constant, `b5`, `b6`
  false; `ill-` forms in the catalogue, GCC accepts them: `string-literal-nonunique-comparison-constant`), and two
  pointers into one are compared as any (`p == p`, `b3`, true). [D] (this draft) `p == p` is determinate: one pointer value
  is associated with one evaluation, and the draft's `b3` says so. [I] (lifted by S54's [D] below) A `CRoot.str` from
  outside the evaluation was a new object for each conversion (`ConstStr.outside`): `Consts` did not record which
  evaluation of a string-literal gave the value, so an equality comparison with another string literal object that could
  overlap it stopped; one value read twice is one allocation, so `p == p` inside a body is true.
  Pointers into string literal objects of different element types stop ([intro.object]/9 lets them have one address).
- The boundary (`resultVal s`, `resultPtr`, `resultAt`; C++ `constEvalCall`, `Machine::resultPtr`), the inverse of
  `valOfC` on outside roots (`resultPtr_ofC`): the null pointer value is `CPtr.null`; a pointer into an outside object is
  `CPtr.elem` of `CRoot.obj` (its static storage duration as named), the path, element and bound (an object that is not an
  array element the single element of an array of one); into a string literal object of the evaluation `CRoot.str` of its
  units; `Val.memPtr` is `CVal.memPtr`. A pointer into an object created within the evaluation, whose lifetime has ended:
  into a temporary of the temporary materialization conversion `tempResult` (S48's [I], CWG1634); into a temporary a
  reference extends within the evaluation a stop ([I]: semantic analysis would have to fold the temporary's initializer
  instead, `later-constexpr-fn-reference-temporary-result.cpp`); into a variable or a parameter of a function the
  evaluation invoked `NotConstant.localResult`: not constexpr-referenceable from any point it is used at
  ([expr.const.init]/2: the smallest scope enclosing that variable that is not a block scope is the function's parameter
  scope, which encloses no point where the function is defined, [expr.const.core]/2's undefined constexpr function), so
  the initialization of a constexpr variable is not constant-initializable ([expr.const.init]/3, /4;
  `ill-constexpr-fn-dangling-result.cpp`; Clang and GCC agree) and one with static storage duration is dynamically
  initialized (`constexpr-fn-dangling-dynamic-order.cpp`). [I] This draft has no "invalid pointer value" for a pointer
  whose storage ended ([basic.compound]/6: it is "not valid in the context of" a later evaluation), so [expr.const.const]/4
  does not apply; the rule is [expr.const.init]/3's. [I] Such a pointer compared or converted to `bool` is
  implementation-defined ([basic.compound]/6): the machine compares it as a pointer to its object, at run time and in the
  constant mode (`static_assert(leak() != nullptr)` holds, `constexpr-fn-dangling-compare.cpp`; Clang and GCC agree in
  constant evaluation, GCC's binary returns the null pointer value from `leak` at run time); an indirection through it is
  undefined (`ill-constexpr-fn-local-pointer-read.cpp`). [D] A glvalue result crosses the boundary as the pointer to its
  object: a reference's initializer is the address of its glvalue (`TExpr.addr`), as `Consts` keeps a reference, so no
  `Env.constLoc` was needed.
- Semantic analysis (`Elab.lean`, C++ `sema.cpp`): `NotConstant.machine` (`constexprCall`, `tempPtr`; C++ `machineCase`)
  is where `Env.constValue`, `Env.constStop`, `Env.assertVerdict`, `Env.foldStep` and the potentially-constant variables'
  `unread` enter the constant mode (`constValue_not_call`, `assertVerdict_old`, `foldCalls_old` restated). The folding
  writes pointer results by `Env.litOfVal` (S41's address expressions; S53: a pointer into a string literal object as
  `.index (.decay (.strLit ..)) i`, an evaluation of a string-literal of its units, [I] the run-time policy's shared object,
  where the constant mode's object could be another only where that is unspecified), and also folds reference
  initializers (a reference is potentially-constant, [expr.const.init]/6, its initializer manifestly constant-evaluated):
  a rule makes a constexpr reference ill-formed and another not usable (`Env.potential` false), a stop stays one. So
  namespace-scope pointers and references initialized by calls are constant-initialized where the value is
  constexpr-representable (`constInit` and `staticPtr` accept the folded address, [basic.start.static]/2): an earlier
  dynamic initialization reads them (`constexpr-fn-pointer-order.cpp`, `constexpr-fn-reference-order.cpp`; before,
  dynamic initialization: the null pointer value and [basic.life]/3), and the machine's constant phase never invokes the
  function. A folded pointer to an automatic outside variable is `&x` (`.addr (.var x false)`), which `constInitCx` judges
  as it judged `&x` ([expr.const.init]/2, /3).
- Bugs of earlier steps found and fixed: the machine's [expr.eq]/4.1 (above); unary `+` on a pointer was called ill-formed
  (`+"foo"`, `+a`, `+p`; [expr.unary.op]/7 allows a prvalue of pointer type, after the array-to-pointer conversion;
  `unary-plus-pointer.cpp`), both tools, since the first commit. Not fixed by S53, fixed by S54 (section 9.1's S54 [D]): a
  call's reference result designating an object whose lifetime has ended was an indirection in the machine (`.deref`),
  undefined, where [dcl.ref]/6's note lets a reference be bound to it.
- Every earlier outcome, message, layout and log is unchanged but those of programs whose constant evaluation stopped on
  what this slice lifts: the five `later-` programs (`constexpr-fn-pointer-parameter.cpp`, `-reference-parameter`,
  `-pointer-result`, `-class-object-read`, `constexpr-class-temporary-pointer-into-temporary.cpp`), two `later-` programs
  and four catalogue probes whose stops narrowed (`later-constexpr-fn-class-result.cpp`, `-temporary-destructor`,
  `dynamic-cast-cdtor-constant.2`, `cdtor-virtual-sibling-constant`, `cdtor-own-initializer-constant.2`,
  `cdtor-after-destruction-constant`), and two catalogue probes that now get the outcome their entries claim
  (`const-object-trivial-assignment-constant` ill-formed by [dcl.type.cv]/4, `const-aggregate-initialization-modification-constant`
  running); no program's verdict that `tempPtr` decided changed but the lifted one's.

**[D]** (S54) What S53 left before slice 3.
- Reference results of invocations (section 9.1's S54 [D]): a reference result designating a local whose storage has ended
  is no longer an undefined indirection at the call, only at its use (`ill-constexpr-fn-dangling-reference-read.cpp`); at
  the boundary it is `localResult` as a pointer result is ([expr.const.init]/2, /3: the glvalue result crosses as the pointer
  to its object, S53's [D]; `ill-constexpr-fn-dangling-reference-result.cpp`); bound, passed on and compared by address and
  never read, the evaluation is constant (`constexpr-fn-dangling-reference-unused.cpp`). `ill-constexpr-fn-local-pointer-read.cpp`,
  `ill-constexpr-fn-dangling-result.cpp` and `constexpr-fn-dangling-compare.cpp` keep their outcomes. An indirection through
  a dangling pointer is undefined, so not constant even where the lvalue is only bound (catalogue
  `constexpr-indirection-dangling-pointer`: Clang and GCC accept it).
- References to temporaries extended by calls ([class.temporary]/6, [expr.const.init]/1, /2): [D] the initializer of a
  temporary a reference extends is the manifestly constant-evaluated part of the reference's initialization that the
  constant mode computes; the temporary itself is the reference's (its lifetime is the reference's, its storage duration
  the reference's, its ID the declaration's), not the evaluation's. So semantic analysis folds that initializer
  (`Env.foldExtends`, C++ `foldExtends`: along `reachedExtends`' choices; a scalar's initializer to the literal of its
  value by `Env.foldValue`, S52's `foldStep`; an aggregate's one scalar at a time; the `extend` keeps its temporary, storage
  duration and type) before anything else in `Env.foldStep` (the address of an `extend` is constant whatever its
  initializer, `constPath`), and `constInit`, `constInitCx`, `Env.storeConst` and S43's `extendedInits` judge
  `const int& r = f();` as they judge `const int& r = 4;`: a constexpr reference so bound is constant-initialized and
  usable (`constexpr-fn-reference-temporary-result.cpp`, lifted), a namespace-scope one too, before any dynamic
  initialization ([basic.start.static]/2; `constexpr-fn-reference-temporary-order.cpp`: an earlier dynamic initialization
  reads 4, Clang and GCC agree; before, dynamic, and the read was [dcl.ref]/6's undefined evaluation before the
  initialization), an aggregate's reference member (`-member`), an aggregate class temporary (`-class`; GCC rejects reading
  its member in a static_assert, catalogue `constexpr-reference-class-temporary` probe 6), a block constexpr reference (as
  `constexpr const int& r = 4;`, catalogue `constexpr-automatic-reference` probe 10). A rule the folded initializer meets
  makes a constexpr reference ill-formed (`ill-constexpr-fn-reference-temporary-not-constant.cpp`). A class temporary
  whose initializer is a call stays slice 3's stop on class results. At the boundary (`resultAt`), a result into a
  temporary a reference in an invoked function's body extends, whose block has ended, is `localResult` ([expr.const.init]/2:
  the variable to whose lifetime it is extended is a local of the function; `ill-constexpr-fn-reference-temporary-local-result.cpp`);
  one into the evaluated expression's own extended temporary, still live because the declaration owns it, is a stop that
  no folded program reaches (a glvalue conditional whose condition only the constant mode decides). `Formal/FoldExtend.lean`
  (`foldExtends_extend`, `foldExtends_var`, `_lit`, `_call`, `_zero`, `resultAt_extend_dead`); `Formal/ConstMode.lean`'s
  `unfolded` and `foldStep_old` restated.
- String literal objects across evaluations ([lex.string]/9, [basic.compound]/4, [intro.object]/9): [D] `CRoot.str` (and
  `CBase.str`) records the evaluation of a string-literal a value is associated with: `some k`, an identity
  `Env.storeConst` gives each pointer of a stored value that has none (`Env.identify`, `Env.nextStr`, kept by `Env.after`;
  C++ `keepConst`, `Sema::nextStr`), so `q = p` and `id(p)` keep `p`'s, and the folded expression keeps it
  (`TExpr.strLit`'s identity, C++ `TK::StrLit`'s `value`, written by `Env.litOfVal`; the run-time machine ignores it, sharing
  equal string literals as its policy says); `none`, an evaluation within the constant evaluation under way (the pure
  evaluators evaluate each string-literal of an expression once, so two `none`s are two evaluations). An identity rather
  than the `Obj` and position of the producing evaluation: a value's evaluation is what [basic.compound]/4 associates, a
  stored value may come from a call or from another variable, and only equality of identities is ever asked. The pure
  `cmpPtr`: one identity, compared as any pointers into one object (`p == q`, `p + 1 - q`, `p < p + 1`); two evaluations,
  [expr.const.core]/2's bullet (`PtrOrd.nonUnique`, `NotConstant.nonUnique` for `==`, `!=`) where `couldOverlap` holds, two
  objects otherwise (`b5`, `b6`); different element types `unknown` (a stop). `couldOverlap` moved from the machine to
  `Elab.lean` (C++ `couldOverlapUnits` in `lang.h`), so the pure evaluators and the machine's `nonUnique` decide one
  question by one function (`Formal/StrIdentity.lean`: `cmpPtr_str_fresh_overlap`, `_apart`, `nonUnique_overlap`, `_apart`).
  The machine's constant mode makes one allocation per identity (`constStr`, `ConstStr.ev`; `constStr_reuse`), so `eq(p,
  q)` is true (`constexpr-fn-string-literal-outside-compare.cpp`, lifted) and values of two evaluations are two objects:
  the draft's `b1`, `b2`, `b4` and their forms with constexpr variables are not constant (catalogue
  `string-literal-nonunique-comparison-constant` probes 3 to 6, GCC accepts them). S41's [I] on comparisons of two pointers
  into string literal objects (`unknown`, a stop, `p == p` included) is lifted; those into string literal objects of
  different element types keep their stop, and so do `type_info` addresses. Bug found and fixed (both tools, since S41):
  `"foo" - "foo"` was 0, the two evaluations taken for one array object; [expr.add]/5 makes the subtraction undefined if
  they are two, so it is not constant (`CPtr.diff`, `CRoot.isFreshStr`; catalogue `string-literal-nonunique-subtraction-constant`,
  GCC accepts it).
- Automatic addresses through calls (S53's machinery, tested by S54): within a function body, static_assert, case labels
  and constexpr variables calling constexpr functions with `&x` or a reference to an automatic constexpr `x`
  (`constexpr-fn-automatic-address.cpp`); a constexpr pointer or reference at block scope from such a call is
  constexpr-representable by [expr.const.init]/2 (the smallest non-block scopes enclosing `x` and the point are one function
  parameter scope; catalogue `constexpr-automatic-reference` probes 8, 9: Clang and GCC reject, P2686R5); one with static
  storage duration is not (`ill-constexpr-fn-automatic-address-static.cpp`), and a block static pointer so initialized is
  initialized dynamically (`constexpr-fn-automatic-address-static-pointer.cpp`).
- Every earlier outcome, message, layout and log is unchanged but those of `later-constexpr-fn-reference-temporary-result.cpp`
  and `later-constexpr-fn-string-literal-outside-compare.cpp`, which run; no earlier test reached the forms whose behaviour
  the bugs above changed.

**[D]** (S55) The constant evaluation of calls of constexpr functions, slice 3a: constexpr constructors and destructors of
classes without records of the dynamic type, class results, constant destruction (DESIGN.md component 7).
- The snapshot's plans of destruction (step 1): the plan of a class is a function of the classes and layouts complete at the
  point (`Env.dtorPlanOf`, `Env.dtorPlans`; C++ `Sema::dtorPlanOf` at each class's closing brace), which a later point does
  not change; `Elab.finish` produces `Program.dtors` (and `Program.nontrivialCtors`, `Env.nontrivialCtors`) by them, and
  `Env.snapshot` carries both (`Formal/ConstCtor.lean`: `snapshot_dtors`, `dtorPlans_cls`).
- [D] Parameters ([expr.call]/7): the constant mode's snapshot has the policy's points of destruction of parameters
  (`Sequencing.paramEndsOf`, `withParamEnds`, applied by `translateWithLog` to the query; C++ `ConstQuery::paramAtEnd`), so a
  parameter the constant mode creates ends where it would at run time under either `--param-end` choice, as
  [dcl.constexpr]/4 asks ("produces the same result as an invocation of an equivalent non-constexpr function in the same
  context"): under `itanium` a parameter of a class with a destructor that is not trivial, or with a reference member, at the
  end of the full-expression containing the call; every other one, and every one under `exit`, when its function exits
  (S52's reading, `paramEndsOf_not_class`, `paramEndsOf_atExit`). Considered: S52's "every parameter at exit" for the
  constant mode alone; rejected, since an evaluation observing the order (a destructor writing to a caller's local) would
  give another value than the same call at run time. Clang 21's constant evaluator destroys such a parameter when its
  function exits while its binaries do at the end of the full-expression (catalogue `constexpr-parameter-destruction-point`).
- Invocations of constructors and destructors (section 9.1's S55 [D]): `constCtor` before any step of the constructor,
  `constDtor` before a user-provided destructor's body, each counted among the recursive constexpr invocations by `call`
  ([implimits]); a non-constexpr one is `NotConstant.call`, an undefined constexpr one `undefinedConstexpr`, an implicitly
  defined or defaulted one invoked ([class.default.ctor]/4, [class.copy.ctor]/12, [class.copy.assign]/10, [class.dtor]/9:
  constexpr), the functions its subobjects' initializations and destructions invoke checked as each runs; `ConstMode.nontrivialDtor`
  and S53's stops (`ctorSlice`) are gone. The destructors run where reference execution runs them: locals at block exit,
  temporaries at the end of their full-expression ([class.temporary]/4), parameters by the policy, array elements in the
  reverse order. An exception leaving an initialization within the evaluation is not constant before any handler matters
  (a throw is `NotConstant.exception`, `constThrow`), so the machine's unwinding destroys nothing there (slice 4).
  `this` in the constructor's or destructor's body and in a default member initializer is the bullet's exception ("in a
  constexpr function that is being evaluated as part of E", "in a default member initializer for an object that is being
  initialized as part of E"); the body's modifications of members of the object under construction modify an object whose
  lifetime began within the evaluation (its allocation was created within it).
- [D] Class results at the boundary (step 3): `constInvoke` no longer stops on a result of class type: a call returning one
  initializes its result object in place, a temporary, a local, a member or the object `constEvalObj` evaluates. The
  initialization of a subobject of class type (a constructor's, an inherited constructor's, or a class result's) crosses as
  the subobject's constituent values ([intro.object]/12; `objVals`: array elements, members with base class subobjects
  first, a union's active member) by their paths from it, each a constant value as a scalar result is (`resultValIn`:
  `resultVal`, a pointer into the result object itself one into the variable's or temporary's object, so `S() : self(this)`
  gives `&s`); a scalar without a value makes the prvalue no constant expression ([expr.const.const]/4: "a prvalue whose
  result object has a constituent value that ... is indeterminate or erroneous", `NotConstant.erroneousResult`; Clang and GCC
  agree); a union without an active member stops (the folded form would make its first member active). The query is a
  second hook (`Env.constObjHook`, `Eval.constEvalObj`; C++ `lang::constEvalObj` with `ConstObjVal`), not a new `CVal` case:
  every consumer of a `CVal` (`cmpPtr`, `constEval`, `litOfVal`) would need a case meaning nothing to it, and a list of
  (path, value) is what `Consts.vals` keeps of a constant object already. The result object is an allocation created within
  the evaluation, registered as the variable's (or the extended temporary's) object (`State.cresult`): its name in its own
  initializer designates it (`outsideVarF`), it begins unconstructed when a constructor initializes it (`TExpr.byCtor`), and
  the evaluation is one full-expression.
- [D] The folded form (`Env.foldValue`, `Env.foldObject`; C++ `foldValue`, `foldObject`): a subobject of class type whose
  initialization's first rule is the machine's (`NotConstant.machine`) is folded to `TExpr.build` of the literals of its
  constituent values, for constexpr variables, potentially-constant ones and those with static storage duration (with or
  without an initializer: a default-initialization by a constexpr default constructor folds too), members of aggregates
  among them, and the initializers of temporaries references extend (`Env.foldExtends`, the temporary the result object).
  A `build` zero-initializes the object and writes the values, each write through a union making its member active, so
  `constInit`, `constVals`, `Env.storeConst` and the machine's constant phase need nothing new and invoke no function
  (S52's invariant); the object records no construction state, which is within its lifetime ([basic.life]/1), as after its
  constructor; a local's folded initialization writes the values at run time without invoking the constructor, the result
  [dcl.constexpr]/4 gives the invocation, and its destructor runs at block exit by its plan. Considered: a list of literals
  with the construction-state steps (`setState .constructed`), equivalent because the states of an object no constructor
  initializes are its allocation's; and a node of its own, which every analysis of initializations would have to learn.
- [D] Constant destruction (step 4, [dcl.constexpr]/6, [expr.const.defns]/3): for a constexpr variable and each temporary a
  constexpr reference is bound to whose destruction invokes a user-provided constexpr destructor (`Consts.cxDtors`; a
  destruction that invokes none has no effect, S40's [I]), the hypothetical expression E "whose only effect is to destroy"
  it is evaluated in the constant mode (`Env.constDestroy`, `Eval.constEvalDestroy`): the object an allocation with the values
  `Consts.vals` has (`outsideVar`, so its pointers into itself designate it), then removed from `State.outside`, its lifetime
  considered to start within E ("if the lifetime of a and its non-mutable subobjects ... were considered to start within
  E"; the subset has no mutable members), destroyed by its plan in one full-expression; a rule makes the variable
  ill-formed ("does not have constant destruction", the rule named), a stop stays one. Such an object with static storage
  duration is destroyed at termination after every other object with static storage duration ([basic.start.term]/3:
  `Program.constDestruction`, the machine's second pass; before S55 no such object existed: its constant destruction
  stopped), so another static object's destructor reads it within its lifetime (`constexpr-constant-destruction-termination.cpp`).
  [I] (lifted: S57 closed its second half, S58 its first, below) Until S58 constant destruction was decided only for
  constexpr variables and their temporaries: an object with static storage duration not usable in constant expressions
  whose class has a constexpr destructor was destroyed in /4's order, its values at termination not known during
  translation (the definition's E reads them then), observable only by another static object's destructor reading the
  object after its destruction. Until S57 the temporary of a constexpr reference with static storage duration was destroyed
  just after its reference even when it had constant destruction (the machine recorded no object of an extended temporary at
  termination). S58 also found that "a destruction that invokes none has no effect" was wrong for one that is not trivial:
  it ends the object's lifetime and its records of the dynamic type.
- Bugs of earlier steps found and fixed: none in the code before S55; the two [class.cdtor] catalogue probes of objects used
  in their own initializer or after their bases' destruction (`cdtor-own-initializer-constant`,
  `cdtor-after-destruction-constant`) and the four of `cdtor-before-construction-constant` now get the outcome their
  entries claim (ill-formed; S19, S20 had them stop).

**[D]** (S56) The constant evaluation of calls of constexpr functions, slice 3b: objects of polymorphic classes and of classes
with virtual base classes, records of the dynamic type, `dynamic_cast` and `typeid`, member and virtual calls (DESIGN.md
component 7; section 9.1's S56 [D]).
- The snapshot's tables (step 1): each polymorphic class's table of final overriders and of base class subobjects is a
  function of the classes complete at the point (`Env.vtables`, `Env.dynTables`; C++ `Sema::vtableOf` and `dynTable` at each
  closing brace), which a later point does not change; `Elab.finish` produces `Program.vtables` and `Program.dynClasses` by
  them, and `Env.snapshot` carries both (`Formal/ConstDyn.lean`: `snapshot_vtables`, `snapshot_dynClasses`, `vtables_cls`,
  `dynTables_cls`); the snapshot of both tools on every program and probe was unchanged.
- [D] The `type_info` objects of the constant mode. `Program.typeInfos` (S34) is decided at the end of translation: which
  types have objects depends on every `typeid` of the program, and the objects' names need the mangling of local entities
  decided there. Chosen: the constant mode makes the `type_info` object of a type when an evaluation first designates it, an
  allocation of the implementation's `std::type_info` (`Consts.typeInfoCls`), const, with its record of the dynamic type
  (`State.ctinfos`, `constTypeInfo`), which the boundary gives as `CRoot.typeInfo` of its type (`resultAt`) and `valOfC` makes
  again from one (S53's stop on such values is gone); its other members are read only by the library's functions, which the
  constant mode does not invoke, and comparisons of its address stay S41's [I] (a stop), `operator==` comparing the types the
  objects describe (`constTypeInfoEq`, as S50's `Consts.typeInfoEq`). Considered: a snapshot of `Program.typeInfos` at the
  point, each class complete there with an object; rejected, since its index identities (`Obj.typeInfo k`) and names are the
  end's, a static `typeid` of a type no class is would have none, and a type's identity is what `CRoot.typeInfo` already
  keys by.
- [D] The boundary and the folded form of an object of a dynamic class (step 2). A record of the dynamic type is no scalar of
  the object and none of its constituent values ([intro.object]/12), so the boundary carries the values only (`objVals`: the
  records skipped, the places of virtual base classes among a class's bases holding no subobject, a most derived object's
  virtual base class subobjects after its members by their indices, `nv` for a base class subobject); after a completed
  construction the records are a function of the type: each most derived object of a dynamic class within the object
  (`Layouts.dynObjs`: the object, its members and array elements, its virtual base class subobjects' members; never a base
  class subobject) holds its class, constructed, at each of its subobjects with a record of its own
  (`Layouts.ownersComplete`), what the last `.setDynamic` step of its constructor writes. The folded form is S55's `build` of
  literals followed by those steps (`Env.foldRecords`: `.setDynamic cls .constructed (ownersComplete cls)` at each such
  object's path), so `constInit`, `constVals`, `Env.storeConst` and the machine's constant phase, which already take a
  `.setDynamic` in a list of initializations as writing nothing and being constant ([class.default.ctor]/4's implicitly
  defined default constructor of a polymorphic class), need nothing new, and at run time the folded object's virtual calls,
  `dynamic_cast`s, `typeid`s and [basic.life]/7 find the records a constructor would have left; a class without dynamic
  subobjects gets S55's form (`foldRecords_nondyn`, `foldObject_nondyn`). Considered: a node of its own ("this object's
  records as after its construction"), which every analysis of initializations (constant initialization, odr-uses, the
  sequencing step, the extended temporaries' walks, the C++ mirror's) would have to learn, for what the existing step already
  says. A dynamic object within a union, whose record depends on the active member, stops. The same records are written for
  an outside object usable in constant expressions (`dynRecords`), so constant destruction's object (`constEvalDestroy`)
  has them too.
- Literal types and implicitly defined special members: this draft's [dcl.constexpr]/3 asks of a constexpr function only that
  it be constexpr-suitable, "not a coroutine" (the rule against a constexpr constructor or destructor of a class with a virtual
  base class is gone from it), and [class.default.ctor]/4, [class.copy.ctor]/13 and [class.dtor]/9 make the implicitly defined
  default, copy and move constructors and the defaulted destructors constexpr for every class; so `Env.literal`
  ([basic.types.general]/9) is unchanged for polymorphic classes and classes with virtual base classes, and `Env.callWhy`'s
  `unknown` for those special members is invoked (`constCtor`, `constDtor`). Clang still rejects them (catalogue
  `constexpr-virtual-base`).
- Member and virtual calls (step 5): section 9.1's S56 [D]. [I] (S51's [I] narrowed) `Env.callWhy`'s virtual case, a virtual
  call `constexprCall` if any of its possible targets is constexpr, is semantic analysis's verdict only, which sends the
  expression to the constant mode; the machine checks the final overrider it calls (`constMember`), so a non-constexpr one
  reached is `NotConstant.call` (`ill-constexpr-virtual-final-overrider-not-constexpr.cpp`). An implicitly defined assignment
  operator called in operator notation is constexpr ([class.copy.assign]/10) and invoked.
- `dynamic_cast` and `typeid` (step 3): S50's pure evaluators keep what they decide; the forms that move to the constant mode
  are those `whyNot` sends there (an operand reaching a call, or an object created within the evaluation, `machine`), whose
  run-time checks ([class.cdtor]/5, /6, [class.base.init]/18 by the construction states and records, [basic.life]/7, /8,
  [expr.dynamic.cast]/7, [expr.typeid]/4) are each `NotConstant.operation` with the machine's message.
- Bug found and fixed (both tools, present since S46 made `constPath` of `TExpr.base` go through a virtual base class to the
  most derived object's subobject): `constPath` of a member access of a base class subobject through the place of a virtual
  base class among the bases (`TExpr.member`, `Env.toBase`'s conversions) appended the place, where no value is written, so
  `constexpr D d; static_assert(d.v == 7);` for `struct L : virtual V {}` and `D : L, R` read 0 and was called a failed
  static assertion, and `static_cast<const V&>(d).v` was not constant (`constCell` and the C++ `cellOf` could not walk a
  virtual base class subobject's index); now the path goes to the virtual base class subobject of the most derived object, as
  the machine's `memberStep` does (catalogue `constexpr-virtual-base` probe 5: GCC agrees, Clang calls the class not
  literal). `Formal/ConstMono.lean`'s `mono_all` and `constInit_mono` are restated for layouts in which no class has a virtual
  base class (S45's value there was the bug).

**[D]** (S57) The active members of unions in constant objects, at the boundary and in the folded form, and the temporaries
of constexpr references at termination (DESIGN.md component 7; section 9.1's S57 [D]).
- [D] Representation (step 1). Before S57 a constant object's values (`Consts.vals`, a `CRoot.temp`'s, `tempVals`', the
  boundary's) were writes to scalars, and a union's active member was the member of the last write below it, its first if
  none (`constCell`, `cellWhy`; [dcl.init.general]/5's zero-initialization), so a union without an active member, and an
  active member without scalars after the first, could not be represented. Chosen: a record of the union's active member
  among the values, at the union's own path, where no scalar is: `CVal.unionRec` (`.int k`, `-1` for none; C++ the integer
  `~0` for none), as the machine's first cell of a union holds it; `unionActive` reads the last entry at or below the union
  (a record decides, a write through member `k` makes `k` active, none gives the first member, S41's rule:
  `unionActive_old`). Since the record travels in the list of values, copies (`Consts.copyOf`), temporaries created within
  the evaluation, `bitVals`, `Env.identify`, the boundary (`objVals`, `resultValIn`) and `Consts.vals` carry it without a
  change of type; only the consumers that write cells from values learn it (`outsideCells`, `Env.foldLits`, `Env.foldInit`).
  Considered: a list of (union path, `Option` member) beside `Consts.vals`, which every producer of values (`constVals`,
  `tempVals`, `copyOf`, `objVals`, the second hook's result, the C++ `ConstObjVal`s) would return as a second result and every
  consumer take, and which `CRoot.temp` (a constructor of the evaluators' mutual inductive) would need as a field; and a
  `CVal` case, which every consumer of a constant value (`cmpPtr`, `constEval`, `litOfVal`, `valOfC`, the C++ `ConstScalar`)
  would have to learn while it means nothing to them, under `Formal/ConstMono.lean`'s mutual induction.
- Who writes the records: `constVals` (now given the object's type) and `tempValsL` record, for each initialization of a
  subobject, the member of each union its path goes through (`unionMarks`, as the machine's `initSub` makes them active:
  [basic.life]/2, [dcl.init.aggr]/6), for a zero-initialization or a `build` of a union its first member (`zeroMark`), for
  `TExpr.endActive` none; so `{.e = {}}` and `{.s = {}}` make `e` and `s` active (bugs fixed, below). The reads:
  `constCell` and `cellWhy` (C++ `constActive`, `activeOf`, both mirrors of `constCell`) go through a union only into its
  active member, a read of another member or of one of a union without an active member [expr.const.core]/2's
  `NotConstant.inactive`; `Consts.copyOf` copies a subobject only from within the active member of each union on its path
  ([class.copy.ctor]/15's reads; before S57 such a copy read zeros).
- [D] The folded form (step 2): `Env.foldLits` turns each union's record into a step at its place, before the writes below it
  (`unionFold`): the member `k` zero-initialized (`TExpr.zero`, which the machine's `initSub` makes active and the writes after
  it overwrite) or `TExpr.endActive` (new) for none, after the `build`'s zero-initialization made the first member active;
  `Env.foldInit` (block statics reading automatic variables) the same. Considered: a `build` variant that does not
  zero-initialize, its unions left without active members until a write; every analysis of initializations (`constInit`,
  `constVals`, odr-uses, the sequencing step, `numberExt`, the extended temporaries' walks, the C++ mirror's) would have to
  learn it, as for S56's records, while the steps are list items those analyses already pass over (`constInit` and the machine
  accept `endActive` as a step that invokes nothing); a non-union class's folded form is S55's and S56's
  (`foldLits_noUnion`, `foldObject_nondyn`). So `struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
  constexpr A a;` (S55's stop) and `A a;` at namespace scope are constant-initialized, a read of `a.i` in a constant
  expression ill-formed, at run time undefined.
- [D] (S60; S57's step 3, unreachable until S60 lifted S13's [I]) A union member of a polymorphic class or of a class with a
  virtual base class: the folded form of a completed construction (`Env.foldRecords`) sets the records of the dynamic objects
  within the *active* member of each union only, the union's active member read from the union records of the constituent
  values (`unionActive` on `CVal.unionRec`, S57), its `.setDynamic` steps after every value as before, none for an inactive
  member or a union without an active member (`Layouts.dynObjsActive`, `dynObjsA`: `dynObjsS` given the active members; C++
  `Layouts::dynObjs` with an `act` callback); an outside object usable in constant expressions gets the records of its active
  members' dynamic objects, read from the union records `outsideCells` wrote into its cells (`dynRecords`). Both `dynInUnion`
  stops are gone. Considered: keeping `dynObjsS` for classes without such unions and branching on `dynInUnion`; rejected for one
  function, which `Formal/VariantSpecial.lean` proves equal to `dynObjsS` on every type without dynamic objects within unions
  (`dynObjsA_eq`, with `dynAny` now also looking through virtual base classes, which no class that is not dynamic has), so S56's
  folded form and outside objects are unchanged there (`foldRecords_nondyn`, `dynRecords_nil` restated). So `constexpr U u;
  static_assert(u.q.f() == 2);` for `union U { Q q; int i; constexpr U() : q() {} };`, `dynamic_cast` and `typeid` through the
  member, a namespace-scope `U w;` constant-initialized ([basic.start.static]/2: an earlier dynamic initializer calls `w.q.f()`),
  class results, arrays of such unions and anonymous union members of polymorphic classes run
  (`constexpr-union-polymorphic-member.cpp`, `-local.cpp`); a virtual call through an inactive member is undefined, not a constant
  expression (catalogue `constexpr-call-inactive-union-member`: GCC accepts it); constant destruction is unchanged.
- [D] The rule of `constexpr A v1;` for a class type that is not const-default-constructible: [dcl.init.general]/7 ("If a
  program calls for the default-initialization of an object of a const-qualified type T, T shall be a
  const-default-constructible type"), the object const by [dcl.constexpr]/6; before S57 the message cited /6's "shall be
  initialized" (a default-initialization by an implicitly defined constructor initializes the object). [I] (candidate Core
  issue, or editorial) [intro.object]/12's example calls `constexpr A v1; // OK, no constituent values` for an `A` whose
  anonymous union member has no variant member with a default member initializer, which /7 makes ill-formed (the type of
  each anonymous union member shall be const-default-constructible, and a union with members is one only with exactly one
  variant member with a default member initializer); the reference follows the normative text (Clang agrees, GCC follows the
  example: catalogue `constexpr-union-no-constituent-values`).
- Step 4: the termination pass destroys the temporaries of constexpr references with constant destruction after every other
  object with static storage duration (section 9.1's S57 [D]), replacing S55's [I]'s second half.
- [I] (step 5; S58 implements it, below, confirming the reading) When an object with static storage duration not usable in
  constant expressions has constant destruction: decided once, at the start of termination, on each object's values then
  (S58's [I] on timing, with its candidate Core issue).
- Bugs of earlier steps found and fixed, in both tools: `union U { int v; E e; }; constexpr U u = {.e = {}};` made `v` active
  in constant evaluation, so `static_assert(u.v == 0)` (also of a temporary `U{.e = {}}`, since S48, and of a copy `constexpr
  U w = u;`) was accepted (since S40, S41's static_assert; Clang and GCC reject); `union U { int v; S s; }; constexpr U u =
  {.s = {}};` made `v` active, so `static_assert(u.s.a == 0)` was called a read of a non-active member (since S41); `constexpr S x = u.s;` for `u.v` active
  was constant-initialized, the copy reading zeros, and then undefined at run time's constant phase (since S48, `copyOf`).
  Every other outcome, message, layout and log is unchanged but the messages of `ill-constexpr-no-initializer.cpp` (the
  rule) and those of the programs lifted (section 14, S57).

**[D]** (S58) [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (DESIGN.md
component 7; section 9.1's S58 [D]).
- The draft. [basic.start.term]/1: constructed complete objects with static storage duration "are destroyed ... as part of a
  call to std::exit", which "is sequenced before the destructions"; /3: "The destruction of a complete object with static
  storage duration and having constant destruction is sequenced after the destruction of any other complete object with
  static storage duration ... The sequencing rules in the remainder of this subclause apply only to complete objects not
  having constant destruction", so /4's order (and its "If an object is initialized statically, the object is destroyed in
  the same order as if the object was dynamically initialized", which the brief placed in [basic.start.static]) and /5 are
  for the others; [expr.const.defns]/3: an object has constant destruction if "it is not of class type nor (possibly
  multidimensional) array thereof", or its class "has a constexpr destructor" and "for a hypothetical expression E whose only
  effect is to destroy a, E would be a core constant expression if the lifetime of a and its non-mutable subobjects ... were
  considered to start within E"; [class.dtor]/9: "A defaulted destructor is a constexpr destructor"; [basic.life]/2: the
  lifetime of an object of class type ends when "the destructor call starts"; [expr.const.core]/2's bullets on an
  lvalue-to-rvalue conversion (unless of an object "usable in constant expressions" or "whose lifetime began within the
  evaluation of E"), on "a modification of an object" and "an invocation of a destructor ... for an object whose lifetime did
  not begin within the evaluation of E", on "an invocation of a non-constexpr function", and on "an expression that would
  exceed the implementation-defined limits"; /9: an id-expression naming an object whose lifetime did not begin within the
  evaluation refers to "a specific instance" of it, whose dynamic type is constexpr-unknown if it is not usable;
  [stmt.dcl]/4: a block variable's object "will be destroyed if and only if it was constructed"; [class.temporary]/11's
  ordering of extended temporaries "with the same storage duration" is, for one with constant destruction, superseded by
  /3 (its "remainder of this subclause" is [basic.start.term]'s, but /11 only refines the order of /4).
- [D] The constant mode's inputs at the end of translation (step 1). Semantic analysis writes them into the program
  (`Elab.finish`, `Env.termTables`): `Program.consts` (`Env.consts`: values, types, `userDtors`, `cxDtors`, the
  `type_info` and `bad_cast` facts), `callWhys` (for each function of the table of functions, by its index,
  `Env.constCallWhy` not virtual and virtual), `potential` (`Env.potential`, which `Env.notUsable` reads) and the policy's
  limits; `ConstQuery.ofProgram` answers from them, its program the executed one (its open orders and the points of
  destruction of its parameters the policy's, as the destruction the evaluation predicts runs). The C++ tool keeps what its
  `ConstQuery` asks (`Program.endCallWhy`, `endNotUsable`, `endObjs` with `endScalars` and `endPaths`: what
  `ConstQuery::outside` answers of each object `Sema::consts` and `objTypes` know; `endTypeInfoEq`, `endTypeInfoCls`,
  `endBadCast`, `endUserDtors`, the limits), written by `Sema::termTables` in `DeclSink::end`, and answers them by
  `ProgQuery` (`sequenced`: a parameter's point of destruction is its `TParam.atEnd`). Considered: a closure in the Lean
  `Program` (the end's `ConstQuery`, or `Env`), and in C++ keeping `Sema` alive through execution; rejected, since a closure
  is not data (no `Repr`, nothing either tool can print or compare, and the proof that it gives the end's answers is the
  same), and `Sema` owns the parser's state and the tree being built, which the C++ `translate` ends (S33's crash read that
  state after it was gone); the tables are what both tools keep alike, and `Formal/TermConst.lean`'s `ofProgram_callWhy`,
  `ofProgram_notUsable`, `ofProgram_consts`, `ofProgram_limits` show they give the end's answers. The tables are not
  printed: every `events` output is unchanged, and so was the snapshot of both tools after step 1.
- [D] The candidates (step 2, `termCandidates`): the constructed complete objects with static storage duration
  (`State.constructed`) not in `Program.constDestruction`, within their lifetime, whose destruction is not trivial
  (`needsDtor`) and invokes no function that is not constexpr (`destroysUser`: `Consts.userDtors`, so E would invoke one,
  [expr.const.core]/2, whatever it meets before; not evaluating it there changes no verdict). The brief named the objects
  whose destruction invokes a user-provided constexpr destructor (`Consts.cxDtors`); the definition asks less: a defaulted
  destructor is constexpr ([class.dtor]/9), so an object of a polymorphic class whose destructor is defaulted, or of a class
  whose member's destructor is not trivial but defaulted, has constant destruction (its E ends its lifetime and its records
  of the dynamic type, objects whose lifetime began within E); before S58 such an object was destroyed in /4's order (S55's
  [D] took "a destruction that invokes none" to have no effect), and another static object's destructor reading it was
  called undefined (bug fixed, both tools; Clang and GCC agree with the draft's output,
  `term-defaulted-destructor-constant-destruction.cpp`). An object whose destruction is trivial has constant destruction (a
  scalar by /3's first bullet; a class with a trivial destructor, which is defaulted and so constexpr, by the second, its E
  invoking nothing), and its lifetime ends after every destruction (`kill`), as before: /3's place. A `type_info` object is
  never destroyed (component 12), as before.
- [D] The hypothetical destruction on a copy (step 3, `constEvalDestroyCells`, `termCopy`; C++ `termEval`, `termCopy`): a
  fresh constant-mode state from `ConstQuery.ofProgram`; the object an allocation created within the evaluation ("considered
  to start within E"; the subset has no mutable member) with the run-time cells (bit-fields' values as stored, unions'
  records of their active members, the records of the dynamic type with their paths), construction states and const flag, a
  name of it designating it (`State.cresult`, as for an object whose initialization is evaluated); each pointer value's
  allocation converted (`termTarget`): the object itself to the copy; a variable's or a temporary's with static storage
  duration to the outside object of its `Obj` (`termOutside`: `outsideVar`'s, usable or not by the end's tables, its values
  `Consts.vals`' if usable; an object whose type constant evaluation does not know, an anonymous union variable of a
  namespace, a non-usable one of its run-time type), so a destructor that reads another non-usable static object, writes one,
  or calls a non-constexpr function (output included) meets [expr.const.core]/2 and the object has no constant destruction;
  a `type_info` object's to the constant mode's of its type (`constTypeInfo`); a string literal object's to one of the
  constant mode's (`constStr`, one per run-time object); pointers to members as they are. [I] A pointer into any other
  allocation (at termination, one whose storage has ended: an automatic object's) points into an allocation of its type
  without values whose storage has ended: a value not valid in the context of E ([basic.compound]/3, /6), an indirection
  through it undefined (so E is not constant), a comparison of it the machine's ([basic.compound]/6: implementation-defined;
  S53's [I]). The run-time state is not changed; the real destruction is the machine's ordinary `destroyObj` later.
- [D] The outcomes: a core constant expression gives constant destruction; a rule, [implimits]' policy limits included
  (`NotConstant.limit`: a small `--constexpr-steps` or `--constexpr-depth` gives /4's order), gives none; a stop of the
  evaluation (`NotConstant.stops`: the machine's own limits, internal stops and `notYet`) stops the program, not in the
  reference yet, naming the case ("the constant destruction at termination of an object with static storage duration
  ([basic.start.term]/3, [expr.const.defns]/3): ..."). Considered: a stop read as no constant destruction, rejected since it
  would give /4's order where the draft may give /3's.
- [I] (S57's reading confirmed; candidate Core issue) When the property is decided: [expr.const.defns]/3 defines it of an
  object by a hypothetical E, and nothing says when E is evaluated; a constexpr variable's is decided at its declaration
  ([dcl.constexpr]/6), and its values do not change, while an object not usable may be modified by any earlier destructor.
  Read: once, at the start of termination ([basic.start.term]/1: after main returns or std::exit is called, before the
  destructions /3 and /4 order), on each object's values then. Example: `d` holds a pointer to a constexpr `k`, and the
  destructor of an object destroyed first by /4 makes it point to a non-usable `g`; at the start d's E reads `k` (constant), at
  d's own destruction it would read `g` (not), and d is destroyed last (its real destructor then reads `g`, alive until `kill`).
- [I] (step 4; candidate Core issue) The order among objects with constant destruction: /3 sequences each "after the
  destruction of any other complete object with static storage duration", which two such objects cannot both satisfy, and
  /4 does not apply to them. The subset observes the order only through undefined behavior (a destructor reading an object
  after its destruction; such a destructor can read nothing else but objects usable in constant expressions, the object
  itself, and its own locals, and can write only the latter two). Read (`termOrder`): those found at termination that are
  not usable in constant expressions first, then the usable ones with `Program.constDestruction`'s, each group in the reverse
  order of deemed construction: a non-usable one's destructor reads only usable objects, and a constexpr variable's or a
  constexpr reference's temporary's (decided at its declaration) only usable objects declared before it, so no destruction
  constant by its E reads an object destroyed before it. With S55's single reverse order, `R r; D d{5}; constexpr X x{7};`
  with `d`'s destructor reading `x` (whose own constexpr destructor zeroes it) destroyed `x` first and d's real destructor's
  read was undefined. [I] A usable object found at termination (a temporary of type `const D` a potentially-constant
  reference extends, `const D& t = D{2};`) whose destructor reads a usable object constructed after it is still destroyed
  after that object, its read undefined: the draft gives no order to prefer. No policy entry: the draft's text leaves no
  conforming choice to name.
- Bugs of earlier steps found and fixed, in both tools: an object with static storage duration whose destructor is defaulted
  but not trivial (a polymorphic class's, a class's with such a member) was destroyed in /4's order, so `R r; P p;` with
  `R::~R` reading `p.v` or calling `p.f()` was called undefined (as long as the termination pass has destroyed objects by their plans; S55's [D] kept it); and, found
  while mirroring, in the C++ copy a pointer remapped to the copy's allocation could be remapped again where that number was
  also a run-time allocation's (never committed).
- Every earlier outcome, message, layout and log is unchanged (the snapshot of both tools on every program and probe, every
  dialect, both orders and every policy choice, had no difference), no `ub-` program relied on /4's order for such objects,
  and no event, read or schema field is new.

**[D]** (S59) Constant destruction of objects first constructed during termination (section 9.1's S59 [D]).
- [I] (S58's [I] extended; the same candidate Core issue) When the property is decided for a block variable with static storage
  duration first initialized during the destruction of the objects with static storage duration ([stmt.dcl]/3), and for the
  temporaries it extends: the object did not exist at the start of termination, where S58 decides it for the others. Read: when its
  initialization completes (its deemed construction, [dcl.init.general]/21), on its values then, by the same hypothetical
  destruction on a copy of its cells (`termDecide`, `constEvalDestroyCells` on `ConstQuery.ofProgram`; a rule means none, a stop
  stops the program). Considered: when the destruction during which it was constructed completes (where it joins the worklist),
  rejected since that destruction may change the object's values after its initialization, and "decided once, on the values the
  object first has" is S58's reading for the others too. Found ones join `termOrder`'s last groups: not usable in constant
  expressions, then usable (`termGroup`; a constexpr one of `Program.constDestruction` with the usable).
- Whether an object destroyed in those last groups can itself pass through a block variable's declaration for the first time:
  yes, in two ways. (a) Its E passes through the declaration of a block variable usable in constant expressions
  ([expr.const.core]/2.2 allows exactly those: constant-initialized, so a reference, a const integral or enumeration variable,
  or a constexpr one), and its real destruction does too, which constructs it ([basic.start.term]/4: deemed constructed as if
  dynamically initialized, at the first pass): one whose destruction is trivial (a reference, an integer) has no destruction to
  order; a constexpr one with a user-provided constexpr destructor is `Program.constDestruction`'s, group 2, destroyed before the
  rest of that group. (b) Its real destruction takes a path its E did not, E having been evaluated on its values at the start of
  termination (S58's [I]) and an earlier destructor having changed them since, and so first initializes a block variable that is
  not usable, which may have no constant destruction: group 0, already passed, so it is destroyed next, when the destruction in
  progress completes (catalogue `static-constant-destruction-termination-order`, probe 7). Neither is undefined: /5 is about a
  block variable already destroyed, and the object is constructed, so /1 destroys it.
- No event, read or schema field is new; every earlier outcome, message, layout and log is unchanged but those of the program
  that stopped on the reference stop (`later-static-local-ref.cpp`, now `static-local-ref.cpp`: exit 3).

**[D]** (S61) [expr.const.core]/2's bullet "an invocation of a destructor ([class.dtor]) or a function call whose
postfix-expression names a pseudo-destructor ([expr.call]), in either case for an object whose lifetime did not begin within the
evaluation of E": constant evaluation's `whyNot` gives both calls to the machine's constant mode (`NotConstant.constexprCall`,
`Formal/DtorCall.lean`'s `whyNot_dtorCall`, `whyNot_pseudoDtor`; C++ the same), which decides the bullet where it evaluates the
call: an object of an allocation it made for an object whose lifetime did not begin within the evaluation (`outsideOf`, an
outside object, or the unspecified object of a reference not usable, `State.cunspec`) is the new `NotConstant.destruction`
(C++ `NotConst::Destruction`); the invocation of a user-provided destructor is `constDtor`'s (a non-constexpr one `call`), a
defaulted one constexpr ([class.dtor]/9); a second destruction, a read after one, and the block's exit after an explicit call of
a destructor, trivial or not ([I] 9.1), are undefined operations (`NotConstant.operation`). So constexpr functions that destroy a
variant member and make another member active are constant expressions (static_assert, enumerators, constexpr variables), and a
namespace-scope object whose constexpr constructor does it is constant-initialized ([basic.start.static]/2,
`constexpr-dtor-call-order.cpp`); a virtual destructor called through a base class pointer runs the final overrider in the
constant mode as at run time.

**[D]** (S62) [expr.const.core]/2.20, the new-expression bullet: "a new-expression, unless ... the selected allocation function
is a non-allocating form with an allocated type T, where the placement argument ... points to an object that is transparently
replaceable by the object created by the new-expression ..., and the placement argument points to storage whose duration began
within the evaluation of E". `whyNot` gives a placement new-expression to the constant mode (`Formal/PlacementNew.lean`'s
`whyNot_placementNew`), which runs it as at run time (9.1's S62 [D]) and decides the bullet in `placeTarget`: a placement
argument into an allocation of an object whose lifetime did not begin within the evaluation (an outside object, or the
unspecified object of a reference not usable) is the new `NotConstant.placementNew` (C++ `NotConst::PlacementNew`), and so is
every case the run-time machine stops on that the bullet decides, there being no object transparently replaceable by the new
one ([basic.life]/9): another type, a base class subobject (potentially-overlapping, [intro.object]/7), past the end, storage
whose duration has ended, a subobject of an object outside its lifetime (the new object is complete then, [intro.object]/2), a
const complete object; a null placement argument, a const complete object with automatic storage duration ([basic.life]/12) and
a read of an indeterminate value are undefined operations (`NotConstant.operation`). An object under construction or
destruction and a const-qualified allocated type in a subobject's storage stop. So constexpr functions that switch a union's
active member with placement new ([class.union.general]/6), re-create locals, array elements, members and polymorphic objects
are constant expressions, and a namespace-scope variable initialized by one is constant-initialized
(`constexpr-placement-new-constant-init.cpp`). Catalogue: `constexpr-placement-new-const-object` (GCC accepts),
`constexpr-placement-new-const-member` (Clang rejects), `constexpr-placement-new-default-init-write` (GCC rejects),
`constexpr-placement-new-const-modification`, `constexpr-placement-new-base-subobject`,
`constexpr-placement-new-member-under-construction` (Clang and GCC accept).

**[D]** (S63) [expr.const.core]/2.20's first sub-bullet and /2.21: "a new-expression, unless either the selected allocation
function is a replaceable global allocation function ... and the allocated storage is deallocated within the evaluation of E,
or ..." and "a delete-expression, unless it deallocates a region of storage allocated within the evaluation of E". `whyNot`
gives both nodes to the constant mode (`Formal/NewDelete.lean`'s `whyNot_newObj`, `whyNot_deleteObj`), which runs them as at
run time (9.1's S63 [D]); [expr.new]/15: the call of the allocation function "is always omitted", the constant mode's
allocation being the implementation's storage. At the end of the evaluation (`constEvalCall`, `constEvalObj`,
`constEvalDestroy`, the termination pass's `constEvalDestroyCells`) an allocation of dynamic storage duration that is still
live makes it `NotConstant.newStorage` (`leaked`; C++ `Machine::leaked`), before the result is read, so `static_assert(f() ==
3)` holds for `f` with a `new`/`delete` pair, `constexpr int* p = new int;` and a constexpr function returning without its
`delete` are ill-formed, and a namespace-scope `int* p = new int(4);` is dynamically initialized (`new-dynamic-init-order.cpp`).
A delete-expression whose operand points into an allocation that is not of dynamic storage duration (an object with static or
automatic storage duration, created within the evaluation or outside it, a temporary, a string literal object) is
`NotConstant.deleteStorage`, decided before the run-time checks ([D]: the bullet asks of the region of storage, which is known
before the operand's object is examined; every allocation of dynamic storage duration in the constant mode was made within the
evaluation, `Consts` holding no pointer into one); the other undefined cases (twice, past the end, a member, a base class
subobject without a virtual destructor, [class.dtor]/18) are `NotConstant.operation`. **[I]** (docs/UNCLEAR.md) A
delete-expression of the null pointer value deallocates no region of storage, so by the letter of the bullet it is
`NotConstant.deleteStorage` (catalogue `constexpr-delete-null-pointer`: Clang and GCC accept it; candidate Core issue). A result,
or a constituent value of a class result, pointing into an allocation of dynamic storage duration (one deallocated: one still
allocated is `newStorage` first) is `NotConstant.dynamicResult` ([expr.const.init]/2, /3: an object with dynamic storage
duration is never constexpr-referenceable); this draft has no invalid pointer value for it ([basic.compound]/6), so
[expr.const.const]/4 does not apply (S53's [I]). An indirection through such a pointer is undefined (`NotConstant.operation`),
its comparisons implementation-defined and constant (S53's [I]; Clang and GCC agree, `constexpr-new-dangling-compare.cpp`). At
termination (S58's pass) a pointer value into a still allocated object of dynamic storage duration in an object whose constant
destruction is decided stops, naming the case: the constant mode does not represent such an object as one whose lifetime did not
begin within the evaluation (`later-new-termination-constant-destruction.cpp`). Catalogue: `constexpr-delete-null-pointer`
(Clang and GCC), `constexpr-delete-base-non-virtual` (GCC accepts).

**[D]** (S64) The array forms: `whyNot` gives `TExpr.newArray` and `TExpr.deleteArray` to the constant mode
(`Formal/NewArray.lean`'s `whyNot_newArray`, `whyNot_deleteArray`), which runs them as at run time (9.1's S64 [D]): an array
allocation made within the evaluation and still live at its end is `NotConstant.newStorage`, an array delete expression of
storage not allocated within it `NotConstant.deleteStorage`, the mismatched forms (`delete` of an array new-expression's
pointer, `delete[]` of a non-array one's) and the other undefined cases `NotConstant.operation`, reads past the end and of
indeterminate elements the machine's existing cases. A bound that is itself a potentially evaluated core constant expression
with an invalid value makes the program ill-formed at semantic analysis ([expr.new]/8's first sub-bullet), even in a branch
never evaluated; **[D]** (docs/UNCLEAR.md, reading (a)) a bound that is not one by itself but has an invalid value in a constant
evaluation (`new int[n]` with `n` a parameter of a constexpr function) makes the new-expression throw: where no definition of
`std::bad_array_new_length` is reachable (the implementation's `<new>` not included before the point, `Consts.badArrayNewLength`)
it is `NotConstant.badArrayNewLengthUnreachable` ([expr.const.core]/2's "a ... new-expression that would throw an exception where
no definition of the exception type is reachable"), otherwise `NotConstant.badArrayNewLength` ("a construction of an exception
object" no handler of the evaluation destroys), and within a try block of the evaluation a stop (slice 4, as `constThrow`; GCC
16 accepts such a handler, `tests/unclear/expr-new-8-constant-evaluation.2.cpp`). Catalogue: `constexpr-delete-array-base` (GCC
accepts a `delete[]` through a base class), `constexpr-new-array-char-runtime-bound` (GCC rejects, or stops with an internal
compiler error on, an array of char with a run-time bound and fewer initializers).

**[D]** (S65) The nothrow and alignment forms are replaceable global allocation functions ([new.delete.single]/4, /9, [new.delete.array]/4, /8: "This
function is replaceable", [replacement.functions]), so [expr.const.core]/2's new-expression bullet allows them as `operator
new(std::size_t)`, and `whyNot` gives the generalized nodes to the constant mode as before (`Formal/NewDelete.lean`'s and
`Formal/NewArray.lean`'s `whyNot_*` restated for the plain forms; the extra fields are matched by `..`). An invalid bound with a
nothrow form gives the null pointer value, a value, not [expr.const.core]/2's exception bullets (no exception object is
constructed: /8.2.1), so `static_assert(f(-1) == 1)` for `new (std::nothrow) int[n]` holds (catalogue
`constexpr-nothrow-new-array-invalid-length`: GCC rejects it). Storage of an aligned form can be deallocated within an evaluation
by no delete-expression of the subset (undefined, `NotConstant.operation`; catalogue `constexpr-aligned-new-delete`: GCC accepts)
nor by an explicit call of a deallocation function (not constexpr, and a stop in the subset), so such an evaluation is never
constant: it leaks (`NotConstant.newStorage`) or is undefined. A copy of an object of an empty class reads no scalar, so it is
constant whether or not the object is usable in constant expressions (`Consts.copyOf`, the machine's `readAt`; before S65 both
tools called `constexpr E c = e;` for a const `e` ill-formed, Clang and GCC accept it; `constexpr std::nothrow_t c =
std::nothrow;`).

**[D]** (S66) Array placement new-expressions of `operator new[](std::size_t, void*)` in the constant mode: the non-allocating form
is allowed by [expr.const.core]/2's new-expression bullet when "the placement argument to the new-expression points to an object
that is transparently replaceable by the object created by the new-expression or, if T is an array type, to the first element of
such an object, and the placement argument points to storage whose duration began within the evaluation": `placeArrayTarget`
accepts a pointer to such an array object or to its first element, and every other placement argument, and storage from outside
the evaluation, is the bullet (`NotConstant.placementNew`, S62's). An array of no elements is never allowed: no object is
transparently replaceable by it (none of its type has storage it exactly overlays, [basic.life]/9), so the bullet applies
(catalogue `constexpr-placement-new-array-no-elements`: Clang and GCC accept). An invalid bound gives the null pointer value, a
value, as a nothrow form's (catalogue `constexpr-placement-new-array-invalid-length`: Clang and GCC reject). The storage of an
array new-expression of the evaluation a placement array new-expression reused is deallocated by an array delete expression of
either pointer (9.1's S66 [I]); a leak is S63's bullet. Clang rejects every such new-expression whose placement argument points
to the first element ("placement new would change type of storage", catalogue `constexpr-placement-new-array`) and accepts one
pointing to the array object itself (`tests/run/constexpr-new-array-placement-array-pointer.cpp`); GCC accepts an array of
another bound in place of an array (catalogue `constexpr-placement-new-array-other-bound`).

**[D]** (S67) Calls of the replaceable global allocation and deallocation functions by their operator-function-ids are
invocations of functions that are not constexpr ([new.delete.single], [new.delete.array] declare none `constexpr`): `whyNot` gives
`call` for `TExpr.allocCall` (`Formal/AllocCall.lean`'s `whyNot_allocCall`), a rule ([expr.const.core]/2), so a constant
expression that calls one is not one, ill-formed where one is required (static_assert-declarations, constexpr variables,
enumerators), a namespace-scope variable so initialized dynamically initialized; the machine's constant mode, meeting one in a
constexpr function's body, gives the same (`notConst .call`), `operator delete(nullptr)` included. Clang 21 and GCC 16 reject
all of them in static_assert-declarations and constexpr variables (Clang's note: "cannot allocate untyped memory in a constant
expression"); in an enumerator Clang folds the call as a GNU extension, which `-pedantic-errors` rejects. The non-allocating
deallocation functions, <new>'s constexpr definitions, are ordinary constexpr calls; an explicit call of a non-allocating
allocation function stops at semantic analysis (9.1's S67 [D]; since S70 the entry below).

**[D]** (S70) An explicit call of a non-allocating allocation function in the constant mode is the invocation of <new>'s constexpr
definition (`whyNot`'s rule `Env.callWhy`, `Formal/AllocCall.lean`'s `whyNot_nonAlloc`), and its value is the argument: during
constant evaluation it creates no object ([intro.object]/16; `nonAllocCall_const`). [expr.const.core]/2's conversion bullet then
decides its result's use: converting it from `void*` is constant only to a type similar to the object the argument points to
(`voidPtrOk`, before S70 not checked at all: the constant mode converted a `void*` to any object type, so an `int` read through
`unsigned*` was constant). Clang 21 and GCC 16 agree on every probe (`constexpr-operator-new-non-allocating-call.cpp`, the two
`ill-constexpr-operator-new-non-allocating-*.cpp`), but GCC accepts the conversion to a type pointer-interconvertible with the object
pointed to (catalogue `constexpr-void-pointer-interconvertible-member`).

**[D]** (S72) The constant mode follows the machine (9.1's S72 [D]): the defined uses of an indeterminate or erroneous value of an
unsigned ordinary character type are no undefined or erroneous operations, so `unsigned char d = c;` for an automatic `c`, `d = *p`
for `p = new unsigned char`, the conditional, comma, cast, parameter and returned value forms and the memberwise copy of a class with
such a member are constant ([expr.const.core]/2); every other use is `NotConstant.operation`. A result holding one is no constant
expression ([expr.const.const]/4 names indeterminate and erroneous values alike): `resultVal` of `Val.unset` and `objVals` of a
cell without a value give `NotConstant.erroneousResult` (its message names the erroneous case; one rule), so a constexpr variable
so initialized is ill-formed and a variable with static storage duration dynamically initialized; the folded form needs no
literal for such a value. `termCopy` copies the cells and `Alloc.indet`, so the termination pass sees the marks. Clang 21 and GCC 16
reject every read of an uninitialized object in constant evaluation (catalogue `constexpr-unsigned-char-indeterminate-use`), Clang
also the memberwise copy and a discarded cast (`constexpr-unsigned-char-indeterminate-member-copy`), and GCC accepts the copy of an
indeterminate `int` member (`constexpr-trivial-copy-indeterminate-member`) but rejects a union's copy of an indeterminate member
(`constexpr-union-copy-indeterminate`).

**[I]** (S75, docs/UNCLEAR.md) [expr.const.core]/2's bullet on "a dynamic_cast or typeid expression on a glvalue that refers to an
object whose dynamic type is constexpr-unknown" is read for the casts whose result depends on the dynamic type ([expr.dynamic.cast]/6
to /10's run-time check, `TExpr.dynCast`, `TExpr.dynCastRef`, and `typeid` of a polymorphic glvalue, S50's `dynUnknown`): a cast
whose result is its operand or its base class subobject (/3, /4; `TExpr.dynCheck`, 9.1's S75 [D]) is its operand to the pure
evaluators (`constPtr_dynCheck`, `whyNot_dynCheck`), so `static_assert(dynamic_cast<S&>(s).f() == 1)` for a reference parameter `s`
is constant, as Clang and GCC give it (candidate Core issue against the letter). The machine's constant mode runs the check of 9.1's
S75 [D] on objects created within the evaluation: one outside its lifetime there is the undefined operation bullet
(`NotConstant.operation`); an object whose lifetime did not begin within the evaluation is within it ([expr.const.core]/9's specific
instance).

**[I]** (S86; docs/UNCLEAR.md's [dcl.fct.def.default]/3, [class.dtor]/9 entry) A special member function explicitly defaulted after its
first declaration is constexpr only if declared `constexpr`, every declaration then saying so ([dcl.fct.def.default]/3 and its note,
CWG2570's intent; [dcl.constexpr]/1), not by [class.dtor]/9's "A defaulted destructor is a constexpr destructor" or [class.default.ctor]/4's
and [class.copy.ctor]/13's "The implicitly-defined ... constructor is constexpr": `CtorInfo.constexpr`, `AssignInfo.constexpr` and
`ClassInfo.dtorConstexpr` are the class's declaration's, so `Env.callWhy` calls one without the specifier not constexpr, such a
destructor keeps the class out of `Env.literal` and in `Consts.userDtors` (Clang and GCC agree). Declared `constexpr`, the constant mode
runs it as any constexpr special member (`constCtor`, `constDtor`, `constMember`: the implicit definition at its point, `Env.defined`).

**[D]** (S85) The constant mode's result object of a class prvalue (`Eval.constEvalObj`; C++ `lang::constEvalObj`) begins with the
padding state of the storage the folded initialization runs in at run time (`Eval.resultPad`): zero for a variable with static storage
duration (`run`'s allocations: namespace scope, static data members, block variables declared `static`; [basic.start.static]/2 with 9.1's
S81 [I]), erroneous for one with automatic storage duration (`exec`'s `.decl`, [basic.indet]/1), not known for a temporary a reference
extends (the machine's `.extend` allocation: CWG1634 leaves its storage duration open) and without an object. Beside the constituent
values the boundary returns the padding states the initialization gave the subobject's bytes (`subRange`: a base class subobject's
non-virtual part), by their offsets from it (`Eval.foldedPads`): each byte a range of the allocation's `Alloc.pads` holds, with its
state (`padAt`), coalesced (`coalescePads`); a byte no range holds is in none (the initialization did not replace it), and `none` where
the machine does not know the allocation's padding (`padKnown`) or beyond 65536 bytes. The hook `Env.constObjHook`, `Env.constObjCall`
carry them, `Env.foldValue` gives them to `Env.foldObject` (9.1's S85 [D]); `Env.constStopInit` ignores them. The bytes an
initialization did not change keep, at run time, what the storage has then (so a wrong guess of the initial state can only make a union's
`padMaybeZero` give not known, never a false state: the only state the initial one decides there); nothing else reads the constant mode's
padding (a read through `char` or `unsigned char` in a constant expression stops, S80). `Consts`, `constInit`, `Env.storeConst`, `termCopy`
and constant destruction need nothing new (a folded form's last step is a mark to them; `termCopy` copies `Alloc.pads` only where
`padKnown`, S82). **[I]** (docs/UNCLEAR.md's [dcl.constexpr]/4, [basic.indet]/1 entry) the padding bits of an automatic constexpr object
are what its initialization leaves in its storage, as for the equivalent run-time initialization ([dcl.constexpr]/4): erroneous where no
zero-initialization replaced them (a user-provided constexpr constructor, `return S{{}, 2};`, `e{}` of an aggregate member), zero after
a value-initialization's; not something the constant evaluation fixes (Clang's constant image has zero padding, GCC -O0 the stack's
bytes; a binary cannot tell an erroneous value). **[I]** (docs/UNCLEAR.md's [class.copy.elision]/1 entry) the initializer of a constexpr
variable is "a context requiring a constant expression", so the constant mode performs no copy elision: `S s = S(); return s;` copies
the local into the variable, whose padding stays erroneous (9.1's S81 [I] on memberwise copies).

### 9.3 Nondeterminism in reference mode

A **chooser** `ρ` resolves every unspecified choice. It assigns each allocation
an address at creation, with distinct live allocations not overlapping. Pointer
comparisons whose result is unspecified are computed from those addresses, so
repeated comparisons agree ([expr.eq]/3). It also orders the evaluations the draft leaves
unsequenced or indeterminately sequenced; in the language subset that part of `ρ` is the
policy's order, which semantic analysis writes into the typed tree (section 14). `e_ρ` is the
resulting execution, and `e_ρ` is in `Exec(M_π, P, i)`.

### 9.4 Angelic rules

**[D]** [intro.object]/13 (implicit object creation) and
[expr.reinterpret.cast]/5 (integer to pointer): the result is an unspecified
choice among those "that would result in the program having defined behavior";
if none exists the behavior is undefined.

Let `G` be the set of all choices and `ok(g)` mean the rest of the execution is
defined under choice `g`. The draft's rule is: pick any `g` with `ok(g)`; UB iff
no such `g`.

**[I]** Operational approximation, after PNVI-ae-udi **[P]** generalized to any
number of candidates:

```
state: a candidate set K, initially K_0 superset of { g | ok(g) }
each later operation o:  K := { g in K | o is defined under g }
report UB when K = {}
K_0 for integer-to-pointer = obj pointers into exposed live allocations at that address
exposure: any pointer-to-integer conversion, and any integer read of pointer fragments
```

**Lemma A1 (no false reports) (proved, `Formal/Angelic.lean`).** If `K_0` contains every `g` with `ok(g)`, then
`K = {}` implies no `g` satisfies `ok(g)`.

**Not claimed.** Completeness: `K != {}` at the end does not imply some single
`g` is consistent with every operation jointly when operations constrain
different choices at once, and `K` is capped by a policy limit. Missed
undefined behavior is possible.

**[I]** (S67; superseded since S68 for accesses, conversions, arithmetic and placement new-expressions at the start of such
storage, which the S68 [I] below chooses instead of stopping on: what follows is S67's state) The subset's approximation then of
implicit object creation ([intro.object]/13, /14, /16; in this draft /13
creates, /14 produces "a pointer to a suitable created object", /16 lists the operations) is coarser than the candidate sets
above: the storage a call of a replaceable allocation function returns holds no object (9.1's S67 [D]), and every operation whose
definedness depends on which objects were created there, or which of them the pointer points to, stops as not in the reference
yet: an access (`liveAlloc`'s `noObjStop`), a conversion of the pointer from `void*` to an object type (`fromVoid`), pointer
arithmetic from the object a placement new-expression created at the start of such storage that leaves it (`inCallStorage`), a
conversion to a type no object of which is pointer-interconvertible with that object, a delete-expression while it holds no object,
an explicit call of a non-allocating `operator new` form. What remains is defined for every choice (operations that read no
object: comparisons, copies, `void*` conversions, deallocation, a placement new-expression creating the first object) or undefined
for every choice (a deallocation function's preconditions, which are about the block and the call, not the objects; uses after
deallocation, [basic.compound]/6; [expr.delete]/2 for an array delete expression), so Lemma A1's direction holds trivially: no
undefined behaviour is reported that some choice would make defined, `K` never being narrowed (a stop is not a report). The one
reading taken without a stop is that the pointer converted after the first object's creation points to it (9.1's S67 [I],
docs/UNCLEAR.md), which every choice that creates an object of its type there gives. A placement new-expression's own invocation
of `operator new(std::size_t, void*)`, which /16 makes implicitly create objects too, is still taken to create none (S62's model,
the empty set, docs/UNCLEAR.md). What the candidate-set rule would need: byte-level storage (bytes with provenance, the
object representations of [basic.types.general]/4), so that a candidate set of implicit-lifetime objects (`K_0`: every set of
implicit-lifetime objects that fits the region, with every pointer to an object at its start) can be narrowed by each access's
type and offset, arrays of `unsigned char` and `std::byte` providing storage ([intro.object]/3), `std::memcpy`, `std::launder`, and
a policy limit on `K`; then the accesses this slice stops on run, and S66's stops on objects of other types in an object's storage
too (CLAUDE.md "Next").

**[I]** (S68) Implicit object creation in the storage of an allocation function call (9.1's S68 [D]) as a narrowing of the
candidate set: `K_0` is every set of implicit-lifetime objects at the storage's start that fits it, with every pointer to one of
them at its start ([intro.object]/13, /14). The first operation whose definedness depends on the set, through type `T`, restricts
`K` to the sets with an object of type `T` (or one it is type-accessible through) at the start; the machine represents that
restriction by one member, the maximal array of `T`, which is the most permissive for every later operation through `T` (its
arithmetic range is the largest, its elements are every `T` there can be), and every later operation that the chosen member makes
undefined is either undefined for the whole restricted `K` (uses after deallocation, [basic.compound]/6; a zero-size request's
indirection, [basic.stc.dynamic.allocation]/2; arithmetic beyond the storage; a read of an indeterminate value, [basic.indet]/2;
[expr.delete]/2 without a new-expression; a type no object at the start can be type-accessible through, `unrelatedAt`) or stops
(another type that some member of `K` would allow; a placement new-expression of another type over a live object; a
delete-expression of an implicitly created object a placement new-expression may have replaced; unions whose active member the
creation would decide). So Lemma A1's direction holds: no undefined behaviour is reported that some choice of implicitly created
objects would make defined. A choice in hindsight (`implicitAround`: the scalar a placement new-expression created first becomes
the first element of an implicitly created array when arithmetic needs it) is a member of `K` too, the call having created the
array and the new object its element by [intro.object]/2. What it does not cover (stops, CLAUDE.md "Next"): since S69 objects of
other types and at offsets in an object's storage are created (9.1's S69 [D]: a placement new-expression over a live implicitly
created object, `implicit-object-placement-other-type-live.cpp`, ends it, any choice's object there ending too, and one at an offset
in the array chosen, `operator-new-placement-offset.cpp`, ends the elements it overlaps, which no choice of `K` could keep within
their lifetime but an array of unsigned char providing storage, which a char array chosen first excludes), but arrays of `unsigned
char` and `std::byte` creating objects implicitly at the beginning of their lifetime ([intro.object]/16), object representations
through `unsigned char`, the second type a program uses at the start when the first choice excluded it but `K`
did not (since S71 revised where only the start used the first choice, the S71 [I] below), `std::launder`, the non-allocating form called explicitly (since S70 the S70 [I] below), implicit object creation by anything but
an allocation function call; and S67's [I] on a placement new-expression's own invocation of `operator new(std::size_t, void*)` (the empty set)
stands. [I] (docs/UNCLEAR.md) An aggregate whose destructor is deleted on its first declaration is an implicit-lifetime class by
[class.prop]/8 (its destructor is not user-provided, [dcl.fct.def.default]/5), against the informative example of
[ub:intro.object.implicit.pointer]; Clang and GCC agree. [I] (docs/UNCLEAR.md, not decided in S68) whether implicit object creation
can create a union with an active member ([intro.object]/13 against [basic.life]/2's list): the machine stopped where the readings
differ. **[I]** (S69, docs/UNCLEAR.md, decided) It cannot: [basic.life]/2's list of the ways a union member's lifetime begins is
exhaustive and names [obj.lifetime], whose `std::start_lifetime_as` is an implicit object creation of its own, and not
[intro.object]/13's; an `int` created in the storage of an inactive member of the union, which is within its lifetime, would be that
member by [intro.object]/2, whose lifetime [basic.life]/2 does not begin, so no member of `K` has an active member. So `K` restricted by
an access or member function call through a member before any member is active is empty: undefined (`implicitActive`;
`ub-implicit-object-union-pointer-write.cpp`, before a stop), an assignment nominating the member making it active as anywhere
([class.union.general]/5).

**[I]** (S70) Implicit object creation by an explicit call of a non-allocating form (9.1's S70 [D]) as a narrowing of `K`: `K_0` is
every set of implicit-lifetime objects in the region (the size argument's bytes at the argument) with every pointer to one of them
at its start, the empty set with the argument included ([new.delete.placement]/2). Nothing is chosen at the call, so no lifetime ends
there: each member of `K_0` is still possible after the call. The first operation through type `T` on the result restricts `K` to the
members under which it is defined: the empty set where the object the argument points to (or one pointer-interconvertible with it)
gives it defined behavior, the machine's choice then; such a member of `K` leaves every later operation through a type
type-accessible to that object defined exactly as it is on the object itself (an object of that type created over it would
transparently replace it with the same bytes, [basic.life]/9, [basic.indet]/1, so no member of `K` makes such an operation defined
that the empty set does not), and every later operation it makes undefined either is undefined for every member (an operation through
another type: under the empty set it is not type-accessible, and under any member creating an object of that type the earlier
operation through `T` would access an object outside its lifetime or not type-accessible, the two objects overlapping without one
nested within the other, [intro.object]/9; `ub-operator-new-non-allocating-two-types.cpp`) or stops. Otherwise `K` is restricted to
members with an object of `T` at the start, represented by the maximal array of `T` (S68's argument), created only where its values
are determined without the bytes' representation (every byte indeterminate, or every one erroneous); the overlapped elements' lifetimes
end as under every such member ([basic.life]/2), so a later use of them is undefined for all of the restricted `K`. Undefined is
reported only where `K` is empty (no object of `T` fits, can be created, or is aligned there for every root address); everything else
stops. So Lemma A1's direction holds. A placement new-expression's own invocation of the non-allocating form keeps S62's empty set:
whatever the invocation created in the region, the new-expression's object reuses that storage at once ([basic.life]/2) or becomes
the created objects' subobject ([intro.object]/2), and no pointer to them is ever produced, so no later operation's definedness depends
on them and every member of `K` agrees with the empty set (docs/UNCLEAR.md's [intro.object]/16 entry). **[I]** (S70, docs/UNCLEAR.md)
[intro.object]/16's first sentence, an operation that begins the lifetime of an array of `unsigned char` (an automatic, static or
member array, `new unsigned char[n]`'s array, whose allocation function's invocation creates objects too, the new-expression's result
pointing to the array's first element): the empty set. A pointer obtained by `static_cast` through `void*` from the array or an element
still points to the element ([expr.static.cast]/12: an object created in the array is nested within it, [intro.object]/4, not
pointer-interconvertible with the element, [basic.compound]/5), so an access through another type is undefined under every member of
`K` (the element is not type-accessible through it, or a created object ended its lifetime), and a created object could be reached only
through `std::launder`, `std::memcpy` or `std::bit_cast`, outside the subset, or a later non-allocating call, which creates its own
(above); any member but the empty set only ends element lifetimes, so it makes no operation defined that the empty set does not
(`ub-type-access-unsigned-char-array-element-as-int.cpp`). What S70 does not cover (stops, CLAUDE.md "Next"): object representations
(a created object over bytes with values; `char` and `unsigned char` on other scalar types; pointer arithmetic through them), a region
elsewhere than in an array of unsigned char or with region objects in it, a non-allocating call on storage an allocation function call
returned holding objects, and the remaining stops of S68 and S69.

**[I]** (S71) The choice beyond the first maximal array, as a narrowing of `K` (9.1's S71 [D]). *Subobjects not of
implicit-lifetime types*: no member of `K` has an object of such a type that implicit object creation created ([intro.object]/13
creates "objects of implicit-lifetime types"; its note: their lifetimes are not started as subobjects), and no reference member's
lifetime begins without its initialization ([basic.life]/3), so every member of `K` with the enclosing object leaves them outside
their lifetime until a placement new-expression creates one, which [intro.object]/2 makes the subobject: the uses the machine calls
undefined are undefined under every member, and the ones it allows (the other members, a placement new-expression there) are defined
under the member it represents (docs/UNCLEAR.md's [intro.object]/13, [basic.life]/3 entry). *Arrays of classes that are not
implicit-lifetime classes*: arithmetic through `S*` restricts `K` to sets with an array of `S` at the start ([expr.add]/4, /6), each
such array with no element within its lifetime; the maximal one is the most permissive (every arithmetic any member allows is
defined in it, and an element is what an `S` there can be, outside its lifetime until created), as S68's argument. *A placed class
object as the first element*: the call's `K` holds the maximal array of the class with the new object its first element by
[intro.object]/2 (the array within its lifetime, the storage exactly overlaid, the same type), so `classAround` is a member, the most
permissive for arithmetic, and every operation before the arithmetic means under it what it meant (the object is the same). *The
revision*: before it, every operation used only the start (no pointer but the start designated an element of the array of `E`
chosen first, `Alloc.arith`), so the operations were accesses and pseudo-destructor calls through `E` or a type `E` is
type-accessible through to the object at the start, comparisons and differences of the start pointer; each is defined, with the same
values, under the member with the maximal array of `U` whose object of type `E` (or type-accessible through `E`) at the start is
pointer-interconvertible with its first element ([basic.compound]/5; [intro.object]/14's "suitable created object" may then be that
object, docs/UNCLEAR.md's [intro.object]/14 entry), so that member is in the `K` the operations so far left, and it makes the current
operation defined: Lemma A1's direction holds, the machine reporting undefined only where the restricted `K` is empty (S68's cases,
`unrelatedAt`), stopping where it cannot represent the member (arithmetic used the array; a placement new-expression created the
first element; a class or array chosen first). *The delete-expression*: under every member of `K` the first element a placement
new-expression created is the object that new-expression created (the array's element, or the single object it transparently
replaces), and every member gives the same destructor call and the same deallocation (the block's start, the object's size), so the
outcome does not depend on the member and no revision is needed (docs/UNCLEAR.md's [expr.delete]/2 entry, S71). *The downcast*:
[expr.static.cast]/11 is defined only where the start holds an object of the derived class whose base class subobject the pointer
points to, so `K` is restricted to members with one, the maximal array of the derived class representing them. What S71 did not
cover: since S72 the uses of an indeterminate `unsigned char` value [basic.indet]/2 allows, since S73 the rest (the S73 [I] below).

**[I]** (S73) The choice at an array-to-pointer conversion and after arithmetic, as a narrowing of `K` (9.1's S73 [D]). *The
conversion* ([conv.array]/1, docs/UNCLEAR.md): it is defined only where an object of a type similar to the glvalue's, `T[n]`, is at
the start, so it restricts `K` to members with one, as an access does. Holding no object, the maximal array of `T[n]` represents them:
every pointer arithmetic on a `T(*)[n]` that some member allows is defined in it, and from the result, a pointer to an element of an
array of `n` elements, arithmetic is limited to that array under every member ([expr.add]/4), so it is the most permissive. Holding
objects, the object of `T[n]` found at the start is the one every member has there (two objects at one address are nested,
[intro.object]/10); the revision is S71's argument (only the start was used); the placed scalar's or class object's array is S68's and
S71's choice in hindsight, a member of the call's `K`. *`kEmpty`*: an operation through `U` at the start needs an object of `U` there
(type-accessible through `U` for an access, [basic.lval]/11; similar for arithmetic, [expr.add]/6, and the conversion); the earlier
operations needed an object of `H` there (an implicitly created array's element type, or the object a placement new-expression
created) and, where arithmetic or indirection used `need` > 1 elements, that object as the first element of an array of at least
`need` objects of `H` ([expr.add]/4; [basic.compound]/3: a pointer past the end of an object is not a pointer to the next). All
these objects are within their lifetimes at once (implicitly created ones from the call on; a placed one ended every object it is not
nested within, [basic.life]/2), and two such objects at one address are nested one within the other ([intro.object]/10; the
exceptions, subobjects of zero size, potentially non-unique objects and arrays of unsigned char providing storage, [intro.object]/3,
excluded: `kEmpty` gives no answer for empty classes, character types or arrays of them, and dynamic classes), so the objects at the
start form a chain, each at offset 0 of the next (`startChain`): either `U` is at the start of `H`, or `H` (or an array of at least
`need` of them) is at the start of `U`. Where neither, `K` is empty, and the machine reports undefined behavior with Lemma A1's
direction; where either may hold, a member of `K` exists that the machine does not represent (`reviseCase`: pointers into the old
array, or locations within a class chosen first), and it stops. `need` counts only what the machine saw through pointers at the
array's own level, a lower bound, which can only make `kEmpty` answer less often. *Arithmetic at the start of a placed object*: the
object of the pointer's type among the placed object's `startObjs` is the only one of that type at the start under every member (an
implicitly created object containing the placed one has it as a subobject at offset 0, [intro.object]/2, so the chain is the same
below it), so arithmetic from it is the arithmetic on that object. *After a reuse*: [basic.life]/2 ended every implicitly created
object the first placed object was not nested within, and a later placed object of another type is nested within no implicitly
created array of its type, so it is a complete object for arithmetic (the S68 bug fixed). *Another type after a placed class*: under
every member of `K` with S71's array, a placement new-expression of another type in its storage ends the elements and the array it
overlaps ([basic.life]/2; S69's reading for the array's other elements, not decided, a stop); under the members without the array the
placed object is a complete object the new object does not overlap where it lies beyond it, so an access to the placed object stays
defined (not reported). What S73 did not cover (stops, CLAUDE.md "Next"): a revision after arithmetic where `K` keeps a member, and of
a class or array chosen first; an array-to-pointer conversion at the start of a non-allocating call's region (since S74, the S74 [I] below); S69's and S70's stops.

**[I]** (S74) The array-to-pointer conversion at the start of a non-allocating call's region, as a narrowing of the call's `K`
(9.1's S74 [D]; S70's and S73's [I]s extended). The conversion is defined only where the glvalue designates an object of a type
similar to `T[n]` ([conv.array]/1), and the glvalue's pointer is the call's result converted from `void*` ([expr.static.cast]/12):
under the empty set, the argument itself, so an object of a type similar to `T[n]` pointer-interconvertible with what it points to
(the machine's choice where one is there: the conversion is then defined, and every later operation is S70's empty set); under a
member creating objects, a pointer to a suitable created object at the region's start ([intro.object]/14). Where the empty set gives
none, `K` is restricted to members with an object of `T[n]` at the start, which the maximal array of `T[n]` represents (S73's argument:
every arithmetic on a `T(*)[n]` some member allows is defined in it, and from the result arithmetic is limited to the first element's
`n` elements under every member, [expr.add]/4); the machine creates it only where S70 creates objects (within an array of unsigned
char providing storage whose bytes are all indeterminate or all erroneous), so the overlapped elements' lifetimes end as under every
such member ([basic.life]/2). Undefined is reported only where `K` is empty: the empty set gives no such object and no object of `T[n]`
fits in the region, can be created there (an array type is an implicit-lifetime type, [basic.types.general]/8, but `createsAlive`
asks its elements' lifetimes to begin, S71: an array of a class that is not an implicit-lifetime class stops) or is aligned there for
every root address; after the empty set was chosen for an earlier operation through `U`, S70's argument (an operation the empty set
makes undefined is undefined under every member or stops) applies to the conversion as to any operation through another type: the
earlier operation needed the pointer to designate an object type-accessible through `U`, and no conversion from `void*` takes that
pointer to an array of another type unless the object is pointer-interconvertible with one, which the empty set's search covers;
`viewDecay`'s own branch reports undefined only where `kEmpty` (S73's chain argument, [intro.object]/10) holds of the argument's object.
So Lemma A1's direction holds. *Base class subobjects and bit-fields in reused storage* are no narrowing of a `K`: the walks decide
which objects the draft's [basic.life]/2 ends, the two S74 [I]s of 9.1 reading "the storage which the object occupies" for a base
class subobject (its non-virtual size; zero for an empty one, which then is S69's undecided subobject, a stop), every report of
undefined behavior they lead to being one under either reading (an access to an object some byte of whose storage was reused, or
within it). What S74 does not cover (stops, CLAUDE.md "Next"): S73's two revisions; S69's other stops (a region beyond the complete
object, the partly reused subobject, the alignment of an array of unsigned char); S70's other stops (a region outside an array of
unsigned char, in storage holding objects, in an array new-expression's array, a base class subobject as the argument); object
representations.

**[I]** (S75) A `dynamic_cast` whose result is its operand (9.1's S75 [D]) is an operation whose definedness depends on the objects
implicit object creation created at the start of storage an allocation function call returned holding no object ([intro.object]/13:
"if doing so would result in the program having defined behavior"): [expr.dynamic.cast]/7 asks the operand to point to an object of
its class within its lifetime, so `K` is narrowed to members with an object of the class at the start, the machine's choice for
the class (`startPtrAs`, S68's `implicitChoose`, the maximal array of it, the operand its first element); undefined is reported only
where `K` has no such member: the class is not an implicit-lifetime class ([class.prop]/8; a polymorphic class never is), so no member
creates an object of it (`ub-implicit-object-dynamic-cast-not-implicit-lifetime.cpp`), as S71's static_cast to a derived class. So
Lemma A1's direction holds (`implicit-object-dynamic-cast.cpp`). *Non-allocating calls in arrays array new-expressions created* (9.1's S75
[D]): S70's [I] applies unchanged, the array being an array of unsigned char providing storage within its lifetime whose bytes are all
indeterminate; the alignment verdicts that report undefined behavior (`alignCase` 1) use the policy's start, which for every object
that fits meets the draft's guarantee and gives the same verdict (`alignCase_draft`), so no report rests on more than the draft
guarantees. What S75 does not cover (stops, CLAUDE.md "Next"): S70's stops that need object representations (values in the bytes, a
region outside an array of unsigned char) or where objects are already placed in regions of the array, a base class subobject as the
argument; S73's two revisions; S69's other stops.

**[I]** (S76) Non-allocating calls at base class subobjects, beside placed objects and over bytes with values (9.1's S76 [D]) as
a narrowing of S70's `K`. *The empty set* is chosen only where the object it designates is within its lifetime: an operation on an
object outside its lifetime is undefined ([basic.life]/7, /8), so the empty set gives it no defined behavior, and before S76 choosing
it there reported undefined behavior that a member creating an object of the type, which the old object is transparently
replaceable by, made defined (the S70 bug). *Creation over objects*: the first operation through `T` that the empty set leaves
undefined restricts `K` to members with an object of `T` (or one it is type-accessible through) at the region's start; every such
member creates an object whose storage overlaps the first `sizeof(T)` bytes, so every object within its lifetime that overlaps them
and that the created object is not nested within ends its lifetime under every such member ([basic.life]/2; nested only within an
array of unsigned char providing storage and the objects it is within, [intro.object]/3, /4), and a later use of it is undefined for
the whole restricted `K` (`ub-operator-new-non-allocating-old-object-read.cpp`, `-array-region-old-pointer.cpp`,
`-base-subobject-old-object.cpp`, `-call-storage-implicit-array-old.cpp`). The maximal array of `T` represents the restriction (S68's
argument: its arithmetic range is the largest); it also ends the objects beyond its first element that it overlaps, which members
with fewer objects keep, so the machine creates it only where it ends none (or only elements of the array providing storage, whose
character-type accesses stop, as in S70) and stops otherwise: no undefined behavior is reported that a member with fewer objects
would make defined. Where an object of `T` has exactly the first object's storage, every member of the restricted `K` that has a
single object there makes it that object or a transparent replacement of it ([intro.object]/2, [basic.life]/9, /10), so old pointers
and names refer to the created object under each of them; the machine takes that member only where the region has room for one object
(else a stop), and its reports are those every such member gives. *Values*: no report depends on the created objects' values where
kijun does not know them (the S76 [I] of 9.1: a read stops), and a write gives the program's value under every reading of
[intro.object]/13, so the operations that run after a write are defined or undefined under every member and every reading alike.
*A base class subobject as the argument* is S70's case with that subobject's address: the empty set where it or an object
pointer-interconvertible with it gives the operation defined behavior (a standard-layout derived object, [basic.compound]/5,
`operator-new-non-allocating-base-subobject-standard-layout.cpp`), the creation over it otherwise ending it and the derived object
([basic.life]/2; S74's walks), partly where the derived object's other subobjects lie outside the region. *Storage an allocation
function call returned holding objects*: at its start the empty set is S68's reading (an object at the start type-accessible through
`T` and within its lifetime), elsewhere the argument's object; the creation ends S68's implicitly created elements or the placed object
it overlaps, as under every member. So Lemma A1's direction holds. What S76 does not cover (stops, CLAUDE.md "Next"): reads of created
objects whose values would come from bytes with values (object representations, build order step 4); an object the maximal array would
end beyond its first element; unions among the objects ending or as the exact object; an exact object with room for more created
objects; S69's other stops (a region beyond the complete object, the partly reused subobject, the alignment of automatic and static
arrays of unsigned char); an argument past the end of an object or under construction or destruction; S68's reuse chains and S71's and
S73's arrays around an object of class type; S73's two revisions.

**[I]** (S80, docs/UNCLEAR.md's [intro.object]/13 entry on created values, decided) The values of the objects implicit object creation by
a call of a non-allocating form creates over bytes with values are reading (a)'s, "determined in the same manner as for a call to
bit_cast" ([obj.lifetime]/5, the only rule the draft gives for a creation's values): each created object of a scalar type whose
representation the policy models gets `Repr.decode` of the region's bytes before the creation (`createdCells`, `decodesAt` in
`viewChoose`; `Formal/ObjRepr.lean`'s `createdCells_val`), a `bool` over a byte other than 0 and 1 no value, its read undefined
([conv.lval]/3.3, [bit.cast]/2's "does not receive a value"; `createdCells_invalid`); bytes all indeterminate or all erroneous give S70's
values (`decodesAt_indet`, `decodesAt_err`); an opaque byte or mixed states keep S76's mark and its stop (`createdCells_opaque`), as do
created objects of class types (`decodesAt_class`). Lemma A1's direction: where the value is known, every member of `K` with the
object of `T` at the region's start has that object with those bytes, so the read's outcome is the same under every such member; where
[bit.cast]/2 would make the creation itself undefined (a non-character object with an indeterminate bit) implicit object creation creates
no such object, and the read is undefined either way, as kijun says. Considered: (b) unspecified or indeterminate values (contradicts both
compilers and [obj.lifetime]/5's analogy); (c) a value making the program defined (implicit object creation chooses objects, not values).

**[I]** (S81, docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/2 entry) The bits under created objects that were padding or a bit-field's
bits of the old objects are reading (a)'s, [obj.lifetime]/5's "the contents of the storage": a padding bit its padding state (zero for
static storage duration, erroneous for automatic), a bit-field's bit its value's (`Repr.regionBytesP` with the root's `padAt` before the
reuse, in `viewChoose`), so an `int` over a static `S { char a; int b; }`'s `a` (1) and padding is 1, over an automatic one erroneous. The
alternative (b), [bit.cast]/2's letter with `from` the old objects (padding bits correspond to no value representation's bit, so
indeterminate, the read undefined), was rejected: [obj.lifetime]/5's `E` denotes the created object itself, so the letter is circular,
and both compilers follow (a). Objects of class types are created too (`createdObjCells`, `scalarParts`; before S81 S76's mark): each
scalar subobject gets `decode` of its bytes, a bit-field `decodeField` of its bits (`Formal/PadBits.lean`'s `createdObjCells_part`), a
`bool` member over a byte other than 0 and 1 is undefined when read, the cells of a union and of reference members stay S76's marks
(implicit object creation begins no union member's lifetime, S69's [I]; S71's unbegun subobjects stop before). S81's [D] that a created class's own
padding is not known is replaced by S84's [I] below. Lemma A1's direction as S80's: each value is the one every member of `K` with that
object gives.

**[I]** (S84, docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3 entry on a created object's padding bits; S83's probes) A created object's
own padding bits are reading (a)'s too, [obj.lifetime]/5's "The object representation of a is the contents of the storage prior to the
call": each byte of an object of a class type implicit object creation creates by a call of a non-allocating form that has a padding bit
(a bit of no scalar subobject's value representation, `valueBits`: padding, the bytes of a union no member of which is active, S69's
[I], an empty member's byte, a wide bit-field's extra bits) takes the state of the storage's bits at its padding positions before the
creation (`createdPads`, `padOfBits`, in both branches of `viewChoose`, the exact object's allocation and the region allocation; C++
`createdPadsOf`): by [basic.indet]/1's order, an indeterminate bit indeterminate, else one not known not known, else an erroneous bit
erroneous, else their values (zero over a byte of value 0, 9.1's S84 [D] `Repr.Pad.byte` over another), per bit within a byte a
bit-field partly holds (exact for every read of the byte, whose `ofBits` takes the same order). The storage's bits are S81's
(`Repr.regionBits` over the old objects' leaves, with the padding state of the allocation of the root's family holding each byte,
`familyPadAt`), so nested creations read the padding of the region a creation before them made. [bit.cast]/3's "Padding bits of the
result are unspecified" (reading (b)) was not applied: the rule of [obj.lifetime]/5 for the object representation comes first and
`bit_cast`'s is cited for values only, and both compilers keep the storage's bytes (docs/UNCLEAR.md's probes). What stays not known: a
pointer's bytes (no provenance), the storage of an ended object (the ended-storage entry, not decided), the extra bits after a store
(S82's [I]), padding the root's state does not know (reused storage). Lemma A1's direction as S80's: every member of `K` with the object
of `T` at the region's start has that object with those bytes, its object representation the storage's.

**[I]** (S87, docs/UNCLEAR.md's [class.union.general]/5, [obj.lifetime]/5 entry) S84's reading (a) extended to union members: a member
that [class.union.general]/5 implicitly creates by an assignment ("no initialization is performed") has as its object representation the
contents of the storage before its creation, so each padding bit of the new member takes the state of the storage's bit there: a bit of
the old member's value representation its value (`Repr.Pad.byte v`, `padOfBits`), an opaque one opaque, a padding bit of the old member
or a bit outside it its padding state (`padAt`), computed before the switch ends the old member (`memberPads`; 9.1's S87 [D]). Clang and
GCC keep the storage's bytes at run time (`u.i = 1; u.e = E();` reads 1); in constant evaluation Clang gives 0 (catalogue
`constexpr-union-active-member-switch-padding`). The new member's scalars are as before S87 (no value: a read erroneous). Not decided:
the old member's bytes the new one does not cover (the ended-storage entry), not known. Lemma A1's direction: the creation is
deterministic; every member of `K` has the new member with those bits.

### 9.5 What the reference executor establishes

```
defined(P, i, ρ)  iff the executor reports no UB on e_ρ
```

- By A1 and section 1, a UB report means `UB(e_ρ) != {}` for that `ρ`.
- `defined(P, i, ρ)` does not imply `UB(e_ρ) = {}`.
- Test oracle: if `obs(e_ρ)` is the same for all sampled `ρ` and all are
  `defined`, compiled output differing from it is evidence of a miscompilation.
  It is not proof: an unsampled `ρ` may differ.

Threads are out of scope. **[P]** The model to adopt would be RC11; the draft
has no normative rule against out-of-thin-air values ([atomics.order]).

## 10. Record layout

**[P]** The target layer's layout must satisfy the 26 soundness conditions of
Ramananandro, Dos Reis and Leroy (sizes, field separation, alignment, dynamic
type data, identity of empty subobjects). They become the generated invariant
checker for layout. Their model omits bit-fields, unions and virtual primary
bases; those need conditions of our own.

**[D]** (S77) Alignment-specifiers in the layout (`Types.lean`, mirrored at the top of `src/lang/sema.cpp`), as Clang 21 and GCC 16
lay classes out (probed on every form, `tests/run/alignas-layout.cpp`; they agree): a data member that is not a bit-field is placed
at an offset aligned to the larger of its type's alignment and the alignment its specifiers give (`Field.align`, `fieldStep`), which
the class's alignment covers; a class's own specifiers (`classAlign`) raise its alignment and its nvalign, and so its size, rounded up
to it, but not its data size or non-virtual size, so the members of a class derived from one that is not POD for the purpose of layout
still take its tail padding (`struct alignas(16) A { A() {} char c; }; struct B : A { char d; };`: `d` at offset 1, `sizeof(B)` 16), an
empty class with `alignas(8)` is empty and of size 8 (a base at offset 0 under a derived class's first member), a union's alignment and
size likewise (`unionLayout`), and an anonymous union member, a virtual base class and an array of over-aligned elements follow from
these. `Formal/AlignSpec.lean`: without specifiers the layout is S76's (`classLayout_noAlign`, `unionLayout_noAlign`, `nvPart_noAlign`,
`fieldStep_noAlign`, `shiftStep_noAlign`); `Formal/Classes.lean`'s `fieldStep_offset`, `fieldStep_aligned` restated with the member's
alignment, `fieldStep_bit` for bit-fields, which have no specifiers.

**[D]** (S80) The target's encodings of scalar objects (DESIGN.md components 1 and 9; `Repr.lean`, `Target.littleEndian`): the bytes of
an object representation little-endian; an integer type's N/8 bytes its base-2 representation modulo 2^N; `bool` one byte, 0 and 1; an
enumeration its underlying type's; `float`, `double` and `long double` their binary32, binary64 and the target's `long double` format
(binary64, as arm64 Darwin; x86-64 Linux's is x87 80-bit in 16 bytes, so no test depends on `long double`'s bytes); `sizeof` of each
scalar as `sizeAlign` gives it. Checked for x86-64 Linux and arm64 Darwin from clang's target descriptions (both data layouts "e-",
`bool` an `i8` with true 1, `char` signed).

**[D]** (S81) The allocation of bit-fields within a class object ([class.bit]/1, implementation-defined; DESIGN.md components 1 and 9;
`Layouts.fieldStep`, `shiftStep`, `ClassLayout.bitShifts`, `Repr.fieldBits`): a bit-field's bits start at bit `bitShifts` of the byte at
its offset, counted from the least significant bit, and continue in the next bytes in the little-endian byte order; its value is its
base-2 representation modulo 2^width (a signed bit-field's two's complement, as `bitValue` stores it), an unnamed bit-field's bits padding
bits (CWG2253). Confirmed from the x86-64 psABI ("bit-fields are allocated from right to left") and AAPCS64 ("For little-endian data
types K(F) is the offset from the least significant bit of the container to the least significant bit of the bit-field"), both read on
2026-12-31, the Itanium C++ ABI deferring to them for bit-fields not wider than their type, and from clang's code for x86-64 Linux and
arm64 Darwin (`x.b = 9` for `unsigned a : 3, b : 5` an `or` of 72 into a little-endian load) and its record layouts (`0:3-7`). Since
S82 a bit-field wider than its type too (below).

**[D]** (S82) The layout of a bit-field wider than its type (DESIGN.md components 1 and 9; `fieldStep`, `shiftStep`, `wideAlign`,
`unionLayout` in `Types.lean`, mirrored at the top of `src/lang/sema.cpp`): the Itanium C++ ABI 2.4 II's second case, `sizeof(T)*8 < n`
(read in `~/s15/abi/abi.html` on 2027-01-01): "let T' be the largest integral POD type with sizeof(T')*8 <= n. The bit-field is allocated
starting at the next offset aligned appropriately for T', with length n bits. The first sizeof(T)*8 bits are used to hold the value of
the bit-field, followed by n - sizeof(T)*8 bits of padding. Update align(C) to max (align(C), align(T'))": T' the largest of `long long`,
`long`, `int`, `short` and `signed char` whose size in bits is at most the width (so `char c : 16` gets alignment 2, `int x : 64`
alignment 8), its start a byte (`bitShifts` 0), its value bits the first ones (little-endian from that bit, the S81 policy), and the
class's alignment raised to T''s for an unnamed one too (`int : 100` alone gives alignment 8), a union's member likewise. A wide
bit-field stays in its run of adjacent bit-fields ([intro.memory]/3: `bitsStep` unchanged) and a narrow one after it is placed by the
first case from the bit after it (`int x : 40; int y : 5` puts `y` at bit 40). Probed with Clang 21.1.8 and GCC 16.2.0 binaries on
x86-64 Linux and Clang's record layouts for `x86_64-linux-gnu` and `arm64-apple-darwin` (`-fdump-record-layouts`) on every form of
`tests/run/bit-field-wide-layout.cpp`: they agree below 128 bits; at 128 and more Clang for x86-64 takes `long` (alignment 8) where
GCC and Clang for arm64 Darwin take `__int128` (alignment 16), which is the policy limit. POD for the purpose of layout: the ABI
excludes "a POD-struct ... with a bit-field whose declared width is wider than the declared type of the bit-field", but neither Clang
(for either target) nor GCC does (`struct A { int x : 40; char z; }; struct E : A { char d; };` puts `d` at offset 8, after `sizeof(A)`,
not at 6, A's data size, in both and in Clang's record layout for both targets), so kijun's `pod` (`Elab`'s, at the closing brace) stays
as it was and reads no width (`Formal/WideBits.lean`'s `classLayout_pod`): the implementations are the target's ABI in practice, and no
draft rule is involved (layout is implementation-defined). `Formal/WideBits.lean`: with every width at most its type's size the steps
are S81's (`fieldStep_narrow`, `shiftStep_narrow`, `bitsStep_same`); `Formal/AlignSpec.lean`'s `*_noAlign` and `Formal/Classes.lean`'s
`fieldStep_bit` restated for them.

## 11. Class member lookup

**[D]** [class.member.lookup]: `S(N, C)` is a pair (declaration set, subobject
set), computed by merging the direct bases' results. The published models
(Wasserrab et al.) define lookup as the least subobject under dominance. The
draft is strictly more permissive when the same declarations are reached
through several subobjects, so we implement the draft's merge.

**[I]** (S27) The subobject set holds the subobjects where the declarations were found "possibly via
using-declarations" (/2): a search in `C`'s scope that finds a member using-declarator of `C` has `C` as its
subobject (section 2.3, S27), and the declaration sets /5 compares are those after the replacement. The
hiding of /11 (base member functions that correspond to a function of `C` are not in the set a
using-declarator of `C` names) came in with member functions named by member using-declarators (S28, below).

**[I]** (S28) [namespace.udecl]/11: "the set of declarations named by a using-declarator that inhabits a
class `C` does not include member functions ... of a base class that, when considered as members of `C`,
correspond to a declaration of a function ... in `C`". The parser has no function signatures, so the
hiding is semantic analysis's, applied to each lookup set a search answers (`Env.hide`, `Env.hideFound`;
C++ `hidden`, in `lookupMember` and `candidates`): a declaration a using-declarator of a home class `x`
names (`Found.homes`) is left out when its record (`Env.methodOf`) corresponds, with `x` as its class, to the
record of a member function of `x` in the set (`correspondsIn`: `Fun.same` of the two keys in `x`, so the
same name and parameter-type-list and, if both are non-static, corresponding object parameters,
[basic.scope.scope]/3, /4). The set holds the class's own members of the name the search found, so in a
complete class the hiding is that of all of `C`'s declarations, which is the set the using-declarator names
there; in the class being defined it is that of the declarations before the point, which is what the
using-declarators name there (the set fixed by the declarations reachable from the point,
[basic.scope.pdecl]/4); a search that differs from the complete class's is [class.member.lookup]/6's
ill-formed program, diagnosed where semantic analysis compares (`ill-mudecl-fn-in-definition-hidden.cpp`:
`D::f(0)` between `using B::f;` and `D::f(int)`), and the complete class's search, made during the
definition, hides with the records declared so far, which suffices: a set whose own functions are not all
declared before the point differs from it anyway (`mudecl-fn-in-definition-same.cpp`: `D::f(int)` before
the use and `using B::f;` after it agree). Hiding never changes the merge of /5: two homes of one shared set
are of one class or have no own functions (a home's own functions are members of it, and the other home's
using-declarator would have to name them through a base), so the parser's merge before hiding and a merge
after it decide alike. The hidden functions are not named, so /14 does not ask them to be accessible
(below), [namespace.udecl]/10 does not compare them, and /8 does not count them. **[I]** (S32) /8 for member
functions is read literally, as for `operator=` (S30): "If a declaration is named by two using-declarators
that inhabit the same class scope, the program is ill-formed", a hidden function being named by neither. The
parser has no signatures, so it checks /8 only for the declarations that are not member functions (types,
data members, enumerators), telling them apart by a list of the member functions' events kept beside the log
(`State.memberFns`, C++ `Lookup::memberFns`; the log records both as non-types), and semantic analysis checks
it for member functions at the class's closing brace, after the hiding by all of the class's functions
(`checkUsingDuplicates`, sharing `usingHidden` with /14's check), at the second using-declarator, with the
parser's message. A pair of using-declarators whose search finds both a class and a function of a name names
both ([namespace.udecl]/1, S31): the class twice is the parser's error even where the function is hidden
(catalogue `using-declarator-ignored-class-duplicate`, Clang and GCC accepting it). Two using-declarators
naming a hidden function commit their events, so the class search finds it through both: it gives each
declaration once (`onceEach` in `membersOf`, C++ `namedLater`; [basic.lookup.general]/3, a search's result is
a set of declarations), with the latest using-declarator's access, which nothing asks of a hidden function.
A using-declarator repeated with the same nested-name-specifier is accepted when every function it names is
hidden; Clang and GCC reject it as a redeclaration (catalogue `using-declarator-hidden-duplicate`), possibly a
Core issue if /8 is meant to forbid the repetition itself. Static member functions take part: a static
and a non-static function with one parameter-type-list correspond (`mudecl-fn-hide-static.cpp`); the
object parameters decide otherwise (`mudecl-fn-hide-qualifiers.cpp`; catalogue
`using-declarator-hidden-ref-qualifier`, GCC not hiding `B::g() &` behind `D::g()`, nor `B::k() const`
behind `D::k() const &` for a const object).

**[I]** (S29) [namespace.udecl]/11 for constructors: a constructor of the base class that, considered as a member
of `D`, corresponds to "a declaration of a function ... in `D`" is not in the set a using-declarator naming
constructors names. Two constructors correspond when they have the same parameter-type-list
([basic.scope.scope]/4: "both declare constructors", and their object parameters, `D`'s as members of `D`,
correspond, /3), so the test is equal parameter lists (`inheritedRaw`). `D`'s implicitly declared constructors
are declarations of functions in `D` too ("is implicitly declared", [class.default.ctor]/1, [class.copy.ctor]/6;
[special]/1), so `D`'s implicit default constructor hides `B()` (`inhctor-hide-default.cpp`: a protected
`B()` used for `D d;` by `D`'s default constructor, which inherited it would not be), while `B(const B&)`,
whose parameter is not `D`'s, stays named ([class.copy.ctor]/11, note: the using-declaration never suppresses
`D`'s implicit copy constructor) and is excluded from one-argument candidates instead (MODEL 7). A
using-declarator naming constructors is not a user-declared constructor, so `D`'s default constructor is still
implicitly declared ([class.default.ctor]/1), deleted when `B` has none (/2; `ill-inhctor-default-deleted.cpp`);
where `D` declares a constructor of its own, it has no implicit default constructor and an inherited `B()` is
its default constructor (`inhctor-default-inherited.cpp`). The hiding is decided at `D`'s closing brace, where
`D`'s constructors are all declared; the set is that of the base class's constructors with its own inherited
ones (/13 with [class.qual]/1), so constructors are inherited through chains (`inhctor-chain.cpp`). Clang and
GCC agree on every probe. **[I]** [namespace.udecl]/8 for constructors: two using-declarators of a class
naming the constructors of one base class are ill-formed (`ill-inhctor-duplicate.cpp`); a constructor named
through two different direct base classes, each inheriting it ([class.inhctor.init]/2's `D1`, `D2`), is not
taken as "a declaration ... named by two using-declarators": read so, /8 would make the example's `D2`, which it
calls well-formed, ill-formed at its definition. Candidate Core issue (/8 against [class.inhctor.init]/2's
example).

**[I]** (S30) [namespace.udecl]/11 for assignment operators. The set a using-declarator `using B::operator=;` of
`D` names is the result of the search for `operator=` in `B` (`ClassInfo.assignSet` of the complete `B`: its own,
the implicitly declared ones included, and those its own using-declarators name, so chains work,
`mudecl-assign-further.cpp`), without those that, considered as members of `D`, correspond to one of `D`'s own
assignment operators ([basic.scope.scope]/3, /4: the same parameter-type-list and corresponding object
parameters; `AssignInfo.keyIn` with `Lookup.Fun.same`, the rule `correspondsIn` applies to the other member
functions). `D`'s implicitly declared ones are declarations of functions in `D` ([special]/1), so they hide too:
a `B::operator=(const D&)`, which would be `D`'s copy assignment operator if declared in `D`, is hidden by `D`'s
implicit `D& operator=(const D&)`, and `d = e` calls `D`'s (`mudecl-assign-note-copy.cpp`, the note of
[class.copy.assign]/8 made a program; Clang and GCC agree). `B::operator=(const B&)` considered as a member of
`D` keeps its parameter `const B&`, which is not `D`'s implicit operator's `const D&`, so it is not hidden, and
`d = b` assigns the `B` subobject (`mudecl-assign-base-copy.cpp`). [class.copy.assign]/8 says "a base class
copy/move assignment operator is always hidden by the corresponding assignment operator of a derived class":
read as name hiding by the class search ([class.member.lookup]/4: the derived class's own declarations of
`operator=`, which it always has, end the search in its scope, [over.assign]/2, note), "corresponding" the
analogous operator of the derived class, not [basic.scope.scope]/4's correspondence (which never holds between
operators of the two classes' copy forms). The note that follows says the using-declaration does not suppress
the derived class's implicit operator; it does not say the base class's stays hidden, and /11 names it. "Always"
is then not true with a using-declarator: candidate Core issue (wording of [class.copy.assign]/8 against /11;
Clang and GCC treat `B`'s as named, `mudecl-assign-own-deleted-base.cpp`). The hiding is decided at `D`'s closing
brace, where `D`'s assignment operators are all declared; an assignment to an object of a class in its
definition is not in the subset (section 14), so no search from a point within it is made. **[I]** /8 and /14 for
these are semantic analysis's, at the closing brace, after the hiding (`checkAssignUsings`): the parser has
neither the implicitly declared operators nor the sets, so /8 is read literally here ("a declaration ... named
by two using-declarators", the hidden ones named by none), as it is for other member functions since S32; a
declaration named through two nested-name-specifiers counts (`using A::operator=; using C::operator=;` with
`C`'s `using A::operator=;`: catalogue `using-declarator-function-duplicate`, which S28's functions share, Clang
and GCC accepting the second). /14 asks each named declaration to be accessible as a member of the base class
the nested-name-specifier names, from `D`'s member-specification, with the access as the search in that class
found it (its own, or that of the base class's using-declarator, [class.access.general]/4:
`ill-mudecl-assign-chain-private.cpp`).

## 12. Preprocessor

The executable definition is `formal/Cxx/PP/` (phases 1 to 4 of [lex.phases]).
File access is an abstract interface, so the result is a pure function of the
dialect, the files, the search list, the predefined macros and the feature-test
answers.

```
preprocess : Dialect -> Inputs -> Tokens + Error
```

`Dialect.standard` is the draft read strictly. Each way a compiler departs
from it is a switch of the dialect with an entry in the catalogue
(`formal/Cxx/Dialect.lean`); none is repeated here.

Interpretations that hold in every dialect, because the draft leaves the point
open and the compilers we can run agree:

- **[I]** Rescanning uses Prosser's hide sets: an object-like macro `T` adds
  `T` to the hide set of its replacement; a function-like one uses the
  intersection of the hide sets of its name and closing parenthesis, plus `T`;
  `##` intersects. [cpp.rescan]/3 leaves the nested case unspecified.
- **[I]** A directive or the end of a file ends a run of text lines. A
  function-like macro name followed by either and then `(` is not an invocation.
- **[I]** `intmax_t` is 64 bits; plain `char` and `wchar_t` are signed.
- **[I]** A quoted `#include` searches the including file's directory, then the
  search list; the angled form searches the list only ([cpp.include]/1, /2
  leave both implementation-defined; /4, /5 say which search each form makes).
- **[I]** (S33) The search list (`Config.forMode`, a policy entry of DESIGN.md component 12): in the
  preprocessor modes (`pp`, `pp-full`, `pp-tokens`, `tokens`, `lex`) the `-I` directories only, as before
  (`Formal/Headers.lean`: `forMode_pp`); in the phase-7 modes (`run`, `events`) those, then the
  implementation's headers, `lib/include` of the repository (by the executable's location, or
  `--lib-include`), which only those modes see, so libc++'s and libstdc++'s own `#include <typeinfo>` still
  resolve to theirs in `system-headers.sh`. There an angled `#include` that finds nothing and names a header of
  the standard library ([headers]/2, /3 and [support.c.headers.general]/1: `libraryHeaders`) stops as not in
  the reference yet, naming the header, a header the implementation does not provide yet rather than an
  ill-formed program ([cpp.include]/6); any other name not found stays the preprocessor's error.
- **[D]** (S33) The origin of a token (`PP.Origin`, C++ `pp::Origin`): the main file, a file the program
  supplies (beside the including file or through `-I`), or a header of the implementation (found in an
  implementation's directory, or beside one); a file found beside the including file has its origin, the
  main file's being the program's. Phases 5 and 6 keep it (`Lex.Token.origin`, of the first
  string-literal of a concatenation). **[I]** A token produced by macro replacement has the origin of the
  invocation's name, as it has its line: the point of expansion, so a program's macro that expands to
  `namespace std` is the program's ([cpp.replace], [cpp.rescan]). The renders, token records and every
  preprocessor mode are unchanged; only the parser reads the origin (MODEL 14, S33).
- **[I]** Any non-ASCII character is accepted in an identifier; the tables of
  [lex.name] are not checked yet. This is a gap of the reference, not a
  dialect.

Not covered, and rejected explicitly in every dialect: `#embed`, `import` and
`module` directives, `#line`, universal character names, and predefined macros
other than `__FILE__` and `__LINE__` that are not supplied as input.

## 13. Tokens and literals

The executable definition is `formal/Cxx/Lex/` (phases 5 and 6 of [lex.phases]).

```
convert : Target -> Dialect -> pp-tokens -> tokens + Error
```

- **[D]** An integer-literal has the first type of its list in [lex.icon]/3 that
  can represent its value; if none can, the program is ill-formed ([lex.icon]/4).
- **[D]** A floating-point-literal has an exact scaled value `s * 10^e` or
  `s * 2^e` ([lex.fcon]/3), kept as a fraction of naturals. Its value is that
  number if representable, else a neighbour chosen in an implementation-defined
  way ([lex.fcon]/4).
- **[I]** That choice is round to nearest, ties to even. `roundFloat` computes
  it exactly on the fraction, so no host floating point is involved.
- **[D]** A numeric escape contributes one code unit; out of range is
  ill-formed, except that without a prefix or with `L` a value that fits the
  unsigned counterpart wraps ([lex.ccon]/3, [lex.string]/10).
- **[I]** Target policy (`formal/Cxx/Target.lean`): LP64, plain `char` and
  `wchar_t` signed, `wchar_t` 32 bits, `long double` in the format of `double`.
  The ordinary literal encoding is UTF-8 and the wide one is UTF-32.

Not covered: named universal characters (`\N{...}`), universal character names
outside literals, and the conditionally-supported floating suffixes (`f16` and
the like).

## 14. The language subset

`formal/Cxx/Syntax`, `Sema` and `Eval` define a first end-to-end slice of
phase 7 and of execution:

```
parse : tokens -> syntax tree + Error                      [expr], [stmt], [dcl.decl]
elab  : Target -> syntax tree -> typed program + Error     name lookup, types, conversions
run   : Target -> typed program -> exit value | Stop
Stop  = undefined(rule) | erroneous(rule) | unspecified(rule) | limit
Error = ill-formed(message) | not in the reference yet(message)
```

- **[D]** A translation that fails is either ill-formed or uses a construct the subset does not
  model. The second is never reported as the first: every such rejection contains the phrase
  `not in the reference yet` (`isNotYet` in `formal/Cxx/Syntax/Ast.lean`, mirrored in
  `src/lang/lang.h`), and the drivers print the outcome `not in the reference yet: ...` for it.
  `tests/run` expects that outcome only of programs the compilers accept.
- **[D]** A construct outside the subset is recognized by how it starts, so that it stops as not
  in the reference yet instead of failing as something else and being called ill-formed. That
  covers:
  - (since S27, when member using-declarations of members other than functions came into the subset)
    member using-declarators naming an operator function or a conversion function
    (`later-mudecl-operator-assign.cpp`) or an injected-class-name, and a type beside a member of its name
    that is not one, or the reverse (`later-mudecl-type-beside-member.cpp`); from S26 to S27 every member
    using-declaration stopped as "a member using-declaration", and from S27 to S28 those naming member
    functions stopped as "a member using-declaration naming a member function", decided by semantic
    analysis at the class (`ns-using-decl-class.cpp`, `udecl-member-function.cpp`,
    `mudecl-example-11.cpp` and `mudecl-virtual-example.cpp`, which run since S28); `&D::f` for a member
    function a using-declarator names stops with the other pointers to member functions ("a pointer to
    member function", `later-mudecl-fn-member-pointer.cpp`);
  - (since S36, when `static` at namespace scope, anonymous unions of namespaces and static ones of blocks
    came into the subset) until S41 `static` after a type name or a class-key in a decl-specifier-seq (`S static s;`,
    `later-stc-after-type-name.cpp`, now `decl-specifier-order-static-after-type-name.cpp`; section 3's S41 [D]),
    and `static`
    beside the decl-specifiers that stop on their own (`thread_local`: `later-stc-thread-local.cpp`; `inline` and
    `constexpr` until S40, `later-stc-inline.cpp`, now `stc-inline.cpp`), and `extern` on an anonymous union of a block or of
    a namespace with internal linkage ("'extern'"); from S20 to S36 `static` stopped at namespace scope
    ("'static'", for variables and functions too) and after another decl-specifier in a block, an anonymous
    union of an unnamed namespace stopped ("an anonymous union at the scope of a namespace with internal
    linkage"), and so did `static union { ... };` in a block, a static parameter, a static function
    declaration in a block ("a declaration of a function in this form"), `static` on a member defined outside
    its class and a static anonymous union in a class, which are ill-formed now;
  - (since S35, when using-enum-declarations came into the subset) a using-enum-declarator that is a
    simple-template-id ("a using-enum-declarator that is a simple-template-id", `later-enum-udecl-template.cpp`, which
    stops earlier at the template declaration) or a splice-type-specifier ("... a splice-type-specifier"), and an
    opaque-enum-declaration as before; from S26 to S35 every using-enum-declaration stopped ("a using-enum-declaration",
    `later-enum-using.cpp`, now `enum-udecl-block-scoped.cpp`, which runs);
  - (since S26, when using-declarations at namespace and block scope came into the subset)
    `typename` in a using-declarator ("a using-declarator with 'typename'",
    `later-udecl-typename.cpp`), a pack expansion `...` after one, and one naming an operator function other
    than `operator=` or a conversion function ("an operator function or a conversion function"; from S26 to
    S30 also `operator=`, `mudecl-operator-assign.cpp`, which runs since S30); from S25 to S26 every using-declaration stopped as "this using-declaration", at
    namespace, block and class scope, and from S26 to S29 inheriting constructors stopped as "an inheriting
    constructor", recognized by a nested-name-specifier whose terminal name was the using-declarator's
    (`udecl-inheriting-ctor.cpp`, `mudecl-inheriting-ctor-bases.cpp`, which run since S29, when the test became
    [class.qual]/1's lookup);
  - (since S25, when using-directives, unnamed and inline namespaces and namespace aliases came into the
    subset) attribute-specifier-seqs on a namespace-definition, named or unnamed,
    and on a using-directive ("an attribute"), splice-specifiers in a using-directive or alias, and a
    namespace-definition of `std` at global scope, each with a message that says which; from S24 to S25
    inline namespaces, `namespace A::inline B`, unnamed namespaces, namespace aliases and
    using-directives stopped too, each with its message, and before S24 every namespace-definition and
    alias stopped as "a namespace definition or namespace alias", and `::x` as "a name qualified by
    '::' alone";
  - templates and concepts;
  - operator functions other than the assignment operator, and conversion functions;
  - lambda-expressions: a lambda-introducer followed by what can follow one, so `{[1] = 2}`
    stays ill-formed;
  - attributes, and asm- and export-declarations (static_assert-declarations until S41, MODEL 9.2), and a
    static_assert-message that is an expression ("a static_assert-message that is an expression",
    `later-static-assert-message-expression.cpp`, which until S51 stopped earlier at the constexpr member functions
    such a class needs, and since S51 stops at the message);
  - the decl-specifiers of `laterSpecifiers`, which make a statement a declaration; since S40 `constexpr`
    and `inline` among the leading keywords of a declaration are taken (section 14, S40), since S41 after a type
    name and in a linkage-specification's declaration too (`decl-specifier-order-constexpr-after-type-name.cpp`,
    `decl-specifier-order-inline-c-linkage.cpp`, before S41 `later-`), and until S51 stopped on a function,
    constructor or destructor ("a constexpr function is not in the reference yet"; since S51 declared, section 14,
    their calls' constant evaluation stopping, `later-constexpr-fn-*.cpp`, `later-constexpr-constructor.cpp`);
    `consteval` stops ("an immediate function is not in the reference yet", `later-consteval.cpp`; before S51 "'consteval'
    is not in the reference yet");
  - rvalue references;
  - noexcept-specifiers ("a noexcept-specifier is not in the reference yet", since S23; before, "'noexcept'
    after a function declarator") and the noexcept operator ("the noexcept operator", `later-noexcept-operator.cpp`),
    function-try-blocks ("a function-try-block", `later-function-try-block*.cpp`; before S23 `int f() try {`
    was ill-formed, "expected '{'"), trailing return types and deleted functions that are not members;
  - `if constexpr`, conditions that declare a variable, init-statements of `if` and `switch`,
    range-based `for`, and labels;
  - `sizeof...`, and an array type in a type-id.

  Before, most of these were reported ill-formed, `namespace N { ... }` as an invalid
  combination of type specifiers.
- **[I]** [expr.cond]/2 (narrowed in S23): an operand of type void is valid when the other is a
  throw-expression, possibly parenthesized (the parser keeps no parentheses), the result having the type and
  value category of the other, a bit-field if it is one (`except-cond.cpp`: an lvalue assigned to); and when
  both have type void and both are throw-expressions, a prvalue of type void (the note). Two operands of
  type void neither of which is a throw-expression, which give a prvalue of type void too, stay not in the
  reference yet (`later-ternary-void.cpp`), only because programs without `throw` keep their outcomes in
  S23; one operand of type void and the other neither void nor a throw-expression is ill-formed, as before.

Covered: integer types and `bool`, the standard floating-point types,
enumerations, pointers, arrays and lvalue references, classes with non-static
data members, non-static member functions, constructors, destructors,
assignment operators, static members, nested classes and member types,
bit-fields and unions, anonymous ones included, non-virtual inheritance with any number of base
classes (base class subobjects, layout, aggregates, lookup sets and access through bases, ambiguous
bases), virtual functions with single inheritance
(overriding, final overriders, virtual calls, the dynamic type during construction and destruction,
virtual destructors, pure virtual functions and abstract classes, covariant return types), type aliases, braced
and designated initializers,
string literals, variables with static or automatic storage, functions, overloaded functions that
are not members and their default arguments, all statements
except `goto`, try-blocks included, every expression operator on those types, and throw-expressions
(exceptions, S23: MODEL 9.1 and the entries below), and named namespaces (S24): named and nested
namespace definitions, extended by later definitions, qualified names into them and `::`, definitions
outside a namespace by qualified names, function declarations at block scope, and
argument-dependent lookup (sections 2.1, 2.3, 3 and the entries below), and (S25) using-directives,
unnamed and inline namespaces and namespace aliases, and (S26) using-declarations at namespace and block
scope, (S27, S28) member using-declarations, and (S29) inheriting constructors: using-declarators that name
the constructors of a direct base class ([namespace.udecl]/1 to /3, [class.qual]/1), /11's hiding by the class's
constructors, the implicitly declared ones included, /13's candidates with [over.match.funcs.general]/9's
exclusion and [over.match.best.general]/2's tie-breaker, /16's access, and initialization by an inherited
constructor ([class.inhctor.init]/1 to /3: a single call, as if by defaulted default constructors, the
invocation omitted where its subobject is a virtual base class's not initialized there; sections 3, 7, 9.1
and 11), and (S30) member using-declarations naming assignment operators: the member candidates of `=` as the
search for `operator=` finds them, with /11's hiding by the class's assignment operators, the implicitly
declared ones included, /12's implicit object parameter, the conversion of the object to the operator's class,
access through the using-declarator, /8 and /14 after the hiding, and `using B::operator=;` at namespace or
block scope ill-formed by /7 (sections 2.1, 3, 7 and 11). Out of the subset there: default arguments of
constructors, the ellipsis, rvalue references, templates and dependent using-declarators, and `operator=` named
explicitly.

- **[D]** (S24, a fix) [dcl.link]/2: the declaration of a linkage-specification of the form
  `extern "C" declaration` may be a function definition; `extern "C" int f() { ... }` was ill-formed
  ("expected ';'") before S24 in both implementations (`link-c-definition.cpp`).

- **[D]** One arithmetic kernel (`IntArith`) defines each integer operation as
  a value or the rule that makes it undefined. Execution and constant
  evaluation both use it, so an expression is constant exactly when evaluating
  it performs no undefined operation and reads no non-constant variable
  ([expr.const.core]).
- **[D]** `switch` transfers control to the matching case label, else to
  `default`, else past the statement ([stmt.switch]/5); labels may sit inside
  nested statements but belong to the innermost switch ([stmt.switch]/4). A
  jump to a label must not bypass an initialization ([stmt.dcl]/2).
- **[D]** Each full-expression records the scalars it reads and writes. Where
  the draft leaves two operands unsequenced, a write in one that meets a read
  or write of the same scalar in the other is undefined ([intro.execution]/10).
  Operands the draft sequences are evaluated in that order without the check
  ([expr.shift]/4, [expr.sub]/1, [expr.assign]/1), and the accesses of a called
  function's body do not count ([intro.execution]/12). The check does not depend on which
  operand is evaluated first, so it holds under either order of the policy (below); the
  probes `ub-unsequenced*`, `order-unsequenced-*` run under both.
- **[D]** An initializer is elaborated to a list of (scalar, value) writes in
  element order ([dcl.init.aggr]/8), after zeroing the object when the
  initializer is a braced list or a string ([dcl.init.aggr]/6,
  [dcl.init.string]/3). With braces elided, each clause appertains to the next
  element that is a scalar, or to a whole subarray when the clause is braced
  or is a string literal for a character array ([dcl.init.aggr]/15). The
  bound of an array declared without one is the number of elements the
  clauses initialize ([dcl.init.aggr]/11), which for elements of class type
  depends on the types of the expressions (/15, below).
- **[D]** In a braced initializer a narrowing conversion is ill-formed unless
  the source is a constant that fits ([dcl.init.list]/7). `std::nullptr_t`
  becomes `bool` only in a direct-initialization ([dcl.init.general]/15),
  which includes contextual conversion ([conv.general]/4).
- **[D]** A reference is a scalar holding a pointer to its referent; naming it
  is indirection through that pointer, so the expression has the referenced
  type ([expr.type]/1). It binds to an lvalue of a reference-compatible type,
  else, if it refers to a const type, to a temporary holding the converted
  value ([dcl.init.ref]/5).
- **[D]** A temporary is an object destroyed as the last step of its
  full-expression ([class.temporary]/4), those of one full-expression in the reverse order of
  the completion of their initialization (/11): a temporary whose initializer creates another
  temporary is destroyed before that one. The machine used to list a temporary when it was
  created, so it destroyed the temporary of `make('a')` before that of `T(make('a').c + 1)`
  (`dtor-temporaries-nested.cpp`). One bound to a reference variable is
  instead declared just before the reference, an object with an ID of its own (`TempId`, not a
  variable: section 3), so it lives exactly as long ([class.temporary]/6). Use after destruction is undefined
  ([basic.life]) and the machine stops. A `return` that binds the returned
  reference to a temporary is ill-formed ([stmt.return]/6).
- **[D]** An enumeration is a distinct type, an entity whose ID the parser decides from the key of its
  enum-specifier (section 3: its name and target scope, or for an unnamed one its first event), with
  an underlying type and a range of values. Fixed
  underlying type: the values of that type. Otherwise the values of the
  narrowest bit-field holding every enumerator ([dcl.enum]/8), and a
  conversion of a value outside that range is undefined
  ([expr.static.cast]/8). Before the closing brace an enumerator has the type
  [dcl.enum]/5 gives it, afterwards the enumeration's.
- **[D]** An unscoped enumeration promotes to the first of `int`, `unsigned
  int`, `long`, `unsigned long`, `long long`, `unsigned long long` holding its
  range, or to the promoted fixed underlying type ([conv.prom]/3, /4). A
  scoped one converts only by a cast. Two different enumeration types do not
  meet in an operator that applies the usual arithmetic conversions
  ([expr.arith.conv]/1).
- **[I]** The underlying type that is not fixed is implementation-defined
  ([dcl.enum]/7): the first of `unsigned int`, `unsigned long`, `unsigned long
  long` holding every value, or of `int`, `long`, `long long` if one is
  negative, as Clang and GCC choose.
- **[I]** Narrowing is also ill-formed for an element of an array initialized
  from an expression clause. The example in [dcl.init.list]/3
  (`int ai[] = { 1, 2.0 }` is an error) and the note in [dcl.init.general]/15
  say so, but [dcl.init.aggr]/5 only says the element is copy-initialized
  from the clause. Candidate Core issue; Clang and GCC both diagnose it.

- **[I]** A function declared with C language linkage ([dcl.link]) and not
  defined is an external function. The machine models exactly one, `putchar`,
  whose output is the program's observable behavior ([intro.abstract]/8); a
  program using any other does not run.
- **[I]** Equal string literals share one object; [lex.string]/9 leaves that
  unspecified.

- **[D]** Operands are converted as [conv.prom], [conv.integral] and
  [expr.arith.conv] say; `convertInt` is the unique value congruent modulo
  `2^N` ([conv.integral]/3).
- **[D]** Signed arithmetic whose result is not representable is undefined
  ([expr.pre]/4); the machine stops with that rule. Likewise division by zero
  ([expr.mul]/4), an out-of-range shift count ([expr.shift]/1), indirection
  through a null or past-the-end pointer ([expr.unary.op]/1), pointer
  arithmetic outside an array ([expr.add]/4), use of an object outside its
  lifetime ([basic.life]), and flowing off the end of a value-returning
  function ([stmt.return]/4).
- **[D]** Reading an object that was never given a value is erroneous
  behavior for automatic storage ([basic.indet]/2); the machine stops and
  says so, as [intro.abstract]/6 permits.
- **[D]** A pointer value is null, an element of an array or one past it, or
  a non-element object or one past it ([basic.compound]/3); a non-element
  object counts as an array of one for pointer arithmetic.

Floating point (`formal/Cxx/Sema/FloatArith.lean`, shared by execution and
constant evaluation like `IntArith`):

- **[D]** `float`, `double` and `long double` are distinct types whatever their
  formats, with floating-point conversion ranks in that order ([conv.rank]/2).
  A value is held as its encoding in its type's format, in one cell
  (section 9.1: memory is bits).
- **[I]** Target policy ([basic.fundamental]/12, implementation-defined):
  `float` is binary32, `double` binary64, `long double` the target's format
  (binary64 here). The operations are those of ISO/IEC 60559, each correctly
  rounded to nearest, ties to even: the exact result is computed as a fraction
  of naturals and rounded once, by the function that rounds literals. No result
  is kept in greater precision or range, which [expr.pre]/6 allows; compilers
  that contract `a * b + c` into one fused operation (Clang does by default on
  targets with a fused multiply-add, such as arm64)
  may therefore differ from the reference without either being wrong, so the
  tests avoid such expressions where contraction changes the result.
- **[I]** The implementation-defined choice for an inexact conversion is the
  nearest value, ties to even ([conv.double]/2, [conv.fpint]/2,
  [expr.static.cast]/9). An invalid operation gives the positive quiet NaN
  without payload, and a NaN operand gives itself, made quiet; nothing in the
  subset can observe a NaN's sign or payload, or the sign of a zero, without
  undefined behavior.
- **[D]** Since these formats have infinities, every real number is in the range
  of representable values ([basic.fundamental]/13 and its note). An arithmetic
  expression on floating operands that overflows therefore rounds to an
  infinity and is defined, as are operations on infinities and NaNs
  ([expr.pre]/4); the only undefined arithmetic is division by zero
  ([expr.mul]/4), by a zero of either sign and whatever the dividend.
- **[D]** A conversion to an integer type truncates and is undefined if the
  truncated value is not representable ([conv.fpint]/1); there is no reduction
  modulo `2^N`. **[I]** An infinity or a NaN has no truncated value, so its
  conversion to an integer type is undefined too.
- **[I]** In [conv.double]/2 and [expr.static.cast]/9, a finite value beyond the
  destination's largest finite value lies between that value and an infinity,
  both values of the destination, so the conversion is defined and can give the
  infinity; the "otherwise undefined" case never arises between these formats.
  This is the reading [basic.fundamental]/13 supports; Clang and GCC both accept
  `(float)1e300` in a constant expression.
- **[D]** [expr.arith.conv]/1: with a floating operand, the common type is the
  floating type of greater rank; an operand of enumeration type with one of
  floating-point type is ill-formed. Floating operands are not promoted by the
  unary operators ([expr.unary.op]/7, /8); `%`, `~`, shifts and the bitwise
  operators require integral operands.
- **[D]** [expr.const.core]/2: an arithmetic expression is not a core constant
  expression if its operands are finite and its result is not, if an operand
  is a signaling NaN, or if no operand is a NaN and the result is. The result
  is the rounded value of the type (the example in [expr.pre]/4). Conversions
  are not arithmetic expressions, so `(float)1e300` is constant.
- **[D]** Narrowing ([dcl.init.list]/7): floating to integer always, even from a
  constant; floating to a lower rank unless the source is constant and a finite
  value stays finite; integer to floating unless the source is constant and
  converts back to its value. A `const double` is not usable in constant
  expressions ([expr.const.init]/6), so it is not a constant source.

Overloading of functions that are not members (S3: the declarations in `elabDecl`, the call of a
name and `stdSteps`, `icsValue`, `icsRef`, `icsList` in `formal/Cxx/Sema/Elab.lean`; the ranking
and the tournament in `formal/Cxx/Sema/Overload.lean`, section 7):

- **[D]** Declarations ([basic.scope.scope]/4, [basic.link]/8, /11): two declarations of functions
  with one name correspond if they have the same parameter-type-list, the parameters' types without
  top-level qualification ([dcl.fct]/5), and in the namespace scope they declare the same function,
  which they must give the same type: overloads that differ only in their return types are
  ill-formed. Other parameter-type-lists declare overloads. A function is defined once
  ([basic.def.odr]/2). Two declarations with C language linkage declare one function
  ([dcl.link]/7), so different types are ill-formed ([basic.link]/11); a redeclaration keeps the
  linkage of the first declaration, and one that gives C language linkage to a function first
  declared without it is ill-formed ([dcl.link]/6). Each overload is a function of the table of functions (section 3), decided
  from the declaration's key, and a call carries the ID of the one overload resolution selects.
- **[D]** Default arguments ([dcl.fct.default]): an initializer-clause after `=` in a parameter of a
  function that is not a member, parsed with the parameters before it in scope ([basic.scope.param]).
  It is checked where it appears as the copy-initialization of a variable of the parameter's type
  (/5), so its names are bound there (the example of /5); a parameter appears in it only as an
  unevaluated operand (/9). A later declaration in the same scope adds default arguments, none
  twice, even with the same value (/4, [basic.def.odr]/2); after a parameter with one, every
  parameter has one, from this or an earlier declaration (/4). It is evaluated at each call without
  an argument for its parameter (/9), as an argument of the call.
- **[D]** A call of a name that lookup finds as functions ([over.call.func]/3): the candidates are the
  functions of that name declared before the call; a block-scope variable hides them. A candidate is
  viable if it has as many parameters as arguments, or more with default arguments for the rest
  ([over.match.viable]/2; the subset's functions all have the namespace scope as their host scope),
  and each argument has an implicit conversion sequence (/4). The best viable function is better than
  every other ([over.match.best.general]/2, /3), found by the tournament of section 7; no viable
  function, or no best one, is ill-formed. The selected function's arguments are then converted, and
  that conversion is where an inaccessible base, a deleted or inaccessible constructor, a bit-field
  bound to a reference to non-const, a narrowing in a list, or an explicit constructor chosen in
  copy-list-initialization makes the call ill-formed ([over.best.ics.general]/2, note;
  [over.ics.ref]/4; [over.match.list]/1, note).
- **[D]** The implicit conversion sequences ([over.best.ics]): for a parameter not of reference type,
  the identity, or a derived-to-base Conversion for a class, or a user-defined conversion by a
  converting constructor ([over.match.copy], its argument by standard conversions only,
  [over.best.ics.general]/4), also from an argument of another class (before S4 that formed no
  sequence, so `f(a)` with `f(B)` and `B(const A&)` was called ill-formed), or the standard conversions of [over.ics.scs] in canonical order: the
  integral promotions (a converted bit-field by [conv.prom]/5, an enumeration with a fixed
  underlying type to it or to its promoted type, /4), the floating-point promotion, the integral,
  floating-point and floating-integral conversions, the pointer conversions (null, to `void*`, to a
  base class, each followed by a qualification conversion where the qualification grows), the null
  member pointer conversion, the boolean conversions and the qualification conversions. For a
  reference ([over.ics.ref]): bound directly to a reference-compatible lvalue, or rvalue for a
  reference to const, the identity, a derived-to-base Conversion or a qualification conversion;
  otherwise, for a reference to const, the sequence to the referenced type for a temporary. For a
  braced-init-list ([over.ics.list]): to an aggregate from one element of its class (/3), to a class
  that is not an aggregate by the constructor [over.match.list] chooses (/7), to an aggregate that
  the list can initialize (/2, /8), to a reference as [dcl.init.list]/3.9 and /3.10 bind it (/9), and
  to a scalar from one element or from `{}` (/10).
- **[D]** [conv.qual]/3 for every level of a pointer: `int**` converts to `const int* const*`, and a
  reference to `const int* const` binds to an `int*` lvalue directly ([dcl.init.ref]/4). Before S3
  only the first level was compared, so these well-formed programs were called ill-formed.
- **[I]** Whether a braced-init-list can initialize an aggregate ([over.ics.list]/2, /8) is decided
  by trying the aggregate initialization, with narrowing ignored (the examples of /8 and /10 make
  the narrowing an error of the selected call) and with designators taken in declaration order
  where each names a member (/2, note); any other error makes the candidate not viable.
- **[I]** [conv.prom]/5 is read as it stands: a converted bit-field promotes, so `long x : 3` converts
  to `int` by a promotion, better than to `long long`. The note in [over.best.ics.general]/2 says
  that whether the argument is a bit-field is ignored; candidate Core issue. GCC ranks it as the
  bit-field's declared type and calls such a call ambiguous (catalogue entry
  `overload-bit-field-promotion`).
- **[D]** (S24, replacing the [I] that argument-dependent lookup was not built) Argument-dependent
  lookup ([basic.lookup.argdep]) is built in semantic analysis, for a call whose postfix-expression is
  an unqualified-id that is not parenthesized (`Ref.qualified`, `Ref.paren`, which the parser records):
  it is suppressed (/1) when the lookup set `classify` recorded (`Ref`) has a declaration of a class
  member (`Ref.naming`, found in a class scope; a member call is not this call at all), a function
  declaration that inhabits a block scope (`Env.inBlockScope`, by the scope of its `decl` event), or a
  declaration that is not of a function (`Env.bound`: a variable, an enumerator, a parameter, which
  makes the call ill-formed as before). Otherwise the associated entities of the arguments' types and
  their associated namespaces (/3, /4) are one pure function of the types and of what the tables say
  of classes and enumerations, the class each is a member of, a complete class's bases and the
  innermost enclosing namespace of each (`formal/Cxx/Sema/Adl.lean`, `src/lang/adl.h`; `Env.adlTables`):
  a class, the class it is a member of and, if complete, its direct and indirect bases; an
  enumeration and its class; those of a pointer's, an array's or a reference's element or referred
  type, of a function type's parameters and result, of a pointer to data member's member type and
  class. Each associated namespace is searched for the name from the point of the call (`Ref.point`,
  the length of the log where the name appears: [basic.lookup.general]/3, so a function declared
  after the call is not found) by the classification query with the lookup `fnsIn(s)`, so its read,
  `names(s, n)`, is recorded and its reuse checked like the others (`--check-reuse`); the functions
  of the declarations it finds join ordinary lookup's as candidates of the one overload resolution
  (`callCandidates`, `choose`), so an ambiguity between `::f` and `N::f` is diagnosed
  (`ill-adl-ambiguous.cpp`). `Formal/Adl.lean` proves that what it finds depends neither on the order
  of the associated namespaces nor on that of the arguments, and that when every associated
  namespace is the one in whose scope ordinary lookup found the functions, as it is in every program
  without a namespace-definition (all classes, enumerations and functions belong to the global
  namespace, and ordinary lookup of a function that is not a member finds it in the global scope),
  the candidates are ordinary lookup's (`candidates_ordinary`): the old [I], that it would add
  nothing there, as a theorem. Since S25 the associated namespaces are the innermost enclosing
  non-inline namespaces of the associated entities and every element of their inline namespace sets
  ([basic.lookup.argdep]/4; `Adl.nonInline`, `Adl.inlineSet`, over what the log's directives say,
  `Env.inlineParent`, `Env.inlinesOf`), so a class of an inline namespace finds a function of the
  enclosing namespace and the other way round (`ns-inline-adl.cpp`); each is searched by a search,
  which follows no using-directive (`ill-adl-ignores-directive.cpp`); a class of an unnamed namespace
  has that namespace, which is not inline unless declared so; with no inline namespace the associated
  namespaces are S24's (`namespaces_no_inline`). Friends, templates and modules, the other parts of /3
  and /4, are not in the subset.
- **[I]** (S24) When ordinary lookup finds nothing, the call's arguments are analyzed before the name
  is called undeclared, since argument-dependent lookup needs their types; an argument that is
  ill-formed then leaves the call with the message "'f' was not declared", as before S24, rather than
  its own. Where ordinary lookup finds functions, the arguments are analyzed as before, so no message
  of a program without namespaces changed.
- **[D]** (S24) Function declarations at block scope (`int f(int);` in a block) are in the subset
  ([dcl.meaning.general]/3): the name is bound in the block scope (a `decl` event there), the function
  belongs to the innermost enclosing namespace, whose key it has (section 3), and such a declaration
  suppresses argument-dependent lookup. Default arguments in them ([dcl.fct.default]/4: a set of
  their own per scope) and several declarators stop as not in the reference yet; a definition at
  block scope is ill-formed ([dcl.fct.def.general]/2). Before S24 every one stopped as "a declaration
  of a function in this form is not in the reference yet".
- **[D]** (S24) A namespace-definition inhabits a namespace scope ([namespace.def.general]/1): in a
  class or a block it is ill-formed, `inline namespace` included (S25). Its identifier is looked up in
  the scope of the enclosing namespace and (S25) of every element of its inline namespace set (/2,
  `nominable`): a namespace found is
  extended, nothing found introduces the name, anything else is another entity of the name in that
  scope ([basic.scope.scope]/6), as is any declaration other than a namespace-definition of a name a
  namespace has there, in either order (`Parse.notNamespace`). `namespace A::B { }` is `namespace A {
  namespace B { } }` (/8; S24 called it /9), its one `}` closing both. A namespace-name not followed by `::` is not an
  expression, and the lookup of a name followed by `::` considers only namespaces and types
  ([basic.lookup.qual.general]/1).
- **[D]** (S24) A declaration whose declarator-id or class-head-name has a nested-name-specifier that
  nominates a namespace or a class inhabits a scope that contains the entity it redeclares
  ([expr.prim.id.qual]/3; `State.encloses`; a block scope contains none, so a qualified class-head-name in
  a block is ill-formed, which stopped as not in the reference yet before S24), and the portion after its
  declarator-id is in the scope
  of the namespace or class, whose names are found first ([basic.scope.namespace]/1,
  [basic.scope.class]/1; section 2.3). A function `R N::f(...) { ... }` redeclares a function of `N`
  nominable there ([dcl.meaning.general]/3; section 3), binds no name and commits no `decl` event,
  as `R C::f() { }` does not; a redeclaration by a qualified name that is not a definition stops as
  not in the reference yet. A variable of a namespace is declared only by its definition in the subset
  (an `extern` declaration stops as not in the reference yet), so `int N::v = 1;` redeclares no
  variable that is not a definition and is ill-formed ([dcl.meaning.general]/3, [basic.def.odr]/1).
- **[I]** (S24) A namespace-definition of `std` at global scope stops as not in the reference yet: the
  namespace is the library's, which the subset does not have, and a program that adds declarations to
  it has undefined behaviour ([namespace.std]/1).
- **[I]** (S24) An anonymous union at the scope of a named namespace, which has external linkage
  ([basic.link]/4), must be `static` ([class.union.anon]/2), as at global scope: without it ill-formed
  (`ill-anon-union-named-namespace.cpp`); since S36 a `static` one is a namespace-scope anonymous union
  variable (section 14), and a named namespace within an unnamed one has internal linkage, so its anonymous
  union need not be `static`.
- **[D]** (S25) Both parsers parse unnamed- and inline namespace-definitions (`inline namespace N`,
  `inline namespace { }`), `inline` in an enclosing-namespace-specifier (`namespace A::inline B::C`, /8;
  `inline` before a nested-namespace-definition is ill-formed, the grammar of /1), namespace-alias-
  definitions and using-directives at namespace and block scope (`Parse.namespaceAlias`,
  `Parse.usingDirective`, `Parse.nsSpecifier`; at block scope the statement is the alias statement,
  which does nothing at run time). A using-directive in a class is ill-formed ([namespace.udir]/2), and
  so is a namespace-alias-definition ([class.mem.general]/1: not a member-declaration). A
  namespace-definition whose identifier is found in an inline namespace of the enclosing namespace A
  extends that namespace, its target scope (/2), and the chain in its body is that namespace's scope and
  those between it and A; one that finds two namespaces, in A and in an inline namespace of A, is
  ambiguous (catalogue `namespace-definition-ambiguous-inline`: Clang accepts). **[I]** /2 says what the
  definition does when the lookup finds a namespace-definition or nothing, not when it finds only a
  declaration of another kind in an inline namespace of A: such a definition is ill-formed, as one
  finding it in A is ([basic.scope.scope]/6).
- **[D]** (S25) A qualified declarator-id `N::f` and a qualified class-head-name `N::C` correspond to
  declarations nominable in N, those of N's scope and of the elements of its inline namespace set
  ([basic.scope.scope]/7, [dcl.meaning.general]/3, [class.pre]/3; Clang and GCC accept, as the draft
  does, `ns-inline-define-qualified.cpp`), all of one target scope, the declaration's: a definition that
  corresponds to `N::f(int)` and `N::I::f(int)` is ill-formed (catalogue
  `qualified-definition-two-target-scopes`: Clang accepts), and one whose only corresponding declaration
  is in a namespace N nominates by a using-directive corresponds to none (`ill-udir-qual-definition.cpp`).
  Semantic analysis decides the target namespace from the lookup set the parser hands it (the
  nominable search), trying the key of the function in each namespace whose scope binds one of its
  declarations (`hits`).
- **[D]** (S25) The lookups of the namespace-name of a using-directive or a namespace-alias-definition and
  of the names of its nested-name-specifier consider only namespaces ([basic.lookup.udir]/1): a variable
  of the block does not hide the namespace (`udir-namespace-only.cpp`), nor does a member type of an
  enclosing class, a class scope having no namespace members (`udir-class-member-type.cpp`), and a class
  or a variable of the name is not found (`ill-udir-class.cpp`, `ill-ns-alias-not-namespace.cpp`). With no declaration of
  `std`, `using namespace std;` and `namespace s = std;` are ill-formed: nothing is found, and the
  implicit declarations of the allocation functions do not introduce `std`
  ([basic.stc.dynamic.general]/2, note; catalogue `using-directive-undeclared-std`, Clang and GCC, and
  `namespace-alias-undeclared-std`, GCC).
- **[I]** (S25) Declarations that are neither types nor namespaces found by several searches reach
  semantic analysis together (`Ref.decls`, in the order of the searches, each latest first, a
  declaration found twice once), which calls them ambiguous where the name is used
  (`Env.ambiguousRef`, at an id-expression and at the name of a call) unless none is a variable, an
  enumerator or a parameter, or there is only one: the functions among them form one overload set
  ([namespace.udir]/8: no function is excluded because another has the same signature, so two such are
  an ambiguous call, `ill-udir-overload-example-f.cpp`), and a function with C language linkage
  declared in two namespaces is one candidate (`udir-names-example.cpp`).
- **[D]** (S25, a fix) [basic.start.main]/3: a program that declares an entity named `main` with C
  language linkage, in any namespace, is ill-formed, as is the main function declared with a
  linkage-specification other than `"C++"`; both implementations accepted `extern "C" int main()` at
  global scope and in a named namespace before S25 (catalogue `c-linkage-main`: Clang and GCC accept
  them). A function of an unnamed namespace has no language linkage (section 3), so `namespace { extern
  "C" int main(); }` is not such an entity (`ns-unnamed-c-main.cpp`).
- **[D]** (S26) Both parsers parse a using-declaration at namespace and at block scope
  (`Parse.usingDeclaration`, beside `usingDirective`), a using-declarator-list being a sequence of
  using-declarations ([namespace.udecl]/1, footnote; `TopDecl.usingD`, `Stmt.usingD`, which does nothing at
  run time). A using-declarator has a nested-name-specifier (the grammar), names no template-id (/5) and no
  namespace (/6); one that finds nothing is ill-formed ([basic.lookup.general]/1); through a class it names
  only an enumerator (/7: a static data member, a member function, a member type or a constructor is
  ill-formed outside a member-declaration; the examples of /7 are `ill-udecl-example-7-*.cpp`), which must
  be accessible (/14, `ill-udecl-private-enumerator.cpp`); its declarations found by several searches are
  an overload set or one entity ([basic.lookup.general]/1, `Env.ambiguousRef`, which since S26 calls a set
  whose declarations all denote one variable or one enumerator not ambiguous, `Env.oneEntity`).
  `using T = int;` is an alias-declaration as before (`isUsingDeclaration`).
- **[D]** (S26) [namespace.udecl]/10, both sentences. A declaration named by a using-declaration that
  potentially conflicts with another declaration of the scope it inhabits ([basic.scope.scope]/6: they
  correspond, /4, and denote different entities), each reachable from the other, makes the program
  ill-formed, in either order: the using-declarator checks what it names against the declarations of the
  scope before it (`innermost`'s answer), and each later declaration of the name there, of a variable, a
  function, an enumerator, a class, an enumeration, a type alias, a namespace or a namespace alias, checks
  itself against the declarations the scope's using-declarators name (`Found.via`, `Ref.via`). Two
  declarations named by using-declarations of one scope that potentially conflict make it ill-formed unless
  both are functions. The parser decides what the kinds tell (`Parse.kindsConflict`, `notUsing`: a class or
  an enumeration and a variable, function or enumerator do not correspond; two types conflict unless they
  are one type, a type alias denoting its type; a type alias and anything that is not a type conflict; a
  namespace-name and anything conflict), semantic analysis the declarations of variables, functions and
  enumerators (`Env.denot`, `Denot.conflicts`: two functions correspond only with one parameter-type-list,
  and then conflict unless they are one function by `Fun.same`, so C language linkage makes `N::f` and `::f`
  one; two variables unless one `VarId`; two enumerators unless of one enumeration; any two others), with
  the rule in the messages. So its example runs (`udecl-example-10.cpp`, without the `static_cast` to a
  pointer to function, which is not in the reference yet, and without the first example, of a
  name-independent declaration `_`, which the subset does not have), and its errors are
  `ill-udecl-example-10-*.cpp`. **[I]** "Inhabits the target scope of another declaration B" read as B's
  host scope ([basic.scope.scope]/2: the scope it inhabits if that is a block scope, else its target scope):
  a function declared at block scope has the innermost enclosing namespace as its target scope
  ([dcl.meaning.general]/3), so the literal reading would not give the example's `void h(); using A::h; //
  error: conflicts`, which Clang and GCC reject too (`ill-udecl-example-10-h.cpp`); candidate Core issue.
  **[I]** A using-declarator in the outermost block of a function body naming `N::x` does not conflict with
  a parameter `x`: it corresponds to no declaration ([basic.scope.scope]/4), so [basic.scope.block]/2 does
  not apply, and /10 compares it with the declarations whose host scope is the block, which the parameter's
  is not (the function parameter scope); so it hides the parameter (catalogue `using-declarator-parameter-name`:
  Clang rejects it, GCC accepts; possibly a Core issue, a variable `x` there being ill-formed).
- **[D]** (S26) Argument-dependent lookup's suppression ([basic.lookup.argdep]/1) reads the lookup set after
  the replacement: a block-scope `using N::f;` names declarations that inhabit a namespace scope, so it does
  not suppress it (`udecl-adl-not-suppressed.cpp`), while a function declared in the block beside it does
  (`ill-udecl-adl-suppressed.cpp`); and its search of an associated namespace replaces that namespace's
  using-declarators (`udecl-adl-search.cpp`). `Formal/Adl.lean`'s `fnsIn_sub` and `candidates_ordinary`
  hold with them, given that each declaration has one kind whichever event finds it (`OneKind`).
- **[D]** (S27) Member using-declarations of members other than functions. Both parsers parse a
  using-declaration as a member-declaration, with the access of its member-declaration and a sequence of
  using-declarators ([namespace.udecl]/1, footnote; `Parse.memberUsingDeclaration`, `ClassDef.usings`). The
  checks, with the rule in each message: /3 (through a class that is not a base class of the current class,
  or a namespace, only enumerators: the parser rejects types, semantic analysis declarations that are not
  enumerators; /3's two examples run, `mudecl-example-3-up.cpp`, `mudecl-example-3-data.cpp` without
  `B::f`, and `using C::f;` is `ill-mudecl-example-3-not-base.cpp`); /4 (a destructor has no name,
  `ill-mudecl-destructor.cpp`); /5, /6 and nothing found as at namespace scope; /8 (a declaration named by
  two using-declarators of one class scope, by the declarations they name, so also through two different
  bases: `ill-mudecl-example-8-duplicate.cpp`, catalogue `using-declarator-member-duplicate`, Clang
  accepting the second form); /10 in the class, in either order (the parser by kinds at the
  using-declarator and at each later member, `notUsing`; semantic analysis, for variables, data members,
  functions and enumerators, at the class's closing brace, where each declaration is reachable from the
  other: `Denot.conflicts` between each declaration named and each member of the class of its name, and
  between the declarations two using-declarators of the class name; `ill-mudecl-member-then-data.cpp`,
  `ill-mudecl-two-data.cpp`, catalogue `using-declarator-member-conflict`, Clang accepting a data member
  after the using-declarator); /14 at the using-declarator (`ill-mudecl-private-member.cpp`). A
  using-declarator naming a type alias beside a member typedef of the class denoting the same type does not
  conflict (catalogue `using-declarator-member-typedef`: Clang and GCC reject it). The locus is immediately
  after the using-declarator ([basic.scope.pdecl]/4): a search in the class before it finds the base's
  member through the base class, after it through the using-declarator, the same declaration
  (`mudecl-before-after.cpp`); one that differs from the complete class's is diagnosed where semantic
  analysis looks up ([class.member.lookup]/6, `ill-mudecl-search-differs-enumerator.cpp`).
- **[I]** (S27) Access through member using-declarators ([namespace.udecl]/16, [class.access.general]/4):
  "when a using-declarator is named, access control is applied to it, not to the declarations that replace
  it", so a member found through a using-declarator of `D` is seen by [class.access.base]/5 as a member of
  `D` with the using-declaration's access (`MemberFound.homes`, `Env.memberOkIn`, `View.memberAccessible`
  and `protectedOk` given that class and access): a protected member made public
  (`mudecl-access-public.cpp`, `mudecl-protected-public.cpp`, where [class.protected]/1 no longer applies)
  and a public one made private (`ill-mudecl-access-private.cpp`), the last bullet of /5 not reaching the
  declaration in `B`, which the using-declarator is not; named in `B` itself, `b.A::x`, it has its own
  access (`mudecl-access-private-qualified.cpp`); further derived classes see it through the
  using-declarator's access (`mudecl-access-further.cpp`, `ill-mudecl-access-further-private.cpp`); and
  [class.protected]/1 checks the object expression against the class granting access
  (`ill-mudecl-protected.cpp`, `mudecl-protected-ok.cpp`). A set shared by the merge of /5 through several
  classes is accessible if it is through one of them ([class.paths]/1, the path that gives most access).
- **[D]** (S28) Member using-declarations naming member functions. A member using-declarator names the
  base member functions its lookup found, less those /11 hides (section 11), and semantic analysis no longer
  stops at it. The candidates of a member call (`Env.candidates`, `Cand`; C++ `candidates`) are the member
  functions of the lookup set after the hiding, of every class that declares one, each the record its class
  holds for its declaration (`Env.methodOf`: the complete class's `ClassInfo.methods`, or in a class being
  defined the record bound at its point of declaration, `Env.recs`), in declaration order class by class,
  the class's own first when its declaration is the set's latest; with the class of its implicit object
  parameter (section 7). No `FunId` is added: the call carries the named function's, and the machine runs
  its definition (MODEL 3; `Formal/Binding.lean`, `candidates_in_set`). All the forms of a call reach it:
  `f()` in a member function, `this->f()`, `d.f()`, `p->f()`, `d.D::f()`, `D::f()` and, through the base,
  `B::f()` (`mudecl-fn-call-forms.cpp`); from a static member function of `D` a static one with the
  contrived object of [over.call.func]/3, a non-static one ill-formed (`ill-mudecl-fn-static-contrived.cpp`);
  from `D`'s constructors and destructor, virtual calls by [class.cdtor]/4 (`mudecl-fn-ctor-dtor.cpp`,
  `mudecl-fn-calls.cpp`); from a class derived from `D` through `D`'s set (`mudecl-fn-further-derived.cpp`);
  through a `dynamic_cast` and in a handler (`mudecl-fn-dyncast-handler.cpp`). [namespace.udecl]/14 is
  checked at the class's closing brace for the declarations the using-declarator names, after /11's hiding:
  the parser records those of the lookup set not accessible at its locus (`MemberUsing.inaccessible`,
  `Lookup.inaccessibleQ`, each declaration judged as the set's first was before), and semantic analysis
  reports one that is not hidden, with the parser's former message (`ill-mudecl-example-16.cpp`; a private
  overload hidden by the class's function is not named, `using-declarator-hidden-inaccessible`, Clang and
  GCC rejecting it, and `using-declarator-hidden-inaccessible-earlier`, Clang). [namespace.udecl]/10 in a
  class: a member function a using-declarator names conflicts with no member function of the class (both
  non-static, their object parameters are references to different classes, [basic.scope.scope]/3;
  otherwise, with one parameter-type-list, /11 hides it) and with none another using-declarator names,
  both being functions (`Denot.mfn`): two using-declarators naming `B1::f(int)` and `B2::f(int)` are
  well-formed (`mudecl-fn-two-bases-same.cpp`), a call that cannot choose between them ambiguous
  ([over.match.best.general]/3, `ill-mudecl-fn-two-bases-same.cpp`). /8 for functions as for other members
  (`ill-mudecl-fn-duplicate.cpp`). A member using-declarator's events are passed by analysis's point at its
  place in the member-specification, as member functions' are (`Env.pastUsings`, C++ `pastUsing`): S27 never
  moved the point past them, so a search in the class after a using-declarator that followed the class's
  last member before it did not see it; with S27's members the same declaration was found through the base
  class, so only `homes` differed, and no outcome of `tests/run` changed; with functions it made a search
  differ from the complete class's (found by `mudecl-fn-in-definition.cpp`, fixed here, both tools).
- **[I]** (S28) Access for functions named by member using-declarators ([class.access.general]/4: "for an
  overload set, access control is applied only to the function selected by overload resolution"): each
  candidate carries as which members access control sees it (`Cand.homes`, `Env.homesOf`), the
  using-declarator's class and access for one found through it, and only the selected one is checked
  (`mudecl-fn-access.cpp`: a private `using B::f;` beside a public `E::f(double)` leaves `e.f(0.5)`
  accessible; `ill-mudecl-fn-access-private.cpp`: `e.f(0)` selects `B::f(int)` through it), with
  [class.protected]/1 against the using-declarator's class (`ill-mudecl-fn-protected.cpp`,
  `mudecl-fn-access-further.cpp`, `ill-mudecl-fn-access-further.cpp`, `ill-mudecl-fn-access-made-private.cpp`,
  `mudecl-example-16.cpp`). The C++ mirror's messages of member calls and of [class.member.lookup]/6, which
  were generic, are now the reference's (`memberCall`, `differsErr`).
- **[I]** Not accepted yet: overloading a function with C language linkage ([dcl.link]) or `main`, a
  default argument of a member function (a complete-class context, [class.mem.general]/7), the
  composite pointer type of similar pointer types that differ below the first level ([expr.type]/4.6,
  in comparisons and `?:`: before S3 these were reported ill-formed).
- **[D]** Since S4 every overload resolution of the subset is this one: calls of functions, of member
  functions (below), constructors and assignment operators all form the sequences with `stdSteps`,
  `icsValue`, `icsRef`, `icsList` and `icsObject` and select with `choose`, the tournament of
  section 7. The partial rankings that constructors and assignment operators had before are gone.

Classes (`formal/Cxx/Sema/Elab.lean`, `elabClass` and the initializers; the
layout in `formal/Cxx/Sema/Types.lean`):

- **[D]** A class is a distinct type, an entity whose ID the parser decides from the key of its
  first declaration (section 3: its name and target scope, or for an unnamed one the event of its
  first declaration). `class-key identifier ;` declares it unless a class of that
  name is declared in the same scope ([dcl.type.elab]/2); a class-specifier
  defines the one so declared, else a new one, the key giving the same class as that lookup; its name is declared after its
  identifier ([basic.scope.pdecl]/3). It is incomplete until the closing
  brace ([class.mem.general]/11), so no member, object or `sizeof` may have
  its type there, and a second definition is ill-formed ([basic.def.odr]/2).
  An elaborated-type-specifier finds only type names ([basic.lookup.elab]/1),
  so it finds a class hidden by a variable, and must agree in kind
  ([dcl.type.elab]/7).
- **[D]** Members are public by default after `struct`, private after `class`
  ([class.access.general]/3). With no member functions or friends, naming a
  private or protected member is always ill-formed (/1). A class is an
  aggregate if every member is public ([dcl.init.aggr]/1), and
  standard-layout if all members have the same access and none is a
  reference or of a class that is not standard-layout ([class.prop]/2).
- **[D]** `E1.E2` designates the member subobject; it is an lvalue if `E1` is
  one and an xvalue otherwise, a prvalue `E1` being materialized
  ([expr.ref]/2, /8). Its qualification is the union of the object's and the
  member's. A reference member gives an lvalue of the referenced type. The
  subscript of an xvalue array is an xvalue ([expr.sub]/2). An xvalue is not
  an lvalue for `&`, assignment or a reference to non-const, and binds a
  reference to const directly ([dcl.init.ref]/5.3).
- **[D]** List-initialization of a class follows [dcl.init.list]/3: a
  designated list for an aggregate, one element of the same class (the copy
  constructor), aggregate initialization, value-initialization for `{}`, and
  otherwise no constructor matches. In aggregate initialization a clause
  appertains to an element of class type when the element is not an
  aggregate, has no elements, or the clause is braced or an expression of the
  class; otherwise the braces are elided ([dcl.init.aggr]/15). Elements
  without a clause are copy-initialized from `{}`, which a reference cannot be
  (/6). Designators name members in non-decreasing order, none twice
  ([dcl.init.list]/3.1, [dcl.init.general]/20); with no base class a clause
  without a designator in such a list appertains to nothing
  ([dcl.init.aggr]/4; base classes below). `.m = e` copy-initializes the member, so an aggregate
  member is not brace-elided and narrowing is ill-formed (/5).
- **[D]** Default-initialization calls the implicit default constructor,
  deleted by a reference member, a const member of a type that is not
  const-default-constructible, or a member whose own is deleted
  ([class.default.ctor]/2); a const object needs a const-default-constructible
  type ([dcl.init.general]/7). `T()` value-initializes: zero, then the default
  constructor (/8). Assignment of a class calls one of its assignment operators
  (below). `x = {v}` is `x = t` with `T t = {v}` for a scalar, and initializes
  the parameter of the assignment operator for a class ([expr.assign]/8).
- **[D]** The implicit copy constructor and copy assignment copy member by
  member ([class.copy.ctor]/15, [class.copy.assign]/12), so each scalar is
  read and one with an erroneous value is erroneous behavior
  ([basic.indet]/2); an `unsigned char` member carries its erroneous value
  (the exception of /2), and a `std::nullptr_t` is not read ([conv.lval]/3).
  Compilers copy the bytes, which erroneous behavior allows.
- **[D]** A reference bound to a temporary, or to a subobject of one reached through the forms of
  [class.temporary]/6, extends the temporary's lifetime: the temporary, with an ID of its own, is
  created where the initializer evaluates it (`TExpr.extend`, section 9.1; until S43 it was declared
  first, through member access and subscripts of an array operand only).
- **[D]** A member access whose object expression designates an object of
  another type is undefined ([expr.ref]/10), and so is a class copy or an
  assignment through such a glvalue ([basic.lval]/11). `static_cast` from
  `void*` yields a pointer to the pointer-interconvertible object of the
  target type if there is one: a standard-layout class object and its first
  member, transitively ([expr.static.cast]/12, [basic.compound]/7).
- **[D]** Pointers into one allocation compare equal when they represent the
  same address ([expr.eq]/4), computed from the layout, so the end of one
  member can equal the next. Relational comparison orders elements of one
  array, a past-the-end pointer as element `n`, and different members of one
  object or their subobjects by declaration order; equal pointers satisfy `<=`
  ([expr.rel]/4, /5).
- **[D]** [class.mem.general]/7: a reference member has the size, alignment
  and offset of a pointer. **[I]** Target policy, the Itanium C++ ABI as on
  arm64 Darwin and x86-64 Linux ([basic.align]/1, [expr.sizeof]/2,
  implementation-defined): a scalar is aligned to its size; members are placed
  in declaration order, each at the next offset aligned for it; the size is
  rounded up to the alignment; a class without members has size 1. Bit-fields
  below.
- **[D]** A pointer to data member is formed by `&C::m`, not parenthesized
  ([expr.unary.op]/3, /4), and has the member's type; there is none to a
  reference member or to void ([dcl.mptr]/4). A null pointer constant converts
  to the null member pointer value ([conv.mem]/1), which converts to `false`
  ([conv.bool]); pointers to members compare only for equality ([expr.eq]/5).
  `E1.*E2` designates the member of the object, an lvalue if `E1` is one and
  an xvalue otherwise, qualified as for `E1.E2`; `E1` is sequenced before
  `E2`; a null member pointer value, or an object of another class, is
  undefined ([expr.mptr.oper]/2 to /6). A non-static data member named
  without an object is ill-formed except to form a pointer to member or in an
  unevaluated operand ([expr.prim.id.general]/4). **[I]** Target policy: a
  pointer to data member has size and alignment 8 (Itanium: a `ptrdiff_t`
  offset). **[I]** The value (S13, `TExpr.memPtr`, `Val.memPtr`; C++ `TK::MemPtr`, `VK::MemPtr`) is
  the path of the subobject it selects in an object of its class: `[k]` for the member at index `k`
  among the class's subobjects, `[k, j]` for the member `j` of the anonymous union member `k`, a
  direct member of the class too ([class.mem.general]/3); and no path for the null member pointer
  value. Nothing finds the member by name at run time: `E1.*E2` appends the path to `E1`'s
  (`.memAccess`). Until S13 it was the index `k`, -1 for the null value, which could not select a
  member of an anonymous union member; nothing in the subset can observe the representation. The
  object representation is not modelled (an Itanium offset would be the same for every member of a
  union). **[I]** Since S18 the value (`MemPtrV`, section 9.1) also has the class `cls` of the member
  and the parts that relate it to the class `X` of its type, at most one not empty: `down`, the path of
  base-specifiers from `X` to its `cls` subobject, after implicit conversions ([conv.mem]/2), and `up`,
  the path from `cls` to its `X` subobject, after `static_cast` ([expr.static.cast]/11). The value of
  `&C::m` has neither and keeps its S13 meaning (`apply_memPtr`, `toDerived_memPtr` in
  `Formal/MemPtr.lean`). Semantic analysis records each conversion with its path in the typed tree
  (`.memPtrConv d p`, `.memPtrCast d p`; C++ `TK::MemPtrConv`, `TK::MemPtrCast`) and the machine and
  constant evaluation only apply `MemPtr.toDerived` and `MemPtr.toBase`: a conversion to `D` by `p`
  puts `p` before `down`, or cancels `p` against the end of `up`, either `up` ending with `p` (the rest
  of `up` must lead from `cls` to a `D`) or `p` ending with `up` (the rest of `p`, which must lead from
  `D` to a `cls`, becomes `down`), the classes checked by the layouts; a cast to the base class at `p`
  puts `p` after `up`, or removes it from the start of `down`, or, if `down` is a proper start of `p`,
  makes the rest of `p` the `up`. `E1.*E2` appends `down` and the member's path to `E1`'s path; with
  `up` the object must be the `X` subobject at `up` of an object of class `cls` (its path ends with
  `up` and the object there is of class `cls`), whose path is used instead, and otherwise its most
  derived object does not contain the member ([expr.mptr.oper]/4). This is the Itanium arithmetic: the
  offset of the member in `cls`, plus the offsets of `down`'s bases, minus those of `up`'s, applied to
  `E1`'s address; the tests compare the selected subobjects by address with Clang's and GCC's binaries,
  with bases at nonzero offsets. Proved in `Formal/MemPtr.lean`: applying a converted value to a `D`
  is applying the original to its base class subobject at the path (`apply_toDerived`, [conv.mem]/2's
  "the same as if indirecting ... with the B subobject of D"), the cast back gives the original value
  (`toBase_toDerived`, [expr.static.cast]/11's "points to the original member"), and converting by `p`
  then `q` is converting by `q ++ p` (`toDerived_toDerived`, for values without `up`). Conversions in
  constant expressions are evaluated likewise (`constMemPtr`), an undefined one not being constant
  ([expr.const.core]/2): `enum { E = static_cast<int B::*>(&D::y) != &B::x }`, a static const data
  member's initializer and a const variable's (`memptr-conv-constant.cpp`), and a static data member of
  pointer to member type is constant-initialized by a conversion (`memptr-conv-static-constant.cpp`).
  GCC folds an undefined conversion as a constant (catalogue `memptr-conversion-undefined-constant`).
- **[D]** [expr.eq]/5: two null member pointer values compare equal, a null one and another unequal;
  pointers to (possibly different) members of the same union compare equal; otherwise they compare
  equal if they refer to the same member. Since S18 (`memPtrEq` in `formal/Cxx/Sema/MemPtr.lean`, C++
  `memptr::eq`): the result is unspecified, and the machine stops (`unspecified-memptr-classes.cpp`, the
  first example of /5), if both values refer to members of classes neither a base class of the other,
  a value with `up` referring to a member of `cls` and one without to a member of the type's class
  (below, [I]); otherwise they are equal if they select the same subobject of a hypothetical object of
  the class: the same `up` and `down` and the same first `n` steps of the member's path, `n` as below.
  So the second example, with data members, gives `pdl == pdr` false and `pb == pl` true
  (`memptr-conv-eq-example.cpp`). As an unspecified result, the unspecified case is not a constant
  expression ([expr.const.core]/2; Clang and GCC fold it, to `false` and `true`: catalogue
  `memptr-unspecified-equal-constant`). The S13 rule follows. Semantic analysis decides which comparison applies, from the
  class of the operands' type, and records it in the typed tree (`.memPtrCmp ne n`, `Env.memPtrDepth`;
  C++ `TK::MemPtrCmp`, `memPtrDepth`): two values that are not null are equal if the first `n` steps of
  their paths are, with `n` 0 for a union (every value of type `T U::*` selects a member of `U`, which
  has no base class), and 1 for another class (the members of one anonymous union member, `[k, j]`
  and `[k, j']`, are members of the same union; members at different places are different members).
  The class-key comes from the log, so the depth is known in the class's own definition. The machine
  only compares what it is given (`memPtrEq`, which constant evaluation shares, so `static const
  bool b = &S::a == &S::b;` is a constant expression). `Formal/MemPtr.lean` proves the equality
  reflexive and symmetric, that a null value equals only a null one, and the two depths' meaning,
  restated in S18 for the new values (and that values of one class with different parts are unequal,
  `memPtrEq_parts`). The operands' composite pointer type ([expr.type]/3) needs the same member type,
  the qualification aside, and the same class or a class and a class derived from it (reference-related,
  [dcl.init.ref]/4), and is then the derived class's, qualification-combined: the other operand is
  converted by [conv.mem]/2 (S18; ill-formed for an ambiguous, inaccessible or transitively virtual base
  class or an incomplete derived class), and a null pointer constant converts to the other's type
  ([conv.mem]/1); member types that are similar but not the same are not in the reference yet. A
  relational comparison is ill-formed ([expr.rel]/2), and `?:` converts its operands likewise
  ([expr.cond]/7.4; `memptr-conv-cond.cpp`). Bug fixed in S18: both implementations called `b ? p : q`
  ill-formed for `p` of type `int S::*` and `q` of type `const int S::*`, whose composite pointer type is
  `const int S::*` (`memptr-cond-qualification.cpp`). Bugs fixed in S13: `&U::a == &U::b` for a union `U` was `false` in both
  implementations, the values being different indices; the reference compared the operands' types'
  qualification instead of their class, so it accepted `&A::x == &B::y` and rejected
  `const int S::*` against `int S::*` (the C++ implementation was right on both). Clang's constant
  evaluation gets the union case wrong, though its generated code does not (catalogue
  `memptr-union-equal-constant`), so the programs in `tests/run` compare values passed to functions.
- **[I]** Pointers to members between a base and a derived class are read per subobject (S18; candidate
  Core issue). The draft speaks of classes: [conv.mem]/2 makes the conversion to `D` undefined "if class
  `D` does not contain the original member and is not a base class of the class containing the original
  member", yet "the result refers to the member in `D`'s instance of `B`" and "is the same as if
  indirecting through the pointer to member of `B` with the `B` subobject of `D`"; [expr.static.cast]/11
  defines the cast to `B` "if class `B` contains the original member, or is a base class of the class
  containing the original member"; and [expr.mptr.oper]/4 makes `E1.*E2` undefined only if `E1`'s most
  derived object "does not contain the member to which `E2` refers". Clang, GCC and the Itanium C++ ABI
  follow subobjects: the value is an offset. We read "contains the original member" as containing the
  original member's subobject, and "is a base class of the class containing it" as being that
  subobject's base class subobject, along the paths the value records; a conversion or cast that leaves
  them is undefined (`MemPtr.toDerived`, `MemPtr.toBase` give none), and `E1.*E2` with `up` is undefined
  unless `E1` is the `X` subobject at `up` of an object of class `cls`. For values whose paths cancel
  (all of them in programs that only convert along one chain) this is the class wording. The gaps,
  where the class wording defines what we call undefined: (1) `A::a` reached through the B side of
  `D : B, C` (both derived from `A`) as `int D::*`, then `static_cast<int C::*>`: C contains `A::a` by
  inheritance, so the cast is defined by /11, but no member of C's subobjects is the original one; the
  Itanium offset applied to the C subobject of a D selects the B side's `a` (GCC's constant evaluation
  too, catalogue `memptr-cast-other-subobject-constant`), applied to a C that is not in a D it reads
  outside the object, though C "contains" `A::a`; Clang's constant evaluation calls the cast not
  constant, as we do (`ub-memptr-cast-diverging.cpp`). (2) `&D0::m` cast to `int X::*` through `L`, for
  `D0 : L, R` with both derived from `X`, then converted to `int R::*`: R is a base class of D0, so
  [conv.mem]/2 defines it, but R's X is not the X the value applies to, so no object makes the result
  usable (`ub-memptr-conv-other-side.cpp`). (3) `E1.*E2` for a value cast to a base class applied to an
  object that is not that base class subobject of an object of the member's class, whose most derived
  object nevertheless contains the member by class (a C not in a D, as in (1)). Where the class wording
  is undefined, so is our reading: a class neither containing the member nor a base class of its class
  never meets the paths (`ub-memptr-cast-unrelated.cpp`, `ub-memptr-conv-unrelated.cpp`), and an object
  of a class unrelated to the member's never ends with `up` at an object of that class
  (`ub-memptr-cast-apply.cpp`, `ub-memptr-cast-apply-sibling.cpp`, the note of [expr.static.cast]/11).
- **[I]** [expr.eq]/5's "refers to a member of class C1": a value converted to a derived class refers
  to a member of the derived class, of the value's type ([conv.mem]/2: "it refers to the base class
  member as if it were a member of the derived class"), and a value cast to a base class to a member of
  the class it was cast from, the class `cls` of the member (S18; candidate Core issue, the wording does
  not say which class a converted value's member is a member of). So `&C1::a` and `&C2::b` converted to
  `int X::*` for `X : C1, C2` refer to members of X and compare unequal, as members of different
  subobjects, not unspecified; after casts to a base class Y of E1 and of E2, `E2 : E1`, values referring
  to `E1::a` and `E2::b` refer to members of classes one a base class of the other and compare unequal
  (`memptr-conv-eq-derived-classes.cpp`); Clang and GCC agree. Only two values cast from classes neither
  a base class of the other give the unspecified result; the machine finds the relation of the two
  classes from the layouts (`MemPtr.related`), constant evaluation from those of the classes complete
  at its point.
- **[I]** [stmt.return]/6 uses "temporary expression", which the draft does
  not define. We read it as a glvalue reached, by the forms of
  [class.temporary]/6, from a temporary materialized in the operand of the
  return statement, and apply it to a constituent reference of the returned
  object as well ([intro.object]/12). Candidate editorial issue. Since S43 the forms include the casts'
  lvalues that designate a temporary they bind (`boundTemp`: `return static_cast<const int&>(1);` and
  `return (0, static_cast<const int&>(1));` are ill-formed), and so do [class.base.init]/8 and /13.
- **[I]** [expr.static.cast]/12 makes the pointer value unspecified when the
  address does not satisfy the target's alignment. An allocation is aligned to
  its own type; a conversion whose alignment that does not guarantee stops as
  `unspecified`, like the other unspecified results.
- **[I]** A scalar glvalue that designates a class or array object would access
  its object representation. With a character type that is allowed
  ([basic.lval]/11) but not modelled, and the machine stops at a limit;
  otherwise it is undefined. Accesses between two scalar types are not
  checked yet.

Member functions (`formal/Cxx/Sema/Elab.lean`, `elabMethod`; the bodies are
parsed by `methodBodies` in `formal/Cxx/Syntax/Parser.lean`):

- **[D]** A member function body is a complete-class context
  ([class.mem.general]/10, /11). The parser keeps it as tokens until the closing
  brace and then parses it with every member in scope, so a member declared later
  hides a type of an enclosing scope there; semantic analysis elaborates it at
  the closing brace too, with the class complete. Names of enclosing scopes are
  those declared before the class ([basic.lookup.general]/2,
  [class.member.lookup]/3); for a definition `C::f` outside the class, those
  declared before it, after the class scope ([basic.scope.class]/1).
- **[D]** A non-static member named in a member function of its class, unqualified
  or as `C::m`, is `(*this).m` ([expr.prim.id.general]/2); elsewhere only a data
  member in an unevaluated operand may be named so (/4). `this` is a prvalue
  "pointer to cv X" in a member function of X with cv-qualifier-seq cv
  ([expr.prim.this]/4) and ill-formed elsewhere (/6). A member function is named
  only as the left operand of a call ([expr.ref]/8).
- **[D]** A call `E.f(args)` initializes the implicit object parameter, a
  reference to cv X, with the object expression, a prvalue being materialized
  ([expr.call]/7, [over.match.funcs.general]/4, /5): a non-const member function
  is not called for a const object, but is for a prvalue (without a ref-qualifier). The object expression
  is evaluated before the arguments (/8); the body runs with `this` pointing to
  the object. Calling it for an object outside its lifetime, or through a
  glvalue of another class, is undefined ([basic.life]/7, /8, [expr.ref]/10).
- **[D]** Members, member functions included, can name the private and protected
  members of their class, of any object of it, and so can local classes of their
  member functions ([class.access.general]/1, /2). A variable of an enclosing
  function is not odr-usable in a member function of a local class
  ([basic.def.odr]/10); in an unevaluated operand it is not odr-used.
- **[D]** A member is declared once in its class ([class.mem.general]/8), a
  function and a data member do not share a name ([basic.scope.scope]/6), a
  definition outside the class must match a declared member
  ([dcl.meaning.general]/3) and is the only redeclaration allowed there
  ([class.mem.general]/9), and a function has one definition
  ([basic.def.odr]/2).
- **[D]** Overloaded member functions (S4; `checkM` in `elabClass`, the call in `elabExpr`). Two member
  functions of one name with the same parameter-type-list correspond, and so declare the member twice,
  unless both are non-static and their object parameters do not correspond
  ([basic.scope.scope]/3, /4): they differ in cv-qualification, or both have ref-qualifiers and these
  differ. So `f()` and `f() const` are overloads, and so are `f()` and `f() const &` (their object
  parameters `X&` and `const X&` differ even after removing the references), while `f()` and
  `f() &&` conflict, and a static member function conflicts with any non-static one of the same
  parameter types. GCC accepts the last two pairs as overloads (catalogue entry
  member-ref-qualifier-correspond). A ref-qualifier (`&`, `&&`, after the cv-qualifier-seq,
  [dcl.fct]/1) is only on a non-static member function (/11). A definition outside the class names
  the overload with its parameter-type-list and qualifiers. Each overload is a function of the table
  (section 3).
- **[D]** A call of a member function ([over.call.func]/2, /3) is overload resolution among the member
  functions that lookup finds ([class.member.lookup]: the declaration set of the lookup set of the
  name), for an argument list with the implied object argument first: the object expression of a
  member access, `(*this)` for a name used without one in a member function of the designating class
  or of a class derived from it, and otherwise a contrived object. The implicit object parameter of a
  non-static member function is a reference to cv X, an rvalue reference with the ref-qualifier `&&`
  ([over.match.funcs.general]/4), bound only by standard conversions (`icsObject`,
  [over.best.ics.general]/9): a derived-to-base Conversion for an object of a derived class, the
  same for every candidate, so the qualification decides ([over.ics.rank]/3.2.6) and with
  ref-qualifiers the binding of an rvalue (/3.2.3, which does not apply to an implicit object
  parameter without one). An rvalue binds one without a ref-qualifier even if it is not const (/5).
  A static member function's implicit object parameter and the contrived object match anything,
  neither better nor worse ([over.best.ics.general]/8). Selecting a non-static member function for a
  contrived object is ill-formed (/3); a static one called by member access evaluates the object
  expression and discards it ([class.static.general]/1). Access and deletedness are checked on the
  selected function.
- **[D]** [basic.def.odr]/12: a function that is odr-used, that is called in a
  potentially-evaluated expression (/8), has a definition. No diagnostic is
  required; the reference gives one, found by walking the typed program, so a
  function that is declared and never called needs none.
- **[I]** Not accepted yet: a default argument of a member
  function, pointers to member functions, and naming a constant of an enclosing function in a
  member function of a local class, which is not an odr-use where an
  lvalue-to-rvalue conversion is applied at once ([basic.def.odr]/5) but needs the
  potential results of an expression, not modelled yet.
- **[D]** A call, of a function, a member function, a constructor or an assignment operator, and a
  plan of destruction carry the ID of the function semantic analysis selected (section 3); the
  machine runs that function's definition (`Program.def?`, which `def?_fn` proves gives only a
  definition of that function), and finds no function by name. A function without a definition that
  the machine models, C's `putchar`, is known by its key: the name with C language linkage
  ([dcl.link]/7). `main` is the function semantic analysis records as it ([basic.start.main]/1).

Default member initializers (`dmiInits` and `elabClass` in
`formal/Cxx/Sema/Elab.lean`):

- **[D]** A default member initializer is a complete-class context
  ([class.mem.general]/10): kept as tokens, parsed and elaborated at the closing
  brace, after the class layout and before the member function bodies, in the
  class scope, with `this` a prvalue "pointer to X" ([expr.prim.this]/5). `= e`
  copy-initializes the member, a braced list list-initializes it (narrowing is
  ill-formed). One that binds a reference member to a temporary, or to a
  subobject of one, makes ill-formed each use of it ([class.base.init]/13 and
  its example), not the class.
- **[D]** It is used wherever the member is initialized without an initializer
  of its own: by default-initialization through the implicit default
  constructor ([class.default.ctor]/4, [class.base.init]/9), by aggregate and
  designated initialization for members without a clause ([dcl.init.aggr]/6),
  and so by value-initialization after zeroing ([dcl.init.general]/9);
  recursively for members of class type without one. The initializations
  happen in declaration order (/8), each with `this` pointing to the object
  whose member it initializes. A copy copies the member, it does not re-run the
  initializer.
- **[D]** (S32) [intro.execution]/5: a default member initializer that a constructor uses is a
  full-expression of its own ("an expression that is not a subexpression of another expression and that is
  not otherwise part of a full-expression": it is lexically in the class, outside the full-expression that
  invokes the constructor), so its temporaries are destroyed at its end ([class.temporary]/4), before the
  next member is initialized; for a user-provided constructor, an implicitly defined or defaulted one
  performed in place (`dmiInits.members`: `D d;`, `D()`, `D d = D();`, `X x{}` of a class that is not an
  aggregate, a member, a base class subobject, a virtual base class subobject, an array's elements) and an
  inherited constructor's plan (`inheritInits`, [class.inhctor.init]/1). One that aggregate initialization
  uses ([dcl.init.aggr]/6: `D d{};`, `D d = {};`, a member copy-initialized from `{}` that is an aggregate)
  is part of the enclosing full-expression ("including evaluating default member initializers of an
  aggregate"; catalogue `aggregate-default-member-initializer-temporary`, Clang). Semantic analysis marks
  the first kind (`fullExpr` in `dmiInits.memberDefault` unless `copyList`; `TExpr.fullStart`,
  `TExpr.fullEnd`, C++ `TK::FullStart`, `TK::FullEnd`), the machine follows the marks, and nothing else in
  the lists changes (`Formal/Construction.lean`, `unmarkFull_fullExpr`, `memberDefault_dmi`). Before S32 the
  machine ran a user-provided constructor's list one step at a time, each in a full-expression of its own,
  which gave a braced default member initializer or mem-initializer of several steps (`A x = {S().v,
  S().v};`, `x{S().v, S().v}`) a full-expression per step, and an in-place implicit constructor's list in the
  enclosing full-expression; a mem-initializer of several steps is marked too since (`fullSteps`).
  Constant initialization ([basic.start.static]/2) is unchanged: the marks are no values (`constInit`), and a
  temporary with a non-trivial destructor makes the initialization dynamic anyway.
- **[D]** A member with a default member initializer does not make the default
  constructor deleted ([class.default.ctor]/2) and counts toward
  const-default-constructibility ([dcl.init.general]/7); a class with one is
  still an aggregate ([dcl.init.aggr]/1).
- **[I]** Policy for CWG 2335 (DESIGN.md, component 3): a default member
  initializer of a class is not used before every one of them is elaborated,
  so one that value-initializes or aggregate-initializes its own class is
  ill-formed, as [class.mem.general]/12 says for the default constructor and as
  Clang and GCC do.
- **[I]** The machine does not track the lifetime of subobjects separately.
  Reading, in a default member initializer, a member declared later, before its
  initialization, is undefined ([basic.life]/8); the machine sees its zero when
  the object was zero-initialized first, and otherwise reports the erroneous
  value. Either way it does not report undefined behavior, which section 9.5
  allows.

Constructors (`selectCtor`, `copyFrom`, `classArgs`, `ctorInitsOf` and `elabClass` in
`formal/Cxx/Sema/Elab.lean`):

- **[D]** A class has the constructors it declares, with `explicit`, `= default`
  and `= delete` on their first declaration, and those implicitly declared: a
  default constructor if it declares none ([class.default.ctor]/1), a copy
  constructor if it declares no copy constructor ([class.copy.ctor]/6): `X(const X&)` if each
  potentially constructed subobject of a class type M (or array thereof) has a copy constructor
  whose first parameter is `const M&`, else `X(X&)` (/7; before S8 always `X(const X&)`, deleted
  where a member could not be copied from a const object). One declared by the program, including a defaulted or
  deleted one, makes it not an aggregate ([dcl.init.aggr]/1). A constructor
  taking its own class by value is ill-formed ([class.copy.ctor]/5); only a
  default or copy constructor may be defaulted ([dcl.fct.def.default]/1).
- **[D]** Each form of initialization selects a constructor
  ([dcl.init.general]/16): direct-initialization (`T x(a, b)`, `T(a, b)`, casts,
  mem-initializers) among all of them, copy-initialization from another type
  among the non-explicit ones ([over.match.copy]), list-initialization of a
  class that is not an aggregate among all, ill-formed if an explicit one is
  chosen in copy-list-initialization ([over.match.list]/1), default-initialization
  the one without parameters, explicit ill-formed where the object is
  copy-initialized from `{}` ([over.match.ctor]/1). A prvalue of the class
  initializes the object itself (/16.6.1). Narrowing does not affect the choice;
  it makes a list-initialization that needs it ill-formed afterwards
  ([dcl.init.list]/3.7). A deleted or inaccessible choice is ill-formed
  ([dcl.fct.def.delete]/2, [class.access.general]/1).
- **[D]** The choice of constructor is overload resolution ([over.match.ctor], [over.match.copy],
  [over.match.list], second phase: the subset has no initializer-list constructors), `chooseCtor`:
  the candidates with as many parameters as arguments ([over.match.viable]/2), viable when each
  argument has an implicit conversion sequence (/4), the best by the tournament. Copy-initialization
  from another type ([over.match.copy]) converts the argument by standard conversions only, and so
  does the second phase of [over.match.list] for one element that is itself a list and converts to
  the class or a reference to it ([over.best.ics.general]/4). A glvalue of the class or of a class
  derived from it is copied by the constructor this selects with the object as the argument
  (/16.6.2.1), so of `X(X&)` and `X(const X&)` the first copies a non-const lvalue (/3.2.6) and a
  constructor taking the derived class beats the copy constructor's derived-to-base Conversion. In
  forming a user-defined conversion sequence, several viable constructors none of which is best give
  the ambiguous conversion sequence ([over.best.ics.general]/12, [over.ics.list]/7). Before S4 a
  choice among several viable candidates that the old partial ranking did not decide was rejected
  as not in the reference.
- **[I]** The constructor that copies a glvalue is called with its reference bound directly to the
  object or to its base class subobject; one selected with a parameter that needs another conversion
  (a user-defined conversion of the object, or a base class taken by value) is not in the reference
  yet. Overload resolution selects such a constructor only where no copy constructor is viable.
- **[D]** A constructor first initializes its object ([class.base.init]): a
  delegating one by its target constructor (/6), others member by member in
  declaration order whatever the order of the mem-initializers (/15), each by
  its mem-initializer as a direct-initialization (/7), else its default member
  initializer (/9, /12), else by default-initialization, which is ill-formed for
  a reference or a const member of a type that is not const-default-constructible
  ([dcl.init.general]/7, /9). Each of these is a full-expression (/7, note; [intro.execution]/5: a
  default member initializer as one of its own, S32, above). Then the
  body runs, with `this` pointing to the object, not to const. A mem-initializer
  names a direct member, the direct base class or the class, once (/2, /5); a delegating one stands
  alone (/6); one that binds a reference member to a temporary is ill-formed
  (/8).
- **[D]** Value-initialization by a user-provided default constructor is
  default-initialization, without zeroing; with an implicit or defaulted one the
  object is zeroed first ([dcl.init.general]/9). So `T x{}` and `T()` call the
  constructor directly when it is user-provided.
- **[D]** A copy constructor that is implicit or defaulted is trivial, and copies
  the cells, when every member's is ([class.copy.ctor]/11); otherwise it copies
  member by member from its parameter, `X&` or `const X&`, calling the members' copy constructors
  for lvalues of that constness (/15), and each such function is a definition of its own (before
  S8 the defaulted ones of a class shared one, which copied from a const object). It is deleted
  when a member cannot be copied from an lvalue of its type, const for a parameter `const X&`
  (/10), and when it is defaulted with `const X&` where the implicit one would take `X&`
  ([dcl.fct.def.default]/2). A user-provided one is called for every copy of a glvalue,
  in initialization, argument passing and return; never for a prvalue
  (/16.6.1, [stmt.return]/2).
- **[I]** A copy that the draft allows an implementation to omit
  ([class.copy.elision]/1, returning a named local) is always performed. Tests
  avoid observing it: Clang and GCC omit it.
- **[I]** Value-initialization of an aggregate zeroes it first, also where one of
  its members of class type has a user-provided default constructor, whose
  members are then not left indeterminate. Reading such a member would be
  erroneous; the machine sees zero.
- **[I]** Not accepted yet: a parenthesized aggregate initialization
  ([dcl.init.general]/16.6.2.2, `T x(a, b)` for an aggregate), a constructor defaulted
  or deleted outside its class. (Until S47 also a declaration `T x(U(...))` whose parenthesized list starts with a
  type; since S47 [dcl.ambig.res]/1's trial parse decides it, section 14's [D] on `couldBeParams`.)

Destructors and the end of lifetimes (`destroyObj`, `fullExprD` and `destroyAll` in
`formal/Cxx/Eval/Machine.lean`):

- **[D]** A class has one destructor, `~C()`, user-declared or implicitly declared
  ([class.dtor]/1, /2, /4). It is trivial unless user-provided or a member's is not
  (/8); the program lists the classes whose destructor is not. Destroying an
  object of one runs the body, with `this` pointing to it, not to const (/5),
  then destroys the members in the reverse order of their declaration (/13);
  an array's elements are destroyed from the last.
- **[D]** Destructors run ([class.dtor]/14): for the variables of a block when
  control leaves it, by its end or by `break`, `continue` or `return`, in the
  reverse order of their construction ([stmt.dcl]/2); for temporaries as the
  last step of their full-expression, in the reverse order of their
  construction ([class.temporary]/4, /8), except one bound to a reference, which
  is a variable declared before it (/6); for the objects with static storage
  duration after `main` returns, in the reverse order of their initialization
  ([basic.start.term]/1, /4). A prvalue that initializes an object is not a
  temporary ([dcl.init.general]/16.6.1); a discarded one is
  ([expr.context]/2). Use of an object after its lifetime ended is undefined
  ([basic.life]/7).
- **[I]** Implementation-defined ([expr.call]/7): a parameter of a type with a
  destructor to run is destroyed at the end of the full-expression containing
  the call, as the Itanium C++ ABI and so Clang and GCC do; since S45 also a
  parameter of a class with a reference member (section 14, the policy entry);
  any other parameter's lifetime ends when the function returns. Since S46 the
  policy's other choice, `--param-end exit` (`ParamEnd.atExit`), destroys every
  parameter when its function exits (section 14).
- **[D]** [stmt.dcl]/2: a jump into the scope of a variable is ill-formed unless
  its initialization is vacuous ([basic.life]/2): default-initialization by a
  trivial constructor. Since part 3 a non-trivial default constructor made it
  non-vacuous; the check now counts that.
- **[I]** A destructor is odr-used where it is potentially invoked
  ([basic.def.odr]/9). The reference requires every user-provided destructor to
  be defined, also when no object of its class is ever destroyed.
- **[D]** A destructor may be deleted ([dcl.fct.def.delete]) or private or protected (S4). A destructor
  that is potentially invoked must be neither deleted nor inaccessible from the context of the
  invocation, the context of the object's construction ([class.dtor]/14; `Env.dtorCheck`): for a
  variable, its declaration, also with static storage duration; for a temporary, the expression that
  materializes it; for a parameter, the calling function ([expr.call]/7); for the result object of a
  function, its return statement ([stmt.return]/3); for the elements of an aggregate, the aggregate
  initialization ([dcl.init.aggr]/10); for the subobjects of a class, its non-delegating
  constructors ([class.base.init]/14) and its destructor (/13), the base class subobject with the
  object `*this` ([class.protected]/1). Every evaluated prvalue of class type initializes such an
  object, so semantic analysis checks each, and each materialization also in an unevaluated operand
  ([class.temporary]/1). A defaulted destructor, a defaulted default constructor and a defaulted copy
  constructor are deleted when a subobject's destructor is deleted or inaccessible from them
  ([class.dtor]/7, [class.default.ctor]/2, [class.copy.ctor]/10). GCC accepts aggregate
  initialization whose element has a destructor inaccessible from there (catalogue entry
  aggregate-element-destructor-access).
- **[I]** A class prvalue in an unevaluated operand that is not materialized creates no object, so
  `sizeof(X{})` and `sizeof(X())` do not invoke the destructor of X ([class.temporary]/1, [expr.sizeof]/1; `X()` is an
  expression there by [dcl.ambig.res]/2 and [dcl.name]/1, S47); Clang and GCC reject the first for a deleted
  destructor (catalogue entry unevaluated-prvalue-destructor), and on the second deviate for another reason, taking
  `X()` for a function type (`sizeof-function-type`, probe 2, the probe of this [I]).
- **[I]** Policy for CWG2999 and CWG3189: the first rule of [class.dtor]/7 for unions that P3074R7 added
  (the defaulted destructor of a union is deleted where its default constructor is not trivial, as
  with a default member initializer) is not applied; read strictly it makes `union U { int a = 5; };
  U u;` ill-formed, which Clang and GCC accept and the open issues question. S60: its second rule (a
  variant member with a default member initializer of a class type whose destructor is not trivial) is
  applied, the issues being about the first and the second narrower than the rule before P3074R7
  (`Env.unionDtorDeleted`); since S60 a union member of a class whose destructor is deleted, not public
  or not trivial is in the subset, and a union's destructor is deleted only by that second rule
  (docs/UNCLEAR.md, both entries on [class.dtor]/7).
- **[D]** (S61) Explicit destructor calls and pseudo-destructor calls ([expr.prim.id.dtor], [expr.ref]/4, /5,
  [expr.call]/4, [class.dtor]/13, /14, /16, /18). Parsing: after `.` or `->`, `~ type-name` and `nested-name-specifier ~
  type-name` (`dtorAccess`, `dtorShape`: the branch is taken only there, `Formal/DtorCall.lean`) are `Expr.dtorName` (C++
  `EKind::DtorName`), and so is the qualified-id `N::~T`, as `(*this).N::~T` ([expr.prim.id.general]/2); the parser makes the
  lookups of the type-name it can ([basic.lookup.qual.general]/4, types only, discarded when nothing or something ambiguous is
  found, `dtorTypeLookup`): in the scope the nested-name-specifier's own nested-name-specifier designates if it has one, else
  unqualified lookup, and records whether the name is member-qualified, so that semantic analysis also searches the object
  expression's class at its point (`Env.dtorClassLookup`: the class's injected-class-name first, then its member types, with
  their access, `Lookup.memberTypeAccessibleAt`). No event, read or schema field. `~decltype(...)` and a splice stop; a `~`
  followed by neither a type-name nor a computed-type-specifier is ill-formed; a nested-name-specifier of a namespace before
  `~` is ill-formed (/4: "shall nominate a type"). `~X()` stays the unary operator ([expr.unary.op]/10). Semantic analysis
  (`Env.dtorCallOf`, C++ `dtorCallOf`): only the postfix-expression of a call with no arguments ([expr.ref]/8.3,
  [expr.prim.id.dtor]/2, [class.dtor]/1); the type-name shall denote the lookup context (the nested-name-specifier's type, else
  the object expression's), cv ignored, under one of the lookups; an object expression of class type, complete ([expr.ref]/5),
  the destructor's class it or a base class of it (by a qualified name only), the destructor potentially invoked ([class.dtor]/14:
  not deleted, accessible with the destructor's class as the naming class and [class.protected]/1 by the object expression's
  class), a prvalue materialized ([class.temporary]/2) with its own destructor checked; virtual exactly when the destructor is
  virtual and the name unqualified (`dtorVCall`, [expr.call]/2, [class.virtual]/16): `TExpr.dtorCall cls fn obj vc` (C++
  `TK::DtorCall`), a prvalue of type void ([expr.call]/4). An object expression of scalar type: the pseudo-destructor of that
  same type ([expr.ref]/4), `TExpr.pseudoDtor ty glvalue obj` (C++ `TK::PseudoDtor`); of array or other type ill-formed. The
  machine: MODEL 9.1's S61 [D]. [I] (docs/UNCLEAR.md) A nested-name-specifier that designates a scalar type is accepted before
  `~`, as [basic.lookup.qual.general]/4's, [expr.prim.id.dtor]/3's and [class.dtor]/19's examples have it against /1's "shall
  designate a namespace, class, enumeration, or dependent type" (candidate Core issue; Clang and GCC accept them). [D] A
  qualified explicit call for a base class subobject runs that class's destructor in base-subobject mode, destroying no virtual
  base class subobject ([class.dtor]/13: "if X is the most derived class"); Clang 21 and GCC 16 run its complete-object
  destructor (catalogue `explicit-destructor-call-base-subobject-virtual-base`). GCC 16 accepts `d.~B()` for a base class `B`
  (catalogue `destructor-name-base-class-unqualified`). Probes of Clang 21 and GCC 16 (`tests/run`): [class.dtor]/16's example
  line by line on a variant member (`b|`, `db|`, `db|`, `b|`, `b|`), [basic.lookup.qual.general]/4's example, the lookup forms
  (typedef-names, `const`, member typedefs, names hidden by variables, `N::S::~S`, `::T::~T`, parenthesized), pseudo-destructors
  of every scalar kind, `this->~X()` and `X::~X()`, and the ill-formed forms (a deleted, private or protected destructor, another
  class or type, `~int`, not called, an array, a namespace qualifier, a private member typedef) agree with the draft.
- **[D]** (S62) Placement new-expressions ([expr.new], [new.delete.placement]) with the implementation's `<new>` (DESIGN.md
  component 12). Parsing (both parsers, `Parse.newExpr`, C++ `newExpr`): a new-expression is a unary-expression taken only at the
  keyword `new`, after `::` or not (`Formal/PlacementNew.lean`); a `(` after `new` begins a new-placement unless the
  parenthesized tokens are a nofun-type-id ([dcl.ambig.res]/2's note); then the parenthesized nofun-type-id or a new-type-id, the
  longest sequence of ptr-operators (/3), and the new-initializer, `( expression-list opt )` or a braced-init-list:
  `Expr.newE` (C++ `EKind::NewE`) with the point where it appears; a noptr-new-declarator (an array), a placeholder type and a
  braced-init-list in the new-placement stop, a function type in the parentheses is ill-formed. No event, read or schema field.
  Semantic analysis (`.newE` of `elabExprCore`, C++ `Sema::newExpr`): the allocated type a complete object type, not void, a
  reference or function type, an incomplete or abstract class ([expr.new]/1); the argument list of the allocation function, the
  size as a `std::size_t` prvalue and the new-placement's expressions (/20); the allocation function's name searched for in the
  global scope at the point (/13, `Env.globalFns`, the read `names` of `fnsIn`; [D] the search in the class's scope first finds
  nothing: no class of the subset can declare an allocation function, the member declaration stopping); overload resolution
  by `Overload.lean` on the header's functions, ill-formed without a viable one or with an ambiguity; a selected allocating form
  stops, naming it; [D] /20's second resolution with an argument of type `std::align_val_t` is not run, since among <new>'s
  functions it never finds one where the first found none (those taking `std::align_val_t` second take after it what another
  takes after its first); S78 runs both resolutions as the draft says (3's S78 [D]). The placement argument copy-initialized to `void*` ([expr.call]/7); the initialization of the object
  ([expr.new]/24: default-initialization, `const` needing a const-default-constructible type, [dcl.init.general]/7; otherwise
  direct-initialization by the new-initializer, `()` value-initialization, `newInits`, C++ `initFor`, `parenInit`,
  `valueInitOf`, `dmiInits`), its temporaries the full-expression's, a reference member bound to one not extending it
  ([class.temporary]/6); no destructor is potentially invoked (/26 asks it for arrays only); the deallocation function /28 to /30
  select, `operator delete(void*, void*)`, recorded. A prvalue of type pointer to the allocated type with its cv-qualification
  (/11). The sequencing step: the placement argument, the allocation call, then the initialization's own orders (/25). The
  machine: MODEL 9.1's S62 [D]; the constant mode: 9.2's. Probes of Clang 21 and GCC 16 (`tests/run`, `placement-new-*`,
  `constexpr-placement-new-*`, the `ill-` and `later-` programs): [class.union.general]/6's example, [basic.life]/10's
  `C::operator=` example, destroy-and-recreate at block and namespace scope, scalars, elements, members, polymorphic objects, a
  reference member's temporary in a new-initializer, and the ill-formed forms agree with the draft; their deviations in
  constant evaluation are in the catalogue (9.2).
- **[D]** (S63) Non-placement new-expressions and delete-expressions of single objects ([expr.new], [expr.delete],
  [basic.stc.dynamic]). Parsing (both parsers): S62's new-expression unchanged; a delete-expression is a unary-expression taken
  only at the keyword `delete`, after `::` or not (`Parse.deleteExpr`, C++ `deleteExpr`; `Formal/NewDelete.lean`'s
  `unary_delete`, `unary_global_delete`), its operand a cast-expression; `delete [ ]` stops (an array delete expression,
  [expr.delete]/1's rule that empty square brackets are the second alternative), `Expr.deleteE` (C++ `EKind::DeleteE`) with
  the point where it appears. No event, read or schema field. Semantic analysis of a new-expression: where the overload
  resolution of [expr.new]/20 on the argument list `(std::size_t)` selects `operator new(std::size_t)` (or the search finds
  nothing, the implicit declaration, MODEL 3's S63 [D]), `TExpr.newObj` (C++ `TK::NewObj`) replaces S62's stop: the allocated
  type's checks, the initialization (`newInits`, C++ `newInitsOf`, shared with the placement form), the deallocation function
  of the exception path (`Env.usualDealloc`, [expr.new]/29); no destructor is potentially invoked (/26), so a private
  destructor does not make `new S` ill-formed (`new-private-destructor.cpp`). Any other allocating form (a placement argument
  selecting the nothrow or an alignment form) stops, naming it. Semantic analysis of a delete-expression (`.deleteE`, C++
  `Sema::deleteExpr`): an operand of class type is ill-formed (/1: contextually converted by a conversion function, which the
  subset has none of); the lvalue-to-rvalue and array-to-pointer conversions ([basic.lval]/6: `int a[2]; delete a;` is
  well-formed, undefined at run time; catalogue `delete-array-operand`, Clang rejects it); the operand shall be of pointer to
  object type (`void*`, a pointer to function, an integer, `std::nullptr_t` ill-formed, the rule in the message; catalogue
  `delete-void-pointer`, GCC accepts `delete (void*)p`); a pointer to an array type stops; an incomplete class type at the
  point of deletion is ill-formed (/4, P3144: Clang and GCC reject it); the destructor of a class type potentially invoked
  ([class.dtor]/14: deleted or not accessible from the point, by `specialOk`, ill-formed), virtual iff that destructor is
  virtual (a virtual call through `(*this)`'s form, `VCall.explicit` false, C++ `vcall` 1); the deallocation function's lookup:
  [D] the search in a class's scope (/8) finds nothing, no class of the subset declaring one (DESIGN.md component 12), and the
  global search finds the usual deallocation functions, of which /9 selects `operator delete(void*, std::size_t)` (the type is
  complete): `TExpr.deleteObj` (C++ `TK::DeleteObj`), a void prvalue. [D] Two nodes beside S62's `placementNew`, not one
  generalized: a non-placement new-expression has no placement argument and a different exception path, and keeping S62's
  node kept its proofs as they were. The machine: MODEL 9.1's S63 [D]; the constant mode: 9.2's. Probes of Clang 21 and GCC 16
  (`tests/run`, `new-*`, `delete-*`, `constexpr-new-*`, the `ill-`, `ub-` and `later-` programs): the forms of the new-type-id,
  initialization and destruction order, a leak at termination, deletes through base class subobjects with virtual destructors
  (a second base, a virtual base class), an exception from a constructor, `delete this`, the null pointer value, a destructor
  that throws, the comparisons after deallocation, the order of dynamic initialization, and the constant forms agree with the
  draft; their deviations are in the catalogue.
- **[D]** (S64) Array new-expressions and array delete expressions ([expr.new], [expr.delete], [new.delete.array]). Parsing
  (both parsers): after the new-type-id's ptr-operators a noptr-new-declarator, `[ expression ]` (the grammar's `expression`,
  so `new int[a, b]` is a comma expression) or `[ ]`, then `[ constant-expression ]`s, literals only (`arraySuffix`, the others
  a stop); a parenthesized nofun-type-id of an array type (`new (int[2])`, `new (int[])`), its first bound a literal or
  omitted; `delete [ ]` cast-expression the array delete expression ([expr.delete]/1, `Formal/NewArray.lean`'s
  `deleteExpr_array_iff`). [D] Two `Expr` forms of their own, `Expr.newArr` (whether `::`, the new-placement, the elements'
  const, the element type with the later bounds applied, the first bound's expression or none, whether it is the type-id's) and
  `Expr.deleteArr`, beside S62's and S63's, which kept their proofs; C++ `EKind::NewE` and `EKind::DeleteE` with `newArr` (the
  C++ tool has no proofs to keep). No event, read or schema field. Semantic analysis of `.newArr` (C++ `Sema::newArrayExpr`):
  the element type's checks (`allocatedTypeError`: an array of void, of references, of an incomplete or abstract class
  ill-formed; `checkTy` for later bounds of zero, [expr.new]/6, the clang and gcc dialects' zero-length arrays allowed); /26: for
  elements of class type (or arrays of them) the destructor potentially invoked, deleted or inaccessible ill-formed (catalogue
  `new-array-deleted-destructor`, GCC accepts); the number of elements the new-initializer provides for (`countElems`, a
  string-literal's units with its '\0'); the bound: omitted (/7: no new-initializer ill-formed; `()` a stop, docs/UNCLEAR.md;
  otherwise the count), or converted to std::size_t (/8: an integral or unscoped enumeration type; a scoped enumeration, a
  pointer, `std::nullptr_t` or a class without conversion functions ill-formed with the rule, catalogue
  `new-array-scoped-enum-bound`; a floating-point type a stop, docs/UNCLEAR.md), and when a potentially evaluated core constant
  expression (`Env.constValue`, the constant mode included; a stop where that cannot be decided) its invalid values ill-formed
  with the rule (less than zero, over the maximum size, more initializers than elements); in an unevaluated operand a stop. The
  initializations: the first `k` elements by `newInits` on "array of k T" (the new-initializer's), the rest by
  `newRestInits` (/9's hypothetical element), elaborated with a bound evaluated at run time always (so `new S[n]{1, 2}` needs
  `S` copy-initializable from `{}`), with a constant bound only for elements the new-initializer does not provide for (so `new
  S[2]{1, 2}` does not); a parenthesized expression-list and `()` for an array of arrays stop. The allocation function: the
  global search's `operator new[]` by overload resolution on `(std::size_t)` (the implicit declaration where it finds nothing,
  MODEL 3's S64 [D]); another selected form stops; the deallocation function of the exception path `Env.usualDeallocArray`. The
  node `TExpr.newArray` (C++ `TK::NewArray`): element type, elements' const, placement argument (none: the array placement form
  stops, CLAUDE.md "Next"), the bound's expression or none, the constant bound, `k`, the zero flags and both lists, the
  functions; a prvalue of type pointer to `T` (/11). [D] One node for constant and run-time bounds, not `TExpr.newObj`
  generalized: a constant bound's node never builds an initialization of `n` elements in semantic analysis (the hypothetical
  element's list is run once per later element), so `new char[1ul << 40]` costs nothing before the machine's limit. Semantic
  analysis of `.deleteArr` (C++ `Sema::deleteArrayExpr`): S63's checks on the operand (class, `void*`, function pointer, integer,
  `std::nullptr_t` ill-formed; catalogue `delete-void-pointer`'s probe 2, GCC accepts `delete[] (void*)p`), a pointer to an
  array type the elements of a multidimensional array (/8), an incomplete class ill-formed (/4), the destructor of the elements'
  class potentially invoked (/5, [class.dtor]/14), never a virtual call (/3 makes a dynamic type of the elements not similar to
  the static type undefined, so the static type's destructor is the elements'); `Env.usualDeallocArray`: `TExpr.deleteArray`
  (C++ `TK::DeleteArray`), a void prvalue. The machine: MODEL 9.1's S64 [D]; the constant mode: 9.2's. Probes of Clang 21 and
  GCC 16 (`tests/run`, `new-array-*`, `delete-array-*`, `constexpr-new-array-*`, the `ill-`, `ub-` and `later-` programs): the
  forms, the bounds' types, the orders of construction and destruction, an exception from an element's constructor (an explicit
  one's and a hypothetical one's), a destructor that throws, arrays of no elements, multidimensional and const arrays, a leak at
  termination, `bad_array_new_length` caught as `std::bad_alloc` and `std::exception`, and the constant forms agree with the
  draft; their deviations are in the catalogue (`new-array-invalid-length-bad-alloc`: Clang throws `std::bad_alloc`).
- **[D]** (S65) The nothrow and alignment forms of new-expressions ([expr.new]/20, [new.delete.single]/1, /5, [new.delete.array]/1,
  /5), `std::nothrow`, floating-point bounds and `new T[]()`. No parsing change but `std::nothrow` leaving `Parse.newOmitted`
  (both parsers), no event, read or schema field; the header defines `std::nothrow` (DESIGN.md component 12's S65 [D]).
  Semantic analysis: where overload resolution (`Env.selectAlloc`) selects a replaceable form with a new-placement
  (`replaceableForm`), the single-object new-expression is `TExpr.newObj` and the array one `TExpr.newArray` with three more
  fields: the alignment argument (copy-initialized to `std::align_val_t`), the argument the `const std::nothrow_t&` parameter
  binds to, both `elabArg`'s, and the order of the allocation function's arguments ([expr.call]/8: indeterminately sequenced; the
  sequencing step writes the policy's order when there are two or more, the bound's evaluation among them for an array; C++
  `TK::NewObj`/`TK::NewArray` with `a` the nothrow argument, `c` the alignment argument, `seq`; S64's reserved placement field
  `a` of `TK::NewArray` now the nothrow argument, an array placement new-expression with `void*` still a stop). [D] The nodes
  generalized, not new ones (DESIGN.md component 7's S65 [D]): the plain forms are `none none .unset`, their trees and proofs
  unchanged (`Formal/NothrowNew.lean`'s `seq_newObj_plain`, `seq_newArray_plain`, `kids_newObj_plain`). The deallocation function
  of the exception path: a nothrow form's matching placement one (/30, `Env.placementDealloc`); **[I]** (docs/UNCLEAR.md,
  CWG2592) `operator new(std::size_t, std::align_val_t)` called through a new-placement is a non-placement allocation function
  ([new.delete.single]/6 names it the nothrow form's "corresponding non-placement function"; CWG2592's proposed resolution makes
  it a usual allocation function), so /29's normal lookup gives [expr.delete]/9's `operator delete(void*, std::size_t)`, whose
  precondition the exception path violates (undefined, 9.1's S65 [D]), where reading (a), a placement allocation function,
  would make every such new-expression ill-formed by /30's "If a usual deallocation function is selected"; Clang and GCC
  accept and call `operator delete(void*, std::align_val_t)`. The array new-expression's other new-placements, `operator
  new[](std::size_t, void*)` among them, and one that no function fits keep S64's stop ("an array placement new-expression is
  not in the reference yet"); the single-object ones keep S62's messages. A bound of a floating-point type is converted
  ([conv.fpint]/1; before, a stop), its value judged before the conversion (9.1's S65 [I]): a constant one with an invalid value
  ill-formed (/8.1), one with a NaN value a stop; `new T[]()` an array of no elements (9.1's S65 [I]; before, a stop). The
  machine: 9.1's S65 [D]; the constant mode: 9.2's.
- **[D]** (S66) Array placement new-expressions whose allocation function is `operator new[](std::size_t, void*)`
  ([new.delete.placement]/5). No parsing change, no event, read or schema field. Semantic analysis (`.newArr`'s `placed`, C++
  `Sema::newArrayExpr`'s `placeArg`): where overload resolution selects it (3's S66 [D]), `TExpr.newArray`'s third field holds
  the placement argument converted to `void*` (before S66 always `none`); C++ `NewArr::place`, a field of its own, since
  `TK::NewArray`'s `a` is S65's nothrow argument and `c` the alignment argument (`Sema::placeOf`, visited by every walker of the
  node: `kidsOf`, `callsImpl`, `refCasts`, `typeidUses`, `odrUses`, `exprCalls`, `seqExpr`; S66 also added `c` to `kidsOf`, which
  S65 had left out, as the reference's `TExpr.kids` has it; no outcome changed). The sequencing step counts the placement argument
  among the call's arguments ([expr.call]/8: with a run-time bound two, so the policy's order; `Formal/ArrayPlacement.lean`'s
  `seq_newArray_placement`, `Formal/NothrowNew.lean`'s `seq_newArray_plain` restated for `pl = none`). The elements'
  initializations, /9's hypothetical element, /26's destructor and the constant bound's checks (/8.1: an invalid constant bound
  ill-formed whatever the form) are the allocating form's; the exception path's deallocation function `operator delete[](void*,
  void*)` (/30). The machine: 9.1's S66 [D] and [I]s; the constant mode: 9.2's.
- **[D]** (S67) Calls of the global allocation and deallocation functions by their operator-function-ids ([over.call.func]/1, /3,
  [new.delete.single], [new.delete.array], [new.delete.placement]). Parsing (both parsers): S62's stop in a primary-expression is
  `Expr.allocFn` (C++ `EKind::AllocFn`, `Parse.allocFnId`), unqualified or after `::` (before S67 the parsers took `::` only before an identifier),
  `operator new[]` and `operator delete[]` with their brackets; after a nested-name-specifier nominating a namespace or a class,
  ill-formed (3's S67 [D]). Semantic analysis (`.call (.allocFn n point) args`, C++ `Sema::allocFnCall`): overload resolution
  among the global scope's functions at the point, <new>'s or the implicit declarations (`Env.globalFns`, `implicitAllocParams`,
  `Env.selectAllocFn`, S65's `Env.selectAlloc` with a call's messages; C++ the same loop), each argument converted to its
  parameter (`elabArg`, C++ `arg`); a braced argument stops; the non-allocating `operator new` forms stop ([intro.object]/16), the
  non-allocating `operator delete` forms are `TExpr.call` of <new>'s definitions, the replaceable ones `TExpr.allocCall` (C++
  `TK::AllocCall`: `value` bit 0 allocating, bit 1 array name, `value2` the parameters, two bits each, `AllocParam`; `fn`; the
  arguments in `args`, `argsFrom`, `argsN`, so every walker that visits a call's arguments visits them: `kidsOf`, `callsImpl`,
  `refCasts`, `typeidUses`, `odrUses`, `exprCalls`, `seqExpr`), a prvalue of type `void*` or `void`; `allocFn` anywhere else
  stops. The sequencing step treats it as a call ([expr.call]/8: `fix`, C++ `openOrder`); `TExpr.numberExt` numbers its arguments'
  extended temporaries as a call's; `TExpr.kids` gives its arguments (`Formal/AllocCall.lean`'s `seq_allocCall`,
  `kids_allocCall`). The machine: 9.1's S67 [D] and [I]s; the constant mode: 9.2's. What the machine decides: the storage of the
  calls (`allocStorage`), their deallocation and its preconditions (`deallocCall`), the first object in such storage
  (`placeFirst`, `firstObj`, `emptyAgain`), and the stops of implicit object creation (`noObjStop`, `fromVoid`, `inCallStorage`).
- **[D]** (S68) Implicit object creation in the storage of an allocation function call ([intro.object]/13, /14, /16). Semantic
  analysis records whether each class is an implicit-lifetime class ([class.prop]/8: `ClassInfo.implicitLifetime` after the
  inherited constructors, into `ClassLayout.implicitLifetime`; C++ `ClassLayout::implicitLifetime` in `DeclSink`'s class
  completion), its only change to a table or tree; S13's `Env.implicitLifetime`, which is [class.union.general]/5's condition
  (a trivial default constructor that is not deleted), is renamed `Env.unionCreatable` (C++ `unionCreatable`), behaviour unchanged.
  The C++ `TK::PtrAdd`/`TK::Index` nodes semantic analysis makes for the program's `+`, `-` and subscripts carry their element type
  in `value` with its top bit set (Lean's `TExpr.ptrAdd`/`.index` had it), for `startForArith`. The machine: 9.1's S68 [D], 9.4's
  S68 [I]. What the machine decides: when implicit object creation's choice is made and which (`implicitChoose`, `implicitAround`),
  what a pointer to the storage's start designates (`resolveAt`, `startPtrAs`, `normStart`, `canonStart`), which uses through
  another type are undefined (`unrelatedAt`), and the storage reused by a placement new-expression of another type (`reuseAnew`,
  `Alloc.reusedBy`, `Alloc.reuses`): a debt for the IR (DESIGN.md step 4), whose memory model would hold the candidate set.
- **[D]** (S69) Objects of another type and at offsets in an object's storage. Semantic analysis is unchanged: no node, table, event,
  read or schema field. The machine: 9.1's S69 [D] (`Alloc.region`, `.regions`, `.reused`, `.partly`; C++ `Alloc::region`,
  `regionOff`, `regions` in `Machine::regionLinks`, `reused`, `partly` in `endedEntries`; `placeRegion`, `regionWanted`, `endOverlapping`,
  `endOthers`, `overlapObjs`, `exactObjs`, `endedCase`, `killAlloc`). What the machine decides: whether a placement new-expression
  creates its object in place of one of its type or in a region of an object's storage, which lifetimes its creation ends
  (`regionSurvives`: nested within by subobject or by an array of unsigned char providing storage), where an access to a subobject of a
  partly reused object stops, the alignment the policy guarantees a storage root's start (`storageBaseAlign`), and the delete-expression
  of an object in a region (`deleteRegion`, `deleteSize`): a debt for the IR (DESIGN.md step 4), whose memory model would hold bytes
  below objects. The constant mode is unchanged: `regionWanted` is false there, so every such placement new-expression is
  [expr.const.core]/2's bullet as before (no object of another type is transparently replaceable).
- **[D]** (S70) [basic.lval]/11 for scalar accesses, [expr.add]/6, the conversion from `void*` in the constant mode, and the explicit
  non-allocating call. Semantic analysis: the non-allocating forms called by their operator-function-ids are `TExpr.allocCall` (C++
  `TK::AllocCall`, its kinds `Size`, `Ptr`), whose `whyNot` is the invocation's rule; no other node, table, event, read or schema
  field. The machine: 9.1's S70 [D]s (`typeAccess`, `accessValue`, `addSimilar`, `voidPtrOk`; `Alloc.viewOf`, C++ `Alloc::view`,
  `viewDone`, `viewPtr`; `nonAllocCall`, `viewTarget`, `viewChoose`, `viewLoc`, `commitView`), 9.4's S70 [I]s. What the machine decides:
  the value an access through the corresponding type or a character type gives, which a byte-level memory would compute from the
  representation; when and what implicit object creation chooses in a non-allocating call's region; a debt for the IR (DESIGN.md step 4).
- **[D]** (S71) Implicit object creation's choice beyond the first maximal array. No node, table, event, read or schema field. The
  machine: 9.1's S71 [D] (`unbegunPaths`, `elemUnbegun`, `unbegunIn`, `Alloc.unbegun`; `classAround`, `aroundPtr`, `aroundNorm`,
  `Alloc.around`, `.aroundOf`; `implicitRevise`, `markArith`, `Alloc.arith`; `Alloc.placedFirst` and the delete-expression's
  `viaElem`; `startPtrAs` with the derived class; C++ the same names), 9.4's S71 [I]. What the machine decides: which subobjects'
  lifetimes the creation leaves unbegun, the representation of a placed class object as an array's first element, when the choice is
  revised and to what, which the candidate set would decide without them; a debt for the IR (DESIGN.md step 4).
- **[D]** (S72) Indeterminate and erroneous values of an unsigned ordinary character type: 9.1's and 9.2's S72 [D]. Semantic analysis
  decides the uses [basic.indet]/2 allows (`TExpr.ucharValue`, `carry`); what the machine decides: the representation (`Val.unset`,
  the cells without a value with `Alloc.indet`), that a carried value meeting any unmarked consumer is undefined or erroneous there
  (`unsetStop`, `noUnset`), and the memberwise copy's treatment of each cell (`copyCells`).
- **[D]** (S73) S68's remaining stops: 9.1's S73 [D], 9.4's S73 [I]. Semantic analysis records the array-to-pointer conversion's
  operand type (`TExpr.decay`, C++ `TK::Decay`'s `value`); what the machine decides: [conv.array]/1 against the object designated
  (`decayAt`), the choice at the start for an array type (`decayStart`, `decayChoose`: the maximal array of the glvalue's type), the
  objects at the start a pointer can point to (`startObjs`), how many elements of an implicitly created array the operations needed
  (`Alloc.need`, `markNeed`), when no set of implicitly created objects can make an operation at the start defined (`kEmpty`,
  `startChain`, `startUse`), why it stops otherwise (`reviseCase`), and that S71's array is part of the call's storage for placement
  new-expressions (`placeBase`, `rootFamily`, `familyPaths`).
- **[D]** (S74) Storage reuse over base class subobjects and bit-fields, placement new into a base class subobject, the decay at a
  non-allocating call's region: 9.1's S74 [D], 9.4's S74 [I]. Layout records each bit-field's bit within its first byte
  (`ClassLayout.bitShifts`, C++ `Layouts::memberShifts`); what the machine decides: how the storage walks reach base class subobjects
  (their non-virtual size, zero for an empty one; virtual ones once, in the most derived object) and bit-fields (the bytes their bits
  are in) (`Part`, `partSize`, `classKids`, `unionKid`, `exactKids`), that a base class subobject is never replaced in place
  (`exactObjs`), that a placement argument pointing to one is a region of the derived object's storage (`regionWantedAt`), that
  `dynamic_cast`, polymorphic `typeid` and a conversion to a virtual base class read no record of an object a reuse ended
  (`endedCase` in `dynCastPtr`, `typeidClass`, `checkVirtual`), the destroyed object's own entry first at block exit (`endedWithin`),
  and the view's choice at an array-to-pointer conversion (`viewDecay`, `decayStartAt`).
- **[D]** (S75) A `dynamic_cast` to the operand's own class or a base class ([expr.dynamic.cast]/3, /4) is `TExpr.dynCheck` (C++
  `TK::DynCheck`) around its operand, the implicit conversion on top: the machine checks [expr.dynamic.cast]/7, [basic.life]/7, /8,
  [class.cdtor]/6 and [class.base.init]/18 on it (`dynOperand`, `dynLife`), every other walker treats it as the operand. The
  start of an array new-expression's array object is the allocation function's result plus the policy's array cookie
  (`Alloc.cookie`, `storageBaseAlign`), which for arrays of char and unsigned char meets [expr.new]'s guarantee; placement
  new-expressions, `static_cast` from `void*` and non-allocating calls in such arrays, and in an array of unsigned char a placement
  new-expression created at the start of an allocation function call's storage, use it; an array delete expression of an array of
  unsigned char whose elements' storage objects created there reuse is defined (MODEL.md 9.1's S75 [D] and [I]s). What the machine
  decides: the check's verdict at each evaluation of the node (the state of the object at that point), and the alignment of an
  array new-expression's array by the recorded cookie.
- **[D]** (S76) A call of a non-allocating form whose argument is a base class subobject, an object a placement new-expression or
  implicit object creation created in storage an allocation function returned, or an object whose storage holds values: the empty set
  only for an object within its lifetime (the S70 bug: an object a pseudo-destructor call ended was taken), otherwise the objects of
  the type created in the region of the storage root, ending the objects they overlap but the arrays of unsigned char providing
  storage, or becoming the object of the type with exactly the first one's storage, their values unknown where the bytes had values
  (`Alloc.repr`, a read stopping) (MODEL.md 9.1's S76 [D] and [I], 9.4's S76 [I]). What the machine decides: the choice at the first
  operation through a type (as S70), the objects it ends and the values' marks.
- **[D]** (S77) Alignment-specifiers ([dcl.attr.grammar]/1, [dcl.align]). *Parsing* (both parsers): an attribute-specifier-seq made
  only of alignment-specifiers (`Parse.alignSpecs`, `alignsAt`; C++ `alignsAt`) is taken where it may appertain to an entity
  [dcl.align]/1 allows: at the start of a simple-declaration or member-declaration (each entity its declarators declare, [dcl.pre]/4,
  [class.mem.general]/18), after a declarator-id ([dcl.meaning.general]/1; `declaratorA`, `declaratorAN`, C++ `declaratorA`,
  `declAlignFrom`), after the class-key of a class-head ([class.pre]/2) and of `class-key attribute-specifier-seq identifier ;`
  ([dcl.type.elab]/2); `alignas ( nofun-type-id )` is recorded as the expression `alignof ( nofun-type-id )` ([dcl.align]/3), taken as
  sizeof takes its type-id ([dcl.ambig.res]/2: `alignas(int())` is the constant-expression `int()`, catalogue
  `alignas-function-type-expression`), `alignas ( constant-expression )` as its conditional-expression; neither is evaluated by the
  parser. The specifiers are recorded with what they appertain to: `VarDecl.aligns`, `MemberDecl.aligns`, `ClassDef.aligns`, and for
  a class's declaration that is not a definition `Stmt.classFwd`'s last field and the new `TopDecl.classFwd` (only when it has
  specifiers, so every earlier tree is unchanged); C++ `alignsFrom`/`alignsN` into `Ast::aligns`, `TopDecl::fwdClass`, a `ClassFwd`
  statement's `declsFrom`/`declsN`. No event, read or schema field: an alignment-specifier names nothing and is found by no lookup, and
  what semantic analysis needs is its expression, whose names the parser binds as any expression's (every log of a program without
  `alignas` is unchanged, and so is the log of every program the snapshot has). Ill-formed with the rule in the message: after a
  decl-specifier (the type, [dcl.spec.general]/1), a ptr-operator ([dcl.ptr]/1, [dcl.ref]/1, [dcl.mptr]/2) or an array declarator
  ([dcl.array]/3), on a function, a typedef-name (an alias-declaration's included, `isAliasDecl` taking `using T alignas(8) = int;`), an
  enumeration ([dcl.enum]/1), a bit-field ([class.bit]/1), a parameter ([dcl.fct]/2) or an exception-declaration's variable
  ([dcl.align]/1), at the start of a declaration without declarators ([dcl.pre]/1, [class.mem.general]/18; an anonymous union member
  included), of another kind of declaration, and on an elaborated-type-specifier of another form ([dcl.type.elab]/3). Stops: `[[ ... ]]`
  (with alignment-specifiers too), an ellipsis (a pack expansion), a condition-declaration and a member class's declaration that is not a
  definition (until S79, below), a variable or data member of reference type ([I], docs/UNCLEAR.md, CWG3024). *Semantic analysis* (`Env.alignOfSpecs`,
  C++ `alignOfSpecs`): each constant-expression an integral constant expression (`intValue`, `Env.constInt`, the constant mode
  included), its value 0 or an alignment value (a power of two up to the policy's 2^28, DESIGN.md component 1), the strictest nonzero
  one the entity's (/4), evaluated where the declaration is (a data member's in its class's scope as declared so far, as a bit-field's
  width); /5 against the alignment without them (`Env.alignNotWeaker`; a class's against its layout without its specifiers); /6 for
  the redeclarations the subset has: a class's declarations `class-key attribute-specifier-seq identifier ;` against its definition, in
  both orders (`Env.fwdAligns`, `ClassInfo.alignSpec`, `Env.alignFwd`), and a static data member's declaration in its class against its
  definition outside it, or a constexpr one's redeclaration against its in-class definition (`StaticInfo.aligned`, `.align`,
  `Env.alignVar`, `Env.alignStaticRedecl`). [I] A declaration whose specifiers all have the value 0 specifies no alignment and counts as
  one without alignment-specifiers for /6 (docs/UNCLEAR.md's [dcl.align]/4, /6 entry; GCC agrees, Clang only on one of two probes).
  [I] Two declarations of a class that are not definitions are compared only through its definition, by the letter of /6
  (docs/UNCLEAR.md, CWG2223; GCC agrees, Clang rejects). The entity's alignment goes into its layout (MODEL 10: `Field.align`, the
  class's `classAlign`) or, for a variable, `Program.objAligns` (C++ `alignObjs`, `alignVals`), which the machine reads (9.1's S77
  [D]). What the machine decides: nothing about alignment-specifiers but the alignment of a variable's storage (`Alloc.declAlign`).
  A type of the subset can now have new-extended alignment ([basic.align]/3: beyond the default new alignment, 16), for which
  [expr.new]/20 passes the alignment to the allocation function and [expr.delete]/9 prefers a deallocation function with a
  `std::align_val_t` parameter: S78's [D] below (S77 stopped on such new-expressions and delete-expressions).
  Catalogue: `alignas-type-appertainment`, `alignas-entity-not-allowed`, `alignas-redeclaration`, `alignas-elaborated-type-specifier`,
  `alignas-without-declarator`, `alignas-less-strict` (GCC accepts), `alignas-member-without-declarator` (Clang and GCC accept),
  `alignas-class-head-strictest` (GCC takes the last specifier of a class-head), `alignas-function-type-expression` (Clang rejects).
- **[D]** (S78) New-expressions and delete-expressions of types with new-extended alignment ([basic.align]/3, [expr.new]/20, /29,
  [expr.delete]/8 to /10, [class.dtor]/15; 3's and 9.1's S78 [D]s). Semantic analysis decides /20's two argument lists and their
  resolutions (`Env.selectAllocNew`, the synthesized alignment argument `alignArgLit`), the deallocation functions with /9's
  preference (`Env.usualDeallocWith`, recorded as a `Dealloc` with the alignment argument /10 passes) and each class's virtual
  destructor's (`ClassInfo.vdealloc`, `Program.vdeallocs`). What the machine decides: which class's entry a delete through a virtual
  destructor reads (the most derived object's, a run-time fact, [expr.delete]/10's deleted object), and whether the recorded
  alignment argument meets the storage's (`deallocAlignWhy`). No event, read or schema field: every log of the earlier programs is
  unchanged, and the outcomes of every earlier program and probe are unchanged but the three `later-alignas-new-extended*.cpp`
  programs S77 stopped on (now `new-extended-alignment.cpp`, `-delete-after-placement.cpp`, `-array-nothrow.cpp`, exit 0). [I]
  (docs/UNCLEAR.md's [expr.new]/29, /30 entry, CWG2592, CWG2812) S65's reading (b) for an alignment argument the new-placement gives:
  `new (std::align_val_t(64)) S` for an `S` aligned to 32 selects `operator new(std::size_t, std::align_val_t)` with 64 by the second
  list, and its exception path's normal lookup passes 32, undefined (`ub-new-extended-alignment-exception-path.cpp`); Clang and GCC
  pass 64. The exception path of a plain `new S` gets [expr.delete]/9's sized aligned function, where Clang and GCC call the unsized
  `operator delete(void*, std::align_val_t)` (for a type without new-extended alignment they call the sized one, as S63 does):
  unobservable without a program's replacement of the global functions, so not catalogued. Catalogue:
  `constexpr-implicit-virtual-destructor` (Clang rejects a constant evaluation's delete through a virtual destructor implicitly
  defined in the derived class, with or without new-extended alignment).
- **[D]** (S79) Conditions that declare variables ([stmt.pre]/1, /4 to /8) and the init-statements of selection statements
  ([stmt.if]/3, [stmt.switch]/7; 2.1's and 9.1's S79 [D]s). Parsing (`condition`, `condDeclaration`, `selInit` and the statement
  cases, both parsers): the condition of `if`, `while`, `switch` and `for` a `Cond`; the init-statement of `if` and `switch` an
  expression-statement (the empty one `;` included), a simple-declaration or an alias-declaration ([stmt.pre]/1; a using-declaration,
  using-enum-declaration or using-directive and a static_assert-declaration ill-formed with the rule, as for `for`). Ill-formed with the
  rule in the message: a decl-specifier that is neither a type-specifier nor `constexpr` (/8: `static`, `extern`, `inline`, `typedef`,
  `thread_local`, `constinit`, `friend` and the others), a decl-specifier-seq that defines a class or enumeration (/4), a declarator
  that specifies a function or an array (/4), a parenthesized initializer and no initializer (/1), more than one declarator (/1).
  Stops: `auto` (S78's stop of placeholders), a structured binding declaration, `[[ ]]`, and a variable of an array type through a
  typedef-name, whose declarator specifies no array ([I] not decided, docs/UNCLEAR.md: Clang 21 rejects it, GCC 16 accepts it).
  *Semantic analysis* (`Env.condDecl`, `Env.condValue`, the `elabStmt` cases; C++ `condOf`, `subG`, `switchStmt`): the decision
  variable a block variable with automatic storage duration (key `local(event)`) declared as any other (`elabVars`: copy-initialization
  for `=`, direct-list-initialization for a braced-init-list, [dcl.init.general]/15; `dtorCheck`; a reference's temporaries extended
  and owned by it, [class.temporary]/6; a constexpr one by [dcl.constexpr]/6, usable in constant expressions in its scope), counted
  for [stmt.dcl]/2; its value the variable contextually converted to bool ([stmt.pre]/6, "If that conversion is ill-formed, the program
  is ill-formed", with the rule in the message: a class needs a conversion function, outside the subset), or for `switch` the
  expression's conversions ([stmt.switch]/2); [basic.scope.block]/2's conflicts in the substatements' outermost blocks (`Env.guarded`,
  `Env.guardMsg`; [I] none for a substatement that is itself a selection or iteration statement, the bullet's exception:
  `if (int x = 3) if (int x = 4)` is well-formed, as Clang and GCC agree). Every walker of statements sees the loops' declarations
  (`TStmt.calls`, `exprs`, `odrUses`, `numberExt`, the sequencing step; C++ `stmtRefCasts`, `stmtTypeidUses`, `stmtOdrUses`, `seqStmt`,
  `stmtCalls`); classes and enumerations an init-statement defines are local entities of the function (S37's names,
  `typeid-if-init-local-class.cpp`). **[I]** (S79; docs/UNCLEAR.md) The attribute-specifier-seq at the start of a condition-declaration
  appertains to the decision variable: [dcl.pre]/4 says so of a simple-declaration's only, its note of "the declaration for an
  entity"; [dcl.align]/1 to /5 then apply as to any variable (`alignas-condition.cpp`; Clang and GCC align it). Bug of the first
  commits found and fixed: a for statement's condition was parsed as an expression only, so `for (int i = 0; int k = 3 - i; ++i)`
  was called ill-formed ("expected '('"; `cond-decl-step1-for.cpp`). `Formal/CondDecl.lean`. Catalogue:
  `constexpr-while-condition-variable-destruction` (Clang's constant evaluator omits the destruction after the condition that yields
  false), probes 4 of `alignas-less-strict` and 5 of `alignas-type-appertainment`.
- **[D]** (S79, step 6) Alignment-specifiers of a member class's declaration `class-key attribute-specifier-seq identifier ;` (S77
  stopped): the parser records each with its place in the member-specification, the member class and its line (`ClassDef.fwds`, C++
  `ClassFwdD` in `Ast::classFwds`, as `asserts`), and semantic analysis checks them at that place (`Env.classFwds`, C++ `reach` in
  `elabClass`) by S77's `Env.alignFwd`: against the member class's definition if it is complete, else recorded for the definition to
  specify ([dcl.align]/6, in the class or outside it, `struct alignas(32) T::V { };`). No event, read or schema field. Bug of earlier steps
  found and fixed (both tools, since member class declarations entered the subset): [class.mem.general]/8 ("A member shall not be
  declared twice in the member-specification, except that a nested class ... can be declared and then later defined") was not
  checked for member class declarations, so `struct T { struct U { }; struct U; };` and `struct T { struct U; struct U; ... };` were
  accepted; they are ill-formed now (`memberClassTwice`). Catalogue: `member-class-redeclaration` (GCC accepts both, Clang with a
  warning, an error only under -pedantic-errors), probes 7 and 8 of `alignas-redeclaration` (GCC).
- **[D]** (S80) Object representations of scalar objects through `char` and `unsigned char`, and the values of objects created over
  bytes with values ([basic.types.general]/2, [basic.lval]/11, [conv.lval]/3, [intro.object]/13, [obj.lifetime]/5, [bit.cast]/2; 9.1's
  S80 [D] and [I]s, 9.4's S80 [I], 10's S80 [D]). What runs: a read through `char` or `unsigned char` of an object of any other type than a
  narrow character type, scalar, class or array (byte 0 of its representation), at the start of storage an allocation function call
  returned too; the created objects of scalar types over bytes of objects within their lifetime (their decoded values; a `bool` over a
  byte other than 0 and 1 undefined when read); an element of an array of unsigned char providing storage, read after an object reused its
  storage (undefined). What stops: a modification through `char` or `unsigned char` of another type (`reprWriteStop`); a read of a byte
  of a pointer, a pointer to member, `std::nullptr_t`, a record of the dynamic type, a bit-field, a reference or padding (`reprRead`'s
  stop, naming it); a created object over such bytes, over the storage of an object whose lifetime ended, or of a class type
  (`reprStop`); pointer arithmetic through `char*` or `unsigned char*` into another type (`addSimilar`, [expr.add]/6, unchanged). No
  event, read or schema field. Lifted: `later-type-access-int-as-unsigned-char.cpp`, `-int-as-char`, `-bool-as-unsigned-char`,
  `later-implicit-object-representation.cpp`, `later-operator-new-non-allocating-other-type.cpp`, `-zero-bytes`, `-array-new-value-init`
  (run), `later-storage-reuse-unsigned-char-representation.cpp` (undefined); `-after-pseudo-destructor-read` stops with the new message.
  No compiler deviation found (where the draft's letter and the compilers differ, on writes, kijun stops).
- **[D]** (S81) The bytes of bit-fields and padding, and objects of class types created over bytes with values ([basic.types.general]/2,
  [class.bit]/1, [basic.indet]/1, [basic.start.static]/2, [dcl.init.general]/5, /9, [obj.lifetime]/5, [bit.cast]/2; 9.1's S81 [D]s and
  [I]s, 9.4's S81 [I], 10's S81 [D]). What runs: a read through `char` or `unsigned char` of byte 0 of an object whose byte holds bit-field
  bits or padding: of static storage duration, value-initialized (`B b = B();`, `new B()`), or with automatic or dynamic storage duration
  (erroneous or indeterminate where a padding bit is, by [basic.indet]/1's rule); the bytes of an empty class, of a union without an active
  member; objects of class types implicitly created over bytes with values, each scalar subobject its bytes' value, bit-fields their bits';
  scalars created over padding (zero for static storage duration, erroneous for automatic). What stops: padding the machine does not know
  (temporaries, the exception object, storage a placement new-expression reused or where an object ended, a union after its active member
  changed or a copy of it, the machine's zero steps that may or may not be zero-initializations in automatic and dynamic storage,
  S83: now marked, see S83's entry), a
  created class's own padding, the bytes of pointers and references, created objects over the storage of an ended object, writes, pointer
  arithmetic into a representation. No event, read or schema field; semantic analysis writes value-initialization's zero-initialization as
  the first step of its `build` (`zeroInitMarked`), with every outcome, message, layout and log unchanged. Lifted:
  `later-repr-read-bit-field.cpp` (now `eb-repr-read-bit-field-automatic.cpp`), `later-repr-read-padding.cpp` (now
  `eb-operator-new-non-allocating-int-over-padding-automatic.cpp`). No compiler deviation catalogued: GCC 16's -O0 binaries show stack bits
  as erroneous values, which [basic.indet]/1 says are "determined by the implementation independently of the state of the program", and
  copy a trivially copyable class's padding (docs/UNCLEAR.md), neither a case a test of tests/run can check.
- **[D]** (S83) The padding of value-initialized objects ([dcl.init.general]/5, /8, /15.4, [class.base.init]/7, /9, [dcl.init.list]/3.4,
  /3.5, [dcl.init.aggr]/6; 9.1's S83 [D]). What runs: a read of padding after every zero-initialization a value-initialization performs
  (`T()`, a mem-initializer `m()` of a class, of a base class subobject, virtual ones included, of an array of classes, of a union; `{}`
  of a class that is not an aggregate with a default constructor that is not user-provided, direct or copied, as an element, a member,
  a default member initializer), zero in automatic and dynamic storage; erroneous, or indeterminate in dynamic storage, after a
  default-initialization, an aggregate initialization (`m{}` of an aggregate, an array new-expression's later elements from `{}`) and a
  value-initialization by a user-provided default constructor. What stops: a folded form's padding where it was not zero (a constexpr
  or potentially-constant automatic object initialized through the constant mode, `later-repr-read-padding-folded-*.cpp`), a union after
  the machine's own steps, a created class's own padding (9.4's S81 [D], kept), and S81's other stops. Bugs of earlier steps found and
  fixed, in both tools: `m()` of an array member (zeroed, no element's constructor or default member initializer run: 0 for 5, a false
  [basic.life]/7 report for a polymorphic element; since the first commit), the folded form's padding (a false erroneous report and a
  missed one; since S81), and in the reference a default member initializer `A a{};` with S65's mark (an internal stop; since S65).
  No event, read or schema field; every earlier outcome, message, layout and log unchanged (the snapshot of both tools compared after
  each step). No compiler deviation found.
- **[D]** (S87) A union's padding after its active member changes and after its aggregate initialization ([class.union.general]/5,
  [obj.lifetime]/5, [dcl.init.aggr]/5, /6, [basic.indet]/1; 9.1's S87 [D], 9.4's S87 [I]). What runs: a read through `unsigned char` of
  a padding byte of a union member an assignment created while another member was active (the old member's byte value, its padding
  state, or the state of a byte outside it: empty members, classes with padding over an int, bit-fields old and new, nested unions,
  anonymous union members, unions in a region allocation, static and automatic storage), also in the constant mode (the folded form
  writes the byte: `tests/deviations/constexpr-union-active-member-switch-padding*.sem.cpp`, which was
  `later-repr-read-padding-folded-union-active-member-changed.cpp`); of a union after an aggregate initialization (`U u{}`, `A a{}`, an
  element from `{}`, a designator, a default member initializer: the storage's state, erroneous for automatic, zero for static,
  indeterminate for `new A{}`). What stops: the old member's bytes the new one does not cover (the ended-storage question,
  `later-union-pad-old-member-beyond-new.cpp`, the generic message), a union's copy (`later-union-pad-copy.cpp`, `-copy-member.cpp`,
  `-copy-no-active-member-static.cpp`). No bug of earlier steps was found by the probes (every kijun outcome on them was a stop or
  right). No event, read or schema field; every earlier outcome, message, layout and log of both tools unchanged but the lifted program's
  (the snapshot compared). Catalogue: `constexpr-union-active-member-switch-padding` (Clang's constant evaluator gives the byte 0, 4
  probes).
- **[D]** (S86) Special member functions explicitly defaulted after their first declaration and deleted definitions that are not
  members ([dcl.fct.def.default], [dcl.fct.def.delete]; 3's and 9.2's S86 [D] and [I]). What runs: `S::S() = default;` (the draft's
  `nontrivial1`), `S::S(const S&) = default;`, `S::S(S&) = default;` (/4's example), `S& S::operator=(const S&) = default;` (and `S&`),
  `S::~S() = default;`, each with `constexpr` on both declarations in constant expressions and constant destruction; their consequences as
  user-provided functions (no zero-initialization in value-initialization, `eb-out-default-value-init*.cpp`; a jump past an automatic
  variable ill-formed; not trivially copyable, a union with such a member has a deleted copy constructor; an aggregate whose destructor is
  so defaulted is not an implicit-lifetime class, `ub-out-default-aggregate-dtor-implicit-lifetime.cpp`); a function that is not a member
  defined as deleted at namespace scope, by a qualified name, in a linkage-specification, `static`, with `= delete ( unevaluated-string )`
  (S86's first commit: the in-class form too, a false ill-formed report before), in overload sets where it is not selected; a call that
  selects it is ill-formed ([dcl.fct.def.delete]/2, also through argument-dependent lookup, a using-declaration, a block-scope
  declaration and in an unevaluated operand). What is ill-formed, with the rule in the message: [dcl.fct.def.default]/1, /2, /5 (the
  implicit definition deleted), [dcl.fct.def.delete]/4 (members outside their class, `void f(); void f() = delete;`, `void N::f() =
  delete;`), [dcl.fct.def.general]/2 (a deleted or defaulted definition in a block), [basic.start.main]/3 (`main` deleted), and
  [dcl.constexpr]/1's agreement. What stops: a defaulted assignment operator with a ref-qualifier (`later-out-default-assign-ref-qualifier.cpp`,
  as in the class), the address of a deleted function (pointers to functions stop). The check of [class.dtor]/13, /14 on a user-provided
  destructor's definition (a subobject whose destructor is deleted or inaccessible) moved from the class's closing brace to the definition
  (`ClassInfo.dtorDestroysUnusable`), where the draft's invocations are; a destructor declared and never defined is still called ill-formed
  at the end ("declared but not defined", an earlier simplification of [basic.def.odr]/12, MODEL's Next). No event, read or schema field;
  every earlier outcome, message, layout and log unchanged (no earlier test reached the four stops; the snapshot of both tools compared
  after each step). Catalogue: `deleted-definition-not-first-declaration` (GCC, 6 probes), `deleted-definition-block-scope` (GCC), probe 3
  of `unevaluated-string-numeric-escape` (GCC).
- **[D]** (S85) The padding of folded forms ([dcl.constexpr]/4, [basic.indet]/1, [basic.start.static]/2, [dcl.init.general]/5, /8;
  9.1's and 9.2's S85 [D]s and [I]s). What runs: a read through `unsigned char` of a padding byte of an object initialized through the
  constant mode: an automatic constexpr object (zero after a value-initialization the constant evaluation performed, `return S();`,
  `E()`, a mem-initializer `e()`, a union's `e()`; erroneous where nothing replaced the storage's bytes: a user-provided constexpr
  constructor, `return S{{}, 2};`, a copy from a local, `e{}` of an aggregate member), a folded member or base class subobject of an
  aggregate, the static forms (namespace scope, block statics, static data members: zero, as before), a temporary a block static
  reference extends after a value-initialization (zero). What stops: such a temporary's padding that no step set (not known when
  obtained, CWG1634: `later-repr-read-padding-folded-reference-temporary-user-constructor.cpp`), a union's bytes after its active member
  changed in the constant evaluation (`later-repr-read-padding-folded-union-active-member-changed.cpp`; S87: runs, a catalogue probe now), the bytes of a polymorphic
  object's record of the dynamic type (`later-repr-read-padding-folded-polymorphic.cpp`, the bug below). **Bug** of earlier steps found
  and fixed, in both tools (since S81): the bytes of a record of the dynamic type were read as padding (9.1's S85 [D]:
  `later-repr-read-record-automatic.cpp`, `-static.cpp`, `later-operator-new-non-allocating-over-record.cpp`). No event, read or schema
  field; every earlier outcome, message, layout and log unchanged but those of the two `later-` programs lifted (now
  `repr-read-padding-folded-value-init.cpp`, `eb-repr-read-padding-folded-user-constructor.cpp`; the snapshot of both tools compared after
  each step). Catalogue: `constexpr-value-initialization-user-member` (GCC rejects `constexpr T t = T();` for an aggregate with a member of
  a class with a user-provided constexpr default constructor).
- **[D]** (S84) The padding of objects created over bytes ([obj.lifetime]/5, [intro.object]/13, [basic.indet]/1,
  [basic.types.general]/2, [class.bit]/1; 9.1's S84 [D]s, 9.4's S84 [I]). What runs: a read through `unsigned char` of a padding byte of
  an object of a class type a call of a non-allocating form created, directly (byte 0 of its object representation) or through an
  object created over it: zero over zero bytes or zero padding (static storage duration, value-initialized objects), the value of a byte
  over one, erroneous and indeterminate over such bytes, the padding bits within a byte a bit-field partly holds, a union's bytes, an
  empty member's byte, a wide bit-field's extra bits before any store; the exact object's padding (S76's transparent replacement) and
  nested creations'. What stops: a created object's padding over a pointer's byte, over the storage of an ended object, over the extra
  bits of a wide bit-field after a store (with its own message now: `later-bit-field-wide-repr-extra-bits-after-store.cpp`, `-after-copy.cpp`).
  **[I]** (docs/UNCLEAR.md's [expr.static.cast]/12 entry) a member of a union that is not its active member is no "object b" a pointer
  converted from `void*` points to ([expr.static.cast]/12, [intro.object]/1): `activeAlong` in `fromVoid` and `resolveAt0`, so the
  pointer keeps pointing to the union or the class enclosing it (GCC's constant evaluator points to the member, reading (b)). Bugs of
  earlier steps found and fixed, in both tools: a read through `unsigned char` or `char` of the object representation of a class or
  union whose union member is not active, at the start of storage an allocation function returned (since S68, S70) or after a
  conversion from `void*` (since the conversion entered the subset), called undefined ([basic.life]/8): the member was taken for the
  object read (`implicit-object-union-no-active-repr-read.cpp`, `union-void-pointer-inactive-member.cpp`). No event, read or schema field;
  every earlier outcome, message, layout and log unchanged but those of the `later-` programs lifted and the message of S82's
  after-store stop (the snapshot of both tools compared after each step). No compiler deviation found beyond the catalogue's
  `constexpr-void-pointer-interconvertible-member` (GCC, S70).
- **[D]** (S82) Bit-fields wider than their type ([class.bit]/1, /4, [basic.types.general]/2, [conv.prom]/5, [expr.assign]/4; 9.1's S82
  [I], 10's S82 [D], the bit-field entries of 14 above). What runs: their declarations (both tools' `elabItems` stop gone), their layout
  by the Itanium ABI's `sizeof(T)*8 < n` case, in classes, unions and base classes, their values (their type's) at run time and in
  constant evaluation, promotions and narrowing, byte 0 of an object whose first member is one (its value bits), their extra bits where no
  store wrote them (through an object implicitly created over them: zero, erroneous or indeterminate by the storage), objects created over
  bytes decoding one from its value bits. What stops: a width of 128 or more (the policy limit), and the extra bits after a store
  (`later-bit-field-wide-repr-extra-bits-after-store.cpp`, with S76's message, the created object's value not known). No event, read or
  schema field. Every earlier outcome, message, layout and log of both tools is unchanged (snapshot compared): before S82 each program
  with one stopped at its declaration ("a bit-field wider than its type is not in the reference yet"), which no earlier test had.
- A pure-specifier on a destructor or another
  member function that is not virtual is ill-formed ([class.mem.general]/17); since a function is
  virtual also by overriding ([class.virtual]/1), that is decided at the class's closing brace
  (S14), and the parser only reads `= 0` as a pure-specifier ([class.mem.general]/1). Before S4 it
  was not in the reference yet, from S4 to S14 the parser rejected every one.

Assignment operators (`AssignInfo`, `selectAssign` and the assignment operators in
`elabClass`, `formal/Cxx/Sema/Elab.lean`):

- **[D]** For a left operand of class type, `x = y` is `x.operator=(y)`
  ([over.match.oper]/2, [over.assign]): overload resolution among the class's
  assignment operators, and the result is that of the call, by the operator's
  return type ([expr.call]/15): an lvalue for `X&`, else a prvalue, `void`
  included. The operands are sequenced as for the built-in operator, the right one
  first. The implicit object parameter is a reference to cv X, so a non-const
  operator is not viable for a const object, and a prvalue binds to it
  ([over.match.funcs.general]/4, /5): `X{} = y` is well-formed. There are no
  compound assignment operators for classes, and an assignment operator is a
  non-static member function with one parameter ([over.assign]/1).
- **[D]** A class has the assignment operators it declares, with `= default` and
  `= delete` on the first declaration, and those implicitly declared
  ([class.copy.assign]): a copy assignment operator if it declares none (/2),
  `X& operator=(const X&)` if every member of class type M (or array thereof) has
  a copy assignment operator taking `const M&` or `M`, else `X& operator=(X&)`;
  a move assignment operator `X& operator=(X&&)` if it declares no copy
  constructor, copy assignment operator or destructor (/4). A copy assignment
  operator takes `X`, `X&` or `const X&` (/1). A defaulted one must have the
  type of the implicit one, but may take `X&`; taking `const X&` where the
  implicit one takes `X&` it is defined as deleted ([dcl.fct.def.default]/2).
- **[D]** A defaulted copy or move assignment operator is deleted for a reference
  member, a const member of non-class type, or a member of class type for whose
  assignment overload resolution, from the class's member context, finds no
  usable candidate (/7): the copy assignment operator assigns from a const lvalue
  member when its parameter refers to const, the move assignment operator from an
  xvalue. A deleted move assignment operator is ignored by overload resolution
  (/7, note). It is trivial when every member's selected operator is (/9), and the
  machine then copies the cells; otherwise it is a definition of its own that
  assigns member by member in declaration order, each scalar by the built-in
  operator, and returns `*this` (/12, /13). Selecting a deleted or inaccessible
  operator is ill-formed ([dcl.fct.def.delete]/2, [class.access.general]/1); a
  user-provided one that is called must be defined ([basic.def.odr]/12).
- **[D]** (S30) The candidates are those of the search for `operator=` in the class's scope
  ([over.match.oper]/3; section 7): the class's assignment operators and those its using-declarators name
  (`ClassInfo.assignSet`), not only `ClassInfo.assigns`, which was the search's result as long as no
  using-declarator named `operator=` (the class's own declarations, the implicit ones included, always hiding
  the base classes', [class.copy.assign]/8). Access is checked for the selected one only, as the member the
  search found: through the using-declarator for one it names ([class.access.general]/4, [namespace.udecl]/16;
  `specialOk` with the using-declarator's access, and a message of its own:
  `ill-mudecl-assign-private-using.cpp`, `ill-mudecl-assign-protected-using.cpp`).
- **[I]** (S30) Triviality ([class.copy.assign]/9) and the machine's copy of the cells. /9 asks of the operator
  selected for a direct base class subobject that it be "a direct member of that base class and ... trivial", of
  the one for a member only that it be trivial. The machine performs a trivial one as a copy of the cells
  (`AssignInfo.inlined`), which is /12's memberwise assignment only when the operator selected for each
  subobject assigns all of it; one a using-declarator of the subobject's class names assigns only its own
  subobject of it. So a defaulted assignment operator is performed as a copy of the cells only when the operator
  selected for each subobject of class type, base or member, is a direct member of that class and is performed
  so (`memberAssign`); otherwise it is the memberwise definition (/12), which assigns the member as if by that
  call. That differs from /9's triviality only where a member's selected operator is a base class's named by a
  using-declarator (only an xvalue, for a move assignment operator, when the member's class has none and its
  copy assignment operator takes a reference to non-const), and in the subset triviality is observed otherwise
  only by unions with members of class type, which stop there as "not in the reference yet". Catalogue
  `trivial-assignment-base-using-declarator` and `trivial-assignment-member-using-declarator` (Clang and GCC
  call both trivial and copy the whole object; the latter a candidate Core issue: /9 calls trivial an
  assignment that does not assign all of the member).
- **[D]** The choice of assignment operator is overload resolution with the argument list of
  [over.match.oper]/2: the implied object argument `x` ([over.match.funcs.general]/4: a reference to
  cv X for the implicit object parameter, which binds an rvalue too, /5, and only by a standard
  conversion sequence, [over.best.ics.general]/9) and `y`, whose sequence is formed for the
  operator's parameter as for any argument (`icsRef`, `icsValue`, or `icsList` for `x = {...}`,
  [expr.assign]/8); a defaulted move assignment operator defined as deleted is no candidate
  ([over.match.funcs.general]/9). There are no non-member candidates for `=` ([over.match.oper]/3.2)
  and no built-in candidate is viable for a left operand of class type (/4: the subset has no
  conversion functions), which is the note of [over.assign]/1. An assignment operator may take any
  parameter type.
- **[I]** The subset has no rvalue references, so no move constructor or move
  assignment operator can be declared. The implicitly declared move assignment
  operator is modelled with its parameter `X&&` binding only an rvalue of X or a
  temporary converted from another type. The implicit move constructor is not
  modelled: an xvalue is copied by the copy constructor, which differs only where
  the move constructor would be deleted.
- **[D]** [basic.indet]/2: an erroneous value of `unsigned char` produced by the
  right operand of a simple assignment to an `unsigned char` lvalue replaces its
  value, without erroneous behavior, where the right operand is a read of an
  `unsigned char` object; so also in a memberwise assignment.
- **[I]** [over.match.oper]/1 applies overload resolution to every operator with an operand of class or
  enumeration type. The subset's only operator functions are assignment operators (any other is
  not in the reference yet), so for another operator, and for `=` with a left operand that is not a
  class, the candidates are the built-in ones of [over.built]: an operand of class type matches
  none, since the subset has no conversion functions, and for operands of enumeration type the
  selected candidate is interpreted as the built-in operator (/7), which is what semantic analysis
  applies directly, without running that overload resolution.
- **[I]** Not accepted yet: `operator=` named explicitly (`a.operator=(b)`, `&D::operator=`, also one a
  using-declarator names), a virtual assignment operator, a defaulted assignment
  operator with a ref-qualifier, and an assignment operator defaulted or deleted outside its class.
  Ref-qualifiers on other assignment operators are accepted since S4 and bind the implicit object
  parameter as for any member function. Before S4
  an assignment operator taking another class or a reference to another type, and a
  braced-init-list assigned to a class with such an operator, were not accepted either.

Static members (`StaticInfo`, `staticDef`, `staticMember` and the static data members in
`elabClass`, `formal/Cxx/Sema/Elab.lean`; the order of initialization in `run`,
`formal/Cxx/Eval/Machine.lean`):

- **[D]** A static data member is a variable with static storage duration, not a
  subobject ([class.static.data]/1): it has no part in the layout, in aggregate
  initialization, in the implicit special member functions or in designators and
  mem-initializers. Its declaration in the class is not a definition unless it is
  `inline` (/3); it may then have an incomplete type, not `void`. A const one of
  integral or enumeration type may be initialized in the class by a constant
  expression, and is then usable in constant expressions; it is defined at
  namespace scope without an initializer (/4). No other is initialized in the
  class. The definition `T C::m = ...` has the declared type ([basic.link]/11), is
  the only one ([basic.def.odr]/2), and its initializer is in the scope of the
  class, with its access (/3, note). A local or unnamed class has none (/2).
- **[D]** The declaration of a static data member in its class and its definition at namespace
  scope declare one variable, of key `member(class, name)` (section 3; [basic.link]/5, /8;
  [class.static.data]/3): the declaration in the class puts the key in the table of variables, and
  the definition `T C::m ...` gets the variable of that key after checking that the table has it
  (`Vars.find?`, `staticDef`). A definition whose key has no entry, `C` declaring no static data
  member `m`, is ill-formed ([dcl.meaning.general]/3, [class.static.data]/2) and adds none; so is a
  second definition, which `staticsDefined` records by `VarId`, and the check that a static data
  member odr-used is defined ([basic.def.odr]/12) goes by `VarId` too. Until S11 the declaration
  reserved two consecutive numbers of the counter variables shared with temporaries (its variable's,
  and one for a temporary its definition might bind a reference to), and the definition rewound the
  counter to get them again, with an internal error if it did not; both are gone.
- **[D]** A static member is named as `C::m`, unqualified in the class scope, or by
  member access, whose object expression is evaluated and discarded
  ([class.static.general]/1); `&C::m` is an ordinary pointer ([expr.unary.op]/3).
  A static member function has no `this` and is not const ([class.static.mfct]/2);
  a non-static member named in it without an object is ill-formed
  ([expr.prim.id.general]/4). Access is checked as for other members.
- **[D]** [basic.def.odr]/5, /12: a static data member that is odr-used must be
  defined (no diagnostic required; the reference gives one). A name is not an
  odr-use where it is a potential result (/3: through subscripts of an array,
  member access, the operands of a glvalue conditional, the right operand of a
  comma) of a discarded-value expression, or of an expression to which the
  lvalue-to-rvalue conversion is applied when the variable is usable in constant
  expressions. A static data member that is not defined and not odr-used has no
  object; the machine still gets an object for its variable, which nothing observes.
- **[D]** [basic.start.static]/2: zero-initialization and constant initialization
  happen before any dynamic initialization; then the dynamic initializations run in
  the order of the definitions ([basic.start.dynamic]/3), static data members with
  the other variables, an inline one at its definition in the class. Destruction
  follows the reverse order of definition, a constant-initialized object counting as
  if dynamically initialized ([basic.start.term]/4). Before this step the machine
  ran every initialization in order, so a dynamic initializer that read a later
  constant-initialized variable saw zero.
- **[D]** (S20) Block variables with static storage duration ([dcl.stc]/4: `static` before the type of
  a block variable; [basic.stc.static]/1): an object of the program (`TGlobal.block`, C++ `TGlobal::block`;
  its key is its declaration, [basic.link]/7), zero- or constant-initialized at the program's start with
  the others ([basic.start.static]/2, classified as constant where it is declared, with the constants in
  scope there), whose dynamic initialization is performed the first time control passes through its
  declaration (`TStmt.staticInit`, C++ `TS::StaticInit`; [stmt.dcl]/3), in that execution's context
  (parameters and `this` included): a jump past it ([stmt.dcl]/2 concerns automatic variables only) or a
  return before it leaves it uninitialized (`static-local-second-pass.cpp`). Control re-entering the
  declaration recursively while it is being initialized is undefined ([stmt.dcl]/3, its example:
  `ub-static-local-recursive.cpp`). The objects with static storage duration are destroyed after `main` in
  the reverse order of their deemed construction ([basic.start.term]/4): those of namespace scope in the
  order of their definitions, a block variable when its initialization completes, so one initialized during
  a global's dynamic initialization is destroyed after that global (`static-local-order.cpp`); a block
  variable is destroyed only if it was constructed ([stmt.dcl]/4), and control passing through the
  definition of one destroyed is undefined ([basic.start.term]/5, `ub-static-local-after-destruction.cpp`).
  **[I]** A constant-initialized block variable is destroyed "as if dynamically initialized" (/4): in the
  order of the first time control passes through its declaration, and not at all if it never does, as
  Clang and GCC register its destructor there. Since S59 a block variable of reference type too (the temporaries it
  extends with static storage duration, owned by it and destroyed just after it, [class.temporary]/6, /11), and one
  first initialized during the destruction of the objects with static storage duration (the termination pass's
  worklist, section 9.1's S59 [D]); before S59 the first stopped (not in the reference yet) and the second was a limit.
- **[I]** Constant initialization is recognized for initializers made of literals,
  integral and floating-point constant expressions, null pointer values, the
  addresses of objects with static storage duration and their subobjects, string
  literals, and aggregates of these ([expr.const.init]). Any other initialization (a
  call, a constructor, `this`) is dynamic, which can only move a constant
  initialization later, where a dynamic initializer before it reads it.
- **[I]** Implementation-defined ([basic.start.dynamic]/5, /6): no dynamic
  initialization of a variable with static storage duration is deferred; all happen
  before `main`. An inline variable's initialization and that of an ordered
  variable defined before it are indeterminately sequenced (/3.3); the reference
  uses the order of the definitions, as GCC does, while Clang initializes the
  inline variable first. Tests avoid that order.
- **[I]** The in-class initializer of a static data member is not a complete-class
  context ([class.mem.general]/10): it is parsed and elaborated where it appears,
  with the class incomplete. Of the class's members only the static data members
  declared before it are found there; naming another member is not accepted yet.
- **[D]** (S40) A static data member declared `constexpr` ([dcl.constexpr]/1) is implicitly inline: its
  declaration in the class is its definition, initialized there ([dcl.constexpr]/6), const, and usable in
  constant expressions as any constexpr variable (MODEL 9.2), so an odr-use needs no other definition
  ([basic.def.odr]/12; `constexpr-static-member.cpp`). A declaration of it outside the class without an
  initializer, with `constexpr` or without, is not a definition ([basic.def]/2, deprecated,
  [depr.static.constexpr]), of its declaration's type ([basic.link]/11), and gets the variable of its key
  (`StaticInfo.constexpr`, `staticDef`); one with an initializer is a second definition. `constexpr` on the
  definition outside the class of a const static data member declared without an initializer makes it a
  constexpr variable from there (`constexpr-static-member-definition.cpp`), and before S40 every `constexpr`
  member stopped ("this member declaration is not in the reference yet", `later-nsdmi-auto.cpp`, now
  `constexpr-static-member-inline.cpp`).
- **[I]** Not accepted yet: `thread_local` and `mutable` (so [basic.type.qualifier]/1's "non-mutable subobject" is
  every subobject of a const object, S42), a definition `T C::m(args)` with a
  parenthesized initializer, a static data member declared with an unknown array
  bound, `static` on a constructor or destructor (ill-formed anyway), and pointers
  to static member functions; a class defined after `static constexpr` in a member-declaration stopped until S41
  (`later-constexpr-static-member-class-definition.cpp`, now `decl-specifier-order-member-class-definition.cpp`;
  section 3's S41 [D]).

Nested classes and member types (`nestedName`, `classSpec`, `resolveClass` and the qualified
keys of `Names` in `formal/Cxx/Syntax/Parser.lean`; `elabItems`, `elabDmis`, `elabClassMethods`
and `Env.inClass` in `formal/Cxx/Sema/Elab.lean`):

- **[D]** A nested class ([class.nest]) is defined in the member-specification, or declared
  there and defined outside as `struct A::B { ... }`: a class-head-name with a
  nested-name-specifier names a class declared in the class it designates, and does not
  inhabit a class scope ([class.pre]/3). It is complete at its closing brace
  ([class.mem.general]/11), so a member of its type may follow it, not precede it. Its default
  member initializers and member function bodies are complete-class contexts of every class
  enclosing it when it is defined inside them (/10): they are parsed and elaborated at the end
  of the outermost class, the default member initializers in declaration order, a nested
  class's at its place among the members, then the member function bodies.
- **[D]** Member types are nested classes, member enumerations and type aliases declared by
  `typedef` or an alias-declaration (/5). The enumerators of an unscoped member enumeration
  are members, with the access of their member-declaration: named unqualified in the class
  scope, as `A::X`, as `A::E::X`, and by member access `a.X`, a prvalue whose object
  expression is evaluated ([expr.prim.id.qual]/9, [expr.ref]/8). A nested type named by member
  access is ill-formed (/8). A member type or enumerator is not named as its class (/25); a
  member is declared once, a type alias included (/8).
- **[D]** A nested-name-specifier `C::` finds `C` by a lookup that considers only types
  ([basic.lookup.qual]/1); each later name is a member type of the class before it
  ([class.qual]/1). Unqualified names in a nested class's members are looked up in its scope,
  then in those of the classes enclosing it, then in the enclosing namespace as before the
  outermost class. After a qualified declarator-id the scopes are those of the class and of the
  classes enclosing it ([basic.scope.class]/1), also for a nested class defined outside.
- **[D]** A nested class is a member and has the access of any member: its member functions,
  default member initializers and static member initializers can name the enclosing classes'
  private members; the enclosing class has no special access to the nested class's members
  ([class.access.nest]/1). A non-public member type named by a qualified name is checked where
  it is named, by the declaration it appears in, including the parts before the declarator-id of
  a member defined outside its class ([class.access.general]/5): `A::P A::f()` may name a
  private `A::P`, a function that is not a member of `A` may not. The parser reads such a
  declaration once without access checks, then again in the context the declarator-id gives.
- **[D]** Type aliases ([dcl.typedef]) at namespace, block and class scope: `typedef` with one
  or more declarators, which it needs (/1), and `using N = type-id;` (/2). A typedef-name names
  its type; in an elaborated-type-specifier it is ill-formed ([dcl.type.elab]/6), and so as a
  class-head-name (/3, note). Outside a class a redeclaration must denote the same type, and a
  variable, function or enumerator of the same name in the same scope conflicts with it
  ([basic.scope.scope]/4, /6). Since S38 a typedef declaration's decl-specifier-seq may start with a
  class-specifier or an enum-specifier, named or unnamed, `typedef` before it or right after it
  (`struct { } typedef T;`, [dcl.spec.general]/1; a second `typedef` is ill-formed, /2), at namespace, block
  and class scope (`Parse.typedefDefines`, `typedefDefinition`; C++ the same names): the class or
  enumeration is defined by the start-of-declaration path, with its events, keys and conflicts unchanged,
  then the declarators are the type aliases of `aliasDeclarators` over its type (an unnamed class with a
  base-clause, `typedef struct : B { } T;`, only there, `startsUnnamedBase`); without a declarator it is
  ill-formed (/1; catalogue `typedef-without-declarator`, `typedef-type-definition-without-declarator`).
  The typedef name for linkage purposes is MODEL 3's.
- **[I]** Policy for CWG 2335, as for default member initializers above: one of a nested class
  used before it is elaborated, by a default member initializer of the enclosing class that
  comes before the nested class, or by an initializer that is not a complete-class context (an
  inline static data member's), is ill-formed, as Clang and GCC both say.
- **[D]** Semantic analysis keeps a record of each class (`ClassRec` in `formal/Cxx/Sema/Lookup.lean`):
  its members with their declared access, the class it is nested in, its base class and the access
  of its base-specifier, `union`, `final`, and its injected-class-name once its definition begins
  ([class.pre]/2). The records outlive the class's scope, so qualified lookup ([class.qual]) and
  the access checks of member types use them; semantic analysis checks the access of every other
  member.
- **[D]** (S39) Type aliases of const-qualified types ([dcl.type.cv]/1): the declaration of a type name holds
  the top-level const of the type it denotes (`Lookup.Kind.type t typedef const`, C++ `Kind::cq`; printed in
  the log only when set, `typedef(const int)`, so every earlier log is unchanged), decided by `aliasType`
  (C++ `aliasOne`): an array type has its const in its elements already ([basic.type.qualifier]/3: `.array
  true ..`, the top-level const false) and a reference type none ([dcl.ref]/1: cv-qualifiers introduced
  through a typedef-name on a reference type are ignored, `typedef const R CR;` is `int&`). `declSpecs` over a
  typedef-name (unqualified, `typeNamed`, or qualified, `qualifiedType`) gives the alias's const with the
  decl-specifier-seq's own, either or both, redundant ones ignored (`const CI`, `CI const`), and `const` over
  an array type is in its elements (`qualify`, `constOver`: `const CA` with `typedef char CA[5];`, the
  paragraph's example, and `typedef const A CA;`, both lost before S39, the bug below), so a type alias of
  `const T` used anywhere gives what writing `const T` there gives, and stops where that stops (`Formal/
  ConstAlias.lean`, `alias_as_spelled`). An array of arrays of const elements has const elements itself
  (`arraySuffix`, `elemConst`), so `R x[3]` with `typedef const int R[2];` is the type of `const int
  x[3][2]`. A redeclaration denotes the same type, its const included ([basic.scope.scope]/6: `typedef int
  CI;` after `typedef const int CI;` is ill-formed), and kinds compare their const where they compare types
  (`kindsConflict`, `Kind.sameEntity`, `Found.sameDecls`). Readers that ignore it, by the draft: a
  base-specifier and a mem-initializer-id ([class.derived.general]/2: a class-or-decltype denoting a
  cv-qualified class type denotes the class, its cv-qualifiers ignored), a nested-name-specifier (`CS::m`,
  [I] below), an elaborated-type-specifier (a typedef-name there is ill-formed, [dcl.type.elab]/6), an
  enum-base ([dcl.enum]/2), `using enum` ([I] below), `sizeof`, `alignof` and `typeid` (cv dropped,
  [expr.typeid]/7) and parameter-type-lists ([dcl.fct]/5: the parameter is const in the body, the function's
  type has none: `f(int)` and `f(CI)` are one function, `Z1fiE1L`). A cast or a functional-notation
  conversion to `const T` is a prvalue of type `T` for a non-class `T` and of type `const S` for a class
  ([expr.type]/2; `prvalueConst`; `Expr.braceCast`, `.valueInit`, `.ctorCall` carry the const), and so is a
  call of a function whose return type is `const S` (`FunDef.retConst`, `MethodDef.retConst`, `FunSig`,
  `MethodInfo`, `AssignInfo`, `Virtual`; `callResult`): it selects const member functions, no non-const one
  and no assignment operator takes it as its object. The return type's const is part of the function type
  ([dcl.fct]/1), compared on redeclaration ([basic.link]/11), on a definition outside the class and on
  overriding ([class.virtual]/8), and makes `const int main()` not `int main()` ([basic.start.main]/3; it
  stops with the other forms of `main`); `typeid` of a function type with a const-qualified return type
  (`FKivE`) stops, the subset's function types not holding it.
- **[I]** (S39) A nested-name-specifier whose type-name denotes `const C` ([expr.prim.id.qual]/4: it designates
  the entity its type-name denotes) is the lookup context of `C` ([class.qual]/1), the cv-qualification
  ignored as for a base-specifier ([class.derived.general]/2), and `using enum CE;` with `typedef const E CE;`
  names `E`'s enumerators ([enum.udecl]/1: "a non-dependent type with a reachable enum-specifier", read for
  its cv-unqualified type); Clang 21 and GCC 16 accept both.
- **[I]** Not accepted yet: a type alias of a function type or of an array
  of unknown bound; member using-declarations naming member functions (using-directives since S25,
  using-declarations at namespace and block scope since S26 and member using-declarations of other
  members since S27 are in); a nested class
  defined with a qualified name in a block scope ([class.local]/3); `::name`; the
  injected-class-name named as a member (`A::A`); a class or enumeration defined in an alias-declaration
  (S38, MODEL 14; after `const` too, `using CT = const struct { };`), or after a decl-specifier other than
  `const`, `typedef`, `static`, `constexpr` and `inline` (`thread_local`, `extern`; since S40 `constexpr struct S
  { } s{};` runs, `const-class-constexpr.cpp`, before `later-const-class-constexpr.cpp`).
- **[D]** (S39) A class-specifier or an enum-specifier after `const`, `typedef` or both, in either order, and
  before `const`, `typedef` or both ([dcl.spec.general]/1: decl-specifiers in any order; /2 and
  [dcl.type.general]/2: at most one of each, `const` combining "with any type specifier except itself", read
  as including the defining-type-specifiers class-specifier and enum-specifier, which [dcl.type.cv]/1
  presupposes), at namespace, block and class scope (`Parse.leadingDefines`, `trailingConst`,
  `typedefDefinition`; C++ `leading`, `trailingConst`): the class or enumeration is defined by the
  start-of-declaration path with its events, keys and conflicts unchanged, and the declarators, type aliases
  or variables and members, are over `const` of its type. A declaration with `const` and no declarator is
  ill-formed ([dcl.type.cv]/1: `const struct S { };`, `struct S { } const;`, `const union { int a; };`, also
  as a member; `struct S { } const;` was accepted before S39). `static const struct S { } s{};` is accepted as
  `static struct S { } s{};` is; in the init-statement of a for statement it stops as a class-specifier at its
  start does, and `virtual` before it is ill-formed ([dcl.fct.spec]/1). `typedef` after another
  decl-specifier outside such a declaration (`const typedef int CI;`) stops as before (until S40, below).
- **[D]** (S40) `constexpr` and `inline` among the leading keywords of a declaration at namespace and block
  scope, in any order with `const`, `static`, the type keywords and `typedef` ([dcl.spec.general]/1), are
  taken out of the tokens as S36 takes `static` (`Parse.takeSpecs`, `leadingSpecs`, `specChecks`; C++
  `takeSpecsDecl`, `specChecks`, rotating the tokens before `pos`), so every later path (a class or enumeration
  defined by the start-of-declaration path, `leadingDefines`, `takeStatic`) sees the declaration without them,
  its events, keys and conflicts unchanged; `takeSpecs_none` and `leadingSpecs_none` prove that a declaration
  without them is parsed as before. A second one of either is ill-formed ([dcl.spec.general]/2), so is either
  with `typedef` ([dcl.constexpr]/1, [dcl.inline]/1), `constexpr` with `extern` and no initializer (not a
  definition, [basic.def]/2, [dcl.constexpr]/1's example), either on a declaration of a class or an
  enumeration without a declarator, or on a typedef declaration that defines one (`definedSpecChecks`), and
  `inline` on any block-scope declaration and on a parameter, `constexpr` on a parameter and on a non-static
  data member or bit-field ([dcl.constexpr]/1: neither is the definition of a variable). A constexpr function,
  constructor or destructor stopped ("a constexpr function is not in the reference yet") until S51, which declares
  them (next entry); `constexpr int main()` and `inline int main()` are ill-formed ([basic.start.main]/3). The variable records both
  (`VarDecl.constexpr`, `.inline`; C++ `isConstexpr`, `isInline`), and a constexpr object is const as if
  `const` qualified it at its top level, an array's const in its elements (`constexprObj`, `withSpecs`; C++
  `withSpecs`; [dcl.constexpr]/6), a reference unchanged; a static data member declared `constexpr` is
  implicitly inline (`MemberDecl.constexpr`). An inline function (`FunDef.inline`, `FunSig.inline`) whose
  first inline declaration follows its definition is ill-formed ([dcl.inline]/4), and one odr-used without a
  definition in the translation unit is diagnosed with [basic.def.odr]/13's message (diagnosable: no
  "no diagnostic required" there). An inline variable at namespace scope is one entity of the translation
  unit, as any variable; a later inline declaration of a defined variable is its redefinition
  ([basic.def.odr]/2).
- **[D]** (S51) constexpr functions, member functions, constructors, destructors and assignment operators
  ([dcl.constexpr]/1, /2): the parsers take `constexpr` where S40 and S41 take it (`takeSpecs`, `leadingSpecs`,
  `specsFirst`, the member-declaration's `specs`) and, for a constructor or a destructor in its class, among the
  leading `constexpr`, `explicit` and `virtual` before its declarator (`Parse.ctorConstexpr`, C++ `ctorConstexpr`,
  rotating the tokens), so every other declaration keeps its tokens and its classes and enumerations their events,
  keys and conflicts (`ctorConstexpr_zero`, `ctorConstexpr_plain`); at namespace scope, in a linkage-specification, by a
  qualified name, at block scope (`Stmt.funDecl`'s last field), in the class, outside it (`C::f`, `C::C`, `C::~C`,
  `C::operator=`), defaulted and deleted; recorded as `FunDef.constexpr`, `MethodDef.constexpr` (C++ `isConstexpr`). A
  second `constexpr`, `constexpr` with `consteval`, and two `consteval` are ill-formed ([dcl.spec.general]/2, S40's
  message; Clang accepts `constexpr constexpr`, catalogue `duplicate-constexpr-specifier` probes 4 and 5), `constexpr`
  with `typedef` as before, `constexpr int main()` and `constexpr` parameters as before; any other `consteval` among the
  leading keywords stops (`Parse.immediateCheck`, "an immediate function is not in the reference yet"). Semantic
  analysis: the first declaration decides `FunSig.constexpr` and redeclarations keep it (`redeclared_constexpr`); a
  declaration of a function without the specifier beside one with it is ill-formed ([dcl.constexpr]/1: "every
  declaration of 'f' contains the constexpr specifier if one does"), checked at namespace scope, at block scope (both
  orders), between a member's declaration and its definition outside the class (functions, constructors, destructors,
  assignment operators: `elabMethod`) and for a qualified definition; a function constexpr on its first declaration is
  implicitly inline (`FunSig.inline`, so [dcl.inline]/4 and [basic.def.odr]/13's message, members too:
  `ill-constexpr-fn-undefined-odr-use.cpp`, `-member-odr-use`). [I] A member function, constructor or destructor
  defined in its class is a definition from the class's closing brace (section 9.2). The typed tree of a constexpr
  function is that of the function without the specifier: the machine is unchanged, and the snapshot of both tools under
  `--order rtl`, `--param-end exit`, `--terminate-unwind full` and `--vbase-assign once` gives the same results for them.
  Probed with Clang 21 and GCC 16 (`-std=c++26`): block-scope `constexpr int f();`, `inline` beside `constexpr` (in
  either order), `explicit constexpr` and `constexpr explicit` constructors, constexpr virtual functions overridden by
  non-constexpr ones and the reverse, constexpr constructors and destructors at run time, out-of-class definitions,
  inherited constexpr constructors and `extern "C" constexpr` all accepted and run alike (`constexpr-fn-*.cpp`); /1's
  mismatches rejected by both in every form, Clang naming /1 and GCC "differs in 'constexpr'". Bugs of earlier steps
  found and fixed: `explicit constexpr S(int)` was called ill-formed by both tools ("'explicit' outside the declaration
  of a constructor", since S40 took `constexpr` only first; `constexpr-fn-explicit-constructor.cpp`); and the C++ tool
  called an in-class definition of an assignment operator whose return type is const-qualified (`const S
  operator=(const S&) { ... }`) ill-formed, its body's analysis losing the return type's const (since S39;
  `assign-const-return-in-class.cpp`).
- **[D]** (S52) The constant evaluation of calls of constexpr functions over scalars (section 9.2's S52 [D]; DESIGN.md
  component 7). Lifted: `later-constexpr-fn-static-assert.cpp`, `-variable`, `-namespace-init`, `-enumerator`,
  `-case-label`, `-bit-field`, `-narrowing`, `-static-member` (now `constexpr-fn-static-member-init.cpp`), `-block-static`,
  `-const-variable-read` run as `constexpr-fn-*.cpp`; `later-constexpr-fn-virtual-call.cpp`, `-temporary-destructor`,
  `-constant-destruction`, `-inherited-constructor`, `later-constexpr-constructor.cpp` and
  `later-static-assert-message-expression.cpp` keep stopping, all but the third and the last now at the constant mode's
  stop for the member call, the class temporary or the class result (slices 3 and 4), and 7 of the 16 catalogue
  `.ce.cpp` and `.tu.cpp` probes of [class.cdtor] and [dcl.type.cv]/4 in constant evaluation stop there too (slice 3).
  Probed with Clang 21 and GCC 16 (`-std=c++26`), both accepting and running alike (`constexpr-fn-*.cpp`): return,
  if/else chains, switch with case, default and break, for, while, do, break and continue, blocks, locals modified by
  `=`, compound assignment, `++` and `--`, parameters by value modified, default arguments reading a constexpr variable,
  recursion (factorial, Fibonacci, mutual through a declaration, 100 deep), a constexpr function calling one defined
  after it and before the point, reads of constexpr and const integer globals and of a constexpr array's elements, the
  draft's `test()` with `static const` and `static constexpr` locals, `static constexpr int k` in a body, constexpr and
  const locals, case labels inside a body, static member functions, namespaces and using-declarations, enumeration,
  bool and unsigned results, floating-point arithmetic; `int x = f();` at namespace scope read by an earlier dynamic
  initialization: 5 with `f` constant, 0 (dynamic) with `f` reading or modifying a non-const global or a const global
  that is not constant-initialized; both reject, as the draft does: a call of a non-constexpr function in the body, one
  of a constexpr function undefined at the point (`constexpr int g(); constexpr int f() { return g(); }
  static_assert(f() == 1);`), a read and a write of a non-const global, a parameter passed from a static_assert in a
  function body, division by zero, signed overflow, `1 << 40`, a read of an uninitialized local (erroneous in this
  draft, [basic.indet]/1), `static int k` in the body, a throw, a subscript past the end of a constexpr array, 10,000
  nested invocations, 2,000,000 iterations (`ill-constexpr-fn-*.cpp`); and a dynamic initialization whose constant
  evaluation throws runs into std::terminate in both ([basic.start.dynamic]/8, `constexpr-fn-throw-dynamic.cpp`). One
  deviation: Clang accepts an infinite floating-point result from finite operands in a body (catalogue
  `float-overflow-constant`, probe 5). Implementation-defined limits ([implimits]), no dialect deviation: Clang's
  `-fconstexpr-depth` and GCC's `-fconstexpr-depth=` default to 512 (511 nested calls of `r(x - 1)` from `r(511)`, 512
  invocations, accepted by both and by the policy's default; `r(512)` rejected by all three); Clang's `-fconstexpr-steps`
  (1,048,576 steps of its own) accepts a loop of 300,000 iterations, GCC's `-fconstexpr-loop-limit` (262,144 iterations)
  rejects it, the policy (1,048,576 full-expressions) accepts it and rejects 2,000,000 iterations, as both do; Clang and
  GCC reject `for (;;) {}` in a body by their limits, the subset stops at the machine's step limit (no [implimits]
  quantity counts statements). A test near either limit tests the policy, not the draft; `constexpr-fn-depth-policy.cpp`
  and `-steps-policy.cpp` run under small values (`// expect constexpr-depth 8:`, `// expect constexpr-steps 20:`, checked
  by `run.py` and compared by `agreement.sh`). The reference evaluates 5,001 nested invocations under `--constexpr-depth
  5001` (0.3 s) and runs out of memory at 20,000 under a 4 GB limit; the C++ tool evaluates 20,000 (0.2 s) and at 100,000
  meets its machine's nesting limit (a stop, "evaluation nested too deeply"). Rechecked
  for a body now being evaluated: S51's [I]s on "undefined" at the point (unchanged: the constant mode asks `Env.callWhy`
  at each invocation it meets, so [dcl.constexpr]/1's `small(2)` and `large(4)` still both stop, at `pixel`'s constructor,
  slice 3) and on virtual calls (unchanged, slice 3), and the first-operand [I] (rewritten, section 9.2); S33's and S40's
  [I]s on the implementation's library (its functions are not constexpr: an invocation of one in a body stops, "a
  function of the implementation's library"); S48's [I] on two temporaries being two objects and S49's on pointers into
  temporaries (unchanged: no class temporary is created by the constant mode in slice 1).
- **[D]** (S53) The constant evaluation of calls of constexpr functions, slice 2: pointers, references and class objects
  without constructors (section 9.2's S53 [D]; DESIGN.md component 7). Lifted: `later-constexpr-fn-pointer-parameter.cpp`,
  `-reference-parameter`, `-pointer-result`, `-class-object-read` and `later-constexpr-class-temporary-pointer-into-temporary.cpp`
  run as `constexpr-fn-*.cpp` and `constexpr-class-temporary-pointer-into-temporary.cpp`; the other `later-constexpr-*`
  programs keep stopping (`-class-result` at the class result, `-temporary-destructor` at the destructor, both narrower),
  and so do the 16 catalogue probes of [class.cdtor] and [class.base.init]/18 in constant evaluation (four at the
  constructor, narrower). Probed with Clang 21 and GCC 16 (`-std=c++26`), both accepting and running alike: pointer and
  reference parameters to constexpr globals and their elements, to locals of the evaluation (modified through them, a
  swap through references), to the temporaries arguments materialize (`twice(1 + 2)`); pointer arithmetic, subscripts and
  `!=` loops through a parameter; past-the-end pointers returned, subtracted and compared; a reference returned and
  modified; members of constexpr aggregates read (array members, base members, a union's active member of class type, a
  bit-field), a pointer member followed (also to its own object, `n.self->v`), copies of such objects by value; local
  aggregates built with default member initializers, modified, copied and assigned, arrays of them, by-value aggregate
  parameters, a reference member bound to a local and to a temporary, a local union whose active member an assignment
  changes; pointers to data members as parameters and results; constexpr pointer and reference variables initialized by
  calls and read later; namespace-scope pointers and references initialized by calls, read by an earlier dynamic
  initialization (constant: `q == &g`, `r` reads 5); string literals read through returned pointers, `p == p` within a
  body, the draft's `b5` and `b6`; `leak() != nullptr` for the address of a dead local (true in both constant
  evaluators; GCC's binary returns the null pointer value at run time). Both reject, as the draft does: a write through a
  pointer to a non-const global, a read through a pointer to one, a read through a pointer to a dead local, a constexpr
  pointer to a dead local, a relational comparison of pointers to two globals, a read of an inactive member of a local
  union, a past-the-end indirection, a write through a reference to a non-const global's member, the draft's `b4`.
  Deviations (GCC): `lit() == lit()` and `+"foo" == "foo"` (the draft's `b2`, `b1`; catalogue
  `string-literal-nonunique-comparison-constant`), `a + 2 == b` for two arrays (catalogue
  `past-the-end-complete-object-comparison-constant`). Both accept a polymorphic local with an implicitly defined
  constexpr default constructor, a local with a user-provided constexpr constructor or destructor, and `constexpr const
  int& r = f();` for a prvalue `f()`, which stop (`later-constexpr-fn-*.cpp`, slice 3 and section 9.2's [I]). Rechecked,
  the [I]s that rested on no pointer crossing the boundary: S41's on string literal objects and automatic addresses
  (narrowed, section 9.2), S48's on two temporaries being two objects (unchanged: the constant mode's temporaries are
  allocations, each its own), S49's on pointers into temporaries (lifted, section 9.2), S48's CWG1634 [I] (unchanged: a
  result into a temporary is `tempResult`), S52's folded-literal [I] (now for pointers too: a pointer result is the
  address of an outside object or a string literal object, which the run time gives the same; one into an object
  created within the evaluation is never folded). The policy entry "they do" for equal string literals is the run-time
  machine's only (section 9.1).
- **[D]** (S54) S53's leftovers (section 9.1's and 9.2's S54 [D]s). Probed with Clang 21 and GCC 16 (`-std=c++26`; binaries
  with `-fsanitize=undefined`, AddressSanitizer not being runnable under the host's address-space limit): a dangling
  reference result bound and never read, discarded, passed on and bound, bound to a base class (all run in both); `&r ==
  &r` for one (1 in both; GCC's binary makes the reference refer to the null pointer value, `return &x;`'s transformation);
  reads, writes, member reads and calls through one (undefined; both binaries read garbage or crash); `*p` for a dangling
  pointer bound to a reference (undefined, `ub-deref-dangling-pointer-bind.cpp`; GCC's UBSan reports the null reference).
  Bug found and fixed (both tools, since return statements entered the subset): `int& f() { int x = 1; return x; }` is
  ill-formed ([expr.prim.id.unqual]/15: `x` is move-eligible, an xvalue, and a non-const lvalue reference does not bind to
  it, [dcl.init.ref]/5), which both compilers diagnose; the subset accepted it, and `S f() { S s; return s; }` for a class
  whose only copy constructor takes `S&` (`moveEligible`, C++ in the return statement; a move-eligible variable roots no
  temporary, so `const int& f() { int x = 1; return x; }` binds directly, `bindRefOf`'s xvalue case now asking `boundTemp`
  as its lvalue case does; `ill-return-move-eligible-*.cpp`, `return-move-eligible.cpp`; `ub-dangling-local.cpp`, which
  relied on it, returns through a reference local now; `Formal/MoveEligible.lean`). [I] A throw-expression's operand is
  not yet treated as move-eligible (the try-block condition of /15 needs the variable's block depth; CLAUDE.md "Next");
  [except.throw]/5's check from a const lvalue already makes the `S(S&)` case ill-formed there. In constant evaluation both
  accept a dangling reference result bound and never read, passed on, its address compared with itself and with
  `nullptr`, and reject a read of it and a constexpr reference bound to it, as the draft does; both accept an indirection
  through a dangling pointer whose lvalue is only bound, which the draft makes undefined ([basic.compound]/6; catalogue
  `constexpr-indirection-dangling-pointer`). Policy consequence of [expr.call]/7 (`ParamEnd`): a reference to a parameter
  returned by its function and read within the full-expression containing the call reads it under `itanium` for a class
  with a destructor that is not trivial (destroyed at the end of the full-expression, `param-reference-result-class.cpp`,
  as Clang's and GCC's binaries do with `const S& q = s; return q;`) and is undefined under `exit`; a parameter of scalar
  type is destroyed when its function exits under both (`ub-param-reference-result-scalar.cpp`); a reference parameter's
  temporary lasts to the end of the full-expression under both ([class.temporary]/6, `param-reference-result-reference.cpp`).
  GCC makes `return s;` for a by-value class parameter `s` return a reference to the null pointer value, though it destroys
  `s` at the end of the full-expression (catalogue `return-parameter-reference-null`). References to extended temporaries
  from calls: Clang and GCC accept `constexpr const int& r = f();`, `f() + 1`, an aggregate's reference member, a class
  temporary initialized with a call, and give 4 to an earlier dynamic initialization reading `const int& r = f();`; both
  reject a block constexpr reference to such a temporary (P2686R5, catalogue `constexpr-automatic-reference` probe 10) and
  a result into a temporary a body's reference extends (Clang already at the function: "returning reference to local
  temporary object", an error in Clang 21). String literal objects: Clang follows the draft on every form (`p == q` for `q
  = p` and for `id(p)`, `eq(p, q)`, `p + 1 - q`, `!eq(p, p + 1)`, `p != "bar"`; not constant: two variables of two
  evaluations, two calls, a value from outside against a literal of the body, two aggregate members, `"foo" - "foo"`); GCC
  accepts the non-constant ones (catalogue `string-literal-nonunique-comparison-constant` probes 3 to 6,
  `string-literal-nonunique-subtraction-constant`). Bug found and fixed (both tools, since comparisons entered the
  subset): two operands of array type to an equality or relational operator are ill-formed in this draft ([expr.eq]/1, /2,
  [expr.rel]/1, /2: the array-to-pointer conversion is performed on an operand only if the other is a pointer, or for
  equality a null pointer constant, and arrays are not scalar); the subset converted both (`a == b`, `a < b`,
  `"foo" == "foo"`; `ill-equality-two-arrays.cpp`, `ill-relational-two-arrays.cpp`, `array-pointer-comparison.cpp`); GCC
  accepts two string-literals (catalogue `string-literal-array-comparison`). Automatic addresses through calls: both accept every form within a body that
  does not make a block constexpr pointer or reference to an automatic variable, and reject those (catalogue
  `constexpr-automatic-reference` probes 8, 9); found, not fixed (CLAUDE.md "Next"): `&x` for a local `x` in a local
  enumeration's enumerator or a local class's bit-field width or static_assert is an odr-use in a scope where `x` is not
  odr-usable ([basic.def.odr]/10: the enumeration's and the class's scopes intervene), ill-formed, which Clang diagnoses and
  GCC and the subset accept.
- **[D]** (S55) The constant evaluation of calls of constexpr functions, slice 3a (section 9.1's and 9.2's S55 [D]s; DESIGN.md
  component 7). Lifted: `later-constexpr-constructor.cpp` (now `constexpr-constructor.cpp`),
  `later-constexpr-fn-user-constructor-local.cpp`, `-nontrivial-destructor-local`, `-temporary-destructor`, `-class-result`,
  `-constant-destruction` (each now without `later-`), `-inherited-constructor` (now
  `constexpr-fn-inherited-constructor-variable.cpp`, the old name being S51's run-time test); kept: `-polymorphic-local`, `-virtual-call`,
  `-member-call`, `later-static-assert-message-expression.cpp`, `later-constexpr-class-temporary-dangling-order.cpp`, and the
  polymorphic and member-call `.ce.cpp` probes, whose stops narrowed (`dynSlice`; slice 4's member calls). Probed with Clang 21
  and GCC 16 (`-std=c++26`): locals, arrays, temporaries and members of classes with user-provided constexpr constructors and
  destructors, their order of destruction observed through a pointer to a caller's local (locals 21, elements 321, a
  full-expression's temporaries 21, a class's body, members and base 1234), delegating constructors (12), mem-initializers
  reading earlier members (7), a default member initializer's temporary destroyed before the constructor's body (9),
  inherited constructors in a body (4) and in a constexpr variable (4), constexpr variables from constructors and class
  results (members of aggregates among them), a constructor storing `this` (`s.self == &s`), a constexpr local in a function
  run at run time, `return s;` copying by the copy constructor (11: no copy elision in a constant expression,
  [dcl.constexpr]/4), a union member made active in the constructor's body, the order of initialization of namespace-scope
  objects initialized by a constexpr constructor and by a call returning a class (an earlier dynamic initialization reads 5
  and 3), constant destruction of a variable, of an array and of an aggregate with such a member, and a static object's
  destructor reading a constexpr variable with constant destruction at termination (5: [basic.start.term]/3; neither
  compiler runs the destructor of an object with constant destruction): all accepted with the same values by both; a
  non-constexpr constructor or destructor invoked, an implicitly defined default constructor invoking a non-constexpr member
  constructor, an undefined constexpr constructor at the point, a destructor writing to a variable with static storage
  duration, a constexpr destructor calling a non-constexpr function on the path taken, a constructor leaving a member of a
  constexpr variable uninitialized ([expr.const.const]/4), a constexpr constructor whose invocation invokes a non-constexpr
  function: rejected by both. A namespace-scope `S s(5);` whose constexpr constructor leaves a member uninitialized is
  dynamically initialized ([expr.const.const]/4), so an earlier dynamic initialization reading it is [class.cdtor]/1's
  undefined behavior (`ub-constexpr-ctor-erroneous-dynamic-order.cpp`; both binaries read 0). A union without an active
  member in a constexpr variable's result object stops (Clang accepts, GCC rejects: "'S{1}' is not a constant
  expression"). Clang's and GCC's constant evaluators still accept the [class.cdtor] undefined forms the catalogue lists,
  which the subset now calls ill-formed as their entries say. Policy consequence of [expr.call]/7 in the constant mode: a
  by-value parameter of a class with a destructor that is not trivial is destroyed where the policy destroys it at run time,
  so `--param-end exit` can change a constant's value (231 under `itanium`, 213 under `exit`, checked by hand in both
  tools: the catalogue probe `constexpr-parameter-destruction-point`, Clang's constant evaluator giving 213 while its
  binaries give 231, can only be a `.sem.cpp` probe, and no `tests/run` program can hold it).
- **[D]** (S56) The constant evaluation of calls of constexpr functions, slice 3b (section 9.1's and 9.2's S56 [D]s; DESIGN.md
  component 7). Lifted: `later-constexpr-fn-polymorphic-local.cpp`, `-member-call`, `-virtual-call` (each now without
  `later-`, rewritten to show their values). Now ill-formed as their entries claim (before, stops): the catalogue `.ce.cpp`
  probes `cdtor-virtual-sibling-constant` ([class.cdtor]/4), `dynamic-cast-cdtor-constant` 1 and 2,
  `dynamic-cast-cdtor-derived-constant` ([class.cdtor]/6), `dynamic-cast-base-init-constant` and `base-init-call-constant` 1
  and 2 ([class.base.init]/18). Probed with Clang 21 and GCC 16 (their constant evaluators, `static_assert` and constexpr
  variables), both agreeing with the draft and the subset: locals, arrays and temporaries of polymorphic classes with
  constexpr constructors and virtual destructors, their destruction order (`constexpr-polymorphic-ctor-dtor-locals.cpp`);
  virtual calls on constexpr objects, locals, through references and pointers, qualified calls
  (`constexpr-fn-virtual-call.cpp`), from constructors and destructors and member initializers ([class.cdtor]/4,
  `constexpr-virtual-call-cdtor.cpp`), member calls on `*this` in constructors and through `this`
  (`constexpr-member-call-this.cpp`), covariant results at offset 0 (`constexpr-covariant-return.cpp`); `typeid` of `*this` in
  a base class's constructor, of the complete object, `dynamic_cast` to `void*`, down and across, a failed cast to a pointer
  type (`constexpr-typeid-dynamic-cast-local.cpp`); namespace-scope objects of a polymorphic class constant-initialized, read
  by an earlier dynamic initializer, a virtual call on them at run time by the folded records
  (`constexpr-polymorphic-order.cpp`: 566, as both compilers), `dynamic_cast`, `typeid` and virtual calls at run time on such
  objects and on a member subobject of one (`constexpr-polymorphic-folded-runtime.cpp`); constant destruction of a constexpr variable with a constexpr
  virtual destructor (`constexpr-polymorphic-constant-destruction.cpp`); /9's example (`swam.phelps()`, `(&swam)->phelps()`,
  `how_many(swam)`, `Swim().lochte()` constant: `constexpr-unknown-reference-member-call.cpp`; `swam.lochte()` not:
  `ill-constexpr-virtual-call-unknown-reference.cpp`), a virtual call through a reference parameter bound to a named object not
  usable (`ill-constexpr-virtual-call-unknown-object.cpp`), a non-virtual one on it (`constexpr-member-call-outside-object.cpp`);
  the rules met, each an `ill-` program both reject: a pure virtual call during construction ([class.abstract]/6), a
  non-constexpr final overrider, a member function modifying an outside object through `this`, `typeid(*p)` of a null `p`,
  a failed `dynamic_cast` to a reference type, [class.base.init]/18 by a member call and by `dynamic_cast` of `this`, a
  virtual call through a pointer to a local whose block ended ([basic.life]/7). Deviations found (catalogue):
  `typeid-cdtor-sibling-constant` ([class.cdtor]/5: both accept `typeid` of a sibling during construction),
  `cdtor-virtual-sibling-constant` probe 2 (both accept the call during construction), `typeid-constexpr-unknown-reference-parameter`
  (Clang accepts `typeid` of a reference parameter bound to a named object not usable; GCC rejects),
  `constexpr-virtual-call-virtual-base` (GCC rejects virtual calls through a virtual base class subobject, "calling constexpr
  member function ... through virtual base subobject"; Clang rejects every constexpr member of such a class),
  `constexpr-covariant-return-adjustment` (GCC 16: an internal compiler error in `cxx_eval_store_expression` on a covariant
  result adjusted to a base class at a nonzero offset and stored in a local, a GCC bug), and probes 5 and 6 of
  `constexpr-virtual-base` (GCC agrees with the draft: the bug fixed below, constexpr constructors with virtual base classes
  in complete-object and base-subobject modes and a constant-initialized namespace-scope object; Clang rejects them). No
  candidate Core issue beyond S50's on /9.
- **[D]** (S57) Unions without an active member and active members without scalars in constant evaluation, and the
  temporaries of constexpr references at termination (sections 9.1's and 9.2's S57 [D]s; DESIGN.md component 7). Lifted
  (before, a stop: "a result object with a union without an active member"): a constexpr constructor or class result that
  leaves a union without an active member (`struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
  constexpr A a;`, `constexpr A v = f();`, `A a;` at namespace scope, now constant-initialized). Probed with Clang 21 and
  GCC 16, both agreeing with the draft and the subset: an optional-like class (a union of an empty class and an `int`,
  constexpr constructors activating either) as a constexpr variable, a class result, an array element, a local, and at
  namespace scope read by an earlier dynamic initializer (`constexpr-union-active-member-without-scalars.cpp`: 62), designated
  initializers of an empty member or of a class member from `{}`, copies, an assignment switching the member
  (`constexpr-union-designated-empty-member.cpp`), [intro.object]/12's `v2` (`constexpr-intro-object-designated.cpp`) and `v4`
  (`ill-constexpr-union-inactive-member-erroneous.cpp`: erroneous constituent values, [expr.const.const]/4), a class result
  whose union's active member has all its values (`constexpr-union-class-result-active-member.cpp`), an assignment to a member
  of a folded union without an active member at run time (`constexpr-union-no-active-member-assign.cpp`); the rules met, each
  an `ill-` program both reject: reads of a non-active member that has no scalars or whose union's active member is another
  (`ill-constexpr-union-empty-member-read.cpp`, `-temporary`, `-copy`, `ill-constexpr-union-class-result-inactive-read.cpp`)
  and a copy of a non-active member (`ill-constexpr-union-copy-inactive-member.cpp`); undefined at run time: a read of a
  member of the folded union without an active member (`ub-constexpr-union-no-active-member-folded.cpp`; both binaries read
  0). Deviations found (catalogue): `union-no-active-member-constant` (GCC 16 rejects `constexpr A a;` above, "'A{1}' is not
  a constant expression", and initializes the namespace-scope object dynamically: 25 for 235; S55 had noted it),
  `union-no-active-member-read-constant` (GCC accepts reading a member of the class result's union without an active
  member), `constexpr-union-no-constituent-values` (GCC accepts [intro.object]/12's `constexpr A v1;`, as the example says;
  Clang rejects it by [dcl.init.general]/7: candidate Core issue, 9.2's S57 [D]), `constexpr-reference-temporary-constant-destruction`
  (Clang rejects `constexpr const D& rd = D{5};` for a class with a user-provided constexpr destructor, "non-trivial
  destruction of lifetime-extended temporary ... is not yet supported"). Termination ([basic.start.term]/3, not probeable in
  the catalogue, whose probes compare exit statuses): for `R r; constexpr const D& rd = D{5};` with `R::~R` printing `rd.v`
  and `D`'s constexpr destructor zeroing it, the subset prints 5 (the temporary destroyed last), GCC's binary 0 (destroyed
  first, /4's order; a GCC bug against /3), Clang rejects the program; for `R r; D d{5};` (`d` not usable in constant
  expressions, its destruction constant by /3's definition) both binaries print 0 and the subset calls the read undefined
  (/4's order, S55's [I]; since S58 the subset prints 5, the next entry).
- **[D]** (S58) [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (sections
  9.1's and 9.2's S58 [D]s; DESIGN.md component 7). Probed with Clang 21 and GCC 16 (binaries, `-std=c++26`). Both agree
  with the draft's output, so these are run programs: an object of a polymorphic class with a defaulted destructor, of a class
  with such a member, and a constexpr one (`term-defaulted-destructor-constant-destruction.cpp`: `R::~R`, run first, reads
  their members and calls a virtual function, 55655; before S58 the subset called the reads undefined, a bug); destructors
  that write a global, call `putchar` or read a non-usable global keep /4's order (`term-no-constant-destruction-writes-global.cpp`:
  `fe2`); constant destructions nobody observes (`term-constant-destruction-alone.cpp`: pointers to the object itself, to a
  constexpr variable and into a string literal object, a union's active member, virtual constexpr destructors; `-array`,
  `-block-static` with a block variable never constructed, `-temporary` with a reference member's temporary,
  `term-dangling-pointer-not-followed.cpp`); undefined in /4's order (`ub-term-no-constant-destruction-read.cpp`,
  `ub-term-dangling-pointer-destructor.cpp`). Where the order shows, both binaries follow /4 (their bug against /3, catalogue
  `static-constant-destruction-termination-order`, 4 probes, each `R::~R` throwing, so std::terminate and SIGABRT, where it
  finds the value the other destructor wrote: a namespace-scope variable, a constructed block variable, a static data member,
  a non-constexpr reference's temporary; the subset exits 0), and GCC's binary destroys a constexpr reference's temporary in
  /4's order too (`constexpr-reference-temporary-termination-order`; Clang rejects the reference, the entry
  `constexpr-reference-temporary-constant-destruction`). Output only after `main` shows (not probeable in the catalogue,
  whose probes compare exit statuses): `R r; D d{5};` with `R::~R` printing `d.v` and `D`'s constexpr destructor zeroing it,
  the subset prints 5, both binaries 0; with `d`'s destructor also reading a constexpr `x` defined after it, whose own
  constexpr destructor zeroes it, the subset prints 5 and `d`'s real destructor finds `x` (9.2's S58 [I] on the order),
  both binaries print 7 (`d` destroyed first, reading `x` then); with the destructors of `d`, an array, a block variable, an
  extended temporary and a polymorphic object zeroing them, the subset prints 12346, both binaries 00000.
- **[D]** (S59) Block variables with static storage duration of reference type and first initialized during termination
  (sections 9.1's and 9.2's S59 [D]s). **[I]** (candidate Core issue) An object first constructed during termination: a block
  variable with static storage duration first initialized during the destruction of another object with static storage duration
  ([stmt.dcl]/3). Its deemed construction ([dcl.init.general]/21) strongly happens after that of every object whose destruction
  has begun, so [basic.start.term]/4 ("If the deemed construction of a complete object with static storage duration strongly
  happens before that of another, the completion of the destruction of the second is sequenced before the initiation of the
  destruction of the first") cannot hold for the object whose destructor constructed it, whose destruction was initiated before.
  The draft makes no such program undefined: /5 is about block variables already destroyed, and the object is constructed, so
  /1 destroys it. Read: /4 applied to the objects whose destruction has not begun: the new object is destroyed after the
  destruction in progress completes and before every object whose destruction has not begun, in the reverse order of deemed
  construction among them (a chain works alike), /3 keeping one with constant destruction after the others (9.2's S59 [D]); no
  policy entry, since it is the only order that keeps /4 for every pair of objects /4 can still order. Probed
  with Clang 21 and GCC 16 (binaries, `-std=c++26`), which agree with the reading: `C c0; A a; C c1;` with `A::~A` declaring
  `static B b;` prints `cabc` (`term-block-static-first-pass.cpp`); a chain (`term-block-static-chain.cpp`, 1abe0); a
  constant-initialized one first passed then (`term-block-static-constant-initialized.cpp`); one of reference type extending a
  temporary, with `r`'s temporary created in `c1`'s initialization (`static-local-ref-order.cpp`, c3s3a7s7c0); second passes,
  by the same destructor and by a later one before its destruction (`term-block-static-second-pass.cpp`); std::terminate from
  its initialization (`terminate-term-block-static-init-throws.cpp`); a pass after its destruction
  (`ub-term-block-static-after-destruction.cpp`, both binaries print `abc`). Block variables of reference type, where both agree
  with the draft: a reference to a static object constant-initialized, read through a jump past its declaration in an earlier
  dynamic initialization (`static-local-ref-constant-switch.cpp`), usable in a static_assert-declaration, an enumerator and a case
  label (`static-local-ref-usable.cpp`), never constructed (`static-local-ref-never.cpp`), a constant-initialized temporary
  destroyed as if dynamically initialized (`static-local-ref-constant-temporary.cpp`), a retried initialization
  (`static-local-ref-retry.cpp`), a member of a class temporary, an aggregate with a reference member and a static_cast
  (`static-local-ref-member.cpp`), constexpr ones and constexpr functions passing through usable ones
  (`constexpr-block-reference.cpp`, `constexpr-fn-block-reference.cpp`, `ill-constexpr-fn-block-reference-not-usable.cpp`,
  `ill-constexpr-block-reference-automatic.cpp`); S37's discriminator counts it as Clang does
  (`later-typeid-local-static-reference-same-name.cpp`: Clang `Z1fvE1A_0`, GCC `Z1fvE1A`, the stop). Deviations (catalogue):
  `block-static-extended-temporary-unwind` (Clang and GCC do not destroy the temporary a reference member binds when a block
  variable's initialization exits via an exception, for a block reference's temporary and for the variable's own reference member;
  they do for automatic variables, and their binaries destroy it at termination: `SxSms1s1` where the draft gives `Ss1xSms1`),
  `constexpr-block-reference-temporary-constant-destruction` (Clang rejects the reference as at namespace scope, GCC because its
  constant initialization would call `__cxa_atexit`), probes 5 to 7 of `static-constant-destruction-termination-order` (a block
  reference's temporary, a block variable with constant destruction first initialized during termination, and the block
  variable constructed by the real destruction of an object found to have constant destruction: both binaries follow /4).
  Bugs of earlier steps found and fixed, in the reference (the C++ tool had them right): a jump past the declaration of a block
  variable with static storage duration with an initializer (`static int i = 4;` before a case label) was called ill-formed
  ("the jump to this label bypasses an initialization"; [stmt.dcl]/2 is about automatic variables only; `TStmt.nonVacuous`,
  since the first commit); and after a function body the temporaries its block variables with static storage duration extend
  were forgotten by constant evaluation (`Env.keepStatics` kept the variables only), so `constexpr int f() { static constexpr P
  p{4}; return p.m; } static_assert(f() == 4);` for `struct P { const int& m; };` stopped (since S52).
- **[I]** (S40) `constexpr` or `inline` on an anonymous union stops ("'constexpr' or 'inline' on an anonymous
  union is not in the reference yet"): [class.union.anon]/1 defines the form without decl-specifiers, /2 allows
  `static`, and [dcl.constexpr]/1 allows `constexpr` only on the definition of a variable; Clang 21 rejects
  `constexpr union { int a; };` and `static inline union { ... };`, GCC 16 accepts both.
- **[D]** (S40) `typedef` after other leading decl-specifiers, among keywords of `staticScan`, class-keys and
  `enum` of an elaborated-type-specifier, identifiers and `::` (`const typedef int CI;`, `int typedef I;`, `S
  const typedef CS;`), is moved first (`Parse.typedefFirst`, C++ `typedefFirst`; [dcl.spec.general]/1), so the
  declaration is the typedef declaration with `typedef` first at namespace, block and class scope, with
  `aliasType`'s const and every check of S38 and S39; `typedefFirst_none` proves the tokens of a declaration
  without `typedef` unchanged (`typedef-after-specifier.cpp`, `typedef-after-const.cpp`, before S40
  `later-typedef-after-const.cpp`).

Bit-fields (`conditional` and `memberDeclarators` in `formal/Cxx/Syntax/Parser.lean`; the widths in
`elabItems`, `bitPromote` and `R.bit` in `formal/Cxx/Sema/Elab.lean`; `fieldStep`, `bitsStep` and
`Layouts.cellBits` and `bitValue` in `formal/Cxx/Sema/Types.lean`; `location` in
`formal/Cxx/Eval/Machine.lean`):

- **[D]** A bit-field ([class.bit]/1) is a non-static data member of integral or enumeration type
  declared `T name : width`, its width the longest constant-expression after `:`
  ([class.mem.general]/14), so `int x : 8 = 42` has a default member initializer. The width is
  an integral constant expression, not negative, and zero only for an unnamed bit-field, which
  is not a member, has no cv-qualified type and cannot be initialized (/2): aggregate and
  designated initialization, the implicit copies and the layout's members skip it.
- **[D]** The bit-field property travels with glvalues ([expr.ref]/8, [expr.assign]/1,
  [expr.pre.incr]/1, [expr.comma]/1, [expr.cond]/5): `&` is not applied to a bit-field
  ([expr.unary.op]/3) and there is no pointer to a bit-field member; `sizeof` is not applied to a
  glvalue that is one ([expr.sizeof]/1); a reference does not bind to one directly, so one to
  non-const cannot bind and one to const binds to a temporary holding its value
  ([dcl.init.ref]/5.1, /5.3.1, [class.bit]/3).
- **[D]** The value read from a bit-field is a converted bit-field ([conv.prom]/1), which promotes
  to `int` if `int` can represent every value of its width, else to `unsigned int` if that can
  (/5), whatever its declared type; one of enumeration type promotes as its type (/4, note). The
  old value in a compound assignment or an increment is one ([expr.assign]/6), so
  `s.u31 *= 2` for `unsigned u31 : 31` computes in `int` and can overflow. A list-initialization
  from a bit-field narrower than its type is not narrowing where the target holds every value
  of that width ([dcl.init.list]/7.4).
- **[D]** [intro.memory]/3: a maximal run of adjacent bit-fields of nonzero width is one memory
  location, so unsequenced stores to two of them are undefined ([intro.execution]/10); a
  bit-field of a member object, another member, or a zero-width bit-field ends the run. The
  machine keys its records of reads and writes by memory location. A bit-field has no address,
  so it is not pointer-interconvertible with its class object ([basic.compound]/7).
- **[I]** Implementation-defined ([expr.assign]/4, [dcl.init.general]/15.9; before S49 cited by an
  older draft's /7 and /16): a value stored in a bit-field that cannot represent it is reduced
  modulo `2^width` into the range of an integer type of that width with the signedness of the
  bit-field's type (for an enumeration, of its underlying type), as Clang and GCC do, also in their
  constant evaluators (probed in S49). `bitValue` in `formal/Cxx/Sema/Types.lean` (C++
  `Layouts::bitValue`): the machine applies it to every store into a cell that is a bit-field, so
  the result of an assignment reads back the stored value, and since S49 constant evaluation to
  every write it keeps (`bitVals`, MODEL 9.2), so the value is no longer the machine's alone. It
  keeps every value [class.bit]/4 requires to compare equal (`Formal/BitConst.lean`). S82: at the
  smaller of the width and the width of the bit-field's type, the extra bits of a wider one being
  padding bits (`Formal/BitConst.lean`'s `bitValue_min`, `Formal/WideBits.lean`'s
  `bitValue_wide_unsigned`, `bitValue_wide_signed`).
- **[I]** Target policy for allocation and alignment of bit-fields ([class.bit]/1,
  implementation-defined), the Itanium C++ ABI with the psABIs of x86-64 Linux and arm64 Darwin,
  which agree on every case the tests use (checked with Clang for both targets and GCC on
  x86-64): a bit-field of width `w` and type `T` starts at the next bit, or at the next boundary
  of the alignment of `T` if it would otherwise cross one; a named one gives the class at least
  the alignment of `T`, an unnamed one does not; an unnamed one of width zero moves the next field
  to the next such boundary without changing the class's alignment; a member that is not a
  bit-field starts at the next byte aligned for it.
- **[I]** [expr.cond]/5 makes a conditional whose operands are lvalues of the same type a bit-field
  if either is one, but [conv.prom]/5 then needs "all the values of the bit-field" of two
  operands that may differ in width: the reference takes the larger width, an operand that is
  not a bit-field counting with the width of its type. Clang and GCC do not promote such a value
  by width at all (catalogue entry conditional-bit-field-promotion).
- **[I]** The result of a postfix increment is a prvalue whose value is "obtained by applying the
  lvalue-to-rvalue conversion" to the operand ([expr.post.incr]/1); the reference reads it as
  not being a converted bit-field ([conv.prom]/1), so it promotes as a value of its type, as
  Clang does. GCC promotes it by width (catalogue entry postfix-bit-field-promotion). Candidate
  Core issue: whether such a result is a converted bit-field.
- **[D]** (S82) A bit-field wider than its type ([class.bit]/1: "the extra bits are padding bits") is
  accepted: its value bits are the width of its type (of an enumeration its underlying type's;
  `Layouts.valueWidth`, `fieldTypeBits`), so it holds its type's values; `bitValue` reduces a stored
  value at the smaller of the width and the type's (the value reaching it is already converted to
  the bit-field's type by [expr.assign]/3 or the initialization, so for a wide one it is unchanged),
  for the machine's stores and constant evaluation's `bitVals` alike. A width of 128 or more stops
  (DESIGN.md component 1's policy limit: the ABI's T' would be a 128-bit integer type, which Clang on
  x86-64 Linux does not take and GCC and Clang on arm64 Darwin do).
- **[I]** (S82, docs/UNCLEAR.md's [class.bit]/1, [basic.fundamental]/10 entry) `bool` has no width in the
  draft ([basic.fundamental]/10 gives it the object and value representation of an unsigned integer
  type, its values `true` and `false`); the width of `bool` for [class.bit]/1 is that of its
  underlying type, 8 (`Basic.bits`), so `bool b : 9` has one padding bit and `bool b : 4` none, as the
  ABI's split by `sizeof(bool)*8` and GCC's warning count it.
- **[I]** (S82, docs/UNCLEAR.md's [conv.prom]/5 entry) "all the values of the bit-field" of a bit-field
  wider than its type are its type's values (its extra bits are padding bits): `bitPromote` counts the
  smaller of the width and the type's, so `unsigned short us : 20` promotes to `int` and `unsigned u :
  40` to `unsigned int`, as Clang and GCC do; narrowing ([dcl.init.list]/7.4.1) asks for a width less
  than the type's and so never exempts a wide one.

Unions (`unionLayout` and `Layouts.cellVariant` in `formal/Cxx/Sema/Types.lean`; `unionChain` and the
union cases of the initializers in `formal/Cxx/Sema/Elab.lean`; `checkActive`, `setActive` and
`zeroList` in `formal/Cxx/Eval/Machine.lean`):

- **[D]** A union is a class defined with the class-key `union` ([class.union.general]/1), its
  members public by default ([class.access.general]/3); an elaborated-type-specifier names it with
  `union` and another class with `struct` or `class` ([dcl.type.elab]/7). It has no member of
  reference type (/4), and at most one of its members has a default member initializer
  ([class.union.anon]/4). Each member is allocated as the sole member of a class, all at offset 0
  (/3), so they are pointer-interconvertible with the union and with each other
  ([basic.compound]/4) and compare equal; no relational order holds between them
  ([expr.rel]/4).
- **[D]** At most one member is active, the one whose lifetime has begun and not ended (/2).
  Initialization begins a member's lifetime: aggregate initialization of the first member, or of
  the one designated (at most one explicitly initialized element, [dcl.init.aggr]/21), and with an
  empty list that of the member with a default member initializer, else the first copy-initialized
  from `{}` (/6); default-initialization only that of the member with a default member
  initializer ([class.base.init]/9); zero-initialization that of the first member
  ([dcl.init.general]/5); a mem-initializer that of its member. A const union is
  const-default-constructible only if exactly one member has a default member initializer
  ([dcl.init.general]/7).
- **[D]** [class.union.general]/5: a built-in or trivial assignment `E1 = E2` creates, after the value
  computation of both operands, each union member in `S(E1)` that is not active: member accesses and
  subscripts of arrays down to a member of a non-class type, of a class with a trivial default
  constructor that is not deleted, or an array of such; the member active before ends its lifetime.
  A compound assignment does not. Any other access to a member that is not active is to an object
  outside its lifetime and undefined ([basic.life]/8). The record of the active member counts as part
  of the union's memory, so two unsequenced assignments that create members of one union are
  undefined ([intro.execution]/10).
- **[D]** The variant members in a constructor ([class.base.init]; `ctorInitsOf`, `oneUnion`; C++
  `ctorInitsOf`): a mem-initializer may name a variant member (/5), a member of the union whose
  constructor it is or a member of an anonymous union member of the class, which is a direct member
  of the class ([class.mem.general]/3, [class.union.anon]/4), bound by the parser's `Ref` (/2).
  Designating two different members of one union, the class itself if it is a union or one of its
  anonymous union members, is ill-formed (/10, "more than one member of the union is initialized"),
  and the same member twice too (/5). A member not designated (/9): in a union, a variant member, or
  an anonymous union member of it, is initialized from a default member initializer only if no
  variant member of the union is designated, and otherwise not at all, whatever its type (no
  default constructor runs, and a const one is not default-initialized, so [dcl.init.general]/7 does
  not apply); in another class, an anonymous union member is initialized from the default member
  initializer of its member that has one if none of its members is designated, and otherwise not at
  all ("no initialization is performed"). A mem-initializer for a member that has a default member
  initializer wins, and that initializer is not evaluated (/12). The member `j` of the anonymous
  union member `k` that a mem-initializer designates is initialized at the place of `k` in the order
  of declaration (/15), as a direct member would be (/7: direct-initialization from an
  expression-list, list-initialization from a braced-init-list), at the path `[k, j]`, which makes it
  the union's active member ([basic.life]/2), as a designator's path does in aggregate initialization
  ([dcl.init.aggr]/5). Delegating constructors (/6) and the implicitly defined ones are unchanged.
  Bugs fixed in S13, in both implementations: a constructor of a union that initialized two members
  was accepted (and the second's initialization ended the first's lifetime); in a constructor of a
  union, the default member initializer of a member was evaluated though another member was
  designated, a variant member of class type without one was default-initialized (its default
  constructor ran), and a const variant member without one was called uninitialized.
  `Formal/MemPtr.lean` proves that designations the /10 check accepts name at most one member of each
  anonymous union member, and in a union at most one member.
- **[D]** The implicit default constructor of a union is not deleted by const or class-typed members
  ([class.default.ctor]/2); the implicit copy constructor and assignment copy the object
  representation, so the active member of the source is that of the copy ([class.copy.ctor]/16,
  [class.copy.assign]/13).
- **[I]** The machine keeps, in a union object's first cell, which member is active, and gives each
  member cells of its own: the storage is not shared. Nothing in the subset can observe the
  difference, since an access to a member that is not active is undefined. A read of the common
  initial sequence of two standard-layout struct members through the one that is not active, which
  [class.mem.general]/30 allows, is not modelled: the machine stops at a limit there rather than
  report undefined behavior.
- **[D]** [dcl.pre]/6, [class.mem.general]/4: a declaration of an unnamed class without declarators,
  other than an anonymous union, and `enum { };` declare nothing and are ill-formed; Clang and GCC
  accept both (catalogue entries anonymous-struct-member and enum-declares-nothing; at namespace and
  block scope they reject the class).
- **[D]** An anonymous union ([class.union.anon]/1) in a class is an unnamed member of its unnamed
  type, and in a block an unnamed variable, keyed by its union (section 3); it has only public non-static data members, no nested
  types and no functions, and its members' names are bound in the enclosing scope, so they are named
  as members (`s.a`, unqualified in member functions, with the access of the anonymous union's
  member-declaration) or as variables, and count for [class.mem.general]/8 and
  [basic.scope.scope]/6. It is an element of aggregate initialization, and a designator naming one
  of its members makes it the explicitly initialized element, initialized by `{D}`
  ([dcl.init.aggr]/5). Since S13 a mem-initializer may name one of its members, a variant member of
  the class (above), and `&C::m` forms a pointer to one of its members, of type `T C::*` ([expr.unary.op]/3,
  [class.mem.general]/3), whose value selects the path `[k, j]` (section on pointers to data members),
  in a complete class and in the class's own definition alike, with the anonymous union member's
  access and the checks for a bit-field ([class.bit]/3) and a reference member ([dcl.mptr]/4).
  `E1.*E2` then designates that member of the union: reading it while another member is active is
  undefined ([basic.life]/8), as for `E1.m`; and [class.union.general]/5 makes `E1.*E2 = v` create no
  union member, its set S(E) being empty for a form other than `A.B` and `A[B]`, so storing to a
  member that is not active is undefined too, unlike `E1.m = v` (`ub-memptr-anonymous-union-assign.cpp`,
  `ub-memptr-union-assign.cpp`). Since S36 also at namespace scope, `static` in a namespace with external
  linkage (/2), and declared `static` in a block, both with static storage duration (section 14, S36).
- **[D]** (S60) Union members of class types whose copy constructor, copy assignment operator or destructor is not trivial, or
  whose destructor is deleted or not public (before S60 not accepted yet, S13's [I]; anonymous unions at namespace scope were
  until S36). The special members of a union-like class are decided by the draft's variant-member rules (`elabClass`; C++
  the same): a defaulted copy constructor is deleted if a variant member's selected copy constructor is not trivial
  ([class.copy.ctor]/10, `Env.variantCopyNontrivial`) or any potentially constructed subobject's destructor, a variant member's
  included, is deleted or inaccessible (/10's second bullet); a defaulted copy or move assignment operator if a variant member's
  selected operator is not trivial ([class.copy.assign]/7; a deleted defaulted move one is ignored by overload resolution, as
  before); a defaulted default constructor only for a non-variant subobject (in a union, its anonymous union members) or for a
  subobject with a default member initializer whose destructor is deleted or inaccessible ([class.default.ctor]/2's last
  bullet); a defaulted destructor of a class that is not a union only for a non-variant potentially constructed subobject, its
  anonymous union members included ([class.dtor]/7's first bullet), of a union by /7's second union rule
  (`Env.unionDtorDeleted`: a variant member with a default member initializer of a class type whose destructor is not trivial,
  also through an anonymous union member) and not by its first (the policy below). Triviality: a union's destructor is trivial
  unless user-provided ([class.dtor]/8: "either X is a union or", `Env.membersTrivialDtor`), so is an anonymous union's, and
  so a class's whose class-type non-variant members are anonymous unions and classes with trivial destructors; a union's default
  constructor is trivial whatever its members' (/3's union clause, an anonymous union member counted for its members' default
  member initializers); a union's copy constructor and assignment are trivial when not deleted (/12, /9). A user-provided
  destructor of a union destroys no member, and one of a class no anonymous union member ([class.dtor]/13), so only
  [class.dtor]/14's check of the subobjects it destroys applies (`destroyedUnusable`). [I] (S60, candidate Core issue;
  docs/UNCLEAR.md) [class.base.init]/14 makes a non-delegating constructor potentially invoke the destructor of "each
  potentially constructed subobject", every variant member by the letter; read as only those the initialization knows to be
  initialized ([except.ctor]/3 and its note: the member a mem-initializer nominates, else the one with a default member
  initializer, `Env.knownVariants`), never an anonymous union member, which keeps [class.default.ctor]/2's last bullet meaningful
  (by the letter the implicit definition of a non-deleted default constructor of `union U { D d; int i; }` with a deleted `~D`
  would be ill-formed); Clang and GCC agree. [I] (S60, candidate Core issue; docs/UNCLEAR.md) [except.ctor]/3 in aggregate
  initialization: the variant member an anonymous union element's initialization initializes is known to be initialized,
  designated or not (`Env.anonDone`: "its initialization is specified in [dcl.init.aggr]"), the anonymous union member itself
  not; the members of a named union element are not, the element being the subobject known to be initialized (its destructor
  trivial). `Env.literal` was right as it was ([basic.types.general]/9 asks of a union a constexpr destructor and an aggregate's
  literal variant member or a constexpr constructor), and so were `Consts.userDtors`, `cxDtors`, `termCandidates` and the plans
  of destruction, which read the triviality and the members destroyed. Bugs found and fixed (both tools; observable only by
  programs Clang and GCC reject, catalogue `union-variant-member-default-constructor`, probes 3 to 5): the default constructor of
  a union with a member of a class with a non-trivial default constructor, and so of a class with such a union as a member or an
  anonymous union member, was called non-trivial, so an assignment through a member of such a class type created no member
  (`v.c.u.i = 2` undefined) and a jump past such a class's default-initialization was called ill-formed, since S13 and S36
  (P3074R7's /3). Probes of Clang 21.1.8 and GCC 16.2.0 (`-std=c++26`): both keep the rules before P3074R7 (a union's default
  constructor deleted by a variant member with a non-trivial default constructor or a deleted destructor, its destructor deleted
  by a variant member with a non-trivial destructor, and the same for a class's anonymous union member), so the union-like
  classes S60 makes well-formed run in `tests/run` only with user-provided constructors and destructors (catalogue
  `union-variant-member-default-constructor`, `union-variant-member-destructor`, `union-variant-member-deleted-destructor`); they
  agree with the draft on the deleted copy and assignment, on [class.base.init]/14 as kijun reads it, on [except.ctor]/3 for
  constructors and on the polymorphic members at run time and in constant evaluation, but GCC accepts member calls through an
  inactive member in constant expressions (`constexpr-call-inactive-union-member`).
- **[D]** (S61) A variant member's lifetime also ends by an explicit destructor call ([class.union.general]/6's example's
  `u.m.~M()`; the destructor section's S61 [D], MODEL 9.1): the union is then without an active member, and an assignment makes a
  member active by /5 (a member of a class type with a non-trivial default constructor not: placement new-expressions, /6's
  other half, in since S62, `placement-new-union-member.cpp`, `placement-new-union-example.cpp`); a pseudo-destructor call does
  the same for a member of scalar type. Clang 21 and GCC 16 agree on every run test (`dtor-call-*`, `pseudo-dtor-*`), each with the
  variant members of unions with user-provided constructors and destructors, since they keep the rules before P3074R7.

Inheritance (S15 for several base classes, S16 for virtual base classes; `baseSpecifier` and
`baseClause` in `formal/Cxx/Syntax/Parser.lean`; `LSet`, `LSet.merge`, `lookupSet`, `searchClass`
and the `define` event's bases in `formal/Cxx/Sema/Lookup.lean`; `Sub` and the rest of
`formal/Cxx/Sema/Access.lean`; `lookupMember`, `basePath`, `toBase`, `memberAccess`, `initDesigList`,
`ctorInitsOf`, `dmiInits`, `withDynamic` and the base class subobjects in `elabClass`,
`formal/Cxx/Sema/Elab.lean`; `classLayout`, `nvPart`, `vbaseAlloc`, `baseStep` and `canon` in
`formal/Cxx/Sema/Types.lean`; `stepTo`, `checkVirtual`, `ctorInto` and the modes of `call` and
`destroyObj` in `formal/Cxx/Eval/Machine.lean`):

- **[D]** A base-clause ([class.derived.general]/1) is a base-specifier-list; each base-specifier
  may contain `virtual`, before or after the access-specifier and at most once (`virtual public X`,
  `public virtual X`; `virtual public virtual X` is ill-formed), and specifies a virtual base class if
  it does ([class.mi]/4); each has its own access,
  private by default after `class` and public after `struct` ([class.access.base]/2), and its
  class-or-decltype is found by a type-only lookup outside the class scope, which begins after the
  base-clause ([basic.scope.class]/1), and denotes a complete class (/2), not the class being
  defined, not a union and not one marked `final` ([class.pre]/6); a union has no base class
  ([class.union.general]/4). A class is not a direct base class twice, decided by the class, so also
  `struct Y : X, T` with `typedef X T` ([class.mi]/3); one that is both a direct and an indirect base
  class is well-formed (its note). `final` is accepted on any class. The `define` event records the
  ordered list of bases with their accesses and the indices of the virtual ones (`bases`,
  `baseAccess`, `virtualBases`; DESIGN.md "Storage"), and since
  it is committed at the `{`, every point in the class scope has all of them: [class.member.lookup]/4's
  note (an incomplete class considers only the base-specifiers before the point) holds by
  construction.
- **[D]** The base class subobjects are the first subobjects of an object of the derived class, in
  the order of the base-specifiers, indices 0 to n-1 of the paths of its subobjects
  ([class.derived.general]/2), followed by the members; each occurrence of a class in the lattice of
  bases is a distinct subobject ([class.mi]/4), reached by a path of base-specifier indices
  (`Access.View.paths`, which are also its subobject path). So they are the first elements of an
  aggregate ([dcl.init.aggr]/2), initialized first and destroyed last by the implicit special member
  functions and destructors ([class.base.init]/15, [class.dtor]/13), copied and assigned first, in
  order ([class.copy.ctor]/15, [class.copy.assign]/12), and count as subobjects for their deletion.
  They are not members: pointers into two of them, or into one and into a member of the derived
  class, are not ordered ([expr.rel]/4), and the machine stops at `unspecified` there. A
  standard-layout class object is pointer-interconvertible with each of its base class subobjects
  and its first non-static data member ([basic.compound]/7).
- **[I]** Subobjects with virtual base classes ([class.mi]/4, /6, /7). A most derived object has, for
  each distinct occurrence of a non-virtual base class in its lattice, a subobject, and for each distinct
  virtual base class one subobject, shared by every subobject that has it as a virtual base class.
  Lookup sets and the access rules identify a subobject of class `C` by `Access.Sub`: the virtual base
  class whose subobject it is or is in (the class reached by the last virtual base-specifier of any path
  of base-specifiers to it), if any, and the path of non-virtual base-specifiers from there or from `C`
  (`View.subOf`); so a declaration of a virtual base class reached by several paths is in one subobject,
  and without virtual base classes `Sub` is the path of base-specifiers of S15 (proved,
  `subOf_nonvirtual`, `under_nonvirtual`, `isBaseSub_nonvirtual`). One subobject is a base class
  subobject of another if it extends the other's path in the same virtual base class or in none, or is
  in a virtual base class of the other's class (`View.isBaseSub`). The typed tree and the machine use
  paths of member indices as before: the direct bases, virtual ones included, are members 0 to n-1 and
  the non-static data members follow (paths of members, designators, pointers to members `[k]`,
  `[k, j]` and `cellIndex` keep their meaning), but the member of a virtual base-specifier is only a
  place: an object of the class that is a base class subobject has its non-virtual part only (the
  Itanium nvsize), and a most derived object has its virtual base class subobjects after its members,
  at indices `members.length + j` in the order of `ClassLayout.vbases`. A step through the place of a
  virtual base class, or through such an index from a base class subobject, goes to that virtual base
  class subobject of the most derived object containing it: a member subobject and an array element
  are most derived objects, a base class subobject is part of its derived class's ([intro.object]/6;
  `Layouts.canon`). Every location the machine holds has a canonical path, so the shared subobject
  reached through two paths is one object and pointers to it compare equal ([expr.eq]/3). `ClassLayout`
  gives both shapes: `cells`, `bits`, `empties`, `size`, `align` of a most derived object, and the
  non-virtual part (`nvCells`, `nvBits`, `nvEmpties`, `dsize`, `nvAlign`) that a base class subobject
  has; `typeAt`, `cellIndex` and `offsetOf` read a virtual base class index after the members, and
  count a base class member by its non-virtual cells. Classes without virtual base classes have
  identical shapes and unchanged layouts (the snapshot of S16).
- **[D]** [class.prop]/2 with base classes: standard-layout needs standard-layout bases, at most one
  base class subobject of any given type, the non-static data members and bit-fields of the class and
  its base classes declared in one class, and no base class whose type is in the set M of the class
  (the types that can be at offset 0 other than base classes).
- **[I]** Target policy, the Itanium C++ ABI 2.4 as on arm64 Darwin and x86-64 Linux (the order of
  base class subobjects is unspecified, [class.derived.general]/5; when a subobject has zero size is
  implementation-defined, [intro.object]/10): a dynamic class's primary base (its first dynamic
  base) goes first, at offset 0; then the other bases in declaration order (`baseStep`). An empty
  base class (no non-static data member, no unnamed bit-field of nonzero width, no base that is not
  empty) goes at offset 0 unless an empty class subobject of the same type is already there, and
  otherwise like one that is not empty; that goes at the data size so far, aligned for it, moved on by
  its alignment while one of its empty class subobjects would be at the address of another of the
  same class ([intro.object]/10: two subobjects of one type do not share an address), and extends the
  data size to its end, its non-virtual size (`dsize`: its size if it is POD for the purpose of
  layout, otherwise its size before the rounding to its alignment), so the next base or member can
  take the tail padding of a base that is not POD. The members follow from the data size, a member
  whose empty class subobjects would be at the address of another subobject of the same class moving
  on by its alignment. The size covers the base class subobjects'. A class is POD for the purpose of
  layout unless it is dynamic (polymorphic), has a base class, a user-provided constructor, copy
  assignment operator or destructor, a default member initializer, a member of reference type or of a
  class type (or array) that is not POD, or non-static data members of different access. On x86-64
  Linux, Clang and GCC also count a class whose non-static data members are all private or all
  protected as not POD; arm64 Darwin does not; the tests avoid such a base with tail padding. Checked
  with Clang for both targets and GCC on x86-64 (`base-layout.cpp`, `mb-layout.cpp`). The layout of
  every class with at most one base is what it was before S15.
- **[I]** Layout with virtual base classes (target policy, the Itanium C++ ABI 2.4, as Clang and GCC on
  x86-64 Linux and arm64 Darwin; `nvPart`, `vbaseAlloc`): a class with a virtual base class is dynamic, so
  it has a virtual table pointer at offset 0 unless it has a primary base, the first dynamic non-virtual
  base; without one, a nearly empty virtual base class (dynamic, with no data but its pointer; in the
  subset a dynamic class of non-virtual size 8) can be its primary base, the first in inheritance graph
  order that is not the primary base of another of its base classes, else the first (I-2b), which shares
  the pointer at offset 0. The non-virtual part is laid out as before, each base class subobject by its
  non-virtual size and alignment, giving nvsize and nvalign. Then a most derived object's virtual base
  class subobjects, in inheritance graph order (preorder, each once, `ClassLayout.vbases`): one that is
  the primary base of a subobject before it in that order is at that subobject's address (III, an
  indirect primary base); the others as non-empty or empty non-virtual bases, at the data size aligned
  for their non-virtual alignment, an empty one at offset 0 unless a subobject of its type is there
  ([intro.object]/10). The size is the most derived object's ([expr.sizeof]/2), which differs from the
  base class subobject's ([basic.align]/2). In the machine every dynamic subobject without a non-virtual
  primary base has a record of its own, a primary virtual base class too, at the same address as the
  class sharing its pointer: the two records are set by the same steps (below), so they never differ in
  what a call could observe. Probed for `sizeof` and subobject addresses: a diamond, a virtual and a
  non-virtual `V` in one object, empty and nearly empty virtual bases, tail padding before the virtual
  bases, an indirect primary base, a class with only virtual bases (`vb-layout.cpp`), and with polymorphic
  virtual bases (S17, `vb-virt-layout.cpp`): a nearly empty one as the primary base of a class without a
  dynamic non-virtual base and at the address of the first subobject whose primary base it is, one that
  is not nearly empty with its own pointer after the non-virtual part, a class whose only dynamic part is
  a virtual base class, one polymorphic only by a virtual destructor. The layouts of S16 did not change:
  `classLayout` already took polymorphic classes as dynamic.
- **[D]** Member name lookup ([class.member.lookup]/2 to /6, `lookupSet`): the lookup set `S(N,C)` is a
  declaration set and a set of subobjects of `C`, each a `Sub` (above). If the search in the scope of `C`
  (its own members of the name, then its injected-class-name) finds declarations, they are the
  declaration set with `C` itself as the subobject (/3), so a declaration of the derived class hides
  every base class's of that name, a data member hiding a member function and a member function
  another of a different type. Otherwise the lookup sets of the direct base class subobjects are
  merged in the order of the base-specifiers (/4) by /5 (`LSet.merge`): an empty set changes nothing,
  a set whose subobjects are all base class subobjects of the other's is dropped (with non-virtual
  bases this never happens between two non-empty sets, the subobjects of different direct bases being
  distinct; with virtual bases it is the dominance of /9: `B::f` hides `V::f` reached through `C`, the
  `V` subobject being a base class subobject of `B`'s, and in the /6 example `S(x,D)`, invalid, is
  dropped for `S(x,E)`), different declaration sets give an invalid one, and equal ones are shared with
  the union of the subobjects, a subobject of both once, so a non-static member of a virtual base class
  reached through two direct bases is in one subobject (/8: `pd->v`; merging a set with itself changes
  nothing, `merge_self`). Declaration sets are compared with type declarations, injected-class-names
  included, replaced by the types they designate (/2), and the others as sets of events
  (`Found.sameDecls`), so a static member, an enumerator, a nested type or an injected-class-name found
  through two subobjects of one class is found unambiguously (/8, note), and so are two typedefs of
  one type (GCC calls that ambiguous: catalogue entry lookup-typedef-same-type). An invalid
  declaration set is ill-formed where the result is used (/6): in the parser, for a name in an
  expression, a mem-initializer-id, a type specifier or a nested-name-specifier (`checkAmbiguous`),
  and in semantic analysis for member access, `C::m`, `&C::m` and designators (`Env.memberLookup`);
  the complete-class check of /6 (MODEL 14 [I] above) compares invalid sets too. A non-static member
  found through two subobjects is unambiguous as a name, but its use is ill-formed by [expr.ref]/9
  (below). The search is a recorded query like before: it reads the records of the classes and their
  members (`readBases`, `readOwnSet`), and `Formal/Lookup.lean` (`classify_reuse`) and
  `Formal/Binding.lean` (`lookupSet_starts`: the merged declaration set starts with the declaration a
  search found) are proved of it. The names of the base classes are in scope after the class's own
  wherever the class scope is: member function bodies, default member initializers, bit-field widths,
  static member initializers, nested classes and the parts of out-of-class definitions after the
  declarator-id. `B::m`, `D::B::m` (the injected-class-name of a base class is a member,
  [class.pre]/2) and `E.B::m` name members of base classes; the class of the nested-name-specifier is
  the designating class, which the object's class must be or be derived from. `&D::m` for a member `m`
  of a base class `B` has type `T B::*` ([expr.unary.op]/3), and `E1.*E2` accepts an object of a class
  of which the member pointer's class is an unambiguous and accessible base ([expr.mptr.oper]/2, /3).
- **[D]** Access ([class.access.base], [class.paths], `formal/Cxx/Sema/Access.lean`, over the graph
  of direct bases each class's `define` event gives): a member as a member of a derived class has the
  access its base-specifier gives (/1), a private member of the base none, and a declaration reached
  by several paths the access of the path that gives most access ([class.paths]/1; `memberAs` takes
  the greatest over the base-specifiers, so a static member or member type of `L` is public in
  `D : A, B` with `A : private L` and `B : public L`, `mb-access-paths.cpp`). With non-virtual bases a
  non-static member reached by two paths is in two subobjects, whose use is ill-formed anyway
  ([expr.ref]/9), so the paths decide only for static members, member types and enumerators; a
  non-static member of a virtual base class reached by several paths is in one subobject, and its access
  is that of the most accessible path (the [class.paths]/1 example: `W::f` through `A : public virtual
  W` though `B : private virtual W`, `vb-paths-access.cpp`). A virtual base class reached by several
  paths is not ambiguous (`View.subs`, `View.ambiguous`; [conv.ptr]/3). A member
  is accessible as designated in a class `N` by /5 (its last condition over every base class of `N`
  derived from the member's class), a base class by /4 (its class `S` any base class of `N` derived
  from the base); `R` occurs in a direct member of the classes in `env.access` (the class of the
  member function and those enclosing it). A non-static member named by member access also needs the
  object expression to convert to a pointer to the designating class (/6, which also needs the
  designating class to be an unambiguous base, [conv.ptr]/3), and a protected one an object of a class through which
  access is granted, or for a pointer to member a nested-name-specifier naming one
  ([class.protected]/1). The designating class is the class searched: the object's class, the
  class of a nested-name-specifier, or for an unqualified name the class in whose scope it was found.
- **[D]** The parser checks the access of member types. Lookup finds a member type whatever its access,
  and naming one that is not accessible is ill-formed ([class.access.general]/4). A search in the
  scope of a class `D` that finds a member type of a base class judges its access with `R` in a
  direct member of `D` and of the classes of which its class-head is in a direct member
  ([class.access.base]/5, [class.access.nest]/1). So `struct C : B { A* p; };` with `B` derived
  privately from `A` is ill-formed, and so is `struct A* p` there: the injected-class-name of `A`
  hides the class `A` of the namespace ([class.access.spec]/4, example; GCC accepts the
  elaborated form, catalogue entry elaborated-inaccessible-injected). Qualified names of member
  types are checked by the same rules. Before S2 an inaccessible inherited member type was entered
  as a name that is not a type, so `return T;` used a variable `T` of the namespace, and a
  type-only lookup went on past it to an outer class; both were accepted.
- **[I]** Member types found through several subobjects with one declaration set ([class.member.lookup]/5:
  two typedefs designating one type, or one declaration reached through two subobjects) are
  inaccessible only if they are inaccessible through each; the draft judges the access of a name
  ([class.access.general]/4) and [class.paths]/1 speaks of one declaration, so for two declarations
  of one type this reads [class.paths]/1 as covering them.
- **[I]** The first name of the nested-name-specifier of `E.C::m` is looked up as it would be outside
  the member access; [basic.lookup.qual.general]/2, /3 look it up in the class of the object
  expression first. The two differ only where that class's name is hidden or not visible there.
- **[D]** Aggregates ([dcl.init.aggr]/1, /2): a class with a private or protected base class is not
  one; the base class subobjects are the first elements, in order, their braces may be elided (/15),
  and an expression of a base class's type appertains to it. A base class without elements (an empty
  one) takes the next clause.
- **[D]** Designated initialization with base classes ([dcl.init.aggr]/4, /5, [dcl.init.list]/3.1):
  the initializer-clauses before the designated ones appertain to the base class subobjects in order,
  each to the base class itself, not by brace elision for one of its elements (the draft's "shall
  appertain to a (direct) base class subobject", read strictly), at most one per base; a designator
  names a non-static data member of the class, or of a base class, by a lookup set with one
  declaration and one subobject, whose class is an aggregate base (an invalid set, or a member of two
  subobjects, is ill-formed), and its associated element is the class's member or the direct base
  class subobject on the path to that subobject, which is then copy-initialized from the
  designated-initializer-list of the designators associated with it, in order; the associated elements
  are in non-decreasing element order (so the base classes' designators come first, in the order of
  the bases); a base class subobject is not initialized both ways; without either it is initialized
  from its default member initializers or `{}` (/6). Clang and GCC lack the designators
  of base members (catalogue entry designator-base-member) and GCC the clauses for bases
  (designator-base-clause, which Clang accepts as its C99 extension with the same meaning here).
- **[D]** Construction ([class.base.init]): a mem-initializer-id is looked up in the scope of the
  class, then the enclosing scope, not among the parameters (/2), so `D(int B) : B(B)` names the
  base class `B` (Clang and GCC find the parameter, catalogue entry
  mem-initializer-parameter-scope); one that names a type names the
  class itself (delegating, /6) or a direct base class, by its name, a typedef-name or a
  qualified name (/3); naming an indirect base class, another class or a member of a base class is
  ill-formed (/2), and so is naming a base class twice (/5), by any names. A class that is both a
  direct and an indirect base class is named as the direct base, "a direct or virtual base"
  (/2, `mb-meminit.cpp`); one that is only an indirect base is not, unless it is a virtual base class,
  which may be named directly or not (/2, `vb-meminit-indirect.cpp`); one that is a direct non-virtual
  base class and an indirect virtual base class is ill-formed (/4, its example). The base class
  subobjects are initialized first, in the order of the base-specifiers whatever the order of the
  mem-initializers ([class.base.init]/15), each by its mem-initializer as a direct-initialization (/7),
  else default-initialized (/9); the members follow in declaration order, then the body, and destruction
  is in the reverse order ([class.dtor]/13).
- **[D]** Construction by the most derived class ([class.base.init]/7, /15, [class.dtor]/13): the
  virtual base class subobjects are initialized first, only by the constructor of the most derived
  object, each by the mem-initializer that names it, else default-initialized, as a base class subobject;
  a mem-initializer for a virtual base class in a constructor run for a base class subobject is ignored
  and its expressions not evaluated (`vb-meminit-ignored.cpp`); then the direct non-virtual bases and
  the members. The most derived object's destructor destroys the virtual base class subobjects last, in
  the reverse order of their construction. An abstract class is never a most derived class, so it never
  initializes its virtual base classes (/9, note; [special]/7; S17): its constructors may omit their
  mem-initializers, those it has are checked (Clang does; GCC does not, catalogue entry
  abstract-virtual-base-mem-initializer) and ignored, and its implicitly defined copy constructor copies
  none (`vb-virt-abstract-meminit.cpp`).
- **[I]** The order of the virtual base classes ([class.base.init]/15, "the order they appear on a
  depth-first left-to-right traversal of the directed acyclic graph of base classes"): each is listed once
  the traversal has left it, after its own virtual base classes (`ClassInfo.vinit`: for `D : B, virtual
  V1` with `B : virtual V3, virtual V2` and `V2 : virtual V1`, V3, V1, V2), as Clang and GCC initialize
  them (`vb-order-dag.cpp`); a preorder reading would initialize V2 before its own virtual base V1, which
  [class.cdtor]/3 would make undefined to convert to in V2's constructor. A candidate Core issue: the
  draft's "appear" does not say which.
- **[I]** Constructor modes (the Itanium C++ ABI's complete-object and base-object constructors and
  destructors): semantic analysis records the mode in the tree, the machine follows it. A constructor's
  definition has its initializations of the virtual base class subobjects apart (`TFun.vinits`), which the
  machine runs only when the constructor runs for a most derived object; the initialization of a base
  class subobject of a class with a virtual base class is marked `TExpr.asBase`, under which a
  constructor runs as a base class subobject's (without `vinits`) and zero-initialization reaches only
  the non-virtual part ([dcl.init.general]/5); a delegating constructor (`TFun.delegates`) runs its target
  in its own mode. An implicitly defined default constructor performed in place (`dmiInits`) lists the
  virtual base class subobjects only for a most derived object. A plan of destruction lists the base class
  subobjects destroyed as such (`DtorPlan.subParts`) and the virtual base class subobjects
  (`DtorPlan.vparts`), destroyed only for a most derived object.
- **[D]** The implicitly defined special member functions are members of their class, so the
  constructors and assignment operators they call for its subobjects are accessed from the class
  ([class.access.base]/5); aggregate initialization accesses them from where it is
  ([dcl.init.aggr]/1, note). A defaulted default constructor is deleted when the default
  constructor of a subobject of class type, the base class subobject included, is not a usable
  candidate: none, ambiguous, deleted or inaccessible ([class.default.ctor]/2); likewise the copy
  constructor ([class.copy.ctor]/10) and the copy and move assignment operators
  ([class.copy.assign]/7) for the subobject's copy constructor and assignment operator. The subobjects
  of the default and copy constructors and of the destructor are the potentially constructed ones
  ([special]/7), the virtual base classes, direct and indirect, included unless the class is abstract
  (`ill-vb-deleted-default.cpp`: a defaulted default constructor is deleted though an intermediate class
  initializes the virtual base itself; `vb-virt-abstract-deleted.cpp`: an abstract class's defaulted
  default and copy constructors and destructor are not deleted by a virtual base class's); those of the
  assignment operators are the direct base classes and members (/7). A base class subobject initialized
  by its class's implicit default constructor, which does not initialize the virtual base classes there,
  is ill-formed when that constructor is deleted by one of them ([dcl.fct.def.delete]/2;
  `ill-vb-deleted-default-base.cpp`: before S17 both tools accepted `D() : V(4) { }` for `D : A`,
  `A : virtual V` and V without a default constructor, which Clang and GCC reject; our bug). Nothing is
  trivial with a virtual base class ([class.default.ctor]/3, [class.copy.ctor]/12, [class.copy.assign]/9),
  a class with one is not an aggregate ([dcl.init.aggr]/1, also for an indirect one) nor standard-layout
  ([class.prop]/2), and value-initialization zero-initializes the object, its virtual base class
  subobjects included, then runs the implicit default constructor. The implicit copy constructor copies
  the virtual base class subobjects first, once, from the corresponding ones of its parameter
  ([class.copy.ctor]/15).
- **[I]** Policy ([class.copy.assign]/12, unspecified whether a virtual base class subobject is assigned
  more than once; `Policy.vbaseAssign`, `--vbase-assign each|once` of both tools): `each` (the default,
  as Clang and GCC do): each implicitly-defined assignment operator assigns its direct base classes,
  virtual ones included, by their assignment operators, so the subobject is assigned once by each direct
  base class that has it as a virtual base class, and by the class's own virtual base-specifier;
  `once`: the implicitly-defined assignment operator of the class of the object assigned assigns each of
  its virtual base class subobjects once, first, in the order of their initialization
  (`TFun.vbody`), and its base classes', called for base class subobjects (`TExpr.asBase`), do not; a
  user-provided assignment operator does what it says either way. The second rule of /12 (the move of a
  virtual base class assigned by a later direct base's move assignment may see a moved-from value) needs
  nothing: both choices assign as written. `vb-assign-policy.cpp` observes it, under both choices in
  `tests/run/agreement.sh`.
- **[I]** [class.protected]/1 for constructors and assignment operators, whose object expression the
  draft does not name: a constructor call has the object it constructs as its object, and the base
  class subobject that a constructor or an implicitly defined special member function of the
  derived class initializes or assigns has `*this`, of the derived class. So a protected
  constructor or assignment operator of the base class is usable for the base class subobject, and
  a protected constructor does not construct a complete object of the base class in a member of the
  derived class, as Clang and GCC both decide.
- **[I]** (S29) [namespace.udecl]/16: "base-class constructors considered because of a using-declarator are
  accessible if they would be accessible when used to construct an object of the base class; the
  accessibility of the using-declaration is ignored". The object of the base class is read as the base class
  subobject of the `D` object being initialized (it is "an object of the base class"), constructed where `D` is
  initialized: the constructor is designated in its own class ([class.access.base]/5) and, by the [I] above,
  has the `D` object as its object for [class.protected]/1 (`Env.ctorAccessOk`, C++ `ctorAccessOk`), as for the
  base class subobject a constructor of `D` initializes; the object's conversion to its class is not checked
  (/6 concerns class member access operators), so a private base class does not make the inherited public
  constructors inaccessible (`inhctor-access-ignored.cpp`). So a protected `B(int)` initializes a `D` in a
  member of `D` (`inhctor-protected-member.cpp`) and not outside (`ill-inhctor-protected-outside.cpp`), nor in a
  member of a class derived from `D` (`ill-inhctor-protected-further.cpp`), and a private one only in `B`'s
  members and friends (`ill-inhctor-private.cpp`): exactly what Clang and GCC do, so no catalogue entry. Read as a
  complete object of class `B` constructed there, the protected `B(int)` would not initialize a `D` even in `D`'s
  members, contradicting both. A constructor inherited through a chain is accessed as its own class's (`A`'s for
  `C : B : A`). No access check is performed at a using-declarator that names constructors ([namespace.udecl]/14),
  so naming private constructors is well-formed.
- **[D]** Derived-to-base conversions: a pointer to a complete class converts to a pointer to a base
  class, with at least the qualification: the null pointer value to the null pointer value, a
  pointer to an object of the class to its base class subobject ([conv.ptr]/3). A reference to a
  base class binds directly to the base class subobject of a glvalue of a derived class, and a
  reference to const to that of a temporary materialized from a prvalue, which then lives as long as
  the reference ([dcl.init.ref]/4, /5, [class.temporary]/6); [stmt.return]/6 applies to it. An object
  of a base class initialized from one of a derived class is copied from its base class subobject by
  the base's constructors ([dcl.init.general]/16.6.2.1), in copy-, direct- and parenthesized
  initialization, in `T{d}` for an aggregate ([dcl.init.list]/3.2) and for an aggregate element
  (/15). Each needs an unambiguous base class ([conv.ptr]/3, [dcl.init.ref]/5,
  [class.member.lookup]/10), the conversion following the unique path of base-specifiers semantic
  analysis records (`Env.basePath`; `.upcast d path`, `.base d k` for each step), and an accessible
  one ([class.access.base]/4), except a cast in C-style or functional notation ([expr.cast]/4). An
  ambiguous base is diagnosed before an inaccessible one. The composite pointer type of pointers to a
  class and to a class derived from it points to the base class, in comparisons and `?:`
  ([expr.type]/4), which converts the other operand and so is ill-formed for an ambiguous base; so is
  `?:` with class operands whose conversion binds to one ([expr.cond]/4, note). Equality of pointers
  to different base class subobjects compares their addresses after the conversion to the common
  type ([expr.eq]/3, /4), so two bases of one object compare unequal as pointers to `void` and a
  pointer to a base compares equal to the object's pointer converted to it.
- **[D]** Member access ([expr.ref]/9, [class.access.base]/6): `E.m` for a non-static member `m` is
  ill-formed if the class of which `m` is a direct member is an ambiguous base of the designating
  class, or the designating class an ambiguous base of the object's class; so `c.next` is ill-formed
  and `c.A::next` well-formed in the [class.mi]/3 example, and so is the implicit `(*this).next` in
  `C::f` ([class.mi]/5). The object is converted along the path to the designating class, then along
  the path from it to the member's class (`toMember`, a member function's `this` likewise). A static
  member, an enumerator or a member type found through an ambiguous base is used without a conversion
  ([class.member.lookup]/8). `E1.*E2` needs the member pointer's class to be an unambiguous base too
  ([expr.mptr.oper]/2, /3).
- **[D]** In overload resolution an argument of a derived class has a derived-to-base Conversion
  ([over.best.ics.general]/7, [over.ics.ref]/1), of rank Conversion, also to an ambiguous base: the
  sequence is formed, ambiguity like access being a property of the conversion that may make it
  ill-formed in the final analysis (/2, note), and a call that selects it is ill-formed when the
  argument is converted ([conv.ptr]/3). Two to the same base compare by [over.ics.rank]/3.2.3 and
  /3.2.6, so an rvalue selects the move assignment operator; to different bases, the conversion to a
  base derived from the other's target is better (/4.4; `Conv.toBase` and `.derivedToBase` carry the
  target's base classes), so `f(B&)` beats `f(A&)` for a `D : B, C` with `B : A` and `C : A`, though
  `A` is ambiguous, and `f(X*)`, `f(Y*)` are ambiguous for `D : X, Y`. (In this draft that bullet is
  /4.5; /4.4 is the one of `B*` to `void*`.) A pointer-to-member conversion to a derived class
  ([conv.mem]/2, Conversion rank, [over.ics.scs]/3) is formed likewise for an ambiguous, inaccessible
  or transitively virtual base class, the derived class being complete (`MemPtrConv.toDerived` with the
  target's base classes; C++ `Conv::toDerived`), and the call that selects it is ill-formed
  (`ill-memptr-conv-selected-private.cpp`); of two from one source, the conversion of `A::*` to `B::*`
  is better than that of `A::*` to `C::*` for C derived from B (/4.5, S18; `over-memptr-conv-rank.cpp`).
  /4.5's bullet of `B::*` to `C::*` against `A::*` to `C::*` compares different sources, which only the
  second standard conversion sequences of conversion functions have, none in the subset.
- **[D]** `static_cast` to a pointer or a reference to a derived class ([expr.static.cast]/2, /10; S14
  cited /11, another draft's number), with at least the qualification, a valid conversion back
  ([conv.ptr]/3: an unambiguous base) and an accessible base class (any base class for a cast in
  C-style notation): the null pointer value to the null pointer value; a pointer to the base class
  subobject at the recorded path of an object of the derived class to that object; anything else is
  undefined, which the machine checks on the subobject path: the pointer's path ends with the recorded
  one and the rest designates an object of the derived class (`ub-mb-downcast-sibling.cpp`: the A of
  D's Y cast to X*). In this draft such a cast of a pointer to an object outside its
  lifetime is not undefined ([basic.life]/7 lists only conversions to transitively virtual base
  classes), and neither is binding a reference to its non-virtual base (/8), so the machine does neither
  check. A cast from a virtual base class, or a base class of one (a transitively virtual base class,
  [class.mi]/4), to a derived class is ill-formed ([expr.static.cast]/2, /10; `View.transitivelyVirtual`),
  and so is one in C-style notation, which [expr.cast]/4 allows only from a non-virtual base class.
- **[D]** `dynamic_cast` to a pointer type (S22; `CastKind.dynamic` in both parsers, `dynCast` in
  `formal/Cxx/Sema/Elab.lean`, C++ `Sema::dynCast`). [expr.dynamic.cast]/1: `T` is a pointer to a
  complete class type or to cv void, else ill-formed ("the type of a dynamic_cast is not a pointer or
  reference to a complete class type or a pointer to cv void ([expr.dynamic.cast]/1)":
  `ill-dyncast-int-target.cpp`, `-void-pointer-target`, `-not-pointer-target`, `-class-target`,
  `-incomplete-target`); /2: the operand, converted to a prvalue ([basic.lval]/6: an array decays), is a
  pointer to a complete class type, else ill-formed (`ill-dyncast-int-operand.cpp`, `-void-operand`,
  `-nullptr-operand`, `-zero-operand`, `-object-operand`, `-incomplete-operand`); /1: the cast does not cast
  away constness ([expr.const.cast]/6: the subset's pointers have one level of qualification, so `const`
  in the operand's pointee and not in `T`'s; `ill-dyncast-cast-away-const*.cpp`, also for a cast that /3 or
  /4 would make an implicit conversion and to `void*`), checked after /2 and before the rest. /3 and /4
  ("equivalent to `B* bp = dp;`") are the implicit conversion, `convertStd`, the same node (`.upcast`
  along the unique path, or the operand itself for /3) and the same messages, the access checked at the
  point of the cast as for an implicit conversion, not as for the cast notation ([expr.cast]/4): an
  ambiguous or an inaccessible base class is ill-formed, not a run-time check (`ill-dyncast-up-*.cpp`, the
  example's last line in `ill-dyncast-example-private.cpp`; a private base class in a member of the
  derived class converts, `dyncast-upcast.cpp`), whether or not the classes are polymorphic. Otherwise
  /5: the operand's class is polymorphic ([class.virtual]/1: its table of final overriders is not empty;
  a class with only a virtual base class is not), else ill-formed (`ill-dyncast-not-polymorphic*.cpp`),
  and the cast is `TExpr.dynCast cls (some c | none) e` (C++ `TK::DynCast`, `cls`, `vcls`), the
  operand's static class and the target class or void. Proved (`Formal/DynCast.lean`,
  `dynCast_upcast`, `dynCast_same`, `dynCast_copyInit`): /4's and /3's casts are `convertStd`, which is
  the conversion copy-initialization makes to a pointer type.
- **[D]** The run-time check ([expr.dynamic.cast]/8, /9) is one pure function, `DynCast.cast` in
  `formal/Cxx/Sema/DynCast.lean`, mirrored by `src/lang/dyncast.h`, of a table semantic analysis writes
  into the program for each polymorphic class (`Program.dynClasses`, C++ `Program::dynClasses` and
  `dynSubs`; built at the program's end in the reference and at each class's closing brace in C++, where
  the C++ access view of its bases is the log's, the bases being the same): its base class subobjects,
  each once ([class.mi]/6: a virtual base class however many paths reach it), each with its identity
  (`Access.Sub`), its canonical path in a most derived object (`Layouts.canon`: through the index of a
  virtual base class after the members), its class, and whether it is a public base class subobject
  (`View.subAccess`, [I] below). The machine never searches classes by name: the function takes the
  table of the most derived object's class and the canonical path, in that object, of the subobject the
  operand points to, as the record of the dynamic type gives them (`recordSub`, below), and returns the
  canonical path of the result in that object or failure. /9's first step: the objects of the target
  class C among the most derived object and its base class subobjects of which the subobject is a base
  class subobject, by the table of C (its subobjects as subobjects of that object, `DynCast.within`: one
  in a virtual base class is the most derived object's shared one); if there is exactly one ("only one
  object of type C is derived from the subobject"), and the subobject is a public base class subobject of
  it, the result is that object; otherwise the second step: if the subobject is a public base class
  subobject of the most derived object, and that object has exactly one base class subobject of class C
  ("unambiguous", [class.member.lookup]/10), public, the result is it; otherwise the check fails, which
  gives the null pointer value (/10). The order is the draft's; Clang's and GCC's binaries (Itanium's
  `__dynamic_cast`) agree with every result of `dyncast-*.cpp`, private and repeated base classes
  included (`dyncast-example.cpp`, `-repeated`, `-paths`, `-protected-step`, `-private-subobject`). Proved (`Formal/DynCast.lean`):
  when the most derived object is of class C and the subobject is public in it, the result is the whole
  object (`cast_self`); a result is of class C and either has the subobject as a public base class
  subobject by C's table (the first step) or both are base class subobjects of the most derived object,
  the one pointed to public and the result public (`cast_some`); the result does not depend on the order
  of the tables' lists (`cast_perm`).
- **[I]** "Public base class subobject" ([expr.dynamic.cast]/9) for a subobject reached by several paths
  of base-specifiers, which only a virtual base class subobject or a subobject in one is: an invented
  public member of its class would be a public member of the object along the path that gives most
  access ([class.paths]/1, [class.access.base]/1 through each base-specifier: `View.pathAccess`,
  `View.subAccess`, C++ `AccessView::pathAccess`, `subAccess`), as for `W::f` in [class.paths]/1's
  example; so `W` with `A : private virtual W` and `B : public virtual W` is a public base class
  subobject of `C : A, B` but not of `A` (`dyncast-paths.cpp`), and a subobject in a virtual base class
  takes that base's most accessible path followed by its own. A non-virtual subobject has one path. The
  count of "only one object of type C is derived from the subobject" counts every such object, public or
  not (`dyncast-repeated.cpp`: two C sharing V, one through a private base, fail the first step). Clang
  and GCC agree on every case tested.
- **[D]** The machine (`dynCastPtr` in `formal/Cxx/Eval/Machine.lean`, C++ `Machine::dynCastPtr`): the null
  pointer value gives the null pointer value (/6, `dyncast-null.cpp`). Otherwise the operand points to an
  object of its class (/7: "an object whose type is similar to U"; a pointer cast from `void*` to an object
  of another class, or past the end of an object, is undefined: "the operand of a dynamic_cast does not
  point to an object of its type", `ub-dyncast-other-type.cpp`) within its lifetime or its period of
  construction or destruction (/7, [basic.life]/7's bullet "the pointer is used as the operand of a
  dynamic_cast"): undefined for released storage, an object whose construction has not begun or whose
  destruction has completed (the construction states, MODEL 9.1), or without a record of its dynamic type
  ("the operand of a dynamic_cast points to an object outside its lifetime that is not under construction
  or destruction": `ub-dyncast-dead.cpp`, `-destroyed.cpp`, `-own-init.cpp`, `-before-dynamic-init.cpp`).
  Then [class.cdtor]/6 and [class.base.init]/18 by the construction states (MODEL 9.1). The record of the
  dynamic type of the subobject, read as a virtual call reads it, gives the most derived object, its
  class `d` and place `o`, and the record's path `q` from it; the subobject's canonical path in it is `q`
  without the way down the primary bases to the record (`recordSub`'s first case, checked: the subobject
  is `o`'s subobject there, through a virtual base class the most derived object's). For `void` the result
  points to the object at `o` (/8: the most derived object, a complete object, a member subobject or an
  array element, [intro.object]/6; `dyncast-void.cpp`); for a class the result of `DynCast.cast` is formed
  through the most derived object (`Layouts.canon` of `o` and the result's path, as `upcastPtr` does for
  [conv.ptr]/3), or the null pointer value. Without an object under construction or destruction in the
  operand's lattice, the record holds the class of the lattice's root at its place (checked; an internal
  error otherwise).
- **[I]** (rewritten by S50) Constant evaluation of `dynamic_cast` (MODEL 9.2's S50 [D] and [I]): `TExpr.dynCast` and
  `TExpr.dynCastRef` are evaluated where the dynamic type of the object pointed or referred to is known (an object
  usable in constant expressions whose values constant evaluation represents, a temporary created within the
  evaluation), by S22's `DynCast.cast` on the tables `Consts.dyn` (`Env.dynClassOf`, the function `Program.dynClasses`
  is written with), so `dynamic_cast<void*>`, downcasts and cross-casts of pointers into constexpr objects are constant
  expressions and variables with static storage duration they initialize are constant-initialized
  ([basic.start.static]/2; before S50 dynamic initialization, `later-dyncast-constexpr.cpp`, now
  `dyncast-constexpr-object.cpp`); a failed cast to a reference type is not constant ([expr.const.core]/2: the exception
  object, or no definition of `std::bad_cast` reachable). What is left: the dynamic type of an object not usable in
  constant expressions, which the subset reads as constexpr-unknown also for a pointer operand (`dynamic_cast<void*>(&d)`,
  /2's bullet saying "on a glvalue": catalogue `constexpr-dynamic-cast-pointer-static-object`, rewritten, GCC, and
  `dynamic-cast-pointer-static-object-order`, GCC; candidate Core issue) and for an object reached through a pointer or
  reference usable in constant expressions (a stop for a constexpr variable, dynamic initialization otherwise); and,
  with constexpr constructors and destructors, objects under construction or destruction ([class.cdtor]/6) in
  constant evaluation. /3's and /4's casts are the implicit conversion's node and are classified as it is
  (`constexpr-dyncast-order.cpp` reads the constant ones in a dynamic initialization before them, and
  `constexpr-dyncast-dynamic-order.cpp` the dynamic ones). Clang's and
  GCC's constant evaluations accept the undefined casts of [class.cdtor]/6 and [class.base.init]/18 in
  `constexpr` constructors and destructors (catalogue `dynamic-cast-cdtor-constant`, `dynamic-cast-cdtor-derived-constant`,
  GCC only for the operand of the derived class's type, and `dynamic-cast-base-init-constant`; probes
  `*.ce.cpp`, which the reference stops before running, constexpr constructors being outside the subset);
  they also accept the case of the [I] of MODEL 9.1 for a repeated base class (`ub-dyncast-cdtor-repeated.cpp`
  in a constant evaluation), which rests on that reading and is not in the catalogue.
- **[D]** (S33) `dynamic_cast` to an lvalue reference type (`dynCastRef` in `Elab.lean`, C++
  `Sema::dynCastRef`; before S33 "a dynamic_cast to a reference type is not in the reference yet",
  `later-dyncast-reference.cpp`, now `dyncast-ref-basic.cpp`). /1: `T` is a reference to a complete class type
  (`ill-dyncast-ref-incomplete-target.cpp`, `-non-class-target`); /2: the operand is an lvalue of a complete
  class type (`ill-dyncast-ref-int.cpp`, `-incomplete`, `-xvalue`; a prvalue, which GCC accepts: catalogue
  `dynamic-cast-reference-prvalue`); /1: the cast does not cast away constness, checked after /2
  (`ill-dyncast-ref-const.cpp`, `-const-up`). /3 and /4 are the implicit conversion of the reference binding
  `B& b = d;` (`bindRefWith` with `convertStd`, the access checked at the point of the cast:
  `dyncast-ref-upcast*.cpp`, `ill-dyncast-ref-up-*.cpp`), with or without `<typeinfo>` and a polymorphic
  class. Otherwise /5 (`ill-dyncast-ref-not-polymorphic.cpp`), and the cast is `TExpr.dynCastRef d c` (C++
  `TK::DynCastRef`) on the operand's address, the result an lvalue of the target class, const as `T` says.
  The machine (`Eval.dynCastRef`) runs S22's `dynCastPtr` on that address, so the run-time check, the
  construction states' checks of [class.cdtor]/6 and [class.base.init]/18 and the record's checks are the
  pointer form's, with the glvalue's messages ([basic.life]/8; `Formal/DynCast.lean`: `dynCastRef_ptr`, the
  same check, the same result, failure exactly where the pointer form gives the null pointer value); the
  address of a glvalue is never null (an indirection through a null pointer is undefined first, and an
  object outside its lifetime is reached first by the indirection's check, `ub-dyncast-ref-dead.cpp`). On
  failure the machine evaluates the throw-expression semantic analysis decided for the program
  (`Program.badCast`, below): `dyncast-ref-fail.cpp`, `-runtime-fail` (the example of /10, two objects of
  the target class, non-public bases), `-cdtor`, `ub-dyncast-ref-cdtor.cpp`, `ub-dyncast-ref-base-init.cpp`,
  `dyncast-ref-rethrow.cpp` (`catch (...)` and `throw;`), `terminate-dyncast-ref*.cpp`, `dyncast-ref-order.cpp`
  (the cast among the arguments of a call). Clang's and GCC's binaries agree on every defined case. An
  rvalue reference stops at the type-id, as rvalue references do (`later-dyncast-rvalue-reference.cpp`).
- **[D]** (S33) The exception of a failed cast ([expr.dynamic.cast]/10: "an exception of a type that would
  match a handler of type `std::bad_cast`"): the implementation throws a `std::bad_cast`, default-initialized,
  the class of its `<typeinfo>` (DESIGN.md component 12). Semantic analysis decides it, not the machine: at
  the end of translation, when the program has a `TExpr.dynCastRef` (`needsBadCast`), it elaborates
  `throw std::bad_cast()` by the class its keys give (`Env.badCastClass`: `NsKey.named` of `std` in the
  global namespace, `ClassKey.named` of `bad_cast` in its scope; no lookup), in a context where nothing is
  accessible, as [except.throw]/5 asks of every throw-expression (`Program.badCast`, C++ `Program::badCast`,
  sequenced as the functions are); `finish` reads it among the throw-expressions, so `Program.excClasses`
  holds `std::bad_cast` with `std::exception` as an unambiguous public base class (`Formal/Except.lean`:
  `badCast_thrown`, `badCast_matches_self`, `badCast_matches_base`). The C++ mirror elaborates it after the
  unit's last declaration, while the parser's state exists (`DeclSink::end`), as S22 found it must.
- **[D]** (S33) A program that has such a cast and does not include `<typeinfo>` by the end of the unit
  ([using.headers]/3: it refers to no entity of the header, so it need not include it): the library's
  definitions are a translation unit of the implementation, `lib/include/typeinfo` preprocessed on its own
  (no macro and no `-I` directory of the program), and in this one-unit model its tokens are translated after
  the program's last declaration (`translateWithLog`'s `lib`, C++ `parse`'s `programN`): its namespace and
  classes get the keys, so the IDs, that an `#include` there would give them, the same entities
  ([basic.link]/8), defined once in the program as [basic.def.odr]/15 allows a class defined in several
  units; no lookup of the program sees them, every point of the program being earlier, so a program's logs,
  outcomes and lookups are those of the program alone up to its end, and the events of the library's unit
  follow in its log (`dyncast-ref-no-header.cpp`, `terminate-dyncast-ref-no-header.cpp`). A program that
  includes it after the cast uses that inclusion's class (`dyncast-ref-header-after.cpp`: handlers of type
  `std::bad_cast` and `std::exception` after the include match). Programs without a reference cast that may
  throw, and programs that include `<typeinfo>` before the end, are translated as before. **[I]** A
  declaration of the program that conflicts with the library's unit (`int std;` at global scope) is
  [basic.link]/8, /12's ill-formed program with no diagnostic required when the two declare one entity (both
  with external linkage) and a valid program otherwise (`const int std = 1;`, internal linkage): telling
  them apart is not in the reference yet, so the program stops ("the implementation's <typeinfo>, added to
  the translation unit ..."); no test can show it, GCC rejecting every such program (catalogue
  `global-std-predeclared`).
- **[I]** (S33; still true after S40 and S41; superseded by S50) Constant evaluation: a reference cast was never
  evaluated in a constant expression in the subset (no function was constexpr), so a cast that would throw, not a core
  constant expression ([expr.const.core]/2), never arose in one. Since S50 a failed `dynamic_cast` to a reference type
  is evaluated and not constant (`NotConstant.badCast`, section 9.2); S51 evaluates no call.
- **[D]** (S34, replacing S33's [I] "`typeid` stops in the parser") `typeid ( type-id )` and `typeid (
  expression )` are postfix-expressions of both parsers (`Expr.typeidType`, `.typeidExpr`; C++
  `EKind::TypeidType`, `TypeidExpr`), the ambiguity resolved by [dcl.ambig.res]/2 (a construct
  that could be a type-id is one, `typeIdInParens`), with no new event or read. The one function type the
  subset's type-ids model is `T()` or `T(void)` (`Parse.fnTypeId`, C++ `Types::func`), which /2 makes the
  type-id of `typeid(T())`; any other parenthesized abstract declarator or parameter-declaration-clause there
  (`fnTypeIdFollows`, since S47 `funTypeIdFollows || nofunTypeIdFollows`, below) stops ("a function type or a
  parenthesized abstract declarator in a type-id is not in the reference yet", `later-typeid-function-parameters.cpp`).
  S34 also took `sizeof(X())` for sizeof of the type-id "function returning X" and called it ill-formed, and called
  that a bug fixed; under the tracked draft that was itself a bug, fixed by S47 (next entry): sizeof's operand is a
  nofun-type-id, which `X()` is not. `sizeof(void(*)(int))`, which was called ill-formed ("expected an expression"),
  stops as not in the reference yet.
- **[D]** (S47, correcting S34) `sizeof ( nofun-type-id )` and `alignof ( nofun-type-id )` ([expr.unary.general]/1;
  CWG2228, "Ambiguity resolution for cast to function type", introduced the nofun-type-id, draft commit 89cf362ef):
  [dcl.name]/1's `nofun-type-id: type-specifier-seq nofun-declarator?`, whose `noptr-nofun-declarator:
  noptr-nofun-declarator parameters-and-qualifiers | noptr-nofun-declarator? [ constant-expression? ] | (
  ptr-nofun-declarator )` puts parameters-and-qualifiers only after a noptr-nofun-declarator. So `T(*)()`, `T(&)[2]`,
  `T(*)`, `T(C::*)` and `T[2]` are nofun-type-ids and `T()`, `T(void)`, `T(int)`, `T(...)` and `T*()` are not; and
  [dcl.ambig.res]/2's note "No such ambiguity can arise between an expression and a nofun-type-id" with its example
  (`sizeof(int());  // expression`, `(int())+1;  // expression`, `sizeof(B()->C[1]);  // OK`). Both parsers recognize
  declarators by purely syntactic shapes (`ptrShapes`, `noptrShapes`, `suffixShapes`, `clauseShapes`, `paramShapes`,
  `declSpecShape` in `Parser.lean`, the same names in `parse.cpp`; names told apart only as type names or not,
  [stmt.ambig]/3; every reading as the tokens after it): `nofunTypeIdFollows` (a type-specifier-seq, ptr-operators,
  then a nofun-declarator starting with `(` up to the closing `)`) and `funTypeIdFollows` (an abstract declarator whose
  first part is parameters-and-qualifiers). After `sizeof (` a nofun-type-id with a parenthesized declarator stops as
  before, a type-id the subset models (`typeIdInParens`) is the type, and anything else is an expression: `sizeof(X())`
  is the size of a value-initialized `X` prvalue in an unevaluated operand (not materialized: the [I] on unevaluated
  prvalues in "Destructors" applies), `sizeof(int(a))`, `sizeof(X(M(1)))` and `sizeof(int(*(&a)))` are expressions,
  `sizeof(X(void))` and `sizeof(int(int))` expressions that do not parse ("expected '('", both tools). `alignof` has no
  expression form: `alignof(X())` is ill-formed with the rule in the message (`alignofNofun`; before "expected ')'").
  The cast notation `( nofun-type-id ) cast-expression` ([expr.cast]/2) asks `nofunTypeIdFollows` first too, so
  `(int())+1` is an addition by the grammar (before S47 by `typeIdInParens` alone) and `((int(&)[2])a)` stops.
  "sizeof applied to a function type" ([expr.sizeof]/1) stays in semantic analysis though no type-id reaches it today:
  a typedef-name of function type would (`typedef int F();` stops, so `sizeof(F)` cannot be tested yet). `typeid (
  type-id )` keeps `T()` (`typeid(T())` is the function type); its test is the disjunction, so `typeid(X(M(1)))` is an
  expression (before a stop, `typeid-functional-cast-argument.cpp`). **Bugs found and fixed**, in both tools:
  `sizeof(int(C::*))` and `typeid(int(C::*))` ("expected a member name after '::'"), `alignof(int(*)())` ("expected
  ')'"), `((int(&)[2])a)` ("expected an expression") and the alias-declaration `using F = int();` ("expected ';'") were
  called ill-formed; they stop now (`later-sizeof-member-pointer-parenthesized.cpp`,
  `later-typeid-member-pointer-parenthesized.cpp`, `later-alignof-function-pointer.cpp`,
  `later-cstyle-cast-reference-to-array.cpp`, `later-alias-declaration-function-type.cpp`). Catalogue:
  `sizeof-function-type` (rewritten: Clang rejects `sizeof(X())`, `sizeof(int())` and `sizeof(int(unsigned(a)))` as
  sizeof of a function type, GCC gives 1), `sizeof-function-type-accepted`, `alignof-function-type` (GCC),
  `alignof-expression`, `cstyle-cast-value-initialization` (Clang and GCC), `sizeof-trailing-return-type-expression`
  (GCC). `Formal/AmbigRes.lean`: `fnTypeIdFollows_split`, `nofunTypeIdFollows_unit`, `nofunTypeIdFollows_void`,
  `noptrShapes_nofun_ptrfn` and their lemmas.
- **[D]** (S47) [dcl.ambig.res]/1 after a declarator's `(`: a purely syntactic trial parse, `couldBeParams` (both
  parsers): `startsParams`'s first token (so no initializer taken before becomes a function declaration), no type name
  followed by a braced-init-list (S44), and some reading of a parameter-declaration-clause and its `)` by the shapes
  above: parameter-declarations (a decl-specifier-seq, its keywords that `params` rejects with a rule, such as
  `static`, `constexpr` and `inline`, included, and a type name only where no type specifier precedes it,
  [dcl.spec.general]/3), declarators or abstract declarators with ptr-operators, declarator-ids (qualified too),
  parenthesized declarators and suffixes, `= initializer-clause`, `,` and `...`; [dcl.ambig.res]/3 (a type name right
  after `(` begins a parameter-declaration-clause, never a declarator); /1's last sentence (a declarator with a
  trailing-return-type makes a declaration only after `auto`: no reading takes the `->` otherwise). True: a function
  declaration, as before; false: `( expression-list )`, at namespace and block scope, for block statics, later
  declarators and for-init-statements (`Q q(M(1));`, `Q q(M(n + 1));`, `Q r(M(4), 0);`, `S x(int(a) + 1);`,
  `S a(B()->C);`). In a member-declaration a false answer is ill-formed: a member-declarator has no initializer in
  parentheses ([class.mem.general]/1, `memberParenInit`; `struct R { Q q(M(1)); };`, before a stop). In `params`
  ([dcl.fct]/3, [dcl.meaning.general]) redundant parentheses around a parameter's declarator-id and its ptr-operators
  (`int(a)`, `M((m))`, `int(*p)`, `int(&r)`, `parenDeclarator`) declare what the declarator in them does, with the
  same events; what remains a function type or an array type stops as before (`S w(int());`, `int f(int(C));`,
  `int(a)[2]`). No new event, read or schema field: the function declarations that ran before give the same events,
  the object declarations that stopped give their initializers' events, and only `lookup-vexing-parse-param.cpp`
  (`int x(int(a));`, now a function that runs) changed among the earlier programs. `Formal/AmbigRes.lean`:
  `couldBeParams_starts`, `couldBeParams_braceCast`, `couldBeParams_close`, `couldBeParams_void`, `couldBeParams_named`,
  `couldBeParams_trailing`. Catalogue: `object-declaration-trailing-return-type` (GCC takes `S a(B()->C);` for a
  function declaration; `ub-dcl-ambig-res-trailing-arrow.cpp` is the reference's outcome).
  `reinterpret_cast` and `const_cast` stop as before ("this cast is not in the reference yet").
- **[D]** (S36) Anonymous unions of namespaces ([class.union.anon]/1, /2): `static union { ... };` in every
  namespace, and `union { ... };` in a namespace with internal linkage ([basic.link]/4: an unnamed namespace and
  every namespace within one, `State.internalNs`), are a namespace-scope anonymous union variable, the parser's
  `anonUnionVar` (shared with the block form; C++ the same name): its members' names bound in the namespace
  scope by `decl` events of kind non-type, after the checks of the block form ([basic.scope.scope]/4, /6 by
  `scopeEntry`, `anonConflictMessage` for a class or enumeration of the name, `notTypedef`, recorded in
  `anonMembers` for later classes of the name), then `.classD` and `.vars [v]` (`VarDecl.anon`). The events are
  those of a block's anonymous union, so no new event, read or schema field; a program without these
  constructs has the log it had. Semantic analysis (`elabAnon`, shared with the block form; C++ `anonVar`):
  the variable of the key `anon(cls)` (section 3), each member bound by its event to it with static storage
  duration (`Env.bindAnon`), its default-initialization ([class.base.init]/9: a member with a default member
  initializer, `dmiInits`) a global of the program (`TGlobal`) in the order of the definitions. So `N::a`
  ([namespace.qual]/1), unqualified lookup through using-directives ([basic.lookup.unqual]/2, the unnamed
  namespace's own included), using-declarators naming a member ([namespace.udecl]/1), `sizeof` and `typeid` of a
  member, its address as an address constant, a bit-field or const member, and the active member
  ([class.union.general]/5, [basic.life]/8: `ub-anon-ns-unnamed-inactive.cpp`) are what they are for a block's,
  and the conflicts with a variable, function, enumerator, class, a member of another anonymous union, in either
  order and across the extensions of a namespace, are the block form's (`ill-anon-ns-unnamed-*.cpp`). The
  machine needed no change: the variable gets its allocation per program like the other globals.
  `Formal/Entities.lean`: `anonUnionVar_spec`, `elabAnon_spec`, `bindAnon_vars`, `foldl_bindAnon`.
- **[D]** (S36) Static anonymous unions of blocks ([class.union.anon]/2: "shall not use a storage-class-specifier
  that is not permitted in the declaration of a block variable", which `static` is): the block form with
  `VarDecl.static`, analyzed as a block variable declared static (S20): a global with `block` set, zero- or
  constant-initialized at the program's start and dynamically initialized the first time control passes through
  its declaration (`TStmt.staticInit`, [stmt.dcl]/3), kept across calls and recursive calls, re-entry during its
  initialization undefined (`ub-anon-block-static-recursive-init.cpp`), in a function called during a global's
  dynamic initialization destroyed after that global (S20's order). Its members bound with static storage
  duration, so a local class's member functions may use them ([basic.def.odr]/10 concerns automatic variables).
- **[I]** (S36) [dcl.stc]/1: "the init-declarator-list ... shall not be empty (except for an anonymous union
  declared in a namespace scope)" excludes `static union { ... };` in a block, which [class.union.anon]/2
  expressly permits ("Anonymous unions declared at block scope shall not use a storage-class-specifier that is
  not permitted in the declaration of a block variable"). The more specific rule is applied: a block's
  anonymous union may be `static`, as Clang and GCC accept. Candidate Core issue (the exception of [dcl.stc]/1
  should say "or a block scope"). `extern` on one, which the same sentence would permit, stays outside the
  subset with the rest of `extern` (it would declare an unnamed variable of an enclosing namespace that no
  definition can supply); at namespace scope with external linkage it is ill-formed by /2
  (`ill-anon-ns-extern.cpp`: "must be static, not extern").
- **[D]** (S36) `static` at namespace scope ([dcl.stc]/4; [basic.link]/3): taken by both parsers among the leading
  decl-specifiers (`takeStatic`, `staticChecks`; C++ `staticAt`, `takeStaticDecl`, which moves the token to the
  front instead of removing it) in `topLevel` and in a block's `simple`, then the declaration parsed as without it
  and recorded as declared static: `VarDecl.static` (unobserved at namespace scope: a variable is a global as
  before, its internal linkage visible to no rule of the subset), `FunDef.static` (C++ `isStatic`), and for a
  class-specifier or enum-specifier its init-declarators. Ill-formed, each with its rule in the message: a second
  storage-class-specifier other than `thread_local` and `typedef` beside it ([dcl.stc]/1, `ill-stc-static-extern.cpp`,
  `ill-stc-typedef.cpp`; catalogue `duplicate-storage-class-specifier`, Clang, for `static static`); a declaration
  without init-declarators that is not an anonymous union (/1, /4: `static struct S {};`, `static enum E { e };`,
  `static union U { ... };`, `static struct S;`, at namespace and block scope; catalogue
  `storage-class-without-declarator`, Clang); `static` before `using`, `namespace` or `;` (/4); a static function
  declaration in a block (/4, `ill-stc-block-function.cpp`) and a static parameter (/4, `ill-stc-parameter.cpp`); a
  member declared outside its class ([class.static.general]/2: a static data member's, a member function's and a
  constructor's definition, `ill-stc-member-*.cpp`, `ill-stc-constructor-definition.cpp`); a static anonymous union
  at class scope ([class.union.anon]/2, `ill-anon-class-static.cpp`); a declaration directly contained in a
  linkage-specification ([dcl.link]/8: `extern "C" static int f();`); `static int main` ([basic.start.main]/3: "A
  program that ... declares main to be ... static ... is ill-formed", only the global one, `stc-fn-main-namespace.cpp`).
- **[D]** (S36, completed by S41) The order of the decl-specifiers ([dcl.spec.general]/1: a decl-specifier-seq is
  any sequence of decl-specifiers): `static` is taken among the leading keywords that are `const`,
  simple-type-specifiers or the other storage-class-specifiers and `typedef` (`staticScan`: `static int`, `int
  static`, `static const int`, `const static int`, `unsigned static`, at namespace and block scope,
  `stc-ns-specifier-order.cpp`, `stc-block-specifier-order.cpp`). In a block this extends S20, which took `static`
  only first: `int static x;` in a block, which stopped, runs. Since S41 `static`, `constexpr` and `inline` after a
  type name, a qualified name or a class-specifier, enum-specifier or elaborated-type-specifier (S36's and S40's
  [I]s, which stopped there: `later-stc-after-type-name.cpp`, `later-constexpr-after-type-name.cpp`) are moved first,
  in their order, with the `typedef` and other storage-class-specifiers among them (`Parse.specsFirst`,
  `movedSpecifiers`, `movedWith`; C++ `specsFirst`, rotating the tokens), so the declaration is parsed as the one
  with them written first: every check of S36 and S40 with its message (`S static typedef T;` is `static typedef S
  T;`, ill-formed by [dcl.stc]/1; `S extern static s;` has two storage-class-specifiers), and the classes and
  enumerations defined before them keep their tokens, so their events, keys and conflicts (`struct S { int a; }
  static constexpr s{1};`). A declaration without such a specifier after a type name is unchanged
  (`specsFirst_shape`, `Formal/SpecOrder.lean`). In a member-declaration, whose `static`, `inline` and `constexpr`
  were taken only first, they are moved from after any other keyword too (`int static m;`, `const static int k =
  1;`), and parameters are checked after the move ([dcl.stc]/4, [dcl.constexpr]/1, [dcl.inline]/1). A class or an
  enumeration defined after `static`, `inline` and `constexpr` in any order with `const` in a member-declaration
  (`memberDefSpecs`, `memberDefChecks`) is a nested class or member enumeration whose member-declarators are static
  data members (or member functions) with those specifiers: not with `typedef` ([dcl.stc]/1, [dcl.constexpr]/1,
  [dcl.inline]/1), not without a member-declarator (an anonymous union's [class.union.anon]/2), at most one of each
  ([dcl.spec.general]/2); an unnamed one is an unnamed member, numbered so in `type_info` names (`N2O5Ut_E`;
  [dcl.typedef]/4 does not apply). `inline` (and `constexpr`, a stop as for a function) on the declaration directly
  contained in a linkage-specification is taken as elsewhere ([dcl.link]/8: it is treated as if `extern`, which does
  not change `inline`'s meaning, [dcl.inline]/2; [dcl.inline]/4 and S36's C language linkage rules apply to it);
  [I] a variable declaration so contained stops ("a variable declaration directly contained in a
  linkage-specification", `extern` variables being outside the subset; before S41 it was called ill-formed,
  "expected '('").
- **[I]** (S36) Linkage of a function's redeclarations ([dcl.stc]/6: "All declarations for a given entity shall give
  its name the same linkage", its note: "The linkage given by some declarations is affected by previous
  declarations", and its example). [basic.link]/3 gives internal linkage to "the name of an entity that belongs to
  a namespace scope ... explicitly declared static", which is read per entity at each declaration: a declaration
  gives the name internal linkage if it or an earlier declaration of the function is explicitly `static`, or the
  namespace has internal linkage (/4), and external linkage otherwise (/4's last bullet); /4's bullets have no
  "otherwise as the prior declaration" for functions that are not friends, so the note and the example carry
  the reading. Semantic analysis records the linkage of the function's first declaration (`FunSig.internal`,
  a block-scope declaration's included, which since S36 the reference keeps after the function body as the C++
  implementation did, `Env.after`), keeps it in every redeclaration (`FunSig.redeclared`), and calls a `static`
  declaration after one that gave external linkage ill-formed (`FunSig.linkageOk`: "'g' is declared static after a
  declaration that gives its name external linkage ([dcl.stc]/6)", after a declaration, a definition, a
  declaration with C language linkage, a block-scope declaration, and by a qualified name, `ill-stc-fn-*.cpp`);
  `static char* f(); char* f() { }` keeps internal linkage (`stc-fn-dcl-stc-6.cpp`; the example's lines on
  variables need `extern`). Overloads are distinct entities, each with its linkage (`stc-fn-overloads.cpp`).
  `Formal/Entities.lean`: `redeclared_internal`, `linkageOk_static`, `linkageOk_not_static`.
- **[I]** (S36) [dcl.link]/5 with `static`: "the specified language linkage applies ... to all functions and
  variables whose names have external linkage", so a function declared `static`, in the linkage-specification
  (its example's `f4`) or before it (`static int f(); extern "C" int f() { }`, `stc-fn-c-linkage-braces-later.cpp`),
  gets no C language linkage (`cLinkageGiven`, as `Env.internalNs` for unnamed namespaces since S25), and by
  [dcl.link]/7 is not one entity with a function with C language linkage of its name in another namespace
  (catalogue `c-linkage-internal-static`: GCC gives it C language linkage, fails to assemble the first and rejects
  the second; Clang follows the draft, unlike for an unnamed namespace, `c-linkage-internal`). `Formal/Entities.lean`:
  `cLinkageGiven_internal`, `cLinkageGiven_static`, `cLinkageGiven_external`.
- **[I]** (S36) The initialization and destruction of an anonymous union variable with static storage duration
  ([basic.stc.static]/1: of a namespace scope, or "first declared with the static ... keyword"): zero-initialized
  ([basic.start.static]/2), which initializes its first member ([dcl.init.general]/5) and so, as for every union
  of the subset (section on unions), makes it active (`anonymous-union-unnamed-namespace.4.sem.cpp`, `ub-anon-ns-unnamed-zero-second.cpp`);
  constant-initialized when its default member initializer is a constant expression ([expr.const.init]/5: "if
  either it has an initializer or its type is const-default-constructible", which a union is with exactly one
  variant member with a default member initializer, [dcl.init.general]/7, its initialization's full-expression a
  constant expression; `anon-block-static-dmi.cpp`), else dynamically initialized, in the order of the definitions
  at namespace scope ([basic.start.dynamic]/3: `anon-ns-static-class-member.cpp`, a member of class type whose
  constructor reads a global initialized before it) and at the first pass in a block. A non-trivial initialization is
  reachable (a default member initializer that is not a constant expression, a member of class type initialized
  by a constructor); a non-trivial destruction is not: since S60 a union member of a class whose destructor is not
  trivial is in the subset, but the anonymous union's destructor is trivial all the same ([class.dtor]/8) and destroys
  no member, so [basic.start.term] has nothing to observe (catalogue `union-variant-member-destructor`, probe 4); the
  variable is destroyed with the globals all the same. A member of class type with a non-trivial default constructor and no default member
  initializer makes no default constructor deleted in this draft ([class.default.ctor]/2 after P3074R7; trivial
  by /3), and default-initialization initializes no member: catalogue `union-variant-member-default-constructor`,
  Clang and GCC reject, named unions too.
- **[D]** (S36) Bugs found and fixed: a member of an anonymous union declared after a using-declarator of the scope
  naming a declaration of its name was accepted, in a block since S13 and S26 and at namespace scope with S36
  (`using M::a; union { int a; };`): [namespace.udecl]/10, the member corresponding to every declaration of its name
  ([basic.scope.scope]/4) and being a new entity, so any declaration a using-declarator names conflicts with it
  (`anonUnionVar`; the other order was diagnosed; catalogue `using-declarator-anonymous-union-member`, Clang). And
  the reference forgot the block-scope declarations of a function after the function body (`Env.after` dropped
  `funs`), which the C++ implementation kept; S36 makes it observable (a later `static` definition after a
  block-scope declaration, `ill-stc-fn-after-block-declaration.cpp`, which the reference accepted). Found and
  catalogued, not ours: GCC binds the names of a namespace's anonymous union members as if in the enclosing
  namespace (`anonymous-union-member-enclosing-name`).
- **[D]** (S35) Using-enum-declarations ([enum.udecl]) at namespace, block and class scope ([dcl.pre]/1: a
  block-declaration; [class.mem.general]/1: a member-declaration), in both parsers (`Parse.usingEnumDeclaration`,
  `memberUsingEnumDeclaration`, `usingEnumDeclarator`; C++ the same names), replacing S26's three stops: the
  declarator by type-only lookup (section 2.3), then for each enumerator the using-declarator `E::a`
  (`usingDeclarator`, `memberUsingDeclarator`, the tails of S26's and S27's using-declarations, factored out so
  both paths run the same checks), so the syntax tree holds one `UsingDecl` or `MemberUsing` per enumerator and
  semantic analysis needs no change for them: names are bound to the enumerators' entities by their events in the
  enumeration's scope (S26), `s.orange`, `S::orange` and `p->orange` reach them through `Env.lookupMember` as for
  `using E::a;` ([enum.udecl]/3's example, `enum-udecl-example-3.cpp`), and a derived class finds them through the
  base class's using-declarators ([class.member.lookup]/3 to /5: `enum-udecl-class-derived.cpp`, two bases
  naming one enumerator share the set, catalogue `using-declarator-enumerator-two-bases`, GCC; two naming different
  enumerators are invalid, `ill-enum-udecl-class-merge.cpp`). [namespace.udecl]/10 as for using-declarations, in
  both orders and for both sentences: by kinds in the parser, between enumerators, variables and functions by
  `Denot.conflicts` (two enumerators conflict unless of one enumeration): /4's example at block, namespace and class
  scope (`ill-enum-udecl-example-4*.cpp`), and with a variable, a function, an enumerator, a type alias or a data
  member of the name; a class of the name does not correspond ([basic.scope.scope]/4, `enum-udecl-beside-class.cpp`);
  `using enum E;` twice at namespace or block scope, or beside `using E::a;`, names one entity, no conflict
  (`enum-udecl-twice.cpp`, `enum-udecl-with-using-declaration.cpp`); in a class twice, or beside `using E::a;` in
  either order, /8 (`ill-enum-udecl-class-twice.cpp`; catalogue `using-enum-declarator-duplicate`, Clang accepting
  the mixed pair). /3 holds (enumerators need no base class); /14: the enumeration's name is checked by the
  declarator's lookup ([I] below). Not an init-statement ([stmt.pre]/1): `for (using enum E; ;)` is ill-formed, and
  so, since S35, are `for (using N::x; ;)`, which was accepted, and `for (using namespace N; ;)`, which was rejected
  with an internal message (`ill-udecl-for-init.cpp`, `ill-udir-for-init.cpp`, `ill-enum-udecl-for-init.cpp`).
  ADL is unaffected (`enum-udecl-adl.cpp`). `Formal/Entities.lean` (`usingEnumDeclaration_state`,
  `memberUsingEnumDeclaration_state`, `usingEnumDeclaration_tables`, `memberUsingEnumDeclaration_tables`,
  `usingDeclarator_state`, `memberUsingDeclarator_state`) proves that it commits using-declarator events of the
  innermost scope, or of its class with its access, and nothing else, no table changed.
- **[I]** (S35) The locus of a using-enum-declaration's using-declarators: [basic.scope.pdecl] gives a
  using-enum-declaration none, and /2 makes it equivalent to using-declarations, whose loci are immediately after
  each using-declarator (/4); they are taken to be immediately after the using-enum-declaration, all of them, the
  order of the enumerator-list among their events. Nothing can appear between them, so no lookup tells.
- **[I]** (S35) `using enum E;` where the unscoped enumeration's own enumerators are bound (its enclosing namespace,
  block or class, [dcl.enum]/12): each using-declarator names the enumerator whose name is bound there, "another
  declaration B" of [namespace.udecl]/10 being that same declaration, so they do not potentially conflict
  ([basic.scope.scope]/6: the same entity): well-formed in each scope (`enum-udecl-own-scope.cpp`,
  `enum-udecl-namespace-own.cpp`; catalogue `using-declarator-own-member-enumerator`: GCC rejects the class form,
  `using E::a;` as well as `using enum E;`). An unscoped enumerator `a` of another enumeration in the scope, by
  contrast, potentially conflicts with the one the using-declarator names, in either order: S26's [I] reads "inhabits
  the target scope of another declaration B" as B's host scope, and an unscoped enumerator's target scope is its
  enumeration's scope, so [I] the scope where B binds its name, the enclosing one included ([basic.scope.scope]/2's
  note, [dcl.enum]/12), is read; candidate Core issue (catalogue `using-declarator-later-enumerator`: Clang accepts
  the enumerator after the using-declaration, GCC rejects both orders).
- **[I]** (S35) [namespace.udecl]/14 for a using-enum-declaration: the declarations named are the enumerators, named
  through the enumeration's scope, which no class search makes ([class.access.base]/5's naming class is that of a
  search in a class scope), so no access check applies to them beyond that of the enumeration's name, which the
  declarator's type-only lookup checks (`ill-enum-udecl-class-private-enumeration.cpp`,
  `enum-udecl-class-protected-enumeration.cpp`); an unscoped member enumeration's enumerators, members of its class with the
  enumeration's access ([class.mem.general]/3), are then accessible as its name is, and a public typedef of a private
  member enumeration names its enumerators unchecked (`enum-udecl-typedef-private-enumeration.cpp`; Clang and GCC
  agree). As for S26's `using B::E::a;`.
- **[I]** (S35) [class.mem.general]/4 does not list a using-enum-declaration among the member-declarations that declare
  no member, whose other member-declarations "shall either declare at least one member name of the class or declare at
  least one unnamed bit-field"; read with [enum.udecl]/2, one of an enumeration without enumerators is equivalent to no
  using-declaration and well-formed, also twice (`enum-udecl-class-single-empty.cpp`; catalogue
  `using-enum-empty-duplicate`: Clang rejects the second as a redeclaration). Candidate Core issue.
- **[D]** (S35) Bugs found and fixed: [namespace.udecl]/3 in semantic analysis called an enumerator of the class's own
  member enumeration "not an enumerator" (`struct S { enum E { a }; using E::a; };`, since S27, both tools), its entity
  being bound only when analysis reaches the enumeration among the members; it is recognized by its event, a
  declaration in an enumeration scope, until then (`Env.namesEnumerator`, C++ `namesEnumerator`); an unqualified name
  found in a class scope through a member using-declarator naming an enumerator that is no class member was not
  access-checked (`struct B { using E::a; }; struct D : private B {}; struct D2 : D { int f() { return (int)a; } };`,
  since S27; the qualified `D2::a` was): `Env.bound` now names it as found in the class, so `Env.memberOkIn` applies the
  using-declarator's access (`Formal/Binding.lean`, `bound_without_using`, `bound_via_using`;
  `ill-udecl-class-private-base-enumerator.cpp`); and the init-statements above.
- **[D]** (S34) Semantic analysis of `typeid` ([expr.typeid]; `.typeidType`, `.typeidExpr` in `elabExprCore`,
  C++ `EKind::TypeidType`, `TypeidExpr`): /8 first, `std::type_info` the class of the implementation's
  `<typeinfo>` found by its keys as `Env.badCastClass` finds `bad_cast` (`Env.stdImplClass`, `typeInfoClass`)
  and complete at analysis's point (`Env.classComplete`, the log up to the point: the header's declaration
  precedes the typeid, [basic.lookup.general]/2), else ill-formed (`ill-typeid-no-header.cpp`,
  `-header-after`); /6, /7 the type a reference's referenced type, cv-unqualified (`typeidTy`, an array's
  qualification its elements', [basic.type.qualifier]/3); /2 a class completely defined
  (`ill-typeid-incomplete*.cpp`, `-in-class`). For an expression the operand is first analyzed as an
  unevaluated operand; if it is a glvalue of a polymorphic class type (/4) it is analyzed again, evaluated,
  and the node is `TExpr.typeidDyn cls star e` (C++ `TK::TypeidDyn`), `e` the glvalue's address, or for a
  possibly-parenthesized `*p` (/3; parentheses are not in the tree) the pointer `p`; otherwise (/5) the node
  is `TExpr.typeInfo t` (C++ `TK::TypeInfo`) with the type only, the operand's tree dropped, so it odr-uses
  nothing ([basic.def.odr]/3), and a prvalue of class type is the materialized temporary of /5 whose
  destructor [class.temporary]/1 checks (`dtorCheck`: `ill-typeid-prvalue-deleted-destructor.cpp`,
  `-private-destructor`; Clang and GCC agree). The result is an lvalue of `const std::type_info`
  (`typeid-polymorphic.cpp`, `-evaluated.cpp`: `i++`, a call returning a reference to a class that is not
  polymorphic and a pointer are not evaluated; `typeid-unevaluated-member.cpp`: a non-static data member
  named without an object, catalogue `typeid-member-without-object`, GCC).
- **[D]** (S34) The `type_info` objects ([expr.typeid]/1; replacing DESIGN.md 12's "no built-in hook is
  declared yet"): semantic analysis decides them at the end of translation (`finish`, C++
  `Sema::typeInfoObjects` in `DeclSink::end`), one for each cv-unqualified type a static `typeid` names
  (`TExpr.typeInfoTys`) and, when the program has a `typeid` of a polymorphic glvalue (`TExpr.typeidDyns`),
  one for each polymorphic class of the program (`Program.typeInfos`, type and name, C++ the types). Entry
  `k` is a global of its own, the object `Obj.typeInfo k` (C++ `Obj::ofTypeInfo`), first among the globals,
  constant-initialized ([basic.start.static]/2: before any other initialization): its record of the
  dynamic type set to `std::type_info` (`setDynamic`) and its private member `__name` to the decayed string
  literal of its name ([objects.within.classes]). The machine finds an object by its type in the table
  (`typeInfoLoc`), never by name; a static `typeid` evaluates nothing. Proved (`Formal/Typeid.lean`):
  `typeidTy` of a reference is its referenced type's and of a const array the unqualified array's, and is
  idempotent, so `T`, `const T` and `const T&` share one entry (`typeid-example.cpp`, /7's example). **[I]**
  Constant evaluation ([expr.const]): a static `typeid` is the address of an object with static storage
  duration, so `const std::type_info& r = typeid(T);` at namespace scope is constant initialization
  (`constInit`; `typeid-static.cpp` reads it in a constructor run by a dynamic initialization). Since S50 a `typeid` of
  a polymorphic glvalue is evaluated in a constant expression where the dynamic type is known (MODEL 9.2's S50 [D] and
  [I]: the `type_info` object of the most derived object's class), and `==`/`!=` on `type_info` objects compare the types
  they describe ([type.info]: `operator==` is constexpr; `typeInfoSame`); before, a polymorphic `typeid` was dynamic
  initialization and every call of the header's member functions in a constant expression stopped, as other calls of
  them (`name()`, `before`, `hash_code`) still do (`Env.constImpl`); comparisons of `type_info` addresses are `unknown`
  (one object per type is a policy entry, not the draft's). A block variable of reference type with static storage
  duration stopped as before (until S59, section 9.1's S59 [D]).
- **[I]** (S34) The dynamic type of a `type_info` object is `std::type_info` itself, which /1 allows ("or
  ... an implementation-defined class publicly derived from it"); Itanium's are `__cxxabiv1` classes, which
  `typeid(typeid(x))` observes (`__fundamental_type_info`, ...), so no test prints the name of a `type_info`
  object's own dynamic type. The objects are never destroyed (/1: whether the destructor is called is
  unspecified; the Itanium C++ ABI's are not): the machine leaves them out of the objects destroyed at the
  end of the program (`constructed`). One object per type (a policy entry, component 12): `&typeid(int) ==
  &typeid(const int&)`, which the Itanium C++ ABI gives for types with external linkage and the tests show.
- **[I]** (S34) `name()` is the Itanium C++ ABI's mangled name of the type (<type>, 5.1.5; a policy entry of
  component 12), as Clang and GCC give it for types with external linkage (libstdc++ strips GCC's `*` of
  names with internal linkage): `formal/Cxx/Sema/Mangle.lean`, mirrored by `src/lang/mangle.h`, the builtin
  codes, `K`, `P`, `R`, `A<n>_`, `F<ret>vE` (the subset's function types have no parameters), `M`,
  <source-name>s, nested names `N...E` through named, unnamed (`12_GLOBAL__N_1`) and inline namespaces and
  classes, `St` for `std`, and the substitutions `S_`, `S<seq-id>_` of every candidate (types other than
  builtin ones, const-qualified types, classes and enumerations as types and as prefixes, namespaces as
  prefixes), each form checked against both compilers (`typeid-name-*.cpp`: substitutions of classes, namespaces and
  const-qualified types in pointers to members and nested names; the substitutions in parameter lists, of
  function types with parameters, were probed too, though no type-id of the subset names one yet). Proved:
  distinct fundamental types have distinct names (`mangle_basic_injective`). Not in the reference yet,
  never a wrong name (the program stops at the end when it has a `type_info` object of such a type): the
  forms listed below on which Clang and GCC differ, and an array of unknown bound.
- **[I]** (S37) The names of local classes and enumerations ([class.local]/1: a class whose declaration
  inhabits a block scope, or a nested class of a local class) are the Itanium <local-name> (5.1.7, "Scope
  Encoding"; the section numbers are those of the ABI's current text): `Z <function encoding> E <entity
  name> [<discriminator>]`, "the name of a declared local entity ... mangled with the rules for <name> as if
  the function were the global scope", and an enclosing function "itself local to another function" is
  "itself a <local-name>, perhaps recursively". The function is the one whose body declares the class or
  enumeration, recorded by semantic analysis (section 3, `Env.locals`); its <encoding> (5.1.2) comes from
  its key in the table of functions (`Env.mangleCtx`'s `fn`, `Mangle.encoding`). Probed with Clang 21 and
  GCC 16 on x86-64 Linux (`typeid(T).name()`, every form below), they agree on, and the reference gives:
  - the function's name: an <unscoped-name> in the global namespace, a <nested-name> through named, nested
    and inline namespaces (`ZN1N1M1hEvE1A`), and for a member function `N [K] [R|O] <prefix> <name> E` with
    its cv- and ref-qualifiers (`ZNKR1S2clEvE1A`), static ones and those defined outside the class included
    (`ZN1S1sEiE1A`), of a nested class, of a class of an unnamed namespace (`ZN12_GLOBAL__N_11Y1gEvE1A`),
    and `operator=` as its <operator-name> `aS` (5.1.3: `ZN1SaSERKS_E1A`);
  - `L` before the unqualified name of a function declared `static` in a namespace with external linkage
    (`ZL2stvE1A`, `ZN1NL1sEvE1A`); the ABI's text has no `L`, which is both compilers' convention;
  - the parameter types of the key's parameter-type-list ([dcl.fct]/5: adjusted, top-level cv-qualifiers
    dropped; `Z2f1iPcRKii1S1EMS2_i1FPKcE1A`), `v` for none, and none at all for `main` (`Z4mainE1A`) and for a
    function with C language linkage, whose encoding is its name alone, without its namespace either
    (`Z2ecE1A` for `N::ec(int)`; 5.1.2: "Entities with C linkage ... are not mangled");
  - the substitutions (5.1.10): the candidates of the encoding (its parameter types) come before the local
    entity's, and a later part of the type substitutes them (`MZ2f21SPS_RS_PKS_E1AS0_`); a second <local-name>
    of one function in one type substitutes its parameter types (`MZ1f1SPS_E1AZ1fS_S0_ENS1_1BE`);
  - a nested class or member enumeration of a local class as a nested name within the <local-name>
    (`Z4nestvEN1A1BE`), and a local class of a member function of a local class with that function's
    <local-name> as its encoding (`ZZ2lmP1SEN1A1gEPS1_E1B`, `ZZ2lmP1SENKR1A1cEvE1B`);
  - local classes in nested blocks, `for`, `if` and `switch` statements and handlers, named as those of the
    outermost block;
  - no discriminator when the function's body declares no other local class, enumeration or block variable
    with static storage duration of the name: a class or enumeration of another name, an enumerator, a type
    alias, a variable with automatic storage duration, a parameter, a block-scope function declaration, a
    member of a static anonymous union, a member class of another local class and the local classes of
    another function, of an overload or of a member function of a local class do not count.
  Not in the reference yet, each with its message (`later-typeid-*.cpp`): **the discriminator**, whenever the
  function declares two local entities of the name (`Env.localsNamed`; proved, `localsNamed_two`,
  `mangleCtx_cls_local_dup`): 5.1.7 numbers "Entities with the same 'top-level' name ... in lexical order"
  and 5.1.9 says "all local entities are to be numbered, even if ... no mangled name is actually required for
  some of them", static local variables included; GCC numbers the classes and enumerations of the name in
  lexical order and does not count variables (`Z1fvE1A` for a class after `static int A;`, Clang
  `Z1fvE1A_0`), Clang numbers the entities in the order it mangles them, so an unused earlier class does not
  count (`{ struct A {}; } { struct A {}; ... }`: Clang `Z1fvE1A`, GCC `Z1fvE1A_0`; eleven such classes, the
  last three used: Clang `A`, `A_0`, `A_1`, GCC `A_9`, `A__10_`, `A__11_`); the two agree where every entity
  of the name is mangled in lexical order, which semantic analysis cannot know, so every such case stops,
  with the encoding of a member function of a second local class of a name (`ZZ1fvEN1A1gE_0vE1B`) and a
  program with a polymorphic `typeid` whose local polymorphic classes repeat a name; **a constructor or a
  destructor** whose body declares the entity (Clang `ZN1SC1EvE1A`, GCC `ZN1SC4EvE1A`; `D1`/`D4`), a local
  class's own included; **a function of an unnamed namespace** (GCC puts `L` before its name,
  `ZN12_GLOBAL__N_1L1fEvE1A`, Clang not, also when it is declared `static`); **a function with internal
  linkage declared in a linkage-specification** (`extern "C" { static void f() ... }`: [dcl.link]/5 gives it
  no language linkage, Clang `ZL1fvE1A`; GCC gives it C language linkage, `Z1fE1A`, catalogue
  `c-linkage-internal-static`; `FunSig.cSpec`). Both compilers give the same names on arm64 Darwin as far as
  the ABI goes: the Itanium mangling does not depend on the target here (Darwin's leading `_` is the
  symbol's, not `name()`'s).
- **[I]** (S37) The names of unnamed classes, unions and enumerations that are members of a class are
  `Ut [<n-2>] _` (5.1.5.5: "The number is omitted for the first unnamed type in the class; it is n-2 for the
  nth unnamed type (in lexical order)"), as a <nested-name> (`N1SUt_E`) and as a prefix (`N1SUt_2InE`), each
  class its own numbering (a member class's, and an unnamed class's own unnamed members); both compilers
  count anonymous unions among them, though 5.1.5.5's sentence covers unnamed types "that aren't anonymous
  union types" (`struct S { struct { } m; enum { e } k; union { int u; }; struct { } n; };` gives `n` the name
  `N1SUt2_E`), and unnamed ones without a declarator (`enum : long { r1 };`). The number is the count of the
  class's unnamed members whose first events precede the entity's in the log (`Env.unnamedOf`,
  `Env.unnamedIndex`: the `classDecl` events of unnamed classes with that `outer`, and the first events of
  the unnamed enumerations analysis met as members of the class, `EnumInfo.outer`), so it does not depend on
  the order of analysis; proved: distinct unnamed members of one class get distinct numbers, in the order of
  their events (`unnamedIndex_lt`, `unnamedIndex_ne`). Not in the reference yet: an unnamed class or
  enumeration of a namespace (unspecified by the ABI, 5.1.5.5; Clang `3$_0`, GCC `8._anon_3`, and for an
  enumeration with a first enumerator, [dcl.enum]/12's name for linkage purposes, GCC's `Uej2e0` against
  Clang's `3$_0`), an unnamed local class or enumeration (Clang `Z1fvE3$_0`, GCC `Z1fvEUt_`), an unnamed
  member of a local class (Clang `Z1fvEN1A3$_0E`, GCC `Z1fvEN1AUt_E`) and one of a class of an unnamed
  namespace, or of a namespace within one ([basic.link]/4: internal linkage; Clang `N12_GLOBAL__N_11X3$_0E`,
  GCC `N12_GLOBAL__N_11XUt_E`: Clang uses `$_<n>` for every unnamed type without external linkage). Since
  S38 an unnamed class or enumeration with a typedef name for linkage purposes ([dcl.typedef]/4) is named by
  it and left out of its class's numbering (next entry); one without (`typedef struct { } *P;`, whose
  declarators all give other types) keeps these names and stops (`later-typeid-typedef-pointer-only.cpp`:
  Clang `P3$_0`, GCC `P9._anon_11`), and since S39 so does one whose declarators are of type `const C`
  (`typedef const struct { } CT;`, `typedef struct { } const T;`: Clang `3$_0`, GCC `8._anon_0`;
  `later-typedef-const-class-name.cpp`), while a member one is numbered with its class's unnamed members
  (`struct O { typedef const struct { } NN; struct { } k; typedef struct { } const NW; };` gives `N1OUt_E`,
  `N1OUt0_E`, `N1OUt1_E` in both; `typeid-name-typedef-const.cpp`).
- **[I]** (S38) The names of unnamed classes and enumerations with a typedef name for linkage purposes
  ([dcl.typedef]/4, [basic.link]/4, /5): its <source-name> in place of the entity's name, as Clang 21 and GCC
  16 give it in every form probed (`Env.mangleCtx`, C++ `MangleCtx::linked`; nothing new in `Mangle.lean`):
  `typedef struct { } T;` `1T`, `typedef struct { } *P, Q;` `1Q` (/4's example), `typedef struct { } A, B;`
  `1A` for both names, unions and `class`, `struct { } typedef R;` `1R`, `typedef enum { e1 } E;` `1E` (not
  [dcl.enum]/12's GCC `Uej2e1`), `typedef enum : long { } EL;` `2EL`; nested in named, nested, inline
  (`N1N1I1YE`) and unnamed namespaces (`N12_GLOBAL__N_12ANE`: a class of an unnamed namespace has internal
  linkage, [basic.link]/4, and still its typedef name, unlike S37's `$_<n>`); as a member, public or private
  (`N1O2NNE`), of a class of an unnamed namespace (`N12_GLOBAL__N_12XX1ME`) and of a local class
  (`Z1fvEN1L1AE`), which lifts S37's stops for those; its own unnamed members and member classes named within
  it (`N2TTUt_E`, `N2TT2InE`); local ones relative to their function (`Z1gvE2LL`), member functions
  included (`ZN3Cls2mfEvE2LM`), and functions whose parameter types have typedef names for linkage purposes
  with their substitutions (`Z1q1TPS_RKS_E1G`, `Z1hP1QE2LQ`); in compound types (`PK1T`, `M1Ti`, `M1Q1T`).
  Left out of the `Ut` numbering of their class (`Env.unnamedOf`, C++ `unnamedIndex`): `struct S { struct
  { } m; typedef struct { } N; struct { } k; };` gives `N1SUt_E`, `N1S1NE`, `N1SUt0_E` in both; proved,
  `unnamedOf_mem`, with S37's `unnamedIndex_lt` and `unnamedIndex_ne` for the others. **Stops**: a local one
  whose function declares another local unnamed class or enumeration with a typedef name for linkage
  purposes, whatever its name: Clang numbers those together in the order it mangles them (`typedef struct {}
  A; typedef enum { k } B;`: Clang `Z1fvE1A` and `Z1fvE1B_0`, GCC `Z1fvE1B`; `typedef struct {} A; typedef
  struct {} B;` with `B` mangled first: Clang `Z1fvE1B`, `Z1fvE1A_0`), GCC by name, and GCC names two in two
  blocks of one function alike (`Z1fvE1A` twice, Clang `Z1fvE1A`, `Z1fvE1A_0`); S37's stop for another local
  entity of its name applies too; neither counts local unnamed classes without one or named local classes
  (`Z1fvE1A` beside `struct B {}`, beside `struct { } x;` and after `static int A;` in both), so those do not
  stop. An unnamed class defined in an alias-declaration stops before analysis (next entry).
- **[I]** (S38) An unnamed class or enumeration defined in an alias-declaration (`using U = struct { };`):
  [dcl.typedef]/2 gives an alias-declaration "the same semantics as if it were introduced by the typedef
  specifier", while /4 and [basic.link]/4, /5 speak of a class "defined in a typedef declaration", which an
  alias-declaration is not by its grammar (its type alias is "introduced" only as if by `typedef`). Clang
  reads /2 as giving the alias the typedef name for linkage purposes (`1U`, `2UE`, `N1S1ME`, `Z1fvE1L`, and
  /5's warning), GCC does not (`8._anon_3`, `Uej2ua`, `N1SUt_E`, `Z1fvEUt_`, no warning). Candidate Core
  issue; until the draft says, both parsers stop at the specifier ("an unnamed class or enumeration defined
  in an alias-declaration is not in the reference yet", `later-typedef-alias-unnamed-*.cpp`), and a named
  one with it (`later-typedef-alias-named-class.cpp`).
- **[I]** (S38) [dcl.typedef]/5's "members other than non-static data members, member enumerations, or member
  classes": [class.mem.general]/5 makes the enumerators of an unscoped member enumeration members of the class,
  so a strict reading forbids every unscoped member enumeration with enumerators, which the paragraph lists as
  allowed and which C allows; read as part of declaring the member enumeration (`linkageViolation`), as both
  compilers accept it without a warning (`typedef-class-members-allowed.cpp`); candidate Core issue (wording).
  A using-declaration and a using-enum-declaration declare no member ([class.mem.general]/4, [enum.udecl]/2), so
  they are allowed (Clang warns, GCC does not); an unnamed bit-field is no member (/4), an anonymous union a
  member class with an unnamed non-static data member (/6). Checked by semantic analysis at the definition of
  each class (`linkageError`, C++ `linkageViolation`, at the typedef-name's line): member functions (the
  paragraph's example), static data members (of an unnamed class [class.static.data]/2's message first), type
  aliases (`ClassDef.typeAliases`, C++ a count), base classes and default member initializers, on the unnamed
  class and on each member class recursively, the root carried while a member class defined in it is analyzed
  (`Env.linkedBy`) and recorded for one defined outside it (`ClassInfo.linkRoot`, `struct T::In { };`); proved,
  `linkageError_none_root`, `linkageError_ok`, `linkRoot_none`. Clang and GCC accept each violation with a
  warning (-Wnon-c-typedef-for-linkage), the member class defined outside without one: catalogue
  `typedef-linkage-non-c-class` (14 probes). Lambdas, the third item, are outside the subset. Since S39 a
  class defined after `const` in a typedef declaration has no typedef name for linkage purposes (MODEL 3), so
  /5 does not apply to it: `typedef const struct { int f(); } CT;` is well-formed, as both compilers accept it
  without a warning (`typedef-const-class.cpp`).
- **[D]** (S39) Bugs of earlier steps found and fixed (MODEL 3): `const` over an array type named by a
  typedef-name was dropped (`typedef char CA[5]; const CA a = {0}; a[0] = 1;`, [basic.type.qualifier]/3's own
  example, and `typedef int A[2]; typedef const A CA;` were accepted); a cast to `const S` (`static_cast<const
  S>(s)`, `(const S)s`) gave a prvalue of type `S`, so a non-const member function and the assignment operator
  could be called on it ([expr.type]/2); a return type `const S` was dropped, with the same effect on calls
  (`g().f()`, `g() = t`), and the return types `const T` and `T` were taken as one on redeclaration, on a
  definition outside the class and on overriding ([dcl.fct]/1, [basic.link]/11, [class.virtual]/8), and `const
  int main()` ran; `struct S { } const;` without a declarator was accepted ([dcl.type.cv]/1); a parameter of
  array type through a typedef-name (`typedef int A[2]; void f(A a);`) was not adjusted to a pointer
  ([dcl.fct]/5), so `f(z)` was rejected; it stops now, as `int a[2]` does. No test of `tests/run` or probe of
  `tests/deviations` had any of these forms: every earlier outcome, message and log is unchanged.
- **[D]** (S40) A class or an enumeration defined in a for statement's init-statement, a simple-declaration
  ([stmt.pre]/1), is defined in the for statement's own block scope ([basic.scope.block]/1, [stmt.for]/1) by
  the block-scope path of `simple`, after `const` and `constexpr` too; it is a local entity of the function
  for the names of the `type_info` objects (S37's records), which Clang 21 and GCC 16 give alike
  (`Z4mainE1S`, `Z1giE1T`; a second class of one name in the function stops with S37's discriminator,
  `typeid-name-for-class.cpp`). Before S40 it stopped ("an enumeration or class defined in a for statement").
- **[I]** (S40, rewritten by S51) Constant destruction ([dcl.constexpr]/6): a literal class type of the subset has
  a defaulted destructor, or (since S51) a user-provided one declared `constexpr` ([basic.types.general]/9); before
  S51 a user-provided destructor was never constexpr, so its class was not literal. A constexpr object whose
  destruction invokes no user-provided destructor has constant destruction, no check needed; one whose destruction
  invokes a user-provided constexpr destructor stops, its constant evaluation not in the reference yet (`Consts.cxDtors`,
  section 9.2). `Env.literal` (C++ `literal`) counts a user-provided constructor declared `constexpr` that is not a copy
  constructor (the subset has no move constructor) and such a destructor; S40's "user-provided ones never" holds for
  those not declared `constexpr`, and every class literal before stays literal (`Formal/ConstexprFn.lean`'s
  `literal_mono`), so `constexpr S s(1);` with a constexpr constructor passes the check and stops at its call.
- **[I]** (S40) [dcl.constexpr]/6's "shall be initialized" is read with [expr.const.init]/5: a constexpr
  variable has an initializer, or is of a class type (or an array of one) whose default-initialization
  initializes it, const-default-constructible ([dcl.init.general]/7): `class C { int a = 2; }; constexpr C
  k;` runs, as both compilers accept it, while `constexpr pixel origin;` ([dcl.constexpr]/6's example) and
  `constexpr int i;` are ill-formed. A scalar of a constexpr object that its initialization does not write is
  read as zero (`constCell`): const-default-constructibility and aggregate initialization leave none
  uninitialized in the subset.
- **[D]** (S40) Bugs of earlier steps found and fixed: a block variable with static storage duration whose
  constant initializer reads an automatic variable usable in constant expressions (`const int k = 4; static
  const int m = k;`, since S20) was initialized at the program's start by reading that variable, which did
  not exist yet: undefined in both tools; its values are now written as literals (`Env.foldInit`, C++
  `foldInit`; `constexpr-block-static-copy.cpp`). A for statement whose init-statement has two
  init-declarators (`for (int i = 0, j = 1; ...)`) ran its declarations in a scope of their own in the
  reference's machine, so the loop read destroyed variables (undefined; the C++ machine was right;
  `for-init-declarators.cpp`). A cast in C-style or functional notation that casts away constness (`(int*)&a`
  for a `const int a`), a const_cast ([expr.cast]/4), was called ill-formed ("cannot convert"); it stopped
  (`later-cast-away-const.cpp`) until S42, which runs it (`cast-away-const.cpp`, below). No test of `tests/run`
  or probe of `tests/deviations` had any of these forms.
- **[D]** (S42) const_cast ([expr.const.cast]) and casts in C-style and functional notation ([expr.cast]/4,
  [expr.type.conv]/2). Parsed as `CastKind.const` (C++ `EKind::ConstCast`); `reinterpret_cast` stops ("a
  reinterpret_cast is not in the reference yet"). `Elab.constCast` (C++ `Sema::constCast`): /1, the result an
  lvalue for an lvalue reference type, otherwise a prvalue after the lvalue-to-rvalue, array-to-pointer and
  function-to-pointer conversions, "no other conversion shall be performed explicitly using const_cast" (to `int`,
  an enumeration or a class, from `nullptr` or `0`, between types that are not similar: ill-formed with the rule in
  the message); /3 by the qualification-decompositions of [conv.qual] (`Overload.constCastable`: similar object
  pointer or pointer to data member types; in the subset, without arrays of unknown bound and pointers to arrays,
  similar types have the same levels, `P^1_i` the same as `P^2_i`), so `const int* const*` to `int**` and `int**`
  to `const int**` (which no implicit conversion performs); /4 for `const_cast<T2&>` of an lvalue; rvalue
  references stop (the parser's "an rvalue reference"). /6 (the definition of casting away constness) is
  `Overload.castsAwayConst`, written once from [conv.qual]'s decompositions and `qualConv`, and /7 for references
  through pointers (`castAway`); the comment that cited /8 for it was this draft's /6. It finds every cast the
  definition before S42 found (`castsAwayConst_of_old`) and also those that add a const below a level without one
  (`int**` to `const int**`, a qualification conversion only with `const` at every level above, [conv.qual]/3).
  [expr.cast]/4's interpretations, in order (`castExpr`, C++ `Sema::castExpr`): a cast that casts away no
  constness is elaborated by `staticCast`, today's code with S40's stop removed, so as before
  (`castExpr_not_away`; the const_cast interpretation, which applies to some of them, gives the same pointer
  value or object); one that casts away constness is a const_cast if /3 or /4 applies, never a static_cast
  ([expr.static.cast]/1), else a static_cast followed by a const_cast: the static_cast to the target with the
  operand's const added at each level (`Overload.addConstOf`), with its diagnostics and [expr.cast]/4's
  inaccessible bases (`(D*)pcb` from `const B*`, `(D&)cb`, `(B&)cd` through a private base, `(int*)pcv` from
  `const void*`, `(int B::*)p` from `const int D::*`; through an ambiguous or a virtual base ill-formed: "the
  interpretation that appears first in the list is used, even if a cast resulting from that interpretation is
  ill-formed"), then the value or object unchanged with the target's type; a conversion no static_cast performs is
  a reinterpret_cast, or one followed by a const_cast, where [expr.reinterpret.cast] lists it (`reinterpretable`:
  between object pointers, /7, and function pointers, /6, /8; between pointers to data members, /10; a pointer or
  `std::nullptr_t` to an integral type of at least a pointer's size, /4; an integral or enumeration type to a
  pointer, /5), which stops ("a cast in C-style or functional notation that is a reinterpret_cast"). [I] The
  intermediate type is the only one the subset can write: the example's two interpretations as a static_cast
  followed by a const_cast need conversion functions, outside the subset. [I] A const_cast of a bit-field lvalue
  to a reference type stops: /4 converts "an lvalue of type T1" and neither it nor [class.bit]/3 says whether the
  result is a bit-field or what a reference to non-const naming it is; Clang and GCC reject it (candidate Core
  issue; no test can live in `tests/run`). [I] (S42, rewritten in S43) A cast in C-style or functional notation
  to a reference to a non-const type that a static_cast followed by a const_cast performs by binding a temporary or
  an rvalue stops ("as a static_cast to a reference to const followed by a const_cast, of an rvalue or binding a
  temporary ... CWG 2878"): by the letter of [expr.cast]/4 `(int&)1` and `(S&)CS{1}` are well-formed (the static_cast
  to `const int&` and `const S&` is the only intermediate type that works, so /4's ambiguity rule does not apply), the
  result an lvalue referring to a const temporary, and so is `(int&)l` for a `long l`, a temporary before the
  reinterpret_cast interpretation; but CWG 2878 (open, "C-style casts to reference types": its `(B&)f()` is our
  second form) asks EWG whether "static_cast, then const_cast" is the right model there, and Clang and GCC reject
  the first, Clang the second, both reinterpret the third (catalogue `cstyle-cast-reference-temporary`,
  `cstyle-cast-reference-const-prvalue`; `later-cast-ref-temp-cstyle-reinterpret.cpp`). Bugs of
  earlier steps found and fixed, in both tools: casts in C-style and functional notation that are only
  reinterpret_casts were called ill-formed ("cannot convert"): `(long*)&i`, `(long)&i`, `(S*)&i`, `(int*)1`, an
  enumeration to a pointer, `(long)nullptr`, between pointers to data members of different types and between
  pointers to unrelated incomplete classes; they stop now (`later-cast-reinterpret-*.cpp`); `(const int**)q` for
  `int** q`, a const_cast by /6, was called ill-formed and runs (`cast-away-const-two-levels.cpp`).
- **[D]** (S43) Casts to reference types that bind a temporary ([expr.static.cast]/5, [expr.cast]/4,
  [expr.type.conv]/2). `static_cast<T&>(E)` that does not bind directly is `T t(E);` (`staticCast`, C++
  `Sema::staticCast`): the binding of `bindRefWith` with `RefUse.cast` (user-defined conversions as
  [dcl.init.ref]/5.4.1), whose temporary is the full-expression's, a const object ([dcl.init.ref]/5's `cv1 T4`,
  `TExpr.constObj`), the result an lvalue designating it; one that binds directly is the operand's glvalue as
  before (`bindRefWith_cast_direct`). A reference to non-const that does not bind directly is ill-formed with
  today's message (`static_cast<int&>(1)`), so is /2's prvalue of a base class without a converting constructor
  (`static_cast<const D&>(B{1})`, now through /5). In C-style and functional notation the same through `castExpr`,
  with the stop of the [I] above. Functional notation with a braced-init-list to a reference type (`CR{1}`, `CS{}`)
  is [dcl.init.list]/3.9 (from the one element if the referenced type is reference-related to its type, without
  narrowing) or /3.10 (a prvalue of the referenced type copy-list-initialized and bound; `RefUse.cast`), as the
  arguments of S6 (`elabArg`) are; the variable `const S& r{1};` for an aggregate `S` is /3.10 too (before S43
  called ill-formed, a bug). `dynamic_cast<B&>` to a base class now gives the operand's glvalue converted, not
  `*&` of it (the same evaluation), so that [class.temporary]/6 can tell it from `*&x`.
- **[D]** (S43) [class.temporary]/6's forms (`extendRoots`, C++ `Sema::extendRoots`): a temporary materialization
  conversion (`temp`, `constObj temp`), member access with `.` and base class subobjects, subscripts of an array
  operand, `.*` with a pointer to data member, a comma's right operand (its left operand stays in place, evaluated
  first), either operand of a glvalue conditional (a temporary ID each; only the evaluated one is created), a
  static_cast or const_cast (the operand's glvalue, with `base`s), a dynamic_cast to a base class (`base`s) or to
  another class (`dynCastRef`), and a cast or functional notation with a braced-init-list materializing a temporary
  of its own (`temp`). Not `*&` (`deref (addr _)`: `const int& r = *&static_cast<const int&>(1);` dangles,
  `ub-cast-ref-temp-indirection.cpp`); a static downcast stops (the [I] on aggregate initialization above). On the
  forms before S43 the same temporary is found, in the same place (`extendRoots_old`).
- **[I]** (S43) [class.temporary]/6: the temporary a cast or functional notation materializes for the invented
  variable `t` of [expr.static.cast]/5 or [expr.type.conv]/2 is extended by a reference bound to the result, also
  where the prvalue comes from a standard conversion (`static_cast<const long&>(1.5)`, `(const long&)i`) or a
  user-defined one (`static_cast<const T&>(S{3})` extends the `T`, not the `S`): the glvalue was "obtained through a
  temporary materialization conversion", as the paragraph's example `static_cast<const int&>(0)` and its note
  `(const int&)1` read it, though the operand is no glvalue for the cast bullet and `t` is itself a reference whose
  temporary would persist "for the lifetime of the reference" `t`, a lifetime the draft does not give. CWG 2666
  (drafting) proposes exactly this reading for the user-defined case; Clang and GCC extend all of them.
- **[D]** (S43) [expr.cond]/5: "glvalues of the same value category and the same type" give that category, so two
  xvalues of a non-class type give an xvalue (`condGlvalue`), a bit-field if one is, their const combined (/4.2);
  before S43 they gave a prvalue, a bug of S5: `const int& r = g ? S{1}.v : S{2}.v;` bound a new temporary and
  `S{1}` was destroyed at the end of the full-expression (exit 16 for Clang's and GCC's 61, `cond-xvalue-int.cpp`).
  The other forms probed (a comma with an xvalue right operand, two bit-field xvalues, an argument) gave the right
  results. Lvalues and class xvalues are unchanged (`condGlvalue_lvalue`, `condGlvalue_class_xvalue`).
- **[I]** (S43) GCC 16 destroys at termination the temporary of the operand of a conditional at namespace scope
  that was not evaluated (`const int& r = g ? S{5}.v : S{6}.v;` prints `6` too, a never-constructed object); the
  catalogue's probes observe exit statuses only, written before termination, so it is recorded here, not
  catalogued. GCC also does not extend through a dynamic_cast (`dynamic-cast-lifetime-extension`) and binds a
  temporary for `CR{i}` (`functional-braced-reference-temporary`); GCC accepts the mem-initializer and default
  member initializer forms (probes 2 of `meminit-reference-temporary`, `dmi-reference-temporary`).
- **[D]** (S44) The reference downcast ([expr.static.cast]/2) is a node of its own, `TExpr.downcastRef d n p` (C++
  `TK::DowncastRef`), a pointer node used as `deref (downcastRef d n (addr e))` exactly where S43 had `deref (downcast d
  n (addr e))`, produced only by `staticCast`'s reference case and so by the casts built on it (C-style and functional
  notation, `castExpr`; a const_cast's operand); the machine evaluates it as the pointer's downcast of the operand's
  address (`evalR_downcastRef`: the same message, [expr.static.cast]/10's, as before), the sequencing step and
  `TExpr.kids` treat it as `downcast`, and constant evaluation has no case for either. [class.temporary]/6's cast bullet
  ("to its complete object") makes `extendRoots` give it its operand's temporaries (`extendRoots_downcastRef`), while
  `*static_cast<D*>(&x)`, `deref (downcast _ _ (addr _))`, extends nothing (`extendRoots_downcast_ptr`;
  `ub-temp-extend-downcast-pointer.cpp`). `Extended.unsure`, which had no other producer, is gone with its three stops
  (`boundTemp` is a `Bool`), so a reference downcast of a temporary is extended by a reference variable
  (`temp-extend-downcast.cpp`, `temp-extend-downcast-forms.cpp`: C-style notation, under a const_cast, at namespace
  scope, bound to an aggregate's reference member) and ill-formed in a return statement, a mem-initializer and a
  default member initializer (`ill-temp-extend-downcast-return.cpp`). A downcast of a temporary that is not a base
  class subobject of the target class is undefined as before (`ub-temp-extend-downcast-not-derived.cpp`). GCC does not
  extend the complete object when the cast's result is converted to a base class again or a member of it is bound
  (`downcast-lifetime-extension`) and extends through `*static_cast<const D*>(&x)`
  (`pointer-downcast-lifetime-extension`).
- **[D]** (S44) Reference members bound to temporaries in aggregate initialization ([class.temporary]/6, its second
  note, [dcl.init.aggr]/5): `bindRefOf` with `RefUse.member` binds a temporary as `RefUse.cast` does (the
  full-expression's temporary, `constObj (temp _ _)`, a const object by [dcl.init.ref]/5's `cv1 T4`, or the glvalue of
  an xvalue or a cast's lvalue that designates a temporary), so the aggregate's value says nothing of the lifetime: the
  owner of the aggregate object decides it in semantic analysis. `extendInits` (C++ `Sema::extendInits`) walks the
  initializations of an object of a type: at the path of a reference member (`Layouts.typeAt`) the address of a glvalue
  in which `extendRoots` finds the temporaries, replaced by `TExpr.extend` with fresh IDs (`extendRoots_ids`,
  `extendRoots_ids_nodup`); elsewhere the value of the subobject, entered only where it initializes the subobject in
  place (`extendObject`: a class prvalue's initializations `build`, either operand of a prvalue conditional, a comma's
  right operand, [dcl.init.general]/16.6.1), never a constructor's arguments, a default member initializer's
  full-expression (`inThis`) or another expression; and `extendRoots` gives each temporary it extends to the same walk
  (its `ExtendSub`, `ExtendSub.keep` for the questions that only ask whether one is found), so lifetime extension
  "applies recursively to such a member's initializer" (the note's `const S& s = S{1};`,
  `temp-extend-aggregate-note.cpp`, `temp-extend-aggregate-note-nested.cpp`). The owners: a variable (`elabVar`'s
  aggregate case, at namespace, block and class scope and for block variables with static storage duration; its
  reference case for the temporary it extends), which owns them as a reference owns its temporaries (MODEL 9.1); the
  return statement, which is ill-formed if the walk finds one ([stmt.return]/6, `bindsTemp`, replacing `Env.inReturn`,
  below); a mem-initializer and a default member initializer ([class.base.init]/8, /13, `initsBindTemp`; the [I]
  below); a by-value parameter and the exception object, which stopped (S45: they own them, below); and nothing else, so in an
  aggregate temporary no reference extends the temporary stays the full-expression's, destroyed after the aggregate
  temporary ([class.temporary]/4; `temp-extend-aggregate-not-extended.cpp`), and `T{M{1}}.m` extends nothing
  (`.m` names a reference member, which is not a form of /6: `ub-temp-extend-aggregate-member-dangling.cpp`). The walk
  leaves every initialization of before S44 unchanged (`extendInits_plain`). Narrowing of the conversion to the
  temporary's type is ill-formed ([dcl.init.list]/3.4's example, /7), and a braced initializer of a reference member is
  [dcl.init.list]/3.9 or /3.10 as for a reference variable (explicit constructors not selected,
  `ill-temp-extend-aggregate-explicit.cpp`). No event, read or schema field.
- **[I]** (S44) [class.base.init]/8 and /13: "a temporary expression bound to a reference member" is read as any
  reference member the mem-initializer or default member initializer initializes, the member's own reference members
  and those of its subobjects included (`U() : t{M{1}}`, `U() : t(T{M{1}})`, `T t{M{1}};` as a default member
  initializer), not only the member it names: by /6 the temporary would persist for the reference's lifetime, the
  constructed object's, which no implementation gives it. Clang rejects the braced mem-initializer and accepts the
  others; GCC accepts all of them (`meminit-reference-temporary` probe 3, `meminit-aggregate-prvalue-reference-temporary`,
  `dmi-aggregate-reference-temporary`).
- **[I]** (S44) [class.temporary]/11: the temporary a block variable's reference member binds is created during the
  variable's initialization and destroyed after the variable, before the objects of the block declared earlier, as a
  reference variable's is and as [basic.start.term]/4's deemed construction orders it for static storage duration (its
  example destroys the elements of `a` before the `BTemp` temporaries); /11's "created before the temporary is created"
  is not defined for an object and the temporaries of its own initialization (candidate Core issue). Clang agrees; GCC
  destroys the temporary before the variable (`aggregate-reference-member-destruction-order`), so the tests of
  `tests/run` use aggregates without destructors at block scope.
- **[D]** (S44) Aggregate prvalues initialize their result object in place, so a variable initialized by one (`T t =
  T{M{1}};`), a member copy-initialized from one (`U u{T{M{1}}, 2};`), by the operand of a prvalue conditional or by a
  comma's right operand extends the temporaries its reference members bind; Clang does not extend the first two
  (`aggregate-prvalue-lifetime-extension`), GCC not the conditional nor an aggregate temporary through a comma
  (`aggregate-conditional-lifetime-extension`), and neither extends through a prvalue comma
  (`aggregate-comma-prvalue-lifetime-extension`). A return statement's constituent references bound through them are
  ill-formed, which Clang and GCC accept (`return-reference-member-temporary-prvalue`).
- **[D]** (S44) Bugs of earlier steps found and fixed, in both tools: (1) [stmt.return]/6 was applied through
  `Env.inReturn` to every reference member bound to a temporary in the operand of `return {...}` or `return T{...}`, so
  `return T0{id(T0{M{1}}.m)};` was called ill-formed, though the returned object's member binds the lvalue `id` returns
  (since the first step; `return-aggregate-reference-member-lvalue.cpp`); the walk of the returned object's own
  reference members replaces it. (2) A reference member's braced initializer was always the one element bound:
  `W x{{M{1}}};` for `const T0& w` was called ill-formed ("cannot convert between different classes") and `I d{{}};`
  ("a reference is initialized from one expression"); [dcl.init.list]/3.10 binds a temporary copy-list-initialized from
  the list (`temp-extend-aggregate-list-class.cpp`, `temp-extend-aggregate-scalar.cpp`). (3) [dcl.ambig.res]/1: `Q
  q(M{1});`, a type name followed by a braced-init-list after a declarator's `(`, was taken for a parameter-declaration
  and called ill-formed ("expected ')'"), at namespace and block scope, for block statics and members
  (`Parse.startsParams`, `braceCastAt`; `dcl-ambig-res-brace-cast.cpp`); since S47 part of the trial parse
  `couldBeParams` ([D] (S47) on [dcl.ambig.res]/1 below).
- **[D]** (S45) Owners of temporaries that are not declarations ([class.temporary]/6, [expr.call]/7, [except.throw]/3):
  a by-value parameter's initialization (`Env.paramValue`, at every argument conversion: `argStd`, `argConv`,
  `Arg.ofR`, `callArgs`, so functions, member functions, constructors, inherited constructors, operator calls and
  assignment operators) and the exception object's (`TExpr.throwE`'s) are walked by `ownedExtends` (C++
  `Sema::ownedExtends`): S44's `extendObject` with automatic storage duration, each temporary its reference members
  and those of its subobjects bind, recursively, replaced by `TExpr.extend`, which the machine gives to the object
  (section 9.1). [class.temporary]/6's first exception, "A temporary object bound to a reference parameter in a function
  call persists until the completion of the full-expression containing the call", is about a parameter of reference
  type; a reference member of a parameter of class type is not a reference parameter, so the rule's opening sentence
  applies: "persists for the lifetime of the reference", the parameter's. The analysis of an expression returns no
  `Env`, so the walk can record neither a const object (`Env.addExtended`) nor the IDs it draws: a const object among
  them ([dcl.init.ref]/5's `cv1 T4`) is marked in the tree, `TExpr.constObj` around its `extend` (`Env.extendsInTree`,
  set by `ownedExtends` only), and the IDs are replaced at the end of translation by fresh ones from `Env.nextTemp`
  (`numberExtends` in `Elab.finish`: every `extend` below an argument of a call, `call`, `mcall`, `ctor`, `inherit`, or
  below a throw-expression's operand, in the order of the tree; an expression contains no declaration, so every `extend`
  there is an owner's, and a declaration's is never below one), so that they are distinct from each other and from
  every declaration's, whose IDs `Program.constObjs` and constant evaluation use (`temp-extend-aggregate-parameter-const.cpp`:
  a non-const temporary of an argument beside a reference variable's const one). The C++ tool draws them from its counter
  where the walk runs (its analysis keeps state), with the same marks; nothing compares the IDs of the two tools. A
  mem-initializer `c(T0{M{4}})` initializing a member by a constructor binds the reference member of the constructor's
  parameter, not one of the class being initialized, so [class.base.init]/8 does not apply (`extendObject` does not enter
  a constructor's arguments; `temp-extend-aggregate-parameter-ctor.cpp`). Narrowing and explicit constructors are
  checked as for an aggregate variable (`ill-temp-extend-aggregate-parameter-narrowing.cpp`, `-explicit.cpp`). Constant
  evaluation is unchanged: a call of the program's functions and a throw-expression are not constant (`whyNot`), and
  `reachedExtends` enters neither a call's arguments nor a throw-expression. A program without such an argument or
  exception object elaborates as before (`Formal/ParamExt.lean`: `ownedExtends_nil`, `paramValue_nil`). No event, read or
  schema field.
- **[D]** (S45) The policy entry of [expr.call]/7 (`ParamEnd.itanium`): a parameter of a class with a reference member, of
  its own or of a subobject (`hasRefMember`: a cell of reference type), is destroyed at the end of the full-expression
  containing the call too, not when the function exits. Clang 21 and GCC 16 destroy the temporary such a member binds at
  the end of the full-expression (`h(f(T0{M{1}}))` prints `fh1` with both; with the old entry, under which the parameter
  of a class with a trivial destructor ends when its function exits, the temporary would have been destroyed when `f`
  exits, `f1h`). On the Itanium C++ ABI such a class, if trivially copyable, is passed in registers: the callee's
  parameter is a copy of a temporary of the caller's ([class.temporary]/3), whose member binds the temporary, which the
  caller destroys at the end of the full-expression; the entry gives that observable behaviour without modelling
  /3's copies. Only a read of such a parameter through a pointer after its function returned tells the two apart
  (undefined in their binaries, defined here); no program of `tests/run` or probe does (the snapshot of both tools is
  unchanged on every program but the two this step lifts), and tests must not. `Formal/ParamExt.lean`:
  `paramAtEnd_old`, `paramAtEnd_no_ref`, `paramAtEnd_not_class`.
- **[D]** (S46) The policy's second choice of [expr.call]/7, `ParamEnd.atExit` (`--param-end exit` of both tools):
  every parameter is destroyed when its function exits (`paramAtEnd` false for every type, recorded per parameter as
  before; the machine follows the record), in the reverse order of the parameters' construction, each just before the
  temporaries its reference members bind (S45's `State.ownedBy`, `endParams`); for an inherited constructor when the
  initialization by it ends (`inheritInto`). Either choice is an execution the draft allows. `run.py` checks a
  program's outcome under it against its line `// expect param-end exit:` (and `// expect param-end exit rtl:`), and
  `agreement.sh` compares both tools under it on `param-end-*.cpp`, `temp-extend-aggregate-parameter*.cpp` and every
  program with that line. Bug found and fixed in both machines: `endParams` ended a parameter's lifetime without its
  destructor, which the default choice never reached (a parameter destroyed when its function exits had a trivial
  destructor): `g(f(P{3}))` never destroyed `P` under the new choice (`param-end-dtor.cpp`). `Formal/ParamExt.lean`:
  `paramAtEnd_atExit`, `paramAtEnd_default`, and S45's three restated for `itanium`.
- **[I]** (S46) [expr.call]/7's "when the function ... exits ([stmt.return], [except.ctor], ...)" and [except.ctor]/2's
  order on an exit by an exception: "The objects are destroyed in the reverse order of the completion of their
  construction", so a temporary of a later argument (under `--order ltr`) is destroyed before an earlier parameter,
  whichever choice. A parameter whose lifetime ends when its function exits records where among the full-expression's
  temporaries its initialization completed (`State.paramPos`, C++ `paramPos`), and an exception that ends the call (the
  body, or the initialization of a later parameter, which the function never entered) gives it, with the temporaries
  it owns, back to the full-expression there (`unwindParams`, C++ `unwindParam`), whose cleanup destroys every object in
  /2's order; before S46 the machine destroyed such a parameter first, which under the new choice gave `352` for `532`
  (`param-end-exception-later-parameter.cpp`, `param-end-exception-body.cpp`,
  `param-end-exception-reference-member.cpp`: the same outcome under either choice). Under `itanium` such parameters
  have trivial destructors and own no temporaries, so only the ends of their lifetimes move (no program observes it:
  the snapshot is unchanged). Candidate Core issue: for a parameter destroyed when its function exits via an exception,
  /2 orders it after a temporary created after it in the caller's full-expression, which "when the function exits"
  does not.
- **[I]** (S45) [class.temporary]/11: the temporary a parameter's reference member binds is destroyed just after the
  parameter, the end of its lifetime the reference's, so before a temporary created after it within the parameter's
  initialization (`f(T2{M{1}, X{2}.v})` destroys the parameter, the `M`, then the `X`): /11's first sentence orders the
  parameter before the `X` (initialized before it), and the `M`, a temporary whose lifetime is extended, is not among
  the objects it orders; /6 ends it with the reference. Clang and GCC destroy the `M` as a temporary of the
  full-expression, after the `X` (`parameter-reference-member-temporary-order`, their bug). Where no temporary is created
  after the extended one within the parameter's initialization, the orders agree (`tests/run`).
- **[D]** (S45) The exception object's: the temporary persists to the exception object's last point of potential
  destruction, the exit of the last active handler other than by rethrowing ([except.throw]/4). Clang 21 and GCC 16
  destroy it at the end of the throw-expression's full-expression, before any handler, and the member dangles in the
  handler (`exception-object-reference-member-temporary`, five probes: by reference, by copy, `...`, a rethrow, a member
  aggregate and a base class; their bug); so `tests/run` has only programs that do not observe its end
  (`temp-extend-aggregate-exception-object.cpp`) or where the exception leaves its initialization (`-init.cpp`). When no
  handler is found (`std::terminate`, the exception object never destroyed), GCC destroys the temporary before
  `std::terminate` and Clang not (probed with output written unbuffered by `write`; not catalogued, since a probe sees
  only exit statuses and both abort).
- **[I]** (S34) `before` collates the names byte by byte (`std::type_info::before` in the header), as
  libstdc++ does for names of types with external linkage; libc++ on arm64 Darwin compares the addresses of
  the names of types with external linkage, so tests show only that it is irreflexive and asymmetric
  (`typeid-before-hash.cpp`). `hash_code` is FNV-1a of the name, unspecified; tests compare it only for
  equality. `operator==` is identity, one object per type.
- **[D]** (S34) The machine ([expr.typeid]/3, /4, [class.cdtor]/5; `TExpr.typeidDyn`, `Eval.typeidClass`, C++
  `Machine::typeidClass`): the pointer evaluated; for /3's form its null pointer value evaluates the
  throw-expression semantic analysis decided (`Program.badTypeid`, `throw std::bad_typeid()` by the class's
  keys where nothing is accessible, as `Program.badCast`, in `excClasses`: `typeid-null.cpp`,
  `terminate-typeid-null.cpp`; `p[0]` is the undefined subscript, `ub-typeid-subscript-null.cpp`); otherwise
  S22's checks of `dynCastPtr` with typeid's messages: an object of the operand's class
  (`ub-typeid-dead.cpp`: [basic.life]/8's bullet for typeid), in the lattice of an object under construction
  or destruction the innermost one, [class.base.init]/18 (`ub-typeid-base-init.cpp`), [class.cdtor]/5 when the
  static type is neither its class nor a base of it (`ub-typeid-cdtor.cpp`, the example's `typeid(*a)`), and
  S22's [I] for a sibling subobject; then the class of the record of the dynamic type, which during
  construction and destruction is the constructor's or destructor's class (`typeid-cdtor.cpp`: the example's
  `*this` and `*v`, a default member initializer, a mem-initializer and functions called from constructors
  and destructors), and that class's object. Proved: the exception matches handlers of `std::bad_typeid` and
  `std::exception` (`badTypeid_matches_self`, `badTypeid_matches_base`).
- **[D]** (S34) `==` and `!=` on an operand of a class with a member `operator==` (replacing S33's stop) by
  [over.match.oper]/3 (`eqOperator`, C++ `Sema::eqOperator`): the member candidates of a search for
  `operator@` in the scope of the left operand's class; the rewritten candidates of /3.4, for `!=` the
  member `operator==`s of `x == y` that are rewrite targets with first operand `x` (/4: no corresponding
  `operator!=` in the class), and for both the synthesized candidates with reversed parameters of those of
  `y == x`; overload resolution with the tie-breakers of [over.match.best.general]/2 for rewritten and
  reversed candidates (`Overload.rewriteTie`, `betterOperator`; proved asymmetric, and a rewritten candidate
  never better than one that is not with the same sequences: `rewritten_not_better`); a rewritten candidate
  returns bool (/10) and `!=` by one is `!(x == y)` or `!(y == x)`. The call is `TExpr.opCall rev call seq`
  (C++ `TK::OpCall`): [over.match.oper]/2's operands sequenced as the built-in operator's, unsequenced for
  `==` and `!=`, so the sequencing step writes the policy's order and the machine evaluates the object or
  the argument first by it (`typeid-order.cpp`, `// expect rtl:`; Clang evaluates the left operand first,
  GCC the right). **[I]** The non-member candidates, unqualified lookup of `operator@` and argument-dependent
  lookup, are empty in the subset without being searched: no program can declare an operator function other
  than `operator=` (they stop) and the implementation's headers declare only members; the built-in
  candidates are empty for an operand of class type without a conversion function ([over.built]:
  `ill-typeid-compare-int.cpp`). Programs' own operator functions still stop.
- **[D]** (S33) The implementation's headers (DESIGN.md component 12): `<typeinfo>` and the internal
  `<__kijun/exception>` it includes, written in the subset, the same in every dialect, with an include guard.
  The parser and semantic analysis treat their tokens and classes differently only here: [namespace.std]/1's
  stop does not apply to a namespace-definition of `std` whose identifier is of the implementation's origin
  (`Parse.stdStop`; `Formal/Headers.lean`: `stdStop_program`, unchanged for the program's tokens); a
  namespace-definition of the implementation's origin not at global scope, or in a linkage-specification, is
  [using.headers]/3's header included inside a declaration, diagnosed (`ill-typeinfo-in-namespace.cpp`; in a
  function body or a class the namespace-definition is ill-formed anyway, `ill-typeinfo-in-function.cpp`); the
  noexcept-specifier `noexcept` without an operand is accepted on member functions and constructors of the
  implementation's origin (`Parse.implNoexcept`, `MethodDef.noexcept`), giving a non-throwing exception
  specification (`Program.nothrowFns`, `TFun.nothrow` by the sequencing step, [except.spec]/1, /2), and so
  is the member `operator==` of `type_info` (a member function no expression calls); a class whose class-key
  is of the implementation's origin is the implementation's (`ClassDef.impl`, `Env.implClasses`), and its
  member functions, implicitly declared ones included, are the library's (`Env.implFun`).
- **[D]** (S33) [except.spec]/5: a member function that overrides a virtual function with a non-throwing
  exception specification and is not deleted has one too: in the subset only a destructor or a function
  declared `noexcept`, which a program cannot write yet, so a program's overrider of `what()` is ill-formed
  (`ill-typeinfo-override-throwing.cpp`; Clang and GCC agree) and one with `noexcept` stops at it
  (`later-typeinfo-override-noexcept.cpp`). Destructors overriding `~exception()` are non-throwing, as every
  destructor of the subset is.
- **[I]** (S33) What the header leaves out of the draft's synopses, and how each use stops:
  - `constexpr` on every member ([exception], [bad.cast], [bad.typeid], `type_info::operator==`): the subset
    had no constexpr function (S40 added none); since S51 it has, but the header's members stay undeclared
    `constexpr` (out of S51's scope: their constant evaluation needs the machine's constant mode, DESIGN.md
    component 7), so this [I] holds as written, `type_info::operator==`'s constant evaluation the reference's (S50). Wherever the subset finds an expression is not a constant expression, or a
    variable's initialization dynamic, and the expression calls a function of the implementation's library
    (`Env.constImpl`, `Env.classify`: enumerator values, bit-field widths, case labels, a static data member's
    initializer, a const integer variable's, narrowing, the initialization of a variable with static storage
    duration), the draft could find otherwise and the program stops ("the constant evaluation of a function
    of the implementation's library ...": `later-typeinfo-const-init.cpp`, `-static-local`, `-derived-global`);
    programs that use the header's classes only at run time run. Clang 21 with libstdc++ does not evaluate
    `std::bad_cast().what()` in a constant expression (a missing feature of the compiler and library pair,
    P3068's constexpr exceptions), so no test narrows through one.
  - (S34) `type_info::name`, `operator==`, `before` and `hash_code` are defined in the header, in the
    subset (above: `__name`, identity, byte by byte, FNV-1a), so a call of one runs (`typeinfo-name-uncalled.cpp`,
    `-before-`, `-hash-code-`, `-eq-`, `-ne-uncalled.cpp`, before S34 `later-typeinfo-*.cpp`); the stop for a
    function of the library its headers do not define stays for any other (none today); `hash_code`'s
    `size_t` is the target's `unsigned long`. The logs of the programs that include `<typeinfo>` gained the
    events of those bodies (their block scopes and local variables), nothing else. `type_info`'s destructor
    is defined in the header, so the class is complete and polymorphic, of the Itanium size
    (`typeinfo-sizes.cpp`); it has no constructor but its deleted copy constructor, so no program creates one
    (`ill-typeid-copy.cpp`, `-assign.cpp`).
  - The special members of `exception` are user-provided in the header (the draft declares them; whether a
    library's are defaulted is unspecified, [member.functions]); `bad_cast`'s and `bad_typeid`'s are implicitly
    declared ([exception]/2), recorded as potentially-throwing as every implicitly declared constructor and
    assignment operator of the subset is (S23's [I]).
  - **[I]** After `<typeinfo>` alone a program may name `std::exception`: [bad.cast]'s and [bad.typeid]'s
    synopses define their classes with the base class `exception`, so the header declares that class
    ([res.on.headers]/1); tests rely on nothing else a header includes. `what()` returns "std::exception",
    "std::bad_cast" and "std::bad_typeid", the strings of libstdc++ and libc++ (implementation-defined,
    [exception]/6, [bad.cast]/2, [bad.typeid]/2).
Exceptions (S23; MODEL 9.1 for the machine):

- **[D]** Syntax ([except.pre]/1, [expr.throw]): a try-block is a statement, its compound-statement a
  block, and a handler-seq of one handler or more; each handler is one block scope with its compound-statement
  ([basic.scope.block]/1), so `catch (int e) { int e; }` redeclares `e` (`ill-except-handler-redeclared.cpp`).
  An exception-declaration is a type-specifier-seq with a declarator or an abstract-declarator, read as a
  parameter is (an array bound included; `&&`, an rvalue reference, is ill-formed by [except.handle]/1, a
  parenthesized declarator not in the reference yet), or `...`. A throw-expression is an
  assignment-expression: an operand of `?:`, of `,`, of an initializer-clause, never of a unary or binary
  operator (`ill-except-throw-operand.cpp`); its operand is absent where what follows cannot begin an
  expression. `try` before a function body, a function-try-block, is not in the reference yet.
- **[D]** [except.pre]/3: the compound-statements of a try block and of its handlers are control-flow-limited
  ([stmt.label]/3): a case or default label in them whose switch statement is outside is ill-formed
  (`Env.limited`, `ill-except-case-in-try.cpp`, `ill-except-default-in-handler.cpp`); `break`, `continue`
  and `return` leave them, destroying their variables (`except-pre-break.cpp`, the example's `goto lab`).
- **[D]** A throw-expression with an operand (`TExpr.throwE`): the operand's array-to-pointer conversion
  (the subset has no function-to-pointer conversion), the exception object's type without top-level
  cv-qualifiers ([expr.throw]/2), ill-formed when that is an incomplete type (void included), an abstract
  class or a pointer to an incomplete type other than cv void ([except.throw]/3); for a class `T`, the
  copy-initialization of a `T` from an lvalue of type const `T`, checked by today's `copyFrom` in a context
  unrelated to `T` (no access to its members, no subobject), is well-formed ([except.throw]/5), and its
  destructor, potentially invoked, is neither deleted nor inaccessible: **[I]** in the context of the
  throw-expression ([class.dtor]/14: "the context of the invocation"; /5's "context unrelated to T" qualifies
  only the copy-initialization), so `throw S()` in a member function of `S` with a private destructor is
  well-formed (`except-dtor-private-member.cpp`), as Clang and GCC agree; and the exception object is copy-initialized from the operand by
  `convertTo` (a prvalue of the class initializes it itself). Clang and GCC check only the initialization
  performed and accept `throw S()` for a class with a deleted or private copy constructor (catalogue
  `throw-copy-initialization`, their bug: the strict reading). [I] The selected constructor is odr-used
  (/5) but its definition is not required where the throw does not call it (no diagnostic is required,
  [basic.def.odr]/12). The copy of `throw x` for a local `x` that [class.copy.elision]/1 lets an
  implementation omit is always performed, as for a returned local; tests do not observe it. Without an
  operand (`TExpr.rethrow`) it rethrows ([expr.throw]/3). The type is void.
- **[D]** A handler ([except.handle]/1, /2, /5; `THandler`): its type adjusted from an array to a pointer
  (/2), ill-formed if it denotes an incomplete type, an abstract class type, an rvalue reference, or a pointer
  or reference to an incomplete type other than a pointer to cv void (/1); a `...` handler is the last (/5).
  Its variable, named or not, is a variable entity of its block scope (MODEL.md 3): keyed `local(event)` by
  the event that declares its name, and an unnamed one, which Clang and GCC also copy into, `handler(scope)`
  by the event of the handler's block scope (a key of its own in `schema/events.schema`). Semantic analysis
  writes its initialization from the exception object ([except.handle]/15): for a class `T`, a
  copy-initialization from an lvalue of type `T` (`TExpr.caught`, the exception object or its base class
  subobject), with today's checks of the selected constructor and of the destructor, potentially invoked
  where the handler is ([class.dtor]/14); for a reference, the binding to that lvalue; for another type, the
  exception object's value converted (`TExpr.caughtValue`); for a reference to const of a pointer or
  pointer-to-member type, a temporary holding the converted value where the match converts by a conversion
  the reference cannot bind through ([dcl.init.ref]/5, `Catch.Conv.direct`).
- **[D]** The match ([except.handle]/3) is one pure module, `formal/Cxx/Sema/Except.lean` (namespace
  `Cxx.Catch`), mirrored by `src/lang/except.h`: `matchConv` of the handler's type and the exception object's
  type gives the conversion that initializes the variable: the same type (the top-level cv-qualifiers are not
  part of `Ty` at the top); an unambiguous public base class; for `cv T` or `const T&` with `T` a pointer or
  pointer-to-member type, a qualification conversion, a conversion to a pointer to void or to a pointer to an
  unambiguous public base class (then a qualification conversion), and `std::nullptr_t`. A pointer-to-member
  conversion ([conv.mem]) is not among the bullet's conversions, so `int B::*` does not match `int D::*`,
  which Clang and GCC agree with (`terminate-memptr-no-match.cpp`). `throw 0` does not match a pointer
  (`except-match-zero.cpp`, the note). The base-class part reads a table semantic analysis writes into the
  program (`Program.excClasses`, as S22's `dynClasses`): for each class thrown as an object or through a
  pointer, its base classes of which it has one subobject ([class.member.lookup]/10) that is public by the
  path that gives most access ([class.paths]/1, S22's `View.subAccess`, virtual bases included), with the first
  path of base-specifiers to it (`View.path?`). The reference builds it in `finish` from the throw-expressions
  of the program, the C++ mirror at each throw-expression (the parser's view of the bases is gone at the end,
  as S22 found); the classes are the same, the order of the lists is not, and `Formal/Except.lean` proves that
  the order does not matter. The machine never searches classes by name: `Catch.select` takes the first
  handler that matches ([except.handle]/4). Clang and GCC let `catch (B*&)` match a thrown `D*`, which the
  third bullet's `cv T` or `const T&` excludes (catalogue `catch-pointer-reference`, their bug: the Itanium
  C++ ABI matches type_info objects of the referenced type).
- **[D]** Exception specifications ([except.spec]): the subset has no noexcept-specifier, so a destructor's is
  non-throwing (/4: as specified below; /8: potentially-throwing only if a potentially constructed
  subobject's destructor is, which by induction none is), and every other function's potentially-throwing
  (/4). `Lookup.Fun.nonThrowing` gives it from the key in the table of functions, and the sequencing step
  records it in each definition (`TFun.nothrow`), which the machine reads ([except.handle]/7). **[I]** An
  implicitly-declared constructor or assignment operator whose invocations are all non-throwing is
  non-throwing by /7 and /9; it is recorded as potentially-throwing, which changes no execution: nothing it
  invokes can exit via an exception unless it is potentially-throwing itself (every user-provided function
  and every throw-expression is), and then so is the implicit one.
- **[D]** Policy (DESIGN.md component 1; `TerminateUnwind`, `--terminate-unwind itanium|full` of both tools):
  whether the stack is unwound before `std::terminate` when no handler is found ([except.handle]/8,
  [except.terminate]/2: implementation-defined), also for the initialization of a non-block variable (a
  search that finds no handler: [I] the situation of [basic.start.dynamic]/8 is read as one where no handler
  is found, as Clang and GCC treat it, rather than as "the function exits via an exception", which would
  imply unwinding its frames), and how far when the search leaves the body of a function with a
  non-throwing exception specification (unwound, partially, or not). Probes with an output written
  unbuffered (`write`, since `abort` does not flush stdio) show what Clang 21 and GCC 16 do on x86-64 Linux:
  with no handler nothing is destroyed; leaving a destructor, the objects of the functions it called are
  destroyed and its own are not; a copy constructor initializing a handler's variable that exits via an
  exception has its frames destroyed, as [except.throw]/9's "exits" says, the try block's objects having been
  destroyed before it, and nothing more ([except.terminate]/2: "the stack shall not be unwound" further). The
  default `itanium` does that (`Formal/Except.lean`: `default_uncaught`, `default_own`); `full` destroys every
  automatic object up to main's (or the initialization's) first, and the non-throwing function's own. Semantic
  analysis records the choice (`Program.unwindUncaught`, `TFun.nothrow`) and the machine follows it.
  `agreement.sh` runs the programs with `throw` or `catch` under both. `terminate-unwind-*.cpp` show both.
- **[D]** `run.py`'s expectation `terminate`: the reference's outcome is `terminate: <situation>`, and each
  compiler's binary must die by SIGABRT, its output not compared (stdio's buffers are not flushed by
  `abort`); the two tools' outputs are compared by `agreement.sh`.
- **[I]** Not accepted yet (S23): function-try-blocks; noexcept-specifiers and the noexcept operator, with
  the implicit exception specifications of [except.spec]/7 to /9 they would need (S33: only the
  implementation's headers have `noexcept`, above); `<exception>` (`std::exception` itself is declared by
  `<typeinfo>` since S33), `std::uncaught_exceptions`,
  `std::exception_ptr` and every library facility; constant evaluation of throw-expressions (no function of
  the subset is constexpr).
- **[D]** Pointers to data members between a base and a derived class (S18). `T B::*` converts
  implicitly to `cv T D::*` for a complete class `D` derived from `B` ([conv.mem]/2, then [conv.qual]):
  ill-formed if `B` is an ambiguous (`ill-memptr-conv-ambiguous.cpp`), an inaccessible
  (`ill-memptr-conv-private.cpp`) or a transitively virtual base class of `D` ([class.mi]/4: a virtual
  base class, `ill-memptr-conv-virtual.cpp`, or a base class of one, `ill-memptr-conv-virtual-base-of.cpp`),
  or `D` incomplete (`ill-memptr-conv-incomplete.cpp`; in `D`'s own member-specification outside the
  complete-class contexts too, which Clang accepts: catalogue `memptr-conversion-incomplete-class`); the
  null member pointer value converts to the null member pointer value; unions take no part ([class.union]:
  no base classes). `static_cast` converts `cv1 T D::*` to `cv2 T B::*` for a base class `B` of the
  complete class `D` with cv2 at least cv1 ([expr.static.cast]/11; Clang removes the const: catalogue
  `memptr-cast-away-const`), ill-formed unless the conversion back is valid (`ill-memptr-conv-virtual-cast.cpp`),
  and `T B::*` to `T D::*` as the implicit conversion (/4; `ill-memptr-conv-private-static-cast.cpp`); in
  C-style or functional notation both ignore the access ([expr.cast]/4: "a pointer to member of derived
  class type may be explicitly converted to a pointer to member of an unambiguous non-virtual base class
  type", and back; `memptr-conv-private-cast.cpp`), the order of [expr.cast]/4's interpretations being
  kept (only `static_cast` interpretations exist in the subset). The checks come in the order of
  `static_cast` to a derived class: completeness, transitively virtual, ambiguous, accessible
  (`Env.memPtrToDerived`, C++ `memPtrToDerived`). A cast that removes const is ill-formed in every
  notation, the subset having no `const_cast`. The undefined cases follow the [I] above.
- **[D]** Conversions to a virtual base class or a base class of one (pointers [conv.ptr]/3, references
  [dcl.init.ref]/5, copies, member access): semantic analysis records the path of base-specifiers as for
  any base, through the place of the virtual base-specifier; the machine takes that step to the shared
  subobject of the most derived object (`Layouts.canon`, [I] above), the role the Itanium vbase offset in
  the virtual table plays, after checking the record of the dynamic type of the subobject it converts
  from (`checkVirtual`): undefined if it has none, outside its lifetime and not under construction or
  destruction ([conv.ptr]/3, [basic.life]/7 for a pointer, /8 for a glvalue, `ub-vb-convert-dead.cpp`).
  For a pointer conversion it also checks the object's base class subobjects derived from the target:
  undefined if one records the construction of a class derived from it begun, its own constructor not
  yet ([class.cdtor]/3, its example: `E() : D(this)` converting E* to A* while D is not constructed,
  `ub-vb-cdtor-convert.cpp`).
- **[D]** [class.cdtor]/3 where the records do not say it, and for every class (S19, by the construction
  states of MODEL 9.1, after the records' checks above, whose messages stay): a conversion of a pointer
  (`upcastPtr`) or of a glvalue (`TExpr.member`, `TExpr.base` to a base class subobject) designating an
  object of class X to its base class B is undefined if X's construction has not started or its destruction
  has completed ([class.cdtor]/1 for a class with a non-trivial constructor or destructor: "a base class of
  an object referred to before its constructor begins" / "after its destructor finished"; /3 otherwise:
  "a conversion to a base class of an object whose construction has not started" / "... destruction has
  completed"), or if one of X's base class subobjects of a class derived from B has not started or has
  completed its destruction ("a conversion to a base class through a base class subobject whose
  construction has not started" / "... destruction has completed": `ub-cstate-convert-base-not-started.cpp`,
  `ub-cstate-convert-base-destroyed.cpp`, the base destroyed while the derived class's destruction goes
  on; for a glvalue, at the step through a virtual base class, its base class subobjects derived from it).
  /3's example's `D((C*)this)` and `X(this)` stay defined (`cstate-cdtor3-example-ok.cpp`). Forming a
  pointer to or accessing a direct non-static member of an object (`TExpr.member` to a member) whose
  construction has not started or whose destruction has completed is undefined likewise ("a non-static
  member of an object referred to before its constructor begins" / "after its destructor finished", /1; "a
  pointer to or the value of a non-static member of an object whose construction has not started" / "...
  destruction has completed", /3: `ub-cstate-member-unconstructed.cpp`, `ub-cstate-member-of-member.cpp`,
  `ub-cstate-member-destroyed-access.cpp`). [class.cdtor]/1's first example (`ub-cstate-cdtor1-example-*.cpp`,
  without `extern`, which the subset lacks: functions declared before `bobj` and defined after it) stops at
  each undefined line with /1, its well-defined lines run (`cstate-cdtor1-example-ok.cpp`). **[D]** Its
  second example (`Y() : p(&x.j)`, x of a class with a virtual base class) keeps its outcome before S19,
  the records' [basic.life]/8 ("a glvalue for an object outside its lifetime converted to a virtual base
  class"), checked first because it is the conversion of `x` to W: the draft names /1 first, but /8 makes
  the same conversion undefined (x is outside its lifetime, not under construction, and bound to a virtual
  base class), and every message of a program accepted before stays (`ub-cstate-cdtor1-example2.cpp`).
- **[D]** Not detected: [class.cdtor]/2's unspecified value of a subobject accessed during an object's
  initialization through a glvalue not obtained from the constructor's `this` (the machine reads the value
  the cells hold).
- **[D]** (S20) `E1.*E2` for a pointer to data member ([expr.mptr.oper]/2) after its checks of /4 and /6,
  whose messages stay first: the subobject `MemPtr.apply` selects is reached from the object the value
  applies to (`MemPtr.origin`: `E1`'s object, or with an `up` part the object of the member's class of
  which it is that base class subobject) through the base class subobjects of the `down` part to the member,
  and each step is checked as the member accesses of `E1.B::m` are (`checkMemPtrPath`, `stepChecked`;
  [class.cdtor]/1 for an object with a non-trivial constructor or destructor, /3 otherwise). **[I]** So
  reaching a base class's member through `.*` refers to that base class of the object ("referring to any
  non-static member or base class of the object", /1: "a base class of an object referred to before its
  constructor begins", or /3's conversion message for a class with trivial ones), as the implicit
  conversion `E1.B::m` makes does, and then to a non-static member of the base class subobject; with `up`, to
  a non-static member of the enclosing object. The result is `apply`'s (`apply_origin` in
  `Formal/MemPtr.lean`: `apply` is `origin` followed by `down` and `member`). Tests: `ub-cstate-memptr-*.cpp`
  (before a constructor begins, through a converted value to a base's member, after a member's destructor
  finished from a sibling's destructor, through a `B*` kept into a destroyed D with a value cast to B);
  `cstate-memptr-ok.cpp` (through `this` in a constructor after the member is initialized, in a destructor's
  body, from a member's destructor to one destroyed after it).
- **[D]** (S20) [conv.ptr]/3 to a transitively virtual base class: "does not point to an object whose type is
  similar to `D` and that is within its lifetime or within its period of construction or destruction". The
  lifetime part is the record's (`checkVirtual`, `checkVirtualAll`; a glvalue's, [basic.life]/8): undefined
  for a `D*` cast back from `void*` after the object's destruction (`ub-vb-convert-void-destroyed.cpp`). The
  type part is the check every conversion makes (`upcastPtr`: the pointer must point to an object of class
  `D`, cv-qualification aside): undefined for a `D*` cast from a `void*` that points to an object of an
  unrelated class (`ub-vb-convert-void-other-type.cpp`) or to an object of a class E derived from D, which is
  not D's type nor similar to it and, E not being standard-layout, is not pointer-interconvertible with its D
  subobject, so the cast leaves the pointer pointing to the E ([expr.static.cast]/12, [basic.compound]/7:
  `ub-vb-convert-void-derived-object.cpp`); a pointer to the D subobject of an E points to an object of type D
  and converts (`vb-convert-void-ok.cpp`, with `const D*` and from D's constructor and destructor). Nothing
  of [conv.ptr]/3 remains undetected.
- **[I]** [conv.ptr]/3 defines the result for a pointer to an object of the derived class: the machine
  reports undefined behavior, as the draft defines no result ([defns.undefined]), for a pointer to an
  object of another type, which only a cast from `void*` can produce, and since S46 for a pointer past
  the end of an object (`ub-base-past-end.cpp`; before, a limit: "not modelled"), as constant evaluation
  does ([expr.const.core]/2, `NotConstant.upcast`, MODEL 9.2; Clang's constant evaluator rejects it too).
- **[D]** [expr.cond]/4 (S4, `condConv`): where the second and third operands have different types,
  one of class type (a class prvalue's type includes its qualification), an implicit conversion
  sequence is attempted from each to a type related to the other: to an lvalue reference to `T2`
  for an lvalue, an rvalue reference for an xvalue, binding directly to a glvalue; otherwise, or for
  a prvalue, to `T2` for the same class at least as qualified, to `cv1 T2` for a base class `T2`,
  else to the type of the other after the lvalue-to-rvalue conversion, by any implicit conversion
  sequence, converting constructors included. Both formed, or one the ambiguous conversion
  sequence, is ill-formed; exactly one is applied, and its conversion may still be ill-formed (an
  inaccessible base). Then glvalues of one type and value category give that category (/5, xvalues
  of class type included), and prvalues of different types with a class among them are ill-formed:
  no built-in candidate of [over.built] takes a class (/6). So `b ? d : bb` is an lvalue of B, and
  `b ? cd : bb` for a const D is ill-formed, as Clang and GCC say. Before S4 operands of a base and
  a derived class were not in the reference yet, and a class with an operand converting to it by a
  constructor was called ill-formed. A prvalue result of class type is copy-initialized from the
  operand evaluated (/7), a glvalue by the copy constructor; before S4 its cells were copied
  without running a user-provided copy constructor.
- **[I]** Not accepted yet: casts to a
  reference type other than downcasts of lvalues and direct bindings, and member using-declarations naming
  member functions (using-declarations at namespace and block scope are in since S26, member
  using-declarations of other members since S27).
  Conversions of pointers to data members between a base and a derived class ([conv.mem]/2,
  [expr.static.cast]/11, [expr.cast]/4) are in since S18 (above), and virtual functions in classes with
  virtual base classes since S17 ("Virtual functions" below).

Virtual functions (S14 with single inheritance, S15 with several base classes, S17 with virtual base
classes; `virtSpecifiers`, `pureSpecifier` and `memberSpec` in `formal/Cxx/Syntax/Parser.lean`; `Virtual`,
`groupSubs`, `finalOverriders`, `resolveEntry`, `overriderTable`, `overriderConflicts`, `liftSub`,
`subBelow`, `withDynamic`, `FinalOverrider` and the overriding in `elabClass`,
`formal/Cxx/Sema/Elab.lean`; `classLayout` in `formal/Cxx/Sema/Types.lean`; `readDyn`, `setDyn`,
`upcastPtr` and the `.mcall` of `invoke` in `formal/Cxx/Eval/Machine.lean`; proofs in
`formal/Formal/Virtual.lean`):

- **[D]** (S28) A using-declaration declares no member function ([class.virtual]/2), so it overrides
  nothing and the table of final overriders does not see it: the override decision and `overriderTable`
  read the class's own member functions' records and the bases' tables, which a member using-declarator
  changes only by moving analysis's point (`Formal/Virtual.lean`, `declareMethod_later`;
  `Formal/Entities.lean`, `pastUsings_point`). A virtual function a using-declarator names keeps its record
  (`virt`): an unqualified call, `d.f()` or `p->f()`, is virtual, through the record of the subobject of the
  function's class that `this` is converted to, and a qualified one, `d.D::f()` or `r.D::f()`, is not
  ([class.virtual]/16) and runs the named function. The example of /2 runs (`mudecl-virtual-example.cpp`:
  `c.f()` calls the final overrider `B::f` through the shared `A` subobject's entry, `c.C::f()` calls `A::f`);
  in /11's example `D::f(int)` overrides `B::f(int)` by its own declaration and hides it from the set
  (`mudecl-example-11.cpp`, `mudecl-fn-hide-virtual.cpp`); a pure virtual function a using-declarator names
  leaves the class abstract ([class.abstract]/4; `mudecl-fn-pure.cpp`, `ill-mudecl-fn-pure-abstract.cpp`).
- **[D]** Declarations ([dcl.fct.spec], [class.mem.general]/1, /17, /19): `virtual` before the other
  decl-specifiers of a member declaration (with `static` and `inline`, in any order; after a type
  specifier it is not in the reference yet), at most once ([dcl.fct.spec]/1); the virt-specifiers
  `override` and `final` after the cv- and ref-qualifiers, each at most once (/19); a pure-specifier,
  `= 0` with the token `0` as spelled (`IntLit.zero`; `= 00` is ill-formed, as for Clang and GCC),
  which no definition follows ([class.abstract]/2, note). Ill-formed: `virtual` on a static member
  function and on a data member ([dcl.fct.spec]/1, /2), on a constructor ([class.ctor.general]/1),
  anywhere outside a member-specification (a definition outside the class, a function that is not a
  member, a block-scope declaration: [dcl.fct.spec]/2), a virt-specifier outside the first declaration
  (/19), a union with a virtual function or destructor ([class.union.general]/4). Whether a function is
  virtual, which a virt-specifier and a pure-specifier need (/19, /17), is decided at the class's closing
  brace, since a function that overrides a virtual one is virtual without `virtual` ([class.virtual]/1).
  A virtual assignment operator is not in the reference yet. The event log needs nothing new: these are
  properties of the member function's record, not of its key or of name lookup.
- **[D]** Overriding ([class.virtual]/2, /3): at its closing brace a class has the virtual functions of
  each of its base class subobjects, each with its final overrider there (`ClassInfo.virtuals`); a
  member function of the class that corresponds to one overrides it, whether or not lookup would find
  it (/3, `D2` overrides `B::f()` past `D::f(int)`), so one that corresponds to virtual functions of two
  bases, or to one function of two subobjects of one base, overrides all of them, and a destructor
  overrides the virtual destructors of the base classes, declared or implicitly declared, both
  declaring destructors ([basic.scope.scope]/4). Checks: /4
  (overriding a function marked `final`), /5 (`override` that overrides nothing), /7 (another
  ref-qualifier), /8 and /9 (a return type neither identical nor covariant), /17 (deleted against not
  deleted, implicitly deleted destructors included), [class.mem.general]/17 and /19.
- **[I]** [basic.scope.scope]/3 read strictly gives two non-static member functions corresponding object
  parameters only if those have the same type, which `cv B&` of `B::f` and `cv D&` of `D::f` never have,
  so nothing would ever override anything. The reference compares them as `Fun.same` compares two
  declarations of one class: the key of the derived class's function with the base class's class
  (`Virtual.overrides`), the same rule as for redeclarations and not a second one. A candidate Core
  issue.
- **[I]** A static member function of the name and parameter types of a virtual function of a base class
  corresponds to it ([basic.scope.scope]/4 compares object parameters only if both are non-static), so
  /2 says it overrides it, and /1 would make it virtual, which only a non-static member function is
  (notes [class.virtual]/11, [class.static.mfct]/2): ill-formed, as Clang and GCC say.
- **[I]** Entries and their subobjects (S17): a class's table of final overriders has one entry for each
  virtual function of each of its base class subobjects, identified by the function and the canonical path
  of the subobject in a most derived object of the class (`Virtual.sub`, `Layouts.canon`): the index of
  the virtual base class whose subobject it is or is in, after the class's members, if any, then the path
  of non-virtual base-specifiers, the form of `Access.Sub` that lookup sets use; so a shared virtual base
  class subobject has one entry however many paths reach it. A base's entries become the class's by
  `liftSub` (a subobject in a virtual base class subobject of the base is in the class's subobject of that
  virtual base class; the others are in the base class subobject, through the place of a virtual
  base-specifier the class's subobject of that virtual base class). Without virtual base classes these are
  the paths of base-specifiers of S14 and S15 (each base's entries prefixed with the index of its
  base-specifier), so the tables, `Program.vtables` and every result are unchanged (proved:
  `liftSub_nonvirtual`, `nonvirtual_table`). Each entry also records the canonical path of the final
  overrider's subobject (`this`) and for a covariant return type the conversion of the result.
- **[D]** The table of final overriders ([class.virtual]/2; `overriderTable`): the entries of the direct
  base classes' tables are grouped by function and subobject (`groupSubs`: one group for each, with an
  entry from each direct base class that has the subobject, each with its final overrider in its base).
  A group's final overrider is the class's own function that overrides the virtual function, if it
  declares one, however many paths reach the subobject; else the final overriders the candidates give
  (`finalOverriders`): each function with the subobject of its `this` once, without those whose subobject
  is a base class subobject of another's (`subBelow`), whose function, in a class derived from theirs and
  corresponding to the same virtual function, overrides theirs. One that remains is the entry's final
  overrider, with its `this` and the conversion of its result; two or more make the class ill-formed at
  its closing brace ("if a virtual member function of a base class subobject has more than one final
  overrider the program is ill-formed"; `overriderConflicts`; `ill-vb-virt-no-unique-overrider.cpp` is the
  example of /14, `Error`, and `vb-virt-unique-overrider.cpp` its `Okay` and the example of /15). The
  class's own virtual functions are entries too, each its own final overrider ("any virtual function
  overrides itself"). So for `D : A, B` with `A : virtual V` overriding `V::f` and `B : virtual V` not, the
  V subobject's final overrider is `A::f`, `V::f` reached through B being overridden (V's subobject is a
  base class subobject of A's), and the first example of /2 without its using-declaration gives `B::f`
  for `C : B, virtual A` (`vb-virt-diamond-one-path.cpp`, `vb-virt-unique-overrider.cpp`). Without virtual
  base classes no two entries of the bases' tables are for one subobject, every group has one entry, and
  this is the table of S14 and S15, which needed no ill-formed case (proved: `overriderTable_nonvirtual`,
  `overriderConflicts_nonvirtual`, `nonvirtual_table`; it replaces S15's argument that a non-virtual
  base class subobject is reached by one path). The tables go into the program by `FunId`
  (`Program.vtables`, `FinalOverrider`), like the plans of destruction; the machine never finds an
  overrider by name or signature. Proved in `Formal/Virtual.lean`: every entry of each base class
  subobject's table has an entry for the same function and subobject (`overriderTable_base`: a virtual
  call through any base class subobject never fails to find a final overrider in a class of which the
  object expression's class is a base), each entry's final overrider is the class's or one a base class's
  table had, so one of the class or of its base classes (`overriderTable_overCls`, `overriderTable_chain`),
  and a function the class declares is its own final overrider there (`overriderTable_own`).
- **[I]** [class.virtual]/2 per subobject: "A virtual member function V of a class object S is a final
  overrider unless the most derived class ... has another member function that overrides V", read
  literally, would make `A::f` no final overrider in the second example of /2 (`D : B, C`, `C::f`
  overrides `A::f`), which the example says it is for B's A. The reference reads "overrides V" for S: a
  function overrides V of S only from a subobject that has S as a base class subobject, and final
  overriders are counted with the subobject of their `this`. So the shared V of two A subobjects (`D : B1,
  B2`, `B1 : A`, `B2 : A`, `A : virtual V` overriding `V::f`) has two final overriders, `A::f` of each, and
  so does the V shared by `B1 : A` overriding `A::f` and B2's A, `B1::f` not overriding `A::f` for B2's A:
  both ill-formed, as Clang and GCC say (`ill-vb-virt-two-subobjects.cpp`, `ill-vb-virt-per-subobject.cpp`);
  `B1::f` does override `V::f` through B2's A, V's subobject being a base class subobject of B1
  (`vb-virt-dominance.cpp`). A candidate Core issue: the wording speaks of functions, the examples of
  subobjects.
- **[D]** A polymorphic class ([class.virtual]/1) is not an aggregate ([dcl.init.aggr]/1: `A a = {1};`
  is then a constructor call, ill-formed), not standard-layout ([class.prop]/2), and its implicit or
  defaulted default constructor, copy constructor and copy and move assignment operators are not
  trivial ([class.default.ctor]/3, [class.copy.ctor]/12, [class.copy.assign]/9): value-initialization
  zero-initializes and then runs the implicit default constructor ([dcl.init.general]/9), a copy is made
  member by member, by a definition of its own, and assignment assigns the members. A virtual destructor
  is not trivial ([class.dtor]/8). [class.dtor]/7 and /15 look up a deallocation function for a virtual
  destructor; the subset declares no class-specific `operator delete`, so the global one is found and
  neither rule applies.
- **[I]** Layout (target policy, the Itanium C++ ABI 2.4, as Clang and GCC on x86-64 Linux and arm64
  Darwin): a dynamic class (in the subset, a polymorphic one) whose first dynamic base, its primary
  base, may be declared after other bases, shares the virtual table pointer of that base at offset 0,
  the primary base placed first; one without a primary base has a pointer of its own at offset 0, of
  size and alignment 8, its base class subobjects after it (an empty one at offset 0 if no conflict),
  so a derived-to-base conversion to a base that is not primary changes the address. A secondary
  dynamic base keeps its own pointer (`virt-mb-layout-multi.cpp`, `virt-mb-primary-not-first.cpp`). A dynamic class is
  not POD for the purpose of layout (a derived class reuses its tail padding) and not empty. Classes that
  are not dynamic keep their layout. Probed for `sizeof`, base subobject addresses and tail padding
  (`virt-layout*.cpp`).
- **[I]** How the machine knows the dynamic type ([defns.dynamic.type], MODEL 9.1's "dynamic type?"): a
  subobject whose class is dynamic and has a pointer of its own has, as its first cell, a record of the
  dynamic type, as a union's first cell records its active member (`ClassLayout.vptr`, `Val.dyn`); a
  class with a primary base shares the record of the subobject down its primary bases that has one
  (`Layouts.recordPath`), and a secondary dynamic base subobject keeps its own, so an object has one
  record for each subobject with a pointer of its own (`Layouts.owners`), replacing S14's single cell
  for a chain of polymorphic classes. A record holds a class C, a phase (construction begun before the
  base class subobjects are initialized, C's own after them, or destruction begun), the path to the
  record's subobject from an object of class C, its canonical path in a most derived object of C (through
  the index of a virtual base class after C's members for one in a virtual base class subobject,
  `Layouts.ownersComplete`), and (S17) the path in the allocation of the object of class C whose
  constructor or destructor set it; no value means outside the lifetime with no construction or
  destruction under way (zero-initialization leaves it without one). [I] The object's place is what a
  constructor or destructor running in base-subobject mode (`TExpr.asBase`) needs: for an `A` that is a
  base class subobject of `D : A, B` with `A : virtual V`, A's constructor records A in the V subobject
  of D, which is D's shared one, with the path from a most derived A to its V and the place of D's A, as
  the Itanium construction virtual table of A-in-D gives V's virtual table pointer the way back to A-in-D
  and A's final overriders. It is set only by
  steps of semantic analysis's plans, which set every record of the object of the class whose
  constructor or destructor runs, each with its own path: the constructors' lists of initializations
  (`withDynamic`: `setDynamic c started owners` before the base class subobjects' initializations,
  `setDynamic c constructed owners` after them and before the members', in user-provided, implicitly
  defined and inline default constructors and in the copy constructors that copy member by member; a
  delegating constructor leaves it to its target) and the plans of destruction (`DtorPlan.dynamic`, the
  owners' paths: the class in phase destroying before the body, no value after the base class
  subobjects). So while a base with a sibling is constructed or destroyed, its own records hold it, and
  the records of its virtual base class subobjects once its own base class subobjects are initialized
  (and from the start of its destructor) until the next constructor or destructor sets them: during the
  construction of D's subobjects the shared V's record holds V, then A, then B, then D, and in their
  destruction D, B, A and V (`vb-virt-cdtor.cpp`, `vb-virt-cdtor-order.cpp`, `vb-virt-cdtor-example.cpp`,
  the example of [class.cdtor]/4 without its undefined call). A nearly empty primary virtual base class
  has its own record at its class's address (S16), so while a sibling's constructor sets the shared
  V's record its holder keeps its own; only a call through that sibling could tell, the undefined case
  of [class.cdtor]/4 the construction states detect (S19, below). Paths of subobjects (pointers to members, designators, mem-initializers) are
  unchanged, the record being counted in `cellIndex` as a union's is; classes that are not polymorphic
  have no such cell. Assignment never changes it, nor does a copy (`B b = d;` records `B`). Proved in
  `Formal/Virtual.lean`: the step right before a constructor's members' initializations records the
  constructor's class (`withDynamic_last`, `withDynamic_noBase`).
- **[D]** Virtual calls ([expr.call]/2): semantic analysis marks a call of a virtual function virtual
  (`VCall` on `.mcall`) unless its id-expression is a qualified-id (`b.B::f()`, `B::f()` in a member
  function, which is `(*this).B::f()`, [class.virtual]/16); `f()` in a member function is `(*this).f()`
  ([class.mfct.non.static]/2) and virtual. Access is checked on the function the call names
  ([class.access.virt]/1, /2). The machine reads the record of the subobject the converted object
  expression designates (of the selected function's class), which gives the recorded class C, the path
  `q` to the record from an object of C and where C's object is; the called subobject's canonical path
  in a most derived C is `q` without the way down the primary bases to the record (the machine checks
  that it is C's object's subobject there, through a virtual base class the most derived object's); it
  looks up the selected function for that subobject in C's table, calls the final overrider with `this`
  the subobject at the entry's path from C's object, through a virtual base class the most derived
  object's (`canon`, the Itanium `this` adjustment by the virtual base offset; `vb-virt-this.cpp`), and
  converts a covariant result to the selected function's return type by the conversion [conv.ptr]/3
  makes along its recorded path (`upcastPtr`, the one `.upcast` uses: through a virtual base class to the
  most derived object's subobject, after checking the record of the result's object, undefined outside
  its lifetime, `ub-vb-virt-covariant-dead.cpp`; for a reference, [dcl.init.ref]/5 and [basic.life]/8;
  one through a secondary base changes the address, `virt-mb-covariant-secondary.cpp`,
  `vb-virt-covariant.cpp`), all as recorded; the result has the selected function's type
  ([expr.call]/4). A covariant return type whose class reaches the overridden function's through a
  virtual base class must still give an unambiguous and accessible base ([class.virtual]/8,
  `ill-vb-virt-covariant-*.cpp`). Without virtual base classes this is S15's call: C's object is the
  called subobject's path without the entry's (proved of the table, above; the record's place is that
  object). During the construction or destruction of a class's
  subobject the record holds that class, so calls from the members' initializers and the body of a
  constructor, from a destructor's body and from the constructors and destructors of members go to its
  final overriders ([class.cdtor]/4).
- **[D]** Undefined behavior the machine detects for a member function call on an object of a
  polymorphic class: no record ([basic.life]/7: outside its lifetime, not under construction or
  destruction: before its dynamic initialization, after its destruction, `ub-virt-*.cpp`); the record in
  the phase before the base class subobject is initialized, or, for a call that is not virtual, a class
  derived from the recorded one under construction ([class.base.init]/18); for a virtual call written as a
  class member access, an object expression of a class derived from the recorded one ([class.cdtor]/4:
  it refers to the complete object, or an intermediate base, of the object under construction or
  destruction, not to it or one of its bases); a final overrider that is pure ([class.abstract]/6).
- **[I]** A virtual call `f()` (which is `(*this).f()`, [class.mfct.non.static]/2, but not an explicit
  class member access) for an object of a class D derived from the one whose destructor is running, B,
  reached through a call of a member function of D from B's destructor (which [class.cdtor]/4's first
  sentence allows: "Member functions ... can be called during construction or destruction"), is not covered
  by the undefined case of [class.cdtor]/4, which needs an explicit class member access (`(*this).f()` and
  `this->f()` written so are undefined: `ub-virt-cdtor-this-explicit.cpp`, `-arrow.cpp`,
  `ub-virt-mb-cdtor-this-explicit.cpp`). The reference calls the final overrider in the class whose
  constructor or destructor set the record of the dynamic type of the subobject called on, as the Itanium
  virtual table pointers give and Clang and GCC do: where D shares B's record (`D : B`), the one B's destructor
  set, so B's final overrider of the function D's `f` overrides (`recordSub`'s second case,
  `overriddenEntry`: the entry of B's table, at a subobject down the primary bases to the record, whose
  function D's table says `f` overrides; `virt-cdtor-this-shared-record.cpp`, `-shared-chain.cpp` with
  `E : D : B` from D's and B's destructors, `-overridden-base.cpp` for a function of B's primary base A),
  undefined if B has none ([class.cdtor]/4, `ub-virt-cdtor-this-no-overrider.cpp`, D's `f` overriding no
  function of B); where B has a record of its own (`D : A, B`, `virt-mb-cdtor-this-own-record.cpp`; `D :
  virtual B` with B not nearly empty, `vb-virt-cdtor-this.cpp`), D's record still holds D, under destruction
  ([class.dtor]/13), and D's final overrider runs. Before S20 the first case stopped both tools with an
  internal error (found in S19). Read literally, /4's first sentence names the destructor's class only when
  the call applies to the object under destruction, and D is one too (its destructor destroys its bases), so
  D's overrider would run in every case; Clang and GCC call B's where the record is shared: candidate Core
  issue. Where the reference's records differ from the Itanium virtual table pointers so do the results:
  for `D : virtual B` with B nearly empty, B is D's primary base and shares D's pointer in Itanium, so Clang
  and GCC run B::f, while the reference gives the nearly empty virtual base its own record (S16, above) and
  runs D::f (no test: its output differs from the compilers'). Proved (`Formal/Virtual.lean`,
  `recordSub_within`, `recordSub_self`): where the record holds the class called on or a class derived from
  it, the subobject is computed as before S20.
- **[D]** Undefined behavior the construction states give for a member function call on an object of
  every class (S19, MODEL 9.1; after the records' checks above, whose messages stay): [class.base.init]/18
  when the object the object expression refers to (before the conversions to the selected function's class,
  `Env.toBase`'s member accesses of base class subobjects, `peelBases`) is in StartedConstructing (its
  example: `B() : A(f())` and `D() : C(f())`, `f` B's, the latter for D though its B is constructed;
  `ub-cstate-base-init-*.cpp`, `j(f())`, `i(f())` and the bodies defined, `cstate-base-init-example-ok.cpp`);
  [basic.life]/7 when the object called on has not begun its construction or has completed its destruction
  (`ub-cstate-static-before-init.cpp`, a static object before its dynamic initialization;
  `ub-cstate-member-destroyed-call.cpp`, a member after its destruction, from a base's destructor), with the
  polymorphic cases' message; and [class.cdtor]/4's sibling case below. Also (S19, from the records): a
  virtual call through `(*this)` for an object whose record, shared with its primary base class, still holds
  that base class constructed is [class.base.init]/18 (`ub-cstate-base-init-virtual.cpp`; before S19 both
  tools stopped with an internal error). **[I]** /18 concerns calls for "an object under construction"
  during its ctor-initializer, which its example shows is the object the object expression designates
  (`f()` is `(*this).f()` for D, the B it converts to being constructed), not a subobject already
  constructed that a pointer designates, and not the object whose own mem-initializers are complete though
  a more derived class's are not (a base class's constructor body, a delegating constructor's body:
  `cstate-delegating.cpp`); read literally ("or in a function called directly or indirectly from a
  ctor-initializer"), every call in a base class's constructor would be undefined.
- **[D]** Constant evaluation: the construction states' steps are part of a constant initialization
  (`virt-constant-init.cpp` unchanged); in the subset no undefined case above can arise in one, constant
  initializers calling no constructor with mem-initializers. Clang's and GCC's constant evaluators accept
  several of these cases, which [expr.const.core]/2 makes not constant expressions (catalogue
  `base-init-call-constant`, `cdtor-before-construction-constant`, `cdtor-after-destruction-constant`,
  `cdtor-virtual-sibling-constant`, probes `*.ce.cpp`: constexpr constructors being outside the subset, the
  reference stops them as not in the reference yet); both diagnose a member function called for a member
  not yet constructed or already destroyed. S20's cases (an object used in its own initializer, array
  elements, `.*`): both constant evaluators diagnose a member function call, a member read and `.*` applied
  to an object in its own initializer, a later array element used by an earlier one's initializer and `.*`
  after a member's destruction, but accept forming a pointer to a member of an object in its own initializer
  (`constexpr S s(&s.a);`, and a local so in a function a constant expression calls), which [class.cdtor]/1,
  /3 make undefined (catalogue `cdtor-own-initializer-constant`, their bug).
- **[D]** Abstract classes ([class.abstract]/2, /4): a class whose final overrider of a virtual function
  is pure. No object of one is created except as a base class subobject: not a variable or an array of
  them ([basic.def]/5), not a non-static data member ([class.mem.general]/20), not a parameter or return
  type of a function definition ([dcl.fct.def.general]/2) nor of a call ([expr.call]/7), not a prvalue
  ([basic.lval]/9: `S()`, `S{}`, `S(x)`, a cast to `S`, a call returning `S`, a converting constructor's
  result). A pure virtual function is odr-used only when named with a qualified-id ([basic.def.odr]/4),
  and then needs a definition, which it may have outside the class. With virtual base classes (S17) the
  table decides it per shared subobject: `A : virtual V` that does not override V's pure `f` is abstract,
  and `D : A, B` is not when `B : virtual V` overrides it (`vb-virt-abstract-shared.cpp`); a virtual call
  of the pure function from A's constructor through the shared V is undefined ([class.abstract]/6,
  `ub-vb-virt-pure-from-constructor.cpp`). An abstract class's virtual base classes are not its
  potentially constructed subobjects ([special]/7; Inheritance above).
- **[D]** [basic.def.odr]/8, /12, [class.virtual]/12: a virtual function that is not pure is odr-used,
  so the reference requires its definition (no diagnostic is required; it gives one), and a virtual call
  odr-uses no function by naming it. An implicitly defined default constructor of a polymorphic class is
  constexpr ([class.default.ctor]/4), so the steps that record the dynamic type are part of a constant
  initialization ([basic.start.static]/2; `virt-constant-init.cpp`); this draft excludes no class with a
  virtual base class there, so one is constant-initialized too, as GCC does and Clang does not (catalogue
  entry constexpr-virtual-base, found in S17; the reference has done so since S16).
- **[D]** [class.cdtor]/4's sibling case (S19, MODEL 9.1): a virtual call through an explicit class member
  access whose object expression refers to the lattice's root (S20: with /4's message for the complete
  object, `ub-virt-mb-cdtor-this-explicit.cpp`) or a base class subobject of the lattice of the object `x` under
  construction or destruction (`innermost`, MODEL 9.1 [I]) that is neither `x` nor one of its base class
  subobjects, whose record holds its own completed class, is undefined ("a virtual function called through
  an object expression that refers to a base class subobject of the complete object of the object under
  construction or destruction, not to it or a base class subobject of it": the whole example of /4, its
  `a->f()`, `ub-cstate-cdtor4-example.cpp`; `ub-cstate-cdtor4-ctor-sibling.cpp`;
  `ub-cstate-cdtor4-dtor-sibling.cpp`, B's destructor calling through an A* to its sibling, destroyed after
  it). The calls through `x` and its bases stay defined (`cstate-cdtor4-ok.cpp`).
- **[I]** A virtual call through a V* to a shared virtual base class subobject from the mem-initializers for
  the base classes of a class B constructed as a base class subobject (before B sets the records of its
  virtual base class subobjects, which still hold the class constructed before it, V's or a sibling's) is
  defined: V is a base class of B, so [class.cdtor]/4 does not make it undefined, and [class.base.init]/18
  concerns calls for the object under construction (above), V being constructed. The draft does not say
  which final overrider runs (candidate Core issue); the reference runs the recorded class's, as GCC does
  (Clang runs the most derived class's: `vb-cstate-shared-meminit.cpp`, whose output does not depend on it).
- **[I]** Not accepted yet: a virtual assignment operator, `virtual` after a type specifier, `typeid`
  (`dynamic_cast` is in since S22 for pointer types and S33 for lvalue reference types, above),
  pointers to member functions. (Explicit destructor calls are in since S61, a virtual destructor called
  virtually by an unqualified destructor name, the final overrider found as for other virtual calls, `virtualFinal`; and
  single-object delete-expressions since S63, a virtual destructor's final overrider found the same way.)

Proved in `formal/Formal/Classes.lean`: rounding up to an alignment does not
move backwards, adds less than the alignment and satisfies it; each member that
is not a bit-field is placed at or after the end of the fields before it, at an
offset aligned for it, also after moving past empty subobjects of its class; a bit-field no wider than its unit starts at or after the
fields before it and lies within one aligned unit ([class.bit]/1 under the policy);
a class has nonzero size that is a multiple of its alignment ([class.pre]/7,
[expr.sizeof]/2), with any number of base classes (placing a base never lowers the alignment,
`baseStep_align_ge`); and the order on subobject paths behind [expr.rel]/4 is
irreflexive and antisymmetric.

Proved in `formal/Formal/Access.lean`, of the access rules for base classes
(`formal/Cxx/Sema/Access.lean`): a private member of a base class is not accessible as a member
of the derived class; inheritance never makes a member more accessible than it is in the base nor
than the base-specifier allows, so through any path of base classes, and through the path that
gives most access ([class.paths]/1, `best_mem`: it is the access of one of the paths), a member is
at most as accessible as declared ([class.access.base]/1); a public base-specifier keeps the access; a class
is an accessible base of itself (/4, /6); a public member is accessible designated in its class
(/5); and [class.protected]/1 adds nothing for a member that is not protected in its designating
class.

Proved in `formal/Formal/Floats.lean`: the usual arithmetic conversions with
floating operands are symmetric and never convert a floating operand to a lower
rank, the standard floating ranks are distinct ([conv.rank]/2), the target's
formats have the ISO/IEC 60559 widths and infinities, and negation is an
involution on encodings.

Proved in `formal/Formal/Conversions.lean`, for the LP64 target:

- promotion is idempotent, preserves every value, and yields at least the
  rank of `int` ([conv.prom]);
- the usual arithmetic conversions are symmetric, yield a promoted type, and
  lose no value when both promoted operands have the same signedness
  ([expr.arith.conv]);
- `convertInt` leaves a value unchanged when the target type can represent it
  ([conv.integral]/3), for every width.

Interim simplifications, each to be replaced as the build order advances:

- **[D]** When the machine stops, the output written before the stop is kept: it is
  observable behavior up to that point ([intro.abstract]/8). The reference's monad
  keeps its state on a stop for this (it lost it before, unlike the C++ machine).

- **[I]** The C++ machine holds a floating-point encoding in 64 bits, so its
  `long double` can have no wider format than binary64; the reference has no
  such limit.
- **[I]** The machine runs the typed tree directly. The mid-level IR of
  DESIGN.md does not exist yet.
- **[D]** A prvalue of class type initializes its result object in place
  ([dcl.init.general]/16, [basic.lval]/5): the variable, member, element,
  parameter or temporary it initializes, and for a call the object the
  callee's return statement initializes ([stmt.return]/2). Where a class
  prvalue is used as a value (the right operand of an assignment, the operand
  of a conversion), it initializes a temporary destroyed at the end of the
  full-expression, which is read ([class.temporary]/2). The machine's
  initialization lists are therefore by subobject path, not by cell.
- **[D]** Declarations and expressions ([stmt.ambig]): a statement that can syntactically be a
  declaration is one, so `T(x) = 5;`, `S(y);`, `T(e)[5];` and `T(d), e;` declare, and `T(x) + 1;`
  and `S(x).v;` are expressions. Disambiguation precedes parsing (/3): when the reading as a
  declaration stops at a construct not in the reference yet, the statement is rejected so, not read
  as an expression instead. A declarator may be parenthesized ([dcl.meaning.general]/8): without a
  ptr-operator in front the parentheses change nothing, and the array bounds after them bind first
  (`T (a[2])[3]` is `T a[2][3]`); `T (*p)` is `T *p`.
- **[D]** [basic.scope.block]/2: a declaration in the substatement of a `for` statement conflicts with
  one of its init-statement, as one in the outermost block of a function body does with a parameter;
  a substatement that is a block has one scope ([basic.scope.block]/1, note). The init-statement is in
  the `for` statement's own block scope (/1), so a typedef-name of the enclosing block does not
  conflict with a variable it declares, and a typedef-name or class in the substatement conflicts with
  a variable of the init-statement (`Scope.guard`). [basic.scope.scope]/4, /6: a variable and a
  function of one name in a namespace scope conflict, in either order.
- **[I]** Not accepted yet: pointers and references to arrays and functions (`T (*p)[3]`,
  `T (*f)(int)`); in a parameter, a parenthesized declarator, an array type, a default argument
  of a member function ([dcl.fct.default]) and `...`. Before, a parameter written so was rejected
  as ill-formed, which `int x(int(a));` is not ([dcl.ambig.res]/1).
- **[I]** Not accepted yet: an elaborated-type-specifier without a nested-name-specifier that would declare a
  class other than in `class-key identifier ;` (one with a nested-name-specifier whose type-only lookup finds
  no type-name is ill-formed since S31, [basic.lookup.elab]/2), a class defined in a `for` statement or after
  other specifiers, parenthesized initializers, a braced list after a compound
  assignment, and `void()`. A class declared after a variable, a function or an enumerator of its name in one
  scope is accepted since S31 (section 2.3).
- **[I]** (S31) [basic.scope.scope]/4, /6 by kinds in the parser: a type alias corresponds to every other
  declaration of its name and conflicts with it unless it denotes the same type (`notTypedef`, `aliasDecl`,
  `freshMember`, `kindsConflict`'s `td`, unchanged); a class or an enumeration and a variable, a data member,
  a function or an enumerator of its name do not correspond (`kindsConflict` gives `some false`, both orders),
  and the checks that went by the kind the innermost lookup found now ask what it hides: the enumeration's
  name in semantic analysis conflicts only with another enumeration's name (`enum E { E };`, `int E; enum E {
  a };`), a function only with a variable or an enumerator (`enum E { a }; int E();`), before S31 called
  "redeclaration of 'E'" and "'E' redeclared as a function" (correctness bugs). A class or an enumeration and
  a member of an anonymous union of its name correspond ("non-static data member other than of an anonymous
  union"): the log records those members as non-types, so the parser keeps their events beside it
  (`State.anonMembers`) and rejects the pair in either order with the rule in the message (catalogue
  `anonymous-union-member-beside-class`, GCC accepting). Two types of one name are [basic.link]/11's, as
  before, also when a declaration of another kind hides the first.
- **[I]** (S31) [class.member.lookup]/6: `struct S { struct x {}; x a; int x; };` is ill-formed, no diagnostic
  required (the search for `x` at `x a` differs from the complete class's). The reference does not diagnose it:
  the parser would have to remember, per class being defined, each name it classified as a member type in
  that class's scope and compare it with every later member of the name, which is the open item of comparing
  unqualified lookups in a class being defined with the complete class's (CLAUDE.md, "Next"); Clang and GCC
  accept it too.
- **[I]** (rewritten in S45) Since S44 a reference member bound to a temporary in aggregate initialization is
  modelled for variables, and since S45 for by-value parameters and the exception object (the [D]s of S44 and S45
  above), and so is a static_cast to a reference to a derived class of a temporary expression (`TExpr.downcastRef`).
  What still stops: parenthesized aggregate initialization, whose exception in /6 makes the temporary the
  full-expression's (`later-temp-extend-aggregate-paren.cpp`, stopped as before). The constant evaluation of the
  reference downcast, which stopped too, is S46's (`temp-extend-downcast-constexpr.cpp`; MODEL 9.2).
- **[I]** Memory is one cell per scalar, not bits (section 9.1), a bit-field
  included. S80: the bytes of scalar objects are computed from the cells where the subset observes them (a read through
  `char` or `unsigned char`, implicit object creation over bytes with values; 9.1's S80 [D]); what would need bytes as
  memory stays a stop: a modification through `char` or `unsigned char` of another type, pointer arithmetic into an
  object's representation ([expr.add]/6, docs/UNCLEAR.md), the bytes of pointers (provenance). S81: the bits of bit-fields come from
  their cells, padding from the allocation's padding state (9.1's S81 [D]); padding the machine does not know stops. S82: the extra bits of a bit-field
  wider than its type are padding, not known after a store to it (9.1's S82 [I]).
- **[D]** The order of evaluation is a policy (`formal/Cxx/Policy.lean`, DESIGN.md component 1),
  applied by semantic analysis and recorded in the typed tree; the machine executes the recorded
  order and never chooses one. Where the draft leaves an order open, the node carries a `Seq`:
  the operands of the arithmetic, comparison and pointer operators, which are unsequenced
  ([intro.execution]/10), and the initializations of the parameters of a call, which are
  indeterminately sequenced ([expr.call]/8), a constructor's included when its arguments are a
  parenthesized expression-list ([intro.execution]/14). Elaboration leaves those `unset`; the
  sequencing step (`formal/Cxx/Sema/Sequencing.lean`, after the translation unit is checked)
  writes the policy's order into each, and the machine stops with an internal error on an
  `unset` one. Every other order is the rule's own and no policy changes it: `&&`, `||`, `,`,
  `?:`, shifts, subscripts, `.*`, assignment right before left (also in operator notation,
  [over.match.oper]/2), the postfix-expression and object expression before the arguments
  ([expr.call]/8), braced-init-lists ([dcl.init.list]/4), aggregate elements ([dcl.init.aggr]/8),
  mem-initializers ([class.base.init]/15); and a called function's body runs whole, never
  interleaved with the caller's evaluations ([intro.execution]/12). The parameters are destroyed
  in the reverse order of their construction in either order ([expr.call]/7).
- **[I]** Policy for the open orders: the policy offers two, left to right (`--order ltr`, the
  default) and right to left (`--order rtl`), each applied to every open construct of the
  program. Each is one of the executions the draft allows; together they are a sample, not all
  of them: three or more unsequenced operands or arguments, or the interleaving of two
  unsequenced operands' subexpressions, have orders neither produces (section 9.5: the executor
  judges the executions it is given). GCC on x86-64 initializes parameters right to left and
  Clang left to right, so the two orders are those of the two compilers in the tests.
- **[I]** A program whose observable behavior depends on an open order has more than one allowed
  behavior. The tests detect it by running every program under both orders (`tests/run/run.py`):
  a program whose outcome or output differs between them must declare the second with
  `// expect rtl:`, and a compiler's binary must then behave as one of the two; a program without
  the declaration must behave the same under both. If either order is undefined, the program has
  undefined behavior with that input ([intro.abstract]/5), even if the other exits normally
  (`order-undefined-in-one-order.cpp`); nothing is then required of the compilers' binaries.
  `tests/run/agreement.sh` compares the two implementations under both orders.
- **[D]** [intro.execution]/16: in an evaluation as a core constant expression the open orders
  are lexical. The initializer of a constant-initialized variable therefore gets the order as
  written whatever the policy. Since S52 the machine's constant mode evaluates bodies of constexpr functions, whose
  open orders it reads as written (section 9.2's S52 [D]: the snapshot it runs is not sequenced yet), whatever
  `--order` says. The difference is still not observable: a constant evaluation's side effects are on objects created
  within it, and each operand's evaluation is its own (`constexpr-fn-lexical-order.cpp` gives the same under
  `--order rtl`); a program that observed it would have undefined behavior by [intro.execution]/10, which the constant
  mode diagnoses as the machine does.
- **[D]** The evaluator executes decisions semantic analysis records in the typed tree (DESIGN.md,
  build order). Made there now, besides conversions, the functions chosen (calls name the
  definition semantic analysis selected, by its key) and the order of evaluation (above):
  - temporaries: a class prvalue reaches the machine only where it initializes an object, its
    result object, or under the temporary materialization conversion semantic analysis applies
    ([class.temporary]/2), also to a discarded-value expression ([expr.context]/2): an
    expression statement, the left operand of a comma, the iteration expression of a `for`, the
    object expression of a static member ([expr.ref]/2) and the operand of a cast to void
    ([expr.static.cast]/4). The machine stops with an internal error on any other class prvalue;
    before, it made a temporary of its own for one;
  - the destruction of a class object (`DtorPlan`, [class.dtor]/13): the destructor whose body
    runs, then the subobjects to destroy in order, the direct non-variant members in the reverse
    order of their declaration, an array member's elements in reverse, then the base class
    subobject; before, the machine found the destructor by class and walked the layout;
  - when each parameter is destroyed ([expr.call]/7, implementation-defined): a policy entry,
    as the Itanium C++ ABI does (a parameter of a class with a destructor that is not trivial, or
    since S45 with a reference member, at the end of the full-expression, the others when the
    function exits), or since S46 every parameter when its function exits (`--param-end exit`),
    recorded per parameter;
  - the return with operand 0 at the end of `main` ([basic.start.main]/5), now a statement of its
    body instead of a case the machine made for a function named `main`.
- **[D]** The machine's objects are its allocations, and a variable (section 3) is not its object
  ([basic.pre]/7, [intro.object]/1). The machine gives a variable with static storage duration one
  allocation for the program (`State.globals`, by `Obj`); and a parameter or a variable with automatic
  storage duration a new allocation at each execution of its declaration in each call, found in the
  frame by its ID, the latest first; a temporary a reference extends gets its allocation when the
  reference's initialization evaluates it (since S43, `TExpr.extend`, section 9.1; before, it was a
  declaration of its own, `TGlobal` or `decl`, found by its `TempId`) (`Frame.locals`; [basic.stc.auto]/1, [stmt.dcl]/2): the parameters and locals of a
  recursive call, and the locals of a loop's body in each iteration, are objects of their own
  (`entity-var-objects-per-call.cpp`). Since S11 variables and temporaries no longer share a counter
  (`Env.nextId` is gone): a variable's ID is its entry in the table of variables, a named temporary's
  comes from `Env.nextTemp`. Nothing compares or orders these IDs. The order of constant and dynamic
  initialization and of destruction of objects with static storage duration is that of
  `Program.globals`, the order of their definitions ([basic.start.static]/2, [basic.start.dynamic]/3,
  [basic.start.term]/4), and a block's objects are destroyed in the reverse order of their
  allocation, as before; every program gives the outcome and messages it gave before S11.
- **[I]** The machine still decides, to be made explicit with the IR's cleanups: which complete
  objects are destroyed at the exit of a block, at the end of a full-expression and after
  `main` (by allocation, a destructor running where the class has a plan; after `main` in the reverse order
  of their deemed construction, S20, which the machine records as initializations complete), and the elements of a
  complete object of array type in reverse order; that initializing a member of a union begins its
  lifetime ([basic.life]/2, [class.union.general]/5), found from the path of the initialization,
  which semantic analysis chooses (for a mem-initializer naming the member `j` of the anonymous union
  member `k`, the path `[k, j]`, since S13; the machine still finds the union in it), and with it the
  end of the construction states recorded inside the member active before (S19, MODEL 9.1), and (S60) of the lifetime of
  a class-type member active before, without its destructor, its records of the dynamic type gone with its cells, and (S61)
  the end of the lifetimes explicit destructor calls and pseudo-destructor calls gave the objects within it (`Alloc.ended`);
  (S61) which object an explicit destructor call ends the lifetime of and how (`endLifetime`: the union's active member, or an
  entry of `Alloc.ended`), and which implicit destructions are undefined after one (`checkDestroyEnded`, MODEL 9.1's [I]s);
  (S62) which object a placement new-expression's argument points to and whether it is replaced (`placeTarget`), the reuse of
  its storage (`reuseAt`: the union member made active, the old object's lifetime ended, its cells indeterminate) and the place
  an exception leaves without an object (`vacate`); (S63) whether a delete-expression's operand points to an object a
  non-array new-expression created or to a base class subobject of one, and whether its static type is similar to the dynamic
  type ([expr.delete]/2, /3), from the allocation's `dynamic` mark and the pointer's path; the end of the storage's duration
  (`kill`);
  (S64) whether an array bound evaluated at run time is valid ([expr.new]/8, `newArrayValid`), the array object's allocation of
  `n` elements and the initialization of each element the new-initializer does not provide for, whether an array delete
  expression's operand is the pointer an array new-expression gave (`Alloc.arrayNew`, the initial element) and the elements'
  dynamic type similar to the static type ([expr.delete]/2, /3);
  (S65) the order of a replaceable form's arguments (recorded), whether its alignment value is valid ([new.delete.general]/1),
  whether an invalid bound with a nothrow form gives the null pointer value, the alignment recorded on the allocation and
  whether a delete-expression or the exception path then violates the deallocation function's precondition
  ([new.delete.single]/11, [new.delete.array]/10), the value of a floating-point bound before its conversion;
  (S66) the target of an array placement new-expression (`placeArrayTarget`), whether an invalid bound with the non-allocating
  form gives the null pointer value, the reuse of the array object's storage and the vacant places an exception leaves;
  (S67) the storage of a call of an allocation function by its operator-function-id (`allocStorage`), the preconditions of a
  deallocation function called so (`deallocCall`, the policy's array cookie, `arrayCookie`), the first object a placement
  new-expression creates in such storage (`placeFirst`), and where implicit object creation's choice makes it stop;
  (S68) implicit object creation's choice in such storage, made at the first operation that depends on it (`implicitChoose`,
  `implicitAround`), what a pointer to the storage's start designates (`resolveAt`, `startPtrAs`, `normStart`, `canonStart`), the
  uses through another type it calls undefined (`unrelatedAt`), and the storage a placement new-expression of another type
  reused (`reuseAnew`); (S69) the objects of another type or at offsets placement new-expressions create in regions of an object's
  storage (`placeRegion`), the lifetimes their creation ends (`endOverlapping`), the stops on subobjects of partly reused objects,
  and the alignment of a storage root's start (`storageBaseAlign`);
  that an object with static storage duration of class type that a constructor initializes
  dynamically starts Unconstructed, from `TGlobal.unconstructed`, and the places of a plan of
  destruction's states (before the body, after `DtorPlan.members` of its parts, at the end);
  whether equal string literals share one object ([lex.string]/9, unspecified: they do), which belongs in
  the policy object. (The value a store gives a bit-field, `bitValue`, is since S49 shared with constant
evaluation, in `Types.lean`, and no longer the machine's alone. The functions a call runs, which the machine found by key strings, are
  given by ID since S8: section 3. The final overrider a virtual call runs, the `this` it gets and the
  conversion of its result, and the steps that record an object's dynamic type, are semantic
  analysis's since S14: the machine only reads the record and the table; so are the steps that record
  the construction states of an object a constructor initializes, since S19; and, since S32, which
  initializations of a list are a full-expression of their own, a default member initializer a constructor
  uses or a mem-initializer of several steps (`TExpr.fullStart`, `TExpr.fullEnd`): the machine runs what the
  marks enclose in one `fullExprD` (`splitFull`, `fullItems`), and still runs each other step of a
  constructor's list in one of its own, which only a mem-initializer of one step can need.)
- **[D]** Phase 7 runs one top-level declaration at a time (`formal/Cxx/Translate.lean`,
  `lang::translate`): the parser hands each to semantic analysis as soon as it is parsed, and
  it is analyzed before the next is parsed. A class goes at its closing brace, once the
  complete-class contexts of it and of its nested classes are parsed
  ([class.mem.general]/7). The checks of the whole translation unit (`main`,
  [basic.def.odr]/12) follow its end. So of two errors, the one in the earlier
  declaration is reported, whether it is found by the parser or by semantic analysis.
- **[D]** The parser keeps no table of names; it asks semantic analysis (DESIGN.md, component 3).
  Semantic analysis's declarations (`formal/Cxx/Sema/Lookup.lean`, mirrored by
  `src/lang/lookup.h`) are events of the log of section 2.1, appended at their points of
  declaration ([basic.scope.pdecl]) as the parser reaches them: a variable before its initializer
  (/1), a class's name after its identifier (/3), an enumeration's name after its enum-head (/3),
  an enumerator after its definition (/5), a member as its member-declarator ends. The state the
  parser holds at a point is the log up to it with the context there: the scope chain (namespace,
  block, enumeration, class and complete-class scopes, each the scope an event opened) and the
  access context (α: the classes of which the point occurs in a direct member, or a declaration
  whose access is checked again, [class.access.general]/5). So a declaration precedes the point
  exactly when it is in that log (section 2.3), and a scope that has ended keeps its declarations
  in the log but leaves the chain. Every question about a name goes through one query, `classify
  (cx : Ctx) name`: unqualified lookup ([basic.lookup.unqual]), type-only lookup ([basic.lookup.elab]/1,
  [basic.lookup.qual.general]/1, [class.derived.general]/2), the innermost scope
  ([basic.scope.scope]/4), a member of a class with its bases ([class.qual]/1,
  [class.member.lookup]), or the class's own scope ([class.pre]/2, [class.mfct]/2). It reads the
  log only through recorded reads (section 5), and its answer is a type-name (and whether a
  typedef-name), another name, or nothing, with the declaration found (its event's ID; for an
  injected-class-name the start of its class's definition), the class that declares a member,
  whether it is an injected-class-name, and whether it is a member type not accessible where it is
  named. A search in a class scope ([class.member.lookup]/3 to /6) looks at the class's own
  members, then its injected-class-name, and else merges the lookup sets of its base class
  subobjects (below, "Non-virtual inheritance"); a declaration in a nearer scope hides one in an enclosing scope
  ([basic.lookup.unqual]/2: the parent scope is searched only if the search finds nothing), and a
  variable, function or enumerator hides a class or enumeration of its scope ([basic.lookup.general]/4;
  earlier drafts' [basic.scope.hiding], which this draft moved into [basic.lookup], xrefdelta). The questions about entities (union, final, base class, enclosing class) read the
  class's events.
- **[D]** [basic.scope.block]/1: each substatement of a selection or iteration statement has its
  own block scope, one that is a compound-statement only that one (the note); so
  `typedef int T; if (c) int T = 2;` declares a second `T`, which is gone after the statement.
  Before, the substatement's declarations went to the enclosing scope for the length of the
  statement, and that program was called ill-formed. The selection or iteration statement's own
  scope (/1) would hold only the declarations of a condition or an init-statement of `if` and
  `switch`, which the subset does not accept; it is not entered.
- **[D]** [basic.scope.enum]/1, [dcl.enum]/12: an enumerator-list is in its enumeration's scope,
  where each enumerator is bound; an unscoped enumeration's enumerators are also bound in the
  scope that contains the enum-specifier, after it. Before, the earlier enumerators were declared
  in the enclosing scope for the length of the list and removed again.
- **[D]** [basic.scope.pdecl]/3: the enumeration's name is declared at the end of its enum-head,
  so it hides an outer name in its own enumerator-list (`const int E = 1; enum E { a = E };` is
  ill-formed); [dcl.enum]/6: an enumeration whose underlying type is not fixed is incomplete there
  (`sizeof(E)` is ill-formed), one whose underlying type is fixed is complete after its enum-base.
  Before, the name was declared after the closing brace and an enumeration was always complete.
- **[D]** [class.pre]/1, [basic.link]/8: a class or enumeration declared in a member function body,
  which is parsed when the outermost class is complete, is the entity of its key, of the block scope
  the body opens when it is parsed (section 3), wherever its tokens are. Before S10 it was identified
  by its position in the translation unit, which a body parsed from a copy of its tokens got wrong; a
  body is still kept as the tokens from its start to the end of the translation unit (`Parse.Body`),
  so that its end is where as many tokens follow.
- **[D]** [basic.link]/8, /11: a class and an enumeration of one name in one scope (`struct S;
  enum S { a };`, `enum E { a }; struct E;`) are declarations of one entity, which one declares a
  class and the other an enumeration, types of different kinds: the program is ill-formed. Before
  S10 the first was accepted and the second stopped as not in the reference yet; with entities
  keyed, the parser sees that the key of the one is that of the other (`State.classHasKey`,
  `enumHasKey`). A member enumeration declared after a member class of its name was already
  ill-formed as a redeclaration ([class.mem.general]/8).
- **[D]** [basic.scope.param]/1: each parameter-declaration-clause opens a function parameter
  scope, in which each parameter is declared once, at its locus; its default arguments are parsed
  there, and the function body enters it again (`State.reenter`, no event), so a body parsed later,
  a complete-class context, finds the parameters' declarations of the clause. The body's
  compound-statement is a guarded block scope ([basic.scope.block]/2: its declarations also conflict
  with the parameters, which the innermost lookup reports with `parent`), and a ctor-initializer is
  in the parameter scope itself. Before, the parameters were declared again in each scope that held
  them; the lookups are the same.
- **[D]** [basic.scope.pdecl]/1: a parameter's locus is immediately after its declarator, so it is
  in scope in its own default argument, for the parser's classification and for semantic analysis;
  [dcl.fct.default]/9 then makes `int f(int x = x)` ill-formed, and `int f(int T = sizeof(T))`
  takes the size of the parameter whatever `T` names outside. Before, only the parameters before it
  were in scope there. GCC does not put the parameter in scope (catalogue,
  `default-argument-own-parameter`).
- **[D]** [class.base.init]/2: the lookup of a mem-initializer-id ignores the constructor's
  function parameter scope: it is made with the chain without that scope
  (`State.withoutInnermost`).
- **[I]** Complete-class contexts ([class.mem.general]/7) keep the design of this section: the
  outermost class parses the default member initializers and member function bodies of it and of
  its nested classes, kept as tokens, at its closing brace, in declaration order. A class scope
  holds no names of its own: a search in it reads the class's record, so from a point in the
  member-specification it finds the members declared before that point, and from a complete-class
  context, parsed when the record is complete, every member, which is the search from after the
  class of section 2.4. Analysing stored token ranges on demand (DESIGN.md, component 3) is not
  needed for this, and waits for the cycles it must diagnose (CWG 2335, default arguments).
- **[D]** Semantic analysis binds each unqualified-id in an expression to what the parser's lookup
  answered there, not by a search of its own: the syntax tree records with the name the lookup set
  `classify` found (`Ref`: the IDs of the declarations' events, latest first, those of the kind
  found, [basic.lookup.general]/3, /4; and the naming class of a member found in
  the scope of a class, [class.access.base]/5), and each declaration in the tree carries the ID of
  its own event. Semantic analysis keeps the entities by those IDs (`Env.decls`, C++ `entityOf`):
  a variable, parameter, enumerator or enumeration name when it is declared, a member of a class at
  its point of declaration in the member-specification (a member function too since S21), with
  what its declaration says of it, checked at the closing brace against what the complete class
  says (`classEntities`, S12). A name denotes the entity of the first declaration of its
  lookup set that has one (`Env.bound`); a member found from a class derived from the one that
  declares it is named in the naming class (`via`); a call's candidates are the functions whose
  declarations are in the set ([over.call.func]/3). `Formal/Binding.lean` proves that the set
  starts with the declaration found and that a name is bound only to the entity of a declaration
  of its set. The conflicts of a declaration with earlier ones ([basic.scope.scope]/4,
  [basic.scope.block]/2) are judged against what the innermost lookup found before it, which the
  tree records with the declaration (`prior`), not against scopes of semantic analysis; scopes of
  its own are gone (`Env.scopes`, the C++ `vars`). Every existing program translates as before; one
  bug was found and fixed: semantic analysis's scope of a class in its member-specification held
  only its static members and enumerators, so `struct S { int a; static const int n = sizeof(a); };`,
  a bit-field width `sizeof(a)` and a member enumerator `N = sizeof(a)` were called ill-formed
  ('a' was not declared), where [class.member.lookup]/3 finds the data member and
  [expr.prim.id.general]/4 lets an unevaluated operand name it (probes
  `lookup-member-unevaluated-in-*`).
- **[D]** Completeness of a class or an enumeration ([basic.types.general]/5, [class.mem.general]/8,
  [dcl.enum]/6) is answered from the log: complete at a point exactly when its `complete` or
  `enumComplete` event precedes it (`Lookup.isComplete`, a query over the log like `classify`;
  `Formal/Binding.lean`, `isComplete_iff`, monotone and reusable). Semantic analysis keeps the point
  it has reached (`Env.point`): it starts where the previous top-level declaration ended and moves
  past each declaration and each class's or enumeration's completion as analysis reaches it; a
  complete-class context is analyzed at the point where the parser parsed it, once the outermost
  class was complete (MODEL 2.4; `MemberDecl.initPoint`, `MethodDef.bodyPoint`). What analysis
  recorded of a class or an enumeration is used only where the log says it is complete there
  (`Env.cls?`, `Env.enum?`); an instrumented run over every test program found no point where the
  two disagreed.
- **[D]** The member lookups semantic analysis makes are uses of `classify`, run at the point it has
  reached. The lookup context of a member-qualified name is the type of its object expression
  ([basic.lookup.qual.general]/2), which semantic analysis knows only once it has analysed that
  expression, so it asks the lookup of the name after `.` or `->` itself, from the point where the
  name appears (/3); so too the lookup after a nested-name-specifier nominating a class, in `C::m`,
  `&C::m` and `E.C::m` ([class.qual]/1), and of a designator's identifier, whose lookup set "in C
  ([class.member.lookup])" decides what it designates ([dcl.init.aggr]/3.1). The query is the
  parser's, `classifyQ` with `.own c` and then `.member c` (a class's own members and its
  injected-class-name, then the merged lookup sets of its base classes, [class.member.lookup]/3 to
  /6), over
  the log up to the point (`Lookup.classifyAt`, `Env.lookupMember`; C++ `State::classifyAt`,
  whose reads see the log up to the point, and `Sema::lookupMember`). It reads neither the scope
  chain nor the class-heads (which only the access of member types found by an unqualified search
  in a class scope reads), so it is asked with no scope chain and the access context of the
  construct, and its reads are recorded like the parser's: `--check-reuse` covers it. The name is
  bound to the entity of its lookup set (`Env.bound`): a data member's entity carries its index
  among the subobjects of its class (`VarInfo.field`, set at its point of declaration by its
  position, S12), a static
  data member's is its variable, an enumerator's its value; the base class subobject path is the
  hops from the naming class to the class that declares the member; access is checked as named in
  the naming class ([class.access.base]/5); and a member call's candidates are the member functions
  whose declarations are in the set ([over.match.funcs.general]/1, `MethodInfo.id`). A
  mem-initializer-id that is not a type is bound by the declarations the parser's lookup found, from
  the chain without the constructor's parameter scope (`MemInit.ref`, [class.base.init]/2); it must
  be a non-static data member of the constructor's class itself. The access rules' view of base
  classes (`Env.view`) is the base classes the log's `define` events before the point give
  (`Lookup.viewAt`): analysis moves its point past a class's `define` event when it reaches its
  class-head, so in its member-specification its base class is known without a record of classes
  being defined. `Formal/Binding.lean` proves that the lookup set starts with the member found, that
  the member bound is the entity of a declaration of the set, and that a call's candidates are in
  the set (`lookupMember_bound`, `candidates_in_set`); `classify_reuse` covers these lookups and
  the view (`classifyAt_reuse`, `clsAt_reuse`). Every existing program translates as before, in
  both implementations, messages included. A designator may name a member of an aggregate base
  class (/3.1, the lookup set's subobject an aggregate base of C), which Clang and GCC do not
  implement (catalogue, `designator-base-member`); one that names a member a derived class hides
  designates the derived class's member.
- **[I]** What semantic analysis still matches by name, since the rule is not name lookup or the
  question is about one list: the member function a qualified declarator-id defines outside its
  class (declaration matching, [dcl.meaning.general]/3, with the member function's
  parameter-type-list and qualifiers; a static data member so defined is the variable of its key
  `member(class, name)` in the table of variables since S11, section 3); the members of a class's anonymous union members and its
  enumerators of member enumerations when the class checks them against its other members
  ([class.mem.general]/8); duplicates within one list: members, enumerators, parameters
  ([basic.scope.scope]/4) and mem-initializers ([class.base.init]/5). A class's records
  (`ClassInfo`) are reached by the class found, and within them a member by its index.
- **[D]** [basic.lookup.qual.general]/3: a qualified name is looked up in its lookup context from
  the point where it appears, so `C::m` in the member-specification of `C`, outside a complete-class
  context, finds the members declared before it and those of its base classes
  ([class.member.lookup]/3, /4 and its note): `struct S { static const int n = 3; static const int
  m = S::n; };` is well-formed, and `sizeof(S::x)` there names the data member `x` declared before
  ([expr.prim.id.general]/4). Both implementations called these ill-formed ("the class is incomplete
  here") until S9, though Clang and GCC accept them (probe `lookup-qualified-incomplete`). A static
  member or an enumerator so named is the entity its declaration bound; a data member gives the type
  it was declared with.
- **[D]** A non-static data member has its entity from its point of declaration ([basic.scope.pdecl]/1),
  not from the completion of its class (S12): `elabItems` (C++ `elabItems`) binds it, as analysis
  reaches the member, with its type, qualification (an array of const elements included), width
  ([class.bit]/1), access, class and its index among the subobjects of the class: after the base
  class subobject, the first ([class.derived.general]/2), and the members declared before it that are
  subobjects (`dataEntity`); and moves the point past its event, so a search from there finds it
  ([class.member.lookup]/3). A bit-field's event follows its width, which is analysed before it. The
  members of an anonymous union member are bound at its declaration, the union being complete at its
  own closing brace ([class.mem.general]/11), as members of the class with the anonymous union
  member's access, the union and their index in it (`anonEntity`, `VarInfo.anonOf`). At the closing
  brace the class checks that the entities bound to its members' events are what the complete class
  says of them (`classEntities`, `Env.boundAre`; C++ `entitiesBound`), and stops with an internal
  error if not; `Formal/Binding.lean` proves that a passing check means they are exactly those
  (`entities_checked`). So class member access `E.m`, `E->m`, `E.C::m`, `C::m` and `&C::m` are built
  from the member's entity, whether its class is complete or, in the definition of that class
  ([expr.ref]/5; [expr.unary.op]/3 asks for no complete class), being defined, the definition of a
  nested class included (`Env.beingDefined`, `Env.accessOk`); the base class subobjects come from
  the log's `define` events (`Env.toBase` through `Env.view`, not `ClassInfo.base`, which a class being
  defined does not have yet). A member declared after the point is not found: "no member named ...
  declared before this point". `lookupMember_bound` holds for a class being defined as for a complete
  one, and `memberLookup_found` carries it to the lookups these constructs make. Every program that
  ran before translates as before, but for those [class.member.lookup]/6 makes ill-formed with no
  diagnostic required, which are now diagnosed (below; no test had one); these did not run and now do, as GCC runs them (Clang rejects
  `E.m` there, catalogue `member-access-in-class-definition`): `E.m` and `E->m` in the
  member-specification of the class of `E`, `&C::m` there, and `C::m` naming a member of an anonymous
  union member before `C` is complete. Bugs this fixed, in both implementations: `C::m` in a bit-field
  width or a member enumerator's value naming a data member declared before was called ill-formed,
  analysis's point not moving past data members; an unqualified name of a member of an anonymous
  union member there was called undeclared; `sizeof` of such a member that is a bit-field, named
  without an object, was accepted, its entity having no width ([expr.sizeof]/1).
- **[I]** [class.member.lookup]/6: a search in the scope of a class `T` whose result differs from that
  of a search in `T` from a complete-class context of `T` makes the program ill-formed, no diagnostic
  required. The subset reaches such programs: `struct B { int x; }; struct S : B { static const int
  n = sizeof(S::x); char x; };` finds `B::x` from the point and `S::x` from the complete class, and
  so does `s.x` there; Clang and GCC accept the first. Policy: the reference diagnoses it where it
  cheaply can, which is every member lookup semantic analysis makes in a class being defined (`E.m`,
  `E->m`, `E.C::m`, `C::m`, `&C::m`): analysis runs a top-level declaration once the parser has read
  all of it, so the log already holds the whole class and its `complete` event, and the search is
  asked again from the point past that event and the declaration sets compared
  (`Env.differsFromComplete`, `Env.memberLookup`; C++ `memberLookup`). The searches in a class scope
  that the parser's unqualified lookups make in a member-specification are not compared, so
  `int x; struct S { static const int n = sizeof(x); char x; };` runs, as the compilers run it
  (`lookup-unqualified-differs-complete.cpp`); comparing them needs the parser to keep those
  searches until the class is complete. Member function calls reach the case since S21: `C::f()`,
  `E.f()` and `E->f()` are compared as data members are
  (`ill-member-call-in-class-differs-complete.cpp`, `ill-member-call-in-class-object-differs-complete.cpp`),
  while an unqualified `f()` is bound by the parser's lookup, which is not compared, so
  `static int f(long); static inline int x = f(1); static int f(int);` calls `f(long)`, as Clang and
  GCC do (`member-call-in-class-unqualified-differs-complete.cpp`). Since S28 the sets compared are
  those after [namespace.udecl]/11's hiding (section 11), and member using-declarators naming functions
  take part: `D::f(0)` before `using B::f;` and `D::f(char)`, or between the using-declarator and a
  `D::f(int)` that hides `B::f(int)`, is diagnosed (`ill-mudecl-fn-in-definition-differs.cpp`,
  `ill-mudecl-fn-in-definition-hidden.cpp`), an unqualified `f(0)` there runs as the compilers run it
  (`mudecl-fn-in-definition-unqualified-differs.cpp`), and a search after both, from a default member
  initializer or a member function body, agrees (`mudecl-fn-in-definition.cpp`,
  `mudecl-fn-in-definition-before-after.cpp`).
  Tests of programs ill-formed with no diagnostic required say so in their expectation, and
  `tests/run/run.py` then lets a compiler accept them.
- **[D]** Where an expression of a member-specification is evaluated: one that must be a constant
  expression at analysis time (a bit-field width, a member enumerator's value, the initializer of a
  `const` static data member of integral or enumeration type, [class.static.data]/4) is evaluated by
  constant evaluation, which reads constants and types only (`sizeof`), never a layout, so it needs
  nothing of the class being defined but the types of its members; it cannot read the value of a
  member of an object of that class, since no such object is usable in constant expressions there (a
  variable of the class cannot be defined in it, and `s.a` of a `static S s;` declared there is not a
  constant, [expr.const.core]/2, so it stops as any other value not usable in constant expressions:
  "not a constant expression"). An inline static data member's initializer ([class.static.data]/4)
  that is a constant initializer reads no layout either (`&S::b` is the member's index); any other is
  dynamic initialization, run by the machine with the other non-block variables in their order
  ([basic.start.dynamic]/3), after the class is complete, so its layout and the cells of subobjects
  exist then; a default member initializer and a member function body are complete-class contexts.
  So the machine needs nothing new for accesses built in a class's definition, nor for the member
  function calls built there since S21: one in an inline static data member's initializer is part of
  its dynamic initialization, run once the class is complete, and runs the definition of its `FunId`
  (`Program.def?`), a virtual one by the record of the dynamic type, as any call does; S19's checks
  apply, so `s.g()` there for `S::s`, defined after the member and so initialized after it
  ([basic.start.dynamic]/3), is undefined if S has a non-trivial constructor ([basic.life]/7,
  `ub-member-call-in-class-before-ctor.cpp`) and runs if its constructor is trivial. (`E.m` for a static
  member `m` is `(E, m)`, a constant expression when `m` is one: the comma's left operand, naming a
  variable, evaluates nothing [expr.const.core]/2 excludes, [expr.comma]/1; both implementations
  lacked the comma in constant evaluation before S12.)
- **[D]** A member function has its record from its point of declaration ([basic.scope.pdecl]/1),
  not from the completion of its class (S21), as a data member has its entity (S12). As analysis
  reaches a member function among the members (`elabItems`, by `MethodDef.place`), `Env.declareMethod`
  (C++ `declareMethod`) decides its function from its key (section 3), binds its entity, moves the
  point past its event, and, for one that is not a constructor, a destructor or an assignment
  operator, binds its record (`Env.recs`, by its event): its name, return and parameter types, cv- and
  ref-qualifiers, `static`, access, `deleted`, its `FunId`, and whether it is virtual, declared
  `virtual` or overriding a virtual function of a base class ([class.virtual]/1, /2), the base classes
  being complete at the base-clause ([class.derived.general]/2). Whether it is pure or `final`, the
  checks of its declaration (`checkM`) and of overriding, and the class's table of final overriders
  stay at the closing brace, with their messages; there the class checks that the records bound are
  what the complete class says of its member functions but for pure and `final` (`Env.recordsAre`;
  C++ `recordsBound`), with an internal error if not. `Formal/Binding.lean` proves that a passing check
  means the records are exactly those (`records_checked`). A call of a member function in the
  definition of its class ([expr.ref]/5) takes as candidates the records whose events are in the
  lookup set (`Env.candidates`; `candidates_defined_in_set`); in a complete class it takes those of
  `ClassInfo.methods`, as before (`candidates_complete`), so a complete class keeps its path exactly.
  `C::f()` in the member-specification is looked up from the point with the comparison of
  [class.member.lookup]/6 (`Env.memberLookup`), a member declared later giving "no member named ...
  declared before this point"; `C::f()` and an unqualified `f()` where there is no `this` (outside a
  complete-class context, [expr.prim.this]/4, /6) take the contrived object of [over.call.func]/3, so
  a non-static member function selected for one makes the call ill-formed, in an unevaluated operand
  too, since only a non-static data member may be named there without an object
  ([expr.prim.id.general]/4): "the member function ... is called without an object". `E.f()` and
  `E->f()` take `E` (/2). A call of a function that returns the class being defined is a prvalue of an
  incomplete class type, ill-formed even in `sizeof` ([expr.call]/15, [basic.lval]/9). The call node
  carries the selected function's `FunId` and, for a virtual function called without qualification, a
  `VCall`. Constant evaluation evaluates no call (no function of the subset is constexpr, still after S40,
  [expr.const.core]/2): a call in a bit-field width, a member enumerator's value or a const static data
  member's initializer is "not a constant expression" with the existing messages. Every program that
  ran before translates as before, its `events` output but for the order of the table of functions
  (section 3); these stopped as not in the reference yet and now run or are ill-formed: `S::f()` in
  `sizeof` there (`member-call-in-class-sizeof.cpp`, formerly `later-member-call-in-class.cpp`),
  calls in inline static data members' initializers, of the class's own functions, a base class's and
  an enclosing class's, overloads, private and protected ones; and `E.f()`, `E->f()` there, which GCC
  runs and Clang rejects (catalogue `member-access-in-class-definition`, probes 17 to 24). Not in the
  reference yet, as before: an assignment `s = t` to an object of a class in its definition (the member
  candidates are a search in its scope, [over.match.oper]/3, and assignment operators have no records
  before the closing brace; before S21 it was called ill-formed, "the class is incomplete here",
  though with a user-declared `operator=` declared before it the draft makes it well-formed; Clang and
  GCC reject it, Clang as any member access into the class there, GCC calling `S::s` of incomplete
  type: a catalogue entry once the reference runs it); default arguments of member functions (`later-default-arg-member.cpp`). A
  constructor call `S(1)` there is a prvalue of an incomplete class type, ill-formed as before
  ([basic.lval]/9).
- **[D]** A derived-to-base conversion needs the derived class complete: a pointer to `D` converts to
  a pointer to its base class `B` only where `D` is a complete class type ([conv.ptr]/3), and so `B`
  is reference-compatible with `D` only there ([dcl.init.ref]/4), the implicit object parameter of a
  member function of `B` included ([over.match.funcs.general]/4, /5). The C++ implementation required
  it (`baseSteps` through the class's record); the reference did not (`Env.baseSteps`, `icsObject`), so
  until S21 it accepted `static inline B* p = &d;` and `f(d)` for `int f(B&)` in the definition of `D`,
  which the C++ implementation calls ill-formed; no test had either. Both now require it, and `d.h()`
  there, `h` a non-static member function of `B`, is ill-formed: "the object expression ... does not
  convert to the base class that declares it" (GCC agrees; Clang accepts `&d` converted there,
  catalogue `base-conversion-incomplete-class`, and rejects the others).
- **[D]** Found in S21, fixed in S46: a variable with static storage duration initialized by a
  pointer converted to a base class, `B* S::p = &S::s;`, is an address constant and so
  constant-initialized ([basic.start.static]/2, [expr.const.core]); until S46 both implementations recognized
  only addresses without a conversion (`constInit`, `constAddr`), so they initialized it dynamically,
  and a variable initialized before it that read it read a null pointer, where Clang and GCC read the
  address. Constant evaluation now converts (MODEL 9.2's [D] of S46, `constPtr` of `.upcast`, `.downcast`,
  `.downcastRef`, `constPath` of `.base` through a virtual base class), and `constInit` accepts what it finds through
  `constPtr`, never by recognizing the node, so undefined conversions stay out
  (`constexpr-pointer-base-order*.cpp`). The conversion to a virtual base class, whose result depends on the most
  derived object ([conv.ptr]/3), is constant too: constant evaluation knows that object ([I] of MODEL 9.2, from
  [expr.const.core]/2, /9; Clang and GCC initialize `A* p = &d;` statically). S22's gap for a run-time `dynamic_cast` in
  such an initializer is closed by S50 where the dynamic type is known (MODEL 9.2's S50 [D] and [I]: `void* v =
  dynamic_cast<void*>(pb);` or a downcast of `pb` for a constexpr `pb` into a constexpr object is constant
  initialization); for a `d` not usable in constant expressions (`void* v = dynamic_cast<void*>(&d);`) it stays dynamic
  by the [I] that its dynamic type is constexpr-unknown (catalogue `dynamic-cast-pointer-static-object-order`, GCC);
  `B* p = dynamic_cast<B*>(&d);` ([expr.dynamic.cast]/4, the implicit conversion's node) is constant since S46.
- **[D]** (S46) The machine performs the constant initializations at the program's start as the constant expressions
  they are (`State.constPhase`, C++ `constPhase`): [expr.const.core]/9 treats every object whose lifetime did not begin
  within the evaluation as "a specific instance of that object ... whose lifetime and that of all subobjects ...
  includes the entire constant evaluation", so the checks of the construction states and of the records of the dynamic
  type ([class.cdtor]/1, /3, [conv.ptr]/3, [basic.life]/7, /8: `checkStarted`, `checkDerivedBases`, `checkVirtual`) are
  not made there; semantic analysis classifies an initialization as constant only where constant evaluation meets no
  undefined operation. Bug of S19 found and fixed: `const B& r = d;` and `int* q = &d.m;` at namespace scope, for a `d`
  whose constructor is user-provided, were constant-initialized (`constPath` through members and non-virtual bases)
  but the machine evaluated them with the run-time checks before `d`'s constructor began and called the program
  undefined ("a base class of an object referred to before its constructor begins [class.cdtor]/1"); Clang and GCC
  run it (`constexpr-pointer-base-order-reference.cpp`). **[I]** (S46) [class.cdtor]/1's first example says
  `A* pa = &bobj;`, `int* p1 = &bobj.a;` and `int* p2 = &bobj.y.i;` before `bobj`'s construction have undefined
  behavior; by [basic.start.static]/2 with [expr.const.core]/9 they are constant initialization, so nothing refers to
  `bobj` before its constructor begins, and both tools run them as Clang and GCC do
  (`cstate-cdtor1-example-constant.cpp`; the example's comments describe dynamic initialization, candidate Core issue).
  The forms of the example by functions, dynamically initialized, stay undefined (`ub-cstate-cdtor1-example-*.cpp`).
- **[I]** The two other constructs listed here as not in the reference yet until S13, a pointer to a
  member of an anonymous union member and a mem-initializer naming one, run since S13 (the anonymous
  union entries above).
- **[I]** Not accepted yet: an opaque-enum-declaration, an enum-specifier
  after other specifiers or in a `for` statement, and a variable declared
  before an enumeration of the same name in one scope.
- **[I]** A reference is never usable in a constant expression, though
  [expr.const.init]/6 allows a constant-initialized one.
- **[I]** `sizeof` of an array inside its own initializer is rejected while
  the bound is unknown only when the operand names the variable directly;
  the type is not tracked as incomplete ([dcl.array]).
- **[I]** A relational comparison that [expr.rel]/4 does not order, and
  equality between a past-the-end pointer and a pointer into another
  allocation, stop as `unspecified` ([expr.rel]/4, [expr.eq]/4) instead of
  choosing a result.

## Prior models

| Area | Model | Mechanized | Used here |
|---|---|---|---|
| Refinement and UB | CompCert (Leroy) | Coq | section 1 |
| Subobjects, dominance | Wasserrab, Nipkow, Snelting, Tip 2006 | Isabelle | section 11 (contrast) |
| Layout | Ramananandro, Dos Reis, Leroy 2011 | Coq | section 10 |
| Construction states | Ramananandro, Dos Reis, Leroy 2012 | Coq | section 9.1 |
| Bytes and fragments | CompCert memory v2; CH2O (Krebbers 2015) | Coq | section 9.1 |
| Provenance | PNVI-ae-udi (Cerberus) | executable | section 9.4 |
| Concurrency | Batty et al. 2011; RC11 (Lahav et al. 2017) | HOL4; paper | not used |
| Templates | Siek and Taha 2006 | Isabelle | not used (type parameters only) |

No published formal model was found for: modules and reachability, the ODR,
"same entity", substitution failure, points of instantiation, constraint
satisfaction, overload resolution's order properties, constant evaluation, or
implicit object creation. Sections 2 to 8 and 9.2 to 9.4 are therefore first
formulations and have had no independent review.
