# kijun: design

**Goal:** a spec-perfect, mathematically reasoned C++ compiler, recording on the
way how existing compilers differ from the standard and from each other.

The repository therefore expresses three things:
1. **The standard**, as an executable Lean definition of the working draft in
   `spec/`, read strictly.
2. **How Clang, GCC and MSVC depart from it**, including non-standard features
   such as `#pragma once`, as a checked catalogue.
3. **A compiler** in C++ that agrees with (1), and with (2) when asked to
   behave like one of them.

This document records the architecture decisions and their reasons. The
definitions they rest on are stated mathematically in [`MODEL.md`](MODEL.md);
section numbers below refer to it.

## Principles

1. **Each rule is specified once in Lean and implemented once in C++**, and
   cites its paragraph in both, e.g. `[over.ics.rank]/3`.
2. **Every semantic question is asked in a context** (MODEL 2.3): a lookup
   point, a point set, a scope, an access context and a template context.
3. **Committed facts are never retracted.** Translation only adds facts.
4. **Every choice the standard leaves open is explicit configuration**, never
   silent behavior.
5. **Guarantees are stated with their limits** (see "Limits"). Tests can refute
   an invariant; only construction can establish it.

## Core decisions

### Storage: one schema, typed IDs
- Every node kind is declared once in a schema. The reader, writer, structural
  hash, structural equality, printer, visitor, substitution transform and
  invariant checker are generated from it. Reason: hand-kept copies drift apart.
- Nodes live in per-kind tables and refer to each other by typed 32-bit IDs.
  Limit: 2^32 entries per table, counting everything imported.
- A structural hash only selects candidates; equality is decided by comparison.
- Source locations are 64-bit and index a lossless token store that records the
  macro-expansion tree.
- The generator is `build/schemagen` (`src/schema/gen.cpp`, C++20 without the standard library).
  So far its one schema is `schema/events.schema`: the event log of the language subset and the
  tables of entities, namespaces, classes, enumerations, functions and variables. From it it writes the typed
  IDs (`EventId`, `ScopeId`, `NsId`, `ClassId`, `EnumId`, `FunId`, `VarId`, and `TempId`, which numbers the
  temporaries a reference extends and indexes no table) to `formal/Cxx/Ids.lean` and
  `src/lang/ids.h`, and the rest to `formal/Cxx/Sema/Events.lean` and `src/lang/events.h`: the event
  type and the keys of entities (`ClassKey`, `EnumKey`, `Fun`, `VarKey`) with their constructors (one flat C++
  record whose fields are shared by name across alternatives), the C++ table of each node indexed by
  its ID with the pools of its own lists, the equality-keyed tables (below), the read type and its
  relation `matches` to the events that answer a read (the invalidation rule of tracked reuse, so the
  two implementations cannot drift on it), and a printer whose text the two implementations must
  produce alike (`tests/run/events.sh`). The IDs are a module of their own, the lowest of the
  subset: types carry the IDs of classes and enumerations (`Ty` in `Ast.lean`, `Type` in `lang.h`),
  and the events name types, so the IDs cannot be generated with the events (`Events.lean` imports
  `EventTypes.lean`, which imports `Ast.lean`); a module below `Ast.lean` breaks that cycle without
  moving the types onto the schema first. The generated files are checked in; `make generate`
  rewrites them and `make test` fails if they are stale. Types the schema names but does not define
  (`Kind`, `Region`, `Access`, `Ty`, `RefQual`) are written by hand in `EventTypes.lean` and
  `eventtypes.h`, with their printers.
- The `define` event records a class's direct base classes as two lists of one length, `bases`
  (`ClassId*`) and `baseAccess` (`Access*`), in the order of the base-specifiers (S15; before it,
  `base:ClassId?` and one `baseAccess`). Reason: a class has any number of direct bases, each with its
  own access, and the order is the order of their subobjects and of their merge in class member
  lookup ([class.derived.general]/2, [class.member.lookup]/4); they stay in `define`, not one event
  per base-specifier, since the class scope begins after the whole base-clause
  ([basic.scope.class]/1), so no lookup point sees part of it, and the read `.cls c` already answers
  them. Two lists rather than a list of pairs because a field is an ID, an extern, `Bool`, `Nat` or
  `String`; the printed log changed accordingly (`bases=[..] baseAccess=[..]`) for every class.
- `define` also records the indices of its base-specifiers that contain `virtual` (S16,
  `virtualBases:Nat*~`). Reason: whether a base is virtual decides the subobjects ([class.mi]/4, /6),
  so lookup sets, access and conversions need it at every point in the class scope, as they need the
  bases; it is a property of the base-clause, committed with it at the `{`, and the read `.cls c`
  answers it, so tracked reuse needs no new read. A list of indices rather than a third parallel list of
  `Bool`s because it is empty for every class without a virtual base, and the schema's new form `*~`, a
  list printed only when it is not empty, then leaves the printed log of every program without a virtual
  base-specifier exactly as it was (the generator writes the test in both printers).
- A using-directive is an event, `usingDirective` (S25), with the scopes of the namespaces enclosing the
  one it nominates (`encl:ScopeId*`), and the read `directives(scope)` answers it, so the search of
  [basic.lookup.unqual]/2, which asks which scopes contain a nominated namespace, and the inline
  namespace set, from the directives the draft inserts for inline namespaces (`isInline`), read the log
  only through reads; `NsKey` has `unnamed(scope)` for the unnamed namespace of a scope. Reason: a
  directive's effect depends on where it is and what precedes the point, as a declaration's does, so
  it belongs in the log, and tracked reuse needs a read that a directive answers. Programs without
  these constructs print the same log.
- A using-declarator is an event of its own, `usingDecl(scope, name, kind, target)`, one for each
  declaration it names (S26), and the read `names(scope, name)` answers it as it answers a `decl` of the
  name there, so a search reads a scope's using-declarators where it reads its declarations and replaces
  each by its `target` ([basic.lookup.general]/3), with no new read. Reason: the set it names is fixed at
  its locus ([namespace.udecl]/9), so the events say all there is to know of it; a `decl` with a kind
  holding the named declarations would need a list of kinds inside the hand-written `Kind`, and every
  reader of `decl` takes its event to be the declaration of an entity. Programs without using-declarations
  print the same log.
- A member using-declarator is an event of its own, `memberUsing(cls, access, name, kind, target)`, one for
  each declaration it names (S27), and the read `member(cls, name)` answers it as it answers the class's
  `member` events of the name, so a search in a class's scope reads its using-declarators where it reads
  its members and replaces each by its `target`, with the using-declarator's access, no new read. Keyed by
  the `ClassId`, as members are, not by a `ScopeId`: the parser opens a class scope anew for each
  complete-class context and out-of-class definition, so a class's scope is not one `ScopeId`, while its
  members are one set by its class; and not a `member` with a new kind, since a using-declaration declares
  no member ([class.mem.general]/4) and every reader of `member` takes its event for a member of the class.
  Programs without member using-declarations print the same log. S28 adds nothing to the log: the parser
  has no function signatures, so /11's hiding of base member functions is semantic analysis's, applied to
  the lookup set each search answers (`Env.hide`), and a member using-declarator's /14 check, which depends
  on it, records the declarations not accessible at its locus (`MemberUsing.inaccessible`, the query
  `inaccessibleQ`) for semantic analysis to apply to those the using-declarator names. S29 adds nothing to the
  log either: a using-declarator that names constructors ([class.qual]/1) binds no name ([namespace.udecl]/2),
  so no search may find it and no read needs it; constructors have no events, and semantic analysis takes it
  from the class's definition (`ClassDef.inherits`) at the closing brace (MODEL.md 2.1). S30 adds nothing to the log
  either: a using-declarator naming `operator=` names the result of the search for `operator=` in its base
  class, which finds that class's implicitly declared copy and move assignment operators, members without
  events, so the log cannot answer it, and nothing in the subset searches `operator=` in the log (`x = y` takes
  its candidates from the complete classes' records); the parser records it on the class's definition
  (`ClassDef.assignUsings`) and semantic analysis takes the set from the complete base class
  (`ClassInfo.assignSet`) at the closing brace (MODEL.md 2.1). Events for implicitly declared members would
  change every program's log. S31 adds nothing to the log or the reads: a class or an enumeration declared
  beside a declaration of another kind of its name is a `decl` or `member` event as before, and the reads
  `names(scope, name)` and `member(cls, name)` answer it; only what the searches keep of the events they read
  changed ([basic.lookup.general]/4), so `Read.matches` and the reuse theorem are unchanged. The members of
  anonymous unions, which a class of their name conflicts with although the log records them as non-types,
  are a list the parser keeps beside the log (`State.anonMembers`), cut with it. S32 adds nothing to the log or
  the reads either: [namespace.udecl]/8 for member functions moved to semantic analysis, after /11's hiding, and
  the parser tells member functions from the other non-types by a second list beside the log
  (`State.memberFns`); a program the parser rejected before gains only the second using-declarator's
  `memberUsing` events, which the read `member(cls, name)` already answers, and the class search, a function of
  what it reads, gives each declaration once (`onceEach`), so `Read.matches` and the reuse theorem are unchanged.
- A using-enum-declaration adds a read and no event (S35): it is equivalent to a using-declaration for each
  enumerator ([enum.udecl]/2), so it commits the `usingDecl` or `memberUsing` events of those using-declarators,
  which the reads `names` and `member` already answer; but the parser keeps no table of names, so to know the
  enumerators it reads the log through `declsIn(scope)`, answered by every `decl` event of a scope (the
  enumerators of an enumeration scope, in the order of the enumerator-list), the lookup `enumerators(s)` of the
  classification query making it. Reason: the enumerators are declarations of the log, so their list must be a
  read for tracked reuse to cover it (`Formal/Lookup.lean`, `declsIn_matches`, `enumerators_reads`); a read keyed
  by the scope rather than by the enumeration because the enumeration scope is what the enumerators' events name,
  and `enumScopeOf` gives it as for `using E::a;`. The generator needed no change: a read alternative may match on
  a subset of an event's fields. Programs without a using-enum-declaration print the same log.
- S36 adds nothing to the log, the reads or the schema: an anonymous union of a namespace binds its members'
  names by the `decl` events a block's does, its variable is the table's `anon(cls)`, and `static` is recorded on
  the syntax tree's declarations (`VarDecl.static`, `FunDef.static`) and a function's linkage in semantic
  analysis's signature (`FunSig.internal`), since no lookup depends on linkage in one translation unit. Programs
  without these constructs print the same log.
- A field of type `T?~` is an optional printed only when present (S24), as `T*~` is a list printed only
  when not empty: `Fun.free`'s namespace, `ns:NsId?~`, so that the printed table of functions of a
  program without a namespace-definition stays as it was. In C++ the test is the ID's `NONE`, or the
  extern's `none` value.
- `table NAME of NODE id ID` declares a table of NODEs whose identity is equality of keys, indexed
  by ID. The generator writes for it, in Lean, an instance of the one table of `formal/Cxx/Table.lean`
  (`declare`, which finds the key or adds it at the end, `find?`, which finds it without adding it,
  `get?` and the printer), whose properties `Formal/Entities.lean` proves once for all such tables;
  in C++ a struct with `declare`, `find`, indexing by the ID, `truncate` and the printer; and equality of its keys (`deriving DecidableEq`, `operator==`),
  which is why a key has no lists. The tables of classes and enumerations are such tables (S10): the
  parser decides each class's and enumeration's ID from its key and keeps the tables with the log in
  its lookup state (`Lookup.State.classes`, `.enums`), which a parse hypothesis that fails truncates
  with the log, and so is the table of named namespaces (S24, `Namespaces` of `NsKey`, `.namespaces`).
  So is the table of variables (S11), which semantic analysis keeps (`Env.vars`,
  `Program.vars`; "Entities"). A field of a node is an ID, an extern, `Bool`, `Nat` (a position, as
  in a parameter's key) or `String`, optional or a list.
- The table of functions is not such a table: two keys are of one function when the declarations
  correspond ([basic.scope.scope]/3, /4; [dcl.link]/7), which is not equality of fields
  (`Fun.same`), so its rule of identity and its `declare` stay written by hand in both languages
  (`formal/Cxx/Sema/Entities.lean`, `src/lang/entities.h`), over an `Array Fun` indexed by `FunId`.
  What the generator still lacks for it is a way to state a rule of identity other than equality.
- Still to generate, as each table moves onto the schema: the reader and writer (module files,
  component 11), structural hash and equality, the visitor, the substitution transform and the
  invariant checker. The entities came first: functions (S8), then classes and enumerations (S10),
  then variables (S11), with IDs decided from their keys in place of the key strings by which the
  machine found functions, the token positions that identified classes and enumerations, and the
  counter that variables shared with the temporaries the machine creates. Next is the typed tree's
  nodes (`TExpr`, `TStmt` and their C++ mirrors), whose hand-written traversals (`kids`, `calls`,
  `odrUses`, `Sequencing.expr` in Lean; `odrUses`, `exprCalls`, `seqExpr` in C++) the visitor
  replaces; then types, interned with a `TypeId`, in place of `Ty` values in Lean and the
  hand-interned `Types` in C++. Until a table moves, its IDs stay what they are.

### Types and expressions (MODEL 4)
- Type identity is ID equality on interned canonical nodes.
- Signature equivalence is a separate comparison on as-written trees, used for
  declaration matching and mangling.
- Every instantiation-dependent construct keeps its as-written tree, and
  substitution runs on that tree, never on the canonical form.

### Entities (MODEL 3)
- An entity has a stable ID decided from its key before any ID naming it is
  published. Entities are never merged afterwards.
- An unnamed class or enumeration is created at its class-head, keyed by its first event; its name for
  linkage purposes ([dcl.typedef]/4, [dcl.enum]/12) is recorded beside the entity once the declarators are
  parsed, not in its key (S38): within one translation unit that key gives the entities [basic.link]/8
  gives. With several translation units the key must include it, and the parser read ahead over the body
  to the declarators before creating the entity (MODEL 3 [I]).
- Default arguments and a variable's declared type belong to declarations, not
  to the entity ([dcl.fct.default], [basic.link]/11).
- A second definition of one entity runs the [basic.def.odr] comparison. It is
  on by default.
- In the language subset the entities with IDs are the namespaces other than the global one, the
  functions, the classes, the enumerations and the variables (MODEL 3). The parser decides a
  namespace's ID from its key, the scope of the enclosing namespace and its name, at the definition
  that introduces its name; a definition that extends it finds it by lookup, and the key must give the
  same ID (S24); the unnamed namespace of a scope has the key of the scope alone, so every
  unnamed-namespace-definition there gets one ID (S25). A namespace alias is a declaration without an
  entity: it denotes its namespace by that namespace's ID (S25). The global
  namespace has no declaration and no ID; keys name it by the scope the log's first event opens. The functions are free functions, member functions, static member functions,
  constructors, destructors and assignment operators, those implicitly declared included; semantic
  analysis decides each declaration's function from its key before it stores the ID, so the
  declarations of one function share one ID; the typed tree names the function a call, a
  constructor's initialization or a plan of destruction runs by its ID, and the machine runs that
  function's definition. Nothing finds a function by a name. The parser decides each class's and
  enumeration's ID from its key (its name and target scope, or for an unnamed one the event of its
  first declaration) before any event, type or tree node stores it; types, events, the typed tree,
  layouts and the machine carry the typed IDs (`ClassId`, `EnumId`). Semantic analysis decides each
  variable's ID from its key (S11; MODEL 3: its target scope and name for a variable of namespace
  scope, its class and name for a static data member, the event of its declaration for one without
  linkage, its function and position for a parameter no event declares, its union for an anonymous
  union variable) before it stores the ID, in its declaration (`declare` in `Elab.lean`), as it
  decides functions' and not as the parser decides classes', because the parameters of implicitly
  defined copy functions and unnamed parameters are keyed by their function, which only semantic
  analysis knows. It keeps the table in its environment (`Env.vars`), which hands it to the program
  (`Program.vars`); every entry stays. The declaration of a static data member in its class and its
  definition outside it get one ID, the definition only if the class's declaration put its key in
  the table. The typed tree names a variable by its `VarId` and a temporary a reference extends by a
  `TempId` from a counter of its own, both through `Obj`; the machine gives each its object: one for
  the program with static storage duration, one per execution of its declaration in each call with
  automatic storage duration (MODEL 14). Nothing finds a variable by its name.

### Translation state and visibility (MODEL 2)
- Translation appends to an event log; the state only grows.
- In the language subset the log holds the parser's declarations: scopes, declarations in
  namespace, block and enumeration scopes, members, classes, the start of a class's definition
  and its completion (`schema/events.schema`, `formal/Cxx/Sema/Lookup.lean`, `src/lang/lookup.h`).
  A state is the log up to a point with the context there (the chain of scopes and the access
  context), so a declaration precedes a point exactly when it is in the log of the state there.
  When a scope ends its declarations stay in the log and the scope leaves the chain. A parse
  hypothesis that fails was never committed: its events are dropped with it (see "Speculation").
  A namespace scope is one scope however many definitions the namespace has: the first opens it
  with an event, each later one enters it again without one, as a function body enters its
  parameter scope again (S24, MODEL 2.1); a class scope, by contrast, is opened anew for each
  out-of-class definition and complete-class context and named by its class. A using-directive is an
  event of the scope it inhabits (S25), the directives the draft inserts for unnamed and inline
  namespaces included, so which directives are active at a point is the log up to it with the chain
  there, as visibility of declarations is; unqualified and qualified lookup read them
  (`directives(s)`), and the inline namespace set of a namespace is read from them too. A
  using-declarator is a declaration of the scope it inhabits, at its locus (S26): its events, one for each
  declaration it names, bind its name there, and a single search replaces it by the declarations it names,
  fixed when it was committed; it introduces no entity. A member using-declarator likewise binds its name in
  its class's scope (S27), which a search there sees from its locus on and from every complete-class context
  of the class; a lookup set records where its declarations were found (`Found.homes`), so access control is
  applied to the using-declarator ([class.access.general]/4).
- There is no single "visible" relation. Lookup uses `precedes` at one point,
  completeness and definitions use `reach` over the point set, and
  argument-dependent lookup uses its own rule. Each query states which.
- Constructs in complete-class contexts use a different point per question
  (MODEL 2.4).

### Query reuse (MODEL 5)
A result is reused only under one of five named categories: tracked, sealed,
point-free, licensed, definitional. The query interface records every read of
the state, which is what makes tracked reuse sound.

In the language subset the first query written this way is name lookup: `classify` is a query
(`formal/Cxx/Query.lean`) that reads the log only through the reads of the schema (the
declarations of a name in a scope, the members of a name in a class, what is known of a class),
so running it records what it read. `Formal/Lookup.lean` proves that at a later point with the
same context, after events that answer none of those reads, the answer is the same, which makes
a remembered answer reusable (`Memo.valid`). The C++ parser can check every such reuse as it
translates (`--check-reuse`; `tests/run/events.sh` does so on every program). It does not reuse
answers yet: the check is how the invalidation rule is tested before anything depends on it.
Semantic analysis asks the same query for the member lookups it makes itself, over the log up to
the point it has reached (`Lookup.classifyAt`), with no scope chain, which those lookups do not
read; their memos are checked the same way, against later points only.

**Recheck mode** re-runs licensed queries at the unit's other points of
instantiation against a scratch copy of the state; nothing it produces is
committed. Results are compared by ODR correspondence, not by ID. Differences
caused by early instantiation are reported separately as a policy-labelled
warning.

### Substitution failure (MODEL 6)
Every rule returns a value or a `Failure{rule, location, kind}`; text is
rendered only when a failure reaches a reporting sink. The substitution
transform maintains the trap and barrier stack. Parsing never pushes a trap.

### Speculation
- **Tentative parsing** runs semantic analysis only where a parse decision
  needs it: classifying a name, or typing an operand to decide a `<`
  ([temp.names]/7). Each analysis is memoized by (token range, scope, the set
  of declarations introduced by the current hypothesis that it bound to), and
  is shared across hypotheses only when that set is empty. [stmt.ambig]/3
  licenses this for names in template arguments; elsewhere it is a policy
  entry.
- In the language subset a parse hypothesis is the reading of a statement as a declaration
  ([stmt.ambig]); its events are committed only if it is accepted (the reference keeps the
  state as a value, the C++ parser restores the log to a mark).
- **Semantic speculation** that fails drops only its result. Events it
  committed stay committed ([temp.deduct.general]/8, note). Its nodes are not
  reclaimed.

### Executable reference in Lean
`formal/` is a Lean 4 package (core library only, toolchain pinned) with two
libraries:
- `Cxx`: an executable reference semantics. Each component's rules are written
  there as total Lean functions before the C++ implementation is built. It
  favors clarity over speed, and is built as the `kijunref` tool.
- `Formal`: proofs of the lemmas of MODEL.md, and of properties of `Cxx`.

The C++ compiler is the product; `kijunref` is its oracle. Every test runs
through both and the results must agree. Reasons: three prose reviews each
found more defects than the last, while a checked definition does not regress;
and when GCC and Clang disagree, comparing against them cannot say who is
right, while comparing against our own stated interpretation can.

The reference grows with the build order. Whether templates and modules get a
full executable reference is decided when those steps start, from the measured
cost per paragraph.

### Dialects and the deviation catalogue
- `formal/Cxx/Dialect.lean` defines a **dialect** as a record of switches. With
  every switch off it is the working draft read strictly.
- Every switch has a **catalogue entry**: the rule it concerns, what the draft
  requires, what implementations do instead, the kind of departure (extension,
  no diagnostic required, unspecified, implementation-defined), and for each of
  Clang, GCC and MSVC whether it has the behavior and how we know (probed here,
  or recalled from documentation).
- Lean checks that each compiler's dialect agrees with the catalogue, and that
  the standard dialect has none of the entries.
- `tests/deviations` holds one probe per entry. Its harness checks three
  things against the installed compilers: the strict result, which compilers
  have the behavior, and that the reference in that compiler's dialect
  reproduces the compiler.
- A behavior of a real compiler that the strict reading rejects is never
  silently accepted. It becomes a switch with an entry, or it stays rejected.
- MSVC cannot be run here. Its entries are marked as recalled, and nothing
  about MSVC counts as verified.

### Language versions
- The reference and the compiler implement the working draft in `spec/`. It is
  the only version defined rule by rule here.
- `-std=c++NN` selects an older standard as a set of **dated switches** in the
  policy object. Each rule that a paper added or changed is tagged with the
  standard it first appears in; an older selection turns the later ones off.
  Defect reports apply to every version, as WG21 intends.
- `__cplusplus` and the feature-test macros are inputs derived from the
  selection.
- Version dependence starts in the lexer: `<=>` is one token from C++20, `[:`,
  `:]` and `^^` from C++26, `0o` literals from C++29.
- Switches are added only as real code needs them, starting with what libc++
  requires. A version counts as supported when the libc++ test suite passes in
  that mode.
- Limit: an older mode means "the draft minus later changes". We make no claim
  of conformance to the text of an older standard, whose sources are not here.

### Termination
Template instantiation and constant evaluation are Turing-complete. Every
unbounded front-end process (parser nesting, instantiation, evaluation, clause
enumeration, recheck) has a depth limit and a step limit in the policy object.
Recursive front-end code, including every generated traversal, checks the
remaining host stack on entry and continues on a new stack segment, so those
limits decide when translation stops.

The constant evaluation of calls (component 7, S52) has the two limits of [implimits] as policy entries,
`constexprDepth` (512 nested invocations of constexpr functions) and `constexprSteps` (1,048,576 full-expressions
evaluated in one constant evaluation); the machine's own fuel and step limit are larger in the constant mode, so the
policy decides, except for a loop that evaluates no full-expression, which meets the machine's step limit (a stop). The
reference has no stack segments yet: it evaluates 5,001 nested invocations and runs out of memory at 20,000 under a 4 GB
limit; the C++ tool, on a 2 GB stack, evaluates 20,000 and stops at 100,000 on its machine's nesting limit. Larger `--constexpr-depth` values are unsupported until the host-stack check
exists (Limits).

## Components

### 1. Policy object
One documented object holds: implementation-defined choices, limits, the chosen
resolution of each tracked Core issue, every interpretation marked [I] in
MODEL.md, the ABI version, contract evaluation semantics
([basic.contract.eval]), and each language extension. The
[intro.compliance.general] documentation is generated from it. Switches are
tested in the default configuration and one at a time; arbitrary combinations
are unsupported.

It starts as `formal/Cxx/Policy.lean`, mirrored by `src/policy.h`, beside the target's properties
(`formal/Cxx/Target.lean`). Its entries so far: the order of the evaluations the draft leaves
unsequenced or indeterminately sequenced, left to right or right to left (`--order ltr|rtl` of
both tools); when a parameter is destroyed ([expr.call]/7, implementation-defined; `--param-end itanium|exit` of both
tools since S46): `itanium`, the default, as the Itanium C++ ABI does (since S45 a parameter of a class with a reference
member at the end of the full-expression too, as Clang and GCC destroy the temporary it binds; MODEL 14), or `exit`,
every parameter when its function exits, the temporaries its reference members bind just after it, and on an exit by
an exception with the full-expression's objects in [except.ctor]/2's order (MODEL 14); and whether
an implicitly-defined assignment operator assigns a virtual base class subobject more than once
([class.copy.assign]/12, unspecified; `--vbase-assign each|once` of both tools): `each`, the default and
what Clang and GCC do, each implicit assignment of a direct base class that has it, or `once`, by the
assignment of the object assigned, first (S16, MODEL 14); and how far the stack is unwound before
`std::terminate` ([except.handle]/7, /8, [except.terminate]/2, implementation-defined; `--terminate-unwind
itanium|full` of both tools): `itanium`, the default and what Clang and GCC do (probed with output written
unbuffered before `abort`), not at all when no handler is found, and up to a function with a non-throwing
exception specification whose body the search leaves, its own objects not destroyed; or `full`, every
automatic object, those of that function included (S23, MODEL 9.1, 14); and, of component 12 (S33): the
angled search list of the phase-7 modes ends with the directory of the implementation's headers
(`lib/include`, `--lib-include` of both tools), and the strings `what()` of `std::exception`,
`std::bad_cast` and `std::bad_typeid` return, in the header; and (S34) of the `type_info` objects: one per
type, `name()` the Itanium mangled name, `before` the names' byte-by-byte collation, `hash_code` FNV-1a of
the name, their dynamic type `std::type_info` itself, and that they are never destroyed (component 12); and (S52) the
limits of constant evaluation, implementation-defined ([implimits]; `--constexpr-depth N`, `--constexpr-steps N` of both
tools): `constexprDepth`, the depth of recursive constexpr function invocations in one constant evaluation ("Recursive
constexpr function invocations [512]"; Clang's `-fconstexpr-depth` and GCC's `-fconstexpr-depth=` default to 512), and
`constexprSteps`, the full-expressions evaluated within one core constant expression ("Full-expressions evaluated within
a core constant expression [1 048 576]"; Clang's `-fconstexpr-steps` counts 1,048,576 steps of its own, GCC has
`-fconstexpr-loop-limit=262144` and `-fconstexpr-ops-limit=33554432` instead). An evaluation that would exceed one is not
a core constant expression ([expr.const.core]/2's limits bullet): ill-formed where a constant expression is required,
dynamic initialization for a variable with static storage duration, a potentially-constant variable not usable. A test
near either limit tests the policy, not the draft (MODEL.md 14, S52). Semantic analysis passes them to the machine's
constant mode with each evaluation (`ConstQuery`). The policy is read by semantic analysis, never by the evaluator: semantic analysis
records each decision in the typed tree. For the order, elaboration marks every construct whose
order the draft leaves open, and one sequencing step (`formal/Cxx/Sema/Sequencing.lean`, which
lists the constructs and the rules) writes the policy's order into each mark once the translation
unit is complete (MODEL 14); the same step records, per parameter, when it is destroyed. The
assignment of virtual base classes is decided where the implicit assignment operators are defined
(`Env.policy`), which record the choice in their bodies (`TFun.vbody`, `TExpr.asBase`). The sequencing
step also records the unwinding before `std::terminate`: per function with a non-throwing exception
specification whether its own objects are destroyed (`TFun.nothrow`), and for the program whether the
stack is unwound when no handler is found (`Program.unwindUncaught`).

**[D] (S63) Policy entries of dynamic storage duration**, none with a command-line option, since nothing a program of the
subset can do observes them: the subset has no way to replace a global allocation or deallocation function
([replacement.functions]: a definition of one stops, component 12), so the library's default behaviour
([new.delete.single]/3, /15) is all a program can meet.
- *Allocation never fails.* `operator new(std::size_t)` performed by the machine always succeeds, so a new-expression never
  throws `std::bad_alloc` ([basic.stc.dynamic.allocation]/4 allows failure, it does not require it). An object large enough
  to exhaust the host is a limit of the machine itself (its cells), as for an object with automatic storage duration of
  that type, not a `bad_alloc` the program could catch; Clang's and GCC's binaries throw `bad_alloc` only for sizes the
  subset's tests never request.
- *Never omitted or combined.* Each evaluation of a non-placement new-expression calls the allocation function and gets a
  new allocation of its own, disjoint from every other object ([expr.new]/14, /16 allow omitting or extending calls of
  replaceable functions; [basic.stc.dynamic.allocation]/2: different values while not deallocated), and a delete-expression
  of a non-null operand always calls the deallocation function ([expr.delete]/6's first bullet). During a constant
  evaluation the call "is always omitted" ([expr.new]/15): the constant mode's allocation is the implementation's storage,
  which nothing tells from the call's.
- *The sized deallocation function* is not a policy choice in the subset: [expr.delete]/9 selects `operator delete(void*,
  std::size_t)` for a single-object delete expression of an object of complete type, the only kind the subset accepts
  ([expr.delete]/4 makes an incomplete class type ill-formed), and for a non-placement new-expression's exception path
  ([expr.new]/29); Clang 21 and GCC 16 call `_ZdlPvm` there (probed, S63).
- *No deallocation function for the null pointer value* ([expr.delete]/6: unspecified whether one is called): none, as
  Clang's and GCC's code tests the operand against null before the call (probed at -O0, S63); [basic.stc.dynamic.deallocation]/4
  makes a call of the library's function with it have no effect, so either choice gives the same execution.
- *Pointers into deallocated storage*: their boolean conversions, unary `+`, additive and comparison operators, which
  [basic.compound]/6 makes implementation-defined for a pointer value not valid in the context of the evaluation, treat them
  as pointers to the objects they pointed to, at run time and in the constant mode (MODEL.md 9.2's S53 [I], extended by S63
  to storage a delete-expression deallocated; Clang's and GCC's binaries and constant evaluators agree, docs/UNCLEAR.md).

**[D] (S64) Policy entries of array new-expressions**, none with a command-line option:
- *The maximum size of an allocated object* ([expr.new]/8's implementation-defined limit, [implimits]) is 2^63 - 1 bytes, the
  largest `std::ptrdiff_t` of LP64, so that every difference of pointers into one array object is representable ([expr.add]/5)
  (`maxObjectSize`; C++ the same constant): a constant bound over it is ill-formed, a run-time one throws
  `std::bad_array_new_length`. Clang 21 and GCC 16 differ (probed, S64): for constant bounds Clang accepts at most 2^61 - 1
  bytes (`char[0x1fffffffffffffff]`, `int[0x7ffffffffffffff]`), GCC at most 2^63 - 8 (`char[0x7ffffffffffffff8]`,
  `int[0x1ffffffffffffffe]`, "exceeds maximum object size 9223372036854775807"); at run time GCC's binaries throw
  `std::bad_array_new_length` when the size of an `int` array exceeds about 2^63 and pass larger `char` sizes to `operator
  new[]` (`std::bad_alloc`), Clang's never throw `std::bad_array_new_length` (catalogue `new-array-invalid-length-bad-alloc`).
- *The machine's capacity*: an array object of more than 1,048,576 scalars (cells) is a `limit` outcome (`newArrayCellLimit`),
  never an attempt to allocate it, though its size is within the maximum; allocation never fails otherwise (S63's entry), so no
  `std::bad_alloc` is thrown.
- *No array allocation overhead* ([expr.new]/21's `x`, unspecified): `operator new[]` gets the size of the array object, and the
  result is the address it returns. Not observable in the subset, which can neither replace the global allocation functions
  ([replacement.functions]) nor compare the storage's address with the result's; Clang's and GCC's binaries add 8 bytes for an
  array of a class with a non-trivial destructor (the Itanium array cookie, probed with replacement functions, S64). **S67**:
  a call of `operator delete[]` by its operator-function-id makes the overhead observable (its pointer argument must represent
  the address of the block, [new.delete.array]/9, and its size argument the size requested, /10), so the entry is now the
  Itanium C++ ABI's array cookie (2.7), as Clang and GCC: `max(sizeof(std::size_t), alignof(T))` bytes before the elements when
  the element type, through nested arrays, has a non-trivial destructor, none otherwise (`arrayCookie`; C++ `Machine::arrayCookie`):
  `operator delete[](new S[2])` for such an `S` is undefined (Clang's and GCC's binaries abort in `free()`, their
  AddressSanitizer reports "attempting free on address which was not malloc()-ed"), `operator delete[](new int[2])` is defined.
  Nothing else observes it: the machine performs `operator new[]` and the delete-expressions, whose sized deallocation function
  is passed the size `operator new[]` was (S65's entry below). For the
  non-allocating form `operator new[](std::size_t, void*)` (S66) it is no policy but a rule: /17 allows a size argument greater
  than the array's only when "the allocation function is not a non-allocating form", and /21's example excepts "the library
  function `operator new[](std::size_t, void*)`" from the overhead, so the result of an array placement new-expression is its
  placement argument, the first element of the array object it replaces.
- *The sized `operator delete[]`* is the draft's choice for elements of a class with a non-trivial destructor
  ([expr.delete]/9); for the other element types the draft leaves it unspecified, and the policy selects `operator
  delete[](void*)`, as Clang 21 and GCC 16 call `_ZdaPv` there and `_ZdaPvm` with the cookie's size otherwise (probed with
  replacement functions, S64). Not observable either, the machine performing both. **S78**: for elements with new-extended
  alignment ([expr.delete]/9 prefers the functions with a `std::align_val_t` parameter) likewise: the sized `operator
  delete[](void*, std::size_t, std::align_val_t)` for elements of a class with a non-trivial destructor (the draft's), otherwise
  the policy's unsized `operator delete[](void*, std::align_val_t)`, as Clang 21 and GCC 16 call `_ZdaPvSt11align_val_t` there
  and `_ZdaPvmSt11align_val_t` otherwise (probed with replacement functions and `nm`, S78).
- *The array cookie of elements with new-extended alignment* (S78, probed): for `struct alignas(64) S { int x = 1; ~S() {} };`,
  `new S[2]` calls `operator new[](192, std::align_val_t(64))` (two elements and a 64-byte cookie,
  `max(sizeof(std::size_t), alignof(S))`, S67's `arrayCookie` unchanged), the elements start 64 bytes after the block, aligned to
  64, and `delete[]` calls `operator delete[](block, 192, std::align_val_t(64))`; for the same class with a trivial destructor
  `operator new[](128, std::align_val_t(64))`, no cookie, `operator delete[](block, std::align_val_t(64))` (Clang 21.1.8 and GCC
  16.2.0 at -O0, the global functions replaced to print their arguments). The machine's `storageBaseAlign` gives such an array's
  start the gcd of the storage's alignment and the cookie, 64 here (`new-extended-alignment-cookie.cpp`).

**[D] (S67) Policy entries of calls of the allocation and deallocation functions by their operator-function-ids**, none with a
command-line option:
- *Allocation never fails* (S63's entry) for these calls too: `operator new(n)` and the others never throw `std::bad_alloc`
  and the nothrow forms never return null; a request beyond the maximum size of an object (S64's `maxObjectSize`) is a `limit`
  outcome, never attempted. The calls are never omitted or combined ([expr.new]/15 concerns new-expressions only).
- *The default new alignment* (`__STDCPP_DEFAULT_NEW_ALIGNMENT__`, [cpp.predefined]): 16, Clang 21's and GCC 16's on x86-64
  (probed, S67), so the storage an allocation function without an alignment parameter returns is aligned to 16 bytes (above
  [basic.stc.dynamic.allocation]/3's minimum: aligned for every object without new-extended alignment of the requested size,
  or for `operator new[]` no larger), and that of one with an alignment parameter to the larger of 16 and its argument
  (`defaultNewAlignment`, `Alloc.storageAlign`; C++ `Alloc::storageAlign`). Every type of the subset had an alignment of at most
  16 until S77's alignment-specifiers, so a placement new-expression into such storage that the object fits was always aligned;
  since S78 a new-expression of a type with new-extended alignment (beyond 16, [basic.align]/3) calls an allocation function
  with an alignment parameter, its storage aligned to the type ([expr.new]/20).
- *The array allocation overhead* is the Itanium array cookie (S64's entry above, changed by S67).

**[D] (S69) Policy entry of the addresses of storage roots**, no command-line option: the start of an object that is no region of
another object's storage is aligned to the alignment of its type and to nothing more the machine relies on ([basic.align]/1 requires
that much; where an implementation places a variable or a temporary beyond it is unspecified: Clang 21 and GCC 16 often align
locals to 16, not always), except the storage of an allocation function call and of a single-object non-placement new-expression,
aligned to the default new alignment or the alignment argument (S67's entry, `Alloc.storageAlign`; an array new-expression's array
object may follow the array cookie, so only its type's alignment). A placement new-expression creating an object at offset `s` of
such storage (MODEL.md 9.1's S69 [D], `storageBaseAlign`, `alignCase`) is aligned when the type's alignment divides both that
alignment and `s`, undefined by [basic.align]/1 when `s` is not a multiple of the smaller of the two (misaligned at every address the
policy allows), and a stop otherwise (the alignment depends on where the implementation placed the object): `unsigned char buf[4];
new (buf) int` stops, `struct W { int pad; unsigned char c[8]; } w; new (w.c) int` runs. **S77**: a variable with
alignment-specifiers is aligned to the larger of its type's alignment and the alignment they specify ([dcl.align]/4), and to nothing
more (`Alloc.declAlign`, set with the allocation's other properties at the end of its initialization from `Program.objAligns`; C++
`Alloc::declAlign`, `Program::alignObjs`), automatic, static, block static and static data member alike: `alignas(int) unsigned char
buf[4]; new (buf) int(3)` runs, `alignas(4) unsigned char buf[8]; new (buf + 1) int` is undefined, `alignas(2)` before an int stops
as before; a class's own alignment-specifiers are part of its type's alignment (component 9), so its temporaries and new-expressions'
objects follow.

**[D] (S77) Policy entry of the supported alignments**, no command-line option: the alignment values ([basic.align]/4: those of the
fundamental types and an implementation-defined set) are the powers of two up to 2^28 (`maxAlignment` in `Types.lean`, `alignmentValue`;
C++ `Sema::maxAlignment`), and every one of them is supported in every context ([dcl.align]/2: "the implementation does not support that
alignment in the context of the declaration"; [basic.align]/3, /9): variables with static, automatic and dynamic storage duration,
data members and classes. 2^28 is the largest GCC 16 accepts for an object with static storage duration on x86-64 ELF ("requested
alignment '536870912' exceeds object file maximum 268435456", and "exceeds maximum" in the other contexts); Clang 21 accepts up to 2^32
("requested alignment must be 4294967296 bytes or smaller"); both accept 2^28 for automatic, static and dynamic objects, members and
classes (probed, S77; an automatic object that large overflows the default stack at run time, which is no matter of the policy). A
larger power of two is ill-formed as unsupported, any other value as no alignment value. `alignof(std::max_align_t)` (16 on x86-64
Linux, 8 on arm64 Darwin, [basic.align]/2) and the default new alignment (16, S67's entry) are unchanged; [cpp.predefined]'s
`__STDCPP_DEFAULT_NEW_ALIGNMENT__` is not predefined yet (no macro is).

**[D] (S75) Policy entry of the start of an array new-expression's array object**, no command-line option: the allocation function's
result (S67's entry: the default new alignment, 16, or the alignment argument) plus the array allocation overhead (the Itanium array
cookie, S67's entry: none unless the elements have a non-trivial destructor, then `max(sizeof(std::size_t), alignof(T))` bytes),
recorded with the allocation (`Alloc.cookie`), so the start is aligned to the greatest power of two dividing both (`storageBaseAlign`;
before S75 only the element type's alignment, so placement new-expressions and non-allocating calls in `new unsigned char[n]`
stopped). For arrays of char and unsigned char the draft guarantees the strictest fundamental alignment of an object type no larger
than the array ([expr.new]'s amount-of-space paragraph with [basic.stc.dynamic.allocation]/3; at most `alignof(std::max_align_t)`,
16 on x86-64 Linux, 8 on arm64 Darwin, both at most the default new alignment); the policy gives at least that for every size
(`Formal/CastLife.lean`'s `draftCharArrayAlign_dvd`), and for every object with fundamental alignment that fits in the array it
gives the draft's verdict (`alignCase_draft`). It gives more only where the draft leaves the address to the implementation: a pointer
converted from `void*` to a type more aligned than an array too small for it (`double*` to `new unsigned char[4]`, defined under the
policy, unspecified by [expr.static.cast]/12 under the draft's guarantee alone: `tests/run/new-array-unsigned-char-policy-alignment.cpp`,
as Clang's and GCC's binaries, whose `operator new[]` returns 16-aligned storage), and arrays of other element types (no draft
guarantee beyond their type's alignment).

**(S70) No new entry**: the values an access through the signed or unsigned type corresponding to an object's type, or through
`char` or `unsigned char` on a narrow character type, reads and writes (MODEL.md 9.1's S70 [D]) follow from the target's widths
and `char`'s underlying type (`formal/Cxx/Target.lean`'s `charSigned`, implementation-defined by [basic.fundamental]/7: `signed
char`, as on x86-64 Linux and on arm64 Darwin), by [basic.fundamental]/3's representation rule; an implicit object created by a
non-allocating call in an array of unsigned char uses S69's entry for its start's alignment. (S80: object representations of other
types are now modelled for scalars, by the entries below.)

**(S80) Object representations of scalar objects** ([basic.types.general]/2; [intro.memory]/1 fixes no byte order; `formal/Cxx/Target.lean`'s
`littleEndian`, `formal/Cxx/Sema/Repr.lean`, `src/lang/repr.h`): the byte order is little-endian, byte 0 the least significant; an
integer type's bytes are its base-2 representation modulo 2^N ([basic.fundamental]/3, /5), an enumeration's its underlying type's;
`bool` has the representation of `unsigned char` ([basic.fundamental]/10: "an implementation-defined unsigned integer type"),
`false` the byte 0 and `true` the byte 1, no other byte a value of `bool`; `float`, `double` and `long double` are their encodings in
the formats above (`long double` binary64 here, as on arm64 Darwin; x86-64 Linux's x87 format is not modelled, and no test depends on
its bytes). Not modelled, so opaque bytes: pointers, pointers to members, `std::nullptr_t` and records of the dynamic type (their bytes
need provenance, byte-level memory) and the storage of objects outside their lifetime (S81: bit-fields and padding are modelled by the
entries below; before S81 opaque too). Checked for x86-64 Linux and arm64 Darwin from clang's target descriptions (`-target ... -dM
-E`, `-emit-llvm`: both data layouts "e-", `bool` an `i8` with true 1, `char` signed, binary32 and binary64).

**(S81) The allocation of bit-fields within a class object** ([class.bit]/1: "Allocation of bit-fields within a class object is
implementation-defined"; `Layouts.fieldStep`, `shiftStep`, `ClassLayout.bitShifts`, `Repr.fieldBits`, `Repr.decodeField`): a
bit-field's bits start at bit `bitShifts` of the byte at its offset, counted from the least significant bit, and continue in the
following bytes in the little-endian byte order; it holds its value's base-2 representation modulo 2^width (a signed bit-field's two's
complement, `bitValue`'s store value; `bool` 0 and 1); an unnamed bit-field's bits are padding bits (CWG2253); since S82 a bit-field wider
than its type has its type's width of value bits first, from that bit, then its extra bits, padding bits ([class.bit]/1). Confirmed on 2026-12-31 from the x86-64 psABI's low-level system
information ("bit-fields are allocated from right to left"), AAPCS64's bit-field rules ("For little-endian data types K(F) is the offset
from the least significant bit of the container to the least significant bit of the bit-field"), the Itanium C++ ABI deferring to the C
ABI for bit-fields not wider than their type, and clang's code and record layouts for both targets (`x.b = 9` for `unsigned a : 3, b :
5`: an `or` of 72 into a little-endian 16-bit load; `0:3-7 | unsigned int b`).

**(S81) The padding state** ([basic.indet]/1, [basic.start.static]/2, [dcl.init.general]/5): the padding bits of storage of static
storage duration are zero (also for a constant-initialized object, which [basic.start.static]/2 does not zero-initialize: MODEL.md
9.1's S81 [I], docs/UNCLEAR.md), of a variable or parameter with automatic storage duration erroneous, of storage a new-expression or an
allocation function call obtained indeterminate; a zero-initialization makes them zero; the machine knows no other padding (MODEL.md 9.1's
S81 [D]). The erroneous values are not chosen: an erroneous padding bit makes the byte's value erroneous, and its use erroneous behavior.
S83: every zero-initialization a value-initialization performs zeroes them, as semantic analysis marks it (`TExpr.padding .zero`); an
aggregate initialization, a default-initialization and a user-provided default constructor leave them; a folded form (a constant
mode's result) leaves them zero where they were zero, else not known (MODEL.md 9.1's S83 [D]). S85: a folded form gives the padding
states its initialization gave in the constant mode, whose result object begins with the state of the variable's storage (zero for
static, erroneous for automatic storage duration, not known for a temporary a reference extends), and leaves every other byte as the
storage has it (MODEL.md 9.1's and 9.2's S85 [D]s); S83's rule remains only where the constant mode does not know the result object's
padding. The bytes of a record of the dynamic type are opaque, as the S80 entry says (S85 fixed their reading as padding). S84: a region allocation has a state of
its own, not known when made (MODEL.md 9.1's S84 [D]); the padding bits of an object implicit object creation creates are the storage's
contents before the creation (MODEL.md 9.4's S84 [I]), including a byte's value (`Repr.Pad.byte`); the extra bits of a wide bit-field
after a store are not known, with a state of their own that names the case in the stop (`Repr.Pad.wideStore`).

**(S82) The layout of a bit-field wider than its type** ([class.bit]/1, implementation-defined; `fieldStep`, `shiftStep`, `wideAlign`,
`unionLayout`; MODEL.md 10's S82 [D]): the Itanium C++ ABI 2.4 II's case `sizeof(T)*8 < n`: at the next offset aligned for T', the
largest integral type (of `long long`, `long`, `int`, `short`, `signed char`) whose size in bits is at most the width, the class's
alignment at least T''s, named or unnamed; its value in its first `sizeof(T)*8` bits. As Clang 21.1.8 and GCC 16.2.0 lay it out on
x86-64 Linux and Clang on arm64 Darwin (probed and from clang's record layouts for both targets on 2027-01-01), and as they take POD for
the purpose of layout: such a class stays POD for it (the ABI's text excludes it; the implementations do not, so neither does kijun).
**The width limit**: a bit-field of width 128 or more stops, naming the case (`Elab.wideLimit`; C++ the same message): its T' would be a
128-bit integer type, which Clang for x86-64 Linux does not take (`long l : 128` aligned to 8, `sizeof` 24 with a `char` after it) and GCC
and Clang for arm64 Darwin do (`__int128`, aligned to 16, `sizeof` 32), and the subset has no 128-bit integer type; the width is never
ill-formed for it (Clang and GCC accept `char c : 2147483647`). **The extra bits after a store** (MODEL.md 9.1's S82 [I], docs/UNCLEAR.md):
not chosen: Clang writes zero bits into them at every store, GCC keeps them at an assignment, so after a store to one the machine does
not know them (a read of a byte holding them stops); before any store they are padding with the allocation's padding state (the S81
entry above). `bool`'s width for [class.bit]/1 is its underlying type's, 8 (MODEL.md 14's S82 [I]).

**(S72) No new entry**: `char`'s underlying type (`charSigned`) now also decides whether `char` is an unsigned ordinary character
type, whose indeterminate and erroneous values [basic.indet]/2 lets be carried (MODEL.md 9.1's S72 [I]); with the policy's signed
`char` it is not, on both targets.

**[D] (S65) Policy entries of the nothrow and alignment forms**, none with a command-line option:
- *Valid alignment values* ([new.delete.general]/1, [basic.align]/4: those of the fundamental types and an
  implementation-defined set): every power of two that `std::size_t` represents (`validAlignment`; C++
  `Machine::validAlignment`). An alignment argument of an allocation function that is not one (`0`, `3`) is undefined. Clang's
  and GCC's binaries (libc++, libstdc++) throw `std::bad_alloc` for `3` and `0` (probed, S65); GCC accepts `alignas` up to
  2^28, Clang more (S77's entry: the alignments `alignas` may specify, every power of two up to 2^28).
- *The nothrow forms never fail* (S63's entry: allocation never fails), so `operator new(std::size_t, const std::nothrow_t&)`
  and the other nothrow forms never return null ([new.delete.single]/6); the null result of [expr.new]/22 is reached only
  through an invalid bound ([expr.new]/8.2.1), where no allocation function is called.
- *The size argument of a sized deallocation function* is always the size the allocation function was passed
  ([new.delete.single]/11, [new.delete.array]/10's last sentence): a single-object delete expression's object is the most
  derived object ([expr.delete]/3, /10) and an array's has no allocation overhead (S64's entry); the alignment sentence of those
  paragraphs is the one a delete-expression of the subset can violate (storage of an aligned form).

### 2. Lexing and preprocessing
- Phases 1 to 6 of [lex.phases] are a token-stream pipeline. Predefined macros,
  feature-test answers, and the values of `__DATE__` and `__TIME__` are inputs.
- Rescanning ([cpp.rescan]) uses Prosser's hide sets.
- `#embed` data stays a single node referring to the file bytes.

### 3. Parser, semantic analysis and evaluator are one re-entrant engine
[lex.phases]/1, phase 7: constant evaluation happens during analysis, its
values affect parsing, and it has side effects. Therefore the parser asks
semantic analysis to classify names and splices ([basic.splice]); semantic
analysis calls the evaluator; the evaluator calls back for instantiation,
reflection queries and declaration injection. Each direction goes through a
narrow interface. Complete-class contexts are stored as token ranges and
analyzed on demand; a dependency cycle among them is diagnosed (policy entry
for CWG 2335). Until then the language subset parses and elaborates the
complete-class contexts of a class and of the classes nested in it at the end
of the outermost class, in declaration order (MODEL 14).

The parser keeps no table of names. Semantic analysis's declarations and its
name lookup are one module, `formal/Cxx/Sema/Lookup.lean`, mirrored by
`src/lang/lookup.h`: the parser appends each declaration there to the event log
at its point of declaration, and asks every question about a name through one query,
`classify(context, name)`, whose context carries the lookup point (the
declarations before it), the scope chain, the access context and the kind of
lookup. A class scope binds no names: a search in it reads the class's member
events, those before the point, and all of them in a complete-class context, so
the complete-class contexts see the complete class without a second copy of its
scope. The answer names the declaration found by its event's ID. Translation
proceeds one top-level declaration at a time:
each is analyzed as soon as it is parsed, a class at its closing brace after its
complete-class contexts (`formal/Cxx/Translate.lean`). Semantic analysis keeps
no scopes of its own: the syntax tree records with each unqualified-id the lookup
set `classify` found, by the declarations' event IDs, and with each declaration
its own event and what the innermost lookup found before it; semantic analysis
keeps its entities by those IDs and binds the name to them (MODEL 14). It asks
completeness of the log at the point it has reached (`Lookup.isComplete`). The
member named by a class member access, whose class only semantic analysis knows,
is still found in its own records of complete classes (MODEL 14 lists these).

Class member lookup ([class.member.lookup], MODEL 11) computes lookup sets: a declaration set
and the subobjects, merged over the direct bases in order (`Lookup.lookupSet`, `LSet.merge`,
which the parser's classification and semantic analysis's binding of members both use). A
subobject is identified as the virtual base class it is in, if any, and the path of non-virtual
base-specifiers from there (`Access.Sub`, S16), so the subobject sets identify the shared subobject
of a virtual base class however many paths reach it, and the merge's base-class-subobject relation
knows that a virtual base class's subobject is a base class subobject of every subobject whose class
has it as a virtual base (dominance, [class.member.lookup]/9); without virtual bases a subobject is
its path of base-specifiers, as before. Its
access rules for base classes and their members ([class.access.base],
[class.protected]) are one pure module, `formal/Cxx/Sema/Access.lean`, mirrored
by `src/lang/access.h`, which the parser (for member types) and semantic
analysis (for every other member) call with their own view of the classes and of
the point of use.

### 4. Templates
- Templates are stored as bound trees, never as tokens. In the signature of a
  redeclaration, dependent names take their bindings from the first
  declaration ([temp.over.link]/5).
- Expressions and types carry four bits: type-dependent ([temp.dep.expr]),
  value-dependent ([temp.dep.constexpr]), error-dependent (contains a recovered
  error; suppresses follow-on diagnostics), and instantiation-dependent
  (MODEL 4).
- Instantiation is the generated substitution transform.
  Constraint-expressions are not instantiated with their declaration
  ([temp.inst]/19). The one exception is declaration matching under
  [temp.constr.decl]/4, whose result is used only for equivalence.

### 5. Overload resolution (MODEL 7)
- Implicit conversion sequences are values; comparison mirrors [over.ics.rank]
  paragraph by paragraph.
- The tie-breaker ladder is read lexicographically (policy entry for CWG 2337).
- "Better" is not transitive, so the best candidate is found by a tournament
  pass plus a verification pass. Candidates are never sorted.
- The ranking is one pure module, `formal/Cxx/Sema/Overload.lean`, mirrored by
  `src/lang/overload.h`: a sequence is a value (the conversions in canonical
  order with their types, the reference binding, the user-defined conversion
  and its second sequence), each rule of [over.ics.rank]/3.2 and /4 is one
  function, and [over.match.best] and the tournament are defined there.
  Semantic analysis forms the sequences, which need the types and the classes,
  ignoring what [over.best.ics.general]/2 says does not concern them (access,
  deletedness); the selected function's arguments are then converted, which
  diagnoses those. The tournament the reference runs is the one
  `Formal/Overload.lean` proves correct (MODEL 7, O3 and O4).
- The language subset resolves every overloaded choice with it (MODEL 14): calls of
  functions that are not members, default arguments included; calls of member
  functions, whose argument list starts with the implied object argument bound
  to the implicit object parameter by a standard conversion sequence
  (`icsObject`, cv- and ref-qualifiers included; a static member function's
  parameter and a contrived object match anything); the choice of constructor in
  each initialization ([over.match.ctor], [over.match.copy], [over.match.list])
  and of assignment operator ([over.match.oper], [over.assign]); and the
  conversions of `?:` operands of class type ([expr.cond]/4). The ambiguous
  conversion sequence ([over.best.ics.general]/12) is one of the sequence values.
  There is one implementation of the ranking; operators other than `=` cannot
  name operator functions of programs in the subset, so [over.match.oper] has only built-in
  candidates there, whose interpretation is the built-in operator's, except `==` and `!=`
  on an operand of a class with a member `operator==`, only `std::type_info` today (S34):
  its member candidates and the rewritten and reversed candidates of /3.4, with the
  tie-breakers of [over.match.best.general]/2 for them (`Overload.betterOperator`), the
  call's operands unsequenced as the built-in operator's ([over.match.oper]/2).

### 6. Constraints (MODEL 8)
- Normalization precedes satisfaction, except for concept-dependent
  constraints, which normalize during satisfaction ([temp.constr.concept]).
- Subsumption first checks eligibility ([temp.constr.order]/3), then decides
  entailment clause by clause without building both normal forms, under a
  policy limit.

### 7. Abstract machine (MODEL 9)
One evaluator, three modes: reference execution, constant and manifestly
constant-evaluated, constant and not.
- Memory is bits with a state each, plus an object map for typing and lifetime. In the subset's
  machine the object map's lifetime part is the construction state of each class object
  (MODEL 9.1, S19): a list per allocation from a subobject's canonical path to its state, beside
  the cells and not one of them, which steps of semantic analysis set (a constructor's list of
  initializations and the step after its body, a plan of destruction, and since S20 the first step of a
  declaration and the start of the program, which record unconstructed what constructors will initialize:
  a variable, an array's elements, an aggregate's members) and the checks of [basic.life],
  [class.base.init]/18 and [class.cdtor]/1, /3, /4 read, `E1.*E2` included; a subobject without an entry
  inherits its enclosing object's.
- Constant mode implements each entry of [expr.const.core]/2 as a separately
  cited check. The undefined-behavior entry is tracked against every
  "undefined" and "erroneous" statement in the core clauses; the draft's annex
  is a cross-check only.
- **[D]** (S51) The constant evaluation of calls is the machine's constant mode, run by semantic analysis at the
  point of the evaluation, not an extension of the pure evaluators (`constEval`, `constPtr`, `constPath`,
  `constMemPtr`, `tempVals`). Options weighed:
  - (a) the machine in a constant mode. [dcl.constexpr]/4 makes an invocation of a constexpr function produce the
    result of an equivalent non-constexpr function, which is what the machine computes: one semantics for statements,
    frames, lifetimes, construction states, records of the dynamic type, unions' active members, bit-field stores
    (`bitValue`), floating point (`FloatArith`), exceptions caught within the evaluation, and object identity per
    materialization and per call by allocation. Costs: `Cxx/Eval/Machine.lean` imports `Elab.lean`, so the machine is
    reached through a hook in `Env` set by `Translate.lean` (which imports both), or the typed tree and `Layouts` move
    to a module below both (the machine uses one function of `Elab.lean`, `Env.toBase`); semantic analysis gives it a
    snapshot of the program at the point (the definitions so far, `prog.funs` and `Env.methods`; the layouts; the
    tables of final overriders and `Consts.dyn` of the complete classes; the `type_info` objects and exception tables
    `finish` now computes at the end, made functions of the state at the point); open orders are lexical there
    ([intro.execution]/16, MODEL.md 14's [D]); objects with static storage duration are allocations made on demand from
    `Consts.vals` for variables usable in constant expressions and constexpr-unknown ones for the others, so values
    convert back to `CVal`s at the boundary (a result pointing into an allocation made within the evaluation is
    `tempResult`'s case); each bullet of [expr.const.core]/2 a cited check where the machine meets it (a modification of
    an object whose lifetime did not begin within the evaluation in `writeAt`, a read of one not usable in `readAt`, an
    invocation of a non-constexpr or undefined constexpr function in `invoke` by `Env.callWhy`, the comparisons whose
    result is unspecified in `ptrCmp`, undefined behaviour from every `.undefined` stop, the machine's `.limit` stops
    `unknown`); and the C++ mirror's `Sema` calls `machine.cpp` the same way.
  - (b) the pure evaluators with frames, statements, a store of the objects whose lifetime began within the
    evaluation, and fuel: a second semantics of everything (a) reuses, which [dcl.constexpr]/4 would require to agree
    with the machine's, kept agreeing by tests only; they recurse structurally on the tree today, and a call's body is
    not a subterm, so `Formal/ConstMono.lean`'s `mutual_induct` proofs would be restated over fuel; and object identity
    per call would be new.
  Chosen: (a), keeping the pure evaluators for the expressions they decide today (every outcome and proof of S40 to
  S50 unchanged; `constInit_mono` holds), the machine's constant mode only where `whyNot` finds `constexprCall`, so a
  slice lifts exactly the stops S51 introduced; an agreement mode later compares both on call-free expressions. The
  limits DESIGN "Termination" asks for are policy entries of the constant mode, decided by semantic analysis: a depth
  of constexpr invocations (default 512) and a count of full-expressions evaluated (default 1,048,576), [implimits]'s
  quantities ("Recursive constexpr function invocations", "Full-expressions evaluated within a core constant
  expression") and Clang's `-fconstexpr-depth` and `-fconstexpr-steps` defaults; exceeding one is [expr.const.core]/2's
  limits bullet, not a core constant expression. The slices are in CLAUDE.md's "Next".
- **[D]** (S52) Slice 1: how semantic analysis reaches the machine. Chosen within the time box: (a), the hook.
  `Env.constHook : ConstQuery → TExpr → Except NotConstant CVal`, a field of `Env` whose type mentions no `Env`
  (`Elab.ConstQuery`: the target, the `Program` snapshot, `Consts`, `Env.callWhy` and `Env.notUsable` as closures over the
  state at the point, the policy's two limits), set by `translateWithLog` to `Eval.constEvalCall`
  (`Cxx/Eval/Const.lean`, which imports the machine); its default is S51's stop. Weighed against (b), moving `TExpr`,
  `TStmt`, `TFun`, `Program`, `Layouts` and their helpers from `Elab.lean` to a module below both: (a) adds one field,
  one structure and one module (no definition moves, so no proof's imports or statements change and every proof built
  unchanged); (b) would move several thousand lines that eleven proof files import, and the C++ mirror has no module
  cycle to break either way (`lang::constEvalCall`, declared in `lang.h` with `lang::ConstQuery`, which `Sema::Query`
  implements over `Sema`'s state; `NotConst` moved from `Sema` to `lang.h`). The snapshot is `Env.snapshot`: the
  definitions that have ended (`Env.bodies`, the functions that are not members, added where `Env.defined` gets them, and
  `Env.methods`), the tables of functions and variables, the layouts and the const objects; the C++ machine runs over
  `prog` as analysis has built it, finding definitions through the query (`Machine::defn`). The program's other tables
  (`vtables`, `dynClasses`, `excClasses`, `typeInfos`, the exception objects) are not in it: what needs them stops in slice
  1 (member calls, throws, `typeid` reach an internal stop, a `not in the reference yet`). Open orders: the constant mode
  reads every `unset` order as written ([intro.execution]/16) instead of sequencing the snapshot (the C++ tool sequences
  the shared tree in place at the end, so it cannot sequence a copy cheaply; one reading in both tools, costing nothing);
  a parameter without a recorded point of destruction ends when its function exits, which is what the sequencing step
  gives every parameter the constant mode creates (scalars). Cost (a performance item, CLAUDE.md "Next"): each evaluation builds the
  snapshot's list of definitions (Lean) and makes a fresh machine; nothing is reused across points.
- **[D]** (S53) Slice 2: pointers, references and class objects without constructors (MODEL.md 9.2's S53 [D]).
  - The values between `Consts` and the machine: one conversion each way, inverse on outside roots
    (`Formal/ConstPtr.lean`, `resultPtr_ofC`). Into the machine, `valOfC`: `CVal.int` and `CVal.memPtr` as they are,
    `CPtr.elem loc i n single` the machine's `Ptr.ofC` into the allocation of its root, an outside object made on demand
    (`outsideVarF`, one per evaluation, registered before its values are converted) or a string literal object of the
    evaluation; `CRoot.typeInfo` stops, the snapshot having no `Program.typeInfos`. Out of the machine, `resultPtr`:
    from `State.outside` (`OutsideObj`, which now records the static storage duration the name gave) and `State.cstrs`;
    a pointer into an object created within the evaluation is never a value at the boundary (`localResult` by
    [expr.const.init]/2, /3, `tempResult` for a temporary). The C++ interface carries the values as `ConstScalar`
    (`lang.h`), which `Sema` converts to and from its `CVal` (`toScalar`, `ofScalar`) and the machine to and from `Val`.
    Considered: keeping a pointer's `CVal` inside the machine (a `Val.cptr` case) and reading through it with the pure
    evaluators; rejected, since every machine operation (arithmetic, comparison, subscripts, writes to objects created
    within the evaluation) would need a second case, and object identity is what allocations already give.
  - Glvalues: a glvalue result crosses the boundary as the pointer to its object, a reference's initializer being the
    address of its glvalue (`TExpr.addr`), as `Consts` keeps references; no `CLoc` result was needed.
  - Class objects the constant mode creates: every class type is an allocation (`alloc` no longer stops); what the
    creation and destruction invoke is checked where the machine meets it (constructors that are not trivial and
    inherited ones, records of dynamic types, destructors that are not trivial, the last by a predicate the query gives,
    since the snapshot has no plans of destruction), each a stop of slice 3. This keeps the checks at the steps that
    would run the functions, so slice 3 replaces each stop by the step.
  - String literal objects: each evaluation of a string-literal in the constant mode is its own allocation, so the
    machine can decide [expr.const.core]/2's bullet on potentially non-unique objects by allocations; the run-time
    policy (shared objects) is untouched.
  - Semantic analysis enters the constant mode where `whyNot` names `constexprCall` or `tempPtr`
    (`NotConstant.machine`), so a temporary holding a pointer into another needs no new representation in `CScalar`.
- **[D]** (S54) What slice 2 left (MODEL.md 9.1's and 9.2's S54 [D]s).
  - The typed tree tells the draft's indirection (`TExpr.deref`, which checks the storage of the object pointed to) from
    the glvalue a reference designates (`TExpr.refGlv`, which checks nothing; the accesses do). A flag on `deref` was
    considered; a node of its own keeps every structural match that asks for an indirection (subscripts above all) as it
    was, and only the consumers that took `deref` generically take both.
  - A reference to a temporary its initializer materializes and extends: semantic analysis folds the temporary's
    initializer (`Env.foldExtends`), not the reference's whole initializer, since the temporary is the declaration's (its
    lifetime and storage are the reference's) and only its initializer is computed; the folded `extend` is judged by the
    pure evaluators as a literal initializer is. Considered: a constant value at the boundary for "a temporary the
    expression's own reference extends", with its values, for `Consts` to keep; rejected, since the pure evaluators already
    judge an `extend` with a literal initializer, and the boundary would need a second kind of root.
  - String literal objects across evaluations: `CRoot.str` carries the identity of the evaluation of a string-literal
    (`Env.nextStr`, given when `Env.storeConst` keeps a value), the folded `TExpr.strLit` keeps it, and the machine makes
    one allocation per identity; `couldOverlap` is one function for the pure evaluators and the machine. Considered:
    identities from the `Obj` and the position of the producing evaluation; rejected, since a value's evaluation may be
    another variable's (`q = p`) or a call's, and only equality is asked.
- **[D]** (S55) Slice 3a: constexpr constructors and destructors of classes without records of the dynamic type, class
  results, constant destruction (MODEL.md 9.1's and 9.2's S55 [D]s).
  - The snapshot's plans of destruction are functions of the state at the point (`Env.dtorPlans`; C++ at each class's
    closing brace), what (a) asked of the tables `finish` computed at the end; `finish` produces the same list. The
    snapshot's points of destruction of parameters are the policy's (`Sequencing.withParamEnds`), so the constant mode's
    invocation keeps [dcl.constexpr]/4's equivalence under either `--param-end` choice; considered: S52's "at exit" for the
    constant mode only, rejected, since an evaluation can observe the order.
  - S53's stops at the steps that would run constructors and destructors are replaced by the steps (`constCtor`,
    `constDtor` check the invocation first), as S53's [D] intended; the records of the dynamic type keep their stop.
  - Class results cross the boundary as the constituent values of the result object by their paths (`Env.constObjHook`,
    `Eval.constEvalObj`), each a scalar result's value; considered: a `CVal` case for objects, rejected, since every consumer
    of a `CVal` would need a case meaning nothing to it, and a list by paths is what `Consts.vals` keeps of a constant
    object. The result object is registered as the variable's or the extended temporary's (`State.cresult`).
  - The folded form of a class initialization is `TExpr.build` of literals: no node is new, and constant initialization, the
    values in `Consts` and the machine's constant phase see an aggregate-like initialization that invokes nothing.
  - Constant destruction is a third query (`Env.constDtorHook`, `Eval.constEvalDestroy`) on the variable's values, the
    object made outside and then treated as created within the evaluation; an object with constant destruction is destroyed
    last at termination ([basic.start.term]/3, `Program.constDestruction`).
- **[D]** (S56) Slice 3b: objects of polymorphic classes and of classes with virtual base classes, member and virtual calls,
  `dynamic_cast` and `typeid` (MODEL.md 9.1's and 9.2's S56 [D]s).
  - The snapshot's tables of final overriders and of base class subobjects are functions of the state at the point
    (`Env.vtables`, `Env.dynTables`; C++ at each closing brace), the last of the tables (a) asked of `finish`'s but the
    exception tables and `type_info` objects; `finish` produces the same lists.
  - The `type_info` objects of the constant mode are allocations made on demand, one per type, given at the boundary as
    `CRoot.typeInfo` of the type; considered: a snapshot of `Program.typeInfos`, rejected, since its identities and names are
    decided at the end of translation from every `typeid` of the program.
  - The constituent values of a class result exclude the records of the dynamic type; its folded form is the `build` of
    literals followed by the `.setDynamic` steps a completed construction leaves (`Env.foldRecords`), which every consumer of
    initialization lists already takes; considered: a node of its own, which each analysis of initializations would learn.
  - A member call's invocation is checked on the function the machine calls (`constMember`, for a virtual call the final
    overrider), so `Env.callWhy`'s [I] on virtual calls is semantic analysis's verdict only.
  - An outside object not usable in constant expressions has no records: its dynamic type is constexpr-unknown, met where a
    virtual call, `dynamic_cast` or `typeid` reads it (`dynUnknownAt`); a reference not usable binds an unspecified object
    (`unspecObj`), so /9's example evaluates as the draft says.
- **[D]** (S57) Unions without an active member, active members without scalars, and the temporaries of constexpr references
  at termination (MODEL.md 9.1's and 9.2's S57 [D]s).
  - A constant object's values carry each union's active member as a record at the union's own path (`CVal.unionRec`), as
    the machine's first cell of a union holds it, so copies, temporaries and the boundary carry it without a second list;
    considered: a list beside `Consts.vals`, which every producer of values would return and `CRoot.temp` hold, and a `CVal`
    case, which every consumer of constant values would learn.
  - The folded form turns each record into a step of the list of initializations, the member's zero-initialization or
    `TExpr.endActive` (new); considered: a `build` that does not zero-initialize, which every analysis of initializations
    would learn.
  - The termination pass destroys a constexpr reference's temporary with constant destruction after every other object with
    static storage duration ([basic.start.term]/3). An object not usable in constant expressions with constant destruction was
    still destroyed in /4's order until S58 (below).
- **[D]** (S58) [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (MODEL.md
  9.1's and 9.2's S58 [D]s).
  - The constant mode's inputs at the end of translation are tables of the program (`Program.consts`, `callWhys`,
    `potential`, the limits; C++ `Program.end*`), answered by `ConstQuery.ofProgram` (C++ `ProgQuery`) at run time;
    considered: a closure in the Lean `Program` and the C++ `Sema` kept alive through execution, rejected since a closure is
    no data both tools keep alike and `Sema` owns the parser's state that `translate` ends.
  - At the start of termination each constructed object with static storage duration outside `Program.constDestruction`
    whose destruction is not trivial and invokes no function that is not constexpr gets [expr.const.defns]/3's hypothetical
    destruction in the constant mode on a copy of its cells, its pointers into other objects with static storage duration
    outside objects by their `Obj`s; a rule means no constant destruction, a stop stops the program. Defaulted non-trivial
    destructors are constexpr ([class.dtor]/9), so their objects are candidates too.
  - The order: those without constant destruction by /4, then those found not usable in constant expressions, then the
    usable ones, each group in the reverse order of deemed construction ([I]: /3's "any other" cannot hold of two).
- **[D]** (S59) Objects first constructed during termination (MODEL.md 9.1's and 9.2's S59 [D]s): the termination pass is a
  worklist; a block variable with static storage duration first initialized during a destruction, with the temporaries it
  extends, is destroyed after that destruction and before every object whose destruction has not begun, by the groups above
  ([I]: /4 applied to the objects not yet destroyed, candidate Core issue), its constant destruction decided when its
  initialization completes ([I], S58's extended) by the same hypothetical destruction, through a hook of the machine's context
  the pass sets (`Ctx.termEval`; C++ `termQ`). Block variables of reference type with static storage duration are elaborated as
  the others, potentially-constant references whose temporaries they own.
- **[D]** (S60) Union members of polymorphic classes and of classes with virtual base classes (MODEL.md 9.2's S60 [D]): the
  folded form of a completed construction and an outside object usable in constant expressions get the records of the dynamic
  type of the dynamic objects within each union's active member only, by the union records S57 carries (`Layouts.dynObjsActive`,
  equal to S56's `dynObjs` on types without dynamic objects within unions); S56's two `dynInUnion` stops are gone.
- **[D]** (S61) Explicit destructor calls and pseudo-destructor calls (MODEL.md 9.2's S61 [D]): constant evaluation leaves both
  calls to the constant mode, which decides [expr.const.core]/2's bullet for an object whose lifetime did not begin within the
  evaluation (`NotConstant.destruction`) where it evaluates the call, the destructor's invocation by `constDtor` as for an
  implicit destruction, and the lifetimes the calls end by the run-time machine's marks (`Alloc.ended`, MODEL 9.1), so a later
  access, a second destruction and an implicit destruction after an explicit call are undefined operations there too.
- **[D]** (S62) Placement new-expressions (MODEL.md 9.2's S62 [D]): constant evaluation leaves a placement new-expression to the
  constant mode, which decides [expr.const.core]/2's new-expression bullet (/2.20) where it evaluates it: a placement argument into
  an object whose lifetime did not begin within the evaluation, or to no object transparently replaceable by the new one, is
  `NotConstant.placementNew`. The non-allocating form `operator new(std::size_t, void*)` is performed by the machine itself, at run
  time and in the constant mode, as [new.delete.placement]/2, /3 specify it (it returns its argument and "intentionally performs
  no other action"), not by evaluating the header's body: /1 reserves it ("a C++ program may not define functions that displace
  the versions in the C++ standard library"), so its behaviour is the specification's; considered: invoking the header's
  `constexpr` definition, rejected as the library's function in the constant mode (`Env.constImpl`) would stop, and the call
  would add parameter objects nothing observes. The deallocation function `operator delete(void*, void*)`, which
  [expr.new]/27 calls when the initialization ends by an exception, is recorded on the node and performed the same way (no
  action, /7).
- **[D]** (S63) Non-placement new-expressions and delete-expressions of single objects (MODEL.md 9.1's and 9.2's S63 [D]s): the
  replaceable global allocation and deallocation functions `operator new(std::size_t)` and `operator delete(void*,
  std::size_t)` are performed by the machine, at run time and in the constant mode, as S62's non-allocating form is: the
  header keeps declaring them without a definition (their default behaviour is [new.delete.single]/3, /15's), and the
  implicit declarations of [basic.stc.dynamic.general]/2 have no `FunId` (MODEL.md 3), so the nodes record `none` for them.
  The allocation is a new allocation of the machine, marked as one of dynamic storage duration (`Alloc.dynamic`), whose
  `live` flag is the duration of its region of storage: a delete-expression clears it. The constant mode decides
  [expr.const.core]/2's new-expression and delete-expression bullets: at the end of each evaluation (`leaked`: an allocation a
  new-expression of the evaluation made that is still live is `NotConstant.newStorage`), and where it evaluates a
  delete-expression (an operand pointing to no allocation of dynamic storage duration, or the null pointer value by the letter
  of the bullet, MODEL.md 9.2 [I], `NotConstant.deleteStorage`). Every allocation of dynamic storage duration in the constant
  mode was made within the evaluation, since constant evaluation's values (`Consts`) never point into one (a result pointing
  into one is `NotConstant.dynamicResult`, [expr.const.init]/2). Considered: running a definition of the replaceable
  functions in the header on a model of raw storage, rejected as the subset has no storage without objects yet (CLAUDE.md
  "Next": explicit calls of the allocation functions).
- **[D]** (S64) Array new-expressions and array delete expressions (MODEL.md 9.1's and 9.2's S64 [D]s): `operator
  new[](std::size_t)` and `operator delete[]` are performed by the machine as S63's single-object forms, without array
  allocation overhead (component 1). The allocation is marked as an array new-expression's (`Alloc.arrayNew`), so an array
  delete expression accepts exactly the pointer to its initial element and a single-object delete expression rejects it
  ([expr.delete]/2). The bound evaluated at run time is checked before any allocation ([expr.new]/8, `newArrayValid`); an
  invalid value throws the `std::bad_array_new_length` semantic analysis elaborated at the end (`Program.badArrayNewLength`,
  as S33's `Program.badCast`), or in the constant mode is [expr.const.core]/2's exception bullet or its "no definition of the
  exception type is reachable" one (`Consts.badArrayNewLength`). Considered: one node generalizing `TExpr.newObj` with an
  optional bound; rejected because an array's elements beyond those the new-initializer provides for are initialized by one
  list run per element, which a single object's node has no place for, and S63's node and proofs stay as they were.
- **[D]** (S65) The nothrow and alignment forms with a new-placement (`operator new(std::size_t, const std::nothrow_t&)`,
  `operator new(std::size_t, std::align_val_t)`, `operator new(std::size_t, std::align_val_t, const std::nothrow_t&)` and their
  `operator new[]` counterparts, [new.delete.single]/1, /5, [new.delete.array]/1, /5; replaceable, so [expr.const.core]/2's
  new-expression bullet allows them) are performed by the machine as `operator new(std::size_t)`: `TExpr.newObj` and
  `TExpr.newArray` carry the alignment argument, the `const std::nothrow_t&` argument and their order (MODEL.md 14's S65 [D]);
  the machine evaluates them in that order with the bound ([expr.call]/8), checks the alignment value at the call
  ([new.delete.general]/1), records it on the allocation (`Alloc.align`), so that a delete-expression, whose deallocation
  function has no alignment parameter in the subset ([expr.delete]/9), is undefined for that storage ([new.delete.single]/11,
  [new.delete.array]/10), and gives the null pointer value for an invalid bound with a nothrow form (/8.2.1). The exception path
  calls the nothrow forms' matching placement deallocation functions (/30), and for the aligned form [expr.delete]/9's
  (MODEL.md 14's S65 [I], CWG2592), whose precondition fails. Considered: nodes of their own beside `newObj` and `newArray`;
  rejected because the initialization, the exception path and the constant mode are theirs, only the arguments and the
  allocation's record differ, and the plain forms' trees are unchanged (`none none .unset`, `Formal/NothrowNew.lean`).
- **[D]** (S66) The non-allocating form `operator new[](std::size_t, void*)` ([new.delete.placement]/5, /6: it returns its
  placement argument and performs no other action; /1: not displaced) is performed by the machine as S62's single-object form:
  `TExpr.newArray`'s third field, the placement argument converted to `void*`, always `none` before (C++ `NewArr::place`, a
  field of its own: `TK::NewArray`'s `a` is S65's nothrow argument); the machine evaluates it with the bound in the order the
  sequencing step records ([expr.call]/8), gives the null pointer value for an invalid bound (the form is non-throwing,
  [expr.new]/8.2.1), makes a null placement argument undefined (/22), allocates nothing, finds the array object of the allocated
  type whose first element (or which) the placement argument points to (`placeArrayTarget`, S62's checks in `placeAt`), reuses
  its storage (`reuseAt`) and initializes the elements as the allocating form's, and on an exception calls `operator
  delete[](void*, void*)` (no action) and leaves the storage without an object (`vacateArray`). Considered: a node of its own
  beside `placementNew`; rejected because the bound, the elements' initializations, the hypothetical element of /9 and the
  exception path are `newArray`'s, and the allocating forms' trees are unchanged (`pl = none`, `Formal/ArrayPlacement.lean`).
- **[D]** (S67) Calls of the replaceable global allocation and deallocation functions by their operator-function-ids
  ([over.call.func], [new.delete.single], [new.delete.array]) are a node of their own, `TExpr.allocCall` (C++ `TK::AllocCall`):
  whether the function allocates, whether its name is the array form's, the selected parameter-type-list (C++ two bits per
  parameter, `AllocParam`), the `FunId` (`none` for an implicit declaration of [basic.stc.dynamic.general]/2, MODEL.md 3's S67
  [D]), the arguments converted to the parameters and their order, which the sequencing step writes as for any call. The
  machine performs them: an allocation function makes a new allocation of the requested size that holds no object
  (`allocStorage`; `Alloc.call` with the size and the family, `Alloc.noObj`, S65's `Alloc.align`) and gives `void*` to its
  start; a deallocation function checks the preconditions of [new.delete.single]/10, /11, /17, /18 and [new.delete.array]/9,
  /10, /15, /16 on the storage of such calls and of new-expressions (`deallocCall`) and deallocates it (`kill`). The
  non-allocating `operator delete` forms are ordinary calls of <new>'s definitions; the non-allocating `operator new` forms
  stop ([intro.object]/16). Considered: an ordinary `.call` to a function the machine performs, as the implementation's
  library's member functions are recognized (`Env.implFun`); rejected because the implicit declarations have no `FunId` (no
  call node could name them) and the header's replaceable functions have no definitions (`Program.def?` finds none, and
  [basic.def.odr]'s check of called functions would need an exception), and a node of its own leaves every `.call`'s tree, its
  sequencing and its proofs unchanged (`Formal/AllocCall.lean`'s `seq_allocCall`, `kids_allocCall`). Storage that holds no
  object (MODEL.md 9.1's S67 [D]): the allocation's type is `void`, with no cells; the pointer to its start compares, converts to
  and from `void*` and is passed on, and every operation whose definedness depends on the objects implicit object creation
  chose ([intro.object]/13, /14, /16) stops (MODEL.md 9.4's S67 [I]: `noObjStop` in `liveAlloc` and `fromVoid`, `inCallStorage`
  in `ptrAdd`); a placement new-expression whose placement argument points to its start creates its first object there
  (`placeFirst`, `firstObj`), after which the allocation is that object's, as S62's and S66's placements in any storage.
- **[D]** (S68) Implicit object creation in that storage ([intro.object]/13, /14, /16) is chosen lazily, at the first operation
  whose definedness depends on the objects created: an access, member access, member function call, destructor call or
  derived-to-base conversion through a glvalue or pointer of type `T` designating the storage's start, or pointer arithmetic on a
  pointer to `T` there (MODEL.md 9.1's S68 [D]); the choice is the maximal array of `T` that fits (`implicitChoose`), and every
  later operation reads the start by its own type (`resolveAt`), undefined only where no choice of implicitly created objects
  would be defined, a stop otherwise (MODEL.md 9.4's S68 [I], Lemma A1's direction). Considered: the candidate-set rule over
  byte-level storage (deferred with step 4: the machine holds one cell per scalar and no bytes with provenance), choosing at the
  conversion from `void*` (a pointer converted to two types of which one is used would be wrongly constrained), and one object
  instead of the array (arithmetic some choice makes defined would be undefined). A placement new-expression of another type after
  the lifetime of the object there ended creates a new allocation for the same storage (`reuseAnew`, `Alloc.reuses`,
  `Alloc.reusedBy`), so that pointers into the old objects keep pointing to them ([basic.life]/10) while the pointer to the start
  follows the storage (`canonStart`).
- **[D]** (S69) Regions of storage: S68's allocation of its own for the same storage, generalized. A placement new-expression whose
  object has another type than the object at its placement argument, or lies at an offset no object of its type has, creates an
  allocation of its own whose storage is a region of its storage root's (`Alloc.region`: the root, an allocation that is no region,
  and the byte offset; the root's `Alloc.regions`), its size the new object's, its storage duration dynamic ([expr.new]/10), released
  with the root's storage (`killOne`, C++ `killAlloc`), no destructor run; addresses, [expr.eq]/4's comparison and deallocation
  work by the root and the offset (`regionBase`, `storageRoot`, `ptrCmp`, `deallocCall`). The objects of every allocation of the root
  whose storage the region overlaps end their lifetimes but those the new object is nested within ([basic.life]/2, [intro.object]/3,
  /4; `endOverlapping`, `Alloc.reused`, `Alloc.partly`), and an object of the new object's type with exactly that storage, within its
  lifetime or not, is transparently replaced as S62 replaces one (`placeRegion`'s candidates, [intro.object]/2, [basic.life]/9). So
  the old objects' names, pointers and references keep designating them ([basic.life]/10: not transparently replaceable), their uses
  undefined, while every allocation without regions is unchanged (MODEL.md 9.1's S69 [D]). Considered: retyping the old allocation
  (rejected: a pointer into the old object of a path the new type also has would designate the new object; an array of unsigned char
  providing storage for two objects would need two types in one allocation), byte-level cells (deferred with step 4: objects keep one
  cell per scalar; accesses to an object's storage through a type other than an object within its lifetime there stop, naming
  object representations). The constant mode is untouched (no object of another type is transparently replaceable, so
  [expr.const.core]/2's placement bullet applies as before).
- **[D]** (S70) The explicit call of a non-allocating form, `operator new(std::size_t, void*)` or `operator new[](std::size_t,
  void*)` by its operator-function-id: `TExpr.allocCall` (S67's node, its parameter list telling the form), performed by the machine
  as the replaceable forms are; in the constant mode its value is the argument and it creates nothing ([intro.object]/16). At run
  time the call returns a pointer to the start of an allocation standing for its region (`Alloc.viewOf`, with S69's `Alloc.region`
  and S68's `call` and `noObj`), whose objects S68's lazy choice decides at the first operation through a type: the empty set where
  the object the argument points to gives the operation defined behavior (the pointer then reads as the argument), else the maximal
  array of the type in an array of unsigned char providing storage whose bytes are all indeterminate or all erroneous (the allocation
  becomes a region allocation holding it, the overlapped elements ending their lifetimes), else undefined where no object of the
  type can be created there, else a stop (MODEL.md 9.1's S70 [D], 9.4's S70 [I]). Considered: a choice at the call, and marks on the
  storage that turn every type mismatch in it into a stop (rejected: only the call's result can point to a created object,
  [intro.object]/14, so a pointer standing for the region is exact, and nothing ends at the call). With it, [basic.lval]/11 for every
  scalar access: the corresponding signed or unsigned type, and `char` or `unsigned char` on a narrow character type, by value
  (`typeAccess`, `accessValue`; [basic.fundamental]/3: the value with the same representation), other types undefined, and `char` or
  `unsigned char` on another scalar type a stop until byte-level cells exist (step 4); [expr.add]/6 the same way (`addSimilar`).
- **[D]** (S71) Implicit object creation's choice beyond the first maximal array: subobjects whose lifetimes the creation does not
  start (not of implicit-lifetime types, reference members) are entries of `Alloc.ended` marked `Alloc.unbegun`, so every existing
  check of ended lifetimes applies and a placement new-expression there begins them; an array of a class that is not an
  implicit-lifetime class is created for arithmetic with no element begun; the object of class type a placement new-expression
  created at the start becomes, at arithmetic from it, the first element of an array that is an allocation of its own whose first
  element is that object's allocation (`Alloc.around`, `.aroundOf`: no pointer into the object changes; rewriting stored pointers in
  place was rejected because an evaluation in progress holds some); the choice of an array of a scalar type used only through the
  storage's start (`Alloc.arith`) is revised in place to the maximal array of a later type whose object pointer-interconvertible with
  the first element takes its value; a delete-expression of a placement new-expression's first element deletes it whatever member of
  `K` holds (MODEL.md 9.1's S71 [D], 9.4's S71 [I]).
- **[D]** (S72) An indeterminate or erroneous value of an unsigned ordinary character type is a value of its own (`Val.unset`), produced
  only where semantic analysis marks a read or call as one of [basic.indet]/2's defined uses (`TExpr.ucharValue`), stored as a cell
  without a value with or without the indeterminate mark, and undefined or erroneous at any other consumer; the constant mode the same,
  a result holding one no constant expression (MODEL.md 9.1's and 9.2's S72 [D]).
- **[D]** (S73) The array-to-pointer conversion carries its operand's array type (`TExpr.decay`), so [conv.array]/1 is checked against
  the object designated and, at the start of storage an allocation function call returned, makes implicit object creation's choice
  for that type: the maximal array of the array type (an array of arrays), the result the first element of its first element. The
  objects at the start a pointer can point to include an array's first element transitively (`startObjs`). Where an operation at the
  start finds no object of its type and no revision applies, the machine reports undefined behavior where no set of implicitly created
  objects can be (`kEmpty`: two objects at one address are nested, [intro.object]/10; the array elements the earlier operations
  needed, `Alloc.need`), and otherwise stops; revising after arithmetic, or a class chosen first, was considered and rejected (old
  element pointers carry their bound, and an evaluation in progress may hold locations into a class object). S71's array whose first
  element a placed object is joins the call's storage for placement new-expressions of other types (S69's regions) (MODEL.md 9.1's
  S73 [D], 9.4's S73 [I]).
- **[D]** (S74) The storage walks of a reuse reach base class subobjects (their class's non-virtual size, zero for an empty class;
  a virtual base class subobject once, in the most derived object) and bit-fields (the bytes their bits are in, from the layout's
  bit within the first byte) as they reach members and elements; a base class subobject is never replaced in place, so a placement
  new-expression into one creates a complete object in a region of the derived object's storage, which ends the derived object.
  `dynamic_cast`, polymorphic `typeid` and conversions to virtual base classes check the lifetime a reuse ended before reading a
  record of the dynamic type. At the start of a non-allocating call's region the array-to-pointer conversion makes the view's
  choice for its array type (the empty set by the objects pointer-interconvertible with the argument's, else the maximal array of
  the array type, S73's reading of the start). A zero-size base class subobject occupies no byte, and a base class subobject not its
  tail padding: both [I]s keep S69's undecided subobject a stop (MODEL.md 9.1's S74 [D], 9.4's S74 [I]).
- **[D]** (S75) A `dynamic_cast` whose result is the operand or its implicit conversion ([expr.dynamic.cast]/3, /4) is a node of its
  own around the operand (`TExpr.dynCheck`, C++ `TK::DynCheck`), the implicit conversion applied on top as before; the machine
  checks the operand ([expr.dynamic.cast]/7, [basic.life]/7, /8, [class.cdtor]/6, [class.base.init]/18; implicit object creation's
  choice for the class at the start of storage holding no object), and every other walker, constant evaluation included, reads it as
  the operand. Considered: a field on the run-time cast's nodes. An array new-expression's array object starts at the allocation
  function's result plus the policy's cookie (component 1's S75 entry), so S69's placement new-expressions and S70's non-allocating
  calls work in arrays of unsigned char array new-expressions create, and in the array of unsigned char a placement new-expression
  created at the start of an allocation function call's storage; an array delete expression of such an array after the reuse of
  its elements' storage is defined (MODEL.md 9.1's S75 [D] and [I]s, 9.4's S75 [I]).
- **[D]** (S76) Non-allocating calls at base class subobjects, beside placed objects and over bytes with values: the call's
  pointer argument may point to a base class subobject and into storage an allocation function returned holding objects; the empty
  set needs its object within its lifetime (an S70 bug: a pseudo-destructor call's object was taken); otherwise the choice creates
  the objects in the region of the storage root whatever is there, as S69's placement does (the arrays of unsigned char providing
  storage keep their lifetimes, every other overlapped object ends its own, an object of the type with exactly the first one's
  storage is what it becomes or transparently replaces), stopping where the maximal array would end objects beyond its first element
  or where unions are involved. The created objects' values where the bytes had values are not decided ([intro.object]/13 is silent):
  their cells are marked (`Alloc.repr`, C++ `Cell::repr`), a read of one stops (object representations, build order step 4), a write
  ends the mark. Considered: keeping S70's stop at the choice (MODEL.md 9.1's S76 [D] and [I], 9.4's S76 [I]).
- **[D]** (S77) A pointer argument of a non-allocating call past the end of an object: the region is S70's at the address the
  pointer represents, the empty set never chosen (it points to no object), the choice `viewChoose`'s, so an object of the type exactly
  over the next member or element becomes it (S69's past-the-end [I] extended; MODEL.md 9.1's S77 [I]). And the alignment of a
  variable with alignment-specifiers (`Alloc.declAlign`, component 1's S69 entry): the machine needed nothing else, the layouts
  giving classes and members their alignments (component 9).
- **[D]** (S78) New-expressions and delete-expressions of types with new-extended alignment: the machine performs the aligned
  allocation functions as S65's aligned forms (`Alloc.align` the alignment argument semantic analysis synthesized for [expr.new]/20)
  and checks the deallocation function's alignment argument, recorded by semantic analysis with /9's preference (`Dealloc.align`),
  against the storage's (`deallocAlignWhy`); for a delete through a virtual destructor it reads the most derived object's class's
  entry of `Program.vdeallocs`, the function [class.dtor]/15 selects at its virtual destructor ([expr.delete]/8). Considered: the
  machine deciding /9's preference from the dynamic type's alignment itself (rejected: the selection is semantic analysis's;
  MODEL.md 9.1's S78 [D]).
- **[D]** (S79) Loops whose condition declares a variable: the machine runs each iteration in a scope of its own (`loopDecl`, C++
  the same), the declaration's statements recorded on the loop by semantic analysis (`TStmt.whileS`'s and `.forS`'s list), so the
  variable is created before each evaluation of the condition and destroyed after the substatement and the expression and on every
  way out ([stmt.while]/2's note, [stmt.for]/1); a loop without one is S78's `loop`. `if` and `switch` with an init-statement or a
  condition-declaration need nothing of the machine: semantic analysis gives the draft's equivalent block (MODEL.md 9.1's S79 [D]).
  The constant mode is the machine's, so constexpr functions with such loops are evaluated by the same steps.
- Angelic rules (implicit object creation, integer-to-pointer) use
  candidate-set narrowing.
- Evaluation contexts form a stack ([expr.const.reflect]/5). Effects on the
  translation unit go through one interface and become events.
- Results are reused under the tracked category, and never when they hold a
  pointer to a potentially non-unique object.
- Until the mid-level IR exists, the machine runs the typed tree. A class prvalue
  initializes its result object in place, and initializations are lists of
  (subobject path, expression), so `this` in a constructor or default member
  initializer is the object's address. Destruction happens at block exit,
  at the end of each full-expression for its temporaries, and after `main`
  for static objects (in the reverse order of their deemed construction, a block variable with static
  storage duration, initialized the first time control passes through its declaration, among them; S20); a
  class object is destroyed by the plan semantic analysis makes for its
  class (the destructor's body, then the subobjects in order, [class.dtor]/13), and a temporary
  exists only where semantic analysis applies the temporary materialization conversion. Objects with static storage duration are zero-initialized,
  then constant-initialized, then dynamically initialized in the order of their
  definitions, all before `main`; MODEL 14 states the rules and the
  implementation-defined choices. A stop keeps the machine's state, so the
  output written before it is part of the result.
- Sizes, layout and floating-point formats come from the target layer; floating
  point is evaluated in software so results do not depend on the host. Each
  operation computes its exact result as a fraction and rounds it once, with the
  same function that rounds floating-point literals, so there is one rounding
  rule to get right. Values are held as their encodings (MODEL 14).
- **[D]** (S80) Object representations computed on demand: the machine keeps one cell per scalar, and the bytes of an object
  representation are computed from the cells by the policy's encodings (`Repr.encode`, `Repr.regionBytes`, `Repr.decode`) where the
  subset observes them: a read through `char` or `unsigned char` of an object of another type reads byte 0 (`reprRead`, `byteAt`;
  [conv.lval]/3.4's congruence for integer and enumeration objects, the representation's byte for the others, MODEL.md 9.1's S80 [I]),
  and implicit object creation over bytes of objects within their lifetime gives the created scalars the values the bytes represent
  (`createdCells`; reading (a) of docs/UNCLEAR.md's entry, MODEL.md 9.4's S80 [I]). Considered: byte-level cells, an array of bytes per
  allocation (deferred with build order step 4: pointers' provenance, bit-fields and the memory locations of unsequenced-access
  detection would all become bytes, and nothing in the subset writes a byte of another object's representation). A modification
  through `char` or `unsigned char` of another type stops, as do opaque bytes.
- **[D]** (S81) The bits of bit-fields and padding computed on demand too: a byte not wholly in a scalar's representation is its eight
  bits (`Repr.regionBytesP`, `Repr.regionBits`), a bit-field's from its cell by component 1's S81 entry, the others from the
  allocation's padding state (`Alloc.pad`, `Alloc.pads`: the state when the storage was obtained, then the ranges zero-initialized or
  no longer known; MODEL.md 9.1's S81 [D]), read by [basic.indet]/1's rule; objects of class types created over bytes with values get each
  scalar subobject's value (`createdObjCells`, MODEL.md 9.4's S81 [I]). Semantic analysis marks value-initialization's
  zero-initialization (the first step of its `build`), so the machine tells it from its own zero-initialization before an aggregate
  initialization (`trickPad`). Considered: a list of the paths of the subobjects zero-initialized, bytes kept per allocation (step 4).
- **[D]** (S83) Every zero-initialization the draft performs as a value-initialization's is a mark beside its zero step in the lists of
  initializations (`TExpr.padding .zero`, S83's `true`, `Elab.markZero`: `T()`, a mem-initializer `m()` of a class, a base class subobject or an array,
  `{}` of a class that is not an aggregate), which the machine reads as the padding state's zero (`padMark`); every unmarked zero step
  stands for an aggregate initialization's subobjects (`trickPad`), and `padMaybeZero` remains for the machine's own union steps and a
  folded form's padding where the constant mode does not give it (`PadStep.maybeZero`, S83's `false`; S85's `PadStep.fold`; S87: only
  for that, the union steps keeping the padding state and `trickPad` gone). Semantic analysis decides, the machine follows (MODEL.md 9.1's S83 [D]; considered: a node
  `.zeroInit` beside `.zero`, which every walker of the tree would have to know).
- **[D]** (S85) The padding of folded forms in the same machinery: the constant mode's result object begins with the padding state of
  the storage the folded initialization runs in (`Eval.resultPad`), and the boundary returns beside the constituent values the ranges
  of padding states the initialization set (`Eval.foldedPads`), which `Env.foldObject` writes as the form's last step
  (`PadStep.fold`); the machine's `.build` drops its own steps' padding ranges and writes them, a byte in none keeping the storage's
  state. Considered: the full state of the subobject's bytes at the boundary (needs the exact run-time state before a subobject's
  initialization), a `CVal` case per padding byte (every consumer of a constant value would learn it).
- **[D]** (S87) A union's padding in the same machinery: the machine's own union steps (the zero step before an aggregate
  initialization, the member an initialization replaces, a folded form's end of the active member) keep the padding state, and an
  assignment that changes the active member ([class.union.general]/5) gives the new member's padding bytes the storage's bits before the
  switch by S84's `createdPads` over the old member's leaves (`Eval.memberPads`, `switchPads`; C++ `memberPadsOf`), the old member's other
  bytes not known (MODEL.md 9.1's S87 [D], 9.4's S87 [I]); the constant mode runs the same steps, so the folded form carries the byte
  (S85's boundary unchanged). A union's copy, which needs the source's padding to travel with the class prvalue, stays open.
- **[D]** (S88) A union's copy in the same machinery: the class prvalue carries, beside its cells, the padding states of the bytes of its
  outermost union subobjects as the source had them (`Val.obj`'s second field, `Eval.unionPads`, C++ `Val::pads` in `objPads`), which
  `storeVal` writes over the destination's unions' bytes ([class.copy.ctor]/16, [class.copy.assign]/13), the class's own padding keeping
  the destination's state (memberwise, /15, /12); the objects nested within the union begin their lifetimes (`beginNested`). Every copy
  by cells reads the source through `readAt`, so parameters, returns, the exception object and the constant mode need nothing of their
  own, and S85's boundary carries the copy's bytes through `foldedPads` unchanged (MODEL.md 9.1's S88 [D]). Considered: the copy evaluated
  from the source's location (a node of semantic analysis, and the source's state at the store, not at the read), a side channel in the
  state (unsound when other evaluations come between the read and the store).
- **[D]** (S84) The padding of created objects in the same machinery: region allocations know their padding state per range from
  when the machine sets it (`padKnown`), a byte's state is read from the allocation of the storage root's family holding it
  (`familyPadAt`), and `viewChoose` gives each padding byte of a created object of a class type the state of the storage's bits at its
  padding positions (`createdPads`), a byte's value among the states (`Repr.Pad.byte`). Considered: keeping a byte with a value not
  known (a stop), which both compilers contradict; a reason on every not-known range, where only the wide bit-field's after a store
  needed one (`Repr.Pad.wideStore`, `Alloc.reprWide`).
- **[D]** (S82) Bit-fields wider than their type in the same machinery: a bit-field's leaf holds its value bits only (`Repr.leafBit`,
  `Layouts.valueWidth`), its extra bits padding read by the allocation's padding state; a store to one, or a copy of a class with one,
  makes the padding state of the bytes of its extra bits not known (`storeVal`, `hasWideField`), the machine's zero steps not; objects
  created over bytes decode one from its value bits (`createdObjCells`). Considered: a cell or leaf for the extra bits of their own,
  which would say the same with one more kind of cell for every walk of the storage.

### 8. Mid-level IR
The AST lowers to a C++-aware IR with explicit scopes, cleanups, temporaries
with their lifetimes, result slots (guaranteed elision), and exception edges.
It is on the main compile path and is produced per function on demand, because
the evaluator runs on it during parsing. It has two consumers: the evaluator
and the backend.

### 9. Target layer (MODEL 10)
Record layout, calling convention, mangling, vtables and exception tables
(Itanium first). It sits below semantic analysis because `sizeof`, `alignof`
and `offsetof` are constant expressions. Mangling is injective on every entity
emitted with a symbol.

The subset's record layout is in `formal/Cxx/Sema/Types.lean` (`classLayout`,
`Layouts`) and its mirror at the top of `src/lang/sema.cpp`: the Itanium rules
for classes with base classes, virtual ones included, bit-fields included (placed
in bits), computed once per class at its definition. A class with a virtual base class
has two shapes, its non-virtual part (nvsize, nvalign, its cells), which a base class
subobject has, and a most derived object, whose virtual base class subobjects follow
the non-virtual part in inheritance graph order, a primary or indirect primary one at
the address of the subobject that shares it (`nvPart`, `vbaseAlloc`; MODEL 14); paths
reach a most derived object's virtual base class subobjects by indices after its
members, and a step through a virtual base class goes there (`Layouts.canon`). A base class subobject is
the first subobject, at offset 0; an empty one takes no space, and the members of
the derived class may take the tail padding of a base that is not POD for the
purpose of layout (MODEL 14); with several bases the Itanium placement of 2.4 II
(MODEL 14). A dynamic (polymorphic) class shares the virtual table pointer of its
first dynamic base, its primary base, or has its own at offset 0, its base class
subobjects then following it; a secondary dynamic base keeps its own; it is not POD
for layout; a nearly empty polymorphic virtual base class can be the primary base of a class
without a dynamic non-virtual base (S16, exercised with virtual functions since S17). In the
machine each such pointer's place is a cell recording the dynamic type, with the path to it from
an object of the recorded class (its canonical path in a most derived one) and where that object
is, which for a constructor or destructor run as a base class subobject's is its place in the most
derived object (the role of the Itanium construction virtual tables; S17), set by the steps
semantic analysis puts in constructors and plans of destruction, as a union's first cell records
its active member; a virtual call reads it and runs the final overrider the class's table gives
for that subobject, a table whose entries are identified by function and canonical subobject path,
one for a shared virtual base class subobject (MODEL 14). The layout also records, for each cell, whether it
is a bit-field and which memory location it belongs to, which the machine uses
to reduce stored values to the width and to detect unsequenced accesses. A union
object's first cell records its active member, which the machine checks on every
access and sets where a member's lifetime begins. S77: alignment-specifiers ([dcl.align]) enter the
layout as Clang and GCC apply them (probed on every form): a data member is placed at an offset aligned to the larger of its type's
alignment and its specifiers' (`Field.align`), and the class's own specifiers raise its alignment and nvalign, so its size, but not
its data size or non-virtual size, so a derived class's members still take the tail padding of a base that is not POD for the purpose
of layout (`classLayout`'s and `unionLayout`'s `classAlign`; `Formal/AlignSpec.lean`: without specifiers the layout is S76's). Semantic
analysis uses it for `sizeof` and `alignof`; the machine uses the same table to
find the cells of a subobject and the address a pointer represents, so that
pointer comparison follows [expr.eq]/4 on the target's layout. S80: the target's encodings of scalar objects
(component 1's S80 entry, `Repr.lean`) give the bytes of an object representation from the cells, at the offsets this layout gives
(MODEL 10). S81: and the bits of bit-fields at the bits `ClassLayout.bitShifts` gives (component 1's S81 entry). S82: bit-fields wider
than their type by the Itanium ABI's second case (component 1's S82 entry, MODEL 10's S82 [D]), their value bits the width of their
type, the rest padding bits.

### 10. Backend
The evaluator in reference mode is the first way to run programs; it runs only
programs whose external functions are modeled inside it. Native code comes from
LLVM through its C API. Emitting C is rejected: it reintroduces C's undefined
behavior and cannot express Itanium exceptions.

### 11. Modules
- A module file holds the committed tables and event log, plus per declaration
  its attachment, linkage, TU-local, discarded and private-fragment flags, and
  for a header unit its macro definitions.
- It uses the same schema with file-local IDs. On write, IDs are renumbered in
  a canonical order, with no iteration in address or hash order, so output is
  deterministic. Import remaps IDs through one generated routine and re-interns
  canonical nodes.
- Every binding made by an instantiation whose point is in another unit is
  checked against [basic.link]/18.
- The unspecified choices of [module.reach]/2 and [module.global.frag]/2 are
  policy entries.
- The file is a cache tied to compiler version and policy, not a distribution
  format.

### 12. Standard library support
First target: libc++ on an Itanium platform. The builtins, attributes and
extensions its headers need are enumerated up front and each is a policy entry.

**Built (S33, proposed in S24): the implementation's `<typeinfo>` for the subset.** `dynamic_cast` to a
reference type throws `std::bad_cast` ([expr.dynamic.cast]/10) and `typeid` needs `std::type_info` declared
before it ([expr.typeid]/8), so the subset needs these classes long before it can compile libc++'s
`<typeinfo>`. They are a header of the implementation, written in the subset itself and preprocessed like
any header, the same in every dialect:
- `lib/include/typeinfo` defines `std::type_info`, `std::bad_cast` and `std::bad_typeid` ([typeinfo.syn],
  [type.info], [bad.cast], [bad.typeid]) and includes the internal header of a reserved name
  `lib/include/__kijun/exception`, which defines `std::exception` ([exception]); both have include guards.
  `<exception>` is not provided: a partial one would make programs that use its other entities look
  ill-formed, so it stops as every header of the library not provided does (below). Each class has the
  members its clause specifies and a virtual destructor, so it is polymorphic and has the Itanium layout (8
  bytes, `type_info` 16 with its name, a `const char*` member). Changed from the proposal: `bad_cast` derives from `std::exception`, and
  (S34) the built-in hooks are not declared in the header: the `type_info` objects are the
  implementation's, which semantic analysis creates (below), and `type_info`'s `name()`, `operator==`,
  `before` and `hash_code` are defined in the header in the subset, reading the private member `__name`
  ([objects.within.classes]).
- **Policy entries of this component** (component 1): the directory of the implementation's headers is
  the last of the angled search list of the phase-7 modes, `run` and `events` ([cpp.include]/1: the places of
  a header search are implementation-defined; `Config.forMode`, `pp::forMode`), never of the preprocessor
  modes, so `system-headers.sh`, `pp-agreement.sh` and `tests/preprocessor` do not see it and libc++'s own
  `#include <typeinfo>` still resolves to libc++'s. Both tools find it by their executable's location
  (`formal/.lake/build/bin/kijunref` and `build/kijun`, each up to the repository, then `lib/include`), so
  no flag is needed in `run.py`, `agreement.sh` or `events.sh`; `--lib-include DIR` overrides it. There an
  angled `#include` of a header of the standard library ([headers]/2, /3, [support.c.headers.general]/1)
  that the search does not find stops as not in the reference yet, naming the header; any other name not
  found stays the preprocessor's error. The strings `what()` returns are libstdc++'s and libc++'s,
  "std::exception", "std::bad_cast" and "std::bad_typeid" ([exception]/6, implementation-defined).
- **Origin.** The declarations are the implementation's, not the program's, which the source manager says
  by each token's origin (build order, step 1): [namespace.std]/1's stop does not apply to a
  namespace-definition of `std` of the implementation's origin, and [using.headers]/3's header included
  inside a declaration is diagnosed by it. What the subset cannot express is accepted only from the
  implementation's headers by origin: the noexcept-specifier `noexcept`, recorded as a non-throwing
  exception specification (`TFun.nothrow`), and the member `operator==` of `type_info`. A class of the
  implementation's origin is the library's, and so are its member functions: the constant evaluation of one
  (`constexpr` in the draft, not in the subset), a call of one the header does not define and `==` on
  `type_info` stop as not in the reference yet (MODEL.md 14 lists each).
- **The library's unit.** A program with a `dynamic_cast` to a reference type that may throw, which has not
  included `<typeinfo>` by its end, gets the header's definitions as a unit of the library: the header
  preprocessed on its own, its tokens translated after the program's last declaration, so its namespace and
  classes have the IDs the keys give them, those an `#include` would give ([basic.link]/8), and no lookup of
  the program sees them. Semantic analysis then elaborates `throw std::bad_cast()` by the class's keys and
  records it in the program (`Program.badCast`), as it records the tables of virtual functions; the machine
  follows that record (MODEL.md 14).
- **The `type_info` objects (S34; [expr.typeid]/1).** Semantic analysis decides them at the end of
  translation, one for each cv-unqualified type a static `typeid` names and, when the program has a
  `typeid` of a polymorphic glvalue, one for each polymorphic class (`Program.typeInfos`): each a global of
  its own (`Obj.typeInfo`), constant-initialized before any other initialization, its record of the dynamic
  type `std::type_info`'s and its `__name` the type's name; the machine finds one by its type, never by
  name, and never destroys one. `typeid` of a polymorphic glvalue reads the record of the dynamic type, with
  S22's checks of the construction states ([class.cdtor]/5), and `std::bad_typeid` is the
  `throw std::bad_typeid()` semantic analysis elaborates at the end by the class's keys
  (`Program.badTypeid`), as `Program.badCast` is; `<typeinfo>` is included by then ([expr.typeid]/8), so no
  library unit is needed. `==` and `!=` on them are [over.match.oper]/3's overload resolution with rewritten
  and reversed candidates (component 5).
- **Policy entries of the hooks** (component 1, S34): one object per type (so `operator==` is identity);
  `name()` the Itanium C++ ABI's mangled name of the type, as Clang and GCC give it
  (`formal/Cxx/Sema/Mangle.lean`, `src/lang/mangle.h`; a form not checked against both, or on which they
  differ, stops, MODEL.md 14), since S37 with the <local-name> of local classes and enumerations (the
  function's encoding from its key: qualifiers, `aS`, `L` for `static`, no parameter types for `main` and C
  language linkage) and the <unnamed-type-name> `Ut [<n>] _` of unnamed member classes and enumerations,
  anonymous unions counted as both compilers count them, and since S38 the typedef name for linkage
  purposes of an unnamed class or enumeration as its <source-name>, which leaves it out of that numbering
  (since S39 not one of type `const C`, which gives none);
  `before` the byte-by-byte collation of the names (libstdc++'s for types with external linkage);
  `hash_code` FNV-1a of the name; the dynamic type of the objects `std::type_info` itself ([expr.typeid]/1
  allows a derived class; Itanium's are `__cxxabiv1` classes); the objects never destroyed (unspecified,
  /1).
- Rejected alternative: classes that semantic analysis declares without a header. Their declarations would
  have no events in the log and no point of declaration, so lookup of `std::type_info` would need a second
  source of declarations besides the log. When the subset can compile libc++'s `<typeinfo>`, its header and
  hooks replace this one.

**[D] Built (S62): the implementation's `<new>` for the subset.** Placement new-expressions need `operator new(std::size_t,
void*)` declared before them ([basic.stc.dynamic.general]/2's implicit declarations have no `void*` parameter), so the subset
needs [new.syn]'s declarations long before it can compile libc++'s `<new>`. `lib/include/new`, written in the subset with an
include guard and the same in every dialect, includes `__kijun/exception` and declares in `std` the typedef `size_t` (the
target's `unsigned long`, LP64, [support.types.layout], as `hash_code`'s), `bad_alloc` and `bad_array_new_length` deriving from
`exception` with the `what()` strings "std::bad_alloc" and "std::bad_array_new_length" ([alloc.errors], implementation-defined,
libstdc++'s), `destroying_delete_t` with `destroying_delete`, `enum class align_val_t : size_t {}`, `nothrow_t` with its explicit
defaulted default constructor and (S65) `nothrow` (below), and `hardware_destructive_interference_size` and `hardware_constructive_interference_size`; and at
global scope the allocation and deallocation functions of [new.syn]: the replaceable ones declared only, the non-allocating forms
of [new.delete.placement] `constexpr` and defined (`return ptr;`, an empty body), all `noexcept` where [new.syn] has it.
- **Policy entries of this component** (component 1): the two interference sizes are 64, what Clang's and GCC's libraries give on
  x86_64 (probed, S62); the `what()` strings; `std::size_t` `unsigned long`.
- **Origin.** The operator-function-ids `operator new`, `operator new[]`, `operator delete` and `operator delete[]` are accepted as
  declarator-ids only from the implementation's headers (`Parse.declaratorN`, C++ `declarator`), as `operator==` of `type_info`
  is; so is `noexcept` on a function that is not a member (`FunDef.noexcept`, recorded as non-throwing, `Env.nothrowFns`). A
  program cannot declare an allocation or deallocation function, at namespace scope or in a class (both stop), so every one the
  subset has is the header's, and the search in a class's scope ([expr.new]/13, /28) finds nothing. A use of one by its
  operator-function-id in an expression stops (before S62 "expected an expression", a bug for these implicitly declared
  functions).
- **What the subset cannot declare.** `std::new_handler` (a pointer to function type)
  with `get_new_handler` and `set_new_handler`, and the function template `std::launder` are left out. A lookup that finds
  nothing for one of these names stops as not in the reference yet, naming it, instead of calling the program ill-formed:
  qualified lookup in the namespace `std` of the global namespace, and unqualified lookup where that namespace is declared (a
  using-directive could make it visible) (`Parse.newOmitted`, `newOmittedStop`, `State.isStdScope`, `State.stdDeclared`, by the
  namespace's key, no read). Considered: a list active only while `<new>` is included, by its include guard; rejected because the
  parser does not see macros, and because after `<typeinfo>` alone whether these names are declared is unspecified
  ([res.on.headers]/1), so a stop is right there too.
- **No library unit.** A placement new-expression without `<new>` is ill-formed ([expr.new]/20: no viable allocation function
  among the implicit declarations), so no program needs the header's declarations without including it.
- The allocating forms, `new[]` and delete-expressions stop (component 7 and MODEL.md 14). S63 lifted the first and the last for
  single objects: `operator new(std::size_t)` and `operator delete(void*, std::size_t)` (also implicitly declared, with or
  without the header, [basic.stc.dynamic.general]/2) are performed by the machine (component 7's S63 [D]); the header is
  unchanged. S64 lifted `new[]` and `delete[]`: `operator new[](std::size_t)`, `operator delete[](void*)` and `operator
  delete[](void*, std::size_t)` are performed by the machine too (component 7's S64 [D]); the header is unchanged.
  `std::bad_array_new_length` ([new.badlength]), which an array new-expression with a bound evaluated at run time throws for an
  invalid value ([expr.new]/8), is the header's class, elaborated by its keys at the end of translation; **[D]** without
  `<new>` no `std::bad_array_new_length` is defined, and such an invalid value stops as not in the reference yet, naming the
  case, while a valid one runs (a program can catch the exception only by `catch (...)` then). Considered: the library's unit
  of `<new>` added after the program's last declaration, as S33 adds `<typeinfo>`'s for `std::bad_cast`; rejected for now
  because both headers include `__kijun/exception`, preprocessed with each unit on its own, so a program with `<typeinfo>`
  included (or its unit added) would get `std::exception` twice; it needs the units preprocessed with the program's include
  guards (CLAUDE.md "Next"). Explicit calls by operator-function-ids still stop (S65 lifted the nothrow and alignment forms,
  below; S66 the array placement new-expressions of `operator new[](std::size_t, void*)`, whose placement argument points to an
  array object of the allocated type). **S67**: the header's replaceable allocation and deallocation functions are callable by
  their operator-function-ids (component 7's S67 [D]), and without `<new>` their implicit declarations of
  [basic.stc.dynamic.general]/2 whose parameter types a program can name; the header is unchanged. Its non-allocating
  `operator delete(void*, void*)` and `operator delete[](void*, void*)` are called as any function, its definitions doing
  nothing; an explicit call of `operator new(std::size_t, void*)` or `operator new[](std::size_t, void*)` stops, its invocation
  implicitly creating objects in the storage it returns ([intro.object]/16, docs/UNCLEAR.md).
- **[D]** (S65) `std::nothrow`: [new.syn] declares it `extern const nothrow_t nothrow;`, an extern declaration, outside the
  subset; the header defines it `inline const nothrow_t nothrow{};` instead: one entity with external linkage
  ([basic.link]/3.2: const but inline), of static storage duration, not usable in constant expressions (not potentially-constant,
  [expr.const.init]/6: a class type), initialized by `nothrow_t`'s explicit defaulted default constructor in a
  direct-list-initialization (value-initialization, [dcl.init.list]/3.5; no const-default-constructibility needed with an
  initializer). Observable differences within one translation unit: none the subset can write: `&std::nothrow` is a constant
  either way, `constexpr std::nothrow_t c = std::nothrow;` is constant either way (a copy of an empty class reads no scalar; a
  bug S65 fixed: both tools called it ill-formed), and the extern declaration's definition is the library's, which a program
  may not provide ([namespace.std]/1). Considered: `extern` variable declarations in the subset for the header only; rejected
  as `extern` is outside the subset elsewhere and the definition would still be the implementation's. `nothrow` is removed from
  `Parse.newOmitted` (both parsers): without `<new>` (with `<typeinfo>` alone, which does not include it) it names nothing, as any
  name the implementation's headers do not declare. The nothrow and aligned forms of `operator new` and `operator new[]` are
  performed by the machine (component 7's S65 [D]); the explicit calls of the allocation functions by their operator-function-ids
  still stop.

## Limits

- **Conformance is not provable.** The draft has open Core issues and
  ill-formed-no-diagnostic-required rules. We report per-paragraph status
  (implemented, tested, blocked by a named issue), not one number.
- **Proofs cover the abstract model only.** That the draft's rules are
  instances of the proved statements, and that the code implements them, is
  established by review and tests.
- **Functional equivalence is undecidable.** Programs ill-formed under
  [temp.over.link]/7 are not detected.
- **Licensed caches can accept an ill-formed program in every mode.** Recheck
  finds only differences within one unit.
- **The reference executor is not a complete undefined-behavior oracle**
  (MODEL 9.5). It never reports undefined behavior falsely; it can miss it. It
  judges one execution per chooser seed, and threads are out of scope.
- **Bootstrap equality** (stage 2 equals stage 3) shows determinism and a fixed
  point. It does not show correctness.

## Testing

- **Per-paragraph tests**, hand-written, tagged with the rule. The draft's
  examples are extracted as a seed; examples touched by an open Core issue go
  on an exclusion list.
- **Generated invariant checker** runs after every phase in test builds.
- **libc++ test suite** pass rate is the main progress metric from build step 6.
- **Reference agreement**: the C++ compiler and `kijunref` must agree on every
  test, under each order of evaluation of the policy, and produce the same event log for each
  program both translate (`tests/run/events.sh`).
- **Reuse checks**: the C++ parser, with `--check-reuse`, remembers each classification with
  what it read and requires each later reuse that the invalidation rule allows to give the same
  answer; `tests/run/events.sh` runs it on every program and requires reuses and invalidations to
  occur.
- **Orders of evaluation**: every program runs under both orders; one whose behavior differs
  between them has more than one allowed behavior and must declare both, and a compiler's binary
  must show one of them (MODEL 14).
- **Oracle agreement on real code**: the reference, in a compiler's dialect,
  must reproduce what that compiler produces on its own library, given its
  inputs. Two oracles catch what one cannot.
- **Deviation probes**: every catalogue entry is checked against the installed
  compilers (see "Dialects").
- **Floating-point kernel**: `tests/floats` runs a fixed set of operations on
  encodings, boundary values included, through the reference and the C++
  kernel, and compares both with the host's ISO/IEC 60559 arithmetic. The host
  is an oracle there only; it never computes a result of the compiler.
- **Differential testing** against GCC, Clang, MSVC and EDG on curated
  conformance cases. A disagreement is recorded as our bug, their bug, or a
  candidate Core issue.
- **Random program generators** (Csmith, YARPGen) test the IR, the evaluator
  and the backend only.

## Build order

1. Schema and generator, ID tables, source manager, failure values, policy
   object, query interface with read tracking, test harness.
2. Preprocessor, reference first. Done when its output matches `clang -E` on libc++ and system
   headers, given the same inputs.
3. C-like subset end to end: parser, semantic analysis, target layout, IR,
   evaluator. Programs run in the evaluator.
4. LLVM backend and minimal Itanium ABI. Programs link against libc.
5. Classes, overloading, templates, with constant evaluation growing alongside.
6. Constraints. libc++ headers start to compile.
7. Modules, coroutines, contracts, reflection. Their hooks (events, evaluation
   contexts, reflection values) exist from step 1.
8. Self-hosting.

Where the work actually stands, and what was deliberately done out of order:

- Step 2 is done for the preprocessor and phases 5 and 6 (reference and C++, four dialects).
- Step 3 is done without the IR: the language subset (reference first, then C++) parses,
  analyzes and runs in the abstract machine on the typed tree. Of [stmt], labeled statements with identifiers and `goto`,
  range-based for statements, expansion statements, assertion statements, `co_return`, `if constexpr` and `if consteval`, and the
  placeholders, structured bindings and `[[ ]]` attributes of conditions stop (S79 added conditions that declare variables in `if`,
  `while`, `switch` and `for` and the init-statements of `if` and `switch`). Step 5 has started on top of it:
  classes with inheritance from any number of base classes are in (lookup sets and
  ambiguous bases, access through several paths, the Itanium layout of several bases; S15), with
  virtual functions (overriding, final overriders per base class subobject, virtual calls by the
  dynamic type, also during construction and destruction, virtual destructors, pure virtual functions
  and abstract classes, covariant return types; S14, and with several bases S15), virtual base classes
  (shared subobjects in lookup and access, construction and destruction by the most derived class,
  their Itanium layout, conversions through the record of the dynamic type; S16), and virtual functions
  with them (final overriders per shared subobject with the ill-formed case of two, `this` adjustments
  and covariant results through the most derived object, the records of virtual base class subobjects
  during construction and destruction, abstract classes with virtual bases; S17), and conversions of
  pointers to data members between base and derived classes (implicit, `static_cast` and cast notation,
  their comparison and their constant evaluation, read per subobject; S18), and construction states of
  class objects with the checks of [basic.life], [class.base.init]/18 and [class.cdtor]/1, /3, /4 for every
  class (S19), extended to objects used in their own initializer (locals, block variables with static
  storage duration, which S20 added to the subset, and array elements) and to `E1.*E2` (S20), and
  `dynamic_cast` to pointer types, its run-time check a pure function of the tables of the polymorphic
  classes semantic analysis writes into the program, during construction and destruction by the
  construction states ([class.cdtor]/6; S22), and exceptions: throw-expressions, try blocks and their
  handlers matched by a pure function of the types and a table of the classes thrown, `throw;`, stack
  unwinding of temporaries, block variables and parameters through the construction states, the exception
  specifications of the subset and `std::terminate` as an outcome, with the unwinding before it a policy
  entry, and the destruction of the subobjects known to be initialized when an exception ends an
  initialization, which semantic analysis records in the lists of initializations (S23), and named
  namespaces: named and nested namespace definitions with their extension, qualified names into
  them and `::`, definitions outside a namespace by qualified names, function declarations at block
  scope, and argument-dependent lookup, a pure function of the argument types and the tables, its
  searches the classification query (S24), and the rest of namespaces but using-declarations:
  using-directives, events of the log read by unqualified and qualified lookup, unnamed and inline
  namespaces with the directives the draft inserts for them, and namespace aliases (S25), and
  using-declarations at namespace and block scope, events of the log that a search replaces by the
  declarations they name, with the conflicts of [namespace.udecl]/10 (S26), and member using-declarations of
  members other than functions, events of the log a class search replaces by the base class members they
  name, with their access, /3, /8 and /10 in the class (S27), and those naming member functions, the set a
  using-declarator names without the base member functions that correspond to one of the class's (/11,
  applied by semantic analysis to each lookup set, the parser having no function signatures), candidates
  with the derived class's implicit object parameter and `this` converted to the named function's class
  along the unique path (/12, /15), /14 for the functions named and access applied to the using-declarator
  for the function selected, and no overriding (S28), and inheriting constructors: using-declarators that
  name a direct base class's constructors by [class.qual]/1's lookup, no event of the log, the constructors
  inherited at the class's closing brace without those its own constructors hide (/11), candidates of every
  initialization by a constructor with [over.match.funcs.general]/9's exclusion and the tie-breaker of
  [over.match.best.general]/2, access as for the base class subobject (/16), and the initialization by one a
  single call, as if by defaulted default constructors, with a plan decided by semantic analysis and the
  invocation omitted for a virtual base class subobject not initialized there ([class.inhctor.init]; S29),
  and those naming assignment operators: the member candidates of `=` the search for `operator=` finds, the
  class's own and those its using-declarators name less those /11 hides, the implicitly declared ones hiding
  too, with /12's implicit object parameter, the object converted to the operator's class, access through the
  using-declarator, /8 and /14 after the hiding, no event and no new function (S30), and a class or an
  enumeration beside a variable, data member, function or enumerator of its name in one scope, in either
  order and in namespace, block and class scopes: [basic.lookup.general]/4 in every single search, class
  searches included (after the replacement of member using-declarators and a type-only restriction), the
  hidden class or enumeration reported by the innermost lookup so a declaration of it redeclares it, and
  qualified elaborated-type-specifiers and nested-name-specifiers type-only, no event and no read (S31), and
  [namespace.udecl]/8 for member functions after /11's hiding, at the class's closing brace, a member function
  hidden from two using-declarators named by neither, and default member initializers used by constructors, the
  implicitly defined, defaulted and inherited ones performed in place included, each a full-expression of its
  own, marked by semantic analysis in the lists of initializations and followed by the machine, aggregate
  initialization's part of the enclosing one ([intro.execution]/5; S32), and the implementation's
  `<typeinfo>` (component 12), with `dynamic_cast` to lvalue reference types, the pointer form's run-time
  check on the operand's address and a `std::bad_cast` thrown on failure, which semantic analysis decides,
  the library's unit added for a program that has not included the header (S33), and `typeid`: the
  `type_info` objects semantic analysis creates, one per type, named by the Itanium mangling of the
  subset's types, the dynamic type read from the record with the construction states' checks
  ([class.cdtor]/5), `std::bad_typeid` decided as `std::bad_cast` is, and `==` and `!=` on them by
  [over.match.oper]/3 with rewritten and reversed candidates and their tie-breakers (S34), and
  using-enum-declarations at namespace, block and class scope: the enumeration designated by type-only lookup, then
  a using-declarator `E::a` for each enumerator, read from the log in the order of the enumerator-list by a new
  read, so their events, lookups, conflicts, /8 and access are S26's and S27's, no event kind and no entity new
  ([enum.udecl]; S35), and anonymous unions of namespaces, `static` ones in every namespace and the others in
  namespaces with internal linkage, and `static` ones of blocks: variables with static storage duration keyed by
  their union, their members bound in the namespace or block scope by the events of the block form, initialized
  with the other globals or at the first pass through the declaration, and `static` at namespace scope: variables
  and functions with internal linkage, the linkage of a function its first declaration's ([dcl.stc]/6), a `static`
  function given no C language linkage ([dcl.link]/5), no event, read or schema field new (S36), and the
  names of the `type_info` objects of local classes and enumerations, the Itanium <local-name> with the
  encoding of the function semantic analysis records for each local entity (by its `FunId`, from the function
  whose body it analyzes), and of unnamed member classes and enumerations, `Ut_` numbered by the class's
  events in the log, every form on which Clang and GCC differ a stop that names it (the discriminator,
  constructors and destructors, functions of unnamed namespaces, unnamed types without external linkage), no
  event, read or schema field new (S37), and classes and enumerations defined in typedef declarations at
  namespace, block and class scope, an unnamed one named by its typedef name for linkage purposes, recorded
  beside the entity and not in its key, with [dcl.typedef]/5's restrictions checked by semantic analysis on it
  and its member classes, no event, read or schema field new (S38), and type aliases of const-qualified types,
  their declarations holding the top-level const (`Kind.type`'s field, printed only when set, so every earlier
  log is unchanged), with the const of class prvalues of casts, functional notation and calls (return types
  `const S`), and classes and enumerations defined after `const` in typedef declarations and
  simple-declarations, which gives no typedef name for linkage purposes, no event or read new (S39), and
  constexpr and inline variables at namespace and block scope and constexpr static data members, the
  initialization of a constexpr variable classified by one function as constant, ill-formed by a rule of
  [expr.const.core]/2 or [expr.const.init]/4, or not in the reference yet where the subset's constant
  evaluation cannot decide (MODEL 9.2), the values of constexpr objects by the paths of their scalars, inline
  functions with [dcl.inline]/4, classes and enumerations defined after `constexpr` and `inline` and in for
  statements' init-statements, and `typedef` after other decl-specifiers, with no constexpr function and no
  event, read or schema field new (S40), and constant values of pointers, references and pointers to data
  members (the object a glvalue designates with its path, pointers to array elements and past the end,
  comparisons by address and [expr.rel]/4's order, arithmetic within an array, potentially-constant references,
  with the unspecified comparisons and the uses of references not usable in constant expressions not constant),
  static_assert-declarations at namespace, block and class scope classified as constexpr initializers are, and
  `static`, `constexpr` and `inline` after a type name, a class-specifier or in a linkage-specification's
  declaration, no event, read or schema field new (S41), and const_cast and the casts in C-style and functional
  notation by [expr.cast]/4's interpretations (const_cast, static_cast followed by const_cast; reinterpret_casts
  stop), with the const objects semantic analysis records and the machine's check of their modifications
  ([dcl.type.cv]/4) outside the construction and destruction of their most derived objects, no event, read or
  schema field new (S42), and the casts to reference types that bind a temporary (static_cast, C-style and
  functional notation, functional notation with a braced-init-list) and the lifetime extension of a reference
  variable by every form of [class.temporary]/6 (casts, `.*`, `,`, `?:` with a temporary per operand, created where
  the initializer evaluates it and owned by the reference's declaration), with [expr.cond]/5's xvalues of
  non-class types, no event, read or schema field new (S43), and the reference members of aggregates bound to
  temporaries, which persist with the owner of the aggregate object (a variable, recursively a temporary a reference
  extends; ill-formed in return statements, mem-initializers and default member initializers; a parameter and the
  exception object stop) and are constant-evaluated with it, and the reference downcast of a temporary
  (`TExpr.downcastRef`), no event, read or schema field new (S44), and the same for a by-value parameter and the
  exception object, which own those temporaries (destroyed just after the parameter, by the policy at the end of the
  full-expression for a class with a reference member, and just after the exception object at its last point of
  potential destruction), their IDs numbered at the end of translation, no event, read or schema field new (S45), and the
  constant evaluation of conversions between pointers to base and derived classes (`B* p = &d;`, through a virtual base
  class too, the downcasts and the reference downcast of a temporary; constant initialization of the variables they
  initialize, which the machine performs without the run-time checks of construction states, [expr.const.core]/9), with
  the policy's second choice of [expr.call]/7, every parameter destroyed when its function exits, no event, read or
  schema field new (S46), and [dcl.ambig.res] by the tracked draft: sizeof and alignof take a nofun-type-id
  (CWG2228; `sizeof(X())` the size of a value-initialized `X`), a purely syntactic trial parse after a declarator's `(`
  telling a parameter-declaration-clause from an initializer (`Q q(M(1));` an object, `S v(int(a));` a function, with
  /1's trailing-return-type sentence), redundant parentheses around a parameter's declarator-id, and a folded block
  static's pointer into a virtual base class subobject, no event, read or schema field new (S47), and temporaries of
  class type created within a constant evaluation (`S{5}.v` in enumerators, bit-field widths, case labels, constant
  sources that do not narrow, static_assert, constexpr variables and constant initialization; not constant where the
  temporary's destruction invokes a user-provided destructor; two temporaries two objects), with the proof that
  `constInit` accepts everything it accepted before S46, no event, read or schema field new (S48), and bit-fields in
  constant evaluation (one store value, `bitValue`, for the machine and constant evaluation), class prvalue
  conditionals and commas initializing an object in place as constant initializers, and pointer members of class
  temporaries pointing into objects that are not such temporaries, no event, read or schema field new (S49), and
  `dynamic_cast` and polymorphic `typeid` in constant evaluation where the dynamic type is known (objects usable in
  constant expressions and temporaries created within the evaluation; the others read as constexpr-unknown), with `==`
  and `!=` on `type_info` objects as constant expressions, no event, read or schema field new (S50), and constexpr
  functions, member functions, constructors and destructors declared and called at run time ([dcl.constexpr]/1's
  agreement of declarations, implicitly inline, literal classes by their constexpr constructors and destructors) with
  the two invocation rules of [expr.const.core]/2 decidable without evaluating a body (a non-constexpr function, an
  undefined constexpr function; the call of a defined one stops), no event, read or schema field new (S51; component
  7 records the design of the constant evaluation of calls), and the constant evaluation of calls of constexpr functions
  over scalars in the machine's constant mode, run by semantic analysis at the point through a hook, each bullet of
  [expr.const.core]/2 the machine meets a cited check, the depth of constexpr invocations and the count of
  full-expressions policy entries ([implimits]), for static_assert-declarations, constexpr and potentially-constant
  variables, enumerators, bit-field widths, case labels, narrowing, static data members and the constant initialization
  of variables with static storage duration, no event, read or schema field new (S52, slice 1 of component 7), and
  pointer and reference parameters and results of constexpr functions, objects of class type read from outside the
  evaluation and created within it without constructors that are not trivial, pointer values crossing the boundary in
  both directions, the comparison and potentially non-unique object bullets of [expr.const.core]/2 in the constant mode,
  and a temporary holding a pointer into another, no event, read or schema field new (S53, slice 2 of component 7), and
  reference glvalues told from indirections in the tree and the machine, references to temporaries extended by calls, and
  the identity of string literal evaluations across constant evaluations, no event, read or schema field new (S54), and
  constexpr constructors and destructors of classes without records of the dynamic type invoked in the constant mode, class
  results crossing the boundary as their constituent values and folded to builds of literals, the snapshot's plans of
  destruction and the policy's parameter ends, and constant destruction with [basic.start.term]/3's order, no event, read or
  schema field new (S55, slice 3a), and objects of polymorphic classes and of classes with virtual base classes with their
  records of the dynamic type, member and virtual calls by the snapshot's tables of final overriders, dynamic_cast and typeid
  on objects created within the evaluation, the constant mode's type_info objects, outside polymorphic objects and the
  unspecified objects of references not usable, with constexpr-unknown dynamic types, no event, read or schema field new
  (S56, slice 3b), and unions without an active member and active members without scalars in constant objects, at the
  boundary and in folded initializations (`TExpr.endActive`), and the temporaries of constexpr references destroyed last at
  termination, no event, read or schema field new (S57), and [basic.start.term]/3 for objects with static storage duration
  not usable in constant expressions, their constant destruction decided at the start of termination by the hypothetical
  destruction on a copy of their cells in the constant mode, which the program's tables of the end of translation feed, no
  event, read or schema field new (S58), and block variables with static storage duration of reference type and first
  initialized during termination, the termination pass a worklist, no event, read or schema field new (S59), and union members
  of class types with non-trivial special members by the draft's variant-member rules ([class.copy.ctor]/10,
  [class.copy.assign]/7, [class.default.ctor]/2, /3, [class.dtor]/7, /8, /13), with their lifetimes in the machine and, in
  the constant mode, union members of polymorphic classes, no event, read or schema field new (S60), and explicit destructor
  calls and pseudo-destructor calls, with the lifetimes they end, in both parsers (the lookups of [basic.lookup.qual.general]/4),
  semantic analysis, the machine and the constant mode, no event, read or schema field new (S61), and placement new-expressions
  whose allocation function is `operator new(std::size_t, void*)` with the implementation's `<new>` (component 12), creating one
  object in the storage of an object of its type, in both parsers, semantic analysis, the machine and the constant mode, no event,
  read or schema field new (S62), and non-placement new-expressions whose allocation function is `operator new(std::size_t)` and
  single-object delete-expressions, creating and destroying one object with dynamic storage duration, in both parsers, semantic
  analysis, the machine and the constant mode ([expr.const.core]/2's new-expression and delete-expression bullets), no event,
  read or schema field new (S63), and array new-expressions whose allocation function is `operator new[](std::size_t)` and
  array delete expressions, with bounds evaluated at run time, `std::bad_array_new_length` and arrays of no elements, in both
  parsers, semantic analysis, the machine and the constant mode, no event, read or schema field new (S64), and the nothrow and
  alignment forms of both with `std::nothrow`, floating-point bounds and `new T[]()` (S65), and array placement new-expressions
  of `operator new[](std::size_t, void*)` in place of an array object of their type (S66), and calls of the replaceable global
  allocation and deallocation functions by their operator-function-ids, with storage that holds no object and placement
  new-expressions creating its first object (S67), and implicit object creation in that storage, chosen at the first operation
  whose definedness depends on it, with placement new-expressions transparently replacing the objects chosen or, after their
  lifetime ended, of another type (S68; byte-level storage below objects still deferred with step 4), and objects of another type
  and at offsets in an object's storage, in regions of it, with the lifetimes their creation ends and arrays of unsigned char
  providing storage (S69), and [basic.lval]/11 for every scalar access, by value through the corresponding signed or unsigned type and
  the character types on narrow character types, with [expr.add]/6 and the constant mode's conversion from `void*`, and implicit
  object creation by explicit calls of the non-allocating forms, in existing objects' storage and in arrays of unsigned char
  providing storage (S70; object representations still deferred with step 4), and implicit object creation's choice with
  subobjects whose lifetimes it does not start, arrays of classes that are not implicit-lifetime classes, a placed class object as
  an array's first element, the choice revised where only the storage's start used it, and delete-expressions of a placement
  new-expression's first element (S71), and indeterminate and erroneous values of unsigned char through [basic.indet]/2's defined
  uses, at run time and in the constant mode, with the memberwise copies of class objects holding them (S72), and the
  array-to-pointer conversion at the start of such storage, undefined behavior where no set of implicitly created objects can make
  an operation there defined, and objects of another type in the storage of a placed class object's array (S73), and storage reuse
  over base class subobjects and bit-fields, placement new-expressions into base class subobjects and the array-to-pointer
  conversion at a non-allocating call's region (S74), and the lifetime checks of a dynamic_cast whose result is its operand, with
  placement new-expressions and non-allocating calls in arrays of unsigned char array new-expressions create (S75), and
  non-allocating calls at base class subobjects, beside objects placed in the region's storage and over bytes with values, the
  objects created there whatever their bytes hold and only their reads before a write waiting for step 4's object representations
  (S76), and non-allocating calls at past-the-end pointers, with alignment-specifiers of variables, data members and classes in
  their layouts and in the machine's alignment of complete objects (S77), and new-expressions and delete-expressions of types
  with new-extended alignment, with [expr.new]/20's two argument lists and [expr.delete]/9's preference (S78), and conditions that
  declare variables in every statement with a condition and the init-statements of selection statements, with alignment-specifiers
  of conditions and of member class declarations (S79), and the object representations of scalar objects through `char` and
  `unsigned char`, with the values of objects created over bytes with values (S80), and the bytes of bit-fields and padding, with
  objects of class types created over bytes with values (S81), and bit-fields wider than their type, their layout, values, constant
  evaluation and bytes (S82), and the padding of value-initialized objects, every such zero-initialization marked by semantic analysis
  (S83), and the padding of objects created over bytes, with S82's after-store stop named (S84), and the padding of folded forms
  (S85), and special member functions explicitly defaulted after their first declaration, implicitly defined where they are
  defaulted by the definitions implicitly declared ones have, with deleted definitions of functions that are not members and
  `= delete ( unevaluated-string )` (S86), and a union's padding after its active member changes and after its aggregate
  initialization (S87), and a union's padding after its copy (S88), and [basic.def.odr]/12 by odr-use (a closure of the
  functions the definitions name and the destructors they potentially invoke, under the odr-used implicit definitions), with
  assignment operators defaulted with the `&` ref-qualifier, the texts of deleted-function-bodies in diagnostics and
  [dcl.fct.def.delete]/4's redefinitions (S89), and rvalue references: the type, reference collapsing, declarators and
  type-ids, binding ([dcl.init.ref]/5), xvalues of calls and of the casts to them, move-eligible local rvalue references and
  [over.ics.rank]/3.2.3 (S90), and move constructors and move assignment operators, user-declared, defaulted in the class
  and outside it and deleted, with the implicit move constructor (declared by [class.copy.ctor]/8, deleted by /10 and then
  ignored by overload resolution, trivial by /12, memberwise from xvalues by /15), /6's and [class.copy.assign]/2's deleted
  implicit copy members, and the implicit move assignment operator keyed by `X&&` (S91), and pointers and references to
  functions: the function type with its parameter-type-list and language linkage, declarators and type-ids, function lvalues,
  the function-to-pointer conversion, `&f`, calls through pointers and function lvalues, comparisons, [over.over]'s address of
  an overload set, the address of a deleted function and of `main` ill-formed, and their constant values (S92), and parameters
  of array and function type adjusted to pointers by the parser ([dcl.fct]/5, the array declarator checked first by [dcl.array]),
  type aliases of function types and the functions and member functions declared through them ([dcl.fct]/19), function type-ids
  with parameters (`typeid(void(int))`) and casts to function types ill-formed, and functions returning pointers and references to
  functions by parenthesized function declarators, whose inner parameter-declaration-clause is the function's own (S93), and so is
  overloading of functions, member functions,
  constructors and assignment operators (S3, S4); templates are not.
- Step 1 is built for what the subset uses (S6):
  - the schema generator, with one schema, the event log and the tables of entities
    (`schema/events.schema`; "Storage" above says what it generates and what it must generate
    later);
  - typed IDs for the tables on that schema: events and scopes (`EventId`, `ScopeId`), and the
    entities whose IDs are decided from their keys ("Entities"): functions (`FunId`, S8), classes and
    enumerations (`ClassId`, `EnumId`, S10), and variables (`VarId`, S11), the last three in
    equality-keyed tables the generator writes; and the IDs of the temporaries a reference extends
    (`TempId`), which are not entities;
  - the event log of the parser's declarations, from which name lookup answers visibility
    ("Translation state and visibility");
  - the query interface with read tracking (`formal/Cxx/Query.lean`), with name lookup as the
    first query that carries a context (MODEL 2.3), tracked reuse proved for it and checked in
    C++ ("Query reuse");
  - the policy object (component 1) and the test harness, from earlier steps;
  - the first piece of the source manager (S33): every preprocessing token, and every token of phases 5
    and 6, carries its origin, the main file, a file the program supplies or a header of the
    implementation (`PP.Origin`, `pp::Origin`), a token from macro replacement having the invocation's, so
    the parser knows which declarations are the implementation's (component 12); renders, token records and
    the preprocessor modes are unchanged.

  What remains of step 1: the other tables on the schema, with their generated routines (the
  order is in "Storage": the typed tree next, then types; it also says what the generator lacks for
  the table of functions), every entity of the subset having its ID from its key since S11;
  the source manager with 64-bit locations into a token store that records macro expansion;
  failure values (MODEL 6); and reuse of answers, which nothing does yet. The source manager has the
origin of each token and lacks the rest: 64-bit locations into a lossless token store, the file of a token
(messages say the line only, a header's line for a header's token), and the records of macro expansion. Semantic analysis binds
  every unqualified-id by the declaration IDs `classify` answered and decides completeness from
  the log's `complete` and `enumComplete` events (S7); the member lookups it makes itself (class
  member access, `C::m`, `&C::m`, designators) are the same query asked at the point it has
  reached, its mem-initializer-ids are bound by the parser's lookup, and the access rules' view of
  base classes comes from the log (S9, MODEL 14). The members of a class being defined have their
  entities at their point of declaration, with their places among the subobjects, so class member
  access and `&C::m` in the class's own definition are built from them as in a complete class (S12,
  MODEL 14); since S21 its member functions have their records (with their `FunId`s) at their points
  of declaration too, so member function calls there, `C::f()`, `f()`, `E.f()` and `E->f()`, are
  resolved among the functions declared before them, and only assignments and default arguments of
  member functions there still wait for the class's closing brace. The variant
  members of anonymous union members are initialized by mem-initializers, with the variant-member
  rules of [class.base.init] for a union's own constructors as well, and named by pointers to
  members, whose value is the path of the subobject it selects, compared for equality as semantic
  analysis decides from the class (S13, MODEL 14). Since S18 a pointer to data member's value also
  has the class of its member and one of two paths of base-specifiers that relate that class to the
  class of its type, after implicit conversions to derived classes ([conv.mem]/2) or `static_cast` to
  base classes ([expr.static.cast]/11); semantic analysis records each conversion with its path, and
  the machine and constant evaluation apply one module of pure functions to the values
  (`formal/Cxx/Sema/MemPtr.lean`, `src/lang/memptr.h`), comparison included (MODEL 9.1, 14).
- Step 4, the IR and backend, is deliberately deferred, and with it byte-level memory
  (component 7 holds memory as bits; the subset's machine holds one cell per scalar), while the
  subset runs in the abstract machine. Since S80 the object representations of scalar objects are computed from the
  cells by the policy's encodings (component 7's S80 entry): reads through `char` and `unsigned char` and the values of objects
  created over bytes with values; since S81 the bits of bit-fields from their cells and padding from each allocation's padding
  state (component 7's S81 entry), and objects of class types created over bytes; since S82 the value bits and padding bits of
  bit-fields wider than their type; since S83 the padding of every value-initialization's zero-initialization, marked by semantic analysis;
  since S84 a created class's padding from the storage's contents, region allocations' padding states and a byte's value among them;
  since S85 the padding of objects initialized through the constant mode (folded forms) and the bytes of records of the dynamic type
  opaque; since S87 a union's padding after its active member changes by an assignment (the new member's padding bits the storage's
  before its creation) and after its aggregate initialization (the storage's state kept); since S88 a union's padding after its copy
  (the source's object representation);
  byte-level memory itself, with pointers' provenance, the bytes of storage whose objects ended, the extra bits of a wide bit-field
  after a store and modifications of another object's bytes, is still deferred. Meanwhile the evaluator must only execute what semantic
  analysis decided, explicit in the typed tree: conversions, the functions chosen, temporaries,
  the order of evaluation and destructor calls. It must never decide semantics itself. The order
  of evaluation is now semantic analysis's (component 1). Where the evaluator still decides
  (MODEL 14 lists it), that is a debt to pay before the IR, which makes all of these explicit.

## Source layout and build

`src/` holds the C++ compiler, built by the top-level `Makefile` into
`build/kijun` with `-nostdinc++`, which enforces the rule below. Each
component mirrors its Lean reference file by file.

## Implementation language

C++20, modest subset: plain templates, tagged hierarchies, no exceptions for
control flow, no coroutines, no modules. Compiler code includes no C++ standard
library headers; it uses a small in-tree support library and C headers.
Reason: any C++ standard header pulls in most of the language, which would put
self-hosting after everything else. The schema generator is itself a small C++
program, so bootstrapping needs only a C++ compiler.

## Spec source

`spec/` tracks the working draft (see `spec/README.md`).
